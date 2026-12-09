# Nur noch eine Karte (Boris 09.12.2026, "Ja, umstellen"): löscht die alten Werkstatt-, Innen- und Probekarten. Ihr Inhalt steckt in
# L_Vael (Regionen per Port, Glutkammer und Seherturm seit heute über Scripts/vael_einbau.py); die Git-Historie behält sie.
# Dazu einmal der Ankunftspunkt in der Halle des Urbaums für VaelWurzelpfad Urbaum (BuildUrbaumRefugium.py setzt ihn künftig selbst).
# L_Kreaturentest bleibt: die Kreaturenfabrik macht dort ihre Testbilder.
import unreal

editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assets = unreal.EditorAssetLibrary
WELT = "/Game/Vael/Maps/L_Vael"
WEG = [
    "/Game/Vael/Maps/Refugium/L_Urbaum",
    "/Game/Vael/Maps/Refugium/L_Glutkammer",
    "/Game/Vael/Maps/Seherturm/L_Seherturm",
    "/Game/Vael/Maps/Hoehlen/L_Eisenschlund",
    "/Game/Vael/Maps/L_Aschenmark",
    "/Game/Vael/Maps/L_Wurzelforst_Blockout",
    "/Game/Vael/Maps/L_Weltprobe",
    "/Game/Vael/Maps/L_Weltprobe_HLODLayer_Instanced",
    "/Game/Vael/Maps/L_Weltprobe_HLODLayer_Merged",
    "/Game/Vael/Maps/Test/L_GlutkammerProbe",
    "/Game/Vael/Maps/Test/L_KulissenProbe",
    "/Game/Vael/Maps/Test/L_TripoHumanoidTest",
]


def log(message):
    unreal.log_warning("[AlteKarten] " + str(message))


if not levels.load_level(WELT):
    raise RuntimeError("L_Vael nicht geladen")
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
alle = editor.get_all_level_actors()
if not any(unreal.Name("VaelAnkunft_Urbaum") in a.get_editor_property("tags") for a in alle):
    for a in alle:
        if (isinstance(a, unreal.VaelCaveEntrance) and unreal.Name("UrbaumRefugium") in a.get_editor_property("tags")
                and a.get_editor_property("bInLevel") and a.get_actor_location().z < 8000.0):
            ziel = a.get_editor_property("destination")
            p = editor.spawn_actor_from_class(unreal.TargetPoint, ziel, unreal.Rotator(0, 0, 0))
            p.set_actor_label("Ankunft Urbaum")
            p.set_folder_path(str(a.get_folder_path()))
            p.set_editor_property("tags", [unreal.Name("UrbaumRefugium"), unreal.Name("VaelAnkunft_Urbaum")])
            log("Ankunft Urbaum bei {}".format(ziel))
            break
unreal.EditorLoadingAndSavingUtils.save_map(world, WELT)
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)

# eine leere Karte offen, damit keine der zu löschenden geladen ist
unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
for path in WEG:
    if assets.does_asset_exist(path):
        log("{}: {}".format(path, "gelöscht" if assets.delete_asset(path) else "NICHT gelöscht"))
    else:
        log("{}: gibt es nicht".format(path))
