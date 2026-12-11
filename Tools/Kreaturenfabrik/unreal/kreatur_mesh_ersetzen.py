"""Kreaturenfabrik 2: tauscht nur das Skeletal Mesh einer fertigen Kreatur aus (neue Gewichte, geschnittene Brücken).
Skelett, Animationen, Physik-Asset, Materialien und alle Bezüge (Data Assets, Blueprints) bleiben, weil das Mesh am
selben Pfad ersetzt wird. Danach bekommt es seine alten Materialien und sein altes Physik-Asset zurück.

Editor geschlossen:
  UnrealEditor-Cmd.exe <Vael.uproject> -run=pythonscript -script="<diese Datei> <Asset-Ordner> <FBX> [farben]"
  z. B. /Game/Vael/Kreaturen/Wurzelforst/Rudelfuehrer C:/Projekte/Vael_Quellen/Rudelfuehrer/export/SK_Rudelfuehrer.fbx farben
"""
import os
import sys

import unreal

eal = unreal.EditorAssetLibrary


def log(t):
    unreal.log("KREATUR_ERSETZEN " + t)


args = [a for a in sys.argv[1:] if not a.startswith("-")]
ordner, fbx = args[0], args[1]
farben = "farben" in args
name = os.path.splitext(os.path.basename(fbx))[0]  # SK_<Name>
pfad = "%s/%s" % (ordner, name)
alt = eal.load_asset(pfad)
skelett = alt.get_editor_property("skeleton")
physik = alt.get_editor_property("physics_asset")
materialien = [(m.get_editor_property("material_slot_name"), m.get_editor_property("material_interface"))
               for m in alt.get_editor_property("materials")]
log("vorher: Skelett %s, Physik %s, Materialien %s" % (skelett.get_name(), physik.get_name() if physik else None,
                                                        [(str(n), mi.get_name() if mi else None) for n, mi in materialien]))

ui = unreal.FbxImportUI()
ui.set_editor_property("import_mesh", True)
ui.set_editor_property("import_as_skeletal", True)
ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
ui.set_editor_property("skeleton", skelett)
ui.set_editor_property("import_materials", False)
ui.set_editor_property("import_textures", False)
ui.set_editor_property("import_animations", False)
ui.set_editor_property("create_physics_asset", False)
ui.skeletal_mesh_import_data.set_editor_property("import_morph_targets", False)
ui.skeletal_mesh_import_data.set_editor_property(
    "vertex_color_import_option", unreal.VertexColorImportOption.REPLACE if farben else unreal.VertexColorImportOption.IGNORE)
ui.skeletal_mesh_import_data.set_editor_property("convert_scene", True)
task = unreal.AssetImportTask()
task.set_editor_property("filename", fbx)
task.set_editor_property("destination_path", ordner)
task.set_editor_property("destination_name", name)
task.set_editor_property("replace_existing", True)
task.set_editor_property("automated", True)
task.set_editor_property("save", False)
task.set_editor_property("options", ui)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
log("importiert: %s" % list(task.get_editor_property("imported_object_paths")))

neu = eal.load_asset(pfad)
slots = list(neu.get_editor_property("materials"))
nach_name = {str(n): mi for n, mi in materialien}
for i, s in enumerate(slots):
    mi = nach_name.get(str(s.get_editor_property("material_slot_name")))
    if mi is None and i < len(materialien):
        mi = materialien[i][1]
    if mi is not None:
        s.set_editor_property("material_interface", mi)
neu.set_editor_property("materials", slots)
if physik:
    neu.set_editor_property("physics_asset", physik)
eal.save_asset(pfad, only_if_is_dirty=False)
# Interchange legt beim Ersetzen manchmal ein eigenes Skelett oder Physik-Asset daneben an: melden, nicht löschen
for p in eal.list_assets(ordner, recursive=False):
    kurz = p.split(".")[-1]
    if kurz.startswith(name) and kurz not in (name, name + "_Skeleton", name + "_PhysicsAsset"):
        log("neues Asset daneben (bitte prüfen): " + p)
neu = eal.load_asset(pfad)
log("nachher: Skelett %s, Physik %s, Materialien %s, Punkte %d" % (
    neu.get_editor_property("skeleton").get_name(),
    neu.get_editor_property("physics_asset").get_name() if neu.get_editor_property("physics_asset") else None,
    [(str(m.get_editor_property("material_slot_name")), m.get_editor_property("material_interface").get_name()
      if m.get_editor_property("material_interface") else None) for m in neu.get_editor_property("materials")],
    neu.get_num_vertices(0) if hasattr(neu, "get_num_vertices") else -1))
