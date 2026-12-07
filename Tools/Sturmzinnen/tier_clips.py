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
#   akte: clips of its own it plays now and then while it stands (Boris 2026-12-03: every creature moves its own way)
#   schwanz: how far the tail swings (1 = the default)
ART = {
    "Testtier": dict(),
    # the blacksmith ram: shudders, the spikes on its back ring, then shakes its head (steam and heat in the game)
    "Donnerbock": dict(rennen="galopp", akte=["Beben"]),
    # hare and kangaroo: hops slowly on all fours, bounds on the hind legs alone with the front paws held up and the
    # tail swinging against the leap; stands up on its hind legs to look round, scratches its chest
    "Grollhetzer": dict(rennen="kaenguru", gehen="hoppeln", gehen_dauer=0.9, rennen_dauer=0.7, sprung=1.6,
                        schwanz=2.2, ohren=True, akte=["Aufrichten", "Kratzen"]),
    # the long tail wags in wide slow sweeps; it leaps up, rolls into a ball in the air and opens again
    "Donnerwiesel": dict(rennen="galopp", ruecken=1.6, schwanz=2.6, lebhaft=True, akte=["Rolle", "Schnuppern", "Maennchen"]),
    "Grabhirsch": dict(rennen="galopp", gehen_dauer=1.4),
    # massive: the body rolls from side to side over each step, the head and the trunk swing after it
    "Mnemoth": dict(rennen="trab", gehen_dauer=1.9, rennen_dauer=1.0, schwer=True, akte=["Trompeten"]),
    # an elegant horse: arched neck, high-stepping walk, rocking gallop; the wings lie folded along its body and are
    # stretched out now and then; it rears and paws the air with its front hooves
    "Schleiermahr": dict(rennen="galopp", gehen_dauer=1.5, elegant=True, anlegen=(-30.0, 28.0), aufbaeumen=42.0,
                         akte=["Steigen", "Fluegel_Strecken"]),
    "Scherbenuhu": dict(vogel=True),
    # 2026-12-04: the avalanche brute knuckle-walks heavily and roars; the storm hag lopes long and howls the hunt up;
    # the six-legged serpent cat walks low and sniffs (its middle legs follow the front pair in the game skeleton)
    "Lawinenschrat": dict(rennen="trab", gehen_dauer=1.8, rennen_dauer=1.0, schwer=True, akte=["Bruellen", "Beben"]),
    "Sturmhulda": dict(rennen="galopp", gehen_dauer=1.3, rennen_dauer=0.7, ruecken=1.3, akte=["Heulen"]),
    "Bannkatze": dict(rennen="galopp", gehen_dauer=1.2, schwanz=1.6, akte=["Schnuppern"]),
    # 2026-12-06 night: heavy lizard trot; the bull trots on six; the hyena lopes and sniffs; the fox is lively
    "Dornmoloch": dict(rennen="trab", gehen_dauer=1.5, rennen_dauer=1.0, schwanz=1.4, schwer=True),
    "Malachitstier": dict(rennen="trab", gehen_dauer=1.3, rennen_dauer=0.85),
    "Dreirachen": dict(rennen="galopp", gehen_dauer=1.2, akte=["Schnuppern"]),
    "Zunderfuchs": dict(rennen="galopp", lebhaft=True, schwanz=1.8, akte=["Schnuppern"]),
    # 2026-12-07: the leader of the Rankenluchse walks calm and heavy-shouldered, roars the pack together, sniffs
    "Rudelfuehrer": dict(rennen="galopp", gehen_dauer=1.3, rennen_dauer=0.75, schwanz=1.4, katze=True, lauerer=True,
                         akte=["Bruellen", "Schnuppern", "Prankenhieb", "Rankenschuss"]),
    # 2026-12-07: the larger Rankenluchs lies in ambush like the basic one (cat gait, Tarn_Ruhe, Erwachen, Sprung_Angriff)
    "Rankenluchs_Gross": dict(gehen_dauer=1.1, rennen_dauer=0.6, schwanz=1.3, katze=True, lauerer=True, akte=["Schnuppern"]),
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


# acts that move the wings themselves (no folding laid over them)
AKT_EIGENE_FLUEGEL = ("Fluegel_Strecken", "Steigen")


def mit_fluegeln(tier, aktion, dauer, pose_bei):
    """The ground clips of a winged creature: wings breathe, lift as it runs, spread when it attacks, droop in death"""
    def pose(t):
        p = pose_bei(t)
        # folded along the body on the ground; opened as it runs, attacks, rears
        offen = {"Rennen": 0.3, "Angriff": huegel(t, 0.0, 0.45, 0.85, 1.25), "Stampfen": huegel(t, 0.1, 0.5, 0.8, 1.2),
                 "Treffer": 0.3, "Tod": rampe(t, 0.3, 1.0)}.get(aktion, 0.0)
        if aktion not in AKT_EIGENE_FLUEGEL:
            angelegt(p, tier, mehr=offen)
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
    staerke *= getattr(tier, "schwanz_f", 1.0)
    for i, sn in enumerate(tier.schwanz):
        f = (i + 1) / max(n, 1)
        # the wave runs down the tail: the tip follows late (a long tail whips, a short one only sways)
        p.dazu(sn, wende=staerke * 9 * f * welle(t, schleife, -0.12 * i * min(staerke, 2.0)), beuge=-hoch * f)


def angelegt(p, tier, mehr=0.0):
    """A winged quadruped on the ground holds its wings folded along the body (Schleiermahr)"""
    schlag, falten = getattr(tier, "anlegen", (0.0, 0.0))
    if schlag or falten:
        fluegel(p, tier, schlag=schlag * (1 - mehr), falten=falten * (1 - mehr))


def ruessel_pendel(p, tier, t, T, staerke=1.0, hoch=0.0):
    """The Mnemoth's trunk swings after the head like a heavy rope, the tip latest"""
    kette = sorted([n for n in tier.namen if n.startswith("ruessel_")], key=lambda n: int(n.split("_")[1]))
    for i, rn in enumerate(kette):
        f = (i + 1) / max(len(kette), 1)
        p.dazu(rn, wende=staerke * 7 * f * welle(t, T, -0.1 * i), beuge=staerke * 4 * f * welle(t, T / 2, 0.15 - 0.08 * i) - hoch * f)


def gang(p, tier, t, T, phasen, duty, schritt, hub, tuck, vor=None):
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
            dz = (hub[key[0]] if isinstance(hub, dict) else hub) * math.sin(math.pi * q)
            tk = (tuck[key[0]] if isinstance(tuck, dict) else tuck) * math.sin(math.pi * min(1.0, q * 1.2))
        fuss(p, tier, key, dx=dx + (vor or {}).get(key[0], 0.0), dz=dz, tuck=tk)
        # a middle leg pair (Bannkatze): no IK, its chain swings with the opposite hind leg's phase and folds in swing
        mk = {"hr": "mittelbein_l", "hl": "mittelbein_r"}.get(key)
        if mk and mk + "_1" in tier.namen:
            schwing = 0.0 if u < duty else math.sin(math.pi * (u - duty) / (1 - duty))
            vor = (0.5 - u / duty) if u < duty else (-0.5 + weich((u - duty) / (1 - duty)))
            p.dazu(mk + "_1", beuge=-40 * vor * schritt / max(tier.beinhoehe, 0.01))
            p.dazu(mk + "_2", beuge=25 * schwing)
            p.dazu(mk + "_3", beuge=-20 * schwing)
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
        if tier.schwer:
            ruessel_pendel(p, tier, t, T, 0.6)
        if tier.elegant:
            # the horse carries its neck arched even at rest
            for hn in tier.hals:
                p.dazu(hn, beuge=-5 / len(tier.hals))
            p.dazu("kopf", beuge=8)
        ohren_spiel(p, tier, t, T)
        if getattr(tier, "katze", False):
            # a cat stands a little low and loose, the weight swaying from side to side
            p.schieben("becken", z=-0.035 * h, y=0.012 * h * welle(t, T, 0.1))
            p.dazu("becken", seite=1.5 * welle(t, T, 0.1))
            # the tail never rests: a slow sweep from side to side over the whole loop, and the nose scents now and then
            schwanz_wiegen(p, tier, t, T, 1.4)
            nase_zucken(p, tier, t, 0.5)
        for key in tier.beine:
            fuss(p, tier, key)
        return p
    return T, pose, True


# ---------------------------------------------------------------- Cats (Rankenluchs family, 2026-12-07)
# Boris: "flexibler und katzenartiger": carried low, the legs folding softly under the body, paws folded far up in the
# swing; the same principle as Tools/Rankenluchs/10_katzengang.py for the basic lynx

def bein_lage(t, T, phase, duty):
    """Where a leg of a cyclic gait is: (vor, stuetzt, schwingt) with vor the foot's place from -0.5 (back) to 0.5
    (front), stuetzt 0..1..0 over its stance (most weight in the middle), schwingt 0..1..0 over its swing"""
    u = (t / T + phase) % 1.0
    if u < duty:
        q = u / duty
        return 0.5 - q, math.sin(math.pi * q), 0.0
    q = (u - duty) / (1 - duty)
    return -0.5 + weich(q), 0.0, math.sin(math.pi * q)


def katzen_rumpf(p, tier, t, T, phasen, duty, kraft=1.0, kopf_ruhig=1.0):
    """The body of a walking cat (Boris 2026-12-07: "die Beine bewegen sich, aber der Oberkoerper bleibt steif"):
      - the shoulder blades swing with their forelegs (the leg reaches forward from the blade, not from a fixed
        shoulder) and stand up over the back while their leg carries the weight
      - pelvis and shoulder girdle each turn with their pair of legs, so the spine snakes from side to side between
        them, and each drops a little on the side of the leg in the air
      - the weight sways over the legs that carry it
      - the neck takes the turning of the shoulders back out, so the head glides straight on, its eyes on the prey
    The feet are IK targets fixed in space, so all of this moves the body over planted paws."""
    h = tier.beinhoehe
    L = {k: bein_lage(t, T, ph, duty) for k, ph in phasen.items()}
    # turning of hips and shoulders (degrees): a leg forward brings its side of the girdle forward
    huefte = -11.0 * kraft * (L["hl"][0] - L["hr"][0])
    schulter = -13.0 * kraft * (L["vl"][0] - L["vr"][0])
    # dropping on the swinging side, rolling over the carrying one
    becken_rollen = -4.5 * kraft * (L["hl"][2] - L["hr"][2])
    brust_rollen = -5.0 * kraft * (L["vl"][2] - L["vr"][2])
    # weight sways towards the side whose legs carry
    seitlich = 0.03 * h * kraft * ((L["hl"][1] + L["vl"][1]) - (L["hr"][1] + L["vr"][1])) * 0.5
    p.schieben("becken", y=seitlich)
    p.dazu("becken", wende=huefte, seite=becken_rollen)
    r = tier.ruecken
    # the spine carries the shoulders' turn and roll on top of the hips' (the angles add down the chain)
    p.dazu(r[0], wende=0.25 * (schulter - huefte), seite=-0.3 * becken_rollen)
    p.dazu(r[1], wende=0.4 * (schulter - huefte))
    p.dazu(r[2], wende=0.35 * (schulter - huefte), seite=brust_rollen - 0.7 * becken_rollen)
    # shoulder blades: swing with their leg and rise over the back while it carries
    for s in ("l", "r"):
        sb = "schulterblatt_" + s
        if sb in tier.namen:
            vor, stuetzt, _ = L["v" + s]
            p.dazu(sb, beuge=-26.0 * kraft * vor)
            p.schieben(sb, z=0.035 * h * kraft * stuetzt)
    # the head stays on course: the neck turns and rolls back what the shoulders did
    n = max(len(tier.hals), 1)
    for hn in tier.hals:
        p.dazu(hn, wende=-kopf_ruhig * schulter * 0.75 / n, seite=-kopf_ruhig * brust_rollen * 0.6 / n)
    p.dazu("kopf", wende=-kopf_ruhig * schulter * 0.25, seite=-kopf_ruhig * brust_rollen * 0.4)


def katze_gehen(tier, dauer):
    T = dauer
    h = tier.beinhoehe
    phasen = {"hl": 0.0, "vl": 0.75, "hr": 0.5, "vr": 0.25}
    duty, schritt, hub, tuck = 0.62, 0.95 * h, 0.17 * h, 85   # a long, gliding cat stride
    gemein.log(tier.name, "  Gehen (Katze): %.0f cm/s Bodentempo" % (100 * schritt / (duty * T)))

    def pose(t):
        p = Pose()
        w = 2 * math.pi * t / T
        # front paws step out ahead of the shoulder: swept back as far as behind it, the low-carried foreleg ran out of
        # reach at the end of the stance and snapped from straight to folded
        gang(p, tier, t, T, phasen, duty, schritt, hub, tuck, vor={"v": 0.14 * h})
        # carried low; the hips rise a little over each carrying hind leg (twice a stride), the back sags between
        p.schieben("becken", z=-0.09 * h - 0.014 * h * math.cos(2 * w))
        katzen_rumpf(p, tier, t, T, phasen, duty)
        r = tier.ruecken
        p.dazu(r[1], beuge=1.5 * math.cos(2 * w + 0.6))
        # the head glides low and level, the neck stretched forward
        for hn in tier.hals:
            p.dazu(hn, beuge=(10.0 + 2.0 * math.cos(2 * w + 1.2)) / len(tier.hals))
        p.dazu("kopf", beuge=-9.0 - 2.0 * math.cos(2 * w + 1.2))
        # the tail sweeps from side to side, a wave running out to its tip
        schwanz_wiegen(p, tier, t, T, 1.8, hoch=-3)
        ohren_spiel(p, tier, t, T)
        return p
    return T, pose, True


def katze_rennen(tier, dauer):
    """Rotary gallop: the spine coils (hind paws far forward under the belly) and stretches long"""
    T = dauer
    h = tier.beinhoehe
    phasen = {"hl": 0.0, "hr": 0.08, "vr": 0.42, "vl": 0.52}
    # the hind hock must stay well below the hip in the swing: with the front's lift and fold it rose to hip height
    # and ran through the hip (the knee flipped, a 150 degree jolt)
    duty, schritt = 0.34, 1.0 * h
    hub, tuck = {"v": 0.24 * h, "h": 0.1 * h}, {"v": 95, "h": 40}
    gemein.log(tier.name, "  Rennen (Katze): %.0f cm/s Bodentempo" % (100 * schritt / (duty * T)))

    def pose(t):
        p = Pose()
        gang(p, tier, t, T, phasen, duty, schritt, hub, tuck, vor={"v": 0.22 * h})
        # in the gallop the blades swing far and the girdles turn less (both legs of a pair move nearly together)
        katzen_rumpf(p, tier, t, T, phasen, duty, kraft=0.8, kopf_ruhig=0.8)
        beugen = math.cos(2 * math.pi * (t / T + 0.04))
        p.schieben("becken", x=0.05 * h * beugen, z=-0.09 * h + 0.08 * h * math.sin(2 * math.pi * (t / T - 0.12)))
        p.dazu("becken", beuge=-10 * beugen)
        r = tier.ruecken
        p.dazu(r[0], beuge=-8 * beugen)
        p.dazu(r[1], beuge=6 * beugen)
        p.dazu(r[2], beuge=10 * beugen)
        for hn in tier.hals:
            p.dazu(hn, beuge=(8 - 8 * beugen) / len(tier.hals))
        p.dazu("kopf", beuge=-4 + 6 * beugen)
        schwanz_wiegen(p, tier, t, T, 0.5, hoch=2)
        if tier.kiefer:
            p.dazu("kiefer", beuge=-6)
        return p
    return T, pose, True


def katze_lauern(tier):
    """Tarn_Ruhe: lies flat in the undergrowth, forelegs stretched out in front, hind legs folded under, head low between
    the paws, the tail laid along the ground; very slight breathing (loop)"""
    T = 2.0
    h = tier.beinhoehe

    def pose(t):
        p = lauer_pose(tier)
        atem = welle(t, T)
        p.schieben("becken", z=0.006 * h * atem)
        p.dazu(tier.ruecken[1], beuge=0.8 * atem)
        schwanz_wiegen(p, tier, t, T, 0.25)
        return p
    return T, pose, True


LAUER_HALS = 14.0   # neck bend lying in wait: head low and forward, not tucked into the chest


def lauer_pose(tier):
    h = tier.beinhoehe
    p = Pose()
    p.schieben("becken", z=-0.55 * h, x=-0.05 * h)
    p.dazu("becken", beuge=4)
    for hn in tier.hals:
        p.dazu(hn, beuge=LAUER_HALS / len(tier.hals))
    p.dazu("kopf", beuge=-6)
    for key in ("vl", "vr"):
        fuss(p, tier, key, dx=0.42 * h, dz=0.0)
    for key in ("hl", "hr"):
        fuss(p, tier, key, dx=0.22 * h, dz=-0.02 * h, tuck=30)
    for i, sn in enumerate(tier.schwanz):
        p.dazu(sn, beuge=(40 if i == 0 else 6), wende=12 * (i + 1) / len(tier.schwanz))
    for o in ("ohr_l", "ohr_r", "ohren"):
        if o in tier.namen:
            p.dazu(o, beuge=-15)
    return p


def mischen(a, b, s):
    """Blends two poses (angles, offsets and the IK jobs, which must be the same legs in the same order)"""
    p = Pose()
    for n in set(a.winkel) | set(b.winkel):
        wa, wb = a.winkel.get(n, (0, 0, 0)), b.winkel.get(n, (0, 0, 0))
        p.winkel[n] = tuple(x + (y - x) * s for x, y in zip(wa, wb))
    for n in set(a.versatz) | set(b.versatz):
        va, vb = a.versatz.get(n, Vector()), b.versatz.get(n, Vector())
        p.versatz[n] = va.lerp(vb, s)
    for ja, jb in zip(a.ik, b.ik):
        p.ik.append((ja[0], ja[1], ja[2].lerp(jb[2], s), ja[3], ja[4],
                     tuple(x + (y - x) * s for x, y in zip(ja[5], jb[5]))))
    return p


def katze_erwachen(tier):
    """Erwachen 1.0 s: from Tarn_Ruhe to standing; the head comes up first, then the body"""
    D = 1.0
    stehen_pose = idle(tier)[1]
    lauern = lauer_pose(tier)

    def pose(t):
        steh = stehen_pose(0.0)
        a = weich((t - 0.15) / 0.7)
        p = mischen(lauern, steh, a)
        k = weich(t / 0.4)
        for hn in tier.hals:
            p.dazu(hn, beuge=-(LAUER_HALS * (1 - a) - LAUER_HALS * (1 - k)) / len(tier.hals) - 8 * huegel(t, 0.2, 0.4, 0.6, 0.9) / len(tier.hals))
        return p
    return D, pose, False


def katze_ansprung(tier):
    """Sprung_Angriff 0.8 s, in place (the game moves it through the air from 0.17 to 0.55 s): crouch with a butt
    wiggle, the leap with the front paws reaching and striking, the hind legs stretched back, soft landing"""
    D = 0.8
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        f = t * 30.0
        geduckt = huegel(f, 0, 3, 4, 6)
        flug = huegel(f, 5, 7, 14, 17)
        landen = huegel(f, 15, 17, 19, 24)
        wackeln = math.sin(2 * math.pi * f / 2.5) * huegel(f, 0, 1, 3, 5)
        p.schieben("becken", x=-0.08 * h * geduckt + 0.06 * h * flug, y=0.02 * h * wackeln,
                   z=-0.2 * h * geduckt + 0.12 * h * flug - 0.12 * h * landen)
        p.dazu("becken", beuge=8 * geduckt - 10 * flug, seite=4 * wackeln)
        r = tier.ruecken
        p.dazu(r[0], beuge=-6 * flug)
        p.dazu(r[2], beuge=-5 * geduckt + 6 * flug)
        for hn in tier.hals:
            p.dazu(hn, beuge=(14 * geduckt - 10 * flug + 6 * landen) / len(tier.hals))
        p.dazu("kopf", beuge=-8 * geduckt + 10 * flug)
        if tier.kiefer:
            p.dazu("kiefer", beuge=-28 * huegel(f, 7, 10, 15, 19))
        greif = huegel(f, 5, 8, 13, 16)
        schub = huegel(f, 6, 8, 13, 17)
        for key in ("vl", "vr"):
            fuss(p, tier, key, dx=0.55 * h * greif, dz=0.42 * h * greif, tuck=25 * greif)
        for key in ("hl", "hr"):
            fuss(p, tier, key, dx=-0.45 * h * schub, dz=0.3 * h * schub, tuck=70 * schub)
        schwanz_wiegen(p, tier, t, D, 0.4 + wackeln * 0.6, hoch=-10 * flug)
        return p
    return D, pose, False


def katze_prankenhieb(tier):
    """Prankenhieb 0.9 s (Rudelfuehrer): the weight goes back onto the hind legs, the right forepaw rises high, claws
    spread, and slams down and forward (the hit at 0.45 s), then it settles back onto four feet"""
    D = 0.9
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        heben = huegel(t, 0.0, 0.3, 0.32, 0.42)
        schlag = huegel(t, 0.3, 0.45, 0.55, 0.85)
        zurueck = huegel(t, 0.0, 0.28, 0.45, 0.75)
        p.schieben("becken", x=-0.07 * h * zurueck + 0.05 * h * schlag, z=0.04 * h * heben - 0.05 * h * schlag)
        p.dazu("becken", beuge=-5 * heben + 4 * schlag, seite=-3 * heben)
        r = tier.ruecken
        p.dazu(r[2], beuge=-6 * heben + 5 * schlag, wende=-4 * heben)
        for hn in tier.hals:
            p.dazu(hn, beuge=(-6 * heben + 12 * schlag) / len(tier.hals))
        p.dazu("kopf", beuge=4 * heben - 6 * schlag)
        if tier.kiefer:
            p.dazu("kiefer", beuge=-22 * huegel(t, 0.15, 0.3, 0.55, 0.8))
        fuss(p, tier, "vr", dx=0.3 * h * heben + 0.5 * h * schlag, dz=0.5 * h * heben + 0.04 * h * schlag, tuck=50 * heben)
        fuss(p, tier, "vl", dx=-0.05 * h * zurueck)
        for key in ("hl", "hr"):
            fuss(p, tier, key, dx=0.06 * h * zurueck)
        schwanz_wiegen(p, tier, t, D, 0.6, hoch=6 * heben)
        return p
    return D, pose, False


def katze_rankenschuss(tier):
    """Rankenschuss 1.1 s (Rudelfuehrer): braces low, draws the head back into the mane, then throws head and neck
    forward with the jaw wide, the moment the vines shoot out (0.5 s); holds the pull a moment and stands again"""
    D = 1.1
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        spannen = huegel(t, 0.0, 0.35, 0.45, 0.55)
        stoss = huegel(t, 0.42, 0.52, 0.8, 1.05)
        p.schieben("becken", x=-0.06 * h * spannen + 0.04 * h * stoss, z=-0.08 * h * spannen - 0.05 * h * stoss)
        p.dazu("becken", beuge=3 * spannen)
        r = tier.ruecken
        p.dazu(r[2], beuge=6 * spannen - 4 * stoss)
        for hn in tier.hals:
            p.dazu(hn, beuge=(-18 * spannen + 22 * stoss) / len(tier.hals))
        p.dazu("kopf", beuge=10 * spannen - 18 * stoss)
        if tier.kiefer:
            p.dazu("kiefer", beuge=-8 * spannen - 30 * stoss)
        for key in ("vl", "vr"):
            fuss(p, tier, key, dx=0.08 * h * spannen)
        for key in ("hl", "hr"):
            fuss(p, tier, key, dx=-0.04 * h * spannen)
        schwanz_wiegen(p, tier, t, D, 0.5, hoch=-6 * spannen + 10 * stoss)
        for o in ("ohr_l", "ohr_r", "ohren"):
            if o in tier.namen:
                p.dazu(o, beuge=-20 * (spannen + stoss))
        return p
    return D, pose, False


def idle_lebhaft(tier):
    """Donnerwiesel at rest (Boris 2026-12-03: never stiff): the long tail swishes in big S-waves, it sniffs in quick
    bursts, looks left, holds, looks right, ducks a little and shifts its weight; a loop of 6 s"""
    T = 6.0
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        atmen = welle(t, T / 4)
        # looks about: left, hold, right, hold, back (quick turns, like a weasel)
        blick = 38 * (huegel(t, 0.6, 0.85, 1.6, 1.85) - huegel(t, 2.7, 2.95, 3.8, 4.05)) + 14 * huegel(t, 4.6, 4.8, 5.2, 5.5)
        heben = huegel(t, 0.6, 0.85, 1.6, 1.85) + huegel(t, 2.7, 2.95, 3.8, 4.05)
        # sniffing: short fast bobs of the nose, three bursts
        schnupf = sum(huegel(t, a, a + 0.08, a + 0.45, a + 0.55) for a in (0.1, 2.2, 4.3)) * math.sin(2 * math.pi * 7.0 * t)
        duck = huegel(t, 4.3, 4.5, 4.9, 5.2)
        p.schieben("becken", x=0.03 * h * unruhe(t, T, 1.0), y=0.04 * h * unruhe(t, T, 2.0) + 0.03 * h * math.sin(2 * math.pi * t / T),
                   z=0.008 * h * atmen - 0.06 * h * duck)
        for i, r in enumerate(tier.ruecken):
            p.dazu(r, beuge=1.2 * atmen * (1 if i == 2 else -0.5) - 3 * duck, wende=4 * math.sin(2 * math.pi * t / T + i))
        for hn in tier.hals:
            p.dazu(hn, wende=blick * 0.5 / len(tier.hals), beuge=(-12 * heben + 6 * duck) / len(tier.hals))
        p.dazu("kopf", wende=blick * 0.5, seite=8 * huegel(t, 1.0, 1.15, 1.4, 1.55) - 8 * huegel(t, 3.1, 3.25, 3.5, 3.65),
               beuge=3.5 * schnupf + 4 * duck)
        if tier.kiefer:
            p.dazu("kiefer", beuge=-2 * abs(schnupf))
        # the tail: big slow S-swishes, a quick flick now and then
        schwanz_wiegen(p, tier, t, T / 2, 1.6, hoch=4 + 6 * heben)
        schwanz_wiegen(p, tier, t, T / 6, 0.5 * (huegel(t, 2.0, 2.1, 2.6, 2.8) + huegel(t, 5.0, 5.1, 5.5, 5.7)))
        for key in tier.beine:
            fuss(p, tier, key)
        return p
    return T, pose, True


def schnuppern(tier):
    """Donnerwiesel: puts its nose to the ground and sniffs along it left and right, the tail up, then looks up"""
    D = 3.2
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        tief = huegel(t, 0.1, 0.45, 2.4, 2.8)
        such = math.sin(2 * math.pi * 0.9 * (t - 0.45)) * huegel(t, 0.45, 0.7, 2.2, 2.4)
        schnupf = math.sin(2 * math.pi * 8.0 * t) * tief
        p.schieben("becken", z=-0.03 * h * tief, x=0.02 * h * tief)
        for r in tier.ruecken:
            p.dazu(r, beuge=6 * tief / len(tier.ruecken), wende=6 * such / len(tier.ruecken))
        for hn in tier.hals:
            p.dazu(hn, beuge=36 * tief / len(tier.hals), wende=22 * such / len(tier.hals))
        p.dazu("kopf", beuge=22 * tief + 3 * schnupf, wende=14 * such - 20 * huegel(t, 2.7, 2.85, 3.0, 3.2))
        nase_zucken(p, tier, t, 0.4 + tief, buendel=1.2)
        schwanz_wiegen(p, tier, t, D / 3, 1.2, hoch=14 * tief)
        stand(p, tier)
        return p
    return D, pose, False


def maennchen(tier):
    """Donnerwiesel: stands straight up on its hind legs like a weasel on watch, front paws hanging at the chest,
    looks quickly left and right, drops down again"""
    D = 3.6
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        auf = huegel(t, 0.15, 0.55, 2.8, 3.25)
        p.schieben("becken", x=-0.08 * h * auf, z=0.12 * h * auf)
        p.dazu("becken", beuge=-62 * auf)
        for r in tier.ruecken:
            p.dazu(r, beuge=-6 * auf)
        if tier.schwanz:
            p.dazu(tier.schwanz[0], beuge=50 * auf)
        schwanz_wiegen(p, tier, t, D / 3, 0.8)
        fuss(p, tier, "hl")
        fuss(p, tier, "hr")
        for s_ in ("l", "r"):
            p.dazu("oberarm_" + s_, beuge=20 * auf)
            p.dazu("unterarm_" + s_, beuge=100 * auf)
            p.dazu("mittelhand_" + s_, beuge=75 * auf)
        blick = 45 * (huegel(t, 0.8, 0.95, 1.4, 1.55) - huegel(t, 1.65, 1.8, 2.3, 2.45))
        for hn in tier.hals:
            p.dazu(hn, beuge=50 * auf / len(tier.hals), wende=blick * 0.4 / len(tier.hals))
        p.dazu("kopf", beuge=18 * auf, wende=blick * 0.6, seite=7 * huegel(t, 1.0, 1.1, 1.3, 1.4))
        return p
    return D, pose, False


def nase_zucken(p, tier, t, staerke=1.0, tempo=7.0, buendel=0.5):
    """A cat's nose twitches while it scents: quick little lifts of the nose bone, in short bursts"""
    if "nase" not in tier.namen:
        return
    stoss = max(0.0, math.sin(2 * math.pi * buendel * t)) ** 2   # 0.5 Hz: whole bursts in loops of 2 and 4 s
    p.dazu("nase", beuge=-9 * staerke * stoss * max(0.0, math.sin(2 * math.pi * tempo * t)), seite=2 * staerke * stoss * math.sin(2 * math.pi * tempo * 0.5 * t))


def ohren_spiel(p, tier, t, T):
    """Long ears (Grollhetzer, one bone for both): two quick flicks per loop and a slow turn to listen"""
    # two ears of their own (Rankenluchs family, Boris 2026-12-07: "die Ohren einzeln bewegen"): each turns to its own
    # sounds at its own time and flicks now and then, never both together
    for s, versatz, vz in (("l", 0.0, 1.0), ("r", 0.43, -1.0)):
        o = "ohr_" + s
        if o not in tier.namen:
            continue
        zuck = huegel(t, (0.18 + versatz) % 1 * T, (0.21 + versatz) % 1 * T, (0.23 + versatz) % 1 * T, (0.27 + versatz) % 1 * T)
        p.dazu(o, wende=vz * (14 * unruhe(t, T, 11.0 + 5 * versatz) + 6 * zuck), seite=vz * 12 * zuck, beuge=-4 * zuck)
    if "ohren" not in tier.namen:
        return
    zuck = huegel(t, 0.22 * T, 0.25 * T, 0.27 * T, 0.31 * T) - huegel(t, 0.64 * T, 0.67 * T, 0.69 * T, 0.73 * T)
    p.dazu("ohren", seite=9 * zuck + 3 * unruhe(t, T, 7.0), beuge=-6 * abs(zuck), wende=8 * unruhe(t, T, 8.0))


def gehen(tier, dauer):
    T = dauer
    h = tier.beinhoehe
    if tier.gehen_art == "hoppeln":
        # a hare's slow hop: both hind legs swing forward together, the front paws touch down one after the other
        phasen = {"hl": 0.0, "hr": 0.02, "vl": 0.5, "vr": 0.56}
        duty, schritt, hub, tuck = 0.5, 0.42 * h, 0.14 * h, 50
    elif tier.elegant:
        # collected walk: high, round steps in front
        phasen = {"hl": 0.0, "vl": 0.75, "hr": 0.5, "vr": 0.25}
        duty, schritt, hub, tuck = 0.62, 0.55 * h, 0.2 * h, 80
    else:
        phasen = {"hl": 0.0, "vl": 0.75, "hr": 0.5, "vr": 0.25}
        duty, schritt, hub, tuck = 0.64, 0.55 * h, 0.12 * h, 45
    gemein.log(tier.name, "  Gehen: %.0f cm/s Bodentempo" % (100 * schritt / (duty * T)))

    def pose(t):
        p = Pose()
        vh, hh = gang(p, tier, t, T, phasen, duty, schritt, hub, tuck)
        if tier.gehen_art == "hoppeln":
            # the body rises with the push of the hind legs and comes down on the front paws
            schub = welle(t, T, 0.1)
            p.schieben("becken", z=0.05 * h * max(0.0, schub), x=0.03 * h * schub)
            p.dazu("becken", beuge=-4 * schub)
            for r in tier.ruecken:
                p.dazu(r, beuge=2.5 * welle(t, T, 0.35))
            for hn in tier.hals:
                p.dazu(hn, beuge=-3 * welle(t, T, 0.4) / len(tier.hals))
            p.dazu("kopf", beuge=3 * welle(t, T, 0.4), wende=4 * unruhe(t, T, 1.0))
            schwanz_wiegen(p, tier, t, T, 0.5, hoch=8 * schub)
            ohren_spiel(p, tier, t, T)
            return p
        if tier.schwer:
            # the weight rolls over the leg that carries it: a slow heavy sway, a deep drop at every footfall
            p.schieben("becken", z=-0.03 * h * math.cos(4 * math.pi * t / T) - 0.01 * h,
                       y=0.035 * h * welle(t, T, 0.25))
            for r in tier.ruecken:
                p.dazu(r, wende=2.5 * welle(t, T), beuge=0.8 * welle(t, T / 2), seite=2.5 * welle(t, T, 0.25))
            for hn in tier.hals:
                p.dazu(hn, beuge=4 * welle(t, T / 2, 0.05) / len(tier.hals) * 2)
            p.dazu("kopf", beuge=-3 * welle(t, T / 2, 0.15), wende=4 * welle(t, T, 0.1))
            ruessel_pendel(p, tier, t, T, 1.6)
            schwanz_wiegen(p, tier, t, T, 1.4)
            return p
        p.schieben("becken", z=-0.015 * h * math.cos(4 * math.pi * t / T), y=0.012 * h * welle(t, T, 0.25))
        for r in tier.ruecken:
            p.dazu(r, wende=1.5 * welle(t, T), beuge=0.4 * welle(t, T / 2))
        if tier.elegant:
            # neck arched, the head nodding softly with each front step, tail carried high
            for hn in tier.hals:
                p.dazu(hn, beuge=(-6 + 2 * welle(t, T / 2, 0.1)) / len(tier.hals))
            p.dazu("kopf", beuge=9 - 2 * welle(t, T / 2, 0.15), wende=2 * unruhe(t, T, 1.0))
            schwanz_wiegen(p, tier, t, T, 0.9, hoch=8)
            return p
        for hn in tier.hals:
            p.dazu(hn, beuge=2.5 * welle(t, T / 2, 0.1) / len(tier.hals) * 2)
        p.dazu("kopf", beuge=-2 * welle(t, T / 2, 0.1), wende=3 * unruhe(t, T, 1.0))
        schwanz_wiegen(p, tier, t, T, 1.2)
        ohren_spiel(p, tier, t, T)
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
    elif art == "kaenguru":
        return kaenguru(tier, dauer, sprung_f)
    else:
        phasen = {"hl": 0.0, "hr": 0.08, "vl": 0.45, "vr": 0.55}
        duty, schritt, hub, beug = 0.36, 1.0 * h, 0.22 * h, 6.0
    gemein.log(tier.name, "  Rennen (%s): %.0f cm/s Bodentempo" % (art, 100 * schritt / (duty * T)))

    def pose(t):
        p = Pose()
        vh, hh = gang(p, tier, t, T, phasen, duty, schritt, hub, 70)
        if tier.elegant:
            # rocking-horse gallop: the forehand lifts as the hind legs land
            p.dazu("becken", beuge=-5 * welle(t, T, 0.1))
        if tier.schwer:
            p.schieben("becken", y=0.02 * h * welle(t, T, 0.25))
            ruessel_pendel(p, tier, t * 2, T, 1.8)
        ohren_spiel(p, tier, t, T)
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


def kaenguru(tier, dauer, sprung_f):
    """Bounding on the hind legs alone (Grollhetzer): both push off together, the body flies, the front paws stay held
    up at the chest, the tail swings up as it takes off and down as it lands, the head stays level"""
    T = dauer
    h = tier.beinhoehe
    duty, schritt = 0.36, 1.15 * h
    flug = 0.2 * h * sprung_f
    gemein.log(tier.name, "  Rennen (kaenguru): %.0f cm/s Bodentempo" % (100 * schritt / (duty * T)))

    def pose(t):
        p = Pose()
        u = (t / T) % 1.0
        if u < duty:
            q = u / duty
            z = -0.07 * h * math.sin(math.pi * q)
            neigung = 9 * math.cos(math.pi * q)         # lands nose down, pushes off nose up
        else:
            q = (u - duty) / (1 - duty)
            z = flug * math.sin(math.pi * q)
            neigung = -9 * math.cos(math.pi * q)
        p.schieben("becken", z=z)
        p.dazu("becken", beuge=neigung - 6)
        for key, versatz in (("hl", 0.0), ("hr", 0.012)):
            v = (u - versatz) % 1.0
            if v < duty:
                q = v / duty
                fuss(p, tier, key, dx=schritt * (0.5 - q), dz=0.0)
            else:
                q = (v - duty) / (1 - duty)
                # the feet swing forward under the flying body, lifted with it
                fuss(p, tier, key, dx=schritt * (-0.5 + weich(q)), dz=0.12 * h * math.sin(math.pi * q) + 0.7 * max(z, 0.0),
                     tuck=55 * math.sin(math.pi * min(1.0, q * 1.2)))
        # front paws held at the chest, rising with the body
        for key, d in (("vl", 0.0), ("vr", 0.03)):
            fuss(p, tier, key, dx=0.1 * h, dz=0.32 * h + max(z, 0.0) + 0.02 * h * welle(t, T, d), tuck=75)
        for r in tier.ruecken:
            p.dazu(r, beuge=-2 * welle(t, T, 0.3))
        for hn in tier.hals:
            p.dazu(hn, beuge=-neigung * 0.4 / len(tier.hals))
        p.dazu("kopf", beuge=-neigung * 0.5 + 3)
        # the tail: a counterweight
        schwanz_wiegen(p, tier, t, T, 0.4, hoch=14 * math.sin(2 * math.pi * (u - 0.15)) + 6)
        ohren_spiel(p, tier, t, T)
        if "ohren" in tier.namen:
            p.dazu("ohren", beuge=12 * max(0.0, math.sin(2 * math.pi * (u - 0.1))))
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
        steil = getattr(tier, "aufbaeumen", 14.0) / 14.0
        front = 0.35 * h * auf * steil
        p.schieben("becken", x=-0.08 * h * auf, z=0.05 * h * auf - 0.04 * h * schlag)
        p.dazu("becken", beuge=-14 * auf * steil)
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


# ---- acts: clips of its own a creature plays now and then while it stands (start and end in the standing pose)

def stand(p, tier, ausser=()):
    for key in tier.beine:
        if key not in ausser:
            fuss(p, tier, key)


def beben(tier):
    """Donnerbock: it plants its feet, a shudder runs through the armour (the spikes ring, steam bursts out in the
    game), then it throws its head from side to side and snorts"""
    D = 2.8
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        auf = huegel(t, 0.15, 0.5, 1.6, 1.9)
        zitter = auf * (math.sin(2 * math.pi * 11 * t) + 0.5 * math.sin(2 * math.pi * 17 * t + 1.0))
        p.schieben("becken", z=-0.025 * h * auf + 0.004 * h * zitter, y=0.004 * h * zitter)
        for i, r in enumerate(tier.ruecken):
            p.dazu(r, wende=0.9 * zitter * (1 if i % 2 else -1), seite=0.7 * zitter, beuge=-2 * auf)
        for hn in tier.hals:
            p.dazu(hn, beuge=10 * auf / len(tier.hals))
        schuetteln = huegel(t, 1.7, 1.85, 2.4, 2.65)
        p.dazu("kopf", beuge=6 * auf, wende=24 * schuetteln * math.sin(2 * math.pi * 3.6 * (t - 1.7)),
               seite=10 * schuetteln * math.sin(2 * math.pi * 3.6 * (t - 1.75)))
        if tier.kiefer:
            p.dazu("kiefer", beuge=-12 * huegel(t, 1.55, 1.65, 1.75, 1.95))
        schwanz_wiegen(p, tier, t, D, 0.4, hoch=6 * auf)
        stand(p, tier)
        return p
    return D, pose, False


def trompeten(tier):
    """Mnemoth: lifts its head, the trunk curls up high, it trumpets (the trunk trembles), and lets it swing down"""
    D = 3.4
    h = tier.beinhoehe
    kette = sorted([n for n in tier.namen if n.startswith("ruessel_")], key=lambda n: int(n.split("_")[1]))

    def pose(t):
        p = Pose()
        hoch = huegel(t, 0.2, 0.9, 2.3, 3.1)
        ruf = huegel(t, 1.0, 1.15, 2.1, 2.3)
        zitter = ruf * math.sin(2 * math.pi * 9 * t)
        p.schieben("becken", x=-0.03 * h * hoch, z=0.015 * h * hoch)
        p.dazu("becken", beuge=-3 * hoch)
        for hn in tier.hals:
            p.dazu(hn, beuge=-9 * hoch / len(tier.hals))
        p.dazu("kopf", beuge=-12 * hoch + 1.2 * zitter)
        # the trunk hangs down: a negative bend swings its end forward and up, more towards the tip
        for i, rn in enumerate(kette):
            f = (i + 1) / max(len(kette), 1)
            p.dazu(rn, beuge=-(18 + 34 * f) * hoch + 2.5 * zitter * f, wende=3 * zitter * f)
        # after the call the trunk swings out and settles
        nach = rampe(t, 2.3, 3.4) * (1 - rampe(t, 2.9, 3.4))
        ruessel_pendel(p, tier, t, 1.1, 2.5 * nach)
        stand(p, tier)
        # it shifts its weight onto the hind legs and lifts one forefoot a little
        fuss(p, tier, "vl", dz=0.06 * h * huegel(t, 0.7, 1.0, 2.0, 2.4), tuck=20 * huegel(t, 0.7, 1.0, 2.0, 2.4))
        schwanz_wiegen(p, tier, t, D, 0.8, hoch=8 * hoch)
        return p
    return D, pose, False


def bruellen(tier):
    """Lawinenschrat: rears its chest up and back (the armour bands spread in the game), then thrusts the head forward
    and roars with the jaw wide open; the whole body trembles with it (the pressure wave in the game)"""
    D = 3.2
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        atmen = huegel(t, 0.2, 1.0, 1.3, 1.5)
        ruf = huegel(t, 1.3, 1.45, 2.5, 2.9)
        zitter = ruf * (math.sin(2 * math.pi * 13 * t) + 0.4 * math.sin(2 * math.pi * 19 * t))
        p.schieben("becken", x=-0.04 * h * atmen + 0.03 * h * ruf, z=0.02 * h * atmen - 0.015 * h * ruf)
        for r in tier.ruecken:
            p.dazu(r, beuge=-4 * atmen + 3 * ruf + 0.5 * zitter)
        for hn in tier.hals:
            p.dazu(hn, beuge=(-8 * atmen + 10 * ruf) / len(tier.hals))
        p.dazu("kopf", beuge=-10 * atmen + 6 * ruf + 1.5 * zitter, wende=1.5 * zitter)
        if tier.kiefer:
            p.dazu("kiefer", beuge=-6 * atmen - 30 * ruf)
        schwanz_wiegen(p, tier, t, D, 0.5)
        stand(p, tier)
        return p
    return D, pose, False


def heulen(tier):
    """Sturmhulda: stretches the neck up and howls to call the hunt, the jaw opens slowly, the head sways"""
    D = 3.0
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        hoch = huegel(t, 0.2, 0.8, 2.2, 2.8)
        ruf = huegel(t, 0.8, 1.0, 2.0, 2.3)
        p.schieben("becken", x=-0.04 * h * hoch, z=-0.03 * h * hoch)
        p.dazu("becken", beuge=-4 * hoch)
        for hn in tier.hals:
            p.dazu(hn, beuge=-22 * hoch / len(tier.hals))
        p.dazu("kopf", beuge=-18 * hoch, wende=4 * ruf * math.sin(2 * math.pi * 0.9 * t))
        if tier.kiefer:
            p.dazu("kiefer", beuge=-20 * ruf)
        schwanz_wiegen(p, tier, t, D, 0.6, hoch=4 * hoch)
        stand(p, tier)
        return p
    return D, pose, False


def steigen(tier):
    """Schleiermahr: rises high on its hind legs, paws the air with the front hooves in turn, wings half open for
    balance, comes down softly"""
    D = 3.6
    h = tier.beinhoehe
    winkel = getattr(tier, "aufbaeumen", 40.0)

    def pose(t):
        p = Pose()
        auf = huegel(t, 0.2, 0.9, 2.7, 3.4)
        p.schieben("becken", x=-0.06 * h * auf, z=-0.05 * h * auf)
        p.dazu("becken", beuge=-winkel * auf)
        for r in tier.ruecken:
            p.dazu(r, beuge=-2 * auf)
        # neck bowed against the rise, head tucked
        for hn in tier.hals:
            p.dazu(hn, beuge=(winkel * 0.35 * auf + 4 * math.sin(2 * math.pi * 1.3 * t) * auf) / len(tier.hals))
        p.dazu("kopf", beuge=12 * auf)
        fuss(p, tier, "hl")
        fuss(p, tier, "hr")
        # the front hooves paw the air: each in turn reaches forward and folds back under
        for s, phase in (("l", 0.0), ("r", 0.5)):
            schlag = auf * math.sin(2 * math.pi * (1.4 * t + phase))
            p.dazu("oberarm_" + s, beuge=(-25 - 30 * schlag) * auf)
            p.dazu("unterarm_" + s, beuge=(20 + 25 * schlag) * auf)
            p.dazu("mittelhand_" + s, beuge=(55 + 40 * schlag) * auf)
        fluegel(p, tier, schlag=20 * auf + 6 * auf * math.sin(2 * math.pi * 1.4 * t), falten=-8 * auf)
        angelegt(p, tier, mehr=auf)
        schwanz_wiegen(p, tier, t, D, 0.6, hoch=-6 * auf)
        return p
    return D, pose, False


def fluegel_strecken(tier):
    """Schleiermahr: unfolds the wings wide, two slow beats, folds them back along its body"""
    D = 4.0

    def pose(t):
        p = Pose()
        offen = huegel(t, 0.3, 1.1, 2.9, 3.7)
        schlag = offen * huegel(t, 1.2, 1.4, 2.5, 2.8) * math.sin(2 * math.pi * (t - 1.2) / 0.7)
        fluegel(p, tier, schlag=25 * offen + 18 * schlag, falten=-22 * offen + 6 * max(0.0, schlag))
        angelegt(p, tier, mehr=offen)
        p.schieben("becken", z=0.01 * tier.beinhoehe * schlag)
        for hn in tier.hals:
            p.dazu(hn, beuge=-4 * offen / len(tier.hals))
        p.dazu("kopf", beuge=6 - 4 * offen, wende=10 * offen * math.sin(2 * math.pi * t / D))
        schwanz_wiegen(p, tier, t, D, 0.6, hoch=6 * offen)
        stand(p, tier)
        return p
    return D, pose, False


def aufrichten(tier):
    """Grollhetzer: sits up on its hind legs and tail like a hare, front paws hanging at the chest, looks about with
    its ears turning, drops back on all fours"""
    D = 4.2
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        auf = huegel(t, 0.2, 0.8, 3.2, 3.8)
        p.schieben("becken", x=-0.04 * h * auf, z=0.06 * h * auf)
        p.dazu("becken", beuge=-38 * auf)
        for r in tier.ruecken:
            p.dazu(r, beuge=-3 * auf)
        # the tail stays on the ground behind it as a prop
        if tier.schwanz:
            p.dazu(tier.schwanz[0], beuge=34 * auf)
        schwanz_wiegen(p, tier, t, D, 0.4)
        fuss(p, tier, "hl")
        fuss(p, tier, "hr")
        for s in ("l", "r"):
            p.dazu("oberarm_" + s, beuge=12 * auf)
            p.dazu("unterarm_" + s, beuge=95 * auf)
            p.dazu("mittelhand_" + s, beuge=70 * auf)
        # looks about: holds, turns, holds
        blick = 35 * (huegel(t, 1.0, 1.3, 1.8, 2.1) - huegel(t, 2.1, 2.4, 2.9, 3.2))
        for hn in tier.hals:
            p.dazu(hn, beuge=26 * auf / len(tier.hals), wende=blick * 0.4 / len(tier.hals))
        p.dazu("kopf", beuge=10 * auf, wende=blick * 0.6, seite=6 * huegel(t, 1.3, 1.5, 1.7, 1.9))
        if "ohren" in tier.namen:
            p.dazu("ohren", wende=-blick * 0.5, beuge=-8 * auf,
                   seite=10 * (huegel(t, 0.9, 0.95, 1.0, 1.1) - huegel(t, 2.5, 2.55, 2.6, 2.7)))
        return p
    return D, pose, False


def kratzen(tier):
    """Grollhetzer: sits back and scratches its chest quickly with one front paw, head bent to watch"""
    D = 3.0
    h = tier.beinhoehe

    def pose(t):
        p = Pose()
        sitz = huegel(t, 0.1, 0.45, 2.5, 2.9)
        kratz = huegel(t, 0.6, 0.7, 2.2, 2.4) * math.sin(2 * math.pi * 6.5 * t)
        p.schieben("becken", x=-0.04 * h * sitz, z=-0.05 * h * sitz)
        p.dazu("becken", beuge=-14 * sitz)
        stand(p, tier, ausser=("vl",))
        p.dazu("oberarm_l", beuge=-30 * sitz - 10 * kratz, seite=-10 * sitz)
        p.dazu("unterarm_l", beuge=95 * sitz + 22 * kratz)
        p.dazu("mittelhand_l", beuge=60 * sitz)
        for hn in tier.hals:
            p.dazu(hn, beuge=12 * sitz / len(tier.hals))
        p.dazu("kopf", beuge=10 * sitz, seite=12 * sitz, wende=10 * sitz)
        if "ohren" in tier.namen:
            p.dazu("ohren", seite=3 * kratz)
        schwanz_wiegen(p, tier, t, D, 0.7)
        return p
    return D, pose, False


def rolle(tier):
    """Donnerwiesel: crouches, leaps, rolls up into a ball in the air (a full forward turn, sparks fly between its fur
    and the spikes of its back in the game) and opens again as it lands"""
    D = 1.9
    h = tier.beinhoehe
    b = tier.arm.data.bones
    huefte = b["becken"].head_local.copy()
    mitte = (b["ruecken_2"].head_local + Vector((0.0, 0.0, -0.06))) - huefte

    def pose(t):
        p = Pose()
        hock = huegel(t, 0.0, 0.25, 0.3, 0.42)
        luft = huegel(t, 0.32, 0.5, 1.2, 1.5)
        dreh = math.radians(360.0 * rampe(t, 0.42, 1.32))
        hoehe = 1.1 * h * math.sin(math.pi * min(1.0, max(0.0, (t - 0.36) / 1.1)))
        # turn the whole body round its middle, not round the hip
        c, s = math.cos(dreh), math.sin(dreh)
        gedreht = Vector((mitte.x * c + mitte.z * s, 0.0, -mitte.x * s + mitte.z * c))
        versatz = mitte - gedreht
        p.schieben("becken", x=versatz.x, z=versatz.z + hoehe - 0.12 * h * hock)
        p.dazu("becken", beuge=math.degrees(dreh))
        # rolled up tight: the back bows, the head tucks to the belly, the tail wraps round the outside
        for r in tier.ruecken:
            p.dazu(r, beuge=42 * luft - 4 * hock)
        for hn in tier.hals:
            p.dazu(hn, beuge=34 * luft)
        p.dazu("kopf", beuge=40 * luft)
        for i, sn in enumerate(tier.schwanz):
            p.dazu(sn, beuge=-38 * luft, wende=4 * luft * math.sin(2 * math.pi * 3 * t))
        if luft > 0.0 or hock > 0.0:
            for key, bn in tier.beine.items():
                vorn = bn["vorn"]
                p.dazu(bn["oben"], beuge=((35 if vorn else -40) * luft))
                p.dazu(bn["unten"], beuge=((-70 if vorn else 75) * luft))
                p.dazu(bn["ende"], beuge=((60 if vorn else -45) * luft))
        if luft < 0.5:
            # on the ground (crouch, landing) the feet stand; in the air they are folded in
            for key in tier.beine:
                fuss(p, tier, key, dz=0.0)
        return p
    return D, pose, False


AKTE = {"Bruellen": bruellen, "Heulen": heulen, "Beben": beben, "Trompeten": trompeten, "Steigen": steigen, "Fluegel_Strecken": fluegel_strecken,
        "Aufrichten": aufrichten, "Kratzen": kratzen, "Rolle": rolle, "Schnuppern": schnuppern, "Maennchen": maennchen,
        "Prankenhieb": katze_prankenhieb, "Rankenschuss": katze_rankenschuss}


# ---- birds (Scherbenuhu): flies like the Kahlschwinge; the model stands with its wings raised about 45 degrees,
# so a wing lift of -45 holds them level, -80 is the bottom of the downbeat
VOGEL_FLUG = 0.45
# sitting, the owl folds its wings down along its body (the model holds them raised)
SITZ_FLUEGEL = -60.0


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
        fluegel(p, tier, schlag=SITZ_FLUEGEL + 3 * atmen, falten=12 + 2 * atmen)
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

    def sitzen(p, t):
        atmen = welle(t, 2.0)
        p.schieben("becken", z=0.004 * atmen)
        p.dazu("ruecken_1", beuge=0.8 * atmen)
        fluegel(p, tier, schlag=SITZ_FLUEGEL + 3 * atmen, falten=12 + 2 * atmen)
        schwanz_wiegen(p, tier, t, 4.0, 0.3)

    def kopf_drehen(p, wende, seite=0.0, beuge=0.0):
        # an owl turns its head far round: the neck takes some, the head the most
        p.dazu("hals_1", wende=0.38 * wende, seite=0.3 * seite, beuge=0.4 * beuge)
        p.dazu("kopf", wende=0.62 * wende, seite=0.7 * seite, beuge=0.6 * beuge)

    def kopfdrehen(t):
        """the owl's head swivels right round over its back, tilts to the side to listen, snaps to the other side"""
        p = Pose()
        sitzen(p, t)
        w = (90 * huegel(t, 0.4, 0.55, 1.3, 1.3) + 170 * huegel(t, 1.3, 1.5, 2.6, 3.0)
             - 70 * huegel(t, 3.0, 3.15, 3.9, 4.3))
        neig = 28 * huegel(t, 2.0, 2.2, 2.5, 2.7) - 22 * huegel(t, 3.3, 3.45, 3.7, 3.9) + 18 * huegel(t, 0.7, 0.85, 1.0, 1.2)
        kopf_drehen(p, w, seite=neig)
        return p

    def putzen(seite):
        vz = 1.0 if seite == "l" else -1.0

        def pose(t):
            """lifts one wing, turns its head in under it and combs the feathers with its beak"""
            p = Pose()
            sitzen(p, t)
            hoch = huegel(t, 0.3, 0.9, 3.9, 4.5)
            knabbern = huegel(t, 1.3, 1.5, 3.6, 3.8) * math.sin(2 * math.pi * 5.5 * t)
            # one wing up and a little open (on top of the sitting pose)
            p.dazu("fluegel_%s_1" % seite, seite=vz * 30 * hoch)
            p.dazu("fluegel_%s_2" % seite, seite=vz * 8 * hoch)
            for f in ("finger_a", "finger_b"):
                p.dazu("%s_%s_1" % (f, seite), wende=-vz * 14 * hoch)
            # leans away from the lifted wing, the head goes in under it
            p.dazu("becken", seite=-vz * 6 * hoch)
            kopf_drehen(p, vz * 115 * hoch + vz * 6 * knabbern, seite=vz * 15 * hoch, beuge=40 * hoch + 9 * knabbern)
            return p
        return pose

    def polarlicht(t):
        """climbs on hard beats, spreads its wings wide and hangs in the air, calls: the aurora falls (in the game)"""
        steigen = huegel(t, 0.0, 0.7, 1.9, 2.5)
        breit = huegel(t, 0.6, 0.9, 1.8, 2.2)
        ruf = huegel(t, 1.05, 1.2, 1.6, 1.85)
        zittern = ruf * math.sin(2 * math.pi * t * 12)
        p = vogel_flug(tier, t, 2.6, neigung=-12 * breit, kraft=1.25 - breit)
        p.schieben("wurzel", z=0.45 * steigen)
        # wings held wide and level while it calls, feather-tips spread
        fluegel(p, tier, schlag=40 * breit + 3 * zittern, falten=-14 * breit)
        p.dazu("hals_1", beuge=-10 * breit + 18 * ruf)
        p.dazu("kopf", beuge=-8 * breit - 6 * ruf + 2 * zittern, seite=2 * zittern)
        p.dazu("ruecken_1", beuge=-8 * breit + zittern)
        return p

    def stehen_kopf(t):
        p = stehen(t)
        # sitting, it also cocks its head to the side now and then
        p.dazu("kopf", seite=16 * huegel(t, 2.4, 2.55, 2.9, 3.1))
        return p

    return {
        "Stehen_Idle": (4.0, stehen_kopf, True),
        "Kopfdrehen": (4.6, kopfdrehen, False),
        "Putzen_L": (4.8, putzen("l"), False),
        "Putzen_R": (4.8, putzen("r"), False),
        "Polarlicht": (2.6, polarlicht, False),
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
    # nur=A,B bakes (and pictures) only these clips; the others stay as they are in the file
    nur = next((a.split("=", 1)[1].split(",") for a in args if a.startswith("nur=")), None)
    if art.get("vogel"):
        tier = type("Vogel", (), {})()
        tier.namen = {b.name for b in arm.data.bones}
        tier.schwanz = sorted([n for n in tier.namen if n.startswith("schwanz_")], key=lambda n: int(n.split("_")[1]))
        clips = vogel_clips(tier)
    else:
        tier = Tier(arm)
        tier.name = name
        tier.schwer = art.get("schwer", False)
        tier.elegant = art.get("elegant", False)
        tier.gehen_art = art.get("gehen", "")
        tier.schwanz_f = art.get("schwanz", 1.0)
        if "anlegen" in art:
            tier.anlegen = art["anlegen"]
        if "aufbaeumen" in art:
            tier.aufbaeumen = art["aufbaeumen"]
        clips = {
            "Stehen_Idle": idle_lebhaft(tier) if art.get("lebhaft") else idle(tier),
            "Gehen": gehen(tier, art.get("gehen_dauer", 1.2)),
            "Rennen": rennen(tier, art.get("rennen", "galopp"), art.get("rennen_dauer", 0.62), art.get("ruecken", 1.0),
                             art.get("sprung", 1.0)),
            "Angriff": angriff(tier),
            "Stampfen": stampfen(tier),
            "Treffer": treffer(tier),
            "Tod": tod(tier),
        }
        tier.katze = art.get("katze", False)
        if tier.katze:
            clips["Gehen"] = katze_gehen(tier, art.get("gehen_dauer", 1.2))
            clips["Rennen"] = katze_rennen(tier, art.get("rennen_dauer", 0.62))
            # the clips AVaelRankenluchs plays: ambush, waking, pounce
            if art.get("lauerer"):
                clips["Tarn_Ruhe"] = katze_lauern(tier)
                clips["Erwachen"] = katze_erwachen(tier)
            clips["Sprung_Angriff"] = katze_ansprung(tier)
        for akt in art.get("akte", []):
            clips[akt] = AKTE[akt](tier)
        if "fluegel_l_1" in tier.namen:
            clips = {a: (d, mit_fluegeln(tier, a, d, pb), sl) for a, (d, pb, sl) in clips.items()}
            clips["Fliegen"] = fliegen(tier)
    if nur:
        clips = {a: c for a, c in clips.items() if a in nur}
    for aktion, (dauer, pose_bei, schleife) in clips.items():
        bau.backen(name, arm, aktion, dauer, pose_bei, schleife)
    bau.ruhe(arm)
    gemein.speichern(name, "03_animationen.blend")
    global BILDER
    BILDER = next((int(a.split("=")[1]) for a in args if a.startswith("bilderzahl=")), BILDER)
    if "bilder" in args:
        bilder(name, obj, arm, {a: c[0] for a, c in clips.items()})


BILDER = 4


def bilder(name, obj, arm, dauern):
    """Four frames of every clip from the side and from the game camera (vorschau/clips), framed on the whole body"""
    lo, hi = gemein.grenzen(obj)
    mitte = ((lo.x + hi.x) / 2, arm.data.bones["becken"].head_local.y, hi.z / 2)
    groesse = max(hi.x - lo.x, hi.z) * 1.3
    for aktion, dauer in dauern.items():
        n = int(round(dauer * gemein.FPS))
        bau.clip_pruefen(name, arm, aktion, [(k * n) // BILDER for k in range(BILDER)], mitte, groesse, ("seite", "spiel"), 300)


if __name__ == "__main__":
    main()
