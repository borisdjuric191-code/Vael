"""Sturmzinnen creatures (2026-12-03), step 3: base clips for the quadruped skeleton of tier_skelett.py.

Feet are placed by two-bone IK (upper leg + lower leg to the wrist/hock), the cannon bone keeps its rest direction
and only tucks in the swing, so hooves and paws stand flat on the ground and do not slide in the stance.
Clips stay in place (the game moves the actor and plays the walk faster or slower to match).

  Stehen_Idle   breathing, weight shifting, head looking about, tail swaying (loop)
  Gehen         four-beat walk (loop)          Rennen   bound/gallop with spine flex (loop)
  Angriff       crouch and lunge (ram, bite)   Stampfen rear up and slam the front hooves down
  Treffer       flinch                         Tod      legs buckle, falls on its side

    blender -b --factory-startup -P Tools/Sturmzinnen/tier_clips.py -- <Name> [bilder]
"""
import math
import os
import sys

import bpy
from mathutils import Vector

HIER = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.path.join(os.path.dirname(HIER), "Nachtwesen"))
sys.path.append(HIER)
import bau  # noqa: E402
import gemein  # noqa: E402
from bau import Pose, huegel, rampe, unruhe, weich, welle  # noqa: E402

# per creature: gait tuning (multipliers on the defaults below)
ART = {
    "Testtier": dict(),
    "Donnerbock": dict(rennen="galopp"),
    "Grollhetzer": dict(rennen="hoppeln", sprung=1.6),
    "Donnerwiesel": dict(rennen="galopp", ruecken=1.6),
    "Grabhirsch": dict(rennen="galopp", gehen_dauer=1.4),
    "Mnemoth": dict(rennen="trab", gehen_dauer=1.9, rennen_dauer=1.0),
    "Schleiermahr": dict(rennen="galopp", gehen_dauer=1.5),
    "Scherbenuhu": dict(vogel=True),
}


class Tier:
    """Rest measures of one skeleton"""

    def __init__(self, arm):
        self.arm = arm
        b = arm.data.bones
        self.beine = {}
        for s in ("l", "r"):
            for vorn, (o, u, e, z, pol) in (
                    (True, ("oberarm_", "unterarm_", "mittelhand_", "zehe_vorne_", (-1, 0, 0))),
                    (False, ("oberschenkel_", "unterschenkel_", "mittelfuss_", "zehe_hinten_", (1, 0, 0)))):
                key = ("v" if vorn else "h") + s
                zehe = b[z + s].tail_local.copy()
                knoten = b[u + s].tail_local.copy()
                self.beine[key] = dict(oben=o + s, unten=u + s, ende=e + s, zehe_bone=z + s, zehe=zehe,
                                       versatz=knoten - zehe, pol=Vector(pol), vorn=vorn)
        # A model standing unevenly (Donnerbock: one front leg raised, one hind leg stepping back): both feet of a
        # pair stand at their middle, on the ground, bent like the standing one, so no gait starts from a raised
        # or stretched leg
        for paar in ("v", "h"):
            l, r = self.beine[paar + "l"], self.beine[paar + "r"]
            steht = l if l["zehe"].z <= r["zehe"].z else r
            x = (l["zehe"].x + r["zehe"].x) / 2
            boden = min(l["zehe"].z, r["zehe"].z)
            for bn in (l, r):
                spiegel = 1.0 if (bn["zehe"].y >= 0) == (steht["zehe"].y >= 0) else -1.0
                bn["zehe"] = Vector((x, bn["zehe"].y, boden))
                bn["versatz"] = Vector((steht["versatz"].x, steht["versatz"].y * spiegel, steht["versatz"].z))
        self.huefte = b["oberschenkel_l"].head_local.z
        self.schulter = b["oberarm_l"].head_local.z
        self.beinhoehe = (self.huefte + self.schulter) / 2
        self.laenge = (b["ruecken_3"].tail_local - b["becken"].head_local).length
        self.hals = sorted([n.name for n in b if n.name.startswith("hals_")])
        self.schwanz = sorted([n.name for n in b if n.name.startswith("schwanz_")], key=lambda n: int(n.split("_")[1]))
        self.ruecken = ["ruecken_1", "ruecken_2", "ruecken_3"]
        self.kiefer = "kiefer" in b
        self.namen = {n.name for n in b}


def fuss(p, tier, key, dx=0.0, dz=0.0, dy=0.0, tuck=0.0):
    """Leg <key> with its toe moved by (dx, dy, dz) from rest; tuck bends the cannon (swing)"""
    bn = tier.beine[key]
    ziel = bn["zehe"] + Vector((dx, dy, dz)) + bn["versatz"]
    # the tucked cannon pulls the toe up and back: the knot goes up with it so the toe does not dig in
    if tuck:
        l = bn["versatz"].length
        ziel.z += l * (1 - math.cos(math.radians(tuck))) * 0.6
    winkel = (tuck if bn["vorn"] else -tuck * 0.6, 0.0, 0.0)
    p.greifen(bn["oben"], bn["unten"], ziel, bn["pol"], bn["ende"], winkel)
    p.dazu(bn["zehe_bone"], beuge=-tuck * 0.5 if bn["vorn"] else tuck * 0.4)


def fluegel(p, tier, schlag=0.0, falten=0.0):
    """Wings, if the creature has them: schlag lifts them about the root (degrees, + up), falten swings the fingers
    back against the body"""
    for s, vz in (("l", 1.0), ("r", -1.0)):
        if "fluegel_%s_1" % s not in tier.namen:
            return
        p.dazu("fluegel_%s_1" % s, seite=vz * schlag)
        p.dazu("fluegel_%s_2" % s, seite=vz * schlag * 0.35)
        for f in ("finger_a", "finger_b"):
            if "%s_%s_1" % (f, s) in tier.namen:
                p.dazu("%s_%s_1" % (f, s), wende=vz * falten, seite=vz * schlag * 0.2)
                p.dazu("%s_%s_2" % (f, s), seite=vz * schlag * 0.15)


def fliegen(tier):
    """Hovering on beating wings: legs folded under, body bobbing against the beat"""
    T = 0.9
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        w = math.sin(2 * math.pi * t / T)               # +1 wings up, -1 down
        p.schieben("wurzel", z=0.55 * h - 0.06 * h * w)
        for key, bn in tier.beine.items():
            vorn = bn["vorn"]
            p.dazu(bn["oben"], beuge=(25 if vorn else -30))
            p.dazu(bn["unten"], beuge=(-55 if vorn else 60))
            p.dazu(bn["ende"], beuge=(45 if vorn else -35))
        for r in tier.ruecken:
            p.dazu(r, beuge=-1.5 * w)
        for hn in tier.hals:
            p.dazu(hn, beuge=(-8 + 3 * w) / len(tier.hals))
        p.dazu("kopf", beuge=6 - 3 * w)
        fluegel(p, tier, schlag=5 + 45 * w, falten=10 * max(0.0, w))
        schwanz_wiegen(p, tier, t, T, 0.5, hoch=-6 + 4 * w)
        return p
    return T, pose, True


def mit_fluegeln(tier, aktion, dauer, pose_bei):
    """The ground clips of a winged creature: wings breathe, lift as it runs, spread when it attacks, droop in death"""
    def pose(t):
        p = pose_bei(t)
        if aktion == "Stehen_Idle":
            fluegel(p, tier, schlag=3 * welle(t, dauer / 2), falten=2 * welle(t, dauer))
        elif aktion == "Gehen":
            fluegel(p, tier, schlag=3 * welle(t, dauer / 2, 0.2))
        elif aktion == "Rennen":
            fluegel(p, tier, schlag=8 + 12 * welle(t, dauer, 0.3))
        elif aktion == "Angriff":
            fluegel(p, tier, schlag=30 * huegel(t, 0.0, 0.45, 0.6, 1.0) - 20 * huegel(t, 0.55, 0.72, 0.85, 1.25))
        elif aktion == "Stampfen":
            fluegel(p, tier, schlag=35 * huegel(t, 0.1, 0.6, 0.7, 0.85) - 15 * huegel(t, 0.83, 0.86, 0.9, 1.2))
        elif aktion == "Treffer":
            fluegel(p, tier, schlag=15 * huegel(t, 0.0, 0.08, 0.15, 0.5), falten=8 * huegel(t, 0.0, 0.08, 0.15, 0.5))
        elif aktion == "Tod":
            fluegel(p, tier, schlag=-35 * rampe(t, 0.3, 1.6), falten=10 * rampe(t, 0.3, 1.6))
        return p
    return pose


def schwanz_wiegen(p, tier, t, schleife, staerke=1.0, hoch=0.0):
    n = len(tier.schwanz)
    for i, sn in enumerate(tier.schwanz):
        f = (i + 1) / max(n, 1)
        p.dazu(sn, wende=staerke * 9 * f * welle(t, schleife, -0.12 * i), beuge=-hoch * f)


def gang(p, tier, t, T, phasen, duty, schritt, hub, tuck):
    """Places the four feet of a cyclic gait; returns the mean swing lift of front and hind (for body pitch)"""
    vorn_hub, hinten_hub = 0.0, 0.0
    for key, phase in phasen.items():
        u = (t / T + phase) % 1.0
        if u < duty:
            q = u / duty
            dx = schritt * (0.5 - q)
            dz, tk = 0.0, 0.0
        else:
            q = (u - duty) / (1 - duty)
            dx = schritt * (-0.5 + weich(q))
            dz = hub * math.sin(math.pi * q)
            tk = tuck * math.sin(math.pi * min(1.0, q * 1.2))
        fuss(p, tier, key, dx=dx, dz=dz, tuck=tk)
        if key[0] == "v":
            vorn_hub += dz / 2
        else:
            hinten_hub += dz / 2
    return vorn_hub, hinten_hub


def idle(tier):
    T = 4.0
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        atmen = welle(t, T / 2)
        p.schieben("becken", x=0.012 * h * unruhe(t, T, 1.0), y=0.015 * h * unruhe(t, T, 2.0), z=0.006 * h * atmen)
        for i, r in enumerate(tier.ruecken):
            p.dazu(r, beuge=0.8 * atmen * (1 if i == 2 else -0.5))
        for i, hn in enumerate(tier.hals):
            p.dazu(hn, wende=6 * unruhe(t, T, 3.0) / len(tier.hals), beuge=4 * unruhe(t, T, 4.0) / len(tier.hals))
        p.dazu("kopf", wende=10 * unruhe(t, T, 5.0), seite=4 * unruhe(t, T, 6.0))
        if tier.kiefer:
            p.dazu("kiefer", beuge=-3 * max(0.0, atmen))
        schwanz_wiegen(p, tier, t, T, 0.8)
        for key in tier.beine:
            fuss(p, tier, key)
        return p
    return T, pose, True


def gehen(tier, dauer):
    T = dauer
    h = tier.beinhoehe
    phasen = {"hl": 0.0, "vl": 0.75, "hr": 0.5, "vr": 0.25}

    def pose(t):
        p = Pose()
        vh, hh = gang(p, tier, t, T, phasen, 0.64, 0.55 * h, 0.12 * h, 45)
        p.schieben("becken", z=-0.015 * h * math.cos(4 * math.pi * t / T), y=0.012 * h * welle(t, T, 0.25))
        for r in tier.ruecken:
            p.dazu(r, wende=1.5 * welle(t, T), beuge=0.4 * welle(t, T / 2))
        for hn in tier.hals:
            p.dazu(hn, beuge=2.5 * welle(t, T / 2, 0.1) / len(tier.hals) * 2)
        p.dazu("kopf", beuge=-2 * welle(t, T / 2, 0.1), wende=3 * unruhe(t, T, 1.0))
        schwanz_wiegen(p, tier, t, T, 1.2)
        return p
    return T, pose, True


def rennen(tier, art, dauer, ruecken_f, sprung_f):
    T = dauer
    h = tier.beinhoehe
    if art == "trab":
        phasen = {"vl": 0.0, "hr": 0.0, "vr": 0.5, "hl": 0.5}
        duty, schritt, hub, beug = 0.5, 0.75 * h, 0.16 * h, 0.0
    elif art == "hoppeln":
        # hare/kangaroo: hind legs push together, front legs land one after the other
        phasen = {"hl": 0.0, "hr": 0.03, "vl": 0.5, "vr": 0.58}
        duty, schritt, hub, beug = 0.3, 1.1 * h, 0.3 * h * sprung_f, 9.0
    else:
        phasen = {"hl": 0.0, "hr": 0.08, "vl": 0.45, "vr": 0.55}
        duty, schritt, hub, beug = 0.36, 1.0 * h, 0.22 * h, 6.0

    def pose(t):
        p = Pose()
        vh, hh = gang(p, tier, t, T, phasen, duty, schritt, hub, 70)
        # spine flex: gathered when the hind legs reach forward, stretched when they push off
        flex = welle(t, T, 0.25) * beug * ruecken_f
        for r in tier.ruecken:
            p.dazu(r, beuge=flex / 3)
        heben = 0.08 * h * (0.5 + 0.5 * welle(t, T, 0.6)) * (sprung_f if art == "hoppeln" else 1.0)
        p.schieben("becken", z=heben)
        p.dazu("becken", beuge=-0.5 * flex)
        for hn in tier.hals:
            p.dazu(hn, beuge=(-6 * welle(t, T, 0.35) - 4) / len(tier.hals))
        p.dazu("kopf", beuge=4 * welle(t, T, 0.35) + 3)
        schwanz_wiegen(p, tier, t, T, 0.6, hoch=6 * welle(t, T, 0.2) + 10)
        if tier.kiefer:
            p.dazu("kiefer", beuge=-6)
        return p
    return T, pose, True


def angriff(tier):
    D = 1.3
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        hol = huegel(t, 0.0, 0.45, 0.55, 0.7)          # crouch back
        stoss = huegel(t, 0.55, 0.72, 0.85, 1.25)      # lunge forward
        p.schieben("becken", x=(-0.1 * hol + 0.22 * stoss) * h, z=(-0.07 * hol - 0.02 * stoss) * h)
        for r in tier.ruecken:
            p.dazu(r, beuge=4 * hol - 2 * stoss)
        for hn in tier.hals:
            p.dazu(hn, beuge=(18 * hol - 8 * stoss) / len(tier.hals))
        p.dazu("kopf", beuge=12 * hol + 18 * stoss)
        if tier.kiefer:
            p.dazu("kiefer", beuge=-25 * huegel(t, 0.4, 0.6, 0.8, 1.0))
        # the front feet step with the lunge, hind feet push
        schritt = 0.35 * h * rampe(t, 0.58, 0.8)
        hub = 0.12 * h * huegel(t, 0.58, 0.68, 0.7, 0.8)
        fuss(p, tier, "vl", dx=schritt, dz=hub, tuck=40 * hub / max(0.12 * h, 1e-6))
        fuss(p, tier, "vr", dx=schritt * 0.8, dz=hub * 0.7)
        fuss(p, tier, "hl")
        fuss(p, tier, "hr")
        schwanz_wiegen(p, tier, t, D, 0.4, hoch=14 * stoss)
        return p
    return D, pose, False


def stampfen(tier):
    D = 1.5
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        auf = huegel(t, 0.1, 0.6, 0.7, 0.85)           # rear up
        schlag = huegel(t, 0.83, 0.86, 0.9, 1.2)       # jolt of the slam
        front = 0.35 * h * auf
        p.schieben("becken", x=-0.08 * h * auf, z=0.05 * h * auf - 0.04 * h * schlag)
        p.dazu("becken", beuge=-14 * auf)
        for r in tier.ruecken:
            p.dazu(r, beuge=-4 * auf + 2 * schlag)
        for hn in tier.hals:
            p.dazu(hn, beuge=(10 * auf - 10 * schlag) / len(tier.hals))
        p.dazu("kopf", beuge=8 * auf + 10 * schlag)
        fuss(p, tier, "vl", dx=0.1 * h * auf, dz=front, tuck=70 * auf)
        fuss(p, tier, "vr", dx=0.08 * h * auf, dz=front * 0.9, tuck=65 * auf)
        fuss(p, tier, "hl")
        fuss(p, tier, "hr")
        schwanz_wiegen(p, tier, t, D, 0.5, hoch=10 * auf)
        return p
    return D, pose, False


def treffer(tier):
    D = 0.55
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        z = huegel(t, 0.0, 0.08, 0.15, 0.5)
        p.schieben("becken", x=-0.05 * h * z, y=0.03 * h * z, z=-0.03 * h * z)
        for r in tier.ruecken:
            p.dazu(r, wende=3 * z, beuge=2 * z)
        for hn in tier.hals:
            p.dazu(hn, beuge=-10 * z / len(tier.hals), wende=8 * z / len(tier.hals))
        p.dazu("kopf", beuge=-10 * z, seite=8 * z)
        if tier.kiefer:
            p.dazu("kiefer", beuge=-15 * z)
        for key in tier.beine:
            fuss(p, tier, key)
        schwanz_wiegen(p, tier, t, D, 0.3, hoch=8 * z)
        return p
    return D, pose, False


def tod(tier):
    D = 2.2
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        knick = rampe(t, 0.0, 0.7)
        fall = rampe(t, 0.5, 1.4)
        # the whole body sinks and rolls onto its right side round the root on the ground
        p.schieben("wurzel", z=-0.35 * h * knick * (1 - fall) - 0.05 * h * fall, y=-0.1 * h * fall)
        p.dazu("wurzel", seite=-78 * fall)
        for key, bn in tier.beine.items():
            vorn = bn["vorn"]
            p.dazu(bn["oben"], beuge=(30 if vorn else -35) * knick + 15 * fall)
            p.dazu(bn["unten"], beuge=(-60 if vorn else 70) * knick)
            p.dazu(bn["ende"], beuge=(50 if vorn else -40) * knick)
        for r in tier.ruecken:
            p.dazu(r, beuge=-3 * fall)
        for hn in tier.hals:
            p.dazu(hn, beuge=(25 * knick - 10 * fall) / len(tier.hals), seite=-12 * fall / len(tier.hals))
        p.dazu("kopf", beuge=15 * knick, seite=-10 * fall)
        if tier.kiefer:
            p.dazu("kiefer", beuge=-20 * rampe(t, 1.3, 1.9))
        for i, sn in enumerate(tier.schwanz):
            p.dazu(sn, beuge=8 * fall, wende=10 * fall * (i + 1) / max(len(tier.schwanz), 1))
        return p
    return D, pose, False


# ---- birds (Scherbenuhu): flies like the Kahlschwinge; the model stands with its wings raised about 45 degrees,
# so a wing lift of -45 holds them level, -80 is the bottom of the downbeat
VOGEL_FLUG = 0.45


def vogel_beine(p, tier, huefte=0.0, knie=0.0, fuss=0.0):
    """thigh forward (+), knee bent (+), toes curled (+), both legs"""
    for s in ("l", "r"):
        p.dazu("oberschenkel_" + s, beuge=-huefte)
        p.dazu("unterschenkel_" + s, beuge=knie)
        p.dazu("mittelfuss_" + s, beuge=-knie * 0.5)
        p.dazu("zehe_hinten_" + s, beuge=fuss)


def vogel_kopf(p, t, T, staerke=1.0):
    """An owl's head does not glide: it holds and snaps to the next listening turn"""
    posen = [(0.0, 0.0), (0.22, 35.0), (0.45, -10.0), (0.7, -40.0), (0.88, 15.0)]
    u = (t / T) % 1.0
    for i, (a, w) in enumerate(posen):
        b, w2 = posen[(i + 1) % len(posen)]
        b = b if b > a else 1.0
        if a <= u < b:
            x = weich(min(1.0, (u - (b - 0.06)) / 0.06)) if u > b - 0.06 else 0.0
            p.dazu("kopf", wende=staerke * (w + (w2 - w) * x))
            return


def vogel_flug(tier, t, T, neigung=0.0, kraft=1.0, schlag=0.36):
    p = Pose()
    ph = (t / schlag) % 1.0
    # down fast (40 %), up slower
    a = math.cos(math.pi * ph / 0.4) if ph < 0.4 else -math.cos(math.pi * (ph - 0.4) / 0.6)
    steigen = -math.sin(2 * math.pi * (ph - 0.3))
    p.schieben("wurzel", z=VOGEL_FLUG + 0.03 * kraft * steigen + 0.02 * unruhe(t, T, 4.0))
    p.dazu("becken", beuge=neigung + 2 * steigen * kraft)
    p.dazu("hals_1", beuge=-neigung * 0.6)
    fluegel(p, tier, schlag=-40 + 38 * a * kraft, falten=8 * max(0.0, a))
    vogel_beine(p, tier, huefte=20 - neigung * 0.5, knie=40, fuss=30)
    schwanz_wiegen(p, tier, t, T, 0.4, hoch=-neigung * 0.3)
    return p


def vogel_clips(tier):
    def stehen(t):
        p = Pose()
        atmen = welle(t, 2.0)
        p.schieben("becken", z=0.004 * atmen)
        p.dazu("ruecken_1", beuge=0.8 * atmen)
        vogel_kopf(p, t, 4.0)
        fluegel(p, tier, schlag=-12 + 3 * atmen, falten=2 * atmen)
        schwanz_wiegen(p, tier, t, 4.0, 0.3)
        return p

    def fliegen(t):
        p = vogel_flug(tier, t, 3.6)
        vogel_kopf(p, t, 3.6, 0.6)
        return p

    def flug_vor(t):
        return vogel_flug(tier, t, 1.44, neigung=40.0, kraft=1.2)

    def angriff(t):
        # swoops at the prey with the talons thrown forward, the wings beating down hard
        hol = huegel(t, 0.0, 0.3, 0.38, 0.5)
        stoss = huegel(t, 0.4, 0.55, 0.7, 1.0)
        p = vogel_flug(tier, t, 1.08, neigung=-15 * hol + 25 * stoss, kraft=1.0 - 0.5 * hol)
        p.schieben("wurzel", x=-0.08 * hol + 0.25 * stoss, z=0.08 * hol - 0.25 * stoss)
        vogel_beine(p, tier, huefte=-10 * hol + 70 * stoss, knie=-30 * stoss, fuss=-40 * stoss + 50 * huegel(t, 0.62, 0.7, 0.8, 0.95))
        fluegel(p, tier, schlag=40 * hol - 30 * stoss)
        return p

    def rufen(t):
        # the call: rears up, wings wide, head thrust forward, the whole body shaking
        hol = huegel(t, 0.0, 0.3, 0.38, 0.5)
        ruf = huegel(t, 0.4, 0.52, 1.2, 1.5)
        zittern = ruf * math.sin(2 * math.pi * t * 13)
        p = vogel_flug(tier, t, 1.62, neigung=-10 * hol + 10 * ruf, kraft=1.0 - 0.8 * ruf)
        p.dazu("ruecken_1", beuge=-10 * hol + 6 * ruf + 1.2 * zittern)
        p.dazu("hals_1", beuge=-14 * hol + 24 * ruf)
        p.dazu("kopf", beuge=-12 * hol - 4 * ruf + 2.5 * zittern, seite=3 * zittern)
        fluegel(p, tier, schlag=25 * hol + 20 * ruf + 2 * zittern, falten=-6 * ruf)
        return p

    def treffer(t):
        z = huegel(t, 0.0, 0.06, 0.1, 0.5)
        p = vogel_flug(tier, 1.0 + t, 3.6, kraft=1.0 - 0.6 * z)
        p.schieben("wurzel", x=-0.08 * z, z=-0.05 * z)
        p.dazu("becken", beuge=-18 * z, seite=10 * z)
        p.dazu("kopf", seite=14 * z, wende=20 * z)
        fluegel(p, tier, schlag=-15 * z, falten=12 * z)
        return p

    def tod(t):
        krampf = huegel(t, 0.0, 0.12, 0.3, 0.6)
        faellt = rampe(t, 0.25, 1.05)
        faellt = faellt * faellt
        liegt = rampe(t, 0.95, 1.2)
        p = vogel_flug(tier, 1.0 + t, 3.6, kraft=1.0 - rampe(t, 0.1, 0.5))
        p.versatz = {}
        p.schieben("wurzel", z=VOGEL_FLUG * (1 - faellt) + 0.06 * liegt, y=-0.05 * liegt)
        p.dazu("wurzel", seite=-75 * liegt)
        fluegel(p, tier, schlag=30 * krampf - 40 * liegt, falten=15 * liegt)
        p.dazu("hals_1", beuge=20 * liegt)
        p.dazu("kopf", wende=30 * liegt, seite=-15 * liegt)
        vogel_beine(p, tier, huefte=30 * krampf + 30 * liegt, knie=50 * krampf, fuss=40 * liegt)
        return p

    return {
        "Stehen_Idle": (4.0, stehen, True),
        "Fliegen": (3.6, fliegen, True),
        "Flug_Vor": (1.44, flug_vor, True),
        "Angriff": (1.08, angriff, False),
        "Rufen": (1.62, rufen, False),
        "Treffer": (0.5, treffer, False),
        "Tod": (2.2, tod, False),
    }


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    name = args[0]
    art = ART.get(name, {})
    # once the creature has its new skin and heat weights (03), clips are baked again on that file, so the skin stays;
    # "neu" starts again from the bare skeleton of step 2
    datei = "03_animationen.blend"
    if "neu" in args or not os.path.exists(gemein.ordner(name, "arbeit", datei)):
        datei = "02_skelett.blend"
    obj, arm = gemein.oeffnen(name, datei)
    if art.get("vogel"):
        tier = type("Vogel", (), {})()
        tier.namen = {b.name for b in arm.data.bones}
        tier.schwanz = sorted([n for n in tier.namen if n.startswith("schwanz_")], key=lambda n: int(n.split("_")[1]))
        clips = vogel_clips(tier)
        for aktion, (dauer, pose_bei, schleife) in clips.items():
            bau.backen(name, arm, aktion, dauer, pose_bei, schleife)
        bau.ruhe(arm)
        gemein.speichern(name, "03_animationen.blend")
        if "bilder" in args:
            bilder(name, obj, arm, {a: c[0] for a, c in clips.items()})
        return
    tier = Tier(arm)
    clips = {
        "Stehen_Idle": idle(tier),
        "Gehen": gehen(tier, art.get("gehen_dauer", 1.2)),
        "Rennen": rennen(tier, art.get("rennen", "galopp"), art.get("rennen_dauer", 0.62), art.get("ruecken", 1.0),
                         art.get("sprung", 1.0)),
        "Angriff": angriff(tier),
        "Stampfen": stampfen(tier),
        "Treffer": treffer(tier),
        "Tod": tod(tier),
    }
    if "fluegel_l_1" in tier.namen:
        clips = {a: (d, mit_fluegeln(tier, a, d, pb), sl) for a, (d, pb, sl) in clips.items()}
        clips["Fliegen"] = fliegen(tier)
    for aktion, (dauer, pose_bei, schleife) in clips.items():
        bau.backen(name, arm, aktion, dauer, pose_bei, schleife)
    bau.ruhe(arm)
    gemein.speichern(name, "03_animationen.blend")
    if "bilder" in args:
        bilder(name, obj, arm, {a: c[0] for a, c in clips.items()})


def bilder(name, obj, arm, dauern):
    """Four frames of every clip from the side and from the game camera (vorschau/clips), framed on the whole body"""
    lo, hi = gemein.grenzen(obj)
    mitte = ((lo.x + hi.x) / 2, arm.data.bones["becken"].head_local.y, hi.z / 2)
    groesse = max(hi.x - lo.x, hi.z) * 1.3
    for aktion, dauer in dauern.items():
        n = int(round(dauer * gemein.FPS))
        bau.clip_pruefen(name, arm, aktion, [0, n // 4, n // 2, (3 * n) // 4], mitte, groesse, ("seite", "spiel"), 300)


if __name__ == "__main__":
    main()
