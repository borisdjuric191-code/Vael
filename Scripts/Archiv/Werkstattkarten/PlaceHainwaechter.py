# The five Hainwächter (tree beings of the Ewiger Hain, Tripo models of 08.12.2026) as resting giants in the Wurzelforst:
# one of each in a wide ring around the Urbaum, and more spread over the forest at known walkable places (the creature
# spots of the kit's WF_Kreaturen.json). They stand still like part of the landscape; each gets a hidden cylinder as its
# collision (the Tripo mesh has none).
# Before: Scripts/ImportRefugiumTripo.py (it imports Vael_Quellen/Hainwaechter/*/02_tripo/*.fbx, about 1 m tall).
# Everything it adds is tagged Hainwaechter (Outliner folder Wurzelforst/Hainwaechter) in L_Wurzelforst_Blockout;
# rerunning replaces only that. PortWurzelforstToWelt.py carries them into L_Vael.
#
# Run with the editor closed:
#   UnrealEditor-Cmd.exe C:/Projekte/Vael/Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/PlaceHainwaechter.py" -unattended -nosplash

import json
import math
import os
import random

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KIT = os.path.join(ROOT, "Blockout", "Vael_Wurzelforst_Blockout")
MASSE = os.path.join(ROOT, "Scripts", "Data", "Refugium", "tripo_masse.json")
LEVEL_PATH = "/Game/Vael/Maps/L_Wurzelforst_Blockout"
TAG = "Hainwaechter"
FOLDER = "Wurzelforst/Hainwaechter"
SEED = 21
SHIFT = 201600.0           # the blockout level stands in the kit's world cm: map pixel * PX - SHIFT (WF_Karte.json world_min)

# name: height in cm, how many out in the forest, radius of the collision as a share of the width
WAECHTER = {
    "Schleierweide": (1000.0, 3, 0.25),
    "Zunderhuene": (700.0, 3, 0.35),
    "Borkenahn": (550.0, 3, 0.35),
    "Moosfels": (400.0, 3, 0.45),
    "Silberlaeufer": (280.0, 4, 0.30),
}
HAIN_RING = (2200.0, 3400.0)   # cm from the Urbaum: outside the fairies (9-14 m) and the roots
URBAUM_FREI = 4500.0           # the forest ones keep this far from the Urbaum
ABSTAND = 5000.0               # and this far from each other
PFAD_FREI = 900.0              # cm off the paths of WF_Pfade.json
PX = 200.0                     # cm per map pixel of WF_Pfade.json (OX/OY already in)

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
rng = random.Random(SEED)
WORLD = [None]


def log(message):
    unreal.log_warning("[PlaceHainwaechter] " + message)


def trace(x, y, z):
    hit = unreal.SystemLibrary.line_trace_single(WORLD[0], unreal.Vector(x, y, z + 20000.0), unreal.Vector(x, y, z - 20000.0),
                                                 unreal.TraceTypeQuery.ECC_VISIBILITY, True, [], unreal.DrawDebugTrace.NONE, True)
    if hit is None:
        return None
    values = hit.to_tuple()
    return values[4].z if values[0] else None


def pfad_punkte():
    """points along the kit's paths in level cm (the giants must not block a way)"""
    try:
        data = json.load(open(os.path.join(KIT, "WF_Pfade.json"), encoding="utf-8"))
    except OSError:
        return []
    punkte = []

    def walk(value):
        if isinstance(value, list) and len(value) >= 2 and all(isinstance(v, (int, float)) for v in value[:2]):
            punkte.append((value[0] * PX - SHIFT, value[1] * PX - SHIFT))
        elif isinstance(value, list):
            for v in value:
                walk(v)
        elif isinstance(value, dict):
            for v in value.values():
                walk(v)
    walk(data)
    return punkte


def stelle(name, x, y, z, yaw, info, masse, folder, number):
    height, _, share = info
    m = masse[name]
    lo, hi = m["min"], m["max"]
    scale = height / (hi[2] - lo[2])
    mesh = unreal.load_asset(m["mesh"])
    actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, z - 15.0), unreal.Rotator(0.0, 0.0, yaw))
    component = actor.static_mesh_component
    component.set_static_mesh(mesh)
    component.set_collision_profile_name("NoCollision")
    component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    actor.set_actor_label("Hainwaechter_{}_{}".format(name, number))
    actor.set_folder_path(folder)
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    # the hidden trunk that holds the player off
    width = max(hi[0] - lo[0], hi[1] - lo[1]) * scale
    radius = max(60.0, width * share)
    block = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, z - 15.0), unreal.Rotator(0.0, 0.0, 0.0))
    block.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder"))
    block.set_actor_scale3d(unreal.Vector(radius / 50.0, radius / 50.0, height * 0.8 / 100.0))
    block.set_actor_location(unreal.Vector(x, y, z - 15.0 + height * 0.4), False, False)
    block.set_actor_hidden_in_game(True)
    block.static_mesh_component.set_visibility(False)
    block.set_actor_label("Hainwaechter_{}_{} Halt".format(name, number))
    block.set_folder_path(folder)
    block.set_editor_property("tags", [unreal.Name(TAG)])
    log("{} {}: {:.0f} {:.0f} {:.0f} m, {:.1f} m hoch".format(name, number, x / 100.0, y / 100.0, z / 100.0, height / 100.0))


def main():
    masse = json.load(open(MASSE, encoding="utf-8"))
    world = unreal.EditorLoadingAndSavingUtils.load_map(LEVEL_PATH)
    WORLD[0] = world
    level_actors = actors.get_all_level_actors()
    removed = 0
    urbaum = None
    for actor in level_actors:
        tags = {str(t) for t in actor.tags}
        if TAG in tags:
            actors.destroy_actor(actor)
            removed += 1
        elif {"TRIPO_1", "MODELL"} <= tags:
            urbaum = actor
    if urbaum is None:
        log("NOTE no Urbaum (TRIPO_1 MODELL) in " + LEVEL_PATH)
        return
    origin = urbaum.get_actor_location()
    count = 0
    # 1) one of each in the Hain, evenly round the tree, looking out over it
    names = list(WAECHTER)
    rng.shuffle(names)
    for i, name in enumerate(names):
        angle = i * 360.0 / len(names) + rng.uniform(-18.0, 18.0) + 30.0
        r = rng.uniform(*HAIN_RING) + WAECHTER[name][0] * 0.4
        x = origin.x + math.cos(math.radians(angle)) * r
        y = origin.y + math.sin(math.radians(angle)) * r
        z = trace(x, y, origin.z)
        if z is None:
            log("NOTE no ground for {} in the Hain".format(name))
            continue
        # they face the tree a little turned, as if keeping watch round it
        stelle(name, x, y, z, angle + 180.0 + rng.uniform(-35.0, 35.0), WAECHTER[name], masse, FOLDER + "/Hain", 1)
        count += 1
    # 2) the others out in the forest, at walkable creature spots, far apart and off the paths
    spots = json.load(open(os.path.join(KIT, "WF_Kreaturen.json"), encoding="utf-8"))["gruppen"]
    spots = [(g["ort"][0], g["ort"][1], g["ort"][2]) for g in spots if g["art"] != "Draculaupe"]
    rng.shuffle(spots)
    pfade = pfad_punkte()
    taken = []
    wanted = [(name, n + 2) for name, info in WAECHTER.items() for n in range(info[1])]
    rng.shuffle(wanted)
    for name, number in wanted:
        for sx, sy, sz in spots:
            x, y = sx + rng.uniform(-600.0, 600.0), sy + rng.uniform(-600.0, 600.0)
            if math.hypot(x - origin.x, y - origin.y) < URBAUM_FREI:
                continue
            if any(math.hypot(x - tx, y - ty) < ABSTAND for tx, ty in taken):
                continue
            if any(math.hypot(x - px, y - py) < PFAD_FREI for px, py in pfade):
                continue
            z = trace(x, y, sz)
            if z is None:
                continue
            taken.append((x, y))
            stelle(name, x, y, z, rng.uniform(0.0, 360.0), WAECHTER[name], masse, FOLDER + "/Wald", number)
            count += 1
            break
        else:
            log("NOTE no free place for {} {}".format(name, number))
    unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL_PATH)
    log("{} Hainwaechter placed ({} old actors removed), {} path points kept free".format(count, removed, len(pfade)))


main()
