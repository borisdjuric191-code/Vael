"""Drachenspeier der Akademie (Boris 05.12.2026: eigenes Design statt Gargoyles, Variante 4: Ouroboros um die Konsole).
Tripo-Modell spielfertig: zusammengefügt, auf ein Budget ausgedünnt, so gedreht, dass der Kopf nach -Y schaut (Baukasten-Regel:
Front nach -Y, in Unreal nach 180°-Drehung wie bei den Prunk-Teilen), Rückseite der Konsole auf Y = 0 (dort sitzt er an der Wand),
Ursprung unten, Länge von der Wand bis zur Schnauze LAENGE Meter.

    blender -b --factory-startup -P Tools/Welt/akademie_drachenspeier.py -- <Drehung in Grad um Z> [vorschau.png]

Die Drehung bringt die Schnauze auf -Y; ohne Vorschaupfad wird exportiert.
"""
import glob
import math
import os
import sys

import bpy
from mathutils import Matrix, Vector

QUELLE = "C:/Projekte/Vael_Quellen/Akademie/Drachenspeier/02_tripo"
DREIECKE = 50000
LAENGE = 1.9


def grenzen(obj):
    pts = [obj.matrix_world @ v.co for v in obj.data.vertices]
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    return lo, hi


args = sys.argv[sys.argv.index("--") + 1:]
drehung = float(args[0])
vorschau = args[1] if len(args) > 1 else None

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=glob.glob(os.path.join(QUELLE, "*.fbx"))[0])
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
if n > DREIECKE and not vorschau:
    mod = obj.modifiers.new("Budget", "DECIMATE")
    mod.ratio = DREIECKE / n
    bpy.ops.object.modifier_apply(modifier=mod.name)
obj.data.transform(Matrix.Rotation(math.radians(drehung), 4, "Z"))
lo, hi = grenzen(obj)
# Rückseite (größtes Y) an die Wand auf Y = 0, mittig in X, Unterkante auf 0
obj.data.transform(Matrix.Translation(-Vector(((lo.x + hi.x) / 2, hi.y, lo.z))))
lo, hi = grenzen(obj)
obj.data.transform(Matrix.Scale(LAENGE / (hi.y - lo.y), 4))
lo, hi = grenzen(obj)
print("[Speier] %d Dreiecke, %.2f x %.2f x %.2f m" % (n, *(hi - lo)))

if vorschau:
    # Draufsicht und Seitenansicht in einem Bild, Workbench: wohin zeigt die Schnauze?
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.render.resolution_x, scene.render.resolution_y = 600, 600
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = 2.6
    for name, loc, rot in (("oben", (0, -1.0, 6), (0, 0, 0)), ("seite", (6, -1.0, 0.6), (math.pi / 2, 0, math.pi / 2)),
                           ("vorn", (0, -6, 0.6), (math.pi / 2, 0, 0))):
        cam.location = loc
        cam.rotation_euler = rot
        scene.render.filepath = vorschau.replace(".png", "_%s.png" % name)
        bpy.ops.render.render(write_still=True)
else:
    for p in obj.data.polygons:
        p.use_smooth = True
    # wie bei den Prunk-Teilen: Tripo-Front auf -Y kommt in Unreal hinten an, darum 180° (Front zeigt dann nach yaw - 90)
    obj.data.transform(Matrix.Rotation(math.pi, 4, "Z"))
    obj.name = obj.data.name = "SM_GA_Drachenspeier"
    aus = os.path.join(os.path.dirname(QUELLE), "export")
    os.makedirs(aus, exist_ok=True)
    ziel = os.path.join(aus, "SM_GA_Drachenspeier.fbx")
    bpy.ops.export_scene.fbx(filepath=ziel, use_selection=False, object_types={"MESH"}, apply_unit_scale=True,
                             path_mode="COPY", embed_textures=False, mesh_smooth_type="FACE", axis_forward="-Z", axis_up="Y")
    print("[Speier] -> " + ziel)
