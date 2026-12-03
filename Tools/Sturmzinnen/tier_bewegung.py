"""Sturmzinnen creatures (Boris 2026-12-03, every creature moves its own way), step 5b: what moves on the skin
without bones, written into the vertex colour "Bewegung" of 03_animationen.blend (after tier_waerme, before
tier_export). M_Sturm_Kreatur reads it in its World Position Offset:

  R  schwappen: loose mass that swings after the body and flutters in the wind (veil, rags, hair, braids, wool),
     0 fixed .. 1 the free end (grows with the distance from where it hangs on)
  G  beben: stiff points that ring when it shudders (the Donnerbock's back spikes), 0 at their root .. 1 at the tip
  B  naht: the gaps between the Donnerbock's armour plates, which go red-hot as it heats up (deep crevices of the
     plated body: ambient occlusion over a few centimetres, without fur, head and spikes)

And for the Mnemoth a second UV map "Zeichen" on its four tusks: u runs along the tusk (metres / ZEICHEN_LAENGE),
v once round it (0..1), the rest of the body (-1, -1); the material lays the band of signs T_Mnemoth_Zahnzeichen
on it.

    blender -b --factory-startup -P Tools/Sturmzinnen/tier_bewegung.py -- <Name> [bild]
"""
import heapq
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

HIER = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.path.join(os.path.dirname(HIER), "Nachtwesen"))
import gemein  # noqa: E402

# 8 signs along one metre of tusk
ZEICHEN_LAENGE = 1.0


def nachbarn(me):
    n = [[] for _ in me.vertices]
    for e in me.edges:
        a, b = e.vertices
        laenge = (me.vertices[a].co - me.vertices[b].co).length
        n[a].append((b, laenge))
        n[b].append((a, laenge))
    return n


def dijkstra(nb, starts, erlaubt):
    """Distance over the mesh's edges from the start points, only through allowed points"""
    d = np.full(len(nb), np.inf)
    heap = []
    for s in starts:
        d[s] = 0.0
        heap.append((0.0, s))
    heapq.heapify(heap)
    while heap:
        dist, v = heapq.heappop(heap)
        if dist > d[v]:
            continue
        for w, l in nb[v]:
            if erlaubt[w] and dist + l < d[w]:
                d[w] = dist + l
                heapq.heappush(heap, (dist + l, w))
    return d


def glaetten(nb, werte, runden=2):
    w = werte.copy()
    for _ in range(runden):
        neu = w.copy()
        for v, ns in enumerate(nb):
            if ns:
                neu[v] = 0.5 * w[v] + 0.5 * np.mean([w[n] for n, _ in ns])
        w = neu
    return w


def duenne(obj, P, N, grenze):
    """Points where the skin is thinner than grenze (m): a ray inwards meets the other side soon (veil, rags, hair)"""
    bvh = BVHTree.FromObject(obj, bpy.context.evaluated_depsgraph_get())
    dick = np.full(len(P), 1.0)
    for i in range(len(P)):
        n = Vector(N[i])
        hit = bvh.ray_cast(Vector(P[i]) - n * 0.0015, -n, 0.3)
        if hit[0] is not None:
            dick[i] = hit[3] + 0.0015
    return dick < grenze, dick


def textur_farben(name, obj):
    """The baked skin colour under every point (export/haut/T_<Name>_basecolor.png at the point's UV)"""
    pfad = gemein.ordner(name, "export", "haut", "T_%s_basecolor.png" % name)
    if not os.path.exists(pfad):
        pfad = gemein.ordner(name, "export", "T_%s_basecolor.png" % name)
    bild = bpy.data.images.load(pfad)
    w, h = bild.size
    px = np.array(bild.pixels[:], dtype=np.float32).reshape(h, w, 4)
    me = obj.data
    uv = me.uv_layers.active.data
    farbe = np.zeros((len(me.vertices), 3), np.float32)
    zahl = np.zeros(len(me.vertices))
    for loop in me.loops:
        u, v = uv[loop.index].uv
        x = min(w - 1, max(0, int(u * w)))
        y = min(h - 1, max(0, int(v * h)))
        farbe[loop.vertex_index] += px[y, x, :3]
        zahl[loop.vertex_index] += 1
    return farbe / np.maximum(zahl, 1)[:, None]


def gewicht(obj, P, knochen):
    """Weight of the bones (names, or name starts ending in *) on every point"""
    g = np.zeros(len(P))
    gruppen = {vg.index: vg.name for vg in obj.vertex_groups}
    for v in obj.data.vertices:
        for e in v.groups:
            n = gruppen.get(e.group, "")
            if any(n == k or (k.endswith("*") and n.startswith(k[:-1])) for k in knochen):
                g[v.index] += e.weight
    return g


def haengend(nb, frei, P, laenge):
    """Free parts: 0 where they hang on the fixed body, 1 at laenge (m) along them"""
    fest = [i for i in range(len(P)) if not frei[i] and any(frei[n] for n, _ in nb[i])]
    d = dijkstra(nb, fest, frei | ~frei)
    d[~frei] = 0.0
    return np.clip(np.nan_to_num(d / laenge, posinf=1.0), 0.0, 1.0)


def stufe(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3 - 2 * t)


# ---- per creature

def donnerbock(name, obj, arm, P, N, nb):
    """The spikes along the back: everything well above the line of the spine, from the croup to the withers (the
    horns stay out: they start in front of the withers)"""
    b = arm.data.bones
    a, e = b["becken"].head_local, b["ruecken_3"].tail_local
    t = np.clip((P[:, 0] - a.x) / (e.x - a.x), 0.0, 1.0)
    ruecken = a.z + (e.z - a.z) * t
    ueber = P[:, 2] - ruecken
    im_bereich = (P[:, 0] > a.x - 0.15) & (P[:, 0] < e.x + 0.06)
    G = stufe(0.3, 0.7, ueber) * im_bereich
    # the seams between the plates: points deep in a crevice (rays out of them soon hit the skin again)
    zu = verdeckt(obj, P, N, 0.12, 14)
    farbe = textur_farben(name, obj)
    platte = stufe(0.34, 0.24, farbe.mean(axis=1))
    kopf = np.clip(gewicht(obj, P, ["kopf*", "hals*", "kiefer*", "ohr*"]) * 2.0, 0.0, 1.0)
    duenn = duenne(obj, P, N, 0.035)[0]
    # the head stands in front of the withers
    vorn = stufe(e.x + 0.15, e.x + 0.35, P[:, 0])
    B = stufe(0.3, 0.6, zu) * platte * (1.0 - kopf) * (1.0 - vorn) * (G < 0.05) * ~duenn
    B = np.clip(glaetten(nb, B, 2) * 1.3, 0.0, 1.0)
    return np.zeros(len(P)), G, B


def verdeckt(obj, P, N, weite, strahlen):
    """Share of rays out of every point over its normal that meet the skin again within weite (m)"""
    bvh = BVHTree.FromObject(obj, bpy.context.evaluated_depsgraph_get())
    rng = np.random.default_rng(3)
    richt = rng.normal(size=(strahlen, 3))
    richt /= np.linalg.norm(richt, axis=1)[:, None]
    zu = np.zeros(len(P))
    for i in range(len(P)):
        n = Vector(N[i])
        start = Vector(P[i]) + n * 0.004
        treffer = 0
        zahl = 0
        for d in richt:
            r = Vector(d)
            if r.dot(n) < 0:
                r = -r
            r = (r + n * 0.3).normalized()
            zahl += 1
            if bvh.ray_cast(start, r, weite)[0] is not None:
                treffer += 1
        zu[i] = treffer / zahl
    return zu


def mnemoth(name, obj, arm, P, N, nb):
    """The long hair hanging round its body and legs, the braids by its head, the rags of the saddle cloth: thin
    parts and the dark fur below the line of its back swing; nothing on the tusks and the trunk (bones of their own),
    little near the ground (the feet must stand)"""
    farbe = textur_farben(name, obj)
    hell = farbe.mean(axis=1)
    duenn, dick = duenne(obj, P, N, 0.06)
    ruecken_z = np.interp(P[:, 0], [-3.4, -2.3, 0.2, 1.3], [2.6, 3.0, 3.4, 3.4])
    unter = np.clip((ruecken_z - P[:, 2]) / 1.6, 0.0, 1.0)
    fell = (hell < 0.16).astype(float) * unter
    R = np.maximum(fell * 0.7, duenn * haengend(nb, duenn, P, 0.4))
    R *= stufe(0.35, 1.0, P[:, 2])
    R *= 1.0 - np.clip(gewicht(obj, P, ["hauer_*", "ruessel_*"]), 0.0, 1.0)
    return glaetten(nb, R), np.zeros(len(P))


def schleiermahr(name, obj, arm, P, N, nb):
    """The veil, its rags and the tail's hair: the thin parts, freer the further they hang from the body; the wing
    membranes are thin too but have bones of their own"""
    duenn, dick = duenne(obj, P, N, 0.09)
    fluegel = gewicht(obj, P, ["fluegel_*", "finger_*", "kralle_*"])
    beine = gewicht(obj, P, ["unterarm_*", "mittelhand_*", "unterschenkel_*", "mittelfuss_*", "zehe_*"])
    frei = duenn & (fluegel < 0.3) & (beine < 0.5)
    R = haengend(nb, frei, P, 0.3)
    R *= stufe(0.15, 0.6, P[:, 2])
    # the ears are thin too, but stand still
    kopf = arm.data.bones["kopf"].head_local
    R[(P[:, 2] > kopf.z - 0.05) & (P[:, 0] > kopf.x - 0.35)] = 0.0
    return glaetten(nb, R), np.zeros(len(P))


def grollhetzer(name, obj, arm, P, N, nb):
    """The cloud wool on its body (dark blue-grey) against the pale glowing bones; not the ears, not the feet"""
    farbe = textur_farben(name, obj)
    knochen = (farbe[:, 1] > 0.5) | (farbe.mean(axis=1) > 0.5)
    wolle = (~knochen).astype(float)
    wolle *= 1.0 - np.clip(gewicht(obj, P, ["ohren", "zehe_*", "mittelfuss_*", "mittelhand_*"]), 0.0, 1.0)
    wolle *= stufe(0.25, 0.5, P[:, 2])
    return glaetten(nb, wolle, 3), np.zeros(len(P))


REGELN = {"Donnerbock": donnerbock, "Mnemoth": mnemoth, "Schleiermahr": schleiermahr, "Grollhetzer": grollhetzer}


def zeichen_uv(obj, arm, P, nb):
    """UV map "Zeichen" along the Mnemoth's tusks: each tusk (the points the hauer bones carry alone) gets u along
    it from where it leaves the head, v once round it"""
    me = obj.data
    uvs = me.uv_layers.get("Zeichen") or me.uv_layers.new(name="Zeichen")
    U = np.full(len(P), -1.0)
    V = np.full(len(P), -1.0)
    for seite in ("l", "r"):
        zahn = gewicht(obj, P, ["hauer_" + seite]) > 0.95
        # each tusk on its own: the connected pieces
        rest = set(np.nonzero(zahn)[0].tolist())
        while rest:
            start = rest.pop()
            teil, offen = {start}, [start]
            while offen:
                v = offen.pop()
                for w, _ in nb[v]:
                    if w in rest:
                        rest.discard(w)
                        teil.add(w)
                        offen.append(w)
            if len(teil) < 60:
                continue
            idx = np.array(sorted(teil))
            # the root: where the piece borders points the tusk bone does not carry alone
            wurzel = [i for i in idx if any(not zahn[w] for w, _ in nb[i])]
            if not wurzel:
                wurzel = [idx[np.argmin(np.linalg.norm(P[idx] - np.array(arm.data.bones["hauer_" + seite].head_local), axis=1))]]
            erlaubt = np.zeros(len(P), bool)
            erlaubt[idx] = True
            d = dijkstra(nb, wurzel, erlaubt)[idx]
            # centre line: mean point of each slice along the tusk; v = angle round it against "up"
            schnitte = 24
            stufe_d = np.clip((d / max(d.max(), 1e-6) * schnitte).astype(int), 0, schnitte - 1)
            mitten = np.array([P[idx][stufe_d == s].mean(axis=0) if np.any(stufe_d == s) else np.zeros(3) for s in range(schnitte)])
            for s in range(1, schnitte):
                if not np.any(stufe_d == s):
                    mitten[s] = mitten[s - 1]
            for k, i in enumerate(idx):
                s = stufe_d[k]
                a, b = mitten[max(s - 1, 0)], mitten[min(s + 1, schnitte - 1)]
                tang = b - a
                tang = tang / max(np.linalg.norm(tang), 1e-6)
                hoch = np.array([0.0, 0.0, 1.0]) - tang * tang[2]
                hoch /= max(np.linalg.norm(hoch), 1e-6)
                quer = np.cross(tang, hoch)
                r = P[i] - mitten[s]
                V[i] = (math.atan2(np.dot(r, quer), np.dot(r, hoch)) / (2 * math.pi)) % 1.0
                U[i] = d[k] / ZEICHEN_LAENGE
            gemein.log("Mnemoth", "Stosszahn %s: %d Punkte, %.2f m lang" % (seite, len(idx), d.max()))
    for loop in me.loops:
        i = loop.vertex_index
        uvs.data[loop.index].uv = (U[i], V[i])
    # the material's own UV map stays the first and active one
    me.uv_layers.active_index = 0
    for i, l in enumerate(me.uv_layers):
        l.active_render = (i == 0)


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    name = args[0]
    obj, arm = gemein.oeffnen(name, "03_animationen.blend")
    if arm.animation_data:
        arm.animation_data.action = None
    for pb in arm.pose.bones:
        pb.matrix_basis.identity()
    bpy.context.view_layer.update()
    me = obj.data
    P = np.array([v.co[:] for v in me.vertices])
    N = np.array([v.normal[:] for v in me.vertices])
    nb = nachbarn(me)
    regel = REGELN.get(name)
    teile = regel(name, obj, arm, P, N, nb) if regel else (np.zeros(len(P)), np.zeros(len(P)))
    R, G = teile[0], teile[1]
    B = teile[2] if len(teile) > 2 else np.zeros(len(P))
    attr = me.color_attributes.get("Bewegung") or me.color_attributes.new("Bewegung", "FLOAT_COLOR", "POINT")
    werte = np.zeros((len(P), 4), np.float32)
    werte[:, 0] = R
    werte[:, 1] = G
    werte[:, 2] = B
    werte[:, 3] = 1.0
    # the byte colours are sRGB in Blender; write the linear value so FBX (colors_type LINEAR) carries R, G as set
    attr.data.foreach_set("color", werte.ravel())
    me.color_attributes.active_color = attr
    me.color_attributes.render_color_index = me.color_attributes.find("Bewegung")
    if name == "Mnemoth":
        zeichen_uv(obj, arm, P, nb)
    gemein.log(name, "Bewegung: R (schwappen) auf %d Punkten (Mittel %.2f), G (beben) auf %d, B (naht) auf %d" % (
        int((R > 0.05).sum()), float(R[R > 0.05].mean()) if (R > 0.05).any() else 0.0, int((G > 0.05).sum()),
        int((B > 0.05).sum())))
    gemein.speichern(name, "03_animationen.blend")
    if "bild" in args:
        alt = gemein.szene_einrichten

        def farbig(aufloesung=700):
            s = alt(aufloesung)
            s.display.shading.color_type = "VERTEX"
            return s
        gemein.szene_einrichten = farbig
        lo, hi = gemein.grenzen(obj)
        mitte = ((lo.x + hi.x) / 2, 0.0, hi.z / 2)
        groesse = max(hi.x - lo.x, hi.z) * 1.25
        gemein.ansichten(name, "05_bewegung", mitte, groesse, ("seite", "spiel", "vorne"), 600)


if __name__ == "__main__":
    main()
