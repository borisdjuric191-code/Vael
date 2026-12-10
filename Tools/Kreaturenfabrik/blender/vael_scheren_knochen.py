"""Kettenkrabbe: eigene Knochen für die beiden Scherenarme, damit das Spiel sie strecken, ausrichten und die Scheren
zuschnappen lassen kann (Boris 2026-12-10: Peitsche, Scheren greifen um 180° gedreht ineinander, Arme gestreckt).

Die automatische Bindung hatte die Arme an die Vorderbeine L1/R1 gehängt; hier bekommen sie
    hand_big / hand_small     verformend, Kind von head, von der Schulter (Drehpunkt) zum Handgelenk;
                              der Oberarm verläuft weich von der Schulter (0) bis zum Handgelenk (1)
    finger_big / finger_small verformend, Kind der Hand, der bewegliche Finger (Dactylus)
claw_big / claw_small (Greifpunkte aus vael_mulden_knochen.py) hängen danach an der Hand.
Läuft nach vael_mulden_knochen.py und vor 'binden'. Mehrfach ausführbar.

    blender -b -P vael_scheren_knochen.py -- <Kreaturordner>
"""
import json, os, sys
import bpy
import numpy as np
from mathutils import Vector

ordner = sys.argv[sys.argv.index("--") + 1]
sb = json.load(open(os.path.join(ordner, "kreatur.json"), encoding="utf-8"))
name = sb["name_datei"]
bpy.ops.wm.open_mainfile(filepath=os.path.join(ordner, "03_blender", f"{name}.blend"))
obj = bpy.data.objects[f"SK_{name}"]
arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
inv = arm.matrix_world.inverted()

# Verlauf jedes Arms, abgelesen am Modell (Meter, -Y vorn, +X links): Schulter, Ellbogen, Handgelenk, Fingergelenk, Spitze
ARME = {
    # spalt: Linie durch den Spalt der Schere im Blick von vorn (x, z), vom Gelenk zu den Spitzen; der bewegliche Finger
    # liegt auf der Seite, für die das Kreuzprodukt das Vorzeichen finger hat; gelenk_x: ab hier (zur Spitze hin) Finger
    "big": dict(seite=1, bein="leg_L1_tibia",
                linie=[(.13, -.04, .125), (.185, -.12, .11), (.15, -.165, .075), (.075, -.195, .068), (.006, -.205, .04)],
                spalt=[(.075, .068), (.04, .057), (.008, .036)], finger=-1, gelenk_x=.075, zur_spitze=-1),
    "small": dict(seite=-1, bein="leg_R1_tibia",
                  linie=[(-.10, -.06, .12), (-.125, -.125, .10), (-.088, -.16, .075), (-.072, -.163, .066), (-.037, -.168, .04)],
                  spalt=[(-.0727, .065), (-.0413, .038)], finger=1, gelenk_x=-.073, zur_spitze=1),
}

namen = {g.index: g.name for g in obj.vertex_groups}
P = np.array([tuple(obj.matrix_world @ v.co) for v in obj.data.vertices])


def staerkste(v):
    gs = sorted(((g.weight, namen[g.group]) for g in v.groups), reverse=True)
    return gs[0][1] if gs else ""


def auf_linie(p, linie):
    """Bogenlänge des nächsten Punkts auf dem Linienzug und der Abstand dorthin"""
    bester, s_best, s = 1e9, 0.0, 0.0
    for a, b in zip(linie[:-1], linie[1:]):
        a, b = np.array(a), np.array(b)
        d = b - a; L = np.linalg.norm(d)
        t = float(np.clip(np.dot(p - a, d) / (L * L), 0, 1))
        abst = np.linalg.norm(p - (a + d * t))
        if abst < bester: bester, s_best = abst, s + t * L
        s += L
    return s_best, bester


def bogen(linie, bis):
    return sum(np.linalg.norm(np.array(b) - np.array(a)) for a, b in zip(linie[:bis], linie[1:bis + 1]))


def spalt_seite(spalt, x, z):
    """Vorzeichen des Punkts gegen den nächsten Abschnitt der Spaltlinie"""
    best, seite = 1e9, 0.0
    for a, b in zip(spalt[:-1], spalt[1:]):
        dx, dz = b[0] - a[0], b[1] - a[1]
        t = min(max(((x - a[0]) * dx + (z - a[1]) * dz) / (dx * dx + dz * dz), 0), 1)
        d = (x - a[0] - dx * t) ** 2 + (z - a[1] - dz * t) ** 2
        if d < best: best, seite = d, np.sign(dx * (z - a[1]) - dz * (x - a[0]))
    return seite


gewichte = {}
for nm, a in ARME.items():
    s = a["seite"]; linie = a["linie"]
    eigene = {"hand_" + nm, "finger_" + nm}
    s_schulter, s_hand, s_gelenk = .015, bogen(linie, 2), bogen(linie, 3)
    hand, finger, n = {}, {}, 0
    for v in obj.data.vertices:
        p = P[v.index]
        dom = staerkste(v)
        sl, abst = auf_linie(p, linie)
        if not (dom == a["bein"] or dom in eigene or (dom == "head" and (p[0] * s > .02 or abst < .03))):
            continue
        if p[2] > .165:   # Panzerstacheln, die nur zufällig am Bein hingen
            gewichte[v.index] = {"body": 1.0}
            continue
        t = min(max((sl - s_schulter) / (s_hand - s_schulter), 0.0), 1.0)
        wh = t * t * (3 - 2 * t)
        wf = 0.0
        if sl > s_gelenk - .012 and spalt_seite(a["spalt"], p[0], p[2]) == a["finger"]:
            wf = min(max((p[0] - a["gelenk_x"]) * a["zur_spitze"] / .008, 0.0), 1.0)
        gewichte[v.index] = {"hand_" + nm: wh * (1 - wf), "finger_" + nm: wf, "head": (1 - wh) * (1 - wf)}
        n += 1
    print(f"[Vael] Arm {nm}: {n} Punkte, davon Finger", sum(1 for g in gewichte.values() if g.get("finger_" + nm, 0) > .5))

# Nachbarn der Armpunkte, die noch am Kopf oder Bein hängen (lange Dreiecke an den Fingerspitzen): gleiche Gewichte
for _ in range(2):
    neu = {}
    for e in obj.data.edges:
        a, b = e.vertices
        for i, j in ((a, b), (b, a)):
            if j in gewichte and i not in gewichte and i not in neu and staerkste(obj.data.vertices[i]) in ("head", "leg_L1_tibia", "leg_R1_tibia"):
                if np.linalg.norm(P[i] - P[j]) < .02 and P[i][2] < .165:
                    neu[i] = dict(gewichte[j])
    gewichte.update(neu)
    print("[Vael] Nachbarn übernommen:", len(neu))

# Knochen
bpy.context.view_layer.objects.active = arm
for o in bpy.context.selected_objects: o.select_set(False)
arm.select_set(True)
bpy.ops.object.mode_set(mode="EDIT")
eb = arm.data.edit_bones
for b in [b for b in eb if b.name.startswith("hand_") or b.name.startswith("finger_")]:
    eb.remove(b)
for nm, a in ARME.items():
    L = [Vector(p) for p in a["linie"]]
    h = eb.new("hand_" + nm); h.head = inv @ L[0]; h.tail = inv @ L[2]; h.parent = eb["head"]; h.use_deform = True
    f = eb.new("finger_" + nm); f.head = inv @ L[3]; f.tail = inv @ L[4]; f.parent = h; f.use_deform = True
    if ("claw_" + nm) in eb:
        eb["claw_" + nm].parent = h
bpy.ops.object.mode_set(mode="OBJECT")

# Gewichte setzen: alle alten Gruppen der Armpunkte weg, die neuen hinein
for gn in ("hand_big", "finger_big", "hand_small", "finger_small", "head", "body"):
    if obj.vertex_groups.get(gn) is None: obj.vertex_groups.new(name=gn)
gruppen = {g.name: g for g in obj.vertex_groups}
for i, ws in gewichte.items():
    v = obj.data.vertices[i]
    for g in list(v.groups):
        obj.vertex_groups[g.group].remove([i])
    for gn, w in ws.items():
        if w > 1e-4: gruppen[gn].add([i], w, "REPLACE")
bpy.ops.wm.save_mainfile()
print("[Vael] Scherenknochen fertig")
