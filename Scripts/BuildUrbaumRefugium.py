# The refugium of the Wurzelforst at the Urbaum (Lore-Bibel, Refugium: Glutkammer -> Urbaum -> Wolkengarten), its own level
# /Game/Vael/Maps/Refugium/L_Urbaum, reached through Albruns Wurzelpfad from the Urbaum in the open world.
#
# Style rules from the Pinterest board "Refugium Hain" (Docs/Refugium_Urbaum_Stilregeln.md):
#   houses grow on the trunk, floors wind up it on several heights, stairs follow the bark, plank walkways with curved wooden
#   railings, round huts with pointed bark roofs and warm windows, moss and ferns everywhere, lantern blossoms under the
#   floors, amber light against a cool green mist, light falling in shafts through the crown, fairies all around.
#
# The camera of the game looks north-east and 45 degrees down. So all floors lie on the south-west half of the trunk, each
# higher one a little narrower, and AVaelRefugeView hides a floor while it covers a player and a roof while a player is inside.
#   ground      the Wurzelpfad knot (way back), two ground huts, a wide stair straight up to floor 1
#   floor 1  4.5 m   two huts (one with a bed to rest), stair winding up along the bark
#   floor 2  9.0 m   one hut, stair winding up the other way
#   floor 3 13.5 m   one hut
#   floor 4 18.0 m   a small hut and the place of the Hainälteste (Akt II)
# Every hut has a door towards the camera side, low walls there, a floor, bed or table, shelf and a lantern.
# The level is rebuilt from scratch on every run; it only touches its own level.
#
# Run with the editor closed (after BuildHainFeen.py, BuildUrbaum.py):
#   UnrealEditor-Cmd.exe C:/Projekte/Vael/Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildUrbaumRefugium.py" -unattended -nosplash

import json
import math
import os
import random

import unreal

LEVEL_PATH = "/Game/Vael/Maps/Refugium/L_Urbaum"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RETURN_DATA = os.path.join(ROOT, "Scripts", "Data", "Refugium", "urbaum_rueckweg.json")
TREE = "/Game/Vael/Requisiten/Wurzelforst/Urbaum/SM_Urbaum"
TREE_MATERIAL = "/Game/Vael/Wurzelforst/Urbaum/M_WF_Urbaum"
LANTERN = "/Game/Vael/Requisiten/Wurzelforst/Lichterbluete/SM_Lichterbluete"
LANTERN_MATERIAL = "/Game/Vael/Wurzelforst/Urbaum/M_WF_Lichterbluete"
FEEN = "/Game/Vael/Requisiten/Feen"
WOOD = "/Game/Vael/Refugium/Glutkammer/Probe/MI_GK_Holz"
MAT = "/Game/Vael/Wurzelforst/Blockout/Materialien/"
FAB = "/Game/Fab/Megascans"
PACKS = {
    "fern": FAB + "/Plants/Lady_Fern_wdvlditia",
    "sorrel": FAB + "/Plants/Wood_Sorrel_wcwmchzja",
    "ivy": FAB + "/Plants/English_Ivy_xfcnebhqx",
    "moss": "/Game/Megascans/3D_Assets/IcelandicMossClusters",
}
TAG = "UrbaumRefugium"
SEED = 61

TREE_SCALE = 0.6          # the Tripo tree is 48 m; here 29 m, trunk radius about 3.7 m
TRUNK_RADIUS = 380.0      # cm, collision and where the floors start
CAMERA_BACK = (-math.cos(math.radians(45.0)), -math.sin(math.radians(45.0)))
# floors: height, angles (deg, world yaw), radii (cm)
TERRACES = [
    {"name": "Ebene_1", "h": 450.0, "a": (150.0, 300.0), "r": (420.0, 1300.0)},
    {"name": "Ebene_2", "h": 900.0, "a": (220.0, 310.0), "r": (420.0, 1100.0)},
    {"name": "Ebene_3", "h": 1350.0, "a": (150.0, 235.0), "r": (420.0, 1050.0)},
    {"name": "Ebene_4", "h": 1800.0, "a": (225.0, 290.0), "r": (420.0, 800.0)},
]
# stairs: (from height, to height, kind, data, floor tag that carries them)
STAIRS = [
    {"name": "Treppe_0", "z": (0.0, 450.0), "radial": (225.0, 2350.0, 1290.0), "breite": 300.0, "tag": "Ebene_1"},
    {"name": "Treppe_1", "z": (450.0, 900.0), "bogen": (760.0, 162.0, 220.0), "breite": 220.0, "tag": "Ebene_2"},
    {"name": "Treppe_2", "z": (900.0, 1350.0), "bogen": (600.0, 296.0, 235.0), "breite": 220.0, "tag": "Ebene_3"},
    {"name": "Treppe_3", "z": (1350.0, 1800.0), "bogen": (600.0, 164.0, 225.0), "breite": 200.0, "tag": "Ebene_4"},
]
# huts: floor, angle, radius, size (radius cm), what is inside
HOUSES = [
    {"ebene": 0, "a": 195.0, "r": 1850.0, "groesse": 220.0, "innen": "werkstatt"},
    {"ebene": 0, "a": 258.0, "r": 1950.0, "groesse": 200.0, "innen": "vorrat"},
    {"ebene": 1, "a": 172.0, "r": 1080.0, "groesse": 200.0, "innen": "schlafen", "rast": True, "tuer": 90.0},
    {"ebene": 1, "a": 272.0, "r": 1010.0, "groesse": 190.0, "innen": "stube", "tuer": -90.0},
    {"ebene": 2, "a": 262.0, "r": 950.0, "groesse": 130.0, "innen": "schlafen", "tuer": -90.0},
    {"ebene": 3, "a": 212.0, "r": 880.0, "groesse": 130.0, "innen": "stube", "tuer": 90.0},
    {"ebene": 4, "a": 275.0, "r": 640.0, "groesse": 140.0, "innen": "schrein", "tuer": -90.0},
]
WALL_HEIGHT = 270.0
LOW_WALL = 105.0

assets = unreal.EditorAssetLibrary
library = unreal.MaterialEditingLibrary
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
rng = random.Random(SEED)
notes = []
SHAPES = {}


def log(message):
    unreal.log_warning("[UrbaumRefugium] " + message)


def load(path):
    asset = unreal.load_asset(path)
    if asset is None:
        notes.append("missing " + path)
    return asset


def polar(angle, radius, z=0.0):
    a = math.radians(angle)
    return unreal.Vector(math.cos(a) * radius, math.sin(a) * radius, z)


# ---------------------------------------------------------------- actors

def spawn(actor_class, location, label, folder, rotation=None, tags=()):
    actor = actors.spawn_actor_from_class(actor_class, location, rotation or unreal.Rotator(0.0, 0.0, 0.0))
    actor.set_folder_path(folder)
    actor.set_actor_label(label)
    actor.set_editor_property("tags", [unreal.Name(TAG)] + [unreal.Name(t) for t in tags])
    return actor


def mesh_actor(mesh, location, label, folder, yaw=0.0, scale=1.0, pitch=0.0, roll=0.0, material=None, collision=False, tags=(),
               shadow=True):
    actor = spawn(unreal.StaticMeshActor, location, label, folder, unreal.Rotator(roll, pitch, yaw), tags)
    component = actor.static_mesh_component
    component.set_static_mesh(mesh)
    if material is not None:
        component.set_material(0, material)
    component.set_editor_property("cast_shadow", shadow)
    actor.set_actor_scale3d(unreal.Vector(*scale) if isinstance(scale, tuple) else unreal.Vector(scale, scale, scale))
    if not collision:
        component.set_collision_profile_name("NoCollision")
        component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    return actor


def box(location, size, label, folder, yaw=0.0, pitch=0.0, roll=0.0, material=None, collision=True, tags=(), hidden=False):
    """A box of size (x, y, z) in cm around location"""
    actor = mesh_actor(SHAPES["cube"], location, label, folder, yaw, (size[0] / 100.0, size[1] / 100.0, size[2] / 100.0),
                       pitch, roll, material, collision, tags)
    if hidden:
        actor.set_actor_hidden_in_game(True)
        actor.static_mesh_component.set_editor_property("visible", False)
    return actor


def post(location, height, radius, label, folder, material, tags=(), collision=True):
    return mesh_actor(SHAPES["cylinder"], unreal.Vector(location.x, location.y, location.z + height * 0.5), label, folder,
                      scale=(radius / 50.0, radius / 50.0, height / 100.0), material=material, collision=collision, tags=tags)


def point_light(location, label, folder, color, intensity, radius, tags=()):
    light = spawn(unreal.PointLight, location, label, folder, tags=tags)
    c = light.light_component
    c.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
    c.set_editor_property("intensity", intensity)
    c.set_editor_property("light_color", unreal.Color(int(color[2] * 255), int(color[1] * 255), int(color[0] * 255), 255))
    c.set_editor_property("attenuation_radius", radius)
    c.set_editor_property("cast_shadows", False)
    return light


# ---------------------------------------------------------------- pieces

def floor_ring(terrace, wood, dark):
    """Planks of one floor as boxes around the trunk, beams under them, a railing along the outer edge"""
    name, h = terrace["name"], terrace["h"]
    a0, a1 = terrace["a"]
    r0, r1 = terrace["r"]
    folder = "Refugium/{}".format(name)
    step = 8.0
    count = max(2, int(math.ceil((a1 - a0) / step)))
    step = (a1 - a0) / count
    for k in range(count):
        a = a0 + step * (k + 0.5)
        mid = (r0 + r1) * 0.5
        width = 2.0 * r1 * math.sin(math.radians(step * 0.5)) + 12.0
        box(polar(a, mid, h - 15.0), (r1 - r0, width, 30.0), "{} Boden {:02d}".format(name, k + 1), folder, yaw=a,
            material=wood, tags=(name,))
        # a beam under every second piece, from the trunk out and down to the bark
        if k % 2 == 0:
            length = r1 - r0
            mesh_actor(SHAPES["cube"], polar(a, r0 + length * 0.45, h - 60.0), "{} Balken {:02d}".format(name, k + 1), folder, yaw=a,
                       pitch=-12.0, scale=(length * 0.95 / 100.0, 0.28, 0.32), material=dark, tags=(name,))
    return count


def railing(terrace, gaps, wood, dark):
    """Posts and a rail along the outer edge and both ends; gaps: list of (angle, half width deg) on the outer edge"""
    name, h = terrace["name"], terrace["h"]
    a0, a1 = terrace["a"]
    r0, r1 = terrace["r"]
    folder = "Refugium/{}/Gelaender".format(name)
    edge = r1 - 20.0
    step_deg = math.degrees(180.0 / edge)  # a post every 1.8 m
    a = a0
    pieces = 0
    while a < a1 - 0.01:
        b = min(a + step_deg, a1)
        mid = (a + b) * 0.5
        if not any(abs(mid - g) < w for g, w in gaps):
            post(polar(a, edge, h), 115.0, 7.0, "{} Pfosten".format(name), folder, dark, tags=(name,))
            chord = 2.0 * edge * math.sin(math.radians((b - a) * 0.5))
            box(polar(mid, edge, h + 100.0), (10.0, chord + 6.0, 10.0), "{} Handlauf".format(name), folder, yaw=mid, material=wood,
                tags=(name,))
            # the lower rail stops a fall, curved branches of wood between
            box(polar(mid, edge, h + 50.0), (6.0, chord + 6.0, 70.0), "{} Bruestung".format(name), folder, yaw=mid, material=dark,
                tags=(name,), collision=True).static_mesh_component.set_visibility(False)
            box(polar(mid, edge, h + 45.0), (5.0, chord, 5.0), "{} Mittelholm".format(name), folder, yaw=mid, material=wood,
                tags=(name,), collision=False)
            pieces += 1
        a = b
    return pieces


def end_rails(terrace, keep_free, wood, dark):
    """Railings along the two radial ends of a floor; keep_free: {angle: (r_from, r_to)} where a stair comes in"""
    name, h = terrace["name"], terrace["h"]
    r0, r1 = terrace["r"]
    folder = "Refugium/{}/Gelaender".format(name)
    for angle in terrace["a"]:
        free = keep_free.get(angle)
        r = r0 + 40.0
        while r < r1 - 30.0:
            nxt = min(r + 170.0, r1 - 20.0)
            mid = (r + nxt) * 0.5
            if free is None or not (free[0] - 30.0 < mid < free[1] + 30.0):
                post(polar(angle, r, h), 115.0, 7.0, "{} Pfosten Ende".format(name), folder, dark, tags=(name,))
                box(polar(angle, mid, h + 100.0), (nxt - r + 6.0, 10.0, 10.0), "{} Handlauf Ende".format(name), folder, yaw=angle,
                    material=wood, tags=(name,))
                box(polar(angle, mid, h + 50.0), (nxt - r + 6.0, 6.0, 70.0), "{} Bruestung Ende".format(name), folder, yaw=angle,
                    material=dark, tags=(name,)).static_mesh_component.set_visibility(False)
            r = nxt


def stair(spec, wood, dark):
    """A ramp to walk on (boxes, gentle enough for the character) with planks on top as steps, and a rail on both sides"""
    z0, z1 = spec["z"]
    width = spec["breite"]
    folder = "Refugium/Treppen/" + spec["name"]
    tags = (spec["tag"],)
    if "radial" in spec:
        angle, ra, rb = spec["radial"]
        segments = [(polar(angle, ra), polar(angle, rb))]
    else:
        radius, a0, a1 = spec["bogen"]
        n = max(4, int(abs(a1 - a0) / 6.0))
        segments = [(polar(a0 + (a1 - a0) * k / n, radius), polar(a0 + (a1 - a0) * (k + 1) / n, radius)) for k in range(n)]
    total = sum(math.hypot(b.x - a.x, b.y - a.y) for a, b in segments)
    run = 0.0
    planks = 0
    for k, (a, b) in enumerate(segments):
        length = math.hypot(b.x - a.x, b.y - a.y)
        za = z0 + (z1 - z0) * run / total
        zb = z0 + (z1 - z0) * (run + length) / total
        run += length
        yaw = math.degrees(math.atan2(b.y - a.y, b.x - a.x))
        pitch = math.degrees(math.atan2(zb - za, length))
        mid = unreal.Vector((a.x + b.x) * 0.5, (a.y + b.y) * 0.5, (za + zb) * 0.5 - 10.0)
        slope = math.hypot(length, zb - za)
        box(mid, (slope + 14.0, width, 20.0), "{} Rampe {:02d}".format(spec["name"], k + 1), folder, yaw=yaw, pitch=pitch,
            material=dark, tags=tags)
        # steps every 32 cm along the way
        steps = max(1, int(length / 32.0))
        for s in range(steps):
            t = (s + 0.5) / steps
            p = unreal.Vector(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, za + (zb - za) * t + 4.0)
            box(p, (22.0, width - 8.0, 8.0), "{} Stufe".format(spec["name"]), folder, yaw=yaw, material=wood, collision=False, tags=tags)
            planks += 1
        # rails on both sides
        side = unreal.Vector(-math.sin(math.radians(yaw)), math.cos(math.radians(yaw)), 0.0)
        for sign in ((-1.0, 1.0) if (k > 0 or "radial" in spec) else ()):  # the foot of a winding stair stays open at the sides
            off = unreal.Vector(side.x * sign * (width * 0.5 - 6.0), side.y * sign * (width * 0.5 - 6.0), 0.0)
            box(unreal.Vector(mid.x + off.x, mid.y + off.y, mid.z + 100.0), (slope + 10.0, 8.0, 8.0), "{} Handlauf".format(spec["name"]),
                folder, yaw=yaw, pitch=pitch, material=wood, collision=False, tags=tags)
            box(unreal.Vector(mid.x + off.x, mid.y + off.y, mid.z + 55.0), (slope + 10.0, 6.0, 90.0), "{} Bruestung".format(spec["name"]),
                folder, yaw=yaw, pitch=pitch, tags=tags).static_mesh_component.set_visibility(False)
            post(unreal.Vector(a.x + off.x, a.y + off.y, za), 110.0, 6.0, "{} Pfosten".format(spec["name"]), folder, dark, tags=tags,
                 collision=False)
    return planks


def house(index, spec, floor_h, wood, dark, roof_mat, moss, lantern, lantern_mat, view_houses):
    """A round hut: floor, walls with a door to the outside (low on the camera side), pointed roof, things inside, a lantern"""
    tag = "Ebene_{}".format(spec["ebene"]) if spec["ebene"] > 0 else "Boden"
    roof_tag = "Dach_{}".format(index + 1)
    folder = "Refugium/Huetten/Huette {} ({})".format(index + 1, spec["innen"])
    centre = polar(spec["a"], spec["r"], floor_h)
    radius = spec["groesse"]
    out_yaw = spec["a"] + spec.get("tuer", 0.0)  # door outwards on the ground, along the walkway up on the floors
    tags = (tag,)
    # floor a little above the planks, so it reads as the hut's own
    mesh_actor(SHAPES["cylinder"], unreal.Vector(centre.x, centre.y, floor_h + 4.0), "Huettenboden", folder,
               scale=(radius * 2.05 / 100.0, radius * 2.05 / 100.0, 0.08), material=wood, collision=True, tags=tags)
    segments = 12
    seg_width = 2.0 * radius * math.sin(math.pi / segments) + 8.0
    # the door leaves out one wall piece on big huts and three on small ones, so it is always over a metre wide
    door_half = 15.0 + (30.0 if radius < 170.0 else 0.0)
    for k in range(segments):
        local = 360.0 * k / segments
        if abs(((local + 180.0) % 360.0) - 180.0) < door_half - 1.0:
            continue  # the door
        a = out_yaw + local
        normal = (math.cos(math.radians(a)), math.sin(math.radians(a)))
        camera_side = normal[0] * CAMERA_BACK[0] + normal[1] * CAMERA_BACK[1]
        height = LOW_WALL if camera_side > 0.25 else WALL_HEIGHT
        p = unreal.Vector(centre.x + normal[0] * radius, centre.y + normal[1] * radius, floor_h + height * 0.5)
        box(p, (16.0, seg_width, height), "Wand", folder, yaw=a, material=wood if k % 2 else dark, tags=tags)
        # a window in the high walls beside the door: a warm pane set into the wall
        if height == WALL_HEIGHT and k in (2, segments - 2):
            box(unreal.Vector(p.x + normal[0] * 2.0, p.y + normal[1] * 2.0, floor_h + 170.0), (18.0, seg_width * 0.45, 55.0), "Fenster",
                folder, yaw=a, material=SHAPES["fenster"], collision=False, tags=tags)
    # door frame: two posts and a lintel of dark wood
    door = (math.cos(math.radians(out_yaw)), math.sin(math.radians(out_yaw)))
    side = (-door[1], door[0])
    edge = door_half + math.degrees(9.0 / radius)  # posts just outside the opening
    for sign in (-1.0, 1.0):
        a = math.radians(out_yaw + sign * edge)
        post(unreal.Vector(centre.x + math.cos(a) * radius, centre.y + math.sin(a) * radius, floor_h), 220.0, 9.0, "Tuerpfosten", folder,
             dark, tags=tags)
    opening = 2.0 * radius * math.sin(math.radians(edge))
    depth = radius * math.cos(math.radians(edge))
    box(unreal.Vector(centre.x + door[0] * depth, centre.y + door[1] * depth, floor_h + 225.0), (20.0, opening + 20.0, 18.0), "Tuersturz",
        folder, yaw=out_yaw, material=dark, collision=False, tags=tags)
    # roof: a pointed cone of bark with a moss cap, overhanging the walls; lifted away while someone is inside
    roof_h = radius * 1.6
    mesh_actor(SHAPES["cone"], unreal.Vector(centre.x, centre.y, floor_h + WALL_HEIGHT + roof_h * 0.5 - 10.0), "Dach", folder,
               yaw=rng.uniform(0, 360), roll=rng.uniform(-4, 4), scale=(radius * 2.5 / 100.0, radius * 2.5 / 100.0, roof_h / 100.0),
               material=roof_mat, tags=(tag, roof_tag))
    mesh_actor(SHAPES["sphere"], unreal.Vector(centre.x, centre.y, floor_h + WALL_HEIGHT + roof_h * 0.82), "Moosmuetze", folder,
               scale=(radius * 0.6 / 100.0, radius * 0.6 / 100.0, radius * 0.35 / 100.0), material=moss, tags=(tag, roof_tag))
    view_houses.append({"tag": roof_tag, "centre": unreal.Vector(centre.x, centre.y, floor_h + 130.0),
                        "extent": unreal.Vector(radius + 20.0, radius + 20.0, 150.0), "yaw": out_yaw})

    # inside, everything against the back wall (the trunk side), so the door stays free
    back = (-door[0], -door[1])

    def inner(distance, across, z=0.0):
        return unreal.Vector(centre.x + back[0] * distance + side[0] * across, centre.y + back[1] * distance + side[1] * across, floor_h + z)

    kind = spec["innen"]
    if kind == "schlafen":
        box(inner(radius * 0.45, -radius * 0.25, 22.0), (95.0, 190.0, 40.0), "Bettgestell", folder, yaw=out_yaw, material=dark, tags=tags)
        box(inner(radius * 0.45, -radius * 0.25, 48.0), (85.0, 180.0, 14.0), "Moosbett", folder, yaw=out_yaw, material=moss,
            collision=False, tags=tags)
        mesh_actor(SHAPES["cylinder"], inner(radius * 0.2, radius * 0.5, 30.0), "Hocker", folder, scale=(0.4, 0.4, 0.6),
                   material=wood, collision=True, tags=tags)
    elif kind in ("stube", "werkstatt"):
        mesh_actor(SHAPES["cylinder"], inner(radius * 0.1, 0.0, 40.0), "Tisch", folder, scale=(1.0, 1.0, 0.8), material=wood,
                   collision=True, tags=tags)
        for k in range(3):
            a = math.radians(120.0 * k + 30.0)
            mesh_actor(SHAPES["cylinder"], inner(radius * 0.1 + math.cos(a) * 85.0, math.sin(a) * 85.0, 22.0), "Hocker", folder,
                       scale=(0.35, 0.35, 0.45), material=dark, collision=True, tags=tags)
        if kind == "werkstatt":
            box(inner(radius * 0.7, radius * 0.3, 45.0), (60.0, 150.0, 90.0), "Werkbank", folder, yaw=out_yaw, material=dark, tags=tags)
    elif kind == "vorrat":
        for k in range(4):
            mesh_actor(SHAPES["cylinder"], inner(radius * 0.55, (k - 1.5) * 70.0, 45.0), "Fass", folder, scale=(0.55, 0.55, 0.9),
                       material=wood if k % 2 else dark, collision=True, tags=tags)
    elif kind == "schrein":
        mesh_actor(SHAPES["sphere"], inner(radius * 0.4, 0.0, 50.0), "Schreinstein", folder, scale=(0.8, 0.8, 1.0), material=moss,
                   collision=True, tags=tags)
    # a shelf on the back wall
    box(inner(radius * 0.86, radius * 0.35, 140.0), (24.0, 110.0, 160.0), "Regal", folder, yaw=out_yaw, material=dark, tags=tags)
    # a lantern blossom hanging inside, and its light
    if lantern is not None:
        mesh_actor(lantern, inner(0.0, 0.0, 215.0), "Laterne", folder, scale=0.35, material=lantern_mat, tags=(tag, roof_tag), shadow=False)
    point_light(inner(0.0, 0.0, 190.0), "Huettenlicht", folder, (1.0, 0.68, 0.38), 9.0, radius * 3.2, tags=tags)
    if spec.get("rast"):
        spawn(unreal.VaelRestSpot, inner(radius * 0.2, -radius * 0.25, 0.0), "Rastplatz (Moosbett)", "Spiel")
    return centre


def fairies(level_actors_tag):
    """The fairies of the Hain around the refugium (assets from BuildHainFeen.py)"""
    placed = 0

    def asset(name):
        return load("{0}/{1}/SM_{1}".format(FEEN, name)), load("{0}/{1}/MI_Fee_{1}".format(FEEN, name))

    flocks = [
        ("Kleeling", polar(205.0, 1700.0, 0.0), True, 9, 500.0, (40.0, 260.0), 200.0, (12.0, 18.0), 0.0, 0.0),
        ("Kleeling", polar(260.0, 900.0, 450.0), True, 8, 400.0, (60.0, 300.0), 200.0, (12.0, 18.0), 0.0, 0.0),
        ("Kleeling", polar(185.0, 700.0, 1350.0), True, 7, 350.0, (40.0, 250.0), 200.0, (12.0, 18.0), 0.0, 0.0),
        ("Laternenfee", polar(230.0, 1500.0, 300.0), False, 2, 900.0, (100.0, 600.0), 110.0, (4.0, 7.0), 1.0, 8.0),
        ("Laternenfee", polar(240.0, 900.0, 1100.0), False, 2, 600.0, (50.0, 500.0), 110.0, (4.0, 7.0), 1.0, 8.0),
        ("Rosenmantis", polar(165.0, 1500.0, 0.0), False, 3, 450.0, (60.0, 240.0), 280.0, (14.0, 20.0), 0.0, 0.0),
        ("Rosenmantis", polar(285.0, 900.0, 900.0), False, 3, 350.0, (60.0, 260.0), 280.0, (14.0, 20.0), 0.0, 0.0),
    ]
    for name, where, swarm, count, radius, heights, speed, beat, glow, light in flocks:
        mesh, material = asset(name)
        takt = json.load(open(os.path.join(os.path.dirname(ROOT), "Vael_Quellen", name, "03_analyse", "takt.json"), encoding="utf-8"))
        flock = spawn(unreal.VaelFairyFlock, where, "Fee_{}_{}".format(name, placed + 1), "Feen")
        for key, value in (("fairy_mesh", mesh), ("fairy_material", material), ("body_height", takt["hoehe_cm"] * 0.55),
                           ("count", count), ("swarm", swarm), ("radius", radius), ("heights", unreal.Vector2D(*heights)),
                           ("fly_speed", speed), ("beat_rate", unreal.Vector2D(*beat)), ("glow", glow), ("light_intensity", light)):
            flock.set_editor_property(key, value)
        if name == "Laternenfee":
            flock.set_editor_property("light_offset", unreal.Vector(4.7, 2.4, 12.0))
            flock.set_editor_property("lantern_swing", 16.0)  # she swings her lantern
        flock.build_flock()
        placed += 1
    # the larger ones on the floors, facing outwards (to the camera side)
    singles = [
        ("Welkblatt", 0, 215.0, 2500.0, "LEAF_HIDE", 0.0, 0.0, 0),
        ("Welkblatt", 2, 240.0, 1000.0, "LEAF_HIDE", 0.0, 0.0, 0),
        ("Fuehlermotte", 1, 205.0, 1150.0, "SHIVER", 0.0, 0.0, 0),
        ("Fuehlermotte", 3, 180.0, 700.0, "SHIVER", 0.0, 0.0, 0),
        ("Pfauenauge", 1, 245.0, 1180.0, "EYE_SPOTS", 0.0, 0.0, 0),
        ("Pfauenauge", 0, 238.0, 1600.0, "EYE_SPOTS", 0.0, 0.0, 0),
        ("Schleierfee", 0, 175.0, 2300.0, "VEIL_GLOW", 35.0, 25.0, 0),
        ("Schleierfee", 2, 285.0, 800.0, "VEIL_GLOW", 35.0, 25.0, 0),
        ("Hainaelteste", 4, 250.0, 600.0, "ELDER_SPREAD", 0.0, 0.0, 2),
    ]
    for name, floor, angle, radius, gesture, hover, light, stage in singles:
        mesh, material = asset(name)
        takt = json.load(open(os.path.join(os.path.dirname(ROOT), "Vael_Quellen", name, "03_analyse", "takt.json"), encoding="utf-8"))
        h = 0.0 if floor == 0 else TERRACES[floor - 1]["h"]
        fairy = spawn(unreal.VaelHainFairy, polar(angle, radius, h + 2.0), "Fee_{}_{}".format(name, placed + 1), "Feen",
                      unreal.Rotator(0.0, 0.0, angle))
        for key, value in (("fairy_mesh", mesh), ("fairy_material", material), ("body_height", takt["hoehe_cm"] * 0.55),
                           ("gesture", getattr(unreal.VaelFairyGesture, gesture)), ("hover_height", hover),
                           ("light_intensity", light), ("required_stage", stage), ("gesture_range", 350.0 + takt["hoehe_cm"] * 3.0)):
            fairy.set_editor_property(key, value)
        if name == "Schleierfee":  # she waters: glowing drops fall while she bends forward
            fairy.set_editor_property("drop_material", load("/Game/Vael/Wurzelforst/Blockout/Materialien/MI_WF_Feenlicht"))
        fairy.build_fairy()
        placed += 1
    return placed


class Scatter:
    """One AVaelScatterField per mesh (as BuildUrbaum.py)"""

    def __init__(self):
        self.instances = {}

    def add(self, mesh, location, yaw, scale):
        self.instances.setdefault(mesh.get_path_name(), (mesh, []))[1].append(
            unreal.Transform(location, unreal.Rotator(0.0, 0.0, yaw), unreal.Vector(scale, scale, scale)))

    def spawn(self, folder):
        total = 0
        for key, (mesh, transforms) in sorted(self.instances.items()):
            field = spawn(unreal.VaelScatterField, transforms[0].translation, mesh.get_name(), folder)
            field.setup_field(mesh, 0.0, True, False)
            field.add_scatter_instances(transforms)
            total += len(transforms)
        return total


def pack(folder):
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    found = [d.get_asset() for d in registry.get_assets_by_path(folder, recursive=True) if str(d.asset_class_path.asset_name) == "StaticMesh"]
    if not found:
        notes.append("no meshes in " + folder)
    return sorted(found, key=lambda m: m.get_name())


def window_material():
    path = "/Game/Vael/Refugium/Urbaum/M_UR_Fenster"
    if assets.does_asset_exist(path):
        return unreal.load_asset(path)
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_UR_Fenster", "/Game/Vael/Refugium/Urbaum", unreal.Material,
                                                                         unreal.MaterialFactoryNew())
    glow = library.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -300, 0)
    glow.set_editor_property("constant", unreal.LinearColor(4.0, 2.2, 0.9, 1.0))
    library.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    base = library.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -300, 200)
    base.set_editor_property("constant", unreal.LinearColor(0.3, 0.18, 0.08, 1.0))
    library.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def import_tunnel_picture():
    """The picture shown while Albruns Wurzelpfad carries the player (UI/VaelHUDTunnel.cpp)"""
    source = os.path.join(os.path.dirname(ROOT), "Vael_Quellen", "Wurzelpfad", "T_Wurzeltunnel.png")
    if not os.path.exists(source):
        notes.append("tunnel picture missing: " + source)
        return
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", source)
    task.set_editor_property("destination_path", "/Game/Vael/UI/Wurzelpfad")
    task.set_editor_property("destination_name", "T_Wurzeltunnel")
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset("/Game/Vael/UI/Wurzelpfad/T_Wurzeltunnel")
    if texture is not None:
        texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        texture.set_editor_property("never_stream", True)
        assets.save_loaded_asset(texture, False)
        log("tunnel picture imported")


def build():
    import_tunnel_picture()
    if assets.does_asset_exist(LEVEL_PATH):
        assets.delete_asset(LEVEL_PATH)
    world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    for key in ("Cube", "Cylinder", "Cone", "Sphere"):
        SHAPES[key.lower()] = load("/Engine/BasicShapes/{0}.{0}".format(key))
    SHAPES["fenster"] = window_material()
    wood = load(WOOD)
    dark = load(MAT + "MI_WF_Totholz") or wood
    bark = load(MAT + "MI_WF_Rinde") or dark
    moss = load(MAT + "MI_WF_Moos")
    lantern = load(LANTERN)
    lantern_mat = load(LANTERN_MATERIAL)

    # The place marker: no sky clock, no weather, no test dummies; the level brings its own light
    marker = spawn(unreal.VaelIndoorLevel, unreal.Vector(0.0, 0.0, 500.0), "Refugium am Urbaum", "Spiel")
    try:
        marker.set_editor_property("place_name", unreal.Text("Refugium am Urbaum"))
    except Exception as error:
        notes.append("place name: {}".format(error))

    # Ground: moss over everything, 90 x 90 m
    box(unreal.Vector(0.0, 0.0, -50.0), (26000.0, 26000.0, 100.0), "Boden", "Refugium/Boden", material=moss, tags=("Boden",))

    # The Urbaum itself at the middle, with a hidden trunk for the collision (the Tripo mesh has none worth walking on)
    tree_mesh = load(TREE)
    if tree_mesh is not None:
        tree = mesh_actor(tree_mesh, unreal.Vector(0.0, 0.0, -160.0 * TREE_SCALE), "Urbaum", "Refugium/Urbaum", yaw=0.0, scale=TREE_SCALE,
                          material=load(TREE_MATERIAL))
        tree.set_editor_property("tags", [unreal.Name(TAG), unreal.Name("FeenMitte")])
    trunk = mesh_actor(SHAPES["cylinder"], unreal.Vector(0.0, 0.0, 1500.0), "Stamm (Kollision)", "Refugium/Urbaum",
                       scale=(TRUNK_RADIUS / 50.0, TRUNK_RADIUS / 50.0, 30.0), collision=True)
    trunk.static_mesh_component.set_editor_property("visible", False)
    trunk.set_actor_hidden_in_game(True)

    # Giants of the forest around: smaller copies of the Urbaum, far off, as a wall of trunks (Pinterest pin 15)
    giants = 0
    for k in range(14):
        a = 360.0 * k / 14 + rng.uniform(-8, 8)
        r = rng.uniform(4200.0, 5200.0)
        if tree_mesh is not None:
            mesh_actor(tree_mesh, polar(a, r, -60.0), "Waldriese {}".format(k + 1), "Refugium/Wald", yaw=rng.uniform(0, 360),
                       scale=rng.uniform(0.28, 0.42), material=load(TREE_MATERIAL), shadow=False)
            giants += 1
    # an invisible ring so nobody walks out of the clearing
    for k in range(36):
        a = 10.0 * k
        box(polar(a, 3900.0, 400.0), (60.0, 2 * 3900.0 * math.sin(math.radians(5.0)) + 40.0, 1000.0), "Rand", "Refugium/Rand", yaw=a,
            hidden=True)

    # Floors, railings, stairs
    pieces = sum(floor_ring(t, wood, dark) for t in TERRACES)
    rails = railing(TERRACES[0], [(225.0, 9.0)], wood, dark)
    for t in TERRACES[1:]:
        rails += railing(t, [], wood, dark)
    end_rails(TERRACES[0], {}, wood, dark)
    end_rails(TERRACES[1], {220.0: (650.0, 870.0)}, wood, dark)
    end_rails(TERRACES[2], {235.0: (490.0, 710.0)}, wood, dark)
    end_rails(TERRACES[3], {225.0: (500.0, 700.0)}, wood, dark)
    planks = sum(stair(s, wood, dark) for s in STAIRS)

    # Huts
    view_houses = []
    for index, spec in enumerate(HOUSES):
        h = 0.0 if spec["ebene"] == 0 else TERRACES[spec["ebene"] - 1]["h"]
        house(index, spec, h, wood, dark, bark, moss, lantern, lantern_mat, view_houses)

    # The view: floors and roofs fade while they hide a player
    view = spawn(unreal.VaelRefugeView, unreal.Vector(0.0, 0.0, 0.0), "Durchsicht (Ebenen, Daecher)", "Spiel")
    view.set_editor_property("terraces", [unreal.VaelRefugeTerrace(tag=t["name"], height=t["h"], angles=unreal.Vector2D(*t["a"]),
                                                                    radii=unreal.Vector2D(*t["r"])) for t in TERRACES])
    view.set_editor_property("houses", [unreal.VaelRefugeHouse(roof_tag=h["tag"], center=h["centre"], extent=h["extent"], yaw=h["yaw"])
                                        for h in view_houses])

    # Lantern blossoms under the floors and along the railings, with a few warm lights
    lights = 0
    scatter = Scatter()
    for t in TERRACES:
        a0, a1 = t["a"]
        for k in range(int((a1 - a0) / 14.0) + 1):
            a = a0 + 7.0 + 14.0 * k
            if a > a1:
                break
            r = t["r"][1] - rng.uniform(40.0, 140.0)
            if lantern is not None:
                mesh_actor(lantern, polar(a, r, t["h"] - 95.0 - rng.uniform(0, 40)), "Lichterbluete", "Refugium/Licht", yaw=rng.uniform(0, 360),
                           scale=rng.uniform(0.35, 0.55), material=lantern_mat, shadow=False, tags=(t["name"],))
            if k % 2 == 0:
                point_light(polar(a, r, t["h"] - 120.0), "Laternenlicht", "Refugium/Licht", (1.0, 0.66, 0.34), 14.0, 700.0, tags=(t["name"],))
                lights += 1
    # ground lanterns along the way from the root knot to the stair
    for k in range(6):
        p = polar(225.0 + (8.0 if k % 2 else -8.0), 3000.0 - k * 130.0, 0.0)
        post(p, 160.0, 8.0, "Wegpfahl", "Refugium/Weg", dark, collision=False)
        if lantern is not None:
            mesh_actor(lantern, unreal.Vector(p.x, p.y, 150.0), "Weglaterne", "Refugium/Weg", scale=0.3, material=lantern_mat, shadow=False)
        point_light(unreal.Vector(p.x, p.y, 170.0), "Weglicht", "Refugium/Weg", (1.0, 0.66, 0.34), 6.0, 450.0)
        lights += 1

    # Plants: ferns and sorrel on the ground (not on the way), ivy on the railings, moss pads
    meshes = {key: pack(path) for key, path in PACKS.items()}
    plants = 0
    for k in range(900):
        a = rng.uniform(0, 360)
        r = 480.0 + (rng.random() ** 0.7) * 5200.0
        p = polar(a, r, 0.0)
        near_way = abs(((a - 225.0 + 180.0) % 360.0) - 180.0) < 9.0 and r > 1200.0
        near_hut = any(spec["ebene"] == 0 and math.hypot(p.x - polar(spec["a"], spec["r"]).x, p.y - polar(spec["a"], spec["r"]).y) < spec["groesse"] + 120.0
                       for spec in HOUSES)
        if near_way or near_hut:
            continue
        kind = "fern" if rng.random() < 0.55 else ("sorrel" if rng.random() < 0.7 else "moss")
        if meshes.get(kind):
            scatter.add(rng.choice(meshes[kind]), p, rng.uniform(0, 360), rng.uniform(0.8, 1.4) if kind == "fern" else rng.uniform(0.7, 1.2))
            plants += 1
    for t in TERRACES:
        a0, a1 = t["a"]
        for k in range(int((a1 - a0) / 6.0)):
            if meshes.get("ivy") and rng.random() < 0.55:
                scatter.add(rng.choice(meshes["ivy"]), polar(rng.uniform(a0, a1), t["r"][1] - 25.0, t["h"] - 30.0), rng.uniform(0, 360),
                            rng.uniform(0.6, 1.0))
                plants += 1
            if meshes.get("moss") and rng.random() < 0.4:
                scatter.add(rng.choice(meshes["moss"]), polar(rng.uniform(a0, a1), rng.uniform(t["r"][0] + 30.0, t["r"][0] + 120.0), t["h"]),
                            rng.uniform(0, 360), rng.uniform(0.5, 0.9))
                plants += 1
    scatter.spawn("Refugium/Pflanzen")

    # Fairies
    fairy_places = fairies(TAG)

    # The way back: Albruns root knot on the ground, south-west of the trunk, and the arrival
    back = {"ziel": "L_Vael", "ort": [0.0, 0.0]}
    if os.path.exists(RETURN_DATA):
        back = json.load(open(RETURN_DATA, encoding="utf-8"))
    knot = polar(225.0, 3250.0, 0.0)
    gate = spawn(unreal.VaelCaveEntrance, unreal.Vector(knot.x, knot.y, 100.0), "Wurzelpfad (zurück zum Urbaum)", "Spiel")
    gate.set_editor_property("target_level", back["ziel"])
    gate.set_editor_property("return_place", unreal.Vector2D(*back["ort"]))
    gate.set_editor_property("message", unreal.Text("Der Urbaum im Wurzelforst"))
    gate.set_editor_property("mouth_radius", 140.0)
    gate.set_editor_property("hint_radius", 420.0)
    gate.set_editor_property("hint", unreal.Text("Albruns Wurzelpfad führt zurück in den Wurzelforst"))
    gate.set_editor_property("root_tunnel", True)
    # the knot: roots arching over the mouth (Wurzelbogen from the Urbaum props) or a ring of root boxes
    arch = load("/Game/Vael/Requisiten/Wurzelforst/Wurzelbogen/SM_Wurzelbogen")
    if arch is not None:
        mesh_actor(arch, unreal.Vector(knot.x, knot.y, 0.0), "Wurzelknoten", "Spiel/Wurzelpfad", yaw=135.0, scale=0.55, collision=False)
    mesh_actor(SHAPES["cylinder"], unreal.Vector(knot.x, knot.y, 2.0), "Wurzelmund", "Spiel/Wurzelpfad", scale=(2.4, 2.4, 0.04),
               material=load(MAT + "MI_WF_Dunkel"))
    start = polar(225.0, 2750.0, 0.0)
    spawn(unreal.PlayerStart, unreal.Vector(start.x, start.y, 120.0), "Spielerstart (Ankunft)", "Spiel", unreal.Rotator(0.0, 0.0, 45.0))

    # Light: a low warm sun through the crown, a cool green sky, mist and shafts of light
    sun = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 3000), "Sonne durch die Krone", "Licht", unreal.Rotator(0.0, -38.0, 20.0))
    sc = sun.light_component
    sc.set_editor_property("intensity", 2.2)
    sc.set_editor_property("light_color", unreal.Color(150, 205, 255, 255))
    try:
        sc.set_editor_property("atmosphere_sun_light", True)
    except Exception:
        pass
    sky = spawn(unreal.SkyLight, unreal.Vector(0, 0, 2000), "Himmelslicht", "Licht")
    sky.light_component.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
    sky.light_component.set_editor_property("intensity", 1.2)
    sky.light_component.set_editor_property("light_color", unreal.Color(170, 220, 190, 255))
    try:
        sky.light_component.set_editor_property("lower_hemisphere_color", unreal.LinearColor(0.05, 0.08, 0.04, 1.0))
    except Exception:
        pass
    spawn(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), "Atmosphaere", "Licht")
    fog = spawn(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0), "Nebel", "Licht")
    f = fog.component
    f.set_editor_property("fog_density", 0.08)
    f.set_editor_property("fog_height_falloff", 0.05)
    f.set_editor_property("fog_inscattering_luminance", unreal.LinearColor(0.25, 0.42, 0.36, 1.0))
    f.set_volumetric_fog(True)
    beam = load("/Game/Vael/Refugium/Glutkammer/Probe/SM_GK_Lichtstrahl")
    beam_mat = load("/Game/Vael/Refugium/Glutkammer/Probe/M_GK_Lichtstrahl")
    for k in range(7):
        a = rng.uniform(150.0, 310.0)
        r = rng.uniform(900.0, 2800.0)
        if beam is not None:
            mesh_actor(beam, polar(a, r, 0.0), "Lichtstrahl", "Licht/Strahlen", yaw=rng.uniform(0, 360), pitch=rng.uniform(-14, -6),
                       scale=(rng.uniform(1.2, 2.2), rng.uniform(1.2, 2.2), 3.0), material=beam_mat, shadow=False)
    post_volume = spawn(unreal.PostProcessVolume, unreal.Vector(0, 0, 0), "Nachbearbeitung", "Licht")
    post_volume.set_editor_property("unbound", True)
    settings = post_volume.get_editor_property("settings")
    for key, value in (("auto_exposure_min_brightness", 0.6), ("auto_exposure_max_brightness", 1.4), ("auto_exposure_bias", 0.4),
                       ("bloom_intensity", 0.9), ("vignette_intensity", 0.45)):
        settings.set_editor_property("override_" + key, True)
        settings.set_editor_property(key, value)
    post_volume.set_editor_property("settings", settings)

    if unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL_PATH):
        log("saved " + LEVEL_PATH)
    else:
        unreal.log_error("[UrbaumRefugium] could not save")
    log("{} floor pieces, {} railing pieces, {} stair planks, {} huts, {} lights, {} plants, {} fairy places, {} giants".format(
        pieces, rails, planks, len(HOUSES), lights, plants, fairy_places, giants))
    for note in notes:
        log("NOTE " + note)


build()
