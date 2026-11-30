"""Seamless weights for the Orden figures (Boris 2026-11-30: "die Silhouette darf unter keinen Umstaenden reissen").

The first weights (kobold_skelett.py) cut hard at planes: the head above a level plane (the Beichtvater's lower jaw
hangs below it and went with the neck), the arms outside a side plane (the Wachsmund's inner arm stayed with the
trunk). Where the cut runs, neighbouring points follow different bones and the surface tears.

Here the masks only say which bones may own a region at all; the weights then flow smoothly over the cut:
  - the head takes everything beyond the neck's middle along the neck (works for upright and forward hanging heads)
  - smoothing over the mesh edges AND over space (points within a few centimetres, also between separate shells like
    sleeve and arm, robe and leg, jaw and teeth), so nothing that touches at rest can come apart
  - the left and right side still never share a bone, the arms keep away from the mantle where armnaehe says so

Works on arbeit/03_animationen.blend (skeleton and clips stay as they are) and measures before and after: for every
clip, the worst stretch of a mesh edge and how far points that touch at rest drift apart.

    blender -b --factory-startup -P Tools/Nachtwesen/orden_gewichte.py -- O_<Rang> [messen]
Afterwards 04_export.py and 05_unreal_import.py (the skeletal mesh with its clips).
"""
import os
import sys

import bpy
import numpy as np
from mathutils import Vector, kdtree

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import bau  # noqa: E402
import gemein  # noqa: E402
import kobold_skelett as ks  # noqa: E402

RAUM = 0.03        # points closer than this (m) at rest are smoothed together
RAUM_RUNDEN = 6
KANTEN_RUNDEN = 10
SCHAERFE = 0.35
# The trunk bones are lines down the middle of a wide body: its flanks lie farther from them than from a hanging arm,
# so the arm dragged the flank along when raised. The trunk counts this much nearer
RUMPF = 2.4
RUMPF_MANTEL = 1.8
RUMPF_KNOCHEN = ("pelvis", "spine_01", "spine_02", "spine_03")
# How far (m) from their own bone arms and hands may own points: full weight inside, fading out to the outer value
REICHWEITE_ARM = (0.13, 0.2)
REICHWEITE_HAND = (0.07, 0.12)
# Half widths (m) of the blend at elbow, wrist, knuckles and at knee, ankle, ball: bone-like joints
GELENK_ARM = (0.045, 0.025, 0.055)
GELENK_BEIN = (0.06, 0.04, 0.03)
# Thumbs (base, tip; metres, rest pose), read 2026-11-30 off hand pictures (front and side, 0.5 mm per pixel)
DAUMEN = {
    "O_Wachsmund": {"r": ((0.091, -0.415, 0.858), (0.141, -0.410, 0.793))},
    "O_Narbenschwester": {"r": ((0.123, -0.413, 0.915), (0.081, -0.380, 0.867))},
    "O_Beichtvater": {"r": ((0.310, -0.477, 0.752), (0.322, -0.477, 0.649))},
    "O_Rauchtraeger": {"r": ((-0.030, -0.356, 0.839), (-0.002, -0.356, 0.759))},
    "O_Siegelwaechter": {"l": ((0.093, 0.392, 0.855), (0.090, 0.392, 0.770))},
}
DAUMEN_RADIUS = 0.02
# Arm skin (armschlauch): starts this far down the upper arm (share of its length), reaches this many arm radii
ARM_SCHULTER = 0.1
ARM_DICKE = 1.3
# Half widths (m) of the three-step blend through the elbow and wrist helpers
HALBGELENK = (0.075, 0.04)
REICHWEITE_FIGUREN =("O_Wachsmund", "O_Siegelwaechter")


def nachbarn_raum(P, radius):
    """Pairs of points closer than radius (each pair once)"""
    baum = kdtree.KDTree(len(P))
    for i, p in enumerate(P):
        baum.insert(p, i)
    baum.balance()
    paare = []
    for i, p in enumerate(P):
        for _, j, _ in baum.find_range(p, radius):
            if j > i:
                paare.append((i, j))
    return np.array(paare, dtype=np.int64).reshape(-1, 2)


def glaetten(w, paare, runden):
    n = len(w)
    grad = np.zeros(n)
    np.add.at(grad, paare[:, 0], 1)
    np.add.at(grad, paare[:, 1], 1)
    grad = np.maximum(grad, 1)[:, None]
    for _ in range(runden):
        s = np.zeros_like(w)
        np.add.at(s, paare[:, 0], w[paare[:, 1]])
        np.add.at(s, paare[:, 1], w[paare[:, 0]])
        w = 0.5 * w + 0.5 * s / grad
    return w


def kopf_maske(g):
    """Everything beyond the middle of the neck, measured along the neck (a hanging head keeps its jaw)"""
    hals, kopf = Vector(g["hals"]), Vector(g["kopf"])
    richtung = np.array((kopf - hals).normalized())
    mitte = np.array(hals.lerp(kopf, 0.45))
    return lambda P: (P - mitte) @ richtung > 0.0


def ketten_schaerfen(P, w, namen, plan):
    """Limbs bend at their joints like bone, not like rubber (Boris 2026-11-30: the Wachsmund's forearm bent like
    rubber while holding the staff). The smoothing had spread the elbow and the wrist over half the forearm. Here
    the share a limb has of a point stays as it is (that keeps the soft seam to the trunk), but inside the limb it is
    split between its bones by which side of each joint the point lies on, with only a narrow blend there."""
    def stufe(s, breite):
        x = np.clip(0.5 + s / (2.0 * breite), 0.0, 1.0)
        return x * x * (3.0 - 2.0 * x)

    for seite in ("l", "r"):
        for kette, breiten in ((("upperarm_", "lowerarm_", "hand_", "middle_01_"), GELENK_ARM),
                               (("thigh_", "calf_", "foot_", "ball_"), GELENK_BEIN)):
            knochen = [k + seite for k in kette]
            if not all(k in namen for k in knochen):
                continue
            idx = [namen.index(k) for k in knochen]
            anteil = w[:, idx].sum(axis=1)
            if not np.any(anteil > 0):
                continue
            # past joint i (between bone i and i+1): measured along the bisector of the two bone directions
            weiter = []
            for i in range(3):
                a, b = plan[knochen[i]], plan[knochen[i + 1]]
                gelenk = np.array(b["k"])
                richtung = np.array((Vector(a["e"]) - Vector(a["k"])).normalized() + (Vector(b["e"]) - Vector(b["k"])).normalized())
                richtung /= max(np.linalg.norm(richtung), 1e-9)
                weiter.append(stufe((P - gelenk) @ richtung, breiten[i]))
            neu = np.zeros((len(P), 4))
            rest = np.ones(len(P))
            for i in range(3):
                neu[:, i] = rest * (1.0 - weiter[i])
                rest = rest * weiter[i]
            neu[:, 3] = rest
            # Half-joint helpers (orden_helfer.py): around the elbow and the wrist the skin goes in three steps,
            # bone before - helper (turns half) - bone after, so a bent joint keeps its volume instead of denting
            helfer = [h + seite if h + seite in namen else None for h in ("ellbogen_", "handgelenk_")]
            if kette[0] == "upperarm_" and all(helfer):
                for i, h in enumerate(helfer):
                    a, b = plan[knochen[i]], plan[knochen[i + 1]]
                    gelenk = np.array(b["k"])
                    richtung = np.array((Vector(a["e"]) - Vector(a["k"])).normalized() + (Vector(b["e"]) - Vector(b["k"])).normalized())
                    richtung /= max(np.linalg.norm(richtung), 1e-9)
                    t = np.clip(0.5 + ((P - gelenk) @ richtung) / (2.0 * HALBGELENK[i]), 0.0, 1.0)
                    # share of the two bones at this joint, split as (1-t)^2, 2t(1-t), t^2 (smooth, sums to one)
                    paar = neu[:, i] + neu[:, i + 1]
                    vorn = paar * (1 - t) ** 2
                    mitte = paar * 2 * t * (1 - t)
                    hinten = paar * t * t
                    # only where these two bones own the point (not where hand and fingers already took it)
                    neu[:, i], neu[:, i + 1] = vorn, hinten
                    w[:, namen.index(h)] = mitte * anteil
            w[:, idx] = neu * anteil[:, None]
    return w


def daumen_loesen(P, w, namen, name):
    """The thumb belongs to the hand, not to the finger bone (Boris 2026-11-30: "Daumen werden falsch gebogen"): the
    single finger bone curls the four fingers round a haft, and dragged the thumb, which sits on another side of the
    hand, along into a wrong bend. Thumb points (a capsule read off the measuring pictures) move their finger weight
    to the hand, fading out at the capsule's edge."""
    for seite, (basis, spitze) in daumen_von(name).items():
        if "middle_01_" + seite not in namen:
            continue
        h, f = namen.index("hand_" + seite), namen.index("middle_01_" + seite)
        ab = bau.abstand_strecke(P, np.array(basis), np.array(spitze))
        anteil = np.clip((DAUMEN_RADIUS * 1.5 - ab) / (DAUMEN_RADIUS * 0.5), 0.0, 1.0)
        verschoben = w[:, f] * anteil
        w[:, h] += verschoben
        w[:, f] -= verschoben
        gemein.log(name, "Daumen %s: %d Punkte an die Hand" % (seite, int((verschoben > 0.05).sum())))
    return w


def daumen_von(name):
    """Thumb base and tip per side; a side not read is the mirror of the other (symmetric rigs only)"""
    d = DAUMEN.get(name, {})
    aus = dict(d)
    g = ks.GELENKE.get(name, {})
    for s, t in (("l", "r"), ("r", "l")):
        if s not in aus and t in d and not any(k.endswith("_r") for k in g):
            aus[s] = tuple((p[0], -p[1], p[2]) for p in d[t])
    return aus


def armschlauch(obj, P, w, namen, plan, name):
    """The whole arm belongs to the arm (Boris 2026-11-30: "die Arme sind verbeult"): the inside of the upper arm
    lay near the trunk and kept part of its weight, so a raised arm left it behind and the biceps dented. The arm's
    skin is found over the surface: from its core (close round the bone) along the mesh edges, never past the
    shoulder and never far from the bone. Inside it the arm bones own the point fully, fading in from the shoulder."""
    import heapq
    kanten = bau.kanten(obj)
    nachbarn = [[] for _ in range(len(P))]
    for a, b in kanten:
        nachbarn[a].append(b)
        nachbarn[b].append(a)
    for s in ("l", "r"):
        ob = plan.get("upperarm_" + s)
        un = plan.get("lowerarm_" + s)
        if ob is None or un is None or "upperarm_" + s not in namen:
            continue
        k, e = np.array(ob["k"]), np.array(ob["e"])
        achse = e - k
        lang = np.linalg.norm(achse)
        u = ((P - k) @ achse) / (lang * lang)
        ab = np.minimum(bau.abstand_strecke(P, k, e), bau.abstand_strecke(P, np.array(un["k"]), np.array(un["e"])))
        # the arm's own thickness: distance of its skin round the middle of the upper arm, on the outer side
        aussen = (P[:, 1] * (1 if s == "l" else -1) > abs(k[1])) & (u > 0.35) & (u < 0.65) & (ab < 0.16)
        if aussen.sum() < 5:
            continue
        radius = float(np.median(ab[aussen]))
        erlaubt = (u > ARM_SCHULTER) & (ab < ARM_DICKE * radius)
        kern = erlaubt & (ab < 0.7 * radius) & (u > 0.3)
        drin = np.zeros(len(P), dtype=bool)
        stapel = list(np.where(kern)[0])
        drin[stapel] = True
        while stapel:
            i = stapel.pop()
            for j in nachbarn[i]:
                if not drin[j] and erlaubt[j]:
                    drin[j] = True
                    stapel.append(j)
        idx = [namen.index(n) for n in namen if n.endswith("_" + s) and n.split("_")[0] in ("upperarm", "lowerarm", "hand", "middle")]
        # full arm below the shoulder cap, fading in over the top of the upper arm
        ziel = np.clip((u - ARM_SCHULTER) / 0.25, 0.0, 1.0)
        ziel = ziel * ziel * (3 - 2 * ziel)
        ws = w[:, idx].sum(axis=1)
        neu = np.where(drin, np.maximum(ws, ziel), ws)
        oben = namen.index("upperarm_" + s)
        for i in np.where(drin & (neu > ws + 1e-6))[0]:
            rest = 1.0 - ws[i]
            if ws[i] > 1e-6:
                w[i, idx] *= neu[i] / ws[i]
            else:
                w[i, oben] = neu[i]
            andere = [j for j in range(len(namen)) if j not in idx]
            if rest > 1e-6:
                w[i, andere] *= (1.0 - neu[i]) / rest
        gemein.log(name, "Armschlauch %s: Dicke %.1f cm, %d Punkte ganz am Arm" % (s, 100 * radius, int(drin.sum())))
    return w


def gewichte(obj, name):
    g = ks.GELENKE[name]
    P = gemein.punkte(obj)
    plan = ks.plan_bauen(g, P)
    plan["head"]["maske"] = kopf_maske(g)
    ks.hand_teilen(plan)
    namen = [n for n, b in plan.items() if b["gewicht"]]
    d = np.full((len(P), len(namen)), 1e9)
    seite = {}
    for j, n in enumerate(namen):
        b = plan[n]
        dj = bau.abstand_strecke(P, b["k"], b["e"]) / b["radius"]
        if n in RUMPF_KNOCHEN:
            # a narrow body in a wide mantle (armnaehe) needs less: there the mantle is the trunk's anyway
            dj = dj / (RUMPF_MANTEL if "armnaehe" in g else RUMPF)
        if b["maske"] is not None:
            dj = np.where(b["maske"](P), dj, 1e9)
        d[:, j] = dj
        if n.endswith("_l") or n.endswith("_r"):
            seite[j] = 1.0 if n.endswith("_l") else -1.0
    dmin = d.min(axis=1, keepdims=True)
    w = np.exp(-(d - dmin) / (SCHAERFE * dmin + 0.004))
    w[d >= 1e8] = 0.0
    w /= np.maximum(w.sum(axis=1, keepdims=True), 1e-9)
    w = glaetten(w, bau.kanten(obj), KANTEN_RUNDEN)
    # Over space only between separate shells (sleeve and arm, jaw and teeth): within one shell the edges carry it, and a
    # flank touching the arm at rest must not be glued to it
    raum = nachbarn_raum(P, RAUM)
    insel = bau.inseln(obj)
    w = glaetten(w, raum[insel[raum[:, 0]] != insel[raum[:, 1]]], RAUM_RUNDEN)
    # A side's bones never reach across the middle (a soft fade a few centimetres wide, not a cut)
    for j, s in seite.items():
        w[:, j] *= np.clip(0.5 + P[:, 1] * s / 0.04, 0.0, 1.0)
    # Arms and hands only reach so far: where a hand was grown into the mantle (Beichtvater, Siegelwaechter), the
    # smoothing spread its weight deep into the cloth, and lifting the hand tore it open. A soft fade, not a cut
    vorher = w.copy()
    for j, n in enumerate(namen):
        if name not in REICHWEITE_FIGUREN:
            # wide sleeves (Rauchtraeger, Narbenschwester) and mantles (Beichtvater, whose left hand stays on the
            # cloth in every clip) tear worse when cut off: measured 2026-11-30
            continue
        if n.startswith(("upperarm_", "lowerarm_")):
            innen, aussen = REICHWEITE_ARM
            ab = bau.abstand_strecke(P, plan[n]["k"], plan[n]["e"])
        elif n.startswith(("hand_", "middle_01_")):
            innen, aussen = REICHWEITE_HAND
            h = plan["hand_" + n[-1]]
            ab = bau.abstand_strecke(P, h["k"], plan["middle_01_" + n[-1]]["e"])
        else:
            continue
        w[:, j] *= np.clip((aussen - ab) / (aussen - innen), 0.0, 1.0)
    summe = w.sum(axis=1, keepdims=True)
    w = np.where(summe > 1e-6, w, vorher)
    w /= np.maximum(w.sum(axis=1, keepdims=True), 1e-9)
    w = armschlauch(obj, P, w, namen, plan, name)
    # shells touching the arm (vest edge, bracer) go along with it again, so nothing opens between them
    w = glaetten(w, raum[insel[raum[:, 0]] != insel[raum[:, 1]]], RAUM_RUNDEN)
    w /= np.maximum(w.sum(axis=1, keepdims=True), 1e-9)
    # Half-joint helpers the rig has (orden_helfer.py) get columns of their own, filled in ketten_schaerfen
    for h in ("ellbogen_l", "ellbogen_r", "handgelenk_l", "handgelenk_r"):
        if h in obj.vertex_groups and h not in namen:
            namen.append(h)
            w = np.hstack([w, np.zeros((len(P), 1))])
    w = ketten_schaerfen(P, w, namen, plan)
    w = daumen_loesen(P, w, namen, name)
    n = ks.ausruestung_binden(obj, plan, namen, w)
    return namen, w, n


def aktionen_von(arm):
    return [a.name for a in bpy.data.actions]


def messen(obj, arm, paare_nah, kanten, ruhe_kanten, ruhe_nah, aktionen):
    """Per clip: worst edge stretch (ratio) and worst drift of points that touch at rest (metres)"""
    ergebnis = {}
    tiefe = bpy.context.evaluated_depsgraph_get()
    for aktion in aktionen:
        bau.aktion_zeigen(arm, aktion)
        act = bpy.data.actions[aktion]
        a, b = (int(x) for x in act.frame_range)
        dehn, drift = 0.0, 0.0
        for f in range(a, b + 1, 3):
            bpy.context.scene.frame_set(f)
            ev = obj.evaluated_get(tiefe)
            m = ev.to_mesh()
            co = np.empty(len(m.vertices) * 3)
            m.vertices.foreach_get("co", co)
            ev.to_mesh_clear()
            Q = co.reshape(-1, 3)
            lk = np.linalg.norm(Q[kanten[:, 0]] - Q[kanten[:, 1]], axis=1)
            # long edges only (tiny ones flicker): a tear is an edge that grows a lot
            gross = ruhe_kanten > 0.004
            dehn = max(dehn, float(np.percentile(lk[gross] / ruhe_kanten[gross], 99.95)))
            ln = np.linalg.norm(Q[paare_nah[:, 0]] - Q[paare_nah[:, 1]], axis=1) - ruhe_nah
            if len(ln):
                drift = max(drift, float(np.percentile(ln, 99.9)))
        ergebnis[aktion] = (dehn, drift)
    arm.animation_data.action = None
    return ergebnis


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    name = args[0]
    nur_messen = "messen" in args
    obj, arm = gemein.oeffnen(name, "03_animationen.blend")
    P = gemein.punkte(obj)
    kanten = bau.kanten(obj)
    ruhe_kanten = np.linalg.norm(P[kanten[:, 0]] - P[kanten[:, 1]], axis=1)
    # Points of separate shells that touch at rest (sleeve and arm, jaw and teeth): these must not drift apart
    paare_nah = nachbarn_raum(P, 0.012)
    insel = bau.inseln(obj)
    paare_nah = paare_nah[insel[paare_nah[:, 0]] != insel[paare_nah[:, 1]]]
    ruhe_nah = np.linalg.norm(P[paare_nah[:, 0]] - P[paare_nah[:, 1]], axis=1)
    aktionen = aktionen_von(arm)
    vorher = messen(obj, arm, paare_nah, kanten, ruhe_kanten, ruhe_nah, aktionen)
    if not nur_messen:
        namen, w, n = gewichte(obj, name)
        bau.gewichte_schreiben(obj, arm, namen, w)
        gemein.speichern(name, "03_animationen.blend")
        nachher = messen(obj, arm, paare_nah, kanten, ruhe_kanten, ruhe_nah, aktionen)
    for aktion in aktionen:
        z = "%-18s vorher Dehnung %.2f Luecke %4.1f cm" % (aktion, vorher[aktion][0], 100 * vorher[aktion][1])
        if not nur_messen:
            z += "   nachher Dehnung %.2f Luecke %4.1f cm" % (nachher[aktion][0], 100 * nachher[aktion][1])
        gemein.log(name, z)


if __name__ == "__main__":
    main()
