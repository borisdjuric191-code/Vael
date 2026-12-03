# Zielumriss der Sturmzinnen für alles, was dort verteilt wird (Boris 02.12.2026: das Gelände folgt noch nicht der Form der
# gemalten Tripo-Karte; was heute gesetzt wird, darf nicht auf künftigem Meer stehen).
#
# Liest Docs/Karte/vael_gelaendeplan.png (Tools/Welt/Umriss/gelaendeplan.ps1: heutiges Gelände gegen Umriss v9, die Vorlage
# der gemalten Karte; grau = bleibt Land, rot = wird Meer, grün = neues Land, blau = Meer) und schreibt
# Scripts/Data/Welt/SZ_Zielumriss.json: für jedes Kartenpixel der Sturmzinnen
#   "." Meer heute und künftig   "x" heute Land, wird Meer   "#" bleibt Land   "+" neues Land (noch kein Gelände)
# und die Umrechnung Weltmeter -> Kartenpixel (wie GP.ToMap in gelaendeplan.cs, Vael_Karte.json). Ein Pixel = 6,9 m.
#
# Aufruf (Python mit Pillow, z. B. C:\Users\boris\Tools\wf_generator_venv):
#   python Tools/Welt/sturmzinnen_zielumriss.py

import json
import os

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
PLAN = os.path.join(ROOT, "Docs", "Karte", "vael_gelaendeplan.png")
KARTE = os.path.join(ROOT, "Scripts", "Data", "Welt", "Vael_Karte.json")
OUT = os.path.join(ROOT, "Scripts", "Data", "Welt", "SZ_Zielumriss.json")
SZ = ((2902.0, 3767.0), (5674.0, 6539.0))     # Weltmeter X (Norden) / Y (Osten): das ganze Gitter der Sturmzinnen (sturmzinnen_welt.py)
COLOURS = {"#": (154, 146, 132), "x": (210, 60, 48), "+": (79, 160, 72), ".": (46, 70, 82)}


def main():
    k = json.load(open(KARTE, encoding="utf-8"))
    min0, min1, size = k["world_min"][0], k["world_min"][1], k["world_size"]
    im = Image.open(PLAN).convert("RGB")
    w = im.size[0]

    def to_map(x, y):
        px = (x * 100 - min0) / size * w - 0.5
        py = (y * 100 - min1) / size * w - 0.5
        return py, w - 1 - px

    corners = [to_map(x, y) for x in (SZ[0][0], SZ[1][0]) for y in (SZ[0][1], SZ[1][1])]
    c0, c1 = int(min(c[0] for c in corners)) - 2, int(max(c[0] for c in corners)) + 3
    r0, r1 = int(min(c[1] for c in corners)) - 2, int(max(c[1] for c in corners)) + 3
    pix = im.load()
    rows = []
    for my in range(r0, r1):
        line = []
        for mx in range(c0, c1):
            rgb = pix[mx, my]
            # labels and markers on the picture: take the nearest of the four state colours
            best = min(COLOURS, key=lambda s: sum((a - b) ** 2 for a, b in zip(rgb, COLOURS[s])))
            line.append(best)
        rows.append("".join(line))
    json.dump({"info": "Sturmzinnen: Zielumriss v9 (gemalte Karte) gegen heutiges Gelände, aus Docs/Karte/vael_gelaendeplan.png; "
                       "'#' bleibt Land, 'x' wird Meer, '+' neues Land, '.' Meer",
               "world_min_cm": [min0, min1], "world_size_cm": size, "map_px": w, "col0": c0, "row0": r0, "rows": rows},
              open(OUT, "w", encoding="utf-8"), ensure_ascii=False, indent=0)
    counts = {s: sum(r.count(s) for r in rows) for s in COLOURS}
    print("geschrieben:", OUT, "Pixel", counts)


if __name__ == "__main__":
    main()
