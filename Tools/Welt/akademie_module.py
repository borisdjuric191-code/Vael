"""Akademie-Module aus der Tripo-Kuppel (Boris 04.12.2026: "Wir zerlegen das"): die volle, unreduzierte Tripo-Kuppel wird
wie in akademie_prunk.py auf 16 m gebracht (Front -Y, Ursprung unten Mitte) und dann mit Schnittebenen in Bausteine
zerlegt. Jeder Baustein bekommt sein eigenes Dreiecksbudget, Ursprung unten Mitte, Front -Y, und dieselbe Textur wie die Kuppel
(in Unreal teilen sich alle das Material von SM_GA_Prunk_Kuppel).

    blender -b --factory-startup -P Tools/Welt/akademie_module.py -- [Name ...]
Ausgabe: Vael_Quellen/Akademie_Prunk/Module/export/SM_GA_PM_<Name>.fbx
"""
import glob
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

QUELLE = "C:/Projekte/Vael_Quellen/Akademie_Prunk"
AUS = os.path.join(QUELLE, "Module", "export")
BREITE = 16.0

# Name: Kasten (x0, x1, y0, y1, z0, z1) in Metern der 16-m-Kuppel, Dreiecke, Zielbreite (None = Maß behalten)
MODULE = {
    # drei Spitzbögen des Arkadengeschosses, 8,8 m -> 8 m (zwei Rasterfelder)
    "Arkade": ((-4.4, 4.4, -8.2, -6.0, -0.1, 5.25), 45000, 8.0),
    # Eckpfeiler des Arkadengeschosses samt Fiale obendrauf
    "Ecke": ((4.4, 8.2, -8.2, -4.4, -0.1, 9.4), 35000, None),
    # Balustrade mit Gesims, 8 m
    "Balustrade": ((-4.0, 4.0, -8.2, -6.8, 4.9, 6.7), 20000, 8.0),
    # eine Fiale allein
    "Fiale": ((6.75, 8.2, -8.2, -6.75, 5.0, 9.4), 8000, None),
    # Fensterachse des Tambours: Spitzbogenfenster mit Pfeilern und Kranzgesims, 3,2 m
    "Prunkfenster": ((-1.6, 1.6, -6.3, -4.6, 6.2, 10.8), 25000, None),
    # die Kuppel allein, ab dem Kranz
    "Kuppel": ((-8.2, 8.2, -8.2, 8.2, 10.85, 22.5), 45000, None),
}


def grenzen(obj):
    pts = [obj.matrix_world @ v.co for v in obj.data.vertices]
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    return lo, hi


def kuppel_laden():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    fbx = glob.glob(os.path.join(QUELLE, "Kuppel", "*.fbx"))[0]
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
    lo, hi = grenzen(obj)
    g = hi - lo
    if g.y > g.x * 1.15:
        obj.data.transform(Matrix.Rotation(math.radians(90), 4, "Z"))
    lo, hi = grenzen(obj)
    obj.data.transform(Matrix.Translation(-Vector(((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, lo.z))))
    lo, hi = grenzen(obj)
    obj.data.transform(Matrix.Scale(BREITE / (hi - lo).x, 4))
    print("[Module] Kuppel voll: %d Dreiecke" % sum(len(p.vertices) - 2 for p in obj.data.polygons))
    return obj


def schneiden(quelle, name, kasten, dreiecke, breite):
    obj = quelle.copy()
    obj.data = quelle.data.copy()
    bpy.context.scene.collection.objects.link(obj)
    x0, x1, y0, y1, z0, z1 = kasten
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    for co, no in (((x0, 0, 0), (-1, 0, 0)), ((x1, 0, 0), (1, 0, 0)), ((0, y0, 0), (0, -1, 0)), ((0, y1, 0), (0, 1, 0)),
                   ((0, 0, z0), (0, 0, -1)), ((0, 0, z1), (0, 0, 1))):
        geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
        bmesh.ops.bisect_plane(bm, geom=geom, plane_co=co, plane_no=no, clear_outer=True)
    # lose Splitter (kleine Inseln) weg
    bm.to_mesh(obj.data)
    bm.free()
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.remove_doubles(threshold=0.0005)
    bpy.ops.mesh.select_all(action="DESELECT")
    bpy.ops.mesh.select_loose()
    bpy.ops.mesh.delete(type="VERT")
    bpy.ops.object.mode_set(mode="OBJECT")
    n = sum(len(p.vertices) - 2 for p in obj.data.polygons)
    if n > dreiecke:
        mod = obj.modifiers.new("Budget", "DECIMATE")
        mod.ratio = dreiecke / n
        bpy.ops.object.modifier_apply(modifier=mod.name)
    lo, hi = grenzen(obj)
    obj.data.transform(Matrix.Translation(-Vector(((lo.x + hi.x) / 2, (lo.y + hi.y) / 2, lo.z))))
    if breite:
        lo, hi = grenzen(obj)
        obj.data.transform(Matrix.Scale(breite / (hi - lo).x, 4))
    obj.data.transform(Matrix.Rotation(math.pi, 4, "Z"))          # wie in akademie_prunk.py: Front in Unreal nach yaw - 90
    for p in obj.data.polygons:
        p.use_smooth = True
    obj.name = obj.data.name = "SM_GA_PM_" + name
    lo, hi = grenzen(obj)
    for x in bpy.context.scene.objects:
        x.select_set(x is obj)
    os.makedirs(AUS, exist_ok=True)
    ziel = os.path.join(AUS, "SM_GA_PM_%s.fbx" % name)
    bpy.ops.export_scene.fbx(filepath=ziel, use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                             path_mode="COPY", embed_textures=False, mesh_smooth_type="FACE", axis_forward="-Z", axis_up="Y")
    print("[Module] %s: %d Dreiecke, %.2f x %.2f x %.2f m" % (name, sum(len(p.vertices) - 2 for p in obj.data.polygons), *(hi - lo)))
    bpy.data.objects.remove(obj, do_unlink=True)


args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
quelle = kuppel_laden()
quelle.hide_set(True)
for name in (args or MODULE):
    schneiden(quelle, name, *MODULE[name])
