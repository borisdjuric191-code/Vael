# Merges the edit layers of all landscapes of L_Vael, builds their Nanite meshes anew and saves (09.12.2026).
# The import (GelaendeImport.py, a commandlet) writes into the base edit layer; the final heightmap the game draws and Nanite
# is built from is merged on the GPU and read back over the next editor frames, which a commandlet never runs: the game kept
# the old ground. So this runs in the full editor without a window, lets it tick, then builds and saves and quits:
#   UnrealEditor.exe Vael.uproject -ExecutePythonScript="C:/Projekte/Vael/Scripts/LandschaftNanite.py" -unattended -nosplash
import unreal

LEVEL = "/Game/Vael/Maps/L_Vael"
FRAMES = 300


def log(text):
    unreal.log_warning("[Nanite] " + text)


unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(LEVEL)
descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs if "Landscape" in str(d.native_class)])
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
landscapes = [a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Landscape)]
for landscape in landscapes:
    landscape.force_layers_full_update()
log("{} Landschaften zusammengeführt, warte {} Frames".format(len(landscapes), FRAMES))

state = {"frame": 0, "handle": None}


def tick(delta):
    state["frame"] += 1
    if state["frame"] == FRAMES // 2:
        for landscape in landscapes:
            landscape.force_layers_full_update()
    if state["frame"] < FRAMES:
        return
    unreal.unregister_slate_post_tick_callback(state["handle"])
    count = unreal.VaelWorldBuilder.enable_landscape_nanite(world)
    log("{} Landschaftsteile gebaut, speichere".format(count))
    # the landscape proxies are external actors: they count as map packages
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("{} Landschaftsteile neu".format(count))
    unreal.SystemLibrary.quit_editor()


state["handle"] = unreal.register_slate_post_tick_callback(tick)
