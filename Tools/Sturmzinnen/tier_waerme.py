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


def innen_frei(name, P, w, namen, mitte):
    """A chain with innen=y (wings) carries nothing closer to the middle than y on its side: heat reaches from the
    lower finger into the veil on the flank, which then flew off with the wing"""
    for en, e in tier_skelett.GELENKE[name].get("extras", {}).items():
        if "innen" not in e:
            continue
        for s, vz in tier_skelett.SEITEN:
            spalten = [i for i, n in enumerate(namen) if n.startswith(en + "_" + s)]
            if not spalten:
                continue
            m = (P[:, 1] - mitte) * vz < e["innen"]
            w[np.ix_(m, spalten)] = 0.0
            gemein.log(name, "innen frei von %s_%s: %d Punkte" % (en, s, int(m.sum())))
    # points that hung on the wing alone (a veil piece on the flank): the weights of the nearest point that still has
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
        gemein.log(name, "innen nur am Fluegel, vom Nachbarn: %d Punkte" % int(leer.sum()))
    return w / np.maximum(w.sum(axis=1, keepdims=True), 1e-9)


DISTAL = ("unterarm_", "mittelhand_", "zehe_vorne_", "unterschenkel_", "mittelfuss_", "zehe_hinten_")
PROXIMAL = {"oberarm_": "vorne_", "oberschenkel_": "hinten_"}


def klasse(knochen):
    """What a bone stands for when deciding whether skin may join two parts"""
    for d in DISTAL:
        if knochen.startswith(d):
            return "D" + ("vorne_" if d in DISTAL[:3] else "hinten_") + knochen[-1]
    for pr, wo in PROXIMAL.items():
        if knochen.startswith(pr):
            return "P" + wo + knochen[-1]
    if knochen.startswith("horn") or knochen.startswith("starr"):
        return "H"
    if knochen in ("kopf", "kiefer"):
        return "K"
    if knochen.startswith(("fluegel_", "finger_", "kralle_")):
        return "F" if knochen.startswith("finger_") else "W"
    if knochen.startswith("schwanz_"):
        return "S"
    if knochen == "becken" or knochen.startswith("ruecken_"):
        return "T"
    return "R"   # neck, shoulder blades, tail


FEDER_FREI = False


def bruecke(klassen):
    """True if one face joins parts that the new skin only fused because they touched in the model's pose: a lower
    leg with the trunk or another leg, a rigid horn with anything but the head"""
    if "H" in klassen and klassen - {"H", "K"}:
        return True
    # a veil from the head welded on the chest (the neck lies between them); a wing welded on a leg
    if "K" in klassen and "T" in klassen:
        return True
    if ("W" in klassen or "F" in klassen) and any(k[0] in "DP" for k in klassen):
        return True
    # trailing wing feathers lying on the tail
    if "F" in klassen and "S" in klassen:
        return True
    # a bird's folded trailing feathers lie loose on its flank (a bat's membrane grows from it: not there)
    if FEDER_FREI and "F" in klassen and klassen & {"T", "R"}:
        return True
    beine = {k[1:] for k in klassen if k[0] in "DP"}
    unten = {k[1:] for k in klassen if k[0] == "D"}
    if unten and (klassen & {"R", "T", "S", "K"} or len(beine) > 1):
        return True
    return False


def bruecken_trennen(name, obj, arm, namen, w):
    """The voxel skin welds what touches (a raised foreleg on the chest, belly fur on the legs, a curled horn on the
    neck); moving apart, those welds stretch into rubber sheets. Their faces are cut: a small opening hidden in fur
    reads far better than a sheet"""
    import bmesh
    P = gemein.punkte(obj)
    haupt = w.argmax(axis=1)
    kl = [klasse(namen[i]) for i in haupt]
    # the lower half of an upper arm or thigh is leg, not shoulder: fur welded there to the chest is a bridge too
    for i, j in enumerate(haupt):
        if kl[i][0] == "P":
            b = arm.data.bones[namen[j]]
            k, e = np.array(b.head_local), np.array(b.tail_local)
            t = float(np.dot(P[i] - k, e - k) / max(np.dot(e - k, e - k), 1e-9))
            if t > 0.5:
                kl[i] = "D" + kl[i][1:]
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    weg = [f for f in bm.faces if bruecke({kl[v.index] for v in f.verts})]
    bmesh.ops.delete(bm, geom=weg, context="FACES_ONLY")
    bmesh.ops.delete(bm, geom=[e for e in bm.edges if not e.link_faces], context="EDGES")
    lose = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=lose, context="VERTS")
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.update()
    gemein.log(name, "Bruecken getrennt: %d Flaechen, %d lose Punkte" % (len(weg), len(lose)))


def naechste_knochen(kopie, arm, n=3):
    """Fallback when bone heat finds no solution at all (Dornmoloch 2026-12-06, spiky body): every point of the
    stand-in takes the n nearest deforming bones, weighted by 1 / distance^4 to the bone segment"""
    knochen = [b for b in arm.data.bones if b.use_deform and b.name not in ("wurzel", "root")]
    P = np.array([v.co for v in kopie.data.vertices])
    D = np.empty((len(P), len(knochen)))
    for j, b in enumerate(knochen):
        a, e = np.array(b.head_local), np.array(b.tail_local)
        ab = e - a
        t = np.clip(((P - a) @ ab) / max(float(ab @ ab), 1e-9), 0.0, 1.0)
        D[:, j] = np.linalg.norm(P - (a + t[:, None] * ab), axis=1)
    kopie.vertex_groups.clear()
    gruppen = [kopie.vertex_groups.new(name=b.name) for b in knochen]
    nah = np.argsort(D, axis=1)[:, :n]
    for i in range(len(P)):
        w = 1.0 / (D[i, nah[i]] ** 4 + 1e-8)
        w /= w.sum()
        for j, wj in zip(nah[i], w):
            if wj > 0.01:
                gruppen[j].add([i], float(wj), "REPLACE")
    gemein.log(arm.name, "Waerme ersetzt durch naechste Knochen (%d Punkte, %d Knochen)" % (len(P), len(knochen)))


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
    # coarser stand-ins until bone heat reaches 90 % of the points; if none does, the best one is kept
    # (2026-12-06: the Dornmoloch never reached 90 %, and the last stand-in was removed before it was used)
    beste, beste_anteil = None, -1.0
    for v in (voxel, voxel * 1.4, voxel * 2.0, voxel * 2.8):
        kopie = ow.ersatzhuelle(obj, v)
        ow.waerme(kopie, arm, gross)
        anteil = sum(1 for p in kopie.data.vertices if p.groups) / max(len(kopie.data.vertices), 1)
        gemein.log(name, "Waerme auf Voxel %.1f mm: %.0f %% der Punkte" % (v * 1000, anteil * 100))
        if anteil > beste_anteil:
            if beste is not None:
                bpy.data.objects.remove(beste)
            beste, beste_anteil = kopie, anteil
        else:
            bpy.data.objects.remove(kopie)
        if anteil > 0.9:
            break
    kopie = beste
    if beste_anteil < 0.5:
        naechste_knochen(kopie, arm)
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
    w = innen_frei(name, P, w, namen, mitte)
    w = starr_machen(name, P, w, namen, mitte)
    bau.gewichte_schreiben(obj, arm, namen, w)
    global FEDER_FREI
    FEDER_FREI = bool(tier_skelett.GELENKE[name].get("vogel"))
    if "trennen=0" not in args:
        bruecken_trennen(name, obj, arm, namen, w)
        P = gemein.punkte(obj)
        kanten = bau.kanten(obj)
        ruhe_kanten = np.linalg.norm(P[kanten[:, 0]] - P[kanten[:, 1]], axis=1)
        paare_nah = og.nachbarn_raum(P, 0.006 * hoehe)
        insel = bau.inseln(obj)
        paare_nah = paare_nah[insel[paare_nah[:, 0]] != insel[paare_nah[:, 1]]]
        ruhe_nah = np.linalg.norm(P[paare_nah[:, 0]] - P[paare_nah[:, 1]], axis=1)
    gemein.speichern(name, "03_animationen.blend")
    nachher = og.messen(obj, arm, paare_nah, kanten, ruhe_kanten, ruhe_nah, aktionen)
    for aktion in aktionen:
        gemein.log(name, "%-14s vorher Dehnung %.2f Luecke %5.1f cm   nachher Dehnung %.2f Luecke %5.1f cm" % (
            aktion, vorher[aktion][0], 100 * vorher[aktion][1], nachher[aktion][0], 100 * nachher[aktion][1]))


if __name__ == "__main__":
    main()
