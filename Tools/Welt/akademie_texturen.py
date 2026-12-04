"""
Kachelbare Texturen der alten Akademie, selbst erzeugt (keine Fab-Pakete, Nachtziel 04.12.2026). Eine Kachel = 2 x 2 m
(die Teile des Gotik-Baukastens haben Box-UVs in Metern / 2).

  T_GA_Quader_D / _N   Quadermauerwerk: Reihen von 0,5 m, Steine 0,6-1,4 m, schmale Fugen, je Stein eigener Ton
  T_GA_Schiefer_D / _N Schieferdeckung in versetzten Reihen mit abgerundeten Unterkanten (Fischschuppen-Anklang)
  T_GA_Holz_D / _N     Bretter mit Maserung
  T_GA_Platten_D / _N  Bodenplatten 1 x 1 m, ausgetreten, gesprungen, zersplittert
  T_GA_Mosaik_D / _N   Bleiglas-Mosaik (Sturmblau, Gold, Bernstein, wenig Rot) für die Fenster
Risse, abgeplatzte Kanten und ausgebrochene Steine nach Boris' Wunsch vom 04.12. (zu sauber)
Die Farbe ist hell und neutral (der Ton kommt im Material dazu), _D in sRGB, _N als Normalmap (OpenGL nach DirectX: G gedreht).

  py Tools/Welt/akademie_texturen.py C:/Projekte/Vael_Quellen/Akademie/texturen
"""
import os
import sys

import numpy as np
from PIL import Image

N = 1024
OUT = sys.argv[1] if len(sys.argv) > 1 and sys.argv[1] not in ("eigen", "glas") else "C:/Projekte/Vael_Quellen/Akademie/texturen"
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


def cracks(ids, count, seed, length=(60, 260), width=1.6):
    """Haarrisse: Zufallswege, die in einem Stein beginnen und an seiner Fuge enden (Maske 0..1)"""
    r = np.random.default_rng(seed)
    m = np.zeros((N, N))
    for _ in range(count):
        x, y = r.uniform(0, N), r.uniform(0, N)
        sid = ids[int(y) % N, int(x) % N]
        ang = r.uniform(0, 2 * np.pi)
        for _ in range(int(r.uniform(*length))):
            ang += r.normal(0, 0.09)
            x, y = x + np.cos(ang) * 2.0, y + np.sin(ang) * 2.0
            ix, iy = int(x) % N, int(y) % N
            if ids[iy, ix] != sid:
                break
            w = width * r.uniform(0.6, 1.2)
            for dx in range(-2, 3):
                for dy in range(-2, 3):
                    d = (dx * dx + dy * dy) ** 0.5
                    if d <= w:
                        jx, jy = (ix + dx) % N, (iy + dy) % N
                        m[jy, jx] = max(m[jy, jx], 1 - d / (w + 0.5))
            if r.random() < 0.03:                       # Knick
                ang += r.choice([-1, 1]) * r.uniform(0.4, 0.9)
    return m


def chips(edge, ids, seed, amount=0.55):
    """Abgeplatzte Kanten: die Fuge frisst sich mit Rauschen unregelmäßig in die Steinkante, an Ecken mehr"""
    noise = tile_noise(40, 3, seed) * 0.6 + tile_noise(9, 2, seed + 1) * 0.4
    r = np.random.default_rng(seed + 2)
    per_stone = r.uniform(0.2, 1.0, ids.max() + 1)[ids]
    bite = np.clip(noise - (1 - amount * per_stone), 0, 1) * 3.0
    return edge - bite


def quader():
    px = N / 2.0                                  # Pixel je Meter
    ids, edge = blocks(0.5 * px, 0.6 * px, 1.4 * px, 3, 14, 1)
    edge = chips(edge, ids, 31)
    r = np.random.default_rng(2)
    tone = r.uniform(0.80, 1.0, ids.max() + 1)[ids]
    warm = r.uniform(-0.025, 0.025, ids.max() + 1)[ids]
    broken = (r.random(ids.max() + 1) < 0.06)[ids]          # einzelne ausgebrochene Steine liegen tiefer
    fine = tile_noise(24, 4, 3)
    pits = np.clip(tile_noise(60, 2, 7) - 0.72, 0, 1) * 3   # kleine Poren und Löcher
    coarse = tile_noise(3, 3, 4)
    crack = cracks(ids, 26, 33, (40, 160))
    stone = edge > 0
    h = np.where(stone, 0.6 + 0.4 * np.sqrt(np.clip(edge, 0, 1)), 0.0) + 0.12 * fine * stone
    h = h - 0.35 * broken * stone - 0.5 * crack * stone - 0.15 * pits * stone
    base = (0.80 * tone * (0.9 + 0.1 * fine) * (0.92 + 0.08 * coarse))
    # Schmutz sitzt an den Kanten und in den Rissen, ausgebrochene Steine sind dunkler im Bruch
    edge_dirt = np.clip(1 - np.clip(edge, 0, 1) * 2.5, 0, 1) * stone
    base = base * (1 - 0.18 * edge_dirt) * (1 - 0.55 * crack) * (1 - 0.12 * broken) * (1 - 0.25 * pits)
    base = np.where(stone, base, 0.42 + 0.08 * fine)
    alb = np.dstack([base * (1 + warm), base, base * (1 - warm * 0.6)])
    save("T_GA_Quader", alb, h, 7.0)


def schiefer():
    """Fischschuppen-Schiefer wie auf der Tripo-Kuppel: runde Unterkanten, einzelne fehlende Schuppen, Kantenbruch"""
    px = N / 2.0
    rows = 10
    rh = N / rows
    w = 0.2 * px
    y, x = np.mgrid[0:N, 0:N].astype(float)
    h = np.zeros((N, N))
    alb = np.full((N, N), 0.28)
    r = np.random.default_rng(5)
    tone_tab = r.uniform(0.7, 1.05, 100000)
    missing_tab = r.random(100000) < 0.035
    fine = tile_noise(30, 3, 6)
    # von oben nach unten legen: die untere Reihe liegt über der oberen
    for row in range(rows, -1, -1):                     # von unten nach oben: die obere Reihe liegt über der unteren
        off = (w / 2) * (row % 2)
        top = row * rh - rh * 0.55
        ly = (y - top) / (rh * 1.55)
        cx = ((x + off) % w) / w * 2 - 1
        idx = (((x + off) // w).astype(int) % 64) + (row % rows) * 64
        bottom = 1.0 - 0.35 * (1 - np.sqrt(np.clip(1 - cx * cx, 0, 1)))     # runde Schuppe
        bottom = 0.65 + 0.35 * np.sqrt(np.clip(1 - cx * cx, 0, 1))
        inside = (ly >= 0) & (ly < bottom)
        inside = inside & ~missing_tab[idx]
        rim = np.clip((bottom - ly) * 12, 0, 1) * np.clip((1 - np.abs(cx)) * 10, 0, 1)
        hh = 0.3 + 0.7 * ly * rim
        h = np.where(inside, hh, np.where((y % N) == y, h, h))
        alb = np.where(inside, 0.66 * tone_tab[idx] * (0.85 + 0.15 * rim), alb)
    h = np.roll(h, 0, 0)
    alb = alb * (0.9 + 0.1 * fine)
    save("T_GA_Schiefer", np.dstack([alb, alb, alb]), h, 6.0)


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
    """Bodenplatten 1 x 1 m: ausgetreten, manche gesprungen, einige zersplittert (Scherben auf verschiedenen Höhen), Ecken ausgebrochen"""
    px = N / 2.0
    y, x = np.mgrid[0:N, 0:N]
    cell = int(px)
    ids = (y // cell) * 4 + (x // cell) + 1
    d = np.minimum(np.minimum(x % cell, cell - 1 - x % cell), np.minimum(y % cell, cell - 1 - y % cell)).astype(float)
    edge = np.clip((d - 3) / 18.0, -1, 1)
    r = np.random.default_rng(12)
    # Splitterplatten: Voronoi aus ein paar Punkten je Platte, jede Scherbe eigene Höhe
    shard = np.zeros((N, N), np.int32)
    shard_h = np.zeros((N, N))
    shattered = [i for i in range(1, ids.max() + 1) if r.random() < 0.3]
    for sid in shattered:
        cy, cx = divmod(sid - 1, 4)
        pts = r.uniform(0, cell, (r.integers(3, 7), 2)) + np.array([cy * cell, cx * cell])
        sel = ids == sid
        yy, xx = y[sel], x[sel]
        dist = np.stack([np.hypot(yy - py, xx - px_) for py, px_ in pts])
        order = np.sort(dist, axis=0)
        nearest = np.argmin(dist, axis=0)
        gap = order[1] - order[0]                     # Abstand zur Bruchkante
        shard[sel] = nearest + 1
        lift = r.uniform(-0.25, 0.05, len(pts))[nearest]
        shard_h[sel] = lift - 0.7 * np.clip(1 - gap / 4.0, 0, 1)
    edge = chips(edge, ids, 41, 0.45)
    tone = r.uniform(0.78, 1.0, ids.max() + 1)[ids]
    worn = tile_noise(5, 3, 13)
    crack = cracks(ids, 10, 43, (60, 220), 1.4)
    stone = edge > 0
    h = np.where(stone, 0.7 + 0.3 * np.sqrt(np.clip(edge, 0, 1)) - 0.25 * worn, 0) + shard_h * stone - 0.5 * crack * stone
    base = np.where(stone, 0.78 * tone * (0.85 + 0.15 * tile_noise(20, 3, 14)), 0.4)
    base = base * (1 - 0.5 * crack) * (1 - 0.35 * np.clip(-shard_h, 0, 1) * stone)
    base = base * (1 - 0.15 * np.clip(1 - np.clip(edge, 0, 1) * 3, 0, 1) * stone)
    save("T_GA_Platten", np.dstack([base, base, base * 0.97]), h, 6.0)


def mosaik():
    """Bleiglas: Voronoi-Scherben in Sturmblau, Tiefblau, altem Gold, Bernstein und wenig Rot, dunkle Bleiruten dazwischen.
    Die Farbe leuchtet im Material (Leuchten x Textur), die Ruten bleiben dunkel. Eine Kachel = 2 x 2 m."""
    r = np.random.default_rng(77)
    pts = r.uniform(0, N, (170, 2))
    pts = np.concatenate([pts + np.array([dy, dx]) for dy in (-N, 0, N) for dx in (-N, 0, N)])   # kachelbar
    y, x = np.mgrid[0:N, 0:N].astype(float)
    best = np.full((N, N), 1e9)
    second = np.full((N, N), 1e9)
    idx = np.zeros((N, N), np.int32)
    for i, (py, px_) in enumerate(pts):
        dd = (y - py) ** 2 + (x - px_) ** 2
        closer = dd < best
        second = np.where(closer, best, np.minimum(second, dd))
        idx = np.where(closer, i % 170, idx)
        best = np.minimum(best, dd)
    gap = np.sqrt(second) - np.sqrt(best)
    # Tripo-Palette wie die Rosette der Fassade: tiefes Blau vorherrschend, Rot, wenig Bernstein (04.12. nachmittags)
    palette = np.array([[0.10, 0.18, 0.52], [0.06, 0.10, 0.36], [0.20, 0.36, 0.72], [0.70, 0.50, 0.16],
                        [0.55, 0.10, 0.08], [0.40, 0.08, 0.10], [0.32, 0.48, 0.80], [0.12, 0.26, 0.55]])
    weights = np.array([0.24, 0.18, 0.12, 0.07, 0.10, 0.05, 0.10, 0.14])
    col = palette[r.choice(len(palette), 170, p=weights)][idx]
    col = col * (0.75 + 0.25 * tile_noise(18, 3, 78))[:, :, None]
    lead = np.clip(1 - (gap - 5.0) / 2.0, 0, 1)
    alb = col * (1 - lead[:, :, None]) + np.array([0.45, 0.37, 0.22]) * lead[:, :, None]   # Messingbleie wie bei Tripo
    h = 1 - lead
    save("T_GA_Mosaik", alb, h, 5.0)


# ---------------------------------------------------------------------------------------------------------------------------
# Tripo-Steine (Boris 04.12.2026: "ersetze deine Blöcke durch die Steine aus Tripo"). Die Steinbibliothek aus
# Tools/Welt/akademie_steine.py enthält jeden Stein der Tripo-Prunkstücke einzeln (200 px je Meter, Farbe + Maske).
# Hier werden diese echten Steine im Verband der Baukasten-Kachel (2 x 2 m) neu verlegt: jeder Platz bekommt einen Tripo-Stein
# ähnlicher Form, mit seiner eigenen Farbe, seinen Flecken, Rissen und Kanten. Höhe und Normalmap kommen aus seiner Form
# (Fase aus der Maske) und den gemalten Rissen und Flecken (Hochpass der Helligkeit).

STEINE = "C:/Projekte/Vael_Quellen/Akademie/steine"


def bibliothek(art, fuell=0.0, streu=1.0, rand=0.0, angleich=0.5):
    import json
    from scipy import ndimage as ndi
    info = json.load(open(os.path.join(STEINE, art, "steine.json"), encoding="utf-8"))
    lib = []
    for s in info:
        if s["fuell"] < fuell or s["streu"] > streu:          # nur saubere, gleichmäßig beleuchtete Steine
            continue
        a = np.asarray(Image.open(os.path.join(STEINE, art, s["datei"]))).astype(float) / 255
        m = ndi.binary_fill_holes(a[..., 3] > 0.5)
        if rand:                                             # Rand abschneiden (Schuppen: Nachbarschuppen am Rand)
            hh, ww = m.shape
            dy, dx = int(hh * rand), int(ww * rand)
            a, m = a[dy:hh - dy, dx:ww - dx], m[dy:hh - dy, dx:ww - dx]
        if m.sum() < 60:
            continue
        # Farbe in die Ränder auffüllen (nächster Steinpixel), damit beim Skalieren keine Fuge hineinblutet
        idx = ndi.distance_transform_edt(~m, return_distances=False, return_indices=True)
        rgb = a[..., :3][idx[0], idx[1]]
        lib.append({"rgb": rgb, "m": m, "w": s["breite_m"], "h": s["hoehe_m"], "q": s["quelle"]})
    # Einheitlich machen: jeder Stein behält Helligkeit und Flecken, der Farbstich wird zur Hälfte an den Mittelwert gezogen
    mittel = np.median([l["rgb"][l["m"]].mean(0) for l in lib], axis=0)
    for l in lib:
        eigen = l["rgb"][l["m"]].mean(0)
        rgb = l["rgb"] - (eigen - mittel * eigen.mean() / mittel.mean()) * angleich
        # Helligkeit zur Hälfte an die Mitte ziehen (die Erfassungen von Ruine und Fassade sind verschieden hell)
        l["rgb"] = np.clip(rgb * (1 + angleich * (mittel.mean() / eigen.mean() - 1)), 0, 1)
    print("AKADEMIE Bibliothek %s: %d Tripo-Steine" % (art, len(lib)))
    return lib


def _passend(lib, w, h, r, zuletzt):
    """Tripo-Stein mit ähnlichem Seitenverhältnis und ähnlicher Größe; zufällig unter den acht besten, keiner zweimal kurz nacheinander"""
    asp = np.log(w / h)
    score = np.array([abs(np.log(l["w"] / l["h"]) - asp) + 0.35 * abs(np.log(l["w"] * l["h"] / (w * h))) + (9 if i in zuletzt else 0)
                      for i, l in enumerate(lib)])
    i = int(r.choice(np.argsort(score)[:8]))
    zuletzt.append(i)
    del zuletzt[:-12]
    return lib[i]


def _resize(arr, w, h, mode=Image.BICUBIC):
    if arr.ndim == 2:
        return np.asarray(Image.fromarray((arr * 255).astype(np.uint8)).resize((w, h), mode)).astype(float) / 255
    return np.asarray(Image.fromarray((np.clip(arr, 0, 1) * 255).astype(np.uint8)).resize((w, h), mode)).astype(float) / 255


def verlegen(lib, plaetze, seed, fuge_px, rand_px, fase_px, relief, moertel=0.62):
    """plaetze: (x0, y0, w, h) in Pixeln, x und y dürfen über den Rand laufen (kachelbar). Gibt Albedo, Höhe, Stein-Id zurück."""
    from scipy import ndimage as ndi
    r = np.random.default_rng(seed)
    mortar = np.median([l["rgb"][l["m"]].mean(0) for l in lib], axis=0) * moertel
    alb = np.ones((N, N, 3)) * mortar
    h = np.zeros((N, N))
    ids = np.zeros((N, N), np.int32)
    zuletzt = []
    for k, (x0, y0, w, hh) in enumerate(plaetze, start=1):
        iw, ih = int(w - 2 * fuge_px), int(hh - 2 * fuge_px)
        if iw < 8 or ih < 8:
            continue
        l = _passend(lib, w, hh, r, zuletzt)
        rgb, m = l["rgb"], l["m"].astype(float)
        if r.random() < 0.5:
            rgb, m = rgb[:, ::-1], m[:, ::-1]
        rgb = _resize(rgb, iw, ih)
        # Umriss: Rechteck, aber die echte Tripo-Kante frisst sich hinein (abgeplatzte Ecken und Kanten bleiben erhalten)
        mm = _resize(m, iw, ih, Image.BILINEAR) > 0.5
        mm = ndi.binary_dilation(mm, iterations=rand_px) & np.pad(np.ones((ih - 2, iw - 2), bool), 1)
        mm = ndi.binary_fill_holes(mm)
        d = ndi.distance_transform_edt(mm)
        lum = rgb @ np.array([0.3, 0.59, 0.11])
        hp = lum - ndi.gaussian_filter(lum, 10)
        hs = np.where(mm, 0.55 + 0.35 * np.sqrt(np.clip(d / fase_px, 0, 1)) + relief * hp, 0.0)
        ys = (np.arange(ih) + int(y0 + fuge_px)) % N
        xs = (np.arange(iw) + int(x0 + fuge_px)) % N
        sub = np.ix_(ys, xs)
        a_old, h_old, i_old = alb[sub], h[sub], ids[sub]
        alb[sub] = np.where(mm[..., None], rgb, a_old)
        h[sub] = np.where(mm, hs, h_old)
        ids[sub] = np.where(mm, k, i_old)
    return alb, h, ids


def quader_tripo():
    """Quadermauerwerk aus Tripo-Mauersteinen: 6 Lagen je 2 m (0,33 m wie an Ruine und Fassade), Steine 0,35-1,05 m"""
    px = N / 2.0
    r = np.random.default_rng(101)
    lib = bibliothek("quader", fuell=0.82, streu=0.07, angleich=0.9)
    plaetze = []
    lagen = 6
    for row in range(lagen):
        y0, y1 = round(row * N / lagen), round((row + 1) * N / lagen)
        start = r.uniform(0, N)
        pos = 0.0
        while pos < N - 0.3 * px:
            w = r.uniform(0.3, 0.55) * px if r.random() < 0.15 else r.uniform(0.45, 1.05) * px
            if N - pos - w < 0.3 * px:
                w = N - pos
            plaetze.append((start + pos, y0, w, y1 - y0))
            pos += w
    # Fugen fein und hell wie an den Tripo-Wänden (ca. 1 cm), nur große Abplatzer der Tripo-Steine bleiben
    alb, h, ids = verlegen(lib, plaetze, 102, 1.5, 9, 12, 1.4, moertel=0.8)
    fine = tile_noise(40, 3, 3)
    stone = ids > 0
    alb = alb * (0.95 + 0.05 * fine)[..., None]
    h = h + 0.05 * fine * stone
    save("T_GA_Quader", alb, h, 7.0)


def platten_tripo():
    """Bodenplatten aus den Tripo-Bodenplatten der Kapellenruine: Reihen von 0,6-0,7 m, Platten 0,5-1,0 m, mit ihren Sprüngen"""
    px = N / 2.0
    r = np.random.default_rng(111)
    # die Bodenplatten der Ruine und dazu dieselben Steine wie in der Mauer (alles aus einem Stein)
    lib = bibliothek("platten", fuell=0.72, streu=0.08) + bibliothek("quader", fuell=0.82, streu=0.07, angleich=0.75)
    plaetze = []
    reihen = [0.6, 0.7, 0.7]
    y = 0
    for rh in reihen:
        hpx = rh * px
        start = r.uniform(0, N)
        pos = 0.0
        while pos < N - 0.35 * px:
            w = r.uniform(0.5, 1.0) * px
            if N - pos - w < 0.35 * px:
                w = N - pos
            plaetze.append((start + pos, y, w, hpx))
            pos += w
        y += hpx
    alb, h, ids = verlegen(lib, plaetze, 112, 3, 12, 16, 1.6)
    worn = tile_noise(5, 3, 13)
    h = h - 0.12 * worn * (ids > 0)
    save("T_GA_Platten", alb, h, 6.0)


def schiefer_tripo():
    """Fischschuppen wie am Tripo-Turmhelm (Boris 04.12.: "die Farbe des Tripo-Modells für das Dach … überall hin verteilen"):
    jede Schuppe ist eine echte Tripo-Schuppe mit ihrem Türkisblau, ihren Flecken und Kanten; jede Schuppe ist oben dunkler
    und in der Mitte hell, die Unterkante wirft einen Saum (Licht eingebrannt wie bei Tripo). Im Material bleibt Farbe = 1."""
    lib = bibliothek("schuppen", rand=0.18, angleich=0.45)
    G = 48
    stack = np.array([_resize(l["rgb"], G, G) for l in lib])
    px = N / 2.0
    rows = 10
    rh = N / rows
    w = 0.2 * px
    y, x = np.mgrid[0:N, 0:N].astype(float)
    h = np.zeros((N, N))
    luecke = np.array([0.06, 0.11, 0.14])
    alb = np.ones((N, N, 3)) * luecke
    r = np.random.default_rng(5)
    tone_tab = r.uniform(0.82, 1.12, 100000)
    missing_tab = r.random(100000) < 0.0
    lib_tab = r.integers(0, len(stack), 100000)
    for row in range(rows, -1, -1):
        off = (w / 2) * (row % 2)
        top = row * rh - rh * 0.55
        ly = (y - top) / (rh * 1.55)
        cx = ((x + off) % w) / w * 2 - 1
        idx = (((x + off) // w).astype(int) % 64) + (row % rows) * 64
        bottom = 0.65 + 0.35 * np.sqrt(np.clip(1 - cx * cx, 0, 1))
        inside = (ly >= 0) & (ly < bottom) & ~missing_tab[idx]
        u = np.clip(((cx + 1) / 2 * (G - 1)).astype(int), 0, G - 1)
        v = np.clip((ly * (G - 1)).astype(int), 0, G - 1)
        echt = stack[lib_tab[idx], v, u]
        rim = np.clip((bottom - ly) * 9, 0, 1) * np.clip((1 - np.abs(cx)) * 8, 0, 1)
        licht = (0.55 + 0.6 * np.clip(ly * 1.6, 0, 1)) * (0.55 + 0.45 * rim)
        hh = 0.3 + 0.7 * ly * rim
        h = np.where(inside, hh, h)
        alb = np.where(inside[..., None], echt * (tone_tab[idx] * licht)[..., None], alb)
    ziel = np.array([0.29, 0.47, 0.55])                                   # Mittel der Turmhelm-Schuppen
    alb = alb * (ziel / alb.reshape(-1, 3).mean(0))
    save("T_GA_Schiefer", alb, h, 6.0)


def fensterglas():
    """Fensterglas wie in den Tripo-Fenstern: tiefblaue Scheiben verschiedener Tönung, einzelne hellblaue, bernsteinfarbene und
    rote, in einem Raster aus Messingsprossen. Eine Kachel = 2 x 2 m. Bei Tag ist das Glas dunkel und spiegelt, bei Nacht
    leuchtet die Textur selbst (LeuchtTextur 1, Nacht aus MPC_Vael_Welt)."""
    px = N / 2.0
    r = np.random.default_rng(91)
    pw, ph = N // 4, N // 3                                              # kachelbar: 0,5 x 0,67 m wie die Tripo-Scheiben
    y, x = np.mgrid[0:N, 0:N]
    cx, cy = x // pw, y // ph
    pane = (cy * 97 + cx) % 100000
    lx, ly = x % pw, y % ph
    d = np.minimum(np.minimum(lx, pw - 1 - lx), np.minimum(ly, ph - 1 - ly)).astype(float)
    farben = np.array([[0.10, 0.16, 0.46], [0.14, 0.22, 0.55], [0.08, 0.12, 0.36], [0.24, 0.38, 0.70],
                       [0.42, 0.34, 0.16], [0.40, 0.10, 0.10]])
    gew = np.array([0.36, 0.30, 0.18, 0.11, 0.03, 0.02])
    wahl = r.choice(len(farben), 100000, p=gew)
    col = farben[wahl][pane] * r.uniform(0.85, 1.1, 100000)[pane][..., None]
    schlieren = tile_noise(6, 3, 92)
    col = col * (0.82 + 0.3 * schlieren)[..., None]
    col = col * (0.75 + 0.25 * np.clip(d / 30.0, 0, 1))[..., None]          # zum Rand hin dunkler (Kitt, Schatten)
    sprosse = d < 6
    messing = np.array([0.66, 0.55, 0.32]) * (0.7 + 0.3 * np.clip(1 - np.abs(d - 3) / 3, 0, 1))[..., None]
    alb = np.where(sprosse[..., None], messing, col)
    h = np.where(sprosse, 0.6 + 0.4 * np.clip(1 - np.abs(d - 3) / 3, 0, 1), 0.1 + 0.05 * schlieren)
    save("T_GA_Fensterglas", alb, h, 6.0)


# ---------------------------------------------------------------------------------------------------------------------------
# Bruchstein wie am Tripo-Turmhelm (Boris 04.12.2026: "noch zu perfekt … sehr wiederholend … es fehlen abgebröckelte Teile …
# das muss alles nahtlos verschmelzen"). Kein Ziegelverband mehr: unregelmäßige, polsterartig gerundete Steine verschiedener
# Größe in grob waagrechten Lagen, dunkle Fugen, Sprünge, abgeplatzte Ecken, fehlende Steine, und wie bei Tripo ist das Licht
# von oben in die Farbe eingebrannt. Jede Steinfläche ist ein Tripo-Stein aus der Bibliothek (Flecken, Risse, Ton).
# Eine Kachel = 4 x 4 m (2048 px), im Material Kachel 0,5.

M4 = 2048          # Pixel der 4-m-Kachel


def _rauschen(n, groesse, seed):
    """kachelbares Rauschen mit Strukturen um 'groesse' Pixel (gefiltertes Zufallsfeld)"""
    r = np.random.default_rng(seed)
    f = np.fft.fftfreq(n)
    fy, fx = np.meshgrid(f, f, indexing="ij")
    k = np.hypot(fx, fy) * groesse
    spec = np.fft.fft2(r.normal(size=(n, n))) * np.exp(-k * k)
    out = np.real(np.fft.ifft2(spec))
    return (out - out.mean()) / (out.std() + 1e-9)


def _steinstapel(G=96):
    """alle brauchbaren Tripo-Mauersteine als G x G-Bilder: eigene Flecken und Risse, ohne das eingebrannte Licht der Aufnahme"""
    from scipy import ndimage as ndi
    lib = bibliothek("quader", fuell=0.5, streu=0.1, angleich=0.8)
    st = []
    for l in lib:
        # nur das Innere des Steins (Fugenreste am Rand der Aufnahme würden als Punkte und Striche mitkommen)
        m = ndi.binary_erosion(l["m"], iterations=3)
        if m.sum() < 40:
            continue
        idx = ndi.distance_transform_edt(~m, return_distances=False, return_indices=True)
        rgb = l["rgb"][idx[0], idx[1]]
        hh, ww = m.shape
        dy, dx = int(hh * 0.12), int(ww * 0.12)
        rgb = _resize(rgb[dy:hh - dy, dx:ww - dx], G, G)
        grob = np.dstack([ndi.gaussian_filter(rgb[..., c], G / 5) for c in range(3)])
        st.append(np.clip(rgb - grob + rgb.reshape(-1, 3).mean(0), 0, 1))
    return np.array(st)


def bruchstein(name, seed, lage=0.5, breite=0.72, quer=0.62, fuge=5, fase=40, kaputt=1.0, flach=0.0, ton=1.0, licht_st=1.0,
               ziel=(0.70, 0.665, 0.585)):
    from scipy import ndimage as ndi
    from scipy.spatial import cKDTree
    n, px = M4, M4 / 4.0
    r = np.random.default_rng(seed)
    # Steinmittelpunkte: grob in Lagen (Lagenhöhe schwankt), Breiten zufällig, dazu kleine Zwickelsteine
    pts = []
    y = 0.0
    while y < n - 0.2 * px:
        hgt = r.uniform(0.7, 1.35) * lage * px
        x0 = r.uniform(0, n)
        x = 0.0
        while x < n:
            w = r.uniform(0.55, 1.6) * breite * px
            pts.append((y + hgt / 2 + r.normal(0, 0.12) * hgt, (x0 + x + w / 2) % n))
            x += w
        y += hgt
    pts = np.array(pts)
    zwickel = r.uniform(0, n, (int(len(pts) * 0.22), 2))
    pts = np.concatenate([pts, zwickel])
    pts[:, 0] %= n
    kopien = np.concatenate([pts + np.array([dy, dx]) for dy in (-n, 0, n) for dx in (-n, 0, n)])
    baum = cKDTree(kopien * np.array([1.0, quer]))
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    d, i = baum.query(np.dstack([yy, xx * quer]).reshape(-1, 2), k=2, workers=-1)
    gap = (d[:, 1] - d[:, 0]).reshape(n, n)
    nah = i[:, 0].reshape(n, n)
    sid = nah % len(pts)
    S = len(pts)
    # Kanten abplatzen lassen: die Fuge frisst sich mit Rauschen unterschiedlich tief in die Steine
    biss = _rauschen(n, 28, seed + 1) * 0.7 + _rauschen(n, 70, seed + 2) * 0.6 + _rauschen(n, 8, seed + 6) * 0.15
    wild = r.uniform(0.2, 1.0, S)[sid] * kaputt
    rand = gap - fuge - np.clip(biss - 0.4, 0, None) * 16 * wild * np.clip(1 - gap / 70, 0, 1)   # nur an den Kanten
    # Ecken runden wie bei den Tripo-Steinen: Steinmaske weichzeichnen und neu schneiden
    # (Öffnen mit einer Scheibe rundet nur die Ecken, die Fugen bleiben offen)
    scheibe = np.hypot(*np.mgrid[-6:7, -6:7]) <= 6
    stein = np.pad(rand > 0, 8, mode="wrap")
    stein = ndi.binary_opening(stein, structure=scheibe)[8:-8, 8:-8]
    stein = ndi.binary_fill_holes(stein)                             # keine Löcher mitten im Stein
    e = np.clip(ndi.distance_transform_edt(np.pad(stein, 64, mode="wrap"))[64:-64, 64:-64] / fase, 0, 1)
    polster = 1 - (1 - e) ** 2.2                                    # rund gewölbt wie die Tripo-Steine
    # Steinfläche: ein Tripo-Stein je Stein, um seinen Mittelpunkt gelegt
    stapel = _steinstapel()
    G = stapel.shape[1]
    wahl = r.integers(0, len(stapel), S)
    spiegel = r.random(S) < 0.5
    pos = kopien[nah]
    cw = breite * px * 1.25
    ch = lage * px * 1.25
    def spiegeln(t):                                                 # über den Bildrand hinaus gespiegelt statt gestreckt
        t = np.abs(t) % 2.0
        return np.where(t > 1, 2 - t, t)
    u = (spiegeln((xx - pos[..., 1]) / cw + 0.5) * (G - 1)).astype(int)
    v = (spiegeln((yy - pos[..., 0]) / ch + 0.5) * (G - 1)).astype(int)
    u = np.where(spiegel[sid], G - 1 - u, u)
    farbe = stapel[wahl[sid], v, u]
    farbe = np.dstack([ndi.gaussian_filter(farbe[..., c], 1.2) for c in range(3)])
    farbe = farbe * (r.uniform(0.86, 1.08, S) * ton)[sid][..., None]
    lum = farbe @ np.array([0.3, 0.59, 0.11])
    detail = lum - ndi.gaussian_filter(lum, 6)
    # Schäden: fehlende Steine (tief, dunkel), gesprungene Steine (Spalt quer durch), ausgebrochene Ecken (Stufe im Stein)
    fehlt = (r.random(S) < 0.012 * kaputt)[sid]
    neig = r.uniform(-0.25, 0.25, (S, 2))
    kipp = (neig[sid, 0] * (xx - pos[..., 1]) + neig[sid, 1] * (yy - pos[..., 0])) / px * (1 - flach)
    ang = r.uniform(0, np.pi, S)
    spalt_stein = (r.random(S) < 0.18 * kaputt)[sid]
    lin = np.cos(ang)[sid] * (xx - pos[..., 1]) + np.sin(ang)[sid] * (yy - pos[..., 0]) + r.normal(0, 8, S)[sid]
    lin = lin + _rauschen(n, 18, seed + 3) * 5
    spalt = spalt_stein & (np.abs(lin) < 1.8) & (e > 0.15)
    seite = spalt_stein & (lin > 0)
    eck = (_rauschen(n, 45, seed + 4) > 1.5) & (e < 0.45) & stein & (r.random(S) < 0.45 * kaputt)[sid]
    eck = ndi.binary_opening(eck, iterations=4)
    risse = np.zeros((n, n), bool)
    for _ in range(int(40 * kaputt)):                                # feine Haarrisse
        cy, cx = r.uniform(0, n, 2)
        a = r.uniform(0, 2 * np.pi)
        for _ in range(int(r.uniform(15, 55))):
            a += r.normal(0, 0.07)
            if r.random() < 0.04:
                a += r.choice([-1, 1]) * r.uniform(0.4, 0.8)
            cy, cx = cy + np.sin(a) * 2.5, cx + np.cos(a) * 2.5
            risse[int(cy) % n, int(cx) % n] = True
    risse = ndi.binary_dilation(risse) & stein
    h = np.where(stein, 0.35 + 0.65 * polster + kipp * 0.5 + 1.2 * detail, 0.0)
    h = h - 0.12 * seite - 0.15 * spalt - 0.22 * eck - 0.05 * risse
    h = np.where(fehlt, 0.08 + 0.05 * _rauschen(n, 30, seed + 5), h)
    h = ndi.gaussian_filter(h, 1.4)
    # Licht von oben links einbrennen wie in den Tripo-Texturen, dazu Umgebungsverdeckung in Fugen und Löchern
    gy, gx = np.gradient(h * 60.0)
    nz = 1 / np.sqrt(gx * gx + gy * gy + 1)
    licht = 1 + ((-gx * -0.35 + -gy * -0.62 + 0.70) * nz - 1) * licht_st
    ao = np.clip(1 - (ndi.gaussian_filter(h, 14) - h) * 2.2, 0.35, 1)
    moertel = np.median(farbe.reshape(-1, 3), axis=0) * 0.55
    alb = np.where(stein[..., None], farbe, moertel)
    alb = np.where(fehlt[..., None], moertel * 1.35, alb)
    alb = alb * (0.62 + 0.48 * np.clip(licht, 0, 1))[..., None] * ao[..., None]
    alb = alb * (1 - 0.4 * spalt - 0.25 * risse)[..., None]
    alb = alb * (1 + 0.07 * eck)[..., None]                          # frischer Bruch ist heller
    # Helligkeit und Ton wie im Mittel der Tripo-Aufnahmen (Turmhelm 0,65 / Fassade und Ruine 0,73)
    alb = alb * (np.array(ziel) / alb.reshape(-1, 3).mean(0))
    print("AKADEMIE %s: %d Bruchsteine aus %d Tripo-Steinen" % (name, S, len(stapel)))
    save(name, alb, h, 9.0)



# ---------------------------------------------------------------------------------------------------------------------------
# Bleiglas aus unperfekten Scherben (Boris 04.12. abends: "die Außenfenster sehen noch zu sauber aus … die Mosaikfenster sollen
# nicht zu perfekt rechteckig sein, sondern wirklich das, was ein Mosaik ausmacht: die Zusammensetzung aus unperfekten Teilen …
# in der Nacht soll Licht durchscheinen"). Keine Raster- und keine glatten Voronoi-Zellen mehr:
#   - Scherben verschieden groß (Dichtefeld), Zellgrenzen verbogen (verzerrte Abfrage), ein Teil der Scherben noch einmal
#     schräg geteilt (Keile und Dreiecke wie beim Zuschneiden von Hand)
#   - Bleiruten verschieden breit und dunkel, mit weißlicher Oxidkruste
#   - Glas: Schlieren je Scherbe in eigener Richtung, Blasen, zum Blei hin dunkler; einzelne Scherben gesprungen, einzelne
#     später ersetzt (blasser, heller - die leuchten nachts am stärksten), wenige fehlen ganz
#   - Verwitterung: Schmutzschleier, Laufspuren unter den Ruten, milchige Korrosionsflecken
# Die Farbe leuchtet im Material (LeuchtTextur), Blei und Schmutz bleiben dunkel. Kachel = 2 x 2 m, 2048 px.

def scherben(name, seed, palette, gewichte, n_punkte, schmutz=1.0, ersetzt=0.04, fehlt=0.015, gesprungen=0.12,
             blei=(0.20, 0.19, 0.17), blei_breite=4.0, M=2048):
    from scipy import ndimage as ndi
    from scipy.spatial import cKDTree
    r = np.random.default_rng(seed)
    # Punkte nach Dichtefeld: wo es hoch ist, kleine Scherben
    dichte = _rauschen(M, 160, seed + 1)
    pts = []
    while len(pts) < n_punkte:
        p = r.uniform(0, M, 2)
        if r.random() < 0.35 + 0.3 * np.tanh(dichte[int(p[0]), int(p[1])]):
            pts.append(p)
    pts = np.array(pts)
    S = len(pts)
    kopien = np.concatenate([pts + np.array([dy, dx]) for dy in (-M, 0, M) for dx in (-M, 0, M)])
    baum = cKDTree(kopien)
    yy, xx = np.mgrid[0:M, 0:M].astype(np.float32)
    # verbogene Kanten: Abfragepunkt mit weichem Rauschen verschieben
    wy = _rauschen(M, 70, seed + 2) * 3.0 + _rauschen(M, 10, seed + 3) * 0.7
    wx = _rauschen(M, 70, seed + 4) * 3.0 + _rauschen(M, 10, seed + 5) * 0.7
    q = np.dstack([(yy + wy) % M, (xx + wx) % M]).reshape(-1, 2)
    d, i = baum.query(q, k=2, workers=-1)
    gap = (d[:, 1] - d[:, 0]).reshape(M, M)
    sid = (i[:, 0] % S).reshape(M, M)
    pos = kopien[i[:, 0]].reshape(M, M, 2)
    lx, ly = (xx + wx) - pos[..., 1], (yy + wy) - pos[..., 0]
    del q, d, i, pos
    # Teilungsschnitte: gerade Linie schräg durch einen Teil der Scherben
    teil = r.random(S) < 0.38
    ang = r.uniform(0, np.pi, S)
    lin = np.cos(ang)[sid] * lx + np.sin(ang)[sid] * ly + r.normal(0, 6, S)[sid]
    schnitt = teil[sid]
    kid = sid * 2 + ((lin > 0) & schnitt).astype(int)                 # Scherben-ID nach dem Schnitt
    kante = np.minimum(gap / 2.0, np.where(schnitt, np.abs(lin), 1e9))  # Abstand zur nächsten Rute
    breite = blei_breite * (0.75 + 0.5 * (_rauschen(M, 90, seed + 6) * 0.5 + 0.5).clip(0, 1.2))
    rute = np.clip(1 - (kante - breite / 2) / 1.0, 0, 1)
    K = S * 2
    # Glasfarbe je Scherbe
    wahl = r.choice(len(palette), K, p=np.array(gewichte) / np.sum(gewichte))
    col = np.array(palette, float)[wahl] * r.uniform(0.78, 1.12, (K, 1))
    neu = r.random(K) < ersetzt                                        # später ersetzte, blasse Scherben
    col[neu] = np.array([0.62, 0.58, 0.44]) * r.uniform(0.85, 1.1, (neu.sum(), 1))
    weg = r.random(K) < fehlt
    farbe = col[kid]
    # Schlieren je Scherbe in eigener Richtung, dazu weiches Wolkenrauschen
    sang = r.uniform(0, np.pi, K)[kid]
    streif = np.sin((np.cos(sang) * xx + np.sin(sang) * yy) / r.uniform(5, 14, K)[kid] + _rauschen(M, 30, seed + 7) * 1.6)
    wolke = _rauschen(M, 40, seed + 8)
    farbe = farbe * (0.86 + 0.08 * streif + 0.1 * wolke)[..., None]
    farbe = farbe * (0.62 + 0.38 * np.clip((kante - breite / 2) / 22.0, 0, 1))[..., None]   # zum Blei hin dunkler
    blasen = _rauschen(M, 1.2, seed + 9) > 4.1
    farbe = np.where(blasen[..., None], np.minimum(farbe * 1.6 + 0.05, 1), farbe)
    # Sprünge: geknickte, verästelte Linien durch einzelne Scherben
    sprung = np.zeros((M, M), bool)
    for k in np.flatnonzero(r.random(S) < gesprungen):
        cy, cx = pts[k]
        a = r.uniform(0, 2 * np.pi)
        for aa in (a, a + np.pi):
            y, x = cy, cx
            for _ in range(int(r.uniform(12, 45))):
                aa += r.normal(0, 0.07)
                y, x = y + np.sin(aa) * 2.0, x + np.cos(aa) * 2.0
                iy, ix = int(y) % M, int(x) % M
                if sid[iy, ix] != k:
                    break
                sprung[iy, ix] = True
                if r.random() < 0.06:
                    aa += r.choice([-1, 1]) * r.uniform(0.5, 1.0)
    sprung = ndi.binary_dilation(sprung, iterations=1)
    farbe = farbe * (1 - 0.55 * sprung)[..., None]
    # fehlende Scherben: dunkles Loch mit Splitterrand
    loch = weg[kid] & (kante > breite / 2 + 3 + 4 * _rauschen(M, 3, seed + 10).clip(0, None))
    farbe = np.where(loch[..., None], np.array([0.02, 0.02, 0.025]), farbe)
    # Blei: dunkel, fleckig, weißliche Oxidkruste
    oxid = np.clip(_rauschen(M, 6, seed + 11) - 1.8, 0, 1) * 0.5
    bleifarbe = np.array(blei) * (0.8 + 0.3 * wolke.clip(-1, 1))[..., None] + oxid[..., None] * np.array([0.42, 0.42, 0.40])
    alb = farbe * (1 - rute[..., None]) + bleifarbe * rute[..., None]
    # Verwitterung: Schmutzschleier, Laufspuren unter den Ruten, milchige Korrosion
    schleier = np.clip(_rauschen(M, 120, seed + 12) * 0.5 + 0.2, 0, 1) * schmutz
    lauf = ndi.uniform_filter1d(ndi.gaussian_filter(rute, 1.0), 90, axis=0, origin=-44, mode="wrap") * schmutz
    lauf = lauf * np.clip(_rauschen(M, 3.0, seed + 13) * 0.5 + 0.6, 0, 1) * np.clip(_rauschen(M, 60, seed + 14) + 0.6, 0, 1)
    dreck = np.clip(schleier * 0.55 + lauf * 0.6, 0, 0.85)
    alb = alb * (1 - dreck[..., None]) + np.array([0.16, 0.15, 0.13]) * dreck[..., None]
    korr = np.clip(_rauschen(M, 4.0, seed + 15) * 0.5 - 0.9, 0, 1) * np.clip(_rauschen(M, 90, seed + 16), 0, 1) * schmutz
    alb = alb + korr[..., None] * np.array([0.35, 0.36, 0.36]) * (1 - rute[..., None])
    # Höhe: Ruten erhaben, Glas leicht wellig, Sprünge als Rillen, Löcher tief
    h = rute * 0.8 + (1 - rute) * (0.12 + 0.03 * wolke + 0.015 * streif) - 0.08 * sprung - 0.15 * loch
    save(name, alb, h, 4.0)
    print("AKADEMIE %s: %d Scherben, %d ersetzt, %d fehlen" % (name, K, int(neu.sum()), int(weg.sum())))


def fensterglas_scherben():
    """Außenfenster: Tripo-Blau in unregelmäßigen Scherben, verwittert; nachts warm von innen"""
    palette = [[0.10, 0.16, 0.46], [0.14, 0.22, 0.55], [0.07, 0.11, 0.34], [0.24, 0.38, 0.70], [0.18, 0.30, 0.48],
               [0.50, 0.36, 0.12], [0.42, 0.09, 0.09], [0.20, 0.32, 0.30]]
    scherben("T_GA_Fensterglas", 301, palette, [0.27, 0.24, 0.15, 0.11, 0.08, 0.06, 0.04, 0.05], 360, schmutz=1.0, blei_breite=6.5)


def mosaik_scherben():
    """Innenfenster (Seherturm): Tripo-Farben der Rosette, größere Scherben, weniger Schmutz (innen)"""
    palette = [[0.10, 0.18, 0.52], [0.06, 0.10, 0.36], [0.20, 0.36, 0.72], [0.70, 0.50, 0.16],
               [0.55, 0.10, 0.08], [0.40, 0.08, 0.10], [0.32, 0.48, 0.80], [0.12, 0.26, 0.55]]
    scherben("T_GA_Mosaik", 302, palette, [0.24, 0.18, 0.12, 0.07, 0.10, 0.05, 0.10, 0.14], 300, schmutz=0.45, ersetzt=0.03,
             fehlt=0.008, blei=(0.30, 0.26, 0.18), blei_breite=7.0)


if __name__ == "__main__":
    if "glas" in sys.argv:           # nur die beiden Gläser
        fensterglas_scherben()
        mosaik_scherben()
        sys.exit(0)
    if "eigen" in sys.argv:          # die alten, selbst erzeugten Steine
        quader()
        schiefer()
        platten()
    else:
        bruchstein("T_GA_Quader", 201)
        bruchstein("T_GA_Platten", 211, lage=0.66, breite=0.75, quer=0.85, fuge=10, fase=34, kaputt=0.8, flach=1.0, ton=0.97, licht_st=0.4, ziel=(0.66, 0.635, 0.575))
        schiefer_tripo()
    fensterglas_scherben()
    holz()
    mosaik_scherben()
