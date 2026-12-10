# Kettenkrabben in L_Vael (Boris 2026-12-10: "feste Nester, die größer sind, am Strand, und durch das Begegnungssystem noch
# zusätzliche Möglichkeiten, ihnen zu begegnen"). Two parts, both idempotent (tag VaelKrabben):
# - Nests: near-player spawners from Scripts/Data/Welt/Welt_Krabbennester.json (Tools/Welt/krabben_nester.py), 24-32 crabs
#   each (twice that in a fully corrupted region), one swarm per nest. They wake within 65 m, go away unseen beyond 130 m and come back 10 minutes after the defeat.
# - Coast encounters: the data asset DA_Begegnungen_Kueste with one pack of 12-18 crabs that only comes near the deep sea
#   (FVaelEncounterPack::MaxSeaDistance), and a second encounter director that uses it beside the one of the Wurzelforst.
#
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/PlaceKrabbennester.py" -unattended

import json
import os

import unreal

DATA = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Scripts", "Data", "Welt")
LEVEL = "/Game/Vael/Maps/L_Vael"
TAG = "VaelKrabben"
M = 100.0
TABLE_FOLDER = "/Game/Vael/Kreaturen/Begegnungen"
TABLE_NAME = "DA_Begegnungen_Kueste"
NEST_SPREAD = 420.0      # cm: a nest stays within the swarm radius of the crabs (900 cm), so it is one swarm
NEST_RESPAWN = 600.0     # s
NEST_CORRUPTION = 1.0    # a fully corrupted region: twice as many crabs per nest (Boris 2026-12-10)


def log(message):
    unreal.log_warning("[PlaceKrabbennester] " + message)


def make_table():
    assets = unreal.EditorAssetLibrary
    path = TABLE_FOLDER + "/" + TABLE_NAME
    table = unreal.load_asset(path) if assets.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        TABLE_NAME, TABLE_FOLDER, unreal.VaelEncounterTable, unreal.DataAssetFactory())
    pack = unreal.VaelEncounterPack()
    pack.set_editor_property("creature_kind", unreal.VaelChainCrabData.static_class())
    pack.set_editor_property("count", unreal.IntPoint(12, 18))
    pack.set_editor_property("spread", 380.0)
    pack.set_editor_property("weight", 1.0)
    pack.set_editor_property("night_weight", 1.3)
    pack.set_editor_property("ground_height", unreal.Vector2D(20.0, 900.0))
    pack.set_editor_property("max_sea_distance", 6000.0)
    pack.set_editor_property("corruption_count_bonus", 1.0)
    table.set_editor_property("packs", [pack])
    # rarer than the packs inland: the nests are there too; a swarm needs room in the limit
    table.set_editor_property("distance_per_pack", unreal.Vector2D(9000.0, 15000.0))
    table.set_editor_property("max_alive", 60)
    table.set_editor_property("min_ground_height", 20.0)
    table.set_editor_property("sea_level", 0.0)
    table.set_editor_property("sea_depth", 200.0)
    assets.save_loaded_asset(table, False)
    return table


def main():
    nests = json.load(open(os.path.join(DATA, "Welt_Krabbennester.json"), encoding="utf-8"))["nester"]
    table = make_table()
    if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(LEVEL):
        log("could not load " + LEVEL)
        return
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    old = [a for a in actors.get_all_level_actors() if unreal.Name(TAG) in a.get_editor_property("tags")]
    for actor in old:
        actors.destroy_actor(actor)

    kind = unreal.VaelChainCrabData.static_class()
    for n in nests:
        spawner = actors.spawn_actor_from_class(unreal.VaelCreatureSpawner, unreal.Vector(n["x"] * M, n["y"] * M, n["z"] * M + 100.0), unreal.Rotator(0, 0, 0))
        spawner.set_editor_property("creature_kind", kind)
        spawner.set_editor_property("count", n["anzahl"])
        spawner.set_editor_property("spread", NEST_SPREAD)
        spawner.set_editor_property("near_players_only", True)
        spawner.set_editor_property("respawn_seconds", NEST_RESPAWN)
        spawner.set_editor_property("strength", n["staerke"])
        spawner.set_editor_property("corruption_count_bonus", NEST_CORRUPTION)
        spawner.set_folder_path("Gegner/Krabbennester/" + n["region"])
        spawner.set_actor_label("Krabbennest_" + n["kueste"])
        spawner.set_editor_property("tags", [unreal.Name(TAG)])

    director = actors.spawn_actor_from_class(unreal.VaelEncounterDirector, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    director.set_editor_property("table", table)
    director.set_folder_path("Gegner/Begegnungen")
    director.set_actor_label("Begegnungen_Kueste")
    director.set_editor_property("tags", [unreal.Name(TAG)])
    # directors follow the group through the whole world: never streamed out (also the older one of the Wurzelforst)
    for d in actors.get_all_level_actors():
        if isinstance(d, unreal.VaelEncounterDirector):
            d.set_editor_property("is_spatially_loaded", False)
            d.modify()

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(False, True)
    log("{} old removed, {} nests ({} crabs) and the coast director placed".format(len(old), len(nests), sum(n["anzahl"] for n in nests)))


main()
