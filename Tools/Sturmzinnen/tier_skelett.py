"""Sturmzinnen creatures (2026-12-03), step 2: one quadruped skeleton for every four-legged creature (the Rankenluchs
way, made general), plus the creature's own extras (horns, tusks, wings, trunk).

  wurzel                                   root on the ground, no skin
  becken, ruecken_1..3                     pelvis to the withers
  hals_1..n, kopf, (kiefer)                neck chain, head, jaw if the creature has one
  schwanz_1..n                             tail chain through the given points
  schulterblatt/oberarm/unterarm/mittelhand/zehe_vorne _l/_r     front legs
  oberschenkel/unterschenkel/mittelfuss/zehe_hinten _l/_r        hind legs (knee forward, hock back)
  extras                                   own bones (rigid parts get all their skin from one bone in tier_waerme)

The joints are read off the side picture of step 1 (x forward, z up, metres). The sideways place of each joint is
found in the mesh itself: the middle of the points of that leg around the joint, so bones sit inside the limbs.
Left (+Y) is measured, the right side the same way on its own side (Tripo bodies are never quite symmetric).

    blender -b --factory-startup -P Tools/Sturmzinnen/tier_skelett.py -- <Name>
"""
import os
import sys

import numpy as np
from mathutils import Vector

HIER = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.path.join(os.path.dirname(HIER), "Nachtwesen"))
sys.path.append(HIER)
import bau  # noqa: E402
import gemein  # noqa: E402
from bau import K  # noqa: E402

SEITEN = (("l", 1.0), ("r", -1.0))

# Joints (x, z) from vorschau/01_seite.png; schwanz: points from the root outwards; extras: name -> dict(k, e,
# eltern, starr=box) with box ((xmin, ymin, zmin), (xmax, ymax, zmax)) whose points the bone alone carries
# (a box with "spiegeln" is used on both sides, its y counted outwards)
GELENKE = {
    # Rankenluchs mesh, read 2026-12-03 (only to try the tools)
    "Testtier": dict(
        becken=(-0.26, 0.793), widerrist=(0.468, 0.819), kopf=(0.676, 0.949), schnauze=(0.936, 0.858),
        schwanz=[(-0.325, 0.793), (-0.416, 0.676), (-0.455, 0.52), (-0.546, 0.351), (-0.702, 0.273), (-0.858, 0.26)],
        vorne=dict(schulterblatt=(0.416, 0.78), schulter=(0.455, 0.65), ellbogen=(0.429, 0.468), handgelenk=(0.494, 0.208),
                   fessel=(0.533, 0.091), zehe=(0.676, 0.026)),
        hinten=dict(huefte=(-0.182, 0.728), knie=(-0.117, 0.468), sprung=(-0.286, 0.273), fessel=(-0.26, 0.078),
                    zehe=(-0.143, 0.026)),
        hals=2, extras={}),
    # Tripo 7eaca981, read 2026-12-03 off 01_seite and the leg centrelines of the mesh (left front leg raised,
    # right hind leg stepping back); the curled horns ride rigid on the head
    "Donnerbock": dict(
        mitte=0.0, becken=(-0.72, 0.95), widerrist=(0.16, 1.18), kopf=(0.60, 1.33), schnauze=(0.93, 1.05),
        kiefer=((0.70, 1.10), (0.90, 0.99)),
        schwanz=[(-1.00, 1.00), (-1.10, 0.90), (-1.14, 0.80)],
        vorne_r=dict(schulterblatt=(0.26, 1.05), schulter=(0.20, 0.80), ellbogen=(0.13, 0.57), handgelenk=(0.16, 0.32),
                     fessel=(0.17, 0.13), zehe=(0.25, 0.02)),
        vorne_l=dict(schulterblatt=(0.30, 1.05), schulter=(0.28, 0.80), ellbogen=(0.25, 0.58), handgelenk=(0.43, 0.35),
                     fessel=(0.38, 0.18), zehe=(0.33, 0.08)),
        hinten_r=dict(huefte=(-0.68, 0.88), knie=(-0.72, 0.55), sprung=(-0.95, 0.38), fessel=(-0.95, 0.10),
                      zehe=(-0.87, 0.02)),
        hinten_l=dict(huefte=(-0.68, 0.88), knie=(-0.60, 0.58), sprung=(-0.78, 0.36), fessel=(-0.66, 0.10),
                      zehe=(-0.58, 0.02)),
        hals=2,
        extras={"horn": dict(k=(0.55, 0.18, 1.42), e=(0.62, 0.32, 1.62), eltern="kopf", spiegeln=True,
                             starr=((0.25, 0.14, 1.10), (0.90, 0.70, 1.80)))}),
}


def mitte_y(P, x, z, r=0.12):
    m = (np.abs(P[:, 0] - x) < r) & (np.abs(P[:, 2] - z) < r)
    return float(np.median(P[m, 1])) if m.any() else 0.0


def bein_y(P, x, z, mitte, s, r):
    """Middle of the leg on side s around (x, z): the points of that side within r, their y median"""
    m = (np.abs(P[:, 0] - x) < r) & (np.abs(P[:, 2] - z) < r) & ((P[:, 1] - mitte) * s > 0.02)
    if m.sum() < 8:
        return None
    return float(np.median(P[m, 1]))


def plan_bauen(name, P):
    g = GELENKE[name]
    hoehe = float(P[:, 2].max())
    r = max(0.03, 0.045 * hoehe)
    mitte = g["mitte"] if "mitte" in g else mitte_y(P, (g["becken"][0] + g["widerrist"][0]) / 2, (g["becken"][1] + g["widerrist"][1]) / 2)

    def p(xz, y=None):
        return Vector((xz[0], mitte if y is None else y, xz[1]))

    plan = {"wurzel": K((0, mitte, 0), (0, mitte, 0.25 * hoehe), gewicht=False)}
    # spine: pelvis bone short (hip to the first back point), then three back bones up to the withers
    becken, wrist = p(g["becken"]), p(g["widerrist"])
    ruecken = [becken.lerp(wrist, t) for t in (0.0, 0.18, 0.45, 0.72, 1.0)]
    plan["becken"] = K(ruecken[0], ruecken[1], "wurzel")
    bau.kette(plan, "ruecken", ruecken[1:], "becken")
    # neck chain from the withers to the head joint, head to the snout
    kopf = p(g["kopf"])
    n = g.get("hals", 2)
    hals = [wrist.lerp(kopf, i / n) for i in range(n + 1)]
    if "hals_mitte" in g:   # a bent neck (hanging head): through one point between
        hm = p(g["hals_mitte"])
        hals = [wrist.lerp(hm, 2 * i / n) if i <= n / 2 else hm.lerp(kopf, 2 * i / n - 1) for i in range(n + 1)]
    bau.kette(plan, "hals", hals, "ruecken_3")
    plan["kopf"] = K(kopf, p(g["schnauze"]), "hals_%d" % n, radius=1.3)
    if "kiefer" in g:
        plan["kiefer"] = K(p(g["kiefer"][0]), p(g["kiefer"][1]), "kopf")
    if g.get("schwanz"):
        bau.kette(plan, "schwanz", [p(q, mitte_y(P, q[0], q[1], 0.06)) for q in g["schwanz"]], "becken")
    # legs
    for s, vz in SEITEN:
        # a model whose legs stand differently on its two sides (one raised, one stepping back) gives them per side
        v, h = g.get("vorne_" + s) or g["vorne"], g.get("hinten_" + s) or g["hinten"]
        unten_v = [bein_y(P, *v[k], mitte, vz, r) for k in ("ellbogen", "handgelenk", "fessel")]
        unten_h = [bein_y(P, *h[k], mitte, vz, r) for k in ("knie", "sprung", "fessel")]
        yv = float(np.median([y for y in unten_v if y is not None] or [mitte + vz * 0.1 * hoehe]))
        yh = float(np.median([y for y in unten_h if y is not None] or [mitte + vz * 0.1 * hoehe]))
        sb = p(v["schulterblatt"], mitte + (yv - mitte) * 0.55)
        kv = [p(v[k], yv) for k in ("schulter", "ellbogen", "handgelenk", "fessel", "zehe")]
        plan["schulterblatt_" + s] = K(sb, kv[0], "ruecken_3")
        plan["oberarm_" + s] = K(kv[0], kv[1], "schulterblatt_" + s)
        plan["unterarm_" + s] = K(kv[1], kv[2], "oberarm_" + s)
        plan["mittelhand_" + s] = K(kv[2], kv[3], "unterarm_" + s)
        plan["zehe_vorne_" + s] = K(kv[3], kv[4], "mittelhand_" + s)
        kh = [p(h[k], yh) for k in ("huefte", "knie", "sprung", "fessel", "zehe")]
        plan["oberschenkel_" + s] = K(kh[0], kh[1], "becken")
        plan["unterschenkel_" + s] = K(kh[1], kh[2], "oberschenkel_" + s)
        plan["mittelfuss_" + s] = K(kh[2], kh[3], "unterschenkel_" + s)
        plan["zehe_hinten_" + s] = K(kh[3], kh[4], "mittelfuss_" + s)
        gemein.log(name, "Bein %s: vorne y %.3f, hinten y %.3f (Mitte %.3f)" % (s, yv, yh, mitte))
    for en, e in g.get("extras", {}).items():
        if "kette" in e:     # a chain (wing, trunk, braid): points from the root outwards
            seiten = SEITEN if e.get("spiegeln") else (("", 1.0),)
            for s, vz in seiten:
                pts = [Vector((q[0], mitte + vz * q[1], q[2])) for q in e["kette"]]
                bau.kette(plan, en + ("_" + s if s else ""), pts, e["eltern"])
            continue
        seiten = SEITEN if e.get("spiegeln") else (("", 1.0),)
        for s, vz in seiten:
            k = Vector((e["k"][0], mitte + vz * e["k"][1], e["k"][2]))
            ende = Vector((e["e"][0], mitte + vz * e["e"][1], e["e"][2]))
            eltern = e["eltern"] + ("_" + s if e.get("eltern_seite") else "")
            plan[en + ("_" + s if s else "")] = K(k, ende, eltern)
    return plan, mitte


def starr_masken(name, mitte):
    """name of the bone -> mask function over the points: these points ride on that bone alone"""
    aus = {}
    for en, e in GELENKE[name].get("extras", {}).items():
        if "starr" not in e:
            continue
        seiten = SEITEN if e.get("spiegeln") else (("", 1.0),)
        for s, vz in seiten:
            boxen = e["starr"] if isinstance(e["starr"][0][0], (list, tuple)) else [e["starr"]]

            def maske(P, boxen=boxen, vz=vz):
                m = np.zeros(len(P), dtype=bool)
                for (lo, hi) in boxen:
                    y = (P[:, 1] - mitte) * vz if e.get("spiegeln") else P[:, 1] - mitte
                    m |= ((P[:, 0] >= lo[0]) & (P[:, 0] <= hi[0]) & (y >= lo[1]) & (y <= hi[1])
                          & (P[:, 2] >= lo[2]) & (P[:, 2] <= hi[2]))
                return m
            aus[en + ("_" + s if s else "")] = maske
    return aus


def main():
    name = sys.argv[sys.argv.index("--") + 1]
    obj, _ = gemein.oeffnen(name, "01_vorbereitet.blend")
    P = gemein.punkte(obj)
    plan, mitte = plan_bauen(name, P)
    arm = bau.skelett_bauen(name, plan)
    # distance weights only so the clips can be looked at; tier_waerme gives the real ones on the new skin
    namen, w = bau.gewichte_rechnen(obj, plan)
    bau.gewichte_schreiben(obj, arm, namen, w)
    bau.knochen_json(name, plan)
    gemein.speichern(name, "02_skelett.blend")
    hoehe = float(P[:, 2].max())
    breite = max(float(P[:, 0].max() - P[:, 0].min()), hoehe) * 1.1
    # the bones drawn into the measuring pictures: thin sticks rendered with the mesh hidden behind
    bild_mit_knochen(name, obj, arm, (0.0, mitte, hoehe / 2), breite)
    gemein.log(name, "Knochen: %d" % len(plan))


def bild_mit_knochen(name, obj, arm, mitte, breite):
    """The skeleton as thin red sticks over a see-through mesh, side and front"""
    import bpy
    stoecke = []
    for b in arm.data.bones:
        k, e = b.head_local, b.tail_local
        laenge = (e - k).length
        if laenge < 1e-4:
            continue
        bpy.ops.mesh.primitive_cylinder_add(radius=0.006 * max(1.0, breite / 2), depth=laenge, location=(k + e) / 2)
        c = bpy.context.active_object
        c.rotation_mode = "QUATERNION"
        c.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(e - k)
        stoecke.append(c)
    mat = bpy.data.materials.new("Knochen")
    mat.diffuse_color = (1.0, 0.1, 0.05, 1.0)
    for c in stoecke:
        c.data.materials.append(mat)
        c.show_in_front = True
    sc = gemein.szene_einrichten(700)
    sc.display.shading.color_type = "MATERIAL"
    sc.display.shading.show_xray = True
    sc.display.shading.xray_alpha = 0.35
    for a in ("seite", "vorne", "oben"):
        gemein.rendern(gemein.ordner(name, "vorschau", "02_knochen_%s.png" % a), gemein.ANSICHTEN[a], mitte, breite, 700)
    for c in stoecke:
        bpy.data.objects.remove(c)


if __name__ == "__main__":
    main()
