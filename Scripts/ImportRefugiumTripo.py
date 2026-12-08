"""08.12.2026: imports every Tripo model of the Urbaum refugium (Vael_Quellen/Refugium_*/02_tripo/<Name>.fbx, list in
Vael_Quellen/Refugium_Uebergabe.md) as /Game/Vael/Refugium/Urbaum/Tripo/<Name>/SM_RF_<Name> with its own textures and material.
Nanite on, no collision of their own: walkable geometry stays the simple boxes of BuildUrbaumRefugium.py.
Also the five Hain guardians (Vael_Quellen/Hainwaechter/<Name>/02_tripo) as /Game/Vael/Refugium/Urbaum/Tripo/<Name>/SM_RF_<Name>.
Writes the sizes to Scripts/Data/Refugium/tripo_masse.json (the build script fits every model by them).
    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Scripts/ImportRefugiumTripo.py -unattended -nosplash
"""
import glob
import json
import os

import unreal

QUELLE = "C:/Projekte/Vael_Quellen"
ZIEL = "/Game/Vael/Refugium/Urbaum/Tripo"
MASSE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Data", "Refugium", "tripo_masse.json")
eal = unreal.EditorAssetLibrary


def log(text):
    unreal.log_warning("[RefugiumTripo] " + text)


def quellen():
    found = sorted(glob.glob(QUELLE + "/Refugium_*/02_tripo/*.fbx"))
    found += sorted(glob.glob(QUELLE + "/Hainwaechter/*/02_tripo/*.fbx"))
    return found


def import_one(fbx):
    name = os.path.splitext(os.path.basename(fbx))[0]
    ordner = ZIEL + "/" + name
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
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", fbx)
    task.set_editor_property("destination_path", ordner)
    task.set_editor_property("destination_name", "SM_RF_" + name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = eal.load_asset(ordner + "/SM_RF_" + name)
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
    # VAEL_NUR="A,B": import only these models and keep the sizes of all others
    nur = [x for x in os.environ.get("VAEL_NUR", "").split(",") if x]
    masse = {}
    if nur and os.path.exists(MASSE):
        masse = json.load(open(MASSE, encoding="utf-8"))
    for fbx in quellen():
        if nur and os.path.splitext(os.path.basename(fbx))[0] not in nur:
            continue
        name, data = import_one(fbx)
        if data:
            masse[name] = data
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    os.makedirs(os.path.dirname(MASSE), exist_ok=True)
    with open(MASSE, "w", encoding="utf-8") as handle:
        json.dump(masse, handle, indent=1, sort_keys=True)
    log("fertig: %d Modelle" % len(masse))


main()
