"""Sturmzinnen creatures (2026-12-03), step 5: weights that read the mesh, for four-legged bodies.

The Orden way (Tools/Nachtwesen/orden_waerme.py: bone heat on a closed voxel stand-in, carried over to the real
mesh), without the arm and hand parts, plus what animals need:
  - joints sharpened at elbow, wrist, knee and hock (bone heat lets a joint fade over both bones: legs bent like
    rubber), split again by which side of the joint a point lies on, in a narrow blend
  - leg reach: leg bones fade out with the distance from the leg (the upper leg must not drag the belly and flank:
    the "shoulder and pelvis" problem)
  - rigid parts (horns, antlers, tusks, prisms, spikes, armour plates): the boxes of tier_skelett's extras, their
    points ride on that one bone alone, so they never bend

Run after tier_clips (and tier_huelle when the skin is renewed), on arbeit/03_animationen.blend; prints stretch and
gaps per clip before and after:
    blender -b --factory-startup -P Tools/Sturmzinnen/tier_waerme.py -- <Name> [voxel=0.012]
"""
import os
import sys

import bpy
import numpy as np

HIER = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.path.join(os.path.dirname(HIER), "Nachtwesen"))
sys.path.append(HIER)
import bau  # noqa: E402
import gemein  # noqa: E402
import orden_gewichte as og  # noqa: E402
import orden_waerme as ow  # noqa: E402
import tier_skelett  # noqa: E402

ow.KEINE_HAUT = ("wurzel",)
# blend half width at a leg joint, share of the leg height
GELENK_BREITE = 0.035
# leg bones fade out between these distances from the leg's bone line (share of the leg height)
BEIN_INNEN = 0.16
BEIN_AUSSEN = 0.28
# how much farther than the nearest bone a bone may still reach (share of the leg height)
FERNE = 0.2
GELENKE = (("oberarm", "unterarm"), ("unterarm", "mittelhand"), ("mittelhand", "zehe_vorne"),
           ("oberschenkel", "unterschenkel"), ("unterschenkel", "mittelfuss"), ("mittelfuss", "zehe_hinten"))
BEIN_KETTEN = (("schulterblatt", "oberarm", "unterarm", "mittelhand", "zehe_vorne"),
               ("oberschenkel", "unterschenkel", "mittelfuss", "zehe_hinten"))


def gelenke_schaerfen(arm, P, w, namen, breite):
    for s in ("l", "r"):
        for a, b in GELENKE:
            na, nb = a + "_" + s, b + "_" + s
            if na not in namen or nb not in namen:
                continue
            ia, ib = namen.index(na), namen.index(nb)
            anteil = w[:, ia] + w[:, ib]
            oa, ub = arm.data.bones[na], arm.data.bones[nb]
            gelenk = np.array(ub.head_local)
            r = np.array((oa.tail_local - oa.head_local).normalized() + (ub.tail_local - ub.head_local).normalized())
            r /= max(np.linalg.norm(r), 1e-9)
            t = np.clip(0.5 + ((P - gelenk) @ r) / (2.0 * breite), 0.0, 1.0)
            t = t * t * (3 - 2 * t)
            w[:, ia] = anteil * (1 - t)
            w[:, ib] = anteil * t
    return w


def bein_reichweite(arm, P, w, namen, innen, aussen):
    for s in ("l", "r"):
        for kette in BEIN_KETTEN:
            knochen = [arm.data.bones[k + "_" + s] for k in kette if k + "_" + s in arm.data.bones]
            if not knochen:
                continue
            ab = np.min([bau.abstand_strecke(P, np.array(b.head_local), np.array(b.tail_local)) for b in knochen], axis=0)
            faktor = np.clip((aussen - ab) / (aussen - innen), 0.0, 1.0)
            for k in kette:
                if k + "_" + s in namen:
                    w[:, namen.index(k + "_" + s)] *= faktor
    summe = w.sum(axis=1, keepdims=True)
    leer = summe[:, 0] < 1e-6
    # points that lost everything (flank between the legs) go to the nearest back bone
    if leer.any():
        rumpf = [n for n in ("becken", "ruecken_1", "ruecken_2", "ruecken_3") if n in namen]
        d = np.stack([bau.abstand_strecke(P[leer], np.array(arm.data.bones[n].head_local),
                                          np.array(arm.data.bones[n].tail_local)) for n in rumpf], axis=1)
        w[np.where(leer)[0], [namen.index(rumpf[i]) for i in d.argmin(axis=1)]] = 1.0
    return w / np.maximum(w.sum(axis=1, keepdims=True), 1e-9)


def ferne_knochen(arm, P, w, namen, spielraum):
    """A bone only moves points that lie not much farther from it than from their nearest bone (heat leaks over
    touching surfaces: the tail tuft took weight from the tail root and tore)"""
    d = np.stack([bau.abstand_strecke(P, np.array(arm.data.bones[n].head_local), np.array(arm.data.bones[n].tail_local))
                  for n in namen], axis=1)
    dmin = d.min(axis=1, keepdims=True)
    faktor = np.clip(1.0 - (d - dmin - 0.5 * spielraum) / spielraum, 0.0, 1.0)
    neu = w * faktor
    # if nothing is left, the nearest bone takes the point
    leer = neu.sum(axis=1) < 1e-6
    neu[np.where(leer)[0], d[leer].argmin(axis=1)] = 1.0
    return neu / np.maximum(neu.sum(axis=1, keepdims=True), 1e-9)


def starr_machen(name, P, w, namen, mitte):
    n_ges = 0
    for knochen, maske in tier_skelett.starr_masken(name, mitte).items():
        if knochen not in namen:
            continue
        m = maske(P)
        w[m] = 0.0
        w[m, namen.index(knochen)] = 1.0
        n_ges += int(m.sum())
        gemein.log(name, "starr an %s: %d Punkte" % (knochen, int(m.sum())))
    return w


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    name = args[0]
    voxel = float(next((a.split("=")[1] for a in args if a.startswith("voxel=")), "0"))
    obj, arm = gemein.oeffnen(name, "03_animationen.blend")
    P = gemein.punkte(obj)
    hoehe = float(P[:, 2].max())
    beinhoehe = float(arm.data.bones["oberschenkel_l"].head_local.z)
    if not voxel:
        voxel = max(0.008, 0.008 * hoehe)
    kanten = bau.kanten(obj)
    ruhe_kanten = np.linalg.norm(P[kanten[:, 0]] - P[kanten[:, 1]], axis=1)
    paare_nah = og.nachbarn_raum(P, 0.006 * hoehe)
    insel = bau.inseln(obj)
    paare_nah = paare_nah[insel[paare_nah[:, 0]] != insel[paare_nah[:, 1]]]
    ruhe_nah = np.linalg.norm(P[paare_nah[:, 0]] - P[paare_nah[:, 1]], axis=1)
    aktionen = og.aktionen_von(arm)
    vorher = og.messen(obj, arm, paare_nah, kanten, ruhe_kanten, ruhe_nah, aktionen)
    bau.ruhe(arm)
    bpy.context.view_layer.update()
    gross = 20.0 / max(hoehe, 0.5)
    for v in (voxel, voxel * 1.4, voxel * 2.0, voxel * 2.8):
        kopie = ow.ersatzhuelle(obj, v)
        ow.waerme(kopie, arm, gross)
        if sum(1 for p in kopie.data.vertices if p.groups) > 0.9 * len(kopie.data.vertices):
            break
        bpy.data.objects.remove(kopie)
    ow.uebertragen(obj, kopie, arm)
    bpy.data.objects.remove(kopie)
    namen = [b.name for b in arm.data.bones if b.use_deform]
    w = ow.gewichte_lesen(obj, namen)
    kanten_ = bau.kanten(obj)
    for _ in range(60):
        leer = w.sum(axis=1) < 1e-6
        if not leer.any():
            break
        s_ = np.zeros_like(w)
        np.add.at(s_, kanten_[:, 0], w[kanten_[:, 1]])
        np.add.at(s_, kanten_[:, 1], w[kanten_[:, 0]])
        w[leer] = s_[leer]
        w[leer] /= np.maximum(w[leer].sum(axis=1, keepdims=True), 1e-9)
    # loose pieces the heat never reached (ear tips, thin spikes thinner than the stand-in's voxels): the weights of
    # the nearest weighted point in space, never a fixed bone (the pelvis tore the Testtier's ear tips off)
    leer = w.sum(axis=1) < 1e-6
    if leer.any():
        from mathutils import kdtree
        voll = np.where(~leer)[0]
        baum = kdtree.KDTree(len(voll))
        for k, i in enumerate(voll):
            baum.insert(P[i], k)
        baum.balance()
        for i in np.where(leer)[0]:
            _, k, _ = baum.find(P[i])
            w[i] = w[voll[k]]
        gemein.log(name, "ohne Waerme, vom Nachbarn im Raum: %d Punkte" % int(leer.sum()))
    w /= np.maximum(w.sum(axis=1, keepdims=True), 1e-9)
    # shells lying on each other move together, a light pass over the edges evens tiny steps
    raum = og.nachbarn_raum(P, 0.02 * hoehe)
    w = og.glaetten(w, raum[insel[raum[:, 0]] != insel[raum[:, 1]]], 6)
    w = og.glaetten(w, kanten_, 2)
    w /= np.maximum(w.sum(axis=1, keepdims=True), 1e-9)
    w = ferne_knochen(arm, P, w, namen, FERNE * beinhoehe)
    w = bein_reichweite(arm, P, w, namen, BEIN_INNEN * beinhoehe, BEIN_AUSSEN * beinhoehe)
    w = gelenke_schaerfen(arm, P, w, namen, GELENK_BREITE * beinhoehe)
    mitte = float(arm.data.bones["becken"].head_local.y)
    w = starr_machen(name, P, w, namen, mitte)
    bau.gewichte_schreiben(obj, arm, namen, w)
    gemein.speichern(name, "03_animationen.blend")
    nachher = og.messen(obj, arm, paare_nah, kanten, ruhe_kanten, ruhe_nah, aktionen)
    for aktion in aktionen:
        gemein.log(name, "%-14s vorher Dehnung %.2f Luecke %5.1f cm   nachher Dehnung %.2f Luecke %5.1f cm" % (
            aktion, vorher[aktion][0], 100 * vorher[aktion][1], nachher[aktion][0], 100 * nachher[aktion][1]))


if __name__ == "__main__":
    main()
