# Die Ankunftspunkte der Refugien (Tag VaelAnkunft_<Ort>) immer geladen: der Cheat VaelWurzelpfad sucht sie von überall (09.12.2026)
import unreal

editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/Vael/Maps/L_Vael")
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
n = 0
for a in editor.get_all_level_actors():
    if any(str(t).startswith("VaelAnkunft_") for t in a.get_editor_property("tags")):
        a.modify()
        a.set_editor_property("is_spatially_loaded", False)
        n += 1
        unreal.log_warning("[Ankunft] {} bei {}".format(a.get_actor_label(), a.get_actor_location()))
unreal.EditorLoadingAndSavingUtils.save_map(world, "/Game/Vael/Maps/L_Vael")
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
unreal.log_warning("[Ankunft] {} Punkte immer geladen".format(n))
