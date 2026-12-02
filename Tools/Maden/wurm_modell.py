# Eine Made der Madenmasse. Boris 02.12.2026: Die Maden sind weiß-gelblich wie die ursprüngliche Made, nur etwas länger
# gezogen und nicht so lang wie die dunklen Würmer davor; viele davon bilden eine einheitliche, flüssige Masse.
# 16 cm lang entlang +X, gegliedert aus 12 Ringen, sanft gebogen, hinten spitz, vorn ein kleiner dunkler Kopf
# (U > 0.93, das Material färbt ihn). Ursprung in der Mitte.
# Vertex-Farbe R = Lage entlang des Leibs (0 hinten .. 1 vorn) für das Schlängeln im Material.
#
#   blender -b --factory-startup -P Tools/Maden/wurm_modell.py -- <ausgabe.fbx> [Segmente längs] [Segmente rundum]

import math
import sys

import bmesh
import bpy
from mathutils import Vector

out = sys.argv[sys.argv.index("--") + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)

LENGTH = 0.16
RINGS = 12
# light enough for thousands of them (Boris 02.12.2026: the body is only single maggots): 24 x 8, two per ring; the
# coarser steps seen from afar are made with "-- <out> <segments along> <around>" (LOD 1: 12 x 6, LOD 2: 6 x 4)
args = sys.argv[sys.argv.index("--") + 1:]
SEG_U = int(args[1]) if len(args) > 1 else 24
SEG_V = int(args[2]) if len(args) > 2 else 8
bm = bmesh.new()
colour = bm.loops.layers.color.new("Lage")


def centre(u):
    # a soft S, so the many maggots of the mass do not lie like sticks
    x = (u - 0.5) * LENGTH
    y = 0.007 * math.sin(u * 2.0 * math.pi)
    z = 0.003 * math.sin(u * math.pi)
    return Vector((x, y, z))


def radius(u):
    # plump like the maggot, but drawn out: thin tail, full body, a little neck behind the head
    body = math.sin(math.pi * min(max(u, 0.0), 1.0) ** 0.8) ** 0.7 * 0.0115
    ring = 1.0 + 0.08 * math.cos(u * RINGS * 2 * math.pi)
    neck = 1.0 - 0.22 * math.exp(-((u - 0.92) / 0.025) ** 2)
    return max(body * ring * neck, 0.0006)


grid = []
for i in range(SEG_U + 1):
    u = i / SEG_U
    c = centre(u)
    t = (centre(min(u + 0.01, 1)) - centre(max(u - 0.01, 0))).normalized()
    n = t.cross(Vector((0, 0, 1))).normalized()
    b = t.cross(n).normalized()
    row = []
    for j in range(SEG_V):
        a = 2 * math.pi * j / SEG_V
        flat = 0.85 if math.sin(a) < 0 else 1.0
        row.append(bm.verts.new(c + (n * math.cos(a) + b * math.sin(a) * flat) * radius(u)))
    grid.append(row)
for i in range(SEG_U):
    for j in range(SEG_V):
        f = bm.faces.new((grid[i][j], grid[i][(j + 1) % SEG_V], grid[i + 1][(j + 1) % SEG_V], grid[i + 1][j]))
        for loop in f.loops:
            loop[colour] = (loop.vert.co.x / LENGTH + 0.5, 0.0, 0.0, 1.0)
for idx in (0, SEG_U):
    f = bm.faces.new(grid[idx] if idx == 0 else list(reversed(grid[idx])))
    for loop in f.loops:
        loop[colour] = (0.0 if idx == 0 else 1.0, 0.0, 0.0, 1.0)
bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])

me = bpy.data.meshes.new("SM_Madenstrang")
bm.to_mesh(me)
bm.free()
for p in me.polygons:
    p.use_smooth = True
obj = bpy.data.objects.new("SM_Madenstrang", me)
bpy.context.scene.collection.objects.link(obj)
me.materials.append(bpy.data.materials.new("M_Madenmasse"))
uv = me.uv_layers.new(name="UV")
for loop in me.loops:
    co = me.vertices[loop.vertex_index].co
    uv.data[loop.index].uv = (co.x / LENGTH + 0.5, 0.5 + math.atan2(co.z, co.y) / (2 * math.pi))
bpy.context.view_layer.objects.active = obj
obj.select_set(True)
bpy.ops.export_scene.fbx(filepath=out, use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                         apply_scale_options="FBX_SCALE_ALL", bake_anim=False, mesh_smooth_type="FACE")
print("[Made lang] exportiert", out, len(me.polygons), "Flächen")
