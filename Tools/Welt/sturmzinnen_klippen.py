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
import struct
import zlib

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

    platten, geroell, dach, kanten = [], [], [], []
    rr = np.random.default_rng(1205)                           # eigener Zufall für das Dach: die Wandplatten bleiben, wie sie waren

    def stein(art, x, y, z, k, up, gier):
        return {"x": round(x, 2), "y": round(y, 2), "z": round(z, 2), "art": art, "k": round(k, 3),
                "up": [round(float(v), 4) for v in up], "gier": round(gier % 360.0, 1)}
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
                z = top - hoch * 0.55 - 1.0                    # die oberste Platte bleibt unter der Kante (sonst Splitter), die Rundung decken liegende Platten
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
        kanten.append((tx, ty, nx, ny, top, float(rr.uniform(26.0, 42.0))))
        if foot > 0.5 and rng.random() < 0.6:                 # Geröll am Fuß
            for _ in range(int(rng.integers(1, 4))):
                d = float(rng.uniform(2.0, 9.0))
                s = float(rng.uniform(-8.0, 8.0))
                gx_, gy_ = fx + nx * d - ny * s, fy + ny * d + nx * s
                geroell.append({"x": round(gx_, 2), "y": round(gy_, 2), "z": round(ground(gx_, gy_), 2),
                                "art": "FelsHaufen" if rng.random() < 0.6 else "SchneeHaufen", "k": round(float(rng.uniform(0.9, 2.0)), 3),
                                "gier": round(float(rng.uniform(0, 360)), 1)})
    zone = dachflaechen(kanten, dach, rr)
    kantenfels(kanten, zone)
    json.dump({"info": "Tools/Welt/sturmzinnen_klippen.py: Felsplatten vor den Steilwänden, liegende Platten oben, Geröll am Fuß",
               "platten": platten, "dach": dach, "geroell": geroell}, open(os.path.join(WELT, "SZ_Klippen.json"), "w", encoding="utf-8"), indent=0)
    print("[klippen] {} Wandzellen, {} Spalten, {} Platten, {} Dachplatten, {} Geröll".format(int(wand.sum()), len(spalten), len(platten),
          len(dach), len(geroell)))


FLAECHE_RASTER = 7.5    # m zwischen den liegenden Platten
HORN_HOEHE = 60.0       # darüber ist die ganze Kuppe Fels, nicht nur ein Streifen an der Kante


def dachflaechen(kanten, dach, rr):
    """Fels auch auf der Oberfläche (Boris 05.12.2026 spät: "die Felswand komplett über die Oberfläche ziehen und mit viel
    Schnee bedecken"): hinter jeder Kante ein Streifen von ~35 m, auf den Hörnern (über HORN_HOEHE) bis 75 m, also die ganzen
    Kuppen und Grate. Dort liegen auf einem Raster von FLAECHE_RASTER Platten, die Fläche dem Gelände nach; auch über die
    Rundung an der Kante hinweg, dort stufig gekippt wie Schichtfels. Jede Platte sinkt so tief, dass ihre Unterseite an
    keinem von neun Messpunkten über dem Boden liegt (nichts schwebt); wo sie dafür fast ganz versinken müsste, wird sie
    kleiner oder entfällt."""
    dist = np.full((NX, NY), 1e9, np.float32)
    ref = np.zeros((NX, NY), np.float32)
    xs = X0 + np.arange(NX) * S
    ys = Y0 + np.arange(NY) * S
    for tx, ty, nx, ny, top, _ in kanten:
        r = 80.0
        i0, i1 = max(0, int((tx - r - X0) / S)), min(NX, int((tx + r - X0) / S) + 2)
        j0, j1 = max(0, int((ty - r - Y0) / S)), min(NY, int((ty + r - Y0) / S) + 2)
        d = np.hypot(xs[i0:i1, None] - tx, ys[None, j0:j1] - ty).astype(np.float32)
        better = d < dist[i0:i1, j0:j1]
        dist[i0:i1, j0:j1] = np.where(better, d, dist[i0:i1, j0:j1])
        ref[i0:i1, j0:j1] = np.where(better, top, ref[i0:i1, j0:j1])
    gx, gy = np.gradient(h, S)
    steil = np.hypot(gx, gy)
    weite = np.where(h > HORN_HOEHE, 75.0, 35.0)
    zone = (dist < weite) & (h > 6.0) & (h > ref - 15.0) & (steil < 1.4)
    n = 0
    x = X0 + 10.0
    while x < X0 + (NX - 6) * S:
        y = Y0 + 10.0
        while y < Y0 + (NY - 6) * S:
            px = x + float(rr.uniform(-0.4, 0.4)) * FLAECHE_RASTER
            py = y + float(rr.uniform(-0.4, 0.4)) * FLAECHE_RASTER
            i, j = int(round((px - X0) / S)), int(round((py - Y0) / S))
            y += FLAECHE_RASTER
            if not zone[i, j]:
                continue
            # dicke Brocken statt dünner Scheiben (dünne, große Platten wirkten auf den Kuppen wie Karten); auf steilem Grund nur Tundra
            if rr.random() < 0.4 and steil[i, j] < 0.6:
                art, k, dick, halb = "TundraMassiv", float(rr.uniform(0.5, 0.75)), 4.32, 9.0
            else:
                art, k, dick, halb = "Tundra", float(rr.uniform(0.9, 1.6)), 2.98, 3.8
            gier = float(rr.uniform(0, 360))
            for _ in range(3):
                r_ = halb * k
                g0 = ground(px, py)
                sx_ = (ground(px + r_ * 0.6, py) - ground(px - r_ * 0.6, py)) / (1.2 * r_)
                sy_ = (ground(px, py + r_ * 0.6) - ground(px, py - r_ * 0.6)) / (1.2 * r_)
                dev = [ground(px + ox * r_, py + oy * r_) - (g0 + (sx_ * ox + sy_ * oy) * r_)
                       for ox, oy in ((1, 0), (-1, 0), (0, 1), (0, -1), (0.7, 0.7), (-0.7, -0.7), (0.7, -0.7), (-0.7, 0.7))]
                unten = min(min(dev), 0.0) - 0.3                         # Unterseite überall im Boden
                if unten > -0.6 * dick * k:
                    break
                k *= 0.7
            else:
                continue
            l_ = math.sqrt(sx_ * sx_ + sy_ * sy_ + 1.0)
            up = (-sx_ / l_, -sy_ / l_, 1.0 / l_)
            # leicht verkippt, damit die Platten nicht wie Fliesen wirken; auf Hängen stufig (Kante bergab hebt sich)
            a = math.radians(float(rr.uniform(0.0, 4.0)))
            b_ = float(rr.uniform(0, 6.283))
            up = (up[0] + math.sin(a) * math.cos(b_), up[1] + math.sin(a) * math.sin(b_), up[2])
            l2 = math.sqrt(sum(c * c for c in up))
            up = tuple(c / l2 for c in up)
            z = g0 + unten / l_ - float(rr.uniform(0.0, 0.4))           # Pivot = Unterseite der Scan-Felsen
            dach.append({"x": round(px, 2), "y": round(py, 2), "z": round(z, 2), "art": art, "k": round(k, 3),
                         "up": [round(c, 4) for c in up], "gier": round(gier, 1), "r": round(halb * k, 2)})
            n += 1
        x += FLAECHE_RASTER
    print("[klippen] Felsflächen: {:.2f} km², {} Platten".format(float(zone.sum()) * S * S / 1e6, n))
    return zone


def kantenfels(kanten, zone):
    """T_SZ_Kantenfels.png: hinter jeder Abbruchkante zeigt der Boden Fels statt Schnee, nach innen unregelmäßig auslaufend
    (1 Pixel = 1 Rasterpunkt, Bild x = Welt X, Bild y = Welt Y wie T_SZ_Wege); BuildSturmzinnen.py baut sie in M_SZ_Boden ein"""
    v = np.zeros((NX, NY), np.float32)
    xs = X0 + np.arange(NX) * S
    ys = Y0 + np.arange(NY) * S
    for tx, ty, nx, ny, top, rad in kanten:
        i0, i1 = max(0, int((tx - rad - X0) / S)), min(NX, int((tx + rad - X0) / S) + 2)
        j0, j1 = max(0, int((ty - rad - Y0) / S)), min(NY, int((ty + rad - Y0) / S) + 2)
        dx = xs[i0:i1, None] - tx
        dy = ys[None, j0:j1] - ty
        inner = -(dx * nx + dy * ny)                                 # Abstand nach innen
        d = np.hypot(dx, dy)
        t = np.clip((1.0 - d / rad) * 1.6, 0.0, 1.0)                # die ersten ~40 % ganz Fels
        t = t * t * (3.0 - 2.0 * t)
        t *= (inner > -4.0) & (h[i0:i1, j0:j1] > max(top - 8.0, 4.0))
        v[i0:i1, j0:j1] = np.maximum(v[i0:i1, j0:j1], t)
    v = np.maximum(v, zone.astype(np.float32))
    for _ in range(2):                                               # weich, ohne Perlenkette der Spalten
        for ax_ in (0, 1):
            v = sum(np.roll(v, o, ax_) for o in range(-3, 4)) / 7.0
    # unregelmäßig: grobes Rauschen (um 40 m) zieht die Felszone mal weiter hinein, mal zurück
    nr = np.random.default_rng(4040)
    g = nr.random((NX // 20 + 3, NY // 20 + 3)).astype(np.float32)
    fx = np.arange(NX) / 20.0
    fy = np.arange(NY) / 20.0
    ix, iy = fx.astype(int), fy.astype(int)
    ax, ay = (fx - ix)[:, None], (fy - iy)[None, :]
    ax, ay = ax * ax * (3 - 2 * ax), ay * ay * (3 - 2 * ay)
    noise = (g[ix][:, iy] * (1 - ax) + g[ix + 1][:, iy] * ax) * (1 - ay) + (g[ix][:, iy + 1] * (1 - ax) + g[ix + 1][:, iy + 1] * ax) * ay
    v = np.clip(v * (0.55 + 0.9 * noise) * 1.25 - 0.1, 0.0, 1.0)
    img = (v.T * 255.0 + 0.5).astype(np.uint8)                       # Zeile = Welt Y
    raw = b"".join(bytes(1) + img[j].tobytes() for j in range(NY))

    def chunk(art, daten):
        return struct.pack(">I", len(daten)) + art + daten + struct.pack(">I", zlib.crc32(art + daten) & 0xFFFFFFFF)
    with open(os.path.join(WELT, "T_SZ_Kantenfels.png"), "wb") as f:
        f.write(bytes([137, 80, 78, 71, 13, 10, 26, 10]) + chunk(b"IHDR", struct.pack(">IIBBBBB", NX, NY, 8, 0, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))
    print("[klippen] Kantenfels-Maske: {:.0f} % des Landes Fels".format(float((v > 0.5).mean()) * 100))


main()
