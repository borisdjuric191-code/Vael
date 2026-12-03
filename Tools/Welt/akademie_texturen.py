"""
Kachelbare Texturen der alten Akademie, selbst erzeugt (keine Fab-Pakete, Nachtziel 04.12.2026). Eine Kachel = 2 x 2 m
(die Teile des Gotik-Baukastens haben Box-UVs in Metern / 2).

  T_GA_Quader_D / _N   Quadermauerwerk: Reihen von 0,5 m, Steine 0,6-1,4 m, schmale Fugen, je Stein eigener Ton
  T_GA_Schiefer_D / _N Schieferdeckung in versetzten Reihen mit abgerundeten Unterkanten (Fischschuppen-Anklang)
  T_GA_Holz_D / _N     Bretter mit Maserung
  T_GA_Platten_D / _N  Bodenplatten 1 x 1 m, ausgetreten
Die Farbe ist hell und neutral (der Ton kommt im Material dazu), _D in sRGB, _N als Normalmap (OpenGL nach DirectX: G gedreht).

  py Tools/Welt/akademie_texturen.py C:/Projekte/Vael_Quellen/Akademie/texturen
"""
import os
import sys

import numpy as np
from PIL import Image

N = 1024
OUT = sys.argv[1] if len(sys.argv) > 1 else "C:/Projekte/Vael_Quellen/Akademie/texturen"
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(404)


def tile_noise(scale, octaves=4, seed=0):
    """Kachelbares Rauschen: Summe von Sinuswellen mit ganzzahligen Frequenzen"""
    r = np.random.default_rng(seed)
    y, x = np.mgrid[0:N, 0:N] / N * 2 * np.pi
    out = np.zeros((N, N))
    amp = 1.0
    for o in range(octaves):
        f = scale * (2 ** o)
        for _ in range(6):
            fx, fy = r.integers(-f, f + 1), r.integers(-f, f + 1)
            out += amp * np.sin(fx * x + fy * y + r.uniform(0, 6.28))
        amp *= 0.5
    out -= out.min()
    return out / max(out.max(), 1e-6)


def normal_from(height, strength):
    gx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * strength
    gy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * strength
    n = np.dstack([-gx, gy, np.ones_like(height)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return Image.fromarray(((n * 0.5 + 0.5) * 255).astype(np.uint8))


def save(name, albedo, height, strength):
    Image.fromarray((np.clip(albedo, 0, 1) * 255).astype(np.uint8)).save(os.path.join(OUT, name + "_D.png"))
    normal_from(height, strength).save(os.path.join(OUT, name + "_N.png"))
    print("AKADEMIE Textur", name)


def blocks(row_h, min_w, max_w, mortar, bevel, seed):
    """Steinmuster: id je Stein, Abstand zur Fuge (0..1) je Pixel"""
    r = np.random.default_rng(seed)
    ids = np.zeros((N, N), np.int32)
    edge = np.zeros((N, N))
    rows = int(round(N / row_h))
    rh = N / rows
    sid = 1
    yy = np.arange(N)
    for row in range(rows):
        y0, y1 = int(row * rh), int((row + 1) * rh)
        x = r.uniform(0, max_w)
        xs = [0]
        pos = x
        while pos < N:
            xs.append(int(pos))
            pos += r.uniform(min_w, max_w)
        xs.append(N)
        offset = int(r.uniform(0, N))
        for a, b in zip(xs, xs[1:]):
            if b <= a:
                continue
            cols = (np.arange(a, b) + offset) % N
            ids[y0:y1, cols] = sid
            # Abstand zur Kante im Stein
            ly = np.minimum(yy[y0:y1] - y0, y1 - 1 - yy[y0:y1])[:, None]
            lx = np.minimum(np.arange(a, b) - a, b - 1 - np.arange(a, b))[None, :]
            d = np.minimum(ly, lx).astype(float)
            edge[y0:y1, cols] = np.clip((d - mortar) / bevel, -1, 1)
            sid += 1
    return ids, edge


def quader():
    px = N / 2.0                                  # Pixel je Meter
    ids, edge = blocks(0.5 * px, 0.6 * px, 1.4 * px, 3, 10, 1)
    r = np.random.default_rng(2)
    tone = r.uniform(0.82, 1.0, ids.max() + 1)[ids]
    warm = r.uniform(-0.04, 0.04, ids.max() + 1)[ids]
    fine = tile_noise(24, 4, 3)
    coarse = tile_noise(3, 3, 4)
    h = np.where(edge > 0, 0.6 + 0.4 * np.sqrt(np.clip(edge, 0, 1)), 0.0) + 0.12 * fine * (edge > 0)
    base = (0.80 * tone * (0.9 + 0.1 * fine) * (0.92 + 0.08 * coarse))
    mortar = edge <= 0
    base = np.where(mortar, 0.55, base)
    alb = np.dstack([base * (1 + warm), base, base * (1 - warm * 0.6)])
    save("T_GA_Quader", alb, h, 6.0)


def schiefer():
    px = N / 2.0
    rows = 8
    rh = N / rows
    h = np.zeros((N, N))
    alb = np.zeros((N, N))
    r = np.random.default_rng(5)
    y, x = np.mgrid[0:N, 0:N]
    w = 0.25 * px
    for row in range(rows):
        off = (w / 2) * (row % 2)
        local_y = (y - row * rh) / rh
        in_row = (local_y >= 0) & (local_y < 1.0)
        cx = ((x + off) % w) / w
        idx = ((x + off) // w).astype(int) + row * 100
        tone = r.uniform(0.75, 1.0, 10000)[idx % 10000]
        # Unterkante gerundet: Schuppe
        bottom = 1.0 - 0.18 * (1 - (2 * cx - 1) ** 2)
        inside = in_row & (local_y < bottom)
        hh = np.where(inside, 0.4 + 0.6 * local_y, 0)
        h = np.where(inside, hh, h)
        alb = np.where(inside, 0.62 * tone, alb)
    gaps = alb == 0
    alb = np.where(gaps, 0.3, alb) * (0.9 + 0.1 * tile_noise(30, 3, 6))
    save("T_GA_Schiefer", np.dstack([alb, alb, alb]), h, 5.0)


def holz():
    px = N / 2.0
    y, x = np.mgrid[0:N, 0:N]
    pw = 0.2 * px
    plank = (x // pw).astype(int)
    r = np.random.default_rng(7)
    tone = r.uniform(0.75, 1.0, 64)[plank % 64]
    grain = np.sin((x % pw) / pw * 18 + tile_noise(4, 3, 8) * 9 + plank) * 0.5 + 0.5
    edge = np.minimum(x % pw, pw - 1 - x % pw)
    h = np.clip(edge / 6.0, 0, 1) * (0.8 + 0.2 * grain)
    base = 0.7 * tone * (0.8 + 0.2 * grain)
    alb = np.dstack([base * 1.0, base * 0.72, base * 0.5])
    save("T_GA_Holz", alb, h, 4.0)


def platten():
    px = N / 2.0
    y, x = np.mgrid[0:N, 0:N]
    cell = int(px)
    ids = (y // cell) * 4 + (x // cell) + 1
    d = np.minimum(np.minimum(x % cell, cell - 1 - x % cell), np.minimum(y % cell, cell - 1 - y % cell)).astype(float)
    edge = np.clip((d - 3) / 18.0, -1, 1)
    r = np.random.default_rng(12)
    tone = r.uniform(0.8, 1.0, ids.max() + 1)[ids]
    worn = tile_noise(5, 3, 13)
    h = np.where(edge > 0, 0.7 + 0.3 * np.sqrt(np.clip(edge, 0, 1)) - 0.25 * worn, 0)
    base = np.where(edge > 0, 0.78 * tone * (0.85 + 0.15 * tile_noise(20, 3, 14)), 0.45)
    save("T_GA_Platten", np.dstack([base, base, base * 0.97]), h, 5.0)


if __name__ == "__main__":
    quader()
    schiefer()
    holz()
    platten()
