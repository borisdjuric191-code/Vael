"""One-off (2026-12-07): pushes three changed texts from the source scripts into the existing assets.
CreateCompendiumAssets.py / CreateMaterialAssets.py only fill untouched fields, so changed wording never reaches
an asset that already exists. This script reads the definitions from those two files (without running their
create step) and overwrites exactly these fields:
  DA_Compendium_Russmoos      glimpse      (no more "Früher hieß er Rußmoos": the name is gone, Boris 07.12.)
  DA_Compendium_Traenenkelch  marked_form  (no dark form; the Fleischkelch is only a distant relative)
  DA_Material_Glockenglut     description  (the Laternenglocke is a warning lamp now, not a purity light)

    UnrealEditor-Cmd Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/OneOff_Texte_2026_12_07.py"
"""
import os

import unreal

HIER = os.path.dirname(os.path.abspath(__file__))


def definitionen(datei, liste, aufruf):
    with open(os.path.join(HIER, datei), encoding="utf-8") as f:
        quelle = f.read().replace("\n" + aufruf, "\n")
    ns = {"__file__": os.path.join(HIER, datei), "__name__": "vael_oneoff"}
    exec(compile(quelle, datei, "exec"), ns)
    return {d["asset"]: d for d in ns[liste]}


ZIELE = [
    ("CreateCompendiumAssets.py", "ENTRIES", "create_or_complete_entries()", "/Game/Vael/Compendium",
     {"DA_Compendium_Russmoos": ["glimpse"], "DA_Compendium_Traenenkelch": ["marked_form"]}),
    ("CreateMaterialAssets.py", "MATERIALS", "create_or_complete_materials()", None,
     {"DA_Material_Glockenglut": ["description"]}),
]

for datei, liste, aufruf, ordner, felder in ZIELE:
    defs = definitionen(datei, liste, aufruf)
    for asset, keys in felder.items():
        pfade = [p for p in unreal.EditorAssetLibrary.list_assets("/Game/Vael", True, False)
                 if p.split("/")[-1].split(".")[0] == asset]
        if not pfade:
            unreal.log_error("[Vael] %s nicht gefunden" % asset)
            continue
        obj = unreal.EditorAssetLibrary.load_asset(pfade[0])
        for k in keys:
            alt = str(obj.get_editor_property(k))
            obj.set_editor_property(k, defs[asset][k])
            unreal.log("[Vael] %s.%s: '%s' -> '%s'" % (asset, k, alt[-80:], str(defs[asset][k])[-80:]))
        if not unreal.EditorAssetLibrary.save_loaded_asset(obj, False):
            unreal.log_error("[Vael] %s nicht gespeichert" % asset)
