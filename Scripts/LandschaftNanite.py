# Builds the Nanite meshes of all landscapes of L_Vael anew and saves (09.12.2026). The ground draws as Nanite, and a
# height import from a commandlet leaves the old Nanite mesh: the game then shows the old ground (GelaendeImport.py now does
# this itself at the end).
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/LandschaftNanite.py" -AllowCommandletRendering
import unreal

LEVEL = "/Game/Vael/Maps/L_Vael"
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(LEVEL)
descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs if "Landscape" in str(d.native_class)])
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
count = unreal.VaelWorldBuilder.enable_landscape_nanite(world)
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(False, True)
unreal.log_warning("[Nanite] {} Landschaftsteile neu".format(count))
