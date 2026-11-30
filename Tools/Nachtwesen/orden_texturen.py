"""Texture fixes of the Orden figures (Boris 2026-11-29), painted into export/T_O_<Name>_basecolor.png:
  - every bright lilac/violet of the cloth darkened into a deep, matte aubergine (violet must never look cheap)
  - Pilger: a dirty linen blindfold across the eyes (pilgrims still have eyes, under a band)
  - Prediger: Nid grime on the fingertips and nails, the mouth seam darker

Uses the prepared mesh (arbeit/01_vorbereitet.blend: same UVs as the rig) to find the places in the texture.
    blender -b --factory-startup -P Tools/Nachtwesen/orden_texturen.py -- O_Pilger O_Prediger ...
"""
import os
import sys

import bpy
import numpy as np

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import gemein  # noqa: E402
import kobold_skelett  # noqa: E402

LEINEN = np.array((0.42, 0.38, 0.31))
NIDSCHMUTZ = np.array((0.09, 0.02, 0.07))


def bild_laden(pfad):
    img = bpy.data.images.load(pfad)
    w, h = img.size
    px = np.array(img.pixels[:], dtype=np.float32).reshape(h, w, img.channels)
    return img, px


def bild_speichern(img, px):
    img.pixels = px.ravel()
    img.filepath_raw = img.filepath
    img.save()


def violett_abdunkeln(px):
    """Lilac and violet cloth: blue clearly above green and close to red. Darker and a little less saturated"""
    r, g, b = px[:, :, 0], px[:, :, 1], px[:, :, 2]
    hell = np.maximum(np.maximum(r, g), b)
    m = (b > g * 1.25) & (b > r * 0.7) & (r > g * 1.05) & (hell > 0.18)
    grau = (r + g + b) / 3.0
    for c in range(3):
        kanal = px[:, :, c]
        kanal[m] = (0.8 * kanal[m] + 0.2 * grau[m]) * 0.5
    return int(m.sum())


def flaechen_malen(obj, px, auswahl, farbe, deckung):
    """Paints the UV triangles of the faces whose points are all selected"""
    h, w = px.shape[:2]
    uv = obj.data.uv_layers.active.data
    n = 0
    for poly in obj.data.polygons:
        if not all(auswahl[v] for v in poly.vertices):
            continue
        punkte = np.array([uv[i].uv[:] for i in poly.loop_indices]) * (w, h)
        for k in range(1, len(punkte) - 1):
            a, b, c = punkte[0], punkte[k], punkte[k + 1]
            x0, x1 = int(max(0, np.floor(min(a[0], b[0], c[0])))), int(min(w - 1, np.ceil(max(a[0], b[0], c[0]))))
            y0, y1 = int(max(0, np.floor(min(a[1], b[1], c[1])))), int(min(h - 1, np.ceil(max(a[1], b[1], c[1]))))
            if x1 < x0 or y1 < y0:
                continue
            xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
            if abs(d) < 1e-9:
                continue
            l1 = ((b[1] - c[1]) * (xs - c[0]) + (c[0] - b[0]) * (ys - c[1])) / d
            l2 = ((c[1] - a[1]) * (xs - c[0]) + (a[0] - c[0]) * (ys - c[1])) / d
            innen = (l1 >= -0.02) & (l2 >= -0.02) & (1 - l1 - l2 >= -0.02)
            feld = px[y0:y1 + 1, x0:x1 + 1, :3]
            feld[innen] = feld[innen] * (1 - deckung) + farbe * deckung
            px[y0:y1 + 1, x0:x1 + 1, :3] = feld
        n += 1
    return n


def main():
    for name in sys.argv[sys.argv.index("--") + 1:]:
        obj, _ = gemein.oeffnen(name, "01_vorbereitet.blend")
        pfad = gemein.ordner(name, "export", "T_%s_basecolor.png" % name)
        img, px = bild_laden(pfad)
        P = gemein.punkte(obj)
        g = kobold_skelett.GELENKE[name]
        gemein.log(name, "Violett abgedunkelt: %d Pixel" % violett_abdunkeln(px))
        if name == "O_Pilger":
            # The band: a strip of the face at eye height, front half of the head, wrapping round to the ears
            kopf, scheitel = g["kopf"], g["scheitel"]
            auge = kopf[2] + 0.5 * (scheitel[2] - kopf[2])
            sel = (np.abs(P[:, 2] - auge) < 0.024) & (np.abs(P[:, 1]) < 0.1) & (P[:, 0] > kopf[0] - 0.06)
            gemein.log(name, "Augenbinde: %d Flaechen" % flaechen_malen(obj, px, sel, LEINEN, 0.95))
        if name == "O_Prediger":
            for s in (1.0, -1.0):
                f = np.array(g["finger"]) * (1, s, 1)
                sel = np.linalg.norm(P - f, axis=1) < 0.045
                gemein.log(name, "Fingerspitzen %+d: %d Flaechen" % (s, flaechen_malen(obj, px, sel, NIDSCHMUTZ, 0.7)))
        bild_speichern(img, px)


main()
