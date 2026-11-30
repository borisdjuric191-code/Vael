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
    for b in arm.data.bones:
        b.use_deform = b.name not in KEINE_HAUT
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
    # shells lying on each other move together (sleeve and arm), a light pass over the edges evens tiny steps
    raum = og.nachbarn_raum(P, og.RAUM)
    w = og.glaetten(w, raum[insel[raum[:, 0]] != insel[raum[:, 1]]], 2)
    w = og.glaetten(w, kanten_, 2)
    w /= np.maximum(w.sum(axis=1, keepdims=True), 1e-9)
    w = og.daumen_loesen(P, w, namen, name)
    bau.gewichte_schreiben(obj, arm, namen, w)
    gemein.speichern(name, "03_animationen.blend")
    nachher = og.messen(obj, arm, paare_nah, kanten, ruhe_kanten, ruhe_nah, aktionen)
    for aktion in aktionen:
        gemein.log(name, "%-18s vorher Dehnung %.2f Luecke %4.1f cm   nachher Dehnung %.2f Luecke %4.1f cm" % (
            aktion, vorher[aktion][0], 100 * vorher[aktion][1], nachher[aktion][0], 100 * nachher[aktion][1]))


if __name__ == "__main__":
    main()
