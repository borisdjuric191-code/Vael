"""Kettenkrabbe: die türkisen Mulden im Rückenpanzer gehören dem Körper. Die automatische Gewichtung hatte große Teile des Panzers
(auch die türkisen Mulden) an die Oberschenkel gehängt; sobald die Beine greifen, verzog sich der Panzer und die
Mulden wanderten von ihren socket_-Knochen weg (Boris 2026-12-10: im Turm blieben die Mulden sichtbar leer).

Nur die Mulden selbst werden starr: was näher als FEST an einem socket_-Knochen liegt, hängt nur noch am Körper,
bis WEICH gleitet das Beingewicht wieder hinein. Der übrige Panzer bleibt, wie er war (ganz starr riss er zu den
greifenden Beinen hin auf). Läuft nach vael_scheren_knochen.py und vor 'binden'.

    blender -b -P vael_panzer_starr.py -- <Kreaturordner>
"""
import json, os, sys
import bpy

FEST = .024    # m: Rand der Mulde mit Kugel, ganz am Körper
WEICH = .045   # m: bis hier gleitet das Beingewicht zurück
BEIN = .016    # m: so nah am Beinknochen ist es das Bein selbst und bleibt, wie es ist

ordner = sys.argv[sys.argv.index("--") + 1]
name = json.load(open(os.path.join(ordner, "kreatur.json"), encoding="utf-8"))["name_datei"]
bpy.ops.wm.open_mainfile(filepath=os.path.join(ordner, "03_blender", f"{name}.blend"))
obj = bpy.data.objects[f"SK_{name}"]
arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
mw, ow = arm.matrix_world, obj.matrix_world
mulden = [mw @ b.head_local for b in arm.data.bones if b.name.startswith("socket_")]
beine = [(mw @ b.head_local, mw @ b.tail_local) for b in arm.data.bones
         if b.name.startswith("leg_") and not b.name.endswith("_tip")]

def abstand(p, a, b):
    ab = b - a; t = max(0.0, min(1.0, (p - a).dot(ab) / max(ab.length_squared, 1e-9)))
    return (p - (a + ab * t)).length

namen = {g.index: g.name for g in obj.vertex_groups}
body = obj.vertex_groups["body"]
umgehaengt = 0
for v in obj.data.vertices:
    bein_anteil = sum(g.weight for g in v.groups if namen[g.group].startswith("leg_"))
    if bein_anteil < .01:
        continue
    p = ow @ v.co
    d = min((p - m).length for m in mulden)
    if d >= WEICH or min(abstand(p, a, b) for a, b in beine) < BEIN:
        continue
    behalten = max(0.0, min(1.0, (d - FEST) / (WEICH - FEST)))
    behalten = behalten * behalten * (3 - 2 * behalten)
    for gi, w in [(g.group, g.weight) for g in v.groups if namen[g.group].startswith("leg_")]:
        obj.vertex_groups[gi].add([v.index], w * behalten, "REPLACE")
    body.add([v.index], bein_anteil * (1 - behalten), "ADD")
    umgehaengt += 1
bpy.ops.wm.save_mainfile()
print(f"[Vael] Mulden starr: {umgehaengt} Punkte an {len(mulden)} Mulden ganz oder teils an den Körper gehängt.")
