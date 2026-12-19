"""
Bluetenstaubdrache (Boris 2026-12-19: a collar, wings and braids of petals): cuts one long petal out of the chalice made by
glasurbluete_kelch.py. The petals stand out of the trumpet round its axis (+Z); far from the axis the faces fall in six
sectors, one per petal. The fullest sector beyond the trumpet is the petal; its root goes to the pivot, its tip on +Z, 10 long,
its face looking -X. The source file is only read.

Run:
  blender -b --factory-startup -P glasurbluete_blatt.py -- <chalice fbx> <output folder>
"""
import bmesh, bpy, math, os, sys
import numpy as np
from mathutils import Vector, Matrix

args = sys.argv[sys.argv.index("--") + 1:]
SOURCE, OUT, PICTURE = args[0], args[1], args[2]
SIZE = 0.10
os.makedirs(OUT, exist_ok=True)


def log(text):
    print("BLATT " + text, flush=True)


bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SOURCE)
model = [o for o in bpy.context.scene.objects if o.type == "MESH"][0]
bpy.context.view_layer.objects.active = model
model.select_set(True)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
mesh = model.data
centres = np.array([p.center[:] for p in mesh.polygons])
radial = np.linalg.norm(centres[:, :2], axis=1)
reach = radial.max()
angle = np.arctan2(centres[:, 1], centres[:, 0])
far = radial > reach * 0.45
bins = 72
hist, _ = np.histogram(angle[far], bins=bins, range=(-math.pi, math.pi))
smooth = np.convolve(np.concatenate([hist[-3:], hist, hist[:3]]), np.ones(7) / 7, mode="valid")
peak = (np.argmax(smooth) + 0.5) / bins * 2 * math.pi - math.pi
log("reach %.4f, peak %.1f deg, hist max %d" % (reach, math.degrees(peak), hist.max()))
off = np.abs((angle - peak + math.pi) % (2 * math.pi) - math.pi)
keep = (off < math.radians(30)) & (radial > reach * 0.15)

bm = bmesh.new()
bm.from_mesh(mesh)
bm.faces.ensure_lookup_table()
bmesh.ops.delete(bm, geom=[f for f in bm.faces if not keep[f.index]], context="FACES")
# The model is split along its picture: weld it (only to find what hangs together; the picture keeps its seams afterwards)
bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=reach * 0.006)
# Largest connected piece only
seen, best = set(), []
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
    if len(group) > len(best):
        best = group
best = set(best)
bmesh.ops.delete(bm, geom=[f for f in bm.faces if f not in best], context="FACES")
bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
points = np.array([v.co[:] for v in bm.verts])
# The cut petal is curled and torn at its edges: a clean petal is built instead, and only the picture of the cut one's middle is
# laid on it (where along it the faces sit: between 30 and 75 per cent of its reach)
uv_layer = bm.loops.layers.uv.active
coords = []
for f in bm.faces:
    r = math.hypot(f.calc_center_median().x, f.calc_center_median().y) / reach
    if 0.45 < r < 0.85:
        for loop in f.loops:
            coords.append(loop[uv_layer].uv[:])
coords = np.array(coords)
image = bpy.data.images.load(PICTURE)
w, h = image.size
pixels = np.array(image.pixels[:]).reshape(h, w, image.channels)


def pinkness(uv):
    x, y = int((uv[0] % 1.0) * w), int((uv[1] % 1.0) * h)
    patch = pixels[max(y - 6, 0):y + 7, max(x - 6, 0):x + 7, :3].reshape(-1, 3)
    r, g, b = patch[:, 0], patch[:, 1], patch[:, 2]
    # pale pink and even: high red over green, light, little spread
    return float(np.mean(r - g) * 2.0 + np.mean(r) - np.std(r) * 4.0)


scores = [pinkness(c) for c in coords[::3]]
middle = coords[::3][int(np.argmax(scores))]
half = np.array([0.012, 0.012])
log("picture patch at %s, half %s, from %d corners" % (middle, half, len(coords)))
bm.free()

ACROSS, ALONG = 10, 16
bm = bmesh.new()
uv_new = bm.loops.layers.uv.new("UVMap")
for side in (0, 1):
    grid = []
    for j in range(ALONG + 1):
        t = j / ALONG
        width = 0.4 * math.pow(max(t, 1e-3), 0.55) * math.pow(max(1.0 - math.pow(t, 1.8), 0.0), 0.7) + 0.02
        row = []
        for i in range(ACROSS + 1):
            u = i / ACROSS * 2.0 - 1.0
            # cupped across (the edges come forward, to -X), bending back towards the tip; the back a hair behind the face
            x = -0.12 * u * u * (0.3 + t) + 0.18 * t * t + side * 0.004
            row.append(bm.verts.new((x * SIZE, u * width * SIZE, t * SIZE)))
        grid.append(row)
    for j in range(ALONG):
        for i in range(ACROSS):
            quad = [grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i]]
            corners = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]
            if side == 0:
                quad, corners = quad[::-1], corners[::-1]
            face = bm.faces.new(quad)
            for loop, (ii, jj) in zip(face.loops, corners):
                loop[uv_new].uv = (middle[0] + (ii / ACROSS * 2 - 1) * half[0], middle[1] + (jj / ALONG * 2 - 1) * half[1])
bm.normal_update()
out = bpy.data.meshes.new("SM_Glasurbluete_Blatt")
bm.to_mesh(out)
bm.free()
for material in mesh.materials:
    out.materials.append(material)
petal = bpy.data.objects.new(out.name, out)
bpy.context.scene.collection.objects.link(petal)
bpy.data.objects.remove(model)
colours = out.color_attributes.new("Col", "BYTE_COLOR", "CORNER")
for loop in out.loops:
    colours.data[loop.index].color = (0.97, 0.97, 0.97, 1.0)
for poly in out.polygons:
    poly.use_smooth = True
log("%s: %d faces" % (petal.name, len(out.polygons)))

scene = bpy.context.scene
petal.scale = (8.0, 8.0, 8.0)
cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
scene.collection.objects.link(cam)
cam.location = (-2.0, 0.0, 0.4)
cam.rotation_euler = (math.radians(90), 0, math.radians(-90))
cam.data.type = "ORTHO"
cam.data.ortho_scale = 1.2
scene.camera = cam
scene.render.engine = "BLENDER_WORKBENCH"
scene.display.shading.color_type = "TEXTURE"
scene.render.resolution_x, scene.render.resolution_y = 500, 500
scene.render.filepath = os.path.join(OUT, "Glasurbluete_blatt.png")
bpy.ops.render.render(write_still=True)
petal.scale = (1.0, 1.0, 1.0)
bpy.ops.object.select_all(action="DESELECT")
petal.select_set(True)
path = os.path.join(OUT, petal.name + ".fbx")
bpy.ops.export_scene.fbx(filepath=path, use_selection=True, apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL",
                         mesh_smooth_type="FACE", colors_type="LINEAR", path_mode="COPY", embed_textures=False, add_leaf_bones=False)
log("exported " + path)
