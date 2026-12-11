"""11.12.2026 (Boris: "Verbessere auf jeden Fall Attacken optisch"): the shapes that break out of the ground in a strike
(AVaelGroundStrike), instead of the engine cone.

    SM_Vael_Felsdorn     a jagged rock spike: uneven faces, a broken, slightly bent tip
    SM_Vael_Kristalldorn a crystal: six-sided prism with a pointed, slanted tip and a few small side crystals

Both like the engine cone: 100 high, pivot in the middle (z -50..50), about 50 radius at the foot, so the strike code
scales them the same. Written to Vael_Quellen/Effekte/Dorne/*.fbx.
    blender -b --factory-startup -P vael_effekt_dorne.py
"""
import math
import os
import random

import bpy
import bmesh
from mathutils import Matrix, Vector

OUT = "C:/Projekte/Vael_Quellen/Effekte/Dorne"
rng = random.Random(1211)


def clear():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    for m in list(bpy.data.meshes):
        bpy.data.meshes.remove(m)


def export(name, obj):
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    obj.name = name
    # built in cm, Blender works in metres
    obj.scale = (0.01, 0.01, 0.01)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=True, axis_forward="-Y", axis_up="Z",
                             apply_scale_options="FBX_SCALE_UNITS", mesh_smooth_type="FACE", add_leaf_bones=False)


def felsdorn():
    bm = bmesh.new()
    rings, sides = 7, 9
    verts = []
    bend = Vector((rng.uniform(-6, 6), rng.uniform(-6, 6), 0))
    for r in range(rings):
        t = r / (rings - 1)
        radius = 50.0 * (1.0 - t) ** 1.15 + 2.0
        ring = []
        for s in range(sides):
            a = 2 * math.pi * s / sides + rng.uniform(-0.18, 0.18)
            rr = radius * rng.uniform(0.72, 1.12)
            p = Vector((math.cos(a) * rr, math.sin(a) * rr, -50.0 + 100.0 * t * rng.uniform(0.97, 1.0))) + bend * t * t
            ring.append(bm.verts.new(p))
        verts.append(ring)
    tip = bm.verts.new(Vector((rng.uniform(-4, 4), rng.uniform(-4, 4), 50.0)) + bend)
    for r in range(rings - 1):
        for s in range(sides):
            a, b = verts[r][s], verts[r][(s + 1) % sides]
            c, d = verts[r + 1][(s + 1) % sides], verts[r + 1][s]
            bm.faces.new((a, b, c, d))
    for s in range(sides):
        bm.faces.new((verts[-1][s], verts[-1][(s + 1) % sides], tip))
    bm.faces.new(list(reversed(verts[0])))
    # break the quads into facets so the light catches like on split rock
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    for v in bm.verts:
        if -49 < v.co.z < 49:
            v.co += Vector((rng.uniform(-2.5, 2.5), rng.uniform(-2.5, 2.5), rng.uniform(-2, 2)))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new("Felsdorn")
    bm.to_mesh(me)
    obj = bpy.data.objects.new("Felsdorn", me)
    bpy.context.collection.objects.link(obj)
    return obj


def prism(bm, base, axis, length, radius, tip_len, sides=6, twist=0.0):
    axis = axis.normalized()
    side = axis.orthogonal().normalized()
    up = axis.cross(side)
    low, high = [], []
    for s in range(sides):
        a = 2 * math.pi * s / sides + twist
        off = (side * math.cos(a) + up * math.sin(a)) * radius * rng.uniform(0.9, 1.05)
        low.append(bm.verts.new(base + off))
        high.append(bm.verts.new(base + axis * length * rng.uniform(0.95, 1.0) + off * 0.88))
    tip = bm.verts.new(base + axis * (length + tip_len) + side * radius * 0.2)
    for s in range(sides):
        n = (s + 1) % sides
        bm.faces.new((low[s], low[n], high[n], high[s]))
        bm.faces.new((high[s], high[n], tip))
    bm.faces.new(list(reversed(low)))


def kristalldorn():
    bm = bmesh.new()
    prism(bm, Vector((0, 0, -50)), Vector((0.04, 0.02, 1)), 62.0, 30.0, 38.0, twist=0.3)
    for k in range(4):
        a = 2 * math.pi * k / 4 + rng.uniform(-0.4, 0.4)
        out = Vector((math.cos(a), math.sin(a), 0))
        prism(bm, Vector((0, 0, -50)) + out * 26.0, (out * 0.55 + Vector((0, 0, 1))), rng.uniform(18, 30), rng.uniform(9, 14),
              rng.uniform(10, 16), twist=a)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new("Kristalldorn")
    bm.to_mesh(me)
    obj = bpy.data.objects.new("Kristalldorn", me)
    bpy.context.collection.objects.link(obj)
    return obj


clear()
export("SM_Vael_Felsdorn", felsdorn())
clear()
export("SM_Vael_Kristalldorn", kristalldorn())
print("DORNE FERTIG")
