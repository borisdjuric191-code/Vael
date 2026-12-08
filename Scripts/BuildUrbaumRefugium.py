# The refugium of the Wurzelforst at the Urbaum, in the open world L_Vael (Boris 08.12.2026: "am Urbaum direkt, am Hain selber",
# no arch that carries one to another tree; the entrance "ganz oben in den Baum rein", inside "ein riesen Raum" with two or three
# rooms branching off, decked out with all the Tripo pieces; "innen größer als außen, als kleiner Feenzauber" instead of a bigger
# tree; climbing up should show more of the tree).
#
# Two parts, both rebuilt on every run (tag "UrbaumRefugium"):
#   1. The climb at the real Urbaum of the Hain (the ported Urstamm in L_Vael): two huts on the ground, a wide stair up from the
#      south-west, three floors winding up the camera side of the trunk with huts, carved railings, bracket-fungus stairs, a
#      lookout with a hanging bridge, and at the top under the crown the Kronenpforte: a silver door into the trunk.
#      The trunk gets a hidden collision (the Tripo tree has none: one walked through it). The leaves of the crown fade while
#      they hide a player up there (AVaelRefugeView, tag UrbaumKrone on the Holunder and Palmwedel fields).
#   2. The hall inside the trunk, far bigger than the trunk (the fairy spell): it lies beside the land like the caves of the
#      Eisenschlund (south of it, 100 m up; World Partition streams by X/Y), the door hops there without loading
#      (AVaelCaveEntrance::bInLevel) and an exit on the upper gallery hops back to the door.
#      A round hall of 36 m, light falling through a shaft onto a pool in the middle, the far half a tall bark wall with two
#      galleries and a wall stair, the camera half low (the iso camera looks north-east and down), a waterfall, the garden with
#      three seed beds, the brew station, the root board of Die Waage, a long table, shelves; off it the Schlafkammer (moss bed,
#      rest), the Schrein der Hainältesten (thorn wall until stage 2) and the Feenkammer (sleeping bud until stage 3).
# Style rules: Docs/Refugium_Urbaum_Stilregeln.md and the Pinterest board "Refugium Hain" (pins 1-5, 9-12, 16).
# The old knot of Albruns Wurzelpfad on the ground (L_Urbaum) is removed in L_Vael and in L_Wurzelforst_Blockout.
#
# Run with the editor closed:
#   UnrealEditor-Cmd.exe C:/Projekte/Vael/Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/BuildUrbaumRefugium.py" -unattended -nosplash

import json
import math
import os
import random

import unreal

LEVEL_PATH = "/Game/Vael/Maps/L_Vael"
BLOCKOUT = "/Game/Vael/Maps/L_Wurzelforst_Blockout"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LANTERN = "/Game/Vael/Requisiten/Wurzelforst/Lichterbluete/SM_Lichterbluete"
LANTERN_MATERIAL = "/Game/Vael/Wurzelforst/Urbaum/M_WF_Lichterbluete"
FEEN = "/Game/Vael/Requisiten/Feen"
WOOD = "/Game/Vael/Refugium/Glutkammer/Probe/MI_GK_Holz"
MAT = "/Game/Vael/Wurzelforst/Blockout/Materialien/"
FAB = "/Game/Fab/Megascans"
PACKS = {
    "fern": FAB + "/Plants/Lady_Fern_wdvlditia",
    "ivy": FAB + "/Plants/English_Ivy_xfcnebhqx",
    "moss": "/Game/Megascans/3D_Assets/IcelandicMossClusters",
    "balsam": FAB + "/Plants/Small_Balsam_xefmcgrqx",
    "violet": FAB + "/Plants/Violet_Wood_Sorrel_uchkajuia",
    "sorrel": FAB + "/Plants/Wood_Sorrel_wcwmchzja",
}
TAG = "UrbaumRefugium"
OLD_KNOT_TAG = "UrbaumWurzelpfad"
CROWN_TAG = "UrbaumKrone"
CROWN_FIELDS = ("Urbaum_Holunder", "Urbaum_Palmwedel")
FOLDER = "Wurzelforst/3_Ewiger_Hain/Refugium am Urbaum"
SEED = 61
TRIPO_DATA = os.path.join(ROOT, "Scripts", "Data", "Refugium", "tripo_masse.json")
TRIPO = json.load(open(TRIPO_DATA, encoding="utf-8")) if os.path.exists(TRIPO_DATA) else {}
TRIPO_FRONT = 90.0  # a Tripo model looks along its local +Y (the drawing's front)
CAMERA_BACK = (-math.cos(math.radians(45.0)), -math.sin(math.radians(45.0)))
FLAG = "Wurzelpfad.Urbaum"  # the same flag as the old knot, so a woken door stays woken

# ---------------------------------------------------------------- the climb (cm, heights over the tree's origin, which lies
# 80 cm under the ground at the trunk; the trunk is about 3.3 m thick in radius from 4 to 16 m, the crown forks at 16-17 m)
TRUNK_COLLISION = 340.0
INNER = 370.0
TERRACES = [
    {"name": "Ebene_1", "h": 560.0, "a": (135.0, 300.0), "r": (INNER, 1250.0)},
    {"name": "Ebene_2", "h": 930.0, "a": (210.0, 310.0), "r": (INNER, 1100.0)},
    {"name": "Ebene_3", "h": 1300.0, "a": (140.0, 235.0), "r": (INNER, 1000.0)},
    {"name": "Kronenpforte", "h": 1650.0, "a": (190.0, 290.0), "r": (INNER, 950.0)},
]
STAIR_FOOT = 2700.0
STAIRS = [
    {"name": "Treppe_0", "z": (None, 560.0), "radial": (225.0, STAIR_FOOT, 1240.0), "breite": 300.0, "tag": "Ebene_1"},
    {"name": "Treppe_1", "z": (560.0, 930.0), "bogen": (760.0, 162.0, 220.0), "breite": 220.0, "tag": "Ebene_2"},
    {"name": "Treppe_2", "z": (930.0, 1300.0), "bogen": (620.0, 296.0, 233.0), "breite": 220.0, "tag": "Ebene_3"},
    {"name": "Treppe_3", "z": (1300.0, 1650.0), "bogen": (520.0, 142.0, 215.0), "breite": 210.0, "tag": "Kronenpforte"},
]
HOUSES = [
    {"ebene": 0, "a": 195.0, "r": 1900.0, "groesse": 220.0, "innen": "werkstatt"},
    {"ebene": 0, "a": 258.0, "r": 2000.0, "groesse": 200.0, "innen": "vorrat"},
    {"ebene": 1, "a": 150.0, "r": 1040.0, "groesse": 190.0, "innen": "schlafen", "tuer": 90.0},
    {"ebene": 1, "a": 195.0, "r": 1080.0, "groesse": 170.0, "innen": "stube", "tuer": 90.0},
    {"ebene": 2, "a": 266.0, "r": 960.0, "groesse": 130.0, "innen": "schlafen", "tuer": -90.0},
    {"ebene": 3, "a": 160.0, "r": 860.0, "groesse": 130.0, "innen": "stube", "tuer": 90.0},
]
DOOR_ANGLE = 240.0  # the Kronenpforte faces the camera side
LOOKOUT_RADIUS = 1050.0

# ---------------------------------------------------------------- the hall (cm, around its middle on the floor)
HALL_X = -60000.0      # south of the land (it starts at X 0), north of the caves (they end at X -150000)
HALL_Z = 10000.0
R = 1800.0             # radius of the hall
WALL_H = 2300.0
PARAPET = 110.0
SEGMENTS = 64
GALLERIES = [
    {"name": "Galerie_Unten", "h": 450.0, "a": (100.0, 148.0), "r": (1450.0, 1790.0)},
    {"name": "Galerie_Oben", "h": 900.0, "a": (-35.0, 55.0), "r": (1450.0, 1790.0)},
    {"name": "Galerie_Krone", "h": 1350.0, "a": (-40.0, 140.0), "r": (1450.0, 1790.0)},
]
# the spiral stair (Pinterest pins 4 and 16): free in the hall in front of the far wall, round a column wound with ivy; two and a
# half turns up to the crown gallery, a bridge to the upper gallery on the way (it leaves where the stair faces the wall)
# hanging bridges (Tripo Deko_Haengebruecke in a sagging row) across the hall between two points of the crown gallery
HALL_BRIDGES = [
    {"name": "Haengebruecke_Quer", "gallery": 2, "a": (132.0, -32.0), "sag": 170.0},
    {"name": "Haengebruecke_Bogen", "gallery": 2, "a": (100.0, 24.0), "sag": 120.0},
]
SPIRAL_AT = (5.0, 950.0)   # angle, radius in the hall
SPIRAL_PATH = 260.0        # radius of the walking line
SPIRAL_WIDTH = 220.0
SPIRAL_START = 160.0       # world direction of the foot (towards the middle of the hall)
SPIRAL_TURN = 900.0        # degrees up to the crown gallery
SPIRAL_RISE = 1.5          # cm per degree: 900 at 600 degrees (bridge to Galerie_Oben), 1350 at 900 (Galerie_Krone)
HALL_STAIRS = [
    {"name": "Wandtreppe_Oben", "z": (900.0, 450.0), "bogen": (1620.0, 55.0, 100.0), "breite": 250.0, "tag": "Galerie_Oben",
     "stufe": "Pilzstufe_Perlmuttporling", "gelaender": "Gelaender_Silberast"},
    {"name": "Wandtreppe_Unten", "z": (450.0, 0.0), "bogen": (1620.0, 148.0, 195.0), "breite": 250.0, "tag": "Galerie_Unten",
     "stufe": "Pilzstufe_Zunderschwamm", "gelaender": "Gelaender_Wurzelgeflecht"},
]
EXIT_ANGLE = -15.0      # the door on the upper gallery, back out to the Kronenpforte
ROOMS = [
    {"name": "Schlafkammer", "a": 281.25, "innen": "schlafen"},
    {"name": "Schrein der Hainältesten", "a": 135.0, "innen": "schrein", "sperre": ("Sperre_Dornenwall", 2)},
    {"name": "Feenkammer", "a": 236.25, "innen": "feen", "sperre": ("Sperre_Schlafknospe", 3)},
]
ROOM_R = 450.0
ROOM_AT = R + 650.0
WATERFALL_ANGLE = 315.0

assets = unreal.EditorAssetLibrary
library = unreal.MaterialEditingLibrary
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
rng = random.Random(SEED)
notes = []
SHAPES = {}
O = [unreal.Vector(0.0, 0.0, 0.0)]  # the origin polar() works around: the tree, then the hall
WORLD = [None]
COUNT = {"actors": 0, "lights": 0}


def log(message):
    unreal.log_warning("[UrbaumRefugium] " + message)


def load(path):
    asset = unreal.load_asset(path)
    if asset is None:
        notes.append("missing " + path)
    return asset


def polar(angle, radius, z=0.0):
    a = math.radians(angle)
    o = O[0]
    return unreal.Vector(o.x + math.cos(a) * radius, o.y + math.sin(a) * radius, o.z + z)


def ground_z(x, y):
    """Height of the landscape at a place (only the landscape, never what this script built)"""
    hits = unreal.SystemLibrary.line_trace_multi(WORLD[0], unreal.Vector(x, y, O[0].z + 8000.0), unreal.Vector(x, y, O[0].z - 8000.0),
                                                 unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    for hit in hits or []:
        t = hit.to_tuple()
        if t[9] is not None and isinstance(t[9], unreal.LandscapeProxy):
            return t[4].z
    return None


def on_ground(p, lift=0.0):
    z = ground_z(p.x, p.y)
    return unreal.Vector(p.x, p.y, (z if z is not None else p.z) + lift)


# ---------------------------------------------------------------- actors

def spawn(actor_class, location, label, folder, rotation=None, tags=()):
    actor = actors.spawn_actor_from_class(actor_class, location, rotation or unreal.Rotator(0.0, 0.0, 0.0))
    actor.set_folder_path(FOLDER + "/" + folder)
    actor.set_actor_label(label)
    actor.set_editor_property("tags", [unreal.Name(TAG)] + [unreal.Name(t) for t in tags])
    COUNT["actors"] += 1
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


def wall_stop(location, size, label, folder, yaw=0.0, pitch=0.0, tags=()):
    """An invisible wall"""
    return box(location, size, label, folder, yaw=yaw, pitch=pitch, tags=tags, hidden=True)


def disc(location, radius, thickness, label, folder, material, collision=True, tags=()):
    return mesh_actor(SHAPES["cylinder"], unreal.Vector(location.x, location.y, location.z - thickness * 0.5), label, folder,
                      scale=(radius / 50.0, radius / 50.0, thickness / 100.0), material=material, collision=collision, tags=tags)


def plank_floor(centre, radius, label, folder, material, thick=40.0, tile=300.0):
    """A round floor of tiles in rings (one disc stretched its wood over the whole hall); top at centre.z"""
    disc(centre, tile * 0.5 + 10.0, thick, label, folder, material)
    r = tile * 0.5
    while r < radius:
        width = min(tile, radius - r)
        mid = r + width * 0.5
        n = max(6, int(math.ceil(2.0 * math.pi * mid / tile)))
        for k in range(n):
            a = 360.0 * (k + 0.5) / n
            chord = 2.0 * (r + width) * math.sin(math.pi / n) + 6.0
            p = unreal.Vector(centre.x + math.cos(math.radians(a)) * mid, centre.y + math.sin(math.radians(a)) * mid, centre.z - thick * 0.5)
            box(p, (width + 4.0, chord, thick), label, folder, yaw=a, material=material)
        r += width


def hide(actor):
    """Keeps an actor as collision only (its look comes from a Tripo model)"""
    if actor is not None:
        actor.set_actor_hidden_in_game(True)
        actor.static_mesh_component.set_editor_property("visible", False)
    return actor


def tree_post(foot, height, label, folder, tags=(), thick=55.0):
    """A slender silver tree trunk (Tripo Stammstuetze) from foot up to height, its fork carrying what lies on top;
    squeezed or widened so its trunk stays about thick cm whatever its height"""
    f = max(0.6, min(1.7, thick / (0.075 * height)))
    return tripo("Stammstuetze", foot, label, folder, yaw=rng.uniform(0, 360),
                 height=height, stretch=(f, f, 1.0), tags=tags)


def flat_rug(centre, diameter, label, folder, yaw=0.0, tags=()):
    """The Tripo rug was modelled standing up: laid flat (roll 90), squashed to a few cm, then moved so it lies round centre"""
    data = TRIPO.get("Teppich")
    if not data:
        notes.append("Tripo missing Teppich")
        return None
    s = diameter / (data["max"][0] - data["min"][0])
    actor = mesh_actor(load(data["mesh"]), centre, label, folder, yaw=yaw, roll=90.0, scale=(s, s * 0.06, s), tags=tags, shadow=False)
    origin, extent = actor.get_actor_bounds(False)
    loc = actor.get_actor_location()
    actor.set_actor_location(unreal.Vector(loc.x + centre.x - origin.x, loc.y + centre.y - origin.y, loc.z + centre.z + 1.5 - (origin.z - extent.z)),
                             False, False)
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
    COUNT["lights"] += 1
    return light


def tripo(name, location, label, folder, yaw=0.0, width=None, height=None, depth=None, pitch=0.0, roll=0.0, tags=(), shadow=True,
          anchor="bottom", stretch=None):
    """A Tripo model fitted by one measure (width = local X, depth = local Y, height = Z), standing with its bottom
    (anchor "bottom"), its top ("top") or its middle ("centre") on location; turned by yaw around its own middle.
    Returns the actor and its size in cm after fitting."""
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
    mid = [(lo[i] + hi[i]) * 0.5 * scale[i] for i in range(3)]
    c, s_ = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    offset = unreal.Vector(mid[0] * c - mid[1] * s_, mid[0] * s_ + mid[1] * c, 0.0)
    z = {"bottom": lo[2] * scale[2], "top": hi[2] * scale[2], "centre": mid[2]}[anchor]
    where = unreal.Vector(location.x - offset.x, location.y - offset.y, location.z - z)
    actor = mesh_actor(mesh, where, label, folder, yaw=yaw, pitch=pitch, roll=roll, scale=scale, tags=tags, shadow=shadow)
    return actor, (size[0] * scale[0], size[1] * scale[1], size[2] * scale[2])


def glass(centre, angle, width, height, label, folder, tags=(), thick=8.0):
    """A glowing pane shaped like its frame's opening (an upright ellipse), facing along angle"""
    return mesh_actor(SHAPES["cylinder"], centre, label, folder, yaw=angle, pitch=90.0,
                      scale=(height / 100.0, width / 100.0, thick / 100.0), material=SHAPES["fenster"], tags=tags, shadow=False)


def window(kind, centre, angle, width, label, folder, tags=()):
    """A Tripo window frame (front to the room, angle = the wall's outward normal) with a pane that fits its opening"""
    data = TRIPO.get(kind)
    height = width * (data["max"][2] - data["min"][2]) / (data["max"][0] - data["min"][0]) if data else width
    opening = (0.56, 0.7) if kind == "Fenster_Silberspitzoval" else (0.6, 0.55)
    back = unreal.Vector(centre.x + math.cos(math.radians(angle)) * 6.0, centre.y + math.sin(math.radians(angle)) * 6.0, centre.z)
    glass(back, angle, width * opening[0], height * opening[1], label + " (Glas)", folder, tags)
    tripo(kind, centre, label, folder, yaw=angle - TRIPO_FRONT + 180.0, width=width, anchor="centre", tags=tags, shadow=False)
    return height


def door_glow(bottom, angle, frame_height, label, folder, tags=()):
    """The warm glow inside a pointed door frame (Tuer_Silberast): an upright ellipse that fills the arch"""
    centre = unreal.Vector(bottom.x, bottom.y, bottom.z + frame_height * 0.46)
    glass(centre, angle, frame_height * 0.44, frame_height * 0.88, label, folder, tags, thick=12.0)


def facing_centre(angle):
    """yaw of a Tripo model at polar angle whose front looks at the middle (of the tree or the hall)"""
    return angle + 180.0 - TRIPO_FRONT


def facing_out(angle):
    return angle - TRIPO_FRONT


# ---------------------------------------------------------------- floors, railings, stairs (climb and galleries)

RAIL_HEIGHT = 100.0


def rail_kind(height):
    """Dark braided roots near the ground, silver branches with pointed arches higher up"""
    return "Gelaender_Wurzelgeflecht" if height < 1000.0 else "Gelaender_Silberast"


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


def floor_ring(terrace, wood, folder, brackets_out=False, bracket=None):
    """Planks of one floor as boxes, carved brackets under every second piece (their back to the trunk, or to the hall wall)"""
    name, h = terrace["name"], terrace["h"]
    a0, a1 = terrace["a"]
    r0, r1 = terrace["r"]
    step = 8.0 if r1 < 1500.0 else 4.0
    count = max(2, int(math.ceil((a1 - a0) / step)))
    step = (a1 - a0) / count
    for k in range(count):
        a = a0 + step * (k + 0.5)
        mid = (r0 + r1) * 0.5
        width = 2.0 * r1 * math.sin(math.radians(step * 0.5)) + 12.0
        box(polar(a, mid, h - 15.0), (r1 - r0, width, 30.0), "{} Boden {:02d}".format(name, k + 1), folder, yaw=a, material=wood, tags=(name,))
        if k % 2 == 0:
            length = r1 - r0
            kind = bracket or ("Konsole_Wurzelbogen" if h < 1000.0 else "Konsole_Astfaecher")
            at_r = r1 - length * 0.55 if brackets_out else r0 + length * 0.55
            tripo(kind, polar(a, at_r, h - 30.0), "{} Konsole".format(name), folder, yaw=a + (180.0 if brackets_out else 0.0),
                  width=min(length * 0.6, 380.0), anchor="top", tags=(name,))
    return count


def railing(terrace, edge, folder, kind=None, gaps=()):
    """Carved railing modules and an invisible wall along one arc edge of a floor"""
    name, h = terrace["name"], terrace["h"]
    a0, a1 = terrace["a"]
    step_deg = math.degrees(180.0 / edge)  # a module every 1.8 m
    a = a0
    pieces = 0
    while a < a1 - 0.01:
        b = min(a + step_deg, a1)
        mid = (a + b) * 0.5
        if not any(abs(mid - g) < w for g, w in gaps):
            chord = 2.0 * edge * math.sin(math.radians((b - a) * 0.5))
            rail(kind or rail_kind(h), polar(mid, edge, h), "{} Gelaender".format(name), folder, mid - 90.0, chord + 14.0, (name,))
            wall_stop(polar(mid, edge, h + 60.0), (6.0, chord + 6.0, 130.0), "{} Bruestung".format(name), folder, yaw=mid, tags=(name,))
            pieces += 1
        a = b
    return pieces


def end_rails(terrace, keep_free, folder, kind=None):
    """Railings along the two radial ends of a floor; keep_free: {angle: (r_from, r_to)} where a stair comes in"""
    name, h = terrace["name"], terrace["h"]
    r0, r1 = terrace["r"]
    for angle in terrace["a"]:
        free = keep_free.get(angle)
        r = r0 + 40.0
        while r < r1 - 30.0:
            nxt = min(r + 170.0, r1 - 20.0)
            mid = (r + nxt) * 0.5
            if free is None or not (free[0] - 30.0 < mid < free[1] + 30.0):
                rail(kind or rail_kind(h), polar(angle, mid, h), "{} Gelaender Ende".format(name), folder, angle, nxt - r + 14.0, (name,))
                wall_stop(polar(angle, mid, h + 60.0), (nxt - r + 6.0, 6.0, 130.0), "{} Bruestung Ende".format(name), folder, yaw=angle,
                          tags=(name,))
            r = nxt


def stair(spec, dark, folder):
    """A ramp to walk on (boxes) with planks or bracket fungi on top as steps, and carved railings on both sides"""
    z0, z1 = spec["z"]
    width = spec["breite"]
    folder = folder + "/" + spec["name"]
    tags = (spec["tag"],)
    if "radial" in spec:
        angle, ra, rb = spec["radial"]
        segments = [(polar(angle, ra), polar(angle, rb))]
    else:
        radius, a0, a1 = spec["bogen"]
        n = max(4, int(abs(a1 - a0) / 6.0))
        segments = [(polar(a0 + (a1 - a0) * k / n, radius), polar(a0 + (a1 - a0) * (k + 1) / n, radius)) for k in range(n)]
    total = sum(math.hypot(b.x - a.x, b.y - a.y) for a, b in segments)
    top = max(z0, z1)
    fungus = spec.get("stufe") or ("Pilzstufe_Zunderschwamm" if top <= 950.0 else "Pilzstufe_Perlmuttporling")
    rails = spec.get("gelaender") or rail_kind(top)
    run = 0.0
    planks = 0
    oz = O[0].z
    for k, (a, b) in enumerate(segments):
        length = math.hypot(b.x - a.x, b.y - a.y)
        za = oz + z0 + (z1 - z0) * run / total
        zb = oz + z0 + (z1 - z0) * (run + length) / total
        run += length
        yaw = math.degrees(math.atan2(b.y - a.y, b.x - a.x))
        pitch = math.degrees(math.atan2(zb - za, length))
        mid = unreal.Vector((a.x + b.x) * 0.5, (a.y + b.y) * 0.5, (za + zb) * 0.5 - 10.0)
        slope = math.hypot(length, zb - za)
        box(mid, (slope + 14.0, width, 20.0), "{} Rampe {:02d}".format(spec["name"], k + 1), folder, yaw=yaw, pitch=pitch,
            material=dark, tags=tags)
        if "radial" in spec:
            steps = max(1, int(length / 32.0))
            for s in range(steps):
                t = (s + 0.5) / steps
                p = unreal.Vector(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, za + (zb - za) * t + 4.0)
                box(p, (22.0, width - 8.0, 8.0), "{} Stufe".format(spec["name"]), folder, yaw=yaw, material=SHAPES["wood"], collision=False,
                    tags=tags)
                planks += 1
        else:
            steps = max(1, int(length / 55.0))
            for s in range(steps):
                t = (s + 0.5) / steps
                p = unreal.Vector(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, za + (zb - za) * t + 6.0)
                tripo(fungus, p, "{} Pilzstufe".format(spec["name"]), folder, yaw=yaw + 90.0 + rng.uniform(-8.0, 8.0),
                      width=width * rng.uniform(0.85, 0.98), anchor="top", tags=tags)
                planks += 1
        side = unreal.Vector(-math.sin(math.radians(yaw)), math.cos(math.radians(yaw)), 0.0)
        for sign in ((-1.0, 1.0) if (0 < k < len(segments) - 1 or "radial" in spec) else ()):  # both ends of a winding stair open
            off = unreal.Vector(side.x * sign * (width * 0.5 - 6.0), side.y * sign * (width * 0.5 - 6.0), 0.0)
            pieces = max(1, int(math.ceil(slope / 200.0)))
            for q in range(pieces):
                t = (q + 0.5) / pieces
                p = unreal.Vector(a.x + (b.x - a.x) * t + off.x, a.y + (b.y - a.y) * t + off.y, za + (zb - za) * t)
                rail(rails, p, "{} Gelaender".format(spec["name"]), folder, yaw, slope / pieces + 12.0, tags, pitch=pitch)
            wall_stop(unreal.Vector(mid.x + off.x, mid.y + off.y, mid.z + 65.0), (slope + 10.0, 6.0, 130.0), "{} Bruestung".format(spec["name"]),
                      folder, yaw=yaw, pitch=pitch, tags=tags)
    return planks


# ---------------------------------------------------------------- huts of the climb

HUT_LOOK = [
    ("Huette_Wurzelgeflecht", "Dach_Rindenschindel", "Tuer_Wurzelbogen", "Fenster_Wurzelrund"),
    ("Huette_Lehmfachwerk", "Dach_Pilzhut", "Tuer_Wurzelbogen", "Fenster_Wurzelrund"),
    ("Huette_Wurzelgeflecht", "Dach_Lebendholz", "Tuer_Wurzelbogen", "Fenster_Wurzelrund"),
    ("Huette_Lehmfachwerk", "Dach_Rindenschindel", "Tuer_Wurzelbogen", "Fenster_Wurzelrund"),
    ("Huette_Silberflechtwerk", "Dach_Pilzhut", "Tuer_Silberast", "Fenster_Silberspitzoval"),
    ("Huette_Silberflechtwerk", "Dach_Lebendholz", "Tuer_Silberast", "Fenster_Silberspitzoval"),
]
SHELL_HEIGHT = 265.0
WALL_HEIGHT = 270.0
LOW_WALL = 105.0


def house(index, spec, floor_z, wood, dark, view_houses):
    """A round hut. Outside: the Tripo shell with its roof (both lifted away while someone is inside). Inside: low walls with a
    door (low on the camera side), carved door and window frames, furniture (tag <roof>_Innen, shown only while someone is inside).
    floor_z: the height of its floor in the world."""
    tag = "Ebene_{}".format(spec["ebene"]) if spec["ebene"] > 0 else "Boden"
    roof_tag = "Dach_{}".format(index + 1)
    inner_tag = roof_tag + "_Innen"
    shell_kind, roof_kind, door_kind, window_kind = HUT_LOOK[index % len(HUT_LOOK)]
    folder = "Aufstieg/Huetten/Huette {} ({})".format(index + 1, spec["innen"])
    c = polar(spec["a"], spec["r"])
    centre = unreal.Vector(c.x, c.y, floor_z)
    fz = floor_z
    radius = spec["groesse"]
    out_yaw = spec["a"] + spec.get("tuer", 0.0)
    tags = (tag,)
    inner = (inner_tag,)
    disc(unreal.Vector(centre.x, centre.y, fz + 4.0), radius * 1.025, 8.0, "Huettenboden", folder, wood, tags=tags)

    data = TRIPO.get(shell_kind)
    width = radius * 2.0 * 1.08
    stretch = (1.0, 1.0, 1.0)
    if data:
        natural = (data["max"][2] - data["min"][2]) * width / (data["max"][0] - data["min"][0])
        stretch = (1.0, 1.0, max(1.0, SHELL_HEIGHT / natural))
    shell, shell_size = tripo(shell_kind, centre, "Huette", folder, yaw=facing_out(out_yaw), width=width, stretch=stretch,
                              tags=(tag, roof_tag))
    top = fz + (shell_size[2] if shell is not None else WALL_HEIGHT)

    segments = 12
    seg_width = 2.0 * radius * math.sin(math.pi / segments) + 8.0
    door_half = 15.0 + (30.0 if radius < 170.0 else 0.0)
    for k in range(segments):
        local = 360.0 * k / segments
        if abs(((local + 180.0) % 360.0) - 180.0) < door_half - 1.0:
            continue
        a = out_yaw + local
        normal = (math.cos(math.radians(a)), math.sin(math.radians(a)))
        camera_side = normal[0] * CAMERA_BACK[0] + normal[1] * CAMERA_BACK[1]
        height = LOW_WALL if camera_side > 0.25 else WALL_HEIGHT
        p = unreal.Vector(centre.x + normal[0] * (radius - 6.0), centre.y + normal[1] * (radius - 6.0), fz + height * 0.5)
        box(p, (16.0, seg_width, height), "Wand", folder, yaw=a, material=wood if k % 2 else dark, tags=inner)
        if height < WALL_HEIGHT:
            wall_stop(unreal.Vector(p.x, p.y, fz + WALL_HEIGHT * 0.5), (16.0, seg_width, WALL_HEIGHT), "Wand (Halt)", folder, yaw=a,
                      tags=tags)
        if height == WALL_HEIGHT and k in (2, segments - 2):
            pane = unreal.Vector(p.x - normal[0] * 10.0, p.y - normal[1] * 10.0, fz + 170.0)
            window(window_kind, pane, a, seg_width * 0.75, "Fenster", folder, tags=inner)
    door = (math.cos(math.radians(out_yaw)), math.sin(math.radians(out_yaw)))
    side = (-door[1], door[0])
    edge = door_half + math.degrees(9.0 / radius)
    opening = 2.0 * radius * math.sin(math.radians(edge))
    depth = radius * math.cos(math.radians(edge)) - 8.0
    tripo(door_kind, unreal.Vector(centre.x + door[0] * depth, centre.y + door[1] * depth, fz), "Tuerrahmen", folder,
          yaw=out_yaw - TRIPO_FRONT + 180.0, width=opening + 40.0, tags=inner)

    data = TRIPO.get(roof_kind)
    roof_w = radius * 2.0 * 1.32
    roof_stretch = (1.0, 1.0, 1.0)
    if data:
        natural = (data["max"][2] - data["min"][2]) * roof_w / (data["max"][0] - data["min"][0])
        roof_stretch = (1.0, 1.0, min(1.0, radius * 1.7 / natural))
    tripo(roof_kind, unreal.Vector(centre.x, centre.y, top - 25.0), "Dach", folder, yaw=rng.uniform(0, 360), width=roof_w,
          stretch=roof_stretch, tags=(tag, roof_tag))
    view_houses.append({"tag": roof_tag, "centre": unreal.Vector(centre.x, centre.y, fz + 130.0),
                        "extent": unreal.Vector(radius + 20.0, radius + 20.0, 150.0), "yaw": out_yaw})

    back = (-door[0], -door[1])

    def at(distance, across, z=0.0):
        return unreal.Vector(centre.x + back[0] * distance + side[0] * across, centre.y + back[1] * distance + side[1] * across, fz + z)

    facing = out_yaw - TRIPO_FRONT
    small = radius < 170.0
    kind = spec["innen"]
    if kind == "schlafen":
        wall_stop(at(radius * 0.45, -radius * 0.25, 22.0), (95.0, 190.0, 40.0), "Bett (Kollision)", folder, yaw=out_yaw, tags=tags)
        tripo("Moebel_Moosbett", at(radius * 0.45, -radius * 0.25), "Moosbett", folder, yaw=facing + 90.0, depth=150.0 if small else 195.0,
              tags=tags)
        tripo("Deko_Weidenkorb", at(radius * 0.2, radius * 0.5), "Weidenkorb", folder, yaw=rng.uniform(0, 360), height=45.0, tags=tags)
    elif kind in ("stube", "werkstatt"):
        tripo("Moebel_Baumscheibentisch", at(radius * 0.1, 0.0), "Baumscheibentisch", folder, yaw=rng.uniform(0, 360),
              width=105.0 if small else 140.0, tags=tags)
        wall_stop(at(radius * 0.1, 0.0, 40.0), (90.0, 90.0, 80.0), "Tisch (Kollision)", folder, tags=tags)
        if kind == "werkstatt":
            tripo("Moebel_Kraeuterbank", at(radius * 0.7, radius * 0.3), "Kraeuterbank", folder, yaw=facing, width=150.0, tags=tags)
            wall_stop(at(radius * 0.7, radius * 0.3, 45.0), (60.0, 150.0, 90.0), "Werkbank (Kollision)", folder, yaw=out_yaw, tags=tags)
    elif kind == "vorrat":
        tripo("Deko_Tontoepfe", at(radius * 0.55, -radius * 0.35), "Tontoepfe", folder, yaw=facing, width=110.0, tags=tags)
        tripo("Deko_Weidenkorb", at(radius * 0.5, radius * 0.25), "Weidenkorb", folder, yaw=rng.uniform(0, 360), height=70.0, tags=tags)
        wall_stop(at(radius * 0.5, 0.0, 40.0), (70.0, 200.0, 80.0), "Vorrat (Kollision)", folder, yaw=out_yaw, tags=tags)
    shelf = "Moebel_Hohlstammregal" if kind in ("vorrat", "werkstatt") else "Moebel_Wandregal"
    tripo(shelf, at(radius * 0.8, radius * 0.35), "Regal", folder, yaw=facing, height=150.0 if small else 175.0, tags=tags)
    wall_stop(at(radius * 0.86, radius * 0.35, 80.0), (24.0, 90.0, 160.0), "Regal (Kollision)", folder, yaw=out_yaw, tags=tags)
    tripo("Deko_Kraeuterbuendel", at(radius * 0.6, -radius * 0.45, 250.0), "Kraeuterbuendel", folder, yaw=facing, height=55.0,
          anchor="top", tags=tags, shadow=False)
    tripo("Licht_Gluehpilzlaterne", at(0.0, 0.0, 255.0), "Gluehpilzlaterne", folder, yaw=rng.uniform(0, 360), height=70.0, anchor="top",
          tags=(tag, roof_tag), shadow=False)
    point_light(at(0.0, 0.0, 175.0), "Huettenlicht", folder, (1.0, 0.68, 0.38), 9.0, radius * 3.2, tags=tags)
    by_door = unreal.Vector(centre.x + door[0] * (radius + 60.0) + side[0] * 110.0, centre.y + door[1] * (radius + 60.0) + side[1] * 110.0, fz)
    if spec["ebene"] == 0:
        by_door = on_ground(by_door)
    tripo("Deko_Tontoepfe" if index % 2 else "Deko_Weidenkorb", by_door, "Vor der Tuer", folder, yaw=rng.uniform(0, 360), height=55.0,
          tags=tags)
    return centre


# ---------------------------------------------------------------- fairies, plants, gates

def fairy_asset(name):
    return load("{0}/{1}/SM_{1}".format(FEEN, name)), load("{0}/{1}/MI_Fee_{1}".format(FEEN, name))


def takt(name):
    return json.load(open(os.path.join(os.path.dirname(ROOT), "Vael_Quellen", name, "03_analyse", "takt.json"), encoding="utf-8"))


FLOCK_KINDS = {  # swarm, count, radius, heights, speed, beat, glow, light
    "Kleeling": (True, 7, 400.0, (40.0, 260.0), 200.0, (12.0, 18.0), 0.0, 0.0),
    "Laternenfee": (False, 2, 600.0, (60.0, 500.0), 110.0, (4.0, 7.0), 1.0, 8.0),
    "Rosenmantis": (False, 3, 400.0, (60.0, 240.0), 280.0, (14.0, 20.0), 0.0, 0.0),
}
GESTURES = {"Welkblatt": ("LEAF_HIDE", 0.0, 0.0), "Fuehlermotte": ("SHIVER", 0.0, 0.0), "Pfauenauge": ("EYE_SPOTS", 0.0, 0.0),
            "Schleierfee": ("VEIL_GLOW", 35.0, 25.0), "Hainaelteste": ("ELDER_SPREAD", 0.0, 0.0)}


def flock(name, where, folder, radius=None, heights=None):
    swarm, count, r, h, speed, beat, glow, light = FLOCK_KINDS[name]
    mesh, material = fairy_asset(name)
    f = spawn(unreal.VaelFairyFlock, where, "Fee_" + name, folder)
    t = takt(name)
    for key, value in (("fairy_mesh", mesh), ("fairy_material", material), ("body_height", t["hoehe_cm"] * 0.55), ("count", count),
                       ("swarm", swarm), ("radius", radius or r), ("heights", unreal.Vector2D(*(heights or h))), ("fly_speed", speed),
                       ("beat_rate", unreal.Vector2D(*beat)), ("glow", glow), ("light_intensity", light)):
        f.set_editor_property(key, value)
    if name == "Laternenfee":
        f.set_editor_property("light_offset", unreal.Vector(4.7, 2.4, 12.0))
        f.set_editor_property("lantern_swing", 16.0)
    f.build_flock()


def single_fairy(name, where, yaw, folder, stage=0):
    gesture, hover, light = GESTURES[name]
    mesh, material = fairy_asset(name)
    t = takt(name)
    fairy = spawn(unreal.VaelHainFairy, where, "Fee_" + name, folder, unreal.Rotator(0.0, 0.0, yaw))
    for key, value in (("fairy_mesh", mesh), ("fairy_material", material), ("body_height", t["hoehe_cm"] * 0.55),
                       ("gesture", getattr(unreal.VaelFairyGesture, gesture)), ("hover_height", hover), ("light_intensity", light),
                       ("required_stage", stage), ("gesture_range", 350.0 + t["hoehe_cm"] * 3.0)):
        fairy.set_editor_property(key, value)
    if name == "Schleierfee":
        fairy.set_editor_property("drop_material", load(MAT + "MI_WF_Feenlicht"))
    fairy.build_fairy()


class Scatter:
    """One AVaelScatterField per mesh"""

    def __init__(self):
        self.instances = {}

    def add(self, mesh, location, yaw, scale, pitch=0.0):
        self.instances.setdefault(mesh.get_path_name(), (mesh, []))[1].append(
            unreal.Transform(location, unreal.Rotator(0.0, pitch, yaw), unreal.Vector(scale, scale, scale)))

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
    library.recompile_material(material)
    assets.save_loaded_asset(material, False)
    return material


def gate(kind, location, yaw, width, stage, label, block, folder):
    """A sleeping barrier (AVaelRefugeGate) with a Tripo Sperre: gone once the refugium reaches its stage"""
    data = TRIPO.get(kind)
    mesh = load(data["mesh"]) if data else None
    if mesh is None:
        notes.append("Tripo missing " + kind)
        return None
    g = spawn(unreal.VaelRefugeGate, location, label, folder, unreal.Rotator(0.0, 0.0, yaw))
    g.set_editor_property("refugium", "Urbaum")
    g.set_editor_property("open_at_stage", stage)
    s = width / (data["max"][0] - data["min"][0])
    g.setup_gate(mesh, None, unreal.Vector(s, s, s), unreal.Vector(*block))
    barrier = g.get_editor_property("barrier")
    lo, hi = data["min"], data["max"]
    barrier.set_editor_property("relative_location", unreal.Vector(-(lo[0] + hi[0]) * 0.5 * s, -(lo[1] + hi[1]) * 0.5 * s, -lo[2] * s))
    return g


def passage(location, destination, label, folder, radius, hint, message, wakes=False):
    """A door that carries the group inside the level (AVaelCaveEntrance with bInLevel)"""
    door = spawn(unreal.VaelCaveEntrance, location, label, folder)
    for key, value in (("bInLevel", True), ("destination", destination), ("message", unreal.Text(message)), ("mouth_radius", radius),
                       ("hint_radius", radius + 330.0), ("hint", unreal.Text(hint))):
        door.set_editor_property(key, value)
    if wakes:
        door.set_editor_property("required_flag", FLAG)
        door.set_editor_property("locked_hint", unreal.Text("Die Pforte im Stamm schläft. Vielleicht weckt sie eine Berührung."))
        door.set_editor_property("wakes_on_touch", True)
        door.set_editor_property("wake_message", unreal.Text("Die Kronenpforte erwacht. Der Urbaum lässt dich ein."))
    return door


# ---------------------------------------------------------------- part 1: the climb at the real tree

def build_climb(tree, wood, dark, moss, lantern, lantern_mat):
    t = tree.get_actor_location()
    O[0] = unreal.Vector(t.x, t.y, t.z)
    f = "Aufstieg"
    # the trunk: a hidden pillar to bump into (the Tripo tree has no collision of its own)
    trunk = post(polar(0.0, 0.0, -100.0), 1850.0, TRUNK_COLLISION, "Stamm (Kollision)", f, dark)
    trunk.set_actor_hidden_in_game(True)
    trunk.static_mesh_component.set_editor_property("visible", False)

    # floors, railings, stairs (the foot of the wide stair starts on the ground)
    foot = ground_z(polar(225.0, STAIR_FOOT).x, polar(225.0, STAIR_FOOT).y)
    STAIRS[0]["z"] = ((foot - O[0].z) if foot is not None else -80.0, STAIRS[0]["z"][1])
    pieces = sum(floor_ring(terrace, wood, f + "/" + terrace["name"]) for terrace in TERRACES)
    rails = railing(TERRACES[0], TERRACES[0]["r"][1] - 20.0, f + "/Ebene_1", gaps=[(225.0, 9.0)])
    for terrace in TERRACES[1:]:
        rails += railing(terrace, terrace["r"][1] - 20.0, f + "/" + terrace["name"])
    end_rails(TERRACES[0], {TERRACES[0]["a"][1]: (LOOKOUT_RADIUS - 110.0, LOOKOUT_RADIUS + 110.0)}, f + "/Ebene_1")
    end_rails(TERRACES[1], {210.0: (650.0, 870.0)}, f + "/Ebene_2")
    end_rails(TERRACES[2], {235.0: (510.0, 730.0)}, f + "/Ebene_3")
    end_rails(TERRACES[3], {190.0: (415.0, 625.0)}, f + "/Kronenpforte")
    planks = sum(stair(s, dark, f + "/Treppen") for s in STAIRS)

    # huts: on the ground on a tree slice, the others on their floors
    view_houses = []
    for index, spec in enumerate(HOUSES):
        if spec["ebene"] == 0:
            c = on_ground(polar(spec["a"], spec["r"]))
            tripo("Plattform_Baumscheibe", unreal.Vector(c.x, c.y, c.z + 30.0), "Baumscheibe", f + "/Huetten", yaw=rng.uniform(0, 360),
                  width=spec["groesse"] * 2.6, anchor="top", tags=("Boden",))
            floor_z = c.z + 30.0
        else:
            floor_z = O[0].z + TERRACES[spec["ebene"] - 1]["h"]
        house(index, spec, floor_z, wood, dark, view_houses)

    # the way in: the arch of the Hain, the bridge gate at the foot of the stair, moon-glow blossoms along the way
    tripo("Hain_Eingangsbogen", on_ground(polar(225.0, STAIR_FOOT + 500.0)), "Eingangsbogen des Hains", f + "/Weg",
          yaw=facing_out(225.0), height=480.0)
    tripo("Steg_Brueckentor", on_ground(polar(225.0, STAIR_FOOT + 60.0)), "Brueckentor", f + "/Weg", yaw=facing_out(225.0), height=430.0)
    for k in range(4):
        p = on_ground(polar(225.0 + (7.0 if k % 2 else -7.0), STAIR_FOOT + 420.0 - k * 130.0))
        tripo("Licht_Mondgluehbluete", p, "Mondgluehbluete", f + "/Weg", yaw=rng.uniform(0, 360), height=rng.uniform(170.0, 210.0))
        if k % 2 == 0:
            point_light(unreal.Vector(p.x, p.y, p.z + 150.0), "Weglicht", f + "/Weg", (0.85, 0.82, 1.0), 6.0, 450.0)
    line = on_ground(polar(207.0, 2380.0))
    tripo("Deko_Waescheleine", line, "Waescheleine", f + "/Weg", yaw=207.0 + 90.0, width=380.0)

    # torch posts at both ends of every floor, a glow lantern under each floor
    for terrace in TERRACES:
        for a in (terrace["a"][0] + 3.0, terrace["a"][1] - 3.0):
            p = polar(a, terrace["r"][1] - 55.0, terrace["h"])
            tripo("Licht_Fackelpfosten", p, "Fackelpfosten", f + "/Licht", yaw=facing_out(a), height=190.0, tags=(terrace["name"],))
            point_light(unreal.Vector(p.x, p.y, p.z + 200.0), "Fackellicht", f + "/Licht", (1.0, 0.55, 0.22), 12.0, 650.0,
                        tags=(terrace["name"],))
        mid = (terrace["a"][0] + terrace["a"][1]) * 0.5
        lp = polar(mid, (terrace["r"][0] + terrace["r"][1]) * 0.5, terrace["h"] - 40.0)
        tripo("Licht_Gluehpilzlaterne", lp, "Gluehpilzlaterne", f + "/Licht", yaw=rng.uniform(0, 360), height=90.0, anchor="top",
              tags=(terrace["name"],), shadow=False)
    # lantern blossoms hanging under the floors
    for terrace in TERRACES:
        a0, a1 = terrace["a"]
        for k in range(int((a1 - a0) / 16.0) + 1):
            a = a0 + 8.0 + 16.0 * k
            if a > a1 or lantern is None:
                break
            mesh_actor(lantern, polar(a, terrace["r"][1] - rng.uniform(40.0, 140.0), terrace["h"] - 95.0 - rng.uniform(0, 40)),
                       "Lichterbluete", f + "/Licht", yaw=rng.uniform(0, 360), scale=rng.uniform(0.35, 0.55), material=lantern_mat,
                       shadow=False, tags=(terrace["name"],))
    # fairy nests in the bark, cocoons under the floors
    for h, a in ((320.0, 165.0), (1150.0, 250.0), (1500.0, 205.0)):
        tripo("Feennest_Astloch", polar(a, 330.0, h), "Feennest (Astloch)", f + "/Feennester", yaw=facing_out(a), height=130.0,
              anchor="centre", shadow=False)
    for terrace in TERRACES[1:3]:
        for a in (terrace["a"][0] + 12.0, terrace["a"][1] - 15.0):
            tripo("Feennest_Kokon", polar(a, terrace["r"][0] + 200.0, terrace["h"] - 30.0), "Feennest (Kokon)", f + "/Feennester",
                  yaw=rng.uniform(0, 360), height=95.0, anchor="top", tags=(terrace["name"],), shadow=False)

    # the lookout: from the outer end of floor 1 a hanging bridge to a bracket-fungus platform on a dark stem
    terrace = TERRACES[0]
    h = terrace["h"]
    r = LOOKOUT_RADIUS
    a0 = terrace["a"][1]
    a1 = a0 + 17.0
    mid = (a0 + a1) * 0.5
    chord = 2.0 * r * math.sin(math.radians((a1 - a0) * 0.5))
    bridge_yaw = mid + 90.0
    tags = (terrace["name"],)
    tripo("Deko_Haengebruecke", polar(mid, r, h - 40.0), "Haengebruecke", f + "/Ausguck", yaw=bridge_yaw, width=chord + 60.0, tags=tags)
    box(polar(mid, r, h - 15.0), (chord + 40.0, 150.0, 30.0), "Bruecke (Lauf)", f + "/Ausguck", yaw=bridge_yaw, hidden=True, tags=tags)
    for sign in (-1.0, 1.0):
        wall_stop(polar(mid, r + sign * 80.0, h + 60.0), (chord + 40.0, 8.0, 130.0), "Bruecke (Halt)", f + "/Ausguck", yaw=bridge_yaw,
                  tags=tags)
    for a in (a0 + 1.0, a1 - 1.0):
        for sign in (-1.0, 1.0):
            tripo("Deko_Seilknoten", polar(a, r + sign * 85.0, h), "Seilknoten", f + "/Ausguck", yaw=bridge_yaw, height=40.0, tags=tags,
                  shadow=False)
    deck = polar(a1 + 9.0, r, h)
    deck_r = 190.0
    stem_foot = on_ground(deck)
    post(unreal.Vector(deck.x, deck.y, stem_foot.z - 20.0), deck.z - stem_foot.z - 40.0, 45.0, "Stamm des Ausgucks", f + "/Ausguck", dark,
         tags=("Boden",))
    # the Tripo fungus platform grows round a stub of trunk: its cap (where one walks) lies at 45 % of its height
    deck_actor, deck_size = tripo("Plattform_Baumpilz", unreal.Vector(deck.x, deck.y, deck.z), "Ausguck (Baumpilz)", f + "/Ausguck",
                         yaw=facing_out(a1 + 9.0), width=deck_r * 2.3, tags=tags)
    if deck_actor is not None:
        loc = deck_actor.get_actor_location()
        deck_actor.set_actor_location(unreal.Vector(loc.x, loc.y, loc.z - deck_size[2] * 0.45 + 4.0), False, False)
    wall_stop(unreal.Vector(deck.x, deck.y, deck.z + 100.0), (deck_r * 0.75, deck_r * 0.75, 200.0), "Ausguck (Stumpf)", f + "/Ausguck",
              tags=tags)
    walk = disc(unreal.Vector(deck.x, deck.y, deck.z), deck_r, 30.0, "Ausguck (Boden)", f + "/Ausguck", None, tags=tags)
    walk.set_actor_hidden_in_game(True)
    walk.static_mesh_component.set_editor_property("visible", False)
    to_bridge = math.degrees(math.atan2(polar(mid, r).y - deck.y, polar(mid, r).x - deck.x))
    for k in range(12):
        a = 30.0 * k
        if abs(((a - to_bridge + 180.0) % 360.0) - 180.0) < 25.0:
            continue
        p = unreal.Vector(deck.x + math.cos(math.radians(a)) * deck_r, deck.y + math.sin(math.radians(a)) * deck_r, deck.z + 60.0)
        wall_stop(p, (10.0, 2.0 * deck_r * math.sin(math.radians(15.0)) + 20.0, 130.0), "Ausguck (Halt)", f + "/Ausguck", yaw=a, tags=tags)
    tripo("Licht_Mondgluehbluete", polar(a1 + 9.0, r + 120.0, h), "Mondgluehbluete (Ausguck)", f + "/Ausguck", yaw=rng.uniform(0, 360), height=190.0, tags=tags)
    point_light(unreal.Vector(deck.x, deck.y, deck.z + 160.0), "Ausgucklicht", f + "/Ausguck", (0.85, 0.82, 1.0), 6.0, 500.0, tags=tags)

    # the Kronenpforte: a silver door set into the bark under the crown, torch posts and moon-glow blossoms beside it
    top = TERRACES[3]
    door_at = polar(DOOR_ANGLE, 300.0, top["h"])
    tripo("Tuer_Silberast", door_at, "Kronenpforte (Tuerrahmen)", f + "/Kronenpforte", yaw=facing_out(DOOR_ANGLE), height=330.0,
          tags=(top["name"],))
    door_glow(polar(DOOR_ANGLE, 292.0, top["h"]), DOOR_ANGLE, 330.0, "Kronenpforte (Schein)", f + "/Kronenpforte", tags=(top["name"],))
    for side in (-1.0, 1.0):
        p = polar(DOOR_ANGLE + side * 26.0, 470.0, top["h"])
        tripo("Licht_Mondgluehbluete", p, "Mondgluehbluete (Pforte)", f + "/Kronenpforte", yaw=rng.uniform(0, 360), height=200.0,
              tags=(top["name"],))
    point_light(polar(DOOR_ANGLE, 520.0, top["h"] + 220.0), "Pfortenlicht", f + "/Kronenpforte", (1.0, 0.75, 0.45), 14.0, 700.0,
                tags=(top["name"],))

    # plants on the floors: ivy along the railings, moss near the trunk
    meshes = {key: pack(path) for key, path in PACKS.items()}
    scatter = Scatter()
    for terrace in TERRACES:
        a0, a1 = terrace["a"]
        for k in range(int((a1 - a0) / 6.0)):
            if meshes.get("ivy") and rng.random() < 0.55:
                scatter.add(rng.choice(meshes["ivy"]), polar(rng.uniform(a0, a1), terrace["r"][1] - 25.0, terrace["h"] - 30.0),
                            rng.uniform(0, 360), rng.uniform(0.6, 1.0))
            if meshes.get("moss") and rng.random() < 0.4:
                scatter.add(rng.choice(meshes["moss"]), polar(rng.uniform(a0, a1), rng.uniform(terrace["r"][0] + 30.0, terrace["r"][0] + 120.0),
                                                              terrace["h"]), rng.uniform(0, 360), rng.uniform(0.5, 0.9))
    plants = scatter.spawn(f + "/Pflanzen")

    # fairies on the climb (the Hain already has its own around the foot of the tree)
    flock("Kleeling", polar(260.0, 800.0, TERRACES[1]["h"]), f + "/Feen", radius=350.0)
    flock("Laternenfee", polar(230.0, 700.0, TERRACES[3]["h"]), f + "/Feen", radius=500.0, heights=(80.0, 400.0))
    single_fairy("Fuehlermotte", polar(240.0, 1100.0, TERRACES[0]["h"] + 2.0), 205.0, f + "/Feen")
    single_fairy("Pfauenauge", polar(225.0, 850.0, TERRACES[2]["h"] + 2.0), 225.0, f + "/Feen")

    # the view: floors and roofs fade while they hide a player, the leaves of the crown while someone is up in it
    view = spawn(unreal.VaelRefugeView, polar(0.0, 0.0), "Durchsicht (Ebenen, Daecher, Krone)", f)
    terraces = [unreal.VaelRefugeTerrace(tag=x["name"], height=x["h"], angles=unreal.Vector2D(*x["a"]), radii=unreal.Vector2D(*x["r"]))
                for x in TERRACES]
    terraces.append(unreal.VaelRefugeTerrace(tag=CROWN_TAG, height=1950.0, angles=unreal.Vector2D(0.0, 360.0), radii=unreal.Vector2D(0.0, 1100.0)))
    view.set_editor_property("terraces", terraces)
    view.set_editor_property("houses", [unreal.VaelRefugeHouse(roof_tag=x["tag"], center=x["centre"], extent=x["extent"], yaw=x["yaw"])
                                        for x in view_houses])
    log("Aufstieg: {} Bodenstuecke, {} Gelaender, {} Stufen, {} Huetten, {} Pflanzen".format(pieces, rails, planks, len(HOUSES), plants))
    return polar(DOOR_ANGLE, 470.0, top["h"] + 100.0), polar(DOOR_ANGLE, 720.0, top["h"])


# ---------------------------------------------------------------- part 2: the hall inside the trunk

def room(spec, wood, dark, bark, moss, lantern, lantern_mat, scatter, meshes):
    """A round side room off the hall, a short root passage to it; walls low on the camera side, inside by kind"""
    a = spec["a"]
    folder = "Halle/Kammern/" + spec["name"]
    centre = polar(a, ROOM_AT)
    tags = ("Kammer",)
    plank_floor(unreal.Vector(centre.x, centre.y, centre.z), ROOM_R + 20.0, "Boden", folder, wood, thick=30.0)
    # the passage from the hall wall to the room
    length = ROOM_AT - ROOM_R - R + 80.0
    p_mid = polar(a, R + length * 0.5 - 40.0, 0.0)
    box(unreal.Vector(p_mid.x, p_mid.y, p_mid.z - 15.0), (length + 40.0, 220.0, 30.0), "Gang (Boden)", folder, yaw=a, material=wood)
    side = unreal.Vector(-math.sin(math.radians(a)), math.cos(math.radians(a)), 0.0)
    camera_side = math.cos(math.radians(a)) * CAMERA_BACK[0] + math.sin(math.radians(a)) * CAMERA_BACK[1]
    for sign in (-1.0, 1.0):
        normal_side = side.x * sign * CAMERA_BACK[0] + side.y * sign * CAMERA_BACK[1]
        height = PARAPET if normal_side > 0.25 or camera_side > 0.25 else 320.0
        p = unreal.Vector(p_mid.x + side.x * sign * 105.0, p_mid.y + side.y * sign * 105.0, p_mid.z + height * 0.5)
        box(p, (length + 40.0, 30.0, height), "Gang (Wand)", folder, yaw=a, material=bark)
        wall_stop(unreal.Vector(p.x, p.y, p_mid.z + 160.0), (length + 40.0, 30.0, 320.0), "Gang (Halt)", folder, yaw=a)
    # root arches over the passage (the root corridor of pin 1)
    for k, d in enumerate((R - 25.0, ROOM_AT - ROOM_R)):
        tripo("Tuer_Wurzelbogen", polar(a, d, 0.0), "Wurzelbogen", folder, yaw=facing_centre(a), width=270.0)
    # the room's wall, its door to the hall
    segments = 16
    seg_width = 2.0 * ROOM_R * math.sin(math.pi / segments) + 10.0
    to_hall = a + 180.0
    for k in range(segments):
        local = 360.0 * k / segments
        if abs(((local + 180.0) % 360.0) - 180.0) < 12.0:
            continue  # the door
        wa = to_hall + local
        n = (math.cos(math.radians(wa)), math.sin(math.radians(wa)))
        cs = n[0] * CAMERA_BACK[0] + n[1] * CAMERA_BACK[1]
        height = PARAPET if cs > 0.25 else 380.0
        p = unreal.Vector(centre.x + n[0] * ROOM_R, centre.y + n[1] * ROOM_R, centre.z + height * 0.5)
        box(p, (40.0, seg_width, height), "Wand", folder, yaw=wa, material=bark)
        if height < 380.0:
            wall_stop(unreal.Vector(p.x, p.y, centre.z + 190.0), (40.0, seg_width, 380.0), "Wand (Halt)", folder, yaw=wa)
        elif k % 4 == 2 and meshes.get("ivy"):
            scatter.add(rng.choice(meshes["ivy"]), unreal.Vector(p.x - n[0] * 30.0, p.y - n[1] * 30.0, centre.z + rng.uniform(150.0, 330.0)),
                        wa + 180.0, rng.uniform(0.6, 1.0))
    back = (math.cos(math.radians(a)), math.sin(math.radians(a)))  # away from the hall
    across = (-back[1], back[0])

    def at(distance, side_off, z=0.0):
        return unreal.Vector(centre.x + back[0] * distance + across[0] * side_off, centre.y + back[1] * distance + across[1] * side_off,
                             centre.z + z)

    facing = facing_centre(a) + 180.0  # front to the room's door (towards the hall)
    kind = spec["innen"]
    if kind == "schlafen":
        tripo("Moebel_Moosbett", at(180.0, -120.0), "Moosbett", folder, yaw=facing + 90.0, depth=200.0)
        wall_stop(at(180.0, -120.0, 22.0), (95.0, 200.0, 40.0), "Bett (Kollision)", folder, yaw=a)
        tripo("Moebel_Moosbett", at(180.0, 140.0), "Moosbett", folder, yaw=facing + 90.0, depth=200.0)
        wall_stop(at(180.0, 140.0, 22.0), (95.0, 200.0, 40.0), "Bett (Kollision)", folder, yaw=a)
        spawn(unreal.VaelRestSpot, at(60.0, 0.0), "Rastplatz (Moosbetten)", "Halle/Spiel")
        tripo("Moebel_Wandregal", at(380.0, 0.0), "Wandregal", folder, yaw=facing, height=180.0)
        tripo("Deko_Weidenkorb", at(-150.0, 300.0), "Weidenkorb", folder, yaw=rng.uniform(0, 360), height=55.0)
        tripo("Deko_Tontoepfe", at(-120.0, -310.0), "Tontoepfe", folder, yaw=facing, width=110.0)
        tripo("Deko_Kraeuterbuendel", at(250.0, 250.0, 360.0), "Kraeuterbuendel", folder, yaw=facing, height=60.0, anchor="top", shadow=False)
    elif kind == "schrein":
        disc(at(170.0, 0.0, 0.0), 120.0, 8.0, "Schreinboden", folder, moss)
        mesh_actor(SHAPES["sphere"], at(200.0, 0.0, 50.0), "Schreinstein", folder, scale=(0.9, 0.9, 1.1), material=moss, collision=True)
        tripo("Licht_Mondgluehbluete", at(220.0, 230.0), "Mondgluehbluete", folder, yaw=facing, height=220.0)
        tripo("Licht_Mondgluehbluete", at(220.0, -230.0), "Mondgluehbluete", folder, yaw=facing, height=190.0)
        tripo("Boden_Farnstein", at(-80.0, 330.0), "Farnstein", folder, yaw=rng.uniform(0, 360), width=150.0)
        single_fairy("Hainaelteste", at(60.0, 0.0, 2.0), a + 180.0, folder, stage=2)
    elif kind == "feen":
        for k, (d, s, z) in enumerate(((330.0, -150.0, 140.0), (330.0, 160.0, 240.0), (200.0, 330.0, 90.0), (150.0, -350.0, 200.0))):
            tripo("Feennest_Astloch", at(d, s, z), "Feennest (Astloch)", folder, yaw=facing, height=120.0, anchor="centre", shadow=False)
        tripo("Licht_Mondgluehbluete", at(120.0, 0.0), "Mondgluehbluete", folder, yaw=facing, height=240.0)
        tripo("Boden_Pilzgruppe", at(-120.0, 250.0), "Pilzgruppe", folder, yaw=rng.uniform(0, 360), width=150.0)
        tripo("Boden_Pilzgruppe", at(250.0, -100.0), "Pilzgruppe", folder, yaw=rng.uniform(0, 360), width=120.0)
        for name, d, s in (("Welkblatt", 220.0, 200.0), ("Fuehlermotte", -60.0, -200.0), ("Pfauenauge", 260.0, -60.0)):
            single_fairy(name, at(d, s, 2.0), a + 180.0, folder, stage=3)
        flock("Kleeling", at(100.0, 0.0), folder, radius=260.0, heights=(40.0, 220.0))
        if lantern is not None:
            for k in range(5):
                mesh_actor(lantern, at(rng.uniform(-200, 300), rng.uniform(-300, 300), rng.uniform(260.0, 340.0)), "Lichterbluete", folder,
                           yaw=rng.uniform(0, 360), scale=rng.uniform(0.35, 0.5), material=lantern_mat, shadow=False)
    tripo("Licht_Gluehpilzlaterne", at(100.0, 0.0, 400.0), "Gluehpilzlaterne", folder, yaw=rng.uniform(0, 360), height=80.0, anchor="top",
          shadow=False)
    point_light(at(100.0, 0.0, 260.0), "Kammerlicht", folder, (1.0, 0.68, 0.40), 70.0, 1100.0)
    for k in range(6):
        wa = a + 60.0 + 40.0 * k
        if meshes.get("fern"):
            scatter.add(rng.choice(meshes["fern"]), unreal.Vector(centre.x + math.cos(math.radians(wa)) * (ROOM_R - 70.0),
                                                                 centre.y + math.sin(math.radians(wa)) * (ROOM_R - 70.0), centre.z),
                        rng.uniform(0, 360), rng.uniform(0.5, 0.8))
    if "sperre" in spec:
        kind_gate, stage = spec["sperre"]
        g = gate(kind_gate, polar(a, R + 120.0, 0.0), a + 90.0, 260.0, stage, "{} (Stufe {})".format(kind_gate.split("_")[1], stage),
                 (110.0, 40.0, 170.0), "Halle/Spiel/Sperren")
        if g is not None:
            g.set_editor_property("tags", [unreal.Name(TAG)])


def hanging_bridge(spec, f, lantern, lantern_mat):
    """A rope bridge across the hall: Tripo bridge pieces along a sagging line, a hidden walk and side stops under each,
    rope knots at both ends, glow-fungus lanterns hanging from the middle. Returns the view entries (one per piece)."""
    g = GALLERIES[spec["gallery"]]
    folder = f + "/" + spec["name"]
    tag = spec["name"]
    h = g["h"]
    p0 = polar(spec["a"][0], g["r"][0] - 10.0, h)
    p1 = polar(spec["a"][1], g["r"][0] - 10.0, h)
    dx, dy = p1.x - p0.x, p1.y - p0.y
    length = math.hypot(dx, dy)
    ux, uy = dx / length, dy / length
    yaw = math.degrees(math.atan2(dy, dx))
    n = max(3, int(round(length / 420.0)))
    seg = length / n
    sag = spec["sag"]

    def z_at(t):
        return p0.z - sag * 4.0 * t * (1.0 - t)

    # how close it passes the spiral stair (column + steps reach ~400 from its axis)
    c = polar(*SPIRAL_AT)
    t_near = max(0.0, min(length, (c.x - p0.x) * ux + (c.y - p0.y) * uy))
    gap = math.hypot(p0.x + ux * t_near - c.x, p0.y + uy * t_near - c.y)
    if gap < 430.0:
        notes.append("{} passes the spiral stair at {:.0f} cm".format(tag, gap))
    entries = []
    for k in range(n):
        t0, t1 = k / float(n), (k + 1) / float(n)
        tm = (t0 + t1) * 0.5
        zm = z_at(tm)
        pitch = math.degrees(math.atan2(z_at(t1) - z_at(t0), seg))
        mid = unreal.Vector(p0.x + ux * length * tm, p0.y + uy * length * tm, zm)
        tripo("Deko_Haengebruecke", unreal.Vector(mid.x, mid.y, zm - 32.0), "Haengebruecke", folder, yaw=yaw, pitch=pitch, width=seg + 40.0,
              stretch=(1.0, 0.78, 0.7), tags=(tag,))
        box(unreal.Vector(mid.x, mid.y, zm - 15.0), (seg + 12.0, 115.0, 30.0), "Bruecke (Lauf)", folder, yaw=yaw, pitch=pitch, hidden=True,
            tags=(tag,))
        for side in (-1.0, 1.0):
            wall_stop(unreal.Vector(mid.x - uy * side * 70.0, mid.y + ux * side * 70.0, zm + 65.0), (seg + 12.0, 8.0, 130.0), "Bruecke (Halt)",
                      folder, yaw=yaw, pitch=pitch, tags=(tag,))
        # the view entry: the corners of this piece as a ring sector round the hall's middle
        pts = []
        for along in (-seg * 0.5 - 20.0, seg * 0.5 + 20.0):
            for across in (-90.0, 90.0):
                x = mid.x + ux * along - uy * across - O[0].x
                y = mid.y + uy * along + ux * across - O[0].y
                pts.append((math.hypot(x, y), math.degrees(math.atan2(y, x))))
        r_lo, r_hi = min(q[0] for q in pts), max(q[0] for q in pts)
        a_ref = pts[0][1]
        rel = [((q[1] - a_ref + 180.0) % 360.0) - 180.0 for q in pts]
        if r_lo < seg or max(rel) - min(rel) > 120.0:
            angles, radii = (0.0, 360.0), (0.0, r_hi)
        else:
            angles, radii = (a_ref + min(rel), a_ref + max(rel)), (r_lo, r_hi)
        entries.append(unreal.VaelRefugeTerrace(tag=tag, height=zm - O[0].z, angles=unreal.Vector2D(*angles), radii=unreal.Vector2D(*radii)))
        # lanterns hanging under the middle pieces, lantern blossoms here and there
        if 0 < k < n - 1 and k % 2 == 1:
            tripo("Licht_Gluehpilzlaterne", unreal.Vector(mid.x, mid.y, zm - 40.0), "Gluehpilzlaterne (Bruecke)", folder,
                  yaw=rng.uniform(0, 360), height=rng.uniform(85.0, 110.0), anchor="top", tags=(tag,), shadow=False)
            point_light(unreal.Vector(mid.x, mid.y, zm - 160.0), "Brueckenlicht", folder, (0.55, 0.95, 0.85), 25.0, 800.0, tags=(tag,))
        elif lantern is not None and rng.random() < 0.6:
            mesh_actor(lantern, unreal.Vector(mid.x - uy * 50.0, mid.y + ux * 50.0, zm - 90.0 - rng.uniform(0, 40)), "Lichterbluete", folder,
                       yaw=rng.uniform(0, 360), scale=rng.uniform(0.35, 0.5), material=lantern_mat, shadow=False, tags=(tag,))
    for end, a in ((p0, spec["a"][0]), (p1, spec["a"][1])):
        for side in (-1.0, 1.0):
            tripo("Deko_Seilknoten", unreal.Vector(end.x - uy * side * 75.0, end.y + ux * side * 75.0, end.z), "Seilknoten", folder, yaw=yaw,
                  height=45.0, tags=(tag,), shadow=False)
    return entries


def bridge_ends():
    """(gallery, angle, half width in degrees) of every hanging bridge landing"""
    out = []
    for spec in HALL_BRIDGES:
        g = GALLERIES[spec["gallery"]]
        for a in spec["a"]:
            out.append((g, a, math.degrees(95.0 / g["r"][0])))
    return out


def spiral_point(theta, radius=SPIRAL_PATH, lift=0.0):
    c = polar(*SPIRAL_AT)
    d = math.radians(SPIRAL_START + theta)
    return unreal.Vector(c.x + math.cos(d) * radius, c.y + math.sin(d) * radius, O[0].z + SPIRAL_RISE * theta + lift)


def spiral_bridges():
    """Where the stair leaves for a gallery: (gallery, theta, start, end, world angle of the end in the hall)"""
    out = []
    for g in GALLERIES[1:]:
        theta = g["h"] / SPIRAL_RISE
        d = math.radians(SPIRAL_START + theta)
        start = spiral_point(theta, SPIRAL_PATH + SPIRAL_WIDTH * 0.5 - 20.0)
        t = 0.0
        while math.hypot(start.x + math.cos(d) * t - O[0].x, start.y + math.sin(d) * t - O[0].y) < g["r"][0] + 40.0 and t < 2000.0:
            t += 5.0
        end = unreal.Vector(start.x + math.cos(d) * t, start.y + math.sin(d) * t, start.z)
        out.append((g, theta, start, end, math.degrees(math.atan2(end.y - O[0].y, end.x - O[0].x))))
    return out


def spiral_stair(f, bark, scatter, meshes, lantern, lantern_mat):
    """The spiral stair round an ivy-wound column: a ramp of boxes with pearl fungus steps, silver railings outside,
    bridges to the galleries"""
    folder = f + "/Wendeltreppe"
    tags = ("Wendeltreppe",)
    c = polar(*SPIRAL_AT)
    bridges = spiral_bridges()
    column = hide(post(c, WALL_H - 300.0, SPIRAL_PATH - SPIRAL_WIDTH * 0.5 - 5.0, "Saeule der Wendeltreppe (Kollision)", folder, bark, tags=tags))
    # the column is a real old trunk (Tripo Saeulenstamm): sunk a little so its buttress roots spread over the floor, its curled crown on top
    tripo("Saeulenstamm", unreal.Vector(c.x, c.y, c.z - 220.0), "Saeulenstamm der Wendeltreppe", folder, yaw=rng.uniform(0, 360),
          height=WALL_H + 150.0, tags=tags)
    step = 10.0
    count = int(SPIRAL_TURN / step)
    for i in range(count):
        t0, t1 = i * step, (i + 1) * step
        a, b = spiral_point(t0), spiral_point(t1)
        length = math.hypot(b.x - a.x, b.y - a.y)
        yaw = math.degrees(math.atan2(b.y - a.y, b.x - a.x))
        pitch = math.degrees(math.atan2(b.z - a.z, length))
        slope = math.hypot(length, b.z - a.z)
        mid = unreal.Vector((a.x + b.x) * 0.5, (a.y + b.y) * 0.5, (a.z + b.z) * 0.5 - 10.0)
        box(mid, (slope + 16.0, SPIRAL_WIDTH, 20.0), "Wendel Rampe", folder, yaw=yaw, pitch=pitch, material=bark, tags=tags)
        tripo("Pilzstufe_Perlmuttporling", unreal.Vector(mid.x, mid.y, mid.z + 16.0), "Wendel Pilzstufe", folder,
              yaw=yaw + 90.0 + rng.uniform(-6.0, 6.0), width=SPIRAL_WIDTH * rng.uniform(0.88, 0.98), anchor="top", tags=tags)
        near_bridge = any(abs((t0 + t1) * 0.5 - x[1]) < 22.0 for x in bridges)
        if i < 2 or near_bridge:
            continue
        # the outer railing and an invisible wall
        tm = (t0 + t1) * 0.5
        out_a, out_b = spiral_point(t0, SPIRAL_PATH + SPIRAL_WIDTH * 0.5 - 8.0), spiral_point(t1, SPIRAL_PATH + SPIRAL_WIDTH * 0.5 - 8.0)
        o_len = math.hypot(out_b.x - out_a.x, out_b.y - out_a.y)
        o_mid = unreal.Vector((out_a.x + out_b.x) * 0.5, (out_a.y + out_b.y) * 0.5, (out_a.z + out_b.z) * 0.5)
        if i % 2 == 0:
            rail("Gelaender_Silberast", unreal.Vector(o_mid.x, o_mid.y, o_mid.z - 2.0), "Wendel Gelaender", folder, yaw,
                 math.hypot(o_len, out_b.z - out_a.z) * 2.0 + 10.0, tags, pitch=pitch)
        wall_stop(unreal.Vector(o_mid.x, o_mid.y, o_mid.z + 65.0), (math.hypot(o_len, out_b.z - out_a.z) + 8.0, 8.0, 130.0),
                  "Wendel Halt", folder, yaw=yaw, pitch=pitch, tags=tags)
        if lantern is not None and i % 9 == 4:
            mesh_actor(lantern, unreal.Vector(o_mid.x, o_mid.y, o_mid.z - 70.0), "Lichterbluete (Wendel)", folder,
                       yaw=rng.uniform(0, 360), scale=rng.uniform(0.35, 0.5), material=lantern_mat, shadow=False, tags=tags)
    # ivy wound round the column, bracket fungi on it
    for k in range(26):
        a = rng.uniform(0, 360)
        z = rng.uniform(100.0, WALL_H - 400.0)
        p = unreal.Vector(c.x + math.cos(math.radians(a)) * 115.0, c.y + math.sin(math.radians(a)) * 115.0, c.z + z)
        if meshes.get("ivy"):
            scatter.add(rng.choice(meshes["ivy"]), p, a + 90.0, rng.uniform(0.6, 0.9), pitch=90.0)
    # the bridges to the galleries
    for g, theta, start, end, _ in bridges:
        d = math.degrees(math.atan2(end.y - start.y, end.x - start.x))
        length = math.hypot(end.x - start.x, end.y - start.y) + 60.0
        mid = unreal.Vector((start.x + end.x) * 0.5, (start.y + end.y) * 0.5, start.z)
        box(unreal.Vector(mid.x, mid.y, mid.z - 15.0), (length, 200.0, 30.0), "Steg zur " + g["name"], folder, yaw=d, material=SHAPES["wood"],
            tags=(g["name"],))
        side = (-math.sin(math.radians(d)), math.cos(math.radians(d)))
        for sgn in (-1.0, 1.0):
            q = unreal.Vector(mid.x + side[0] * sgn * 94.0, mid.y + side[1] * sgn * 94.0, mid.z)
            rail("Gelaender_Silberast", q, "Steg Gelaender", folder, d, length, (g["name"],))
            wall_stop(unreal.Vector(q.x, q.y, q.z + 65.0), (length, 8.0, 130.0), "Steg Halt", folder, yaw=d, tags=(g["name"],))
        tripo("Konsole_Astfaecher", unreal.Vector(mid.x, mid.y, mid.z - 30.0), "Steg Konsole", folder, yaw=d + 90.0, width=min(length, 260.0),
              anchor="top", tags=(g["name"],), shadow=False)
    return bridges


def build_hall(wood, dark, bark, moss, lantern, lantern_mat):
    f = "Halle"
    centre = O[0]
    meshes = {key: pack(path) for key, path in PACKS.items()}
    scatter = Scatter()
    water = load(MAT + "MI_WF_Wasser_Teich")
    black = load(MAT + "MI_WF_Dunkel") or dark

    # the place: no weather, no sky clock inside its box; always loaded (the door hops here)
    marker = spawn(unreal.VaelIndoorLevel, polar(0.0, 0.0, 500.0), "Refugium am Urbaum (Innen)", f)
    marker.set_editor_property("bWholeLevel", False)
    marker.set_editor_property("extent", unreal.Vector(4500.0, 4500.0, 3500.0))
    marker.set_editor_property("place_name", unreal.Text("Refugium am Urbaum"))
    marker.set_editor_property("is_spatially_loaded", False)

    # floor of the hall (living wood), the dark wood all around it, the dark roof high above (keeps out sun and sky)
    plank_floor(polar(0.0, 0.0, 0.0), R + 40.0, "Hallenboden", f + "/Boden", wood)
    box(polar(0.0, 0.0, -80.0), (13000.0, 13000.0, 100.0), "Dunkles Holz ringsum", f + "/Boden", material=black)
    box(polar(0.0, 0.0, 4600.0), (13000.0, 13000.0, 200.0), "Dach (Dunkel)", f, material=black, collision=False)
    for k in range(4):
        a = 90.0 * k
        box(polar(a, 6500.0, 2250.0), (200.0, 13200.0, 4900.0), "Dunkle Wand ringsum", f + "/Boden", yaw=a, material=black, collision=False)

    # the wall: tall bark on the far half, low on the camera half (the iso camera looks over it), doors to the rooms
    seg_width = 2.0 * R * math.sin(math.pi / SEGMENTS) + 12.0
    doors = [x["a"] for x in ROOMS]
    tall_angles = []
    for k in range(SEGMENTS):
        a = 360.0 * k / SEGMENTS
        if any(abs(((a - d + 180.0) % 360.0) - 180.0) < 1.0 for d in doors):
            continue
        n = (math.cos(math.radians(a)), math.sin(math.radians(a)))
        camera_side = n[0] * CAMERA_BACK[0] + n[1] * CAMERA_BACK[1]
        height = PARAPET if camera_side > 0.25 else WALL_H
        p = polar(a, R + 30.0, height * 0.5)
        box(p, (60.0, seg_width, height), "Wand", f + "/Wand", yaw=a, material=bark)
        if height == PARAPET:
            wall_stop(polar(a, R + 30.0, 200.0), (60.0, seg_width, 400.0), "Wand (Halt)", f + "/Wand", yaw=a)
            # moss and ferns on the low wall
            if meshes.get("moss") and k % 2 == 0:
                scatter.add(rng.choice(meshes["moss"]), polar(a, R + 10.0, PARAPET), rng.uniform(0, 360), rng.uniform(0.5, 0.9))
        else:
            tall_angles.append(a)
            # ivy climbing the bark, here and there
            if meshes.get("ivy") and rng.random() < 0.6:
                scatter.add(rng.choice(meshes["ivy"]), polar(a, R - 15.0, rng.uniform(200.0, 1500.0)), a + 180.0, rng.uniform(0.8, 1.4))
    # the top of the tall wall: carved branch fans curling over the hall
    for a in tall_angles[::3]:
        tripo("Konsole_Astfaecher", polar(a, R - 120.0, WALL_H), "Astfaecher (Wandkrone)", f + "/Wand", yaw=a + 180.0, width=300.0,
              anchor="top", shadow=False)

    # galleries and wall stairs
    pieces = 0
    bridges = spiral_bridges()
    for g in GALLERIES:
        pieces += floor_ring(g, wood, f + "/" + g["name"], brackets_out=True, bracket="Konsole_Wurzelbogen")
        gaps = [(x[4], math.degrees(120.0 / g["r"][0])) for x in bridges if x[0] is g] + [(x[1], x[2]) for x in bridge_ends() if x[0] is g]
        railing(g, g["r"][0] + 20.0, f + "/" + g["name"], kind="Gelaender_Silberast", gaps=gaps)
        # posts of dark wood under the inner edge, from the floor or from the gallery below
        a0, a1 = g["a"]
        for k in range(int((a1 - a0) / 15.0) + 1):
            a = a0 + 4.0 + 15.0 * k
            if a > a1 or any(abs(a - x["a"]) < 7.0 for x in ROOMS) or any(abs(a - x[4]) < 5.0 for x in bridges) or \
                    any(abs(a - x[1]) < 5.0 for x in bridge_ends() if x[0] is g):
                continue
            below = [x["h"] for x in GALLERIES if x["h"] < g["h"] and x["a"][0] <= a <= x["a"][1]]
            base = max(below) if below else 0.0
            hide(post(polar(a, g["r"][0] + 40.0, base), g["h"] - 30.0 - base, 22.0, "Stuetze (Kollision)", f + "/" + g["name"], dark,
                      tags=(g["name"],)))
            tree_post(polar(a, g["r"][0] + 40.0, base), g["h"] - base, "Stammstuetze", f + "/" + g["name"], tags=(g["name"],))
    end_rails(GALLERIES[1], {55.0: (1495.0, 1745.0)}, f + "/Galerie_Oben", kind="Gelaender_Silberast")
    end_rails(GALLERIES[0], {100.0: (1495.0, 1745.0), 148.0: (1495.0, 1745.0)}, f + "/Galerie_Unten", kind="Gelaender_Silberast")
    end_rails(GALLERIES[2], {}, f + "/Galerie_Krone", kind="Gelaender_Silberast")
    planks = sum(stair(s, dark, f + "/Treppen") for s in HALL_STAIRS)
    spiral_stair(f, bark, scatter, meshes, lantern, lantern_mat)
    bridge_view = []
    for spec in HALL_BRIDGES:
        bridge_view += hanging_bridge(spec, f, lantern, lantern_mat)

    # the middle: a pool in a stone circle, light falling onto it through a shaft from far above
    tripo("Boden_Steinkreis", polar(0.0, 0.0), "Steinkreis (Becken)", f + "/Mitte", yaw=rng.uniform(0, 360), width=720.0)
    disc(polar(0.0, 0.0, 14.0), 290.0, 4.0, "Beckenwasser", f + "/Mitte", water, collision=False)
    wall_stop(polar(0.0, 0.0, 40.0), (480.0, 480.0, 80.0), "Becken (Halt)", f + "/Mitte", yaw=45.0)
    for a in (90.0, 210.0, 330.0):
        tripo("Licht_Mondgluehbluete", polar(a, 520.0), "Mondgluehbluete (Becken)", f + "/Mitte", yaw=rng.uniform(0, 360),
              height=rng.uniform(190.0, 230.0))
    shaft = spawn(unreal.SpotLight, polar(0.0, 0.0, 3200.0), "Lichtschacht", f + "/Licht", unreal.Rotator(0.0, -90.0, 0.0))
    sc = shaft.light_component
    sc.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
    sc.set_editor_property("intensity", 60000.0)
    sc.set_editor_property("light_color", unreal.Color(170, 225, 255, 255))
    sc.set_editor_property("attenuation_radius", 4200.0)
    sc.set_editor_property("outer_cone_angle", 16.0)
    sc.set_editor_property("inner_cone_angle", 6.0)
    sc.set_editor_property("cast_shadows", False)
    try:
        sc.set_editor_property("volumetric_scattering_intensity", 4.0)
    except Exception:
        pass
    COUNT["lights"] += 1
    beam = load("/Game/Vael/Refugium/Glutkammer/Probe/SM_GK_Lichtstrahl")
    beam_mat = load("/Game/Vael/Refugium/Glutkammer/Probe/M_GK_Lichtstrahl")
    for k in range(3):
        if beam is not None:
            mesh_actor(beam, polar(rng.uniform(0, 360), rng.uniform(0.0, 120.0)), "Lichtstrahl", f + "/Licht", yaw=rng.uniform(0, 360),
                       pitch=rng.uniform(-6, -2), scale=(rng.uniform(1.4, 2.0), rng.uniform(1.4, 2.0), 4.5), material=beam_mat, shadow=False)

    # the waterfall from the bark into a small pool by the wall
    wf = polar(WATERFALL_ANGLE, R - 25.0, 830.0)
    # (MI_WF_Wasserfall glowed as a white bar here: the pond water runs down the bark instead)
    box(wf, (8.0, 200.0, 1660.0), "Wasserfall", f + "/Wasserfall", yaw=WATERFALL_ANGLE, material=water, collision=False)
    pool = polar(WATERFALL_ANGLE, R - 260.0)
    disc(unreal.Vector(pool.x, pool.y, pool.z + 12.0), 250.0, 4.0, "Wasserfallbecken", f + "/Wasserfall", water, collision=False)
    wall_stop(unreal.Vector(pool.x, pool.y, pool.z + 40.0), (380.0, 380.0, 80.0), "Wasserfallbecken (Halt)", f + "/Wasserfall",
              yaw=WATERFALL_ANGLE)
    for k, off in enumerate((-55.0, 55.0)):
        tripo("Boden_Farnstein", polar(WATERFALL_ANGLE + off * 0.11, R - 260.0 + off * 4.5), "Farnstein", f + "/Wasserfall",
              yaw=rng.uniform(0, 360), width=rng.uniform(150.0, 190.0))
    tripo("Boden_Pilzgruppe", polar(WATERFALL_ANGLE - 12.0, R - 180.0), "Pilzgruppe", f + "/Wasserfall", yaw=rng.uniform(0, 360), width=140.0)
    point_light(polar(WATERFALL_ANGLE, R - 300.0, 160.0), "Wasserfalllicht", f + "/Wasserfall", (0.55, 0.9, 1.0), 35.0, 900.0)

    # the garden: three seed beds (players sow here, VaelRefugiumClutch stage 1), the Schleierfee waters them
    for k, a in enumerate((36.0, 60.0, 84.0)):
        bed = polar(a, 1120.0)
        tripo("Station_Saatbeet", bed, "Saatbeet {}".format(k + 1), f + "/Garten", yaw=a + 90.0, width=190.0)
        clutch = spawn(unreal.VaelRefugiumClutch, unreal.Vector(bed.x, bed.y, bed.z + 2.0), "Beetplatz {} (Stufe I)".format(k + 1),
                       f + "/Spiel", unreal.Rotator(0.0, 0.0, a))
        clutch.set_editor_property("refugium", "Urbaum")
        clutch.set_editor_property("stage", 1)
        clutch.set_editor_property("place_id", "Garten{:02d}".format(k + 1))
    single_fairy("Schleierfee", polar(60.0, 860.0, 2.0), 60.0, f + "/Garten")
    tripo("Deko_Weidenkorb", polar(97.0, 1360.0), "Weidenkorb", f + "/Garten", yaw=rng.uniform(0, 360), height=60.0)
    tripo("Deko_Tontoepfe", polar(5.0, 1200.0), "Tontoepfe", f + "/Garten", yaw=facing_centre(5.0), width=120.0)

    # the brew station and the root board of Die Waage, both looking at the middle
    brew = polar(108.0, 1180.0)
    tripo("Station_Braustation", brew, "Braustation", f + "/Stationen", yaw=facing_centre(108.0), width=200.0)
    wall_stop(unreal.Vector(brew.x, brew.y, brew.z + 70.0), (120.0, 180.0, 140.0), "Braustation (Kollision)", f + "/Stationen", yaw=108.0)
    spawn(unreal.VaelBrewTable, brew, "Braustation (Hexenkueche)", f + "/Spiel", unreal.Rotator(0.0, 0.0, 108.0 + 180.0))
    bench = polar(121.0, 1230.0)
    tripo("Moebel_Kraeuterbank", bench, "Arbeitstisch (Kraeuter)", f + "/Stationen", yaw=facing_centre(121.0), width=190.0)
    wall_stop(unreal.Vector(bench.x, bench.y, bench.z + 50.0), (90.0, 190.0, 100.0), "Arbeitstisch (Kollision)", f + "/Stationen", yaw=121.0)
    tripo("Deko_Tontoepfe", polar(124.0, 1120.0), "Tonschalen", f + "/Stationen", yaw=facing_centre(124.0), width=80.0)
    # the washing line on the camera half by the low wall, with the herb baskets under it
    line = polar(168.0, R - 260.0)
    tripo("Deko_Waescheleine", line, "Waescheleine", f + "/Boden", yaw=168.0 + 90.0, width=360.0)
    tripo("Deko_Weidenkorb", polar(172.0, R - 330.0), "Waeschekorb", f + "/Boden", yaw=rng.uniform(0, 360), height=50.0)
    # a round reading table by the shelf wall, a basket and pots on it
    reading = polar(-42.0, 1180.0)
    tripo("Moebel_Baumscheibentisch", reading, "Lesetisch", f + "/Tafel", yaw=rng.uniform(0, 360), width=140.0)
    wall_stop(unreal.Vector(reading.x, reading.y, reading.z + 40.0), (100.0, 100.0, 80.0), "Lesetisch (Kollision)", f + "/Tafel")
    for s in (-1.0, 1.0):
        mesh_actor(SHAPES["cylinder"], polar(-42.0 + s * 6.0, 1180.0, 22.0), "Hocker", f + "/Tafel", scale=(0.4, 0.4, 0.45), material=dark,
                   collision=True)
    tripo("Deko_Tontoepfe", unreal.Vector(reading.x, reading.y, reading.z + 62.0), "Tonschalen (Lesetisch)", f + "/Tafel", yaw=rng.uniform(0, 360),
          width=55.0)
    board = polar(338.0, 1330.0)
    tripo("Station_Waagetafel", board, "Waagetafel", f + "/Stationen", yaw=facing_centre(338.0), height=230.0)
    spawn(unreal.VaelBalanceBoard, board, "Wurzeltafel (Waage)", f + "/Spiel", unreal.Rotator(0.0, 0.0, 338.0 + 180.0))

    # the long table on the camera half (pin 2): three tree-slice tables in a row, stools, pots and a basket
    for k in range(3):
        p = polar(200.0 + (k - 1) * 9.0, 950.0)
        tripo("Moebel_Baumscheibentisch", p, "Lange Tafel", f + "/Tafel", yaw=rng.uniform(0, 360), width=150.0)
        wall_stop(unreal.Vector(p.x, p.y, p.z + 40.0), (110.0, 110.0, 80.0), "Tafel (Kollision)", f + "/Tafel")
        for s in (-1.0, 1.0):
            q = polar(200.0 + (k - 1) * 9.0, 950.0 + s * 115.0, 22.0)
            mesh_actor(SHAPES["cylinder"], q, "Hocker", f + "/Tafel", scale=(0.4, 0.4, 0.45), material=dark, collision=True)
    tripo("Deko_Tontoepfe", polar(186.0, 1250.0), "Tontoepfe", f + "/Tafel", yaw=rng.uniform(0, 360), width=100.0)
    tripo("Deko_Weidenkorb", polar(214.0, 1250.0), "Weidenkorb", f + "/Tafel", yaw=rng.uniform(0, 360), height=55.0)
    point_light(polar(200.0, 950.0, 260.0), "Tafellicht", f + "/Tafel", (1.0, 0.7, 0.42), 60.0, 1100.0)

    # the walls full of shelves (pins 3 and 5): book shelves of hollow trunks and fungus shelves all along the tall wall on the floor,
    # fungus shelves on the galleries, the herb bench and pots in between
    def wall_free(a, keep):
        return not any(abs(((a - x + 180.0) % 360.0) - 180.0) < w for x, w in keep)

    # tall root-wood book walls (Tripo Buecherwand, made shallow) side by side, a herb bench now and then; book stacks at their feet
    floor_keep = [(WATERFALL_ANGLE, 18.0), (135.0, 14.0)]
    k = 0
    a = -54.0
    while a <= 146.0:
        if wall_free(a, floor_keep):
            if k % 4 == 3:
                tripo("Moebel_Kraeuterbank", polar(a, R - 70.0), "Kraeuterbank", f + "/Regale", yaw=facing_centre(a), width=190.0)
                tripo("Deko_Tontoepfe", polar(a + 3.0, R - 190.0), "Tontoepfe", f + "/Regale", yaw=facing_centre(a), width=90.0)
                tripo("Deko_Kraeuterbuendel", polar(a, R - 25.0, 420.0), "Kraeuterbuendel (Wand)", f + "/Regale", yaw=facing_centre(a),
                      height=rng.uniform(80.0, 100.0), anchor="top", shadow=False)
                wall_stop(polar(a, R - 70.0, 60.0), (90.0, 190.0, 120.0), "Kraeuterbank (Kollision)", f + "/Regale", yaw=a)
            else:
                tall = 410.0 if not (100.0 <= a <= 148.0) else 400.0
                tripo("Buecherwand", polar(a, R - 40.0), "Buecherwand", f + "/Regale", yaw=facing_centre(a), height=tall, stretch=(1.0, 0.45, 1.0))
                wall_stop(polar(a, R - 45.0, tall * 0.5), (70.0, 280.0, tall), "Buecherwand (Kollision)", f + "/Regale", yaw=a)
                if k % 3 == 1:
                    tripo("Buecherstapel", polar(a + rng.uniform(-2.0, 2.0), R - 150.0), "Buecherstapel", f + "/Regale",
                          yaw=facing_centre(a) + rng.uniform(-30, 30), width=rng.uniform(90.0, 120.0))
            k += 1
        a += 10.5
    for g in GALLERIES:
        keep = ([(EXIT_ANGLE, 9.0)] if g["name"] == "Galerie_Oben" else []) + [(x[1], 6.0) for x in bridge_ends() if x[0] is g]
        tall = 280.0 if g["name"] == "Galerie_Krone" else 330.0
        a = g["a"][0] + 5.0
        n = 0
        while a <= g["a"][1] - 4.0:
            if wall_free(a, keep):
                if n % 4 == 2:
                    tripo("Deko_Weidenkorb", polar(a, R - 90.0, g["h"]), "Weidenkorb", f + "/" + g["name"], yaw=rng.uniform(0, 360), height=55.0,
                          tags=(g["name"],))
                    tripo("Buecherstapel", polar(a + 3.0, R - 130.0, g["h"]), "Buecherstapel", f + "/" + g["name"],
                          yaw=facing_centre(a) + rng.uniform(-30, 30), width=90.0, tags=(g["name"],))
                else:
                    tripo("Buecherwand", polar(a, R - 35.0, g["h"]), "Buecherwand", f + "/" + g["name"], yaw=facing_centre(a), height=tall,
                          stretch=(1.0, 0.45, 1.0), tags=(g["name"],))
                    wall_stop(polar(a, R - 40.0, g["h"] + tall * 0.5), (60.0, 220.0, tall), "Buecherwand (Kollision)", f + "/" + g["name"], yaw=a,
                              tags=(g["name"],))
            n += 1
            a += 9.0

    # hanging glow-fungus lanterns under every gallery edge (a light at every third), lantern blossoms, herbs drying, ivy hanging down
    for g in GALLERIES:
        a0, a1 = g["a"]
        n = 0
        a = a0 + 5.0
        while a <= a1 - 3.0:
            p = polar(a, g["r"][0] + 25.0, g["h"] - 30.0)
            tripo("Licht_Gluehpilzlaterne", p, "Gluehpilzlaterne", f + "/Licht", yaw=rng.uniform(0, 360), height=rng.uniform(80.0, 105.0),
                  anchor="top", tags=(g["name"],), shadow=False)
            if n % 3 == 0:
                point_light(unreal.Vector(p.x, p.y, p.z - 100.0), "Laternenlicht", f + "/Licht", (0.55, 0.95, 0.85), 30.0, 900.0,
                            tags=(g["name"],))
            if n % 2 == 1:
                tripo("Deko_Kraeuterbuendel", polar(a + 4.0, g["r"][0] + 70.0, g["h"] - 30.0), "Kraeuterbuendel", f + "/" + g["name"],
                      yaw=facing_centre(a), height=65.0, anchor="top", tags=(g["name"],), shadow=False)
            elif lantern is not None:
                mesh_actor(lantern, polar(a + 4.0, g["r"][0] + rng.uniform(40.0, 90.0), g["h"] - 100.0 - rng.uniform(0, 40)),
                           "Lichterbluete", f + "/Licht", yaw=rng.uniform(0, 360), scale=rng.uniform(0.35, 0.55), material=lantern_mat,
                           shadow=False, tags=(g["name"],))
            n += 1
            a += 9.0
        # ivy pouring over the railing, hanging down (pin 3)
        a = a0 + 2.0
        while a <= a1 and meshes.get("ivy"):
            if rng.random() < 0.8:
                scatter.add(rng.choice(meshes["ivy"]), polar(a + rng.uniform(-2, 2), g["r"][0] - 5.0, g["h"] - rng.uniform(40.0, 110.0)),
                            a + 90.0, rng.uniform(0.8, 1.3), pitch=90.0)
            a += 4.0

    # torch posts at the room doors, warm light
    for spec in ROOMS:
        for s in (-1.0, 1.0):
            a = spec["a"] + s * 7.0
            p = polar(a, R - 70.0)
            tripo("Licht_Fackelpfosten", p, "Fackelpfosten", f + "/Licht", yaw=facing_centre(a), height=200.0)
        point_light(polar(spec["a"], R - 150.0, 230.0), "Fackellicht", f + "/Licht", (1.0, 0.55, 0.22), 60.0, 1000.0)
    # high in the bark, above the crown gallery: stained-glass windows (panes shaped like their frames), fungus balconies with
    # blossoms and ivy hanging from them, bracket fungi in groups, fairy nests
    for a in (-22.0, 22.0, 62.0, 102.0):
        window("Fenster_Silberspitzoval", polar(a, R - 14.0, 1900.0), a, 230.0, "Buntglasfenster", f + "/Fenster")
        point_light(polar(a, R - 220.0, 1880.0), "Fensterschein", f + "/Fenster", (1.0, 0.72, 0.42), 25.0, 900.0)
    for a in (0.0, 42.0, 82.0, 122.0):
        balcony, size = tripo("Plattform_Baumpilz", polar(a, R - 120.0, 1700.0), "Pilzbalkon", f + "/Wand", yaw=facing_centre(a), width=300.0)
        if balcony is not None:
            loc = balcony.get_actor_location()
            balcony.set_actor_location(unreal.Vector(loc.x, loc.y, loc.z - size[2] * 0.45), False, False)
        tripo("Licht_Mondgluehbluete", polar(a + 3.0, R - 190.0, 1700.0), "Mondgluehbluete (Balkon)", f + "/Wand", yaw=rng.uniform(0, 360),
              height=150.0)
        tripo("Deko_Tontoepfe", polar(a - 4.0, R - 170.0, 1700.0), "Tontoepfe (Balkon)", f + "/Wand", yaw=facing_centre(a), width=90.0)
        for q in range(4):
            if meshes.get("ivy"):
                scatter.add(rng.choice(meshes["ivy"]), polar(a + rng.uniform(-4, 4), R - 250.0, 1600.0 - rng.uniform(0, 120)), a + 90.0,
                            rng.uniform(1.0, 1.5), pitch=90.0)
    # bracket fungi in groups on the bark (dark tinder fungus low, pearl porlings high), never where a gallery walks
    def gallery_at(a, z):
        return any(g["a"][0] - 3.0 <= a <= g["a"][1] + 3.0 and g["h"] - 60.0 <= z <= g["h"] + 260.0 for g in GALLERIES)

    groups = 0
    tries = 0
    while groups < 16 and tries < 300:
        tries += 1
        a = rng.uniform(-56.0, 146.0)
        z = rng.uniform(330.0, 2150.0)
        if gallery_at(a, z) or z < 300.0 or not wall_free(a, [(WATERFALL_ANGLE, 10.0)]):
            continue
        for q in range(rng.randint(2, 4)):
            kind = "Pilzstufe_Zunderschwamm" if z < 1100.0 else "Pilzstufe_Perlmuttporling"
            tripo(kind, polar(a + rng.uniform(-2.5, 2.5), R - 30.0, z + q * rng.uniform(28.0, 45.0)), "Baumschwamm", f + "/Baumschwaemme",
                  yaw=a + 90.0 + rng.uniform(-10, 10), width=rng.uniform(70.0, 130.0), anchor="top", shadow=False)
        groups += 1
    for a, h in ((8.0, 1180.0), (75.0, 1100.0), (120.0, 1150.0), (-28.0, 700.0), (300.0, 1250.0), (140.0, 2050.0)):
        tripo("Feennest_Astloch", polar(a, R - 20.0, h), "Feennest (Astloch)", f + "/Feennester", yaw=facing_centre(a), height=140.0,
              anchor="centre", shadow=False)
    for a in (-10.0, 30.0, 120.0):
        tripo("Feennest_Kokon", polar(a, 1640.0, GALLERIES[2]["h"] - 30.0), "Feennest (Kokon)", f + "/Feennester", yaw=rng.uniform(0, 360),
              height=100.0, anchor="top", shadow=False)

    # the floor: moss carpets under the long table and round the stone circle, flowers (pink balsam, white wood sorrel, violet
    # sorrel) round the pool and along the low wall, ferns and pots at the foot of the walls
    # (a carpet still to come from Tripo; moss on discs looked like green plastic)
    for k in range(70):
        a = rng.uniform(0, 360)
        r = rng.uniform(400.0, 620.0)
        kind = rng.choice(("balsam", "violet", "sorrel", "sorrel", "fern"))
        if meshes.get(kind):
            scatter.add(rng.choice(meshes[kind]), polar(a, r), rng.uniform(0, 360), rng.uniform(0.6, 1.0))
    for k in range(90):
        a = rng.uniform(150.0, 300.0)
        if not wall_free(a, [(x["a"], 9.0) for x in ROOMS]):
            continue
        kind = rng.choice(("balsam", "violet", "sorrel", "fern", "fern"))
        if meshes.get(kind):
            scatter.add(rng.choice(meshes[kind]), polar(a, rng.uniform(R - 230.0, R - 60.0)), rng.uniform(0, 360), rng.uniform(0.6, 1.0))
    for a in (165.0, 190.0, 215.0, 255.0, 300.0):
        tripo("Deko_Tontoepfe", polar(a, R - 110.0), "Tontoepfe", f + "/Boden", yaw=facing_centre(a), width=rng.uniform(90.0, 120.0))
    for a, kind, w in ((208.0, "Boden_Pilzgruppe", 160.0), (222.0, "Boden_Farnstein", 170.0), (258.0, "Boden_Pilzgruppe", 130.0)):
        tripo(kind, polar(a, R - 160.0), kind.split("_")[1], f + "/Boden", yaw=rng.uniform(0, 360), width=w)

    # woven moss rugs (Tripo Teppich) under the long table, the reading table and the work corner
    flat_rug(polar(200.0, 950.0), 520.0, "Moosteppich (Tafel)", f + "/Boden", yaw=rng.uniform(0, 360))
    flat_rug(polar(-42.0, 1180.0), 330.0, "Moosteppich (Lesetisch)", f + "/Boden", yaw=rng.uniform(0, 360))
    flat_rug(polar(116.0, 1180.0), 380.0, "Moosteppich (Werkecke)", f + "/Boden", yaw=rng.uniform(0, 360))
    for a, r in ((-48.0, 1230.0), (196.0, 1180.0), (212.0, 760.0)):
        tripo("Buecherstapel", polar(a, r), "Buecherstapel", f + "/Boden", yaw=rng.uniform(0, 360), width=rng.uniform(85.0, 110.0))
    # the root chandelier with glow fungi high over the middle, on a dark root rope from the dark above; fades like a gallery
    lamp_top = 2350.0
    tripo("Kronleuchter", polar(0.0, 0.0, lamp_top), "Wurzelkronleuchter", f + "/Licht", yaw=rng.uniform(0, 360), height=720.0, anchor="top",
          tags=("Kronleuchter",), shadow=False)
    post(polar(0.0, 0.0, lamp_top - 20.0), 4500.0 - lamp_top, 18.0, "Wurzelseil", f + "/Licht", dark, collision=False, tags=("Kronleuchter",))
    for k in range(4):
        a = 90.0 * k + 45.0
        point_light(polar(a, 200.0, lamp_top - 420.0), "Kronleuchterlicht", f + "/Licht", (0.5, 0.95, 0.9), 45.0, 1600.0, tags=("Kronleuchter",))
    # ivy curtains hanging from the gallery edges and the balconies
    for gi, a in ((2, 72.0), (2, 96.0), (2, 118.0), (1, 12.0), (1, 38.0), (0, 112.0)):
        g = GALLERIES[gi]
        tripo("Efeuvorhang", polar(a, g["r"][0] + 15.0, g["h"] - 25.0), "Efeuvorhang", f + "/" + g["name"], yaw=facing_centre(a) + 180.0,
              height=330.0 if gi else 280.0, anchor="top", tags=(g["name"],), shadow=False)
    for a in (42.0, 122.0):
        tripo("Efeuvorhang", polar(a, R - 250.0, 1700.0), "Efeuvorhang (Balkon)", f + "/Wand", yaw=facing_centre(a) + 180.0, height=360.0,
              anchor="top", shadow=False)

    # the side rooms
    for spec in ROOMS:
        room(spec, wood, dark, bark, moss, lantern, lantern_mat, scatter, meshes)
    plants = scatter.spawn(f + "/Pflanzen")

    # fairies in the hall
    flock("Laternenfee", polar(0.0, 0.0, 300.0), f + "/Feen", radius=1100.0, heights=(150.0, 1100.0))
    flock("Kleeling", polar(45.0, 1000.0), f + "/Feen", radius=400.0)
    flock("Rosenmantis", polar(200.0, 600.0), f + "/Feen", radius=500.0)
    # more of them up in the hall: lantern fae round the balconies and bridges, clover swarms by the spiral stair, mantises over the shelves
    flock("Laternenfee", polar(60.0, 700.0, 1150.0), f + "/Feen", radius=900.0, heights=(0.0, 700.0))
    flock("Kleeling", polar(5.0, 950.0, 500.0), f + "/Feen", radius=450.0, heights=(0.0, 700.0))
    flock("Kleeling", polar(110.0, 1300.0, 450.0), f + "/Feen", radius=350.0, heights=(40.0, 300.0))
    flock("Rosenmantis", polar(20.0, 1250.0, 900.0), f + "/Feen", radius=600.0, heights=(60.0, 600.0))
    single_fairy("Fuehlermotte", polar(112.0, 1620.0, GALLERIES[2]["h"] + 2.0), facing_centre(112.0), f + "/Feen")
    single_fairy("Welkblatt", polar(82.0, R - 200.0, 1702.0), facing_centre(82.0), f + "/Feen")

    # warm light everywhere, the cool shaft in the middle
    for k in range(8):
        a = 45.0 * k + 22.5
        point_light(polar(a, 1000.0, 700.0), "Hallenlicht", f + "/Licht", (1.0, 0.70, 0.42), 120.0, 2400.0)

    # the mood: only over the hall, before the world's own post process
    volume = spawn(unreal.PostProcessVolume, polar(0.0, 0.0, 1500.0), "Nachbearbeitung (Halle)", f + "/Licht")
    volume.set_editor_property("unbound", False)
    volume.set_actor_scale3d(unreal.Vector(45.0, 45.0, 30.0))
    volume.set_editor_property("blend_radius", 800.0)
    volume.set_editor_property("priority", 50.0)
    settings = volume.get_editor_property("settings")
    for key, value in (("auto_exposure_method", unreal.AutoExposureMethod.AEM_HISTOGRAM), ("auto_exposure_min_brightness", -1.5),
                       ("auto_exposure_max_brightness", 1.0), ("auto_exposure_bias", 0.5), ("bloom_intensity", 0.9),
                       ("vignette_intensity", 0.5)):
        settings.set_editor_property("override_" + key, True)
        settings.set_editor_property(key, value)
    volume.set_editor_property("settings", settings)

    # the view: galleries and their stairs fade while they hide a player
    view = spawn(unreal.VaelRefugeView, polar(0.0, 0.0), "Durchsicht (Galerien)", f)
    view.set_editor_property("terraces", [unreal.VaelRefugeTerrace(tag=g["name"], height=g["h"], angles=unreal.Vector2D(*g["a"]),
                                                                   radii=unreal.Vector2D(*g["r"])) for g in GALLERIES] + bridge_view +
                         [unreal.VaelRefugeTerrace(tag="Kronleuchter", height=1650.0, angles=unreal.Vector2D(0.0, 360.0),
                                                   radii=unreal.Vector2D(0.0, 380.0))])
    log("Halle: {} Bodenstuecke, {} Stufen, {} Pflanzen".format(pieces, planks, plants))
    exit_mouth = polar(EXIT_ANGLE, 1700.0, GALLERIES[1]["h"] + 100.0)
    tripo("Tuer_Silberast", polar(EXIT_ANGLE, R - 10.0, GALLERIES[1]["h"]), "Kronenpforte innen (Tuerrahmen)", f + "/Eingang",
          yaw=facing_centre(EXIT_ANGLE), height=330.0)
    door_glow(polar(EXIT_ANGLE, R + 2.0, GALLERIES[1]["h"]), EXIT_ANGLE, 330.0, "Kronenpforte innen (Schein)", f + "/Eingang")
    point_light(polar(EXIT_ANGLE, R - 250.0, GALLERIES[1]["h"] + 220.0), "Pfortenlicht", f + "/Eingang", (1.0, 0.75, 0.45), 40.0, 800.0)
    return exit_mouth, polar(EXIT_ANGLE + 16.0, 1600.0, GALLERIES[1]["h"])


# ---------------------------------------------------------------- main

def load_all():
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])


def remove_old_knot_in_blockout():
    if not levels.load_level(BLOCKOUT):
        notes.append("could not open " + BLOCKOUT)
        return
    gone = [a for a in actors.get_all_level_actors() if unreal.Name(OLD_KNOT_TAG) in a.tags]
    for a in gone:
        actors.destroy_actor(a)
    if gone:
        unreal.EditorLoadingAndSavingUtils.save_map(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(), BLOCKOUT)
    log("Blockout: {} Teile des alten Wurzelknotens entfernt".format(len(gone)))


def main():
    remove_old_knot_in_blockout()
    if not levels.load_level(LEVEL_PATH):
        unreal.log_error("[UrbaumRefugium] could not open " + LEVEL_PATH)
        return
    WORLD[0] = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    load_all()
    everything = actors.get_all_level_actors()
    old = [a for a in everything if unreal.Name(TAG) in a.tags or unreal.Name(OLD_KNOT_TAG) in a.tags]
    for a in old:
        actors.destroy_actor(a)
    log("{} Actors des letzten Laufs und des alten Wurzelknotens entfernt".format(len(old)))
    trees = [a for a in actors.get_all_level_actors() if a.get_actor_label() == "Urstamm" and isinstance(a, unreal.StaticMeshActor)]
    if not trees:
        unreal.log_error("[UrbaumRefugium] no Urstamm in L_Vael")
        return
    tree = trees[0]
    crowned = 0
    for a in actors.get_all_level_actors():
        if a.get_actor_label().startswith(CROWN_FIELDS) and unreal.Name(CROWN_TAG) not in a.tags:
            a.set_editor_property("tags", list(a.tags) + [unreal.Name(CROWN_TAG)])
            crowned += 1
    log("{} Laubfelder der Krone markiert".format(crowned))
    # what of the Hain stands where the climb goes
    t = tree.get_actor_location()
    for a in actors.get_all_level_actors():
        tags = [str(x) for x in a.tags]
        if "Hainwaechter" in tags or "VaelNpcTiere" in tags:
            p = a.get_actor_location()
            d = math.hypot(p.x - t.x, p.y - t.y)
            if d < 4000.0:
                log("in der Naehe: {} {:.0f} m, Winkel {:.0f}".format(a.get_actor_label(), d / 100.0,
                                                                       math.degrees(math.atan2(p.y - t.y, p.x - t.x)) % 360.0))

    for key in ("Cube", "Cylinder", "Cone", "Sphere"):
        SHAPES[key.lower()] = load("/Engine/BasicShapes/{0}.{0}".format(key))
    SHAPES["fenster"] = window_material()
    wood = load(WOOD)
    SHAPES["wood"] = wood
    dark = load(MAT + "MI_WF_Totholz") or wood
    bark = load(MAT + "MI_WF_Rinde") or dark
    moss = load(MAT + "MI_WF_Moos")
    lantern = load(LANTERN)
    lantern_mat = load(LANTERN_MATERIAL)

    door_mouth, door_landing = build_climb(tree, wood, dark, moss, lantern, lantern_mat)
    O[0] = unreal.Vector(HALL_X, t.y, HALL_Z)
    exit_mouth, hall_landing = build_hall(wood, dark, bark, moss, lantern, lantern_mat)

    # the doors: up at the Kronenpforte into the hall (asleep until touched), from the upper gallery back out
    passage(door_mouth, hall_landing, "Kronenpforte (in den Urbaum)", "Aufstieg/Kronenpforte", 120.0,
            "Die Kronenpforte führt in den Urbaum", "Refugium am Urbaum", wakes=True)
    passage(exit_mouth, door_landing, "Kronenpforte (hinaus)", "Halle/Eingang", 110.0, "Hinaus in die Krone des Urbaums",
            "Ewiger Hain")

    unreal.EditorLoadingAndSavingUtils.save_map(WORLD[0], LEVEL_PATH)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("fertig: {} Actors, {} Lichter; Halle bei {:.0f} / {:.0f} / {:.0f} m".format(COUNT["actors"], COUNT["lights"], HALL_X / 100.0,
                                                                                    t.y / 100.0, HALL_Z / 100.0))
    for note in notes:
        log("NOTE " + note)


main()
