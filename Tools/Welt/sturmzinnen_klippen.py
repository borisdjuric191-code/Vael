# Steilwände der Sturmzinnen mit gescanntem Fels verkleiden (Boris 05.12.2026: "Mit Felsen verkleiden").
#
#   py Tools/Welt/sturmzinnen_klippen.py
#
# Die Hornkämme laufen bis 200 m hoch an die Küste und brechen dort senkrecht ab; im 2-m-Raster der Landschaft sind das
# gestreckte Wände, die wie Säulen und Stufen aussehen. Dieses Werkzeug sucht im Höhenraster SZ_Hoehen.r16 jede Wand
# (über 12 m Abbruch auf wenige Meter) und plant dafür Felsplatten: alle ~14 m entlang der Wand eine Spalte, darin von unten
# (Wasserlinie oder Wandfuß) bis zur Kante Platten übereinander, jede an der Stelle, wo die Wand die Höhe der Platte hat,
# mit der Felsfläche nach außen (Normale der Wand, leicht nach oben). Am Fuß über Wasser liegt Geröll.
# Schreibt Scripts/Data/Welt/SZ_Klippen.json; BuildSturmzinnenLandschaft.klippen() setzt die Platten als Scan-Felsen.

import json
import math
import os

import numpy as np

HIER = os.path.dirname(os.path.abspath(__file__))
WELT = os.path.join(HIER, "..", "..", "Scripts", "Data", "Welt")
D = json.load(open(os.path.join(WELT, "SZ_Orte.json"), encoding="utf-8"))
X0, Y0 = D["landschaft"]["ursprung_m"]
NX, NY = D["landschaft"]["punkte"]
S = D["landschaft"]["schritt_m"]
h = ((np.fromfile(os.path.join(WELT, "SZ_Hoehen.r16"), dtype="<u2").astype(np.float32) - 32768.0) / 128.0).reshape(NY, NX).T   # [X][Y]
rng = np.random.default_rng(512)

ABSTAND = 14.0          # m zwischen den Spalten entlang der Wand
MIN_ABBRUCH = 12.0      # m Höhenunterschied im 8-m-Umkreis
PLATTE = 14.0           # m Höhe einer TundraMassiv-Platte (Breite 14 m, hochkant) bei Größe 1


def shift_max(a, r, fn):
    out = a.copy()
    for dx in range(-r, r + 1):
        for dy in range(-r, r + 1):
            if dx * dx + dy * dy > r * r:
                continue
            out = fn(out, np.roll(np.roll(a, dx, 0), dy, 1))
    return out


def ground(x, y):
    fx = min(max((x - X0) / S, 0.0), NX - 1.001)
    fy = min(max((y - Y0) / S, 0.0), NY - 1.001)
    ix, iy = int(fx), int(fy)
    tx, ty = fx - ix, fy - iy
    return float((h[ix, iy] * (1 - tx) + h[ix + 1, iy] * tx) * (1 - ty) + (h[ix, iy + 1] * (1 - tx) + h[ix + 1, iy + 1] * tx) * ty)


def main():
    gx, gy = np.gradient(h, S)
    steil = np.hypot(gx, gy)
    oben = shift_max(h, 4, np.maximum)
    unten = shift_max(h, 4, np.minimum)
    wand = (steil > 1.6) & (oben - unten > MIN_ABBRUCH) & (oben > 6.0)
    wand[:6] = wand[-6:] = False
    wand[:, :6] = wand[:, -6:] = False
    ix, iy = np.nonzero(wand)
    order = rng.permutation(len(ix))
    # Spalten: ausdünnen auf ABSTAND (Raster-Eimer)
    eimer = {}
    spalten = []
    for k in order:
        x, y = X0 + ix[k] * S, Y0 + iy[k] * S
        key = (int(x // ABSTAND), int(y // ABSTAND))
        if any(math.hypot(x - px, y - py) < ABSTAND for dk in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1))
               for px, py in eimer.get((key[0] + dk[0], key[1] + dk[1]), [])):
            continue
        eimer.setdefault(key, []).append((x, y))
        spalten.append((ix[k], iy[k], x, y))

    platten, geroell, kante = [], [], []
    for i, j, x, y in spalten:
        g = math.hypot(float(gx[i, j]), float(gy[i, j]))
        nx, ny = -float(gx[i, j]) / g, -float(gy[i, j]) / g                # bergab = aus der Wand heraus
        top, foot = float(oben[i, j]), float(unten[i, j])
        # die Kante genau finden: bergauf gehen, bis es flach wird
        tx, ty = x, y
        for _ in range(40):
            if ground(tx - nx, ty - ny) - ground(tx, ty) < 0.5:
                break
            tx, ty = tx - nx, ty - ny
        top = ground(tx, ty)
        # der Fuß: bergab gehen, bis es flach wird oder Wasser kommt
        fx, fy = x, y
        for _ in range(80):
            if ground(fx, fy) < -3.0 or ground(fx, fy) - ground(fx + nx, fy + ny) < 0.5:
                break
            fx, fy = fx + nx, fy + ny
        foot = max(ground(fx, fy), -4.0)
        if top - foot < MIN_ABBRUCH:
            continue
        k = float(rng.uniform(1.0, 1.6))
        hoch = PLATTE * k
        z = foot + hoch * 0.35
        while True:
            last = z + hoch * 0.4 >= top
            if last:
                z = top - hoch * 0.55 - 1.0                    # die oberste Platte bleibt unter der Kante (sonst Splitter)
            # wo hat die Wand diese Höhe? von der Kante nach außen gehen
            px, py = tx, ty
            for _ in range(120):
                if ground(px, py) <= z:
                    break
                px, py = px + nx * 0.5, py + ny * 0.5
            tilt = float(rng.uniform(8.0, 22.0))               # Felsfläche leicht nach oben
            platten.append({"x": round(px - nx * 1.2 * k, 2), "y": round(py - ny * 1.2 * k, 2), "z": round(z, 2),
                            "nx": round(nx, 4), "ny": round(ny, 4), "kipp": round(tilt, 1), "dreh": round(float(rng.uniform(-25, 25)), 1),
                            "k": round(k * float(rng.uniform(0.9, 1.1)), 3), "art": "TundraMassiv" if rng.random() < 0.8 else "Tundra"})
            if last:
                break
            z += hoch * float(rng.uniform(0.55, 0.7))
            k = float(rng.uniform(1.0, 1.6))
            hoch = PLATTE * k
        # auf der Kante ein Felsbrocken als Abschluss: verdeckt von oben die Oberkanten der Platten
        ex, ey = tx - nx * 0.6, ty - ny * 0.6
        kante.append({"x": round(ex, 2), "y": round(ey, 2), "z": round(top - 2.3, 2), "art": "FelsHaufen" if rng.random() < 0.7 else "SchneeHaufen",
                      "k": round(float(rng.uniform(1.8, 2.8)), 3), "gier": round(math.degrees(math.atan2(ny, nx)) + 90.0 + float(rng.uniform(-30, 30)), 1)})
        if foot > 0.5 and rng.random() < 0.6:                 # Geröll am Fuß
            for _ in range(int(rng.integers(1, 4))):
                d = float(rng.uniform(2.0, 9.0))
                s = float(rng.uniform(-8.0, 8.0))
                gx_, gy_ = fx + nx * d - ny * s, fy + ny * d + nx * s
                geroell.append({"x": round(gx_, 2), "y": round(gy_, 2), "z": round(ground(gx_, gy_), 2),
                                "art": "FelsHaufen" if rng.random() < 0.6 else "SchneeHaufen", "k": round(float(rng.uniform(0.9, 2.0)), 3),
                                "gier": round(float(rng.uniform(0, 360)), 1)})
    json.dump({"info": "Tools/Welt/sturmzinnen_klippen.py: Felsplatten vor den Steilwänden, Geröll am Fuß", "platten": platten, "kante": kante,
               "geroell": geroell}, open(os.path.join(WELT, "SZ_Klippen.json"), "w", encoding="utf-8"), indent=0)
    print("[klippen] {} Wandzellen, {} Spalten, {} Platten, {} Geröll".format(int(wand.sum()), len(spalten), len(platten), len(geroell)))


main()
