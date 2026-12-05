"""Kreaturenspuren im Schnee (Boris 05.12.2026: "ein paar Fußabdrücke ... von Kreaturen"), selbst gerechnet, kein Fab:
ein Streifen 0,5 x 2 m (wie das Megascans-Decal der Menschenspuren) mit dreizehigen Krallenabdrücken eines großen Tiers im
Passgang, kachelt in Laufrichtung (V). Ausgabe: Höhe, Normalen, Deckkraft, AO als PNG nach
Vael_Quellen/Sturmzinnen_Boden/Spuren.

    blender -b --factory-startup -P Tools/Welt/sturmzinnen_spuren.py
"""
import math
import os

import bpy
import numpy as np

OUT = "C:/Projekte/Vael_Quellen/Sturmzinnen_Boden/Spuren"
W, H = 256, 1024                     # 0,5 x 2 m, 2 px/cm
CM = W / 50.0
rng = np.random.default_rng(7)

yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)


def blob(cx, cy, rx, ry, angle, depth):
    """eingedrückte Ellipse mit weichem Rand und leichtem Wall drumherum, kachelt in V"""
    out = np.zeros((H, W), np.float32)
    for dy in (-H, 0, H):
        ca, sa = math.cos(angle), math.sin(angle)
        u = (xx - cx) * ca + (yy - cy - dy) * sa
        v = -(xx - cx) * sa + (yy - cy - dy) * ca
        d = np.sqrt((u / rx) ** 2 + (v / ry) ** 2)
        out += -depth * np.clip(1.0 - d ** 3, 0, 1) + 0.25 * depth * np.exp(-((d - 1.25) ** 2) / 0.08)
    return out


height = np.zeros((H, W), np.float32)
stride = H / 3                       # drei Schritte pro Streifen (67 cm)
for i in range(3):
    for side in (-1, 1):
        cy = i * stride + (stride / 2 if side > 0 else 0) + rng.uniform(-6, 6)
        cx = W / 2 + side * 7 * CM + rng.uniform(-3, 3)
        turn = side * 0.12 + rng.uniform(-0.08, 0.08)
        height += blob(cx, cy, 6 * CM, 8 * CM, turn, 1.0)                       # Ballen
        for t, spread in ((-1, -0.45), (0, 0.0), (1, 0.45)):                   # drei Zehen nach vorn (−V = Laufrichtung)
            a = turn + spread
            tx = cx + math.sin(a) * 12 * CM
            ty = cy - math.cos(a) * 12 * CM
            height += blob(tx, ty, 2.6 * CM, 5.0 * CM, a, 0.9)
            kx = cx + math.sin(a) * 18.5 * CM                                 # Krallenrinne
            ky = cy - math.cos(a) * 18.5 * CM
            height += blob(kx, ky, 1.0 * CM, 3.6 * CM, a, 0.6)
        # Schleifspur im Pulverschnee hinter dem Ballen
        height += blob(cx - side * 1 * CM, cy + 10 * CM, 3 * CM, 7 * CM, turn, 0.25)

# leichtes Körnen, damit es nach Schnee aussieht
noise = rng.normal(0, 1, (H // 8, W // 8)).astype(np.float32)
noise = np.kron(noise, np.ones((8, 8), np.float32))
for _ in range(4):
    noise = (noise + np.roll(noise, 4, 0) + np.roll(noise, -4, 0) + np.roll(noise, 4, 1) + np.roll(noise, -4, 1)) / 5
height += 0.03 * noise
height = np.clip(height, -1.2, 0.4)

gy, gx = np.gradient(height * 6.0)
n = np.stack([-gx, gy, np.ones_like(gx)], -1)
n /= np.linalg.norm(n, axis=-1, keepdims=True)
opacity = np.clip(np.abs(height) * 4.0, 0, 1)
# Deckkraft weich verbreitern: Box-Weichzeichner
for _ in range(3):
    opacity = (opacity + np.roll(opacity, 3, 0) + np.roll(opacity, -3, 0) + np.roll(opacity, 3, 1) + np.roll(opacity, -3, 1)) / 5
opacity = np.clip(opacity * 1.6, 0, 1)
ao = np.clip(1.0 + np.minimum(height, 0) * 0.55, 0, 1)


def save(name, rgb):
    img = bpy.data.images.new(name, W, H, alpha=False)
    px = np.ones((H, W, 4), np.float32)
    px[..., :3] = rgb
    img.pixels.foreach_set(px[::-1].ravel())           # Blender zählt Zeilen von unten
    img.filepath_raw = os.path.join(OUT, name + ".png")
    img.file_format = "PNG"
    img.save()


os.makedirs(OUT, exist_ok=True)
save("Kreatur_Normal", n * 0.5 + 0.5)
save("Kreatur_Opacity", np.repeat(opacity[..., None], 3, -1))
save("Kreatur_AO", np.repeat(ao[..., None], 3, -1))
save("Kreatur_Hoehe", np.repeat((height[..., None] + 1.2) / 1.6, 3, -1))
print("Spuren gespeichert:", OUT)
