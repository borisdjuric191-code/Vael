# Plant die Plätze der fünf neuen Saatpflanzen vom 13.12.2026 (Blasenfarn, Honigkanne, Schlundweide, Dracheneiblüte,
# Wetterkerze) für Scripts/BuildFloromantPflanzen.py -> Scripts/Data/Welt/FP_Pflanzen.json (Weltmeter, x Norden, y Osten).
#
#   C:/Users/boris/Tools/blender-5.2.2-windows-x64/5.2/python/bin/python.exe Tools/Welt/floromant_pflanzen.py
#
# Höhen: das heutige Gelände (Saved/Gelaende/*_neu.r16, nach dem Umbau auf den Zielumriss). Zonen des Wurzelforsts: die
# Zonenkarte des Blockouts. Es werden mehr Gruppen geplant als gebraucht, weil Unreal besetzte Stellen überspringt.

import json
import math
import os
import random
import sys

import numpy as np

HIER = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HIER)
from png16 import lies_png  # noqa: E402

ROOT = os.path.join(HIER, "..", "..")
WELT = os.path.join(ROOT, "Scripts", "Data", "Welt")
GEL = os.path.join(ROOT, "Saved", "Gelaende")
rng = random.Random(1312)

ZONEN = {"saum": "6e6448", "moor": "3e6b55", "hain": "3f7f45", "kamm": "3b6670", "grat": "6a6d60", "asche": "7a4a2a", "jaw": "4a5f78",
         "grat_hoch": "9a9c90", "lagune": "2f6f74", "nid": "5a3a7a", "weg": "b9a77a", "meer": "0e2733"}
NAMEN = list(ZONEN)


class Gelaende:
    def __init__(self, name):
        g = json.load(open(os.path.join(GEL, "Gelaende.json"), encoding="utf-8"))[name]
        self.nx, self.ny = g["size"]
        self.x0, self.y0 = g["location"][0] / 100.0, g["location"][1] / 100.0
        self.s = g["scale"][0] / 100.0
        roh = np.fromfile(os.path.join(GEL, name + "_neu.r16"), dtype="<u2").reshape(self.ny, self.nx).T
        self.h = (roh.astype(np.float32) - 32768.0) / 128.0 * g["scale"][2] / 100.0 + g["location"][2] / 100.0

    def index(self, x, y):
        return (min(max(int(round((x - self.x0) / self.s)), 1), self.nx - 2), min(max(int(round((y - self.y0) / self.s)), 1), self.ny - 2))

    def hoehe(self, x, y):
        return float(self.h[self.index(x, y)])

    def neigung(self, x, y):
        i, j = self.index(x, y)
        return math.hypot(self.h[i + 1, j] - self.h[i - 1, j], self.h[i, j + 1] - self.h[i, j - 1]) / (2 * self.s)

    def wasser_nah(self, x, y, r):
        i, j = self.index(x, y)
        k = max(1, int(r / self.s))
        return float(self.h[max(0, i - k):i + k + 1, max(0, j - k):j + k + 1].min()) < 0.0


wf, sz = Gelaende("Wurzelforst_Gelaende"), Gelaende("Sturmzinnen_Gelaende")
B, H, K, Z = lies_png(os.path.join(ROOT, "Blockout", "Vael_Wurzelforst_Blockout", "T_WF_Zonenkarte.png"))
bild = np.array([np.frombuffer(bytes(z), dtype=np.uint8) for z in Z]).reshape(H, B, K)[..., :3].astype(int)
farben = np.array([[int(c[i:i + 2], 16) for i in (0, 2, 4)] for c in ZONEN.values()])
karte = np.empty((H, B), dtype=np.int8)
for r in range(H):
    d = ((bild[r][:, None, :] - farben[None]) ** 2).sum(2)
    karte[r] = np.where(d.min(1) < 120, d.argmin(1), NAMEN.index("meer"))     # blended edge pixels (coast) belong to no zone


def zone(x, y):
    """Welt -> Blockout: X_b = Y - 1751 m, Y_b = 2500 m - X; the map spans +-2016 m, 2 m per pixel"""
    px, py = int(round((y - 1751.0 + 2016.0) / 2.0)), int(round((2500.0 - x + 2016.0) / 2.0))
    return NAMEN[karte[py, px]] if 0 <= px < B and 0 <= py < H else "meer"


def weg_nah(x, y, r=5.0):
    return any(zone(x + a, y + b) == "weg" for a in (-r, 0, r) for b in (-r, 0, r))


def meer_nah(x, y, r=40.0):
    """No fern on the sea shore: the moor has its own water, the sea is a zone of the map"""
    return any(zone(x + r * math.cos(a), y + r * math.sin(a)) == "meer" for a in (k * math.pi / 8 for k in range(16)))


def gruppen(g, passt, plaetze, groesse, streuung, abstand, bereich, steil=0.45):
    x0, x1, y0, y1 = bereich
    erg, versuche = [], 0

    def frei(x, y):
        return g.hoehe(x, y) > 0.35 and g.neigung(x, y) < steil

    while len(erg) < plaetze * 3 and versuche < 400000:
        versuche += 1
        x, y = rng.uniform(x0, x1), rng.uniform(y0, y1)
        if not frei(x, y) or not passt(x, y) or any(math.hypot(x - p[0][0], y - p[0][1]) < abstand for p in erg):
            continue
        gruppe = [(round(x, 2), round(y, 2))]
        for _ in range(rng.randint(*groesse) - 1):
            for _ in range(15):
                a, d = rng.uniform(0, 2 * math.pi), rng.uniform(streuung * 0.4, streuung)
                p = (round(x + math.cos(a) * d, 2), round(y + math.sin(a) * d, 2))
                if frei(*p) and all(math.hypot(p[0] - q[0], p[1] - q[1]) > 2.0 for q in gruppe):
                    gruppe.append(p)
                    break
        erg.append(gruppe)
    return {"plaetze": plaetze, "gruppen": erg}


def main():
    orte = json.load(open(os.path.join(WELT, "Vael_Karte.json"), encoding="utf-8"))["labels"]
    welt = [(o["name"], o["world"][0] / 100.0, o["world"][1] / 100.0) for o in orte]
    nid = next(o for o in welt if o[0] == "Nid-Quelle" and o[1] > 2014 and o[2] < 2500)
    ei = next(o for o in welt if o[0] == "Eihöhle")
    szo = json.load(open(os.path.join(WELT, "SZ_Orte.json"), encoding="utf-8"))
    wege = [(p[0], p[1]) for w in szo["wege"] for p in w["points"]]
    lager = [(p["x"], p["y"]) for p in szo["lager"].values()]
    blitz = [(szo["orte"][n]["x"], szo["orte"][n]["y"]) for n in ("Blitzfeld", "Wetterwarte", "Zahnreihe")]
    nah = lambda x, y, p, r: math.hypot(x - p[0], y - p[1]) < r
    alles = (2260.0, 4530.0, -260.0, 3760.0)

    erg = {
        # Moorufer: am Wasser, kleine Gruppen
        "Blasenfarn": gruppen(wf, lambda x, y: zone(x, y) == "moor" and not meer_nah(x, y) and wf.wasser_nah(x, y, 12.0) and not weg_nah(x, y),
                              14, (2, 4), 6.0, 45.0, alles),
        # feuchter Waldboden in Moor und Hain, einzeln oder zu zweit
        "Honigkanne": gruppen(wf, lambda x, y: zone(x, y) in ("hain", "moor") and not wf.wasser_nah(x, y, 6.0) and not weg_nah(x, y),
                              10, (1, 2), 5.0, 70.0, alles, 0.35),
        # nur um die Nid-Quelle des Wurzelforsts
        "Schlundweide": gruppen(wf, lambda x, y: 18.0 < math.hypot(x - nid[1], y - nid[2]) < 160.0 and not weg_nah(x, y),
                                5, (1, 1), 0.0, 35.0, (nid[1] - 160, nid[1] + 160, nid[2] - 160, nid[2] + 160), 0.35),
        # ein einziges Mal, an der Eihöhle
        "Dracheneibluete": gruppen(wf, lambda x, y: 6.0 < math.hypot(x - ei[1], y - ei[2]) < 45.0,
                                   1, (1, 1), 0.0, 3.0, (ei[1] - 45, ei[1] + 45, ei[2] - 45, ei[2] + 45), 0.4),
        # wo die Blitze einschlagen: Blitzfeld, Wetterwarte, Zahnreihe
        "Wetterkerze": gruppen(sz, lambda x, y: any(nah(x, y, p, 170.0) for p in blitz) and all(not nah(x, y, p, 28.0) for p in lager)
                               and all(not nah(x, y, p, 6.0) for p in wege), 12, (1, 3), 5.0, 35.0, (2950.0, 3950.0, 4250.0, 5280.0), 0.5),
    }
    for n, e in erg.items():
        print(n, len(e["gruppen"]), "Gruppen geplant,", e["plaetze"], "gebraucht, erste", e["gruppen"][:1])
    json.dump({"info": "Tools/Welt/floromant_pflanzen.py, Weltmeter (x Norden, y Osten)", "pflanzen": erg},
              open(os.path.join(WELT, "FP_Pflanzen.json"), "w", encoding="utf-8"), indent=0)


if __name__ == "__main__":
    # the map lies right if the moor is low and its water close, and the sea is deep
    for n in ("moor", "hain", "meer", "jaw", "nid"):
        ys, xs = np.where(karte == NAMEN.index(n))
        w = [(2500.0 + 2016.0 - 2.0 * r, 1751.0 - 2016.0 + 2.0 * c) for r, c in zip(ys[::97], xs[::97])]
        hs = [wf.hoehe(*p) for p in w if 2260 < p[0] < 4500]
        print(n, len(ys), "Pixel, Höhe Median %.1f m, 10-90 %% %.1f..%.1f" % (np.median(hs), *np.percentile(hs, (10, 90))) if hs else "-")
    main()
