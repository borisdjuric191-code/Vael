# Nests of the Kettenkrabben (Boris 2026-12-10: "feste Nester, die größer sind, am Strand", plus coast encounters through the
# encounter director). Picks flat, wide spots on the beaches of the coast kinds of kuesten_form.py, away from camps, places and
# protected things, and from each other; each nest is one big swarm (it must have enough crabs for the 16-crab shapes and some
# loose ones around them). Writes Scripts/Data/Welt/Welt_Krabbennester.json, placed by Scripts/PlaceKrabbennester.py.
#   blender.exe -b --factory-startup -P Tools/Welt/krabben_nester.py
import json
import math
import os

import numpy as np

DIR = "C:/Projekte/Vael/Saved/Gelaende"
OUT = "C:/Projekte/Vael/Scripts/Data/Welt/Welt_Krabbennester.json"
KARTE = "C:/Projekte/Vael/Scripts/Data/Welt/Vael_Karte.json"
ORTE = "C:/Projekte/Vael/Scripts/Data/Welt/AM_Orte.json"
KLIPPE, BUCHT, GEROELL, ASCHE, WATT = 1, 2, 3, 4, 5
NAME = {KLIPPE: "Klippenfuss", BUCHT: "Bucht", GEROELL: "Geroell", ASCHE: "Aschenstrand", WATT: "Watt"}
BAND = (0.3, 2.8)        # m above the sea: the dry beach, not the wet edge and not the dunes behind it
MAX_SLOPE = 0.3
ROOM = 18.0              # m around a nest that must be beach (the shapes need room: wheel 2.8 m, ring, wall 4 wide)
ROOM_SHARE = 0.55        # share of beach cells in that square
KEEP = 70.0              # m from camps, places and protected things
GAP = 400.0              # m between two nests (260 m filled whole coasts: 64 nests)
COUNT = (24, 32)         # crabs per nest, before corruption (up to twice as many when fully corrupted): two shapes at once


def log(t):
    print("[Krabbennester] " + t, flush=True)


def box_mean(a, r):
    # mean over a (2r+1)^2 square by summed-area table
    c = np.pad(a, ((r + 1, r), (r + 1, r))).cumsum(0).cumsum(1)
    n = 2 * r + 1
    return (c[n:, n:] - c[:-n, n:] - c[n:, :-n] + c[:-n, :-n]) / (n * n)


def main():
    rng = np.random.default_rng(1210)
    meta = json.load(open(DIR + "/Gelaende.json"))
    karte = json.load(open(KARTE, encoding="utf-8"))
    keep = [c["world"] for c in karte["camps"]] + [l["world"] for l in karte["labels"] if l.get("size", 1) < 2]
    if os.path.exists(DIR + "/Schutz.json"):
        keep += [[a[0], a[1]] for a in json.load(open(DIR + "/Schutz.json"))]
    keep = np.array(keep, dtype=np.float64) / 100.0
    orte = json.load(open(ORTE, encoding="utf-8"))
    start = orte["camps"]["Lager der Überlebenden"]
    nests = []
    for name in ("Aschenmark_Gelaende", "Wurzelforst_Gelaende", "Sturmzinnen_Gelaende"):
        info = meta[name]
        sx, sy = info["size"]
        s = info["scale"][0] / 100.0
        lx, ly = info["location"][0] / 100.0, info["location"][1] / 100.0
        h = (np.fromfile("{}/{}.r16".format(DIR, name), dtype="<u2").reshape(sy, sx).astype(np.float32) - 32768.0) / 128.0
        kind = np.fromfile("{}/Kueste_{}.u8".format(DIR, name), dtype=np.uint8).reshape(sy, sx)
        gy, gx = np.gradient(h, s)
        beach = (kind > 0) & (h >= BAND[0]) & (h <= BAND[1]) & (np.hypot(gx, gy) < MAX_SLOPE)
        room = box_mean(beach.astype(np.float32), max(1, int(round(ROOM / s))))
        jj, ii = np.nonzero(beach & (room >= ROOM_SHARE))
        order = np.argsort(-(room[jj, ii] + rng.uniform(0.0, 0.15, len(jj))))
        found = 0
        for o in order:
            j, i = jj[o], ii[o]
            x, y = lx + i * s, ly + j * s
            if len(keep) and np.min((keep[:, 0] - x) ** 2 + (keep[:, 1] - y) ** 2) < KEEP * KEEP:
                continue
            if any((n["x"] - x) ** 2 + (n["y"] - y) ** 2 < GAP * GAP for n in nests):
                continue
            km = math.hypot(x - start["x"], y - start["y"]) / 1000.0
            nests.append({"x": round(float(x), 1), "y": round(float(y), 1), "z": round(float(h[j, i]), 2),
                          "region": name.split("_")[0], "kueste": NAME[int(kind[j, i])],
                          "anzahl": int(rng.integers(COUNT[0], COUNT[1] + 1)), "staerke": round(min(2.2, 1.0 + 0.45 * km), 2)})
            found += 1
        log("{}: {} Strandzellen, {} Nester".format(name, int(beach.sum()), found))
    json.dump({"info": "Nester der Kettenkrabben (Tools/Welt/krabben_nester.py), Weltmeter", "nester": nests},
              open(OUT, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    log("fertig: {} Nester, {} Krabben".format(len(nests), sum(n["anzahl"] for n in nests)))


main()
