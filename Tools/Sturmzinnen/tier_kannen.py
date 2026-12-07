"""Rudelfuehrer (Boris 2026-12-07): "die Blueten in der Maehne alle ein bisschen pulsieren lassen ... durchzaehlen und
einzeln pulsieren lassen, abwechselnd". The pitcher flowers (Kannen) of its mane are counted and each gets a beat of its
own, written into the alpha of the vertex colour "Bewegung" of 03_animationen.blend (after tier_waerme / tier_bewegung,
before tier_export):

  A  1 = no pitcher; below 0.95 = a pitcher, its beat (phase 0..1) is A / 0.9

How: in the original Tripo body (arbeit/03_original.blend) every pitcher is a loose piece of its own. Pieces in the
mane that are small and mostly the pitchers' wine red (sampled from the base colour map at their UVs) are counted as
pitchers, each with a random phase. The closed game skin (orden_huelle) takes the phase of the nearest original point.
M_Sturm_Kreatur reads it: KannenPuls > 0 lets each pitcher swell and glow on its own beat.

    blender -b --factory-startup -P Tools/Sturmzinnen/tier_kannen.py -- <Name> [bild]
"""
import os
import random
import sys

import bpy
import bmesh
import numpy as np
from mathutils.kdtree import KDTree

HIER = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.path.join(os.path.dirname(HIER), "Nachtwesen"))
import gemein  # noqa: E402

# where the mane is (metres, model space x from tail to nose), how big a pitcher piece may be, how red it must be
MAEHNE = {"Rudelfuehrer": dict(x=(0.25, 1.25), z=(0.55, 1.9), groesse=0.30, rot=1.25)}
# a skin point takes the phase of an original pitcher point this close (metres)
NAEHE = 0.02
# how many flowers the mane's pitcher pieces are gathered into
BLUETEN = 72


def basisfarbe(obj):
    """The base colour image of the original's material and its pixels (h, w, 4)"""
    for slot in obj.material_slots:
        if slot.material and slot.material.use_nodes:
            for n in slot.material.node_tree.nodes:
                if n.type == "TEX_IMAGE" and n.image and "normal" not in n.image.name.lower() \
                        and "rough" not in n.image.name.lower() and "metal" not in n.image.name.lower():
                    img = n.image
                    w, h = img.size
                    px = np.array(img.pixels[:], dtype=np.float32).reshape(h, w, 4)
                    return px
    return None


def kannen_zaehlen(name, obj):
    regel = MAEHNE[name]
    me = obj.data
    M = obj.matrix_world
    P = np.array([tuple(M @ v.co) for v in me.vertices])
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.verts.ensure_lookup_table()
    # loose pieces: flood over edges
    teil = -np.ones(len(bm.verts), dtype=np.int64)
    n_teile = 0
    for v in bm.verts:
        if teil[v.index] >= 0:
            continue
        stapel = [v]
        teil[v.index] = n_teile
        while stapel:
            a = stapel.pop()
            for e in a.link_edges:
                b = e.other_vert(a)
                if teil[b.index] < 0:
                    teil[b.index] = n_teile
                    stapel.append(b)
        n_teile += 1
    # colour per piece from the UVs of its faces
    px = basisfarbe(obj)
    farbe = np.zeros((n_teile, 3))
    anzahl = np.zeros(n_teile)
    uv = bm.loops.layers.uv.active
    if px is not None and uv is not None:
        h, w = px.shape[:2]
        for f in bm.faces:
            for loop in f.loops:
                u, v = loop[uv].uv
                x = int((u % 1.0) * (w - 1))
                y = int((v % 1.0) * (h - 1))
                farbe[teil[loop.vert.index]] += px[y, x, :3]
                anzahl[teil[loop.vert.index]] += 1
    farbe /= np.maximum(anzahl, 1)[:, None]
    bm.free()
    kannen = []
    for i in range(n_teile):
        m = teil == i
        lo, hi = P[m].min(0), P[m].max(0)
        mitte = (lo + hi) / 2
        r, g, b = farbe[i]
        if (regel["x"][0] <= mitte[0] <= regel["x"][1] and regel["z"][0] <= mitte[2] <= regel["z"][1]
                and np.linalg.norm(hi - lo) <= regel["groesse"] and m.sum() >= 12
                and r > regel["rot"] * g and r > b):
            kannen.append(i)
    # the Tripo pieces are petals and cups of 7..20 cm, several to one flower (touch-merging chains the dense collar
    # into ~24 blobs): the piece centres are gathered into BLUETEN compact clusters (k-means), each beats as one flower
    teile = len(kannen)
    mitten = np.array([(P[teil == k].min(0) + P[teil == k].max(0)) / 2 for k in kannen])
    rnd = np.random.default_rng(3)
    zahl = min(BLUETEN, teile)
    zentren = mitten[rnd.choice(teile, zahl, replace=False)].copy()
    for _ in range(60):
        wahl = np.argmin(((mitten[:, None, :] - zentren[None]) ** 2).sum(-1), axis=1)
        for c in range(zahl):
            if (wahl == c).any():
                zentren[c] = mitten[wahl == c].mean(0)
    for k, w in zip(kannen, wahl):
        teil[teil == k] = n_teile + int(w)
    kannen = sorted({n_teile + int(w) for w in wahl})
    gemein.log(name, "Original: %d lose Teile, %d davon Kannenteile, zu %d Blueten zusammengefasst" % (
        n_teile, teile, len(kannen)))
    return P, teil, kannen


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    name = args[0]
    obj, _ = gemein.oeffnen(name, "03_original.blend")
    P, teil, kannen = kannen_zaehlen(name, obj)
    rnd = random.Random(7)
    # phases spread evenly and shuffled: neighbours never beat together
    phasen = {k: (i + rnd.random() * 0.5) / len(kannen) for i, k in enumerate(rnd.sample(kannen, len(kannen)))}
    ist = np.isin(teil, kannen)
    baum = KDTree(int(ist.sum()))
    idx = np.nonzero(ist)[0]
    for j, i in enumerate(idx):
        baum.insert(P[i], j)
    baum.balance()

    obj, arm = gemein.oeffnen(name, "03_animationen.blend")
    me = obj.data
    M = obj.matrix_world
    attr = me.color_attributes.get("Bewegung")
    if attr is None:
        attr = me.color_attributes.new("Bewegung", "FLOAT_COLOR", "POINT")
        werte = np.zeros((len(me.vertices), 4), np.float32)
    else:
        werte = np.zeros(len(me.vertices) * 4, np.float32)
        attr.data.foreach_get("color", werte)
        werte = werte.reshape(-1, 4)
    werte[:, 3] = 1.0
    getroffen = set()
    for v in me.vertices:
        co, j, d = baum.find(M @ v.co)
        if j is not None and d <= NAEHE:
            k = teil[idx[j]]
            werte[v.index, 3] = 0.9 * phasen[k]
            getroffen.add(k)
    attr.data.foreach_set("color", werte.ravel())
    me.color_attributes.active_color = attr
    me.color_attributes.render_color_index = me.color_attributes.find("Bewegung")
    gemein.log(name, "Kannen auf der Haut: %d Punkte, %d der %d Kannen getroffen" % (
        int((werte[:, 3] < 0.95).sum()), len(getroffen), len(kannen)))
    gemein.speichern(name, "03_animationen.blend")
    if "bild" in args:
        # the pitchers in their phase colours, from the side
        mat = bpy.data.materials.new("Kannen_Bild")
        mat.use_nodes = True
        nt = mat.node_tree
        attr_node = nt.nodes.new("ShaderNodeVertexColor")
        attr_node.layer_name = "Bewegung"
        rampe = nt.nodes.new("ShaderNodeValToRGB")
        nt.links.new(attr_node.outputs["Alpha"], rampe.inputs["Fac"])
        nt.links.new(rampe.outputs["Color"], nt.nodes["Principled BSDF"].inputs["Base Color"])
        rampe.color_ramp.elements[0].color = (1, 0, 0, 1)
        rampe.color_ramp.elements[1].position = 0.94
        rampe.color_ramp.elements[1].color = (0, 0, 1, 1)
        hell = rampe.color_ramp.elements.new(0.95)
        hell.color = (0.7, 0.7, 0.7, 1)
        obj.data.materials.clear()
        obj.data.materials.append(mat)
        gemein.bild(name, obj, "kannen_seite.png") if hasattr(gemein, "bild") else None


if __name__ == "__main__":
    main()
