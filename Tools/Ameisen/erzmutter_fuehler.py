"""
Fühler für die Erzmutter (Boris 28.11.: "Fühler ergänzen", das Tripo-Modell hat keine).

Zwei geknickte Ameisenfühler (Schaft nach vorn oben außen, Geißel nach vorn unten, Keule am Ende) als Röhren aus
Ringen, in das SK_-Netz des vorbereiteten Fabrik-Modells eingefügt. Die UVs zeigen auf eine Elfenbein-Stelle der
Grundfarbe (helle, wenig gesättigte Ecke des Kopfes), damit die Fühler zum Panzer passen. Danach ameise_rig.py mit
denselben Punkten in rig.json (Knochen antenna_L1/L2, antenna_R1/R2).

  blender -b <Erzmutter.blend> -P Tools/Ameisen/erzmutter_fuehler.py -- <rig.json>
"""
import json
import math
import sys

import bmesh
import bpy
from mathutils import Vector

CFG = json.load(open(sys.argv[sys.argv.index("--") + 1], encoding="utf-8"))
obj = next(o for o in bpy.data.objects if o.type == "MESH" and o.name.startswith("SK_"))
me = obj.data
if "fuehler_gebaut" in obj:
    print("FUEHLER schon da")
    raise SystemExit
inv = obj.matrix_world.inverted()

# Elfenbein-UV: Kopfecke mit hellem, warmem Grau
img = next(i for i in bpy.data.images if "basecolor" in i.name.lower())
w, h = img.size
px = img.pixels[:]
uv = me.uv_layers.active.data
beste, best_uv = -1.0, (0.5, 0.5)
for li in range(0, len(me.loops), 7):
    loop = me.loops[li]
    u, v = uv[loop.index].uv
    i = (min(h - 1, int((v % 1) * h)) * w + min(w - 1, int((u % 1) * w))) * 4
    r, g, b = px[i], px[i + 1], px[i + 2]
    lum = 0.3 * r + 0.59 * g + 0.11 * b
    wert = lum - 2.0 * abs(lum - 0.62) - 3.0 * max(0.0, b - r)
    if wert > beste:
        beste, best_uv = wert, (u, v)
print("ELFENBEIN UV", best_uv, beste)


def kurve(pts, n):
    """Catmull-Rom durch die Punkte, n Stücke je Abschnitt"""
    out = []
    p = [pts[0] * 2 - pts[1]] + pts + [pts[-1] * 2 - pts[-2]]
    for k in range(1, len(p) - 2):
        for s in range(n):
            t = s / n
            a, b, c, d = p[k - 1], p[k], p[k + 1], p[k + 2]
            out.append(0.5 * ((2 * b) + (-a + c) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (-a + 3 * b - 3 * c + d) * t ** 3))
    out.append(pts[-1])
    return out


bm = bmesh.new()
bm.from_mesh(me)
uv_layer = bm.loops.layers.uv.active
for seite, (a, m, z) in CFG["fuehler"].items():
    a, m, z = Vector(a), Vector(m), Vector(z)
    # leicht gebogen: Zwischenpunkte etwas nach oben
    mitte1 = (a + m) / 2 + Vector((0, 0, 0.08))
    mitte2 = (m + z) / 2 + Vector((0, 0, 0.12))
    bahn = kurve([a, mitte1, m, mitte2, z], 6)
    n = len(bahn)
    ringe = []
    for i, c in enumerate(bahn):
        t = i / (n - 1)
        r = 0.075 * (1 - t) + 0.03 * t
        r += 0.03 * math.exp(-((t - 0.97) / 0.05) ** 2)     # Keule am Ende
        r += 0.012 * abs(math.sin(t * 40))                   # Glieder
        vor = (bahn[min(n - 1, i + 1)] - bahn[max(0, i - 1)]).normalized()
        x = vor.orthogonal().normalized()
        y = vor.cross(x)
        ringe.append([bm.verts.new(inv @ (c + (x * math.cos(k * math.pi / 5) + y * math.sin(k * math.pi / 5)) * r)) for k in range(10)])
    for r0, r1 in zip(ringe, ringe[1:]):
        for k in range(10):
            f = bm.faces.new((r0[k], r0[(k + 1) % 10], r1[(k + 1) % 10], r1[k]))
            for l in f.loops:
                l[uv_layer].uv = best_uv
    f = bm.faces.new(list(reversed(ringe[-1])))
    for l in f.loops:
        l[uv_layer].uv = best_uv
bm.to_mesh(me)
bm.free()
for p in me.polygons[-20 * 30:]:
    p.use_smooth = True
me.update()
obj["fuehler_gebaut"] = True
bpy.ops.wm.save_mainfile()
print("FUEHLER gebaut")
