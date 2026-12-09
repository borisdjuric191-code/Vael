# Grows the veins of the Nid (AVaelNidVeins) out of the Nid spring of the Aschenmark in L_Vael, and gives every network of
# veins in the world the look of its region (Boris 2026-12-09: the veins after a picture he liked, inspiration only; the
# colours adapted to each region; build them into the Aschenmark too).
#
# The network grows like the one in the Wurzelforst (Scripts/Archiv/Werkstattkarten/PlaceNidVeins.py): a few thick trunks at
# the spring, forking like vessels into ever thinner veins, winding, swelling and narrowing, mostly open, now and then under
# the ground. Here the ground comes from traces on the streamed-in landscape of L_Vael. A vein runs under the ground (a
# swelling, no liquid, no damage) where the way crosses a road, a camp or a place, and for its first metres around the spring,
# so the Nid glands there can be gathered; it ends where it leaves the Aschenmark.
#
# Looks: MI_Nid_Zellader_<Region> on the liquid, MI_Nid_Wulst_<Region> on the swelling (Scripts/CreateNidKit.py makes them);
# the network of the Wurzelforst gets its own region's instances.
# Everything it adds is tagged AM_NidAdern (Outliner folder Aschenmark/NidAdern); rerunning replaces only that.
#
# Run with the editor closed:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/PlaceAschenmarkNidAdern.py"

import json
import math
import os
import random

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
WELT = "/Game/Vael/Maps/L_Vael"
TAG = "AM_NidAdern"
FOLDER = "Aschenmark/NidAdern"
NID = "/Game/Vael/Nid/"
M = 100.0
STEP = 100.0   # a point every metre (AVaelNidVeins expects this)
ORTE = json.load(open(os.path.join(HERE, "Data", "Welt", "AM_Orte.json"), encoding="utf-8"))
SPRING = (ORTE["places"]["Nid-Quelle"]["x"] * M, ORTE["places"]["Nid-Quelle"]["y"] * M)

# seed, trunks, trunk width and thinnest vein in cm, reach of a trunk in cm, distance between forks in cm, how restlessly they
# wind (degrees per metre), share of the way that lies open, how often a vein may fork into forks
NETWORK = {"name": "NidAdern_Aschenmark", "seed": 23, "trunks": 5, "trunk_width": 210.0, "min_width": 35.0,
           "reach": 17000.0, "fork_every": 3200.0, "wander": 6.5, "open_share": 0.72, "max_depth": 4}
HIDDEN_AROUND_SPRING = 700.0   # cm of each trunk under the ground at the spring

editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
WORLD = [None]
BOXES = {}


def log(text):
    unreal.log_warning("[AM_NidAdern] " + text)


ROADS = [ORTE["main_road"]] + list(ORTE["side_roads"].values())
SEGMENTS = [(a["x"], a["y"], b["x"], b["y"]) for line in ROADS for a, b in zip(line, line[1:])]


def road_distance(x, y):
    best = 1e9
    for ax, ay, bx, by in SEGMENTS:
        dx, dy = bx - ax, by - ay
        t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / max(dx * dx + dy * dy, 1e-6)))
        best = min(best, math.hypot(x - ax - t * dx, y - ay - t * dy))
    return best


# Where people are: camps, places (not the spring itself), clearings
KEEP_CLEAR = [(p["x"], p["y"], 34.0) for p in ORTE["camps"].values()]
KEEP_CLEAR += [(p["x"], p["y"], 22.0) for n, p in ORTE["places"].items() if n != "Nid-Quelle"]
KEEP_CLEAR += [(c["x"], c["y"], 14.0) for c in ORTE["clearings"]]


def crowded(x_cm, y_cm):
    x, y = x_cm / M, y_cm / M
    return road_distance(x, y) < 5.0 or any(math.hypot(x - cx, y - cy) < r for cx, cy, r in KEEP_CLEAR)


def in_aschenmark(x_cm, y_cm):
    x, y = x_cm / M, y_cm / M
    for name in ("Wurzelforst", "Sturmzinnen", "Eisenschlund"):
        b = BOXES.get(name)
        if b is not None and b[0] <= x <= b[2] and b[1] <= y <= b[3]:
            return False
    return 15.0 < x < 2000.0 and 15.0 < y < 2505.0


HEIGHTS = {}


def height(x, y):
    """Ground in cm under world cm, the landscape only (what stands on it is looked through); cached on a 50 cm grid,
    bilinear between"""
    def at(i, j):
        key = (i, j)
        if key not in HEIGHTS:
            ignore = []
            z = None
            for _ in range(6):
                hits = unreal.SystemLibrary.line_trace_multi(WORLD[0], unreal.Vector(i * 50.0, j * 50.0, 400000.0), unreal.Vector(i * 50.0, j * 50.0, -100000.0),
                                                             unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, ignore, unreal.DrawDebugTrace.NONE, True)
                blocker = None
                for hit in hits or []:
                    t = hit.to_tuple()
                    if t[9] is not None and isinstance(t[9], unreal.LandscapeProxy):
                        z = t[4].z
                        break
                    blocker = t[9]
                if z is not None or blocker is None:
                    break
                ignore.append(blocker)
            HEIGHTS[key] = z
        return HEIGHTS[key]
    fx, fy = x / 50.0, y / 50.0
    i, j = int(math.floor(fx)), int(math.floor(fy))
    tx, ty = fx - i, fy - j
    corners = [at(i, j), at(i + 1, j), at(i, j + 1), at(i + 1, j + 1)]
    if any(c is None for c in corners):
        known = [c for c in corners if c is not None]
        return sum(known) / len(known) if known else None
    top = corners[0] * (1 - tx) + corners[1] * tx
    bottom = corners[2] * (1 - tx) + corners[3] * tx
    return top * (1 - ty) + bottom * ty


def grow_network(net):
    """All veins: lists of (x, y, z, width, along, open), each from the spring outwards (as in the Wurzelforst)"""
    rng = random.Random(net["seed"])
    spring = SPRING
    veins = []
    taken = {}

    def cell(x, y):
        return int(math.floor(x / 400.0)), int(math.floor(y / 400.0))

    def crosses(x, y, width, vein, along):
        cx, cy = cell(x, y)
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                for ox, oy, ow, ov, oa in taken.get((cx + dx, cy + dy), ()):
                    if ov == vein or abs(oa - along) < 600.0:
                        continue
                    if math.hypot(ox - x, oy - y) < (ow + width) * 0.5 + 60.0:
                        return True
        return False

    def run(x, y, yaw, width, along, budget, depth, is_open):
        points = []
        veins.append(points)
        vein = len(veins) - 1
        phase = rng.uniform(0.0, 100.0)
        wave_length = rng.uniform(600.0, 1500.0)
        wave_reach = rng.uniform(0.4, 0.9)
        turn = 0.0
        stretch = rng.uniform(0.3, 1.0) * 1500.0
        next_fork = rng.uniform(0.4, 1.2) * net["fork_every"] * min(max(width / net["trunk_width"], 0.35), 1.0)
        walked = 0.0
        while walked < budget and width >= net["min_width"] and in_aschenmark(x, y):
            snake = math.sin(along / wave_length * math.tau + phase) * wave_reach * min(width, 120.0) * 1.5
            px = x - math.sin(math.radians(yaw)) * snake
            py = y + math.cos(math.radians(yaw)) * snake
            if walked > 300.0 and crosses(px, py, width, vein, along):
                break
            z = height(px, py)
            if z is None:
                break
            drawn = width * (1.0 + 0.16 * math.sin(along * 0.011 + phase) + 0.08 * math.sin(along * 0.037 + phase * 2.3))
            shown = is_open and along > HIDDEN_AROUND_SPRING and not crowded(px, py)
            points.append((px, py, z, drawn, along, shown))
            taken.setdefault(cell(px, py), []).append((px, py, width, vein, along))

            stretch -= STEP
            if stretch <= 0.0:
                is_open = not is_open
                open_run = rng.uniform(0.5, 1.5) * 1500.0
                stretch = open_run if is_open else open_run * (1.0 - net["open_share"]) / max(net["open_share"], 0.05)

            turn = turn * 0.8 + rng.uniform(-1.0, 1.0) * net["wander"]
            away_x, away_y = x - spring[0], y - spring[1]
            if abs(away_x) + abs(away_y) > 1.0:
                away = math.degrees(math.atan2(away_y, away_x))
                turn += ((away - yaw + 180.0) % 360.0 - 180.0) * 0.03
            yaw += turn
            x += math.cos(math.radians(yaw)) * STEP
            y += math.sin(math.radians(yaw)) * STEP
            along += STEP
            walked += STEP
            width *= 0.997

            next_fork -= STEP
            if next_fork <= 0.0 and depth < net["max_depth"]:
                share = rng.uniform(0.15, 0.45)
                side = 1.0 if rng.random() < 0.5 else -1.0
                side_width = width * share ** (1.0 / 3.0)
                width *= (1.0 - share) ** (1.0 / 3.0)
                run(x, y, yaw + side * rng.uniform(35.0, 70.0), side_width, along, (budget - walked) * rng.uniform(0.45, 0.85), depth + 1, is_open)
                yaw -= side * rng.uniform(5.0, 15.0)
                next_fork = rng.uniform(0.5, 1.3) * net["fork_every"] * min(max(width / net["trunk_width"], 0.35), 1.0)

        for back in range(min(4, len(points))):
            x0, y0, z0, w0, a0, o0 = points[-1 - back]
            points[-1 - back] = (x0, y0, z0, w0 * (back + 1) / 5.0, a0, o0)

    for trunk in range(net["trunks"]):
        yaw = trunk * 360.0 / net["trunks"] + rng.uniform(-25.0, 25.0)
        width = net["trunk_width"] * rng.uniform(0.75, 1.05)
        x = spring[0] + math.cos(math.radians(yaw)) * net["trunk_width"] * 0.4
        y = spring[1] + math.sin(math.radians(yaw)) * net["trunk_width"] * 0.4
        run(x, y, yaw, width, 0.0, net["reach"] * rng.uniform(0.6, 1.0), 0, True)
    return [vein for vein in veins if len(vein) >= 2]


def region_look(actor, region):
    liquid = unreal.load_asset(NID + "MI_Nid_Zellader_" + region)
    ridge = unreal.load_asset(NID + "MI_Nid_Wulst_" + region)
    if liquid is None or ridge is None:
        log("NOTE keine Materialien fuer " + region + " (CreateNidKit.py zuerst)")
        return
    actor.modify()
    actor.set_editor_property("liquid_material", liquid)
    actor.set_editor_property("ridge_material", ridge)


def main():
    if not levels.load_level(WELT):
        log("kann L_Vael nicht oeffnen")
        return
    WORLD[0] = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    removed = 0
    for a in editor.get_all_level_actors():
        if unreal.Name(TAG) in a.tags:
            editor.destroy_actor(a)
            removed += 1
    for a in editor.get_all_level_actors():
        if isinstance(a, unreal.VaelRegion):
            o, e = a.get_actor_bounds(False)
            BOXES[str(a.get_editor_property("region_name"))] = ((o.x - e.x) / M, (o.y - e.y) / M, (o.x + e.x) / M, (o.y + e.y) / M)
        elif isinstance(a, unreal.VaelNidVeins) and unreal.Name("WF_NidAdern") in a.tags:
            region_look(a, "Wurzelforst")
            log("Wurzelforst-Adern umgefaerbt: " + a.get_actor_label())

    veins = grow_network(NETWORK)
    points = []
    open_metres = 0.0
    for index, vein in enumerate(veins):
        for at, (x, y, z, width, along, is_open) in enumerate(vein):
            bx, by = vein[max(at - 1, 0)][:2]
            ax, ay = vein[min(at + 1, len(vein) - 1)][:2]
            forward = math.hypot(ax - bx, ay - by) or 1.0
            side_x, side_y = -(ay - by) / forward, (ax - bx) / forward
            reach = width * 0.65
            left = height(x - side_x * reach, y - side_y * reach)
            right = height(x + side_x * reach, y + side_y * reach)
            point = unreal.VaelNidVeinPoint()
            point.set_editor_property("location", unreal.Vector(x, y, z))
            point.set_editor_property("width", width)
            point.set_editor_property("along", along)
            point.set_editor_property("open", is_open)
            point.set_editor_property("vein", index)
            point.set_editor_property("ground_left", (left if left is not None else z) - z)
            point.set_editor_property("ground_right", (right if right is not None else z) - z)
            points.append(point)
            open_metres += STEP / 100.0 if is_open else 0.0

    z0 = height(SPRING[0], SPRING[1]) or 7000.0
    actor = editor.spawn_actor_from_class(unreal.VaelNidVeins, unreal.Vector(SPRING[0], SPRING[1], z0), unreal.Rotator(0.0, 0.0, 0.0))
    actor.set_editor_property("points", points)
    actor.set_actor_label(NETWORK["name"])
    actor.set_folder_path(FOLDER)
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    region_look(actor, "Aschenmark")
    log("{}: {} Adern, {} Punkte, {:.0f} m offen; {} alte entfernt".format(NETWORK["name"], len(veins), len(points), open_metres, removed))

    unreal.EditorLoadingAndSavingUtils.save_map(WORLD[0], WELT)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("gespeichert")


main()
