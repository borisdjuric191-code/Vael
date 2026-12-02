"""
Vael – Zeichen der Zauber (Wetterrufe, Mnemoth-Stoßzähne)
==========================================================

Zeichnet Vaels eigene Zauberzeichen:
  * T_Vael_Zeichen.png: Atlas 4 x 4 (512 x 512). Die Zeichen steigen beim Wetterruf aus Mund und Händen zur Wolke
    (Boris 2026-11-02).
  * T_Mnemoth_Zahnzeichen.png: ein Band aus denselben 16 Zeichen (2 Reihen zu 8, 1024 x 256, waagrecht kachelbar)
    für die Stoßzähne des Mnemoth. Er merkt sich die Zauber, die er sieht, und ritzt genau diese Zeichen ein.

Kanäle (RGBA): R = Strich, G = weicher Schein darum, A = beides.

SYMBOLREGEL (Boris 2026-12-02, siehe Docs/Zeichen_Regeln.md)
--------------------------------------------------------------
Die alten Zeichen waren gerade Stämme mit gespiegelten Ästen. Dabei kamen Formen heraus, die echten Runen gleichen:
Algiz („Lebensrune“), die umgedrehte Algiz („Todesrune“) und ein Hagal-Stern. Einige davon nutzen Neonazis. Darum gilt:
Vaels Zeichen sind GESCHWUNGEN, nicht geritzt-eckig wie Runen. Jedes Zeichen ist
  1. ein gebogener Hauptstrich (nur eine Krümmungsrichtung, kein S, keine Ecke), der sich an einem Ende einrollt,
  2. dazu höchstens ein Nebenbogen, der den Hauptstrich NICHT berührt,
  3. und genau ein Punkt (zwei lesen sich wie Augen oder ein Umlaut), außen an der Schulter des Bogens (innen wirken sie wie ein Gesicht, am Strichende wie
     ein Fragezeichen, unter dem Bauch eines liegenden Bogens wie das arabische ب).
Gerade Striche gibt es nicht: jeder gerade Ast oder Dorn bildete in den Versuchen mit dem Bogen wieder eine Gabel
(Y, ᛉ). Kein Strich kreuzt einen anderen (kein Kreuz, kein Stern, kein Haken-Kreuz). Ein Prüfer verwirft jedes Zeichen, das
  * spiegelsymmetrisch ist (fast alle Runen sind es: Algiz, Tiwaz, Othala, Hagal …),
  * drehsymmetrisch ist (Hakenkreuz, Triskele, Sonnenrad, Schwarze Sonne),
  * Striche kreuzen oder sich berühren lässt,
  * einen Punkt ans offene Strichende (?) oder unter den Bauch des Bogens (ب) setzt.
Neue Zeichen danach immer noch mit dem Auge prüfen: main schreibt dazu zeichen_vorschau.png (nummeriert) in den
Zielordner.

Aufruf:
  blender -b -P vael_zeichen.py -- <Zielordner>
  python vael_zeichen.py <Zielordner>           (ohne Blender, braucht numpy und Pillow)
"""
import math
import os
import sys

import numpy as np

CELL = 128
CELLS = 4
SEED = 41
WIDTH = 0.028      # halbe Strichbreite (Anteil der Zelle)
STEP = 0.012       # Schrittweite der Schildkröte


def segment(x, y, ax, ay, bx, by):
    px, py = x - ax, y - ay
    dx, dy = bx - ax, by - ay
    t = np.clip((px * dx + py * dy) / (dx * dx + dy * dy + 1e-9), 0, 1)
    return np.hypot(px - dx * t, py - dy * t)


def blur(a, r):
    for _ in range(2):
        for axis in (0, 1):
            a = sum(np.roll(a, k, axis) for k in range(-r, r + 1)) / (2 * r + 1)
    return a


def turtle(start, heading, length, curvature):
    """Ein Strich als Punktfolge: läuft von start in Richtung heading, curvature(s) gibt die Krümmung nach s"""
    points = [np.array(start, np.float64)]
    steps = max(2, int(length / STEP))
    for i in range(steps):
        heading += curvature(i / steps) * STEP
        points.append(points[-1] + STEP * np.array([math.cos(heading), math.sin(heading)]))
    return np.array(points), heading


def build(rng):
    """Die Teile eines Zeichens: Liste von (Art, Punkte). Art: 'haupt', 'bogen', 'punkt'"""
    turn = rng.choice([-1.0, 1.0])
    parts = []
    # 1. Hauptstrich: ein ruhiger Bogen, der am Ende immer enger wird und sich einrollt
    bend = rng.uniform(2.2, 4.0)
    curl_from = rng.uniform(0.5, 0.62)
    curl = rng.uniform(15.0, 20.0)
    main, _ = turtle((0.0, 0.0), rng.uniform(0, 2 * math.pi), rng.uniform(1.0, 1.25),
                     lambda s: turn * (bend if s < curl_from else bend + (curl - bend) * ((s - curl_from) / (1 - curl_from)) ** 1.5))
    parts.append(("haupt", main))
    # 2. Nebenbogen: kurz, gleich gekrümmt, frei neben dem Hauptstrich
    if rng.random() < 0.65:
        a = rng.integers(int(len(main) * 0.1), int(len(main) * 0.5))
        tangent = main[a + 1] - main[a]
        normal = np.array([-tangent[1], tangent[0]]) / (np.hypot(*tangent) + 1e-9)
        side = rng.choice([-1.0, 1.0])
        start = main[a] + normal * side * rng.uniform(0.09, 0.14)
        arc, _ = turtle(start, math.atan2(tangent[1], tangent[0]), rng.uniform(0.22, 0.36), lambda s, k=turn * rng.uniform(3.0, 6.0): k)
        parts.append(("bogen", arc))
    # 3. Punkt: genau einer (zwei wirken wie Augen oder Umlaut), immer außen am Bogen (innen in der Mulde lesen sie sich wie ein Gesicht oder wie
    #    arabische Buchstaben mit Punkt), an der Schulter des Bogens (am offenen Ende gäbe es ein Fragezeichen)
    for _ in range(1):
        a = rng.integers(int(len(main) * 0.28), int(len(main) * 0.5))
        tangent = main[a + 1] - main[a]
        normal = np.array([-tangent[1], tangent[0]]) / (np.hypot(*tangent) + 1e-9)
        parts.append(("punkt", np.array([main[a] - normal * turn * rng.uniform(0.11, 0.16)])))
    return parts


def fit(parts):
    """Schiebt und skaliert das Zeichen in die Zelle (Rand 14 %)"""
    every = np.concatenate([p for _, p in parts])
    lo, hi = every.min(0), every.max(0)
    scale = 0.72 / max(hi - lo)
    middle = (lo + hi) / 2
    return [(kind, (p - middle) * scale + 0.5) for kind, p in parts]


def distance(parts, x, y, kinds=None):
    d = np.full(x.shape, 1e3, np.float32)
    for kind, p in parts:
        if kinds is not None and kind not in kinds:
            continue
        if kind == "punkt":
            d = np.minimum(d, np.hypot(x - p[0, 0], y - p[0, 1]) - 0.022)
            continue
        for (ax, ay), (bx, by) in zip(p[:-1], p[1:]):
            d = np.minimum(d, segment(x, y, ax, ay, bx, by))
    return d


def grid():
    y, x = np.mgrid[0:CELL, 0:CELL].astype(np.float32)
    return (x + 0.5) / CELL, (y + 0.5) / CELL


def stroke_of(d):
    return np.clip(1.0 - (d - WIDTH) * CELL / 1.5, 0, 1)


def similar(a, b):
    """Überdeckung zweier Strichmasken (0..1)"""
    both = np.logical_and(a, b).sum()
    either = np.logical_or(a, b).sum()
    return both / max(either, 1)


def sample(mask, matrix, centre):
    """mask um centre mit der 2x2-Matrix abgebildet (nächster Nachbar)"""
    y, x = np.mgrid[0:CELL, 0:CELL].astype(np.float32)
    px, py = x - centre[0], y - centre[1]
    sx = matrix[0][0] * px + matrix[0][1] * py + centre[0]
    sy = matrix[1][0] * px + matrix[1][1] * py + centre[1]
    sx, sy = np.round(sx).astype(int), np.round(sy).astype(int)
    inside = (sx >= 0) & (sx < CELL) & (sy >= 0) & (sy < CELL)
    out = np.zeros_like(mask)
    out[inside] = mask[sy[inside], sx[inside]]
    return out


def problems(parts):
    """Gründe, warum ein Zeichen verworfen wird (leer = sicher)"""
    x, y = grid()
    found = []
    mask = stroke_of(distance(parts, x, y)) > 0.5
    ys, xs = np.nonzero(mask)
    centre = (xs.mean(), ys.mean())
    # Drehsymmetrie: Hakenkreuz (90°), Triskele (120°), Sonnenrad, Schwarze Sonne
    for degrees in (60, 72, 90, 120, 180):
        a = math.radians(degrees)
        if similar(mask, sample(mask, ((math.cos(a), -math.sin(a)), (math.sin(a), math.cos(a))), centre)) > 0.35:
            found.append(f"drehsymmetrisch {degrees}°")
            break
    # Spiegelsymmetrie an irgendeiner Achse: fast alle Runen
    for degrees in range(0, 180, 10):
        a = math.radians(2 * degrees)
        if similar(mask, sample(mask, ((math.cos(a), math.sin(a)), (math.sin(a), -math.cos(a))), centre)) > 0.4:
            found.append(f"spiegelsymmetrisch {degrees}°")
            break
    # Kreuzungen: der Hauptstrich darf sich nicht selbst schneiden, andere Teile ihn nicht berühren
    main = next(p for kind, p in parts if kind == "haupt")
    for i in range(len(main)):
        far = np.hypot(*(main[i + 8:] - main[i]).T) if i + 8 < len(main) else np.array([1.0])
        if far.min() < 2.4 * WIDTH:
            found.append("Hauptstrich kreuzt sich")
            break
    others = [(kind, p) for kind, p in parts if kind != "haupt"]
    for kind, p in others:
        probe = p
        need = 0.12 if kind == "punkt" else 2.6 * WIDTH
        gap = min(np.hypot(*(main - q).T).min() for q in probe)
        if gap < need:
            found.append(f"{kind} berührt den Hauptstrich")
        for kind2, p2 in others:
            if p2 is p:
                continue
            if min(np.hypot(*(p2 - q).T).min() for q in probe) < (0.12 if "punkt" in (kind, kind2) else 2.6 * WIDTH):
                found.append(f"{kind} berührt {kind2}")
    # Fragezeichen: kein Punkt vor dem offenen Ende, in Verlängerung des Strichs
    # Bauch des Bogens: von der Mitte der Sehne zur Mitte des Strichs
    belly = main.mean(0) - (main[0] + main[-1]) / 2
    belly /= np.hypot(*belly) + 1e-9
    for kind, p in parts:
        if kind != "punkt":
            continue
        nearest = np.hypot(*(main - p[0]).T).argmin()
        if nearest < len(main) * 0.15:
            found.append("Punkt am offenen Strichende (wie ?)")
            break
        under = p[0] - main.mean(0)
        if np.dot(under / (np.hypot(*under) + 1e-9), belly) > 0.4:
            found.append("Punkt unter dem Bauch (wie ب)")
            break
    # Rand
    every = np.concatenate([p for _, p in parts])
    if every.min() < 0.08 or every.max() > 0.92:
        found.append("ragt aus der Zelle")
    return found


def glyphs(count, seed=SEED):
    """count sichere Zeichen als Abstandsfelder; dazu die verworfenen Gründe zum Nachlesen"""
    rng = np.random.default_rng(seed)
    x, y = grid()
    result, rejected = [], []
    while len(result) < count:
        parts = fit(build(rng))
        why = problems(parts)
        if why:
            rejected.append(why)
            continue
        result.append(distance(parts, x, y))
    return result, rejected


def atlas(fields, columns, rows):
    stroke = np.zeros((rows * CELL, columns * CELL), np.float32)
    for index, d in enumerate(fields[:columns * rows]):
        row, column = divmod(index, columns)
        stroke[row * CELL:(row + 1) * CELL, column * CELL:(column + 1) * CELL] = stroke_of(d)
    glow = np.clip(blur(stroke, 6) * 2.2, 0, 1)
    return np.dstack([stroke, glow, np.zeros_like(stroke), np.maximum(stroke, glow)])


def save(rgba, path):
    try:
        import bpy
    except ImportError:
        from PIL import Image
        Image.fromarray((np.clip(rgba, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA").save(path)
    else:
        height, width = rgba.shape[:2]
        image = bpy.data.images.new(os.path.splitext(os.path.basename(path))[0], width, height, alpha=True)
        image.pixels.foreach_set(np.ascontiguousarray(rgba[::-1]).astype(np.float32).ravel())
        image.filepath_raw = path
        image.file_format = "PNG"
        image.save()
    print("[Vael] Zeichen geschrieben:", path)


def main(folder):
    os.makedirs(folder, exist_ok=True)
    fields, rejected = glyphs(CELLS * CELLS)
    print(f"[Vael] {len(rejected)} Entwürfe verworfen")
    save(atlas(fields, CELLS, CELLS), os.path.join(folder, "T_Vael_Zeichen.png"))
    # Mnemoth: dieselben Zeichen als Band, das sich um die Stoßzähne windet
    save(atlas(fields, 8, 2), os.path.join(folder, "T_Mnemoth_Zahnzeichen.png"))
    preview(fields, os.path.join(folder, "zeichen_vorschau.png"))


def preview(fields, path):
    """Nummerierte Übersicht zum Prüfen mit dem Auge (nur mit Pillow)"""
    try:
        from PIL import Image, ImageDraw
    except ImportError:
        return
    sheet = Image.new("RGB", (4 * 160, 4 * 160), (20, 22, 30))
    draw = ImageDraw.Draw(sheet)
    for index, d in enumerate(fields[:16]):
        row, column = divmod(index, 4)
        mask = Image.fromarray((stroke_of(d) * 255).astype(np.uint8))
        sheet.paste(Image.new("RGB", (CELL, CELL), (230, 240, 255)), (column * 160 + 16, row * 160 + 20), mask)
        draw.text((column * 160 + 4, row * 160 + 4), str(index + 1), fill=(255, 200, 80))
    sheet.save(path)


if __name__ == "__main__":
    main(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else sys.argv[1])
