"""Tierspuren im Schnee (Boris 05.12.2026: "Abdrücke von Hasen oder anderen Kreaturen"), selbst gerechnet, kein Fab:
Kreatur (dreizehig, Krallen), Schneehase (Sprunggruppen) und Fuchs (Schnürgang).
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


def kreatur():
    """großes dreizehiges Tier im Passgang, Krallen vorn"""
    height = np.zeros((H, W), np.float32)
    stride = H / 3                       # drei Schritte pro Streifen (67 cm)
    for i in range(3):
        for side in (-1, 1):
            cy = i * stride + (stride / 2 if side > 0 else 0) + rng.uniform(-6, 6)
            cx = W / 2 + side * 7 * CM + rng.uniform(-3, 3)
            turn = side * 0.12 + rng.uniform(-0.08, 0.08)
            height += blob(cx, cy, 6 * CM, 8 * CM, turn, 1.0)                       # Ballen
            for spread in (-0.45, 0.0, 0.45):                                      # drei Zehen nach vorn (−V = Laufrichtung)
                a = turn + spread
                height += blob(cx + math.sin(a) * 12 * CM, cy - math.cos(a) * 12 * CM, 2.6 * CM, 5.0 * CM, a, 0.9)
                height += blob(cx + math.sin(a) * 18.5 * CM, cy - math.cos(a) * 18.5 * CM, 1.0 * CM, 3.6 * CM, a, 0.6)   # Kralle
            height += blob(cx - side * 1 * CM, cy + 10 * CM, 3 * CM, 7 * CM, turn, 0.25)   # Schleifspur
    return height


def hase():
    """Schneehase im Sprung: vorn die zwei langen Hinterläufe nebeneinander, dahinter die zwei kleinen Vorderpfoten
    hintereinander (das typische Y), eine Gruppe pro Meter"""
    height = np.zeros((H, W), np.float32)
    for i in range(2):
        cy = i * H / 2 + H / 4 + rng.uniform(-10, 10)
        cx = W / 2 + rng.uniform(-4, 4) * CM
        for side in (-1, 1):                                                       # Hinterläufe
            height += blob(cx + side * 4.5 * CM, cy, 2.4 * CM, 6.5 * CM, side * 0.08 + rng.uniform(-0.05, 0.05), 0.9)
        for k, d in enumerate((14.0, 25.0)):                                       # Vorderpfoten hintereinander
            height += blob(cx + rng.uniform(-1.5, 1.5) * CM + (k - 0.5) * 1.5 * CM, cy + d * CM, 2.0 * CM, 2.6 * CM,
                           rng.uniform(-0.2, 0.2), 0.75)
        height += blob(cx, cy + 4 * CM, 7 * CM, 9 * CM, 0.0, 0.08)                 # aufgewirbelter Schnee um die Landung
    return height


def fuchs():
    """Fuchs im Schnürgang: fast in einer Linie, ein Abdruck alle 33 cm, Ballen und vier Zehen"""
    height = np.zeros((H, W), np.float32)
    n = 6
    for i in range(n):
        cy = i * H / n + rng.uniform(-3, 3)
        cx = W / 2 + (1.6 if i % 2 else -1.6) * CM + rng.uniform(-0.8, 0.8) * CM
        a = rng.uniform(-0.08, 0.08)
        height += blob(cx, cy, 2.3 * CM, 2.0 * CM, a, 0.85)                        # Ballen
        for tx, ty in ((-1.0, -4.6), (1.0, -4.6), (-2.5, -3.0), (2.5, -3.0)):    # Zehen
            height += blob(cx + tx * CM, cy + ty * CM, 1.0 * CM, 1.3 * CM, a, 0.75)
        height += blob(cx, cy - 2.0 * CM, 3.6 * CM, 4.8 * CM, a, 0.06)            # flache Mulde um den Abdruck
    return height


def save(name, rgb):
    img = bpy.data.images.new(name, W, H, alpha=False)
    px = np.ones((H, W, 4), np.float32)
    px[..., :3] = rgb
    img.pixels.foreach_set(px[::-1].ravel())           # Blender zählt Zeilen von unten
    img.filepath_raw = os.path.join(OUT, name + ".png")
    img.file_format = "PNG"
    img.save()


def karten(name, height, schaerfe=6.0):
    # leichtes Körnen, damit es nach Schnee aussieht
    noise = rng.normal(0, 1, (H // 8, W // 8)).astype(np.float32)
    noise = np.kron(noise, np.ones((8, 8), np.float32))
    for _ in range(4):
        noise = (noise + np.roll(noise, 4, 0) + np.roll(noise, -4, 0) + np.roll(noise, 4, 1) + np.roll(noise, -4, 1)) / 5
    height = np.clip(height + 0.03 * noise, -1.2, 0.4)
    gy, gx = np.gradient(height * schaerfe)
    nrm = np.stack([-gx, gy, np.ones_like(gx)], -1)
    nrm /= np.linalg.norm(nrm, axis=-1, keepdims=True)
    opacity = np.clip(np.abs(height) * 4.0, 0, 1)
    for _ in range(3):                                  # Deckkraft weich verbreitern
        opacity = (opacity + np.roll(opacity, 3, 0) + np.roll(opacity, -3, 0) + np.roll(opacity, 3, 1) + np.roll(opacity, -3, 1)) / 5
    opacity = np.clip(opacity * 1.6, 0, 1)
    ao = np.clip(1.0 + np.minimum(height, 0) * 0.55, 0, 1)
    save(name + "_Normal", nrm * 0.5 + 0.5)
    save(name + "_Opacity", np.repeat(opacity[..., None], 3, -1))
    save(name + "_AO", np.repeat(ao[..., None], 3, -1))


os.makedirs(OUT, exist_ok=True)
karten("Kreatur", kreatur())
karten("Hase", hase(), 9.0)
karten("Fuchs", fuchs(), 9.0)
print("Spuren gespeichert:", OUT)
