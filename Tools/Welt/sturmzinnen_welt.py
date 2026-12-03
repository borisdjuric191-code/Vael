# Gelände der Sturmzinnen (Region III, Kopf der Urdrachin) für die offene Welt L_Vael, nach dem Zonenprofil
# Docs/Karte/sturmzinnen_zonen.svg (von Boris freigegeben am 13.11.2026: "Passt, bau los").
#
#   py Tools/Welt/sturmzinnen_welt.py
#
# numpy, kein Blender. Weltmeter wie überall: X Norden, Y Osten. Die Landschaft schließt östlich an die des Wurzelforsts an
# (dessen Ostrand Y 3767 m, dort endet der Kiefer aus dem Blockout auf ~36 m); ihre erste Spalte hat genau dessen Höhen.
# Schreibt nach Scripts/Data/Welt:
# - SZ_Hoehen.r16   1009 Punkte nach Norden x 1387 nach Osten, 2 m je Punkt, X läuft am schnellsten, Höhe = (Wert - 32768) / 128 m
# - SZ_Orte.json    Lager, Orte, Kampfflächen, Quellen, Wege (mit Bodenhöhe), Küste zum offenen Meer, Seilbrücke über die Lücke
# - SZ_Vorschau.png Schummerung zum Ansehen
#
# Wetter nach Verderbnis (Boris 13.11.2026): je höher, desto härter bis zum Blizzard, die Hörner immer eine Stufe kälter.
#
# Kopfform (03.12.2026): das Land folgt jetzt dem Zielumriss v9 der gemalten Karte (Scripts/Data/Welt/SZ_Zielumriss.json aus
# Tools/Welt/sturmzinnen_zielumriss.py, '#' und '+' sind Land): Schädel mit Nordhorn und Osthorn samt Inselkette, Maulspalt
# zwischen Ober- und Unterkiefer. Das Gitter reicht dafür bis 5674 m nach Norden (1387 x 1387). Die Südkante (Naht zum
# Eisenschlund, dessen Gelände die erste Reihe liest) bleibt bei den alten Höhen: SZ_Suedrand.r16, 61 Reihen ab X 2902 m.

import heapq
import json
import math
import os
import struct
import zlib

import numpy as np

HIER = os.path.dirname(os.path.abspath(__file__))
WELT = os.path.join(HIER, "..", "..", "Scripts", "Data", "Welt")
NX, NY = 1387, 1387
SCHRITT = 2.0
X0, Y0 = 2902.0, 3767.0          # m, Südwestecke (X0 auf dem Raster des Wurzelforsts: 2014 + 2k)
SEA = -12.0
KNIE, DECKE = 170.0, 246.0     # m: ab KNIE werden Gipfel weich gestaucht, nie über DECKE (r16-Grenze 256 m)
PNG_KOPF = bytes([137, 80, 78, 71, 13, 10, 26, 10])
WF_NX, WF_NY = 1261, 2017
rng = np.random.default_rng(1311)

X = (X0 + np.arange(NX) * SCHRITT)[:, None] * np.ones((1, NY))
Y = (Y0 + np.arange(NY) * SCHRITT)[None, :] * np.ones((NX, 1))

# ---------------------------------------------------------------- Inhalt des Zonenprofils (Weltmeter)
ZIEL = os.path.join(WELT, "SZ_Zielumriss.json")
SUEDRAND = os.path.join(WELT, "SZ_Suedrand.r16")
SUEDRAND_N = 61                  # Reihen (2 m) der alten Südkante, die stehen bleiben
AUGE = (3960.0, 4990.0)          # Mitte des Auges: der Seherturm auf dem Pupillenhügel
# Das Auge (Boris 03.12.2026): kein See, sondern der Grund der alten Akademie. Pupillenhügel mit dem Seherturm, ringsum ein
# Graben (die Feuchtigkeit des Auges), der durch die Tränenrinne zum Tränenkanal abfließt, außen der Kraterrand.
AUGE_R, RAND_R = 105.0, 150.0    # Graben außen (Wasserfläche), Kamm des Kraterrands
PUPILLE_R = 45.0                 # ebene Kuppe des Pupillenhügels (Turmfuß), fällt bis 65 m zum Graben ab
SEE_SPIEGEL = 24.0               # Wasserspiegel des Grabens
TURM_R = 8.5                     # Seherturm: halbe Kernbreite (16 m) + 0,5 m Sockel
# Maulspalt zwischen Ober- und Unterkiefer: Mittellinie von der Öffnung im Westen bis zum Maulwinkel, halbe Breite je Punkt
MAUL = [(3480, 3767, 60), (3495, 4100, 52), (3505, 4500, 45), (3530, 4800, 34), (3565, 4960, 18)]
MAUL_BOX = ((3300, 3767), (3800, 5150))       # darin gilt der Maulspalt statt der roten Flecken des Zielumrisses
HOERNER = [[(4380, 5300), (4750, 5480), (5100, 5590), (5520, 5820)],    # Nordhorn: lang, steigt zur Spitze an der Nordküste
           [(4280, 5680), (4520, 5900), (4610, 6150), (4630, 6400)]]    # Osthorn: kürzer, läuft in die Inselkette aus
GIPFEL = (4400.0, 5520.0)        # Sattel zwischen den Hörnern: Bossarena
HAUPTWEG = [(3810, 3767), (3820, 3900), (3790, 4060), (3720, 4230), (3690, 4380), (3690, 4500), (3700, 4660), (3700, 4800),
            (3740, 4900), (3820, 4960), (3850, 5100), (3960, 5160), (4080, 5140), (4180, 5180), (4270, 5260), (4330, 5360),
            (4370, 5450), (4400, 5520)]
NEBENWEGE = {
    "Zahnweg": [(3330, 5050), (3300, 4850), (3320, 4650), (3390, 4450), (3400, 4250)],
    "Blitzfeldweg": [(3740, 4900), (3640, 5040), (3480, 5080), (3330, 5050), (3200, 5080)],
    "Seherpfad": [(3820, 4960), (3980, 4800), (4150, 4700), (4250, 4680)],
    "Turmweg": [(3860, 5110), (3895, 5068), (3920, 5038), (3940, 5014)],     # vom Lager über den Damm zum Turmtor
    "Archivweg": [(3960, 5160), (3880, 5320), (3800, 5450)],
    "Nackenweg": [(3800, 5450), (3640, 5600), (3460, 5740), (3260, 5800), (3040, 5830), (2903, 5830)],
    "Eispfad": [(4330, 5360), (4560, 5420), (4800, 5500), (5000, 5560), (5180, 5640)],
    # Zum Osthorn liegt eine Meerenge zwischen Sattel und Horn: der Horstpfad endet am westlichen Brückenkopf, eine
    # Hängebrücke (HAENGEBRUECKE) führt hinüber, der Horststieg geht drüben zu den Horsten (04.12.2026).
    "Horstpfad": [(4400, 5520), (4330, 5700), (4360, 5830)],
    "Horststieg": [(4440, 5925), (4480, 6025)],
}
HAENGEBRUECKE = ((4360.0, 5830.0), (4440.0, 5925.0))
LAGER = {"Lückenwacht": (3820, 3960), "Kliffhütte": (3700, 4450), "Akademie am Auge": (3860, 5110), "Hornbiwak": (4270, 5250)}
ORTE = {
    "Zahnreihe": (3445, 4450), "Wetterwarte": (3760, 4760), "Blitzfeld": (3200, 5080), "Ordenswache": (4260, 4700),
    "Das Auge": AUGE, "Seherturm": AUGE, "Tränenkanal": (4060, 5105), "Archiv im Fels": (3790, 5460), "Sturmglocken": (3650, 5600),
    "Frostspat-Bruch": (3470, 5740), "Horngletscher": (4820, 5500), "Eisfeld": (5180, 5640), "Doppeluhu-Horste": (4480, 6025),
    "Gipfel": GIPFEL, "Zum Nackenstieg": (3000, 5830),
}
KAMPF = [(3700, 4120), (3700, 4300), (3330, 4560), (3330, 4840), (3690, 4620), (3720, 5010), (4120, 4840), (4080, 5260),
         (3580, 5520), (4400, 5150), (4560, 5420), (4950, 5550), (4465, 5980)]
QUELLEN = {
    "Wasser": [(3880, 3800), (3605, 4870), AUGE], "Luft": [(3860, 3880), (4240, 4600), (5000, 5560), (4490, 6030)],
    "Erde": [(3200, 4800), (3600, 5600), (4500, 5300)], "Feuer": [LAGER["Akademie am Auge"], LAGER["Hornbiwak"]],
}
NID_QUELLE = ORTE["Tränenkanal"]


def smooth(t):
    t = np.clip(t, 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def noise(scale, octaves, seed):
    g = np.random.default_rng(seed)
    out = np.zeros((NX, NY), np.float32)
    amp, total = 1.0, 0.0
    for o in range(octaves):
        cells = max(2, int(NX * SCHRITT / (scale / 2 ** o)) + 2)
        cy = max(2, int(NY * SCHRITT / (scale / 2 ** o)) + 2)
        grid = g.standard_normal((cells, cy)).astype(np.float32)
        xi = np.linspace(0, cells - 1.001, NX)
        yi = np.linspace(0, cy - 1.001, NY)
        x0, y0 = xi.astype(int), yi.astype(int)
        tx, ty = smooth(xi - x0)[:, None], smooth(yi - y0)[None, :]
        a = grid[x0][:, y0]
        b = grid[x0 + 1][:, y0]
        c = grid[x0][:, y0 + 1]
        d = grid[x0 + 1][:, y0 + 1]
        out += amp * ((a * (1 - tx) + b * tx) * (1 - ty) + (c * (1 - tx) + d * tx) * ty)
        total += amp
        amp *= 0.5
    return out / total


def inside(poly):
    res = np.zeros((NX, NY), bool)
    for (ax, ay), (bx, by) in zip(poly, poly[1:] + poly[:1]):
        cond = ((ay > Y) != (by > Y)) & (X < (bx - ax) * (Y - ay) / (by - ay + 1e-9) + ax)
        res ^= cond
    return res


def box_blur(a, r):
    r = int(r)
    if r < 1:
        return a
    k = 2 * r + 1
    c = np.cumsum(np.pad(a, ((r + 1, r), (0, 0)), mode="edge"), axis=0)
    a = (c[k:] - c[:-k]) / k
    c = np.cumsum(np.pad(a, ((0, 0), (r + 1, r)), mode="edge"), axis=1)
    return (c[:, k:] - c[:, :-k]) / k


def polyline_distance(points):
    d = np.full((NX, NY), 1e9, np.float32)
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        dx, dy = bx - ax, by - ay
        t = np.clip(((X - ax) * dx + (Y - ay) * dy) / max(dx * dx + dy * dy, 1e-6), 0, 1)
        d = np.minimum(d, np.hypot(X - ax - t * dx, Y - ay - t * dy))
    return d


def bump(cx, cy, r):
    return np.exp(-(np.hypot(X - cx, Y - cy) / r) ** 2)


def wf_ostrand():
    """Höhen der letzten Spalte des Wurzelforsts (Y 3767 m) für die ersten Spalten hier"""
    raw = np.fromfile(os.path.join(WELT, "WF_Welt_Hoehen.r16"), dtype="<u2")
    h = ((raw.astype(np.float32) - 32768.0) / 128.0).reshape(WF_NY, WF_NX).T
    rand = h[:, -1]                                   # nach X (Norden), ab 2014 m in 2-m-Schritten
    xs = 2014.0 + np.arange(WF_NX) * 2.0
    return np.interp(X0 + np.arange(NX) * SCHRITT, xs, rand, left=SEA, right=SEA)


def maul_abstand():
    """Abstand zur Mittellinie des Maulspalts und die halbe Breite dort"""
    d = np.full((NX, NY), 1e9, np.float32)
    breite = np.zeros((NX, NY), np.float32)
    for (ax, ay, aw), (bx, by, bw) in zip(MAUL, MAUL[1:]):
        dx, dy = bx - ax, by - ay
        t = np.clip(((X - ax) * dx + (Y - ay) * dy) / (dx * dx + dy * dy), 0, 1)
        e = np.hypot(X - ax - t * dx, Y - ay - t * dy)
        naeher = e < d
        d = np.where(naeher, e, d)
        breite = np.where(naeher, aw + (bw - aw) * t, breite)
    # nach Westen offen: vor dem ersten Punkt geht der Spalt gerade weiter
    return d, breite


def ziel_land(maul):
    """Land nach dem Zielumriss: '#' und '+'; kleine Flecken (Schrift, Schraffur der Karte) fallen weg"""
    z = json.load(open(ZIEL, encoding="utf-8"))
    rows = z["rows"]
    hgt, wid = len(rows), len(rows[0])
    zeichen = np.array([list(r) for r in rows])
    land_px = (zeichen == "#") | (zeichen == "+")
    # Kartenpixel der Maul-Box: die roten Flecken dort sind Reste des heutigen Geländes, der Spalt kommt aus MAUL
    w, size = z["map_px"], z["world_size_cm"]

    def to_map(x, y):
        px = (x * 100 - z["world_min_cm"][0]) / size * w - 0.5
        py = (y * 100 - z["world_min_cm"][1]) / size * w - 0.5
        return py - z["col0"], w - 1 - px - z["row0"]
    (bx0, by0), (bx1, by1) = MAUL_BOX
    c_a, r_a = to_map(bx1, by0)
    c_b, r_b = to_map(bx0, by1)
    r0, r1, c0, c1 = int(min(r_a, r_b)), int(max(r_a, r_b)) + 1, int(min(c_a, c_b)), int(max(c_a, c_b)) + 1
    land_px[r0:r1, c0:c1] |= zeichen[r0:r1, c0:c1] == "x"
    # kleine Flecken entfernen (unter 60 Pixel ~ 2900 m²), Land wie Meer
    for wert in (True, False):
        gesehen = np.zeros_like(land_px)
        for r in range(hgt):
            for c in range(wid):
                if gesehen[r, c] or land_px[r, c] != wert:
                    continue
                stapel, teil = [(r, c)], []
                gesehen[r, c] = True
                while stapel:
                    a, b = stapel.pop()
                    teil.append((a, b))
                    for da, db in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                        p, q = a + da, b + db
                        if 0 <= p < hgt and 0 <= q < wid and not gesehen[p, q] and land_px[p, q] == wert:
                            gesehen[p, q] = True
                            stapel.append((p, q))
                if len(teil) < 60:
                    for a, b in teil:
                        land_px[a, b] = not wert
    # auf das Gitter, bilinear (weiche Kante statt Pixeltreppe)
    cc, rr = to_map(X, Y)
    c0f, r0f = np.clip(np.floor(cc).astype(int), 0, wid - 2), np.clip(np.floor(rr).astype(int), 0, hgt - 2)
    tc, tr = np.clip(cc - c0f, 0, 1), np.clip(rr - r0f, 0, 1)
    f = land_px.astype(np.float32)
    land = (f[r0f, c0f] * (1 - tc) * (1 - tr) + f[r0f, c0f + 1] * tc * (1 - tr)
            + f[r0f + 1, c0f] * (1 - tc) * tr + f[r0f + 1, c0f + 1] * tc * tr)
    # der Maulspalt: Meer, an der Öffnung im Westen ganz offen
    d, breite = maul
    spalt = smooth(1.0 - (d - breite) / 12.0)
    (bx0, by0), (bx1, by1) = MAUL_BOX
    land = np.where((X > bx0) & (X < bx1) & (Y < by1), np.minimum(land, 1.0 - spalt), land)
    return land


def main():
    maul = maul_abstand()
    land = ziel_land(maul)
    # die Küste nicht als glatte Kurve: etwas Rauschen auf der Kante
    land_f = box_blur(land, 8) + noise(90, 3, 7) * 0.18
    coast = smooth((land_f - 0.35) / 0.3)

    h = 22.0 + noise(500, 4, 1) * 8.0 + noise(80, 3, 2) * 2.0
    # 1 Lücke: niedrig, Gischt
    h -= 8.0 * bump(3820, 3950, 300)
    # 2 Kiefer: beide Lippen des Maulspalts sind Hochufer (oben die Kieferklippen, unten die Zahnreihe), der Spalt fällt steil
    d, breite = maul
    lippe = smooth(1.0 - (d - breite) / 160.0) * (X < 3900.0) * (Y < 5150.0)
    h += 20.0 * lippe + 6.0 * smooth((3450.0 - X) / 200.0)
    # 3 Auge: Kraterrand, Graben, Pupillenhügel mit dem Turmfuß, Tränenrinne zum Tränenkanal
    r = np.hypot(X - AUGE[0], Y - AUGE[1])
    h += 26.0 * np.exp(-((r - RAND_R) / 40.0) ** 2) * (0.85 + 0.15 * noise(60, 2, 3))
    boden = SEE_SPIEGEL - 4.0
    innen = boden + 14.0 * smooth((65.0 - r) / (65.0 - PUPILLE_R))           # Kuppe auf Spiegel + 10 m
    k = smooth((r - (AUGE_R - 5.0)) / 35.0)
    h = np.where(r < AUGE_R + 30.0, innen * (1.0 - k) + h * k, h)
    tx, ty = ORTE["Tränenkanal"]
    rinne = polyline_distance([(AUGE[0] + (tx - AUGE[0]) * 0.55, AUGE[1] + (ty - AUGE[1]) * 0.55), (tx, ty)])
    h = np.where(rinne < 5.0, np.minimum(h, SEE_SPIEGEL - 3.0), h)
    ufer = smooth(1.0 - (rinne - 5.0) / 10.0) * (rinne >= 5.0)
    h = np.where(ufer > 0, np.maximum(h, (SEE_SPIEGEL + 1.5) * ufer + h * (1 - ufer)), h)
    # 4 Hörner: der Nordosten steigt, zwei Hornkämme mit Gipfeln, ein Sattel dazwischen
    nordost = smooth((X - 4100.0) / 450.0) * smooth((Y - 4900.0) / 500.0)
    h += 70.0 * nordost
    for kamm in HOERNER:
        d = polyline_distance(kamm)
        (ax, ay), (bx, by) = kamm[0], kamm[-1]
        t = np.clip(((X - ax) * (bx - ax) + (Y - ay) * (by - ay)) / ((bx - ax) ** 2 + (by - ay) ** 2), 0, 1)
        h += (85.0 + 120.0 * t) * np.exp(-(d / (95.0 - 30.0 * t)) ** 2) * (0.85 + 0.15 * noise(120, 3, 4))
    h += 40.0 * bump(GIPFEL[0], GIPFEL[1], 160)
    # Das r16 reicht nur bis 256 m: darüber wurde früher hart abgeschnitten (flache Tafeln mit Steilwänden, 04.12.2026).
    # Jetzt laufen die Gipfel weich gegen DECKE aus und bleiben spitz.
    h = np.where(h > KNIE, KNIE + (DECKE - KNIE) * np.tanh((h - KNIE) / (DECKE - KNIE)), h)

    # Küste: zum Meer hin
    h = h * coast + SEA * (1.0 - coast)

    # Seam: die ersten 150 m gehen von den Höhen des Kiefers aus dem Wurzelforst aus
    rand = wf_ostrand()[:, None]
    s = smooth((Y - Y0) / 150.0)
    h = rand * (1.0 - s) + h * s
    h[:, 0] = rand[:, 0]

    # Südkante: die Naht zum Eisenschlund (liest Reihe 0) bleibt bei den alten Höhen, weich übergeblendet
    alt = ((np.fromfile(SUEDRAND, dtype="<u2").astype(np.float32) - 32768.0) / 128.0).reshape(NY, SUEDRAND_N).T
    s = smooth((X[:SUEDRAND_N] - X0) / ((SUEDRAND_N - 1) * SCHRITT))
    h[:SUEDRAND_N] = alt * (1.0 - s) + h[:SUEDRAND_N] * s

    # Wege: ein gleichmäßig steigendes Band (höchstens 22 % Steigung), 8 m eben, 18 m Übergang
    def weg_profil(points, start_h=None):
        pts = []
        for (ax, ay), (bx, by) in zip(points, points[1:]):
            n = max(1, int(math.hypot(bx - ax, by - ay) / 4.0))
            pts += [(ax + (bx - ax) * k / n, ay + (by - ay) * k / n) for k in range(n)]
        pts.append(points[-1])
        hs = []
        for x, y in pts:
            ix = int(np.clip((x - X0) / SCHRITT, 0, NX - 1))
            iy = int(np.clip((y - Y0) / SCHRITT, 0, NY - 1))
            hs.append(float(box_blur(h[max(0, ix - 6):ix + 7, max(0, iy - 6):iy + 7], 0).mean()) if True else 0.0)
        hs = np.array(hs)
        if start_h is not None:
            hs[0] = start_h
        for _ in range(40):
            hs[1:-1] = (hs[:-2] + hs[1:-1] * 2 + hs[2:]) / 4.0
        for i in range(1, len(hs)):                          # Steigung begrenzen (4 m Abstand)
            hs[i] = np.clip(hs[i], hs[i - 1] - 0.88, hs[i - 1] + 0.88)
        return pts, hs

    # Wege suchen sich ihren Weg am Hang (04.12.2026): zwischen den festen Punkten eine Kostensuche auf 8 m, die steile
    # Stücke meidet. So laufen Eispfad und Horstpfad in Serpentinen die Flanke hinauf, statt Gräben in die Kämme zu schneiden.
    grob = box_blur(h, 3)[::4, ::4]
    GN, GM = grob.shape
    ZUEGE = [(dx, dy) for dx in range(-2, 3) for dy in range(-2, 3) if (dx, dy) != (0, 0) and math.gcd(abs(dx), abs(dy)) == 1]

    def suche(a, b):
        sa = (int(round((a[0] - X0) / 8.0)), int(round((a[1] - Y0) / 8.0)))
        sb = (int(round((b[0] - X0) / 8.0)), int(round((b[1] - Y0) / 8.0)))
        sa = (min(max(sa[0], 0), GN - 1), min(max(sa[1], 0), GM - 1))
        sb = (min(max(sb[0], 0), GN - 1), min(max(sb[1], 0), GM - 1))
        kosten = {sa: 0.0}
        her = {}
        offen = [(0.0, sa)]
        while offen:
            _, c = heapq.heappop(offen)
            if c == sb:
                break
            for dx, dy in ZUEGE:
                n = (c[0] + dx, c[1] + dy)
                if not (0 <= n[0] < GN and 0 <= n[1] < GM):
                    continue
                lang = 8.0 * math.hypot(dx, dy)
                steil = abs(float(grob[n] - grob[c])) / lang
                k = lang * (1.0 + 60.0 * max(0.0, steil - 0.14) ** 1.5 * 10.0 + (400.0 if grob[n] < 1.0 else 0.0))
                neu = kosten[c] + k
                if neu < kosten.get(n, 1e18):
                    kosten[n] = neu
                    her[n] = c
                    heapq.heappush(offen, (neu + 8.0 * math.hypot(n[0] - sb[0], n[1] - sb[1]), n))
        weg = [sb]
        while weg[-1] != sa and weg[-1] in her:
            weg.append(her[weg[-1]])
        weg.reverse()
        return [(X0 + i * 8.0, Y0 + j * 8.0) for i, j in weg]

    def routen(punkte):
        aus = [tuple(punkte[0])]
        for a, b in zip(punkte, punkte[1:]):
            aus += suche(a, b)[1:-1] + [tuple(b)]
        for _ in range(3):                                   # Ecken rund (Chaikin), Endpunkte bleiben
            neu = [aus[0]]
            for (ax, ay), (bx, by) in zip(aus, aus[1:]):
                neu += [(0.75 * ax + 0.25 * bx, 0.75 * ay + 0.25 * by), (0.25 * ax + 0.75 * bx, 0.25 * ay + 0.75 * by)]
            neu.append(aus[-1])
            aus = neu
        return aus[::2] + [aus[-1]]

    GEROUTET = ("Hauptweg", "Eispfad", "Horstpfad", "Horststieg", "Archivweg", "Nackenweg", "Seherpfad", "Zahnweg", "Blitzfeldweg")
    alle_wege = [(n, routen(p) if n in GEROUTET else p) for n, p in [("Hauptweg", HAUPTWEG)] + list(NEBENWEGE.items())]
    gewicht = np.zeros((NX, NY), np.float32)
    ziel = np.zeros((NX, NY), np.float32)
    wege_aus = []
    for name, punkte in alle_wege:
        pts, hs = weg_profil(punkte, float(rand[int((punkte[0][0] - X0) / SCHRITT), 0]) if name == "Hauptweg" else None)
        if name == "Turmweg":                                # Damm über den Graben: immer über dem Wasser
            hs = np.maximum(hs, SEE_SPIEGEL + 1.5)
        gelaende = np.array([h[int(np.clip((x - X0) / SCHRITT, 0, NX - 1)), int(np.clip((y - Y0) / SCHRITT, 0, NY - 1))] for x, y in pts])
        schnitt = gelaende - hs
        i = int(np.argmax(np.abs(schnitt)))
        print("Weg {:12s} tiefster Ein-/Aufschnitt {:6.1f} m bei {:.0f}/{:.0f}".format(name, schnitt[i], pts[i][0], pts[i][1]))
        breite = 4.0 if name == "Hauptweg" else 2.5
        for (x, y), z in zip(pts[::2], hs[::2]):
            ix0, ix1 = int(max(0, (x - 30 - X0) / SCHRITT)), int(min(NX, (x + 30 - X0) / SCHRITT + 1))
            iy0, iy1 = int(max(0, (y - 30 - Y0) / SCHRITT)), int(min(NY, (y + 30 - Y0) / SCHRITT + 1))
            d = np.hypot(X[ix0:ix1, iy0:iy1] - x, Y[ix0:ix1, iy0:iy1] - y)
            w = smooth(1.0 - (d - breite) / 18.0)
            neu = w > gewicht[ix0:ix1, iy0:iy1]
            gewicht[ix0:ix1, iy0:iy1] = np.where(neu, w, gewicht[ix0:ix1, iy0:iy1])
            ziel[ix0:ix1, iy0:iy1] = np.where(neu, z, ziel[ix0:ix1, iy0:iy1])
        wege_aus.append({"name": name, "kind": "haupt" if name == "Hauptweg" else "neben",
                         "points": [[round(x, 1), round(y, 1), round(float(z), 2)] for (x, y), z in zip(pts[::5], hs[::5])]})
    h = h * (1.0 - gewicht) + ziel * gewicht

    # Ebene Flächen: Kampfflächen 40 m, Lager 36 m, Gipfelarena 50 m
    def eben(px, py, radius):
        nonlocal h
        ix = int(np.clip((px - X0) / SCHRITT, 0, NX - 1))
        iy = int(np.clip((py - Y0) / SCHRITT, 0, NY - 1))
        level = float(h[ix, iy])
        d = np.hypot(X - px, Y - py)
        k = smooth(1.0 - (d - radius) / 14.0)
        h = h * (1.0 - k) + level * k
    for p in KAMPF:
        eben(*p, 20.0)
    for p in LAGER.values():
        eben(*p, 18.0)
    eben(*GIPFEL, 25.0)
    for p in HAENGEBRUECKE:
        eben(*p, 7.0)
    # Die Pupillenkuppe bleibt eben (Turm, Vorhof, Kreuzgang); der Turmweg endet an ihrer Kante, Treppen führen hinauf
    r_auge = np.hypot(X - AUGE[0], Y - AUGE[1])
    k = smooth((PUPILLE_R + 2.0 - r_auge) / 3.0)
    h = h * (1.0 - k) + (SEE_SPIEGEL + 10.0) * k
    h[:, 0] = rand[:, 0]
    h[0, :] = alt[0]

    raw = np.clip(32768.0 + h.T * 128.0, 0, 65535).astype("<u2")       # X läuft am schnellsten
    raw.tofile(os.path.join(WELT, "SZ_Hoehen.r16"))

    def boden(x, y):
        ix = int(np.clip(round((x - X0) / SCHRITT), 0, NX - 1))
        iy = int(np.clip(round((y - Y0) / SCHRITT), 0, NY - 1))
        return round(float(h[ix, iy]), 2)

    def ort(p):
        return {"x": float(p[0]), "y": float(p[1]), "z": boden(*p)}

    # Küste zum offenen Meer (Wände ab 2,5 m Tiefe, wie im Wurzelforst): Rand der Meeresfläche, vom Kartenrand aus gefüllt
    raster = 3
    tief = h[::raster, ::raster] <= -2.5
    na, nb = tief.shape
    meer = np.zeros_like(tief)
    offen = [(a, b) for a in range(na) for b in (nb - 1,)] + [(a, b) for a in (0, na - 1) for b in range(nb)]
    while offen:
        a, b = offen.pop()
        if not (0 <= a < na and 0 <= b < nb) or meer[a, b] or not tief[a, b]:
            continue
        meer[a, b] = True
        offen += [(a + 1, b), (a - 1, b), (a, b + 1), (a, b - 1)]
    kanten = []
    for a in range(na):
        for b in range(nb):
            if not meer[a, b]:
                continue
            for da, db in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                c, d = a + da, b + db
                if 0 <= c < na and 0 <= d < nb and not meer[c, d]:
                    mx = X0 + (a + c) * raster * SCHRITT / 2
                    my = Y0 + (b + d) * raster * SCHRITT / 2
                    q = raster * SCHRITT / 2
                    kanten.append(((round(mx - q * abs(db), 1), round(my - q * abs(da), 1)), (round(mx + q * abs(db), 1), round(my + q * abs(da), 1))))
    nachbarn = {}
    for p, q in kanten:
        nachbarn.setdefault(p, []).append(q)
        nachbarn.setdefault(q, []).append(p)
    benutzt, linien = set(), []
    for start in list(nachbarn):
        for weiter in nachbarn[start]:
            if (start, weiter) in benutzt:
                continue
            linie, p, q = [start], start, weiter
            while True:
                benutzt.add((p, q)); benutzt.add((q, p))
                linie.append(q)
                nxt = [r for r in nachbarn[q] if (q, r) not in benutzt]
                if not nxt or q == start:
                    break
                p, q = q, nxt[0]
            linien.append(linie)

    def vereinfache(pkt, tol=8.0):
        if len(pkt) < 3:
            return pkt
        (ax, ay), (bx, by) = pkt[0], pkt[-1]
        lang = max(math.hypot(bx - ax, by - ay), 1e-6)
        dist = [abs((bx - ax) * (ay - py) - (ax - px) * (by - ay)) / lang if lang > 1e-5 else math.hypot(px - ax, py - ay) for px, py in pkt[1:-1]]
        i = int(np.argmax(dist)) + 1
        if dist[i - 1] <= tol:
            return [pkt[0], pkt[-1]]
        return vereinfache(pkt[:i + 1], tol)[:-1] + vereinfache(pkt[i:], tol)
    import sys
    sys.setrecursionlimit(20000)
    kueste = [[{"x": x, "y": y, "z": boden(x, y)} for x, y in vereinfache(l)] for l in linien if len(l) > 3]

    out = {
        "info": "Sturmzinnen in L_Vael (Tools/Welt/sturmzinnen_welt.py): Weltmeter, X Norden, Y Osten, Z Boden. Landschaft ab {} / {} m, {} x {} Punkte, 2 m".format(X0, Y0, NX, NY),
        "landschaft": {"ursprung_m": [X0, Y0], "punkte": [NX, NY], "schritt_m": SCHRITT},
        "lager": {k: ort(v) for k, v in LAGER.items()},
        "orte": {k: ort(v) for k, v in ORTE.items()},
        "kampf": [ort(p) for p in KAMPF],
        "quellen": {k: [ort(p) for p in v] for k, v in QUELLEN.items()},
        "nid_quelle": ort(NID_QUELLE),
        "auge": {"x": AUGE[0], "y": AUGE[1], "radius": AUGE_R, "spiegel": SEE_SPIEGEL, "pupille": PUPILLE_R, "turm_radius": TURM_R,
                 "rinne": [[AUGE[0] + (ORTE["Tränenkanal"][0] - AUGE[0]) * 0.55, AUGE[1] + (ORTE["Tränenkanal"][1] - AUGE[1]) * 0.55],
                           list(ORTE["Tränenkanal"])]},
        "hoerner": [[ort(p) for p in kamm] for kamm in HOERNER],
        "maul": [{"x": float(x), "y": float(y), "halbe_breite": float(w)} for x, y, w in MAUL],
        "wege": wege_aus,
        "kueste": kueste,
        "bruecke": {"von": {"x": 3800.0, "y": 2622.0}, "nach": {"x": 3805.0, "y": 2858.0}},
        "haengebruecke": {"von": {"x": HAENGEBRUECKE[0][0], "y": HAENGEBRUECKE[0][1], "z": boden(*HAENGEBRUECKE[0])},
                          "nach": {"x": HAENGEBRUECKE[1][0], "y": HAENGEBRUECKE[1][1], "z": boden(*HAENGEBRUECKE[1])}},  # on top of the jaw edge: at 2842 the deck ended 22 m below it (walk test 2026-11-24)
    }
    json.dump(out, open(os.path.join(WELT, "SZ_Orte.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)

    # Vorschau: Schummerung, Wasser blau, Schnee über 110 m
    gx, gy = np.gradient(h)
    licht = np.clip(0.75 - (gx * 0.6 + gy * 0.4) * 0.35, 0.3, 1.15)
    farbe = np.stack([0.42 + h * 0 , 0.44 + h * 0, 0.40 + h * 0], -1)
    schnee = smooth((h - 90.0) / 50.0)[..., None]
    farbe = farbe * (1 - schnee) + np.array([0.92, 0.95, 1.0]) * schnee
    farbe = farbe * licht[..., None]
    wasser = (h < 0.3) | (np.hypot(X - AUGE[0], Y - AUGE[1]) < AUGE_R + 60.0) & (h < SEE_SPIEGEL)
    farbe[wasser] = [0.16, 0.26, 0.34]
    weg = gewicht > 0.6
    farbe[weg] = farbe[weg] * 0.5 + np.array([0.85, 0.78, 0.6]) * 0.5
    voll = (np.clip(farbe, 0, 1) * 255).astype(np.uint8)[::-1, :, :]                   # Norden oben, Osten rechts, 2 m je Pixel
    bild = voll[::2, ::2]                                                                 # Vorschau: halbe Größe
    hgt, wid = bild.shape[:2]
    rohdaten = b"".join(b"\x00" + bild[i].tobytes() for i in range(hgt))

    def chunk(art, daten):
        return struct.pack(">I", len(daten)) + art + daten + struct.pack(">I", zlib.crc32(art + daten) & 0xFFFFFFFF)
    # Kartenbild für die Weltkarte (Tools/Welt/vael_karte.py): volle Auflösung, Zeile 0 = Norden
    vh, vw = voll.shape[:2]
    voll_roh = b"".join(bytes(1) + voll[i].tobytes() for i in range(vh))
    with open(os.path.join(WELT, "SZ_Karte.png"), "wb") as f:
        f.write(PNG_KOPF + chunk(b"IHDR", struct.pack(">IIBBBBB", vw, vh, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(voll_roh, 6)) + chunk(b"IEND", b""))
    with open(os.path.join(WELT, "SZ_Vorschau.png"), "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", wid, hgt, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rohdaten, 6)) + chunk(b"IEND", b""))

    # Wegemaske für den Boden (R = Weg, 0..255), ein Pixel je Punkt: Bild x = Welt X (Norden), Bild y = Welt Y (Osten)
    maske = (np.clip(gewicht, 0, 1) * 255).astype(np.uint8).T                         # Zeilen = Y
    roh = b"".join(b"\x00" + maske[i].tobytes() for i in range(maske.shape[0]))
    with open(os.path.join(WELT, "T_SZ_Wege.png"), "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", maske.shape[1], maske.shape[0], 8, 0, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(roh, 6)) + chunk(b"IEND", b""))

    print("[sturmzinnen_welt] Höhen {:.0f} bis {:.0f} m; Gipfel {:.0f} m; Lager {}; Küste {} Linien, {} Wände".format(
        h.min(), h.max(), boden(*GIPFEL), {k: v["z"] for k, v in out["lager"].items()}, len(kueste), sum(len(l) - 1 for l in kueste)))
    steil = []
    for w in wege_aus:
        p = w["points"]
        for a, b in zip(p, p[1:]):
            d = math.hypot(b[0] - a[0], b[1] - a[1])
            if d > 6.0:
                steil.append((abs(b[2] - a[2]) / d, w["name"], a[0], a[1]))
    print("[sturmzinnen_welt] steilste Wegstelle {:.0f} % ({} bei {:.0f}/{:.0f})".format(max(steil)[0] * 100, *max(steil)[1:]))


main()
