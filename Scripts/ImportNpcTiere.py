"""08.12.2026: imports the NPC animals of the regions (Vael_Quellen/<Region>_Tiere/<Name>/02_tripo/*.fbx, Tripo models of
08.12.) as /Game/Vael/Tiere/<Region>/<Model>/SM_Tier_<Model> with their own textures and material, Nanite on, no collision.
Writes the sizes to Scripts/Data/Tiere/tiere_masse.json (Scripts/PlaceNpcTiere.py reads them).
11.12.2026: VAEL_TIERE_REGION=Eisenschlund imports only that region and keeps the other entries of tiere_masse.json.
DREHEN turns a model whose Tripo pose stands wrong (the Kernerzfalter hangs like a pinned moth, wings upright).
    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Scripts/ImportNpcTiere.py -unattended -nosplash
"""
import glob
import json
import os

import unreal

QUELLE = "C:/Projekte/Vael_Quellen"
ZIEL = "/Game/Vael/Tiere"
MASSE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Data", "Tiere", "tiere_masse.json")
eal = unreal.EditorAssetLibrary
NUR = os.environ.get("VAEL_TIERE_REGION", "")
# model: rotation at import (roll -90 lays the upright moth flat, back up, head to +Y of Blender)
MODELL = os.environ.get("VAEL_TIERE_MODELL", "")
DREHEN = {"Kernerzfalter": unreal.Rotator(roll=-90.0, pitch=0.0, yaw=0.0)}


def log(text):
    unreal.log_warning("[NpcTiere] " + text)


def quellen():
    return sorted(glob.glob(QUELLE + "/" + (NUR or "*") + "_Tiere/" + (MODELL or "*") + "/02_tripo/*.fbx"))


def import_one(fbx):
    name = os.path.splitext(os.path.basename(fbx))[0]
    region = os.path.basename(os.path.dirname(os.path.dirname(os.path.dirname(fbx)))).replace("_Tiere", "")
    ordner = ZIEL + "/" + region + "/" + name
    if eal.does_directory_exist(ordner):
        eal.delete_directory(ordner)
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("import_materials", True)
    ui.set_editor_property("import_textures", True)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    sm = ui.get_editor_property("static_mesh_import_data")
    sm.set_editor_property("combine_meshes", True)
    sm.set_editor_property("auto_generate_collision", False)
    sm.set_editor_property("generate_lightmap_u_vs", False)
    if name in DREHEN:
        sm.set_editor_property("import_rotation", DREHEN[name])
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", fbx)
    task.set_editor_property("destination_path", ordner)
    task.set_editor_property("destination_name", "SM_Tier_" + name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = eal.load_asset(ordner + "/SM_Tier_" + name)
    if mesh is None:
        log("kein Mesh fuer " + name)
        return name, None
    try:
        nan = mesh.get_editor_property("nanite_settings")
        nan.set_editor_property("enabled", True)
        mesh.set_editor_property("nanite_settings", nan)
    except Exception as error:  # noqa: BLE001
        log("Nanite: %s" % error)
    eal.save_loaded_asset(mesh)
    box = mesh.get_bounding_box()
    size = [box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z]
    material = mesh.get_material(0)
    log("%s: %.0f x %.0f x %.0f cm, Material %s" % (name, size[0], size[1], size[2], material.get_name() if material else "-"))
    return name, {"min": [box.min.x, box.min.y, box.min.z], "max": [box.max.x, box.max.y, box.max.z],
                  "mesh": mesh.get_path_name().split(".")[0], "material": material.get_path_name().split(".")[0] if material else ""}


def main():
    masse = json.load(open(MASSE, encoding="utf-8")) if NUR and os.path.exists(MASSE) else {}
    for fbx in quellen():
        name, data = import_one(fbx)
        if data:
            masse[name] = data
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    os.makedirs(os.path.dirname(MASSE), exist_ok=True)
    with open(MASSE, "w", encoding="utf-8") as handle:
        json.dump(masse, handle, indent=1, sort_keys=True)
    log("fertig: %d Modelle" % len(masse))


main()
