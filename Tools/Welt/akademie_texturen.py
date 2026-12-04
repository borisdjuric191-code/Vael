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
OUT = sys.argv[1] if len(sys.argv) > 1 and sys.argv[1] != "eigen" else "C:/Projekte/Vael_Quellen/Akademie/texturen"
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
    pts = r.uniform(0, N, (260, 2))
    pts = np.concatenate([pts + np.array([dy, dx]) for dy in (-N, 0, N) for dx in (-N, 0, N)])   # kachelbar
    y, x = np.mgrid[0:N, 0:N].astype(float)
    best = np.full((N, N), 1e9)
    second = np.full((N, N), 1e9)
    idx = np.zeros((N, N), np.int32)
    for i, (py, px_) in enumerate(pts):
        dd = (y - py) ** 2 + (x - px_) ** 2
        closer = dd < best
        second = np.where(closer, best, np.minimum(second, dd))
        idx = np.where(closer, i % 260, idx)
        best = np.minimum(best, dd)
    gap = np.sqrt(second) - np.sqrt(best)
    palette = np.array([[0.10, 0.28, 0.75], [0.06, 0.14, 0.50], [0.22, 0.48, 0.90], [0.85, 0.62, 0.18],
                        [0.95, 0.75, 0.30], [0.70, 0.10, 0.08], [0.55, 0.70, 0.95], [0.12, 0.35, 0.62]])
    weights = np.array([0.22, 0.16, 0.14, 0.14, 0.10, 0.06, 0.10, 0.08])
    col = palette[r.choice(len(palette), 260, p=weights)][idx]
    col = col * (0.75 + 0.25 * tile_noise(18, 3, 78))[:, :, None]
    lead = np.clip(1 - (gap - 2.0) / 1.5, 0, 1)
    alb = col * (1 - lead[:, :, None]) + 0.03 * lead[:, :, None]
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
    """Fischschuppen wie bisher verlegt, aber jede Schuppe ist eine echte Tripo-Schuppe vom Turmhelm (Helligkeit, Flecken,
    Kantenbruch). Die Farbe bleibt im Material (MI_GA_Dach), die Textur trägt nur die Helligkeit."""
    from scipy import ndimage as ndi
    lib = bibliothek("schuppen", rand=0.18)
    G = 48
    stack = []
    for l in lib:
        lum = l["rgb"] @ np.array([0.3, 0.59, 0.11])
        lum = lum / max(lum[l["m"]].mean(), 1e-3)
        stack.append(_resize(np.clip(lum * 0.5, 0, 1), G, G) * 2)
    stack = np.array(stack)
    px = N / 2.0
    rows = 10
    rh = N / rows
    w = 0.2 * px
    y, x = np.mgrid[0:N, 0:N].astype(float)
    h = np.zeros((N, N))
    alb = np.full((N, N), 0.28)
    r = np.random.default_rng(5)
    tone_tab = r.uniform(0.75, 1.0, 100000)
    missing_tab = r.random(100000) < 0.035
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
        rim = np.clip((bottom - ly) * 12, 0, 1) * np.clip((1 - np.abs(cx)) * 10, 0, 1)
        hh = 0.3 + 0.7 * ly * rim + 0.15 * (echt - 1)
        h = np.where(inside, hh, h)
        alb = np.where(inside, 0.62 * tone_tab[idx] * np.clip(echt, 0.6, 1.3) * (0.85 + 0.15 * rim), alb)
    save("T_GA_Schiefer", np.dstack([alb, alb, alb]), h, 6.0)



if __name__ == "__main__":
    if "eigen" in sys.argv:          # die alten, selbst erzeugten Steine
        quader()
        schiefer()
        platten()
    else:
        quader_tripo()
        schiefer_tripo()
        platten_tripo()
    holz()
    mosaik()
