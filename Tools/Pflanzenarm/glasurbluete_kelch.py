"""
Blütenstaubdrache (Boris 2026-12-19: its chalices are the Glasurblüte's): cuts one open lily out of the Tripo model of the
Glasurblüte. The model is one welded piece; the blossom is found by its pale pink in the picture, its largest connected piece
is one lily. Its long axis becomes +Z, the narrow end (where it hangs on its stalk) the foot at the pivot, 10 cm long.
Ramp 0.97 everywhere. The source file is only read.

Run:
  blender -b --factory-startup -P glasurbluete_kelch.py -- <source fbx> <basecolor png> <output folder>
Writes SM_Glasurbluete_Kelch.fbx and a preview Glasurbluete_kelch.png.
"""
import bmesh
import bpy
import math
import numpy as np
import os
import sys
from mathutils import Matrix, Vector

args = sys.argv[sys.argv.index("--") + 1:]
SOURCE, PICTURE, OUT = args[0], args[1], args[2]
SIZE = 0.10
os.makedirs(OUT, exist_ok=True)


def log(text):
    print("KELCH " + text, flush=True)


bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SOURCE)
model = [o for o in bpy.context.scene.objects if o.type == "MESH"][0]
bpy.context.view_layer.objects.active = model
model.select_set(True)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
mesh = model.data

image = bpy.data.images.load(PICTURE)
w, h = image.size
pixels = np.array(image.pixels[:]).reshape(h, w, image.channels)
uv = mesh.uv_layers.active.data

# Pink of the petals. The pale pink marks where the blossoms are; the lily itself is everything round the biggest heap of it
# (its petals, the inside of its trumpet, its stamens), up to where its stalk leaves it
centres, pale, loose, olive = [], [], [], []
for poly in mesh.polygons:
    u = sum(uv[i].uv.x for i in poly.loop_indices) / len(poly.loop_indices)
    v = sum(uv[i].uv.y for i in poly.loop_indices) / len(poly.loop_indices)
    px = pixels[min(int((v % 1.0) * h), h - 1), min(int((u % 1.0) * w), w - 1)]
    r, g, b = px[0], px[1], px[2]
    centres.append(poly.center[:])
    pale.append(r > 0.5 and r - g > 0.06 and b > g * 0.9 and b > 0.3)
    loose.append(r > 0.4 and r - g > 0.04)
    olive.append(g >= b * 1.25 and not (r - g > 0.1))
centres = np.array(centres)
pale = np.array(pale)
loose = np.array(loose)
olive = np.array(olive)
seeds = centres[pale]
log("pale faces %d" % len(seeds))
# Two-means on the pale faces: the two open lilies
rng = np.random.default_rng(3)
middles = seeds[rng.choice(len(seeds), 2, replace=False)]
for _ in range(30):
    near = np.argmin(((seeds[:, None, :] - middles[None]) ** 2).sum(-1), axis=1)
    middles = np.array([seeds[near == k].mean(axis=0) if (near == k).any() else middles[k] for k in range(2)])
counts = [int((near == k).sum()) for k in range(2)]
pick = int(np.argmax(counts))
middle = middles[pick]
mine = seeds[near == pick]
reach = np.percentile(np.linalg.norm(mine - middle, axis=1), 92) * 1.15
log("lily at %s, reach %.3f, counts %s" % (middle, reach, counts))
wanted = set(int(i) for i in np.nonzero(loose & (np.linalg.norm(centres - middle, axis=1) < reach))[0])
bm = bmesh.new()
bm.from_mesh(mesh)
bm.faces.ensure_lookup_table()
origin = bm.faces.layers.int.new("Herkunft")
for face in bm.faces:
    face[origin] = face.index
bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.index not in wanted], context="FACES")
bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.004)
seen, groups = set(), []
for start in bm.faces:
    if start in seen:
        continue
    group, stack = [], [start]
    seen.add(start)
    while stack:
        face = stack.pop()
        group.append(face)
        for edge in face.edges:
            for other in edge.link_faces:
                if other not in seen:
                    seen.add(other)
                    stack.append(other)
    groups.append(group)
groups.sort(key=len, reverse=True)
log("pieces " + ", ".join(str(len(g)) for g in groups[:6]))
# Keep every piece of some size: petals may hang on by little
wanted = set(face[origin] for group in groups if len(group) > 60 for face in group)
chosen = np.array(sorted(wanted))
stalk = centres[chosen][olive[chosen]]
petals = centres[chosen][pale[chosen]]
log("stalk faces %d, petal faces %d" % (len(stalk), len(petals)))
bm.free()

bm = bmesh.new()
bm.from_mesh(mesh)
bm.faces.ensure_lookup_table()
bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.index not in wanted], context="FACES")
bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
points = np.array([v.co[:] for v in bm.verts])
# The trumpet's axis: from where its stalk holds it to the middle of its petals
axis = Vector(petals.mean(axis=0) - (stalk.mean(axis=0) if len(stalk) else points.mean(axis=0))).normalized()
along = points @ np.array(axis[:])
low, high = along.min(), along.max()
foot = Vector(points[np.argmin(along)])
foot = foot - axis * 0.0
centre_line = points.mean(axis=0)
foot = Vector(centre_line) + axis * (low - float(np.dot(centre_line, np.array(axis[:]))))
turn = axis.rotation_difference(Vector((0, 0, 1))).to_matrix().to_4x4()
scale = SIZE / max(high - low, 1e-6)
for v in bm.verts:
    v.co = (turn @ (v.co - foot)) * scale
bm.normal_update()
mesh_out = bpy.data.meshes.new("SM_Glasurbluete_Kelch")
bm.to_mesh(mesh_out)
bm.free()
for material in mesh.materials:
    mesh_out.materials.append(material)
cup = bpy.data.objects.new(mesh_out.name, mesh_out)
bpy.context.scene.collection.objects.link(cup)
bpy.data.objects.remove(model)
colours = mesh_out.color_attributes.new("Col", "BYTE_COLOR", "CORNER")
ramp_uv = mesh_out.uv_layers.new(name="Verlauf")
for loop in mesh_out.loops:
    colours.data[loop.index].color = (0.97, 0.97, 0.97, 1.0)
    ramp_uv.data[loop.index].uv = (0.97, 0.97)
log("%s: %d faces" % (cup.name, len(mesh_out.polygons)))

scene = bpy.context.scene
cup.scale = (8.0, 8.0, 8.0)
cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
scene.collection.objects.link(cam)
cam.location = (1.6, -1.6, 0.6)
cam.rotation_euler = (math.radians(80), 0, math.radians(45))
cam.data.type = "ORTHO"
cam.data.ortho_scale = 1.3
scene.camera = cam
scene.render.engine = "BLENDER_WORKBENCH"
scene.display.shading.color_type = "TEXTURE"
scene.render.resolution_x, scene.render.resolution_y = 600, 600
scene.render.filepath = os.path.join(OUT, "Glasurbluete_kelch.png")
bpy.ops.render.render(write_still=True)
cup.scale = (1.0, 1.0, 1.0)

bpy.ops.object.select_all(action="DESELECT")
cup.select_set(True)
path = os.path.join(OUT, cup.name + ".fbx")
bpy.ops.export_scene.fbx(filepath=path, use_selection=True, apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL",
                         mesh_smooth_type="FACE", colors_type="LINEAR", path_mode="COPY", embed_textures=False, add_leaf_bones=False)
log("exported " + path)
