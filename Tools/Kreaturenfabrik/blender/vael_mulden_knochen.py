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
