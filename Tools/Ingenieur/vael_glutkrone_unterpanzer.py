"""
Glutkrone: the inner hull under the chest (2026-12-11, Boris: "eine Schulter ist noch offen, man kann durch die Schulter in den
Boden hineinschauen").

The Tripo chest of the Glutkrone is a set of loose shells; under the left shoulder they leave a gap, and with the MetaHuman
hidden under the armour one looks through it onto the ground. This puts a dark closed hull inside the chest (a torso and two
shoulder balls), weighted like the shell around it and textured with the darkest spot of the armour's colour map, into
SKM_Ing_GK_Brust.fbx. The original stays as SKM_Ing_GK_Brust_ohne_Unterpanzer.fbx; run this again after vael_aschenjaeger_rig.py
RIG_PROFILE=GK (it always starts from that original if it is there).

  blender -b --factory-startup -P vael_glutkrone_unterpanzer.py
Then Tools/Ingenieur/unreal_glutkrone_brust_import.py.
"""
import bpy, bmesh, os, shutil
import numpy as np
from mathutils import Vector, Matrix

RIG = "C:/Projekte/Vael_Quellen/Ingenieur/Glutkrone/05_rig"
SRC = os.path.join(RIG, "SKM_Ing_GK_Brust.fbx")
ORIGINAL = os.path.join(RIG, "SKM_Ing_GK_Brust_ohne_Unterpanzer.fbx")
TEX = os.path.join(RIG, "Texturen", "T_Ing_GK_Farbe.png")
# (centre, radii) in the armour's metres (+X his left, +Y his back, +Z up), kept inside the shells
HULLS = [
    ((0.0, 0.01, 1.36), (0.23, 0.16, 0.30)),
    ((0.27, 0.03, 1.53), (0.12, 0.12, 0.11)),
    ((-0.27, 0.03, 1.53), (0.12, 0.12, 0.11)),
]


def log(t):
    print("UNTERPANZER " + t)


if not os.path.exists(ORIGINAL):
    shutil.copyfile(SRC, ORIGINAL)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=ORIGINAL)
rig = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]
shell = [o for o in bpy.data.objects if o.type == "MESH"][0]
log("shell %s, %d verts, scale %s" % (shell.name, len(shell.data.vertices), tuple(shell.matrix_world.to_scale())))

# the darkest spot of the colour map, for the hull's UVs
img = bpy.data.images.load(TEX)
w, h = img.size
px = np.empty(w * h * 4, dtype=np.float32)
img.pixels.foreach_get(px)
px = px.reshape(h, w, 4)
lum = px[..., :3].mean(axis=2)
# a dark spot that is dark around it too (not a single crack)
k = 9
pad = np.pad(lum, k, mode="edge")
blur = sum(pad[k + dy:k + dy + h, k + dx:k + dx + w] for dy in range(-k, k + 1, 3) for dx in range(-k, k + 1, 3))
y, x = np.unravel_index(np.argmin(blur), blur.shape)
dark_uv = ((x + 0.5) / w, (y + 0.5) / h)
log("dark uv %s, value %.3f" % (dark_uv, float(lum[y, x])))

# the hull in world metres, then into the shell's own space
inv = shell.matrix_world.inverted()
bm = bmesh.new()
for centre, radii in HULLS:
    ret = bmesh.ops.create_uvsphere(bm, u_segments=24, v_segments=14, radius=1.0)
    m = Matrix.Translation(Vector(centre)) @ Matrix.Diagonal((radii[0], radii[1], radii[2], 1.0))
    bmesh.ops.transform(bm, matrix=inv @ m, verts=ret["verts"])
hull_mesh = bpy.data.meshes.new("Unterpanzer")
bm.to_mesh(hull_mesh)
bm.free()
hull = bpy.data.objects.new("Unterpanzer", hull_mesh)
bpy.context.scene.collection.objects.link(hull)
hull.matrix_world = shell.matrix_world.copy()
uv = hull_mesh.uv_layers.new(name=shell.data.uv_layers[0].name if shell.data.uv_layers else "UVMap")
for d in uv.data:
    d.uv = dark_uv
for poly in hull_mesh.polygons:
    poly.use_smooth = True
if shell.data.materials:
    hull_mesh.materials.append(shell.data.materials[0])

# weights like the shell around it
for g in shell.vertex_groups:
    hull.vertex_groups.new(name=g.name)
bpy.context.view_layer.objects.active = hull
dt = hull.modifiers.new("Gewichte", "DATA_TRANSFER")
dt.object = shell
dt.use_vert_data = True
dt.data_types_verts = {"VGROUP_WEIGHTS"}
dt.vert_mapping = "POLYINTERP_NEAREST"
dt.layers_vgroup_select_src = "ALL"
dt.layers_vgroup_select_dst = "NAME"
bpy.ops.object.modifier_apply(modifier="Gewichte")
log("hull %d verts, %d groups" % (len(hull_mesh.vertices), len(hull.vertex_groups)))

# into the shell, one mesh again
bpy.ops.object.select_all(action="DESELECT")
hull.select_set(True)
shell.select_set(True)
bpy.context.view_layer.objects.active = shell
bpy.ops.object.join()
bpy.ops.object.select_all(action="DESELECT")
rig.select_set(True)
shell.select_set(True)
bpy.context.view_layer.objects.active = rig
bpy.ops.export_scene.fbx(filepath=SRC, use_selection=True, object_types={"ARMATURE", "MESH"},
                         apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL", add_leaf_bones=False, bake_anim=False,
                         use_armature_deform_only=False, mesh_smooth_type="FACE", path_mode="STRIP", armature_nodetype="NULL")
log("written %s, %d verts" % (SRC, len(shell.data.vertices)))
