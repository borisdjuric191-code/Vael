"""11.12.2026 (Boris: "Verbessere auf jeden Fall Attacken optisch, egal welche Klasse"): arrow and crossbow bolt of the engineer,
instead of the stretched engine sphere (AVaelEngineerShot).

    SM_Vael_Pfeil   ash shaft, leaf-shaped iron head, three feather vanes, a whipped binding behind the head
    SM_Vael_Bolzen  shorter and thicker, a square-pointed head, two stiff leather vanes

Along +X, tip at x = +60, tail at x = -40 (100 long), so the shot scales them by its size as before.
Material slots: 0 wood, 1 iron (special ammo tints it), 2 vanes. Written to Vael_Quellen/Effekte/Geschosse/*.fbx.
    blender -b --factory-startup -P vael_geschosse_ingenieur.py
"""
import math
import os

import bpy
import bmesh
from mathutils import Vector

OUT = "C:/Projekte/Vael_Quellen/Effekte/Geschosse"


def clear():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    for m in list(bpy.data.meshes):
        bpy.data.meshes.remove(m)
    for m in list(bpy.data.materials):
        bpy.data.materials.remove(m)


def ring_tube(bm, x0, x1, r0, r1, sides, mat):
    a, b = [], []
    for s in range(sides):
        t = 2 * math.pi * s / sides
        a.append(bm.verts.new((x0, math.cos(t) * r0, math.sin(t) * r0)))
        b.append(bm.verts.new((x1, math.cos(t) * r1, math.sin(t) * r1)))
    for s in range(sides):
        n = (s + 1) % sides
        f = bm.faces.new((a[s], a[n], b[n], b[s]))
        f.material_index = mat
    return a, b


def cap(bm, ring, x, mat, point=None):
    if point is None:
        f = bm.faces.new(list(reversed(ring)))
        f.material_index = mat
        return
    tip = bm.verts.new(point)
    for s in range(len(ring)):
        f = bm.faces.new((ring[s], ring[(s + 1) % len(ring)], tip))
        f.material_index = mat


def vane(bm, x_back, x_front, height, angle, mat, thick=0.15, curve=0.0):
    # a thin blade standing out from the shaft, back edge high, front running into the shaft
    d = Vector((0, math.cos(angle), math.sin(angle)))
    side = Vector((0, -math.sin(angle), math.cos(angle))) * thick
    root = 0.9
    pts = [Vector((x_back, 0, 0)) + d * root, Vector((x_back + 1.5, 0, 0)) + d * (root + height),
           Vector((x_back + (x_front - x_back) * 0.55, 0, 0)) + d * (root + height * (0.8 + curve)), Vector((x_front, 0, 0)) + d * root]
    a = [bm.verts.new(p + side) for p in pts]
    b = [bm.verts.new(p - side) for p in pts]
    for f in (bm.faces.new(a), bm.faces.new(list(reversed(b)))):
        f.material_index = mat
    for i in range(len(pts) - 1):
        f = bm.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
        f.material_index = mat


def make(name, build):
    clear()
    bm = bmesh.new()
    build(bm)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    for slot in ("Holz", "Eisen", "Feder"):
        me.materials.append(bpy.data.materials.new(name + "_" + slot))
    obj = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(obj)
    for p in me.polygons:
        p.use_smooth = False
    obj.scale = (0.01, 0.01, 0.01)
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=True, axis_forward="-Y", axis_up="Z",
                             apply_scale_options="FBX_SCALE_UNITS", mesh_smooth_type="FACE", add_leaf_bones=False)


def pfeil(bm):
    # shaft from the nock to the head
    _, front = ring_tube(bm, -40.0, 44.0, 0.85, 0.8, 8, 0)
    back, _ = ring_tube(bm, -40.0, -39.0, 0.85, 0.85, 8, 0)
    cap(bm, back, -40.0, 0)
    # whipped binding behind the head
    ring_tube(bm, 40.0, 45.0, 1.05, 1.05, 8, 2)
    # leaf head: widens, then runs to a point
    a, b = ring_tube(bm, 44.0, 50.0, 0.9, 2.3, 4, 1)
    cap(bm, b, 50.0, 1, point=(60.0, 0.0, 0.0))
    for k in range(3):
        vane(bm, -37.0, -22.0, 2.8, math.radians(90 + 120 * k), 2, curve=0.1)


def bolzen(bm):
    _, front = ring_tube(bm, -40.0, 40.0, 1.5, 1.4, 8, 0)
    back, _ = ring_tube(bm, -40.0, -39.0, 1.5, 1.5, 8, 0)
    cap(bm, back, -40.0, 0)
    # a heavy square head
    a, b = ring_tube(bm, 38.0, 47.0, 1.9, 2.6, 4, 1)
    cap(bm, b, 47.0, 1, point=(60.0, 0.0, 0.0))
    for k in range(2):
        vane(bm, -38.0, -24.0, 2.6, math.radians(90 + 180 * k), 2, thick=0.3, curve=-0.15)


make("SM_Vael_Pfeil", pfeil)
make("SM_Vael_Bolzen", bolzen)
print("GESCHOSSE FERTIG")
