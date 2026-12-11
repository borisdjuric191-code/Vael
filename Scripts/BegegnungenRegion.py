"""11.12.2026 (Boris: "viele Kreaturen in falschen Regionen"): binds each encounter director of L_Vael to its land.
The Wurzelforst director (Rankenluchs, Spannhornkaefer, Schleieraffe, Distelspinne) sent its packs everywhere since all
regions share one map; the coast director (Kettenkrabben) stays everywhere on purpose.
    UnrealEditor-Cmd.exe C:/Projekte/Vael/Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BegegnungenRegion.py" -unattended -nosplash
"""
import unreal

WELT = "/Game/Vael/Maps/L_Vael"
LAENDER = {"DA_Begegnungen_Wurzelforst": ["Wurzelforst"], "DA_Begegnungen_Kueste": []}


def log(text):
    unreal.log_warning("[BegegnungenRegion] " + text)


def main():
    if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(WELT):
        log("konnte L_Vael nicht laden")
        return
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
        if not isinstance(a, unreal.VaelEncounterDirector):
            continue
        table = a.get_editor_property("table")
        name = table.get_name() if table else ""
        if name not in LAENDER:
            log("NOTE unbekannte Tabelle {} an {}".format(name, a.get_actor_label()))
            continue
        a.modify()
        a.set_editor_property("only_in_lands", LAENDER[name])
        log("{} ({}): nur in {}".format(a.get_actor_label(), name, LAENDER[name] or "überall"))
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    unreal.EditorLoadingAndSavingUtils.save_map(world, WELT)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)


main()
