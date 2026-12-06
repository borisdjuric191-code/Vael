"""The four new Aschenmark creatures of 2026-12-06 (Dornmoloch, Malachitstier, Dreirachen, Zunderfuchs) take over some of
the groups of Scripts/Data/Welt/AM_Gegner.json instead of regenerating the whole layout (aschenmark_gegner.py would
shuffle every group). Every 20th group of a zone, the zone's new kind in turn; the old kind stays in "art_vorher", so
running it again changes nothing and --zurueck restores the old kinds. Then Scripts/PlaceGegner.py places them.

    py -3.11 Tools/Welt/aschenmark_neue_tiere.py [--zurueck]
"""
import json
import os
import sys

DATEI = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "Scripts", "Data", "Welt",
                     "AM_Gegner.json")
# zone -> new kinds (class, count range), taken in turn
NEU = {
    "S": [("VaelMalachitstierData", (1, 2)), ("VaelDornmolochData", (1, 1))],        # Schlackenhaenge
    "G": [("VaelZunderfuchsData", (2, 3)), ("VaelMalachitstierData", (1, 2)), ("VaelDreirachenData", (1, 1))],   # Glutfelder
    "P": [("VaelDreirachenData", (1, 1)), ("VaelDornmolochData", (1, 1))],           # Aschenpass
}
JEDE = 20

d = json.load(open(DATEI, encoding="utf-8"))
gruppen = d["gruppen"]
for g in gruppen:
    if "art_vorher" in g:
        g["art"], g["anzahl"] = g.pop("art_vorher"), g.pop("anzahl_vorher")
if "--zurueck" not in sys.argv:
    zaehler = {}
    for g in gruppen:
        z = g["zone"]
        if z not in NEU:
            continue
        i = zaehler.get(z, 0)
        zaehler[z] = i + 1
        if i % JEDE != JEDE // 2:
            continue
        art, (lo, hi) = NEU[z][(i // JEDE) % len(NEU[z])]
        g["art_vorher"], g["anzahl_vorher"] = g["art"], g["anzahl"]
        g["art"] = art
        g["anzahl"] = lo + (i // JEDE) % (hi - lo + 1)
json.dump(d, open(DATEI, "w", encoding="utf-8"), ensure_ascii=False, separators=(",", ":"))
neu = {}
for g in gruppen:
    if "art_vorher" in g:
        neu[g["art"]] = neu.get(g["art"], 0) + 1
print("[aschenmark_neue_tiere]", neu)
