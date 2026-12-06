"""
Die Drachenbrut in der Olmgrotte (Geflutete Stollen, Eisenschlund; Nachtziel 06.12.2026): an jeden "Platz fuer Gegner"
der Olmgrotte (TargetPoint, Tag VaelHoehleGegner, gesetzt von Scripts/BuildHoehle.py) ein AVaelCreatureSpawner mit
Grottenulm-Stufen: meist Jungdrachen und Jugend (halb rosa, halb weissblau, das waehlt das Spiel), am tiefsten Platz
ein erwachsener (Schatten oder Licht im Wechsel). Tag VaelGrottenulm, ein neuer Lauf ersetzt nur diese.
  UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Scripts/PlaceGrottenulm.py
"""
import unreal

LEVEL = "/Game/Vael/Maps/L_Vael"
TAG = "VaelGrottenulm"
FOLDER = "Eisenschlund/Grottenulm"
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def log(text):
    unreal.log_warning("[Grottenulm] " + text)


def main():
    if not levels.load_level(LEVEL):
        log("konnte " + LEVEL + " nicht oeffnen")
        return
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    alle = editor.get_all_level_actors()
    for actor in [a for a in alle if unreal.Name(TAG) in a.get_editor_property("tags")]:
        editor.destroy_actor(actor)
    plaetze = [a for a in alle if isinstance(a, unreal.TargetPoint) and unreal.Name("VaelHoehleGegner") in a.get_editor_property("tags")]
    ordner = sorted({str(a.get_folder_path()) for a in plaetze})
    log("Gegnerplaetze in Hoehlen: %d, Ordner: %s" % (len(plaetze), ", ".join(ordner)))
    olm = [a for a in plaetze if "olm" in str(a.get_folder_path()).lower()]
    if not olm:
        # im Verbund (L_Vael) liegen alle Hoehlenplaetze in einem Ordner: die Region mit dem Tag L_Olmgrotte sagt, welche
        for region in [a for a in alle if unreal.Name("L_Olmgrotte") in a.get_editor_property("tags")]:
            mitte, halb = region.get_actor_bounds(False)
            olm += [a for a in plaetze if abs(a.get_actor_location().x - mitte.x) <= halb.x
                    and abs(a.get_actor_location().y - mitte.y) <= halb.y and abs(a.get_actor_location().z - mitte.z) <= halb.z]
        log("Plaetze in der Region L_Olmgrotte: %d" % len(olm))
    if not olm:
        log("keine Plaetze der Olmgrotte gefunden - nichts gesetzt")
        return
    # deepest place (lowest z, then farthest from the first) gets the adult
    olm.sort(key=lambda a: a.get_actor_location().z)
    erwachsen = [unreal.VaelGrottenulmSchattenData, unreal.VaelGrottenulmLichtData]
    jung = [(unreal.VaelGrottenulmBabyData, 3), (unreal.VaelGrottenulmJugendData, 2)]
    n = 0
    for i, platz in enumerate(olm):
        if i == 0:
            art, anzahl = erwachsen[0], 1
        elif i == len(olm) - 1 and len(olm) > 3:
            art, anzahl = erwachsen[1], 1
        else:
            art, anzahl = jung[i % 2]
        ort = platz.get_actor_location()
        spawner = editor.spawn_actor_from_class(unreal.VaelCreatureSpawner, unreal.Vector(ort.x, ort.y, ort.z + 60.0),
                                                unreal.Rotator(0, 0, 0))
        spawner.set_editor_property("creature_kind", art.static_class())
        spawner.set_editor_property("count", anzahl)
        spawner.set_editor_property("spread", 250.0)
        spawner.set_actor_label("Grottenulm %d" % (i + 1))
        spawner.set_folder_path(FOLDER)
        spawner.set_editor_property("tags", [unreal.Name(TAG)])
        n += 1
    unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("fertig: %d Spawner in der Olmgrotte" % n)


main()
