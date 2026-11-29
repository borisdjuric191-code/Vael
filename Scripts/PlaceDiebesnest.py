# The Diebesnest of the Schleieraffen (Boris 29.11.: the Langfinger-Kluft "wie die anderen im Spiel"): a hollow stump just outside
# the palisade of the Lager der Ueberlebenden, south-east, where the monkeys hoard what they steal from the camp. Searching it
# gives the hoard (Schleierpelz, Klammerfinger, ...) once per save and every engineer the four plans of the Langfinger-Kluft
# (C++ AVaelThiefNest). Placed relative to the campfire in both maps that hold the camp, like PlaceLagerSchmiede.py.
# Only adds one actor; idempotent by the tag VaelDiebesnest.
#
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/PlaceDiebesnest.py" -unattended -nosplash
import unreal

LEVELS = [
    ("/Game/Vael/Maps/L_Aschenmark", "Lager", False),
    ("/Game/Vael/Maps/L_Vael", "Kesselgrund (aus L_Aschenmark)/Lager", True),
]
TAG = "VaelDiebesnest"
# cm from the fire (+X east, +Y north): outside the palisade (~8.7 m), away from the gate in the north-west
SPOT = (880.0, -860.0)

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def log(message):
    unreal.log_warning("[Diebesnest] " + message)


def world():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()


def ground(x, y, z_hint):
    hit = unreal.SystemLibrary.line_trace_single(world(), unreal.Vector(x, y, z_hint + 400.0), unreal.Vector(x, y, z_hint - 800.0),
                                                 unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    if hit is not None and hit.to_tuple()[0]:
        return hit.to_tuple()[4].z
    return z_hint


def place(level, camp_folder, partitioned):
    if not levels.load_level(level):
        log("could not load " + level)
        return
    if partitioned:
        descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
        unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    everything = actors.get_all_level_actors()
    old = [a for a in everything if unreal.Name(TAG) in a.get_editor_property("tags")]
    for actor in old:
        actors.destroy_actor(actor)
    fires = [a for a in everything if a.get_actor_label() == "Lagerfeuer" and str(a.get_folder_path()) == camp_folder]
    if not fires:
        log("{}: campfire not found".format(level))
        return
    fire = fires[0].get_actor_location()
    x, y = fire.x + SPOT[0], fire.y + SPOT[1]
    z = ground(x, y, fire.z)
    nest = actors.spawn_actor_from_class(unreal.VaelThiefNest, unreal.Vector(x, y, z - 4.0), unreal.Rotator(0.0, 0.0, 35.0))
    nest.set_folder_path(camp_folder + "/Kulisse/Diebesnest")
    nest.set_actor_label("Diebesnest (Schleieraffen)")
    nest.set_editor_property("tags", [unreal.Name(TAG)])
    unreal.EditorLoadingAndSavingUtils.save_map(world(), level)
    if partitioned:
        unreal.EditorLoadingAndSavingUtils.save_dirty_packages(False, True)
    log("{}: {} old removed, nest at {:.0f} {:.0f} {:.0f}".format(level, len(old), x, y, z))


for level_path, camp, wp in LEVELS:
    place(level_path, camp, wp)
