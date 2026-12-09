# Coast scenery (Boris 09.12.2026, after the coast shapes of kuesten_form.py): what lies on each kind of coast, only from
# pieces that exist (no Tripo). Writes Scripts/Data/Welt/Welt_Kueste.json in the format of Welt_Bodendetail.json; placed
# by Scripts/PlaceKueste.py.
#   Asche (Aschenmark)  black pebble patches, lava stones, charred driftwood
#   Geroell (the Maul)  pebble and rubble fields, a few big rocks, tide pools, driftwood
#   Watt (Wurzelforst)  mossy stones, pools, flat slabs, driftwood and old trunks
#   Bucht (Sturmzinnen) grey shingle, rock heaps, driftwood
#   Klippe (Sturmzinnen) boulders at the foot, now and then a sea stack off the cliff
# Reads the current ground (Saved/Gelaende/<name>.r16) and the coast kinds (Kueste_<name>.u8).
#   blender.exe -b --factory-startup -P Tools/Welt/kuesten_kulisse.py
import json
import math
import os

import numpy as np

DIR = "C:/Projekte/Vael/Saved/Gelaende"
OUT = "C:/Projekte/Vael/Scripts/Data/Welt/Welt_Kueste.json"
KARTE = "C:/Projekte/Vael/Scripts/Data/Welt/Vael_Karte.json"
KLIPPE, BUCHT, GEROELL, ASCHE, WATT = 1, 2, 3, 4, 5
HK = "/Game/Vael/Maps/Hoehlen/Teile/"
SZ = "/Game/Vael/Welt/SturmzinnenLandschaft/"
MESHES = {
    "Kiesel_A": HK + "SM_HK_Kiesel_A", "Kiesel_B": HK + "SM_HK_Kiesel_B", "Kiesel_C": HK + "SM_HK_Kiesel_C",
    "Geroell_A": HK + "SM_HK_Geroell_A", "Geroell_B": HK + "SM_HK_Geroell_B", "Platte": HK + "SM_HK_Platte_A",
    "Pfuetze": HK + "SM_HK_Pfuetze_A", "Felsnase": HK + "SM_HK_Felsnase_A",
    "Lava_A": "/Game/Vael/Maps/Eisenschlund/Fels/SM_ES_Brocken_A", "Lava_B": "/Game/Vael/Maps/Eisenschlund/Fels/SM_ES_Brocken_B",
    "Lava_C": "/Game/Vael/Maps/Eisenschlund/Fels/SM_ES_Brocken_C",
    "Nadel_A": SZ + "Teile/SM_SZ_Felsnadel_A", "Nadel_B": SZ + "Teile/SM_SZ_Felsnadel_B", "Nadel_C": SZ + "Teile/SM_SZ_Felsnadel_C",
    "Brocken_A": SZ + "Teile/SM_SZ_Felsbrocken_A", "Brocken_C": SZ + "Teile/SM_SZ_Felsbrocken_C",
    "Haufen": SZ + "Scan/FelsHaufen/SM_SZ_Scan_FelsHaufen", "Stamm": SZ + "Scan/Stamm/SM_SZ_Scan_Stamm",
    "Ast_A": "/Game/Megascans/3D_Assets/Branch/SM_Branch_00", "Ast_B": "/Game/Megascans/3D_Assets/Branch/SM_Branch_01",
    "Moosstein_A": "/Game/Megascans/3D_Assets/MossyRocksA/SM_MossyRocksA",
    "Moosstein_B": "/Game/Megascans/3D_Assets/MossyRocksB/SM_MossyRocksB", "Moosstein_C": "/Game/Megascans/3D_Assets/MossyRock/SM_MossyRock",
    "Fels_A": "/Game/Rock_Collection_04/Meshes/Rock_01/StaticMeshes/SM_Rock_01",
    "Fels_B": "/Game/Rock_Collection_04/Meshes/Rock_04/StaticMeshes/SM_Rock_04",
}
# pieces without a fitting material of their own get the coast's rock colour (PlaceKueste.py)
OWN_MATERIAL = {"Pfuetze": "/Game/Vael/Maps/Hoehlen/Teile/MI_HK_Pfuetze"}
TINTED = {"Kiesel_A", "Kiesel_B", "Kiesel_C", "Geroell_A", "Geroell_B", "Platte", "Felsnase", "Lava_A", "Lava_B", "Lava_C"}
CULL = {"Kiesel": 6000.0, "Pfuetze": 7000.0, "Ast": 8000.0, "Platte": 8000.0}
# per coast: (piece list, pieces per 100 m², height band m, spacing m, scale range, align to the ground, sink m)
RULES = {
    ASCHE: [
        (["Kiesel_A", "Kiesel_B", "Kiesel_C"], 0.55, (0.1, 2.4), 1.3, (0.9, 1.6), True, 0.03),
        (["Lava_A", "Lava_B", "Lava_C"], 0.22, (0.0, 2.6), 1.6, (0.6, 1.8), True, 0.12),
        (["Felsnase"], 0.012, (0.2, 2.6), 6.0, (0.8, 1.6), False, 0.25),
        (["Ast_A", "Ast_B"], 0.02, (0.3, 1.6), 4.0, (0.8, 1.3), True, 0.04),
    ],
    GEROELL: [
        (["Kiesel_A", "Kiesel_B", "Kiesel_C"], 1.6, (0.0, 2.6), 1.1, (0.9, 1.5), True, 0.03),
        (["Geroell_A", "Geroell_B"], 0.7, (0.0, 2.8), 1.6, (0.8, 1.4), True, 0.08),
        (["Fels_A", "Fels_B"], 0.05, (-0.6, 2.8), 7.0, (0.3, 0.8), False, 0.25),
        (["Pfuetze"], 0.08, (0.05, 0.45), 3.0, (1.0, 2.0), True, 0.0),
        (["Ast_A", "Ast_B"], 0.03, (0.3, 1.8), 4.0, (0.8, 1.3), True, 0.04),
        (["Stamm"], 0.008, (0.3, 1.8), 8.0, (0.8, 1.2), True, 0.2),
    ],
    WATT: [
        (["Moosstein_C"], 0.12, (0.05, 1.8), 2.0, (0.8, 1.5), True, 0.06),
        (["Moosstein_A", "Moosstein_B"], 0.06, (0.05, 1.8), 3.0, (0.8, 1.3), True, 0.05),
        (["Pfuetze"], 0.2, (0.02, 0.5), 2.6, (1.0, 2.2), True, 0.0),
        (["Platte"], 0.08, (0.05, 1.2), 2.0, (1.0, 1.7), True, 0.04),
        (["Ast_A", "Ast_B"], 0.04, (0.2, 1.6), 4.0, (0.8, 1.3), True, 0.04),
        (["Stamm"], 0.015, (0.2, 1.6), 7.0, (0.8, 1.3), True, 0.2),
    ],
    BUCHT: [
        (["Kiesel_A", "Kiesel_B", "Kiesel_C"], 1.0, (0.0, 2.6), 1.2, (0.9, 1.5), True, 0.03),
        (["Haufen"], 0.15, (-1.0, 3.0), 7.0, (0.6, 1.1), False, 0.15),
        (["Ast_A", "Ast_B"], 0.03, (0.3, 1.8), 4.0, (0.8, 1.3), True, 0.04),
        (["Stamm"], 0.015, (0.3, 1.8), 7.0, (0.8, 1.2), True, 0.2),
    ],
    KLIPPE: [
        (["Brocken_A", "Brocken_C"], 0.5, (-7.0, 6.0), 6.0, (0.5, 1.3), False, 0.3),
        (["Nadel_A", "Nadel_B", "Nadel_C"], 0.0025, (-13.0, -4.0), 140.0, (0.6, 1.2), False, 2.0),
    ],
}
KIND_NAME = {KLIPPE: "Bucht", BUCHT: "Bucht", GEROELL: "Geroell", ASCHE: "Asche", WATT: "Watt"}
KEEP = 22.0       # m around camps, places and protected things


def log(t):
    print("[Kulisse] " + t, flush=True)


def main():
    rng = np.random.default_rng(91)
    meta = json.load(open(DIR + "/Gelaende.json"))
    karte = json.load(open(KARTE, encoding="utf-8"))
    keep = [c["world"] for c in karte["camps"]] + [l["world"] for l in karte["labels"] if l.get("size", 1) < 2]
    if os.path.exists(DIR + "/Schutz.json"):
        keep += [[a[0], a[1]] for a in json.load(open(DIR + "/Schutz.json"))]
    keep = np.array(keep, dtype=np.float64) / 100.0
    pieces = []
    counts = {}
    for name in ("Aschenmark_Gelaende", "Wurzelforst_Gelaende", "Sturmzinnen_Gelaende"):
        info = meta[name]
        sx, sy = info["size"]
        s = info["scale"][0] / 100.0
        lx, ly = info["location"][0] / 100.0, info["location"][1] / 100.0
        h = (np.fromfile("{}/{}.r16".format(DIR, name), dtype="<u2").reshape(sy, sx).astype(np.float32) - 32768.0) / 128.0
        kind = np.fromfile("{}/Kueste_{}.u8".format(DIR, name), dtype=np.uint8).reshape(sy, sx)
        gy, gx = np.gradient(h, s)          # rows = j = world Y, cols = i = world X
        occupied = {}
        for k, rules in RULES.items():
            for names, density, (lo, hi), gap, (s0, s1), align, sink in rules:
                ok = (kind == k) & (h >= lo) & (h <= hi)
                if align:
                    ok &= np.hypot(gx, gy) < 0.45
                jj, ii = np.nonzero(ok)
                if len(jj) == 0:
                    continue
                p = density / 100.0 * s * s
                pick = rng.random(len(jj)) < p
                jj, ii = jj[pick], ii[pick]
                grid = occupied.setdefault(gap, set())
                for j, i in zip(jj, ii):
                    x = lx + (i + rng.uniform(-0.5, 0.5)) * s
                    y = ly + (j + rng.uniform(-0.5, 0.5)) * s
                    if len(keep) and np.min((keep[:, 0] - x) ** 2 + (keep[:, 1] - y) ** 2) < KEEP * KEEP:
                        continue
                    cell = (int(x // gap), int(y // gap))
                    if any((cell[0] + a, cell[1] + b) in grid for a in (-1, 0, 1) for b in (-1, 0, 1)):
                        continue
                    grid.add(cell)
                    mesh = names[rng.integers(len(names))]
                    if align:
                        n = np.array([-gx[j, i], -gy[j, i], 1.0])
                        n /= np.linalg.norm(n)
                    else:
                        n = np.array([0.0, 0.0, 1.0])
                    scale = float(rng.uniform(s0, s1))
                    z = float(h[j, i]) - sink * scale
                    pieces.append([mesh, KIND_NAME[k], round(x, 2), round(y, 2), round(z, 2), round(float(rng.uniform(0, 360)), 1),
                                   round(float(n[0]), 3), round(float(n[1]), 3), round(float(n[2]), 3), round(scale, 2)])
                    counts[mesh] = counts.get(mesh, 0) + 1
        log("{}: {} Teile bisher".format(name, len(pieces)))
    meshes = {n: {"mesh": p, "materials": [OWN_MATERIAL[n]] if n in OWN_MATERIAL else [], "tinted": n in TINTED,
                  "cull": next((v for k, v in CULL.items() if n.startswith(k)), 0.0)} for n, p in MESHES.items()}
    json.dump({"meshes": meshes, "teile": pieces}, open(OUT, "w", encoding="utf-8"))
    log("fertig: {} Teile {}".format(len(pieces), counts))


main()
