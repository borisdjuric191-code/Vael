"""Step 10 (2026-12-07, Boris: "es glänzt viel zu viel und hat ein viel zu steifes Beinmodell, das muss flexibler und
katzenartiger werden"): the standing, walking, running and pouncing clips made anew with the paws placed by two-bone
IK (Tools/Nachtwesen/bau.py, as the Sturmzinnen creatures), on a crouched cat stance.

  - the paws stand where they are set down and do not slide; the legs fold under a body that is carried low
  - front legs: elbow folds back, the wrist lifts the paw and folds it right up behind in the swing, it reaches far
    forward and is set down soft and flat; at the end of the stance the heel of the paw rolls off
  - hind legs: knee forward, hock back; the paw is drawn up and swung close under the body
  - walk: lateral sequence, shoulder blades and hips roll over the leg that carries, the spine snakes, the head glides
    low and level; run: rotary gallop, the spine coils and stretches far; pounce: butt wiggle in a deep crouch, leap,
    land soft (root motion 0.45 m on "wurzel" as before)
Stehen_Idle, Laufen, Rennen and Sprung_Angriff are replaced in arbeit/04_animationen.blend; Tarn_Ruhe and Erwachen stay.
Then 05_export.py and (Unreal) 09_animationen_neu.py.

    blender -b --factory-startup -P skripte/10_katzengang.py [-- bilder]
"""
import math
import os
import sys

import bpy
from mathutils import Vector

HIER = os.path.dirname(os.path.abspath(__file__))
sys.path.append(HIER)
sys.path.append(r"C:\Projekte\Vael\Tools\Nachtwesen")
import vorschau  # noqa: E402
import bau  # noqa: E402
from bau import Pose, huegel, weich, welle  # noqa: E402

ORDNER = vorschau.ORDNER
SCHWEIF = ["schweif_%02d" % (i + 1) for i in range(10)]
RUECKEN = ["wirbel_01", "wirbel_02", "wirbel_03"]
BILDER = "bilder" in sys.argv


class Luchs:
    def __init__(self, arm):
        self.arm = arm
        b = arm.data.bones
        self.beine = {}
        for key in ("vl", "vr", "hl", "hr"):
            vorn = key[0] == "v"
            n = lambda teil: "bein_%s_%s" % (key, teil)
            # IK goes to the wrist / hock (head of the "mittelfuss"); the front elbow bends back, the hind knee forward
            self.beine[key] = dict(oben=n("oben"), unten=n("unten"), ende=n("mittelfuss"), pfote=n("pfote"),
                                   gelenk=b[n("mittelfuss")].head_local.copy(), vorn=vorn,
                                   pol=Vector((-1, 0, 0)) if vorn else Vector((1, 0, 0)))
        self.huefte = b["bein_hl_oben"].head_local.z


def bein(p, l, key, dx=0.0, dz=0.0, dy=0.0, falten=0.0, abrollen=0.0):
    """One leg: the wrist/hock moved by (dx, dy, dz) from rest. falten (0..1) folds the paw up behind it in the swing,
    abrollen (0..1) lifts the heel at the end of the stance (the toes stay on the ground)"""
    bn = l.beine[key]
    if bn["vorn"]:
        # the front paw hangs from the wrist and folds back and up (cat: almost against the forearm)
        rollen, falt = 38 * abrollen, 105 * falten
        hebung = 0.045 * abrollen
    else:
        rollen, falt = 24 * abrollen, 62 * falten
        hebung = 0.035 * abrollen
    ziel = bn["gelenk"] + Vector((dx, dy, dz + hebung))
    p.greifen(bn["oben"], bn["unten"], ziel, bn["pol"], bn["ende"], (rollen + falt, 0.0, 0.0))
    # the toes stay flat on the ground while the heel rolls off, and curl a little in the air
    p.dazu(bn["pfote"], beuge=-rollen + 25 * falten)


def gang(p, l, t, T, phasen, duty, schritt, hub_v, hub_h, ducken):
    """A cyclic gait: every paw is on the ground for duty of the cycle and moves back by schritt under the body"""
    for key, phase in phasen.items():
        u = (t / T + phase) % 1.0
        vorn = key[0] == "v"
        if u < duty:
            q = u / duty
            dx = schritt * (0.5 - q)
            bein(p, l, key, dx=dx, dz=-ducken * 0.0, abrollen=weich((q - 0.72) / 0.28))
        else:
            q = (u - duty) / (1 - duty)
            # lift and fold early, reach late, set down soft: the paw comes down slowly the last bit
            dx = schritt * (-0.5 + weich(q))
            hub = hub_v if vorn else hub_h
            dz = hub * math.sin(math.pi * q) ** 0.8
            falten = math.sin(math.pi * min(1.0, q / 0.82)) ** 1.2
            # the rolled-off heel of the stance's end goes over into the fold (no jump at the lift-off)
            bein(p, l, key, dx=dx, dz=dz, falten=falten, abrollen=1.0 - weich(q / 0.3))


def bein_lage(t, T, phase, duty):
    """(vor, stuetzt, schwingt) of a leg: the foot's place -0.5 back .. 0.5 front, 0..1..0 over stance and swing"""
    u = (t / T + phase) % 1.0
    if u < duty:
        q = u / duty
        return 0.5 - q, math.sin(math.pi * q), 0.0
    q = (u - duty) / (1 - duty)
    return -0.5 + weich(q), 0.0, math.sin(math.pi * q)


def rumpf(p, t, T, phasen, duty, kraft=1.0):
    """The body moves with the legs (Boris 2026-12-07: "der Oberkoerper bleibt steif"; same as Tools/Sturmzinnen
    katzen_rumpf): hips and shoulders each turn with their pair of legs so the spine snakes between them, each girdle
    drops on the side of the leg in the air, the weight sways over the carrying legs; kopf_ruhig then keeps the head
    on course. This lynx has no shoulder-blade bones: the front of the chest (wirbel_03) takes their swing."""
    L = {k: bein_lage(t, T, ph, duty) for k, ph in phasen.items()}
    huefte = -11.0 * kraft * (L["hl"][0] - L["hr"][0])
    schulter = -14.0 * kraft * (L["vl"][0] - L["vr"][0])
    becken_rollen = -4.5 * kraft * (L["hl"][2] - L["hr"][2])
    brust_rollen = -6.0 * kraft * (L["vl"][2] - L["vr"][2])
    p.schieben("becken", y=0.02 * kraft * ((L["hl"][1] + L["vl"][1]) - (L["hr"][1] + L["vr"][1])) * 0.5)
    p.dazu("becken", wende=huefte, seite=becken_rollen)
    p.dazu("wirbel_01", wende=0.25 * (schulter - huefte), seite=-0.3 * becken_rollen)
    p.dazu("wirbel_02", wende=0.4 * (schulter - huefte))
    p.dazu("wirbel_03", wende=0.35 * (schulter - huefte), seite=brust_rollen - 0.7 * becken_rollen)


def nase_zucken(p, t, staerke=1.0, buendel=0.5, tempo=7.0):
    """Quick little twitches of the nose in short bursts, while it scents"""
    stoss = max(0.0, math.sin(2 * math.pi * buendel * t)) ** 2
    p.dazu("nase", beuge=-9 * staerke * stoss * max(0.0, math.sin(2 * math.pi * tempo * t)))


def kopf_ruhig(p, tief, sicht=0.0):
    """The head stays level while the body rolls and snakes under it (a hunting cat)"""
    w = p.winkel
    beuge = sum(w.get(n, (0, 0, 0))[0] for n in RUECKEN + ["becken"])
    seite = sum(w.get(n, (0, 0, 0))[1] for n in RUECKEN + ["becken"])
    wende = sum(w.get(n, (0, 0, 0))[2] for n in RUECKEN + ["becken"])
    p.dazu("hals", beuge=tief - 0.85 * beuge, seite=-0.7 * seite, wende=-0.85 * wende + sicht * 0.4)
    p.dazu("kopf", beuge=-tief * 0.75, wende=sicht * 0.6)


def schweif(p, t, T, amp, haltung=0.0, verzug=0.45, peitsche=0.0):
    """Low, S-curved tail with the tip curling up; a wave runs down it behind the body"""
    for i, n in enumerate(SCHWEIF):
        a = i / (len(SCHWEIF) - 1)
        phase = 2 * math.pi * t / T - i * verzug
        grund = (6 if i < 2 else (-2 if i < 6 else -9)) - haltung * (1 - a)
        p.dazu(n, beuge=grund + peitsche * a * math.sin(2 * phase), wende=amp * (0.4 + a) * math.sin(phase))


def ohren(p, t, T, nach_hinten=0.0):
    for s, k in (("l", 1), ("r", -1)):
        zuck = huegel(t % T, 0.3 * T, 0.33 * T, 0.36 * T, 0.42 * T) if s == "l" else huegel(t % T, 0.7 * T, 0.73 * T, 0.76 * T, 0.82 * T)
        # each ear also turns to its own sounds (Boris 2026-12-07: "die Ohren einzeln bewegen")
        dreh = math.sin(2 * math.pi * t / T + (0.0 if s == "l" else 2.1)) * math.sin(4 * math.pi * t / T + (1.3 if s == "l" else 0.2))
        p.dazu("ohr_%s_01" % s, beuge=-nach_hinten - 6 * zuck, seite=14 * zuck * k, wende=k * 16 * dreh)


# ---------------------------------------------------------------- Clips

def idle(l):
    T = 4.0

    def pose(t):
        p = Pose()
        atem = welle(t, T / 2)
        # stands a little low and loose, the weight shifting from one side to the other
        p.schieben("becken", y=0.008 * welle(t, T, 0.1), z=-0.03 + 0.004 * atem)
        p.dazu("becken", seite=1.5 * welle(t, T, 0.1))
        p.dazu("wirbel_01", beuge=0.8 * atem)
        p.dazu("wirbel_02", beuge=-0.6 * atem)
        p.dazu("wirbel_03", seite=-1.5 * welle(t, T, 0.1))
        for key in l.beine:
            bein(p, l, key)
        kopf_ruhig(p, 4 - 1.5 * atem, sicht=12 * math.sin(2 * math.pi * t / T))
        # the tail never rests: a slow sweep from side to side; the nose scents now and then
        schweif(p, t, T, 6.0, peitsche=1.0)
        nase_zucken(p, t, 0.6)
        ohren(p, t, T)
        return p
    return T, pose, True


def laufen(l):
    """Walk 1.0 s: lateral sequence (left hind, left fore, right hind, right fore), carried low"""
    T = 1.0
    phasen = {"hl": 0.0, "vl": 0.75, "hr": 0.5, "vr": 0.25}

    def pose(t):
        p = Pose()
        w = 2 * math.pi * t / T
        p.schieben("becken", z=-0.055 - 0.01 * math.cos(2 * w))
        p.dazu("becken", beuge=1.0 * math.sin(2 * w))
        p.dazu("wirbel_01", beuge=-0.8 * math.sin(2 * w))
        p.dazu("wirbel_03", beuge=1.5)
        rumpf(p, t, T, phasen, 0.62)
        gang(p, l, t, T, phasen, 0.62, 0.34, 0.11, 0.08, 0.055)
        kopf_ruhig(p, 10)
        schweif(p, t, T, 6.0, haltung=2.0, peitsche=1.2)
        ohren(p, t, T, 3)
        return p
    return T, pose, True


def rennen(l):
    """Run 16/30 s: rotary gallop; the spine coils (hind paws far forward under the belly) and stretches long"""
    T = 16 / 30.0
    phasen = {"hl": 0.0, "hr": 0.92, "vr": 0.58, "vl": 0.48}

    def pose(t):
        p = Pose()
        # coiled as the hind paws land (t = 0), stretched in the air before the front paws come down
        beugen = math.cos(2 * math.pi * (t / T + 0.04))
        p.schieben("becken", x=0.035 * beugen, z=-0.06 + 0.05 * math.sin(2 * math.pi * (t / T - 0.12)))
        p.dazu("becken", beuge=-10 * beugen)
        p.dazu("wirbel_01", beuge=-8 * beugen)
        p.dazu("wirbel_02", beuge=6 * beugen)
        p.dazu("wirbel_03", beuge=10 * beugen)
        rumpf(p, t, T, phasen, 0.34, kraft=0.7)
        gang(p, l, t, T, phasen, 0.34, 0.68, 0.16, 0.14, 0.06)
        kopf_ruhig(p, 7)
        for i, n in enumerate(SCHWEIF):
            a = i / (len(SCHWEIF) - 1)
            p.dazu(n, beuge=-1 + 7 * a * math.sin(2 * math.pi * t / T - i * 0.5), wende=2.0 * math.sin(2 * math.pi * t / T - i * 0.4))
        ohren(p, t, T, 16)
        return p
    return T, pose, True


def sprung(l):
    """Pounce 0.8 s: deep crouch with a butt wiggle, leap, the front paws reach and strike, soft landing 0.45 m ahead"""
    T = 0.8

    def pose(t):
        p = Pose()
        f = t * 30.0
        geduckt = huegel(f, 0, 4, 7, 10)            # crouch, held until the push
        flug = huegel(f, 8, 11, 14, 18)             # off the ground
        vor = 0.45 * weich((f - 7) / 11.0)          # root motion
        p.schieben("wurzel", x=vor)
        wackeln = math.sin(2 * math.pi * f / 3.0) * huegel(f, 1, 3, 5, 7)
        p.schieben("becken", x=-0.05 * geduckt, y=0.012 * wackeln, z=-0.13 * geduckt + 0.12 * flug - 0.04 * huegel(f, 17, 19, 21, 24))
        p.dazu("becken", beuge=6 * geduckt - 8 * flug, seite=4 * wackeln)
        p.dazu("wirbel_01", beuge=-6 * flug)
        p.dazu("wirbel_03", beuge=-4 * geduckt + 5 * flug)
        # paws (armature space, not moved by the root): planted, then reaching and trailing in the air, planted 0.45 m on
        for key, bn in l.beine.items():
            vorn = key[0] == "v"
            if vorn:
                greif = huegel(f, 8, 11, 15, 18)
                bein(p, l, key, dx=0.45 * weich((f - 8) / 9.0) + 0.3 * greif, dz=0.26 * greif, falten=0.25 * greif * (1 - weich((f - 13) / 3)))
            else:
                schub = huegel(f, 9, 11, 14, 19)
                bein(p, l, key, dx=0.45 * weich((f - 10) / 9.0) - 0.22 * schub, dz=0.16 * schub, falten=0.5 * schub)
        kopf_ruhig(p, 6 * geduckt - 6 * flug)
        p.dazu("kiefer", beuge=-25 * huegel(f, 9, 12, 16, 19))
        for s in ("l", "r"):
            p.dazu("ohr_%s_01" % s, beuge=-22 * max(geduckt, flug))
        for i, n in enumerate(SCHWEIF):
            a = i / 9
            p.dazu(n, beuge=6 - 12 * flug * a, wende=6 * a * wackeln)
        return p
    return T, pose, False


def main():
    bpy.ops.wm.open_mainfile(filepath=os.path.join(ORDNER, "arbeit", "04_animationen.blend"))
    arm = bpy.data.objects["Rankenluchs_Skelett"]
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
    l = Luchs(arm)
    for name, bau_clip in (("Stehen_Idle", idle), ("Laufen", laufen), ("Rennen", rennen), ("Sprung_Angriff", sprung)):
        T, pose, schleife = bau_clip(l)
        bau.backen("Rankenluchs", arm, name, T, pose, schleife)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ORDNER, "arbeit", "04_animationen.blend"))
    if BILDER:
        for name, bau_clip, zeiten in (("laufen", laufen, (0.0, 0.25, 0.5, 0.75)), ("rennen", rennen, (0.0, 0.13, 0.27, 0.4)),
                                       ("sprung", sprung, (0.1, 0.27, 0.43, 0.7)), ("stehen", idle, (0.0,))):
            T, pose, _ = bau_clip(l)
            for z in zeiten:
                bau.pose_setzen(arm, pose(z))
                vorschau.rendern("10_%s_%03d_seite" % (name, int(z * 100)), (0.0, -1.0, 0.05), (-0.1, 0.0, 0.42), 1.9)
            bau.pose_setzen(arm, pose(zeiten[0]))
            vorschau.rendern("10_%s_spielkamera" % name, (0.45, -0.8, math.tan(math.radians(50))), (-0.1, 0.0, 0.42), 1.9)


main()
