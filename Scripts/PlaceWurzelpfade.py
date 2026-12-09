"""09.12.2026: sets Albruns Wurzelpfade (AVaelWurzelpfad, the Tripo gate arch of ImportWurzelpfad.py) into L_Vael.
    Krater       on the Kraterpfad before the crater of the Glutkönigin (Aschenmark), asleep until touched
    Glutkammer   inside the Glutkammer near its arrival, awake from the start (the group's home)
    Urbaum       at the foot of the Urbaum in the Ewiger Hain, asleep until touched
    UrbaumHalle  in the hall inside the Urbaum near its arrival, asleep until touched
Indoors the script looks around the arrival for a free spot with floor under it and nothing within the arch's reach, and makes
the arch smaller under a low ceiling. Every arch is not spatially loaded (the list of destinations must know all of them).
Rerun-safe: removes the arches of the last run first (tag VaelWurzelpfad).
    UnrealEditor-Cmd.exe C:/Projekte/Vael/Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/PlaceWurzelpfade.py" -unattended -nosplash
"""
import json
import math
import os

import unreal

LEVEL_PATH = "/Game/Vael/Maps/L_Vael"
DATA = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Data", "Welt")
TAG = "VaelWurzelpfad"
FOLDER = "Wurzelpfade"
HEIGHT = 520.0

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
WORLD = [None]
notes = []


def log(text):
    unreal.log_warning("[Wurzelpfade] " + text)


def trace(start, end, ignore=()):
    hit = unreal.SystemLibrary.line_trace_single(WORLD[0], start, end, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, list(ignore),
                                                 unreal.DrawDebugTrace.NONE, True)
    if hit is None:
        return None
    t = hit.to_tuple()
    return t[4] if t[0] else None


def floor_at(x, y, z_from, z_to):
    p = trace(unreal.Vector(x, y, z_from), unreal.Vector(x, y, z_to))
    return p.z if p is not None else None


def opening(height):
    """Opening of the model at a height (ImportWurzelpfad measured: 34.5 % of the width, up to 63 % of the height)"""
    width = 0.2726 * height
    return width, unreal.Vector2D(width + 24.0, 0.58 * height), 0.06 * height, width + 110.0


BOXES = []
SKIP = ("TargetPoint", "Light", "Volume", "VaelIndoorLevel", "Landscape", "WorldPartition", "Sky", "Fog", "Atmosphere", "Note",
        "VaelWurzelpfad", "VaelCaveEntrance", "VaelRegion", "PlayerStart", "Emitter", "Niagara", "Decal", "Audio", "Ambient")


def gather(every):
    """Bounds of everything solid that could stand in an arch's way (the collision of loaded cells is not there in the commandlet)"""
    for a in every:
        name = a.get_class().get_name()
        if any(s in name for s in SKIP):
            continue
        origin, extent = a.get_actor_bounds(False)
        if extent.x > 2500.0 or extent.y > 2500.0 or extent.x + extent.y + extent.z < 15.0:
            continue
        BOXES.append((a.get_actor_label(), origin - extent, origin + extent))


def near_boxes(center, reach):
    return [b for b in BOXES if b[1].x - reach < center.x < b[2].x + reach and b[1].y - reach < center.y < b[2].y + reach]


def box_floor(x, y, ref):
    """Top of what lies under a point near a height, or None"""
    tops = [b[2].z for b in BOXES if b[1].x <= x <= b[2].x and b[1].y <= y <= b[2].y and ref - 260.0 <= b[2].z <= ref + 60.0]
    return max(tops) if tops else None


def box_ceiling(x, y, floor):
    bottoms = [b[1].z for b in BOXES if b[1].x <= x <= b[2].x and b[1].y <= y <= b[2].y and b[1].z > floor + 200.0]
    return (min(bottoms) - floor) if bottoms else 99999.0


def free(center, yaw, height, report=None):
    """Nothing stands in the arch's footprint (its rotated rectangle, as a box around it) between ankle and top"""
    a = math.radians(yaw)
    half_w = 0.79 * height * 0.5 + 40.0
    half_d = 0.38 * height * 0.5 + 60.0
    ex = abs(math.cos(a)) * half_d + abs(math.sin(a)) * half_w
    ey = abs(math.sin(a)) * half_d + abs(math.cos(a)) * half_w
    for label, lo, hi in near_boxes(center, max(ex, ey)):
        if lo.x < center.x + ex and hi.x > center.x - ex and lo.y < center.y + ey and hi.y > center.y - ey                 and lo.z < center.z + height and hi.z > center.z + 35.0:
            if report is not None:
                report.append(label)
            return False
    return True


def clear_line(a, b, z):
    steps = int(max(abs(b.x - a.x), abs(b.y - a.y)) / 50.0) + 1
    boxes = near_boxes(unreal.Vector((a.x + b.x) * 0.5, (a.y + b.y) * 0.5, z), 1200.0)
    for k in range(steps + 1):
        x = a.x + (b.x - a.x) * k / steps
        y = a.y + (b.y - a.y) * k / steps
        for _, lo, hi in boxes:
            if lo.x <= x <= hi.x and lo.y <= y <= hi.y and lo.z <= z <= hi.z:
                return False
    return True


def find_indoor(arrival):
    """A free spot 4..9 m around the arrival with floor at its height, facing the arrival"""
    ground = box_floor(arrival.x, arrival.y, arrival.z + 20.0)
    if ground is None:
        notes.append("kein Boden unter der Ankunft")
        return None
    arrival = unreal.Vector(arrival.x, arrival.y, ground)
    for radius in (550.0, 700.0, 850.0, 450.0):
        for step in range(24):
            angle = step * 15.0
            a = math.radians(angle)
            x, y = arrival.x + math.cos(a) * radius, arrival.y + math.sin(a) * radius
            z = box_floor(x, y, ground + 20.0)
            if z is None or abs(z - ground) > 60.0:
                continue
            center = unreal.Vector(x, y, z)
            if not clear_line(arrival, center, ground + 120.0):
                continue
            yaw = math.degrees(math.atan2(arrival.y - y, arrival.x - x))
            height = min(HEIGHT, box_ceiling(x, y, z) - 80.0)
            if height < 380.0:
                continue
            if free(center, yaw, height):
                return center, yaw, height
    return None


def find_outdoor(x, y, yaw):
    """The ground there; if something stands in the way, a few metres aside"""
    for dx, dy in ((0, 0), (400, 0), (-400, 0), (0, 400), (0, -400), (800, 0), (-800, 0), (0, 800), (0, -800)):
        z = floor_at(x + dx, y + dy, 200000.0, -200000.0)
        if z is None:
            continue
        center = unreal.Vector(x + dx, y + dy, z)
        report = []
        if free(center, yaw, HEIGHT, report):
            return center, yaw, HEIGHT
        notes.append("belegt bei %.0f / %.0f: %s" % ((x + dx) / 100.0, (y + dy) / 100.0, ", ".join(report)))
    return None


def place(mesh, name, display, spot, awake):
    center, yaw, height = spot
    arch = actors.spawn_actor_from_class(unreal.VaelWurzelpfad, center, unreal.Rotator(0.0, 0.0, yaw))
    arch.set_folder_path(FOLDER)
    arch.set_actor_label("Wurzelpfad " + display)
    arch.set_editor_property("tags", [unreal.Name(TAG)])
    arch.set_editor_property("path_name", name)
    arch.set_editor_property("display_name", unreal.Text(display))
    arch.set_editor_property("starts_awake", awake)
    arch.set_editor_property("arrival_offset", unreal.Vector(0.38 * height * 0.5 + 300.0, 0.0, 0.0))
    arch.set_editor_property("is_spatially_loaded", False)
    width, veil, bottom, gap = opening(height)
    arch.setup_arch(mesh, height, veil, bottom, gap)
    log("%s bei %.0f / %.0f / %.0f m, Blick %.0f Grad, %.0f cm hoch%s" % (display, center.x / 100.0, center.y / 100.0, center.z / 100.0, yaw,
                                                                       height, ", wach" if awake else ""))


def main():
    if not levels.load_level(LEVEL_PATH):
        unreal.log_error("[Wurzelpfade] could not open " + LEVEL_PATH)
        return
    WORLD[0] = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    old = [a for a in actors.get_all_level_actors() if unreal.Name(TAG) in a.tags]
    for a in old:
        actors.destroy_actor(a)
    log("%d Boegen des letzten Laufs entfernt" % len(old))

    data = json.load(open(os.path.join(DATA, "Wurzelpfad.json"), encoding="utf-8"))
    mesh = unreal.load_asset(data["mesh"])
    every = actors.get_all_level_actors()
    gather(every)

    def tagged(tag):
        for a in every:
            if unreal.Name(tag) in a.tags:
                return a.get_actor_location()
        notes.append("kein Actor mit Tag " + tag)
        return None

    # Krater: beside the Kraterpfad, 136 m before the middle of the crater, facing the path
    orte = json.load(open(os.path.join(DATA, "AM_Orte.json"), encoding="utf-8"))
    path = orte["side_roads"]["Kraterpfad"]
    a, b = path[9], path[10]
    dx, dy = b["x"] - a["x"], b["y"] - a["y"]
    length = math.hypot(dx, dy)
    ux, uy = dx / length, dy / length
    px, py = uy, -ux
    crater = orte["places"]["Krater der Glutkönigin"]
    if (b["x"] + px - crater["x"]) ** 2 + (b["y"] + py - crater["y"]) ** 2 < (b["x"] - px - crater["x"]) ** 2 + (b["y"] - py - crater["y"]) ** 2:
        px, py = -px, -py
    x, y = (b["x"] + px * 9.0) * 100.0, (b["y"] + py * 9.0) * 100.0
    spot = find_outdoor(x, y, math.degrees(math.atan2(-py, -px)))
    if spot:
        place(mesh, "Krater", "Krater der Glutkönigin", spot, False)
    else:
        notes.append("kein Platz am Krater")

    # Urbaum: at the foot of the tree, away from the stair (225 degrees) and the huts (195, 258), looking outward
    trees = [t for t in every if t.get_actor_label() == "Urstamm" and isinstance(t, unreal.StaticMeshActor)]
    if trees:
        t = trees[0].get_actor_location()
        angle = 165.0
        a = math.radians(angle)
        spot = find_outdoor(t.x + math.cos(a) * 2300.0, t.y + math.sin(a) * 2300.0, angle)
        if spot:
            place(mesh, "Urbaum", "Urbaum im Ewigen Hain", spot, False)
        else:
            notes.append("kein Platz am Urbaum")
    else:
        notes.append("kein Urstamm")

    # Glutkammer: where Albruns old root knot stood, on its pedestal behind the arrival, looking down the ramp
    arrival = tagged("VaelAnkunft_Glutkammer")
    sockel = [a for a in every if a.get_actor_label() == "Wurzelknoten Sockel"]
    if arrival is not None and sockel:
        origin, extent = sockel[0].get_actor_bounds(False)
        center = unreal.Vector(origin.x, origin.y, origin.z + extent.z)
        yaw = math.degrees(math.atan2(arrival.y - center.y, arrival.x - center.x))
        place(mesh, "Glutkammer", "Glutkammer", (center, yaw, 480.0), True)
    else:
        notes.append("kein Wurzelknoten in der Glutkammer")

    # Halle im Urbaum: on the hall floor between the Schrein (135) and the Feenkammer (236), facing the middle of the hall
    hall = [a for a in every if a.get_actor_label() == "Refugium am Urbaum (Innen)"]
    if hall:
        middle = hall[0].get_actor_location()
        floor_z = middle.z - 500.0
        angle = math.radians(165.0)
        center = unreal.Vector(middle.x + math.cos(angle) * 900.0, middle.y + math.sin(angle) * 900.0, floor_z)
        report = []
        if not free(center, 345.0, HEIGHT, report):
            notes.append("Halle: im Weg " + ", ".join(report))
        place(mesh, "UrbaumHalle", "Halle im Urbaum", (center, 345.0, HEIGHT), False)
    else:
        notes.append("keine Halle im Urbaum")

    unreal.EditorLoadingAndSavingUtils.save_map(WORLD[0], LEVEL_PATH)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    for note in notes:
        log("NOTE " + note)
    log("fertig, %d Hinweise" % len(notes))


main()
