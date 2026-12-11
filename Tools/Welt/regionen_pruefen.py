"""11.12.2026: reads Saved/Regionen/bestand.json (Scripts/PruefeRegionen.py) and counts per enemy kind and NPC animal
region where they stand now; prints the strays (standing outside their home region).
    python Tools/Welt/regionen_pruefen.py [--liste]
"""
import collections, json, os, sys

HIER = os.path.dirname(os.path.abspath(__file__))
BESTAND = os.path.join(HIER, "..", "..", "Saved", "Regionen", "bestand.json")
AM, WF, SZ, ES = "Aschenmark", "Wurzelforst", "Sturmzinnen", "Eisenschlund"
HEIMAT = {}
for k in ("AshHarpy", "AshRoller", "EmberCrawler", "EmberQueen", "HarpyElder", "Preacher", "SickleDoll", "VeilMonkey",
          "Zunderfuchs", "Dreirachen", "Dornmoloch", "Malachitstier"):
    HEIMAT["Vael%sData" % k] = AM
for k in ("Draculaupe", "Kelchreisser", "Tauraupe", "Spannhornkaefer", "Distelspinne", "Distelsaemling", "Nosferalter", "Taufalter"):
    HEIMAT["Vael%sData" % k] = WF
for k in ("Bannkatze", "Donnerbock", "Donnerwiesel", "Grabhirsch", "Grollhetzer", "Lawinenschrat", "Mnemoth", "Scherbenuhu",
          "Schleiermahr", "Sturmhulda"):
    HEIMAT["Vael%sData" % k] = SZ
for k in ("GrottenulmBaby", "GrottenulmJugend", "GrottenulmLicht", "GrottenulmSchatten"):
    HEIMAT["Vael%sData" % k] = ES
UEBERALL = {"VaelChainCrabData"}
# sub-regions belong to their land
TEIL = {"Aschenpass": AM, "Lückenpass": SZ, "Das Auge": SZ, "Hörner": SZ, "Nackenpass": SZ}


def lade():
    return json.load(open(BESTAND, encoding="utf-8"))


def region_von(regionen):
    grosse = [r for r in regionen if not r["ganz"] and r["name"] in (WF, SZ, ES) or r["name"] in TEIL]
    def at(x, y):
        drin = [r for r in grosse if r["box"][0] <= x <= r["box"][2] and r["box"][1] <= y <= r["box"][3]]
        if not drin:
            return "Innen" if x < 0 else AM
        r = min(drin, key=lambda r: (r["box"][2] - r["box"][0]) * (r["box"][3] - r["box"][1]))
        return TEIL.get(r["name"], r["name"])
    return at


def tier_heimat(mesh):
    # /Game/Vael/Tiere/<Region>/<Name>/SM_Tier_<Name>
    teile = mesh.split("/")
    return teile[4] if len(teile) > 5 else "?"


def main():
    d = lade()
    at = region_von(d["regionen"])
    streuner = []
    tab = collections.Counter()
    for s in d["spawner"]:
        jetzt = at(s["ort"][0], s["ort"][1])
        heim = HEIMAT.get(s["art"], "?")
        tab[(s["art"].replace("Vael", "").replace("Data", ""), heim, jetzt)] += 1
        if s["art"] not in UEBERALL and heim != "?" and jetzt != heim and jetzt != "Innen":
            streuner.append(("Gegner", s["art"], heim, jetzt, s["ort"], s["label"]))
    ttab = collections.Counter()
    for t in d["tiere"]:
        jetzt = at(t["ort"][0], t["ort"][1])
        heim = tier_heimat(t["mesh"])
        name = t["mesh"].split("/")[-2] if t["mesh"] else "?"
        ttab[(heim, jetzt)] += 1
        if heim != jetzt and jetzt != "Innen":
            streuner.append(("Tier", name, heim, jetzt, t["ort"], t["label"]))
    print("Gegner: Art, Heimat -> steht in")
    for (a, h, j), n in sorted(tab.items()):
        mark = "  <-- falsch" if h not in ("?", j) and j != "Innen" and "ChainCrab" not in a else ""
        print("  %4d %-18s %-12s -> %s%s" % (n, a, h, j, mark))
    print("Tiere: Heimat -> steht in")
    for (h, j), n in sorted(ttab.items()):
        print("  %4d %-12s -> %s%s" % (n, h, j, "  <-- falsch" if h != j else ""))
    print("Streuner gesamt:", len(streuner))
    if "--liste" in sys.argv:
        for s in streuner:
            print(s)
    return streuner


if __name__ == "__main__":
    main()
