"""10.12.2026: after Tools/Welt/aschenmark_pfade.py drew roads anew (T_AM_Wege.png, AM_Pfade.json): imports the road mask
into the ground material of the Aschenmark (same settings as BuildAschenmarkBoden.py, without rebuilding the material)
and clears scatter and stray stones off the named roads, so nothing stands on the new path.

    VAEL_WEGE=Teichpfad   the roads of AM_Pfade.json to clear (comma separated, default: Teichpfad)
    UnrealEditor-Cmd.exe C:/Projekte/Vael/Vael.uproject -run=pythonscript -script=C:/Projekte/Vael/Scripts/AschenmarkWegeNeu.py -unattended -nosplash -AllowCommandletRendering
Afterwards PlaceAschenmarkKulisse.py (lanterns along the roads) and PlaceAschenmarkNidAdern.py (veins hide at roads) again.
"""
import json
import math
import os

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(ROOT, "Scripts", "Data", "Welt")
WELT = "/Game/Vael/Maps/L_Vael"
WORLD_FOLDER = "/Game/Vael/Welt"
NAMES = [n.strip() for n in os.environ.get("VAEL_WEGE", "Teichpfad").split(",") if n.strip()]
HALF = {"haupt": 2.4, "neben": 1.6, "pfad": 0.9}       # as aschenmark_pfade.py draws them (m)
CLEAR = ("Ausbau/Streuung", "Fuellung", "Bodendetail")
assets = unreal.EditorAssetLibrary


def log(text):
    unreal.log_warning("[WegeNeu] " + text)


def import_mask():
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(DATA, "T_AM_Wege.png"))
    task.set_editor_property("destination_path", WORLD_FOLDER)
    task.set_editor_property("destination_name", "T_AM_Wege")
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    masks = unreal.load_asset(WORLD_FOLDER + "/T_AM_Wege")
    masks.set_editor_property("srgb", False)
    masks.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    masks.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    masks.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    masks.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    assets.save_loaded_asset(masks, False)
    log("T_AM_Wege eingespielt")


def distance_to(line, x, y):
    best = 1e9
    for (ax, ay), (bx, by) in zip(line[:-1], line[1:]):
        dx, dy = bx - ax, by - ay
        t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / max(dx * dx + dy * dy, 1e-6)))
        best = min(best, math.hypot(ax + dx * t - x, ay + dy * t - y))
    return best


def main():
    import_mask()
    roads = [w for w in json.load(open(os.path.join(DATA, "AM_Pfade.json"), encoding="utf-8"))["wege"] if w["name"] in NAMES]
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(WELT)
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    gone = {}
    for road in roads:
        line = road["points"]
        xs, ys = [p[0] for p in line], [p[1] for p in line]
        reach = HALF[road["kind"]] + 1.0
        box = (min(xs) - reach, min(ys) - reach, max(xs) + reach, max(ys) + reach)
        for a in editor.get_all_level_actors():
            if a is None or not isinstance(a, unreal.StaticMeshActor):
                continue
            folder = str(a.get_folder_path())
            if not folder.startswith(CLEAR):
                continue
            p = a.get_actor_location()
            x, y = p.x / 100.0, p.y / 100.0
            if not (box[0] <= x <= box[2] and box[1] <= y <= box[3]):
                continue
            if distance_to(line, x, y) < reach:
                gone[folder] = gone.get(folder, 0) + 1
                editor.destroy_actor(a)
        log("{}: {} Punkte geprüft".format(road["name"], len(line)))
    log("vom Weg entfernt: {}".format(gone))
    unreal.EditorLoadingAndSavingUtils.save_map(world, WELT)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("fertig")


main()
