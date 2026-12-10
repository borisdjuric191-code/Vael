"""Kettenkrabbe: die Scherenarme hängen an keinem Bein mehr. Nach vael_scheren_knochen.py trugen Punkte am Rand der
Arme noch Gewicht von Beinknochen, vor allem von leg_L2: das Bein gibt es im Modell nicht (dort sitzt die große
Schere), seine Knochen liegen mitten im Arm. Im Turm greift jedes Bein weit in die Mulde der unteren Krabbe, und der
Arm wurde zur gestreckten Röhre (Boris 2026-12-10).

Ein Punkt näher als 3 cm an der Armlinie und näher an ihr als an jedem Beinknochen gibt sein Beingewicht an die
Arm- oder Kopfgruppe, die er schon am stärksten trägt. leg_L2 gibt überall alles ab, an den Körper. Läuft nach
vael_scheren_knochen.py und vor 'binden'.

    blender -b -P vael_arme_ohne_beine.py -- <Kreaturordner>
"""
import json, os, sys
import bpy
from mathutils import Vector

ARM_NAH = .03
PHANTOM = "leg_L2"   # Bein ohne Geometrie

# Armlinien wie in vael_scheren_knochen.py: Schulter, Ellbogen, Handgelenk, Fingergelenk, Spitze
ARME = {
    "big": [(.13, -.04, .125), (.185, -.12, .11), (.15, -.165, .075), (.075, -.195, .068), (.006, -.205, .04)],
    "small": [(-.10, -.06, .12), (-.125, -.125, .10), (-.088, -.16, .075), (-.072, -.163, .066), (-.037, -.168, .04)],
}

ordner = sys.argv[sys.argv.index("--") + 1]
name = json.load(open(os.path.join(ordner, "kreatur.json"), encoding="utf-8"))["name_datei"]
bpy.ops.wm.open_mainfile(filepath=os.path.join(ordner, "03_blender", f"{name}.blend"))
obj = bpy.data.objects[f"SK_{name}"]
arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
mw, ow = arm.matrix_world, obj.matrix_world
beine = [(mw @ b.head_local, mw @ b.tail_local) for b in arm.data.bones
         if b.name.startswith("leg_") and not b.name.startswith(PHANTOM) and not b.name.endswith("_tip")]
linien = {k: [Vector(p) for p in v] for k, v in ARME.items()}
namen = {g.index: g.name for g in obj.vertex_groups}
gruppe = {g.name: g for g in obj.vertex_groups}

def abstand(p, a, b):
    ab = b - a; t = max(0.0, min(1.0, (p - a).dot(ab) / max(ab.length_squared, 1e-9)))
    return (p - (a + ab * t)).length

arm_punkte = phantom_punkte = 0
for v in obj.data.vertices:
    bein = [(g.group, g.weight) for g in v.groups if namen[g.group].startswith("leg_") and g.weight > 0]
    if not bein:
        continue
    p = ow @ v.co
    seite, d = min(((k, min(abstand(p, L[i], L[i + 1]) for i in range(len(L) - 1))) for k, L in linien.items()),
                   key=lambda e: e[1])
    am_arm = d < ARM_NAH and d < min(abstand(p, a, b) for a, b in beine)
    if am_arm:
        abgeben = bein
        eigene = [(namen[g.group], g.weight) for g in v.groups
                  if namen[g.group] in (f"hand_{seite}", f"finger_{seite}", "head")]
        ziel = max(eigene, key=lambda e: e[1])[0] if eigene else "head"
        arm_punkte += 1
    else:
        abgeben = [(gi, w) for gi, w in bein if namen[gi].startswith(PHANTOM)]
        ziel = "body"
        if abgeben:
            phantom_punkte += 1
    if not abgeben:
        continue
    for gi, w in abgeben:
        obj.vertex_groups[gi].remove([v.index])
    gruppe[ziel].add([v.index], sum(w for _, w in abgeben), "ADD")

bpy.ops.wm.save_mainfile()
print(f"[Vael] Arme ohne Beine: {arm_punkte} Armpunkte von Beinen gelöst, {phantom_punkte} Punkte von {PHANTOM}.")
