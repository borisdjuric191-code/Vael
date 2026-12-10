"""Kettenkrabbe: legt für jede leuchtende Mulde im Rückenpanzer einen Knochen socket_<L|R><n> an (ohne Gewicht, Kind
von body), dazu eye_hook hinten an der Öse. Das Spiel setzt beim Turm die Kugelfüße der oberen Krabbe genau auf diese
Knochen der unteren. Fehlt einer Seite eine Mulde, kommt die gespiegelte Lage der anderen Seite auf den Panzer.
Läuft nach 'vorbereiten' und vor 'binden' (die Knochen verformen nichts, use_deform aus).

    blender -b -P vael_mulden_knochen.py -- <Kreaturordner>
"""
import json, math, os, sys
import bpy
import numpy as np
from mathutils import Vector

ordner = sys.argv[sys.argv.index("--") + 1]
sb = json.load(open(os.path.join(ordner, "kreatur.json"), encoding="utf-8"))
name = sb["name_datei"]
bpy.ops.wm.open_mainfile(filepath=os.path.join(ordner, "03_blender", f"{name}.blend"))
obj = bpy.data.objects[f"SK_{name}"]
arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")

bild = next(n.image for s in obj.material_slots if s.material and s.material.node_tree
            for n in s.material.node_tree.nodes if n.type == "TEX_IMAGE" and n.image and "basecolor" in n.image.name.lower())
bw, bh = bild.size
px = np.empty(bw * bh * 4, dtype=np.float32); bild.pixels.foreach_get(px); px = px.reshape(bh, bw, 4)
uv = obj.data.uv_layers.active
V = [obj.matrix_world @ v.co for v in obj.data.vertices]
zs = [p.z for p in V]; lo_z, hi_z = min(zs), max(zs)
xs = [p.x for p in V]; hw = (max(xs) - min(xs)) / 2

# Türkis: Grün und Blau deutlich über Rot, hell genug, und oben auf dem Panzer
tuerkis = set()
for l in obj.data.loops:
    u, w = uv.data[l.index].uv
    r, g, b = px[min(max(int(w * bh), 0), bh - 1), min(max(int(u * bw), 0), bw - 1), :3]
    if g > r + .18 and b > r + .15 and g + b > .7:
        tuerkis.add(l.vertex_index)
punkte = [V[i] for i in tuerkis if V[i].z > lo_z + .45 * (hi_z - lo_z)]
print("[Vael] türkise Punkte:", len(punkte))

# Gruppieren (2,5 cm), kleine Gruppen weg
gruppen = []
for p in punkte:
    for g in gruppen:
        if (Vector((p.x, p.y)) - g["m"]).length < .025:
            g["pts"].append(p); g["m"] = sum((Vector((q.x, q.y)) for q in g["pts"]), Vector((0, 0))) / len(g["pts"]); break
    else:
        gruppen.append({"m": Vector((p.x, p.y)), "pts": [p]})
gruppen = [g for g in gruppen if len(g["pts"]) >= 3]
mulden = []
for g in gruppen:
    m = g["m"]; z = sorted(q.z for q in g["pts"])[len(g["pts"]) // 2]
    mulden.append(Vector((m.x, m.y, z)))
print("[Vael] Mulden:", [tuple(round(c, 3) for c in m) for m in mulden])

# Je Seite nach y (vorn = -Y zuerst), höchstens vier; die kürzere Seite füllt gespiegelt auf
links = sorted([m for m in mulden if m.x > 0], key=lambda m: m.y)[:4]
rechts = sorted([m for m in mulden if m.x <= 0], key=lambda m: m.y)[:4]
def auffuellen(kurz, voll):
    if len(kurz) >= len(voll): return kurz
    neu = list(kurz)
    for m in voll:
        sp = Vector((-m.x, m.y, m.z))
        if all(abs(sp.y - k.y) > .018 for k in kurz):
            neu.append(sp); print("[Vael] Mulde gespiegelt ergänzt bei", tuple(round(c, 3) for c in sp))
        if len(neu) >= len(voll): break
    return sorted(neu, key=lambda m: m.y)
links, rechts = auffuellen(links, rechts), auffuellen(rechts, links)

bpy.context.view_layer.objects.active = arm
for o in bpy.context.selected_objects: o.select_set(False)
arm.select_set(True)
bpy.ops.object.mode_set(mode="EDIT")
eb = arm.data.edit_bones
for b in [b for b in eb if b.name.startswith("socket_") or b.name == "eye_hook"]:
    eb.remove(b)
body = eb["body"]
inv = arm.matrix_world.inverted()
for seite, liste in (("L", links), ("R", rechts)):
    for i, m in enumerate(liste):
        k = eb.new(f"socket_{seite}{i + 1}")
        k.head = inv @ m; k.tail = inv @ (m + Vector((0, 0, .03)))
        k.parent = body; k.use_deform = False
# Öse: höchster Punkt ganz hinten in der Mitte
hinten = [p for p in V if abs(p.x) < .25 * hw]
oese = max(hinten, key=lambda p: p.y + .3 * p.z)
k = eb.new("eye_hook"); k.head = inv @ oese; k.tail = inv @ (oese + Vector((0, .03, 0))); k.parent = body; k.use_deform = False
bpy.ops.object.mode_set(mode="OBJECT")
bpy.ops.wm.save_mainfile()
print("[Vael] Mulden-Knochen:", len(links) + len(rechts), "und eye_hook bei", tuple(round(c, 3) for c in oese))

# ---------------------------------------------------------------- Kugeln, Scheren, Augen (Boris 2026-12-10)
# leg_<S><n>_tip: Mitte der Fußkugel (das Spiel setzt beim Andocken diese Mitte auf die Mulde), Kind des Knochens, der die
# Kugel trägt (meist foot, beim angehobenen L2 die tibia). claw_big / claw_small: Greifpunkte der großen (links, +X) und
# der kleinen Schere (Peitsche: groß greift klein). eye_L / eye_R: verformende Knochen in den Augenstielen, die das Spiel
# zum Einziehen staucht.
obj = bpy.data.objects[f"SK_{name}"]
gruppen_namen = {g.index: g.name for g in obj.vertex_groups}
P = np.array([tuple(obj.matrix_world @ v.co) for v in obj.data.vertices])
GEW = {}
for v in obj.data.vertices:
    for g in v.groups:
        GEW.setdefault(gruppen_namen[g.group], {})[v.index] = g.weight

def kugel_suchen(ende):
    """Mitte einer Kugel von 1,6 cm Halbmesser nah am Fußende: Gitter, Punkte in der Schale zählen, innen leer, rund."""
    Q = P[np.linalg.norm(P - np.array(tuple(ende)), axis=1) < .045]
    best = (0, None)
    if len(Q) < 30: return best
    for x in np.arange(ende.x - .03, ende.x + .03, .003):
        for y in np.arange(ende.y - .03, ende.y + .03, .003):
            for z in np.arange(.008, ende.z + .045, .003):
                d = np.linalg.norm(Q - (x, y, z), axis=1)
                if np.sum(d < .011) > 2: continue
                n = np.sum((d > .013) & (d < .019))
                if n >= 45 and n / max(np.sum(d < .025), 1) > .8 and n > best[0]: best = (n, Vector((x, y, z)))
    return best

kugeln = {}
for b in arm.data.bones:
    if not (b.name.startswith("leg_") and b.name.endswith("_foot")): continue
    stamm = b.name[:-5]
    ende = arm.matrix_world @ b.tail_local
    n, mitte = kugel_suchen(ende)
    if mitte is None:
        mitte = ende + Vector((0, 0, .017))
        print("[Vael] keine Kugel an", stamm, "- Spitze am Fußende")
    kugeln[stamm] = (mitte, stamm + "_foot")
    print("[Vael] Kugel", stamm, tuple(round(c, 3) for c in mitte), "Schale", n)

# Scheren: vorderste Punkte je Seite unter halber Höhe
vorne = P[(P[:, 1] < -.12) & (P[:, 2] < .16)]
def spitze(s):
    q = vorne[vorne[:, 0] * s > .03]
    f = q[q[:, 1] < np.percentile(q[:, 1], 10)]
    return Vector(f.mean(0))
scheren = {"claw_big": spitze(1), "claw_small": spitze(-1)}
print("[Vael] Scheren", {k: tuple(round(c, 3) for c in v) for k, v in scheren.items()})

# Augenstiele: die orangen Augen oben vorn, Stiel = Punkte nah an der senkrechten Achse darunter
augen = {}
for s, seite in ((1, "L"), (-1, "R")):
    q = P[(P[:, 2] > .23) & (np.abs(P[:, 0] - s * .042) < .02) & (P[:, 1] < -.1) & (P[:, 1] > -.15)]
    top = q[q[:, 2] > np.percentile(q[:, 2], 60)]
    achse = Vector((top[:, 0].mean(), top[:, 1].mean(), 0))
    augen[seite] = (achse, float(top[:, 2].max()))
    print("[Vael] Auge", seite, tuple(round(c, 3) for c in achse), "oben", round(augen[seite][1], 3))

bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode="EDIT")
eb = arm.data.edit_bones
for b in [b for b in eb if b.name.endswith("_tip") or b.name.startswith("claw_") or b.name in ("eye_L", "eye_R")]:
    eb.remove(b)
for stamm, (mitte, traeger) in kugeln.items():
    k = eb.new(stamm + "_tip"); k.head = inv @ mitte; k.tail = inv @ (mitte + Vector((0, 0, .02)))
    k.parent = eb[traeger]; k.use_deform = False
for nm, p in scheren.items():
    k = eb.new(nm); k.head = inv @ p; k.tail = inv @ (p + Vector((0, -.02, 0))); k.parent = eb["head"]; k.use_deform = False
FUSS = .195
for seite, (achse, oben) in augen.items():
    k = eb.new("eye_" + seite)
    k.head = inv @ Vector((achse.x, achse.y, FUSS)); k.tail = inv @ Vector((achse.x, achse.y, oben))
    k.parent = eb["body"]; k.use_deform = True
bpy.ops.object.mode_set(mode="OBJECT")

# Gewichte der Stiele: nach oben ganz zum Augenknochen, die anderen Gruppen geben ab
for seite, (achse, oben) in augen.items():
    gruppe = obj.vertex_groups.get("eye_" + seite) or obj.vertex_groups.new(name="eye_" + seite)
    n = 0
    for v in obj.data.vertices:
        p = obj.matrix_world @ v.co
        if math.hypot(p.x - achse.x, p.y - achse.y) < .018 and p.z > FUSS:
            w = min(max((p.z - FUSS) / .02, 0.0), 1.0)
            if w <= 0: continue
            for g in v.groups:
                if gruppen_namen.get(g.group, "").startswith("eye_"): continue
                g.weight *= (1 - w)
            gruppe.add([v.index], w, "REPLACE"); n += 1
    print("[Vael] Augenstiel", seite, n, "Punkte")
bpy.ops.wm.save_mainfile()
print("[Vael] Kugel-, Scheren- und Augenknochen fertig")
