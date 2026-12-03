"""Nähte schließen (Boris 2026-12-03: "dass das Reißen nicht mehr passiert").

Ein Tripo-Modell ist an den Nähten seiner Abwicklung oft aufgetrennt: zwei Punkte liegen genau aufeinander, gehören
aber zu verschiedenen Stücken. Hat die Gewichtung sie verschiedenen Knochen gegeben (Glutkönigin: ein Punkt am
Hinterleib, sein Zwilling am Bein), klafft dort beim Bewegen ein Spalt. Ist das Modell sonst geschlossen, braucht es
keine neue Haut (vael_neue_haut.py): die Zwillinge bekommen das gemeinsame Mittel ihrer Gewichte, dann bewegen sie
sich gleich.

Ändert 03_blender/<Name>.blend und exportiert 04_export/SK_<Name>.fbx wie beim Binden; danach in Unreal
vael_kreatur_import.py <Ordner>.
    blender -b --factory-startup -P vael_naehte_schliessen.py -- <Kreatur-Ordner> [abstand=0.0002]
"""
import os
import sys

import bpy
import numpy as np

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import vael_kreatur_aufbereiten as fabrik  # noqa: E402


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    ordner = args[0]
    abstand = float(next((a.split("=", 1)[1] for a in args if a.startswith("abstand=")), "0.0002"))
    name = fabrik.lade_steckbrief(ordner)["name_datei"]
    blend = os.path.join(ordner, "03_blender", f"{name}.blend")
    bpy.ops.wm.open_mainfile(filepath=blend)
    obj = bpy.data.objects[f"SK_{name}"]
    arm = fabrik.armaturen()[0]
    zahl, gruppen = len(obj.data.vertices), len(obj.vertex_groups)
    w = np.zeros((zahl, gruppen))
    for v in obj.data.vertices:
        for g in v.groups:
            w[v.index, g.group] = g.weight
    co = np.array([v.co[:] for v in obj.data.vertices])
    _, ort, anzahl = np.unique(np.round(co / abstand).astype(np.int64), axis=0, return_inverse=True,
                               return_counts=True)
    ort = ort.ravel()
    zwillinge = np.where(anzahl[ort] > 1)[0]
    summe = np.zeros((len(anzahl), gruppen))
    np.add.at(summe, ort[zwillinge], w[zwillinge])
    vorher = np.abs(w[zwillinge] - summe[ort[zwillinge]] / anzahl[ort[zwillinge], None]).sum(axis=1)
    w[zwillinge] = summe[ort[zwillinge]] / anzahl[ort[zwillinge], None]
    for i in zwillinge:
        for gi in range(gruppen):
            if w[i, gi] > 1e-5:
                obj.vertex_groups[gi].add([int(i)], float(w[i, gi]), "REPLACE")
            else:
                obj.vertex_groups[gi].remove([int(i)])
    bpy.ops.wm.save_mainfile()
    fabrik.log(f"{name}: {len(zwillinge)} Zwillingspunkte, {int((vorher > 0.05).sum())} davon ungleich gewichtet, "
               f"größte Abweichung {vorher.max() if len(vorher) else 0:.2f} -> angeglichen")
    fbx = os.path.join(ordner, "04_export", f"SK_{name}.fbx")
    fabrik.aktiv(arm, (obj,))
    bpy.ops.export_scene.fbx(
        filepath=fbx, use_selection=True, object_types={"ARMATURE", "MESH"},
        apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL",
        add_leaf_bones=False, bake_anim=False, path_mode="COPY", embed_textures=True,
        mesh_smooth_type="FACE",
    )
    fabrik.log("exportiert:", fbx)


if __name__ == "__main__":
    main()
