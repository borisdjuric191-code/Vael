"""Imports export/SM_<Name>_Ranke.fbx (tier_ranke.py) next to the creature and gives it the creature's own MI_<Name>.
Editor closed:
    UnrealEditor-Cmd Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Tools/Sturmzinnen/ranke_import.py <Name>"
"""
import sys

import unreal

QUELLEN = "C:/Projekte/Vael_Quellen"
ORDNER = {"Rudelfuehrer": "/Game/Vael/Kreaturen/Wurzelforst/Rudelfuehrer"}


def log(text):
    unreal.log_warning("[Ranke] " + text)


def main():
    assets = unreal.EditorAssetLibrary
    for name in [a for a in sys.argv[1:] if not a.startswith("-")]:
        ziel = ORDNER[name]
        pfad = "{}/SM_{}_Ranke".format(ziel, name)
        if assets.does_asset_exist(pfad):
            assets.delete_asset(pfad)
        ui = unreal.FbxImportUI()
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("import_as_skeletal", False)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        daten = ui.static_mesh_import_data
        daten.set_editor_property("combine_meshes", True)
        daten.set_editor_property("auto_generate_collision", False)
        daten.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
        daten.set_editor_property("generate_lightmap_u_vs", False)
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", "{}/{}/export/SM_{}_Ranke.fbx".format(QUELLEN, name, name))
        task.set_editor_property("destination_path", ziel)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", False)
        task.set_editor_property("options", ui)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        mesh = unreal.load_asset(pfad)
        material = unreal.load_asset("{}/MI_{}".format(ziel, name))
        if mesh is None:
            log("{}: Import fehlgeschlagen".format(name))
            continue
        if material is not None:
            mesh.set_material(0, material)
        assets.save_loaded_asset(mesh, False)
        box = mesh.get_bounding_box()
        log("{}: {} importiert, Hoehe {:.1f} cm, Material {}".format(name, pfad, box.max.z - box.min.z,
                                                                     material.get_name() if material else "-"))


main()
