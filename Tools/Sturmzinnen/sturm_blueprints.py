"""
BP_<Name> next to SK_<Name> in every Sturmzinnen creature's folder (Boris 2026-12-03): drag it into a level and the
creature lives there with its whole behaviour (AVael<Name>: model, clips, roaming, attacks). Dragging SK_<Name> itself
only places a stiff mesh.

    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="Tools/Sturmzinnen/sturm_blueprints.py"
"""
import unreal

KREATUREN = "/Game/Vael/Kreaturen/Sturmzinnen"
NAMEN = ["Donnerbock", "Grollhetzer", "Donnerwiesel", "Grabhirsch", "Mnemoth", "Schleiermahr", "Scherbenuhu",
         "Bannkatze", "Lawinenschrat", "Sturmhulda",
         "Dornmoloch", "Malachitstier", "Dreirachen", "Zunderfuchs",
         "Grottenulm_Baby", "Grottenulm_Jugend", "Grottenulm_Schatten", "Grottenulm_Licht"]
REGION = {"Dornmoloch": "Aschenmark", "Malachitstier": "Aschenmark", "Dreirachen": "Aschenmark", "Zunderfuchs": "Aschenmark",
          "Grottenulm_Baby": "Eisenschlund", "Grottenulm_Jugend": "Eisenschlund", "Grottenulm_Schatten": "Eisenschlund",
          "Grottenulm_Licht": "Eisenschlund"}
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

for name in NAMEN:
    ordner = "/Game/Vael/Kreaturen/%s/%s" % (REGION.get(name, "Sturmzinnen"), name)
    pfad = "%s/BP_%s" % (ordner, name)
    klasse = unreal.load_class(None, "/Script/Vael.Vael%s" % name.replace("_", ""))
    if klasse is None:
        unreal.log_error("[Sturmblueprints] Klasse Vael%s fehlt" % name)
        continue
    if eal.does_asset_exist(pfad):
        unreal.log_warning("[Sturmblueprints] %s gibt es schon" % pfad)
        continue
    fabrik = unreal.BlueprintFactory()
    fabrik.set_editor_property("parent_class", klasse)
    bp = tools.create_asset("BP_%s" % name, ordner, unreal.Blueprint, fabrik)
    if bp:
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        eal.save_loaded_asset(bp)
        unreal.log_warning("[Sturmblueprints] %s angelegt" % pfad)
