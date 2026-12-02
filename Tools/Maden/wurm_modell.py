# Ein Strang der Madenmasse (Nachtziel 02.12.2026, Boris' Vorlage: Gewimmel aus dunklen Würmern, das einen Körper ganz
# einhüllt und fließt). 30 cm lang entlang +X, leicht S-förmig, beide Enden spitz, flache Ringe; Ursprung in der Mitte.
# Vertex-Farbe R = Lage entlang des Strangs (0..1) für das Winden im Material, G = 1 an den Spitzen (die glühen rot).
#
#   blender -b --factory-startup -P Tools/Maden/wurm_modell.py -- <ausgabe.fbx>

import math
import sys

import bmesh
import bpy
from mathutils import Vector

out = sys.argv[sys.argv.index("--") + 1]
bpy.ops.wm.read_factory_settings(use_empty=True)

LENGTH = 0.30
SEG_U = 40
SEG_V = 8
bm = bmesh.new()
colour = bm.loops.layers.color.new("Lage")


def centre(u):
    x = (u - 0.5) * LENGTH
    y = 0.018 * math.sin(u * 2.0 * math.pi)
    z = 0.006 * math.sin(u * 3.0 * math.pi + 0.7)
    return Vector((x, y, z))


def radius(u):
    taper = math.sin(math.pi * min(max(u, 0.0), 1.0)) ** 0.6
    rings = 1.0 + 0.07 * math.cos(u * 34 * math.pi)
    return max(0.0085 * taper * rings, 0.0005)


grid = []
for i in range(SEG_U + 1):
    u = i / SEG_U
    c = centre(u)
    t = (centre(min(u + 0.01, 1)) - centre(max(u - 0.01, 0))).normalized()
    n = t.cross(Vector((0, 0, 1))).normalized()
    b = t.cross(n).normalized()
    grid.append([bm.verts.new(c + (n * math.cos(2 * math.pi * j / SEG_V) + b * math.sin(2 * math.pi * j / SEG_V)) * radius(u))
                 for j in range(SEG_V)])
for i in range(SEG_U):
    for j in range(SEG_V):
        f = bm.faces.new((grid[i][j], grid[i][(j + 1) % SEG_V], grid[i + 1][(j + 1) % SEG_V], grid[i + 1][j]))
        for loop in f.loops:
            u = loop.vert.co.x / LENGTH + 0.5
            tip = max(0.0, 1.0 - min(u, 1.0 - u) / 0.12)
            loop[colour] = (u, tip, 0.0, 1.0)
for idx in (0, SEG_U):
    f = bm.faces.new(grid[idx] if idx == 0 else list(reversed(grid[idx])))
    for loop in f.loops:
        loop[colour] = (0.0 if idx == 0 else 1.0, 1.0, 0.0, 1.0)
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
print("[Wurm] exportiert", out, len(me.polygons), "Flächen")
