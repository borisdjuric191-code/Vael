# Der abgetrennte Kopf einer Schürfameise für das Madennest (Nachtziel 02.12.2026): aus dem Ameisenmodell
# (Vael_Quellen/Schuerfameise/03_blender/Schuerfameise.blend) bleiben nur die Flächen, deren Punkte vor allem an Kopf,
# Zangen und Fühlern hängen. Der Ursprung liegt am Halsstumpf, die Zangen zeigen nach +X. Gleiche UVs wie die Ameise,
# darum trägt er im Spiel ihr Material.
#
#   blender -b <Schuerfameise.blend> -P Tools/Maden/ameisenkopf.py -- <ausgabe.fbx>

import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

out = sys.argv[sys.argv.index("--") + 1]
obj = next(o for o in bpy.data.objects if o.type == "MESH")
for o in list(bpy.data.objects):
    if o is not obj:
        bpy.data.objects.remove(o, do_unlink=True)
obj.modifiers.clear()
obj.parent = None
me = obj.data
head_groups = {g.index for g in obj.vertex_groups if g.name in ("head", "mandible_L", "mandible_R") or g.name.startswith("antenna")}
body_index = next((g.index for g in obj.vertex_groups if g.name == "body"), -1)

keep = set()
for v in me.vertices:
    best, weight = None, 0.0
    for g in v.groups:
        if g.weight > weight:
            best, weight = g.group, g.weight
    if best in head_groups:
        keep.add(v.index)

bm = bmesh.new()
bm.from_mesh(me)
bm.verts.ensure_lookup_table()
doomed = [f for f in bm.faces if not all(v.index in keep for v in f.verts)]
bmesh.ops.delete(bm, geom=doomed, context="FACES")
loose = [v for v in bm.verts if not v.link_faces]
bmesh.ops.delete(bm, geom=loose, context="VERTS")
bm.to_mesh(me)
bm.free()

# Where is the head? Its centre against the rest of the body tells the forward axis; the neck is the edge nearest the body
pts = [obj.matrix_world @ v.co for v in me.vertices]
centre = sum(pts, Vector()) / len(pts)
print("[Kopf] Punkte", len(pts), "Mitte", tuple(round(c, 3) for c in centre))
mw = obj.matrix_world.copy()
me.transform(mw)
obj.matrix_world = Matrix.Identity(4)
# forward: along the long axis of the ant (Y in the blend); the head lies at the sign of its centre
forward = Vector((0.0, 1.0 if centre.y > 0 else -1.0, 0.0))
back_most = min(v.co.dot(forward) for v in me.vertices)
neck = Vector((centre.x, 0.0, centre.z)) + forward * back_most
neck.y = back_most * forward.y
me.transform(Matrix.Translation(-neck))
# turn the forward axis to +X
angle = Vector((forward.x, forward.y)).angle_signed(Vector((1.0, 0.0)))
me.transform(Matrix.Rotation(-angle, 4, "Z"))
for p in me.polygons:
    p.use_smooth = True
bpy.context.view_layer.objects.active = obj
obj.select_set(True)
obj.name = obj.data.name = "SM_Ameisenkopf"
dims = obj.dimensions
print("[Kopf] Maße", tuple(round(d, 3) for d in dims), "Flächen", len(me.polygons))
bpy.ops.export_scene.fbx(filepath=out, use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                         apply_scale_options="FBX_SCALE_ALL", bake_anim=False, mesh_smooth_type="FACE", use_armature_deform_only=True)
print("[Kopf] exportiert", out)
