"""
Importiert den freien Kopf eines Menschen (04_export/SK_<Name>_KopfFrei.fbx aus
Tools/Kreaturenfabrik/blender/vael_mensch_kopf_frei.py) neben seinen Kopf und gibt ihm dessen Material-Instanz.
Den zeigt der Ingenieur, wenn ein ganzer Satz mit hohem Kragen das Gesicht frei lässt (Langfinger, 11.12.2026).

  UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="<dieses Skript> <Ordner>" -unattended -nosplash
"""
import json, os, sys
import unreal
sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from vael_mensch_import import SKELETT, log


def importiere(ordner):
    with open(os.path.join(ordner, "mensch.json"), encoding="utf-8") as f:
        sb = json.load(f)
    name = sb["name"]
    ziel = f"{sb.get('ordner', '/Game/Vael/Characters/Menschen')}/{name}"
    eal = unreal.EditorAssetLibrary
    vorher = set(eal.list_assets(ziel, recursive=False))
    fbx = os.path.join(ordner, "04_export", f"SK_{name}_KopfFrei.fbx")
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    ui.set_editor_property("skeleton", eal.load_asset(SKELETT))
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_animations", False)
    ui.set_editor_property("create_physics_asset", False)
    ui.skeletal_mesh_import_data.set_editor_property("import_morph_targets", True)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", fbx)
    task.set_editor_property("destination_path", ziel)
    task.set_editor_property("destination_name", f"SK_{name}_KopfFrei")
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", ui)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    skm = eal.load_asset(f"{ziel}/SK_{name}_KopfFrei")
    if skm is None:
        raise RuntimeError(f"SK_{name}_KopfFrei wurde nicht angelegt")
    mi = eal.load_asset(f"{ziel}/MI_{name}")
    mats = list(skm.get_editor_property("materials"))
    for index, slot in enumerate(mats):
        slot.set_editor_property("material_interface", mi)
        mats[index] = slot
    skm.modify()
    skm.set_editor_property("materials", mats)
    eal.save_asset(skm.get_path_name(), only_if_is_dirty=False)
    for p in set(eal.list_assets(ziel, recursive=False)) - vorher:
        if not p.split(".")[0].endswith(f"SK_{name}_KopfFrei"):
            eal.delete_asset(p)
            log(f"entfernt: {p}")
    log(f"SK_{name}_KopfFrei mit {mi.get_name() if mi else None}, Morphs {len(skm.get_editor_property('morph_targets'))}")


if __name__ == "__main__":
    importiere(sys.argv[1])
