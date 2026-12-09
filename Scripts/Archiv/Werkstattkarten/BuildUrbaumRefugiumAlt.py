# OLD (until 08.12.2026): the refuge as its own level L_Urbaum. Replaced by BuildUrbaumRefugium.py (climb at the real Urbaum in L_Vael
# and the hall inside the trunk); kept so L_Urbaum can still be rebuilt for comparison.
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
# The Tripo models of the refugium (Scripts/ImportRefugiumTripo.py, 08.12.2026): sizes and paths per model. They are only the
# look; walking still happens on the simple boxes (style rules: walkable geometry is our own kit).
TRIPO_DATA = os.path.join(ROOT, "Scripts", "Data", "Refugium", "tripo_masse.json")
TRIPO = json.load(open(TRIPO_DATA, encoding="utf-8")) if os.path.exists(TRIPO_DATA) else {}
TRIPO_FRONT = 90.0  # a Tripo model looks along its local +Y (the drawing's front); door of a hut, face of a frame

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
LOOKOUT_RADIUS = 1000.0  # the hanging bridge leaves the outer end of floor 1 here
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


def tripo(name, location, label, folder, yaw=0.0, width=None, height=None, depth=None, pitch=0.0, roll=0.0, tags=(), shadow=True,
          anchor="bottom", stretch=None):
    """A Tripo model fitted by one measure (width = local X, depth = local Y, height = Z), standing with its bottom
    (anchor "bottom"), its top ("top") or its middle ("centre") on location; turned by yaw around its own middle.
    stretch: (x, y, z) extra factors on top of the uniform fit. Returns the actor and its size in cm after fitting."""
    data = TRIPO.get(name)
    mesh = load(data["mesh"]) if data else None
    if mesh is None:
        notes.append("Tripo missing " + name)
        return None, (0.0, 0.0, 0.0)
    lo, hi = data["min"], data["max"]
    size = [hi[i] - lo[i] for i in range(3)]
    if width:
        s = width / size[0]
    elif height:
        s = height / size[2]
    elif depth:
        s = depth / size[1]
    else:
        s = 1.0
    f = stretch or (1.0, 1.0, 1.0)
    scale = (s * f[0], s * f[1], s * f[2])
    # the middle of the model in its own space, turned with the actor, so location is the middle of the footprint
    mid = [(lo[i] + hi[i]) * 0.5 * scale[i] for i in range(3)]
    c, s_ = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    offset = unreal.Vector(mid[0] * c - mid[1] * s_, mid[0] * s_ + mid[1] * c, 0.0)
    z = {"bottom": lo[2] * scale[2], "top": hi[2] * scale[2], "centre": mid[2]}[anchor]
    where = unreal.Vector(location.x - offset.x, location.y - offset.y, location.z - z)
    actor = mesh_actor(mesh, where, label, folder, yaw=yaw, pitch=pitch, roll=roll, scale=scale, tags=tags, shadow=shadow)
    return actor, (size[0] * scale[0], size[1] * scale[1], size[2] * scale[2])


# ---------------------------------------------------------------- pieces

def rail_kind(height):
    """Dark braided roots near the ground, silver branches with pointed arches up in the crown"""
    return "Gelaender_Wurzelgeflecht" if height < 1000.0 else "Gelaender_Silberast"


RAIL_HEIGHT = 100.0


def rail(kind, location, label, folder, yaw, length, tags, pitch=0.0):
    """One carved railing module along yaw, stretched to length, always about a metre high"""
    data = TRIPO.get(kind)
    if not data:
        notes.append("Tripo missing " + kind)
        return None
    size_x = data["max"][0] - data["min"][0]
    size_z = data["max"][2] - data["min"][2]
    s = length / size_x
    return tripo(kind, location, label, folder, yaw=yaw, pitch=pitch, width=length, tags=tags,
                 stretch=(1.0, 1.0, RAIL_HEIGHT / (size_z * s)))[0]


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
        # a carved bracket (Tripo Konsole) under every second piece, its flat top under the planks, its back to the trunk;
        # dark root arches on the lower floors, silver branch fans higher up
        if k % 2 == 0:
            length = r1 - r0
            kind = "Konsole_Wurzelbogen" if terrace["h"] < 1000.0 else "Konsole_Astfaecher"
            tripo(kind, polar(a, r0 + length * 0.55, h - 30.0), "{} Konsole {:02d}".format(name, k + 1), folder, yaw=a,
                  width=min(length * 0.6, 380.0), anchor="top", tags=(name,))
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
            chord = 2.0 * edge * math.sin(math.radians((b - a) * 0.5))
            # one carved railing module per piece (Tripo Gelaender, posts at both ends, neighbours share them)
            rail(rail_kind(h), polar(mid, edge, h), "{} Gelaender".format(name), folder, mid - 90.0, chord + 14.0, (name,))
            # an invisible wall stops a fall
            box(polar(mid, edge, h + 50.0), (6.0, chord + 6.0, 110.0), "{} Bruestung".format(name), folder, yaw=mid, material=dark,
                tags=(name,), collision=True).static_mesh_component.set_visibility(False)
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
                rail(rail_kind(h), polar(angle, mid, h), "{} Gelaender Ende".format(name), folder, angle, nxt - r + 14.0, (name,))
                box(polar(angle, mid, h + 50.0), (nxt - r + 6.0, 6.0, 110.0), "{} Bruestung Ende".format(name), folder, yaw=angle,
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
        if "radial" in spec:
            # the wide stair from the ground: planks every 32 cm along the way
            steps = max(1, int(length / 32.0))
            for s in range(steps):
                t = (s + 0.5) / steps
                p = unreal.Vector(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, za + (zb - za) * t + 4.0)
                box(p, (22.0, width - 8.0, 8.0), "{} Stufe".format(spec["name"]), folder, yaw=yaw, material=wood, collision=False,
                    tags=tags)
                planks += 1
        else:
            # the winding stairs up the bark: bracket fungi as steps (Tripo Pilzstufe), every 55 cm, layered over each other;
            # tinder fungus low, pearl porling high; the ramp under them carries the walking
            steps = max(1, int(length / 55.0))
            kind = "Pilzstufe_Zunderschwamm" if z1 <= 900.0 else "Pilzstufe_Perlmuttporling"
            for s in range(steps):
                t = (s + 0.5) / steps
                p = unreal.Vector(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, za + (zb - za) * t + 6.0)
                tripo(kind, p, "{} Pilzstufe".format(spec["name"]), folder, yaw=yaw + 90.0 + rng.uniform(-8.0, 8.0),
                      width=width * rng.uniform(0.85, 0.98), anchor="top", tags=tags)
                planks += 1
        # carved railings on both sides, tilted with the stair
        side = unreal.Vector(-math.sin(math.radians(yaw)), math.cos(math.radians(yaw)), 0.0)
        for sign in ((-1.0, 1.0) if (k > 0 or "radial" in spec) else ()):  # the foot of a winding stair stays open at the sides
            off = unreal.Vector(side.x * sign * (width * 0.5 - 6.0), side.y * sign * (width * 0.5 - 6.0), 0.0)
            pieces = max(1, int(math.ceil(slope / 200.0)))
            for q in range(pieces):
                t = (q + 0.5) / pieces
                p = unreal.Vector(a.x + (b.x - a.x) * t + off.x, a.y + (b.y - a.y) * t + off.y, za + (zb - za) * t)
                rail(rail_kind(z1), p, "{} Gelaender".format(spec["name"]), folder, yaw, slope / pieces + 12.0, tags, pitch=pitch)
            box(unreal.Vector(mid.x + off.x, mid.y + off.y, mid.z + 55.0), (slope + 10.0, 6.0, 110.0), "{} Bruestung".format(spec["name"]),
                folder, yaw=yaw, pitch=pitch, tags=tags).static_mesh_component.set_visibility(False)
    return planks


# the look of each hut (Tripo, 08.12.2026): shell, roof, door frame, window frame
HUT_LOOK = [
    ("Huette_Wurzelgeflecht", "Dach_Rindenschindel", "Tuer_Wurzelbogen", "Fenster_Wurzelrund"),
    ("Huette_Lehmfachwerk", "Dach_Pilzhut", "Tuer_Wurzelbogen", "Fenster_Wurzelrund"),
    ("Huette_Wurzelgeflecht", "Dach_Lebendholz", "Tuer_Wurzelbogen", "Fenster_Wurzelrund"),
    ("Huette_Lehmfachwerk", "Dach_Rindenschindel", "Tuer_Wurzelbogen", "Fenster_Wurzelrund"),
    ("Huette_Silberflechtwerk", "Dach_Pilzhut", "Tuer_Silberast", "Fenster_Silberspitzoval"),
    ("Huette_Silberflechtwerk", "Dach_Lebendholz", "Tuer_Silberast", "Fenster_Silberspitzoval"),
    ("Huette_Silberflechtwerk", "Dach_Pilzhut", "Tuer_Silberast", "Fenster_Silberspitzoval"),
]
SHELL_HEIGHT = 265.0


def house(index, spec, floor_h, wood, dark, roof_mat, moss, lantern, lantern_mat, view_houses):
    """A round hut. Outside: the Tripo shell with its roof (both lifted away while someone is inside). Inside: low walls with a
    door to the outside (low on the camera side), a carved door and window frames, furniture; they only show while someone is
    inside (tag <roof>_Innen, AVaelRefugeView). The walls always block."""
    tag = "Ebene_{}".format(spec["ebene"]) if spec["ebene"] > 0 else "Boden"
    roof_tag = "Dach_{}".format(index + 1)
    inner_tag = roof_tag + "_Innen"
    shell_kind, roof_kind, door_kind, window_kind = HUT_LOOK[index % len(HUT_LOOK)]
    folder = "Refugium/Huetten/Huette {} ({})".format(index + 1, spec["innen"])
    centre = polar(spec["a"], spec["r"], floor_h)
    radius = spec["groesse"]
    out_yaw = spec["a"] + spec.get("tuer", 0.0)  # door outwards on the ground, along the walkway up on the floors
    tags = (tag,)
    inner = (inner_tag,)
    # floor a little above the planks, so it reads as the hut's own
    mesh_actor(SHAPES["cylinder"], unreal.Vector(centre.x, centre.y, floor_h + 4.0), "Huettenboden", folder,
               scale=(radius * 2.05 / 100.0, radius * 2.05 / 100.0, 0.08), material=wood, collision=True, tags=tags)

    # the shell: Tripo hut, its door towards out_yaw, stretched up so the door is high enough even on small huts
    data = TRIPO.get(shell_kind)
    width = radius * 2.0 * 1.08
    stretch = (1.0, 1.0, 1.0)
    if data:
        natural = (data["max"][2] - data["min"][2]) * width / (data["max"][0] - data["min"][0])
        stretch = (1.0, 1.0, max(1.0, SHELL_HEIGHT / natural))
    shell, shell_size = tripo(shell_kind, unreal.Vector(centre.x, centre.y, floor_h), "Huette", folder, yaw=out_yaw - TRIPO_FRONT,
                              width=width, stretch=stretch, tags=(tag, roof_tag))
    top = floor_h + (shell_size[2] if shell is not None else WALL_HEIGHT)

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
        p = unreal.Vector(centre.x + normal[0] * (radius - 6.0), centre.y + normal[1] * (radius - 6.0), floor_h + height * 0.5)
        box(p, (16.0, seg_width, height), "Wand", folder, yaw=a, material=wood if k % 2 else dark, tags=inner)
        # a window in the high walls beside the door: a warm pane in a carved frame
        if height == WALL_HEIGHT and k in (2, segments - 2):
            pane = unreal.Vector(p.x - normal[0] * 10.0, p.y - normal[1] * 10.0, floor_h + 170.0)
            box(pane, (18.0, seg_width * 0.45, 55.0), "Fenster", folder, yaw=a, material=SHAPES["fenster"], collision=False, tags=inner)
            tripo(window_kind, unreal.Vector(pane.x, pane.y, floor_h + 170.0), "Fensterrahmen", folder, yaw=a - TRIPO_FRONT + 180.0,
                  width=seg_width * 0.75, anchor="centre", tags=inner, shadow=False)
    # the door frame inside the opening, its face to the room
    door = (math.cos(math.radians(out_yaw)), math.sin(math.radians(out_yaw)))
    side = (-door[1], door[0])
    edge = door_half + math.degrees(9.0 / radius)
    opening = 2.0 * radius * math.sin(math.radians(edge))
    depth = radius * math.cos(math.radians(edge)) - 8.0
    tripo(door_kind, unreal.Vector(centre.x + door[0] * depth, centre.y + door[1] * depth, floor_h), "Tuerrahmen", folder,
          yaw=out_yaw - TRIPO_FRONT + 180.0, width=opening + 40.0, tags=inner)

    # roof: Tripo roof on the shell, overhanging it, not taller than the old cone; lifted away while someone is inside
    data = TRIPO.get(roof_kind)
    roof_w = radius * 2.0 * 1.32
    roof_stretch = (1.0, 1.0, 1.0)
    if data:
        natural = (data["max"][2] - data["min"][2]) * roof_w / (data["max"][0] - data["min"][0])
        roof_stretch = (1.0, 1.0, min(1.0, radius * 1.7 / natural))
    tripo(roof_kind, unreal.Vector(centre.x, centre.y, top - 25.0), "Dach", folder, yaw=rng.uniform(0, 360), width=roof_w,
          stretch=roof_stretch, tags=(tag, roof_tag))
    view_houses.append({"tag": roof_tag, "centre": unreal.Vector(centre.x, centre.y, floor_h + 130.0),
                        "extent": unreal.Vector(radius + 20.0, radius + 20.0, 150.0), "yaw": out_yaw})

    # inside, everything against the back wall (the trunk side), so the door stays free
    back = (-door[0], -door[1])

    def at(distance, across, z=0.0):
        return unreal.Vector(centre.x + back[0] * distance + side[0] * across, centre.y + back[1] * distance + side[1] * across, floor_h + z)

    facing = out_yaw - TRIPO_FRONT  # furniture with its front to the door
    small = radius < 170.0
    kind = spec["innen"]
    if kind == "schlafen":
        box(at(radius * 0.45, -radius * 0.25, 22.0), (95.0, 190.0, 40.0), "Bett (Kollision)", folder, yaw=out_yaw, material=dark,
            tags=tags, hidden=True)
        tripo("Moebel_Moosbett", at(radius * 0.45, -radius * 0.25), "Moosbett", folder, yaw=facing + 90.0, depth=150.0 if small else 195.0,
              tags=tags)
        tripo("Deko_Weidenkorb", at(radius * 0.2, radius * 0.5), "Weidenkorb", folder, yaw=rng.uniform(0, 360), height=45.0, tags=tags)
    elif kind in ("stube", "werkstatt"):
        tripo("Moebel_Baumscheibentisch", at(radius * 0.1, 0.0), "Baumscheibentisch", folder, yaw=rng.uniform(0, 360),
              width=105.0 if small else 140.0, tags=tags)
        box(at(radius * 0.1, 0.0, 40.0), (90.0, 90.0, 80.0), "Tisch (Kollision)", folder, tags=tags, hidden=True)
        for k in range(3):
            a = math.radians(120.0 * k + 30.0)
            mesh_actor(SHAPES["cylinder"], at(radius * 0.1 + math.cos(a) * 85.0, math.sin(a) * 85.0, 22.0), "Hocker", folder,
                       scale=(0.35, 0.35, 0.45), material=dark, collision=True, tags=tags)
        if kind == "werkstatt":
            tripo("Moebel_Kraeuterbank", at(radius * 0.7, radius * 0.3), "Kraeuterbank", folder, yaw=facing, width=150.0, tags=tags)
            box(at(radius * 0.7, radius * 0.3, 45.0), (60.0, 150.0, 90.0), "Werkbank (Kollision)", folder, yaw=out_yaw, tags=tags,
                hidden=True)
    elif kind == "vorrat":
        tripo("Deko_Tontoepfe", at(radius * 0.55, -radius * 0.35), "Tontoepfe", folder, yaw=facing, width=110.0, tags=tags)
        tripo("Deko_Weidenkorb", at(radius * 0.5, radius * 0.25), "Weidenkorb", folder, yaw=rng.uniform(0, 360), height=70.0, tags=tags)
        tripo("Deko_Weidenkorb", at(radius * 0.2, radius * 0.55), "Weidenkorb", folder, yaw=rng.uniform(0, 360), height=50.0, tags=tags)
        box(at(radius * 0.5, 0.0, 40.0), (70.0, 200.0, 80.0), "Vorrat (Kollision)", folder, yaw=out_yaw, tags=tags, hidden=True)
    elif kind == "schrein":
        mesh_actor(SHAPES["sphere"], at(radius * 0.4, 0.0, 50.0), "Schreinstein", folder, scale=(0.8, 0.8, 1.0), material=moss,
                   collision=True, tags=tags)
        tripo("Licht_Mondgluehbluete", at(radius * 0.35, radius * 0.5), "Mondgluehbluete", folder, yaw=facing, height=150.0, tags=tags)
    # a shelf on the back wall
    shelf = "Moebel_Hohlstammregal" if kind in ("vorrat", "werkstatt") else "Moebel_Wandregal"
    tripo(shelf, at(radius * 0.8, radius * 0.35), "Regal", folder, yaw=facing, height=150.0 if small else 175.0, tags=tags)
    box(at(radius * 0.86, radius * 0.35, 80.0), (24.0, 90.0, 160.0), "Regal (Kollision)", folder, yaw=out_yaw, tags=tags, hidden=True)
    # herbs hanging to dry from the ceiling
    tripo("Deko_Kraeuterbuendel", at(radius * 0.6, -radius * 0.45, 250.0), "Kraeuterbuendel", folder, yaw=facing, height=55.0,
          anchor="top", tags=tags, shadow=False)
    # a glow-mushroom lantern hanging inside, and its light
    tripo("Licht_Gluehpilzlaterne", at(0.0, 0.0, 255.0), "Gluehpilzlaterne", folder, yaw=rng.uniform(0, 360), height=70.0, anchor="top",
          tags=(tag, roof_tag), shadow=False)
    point_light(at(0.0, 0.0, 175.0), "Huettenlicht", folder, (1.0, 0.68, 0.38), 9.0, radius * 3.2, tags=tags)
    point_light(at(0.0, 0.0, 205.0), "Laternenschein", folder, (0.55, 0.95, 0.85), 3.0, radius * 2.0, tags=tags)
    if spec.get("rast"):
        spawn(unreal.VaelRestSpot, at(radius * 0.2, -radius * 0.25, 0.0), "Rastplatz (Moosbett)", "Spiel")
    # outside: a basket or pots by the door
    by_door = unreal.Vector(centre.x + door[0] * (radius + 60.0) + side[0] * 110.0, centre.y + door[1] * (radius + 60.0) + side[1] * 110.0,
                            floor_h)
    tripo("Deko_Tontoepfe" if index % 2 else "Deko_Weidenkorb", by_door, "Vor der Tuer", folder, yaw=rng.uniform(0, 360),
          height=55.0, tags=tags)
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


def gate(kind, location, yaw, width, stage, label, block):
    """A sleeping barrier (AVaelRefugeGate) with a Tripo Sperre: gone once the refugium reaches its stage"""
    data = TRIPO.get(kind)
    mesh = load(data["mesh"]) if data else None
    if mesh is None:
        notes.append("Tripo missing " + kind)
        return None
    g = spawn(unreal.VaelRefugeGate, location, label, "Spiel/Sperren", unreal.Rotator(0.0, 0.0, yaw))
    g.set_editor_property("refugium", "Urbaum")
    g.set_editor_property("open_at_stage", stage)
    s = width / (data["max"][0] - data["min"][0])
    g.setup_gate(mesh, None, unreal.Vector(s, s, s), unreal.Vector(*block))
    barrier = g.get_editor_property("barrier")
    lo, hi = data["min"], data["max"]
    barrier.set_editor_property("relative_location", unreal.Vector(-(lo[0] + hi[0]) * 0.5 * s, -(lo[1] + hi[1]) * 0.5 * s, -lo[2] * s))
    return g


def dress(dark):
    """Everything of the Hain around the huts (Tripo, 08.12.2026): gate and arch on the way, platforms under the ground huts,
    torch posts on the floors, glow lanterns under them, ground clusters, the garden with beds, brew station and root board,
    washing line, fairy nests, the sleeping barriers and the lookout with the hanging bridge. Returns the number of lights."""
    lights = 0
    folder = "Refugium/Hain"
    # the way in: the arch of the Hain, then the bridge gate at the foot of the wide stair
    tripo("Hain_Eingangsbogen", polar(225.0, 2850.0), "Eingangsbogen des Hains", folder, yaw=225.0 - TRIPO_FRONT, height=480.0)
    tripo("Steg_Brueckentor", polar(225.0, 2400.0), "Brueckentor", folder, yaw=225.0 - TRIPO_FRONT, height=430.0)
    # tree-slice platforms under the two ground huts
    for spec in HOUSES:
        if spec["ebene"] == 0:
            tripo("Plattform_Baumscheibe", polar(spec["a"], spec["r"], 3.0), "Baumscheibe", "Refugium/Huetten", yaw=rng.uniform(0, 360),
                  width=spec["groesse"] * 2.6, anchor="top", tags=("Boden",))
    # torch posts at both ends of every floor (flame and warm light; the post itself is unlit wood), a glow lantern under it
    for t in TERRACES:
        for k, a in enumerate((t["a"][0] + 3.0, t["a"][1] - 3.0)):
            p = polar(a, t["r"][1] - 55.0, t["h"])
            tripo("Licht_Fackelpfosten", p, "Fackelpfosten", "Refugium/Licht", yaw=a - TRIPO_FRONT, height=190.0, tags=(t["name"],))
            point_light(unreal.Vector(p.x, p.y, p.z + 200.0), "Fackellicht", "Refugium/Licht", (1.0, 0.55, 0.22), 12.0, 650.0,
                        tags=(t["name"],))
            lights += 1
        mid = (t["a"][0] + t["a"][1]) * 0.5
        lp = polar(mid, (t["r"][0] + t["r"][1]) * 0.5, t["h"] - 40.0)
        tripo("Licht_Gluehpilzlaterne", lp, "Gluehpilzlaterne", "Refugium/Licht", yaw=rng.uniform(0, 360), height=90.0, anchor="top",
              tags=(t["name"],), shadow=False)
        point_light(unreal.Vector(lp.x, lp.y, lp.z - 70.0), "Pilzlicht", "Refugium/Licht", (0.55, 0.95, 0.85), 5.0, 500.0, tags=(t["name"],))
        lights += 1
    # ground clusters: mushroom groups and fern stones in the clearing, never on the way or by a hut
    placed = []
    for kind, count, size in (("Boden_Pilzgruppe", 12, (90.0, 170.0)), ("Boden_Farnstein", 9, (110.0, 190.0))):
        tries = 0
        while count > 0 and tries < 400:
            tries += 1
            a = rng.uniform(0, 360)
            r = rng.uniform(1500.0, 3600.0)
            p = polar(a, r)
            if abs(((a - 225.0 + 180.0) % 360.0) - 180.0) < 11.0 or any(math.hypot(p.x - q.x, p.y - q.y) < 450.0 for q in placed):
                continue
            if any(spec["ebene"] == 0 and math.hypot(p.x - polar(spec["a"], spec["r"]).x, p.y - polar(spec["a"], spec["r"]).y) <
                   spec["groesse"] + 250.0 for spec in HOUSES):
                continue
            tripo(kind, p, kind.split("_")[1], folder + "/Boden", yaw=rng.uniform(0, 360), width=rng.uniform(*size))
            placed.append(p)
            count -= 1
    # the garden: a stone circle with three seed beds (players sow here, VaelRefugiumClutch stage 1), the brew station,
    # and the root board of Die Waage at the foot of the stair
    ring = polar(160.0, 2650.0)
    tripo("Boden_Steinkreis", ring, "Steinkreis (Garten)", folder + "/Garten", yaw=rng.uniform(0, 360), width=520.0)
    for k in range(3):
        a = 160.0 + (k - 1) * 120.0
        bed = unreal.Vector(ring.x + math.cos(math.radians(a)) * 160.0, ring.y + math.sin(math.radians(a)) * 160.0, 0.0)
        tripo("Station_Saatbeet", bed, "Saatbeet {}".format(k + 1), folder + "/Garten", yaw=a + 90.0, width=170.0)
        clutch = spawn(unreal.VaelRefugiumClutch, unreal.Vector(bed.x, bed.y, 2.0), "Beetplatz {} (Stufe I)".format(k + 1), "Spiel/Beete",
                       unreal.Rotator(0.0, 0.0, a))
        clutch.set_editor_property("refugium", "Urbaum")
        clutch.set_editor_property("stage", 1)
        clutch.set_editor_property("place_id", "Garten{:02d}".format(k + 1))
    brew = polar(172.0, 2180.0)
    tripo("Station_Braustation", brew, "Braustation", folder + "/Garten", yaw=172.0 - TRIPO_FRONT, width=190.0)
    box(unreal.Vector(brew.x, brew.y, 70.0), (110.0, 170.0, 140.0), "Braustation (Kollision)", folder + "/Garten", yaw=172.0 + 90.0,
        hidden=True)
    spawn(unreal.VaelBrewTable, unreal.Vector(brew.x, brew.y, 0.0), "Braustation (Hexenkueche)", "Spiel",
          unreal.Rotator(0.0, 0.0, 172.0 - 180.0))
    board = polar(236.0, 2480.0)
    tripo("Station_Waagetafel", board, "Waagetafel", folder + "/Garten", yaw=236.0 - TRIPO_FRONT, height=210.0)
    spawn(unreal.VaelBalanceBoard, board, "Wurzeltafel (Waage)", "Spiel", unreal.Rotator(0.0, 0.0, 236.0 - 180.0))
    lights += 2
    # a washing line between two posts beside the workshop hut
    line = polar(207.0, 2320.0)
    tripo("Deko_Waescheleine", line, "Waescheleine", folder, yaw=207.0 + 90.0, width=380.0)
    # fairy nests: knot holes in the trunk, cocoons hanging under the floors
    for h, a in ((260.0, 165.0), (1150.0, 255.0), (2150.0, 205.0), (2600.0, 280.0)):
        tripo("Feennest_Astloch", polar(a, TRUNK_RADIUS - 20.0, h), "Feennest (Astloch)", folder + "/Feennester", yaw=a - TRIPO_FRONT,
              height=130.0, anchor="centre", shadow=False)
    for t in TERRACES[1:3]:
        for a in (t["a"][0] + 12.0, t["a"][1] - 15.0):
            tripo("Feennest_Kokon", polar(a, t["r"][0] + 160.0, t["h"] - 30.0), "Feennest (Kokon)", folder + "/Feennester",
                  yaw=rng.uniform(0, 360), height=95.0, anchor="top", tags=(t["name"],), shadow=False)
    # the sleeping barriers: a thorn wall closes the stair to floor 4 until Akt II (stage 2, the Hainälteste)
    s3 = STAIRS[3]
    radius, a_from, _ = s3["bogen"]
    gate("Sperre_Dornenwall", polar(a_from + 8.0, radius, s3["z"][0] + 45.0), a_from + 8.0, s3["breite"] + 90.0, 2, "Dornenwall (Stufe 2)",
         (s3["breite"] * 0.5 + 30.0, 30.0, 150.0))

    # the lookout: from the outer end of floor 1 a hanging bridge to a bracket-fungus platform on a dark stem; a sleeping bud
    # keeps it closed until stage 3
    t = TERRACES[0]
    h = t["h"]
    r = LOOKOUT_RADIUS
    a0 = t["a"][1]
    a1 = a0 + 17.0
    mid = (a0 + a1) * 0.5
    chord = 2.0 * r * math.sin(math.radians((a1 - a0) * 0.5))
    bridge_yaw = mid + 90.0
    tripo("Deko_Haengebruecke", polar(mid, r, h - 40.0), "Haengebruecke", folder + "/Ausguck", yaw=bridge_yaw, width=chord + 60.0,
          tags=(t["name"],))
    box(polar(mid, r, h - 15.0), (chord + 40.0, 150.0, 30.0), "Bruecke (Lauf)", folder + "/Ausguck", yaw=bridge_yaw, hidden=True,
        tags=(t["name"],))
    for sign in (-1.0, 1.0):
        side = polar(mid, r + sign * 80.0, h + 50.0)
        box(side, (chord + 40.0, 8.0, 120.0), "Bruecke (Halt)", folder + "/Ausguck", yaw=bridge_yaw, hidden=True, tags=(t["name"],))
    for a in (a0 + 1.0, a1 - 1.0):
        for sign in (-1.0, 1.0):
            tripo("Deko_Seilknoten", polar(a, r + sign * 85.0, h), "Seilknoten", folder + "/Ausguck", yaw=bridge_yaw, height=40.0,
                  tags=(t["name"],), shadow=False)
    deck = polar(a1 + 9.0, r)
    deck_r = 190.0
    post(polar(a1 + 9.0, r, 0.0), h - 60.0, 45.0, "Stamm des Ausgucks", folder + "/Ausguck", dark, tags=("Boden",))
    tripo("Plattform_Baumpilz", unreal.Vector(deck.x, deck.y, h + 4.0), "Ausguck (Baumpilz)", folder + "/Ausguck",
          yaw=a1 + 9.0 - TRIPO_FRONT, width=deck_r * 2.3, anchor="top", tags=(t["name"],))
    walk = mesh_actor(SHAPES["cylinder"], unreal.Vector(deck.x, deck.y, h - 15.0), "Ausguck (Boden)", folder + "/Ausguck",
                      scale=(deck_r * 2.0 / 100.0, deck_r * 2.0 / 100.0, 0.3), collision=True, tags=(t["name"],))
    walk.static_mesh_component.set_editor_property("visible", False)
    walk.set_actor_hidden_in_game(True)
    # a ring of invisible walls around the lookout, open towards the bridge
    to_bridge = math.degrees(math.atan2(polar(mid, r).y - deck.y, polar(mid, r).x - deck.x))
    for k in range(12):
        a = 30.0 * k
        if abs(((a - to_bridge + 180.0) % 360.0) - 180.0) < 25.0:
            continue
        p = unreal.Vector(deck.x + math.cos(math.radians(a)) * deck_r, deck.y + math.sin(math.radians(a)) * deck_r, h + 50.0)
        box(p, (10.0, 2.0 * deck_r * math.sin(math.radians(15.0)) + 20.0, 120.0), "Ausguck (Halt)", folder + "/Ausguck", yaw=a,
            hidden=True, tags=(t["name"],))
    tripo("Licht_Mondgluehbluete", unreal.Vector(deck.x, deck.y, h), "Mondgluehbluete (Ausguck)", folder + "/Ausguck",
          yaw=rng.uniform(0, 360), height=190.0, tags=(t["name"],))
    point_light(unreal.Vector(deck.x, deck.y, h + 160.0), "Ausgucklicht", folder + "/Ausguck", (0.85, 0.82, 1.0), 6.0, 500.0,
                tags=(t["name"],))
    lights += 1
    gate("Sperre_Schlafknospe", polar(a0 + 2.5, r, h), a0 + 2.5, 200.0, 3, "Schlafknospe (Stufe 3)", (90.0, 40.0, 140.0))
    return lights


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
    end_rails(TERRACES[0], {TERRACES[0]["a"][1]: (LOOKOUT_RADIUS - 110.0, LOOKOUT_RADIUS + 110.0)}, wood, dark)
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
    # moon-glow blossoms (Tripo) light the way from the root knot to the stair, a cool white against the amber of the tree
    for k in range(6):
        p = polar(225.0 + (8.0 if k % 2 else -8.0), 3000.0 - k * 130.0, 0.0)
        tripo("Licht_Mondgluehbluete", p, "Mondgluehbluete", "Refugium/Weg", yaw=rng.uniform(0, 360), height=rng.uniform(170.0, 210.0))
        point_light(unreal.Vector(p.x, p.y, 150.0), "Weglicht", "Refugium/Weg", (0.85, 0.82, 1.0), 6.0, 450.0)
        lights += 1
    lights += dress(dark)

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
