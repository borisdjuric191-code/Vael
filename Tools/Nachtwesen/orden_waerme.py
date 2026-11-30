"""Weights that read the model (Boris 2026-11-30: "eine Loesung, die das Mesh liest und die Bewegungen natuerlich
haelt ohne zu verformen").

Blender's bone heat ("automatic weights") lets heat flow from every bone through the body's volume, so the weights
follow the real shape: a thick arm gets an arm-shaped falloff, the elbow blends where the flesh actually folds. It
fails on the Tripo meshes as they are (open, overlapping shells: robe over body, sleeve over arm). So it runs on a
watertight stand-in: the body voxel-remeshed into one closed skin, heat-weighted there, and the weights carried over
to the real mesh from the nearest point of that skin (separate shells lying on each other get the same weights, so
nothing can open between them).

Afterwards the thumbs are moved to the hand (orden_gewichte.daumen_loesen) and every point keeps its 4 strongest.
Works on arbeit/03_animationen.blend, measures like orden_gewichte.py:
    blender -b --factory-startup -P Tools/Nachtwesen/orden_waerme.py -- O_<Rang> [voxel=0.012]
"""
import os
import sys

import bpy
import numpy as np

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import bau  # noqa: E402
import gemein  # noqa: E402
import orden_gewichte as og  # noqa: E402

KEINE_HAUT = ("root",)
# Half width (m) of the three-step blend through the elbow helper after the heat
ELLBOGEN_BREITE = 0.06
# Arm bones fade out between these distances (m) from the arm's bone line
ARM_INNEN = 0.2
ARM_AUSSEN = 0.34
# Rounds that glue cloth layers lying on each other (robe over lining): with too few the lining flashed through
LAGEN_RUNDEN = 6
LAGEN_ABSTAND = 0.04
# Loose pieces smaller than this (points) take the weights of the surface they lie on (rags on a sleeve)
KLEINE_INSEL = 0   # off: Tripo meshes fall into thousands of small pieces, gluing them tore more (2026-11-30)
SCHWEBT = False


def ersatzhuelle(obj, voxel):
    """A closed copy of the body: voxel remesh, then a little smoothing"""
    kopie = obj.copy()
    kopie.data = obj.data.copy()
    kopie.name = obj.name + "_Huelle"
    bpy.context.scene.collection.objects.link(kopie)
    for m in list(kopie.modifiers):
        kopie.modifiers.remove(m)
    kopie.vertex_groups.clear()
    kopie.parent = None
    kopie.matrix_world = obj.matrix_world.copy()
    rm = kopie.modifiers.new("Huelle", "REMESH")
    rm.mode = "VOXEL"
    rm.voxel_size = voxel
    rm.adaptivity = 0.0
    bpy.context.view_layer.objects.active = kopie
    for o in bpy.context.scene.objects:
        o.select_set(o == kopie)
    bpy.ops.object.modifier_apply(modifier=rm.name)
    gemein.log(obj.name, "Ersatzhuelle: %d Punkte (Voxel %.1f mm)" % (len(kopie.data.vertices), voxel * 1000))
    return kopie


def waerme(kopie, arm, gross=10.0):
    """Bone heat on the stand-in, only the deforming bones. The solver loses precision on a body two metres tall:
    it runs on a copy scaled up (stand-in and bones), then both go back"""
    from mathutils import Matrix
    kopie.data.transform(Matrix.Scale(gross, 4))
    arm.data.transform(Matrix.Scale(gross, 4))
    bpy.context.view_layer.update()
    namen = {b.name for b in arm.data.bones}
    for b in arm.data.bones:
        # a hand with finger joints (orden_finger.py) moves its skin with them, the old finger bone only measures
        alt_finger = b.name.startswith("middle_01_") and ("finger_1_1_" + b.name[-1]) in namen
        # a gliding body (schwebt: Beichtvater) moves nothing with its legs, the mantle hangs from the pelvis
        b.use_deform = b.name not in KEINE_HAUT and not alt_finger
    for o in bpy.context.scene.objects:
        o.select_set(o in (kopie, arm))
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.parent_set(type="ARMATURE_AUTO")
    kopie.data.transform(Matrix.Scale(1.0 / gross, 4))
    arm.data.transform(Matrix.Scale(1.0 / gross, 4))
    bpy.context.view_layer.update()
    leer = sum(1 for v in kopie.data.vertices if not v.groups)
    gemein.log(kopie.name, "Waerme: %d von %d Punkten ohne Gewicht" % (leer, len(kopie.data.vertices)))


def uebertragen(obj, kopie, arm):
    """Weights from the nearest point of the stand-in's surface, interpolated over its face"""
    obj.vertex_groups.clear()
    for g in kopie.vertex_groups:
        obj.vertex_groups.new(name=g.name)
    dt = obj.modifiers.new("Uebertrag", "DATA_TRANSFER")
    dt.object = kopie
    dt.use_vert_data = True
    dt.data_types_verts = {"VGROUP_WEIGHTS"}
    dt.vert_mapping = "POLYINTERP_NEAREST"
    dt.layers_vgroup_select_src = "ALL"
    dt.layers_vgroup_select_dst = "NAME"
    # the armature modifier must come after: move the transfer to the top
    bpy.context.view_layer.objects.active = obj
    for o in bpy.context.scene.objects:
        o.select_set(o == obj)
    while obj.modifiers[0].name != dt.name:
        bpy.ops.object.modifier_move_up(modifier=dt.name)
    bpy.ops.object.modifier_apply(modifier=dt.name)


def arm_reichweite(arm, P, w, namen, innen=ARM_INNEN, aussen=ARM_AUSSEN):
    """Arm bones only reach so far from the arm (Narbenschwester 2026-11-30: where sleeve and robe grew together in
    the stand-in the heat ran from the elbow into the front of the robe and dragged it along). Beyond a distance
    from the arm's bone line their weight fades out; what they lose goes to the other bones of the point"""
    for s in ("l", "r"):
        if "upperarm_" + s not in namen:
            continue
        kette = [arm.data.bones[n] for n in ("upperarm_" + s, "lowerarm_" + s, "hand_" + s) if n in arm.data.bones]
        ab = np.min([bau.abstand_strecke(P, np.array(b.head_local), np.array(b.tail_local)) for b in kette], axis=0)
        faktor = np.clip((aussen - ab) / (aussen - innen), 0.0, 1.0)
        for j, n in enumerate(namen):
            if n.endswith("_" + s) and n.split("_")[0] in ("upperarm", "ellbogen", "lowerarm", "handgelenk", "hand",
                                                             "middle", "finger", "daumen"):
                w[:, j] *= faktor
    summe = w.sum(axis=1, keepdims=True)
    return w / np.maximum(summe, 1e-9)


def ellbogen_schaerfen(arm, P, w, namen, breite=ELLBOGEN_BREITE):
    """Bone heat lets the elbow fade over part of both arm bones, so a bent arm curved like a banana (Boris
    2026-11-30). The share upper arm + elbow helper + forearm keep per point stays; inside it the skin is split again
    by which side of the elbow the point lies on: upper arm, then three narrow steps through the half-joint, then
    forearm only"""
    for s in ("l", "r"):
        teile = ["upperarm_" + s, "ellbogen_" + s, "lowerarm_" + s]
        if not all(t in namen for t in teile):
            continue
        idx = [namen.index(t) for t in teile]
        anteil = w[:, idx].sum(axis=1)
        ob, un = arm.data.bones["upperarm_" + s], arm.data.bones["lowerarm_" + s]
        gelenk = np.array(un.head_local)
        richtung = np.array((ob.tail_local - ob.head_local).normalized() + (un.tail_local - un.head_local).normalized())
        richtung /= max(np.linalg.norm(richtung), 1e-9)
        t = np.clip(0.5 + ((P - gelenk) @ richtung) / (2.0 * breite), 0.0, 1.0)
        w[:, idx[0]] = anteil * (1 - t) ** 2
        w[:, idx[1]] = anteil * 2 * t * (1 - t)
        w[:, idx[2]] = anteil * t * t
    return w


def gewichte_lesen(obj, namen):
    w = np.zeros((len(obj.data.vertices), len(namen)))
    gi = {g.index: g.name for g in obj.vertex_groups}
    spalte = {n: i for i, n in enumerate(namen)}
    for v in obj.data.vertices:
        for g in v.groups:
            n = gi[g.group]
            if n in spalte:
                w[v.index, spalte[n]] = g.weight
    return w


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    name = args[0]
    voxel = float(next((a.split("=")[1] for a in args if a.startswith("voxel=")), "0.012"))
    obj, arm = gemein.oeffnen(name, "03_animationen.blend")
    global SCHWEBT
    import kobold_skelett
    SCHWEBT = bool(kobold_skelett.GELENKE.get(name, {}).get("schwebt"))
    P = gemein.punkte(obj)
    kanten = bau.kanten(obj)
    ruhe_kanten = np.linalg.norm(P[kanten[:, 0]] - P[kanten[:, 1]], axis=1)
    paare_nah = og.nachbarn_raum(P, 0.012)
    insel = bau.inseln(obj)
    paare_nah = paare_nah[insel[paare_nah[:, 0]] != insel[paare_nah[:, 1]]]
    ruhe_nah = np.linalg.norm(P[paare_nah[:, 0]] - P[paare_nah[:, 1]], axis=1)
    aktionen = og.aktionen_von(arm)
    vorher = og.messen(obj, arm, paare_nah, kanten, ruhe_kanten, ruhe_nah, aktionen)
    bau.ruhe(arm)
    bpy.context.view_layer.update()
    # the solver gives up on some bodies at a fine grid (Narbenschwester): then a coarser stand-in
    for v in (voxel, 0.016, 0.02, 0.025):
        kopie = ersatzhuelle(obj, v)
        waerme(kopie, arm)
        if sum(1 for p in kopie.data.vertices if p.groups) > 0.9 * len(kopie.data.vertices):
            break
        bpy.data.objects.remove(kopie)
    uebertragen(obj, kopie, arm)
    bpy.data.objects.remove(kopie)
    namen = [b.name for b in arm.data.bones if b.use_deform]
    w = gewichte_lesen(obj, namen)
    # points the heat did not reach take their neighbours' weights (over the edges), never a fixed bone: a hem point
    # nailed to the pelvis beside points that walk with the calf tore the robe open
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
    leer = w.sum(axis=1) < 1e-6
    w[leer, namen.index("pelvis")] = 1.0
    w /= np.maximum(w.sum(axis=1, keepdims=True), 1e-9)
    # loose small pieces (rags, straps, fragments of the Tripo cloth) take the weights of the nearest point of a big
    # surface, so they ride on it instead of drifting apart and showing the lining through the cracks
    from mathutils import kdtree
    groesse = np.bincount(insel)[insel]
    gross = np.where(groesse >= KLEINE_INSEL)[0]
    klein = np.where(groesse < KLEINE_INSEL)[0]
    if KLEINE_INSEL and len(gross) and len(klein):
        baum = kdtree.KDTree(len(gross))
        for k, i in enumerate(gross):
            baum.insert(P[i], k)
        baum.balance()
        for i in klein:
            _, k, ab = baum.find(P[i])
            if ab < 0.04:
                w[i] = w[gross[k]]
        gemein.log(name, "Kleine Teile an die Flaeche: %d Punkte" % len(klein))
    # shells lying on each other move together (sleeve and arm), a light pass over the edges evens tiny steps
    raum = og.nachbarn_raum(P, LAGEN_ABSTAND)
    w = og.glaetten(w, raum[insel[raum[:, 0]] != insel[raum[:, 1]]], LAGEN_RUNDEN)
    w = og.glaetten(w, kanten_, 2)
    w /= np.maximum(w.sum(axis=1, keepdims=True), 1e-9)
    w = arm_reichweite(arm, P, w, namen)
    w = ellbogen_schaerfen(arm, P, w, namen)
    # a gliding body (schwebt: Beichtvater): the legs took part in the heat (else the hands drew the mantle), but
    # what they got goes to the pelvis, so the dangling legs of the borrowed clips move nothing
    if SCHWEBT:
        becken = namen.index("pelvis")
        for j, n in enumerate(namen):
            if n.startswith(("thigh_", "calf_", "foot_", "ball_")):
                w[:, becken] += w[:, j]
                w[:, j] = 0.0
    # thumbs without bones of their own go to the hand (sides with finger joints have them)
    ohne = {s: v for s, v in og.daumen_von(name).items() if "daumen_1_" + s not in namen}
    if ohne:
        alt = og.daumen_von
        og.daumen_von = lambda n: ohne
        w = og.daumen_loesen(P, w, [n for n in namen], name) if all("middle_01_" + s in namen for s in ohne) else w
        og.daumen_von = alt
    bau.gewichte_schreiben(obj, arm, namen, w)
    gemein.speichern(name, "03_animationen.blend")
    nachher = og.messen(obj, arm, paare_nah, kanten, ruhe_kanten, ruhe_nah, aktionen)
    for aktion in aktionen:
        gemein.log(name, "%-18s vorher Dehnung %.2f Luecke %4.1f cm   nachher Dehnung %.2f Luecke %4.1f cm" % (
            aktion, vorher[aktion][0], 100 * vorher[aktion][1], nachher[aktion][0], 100 * nachher[aktion][1]))


if __name__ == "__main__":
    main()
