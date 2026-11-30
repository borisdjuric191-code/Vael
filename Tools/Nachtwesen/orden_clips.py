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
    # the breath lifts the shoulders a little, not only the chest
    for n, s in SEITEN:
        p.dazu("clavicle_" + n, seite=s * 2.5 * atem_staerke * math.sin(2 * math.pi * t / schleife))


def nachgreifen(p, t, wann, seite="r", dauer=0.7):
    """Re-gripping the haft: the fingers loosen a moment and close again, tighter (like a fighter waiting)"""
    auf = huegel(t, wann, wann + 0.2 * dauer, wann + 0.45 * dauer, wann + dauer)
    zu = ruck(t, wann + 0.8 * dauer, 0.2 * dauer)
    p.dazu("middle_01_" + seite, seite=-30.0 * auf + 8.0 * zu)


def umschauen(p, t, s, weite=1.0):
    """A slow look round, the head leading and the chest following a little"""
    blick = math.sin(2 * math.pi * t / s)
    p.dazu("head", wende=22.0 * weite * blick)
    p.dazu("neck_01", wende=6.0 * weite * blick)
    p.dazu("spine_03", wende=4.0 * weite * math.sin(2 * math.pi * t / s - 0.5))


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



# ---------------------------------------------------------------- Holding the weapons (Boris 2026-11-30)
# "Wer das Schild traegt, geht leicht geduckt und traegt es wie in einer Verteidigung; der Beichtvater blickt mit dem
# langen Hals langsam schwenkend nach links und rechts; die Finger umschlingen den Stab, der Stab dreht mit der Hand."
# The weapon sits fixed in the palm (it turns with the hand); the fingers close round it (GRIFF in kobold_clips).

# Shoulder and arm length per side (upscaled), filled in main(); the wrists' rest places
KOERPER = {}
RUHE_HAND = {}
BECKEN = (0.0, 0.0, 1.0)

def ziel(n, vor, aus, hoch, tief=0.0):
    """A wrist target from the shoulder in arm lengths: vor forward, aus outward, hoch up (negative: down);
    tief: how far the shoulders have sunk (crouch), in metres. Returns the offset glieder() adds to HAND_STEHEN"""
    sch, lang, s = KOERPER[n]
    z = sch + lang * Vector((vor, aus * s, hoch)) + Vector((0.0, 0.0, -tief))
    return z - sg.HAND_STEHEN[n]


def locker(p, n, t, s):
    """A free hand: the long fingers half bent, twitching now and then"""
    p.dazu("middle_01_" + n, beuge=22.0 + 6.0 * unruhe(t, s, 13.0))


def kopf_schwenk(p, t, s, weite=1.0):
    """The Beichtvater's long neck sweeps slowly from side to side, the head lags behind and tilts as it looks"""
    w = math.sin(2 * math.pi * t / s)
    nach = math.sin(2 * math.pi * t / s - 0.7)
    p.dazu("neck_01", wende=24.0 * weite * w, seite=-5.0 * weite * w)
    p.dazu("head", wende=20.0 * weite * nach, seite=9.0 * weite * nach, beuge=3.0 * abs(nach))


def schritte(phase, schritt, hub=0.07, breit=0.0, vorn=None):
    """Feet of a slow walk; vorn: extra forward offset per side (a stance)"""
    fuss = {}
    for n, versatz in (("l", 0.0), ("r", 0.5)):
        q = (phase + versatz) % 1.0
        if q < 0.62:
            x, z = schritt * (0.5 - q / 0.62), 0.0
        else:
            u = (q - 0.62) / 0.38
            x, z = schritt * (-0.5 + weich(u)), hub * math.sin(math.pi * u)
        s = 1.0 if n == "l" else -1.0
        fuss[n] = Vector((x + (vorn or {}).get(n, 0.0), breit * s, z))
    return fuss


# Where each rank carries its weapon hand (vor, aus, hoch) and its free hand
HALTEN = {
    "O_Wachsmund": dict(r=(0.38, 0.16, -0.58)),
    "O_Rauchtraeger": dict(r=(0.16, 0.1, -0.86)),
    "O_Narbenschwester": dict(r=(0.34, 0.12, -0.7)),
}
SCHILD_TIEF = 0.09
GRIFF_WINKEL = 80.0
# Long claws have to curl further to close round a haft
GRIFF_FIGUR = {"O_Narbenschwester": 115.0, "O_Beichtvater": 100.0}
FAUST_INNEN = 0.45
SCHILD_SCHRITT = 0.28
SCHILD_DAUER = 2.0
STAB_DAUER = 7.0
NAME = ""


def halten_arme(p, t, s, schwung=0.0, heben=0.0):
    """Weapon hand where the rank carries it; the other hand folded at the belly (Wachsmund, Rauchtraeger) or held
    a little forward, the cut wrist turned up (Narbenschwester)"""
    v, a, h = HALTEN[NAME]["r"]
    hand = {"r": ziel("r", v + schwung, a, h + heben)}
    if NAME == "O_Narbenschwester":
        hand["l"] = ziel("l", 0.3, 0.05, -0.72)
    else:
        hand["l"] = Vector((0.2 + 0.05 * 0.5, -0.18, 0.1 + 0.28 * 0.5))
    locker(p, "l", t, s)
    return hand


def halten_idle(t):
    p = Pose()
    s = 4.0
    haltung(p, t, s)
    j = ruck(t, 1.3, 0.2)
    halten = huegel(t, 1.35, 1.5, 2.4, 3.1)
    p.dazu("head", wende=-34.0 * max(j, halten), seite=-8.0 * halten)
    p.dazu("spine_03", wende=-6.0 * halten)
    # The censer swings slowly on its own, the others' weapon hand breathes with the chest
    schwung = 0.06 * math.sin(2 * math.pi * t / s * 2) if NAME == "O_Rauchtraeger" else 0.0
    hand = halten_arme(p, t, s, schwung=schwung, heben=0.01 * math.sin(2 * math.pi * t / s))
    nachgreifen(p, t, 2.9)
    sg.glieder(p, 0.0, hand=hand, buckel=0.0)
    return p


def halten_schreiten(t):
    p = Pose()
    d = SCHREITEN_DAUER
    phase = (t / d) % 1.0
    haltung(p, t, d, kopf_schief=10.0, atem_staerke=0.3)
    p.schieben("pelvis", z=-0.012 * abs(math.sin(2 * math.pi * phase)), y=0.012 * math.sin(2 * math.pi * phase))
    p.dazu("pelvis", wende=4.0 * math.sin(2 * math.pi * phase))
    p.dazu("spine_03", wende=-4.0 * math.sin(2 * math.pi * phase))
    p.dazu("head", wende=3.0 * math.sin(2 * math.pi * phase))
    # The weapon goes with the steps: the staff is set forward a little, the censer swings with the walk
    weite = 0.12 if NAME == "O_Rauchtraeger" else 0.035
    hand = halten_arme(p, t, d, schwung=weite * math.sin(2 * math.pi * phase))
    sg.glieder(p, 0.0, hand=hand, fuss=schritte(phase, SCHRITT), buckel=0.0)
    return p


def schild_koerper(p, t, s, tief=1.0):
    """Ducked behind the shield: knees bent, the back bowed forward, the head low but looking up over the rim"""
    p.schieben("pelvis", z=-SCHILD_TIEF * tief, y=0.006 * unruhe(t, s, 1.0))
    p.dazu("pelvis", beuge=9.0 * tief, wende=-10.0)
    p.dazu("spine_02", beuge=6.0 * tief + 1.0 * math.sin(2 * math.pi * t / s))
    p.dazu("spine_03", beuge=5.0 * tief - 1.5 * math.sin(2 * math.pi * t / s), wende=6.0)
    p.dazu("neck_01", beuge=-6.0 * tief)
    p.dazu("head", beuge=-10.0 * tief, seite=6.0 + 2.0 * unruhe(t, s, 7.0), wende=4.0)


def schild_arme(p, t, s, stoss=0.0, tief=1.0):
    """The shield held before the chest, the arm bent behind it; the right fist low at the hip, ready"""
    sink = SCHILD_TIEF * tief
    return {"l": ziel("l", 0.48 + 0.35 * stoss, -0.22, -0.5, sink),
            "r": ziel("r", 0.16, 0.12, -0.76, sink)}


def schild_idle(t):
    p = Pose()
    s = 4.0
    schild_koerper(p, t, s)
    # Watching: a slow look to one side over the rim and back
    blick = huegel(t, 1.0, 1.6, 2.4, 3.2)
    p.dazu("head", wende=-18.0 * blick)
    hand = schild_arme(p, t, s)
    nachgreifen(p, t, 0.3, "l")
    sg.glieder(p, 0.0, hand=hand, fuss={"l": Vector((0.12, 0.05, 0.0)), "r": Vector((-0.12, -0.05, 0.0))}, buckel=0.0)
    return p


def schild_schreiten(t):
    p = Pose()
    d = SCHILD_DAUER
    phase = (t / d) % 1.0
    schild_koerper(p, t, d)
    # Heavy steps: the whole body sinks onto each foot, the shield stays in front
    p.schieben("pelvis", z=-0.02 * abs(math.sin(2 * math.pi * phase)), y=0.02 * math.sin(2 * math.pi * phase))
    p.dazu("spine_03", seite=2.0 * math.sin(2 * math.pi * phase))
    hand = schild_arme(p, t, d)
    hand["l"] += Vector((0.0, 0.0, -0.015 * abs(math.sin(2 * math.pi * phase))))
    fuss = schritte(phase, SCHILD_SCHRITT, hub=0.05, breit=0.05, vorn={"l": 0.06, "r": -0.06})
    sg.glieder(p, 0.0, hand=hand, fuss=fuss, buckel=0.0)
    return p


def stab_arme(p, t, s, vor=0.0, heben=0.0):
    """The long staff upright in the right hand; the left hand stays where it rests on the mantle (the Tripo model
    has it grown into the cloth: lifted, it would tear the mantle open), only the long fingers move"""
    locker(p, "l", t, s)
    return {"r": ziel("r", 0.34 + vor, 0.3, -0.66 + heben), "l": RUHE_HAND["l"] - sg.HAND_STEHEN["l"]}


def stab_idle(t):
    p = Pose()
    s = STAB_DAUER
    haltung(p, t, s, kopf_schief=4.0, atem_staerke=0.6)
    kopf_schwenk(p, t, s)
    nachgreifen(p, t, 4.6)
    sg.glieder(p, 0.0, hand=stab_arme(p, t, s, heben=0.01 * math.sin(2 * math.pi * t / s * 2)), buckel=0.0)
    return p


def stab_gleiten(t):
    p = Pose()
    s = STAB_DAUER
    # Gliding: leaning a little into the way, the body rises and sinks slowly, the head keeps searching
    haltung(p, t, s, kopf_schief=4.0, atem_staerke=0.4)
    p.dazu("pelvis", beuge=4.0)
    p.dazu("spine_02", beuge=3.0)
    p.schieben("pelvis", z=0.02 * math.sin(2 * math.pi * t / s * 2))
    kopf_schwenk(p, t, s, weite=0.7)
    sg.glieder(p, 0.0, hand=stab_arme(p, t, s, vor=0.06), buckel=0.0)
    return p


# ---------------------------------------------------------------- Attacks that keep the weapon in the hand

def hieb(t):
    """Wachsmund (Schlag, hit at 0.6 s): the seal staff lifted over the head, then brought down like a hammer"""
    p = Pose()
    auf = weich(rampe(t, 0.05, 0.45)) * (1 - rampe(t, 0.5, 0.6))
    schlag = weich(rampe(t, 0.48, 0.62)) * (1 - weich(rampe(t, 0.85, 1.3)))
    haltung(p, t, 1.3, kopf_schief=6.0, atem_staerke=0.0)
    p.dazu("spine_03", beuge=-10.0 * auf + 18.0 * schlag, wende=-14.0 * auf + 8.0 * schlag)
    p.dazu("spine_02", beuge=10.0 * schlag)
    p.dazu("head", beuge=-6.0 * auf + 8.0 * schlag)
    v, a, h = HALTEN[NAME]["r"]
    ruhe_ = 1 - max(auf, schlag)
    r = Vector((v, a, h)) * ruhe_ + Vector((0.12, 0.05, 0.35)) * auf + Vector((0.78, -0.05, -0.38)) * schlag
    hand = {"r": ziel("r", *r), "l": Vector((0.25, -0.18, 0.24))}
    locker(p, "l", t, 1.3)
    # The wrist: cocked back over the shoulder while lifting, snapped forward into the blow
    sg.glieder(p, 0.0, hand=hand, fuss={"l": Vector((0.1 * schlag, 0.0, 0.0))}, buckel=0.0,
               hand_winkel={"r": (-25.0 * auf + 65.0 * schlag, 0.0, 0.0)})
    return p


def schnitt(t):
    """Narbenschwester (Kratzen, hit at 0.4 s): the sickle drawn back and cut across in front of her"""
    p = Pose()
    aus = weich(rampe(t, 0.0, 0.28)) * (1 - rampe(t, 0.3, 0.42))
    zug = weich(rampe(t, 0.3, 0.44)) * (1 - weich(rampe(t, 0.55, 0.9)))
    haltung(p, t, 0.9, kopf_schief=8.0, atem_staerke=0.0)
    p.dazu("spine_03", wende=22.0 * aus - 26.0 * zug, beuge=6.0 * zug)
    p.dazu("pelvis", wende=8.0 * aus - 10.0 * zug)
    v, a, h = HALTEN[NAME]["r"]
    ruhe_ = 1 - max(aus, zug)
    r = Vector((v, a, h)) * ruhe_ + Vector((-0.05, 0.5, -0.4)) * aus + Vector((0.7, -0.45, -0.45)) * zug
    hand = {"r": ziel("r", *r), "l": ziel("l", 0.3, 0.05, -0.72)}
    sg.glieder(p, 0.0, hand=hand, buckel=0.0)
    return p


def blutschnitt(t):
    """Narbenschwester (Predigen, spell at 0.9 s): the left wrist held out, the sickle drawn across it, then the
    bleeding hand thrust forward"""
    p = Pose()
    vor = weich(rampe(t, 0.05, 0.45))
    zug = huegel(t, 0.45, 0.6, 0.62, 0.75)
    stoss = huegel(t, 0.82, 0.9, 1.05, 1.4)
    weg = 1 - rampe(t, 1.2, 1.55)
    haltung(p, t, 1.6, kopf_schief=10.0 * (1 - vor), atem_staerke=0.0)
    p.dazu("head", beuge=14.0 * vor * (1 - stoss) - 10.0 * stoss)
    p.dazu("spine_03", beuge=6.0 * vor + 8.0 * stoss)
    links = Vector((0.3, 0.05, -0.72)) * (1 - vor * weg) + Vector((0.5, -0.25, -0.45)) * vor * weg * (1 - stoss) + \
        Vector((0.85, -0.1, -0.25)) * stoss
    v, a, h = HALTEN[NAME]["r"]
    rechts = Vector((v, a, h)) * (1 - vor * weg) + Vector((0.45, -0.05, -0.38)) * vor * weg * (1 - zug) + \
        Vector((0.52, -0.42, -0.48)) * zug
    p.dazu("middle_01_l", beuge=-20.0 * stoss)
    sg.glieder(p, 0.0, hand={"l": ziel("l", *links), "r": ziel("r", *rechts)}, buckel=0.0)
    return p


def schildstoss(t):
    """Siegelwaechter (Schlag, hit at 0.6 s): ducks deeper, then rams the shield forward with a step"""
    p = Pose()
    duck = huegel(t, 0.0, 0.35, 0.45, 0.6)
    stoss = weich(rampe(t, 0.45, 0.62)) * (1 - weich(rampe(t, 0.8, 1.2)))
    schild_koerper(p, t, 1.2, tief=1.0 + 0.6 * duck - 0.3 * stoss)
    p.schieben("pelvis", x=0.12 * stoss)
    p.dazu("spine_02", beuge=6.0 * stoss)
    hand = schild_arme(p, t, 1.2, stoss=stoss, tief=1.0 + 0.6 * duck - 0.3 * stoss)
    fuss = {"l": Vector((0.12 + 0.2 * stoss, 0.05, 0.04 * huegel(t, 0.4, 0.5, 0.55, 0.62))),
            "r": Vector((-0.12, -0.05, 0.0))}
    sg.glieder(p, 0.0, hand=hand, fuss=fuss, buckel=0.0)
    return p


def schwenken(t):
    """Rauchtraeger (Werfen, cloud at 0.6 s): the censer swung back, then up and forward in a wide arc"""
    p = Pose()
    zurueck = weich(rampe(t, 0.0, 0.35)) * (1 - rampe(t, 0.35, 0.6))
    vor = weich(rampe(t, 0.35, 0.62)) * (1 - weich(rampe(t, 0.8, 1.4)))
    haltung(p, t, 1.4, kopf_schief=8.0, atem_staerke=0.0)
    p.dazu("spine_03", wende=16.0 * zurueck - 12.0 * vor, beuge=-6.0 * vor)
    p.dazu("head", beuge=-10.0 * vor)
    v, a, h = HALTEN[NAME]["r"]
    ruhe_ = 1 - max(zurueck, vor)
    r = Vector((v, a, h)) * ruhe_ + Vector((-0.35, 0.18, -0.78)) * zurueck + Vector((0.8, 0.0, -0.05)) * vor
    hand = {"r": ziel("r", *r), "l": Vector((0.2 + 0.025, -0.18, 0.24))}
    locker(p, "l", t, 1.4)
    # Past the top of the swing the censer falls back onto its chain
    sg.glieder(p, 0.0, hand=hand, buckel=0.0, hand_winkel={"r": (50.0 * vor * rampe(t, 0.66, 0.95), 0.0, 0.0)})
    return p


def stab_predigen(t):
    """Beichtvater (Predigen, spell at 0.9 s): the staff raised high with a tremor, then its foot rammed down;
    the left hand opens palm up"""
    p = Pose()
    heben = weich(rampe(t, 0.05, 0.72)) * (1 - rampe(t, 0.82, 0.92))
    stoss = weich(rampe(t, 0.82, 0.92)) * (1 - weich(rampe(t, 1.15, 1.55)))
    zittern = 0.012 * math.sin(2 * math.pi * t * 11.0) * huegel(t, 0.45, 0.55, 0.75, 0.82)
    haltung(p, t, 1.6, kopf_schief=4.0, atem_staerke=0.0)
    p.dazu("neck_01", beuge=-14.0 * heben + 12.0 * stoss)
    p.dazu("head", beuge=-12.0 * heben + 10.0 * stoss)
    rechts = stab_arme(p, t, 1.6)["r"] + Vector((0.05, 0.0, 0.3)) * heben + Vector((0.08, 0.0, -0.1)) * stoss + \
        Vector((0.0, 0.0, zittern))
    # the left hand stays on the mantle (grown into the cloth), only the fingers spread
    links = stab_arme(p, t, 1.6)["l"]
    p.dazu("middle_01_l", beuge=-20.0 * max(heben, stoss))
    # The wrist keeps the staff upright while the arm rises, then drives its foot down and forward
    sg.glieder(p, 0.0, hand={"r": rechts, "l": links}, buckel=0.0, hand_winkel={"r": (40.0 * heben - 20.0 * stoss, 0.0, 0.0)})
    return p


def stabstoss(t):
    """Beichtvater (melee, hit at 0.4 s): the staff's iron foot jabbed forward at the prey, the neck snapping after"""
    p = Pose()
    aus = weich(rampe(t, 0.0, 0.25)) * (1 - rampe(t, 0.25, 0.36))
    stoss = weich(rampe(t, 0.28, 0.42)) * (1 - weich(rampe(t, 0.55, 0.9)))
    haltung(p, t, 0.9, kopf_schief=4.0, atem_staerke=0.0)
    p.dazu("spine_03", beuge=-4.0 * aus + 10.0 * stoss, wende=8.0 * aus - 6.0 * stoss)
    p.dazu("neck_01", beuge=14.0 * ruck(t, 0.4, 0.2))
    rechts = stab_arme(p, t, 0.9)["r"] + Vector((-0.08, 0.0, 0.1)) * aus + Vector((0.3, -0.05, -0.08)) * stoss
    # the staff tips forward with the jab, its foot leading
    sg.glieder(p, 0.0, hand={"r": rechts, "l": stab_arme(p, t, 0.9)["l"]}, buckel=0.0,
               hand_winkel={"r": (-10.0 * aus + 40.0 * stoss, 0.0, 0.0)})
    return p


def stab_tod(t):
    """Beichtvater dies: he sinks down into his mantle and folds forward over the staff. Everything the mantle holds
    (the left hand) goes down with the pelvis, so the cloth does not tear"""
    from mathutils import Matrix
    p = Pose()
    u = weich(rampe(t, 0.1, 1.6))
    knick = ruck(t, 0.05, 0.2)
    unten, vor = -0.62 * u, 22.0 * u
    p.schieben("pelvis", z=unten)
    p.dazu("pelvis", beuge=vor)
    p.dazu("spine_02", beuge=16.0 * u)
    p.dazu("spine_03", beuge=14.0 * u - 8.0 * knick)
    p.dazu("neck_01", beuge=34.0 * u, wende=10.0 * u)
    p.dazu("head", beuge=18.0 * u - 14.0 * knick, seite=12.0 * u)
    becken = Vector(BECKEN)
    dreh = Matrix.Rotation(math.radians(vor), 3, "Y")

    def mit_becken(v):
        return becken + dreh @ (v - becken) + Vector((0.0, 0.0, unten))
    links = mit_becken(RUHE_HAND["l"]) - sg.HAND_STEHEN["l"]
    rechts = mit_becken(sg.HAND_STEHEN["r"] + stab_arme(p, t, 2.0)["r"]) - sg.HAND_STEHEN["r"] + Vector((0.1, 0.0, -0.1)) * u
    sg.glieder(p, 0.0, hand={"l": links, "r": rechts}, buckel=0.0, hand_winkel={"r": (35.0 * u, 0.0, 0.0)})
    return p


# ---------------------------------------------------------------- Character (Boris 2026-11-30)
# "Der Wachsmund ist kraeftig und soll sich wie ein richtiger bulky Gegner bewegen; der Prediger aehnlich wie der
# Magier, nur gruseliger mit seinen Zaubern."

WUCHT_SCHRITT = 0.34
WUCHT_DAUER = 1.5


def wucht_koerper(p, t, s, atem=1.0):
    """Heavy and broad: leaning into the world, the chest heaving, shoulders hunched up, the head low, glaring up"""
    a = math.sin(2 * math.pi * t / s)
    p.dazu("pelvis", beuge=6.0)
    p.dazu("spine_02", beuge=4.0 - 2.0 * atem * a)
    p.dazu("spine_03", beuge=7.0 - 3.0 * atem * a)
    for n, sg_ in SEITEN:
        p.dazu("clavicle_" + n, seite=sg_ * (4.0 + 3.0 * atem * a))
    p.dazu("neck_01", beuge=12.0)
    p.dazu("head", beuge=-14.0 + 2.0 * atem * a, seite=3.0 * unruhe(t, s, 5.0))


def wucht_arme(p, t, s, schwung=0.0, stab=0.0):
    """Arms held away from the bulk of the body; the staff hand carries the seal staff, the other a heavy fist"""
    v, a, h = HALTEN["O_Wachsmund"]["r"]
    p.dazu("middle_01_l", beuge=40.0)
    return {"r": ziel("r", v + stab, a + 0.06, h), "l": ziel("l", 0.08 + schwung, 0.2, -0.8)}


def wucht_idle(t):
    p = Pose()
    s = 4.0
    wucht_koerper(p, t, s, atem=1.4)
    # The weight rolls slowly from one foot to the other; now and then he cracks his neck
    w = math.sin(2 * math.pi * t / s)
    p.schieben("pelvis", y=0.03 * w, z=-0.01 * abs(w))
    p.dazu("pelvis", seite=2.0 * w)
    p.dazu("spine_03", seite=-2.5 * w)
    knack = huegel(t, 2.4, 2.6, 2.75, 3.1)
    p.dazu("head", seite=-16.0 * knack, wende=6.0 * knack)
    fuss = {"l": Vector((0.04, 0.06, 0.0)), "r": Vector((-0.04, -0.06, 0.0))}
    nachgreifen(p, t, 0.6)
    umschauen(p, t, s, 0.5)
    sg.glieder(p, 0.0, hand=wucht_arme(p, t, s), fuss=fuss, buckel=0.0)
    return p


def wucht_schreiten(t):
    p = Pose()
    d = WUCHT_DAUER
    phase = (t / d) % 1.0
    wucht_koerper(p, t, d, atem=0.4)
    # Every footfall lands hard: the body drops onto the foot, then heaves itself up again
    tritt = max(huegel((phase + 0.02) % 1.0, 0.0, 0.04, 0.1, 0.3), huegel((phase + 0.52) % 1.0, 0.0, 0.04, 0.1, 0.3))
    w = math.sin(2 * math.pi * phase)
    p.schieben("pelvis", z=-0.045 * tritt, y=0.04 * w)
    p.dazu("pelvis", wende=8.0 * w, seite=3.0 * w)
    # The shoulders roll against the hips, the head rides the swing
    p.dazu("spine_03", wende=-12.0 * w, seite=-4.0 * w)
    p.dazu("head", wende=6.0 * w, beuge=4.0 * tritt)
    fuss = schritte(phase, WUCHT_SCHRITT, hub=0.06, breit=0.06)
    sg.glieder(p, 0.0, hand=wucht_arme(p, t, d, schwung=-0.14 * w, stab=0.04 * w), fuss=fuss, buckel=0.0)
    return p


def wucht_hieb(t):
    """Wachsmund (Schlag, hit at 0.6 s): winds up with the whole trunk, steps in and smashes the staff down,
    dropping his weight into the blow"""
    p = Pose()
    auf = weich(rampe(t, 0.05, 0.45)) * (1 - rampe(t, 0.5, 0.6))
    schlag = weich(rampe(t, 0.48, 0.62)) * (1 - weich(rampe(t, 0.9, 1.4)))
    wucht_koerper(p, t, 1.4, atem=0.0)
    p.schieben("pelvis", z=-0.08 * schlag, x=0.1 * schlag)
    p.dazu("pelvis", wende=-12.0 * auf + 10.0 * schlag)
    p.dazu("spine_02", beuge=-6.0 * auf + 7.0 * schlag)
    p.dazu("spine_03", beuge=-10.0 * auf + 10.0 * schlag, wende=-24.0 * auf + 14.0 * schlag)
    p.dazu("head", beuge=-8.0 * auf + 10.0 * schlag)
    v, a, h = HALTEN["O_Wachsmund"]["r"]
    ruhe_ = 1 - max(auf, schlag)
    r = Vector((v, a + 0.06, h)) * ruhe_ + Vector((0.05, 0.1, 0.38)) * auf + Vector((1.0, -0.08, -0.62)) * schlag
    hand = {"r": ziel("r", *r), "l": ziel("l", 0.08 + 0.3 * schlag, 0.2 - 0.1 * schlag, -0.8 + 0.2 * schlag)}
    p.dazu("middle_01_l", beuge=40.0)
    fuss = {"l": Vector((0.04 + 0.22 * schlag, 0.06, 0.05 * huegel(t, 0.42, 0.5, 0.55, 0.62))),
            "r": Vector((-0.04 - 0.05 * schlag, -0.06, 0.0))}
    sg.glieder(p, 0.0, hand=hand, fuss=fuss, buckel=0.0, hand_winkel={"r": (-20.0 * auf + 50.0 * schlag, 0.0, 0.0)})
    return p


def wucht_stoss(t):
    """Wachsmund (Kratzen, hit at 0.4 s): a shoulder barge, a short step and the whole bulk thrown forward"""
    p = Pose()
    zieh = huegel(t, 0.0, 0.2, 0.26, 0.32)
    stoss = weich(rampe(t, 0.28, 0.42)) * (1 - weich(rampe(t, 0.55, 0.9)))
    wucht_koerper(p, t, 0.9, atem=0.0)
    p.schieben("pelvis", x=-0.05 * zieh + 0.16 * stoss, z=-0.04 * zieh)
    p.dazu("pelvis", wende=10.0 * zieh - 14.0 * stoss)
    p.dazu("spine_03", wende=14.0 * zieh - 22.0 * stoss, beuge=10.0 * stoss)
    hand = wucht_arme(p, t, 0.9)
    hand["l"] = hand["l"] + Vector((0.18 * stoss, -0.06 * stoss, 0.12 * stoss))
    fuss = {"l": Vector((0.04 + 0.2 * stoss, 0.06, 0.04 * huegel(t, 0.26, 0.32, 0.36, 0.42))), "r": Vector((-0.04, -0.06, 0.0))}
    sg.glieder(p, 0.0, hand=hand, fuss=fuss, buckel=0.0)
    return p


PREDIGER_SCHRITT = 0.32
PREDIGER_DAUER = 1.3


def prediger_kopf(p, t, s):
    """The preacher's head never sits still: tilted, murmuring nods, a small twitch now and then"""
    p.dazu("neck_01", beuge=4.0)
    p.dazu("head", seite=12.0 + 3.0 * unruhe(t, s, 2.0), beuge=3.0 * math.sin(2 * math.pi * t * 1.7) + 5.0 * ruck(t, 0.37 * s, 0.14))


def prediger_idle(t):
    """Like the mage in his stance, hands before the chest, but the long fingers keep crawling as if counting
    words, and the head tilts and murmurs"""
    p = Pose()
    s = 4.0
    haltung(p, t, s, kopf_schief=0.0, atem_staerke=0.8)
    prediger_kopf(p, t, s)
    for n, sg_ in SEITEN:
        p.dazu("middle_01_" + n, beuge=10.0 + 30.0 * (0.5 + 0.5 * math.sin(2 * math.pi * t * (1.3 if n == "l" else 1.1))))
    hand = {"l": ziel("l", 0.32, -0.05, -0.55), "r": ziel("r", 0.3, -0.02, -0.58)}
    hand["l"] += Vector((0.0, 0.0, 0.015 * math.sin(2 * math.pi * t / s)))
    sg.glieder(p, 0.0, hand=hand, buckel=0.0)
    return p


def prediger_gehen(t):
    """A human walk like the mage's, arms swinging, but the head stays tilted and the fingers keep crawling"""
    p = Pose()
    d = PREDIGER_DAUER
    phase = (t / d) % 1.0
    w = math.sin(2 * math.pi * phase)
    haltung(p, t, d, kopf_schief=0.0, atem_staerke=0.2)
    prediger_kopf(p, t, d)
    p.schieben("pelvis", z=-0.015 * abs(math.cos(2 * math.pi * phase)), y=0.015 * w)
    p.dazu("pelvis", wende=6.0 * w)
    p.dazu("spine_03", wende=-7.0 * w, beuge=3.0)
    for n, sg_ in SEITEN:
        p.dazu("middle_01_" + n, beuge=15.0 + 20.0 * (0.5 + 0.5 * math.sin(2 * math.pi * t * 1.6 + sg_)))
    # Arms swing against the legs (left leg forward at phase 0 -> right arm forward)
    hand = {"l": ziel("l", 0.06 - 0.16 * w, 0.06, -0.86), "r": ziel("r", 0.06 + 0.16 * w, 0.06, -0.86)}
    sg.glieder(p, 0.0, hand=hand, fuss=schritte(phase, PREDIGER_SCHRITT, hub=0.08), buckel=0.0)
    return p


def nidgeschoss(t):
    """Prediger (Fire = Nid bolt, released at 0.5 s): like the mage's spark, two fingers drawn back to the shoulder,
    the head jerking sideways, then a snap forward and a flick of the wrist; the other hand claws at the air"""
    p = Pose()
    zieh = weich(rampe(t, 0.05, 0.38)) * (1 - rampe(t, 0.4, 0.5))
    schnapp = weich(rampe(t, 0.42, 0.52)) * (1 - weich(rampe(t, 0.75, 1.1)))
    haltung(p, t, 1.1, kopf_schief=0.0, atem_staerke=0.0)
    p.dazu("head", seite=18.0 * zieh - 10.0 * ruck(t, 0.48, 0.14), beuge=-8.0 * zieh + 8.0 * schnapp)
    p.dazu("spine_03", wende=16.0 * zieh - 14.0 * schnapp, beuge=6.0 * schnapp)
    rechts = Vector((0.3, 0.0, -0.58)) * (1 - max(zieh, schnapp)) + Vector((0.15, -0.25, -0.2)) * zieh + Vector((0.95, -0.05, -0.2)) * schnapp
    links = Vector((0.25, 0.05, -0.6)) + Vector((0.1, 0.1, 0.1)) * zieh
    p.dazu("middle_01_r", beuge=-15.0 * schnapp + 20.0 * zieh)
    p.dazu("middle_01_l", beuge=45.0 * zieh + 20.0)
    sg.glieder(p, 0.0, hand={"r": ziel("r", *rechts), "l": ziel("l", *links)}, buckel=0.0,
               hand_winkel={"r": (-20.0 * zieh + 25.0 * ruck(t, 0.5, 0.2), 0.0, 0.0)})
    return p


def knochenruf(t):
    """Prediger (Earth = line of bone spikes, released at 0.8 s): he stoops, the hand sweeps low over the ground as if
    pulling something up by the roots, then tears it up into the air, the head thrown back"""
    p = Pose()
    buck = weich(rampe(t, 0.05, 0.55)) * (1 - rampe(t, 0.62, 0.82))
    reiss = weich(rampe(t, 0.62, 0.8)) * (1 - weich(rampe(t, 1.05, 1.5)))
    zittern = 0.01 * math.sin(2 * math.pi * t * 12.0) * huegel(t, 0.35, 0.45, 0.58, 0.62)
    haltung(p, t, 1.5, kopf_schief=0.0, atem_staerke=0.0)
    p.schieben("pelvis", z=-0.1 * buck)
    p.dazu("pelvis", beuge=10.0 * buck - 4.0 * reiss)
    p.dazu("spine_02", beuge=14.0 * buck - 8.0 * reiss)
    p.dazu("spine_03", beuge=10.0 * buck - 10.0 * reiss)
    p.dazu("head", beuge=10.0 * buck - 28.0 * reiss, seite=10.0 * reiss)
    rechts = (Vector((0.3, 0.0, -0.58)) * (1 - max(buck, reiss)) + Vector((0.6, 0.0, -1.05)) * buck +
              Vector((0.55, 0.0, 0.25)) * reiss + Vector((0.0, 0.0, zittern)))
    links = Vector((0.25, 0.05, -0.6)) * (1 - max(buck, reiss)) + Vector((0.3, 0.2, -0.9)) * buck + Vector((0.2, 0.35, -0.3)) * reiss
    p.dazu("middle_01_r", beuge=50.0 * buck - 20.0 * reiss)
    p.dazu("middle_01_l", beuge=-15.0 * reiss + 25.0)
    fuss = {"l": Vector((0.12 * buck, 0.04, 0.0)), "r": Vector((-0.06 * buck, -0.04, 0.0))}
    sg.glieder(p, 0.0, hand={"r": ziel("r", *rechts, tief=0.1 * buck), "l": ziel("l", *links, tief=0.1 * buck)}, fuss=fuss,
               buckel=0.0, hand_winkel={"r": (-30.0 * reiss, 0.0, 0.0)})
    return p


def krallenhieb(t):
    """Prediger (melee, hit at 0.4 s): the long dirty nails raked down across the prey"""
    p = Pose()
    auf = weich(rampe(t, 0.0, 0.28)) * (1 - rampe(t, 0.3, 0.4))
    hieb = weich(rampe(t, 0.3, 0.44)) * (1 - weich(rampe(t, 0.55, 0.9)))
    haltung(p, t, 0.9, kopf_schief=10.0, atem_staerke=0.0)
    p.dazu("spine_03", wende=14.0 * auf - 16.0 * hieb, beuge=-4.0 * auf + 10.0 * hieb)
    p.dazu("head", beuge=-10.0 * auf + 12.0 * hieb)
    rechts = Vector((0.3, 0.0, -0.58)) * (1 - max(auf, hieb)) + Vector((0.25, 0.25, 0.15)) * auf + Vector((0.8, -0.35, -0.55)) * hieb
    p.dazu("middle_01_r", beuge=-10.0 * auf + 35.0 * hieb)
    sg.glieder(p, 0.0, hand={"r": ziel("r", *rechts), "l": ziel("l", 0.25, 0.05, -0.6)}, buckel=0.0)
    return p


def brandmal(t):
    """Wachsmund (Brandmal on a sealed prey, hit at 0.45 s): the brand in his left fist thrust forward and down onto
    the kneeling prey, held there pressing a moment, the bulk leaning into it, then torn away"""
    p = Pose()
    stoss = weich(rampe(t, 0.1, 0.42))
    weg = weich(rampe(t, 0.75, 1.05))
    an = stoss * (1 - weg)
    druck = 0.008 * math.sin(2 * math.pi * t * 14.0) * huegel(t, 0.42, 0.48, 0.7, 0.76)
    wucht_koerper(p, t, 1.1, atem=0.0)
    p.dazu("spine_02", beuge=10.0 * an)
    p.dazu("spine_03", beuge=8.0 * an, wende=-12.0 * an)
    p.dazu("head", beuge=10.0 * an)
    p.schieben("pelvis", x=0.06 * an, z=-0.05 * an)
    hand = wucht_arme(p, t, 1.1)
    hand["l"] = ziel("l", 0.08 * (1 - an) + 0.72 * an, 0.2 * (1 - an) - 0.05 * an, -0.8 * (1 - an) - 0.5 * an, 0.05 * an)
    hand["l"] += Vector((0.0, 0.0, druck))
    fuss = {"l": Vector((0.04 + 0.16 * an, 0.06, 0.0)), "r": Vector((-0.04, -0.06, 0.0))}
    sg.glieder(p, 0.0, hand=hand, fuss=fuss, buckel=0.0)
    return p


def blutopfer(t):
    """Narbenschwester (blood sacrifice, the cut at 0.6 s): her left hand seizes the kneeling pilgrim's head, the sickle
    is drawn back and pulled across his throat, then she leans in over the blood"""
    p = Pose()
    greif = weich(rampe(t, 0.05, 0.35)) * (1 - weich(rampe(t, 1.0, 1.35)))
    aus = weich(rampe(t, 0.2, 0.5)) * (1 - rampe(t, 0.5, 0.62))
    zug = weich(rampe(t, 0.5, 0.66)) * (1 - weich(rampe(t, 0.95, 1.35)))
    haltung(p, t, 1.4, kopf_schief=6.0, atem_staerke=0.0)
    p.dazu("spine_02", beuge=8.0 * greif)
    p.dazu("spine_03", beuge=6.0 * greif, wende=14.0 * aus - 18.0 * zug)
    p.dazu("neck_01", beuge=10.0 * greif)
    p.dazu("head", beuge=12.0 * greif + 6.0 * zug, seite=-8.0 * zug)
    v, a, h = HALTEN[NAME]["r"]
    ruhe_ = 1 - max(aus, zug)
    rechts = Vector((v, a, h)) * ruhe_ + Vector((0.3, 0.45, -0.35)) * aus + Vector((0.62, -0.3, -0.38)) * zug
    links = Vector((0.3, 0.05, -0.72)) * (1 - greif) + Vector((0.62, -0.08, -0.32)) * greif
    p.dazu("middle_01_l", beuge=35.0 * greif)
    sg.glieder(p, 0.0, hand={"r": ziel("r", *rechts), "l": ziel("l", *links)}, buckel=0.0,
               fuss={"l": Vector((0.12 * greif, 0.0, 0.0))})
    return p


# Rank -> its own clips (new names: the Unreal Nachtrag skips clips that already exist)
WAFFEN_AKTIONEN = {
    "O_Wachsmund": {"Halten_Idle": (4.0, halten_idle, True), "Halten_Schreiten": (SCHREITEN_DAUER, halten_schreiten, True),
                    "Hieb": (1.3, hieb, False), "Wucht_Idle": (4.0, wucht_idle, True),
                    "Wucht_Schreiten": (WUCHT_DAUER, wucht_schreiten, True), "Wucht_Hieb": (1.4, wucht_hieb, False),
                    "Wucht_Stoss": (0.9, wucht_stoss, False), "Brandmal": (1.1, brandmal, False)},
    "O_Prediger": {"Prediger_Idle": (4.0, prediger_idle, True), "Prediger_Gehen": (PREDIGER_DAUER, prediger_gehen, True),
                   "Nidgeschoss": (1.1, nidgeschoss, False), "Knochenruf": (1.5, knochenruf, False),
                   "Krallenhieb": (0.9, krallenhieb, False)},
    "O_Rauchtraeger": {"Halten_Idle": (4.0, halten_idle, True), "Halten_Schreiten": (SCHREITEN_DAUER, halten_schreiten, True),
                       "Schwenken": (1.4, schwenken, False)},
    "O_Narbenschwester": {"Halten_Idle": (4.0, halten_idle, True), "Halten_Schreiten": (SCHREITEN_DAUER, halten_schreiten, True),
                          "Schnitt": (0.9, schnitt, False), "Blutschnitt": (1.6, blutschnitt, False),
                          "Blutopfer": (1.4, blutopfer, False)},
    "O_Siegelwaechter": {"Schild_Idle": (4.0, schild_idle, True), "Schild_Schreiten": (SCHILD_DAUER, schild_schreiten, True),
                         "Schildstoss": (1.2, schildstoss, False)},
    "O_Beichtvater": {"Stab_Idle": (STAB_DAUER, stab_idle, True), "Stab_Gleiten": (STAB_DAUER, stab_gleiten, True),
                      "Stab_Beschwoeren": (1.6, stab_predigen, False), "Stabstoss": (0.9, stabstoss, False),
                      "Stab_Tod": (2.0, stab_tod, False)},
}

# The weapon in the palm, for the check pictures and for Unreal:
#   (weapon, side, how it is held, grip point on the mesh in metres, palm point in hand lengths along the hand bone
#    (x: palm side for the right hand is -x, for the left +x), reference clip)
# held: "stab" haft upright, "haengt" hangs down from the fist, "schild" face forward, upright
# A second piece of gear in the other hand: the Wachsmund carries the brand (Brandeisen) head down in his left fist
ZWEITE = {
    "O_Wachsmund": ("Brandeisen", "l", "runter", (0.0, 0.0, 0.03), (0.25, 0.85, 0.0), "Wucht_Idle"),
}

WAFFE = {
    "O_Wachsmund": ("Siegelstab", "r", "stab", (0.0, 0.0, 0.08), (-0.25, 0.85, 0.0), "Wucht_Idle"),
    "O_Rauchtraeger": ("Weihrauchfass", "r", "haengt", (0.0, 0.0, 0.0), (-0.2, 0.9, 0.0), "Halten_Idle"),
    "O_Narbenschwester": ("Ritualsichel", "r", "vor", (0.0, 0.0, 0.0), (-0.25, 0.85, 0.0), "Halten_Idle"),
    "O_Siegelwaechter": ("Turmschild", "l", "schild", (0.0, 0.12, 0.22), (0.25, 0.85, 0.0), "Schild_Idle"),
    "O_Beichtvater": ("Siegelkreisstab", "r", "stab", (0.0, 0.0, 0.0), (-0.25, 0.85, 0.0), "Stab_Idle"),
}


def fausthoehle(name, seite, achse, handgelenk, knoechel):
    """Centre of the hole of the closed fist in the current pose (world): the points of the fingers and of the palm's
    front half, seen along the haft axis; their middle is where the haft must run"""
    import numpy as np
    obj = bpy.data.objects[name]
    gruppen = {g.name: g.index for g in obj.vertex_groups}
    hand_g = {gruppen["hand_" + seite]} | {i for n, i in gruppen.items() if n.startswith("daumen_") and n.endswith("_" + seite)}
    # the fingers: the old single bone, or the finger joints of orden_finger.py
    finger_g = {i for n, i in gruppen.items() if n.endswith("_" + seite) and
                (n.startswith("finger_") or n == "middle_01_" + seite)}
    finger_gelenke = ("finger_1_1_" + seite) in gruppen
    bogen_g = {i for n, i in gruppen.items() if n.startswith("finger_") and n.endswith("_" + seite) and
               n.split("_")[2] in ("2", "3")}
    bogen = []
    tiefe = bpy.context.evaluated_depsgraph_get()
    ev = obj.evaluated_get(tiefe)
    m = ev.to_mesh()
    co = np.empty(len(m.vertices) * 3)
    m.vertices.foreach_get("co", co)
    ev.to_mesh_clear()
    Q = co.reshape(-1, 3)
    welt = obj.matrix_world
    hl = (knoechel - handgelenk).length
    punkte = []
    finger, rueck = [], []
    for v in obj.data.vertices:
        wh = wf = 0.0
        for g in v.groups:
            if g.group in hand_g:
                wh += g.weight
            elif g.group in finger_g:
                wf += g.weight
        if wh + wf < 0.6:
            continue
        p = welt @ Vector(Q[v.index])
        if sum(g.weight for g in v.groups if g.group in bogen_g) > 0.6:
            bogen.append(p)
        if wf < 0.3 and (p - handgelenk).dot(knoechel - handgelenk) / (hl * hl) < 0.55:
            continue
        punkte.append(p)
        (finger if wf > 0.5 else rueck).append(p)
    a = achse.normalized()
    mitte = sum(punkte, Vector()) / max(len(punkte), 1)
    # middle across the haft from the outline (bounding middle in the plane), less pulled by dense knuckles
    u = a.orthogonal().normalized()
    w = a.cross(u)
    us = [(p - mitte).dot(u) for p in punkte]
    ws = [(p - mitte).dot(w) for p in punkte]
    quer = mitte + u * (0.5 * (min(us) + max(us))) + w * (0.5 * (min(ws) + max(ws)))
    # With finger joints (orden_finger.py) the curled fingers leave a real tube: find it as the place in the fist's
    # cross-section farthest from every hand point that is still closed in by the hand all round
    if finger_gelenke and len(bogen) > 20:
        # the curled fingers (their middle and outer joints) lie on an arc round the haft: a circle through them,
        # seen along the haft, has the tube's centre as its centre (algebraic circle fit)
        import numpy as np
        B2 = np.array([(p.dot(u), p.dot(w)) for p in bogen])
        A = np.column_stack([2 * B2[:, 0], 2 * B2[:, 1], np.ones(len(B2))])
        loesung = np.linalg.lstsq(A, (B2 ** 2).sum(axis=1), rcond=None)[0]
        cu, cw = loesung[0], loesung[1]
        radius = float(np.sqrt(max(loesung[2] + cu * cu + cw * cw, 0.0)))
        hoehe = sum((p.dot(a) for p in bogen)) / len(bogen)
        quer = u * cu + w * cw + a * hoehe
        gemein.log(name, "Faust: Fingerbogen %.1f cm Radius aus %d Punkten" % (100 * radius, len(bogen)))
    else:
        # The bulk of the hand lies behind the hole: towards the palm, where the curled fingers point
        fm = sum(finger, Vector()) / max(len(finger), 1)
        rm = sum(rueck, Vector()) / max(len(rueck), 1)
        innen = fm - rm
        innen = (innen - a * innen.dot(a)).normalized()
        quer = quer + innen * (FAUST_INNEN * hl)
    gemein.log(name, "Fausthoehle aus %d Punkten, %.1f cm vom Handgelenk" % (len(punkte), 100 * (quer - handgelenk).length))
    return quer


def waffe_anhaengen(name, arm, eintrag=None):
    """Imports the weapon and binds it to the hand bone the way Unreal does; returns the numbers for VaelOrden.cpp.
    Unreal: FRotator(0,0,+-90) on the hand bone maps the mesh X along the hand (bone Y here) and the mesh Z to bone X
    (seen in the game 2026-11-30): A0 = (X->Y, Y->Z, Z->X) (right), A0 Rx(180) (left). The extra turn R (mesh space) is chosen so the weapon sits
    as wanted in the reference clip's first frame."""
    if eintrag is None and name not in WAFFE:
        return None
    waffe, seite, art, griff, hand, ref = eintrag or WAFFE[name]
    from mathutils import Matrix, Quaternion
    ordner_w = os.path.join(gemein.QUELLEN, "Orden", "Waffen", waffe, "export")
    vorher = set(bpy.data.objects)
    for datei in sorted(os.listdir(ordner_w)):
        if datei.startswith("SM_Orden_%s" % waffe) and datei.endswith(".fbx"):
            bpy.ops.import_scene.fbx(filepath=os.path.join(ordner_w, datei))
    teile = [o for o in bpy.data.objects if o not in vorher and o.type == "MESH"]
    for o in bpy.data.objects:
        if o not in vorher and o.type != "MESH":
            bpy.data.objects.remove(o)
    knochen = "hand_" + seite
    a0 = Matrix(((0, 0, 1), (1, 0, 0), (0, 1, 0)))
    if seite == "l":
        a0 = a0 @ Matrix.Rotation(math.radians(180), 3, "X")
    bau.aktion_zeigen(arm, ref)
    bpy.context.scene.frame_set(0)
    bpy.context.view_layer.update()
    pb = arm.pose.bones[knochen]
    bw = (arm.matrix_world.to_3x3() @ pb.matrix.to_3x3()).normalized()
    w0 = bw @ a0
    oben, vorn = Vector((0, 0, 1)), Vector((1, 0, 0))
    if art == "stab":
        d = (w0 @ oben).rotation_difference(oben).to_matrix() @ w0
    elif art == "haengt":
        d = (w0 @ -oben).rotation_difference(-oben).to_matrix() @ w0
    elif art == "runter":
        # carried head down beside the leg (the brand)
        d = (w0 @ oben).rotation_difference(-oben).to_matrix() @ w0
    elif art == "vor":
        # the sickle's haft runs through the fist along the axis the fingers curl about (a fist holds a haft along
        # its knuckle line); of its two directions the one pointing more forward and up
        knick = arm.pose.bones["middle_01_" + seite]
        kruemm = (knick.matrix.to_3x3() @ arm.data.bones["middle_01_" + seite].matrix_local.to_3x3().inverted()) @ Vector((1, 0, 0))
        ziel_ = kruemm.normalized()
        if ziel_.dot(Vector((1.0, 0.0, 0.8))) < 0:
            ziel_ = -ziel_
        d = (w0 @ oben).rotation_difference(ziel_).to_matrix() @ w0
    else:
        # the shield: upright, its face (mesh -Y) forward and turned a little towards the right side it covers
        d = Matrix.Rotation(math.radians(-12), 3, "Z") @ Matrix(((0, -1, 0), (1, 0, 0), (0, 0, 1)))
    r = a0.inverted() @ bw.inverted() @ d
    # The haft goes through the middle of the closed fist (Boris 2026-11-30: "die Waffe sitzt nicht sauber in der
    # Hand"): the posed fingers and the front of the palm wrap round a hole; its centre, seen along the haft
    handgelenk = arm.matrix_world @ pb.head
    knoechel = arm.matrix_world @ arm.pose.bones["middle_01_" + seite].head
    faust = fausthoehle(name, seite, d @ oben, handgelenk, knoechel)
    weltlage = Matrix.Translation(faust) @ d.to_4x4() @ Matrix.Translation(-Vector(griff))
    spitze = arm.matrix_world @ pb.matrix @ Matrix.Translation((0.0, arm.data.bones[knochen].length, 0.0))
    basis = spitze.inverted() @ weltlage
    for o in teile:
        o.data.transform(o.matrix_world)
        o.matrix_world = Matrix.Identity(4)
        o.parent = arm
        o.parent_type = "BONE"
        o.parent_bone = knochen
        o.matrix_parent_inverse = Matrix.Identity(4)
        o.matrix_basis = basis
    # For Unreal: the wanted turn of the mesh in actor space (forward X) and the palm side in hand lengths; the game
    # lines the weapon up once in the reference clip and then keeps it fixed in the hand (Unreal's hand bones are
    # turned differently from these on some rigs, measured 2026-11-30)
    hl = (knoechel - handgelenk).length
    entlang = (faust - handgelenk).dot(knoechel - handgelenk) / (hl * hl)
    seite_v = (faust - handgelenk.lerp(knoechel, entlang)) / hl
    arm.animation_data.action = None
    q = d.to_quaternion()
    # Unreal is Blender with Y mirrored: a turn there is (w, -x, y, -z); points and vectors flip Y, in cm
    ue = dict(turn=(q.w, -q.x, q.y, -q.z), grip=(100 * griff[0], -100 * griff[1], 100 * griff[2]),
              side=(seite_v.x, -seite_v.y, seite_v.z), along=entlang)
    gemein.log(name, "Waffe %s an %s: MakeGrip(FQuat(%.4ff, %.4ff, %.4ff, %.4ff), FVector(%.1ff, %.1ff, %.1ff), "
               "FVector(%.3ff, %.3ff, %.3ff), %.2ff)" % (waffe, knochen, ue["turn"][1], ue["turn"][2], ue["turn"][3],
                                                     ue["turn"][0], *ue["grip"], *ue["side"], ue["along"]))
    return ue


def orden_tod(t):
    """Dying without tearing (Boris 2026-11-30): the knees give way, he sinks onto them and slumps forward over
    himself; the arms hang close to the body all the time, nothing is flung out"""
    from mathutils import Matrix
    p = Pose()
    knie = weich(rampe(t, 0.08, 0.75))
    vor = weich(rampe(t, 0.55, 1.5))
    zuck = ruck(t, 0.05, 0.18)
    unten = -0.42 * knie
    p.schieben("pelvis", z=unten, x=-0.06 * knie)
    p.dazu("pelvis", beuge=10.0 * knie + 18.0 * vor)
    p.dazu("spine_02", beuge=10.0 * vor - 6.0 * zuck)
    p.dazu("spine_03", beuge=14.0 * vor)
    p.dazu("neck_01", beuge=14.0 * vor)
    p.dazu("head", beuge=-18.0 * zuck + 10.0 * vor, seite=12.0 * vor)
    # the feet slide back under him as the shins come down to the ground
    fuss = {n: Vector((-0.32 * knie, 0.0, 0.05 * knie)) for n, _ in SEITEN}
    becken = Vector(BECKEN)
    dreh = Matrix.Rotation(math.radians(10.0 * knie + 18.0 * vor), 3, "Y")
    hand = {}
    for n, s in SEITEN:
        ruhe = sg.HAND_STEHEN[n] + Vector((0.08, -0.03 * s, 0.0))
        hand[n] = becken + dreh @ (ruhe - becken) + Vector((-0.06 * knie, 0.0, unten)) - sg.HAND_STEHEN[n]
        p.dazu("middle_01_" + n, beuge=15.0 * vor)
    sg.glieder(p, 0.0, hand=hand, fuss=fuss, buckel=0.0)
    return p


AKTIONEN = {
    "Orden_Tod": (1.8, orden_tod, False),
    "Orden_Idle": (4.0, orden_idle, True),
    "Beten": (5.0, beten, True),
    "Schreiten": (SCHREITEN_DAUER, schreiten, True),
    "Predigen": (1.6, predigen, False),
}


def main():
    global NAME
    name = sys.argv[sys.argv.index("--") + 1]
    NAME = name
    obj, arm = gemein.oeffnen(name, "03_animationen.blend")
    k = kc.hochskalieren(obj, arm)
    kc.ziele_setzen(arm, name)
    # Fingers closed tight round the haft (Boris 2026-11-30: the weapon must sit cleanly in the fist)
    if name in ZWEITE:
        sg.GRIFF[ZWEITE[name][1]] = dict(seite=GRIFF_WINKEL)
    for seite in list(sg.GRIFF):
        sg.GRIFF[seite] = dict(seite=float(os.environ.get("ORDEN_GRIFF", GRIFF_FIGUR.get(name, GRIFF_WINKEL))))
    for n, s in SEITEN:
        b = arm.data.bones
        sch = b["upperarm_" + n].head_local
        KOERPER[n] = (Vector(sch), (b["lowerarm_" + n].head_local - sch).length + (b["hand_" + n].head_local -
                                                                                b["lowerarm_" + n].head_local).length, s)
    global BECKEN
    BECKEN = tuple(arm.data.bones["pelvis"].head_local)
    for n, _ in SEITEN:
        RUHE_HAND[n] = Vector(arm.data.bones["hand_" + n].head_local)
    aktionen = dict(AKTIONEN)
    aktionen.update(WAFFEN_AKTIONEN.get(name, {}))
    nur = sys.argv[sys.argv.index("--") + 2:]
    for aktion, (dauer, pose, schleife) in aktionen.items():
        bau.backen(name, arm, aktion, dauer, pose, schleife)
    bau.ruhe(arm)
    kc.skalieren(obj, arm, 1.0 / k)
    bpy.context.view_layer.update()
    gemein.speichern(name, "03_animationen.blend")
    waffe_anhaengen(name, arm)
    if name in ZWEITE:
        waffe_anhaengen(name, arm, ZWEITE[name])
    hoehe = max(v.co.z for v in obj.data.vertices)
    for aktion, (dauer, _, _) in aktionen.items():
        if nur and aktion not in nur:
            continue
        n = int(dauer * gemein.FPS)
        bau.clip_pruefen(name, arm, aktion, (0, n // 4, n // 2, 3 * n // 4), (0.15 * hoehe, 0.0, 0.55 * hoehe), 1.15 * hoehe,
                         ("seite", "vorne", "spiel"), 300)
    gemein.log(name, "Orden-Clips fertig; cm/s bei eigenem Tempo: Schreiten %.1f, Schild_Schreiten %.1f, Wucht_Schreiten %.1f, "
               "Prediger_Gehen %.1f" % tuple(100.0 * 2 * a / b / k for a, b in ((SCHRITT, SCHREITEN_DAUER), (SCHILD_SCHRITT, SCHILD_DAUER),
                                                                                 (WUCHT_SCHRITT, WUCHT_DAUER), (PREDIGER_SCHRITT, PREDIGER_DAUER))))


if __name__ == "__main__":
    main()
