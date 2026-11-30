"""Finger bones for the Orden hands (Boris 2026-11-30: "die Finger und der Handgriff brauchen eine schoenere Loesung").

Until now one bone (middle_01_<s>) carried all four fingers: they folded over like a board instead of curling round a
haft. Here every finger gets three joints and the thumb two, found in the model itself:

  - finger points: the part of the hand past the knuckles (the old finger bone's skin), without the thumb
  - the four fingers: those points clustered across the hand near the knuckles (k-means, k = 4), each cluster then
    followed out to its tip; its centre line, cut in three, gives finger_<k>_1..3_<s> (k = 1 index side .. 4)
  - the thumb: the capsule read off the measuring pictures (orden_gewichte.DAUMEN) gives daumen_1..2_<s>

middle_01_<s> stays as a bone (the game measures the hand with it) but no longer moves skin. When the clips are baked,
schleimgaenger_clips.finger_setzen curls every joint by the amount the clip gives middle_01 (grip, loose fingers,
re-gripping), so the fingers wrap round the haft joint by joint. Skin comes from bone heat (orden_waerme.py).

On arbeit/02_skelett.blend, after orden_helfer.py:
    blender -b --factory-startup -P Tools/Nachtwesen/orden_finger.py -- O_<Rang>
"""
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import bau  # noqa: E402
import gemein  # noqa: E402
import orden_gewichte as og  # noqa: E402


def kmeans(X, k, runden=30):
    """Plain k-means; starts spread along the main direction of the points"""
    mitte = X.mean(axis=0)
    _, _, vt = np.linalg.svd(X - mitte, full_matrices=False)
    t = (X - mitte) @ vt[0]
    zentren = np.array([X[np.argmin(np.abs(t - q))] for q in np.quantile(t, np.linspace(0.1, 0.9, k))])
    for _ in range(runden):
        zu = np.argmin(((X[:, None, :] - zentren[None]) ** 2).sum(axis=2), axis=1)
        for i in range(k):
            if np.any(zu == i):
                zentren[i] = X[zu == i].mean(axis=0)
    return zentren, zu, t


def finger_finden(obj, arm, seite, daumen):
    """Centre lines (4 fingers x 4 points, thumb 3 points) in rest coordinates"""
    P = gemein.punkte(obj)
    gi = {g.name: g.index for g in obj.vertex_groups}
    fg = gi.get("middle_01_" + seite)
    w = np.zeros(len(P))
    for v in obj.data.vertices:
        for g in v.groups:
            if g.group == fg:
                w[v.index] = g.weight
    hb = arm.data.bones["hand_" + seite]
    mb = arm.data.bones["middle_01_" + seite]
    knoechel = np.array(mb.head_local)
    achse = np.array((mb.tail_local - hb.head_local).normalized())
    basis, spitze = (np.array(p) for p in daumen)
    am_daumen = bau.abstand_strecke(P, basis, spitze) < og.DAUMEN_RADIUS * 1.3
    finger = (w > 0.5) & ~am_daumen
    F = P[finger]
    entlang = (F - knoechel) @ achse
    quer = F - np.outer(entlang, achse)
    nah = (entlang > -0.01) & (entlang < 0.35 * mb.length)
    zentren, _, _ = kmeans(quer[nah], 4)
    zu = np.argmin(((quer[:, None, :] - zentren[None]) ** 2).sum(axis=2), axis=1)
    linien = []
    for i in range(4):
        punkte = F[zu == i]
        e = (punkte - knoechel) @ achse
        lang = np.quantile(e, 0.97)
        start = max(np.quantile(e, 0.03), -0.01)
        linie = []
        for q in np.linspace(start, lang, 4):
            band = np.abs(e - q) < max(0.15 * (lang - start), 0.006)
            linie.append(punkte[band].mean(axis=0) if band.any() else knoechel + achse * q)
        linien.append(linie)
    # index side first: sorted by distance from the thumb
    linien.sort(key=lambda l: np.linalg.norm(l[0] - basis))
    mitte = basis + 0.5 * (spitze - basis)
    return linien, [basis, mitte, spitze], int(finger.sum())


def hinzufuegen(arm, seite, linien, daumen):
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")
    eb = arm.data.edit_bones
    hand = eb["hand_" + seite]
    for k, linie in enumerate(linien, 1):
        eltern = hand
        for j in range(3):
            n = "finger_%d_%d_%s" % (k, j + 1, seite)
            b = eb.get(n) or eb.new(n)
            b.head, b.tail = Vector(linie[j]), Vector(linie[j + 1])
            b.align_roll(Vector((1.0, 0.0, 0.0)))
            b.parent = eltern
            b.use_connect = False
            eltern = b
    eltern = hand
    for j in range(2):
        n = "daumen_%d_%s" % (j + 1, seite)
        b = eb.get(n) or eb.new(n)
        b.head, b.tail = Vector(daumen[j]), Vector(daumen[j + 1])
        b.align_roll(Vector((1.0, 0.0, 0.0)))
        b.parent = eltern
        b.use_connect = False
        eltern = b
    bpy.ops.object.mode_set(mode="OBJECT")
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
    arm.data.bones["middle_01_" + seite].use_deform = False


def main():
    name = sys.argv[sys.argv.index("--") + 1]
    obj, arm = gemein.oeffnen(name, "02_skelett.blend")
    import orden_clips
    # only the hand that holds the weapon gets finger joints; a free hand keeps the single finger bone (its fist
    # curls fine that way, and the thumb data was read for the weapon hands). The Wachsmund got both (first run)
    waffe = orden_clips.WAFFE.get(name)
    for seite, daumen in og.daumen_von(name).items():
        if waffe is None or seite != waffe[1]:
            continue
        linien, d, n = finger_finden(obj, arm, seite, daumen)
        hinzufuegen(arm, seite, linien, d)
        laengen = [100 * sum(np.linalg.norm(np.array(l[j + 1]) - np.array(l[j])) for j in range(3)) for l in linien]
        gemein.log(name, "Finger %s: %d Punkte, Laengen %s cm, Daumen %.1f cm" % (
            seite, n, " ".join("%.1f" % x for x in laengen), 100 * np.linalg.norm(np.array(d[2]) - np.array(d[0]))))
    for b in arm.data.bones:
        if b.name.startswith(("finger_", "daumen_")) and b.name not in obj.vertex_groups:
            obj.vertex_groups.new(name=b.name)
    gemein.speichern(name, "02_skelett.blend")


if __name__ == "__main__":
    main()
