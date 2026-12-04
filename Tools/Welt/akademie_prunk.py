"""C3 (Nachtziel 04.12.2026): the four Tripo show pieces of the Akademie made game-ready, without a retopo: joined,
decimated to a budget, turned so the long side runs along X (kit rule: front to -Y), scaled to their size in metres,
origin bottom centre, exported with their textures to Vael_Quellen/Akademie_Prunk/<Teil>/export/SM_GA_Prunk_<Teil>.fbx

    blender -b --factory-startup -P Tools/Welt/akademie_prunk.py -- <Teil|alle>
"""
import glob
import math
import os
import sys

import bpy
from mathutils import Matrix, Vector

QUELLE = "C:/Projekte/Vael_Quellen/Akademie_Prunk"
# part: triangles, which measure sets the size (x = width, z = height), metres
TEILE = {
    "Kuppel": dict(dreiecke=60000, mass="x", wert=16.0),
    "Brunnen": dict(dreiecke=50000, mass="x", wert=7.0),
    "Tor": dict(dreiecke=40000, mass="x", wert=8.0),
    "Relikt": dict(dreiecke=20000, mass="z", wert=1.5),
}


def grenzen(obj):
    pts = [obj.matrix_world @ v.co for v in obj.data.vertices]
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    return lo, hi


def teil(name):
    o = TEILE[name]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    fbx = glob.glob(os.path.join(QUELLE, name, "*.fbx"))[0]
    bpy.ops.import_scene.fbx(filepath=fbx)
    meshes = [x for x in bpy.data.objects if x.type == "MESH"]
    for x in bpy.data.objects:
        x.select_set(x in meshes)
    bpy.context.view_layer.objects.active = meshes[0]
    if len(meshes) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    welt = obj.matrix_world.copy()
    obj.parent = None
    obj.matrix_world = welt
    for x in [x for x in bpy.data.objects if x.type != "MESH"]:
        bpy.data.objects.remove(x, do_unlink=True)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    n = sum(len(p.vertices) - 2 for p in obj.data.polygons)
    if n > o["dreiecke"]:
        mod = obj.modifiers.new("Budget", "DECIMATE")
        mod.ratio = o["dreiecke"] / n
        bpy.ops.object.modifier_apply(modifier=mod.name)
    lo, hi = grenzen(obj)
    g = hi - lo
    if g.y > g.x * 1.15:      # long side along X (a gate spans X, faces -Y)
        obj.data.transform(Matrix.Rotation(math.radians(90), 4, "Z"))
    lo, hi = grenzen(obj)
    obj.data.transform(Matrix.Translation(-Vector(((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, lo.z))))
    lo, hi = grenzen(obj)
    g = hi - lo
    s = o["wert"] / (g.x if o["mass"] == "x" else g.z)
    obj.data.transform(Matrix.Scale(s, 4))
    for p in obj.data.polygons:
        p.use_smooth = True
    obj.name = obj.data.name = "SM_GA_Prunk_" + name
    lo, hi = grenzen(obj)
    aus = os.path.join(QUELLE, name, "export")
    os.makedirs(aus, exist_ok=True)
    ziel = os.path.join(aus, "SM_GA_Prunk_%s.fbx" % name)
    bpy.ops.export_scene.fbx(filepath=ziel, use_selection=False, object_types={"MESH"}, apply_unit_scale=True,
                             path_mode="COPY", embed_textures=False, mesh_smooth_type="FACE", axis_forward="-Z", axis_up="Y")
    print("[Prunk] %s: %d -> %d Dreiecke, %.2f x %.2f x %.2f m -> %s" % (
        name, n, sum(len(p.vertices) - 2 for p in obj.data.polygons), *(hi - lo), ziel))


args = sys.argv[sys.argv.index("--") + 1:]
for t in (TEILE if args[0] == "alle" else args):
    teil(t)
