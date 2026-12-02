# Eine Made für den Eisenschlund (Maden-System, Docs/Eisenschlund_Erze_Pflanzen_Wesen.md: "kleines Madenmodell, selbst in
# Blender gebaut, kostet keine Credits"). Gegliederter, leicht gekrümmter Leib aus 9 Ringen, vorn ein dunkler Kopf mit
# Mundhaken, hinten spitz. 10 cm lang entlang +X (das Spiel skaliert sie auf 2-4 cm), Ursprung in der Mitte der Unterseite.
# Zwei Material-Slots: "Made" (Leib) und "Kopf". Vertex-Farbe R = Lage entlang des Leibs (0 hinten, 1 vorn) für das
# Schlängeln im Material.
#
#   blender -b --factory-startup -P Tools/Maden/made_modell.py -- <ausgabe.fbx>

import math
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

out = sys.argv[sys.argv.index("--") + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)

LENGTH = 0.10
RINGS = 9
bm = bmesh.new()
colour = bm.loops.layers.color.new("Lage")
mats = {"Made": 0, "Kopf": 1}

# A tube along X with a radius profile: thin tail, fat middle, a little neck behind the head; each ring bulges
SEG_U = 72      # along the body
SEG_V = 14      # around
def radius(u):
    body = math.sin(math.pi * min(max(u, 0.0), 1.0) ** 0.85) * 0.013
    ring = 1.0 + 0.09 * math.cos(u * RINGS * 2 * math.pi)
    neck = 1.0 - 0.25 * math.exp(-((u - 0.9) / 0.03) ** 2)
    return max(body * ring * neck, 0.0008)

def centre(u):
    # gently curled like a C and lifted at the head
    x = (u - 0.5) * LENGTH
    z = 0.012 + 0.006 * math.sin(math.pi * u) + 0.004 * max(u - 0.8, 0) / 0.2
    y = 0.008 * math.sin(math.pi * (u - 0.5))
    return Vector((x, y, z))

grid = []
for i in range(SEG_U + 1):
    u = i / SEG_U
    c = centre(u)
    t = (centre(min(u + 0.01, 1)) - centre(max(u - 0.01, 0))).normalized()
    n = t.cross(Vector((0, 0, 1))).normalized()
    b = t.cross(n).normalized()
    r = radius(u)
    row = []
    for j in range(SEG_V):
        a = 2 * math.pi * j / SEG_V
        flat = 0.8 if math.sin(a) < 0 else 1.0       # a flatter belly
        row.append(bm.verts.new(c + (n * math.cos(a) + b * math.sin(a) * flat) * r))
    grid.append(row)
for i in range(SEG_U):
    for j in range(SEG_V):
        f = bm.faces.new((grid[i][j], grid[i][(j + 1) % SEG_V], grid[i + 1][(j + 1) % SEG_V], grid[i + 1][j]))
        u = (i + 0.5) / SEG_U
        f.material_index = mats["Kopf"] if u > 0.93 else mats["Made"]
        for loop in f.loops:
            lu = (loop.vert.co.x / LENGTH) + 0.5
            loop[colour] = (lu, 0.0, 0.0, 1.0)
# caps
for i, idx in ((0, 0), (SEG_U, SEG_U)):
    f = bm.faces.new(grid[idx] if i == 0 else list(reversed(grid[idx])))
    f.material_index = mats["Made"] if i == 0 else mats["Kopf"]
    for loop in f.loops:
        loop[colour] = (0.0 if i == 0 else 1.0, 0.0, 0.0, 1.0)
bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])

me = bpy.data.meshes.new("SM_Made")
bm.to_mesh(me)
bm.free()
for p in me.polygons:
    p.use_smooth = True
obj = bpy.data.objects.new("SM_Made", me)
bpy.context.scene.collection.objects.link(obj)
for name in ("M_Made", "M_Made_Kopf"):
    me.materials.append(bpy.data.materials.new(name))
# UVs: u along the body, v around (for the shine and the rings in the material)
uv = me.uv_layers.new(name="UV")
for loop in me.loops:
    co = me.vertices[loop.vertex_index].co
    uv.data[loop.index].uv = (co.x / LENGTH + 0.5, math.atan2(co.z - 0.012, co.y) / (2 * math.pi) + 0.5)

bpy.context.view_layer.objects.active = obj
obj.select_set(True)
bpy.ops.export_scene.fbx(filepath=out, use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                         apply_scale_options="FBX_SCALE_ALL", bake_anim=False, mesh_smooth_type="FACE")
print("[Made] exportiert", out, len(me.polygons), "Flächen")
