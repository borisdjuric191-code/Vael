# Albruns Wurzelpfad at the Urbaum of the Wurzelforst: a sleeping root knot south-west of the tree (towards the camera) in
# L_Wurzelforst_Blockout. It goes into the open world L_Vael with PortWurzelforstToWelt.py, like everything of the blockout.
#
# - The knot sleeps until the player touches it once: then it wakes (story flag Wurzelpfad.Urbaum, a notice), glows warm and
#   from then on carries the player through the root tunnel into the refugium L_Urbaum (arrival at its PlayerStart).
# - The way back: L_Urbaum has its own knot; this script writes where it lands in the open world into
#   Scripts/Data/Refugium/urbaum_rueckweg.json (world cm, the blockout point turned like PortWurzelforstToWelt.to_world).
#   BuildUrbaumRefugium.py reads it, so run that after this one.
# Everything it adds is tagged UrbaumWurzelpfad; rerunning replaces only that.
#
# Order (editor closed): PlaceUrbaumWurzelpfad.py -> BuildUrbaumRefugium.py -> PortWurzelforstToWelt.py
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/PlaceUrbaumWurzelpfad.py" -unattended -nosplash

import json
import math
import os

import unreal

LEVEL_PATH = "/Game/Vael/Maps/L_Wurzelforst_Blockout"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RETURN_DATA = os.path.join(ROOT, "Scripts", "Data", "Refugium", "urbaum_rueckweg.json")
TAG = "UrbaumWurzelpfad"
FOLDER = "Wurzelforst/3_Ewiger_Hain/Wurzelpfad"
# In the blockout the world's south-west is (-1, +1): the port turns x_world = 250000 - y, y_world = x + 175100
TOWARD_CAMERA = (-math.sqrt(0.5), math.sqrt(0.5))
DISTANCE = 2200.0     # cm from the trunk axis, beyond the roots (12.4 m) and the fairy ring
ARRIVAL = 420.0       # cm further out, where the player stands after coming back

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def log(message):
    unreal.log_warning("[UrbaumWurzelpfad] " + message)


def trace(world, start, end):
    hit = unreal.SystemLibrary.line_trace_single(world, start, end, unreal.TraceTypeQuery.ECC_VISIBILITY, True, [],
                                                 unreal.DrawDebugTrace.NONE, True)
    values = hit.to_tuple() if hit is not None else None
    return values[4] if values and values[0] else None


def tagged(actor, label):
    actor.set_folder_path(FOLDER)
    actor.set_actor_label(label)
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    return actor


def main():
    world = unreal.EditorLoadingAndSavingUtils.load_map(LEVEL_PATH)
    level_actors = actors.get_all_level_actors()
    removed = 0
    for actor in level_actors:
        if unreal.Name(TAG) in actor.get_editor_property("tags"):
            actors.destroy_actor(actor)
            removed += 1
    tree = next((a for a in actors.get_all_level_actors() if {"TRIPO_1", "MODELL"} <= {str(t) for t in a.tags}), None)
    if tree is None:
        unreal.log_error("[UrbaumWurzelpfad] no Urbaum (TRIPO_1) in " + LEVEL_PATH)
        return
    centre = tree.get_actor_location()
    x = centre.x + TOWARD_CAMERA[0] * DISTANCE
    y = centre.y + TOWARD_CAMERA[1] * DISTANCE
    ground = trace(world, unreal.Vector(x, y, centre.z + 6000.0), unreal.Vector(x, y, centre.z - 6000.0))
    z = ground.z if ground is not None else centre.z
    yaw = math.degrees(math.atan2(-TOWARD_CAMERA[1], -TOWARD_CAMERA[0]))  # the arch opens towards the camera

    gate = tagged(actors.spawn_actor_from_class(unreal.VaelCaveEntrance, unreal.Vector(x, y, z + 100.0)), "Wurzelpfad (Refugium am Urbaum)")
    for key, value in (("target_level", "L_Urbaum"), ("return_place", unreal.Vector2D(0.0, 0.0)),
                       ("message", unreal.Text("Refugium am Urbaum")), ("mouth_radius", 140.0), ("hint_radius", 480.0),
                       ("hint", unreal.Text("Albruns Wurzelpfad führt hinauf ins Refugium am Urbaum")),
                       ("required_flag", "Wurzelpfad.Urbaum"),
                       ("locked_hint", unreal.Text("Ein Wurzelknoten schläft hier. Vielleicht weckt ihn eine Berührung.")),
                       ("wakes_on_touch", True),
                       ("wake_message", unreal.Text("Der Wurzelknoten erwacht. Albruns Wurzelpfad zum Refugium ist offen.")),
                       ("root_tunnel", True)):
        gate.set_editor_property(key, value)

    arch = unreal.load_asset("/Game/Vael/Requisiten/Wurzelforst/Wurzelbogen/SM_Wurzelbogen")
    if arch is not None:
        knot = tagged(actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, z - 10.0), unreal.Rotator(0.0, 0.0, yaw)),
                      "Wurzelknoten")
        knot.static_mesh_component.set_static_mesh(arch)
        knot.set_actor_scale3d(unreal.Vector(0.5, 0.5, 0.5))
        knot.static_mesh_component.set_collision_profile_name("NoCollision")
    disc = tagged(actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, z + 2.0)), "Wurzelmund")
    disc.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cylinder"))
    disc.static_mesh_component.set_material(0, unreal.load_asset("/Game/Vael/Wurzelforst/Blockout/Materialien/MI_WF_Dunkel"))
    disc.set_actor_scale3d(unreal.Vector(2.4, 2.4, 0.04))
    disc.static_mesh_component.set_collision_profile_name("NoCollision")
    unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL_PATH)

    # where the way back lands, in L_Vael (world cm)
    bx = x + TOWARD_CAMERA[0] * ARRIVAL
    by = y + TOWARD_CAMERA[1] * ARRIVAL
    back = {"ziel": "L_Vael", "ort": [round(250000.0 - by, 1), round(bx + 175100.0, 1)],
            "blockout_knoten": [round(x, 1), round(y, 1), round(z, 1)]}
    os.makedirs(os.path.dirname(RETURN_DATA), exist_ok=True)
    with open(RETURN_DATA, "w", encoding="utf-8") as f:
        json.dump(back, f, indent=2)
    log("knot at blockout ({:.0f}, {:.0f}, {:.0f}), ground {}; way back lands at world {} ({} old removed)".format(
        x, y, z, "found" if ground is not None else "NOT found", back["ort"], removed))


main()
