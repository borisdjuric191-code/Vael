"""Movements of the Orden der Narbe (Boris 2026-11-30: more human, creepier, better than the borrowed undead set).
Fanatics, not corpses: upright and stiff, every move measured, the head held at an unnatural tilt and now and then
snapping round; the body walks while the head stays still, like something carried.

  Orden_Idle  4.0 s loop  stiff, hands folded at the belly, head tilted, slow breath, a sudden snap of the head
  Beten       5.0 s loop  the pilgrim: bowed head, clasped hands rising and sinking, a slow rocking
  Schreiten   1.8 s loop  slow solemn steps, no lurch, hands folded, the head almost still (0.36 m/s at skeleton size)
  Predigen    1.6 s       both arms rise slowly, palms up, a tremor, then a sharp thrust forward (spell at 0.9 s)

Adds them to arbeit/03_animationen.blend (after kobold_clips.py and kobold_lebend_clips.py), like those scaled up to
the size the poses are written for and back.

    blender -b --factory-startup -P Tools/Nachtwesen/orden_clips.py -- O_<Rang>
Afterwards 04_export (new rigs) or 06_export_nachtrag.py -- O_<Rang> Orden_Idle Beten Schreiten Predigen and
07_unreal_nachtrag.py anim O_<Rang> (rigs already in Unreal).
"""
import math
import os
import sys

import bpy
from mathutils import Vector

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import bau  # noqa: E402
import gemein  # noqa: E402
import kobold_clips as kc  # noqa: E402
import schleimgaenger_clips as sg  # noqa: E402
from bau import Pose, huegel, rampe, unruhe, weich  # noqa: E402

SEITEN = sg.SEITEN
SCHRITT = 0.3
SCHREITEN_DAUER = 1.8


def ruck(t, wann, dauer=0.16):
    return huegel(t, wann, wann + dauer * 0.25, wann + dauer * 0.7, wann + dauer)


def haltung(p, t, schleife, kopf_schief=14.0, atem_staerke=1.0):
    """Upright, the chest out, the head tilted to one side; a slow, deep breath and almost no sway"""
    p.dazu("pelvis", beuge=1.0)
    p.dazu("spine_02", beuge=-2.0 + 1.5 * atem_staerke * math.sin(2 * math.pi * t / schleife))
    p.dazu("spine_03", beuge=-3.0 - 2.0 * atem_staerke * math.sin(2 * math.pi * t / schleife))
    p.dazu("neck_01", beuge=6.0)
    p.dazu("head", seite=kopf_schief + 2.0 * unruhe(t, schleife, 7.0), beuge=4.0)
    p.schieben("pelvis", y=0.006 * unruhe(t, schleife, 1.0))


def gefaltet(p, t, schleife, heben=0.0, nah=1.0):
    """Hands folded in front of the belly, the long fingers laced; heben lifts them towards the chest"""
    hand = {}
    for n, s in SEITEN:
        mitte = Vector((0.0, 0.0, 0.0))
        hand[n] = Vector((0.2 + 0.05 * heben, -0.18 * s * nah, 0.1 + 0.28 * heben)) + mitte
    for n, _ in SEITEN:
        p.dazu("middle_01_" + n, beuge=25.0 + 8.0 * unruhe(t, schleife, 11.0 if n == "l" else 12.0))
    return hand


def orden_idle(t):
    p = Pose()
    s = 4.0
    haltung(p, t, s)
    # Now and then the head snaps round to a sound, holds, and turns slowly back
    j = ruck(t, 1.3, 0.2)
    halten = huegel(t, 1.35, 1.5, 2.4, 3.1)
    p.dazu("head", wende=-34.0 * max(j, halten), seite=-8.0 * halten)
    p.dazu("spine_03", wende=-6.0 * halten)
    hand = gefaltet(p, t, s)
    sg.glieder(p, 0.0, hand=hand, buckel=0.0)
    return p


def beten(t):
    p = Pose()
    s = 5.0
    wiegen = math.sin(2 * math.pi * t / s)
    p.dazu("pelvis", beuge=4.0 + 2.0 * wiegen)
    p.dazu("spine_02", beuge=6.0 + 4.0 * wiegen)
    p.dazu("spine_03", beuge=8.0 + 5.0 * wiegen)
    p.dazu("neck_01", beuge=18.0 + 6.0 * wiegen)
    p.dazu("head", beuge=10.0, seite=4.0 * unruhe(t, s, 3.0))
    hand = gefaltet(p, t, s, heben=0.55 + 0.25 * wiegen, nah=1.25)
    sg.glieder(p, 0.0, hand=hand, buckel=0.3)
    return p


def schreiten(t):
    p = Pose()
    d = SCHREITEN_DAUER
    phase = (t / d) % 1.0
    haltung(p, t, d, kopf_schief=10.0, atem_staerke=0.3)
    # Almost no bob or sway: the body glides, the hips turn a little with each step
    p.schieben("pelvis", z=-0.012 * abs(math.sin(2 * math.pi * phase)), y=0.012 * math.sin(2 * math.pi * phase))
    p.dazu("pelvis", wende=4.0 * math.sin(2 * math.pi * phase))
    p.dazu("spine_03", wende=-4.0 * math.sin(2 * math.pi * phase))
    # The head stays where it looks while the body turns under it
    p.dazu("head", wende=3.0 * math.sin(2 * math.pi * phase))
    fuss = {}
    for n, versatz in (("l", 0.0), ("r", 0.5)):
        q = (phase + versatz) % 1.0
        if q < 0.62:
            x = SCHRITT * (0.5 - q / 0.62)
            z = 0.0
        else:
            u = (q - 0.62) / 0.38
            x = SCHRITT * (-0.5 + weich(u))
            z = 0.07 * math.sin(math.pi * u)
        fuss[n] = Vector((x, 0.0, z))
    hand = gefaltet(p, t, d)
    sg.glieder(p, 0.0, hand=hand, fuss=fuss, buckel=0.0)
    return p


def predigen(t):
    p = Pose()
    heben = weich(rampe(t, 0.05, 0.75)) * (1 - rampe(t, 1.15, 1.5))
    stoss = huegel(t, 0.82, 0.9, 1.05, 1.35)
    zittern = 0.012 * math.sin(2 * math.pi * t * 11.0) * huegel(t, 0.5, 0.6, 0.8, 0.86)
    haltung(p, t, 1.6, kopf_schief=8.0 * (1 - heben), atem_staerke=0.2)
    # The head tips back as the arms rise, then jerks forward with the thrust
    p.dazu("head", beuge=-16.0 * heben + 18.0 * stoss)
    p.dazu("spine_03", beuge=-10.0 * heben + 14.0 * stoss)
    hand = {n: Vector((0.22 * heben + 0.4 * stoss, (0.28 * heben - 0.12 * stoss) * s, 0.55 * heben - 0.1 * stoss + zittern))
            for n, s in SEITEN}
    for n, _ in SEITEN:
        p.dazu("middle_01_" + n, beuge=-25.0 * heben + 30.0 * stoss)
        p.dazu("hand_" + n, seite=-30.0 * heben)
    sg.glieder(p, 0.0, hand=hand, buckel=0.0)
    return p


AKTIONEN = {
    "Orden_Idle": (4.0, orden_idle, True),
    "Beten": (5.0, beten, True),
    "Schreiten": (SCHREITEN_DAUER, schreiten, True),
    "Predigen": (1.6, predigen, False),
}


def main():
    name = sys.argv[sys.argv.index("--") + 1]
    obj, arm = gemein.oeffnen(name, "03_animationen.blend")
    k = kc.hochskalieren(obj, arm)
    kc.ziele_setzen(arm, name)
    for aktion, (dauer, pose, schleife) in AKTIONEN.items():
        bau.backen(name, arm, aktion, dauer, pose, schleife)
    bau.ruhe(arm)
    kc.skalieren(obj, arm, 1.0 / k)
    bpy.context.view_layer.update()
    gemein.speichern(name, "03_animationen.blend")
    hoehe = max(v.co.z for v in obj.data.vertices)
    for aktion, (dauer, _, _) in AKTIONEN.items():
        n = int(dauer * gemein.FPS)
        bau.clip_pruefen(name, arm, aktion, (n // 4, n // 2, 3 * n // 4), (0.15 * hoehe, 0.0, 0.5 * hoehe), 1.5 * hoehe, ("seite", "vorne"), 240)
    gemein.log(name, "Orden-Clips fertig; Schreiten %.1f cm/s bei eigenem Tempo" % (100.0 * 2 * SCHRITT / SCHREITEN_DAUER / k))


main()
