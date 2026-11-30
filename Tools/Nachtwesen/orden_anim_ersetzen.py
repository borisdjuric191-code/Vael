"""Replaces changed Orden animations in place (2026-11-30, with Boris' OK to overwrite the Orden assets):
imports export/A_<Name>_<Aktion>.fbx (06_export_nachtrag.py with that one action, renamed) over the existing
A_<Name>_<Aktion> on the creature's skeleton. Nothing is deleted; assets that do not exist yet are created.

Run with the editor closed:
  UnrealEditor-Cmd.exe <Vael.uproject> -run=pythonscript -script="<this file> O_Wachsmund:Wucht_Idle,Wucht_Hieb ..."
"""
import os
import sys

import unreal

QUELLEN = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))),
                       "Vael_Quellen")
eal = unreal.EditorAssetLibrary


def log(text):
    unreal.log_warning("[Nachtwesen] " + text)


def ersetzen(name, aktion):
    ziel = "/Game/Vael/Kreaturen/Orden/%s" % name
    skm = eal.load_asset("%s/SK_%s" % (ziel, name))
    datei = os.path.join(QUELLEN, "Orden", name[2:], "export", "A_%s_%s.fbx" % (name, aktion))
    if skm is None or not os.path.exists(datei):
        log("fehlt: %s / %s" % (name, datei))
        return
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", False)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
    ui.set_editor_property("skeleton", skm.get_editor_property("skeleton"))
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_animations", True)
    ui.anim_sequence_import_data.set_editor_property("convert_scene", True)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", datei)
    task.set_editor_property("destination_path", ziel)
    task.set_editor_property("destination_name", "A_%s_%s" % (name, aktion))
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    pfade = list(task.get_editor_property("imported_object_paths"))
    anim = eal.load_asset("%s/A_%s_%s" % (ziel, name, aktion))
    laenge = unreal.AnimationLibrary.get_sequence_length(anim) if isinstance(anim, unreal.AnimSequence) else -1
    log("ersetzt %s_%s: %.2f s %s" % (name, aktion, laenge, pfade))


for arg in sys.argv[1:]:
    n, aktionen = arg.split(":")
    for a in aktionen.split(","):
        ersetzen(n, a)
