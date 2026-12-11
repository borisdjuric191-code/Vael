"""Kreaturenfabrik 2: Bestand aller Tripo-Modelle in Vael_Quellen und ihre Art (11.12.2026).

Schritt 1 (liste):    python vael_fabrik_bestand.py liste <liste.json>
                     sammelt jede Tripo-Datei (Ordner *tripo*) mit Steckbrief- und Ordnerhinweisen
Schritt 2:           Blender misst die Formen (blender/vael_fabrik_erkennen.py)
Schritt 3 (bericht): python vael_fabrik_bestand.py bericht <gemessen.json> <Docs/Fabrik_Bestand.md> <Fabrik_Bestand.json>
                     entscheidet die Art und schreibt die Übersicht

Arten: Mensch, Ruestung, Kreatur, Requisite (unbewegt: Pflanzen, Erze, Bauten, Möbel, Waffen).
Körperbau der Kreaturen: Zweibeiner, Vierbeiner, Vielbeiner (Insekt), Spinne, Fluegler (Vogel, Flugwesen), Falter,
Schlange/Raupe, Starr (ohne Glieder, schwebend oder rollend).
"""
import json, os, re, sys

QUELLEN = "C:/Projekte/Vael_Quellen"

# Ordnerwörter, die schon sagen, was es ist
REQUISITE_ORDNER = ("Refugium_", "_Kulisse", "Akademie", "Wurzelpfad", "Wurzelbogen", "Urbaum", "Waffen", "06_waffen",
                    "Lichterbluete", "Mangrove", "Riesenpilz", "Traufbaum", "Werkstuecke", "Requisit", "SM_Ing_",
                    "Quarzbrille", "Schlackenkugel")
MENSCH_ORDNER = ("Grundkoerper", "Magier", "Floromant", "Orden", "Kontoraeltester", "Sklaventreiber", "Sprengmeister",
                 "Laternentraeger")
RUESTUNG_ORDNER = ("Ruestung", "Aschenjaeger", "Glutpanzer", "Glutkrone", "Langfinger", "Schwarzglut")
# Wörter im Namen, die den Körperbau verraten (die Form allein trifft nur knapp die Hälfte: Vögel stehen auf zwei Füßen
# wie Zweibeiner, Spinnen heben Beine, Falter berühren den Boden kaum)
NAMENSWORT = [
    ("Falter", ("falter", "motte", "pfauenauge", "muecke", "flatter")),
    ("Fluegler", ("eule", "kauz", "uhu", "kraehe", "fink", "taube", "schwalbe", "huhn", "reiher", "haeher", "schnaepper",
                  "segler", "harpyie", "schwinge", "vogel", "ahn")),
    ("Vielbeiner", ("kaefer", "ameise", "spinne", "krabbe", "kriecher", "mantis", "assel")),
    ("Schlange/Raupe", ("natter", "schlange", "raupe", "schnecke", "wurm", "qualle", "aal")),
    ("Vierbeiner", ("hase", "bock", "schaf", "ochse", "hirsch", "reh", "kitz", "fuchs", "katze", "luchs", "igel", "ratte",
                    "maus", "robbe", "murmel", "hoernchen", "echse", "wiesel", "hund", "wolf", "baer", "eber", "moloch",
                    "unke", "rudel", "hetzer", "stier")),
    ("Zweibeiner", ("fee", "kleeling", "schrat", "affe", "waechter", "huene", "puppe")),
]


def namenswort(name):
    n = name.lower().replace("ä", "ae").replace("ö", "oe").replace("ü", "ue")
    for bau, woerter in NAMENSWORT:
        if any(w in n for w in woerter):
            return bau
    return None


# Körperbau-Namen der alten Steckbriefe auf die neuen
FAMILIE = {"Vielbeiner": "Vielbeiner", "Spinne": "Vielbeiner", "Fluegler": "Fluegler", "Falter": "Falter",
           "Vierbeiner": "Vierbeiner", "Vierbeiner+Fluegel": "Vierbeiner", "Zweibeiner": "Zweibeiner",
           # Spinnen und Krabben laufen auf derselben Vorlage wie Insekten: die Beinpaare zählt das Skelettskript selbst
           "Raupe": "Schlange/Raupe", "Puppe": "Starr", "Starr": "Starr"}


def liste(ziel):
    eintraege = []
    for wurzel, ordner, dateien in os.walk(QUELLEN):
        teile = wurzel.replace("\\", "/")[len(QUELLEN) + 1:].split("/")
        if not teile or "tripo" not in teile[-1].lower():
            continue
        if any(t.lower().startswith(("alt", "roh", "archiv")) or t.lower() in ("alt",) for t in teile):
            continue
        modelle = sorted(d for d in dateien if d.lower().endswith((".glb", ".fbx")))
        if not modelle:
            continue
        modell_ordner = "/".join(teile[:-1])
        for d in modelle:
            # ein Ordner mit mehreren Modellen: jedes heißt nach seiner Datei, außer bei Tripos Zufallsnamen
            stamm = os.path.splitext(d)[0]
            name = modell_ordner.replace("/", "_")
            if len(modelle) > 1 and not stamm.startswith("tripo_convert"):
                name = stamm
            eintraege.append({"name": name, "datei": os.path.join(wurzel, d).replace("\\", "/"),
                              "ordner": modell_ordner})
    # dasselbe Modell als FBX und GLB: das GLB reicht
    gesehen, out = {}, []
    for e in eintraege:
        schluessel = (e["ordner"], os.path.splitext(os.path.basename(e["datei"]))[0])
        if schluessel in gesehen and e["datei"].lower().endswith(".fbx"):
            continue
        gesehen[schluessel] = e
        out.append(e)
    json.dump(out, open(ziel, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    print(len(out), "Modelle")


def steckbrief(ordner):
    """Der nächste Steckbrief im Modellordner oder darüber"""
    teile = ordner.split("/")
    while teile:
        pfad = os.path.join(QUELLEN, *teile)
        for art, datei in (("Kreatur", "kreatur.json"), ("Mensch", "mensch.json"), ("Requisite", "requisite.json")):
            if os.path.isfile(os.path.join(pfad, datei)):
                try:
                    return art, json.load(open(os.path.join(pfad, datei), encoding="utf-8"))
                except ValueError:
                    return art, {}
        teile = teile[:-1]
    return None, {}


def entscheiden(e):
    """Art und Körperbau: Steckbrief vor Ordner vor Form"""
    art, sb = steckbrief(e["ordner"])
    pfad = e["ordner"] + "/" + os.path.basename(e["datei"])
    grund = "Steckbrief"
    if art is None:
        grund = "Ordner"
        if any(w in pfad for w in RUESTUNG_ORDNER) and "waffen" not in pfad.lower():
            art = "Ruestung"
        elif any(w in pfad for w in REQUISITE_ORDNER):
            art = "Requisite"
        elif any(w in pfad for w in MENSCH_ORDNER):
            art = "Mensch"
        else:
            art, grund = "Kreatur", "Form"
    bau = None
    e["namenswort"] = namenswort(e["name"])
    if art == "Kreatur":
        bau = FAMILIE.get(sb.get("familie", ""), None)
        if bau is None and e["namenswort"]:
            bau, grund = e["namenswort"], "Name"
        if bau is None:
            bau, grund = e.get("form"), "Form"
    if art == "Mensch":
        bau = "Zweibeiner"
    e["art"], e["bau"], e["grund"] = art, bau, grund
    return e


def bericht(gemessen, md, js):
    alle = [entscheiden(e) for e in json.load(open(gemessen, encoding="utf-8"))]
    json.dump(alle, open(js, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    # Treffsicherheit der Form, gemessen an den Steckbriefen mit Familie
    proben = [e for e in alle if e["art"] == "Kreatur" and e["grund"] == "Steckbrief" and e.get("form")]
    treffer = [e for e in proben if e["form"] == e["bau"]]
    mit_wort = [e for e in proben if e["namenswort"]]
    wort_treffer = [e for e in mit_wort if e["namenswort"] == e["bau"]]
    zusammen = [e for e in proben if (e["namenswort"] or e["form"]) == e["bau"]]
    z = ["# Bestand der Kreaturenfabrik", "",
         "Automatisch erstellt von `Tools/Kreaturenfabrik/vael_fabrik_bestand.py` aus allen Tripo-Dateien in Vael_Quellen.", "",
         "Die Art kommt aus dem Steckbrief (kreatur.json, mensch.json, requisite.json), sonst aus dem Ordner, sonst aus der Form.",
         "Die Form zählt die Bodenkontakte (Füße) und vergleicht Höhe, Länge und Spannweite.", "",
         "Probe an den {} Kreaturen mit Steckbrief: die Form allein traf {}, das Namenswort {} von {}, Namenswort vor Form "
         "zusammen {} von {}.".format(len(proben), len(treffer), len(wort_treffer), len(mit_wort), len(zusammen), len(proben)),
         "Wo nichts sicher ist, steht der Körperbau mit „Form“ in der Spalte Woher: bitte ansehen.", ""]
    for art in ("Kreatur", "Mensch", "Ruestung", "Requisite"):
        gruppe = sorted((e for e in alle if e["art"] == art), key=lambda e: (e["bau"] or "", e["name"]))
        z += ["## {} ({})".format({"Ruestung": "Rüstung"}.get(art, art), len(gruppe)), ""]
        z += ["| Name | Körperbau | Woher | Füße | Höhe × Länge m | Dreiecke | Lose Teile |", "| --- | --- | --- | --- | --- | --- | --- |"]
        for e in gruppe:
            m = e.get("messung", {})
            z.append("| {} | {} | {} | {} | {} | {} | {} |".format(
                e["name"], e["bau"] or "–", e["grund"], m.get("fuesse", "?"),
                "{:.2f} × {:.2f}".format(m["hoehe"], m["laenge"]) if m else "?",
                "{:,}".format(m["dreiecke"]).replace(",", ".") if m else e.get("fehler", "?")[:40],
                m.get("inseln", "?")))
        z.append("")
    open(md, "w", encoding="utf-8").write("\n".join(z))
    print("Bericht:", len(alle), "Modelle;", "Form", len(treffer), "Wort", len(wort_treffer), "/", len(mit_wort),
          "zusammen", len(zusammen), "von", len(proben))
    for e in proben:
        if (e["namenswort"] or e["form"]) != e["bau"]:
            print("  daneben:", e["name"], "Steckbrief", e["bau"], "Form", e["form"], e["messung"]["fuesse"], e["messung"]["fussflecken"])


if __name__ == "__main__":
    if sys.argv[1] == "liste":
        liste(sys.argv[2])
    else:
        bericht(sys.argv[2], sys.argv[3], sys.argv[4])
