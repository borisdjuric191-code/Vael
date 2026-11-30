"""Brings new weights of the Orden figures into Unreal (orden_gewichte.py, 2026-11-30): imports export/SK_<Name>.fbx
over the existing skeletal mesh SK_<Name> (same skeleton, no animations, no textures) and gives it its material
instance again. The animations and textures already in Unreal are left alone.

Overwrites existing Content assets: only with Boris' OK. Run with the editor closed:
  UnrealEditor-Cmd.exe <Vael.uproject> -run=pythonscript -script="<this file> O_Pilger O_Wachsmund ..."
"""
import os
import sys

import unreal

QUELLEN = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))),
                       "Vael_Quellen")
eal = unreal.EditorAssetLibrary
NORMALEN = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS


def log(text):
    unreal.log_warning("[Nachtwesen] " + text)


def neu_importieren(name):
    ziel = "/Game/Vael/Kreaturen/Orden/%s" % name
    sk_pfad = "%s/SK_%s" % (ziel, name)
    skm = eal.load_asset(sk_pfad)
    if skm is None:
        log("%s fehlt - erst 05_unreal_import.py" % sk_pfad)
        return
    skelett = skm.get_editor_property("skeleton")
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
    ui.skeletal_mesh_import_data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.IGNORE)
    ui.skeletal_mesh_import_data.set_editor_property("convert_scene", True)
    # the normals from Blender: Unreal's own ones split at the seams of the Tripo pieces and lit them up as thin
    # white lines on the robes (2026-11-30)
    ui.skeletal_mesh_import_data.set_editor_property("normal_import_method", NORMALEN)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(QUELLEN, "Orden", name[2:], "export", "SK_%s.fbx" % name))
    task.set_editor_property("destination_path", ziel)
    task.set_editor_property("destination_name", "SK_" + name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    task.set_editor_property("options", ui)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    log("neu importiert: %s" % list(task.get_editor_property("imported_object_paths")))
    skm = eal.load_asset(sk_pfad)
    mi = eal.load_asset("%s/MI_%s" % (ziel, name))
    if skm is not None and mi is not None:
        mats = list(skm.get_editor_property("materials"))
        for slot in mats:
            slot.set_editor_property("material_interface", mi)
        skm.modify()
        skm.set_editor_property("materials", mats)
    eal.save_asset(sk_pfad, only_if_is_dirty=False)
    if skm is not None:
        log("%s: Skelett %s, Materialplaetze %d" % (name, skm.get_editor_property("skeleton").get_name(),
                                                    len(skm.get_editor_property("materials"))))


for n in sys.argv[1:]:
    neu_importieren(n)
