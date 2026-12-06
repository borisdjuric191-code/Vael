"""Neue Haut für die Menschen der Kreaturenfabrik (Prioritätenliste P1: "Neue Haut für die Figuren: Magier, Floromanten
und Kobolde").

Wie vael_neue_haut.py für die Kreaturen, aber für die Menschen auf dem Unreal-Skelett (SK_Mannequin, in Zentimetern):
  1. der Körper SK_<Name>_Koerper (Ruhepose) als eine geschlossene Voxel-Hülle, vereinfacht, neu abgewickelt
  2. Farbe, Normal und Rauheit vom Original gebacken, nach 03_blender/haut/T_<Name>_Koerper_*.png
  3. die Gewichte vom Original übertragen (nächste Fläche, interpoliert), über die Kanten geglättet, höchstens vier
     Knochen je Punkt: die Robe dehnt sich, statt an den Nähten der Tripo-Stücke aufzureißen
  4. Export 04_export/SK_<Name>_Koerper.fbx wie vael_mensch_aufbereiten.exportiere
Kopf und Hände bleiben, wie sie sind (eigene Karten). Weil der Körper eigene Karten bekommt, legt vael_mensch_import.py
dafür MI_<Name>_Koerper an (sobald T_<Name>_Koerper_basecolor da ist); der Kopf behält MI_<Name>.

Das Original bleibt in 03_blender/<Name>_original.blend; jeder Lauf beginnt wieder von dort.

    blender -b --factory-startup -P vael_mensch_neue_haut.py -- <Menschen-Ordner> [voxel=0.6] [wand=0.8] [dreiecke=14000] [groesse=2048]  (voxel und wand in cm)
"""
import json
import os
import shutil
import sys

import bpy
import numpy as np

HIER = os.path.dirname(os.path.abspath(__file__))
sys.path.append(HIER)
sys.path.append(os.path.join(os.path.dirname(os.path.dirname(HIER)), "Nachtwesen"))
import bau  # noqa: E402
import orden_gewichte as og  # noqa: E402
import vael_neue_haut as vnh  # noqa: E402
import vael_mensch_aufbereiten as mensch  # noqa: E402

GLAETTEN = 2


def arg(args, name, standard):
    return next((a.split("=", 1)[1] for a in args if a.startswith(name + "=")), standard)


def gewichte_uebertragen(haut, obj, arm):
    """Gewichte des Originals auf die Hülle: nächste Fläche, im Dreieck interpoliert"""
    haut.vertex_groups.clear()
    for g in obj.vertex_groups:
        haut.vertex_groups.new(name=g.name)
    dt = haut.modifiers.new("Gewichte", "DATA_TRANSFER")
    dt.object = obj
    dt.use_vert_data = True
    dt.data_types_verts = {"VGROUP_WEIGHTS"}
    dt.vert_mapping = "POLYINTERP_NEAREST"
    dt.layers_vgroup_select_src = "ALL"
    dt.layers_vgroup_select_dst = "NAME"
    bpy.context.view_layer.objects.active = haut
    for o in bpy.context.scene.objects:
        o.select_set(o == haut)
    bpy.ops.object.modifier_apply(modifier=dt.name)

    namen = [g.name for g in haut.vertex_groups]
    w = np.zeros((len(haut.data.vertices), len(namen)))
    for v in haut.data.vertices:
        for g in v.groups:
            w[v.index, g.group] = g.weight
    leer = int((w.sum(axis=1) < 1e-6).sum())
    w = og.glaetten(w, bau.kanten(haut), GLAETTEN)
    if w.shape[1] > 4:
        schwach = np.argsort(w, axis=1)[:, :-4]
        np.put_along_axis(w, schwach, 0.0, axis=1)
    w /= np.maximum(w.sum(axis=1, keepdims=True), 1e-9)
    for g in haut.vertex_groups:
        g.remove(list(range(len(haut.data.vertices))))
    for i, g in enumerate(haut.vertex_groups):
        for vi in np.nonzero(w[:, i] > 1e-4)[0]:
            g.add([int(vi)], float(w[vi, i]), "REPLACE")
    benutzt = int((w.max(axis=0) > 1e-4).sum())
    mensch.log(f"Gewichte übertragen: {benutzt} Knochen tragen Haut, {leer} Punkte ohne Gewicht vor dem Glätten")


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    ordner = args[0]
    with open(os.path.join(ordner, "mensch.json"), encoding="utf-8") as f:
        sb = json.load(f)
    name = sb["name"]
    blend = os.path.join(ordner, "03_blender", f"{name}.blend")
    original = os.path.join(ordner, "03_blender", f"{name}_original.blend")
    if not os.path.exists(original):
        shutil.copyfile(blend, original)
    bpy.ops.wm.open_mainfile(filepath=original)
    obj = bpy.data.objects[f"SK_{name}_Koerper"]
    arm = obj.parent if obj.parent and obj.parent.type == "ARMATURE" else next(
        o for o in bpy.data.objects if o.type == "ARMATURE")
    for pb in arm.pose.bones:
        pb.matrix_basis.identity()
    bpy.context.view_layer.update()

    hoehe = obj.dimensions.z
    voxel = float(arg(args, "voxel", 0.0035 * hoehe))
    wand = float(arg(args, "wand", 0.8))
    dreiecke = int(arg(args, "dreiecke", max(14000, len(obj.data.polygons))))
    groesse = int(arg(args, "groesse", 2048))
    ziel = os.path.join(ordner, "03_blender", "haut")
    os.makedirs(ziel, exist_ok=True)

    haut, mat, bilder = vnh.gebacken(obj, voxel, dreiecke, wand, groesse, f"{name}_Koerper", ziel)
    bpy.context.scene.render.engine = "BLENDER_WORKBENCH"
    gewichte_uebertragen(haut, obj, arm)

    # die Hülle tritt an die Stelle des alten Körpers: gleicher Name, am Skelett, Slot M_<Name>_Koerper
    mat.name = f"M_{name}_Koerper"
    for b in bilder.values():
        b.pack()
    alt_name = obj.name
    alt_mesh = obj.data
    bpy.data.objects.remove(obj)
    bpy.data.meshes.remove(alt_mesh)
    haut.name = haut.data.name = alt_name
    welt = haut.matrix_world.copy()
    haut.parent = arm
    haut.matrix_world = welt
    mod = haut.modifiers.new("Armature", "ARMATURE")
    mod.object = arm
    bpy.ops.wm.save_as_mainfile(filepath=blend)
    mensch.log(f"{name}: neue Haut {len(haut.data.vertices)} Punkte, {len(haut.data.polygons)} Flächen, "
               f"Voxel {voxel:.2f} cm, Karten {groesse}")
    os.makedirs(os.path.join(ordner, "04_export"), exist_ok=True)
    mensch.exportiere(arm, haut, os.path.join(ordner, "04_export", f"SK_{name}_Koerper.fbx"))


if __name__ == "__main__":
    main()
