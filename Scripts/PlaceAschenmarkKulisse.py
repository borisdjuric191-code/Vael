"""Aschenmark-Ausbau 10.12.2026 (Boris' Liste vom 09.12., Nacht-Go): verteilt die Tripo-Wahrzeichen und Fab-Scans von
ImportAschenmarkKulisse.py in L_Vael, auf den heutigen Boden (Linien-Treffer auf die Landschaft, nicht AM_Hoehen.r16).

  Wahrzeichen   Glutkrater mit Rauchsäule und Glutlicht, Turm- und Mauerruinen, Riesengebeine, Brandeichen
  Wegelaternen  an Hauptstraße und Seitenwegen alle ~55 m, abwechselnd links und rechts, mit flackerndem Licht
  Brandhaine    stehende Brandbäume, Totbäume und Stümpfe in Gruppen; in den Glutfeldern glimmt die Rinde (Glutrisse)
  Leben         Grasnelken (rosa Blüten) an Ruinen, Wegrändern und Lagern, Adlerfarn im Kesselgrund und zur
                Wurzelforst-Grenze grüner, Schilf an der heißen Quelle und den Wasserquellen
  Felspfad      Steinplatten (Rocky Forest Path) streckenweise auf den Wegen
  Platzhalter   Zelte, Banner, Schrein, Sondierschacht und Lagerhaus aus Grundformen werden versteckt (nicht gelöscht)
                und durch Modelle ersetzt

Alles trägt den Tag VaelKulisseAM im Ordner Aschenmark/Kulisse/...; ein neuer Lauf ersetzt nur das.
    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Scripts/PlaceAschenmarkKulisse.py -unattended -nosplash
"""
import json
import math
import os
import random

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
WELT = "/Game/Vael/Maps/L_Vael"
TAG = "VaelKulisseAM"
HIDDEN_TAG = "VaelPlatzhalterVersteckt"
REPLACED_TAG = "VaelKulisseAM_Ersetzt"
FIRST_RUN = {"Kesselgrund (aus L_Aschenmark)/Lager", "Kesselgrund (aus L_Aschenmark)/Orden der Narbe", "Kesselgrund (aus L_Aschenmark)/Teich",
             "Orte/Glutfelder/Krater", "Kesselgrund (aus L_Aschenmark)/Kontor/Kulisse"}
M = 100.0
CELL = 100.0
ORTE = json.load(open(os.path.join(HERE, "Data", "Welt", "AM_Orte.json"), encoding="utf-8"))
MASSE = json.load(open(os.path.join(HERE, "Data", "Welt", "AM_Kulisse_Masse.json"), encoding="utf-8"))
BAUTEN = "/Game/Vael/Maps/Aschenmark/Bauten"
rng = random.Random(1012)
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eal = unreal.EditorAssetLibrary
lib = unreal.MaterialEditingLibrary
WORLD = [None]
counts = {}


def log(text):
    unreal.log_warning("[AM_Kulisse] " + text)


# ---------------------------------------------------------------- ground

def trace(x, y, through=True):
    """(z cm, normal) of the landscape at world metres, or (None, None); what stands on it is looked through (through=False:
    None where something solid stands, so plants and trees do not grow inside rocks and houses)"""
    ignore = []
    for _ in range(6):
        hits = unreal.SystemLibrary.line_trace_multi(WORLD[0], unreal.Vector(x * M, y * M, 400000.0), unreal.Vector(x * M, y * M, -100000.0),
                                                     unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, ignore, unreal.DrawDebugTrace.NONE, True)
        blocker = None
        for hit in hits or []:
            t = hit.to_tuple()
            if t[9] is not None and isinstance(t[9], unreal.LandscapeProxy):
                return t[4].z, t[7]
            blocker = t[9]
        if blocker is None or not through:
            return None, None
        ignore.append(blocker)
    return None, None


def ground(x, y):
    return trace(x, y)[0]


def lowest(x, y, radius):
    """Lowest ground under a footprint (cm), so nothing hangs over a slope"""
    zs = [ground(x, y)]
    for k in range(8):
        a = k * math.pi / 4.0
        zs.append(ground(x + math.cos(a) * radius, y + math.sin(a) * radius))
    if zs[0] is None:
        return None
    # never deeper than 1.5 m under the middle: a hollow beside it (the pond) must not pull it down
    zs = [z for z in zs if z is not None and z > zs[0] - 150.0]
    return min(zs)


def walked_roads():
    """The roads as they are walked and drawn into the ground (AM_Pfade.json of Tools/Welt/aschenmark_pfade.py: rounded, a
    few metres of meander), thinned to a point every ~20 m. The straight lines of AM_Orte.json lie up to 6 m beside the drawn
    road: stone slabs laid along them ran next to the new Teichpfad (10.12.2026). Falls back to AM_Orte without the file."""
    path = os.path.join(HERE, "Data", "Welt", "AM_Pfade.json")
    if not os.path.exists(path):
        return [ORTE["main_road"]] + list(ORTE["side_roads"].values())
    lines = []
    for way in json.load(open(path, encoding="utf-8"))["wege"]:
        if way["kind"] not in ("haupt", "neben"):
            continue
        pts = way["points"]
        thin = pts[::10] + ([pts[-1]] if (len(pts) - 1) % 10 else [])
        lines.append([{"x": p[0], "y": p[1]} for p in thin])
    return lines


ROADS = walked_roads()
SEGMENTS = [(a["x"], a["y"], b["x"], b["y"]) for line in ROADS for a, b in zip(line, line[1:])]


def road_distance(x, y):
    best = 1e9
    for ax, ay, bx, by in SEGMENTS:
        dx, dy = bx - ax, by - ay
        t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / max(dx * dx + dy * dy, 1e-6)))
        best = min(best, math.hypot(x - ax - t * dx, y - ay - t * dy))
    return best


ZONES = {name: (p["x"], p["y"]) for name, p in ORTE["zones"].items()}


def zone_of(x, y):
    return min(ZONES, key=lambda n: math.hypot(x - ZONES[n][0], y - ZONES[n][1]))


RESERVED = [(p["x"], p["y"], 38.0) for p in ORTE["camps"].values()]
RESERVED += [(p["x"], p["y"], 30.0) for p in ORTE["places"].values()]
RESERVED += [(c["x"], c["y"], 20.0) for c in ORTE["clearings"]]
crater = ORTE["places"]["Krater der Glutkönigin"]
RESERVED += [(crater["x"], crater["y"], 95.0)]
BOXES = {}
TAKEN = []   # (x, y, r) of what this run put down that needs room


def in_aschenmark(x, y):
    # only the neighbouring lands count; the small regions inside (Aschenpass, caves under the ground) are Aschenmark too
    for name in ("Wurzelforst", "Sturmzinnen", "Eisenschlund"):
        b = BOXES.get(name)
        if b is not None and b[0] <= x <= b[2] and b[1] <= y <= b[3]:
            return False
    return 15.0 < x < 2000.0 and 15.0 < y < 2505.0


def free(x, y, road=8.0, reserved=True, room=0.0):
    if not in_aschenmark(x, y):
        return False
    if road_distance(x, y) < road:
        return False
    if reserved and any(math.hypot(x - cx, y - cy) < r for cx, cy, r in RESERVED):
        return False
    return not any(math.hypot(x - tx, y - ty) < r + room for tx, ty, r in TAKEN)


def flat_enough(x, y, radius, limit):
    z0 = ground(x, y)
    if z0 is None or z0 < 150.0:
        return False
    for k in range(4):
        a = k * math.pi / 2.0
        z = ground(x + math.cos(a) * radius, y + math.sin(a) * radius)
        if z is None or abs(z - z0) / (radius * M) > limit:
            return False
    return True


def find_spot(x, y, radius, road=12.0, limit=0.3, search=60.0):
    """The nearest free, flat enough spot to (x, y) within search metres"""
    for ring in range(0, int(search), 6):
        tries = [(x, y)] if ring == 0 else [(x + math.cos(a) * ring, y + math.sin(a) * ring)
                                            for a in [k * math.pi / 6.0 for k in range(12)]]
        for px, py in tries:
            if free(px, py, road=road, reserved=False, room=radius) and flat_enough(px, py, radius * 0.6, limit):
                return px, py
    return None


# ---------------------------------------------------------------- assets

def asset(path):
    a = unreal.load_asset(path)
    if a is None:
        log("fehlt: " + path)
    return a


def mesh_of(name):
    return asset(MASSE[name]["mesh"])


def tinted(src_path, name, ton=None, scalars=None):
    """A sibling of a material instance with another tone (created next to it)"""
    src = asset(src_path)
    folder = src_path.rsplit("/", 1)[0]
    path = folder + "/" + name
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mi = unreal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset(
        name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    lib.set_material_instance_parent(mi, src.get_editor_property("parent"))
    for p in src.get_editor_property("texture_parameter_values"):
        lib.set_material_instance_texture_parameter_value(mi, p.parameter_info.name, p.parameter_value)
    for p in src.get_editor_property("scalar_parameter_values"):
        lib.set_material_instance_scalar_parameter_value(mi, p.parameter_info.name, p.parameter_value)
    if ton:
        lib.set_material_instance_vector_parameter_value(mi, "Ton", unreal.LinearColor(ton[0], ton[1], ton[2], 1))
    for k, v in (scalars or {}).items():
        lib.set_material_instance_scalar_parameter_value(mi, k, v)
    eal.save_loaded_asset(mi, False)
    return mi


# ---------------------------------------------------------------- spawning

def stand(mesh, x, y, size_m, folder, label, axis="z", yaw=None, sink=0.3, tilt=0.0, collision=True, materials=None, room=None,
          base_z=None):
    """A mesh at world metres, scaled so its height (axis z) or its longest side (axis xy) is size_m, on the lowest ground
    under its foot"""
    if mesh is None:
        return None
    box = mesh.get_bounding_box()
    ext = [box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z]
    scale = size_m * M / max(ext[2] if axis == "z" else max(ext[0], ext[1]), 1.0)
    foot = max(ext[0], ext[1]) * scale / M * 0.35
    z = lowest(x, y, max(foot, 0.5)) if base_z is None else base_z
    if z is None:
        return None
    z = z - box.min.z * scale - sink * M
    rot = unreal.Rotator(roll=rng.uniform(-tilt, tilt), pitch=rng.uniform(-tilt, tilt), yaw=rng.uniform(0, 360) if yaw is None else yaw)
    actor = editor.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x * M, y * M, z), rot)
    smc = actor.static_mesh_component
    smc.set_static_mesh(mesh)
    smc.set_mobility(unreal.ComponentMobility.STATIC)
    if materials:
        for i, m in enumerate(materials):
            smc.set_material(i, m)
    if not collision:
        smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    actor.set_folder_path("Aschenmark/Kulisse/" + folder)
    actor.set_actor_label(label)
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    TAKEN.append((x, y, room if room is not None else foot / 0.35 * 0.5))
    counts[folder] = counts.get(folder, 0) + 1
    return actor


def niagara(system, x, y, z_cm, scale, folder, label):
    sys_asset = asset(system)
    if sys_asset is None:
        return None
    actor = editor.spawn_actor_from_class(unreal.NiagaraActor, unreal.Vector(x * M, y * M, z_cm), unreal.Rotator(0, 0, 0))
    actor.niagara_component.set_asset(sys_asset)
    actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    actor.set_folder_path("Aschenmark/Kulisse/" + folder)
    actor.set_actor_label(label)
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    return actor


def fire_light(x, y, z_cm, intensity, radius_cm, color, flicker, folder, label):
    actor = editor.spawn_actor_from_class(unreal.VaelFireLight, unreal.Vector(x * M, y * M, z_cm), unreal.Rotator(0, 0, 0))
    actor.set_editor_property("base_intensity", intensity)
    actor.set_editor_property("flicker_strength", flicker)
    light = actor.get_component_by_class(unreal.PointLightComponent)
    if light is not None:
        light.set_editor_property("attenuation_radius", radius_cm)
        light.set_editor_property("light_color", unreal.Color(r=color[0], g=color[1], b=color[2], a=255))
        light.set_editor_property("cast_shadows", False)
    actor.set_folder_path("Aschenmark/Kulisse/" + folder)
    actor.set_actor_label(label)
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    counts["Licht"] = counts.get("Licht", 0) + 1
    return actor


CELLS = {}


def add_instance(key_mesh, mesh, materials, x, y, scale, collision, cull, align=0.0, sink=0.05, yaw=None, tilt=0.0):
    z, normal = trace(x, y, through=False)
    if z is None:
        return False
    box = mesh.get_bounding_box()
    yaw = rng.uniform(0, 360) if yaw is None else yaw
    forward = unreal.Vector(math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), 0.0)
    if align > 0 and normal is not None:
        up = unreal.Vector(normal.x * align, normal.y * align, 1.0 - align + normal.z * align)
        rot = unreal.MathLibrary.make_rot_from_zx(up.normal(), forward)
    else:
        rot = unreal.Rotator(roll=rng.uniform(-tilt, tilt), pitch=rng.uniform(-tilt, tilt), yaw=yaw)
    loc = unreal.Vector(x * M, y * M, z - box.min.z * scale - sink * M * scale)
    t = unreal.Transform(loc, rot, unreal.Vector(scale, scale, scale))
    cell = (int(x // CELL), int(y // CELL))
    CELLS.setdefault(cell, {}).setdefault(key_mesh, [mesh, materials, collision, cull, []])[4].append(t)
    return True


def flush_cells():
    n = 0
    for (cx, cy), by_mesh in CELLS.items():
        batches = []
        for mesh, materials, collision, cull, transforms in by_mesh.values():
            b = unreal.VaelInstanceBatch()
            b.set_editor_property("mesh", mesh)
            b.set_editor_property("materials", materials)
            b.set_editor_property("transforms", transforms)
            b.set_editor_property("collision", collision)
            b.set_editor_property("cull_distance", cull)
            batches.append(b)
            n += len(transforms)
        origin = unreal.Vector((cx + 0.5) * CELL * M, (cy + 0.5) * CELL * M, 0.0)
        unreal.VaelWorldBuilder.spawn_instance_cell(WORLD[0], origin, batches, unreal.Name(TAG), "Aschenmark/Kulisse/Zellen",
                                                     "AM Kulisse {}_{}".format(cx, cy))
    log("%d Instanzen in %d Zellen" % (n, len(CELLS)))


# ---------------------------------------------------------------- the parts

def landmarks():
    P = ORTE["places"]
    fire = ORTE["sources"]["Feuer"]
    plan = [
        # name, wish x, y, size m, axis, room m, label, glow
        ("Glutkrater", fire[0]["x"] + 45, fire[0]["y"] - 10, 22.0, "xy", 14.0, "Glutkrater der Glutfelder"),
        ("Glutkrater", 1330.0, 660.0, 13.0, "xy", 9.0, "Kleiner Glutkrater"),
        ("Turmruine", P["Ruinen von Kesselgrund"]["x"] + 40, P["Ruinen von Kesselgrund"]["y"] - 45, 14.0, "z", 7.0, "Turmruine von Kesselgrund"),
        ("Turmruine", P["Windkante"]["x"] + 10, P["Windkante"]["y"] - 30, 11.0, "z", 6.0, "Wachturm an der Windkante"),
        ("Turmruine", P["Schlackenhalden"]["x"] - 30, P["Schlackenhalden"]["y"] + 40, 12.0, "z", 6.0, "Turmstumpf der Schlackenhalden"),
        ("Mauerruine", P["Ruinen von Kesselgrund"]["x"] + 15, P["Ruinen von Kesselgrund"]["y"] - 60, 14.0, "xy", 7.0, "Mauer von Kesselgrund"),
        ("Mauerruine", P["Windkante"]["x"] - 20, P["Windkante"]["y"] - 10, 12.0, "xy", 6.0, "Mauer an der Windkante"),
        ("Mauerruine", 1110.0, 470.0, 13.0, "xy", 7.0, "Verschüttete Mauer der Glutfelder"),
        ("Mauerruine", 960.0, 2060.0, 12.0, "xy", 6.0, "Mauer am Obsidianbruch"),
        ("Riesengebeine", 965.0, 1755.0, 22.0, "xy", 12.0, "Gebeine des Gefallenen"),
        ("Riesengebeine", 1385.0, 780.0, 14.0, "xy", 8.0, "Gebeine in der Glut"),
        ("Brandeiche", 520.0, 905.0, 12.0, "z", 6.0, "Brandeiche am Teichpfad"),
        ("Brandeiche", 1480.0, 1010.0, 11.0, "z", 6.0, "Brandeiche am Pass"),
        ("Brandeiche", 1060.0, 1450.0, 12.0, "z", 6.0, "Brandeiche der Hänge"),
        ("Brandeiche", 1240.0, 300.0, 10.0, "z", 5.0, "Brandeiche der Glutfelder"),
    ]
    placed = []
    for name, x, y, size, axis, room, label in plan:
        spot = find_spot(x, y, room, road=room + 4.0, limit=0.35 if name != "Glutkrater" else 0.25)
        if spot is None:
            spot = find_spot(x, y, room * 0.7, road=room * 0.7 + 3.0, limit=0.55, search=110.0)
        if spot is None:
            log("kein Platz für " + label)
            continue
        sink = {"Glutkrater": 0.8, "Riesengebeine": 0.6, "Mauerruine": 0.5, "Turmruine": 0.6}.get(name, 0.3)
        actor = stand(mesh_of(name), spot[0], spot[1], size, "Wahrzeichen", label, axis=axis, sink=sink, room=room,
                      tilt=2.0 if name in ("Brandeiche", "Turmruine") else 0.0)
        if actor is None:
            continue
        placed.append((name, spot, size, actor))
        z = actor.get_actor_location().z
        if name == "Glutkrater":
            k = size / 22.0
            # a broad column: three chimneys over the crater floor, as the ash fill uses them (scale 2.5)
            for dx, dy in ((0.0, 0.0), (3.5, 2.0), (-3.0, 2.5)):
                niagara("/Game/NiagaraExamples/FX_Smoke/NS_Chimney_Smoke", spot[0] + dx * k, spot[1] + dy * k, z + 250 * k, 3.0 * k + 0.5,
                        "Wahrzeichen", label + " Rauch")
            niagara("/Game/Fire_Solution_FX/Smokes_Light/NS_Smoke_Whispy", spot[0] + 3 * k, spot[1] - 2 * k, z + 150 * k, 4.0 * k, "Wahrzeichen", label + " Schwaden")
            fire_light(spot[0], spot[1], z + 350 * k, 900.0 * k, 2600.0 * k, (255, 110, 40), 0.25, "Wahrzeichen", label + " Glut")
        if name == "Brandeiche":
            fire_light(spot[0], spot[1], z + 250, 60.0, 900.0, (255, 120, 50), 0.35, "Wahrzeichen", label + " Glimmen")
    return placed


def lanterns():
    mesh = mesh_of("Wegelaterne")
    camps = list(ORTE["camps"].values())
    n = 0
    for line in ROADS:
        walked = 0.0
        side = 1
        next_at = rng.uniform(10.0, 30.0)
        for a, b in zip(line, line[1:]):
            dx, dy = b["x"] - a["x"], b["y"] - a["y"]
            seg = math.hypot(dx, dy)
            if seg < 1e-3:
                continue
            while walked + seg >= next_at:
                t = (next_at - walked) / seg
                px, py = a["x"] + dx * t, a["y"] + dy * t
                nx, ny = -dy / seg * side, dx / seg * side
                x, y = px + nx * 4.2, py + ny * 4.2
                next_at += rng.uniform(48.0, 62.0)
                side = -side
                if not in_aschenmark(x, y) or any(math.hypot(x - c["x"], y - c["y"]) < 25.0 for c in camps):
                    continue
                if road_distance(x, y) < 2.5:
                    continue
                yaw = math.degrees(math.atan2(-ny, -nx))
                actor = stand(mesh, x, y, 2.7, "Wegelaternen", "Wegelaterne", yaw=yaw + rng.uniform(-15, 15), sink=0.15, tilt=1.5,
                              room=1.0)
                if actor is None:
                    continue
                z = actor.get_actor_location().z
                fire_light(x, y, z + 225, 18.0, 1300.0, (255, 150, 70), 0.18, "Wegelaternen", "Laternenlicht")
                n += 1
            walked += seg
    log("%d Wegelaternen" % n)


def burnt_groves():
    holz = {k: (mesh_of(k), asset(MASSE[k].get("mi", "")) if MASSE[k].get("mi") else None,
                asset(MASSE[k].get("kalt", "")) if MASSE[k].get("kalt") else None) for k in ("Brandbaum", "Brandstamm", "Totbaum")}
    # trees (size range m), weights per zone
    zone_w = {"Kesselgrund": 10, "Schlackenhänge": 14, "Glutfelder": 18, "Aschenpass": 10}
    groves = 0
    tries = 0
    while groves < sum(zone_w.values()) and tries < 3000:
        tries += 1
        x, y = rng.uniform(40, 1980), rng.uniform(40, 2480)
        zone = zone_of(x, y)
        if counts.get("grove_" + zone, 0) >= zone_w[zone]:
            continue
        if not free(x, y, road=14.0, room=12.0) or not flat_enough(x, y, 6.0, 0.5):
            continue
        counts["grove_" + zone] = counts.get("grove_" + zone, 0) + 1
        groves += 1
        TAKEN.append((x, y, 14.0))
        glow_share = 0.75 if zone == "Glutfelder" else 0.25
        for _ in range(rng.randint(3, 7)):
            a, d = rng.uniform(0, 2 * math.pi), rng.uniform(0, 13.0)
            px, py = x + math.cos(a) * d, y + math.sin(a) * d
            if road_distance(px, py) < 6.0 or not in_aschenmark(px, py):
                continue
            kind = rng.choices(["Brandbaum", "Totbaum", "Brandstamm"], [5, 3, 3])[0]
            mesh, hot, cold = holz[kind]
            height = {"Brandbaum": rng.uniform(7.0, 11.0), "Totbaum": rng.uniform(7.0, 10.5), "Brandstamm": rng.uniform(2.4, 4.0)}[kind]
            box = mesh.get_bounding_box()
            scale = height * M / (box.max.z - box.min.z)
            mat = hot if (hot is not None and rng.random() < glow_share) else cold
            add_instance(kind + ("_glut" if mat is hot else ""), mesh, [mat] if mat else [], px, py, scale, True, 0.0,
                         sink=0.25 / max(scale, 0.1), tilt=4.0)
            # the Grasnelke likes the shelter of a stump
            if rng.random() < 0.35:
                plants_at(px + rng.uniform(-2, 2), py + rng.uniform(-2, 2), "Grasnelke", rng.randint(2, 5), 2.0)
    log("%d Brandhaine" % groves)


PLANTS = {}


def plant_set():
    for name in ("Grasnelke", "Adlerfarn", "Schilf"):
        info = MASSE[name]
        meshes = [asset(v["mesh"]) for v in info["varianten"]]
        PLANTS[name] = (meshes, asset(info["mi"]))
    PLANTS["Adlerfarn_Gruen"] = (PLANTS["Adlerfarn"][0], tinted(MASSE["Adlerfarn"]["mi"], "MI_AM_Adlerfarn_Gruen", ton=(0.7, 0.85, 0.55)))


def plants_at(x, y, name, number, spread, scale=(0.9, 1.5)):
    meshes, mi = PLANTS[name]
    n = 0
    for _ in range(number):
        a, d = rng.uniform(0, 2 * math.pi), rng.uniform(0, spread) ** 0.8
        px, py = x + math.cos(a) * d, y + math.sin(a) * d
        if road_distance(px, py) < 2.2 or not in_aschenmark(px, py):
            continue
        m = rng.choice(meshes)
        cull = {"Grasnelke": 5000.0, "Adlerfarn": 9000.0, "Adlerfarn_Gruen": 9000.0, "Schilf": 9000.0}[name]
        if add_instance(name + m.get_name(), m, [mi], px, py, rng.uniform(*scale), False, cull, align=0.6):
            n += 1
    counts["Pflanzen " + name.split("_")[0]] = counts.get("Pflanzen " + name.split("_")[0], 0) + n


def life():
    P = ORTE["places"]
    # Grasnelke at ruins, places and camps (outside the trodden middle), along road edges
    for p in list(P.values()) + list(ORTE["camps"].values()):
        for _ in range(rng.randint(4, 8)):
            a, d = rng.uniform(0, 2 * math.pi), rng.uniform(20.0, 45.0)
            plants_at(p["x"] + math.cos(a) * d, p["y"] + math.sin(a) * d, "Grasnelke", rng.randint(4, 10), 3.0)
    for ax, ay, bx, by in SEGMENTS:
        if rng.random() < 0.35:
            t = rng.random()
            nx, ny = -(by - ay), bx - ax
            ln = max(math.hypot(nx, ny), 1e-3)
            off = rng.choice([-1, 1]) * rng.uniform(4.5, 8.0)
            plants_at(ax + (bx - ax) * t + nx / ln * off, ay + (by - ay) * t + ny / ln * off, "Grasnelke", rng.randint(3, 8), 2.5)
    # Adlerfarn: wetter Kesselgrund (around the pond and the fields), greener towards the Wurzelforst border
    teich = P["Teich"]
    for _ in range(26):
        a, d = rng.uniform(0, 2 * math.pi), rng.uniform(25.0, 120.0)
        x, y = teich["x"] + math.cos(a) * d, teich["y"] + math.sin(a) * d
        if free(x, y, road=5.0, reserved=False):
            plants_at(x, y, "Adlerfarn", rng.randint(5, 12), 6.0, scale=(0.9, 1.4))
    wf = BOXES.get("Wurzelforst")
    border = 0
    for _ in range(900):
        if border >= 45:
            break
        x, y = rng.uniform(40, 2000), rng.uniform(40, 2500)
        if wf is None or not free(x, y, road=5.0):
            continue
        # distance to the forest box in metres
        dx = max(wf[0] - x, 0.0, x - wf[2])
        dy = max(wf[1] - y, 0.0, y - wf[3])
        dist = math.hypot(dx, dy)
        if dist > 90.0:
            continue
        border += 1
        name = "Adlerfarn_Gruen" if dist < 45.0 else "Adlerfarn"
        plants_at(x, y, name, rng.randint(6, 14), 7.0, scale=(1.0, 1.6))
    # Schilf at the hot spring and the water sources
    for w in ORTE["sources"]["Wasser"]:
        for _ in range(5):
            a, d = rng.uniform(0, 2 * math.pi), rng.uniform(6.0, 14.0)
            plants_at(w["x"] + math.cos(a) * d, w["y"] + math.sin(a) * d, "Schilf", rng.randint(4, 9), 3.0, scale=(1.0, 1.8))


def stone_paths():
    mesh = mesh_of("Felspfad")
    n = 0
    for line in ROADS:
        for a, b in zip(line, line[1:]):
            if rng.random() > 0.3:
                continue
            dx, dy = b["x"] - a["x"], b["y"] - a["y"]
            seg = math.hypot(dx, dy)
            if seg < 1.0:
                continue
            yaw = math.degrees(math.atan2(dy, dx))
            for k in range(int(seg // 3.2)):
                t = (k + 0.5) * 3.2 / seg
                x, y = a["x"] + dx * t + rng.uniform(-0.6, 0.6), a["y"] + dy * t + rng.uniform(-0.6, 0.6)
                if not in_aschenmark(x, y):
                    continue
                if add_instance("Felspfad", mesh, [], x, y, rng.uniform(0.9, 1.15), False, 7000.0, align=1.0, sink=0.04,
                                yaw=yaw + rng.uniform(-8, 8) + rng.choice([0, 180])):
                    n += 1
    counts["Felspfad"] = n


def replace_placeholders(every):
    """The blockout shapes that are still seen in the Aschenmark: hidden, a model in their place"""
    zelt = asset(BAUTEN + "/SM_AM_Zelt")
    banner = asset(BAUTEN + "/SM_AM_Banner")
    huette = asset(BAUTEN + "/SM_AM_Huette")
    turm = mesh_of("Turmruine")
    jobs = {
        "MI_Blockout_Tent": (zelt, "z", 1.0),
        "MI_Blockout_Order": None,
        "MI_Blockout_Stone": (turm, "z", 1.0),
        "MI_Blockout_Guild": (turm, "z", 1.0),
        "MI_Blockout_Wall": (huette, "xy", 1.0),
    }
    done = 0
    todo = []
    for actor in every:
        if not isinstance(actor, unreal.StaticMeshActor) or unreal.Name(TAG) in actor.tags:
            continue
        smc = actor.static_mesh_component
        m = smc.static_mesh
        if m is None or not m.get_path_name().startswith("/Engine/BasicShapes"):
            continue
        mine = unreal.Name(REPLACED_TAG) in actor.tags   # hidden by an earlier run of this script: place its model again
        # the very first run (10.12.2026, 23:41) hid them without the mark
        mine = mine or (unreal.Name(HIDDEN_TAG) in actor.tags and str(actor.get_folder_path()) in FIRST_RUN)
        if not mine and (not smc.get_editor_property("visible") or actor.is_hidden_ed()):
            continue
        mats = smc.get_materials()
        mat = mats[0].get_name() if mats and mats[0] else ""
        loc = actor.get_actor_location()
        if not in_aschenmark(loc.x / M, loc.y / M) or mat not in jobs:
            continue
        label = actor.get_actor_label()
        if "Feuer" in label:
            # fire pits stay as they are, their fire belongs to them (a run on 10.12. had hidden one: shown again)
            if mine and unreal.Name(REPLACED_TAG) in actor.tags:
                actor.set_actor_hidden_in_game(False)
                actor.set_actor_enable_collision(True)
                smc.set_editor_property("visible", True)
                actor.set_editor_property("tags", [t for t in actor.tags if str(t) not in (HIDDEN_TAG, REPLACED_TAG)])
            continue
        s = smc.get_world_scale()
        size = (s.x * M, s.y * M, s.z * M)
        if mat == "MI_Blockout_Order":
            job = (banner, "z", 1.0) if label.startswith("Banner") else (zelt, "z", 1.0)
        else:
            job = jobs[mat]
        target, axis, _ = job
        if label == "Lagerhaus Dach":
            target = None   # the hut has its own roof
        if label == "Schrein Saeule":
            target = None   # the small tower ruin stands for base and pillar together
        actor.set_actor_hidden_in_game(True)
        actor.set_actor_enable_collision(False)
        smc.set_editor_property("visible", False)
        tags = list(actor.tags)
        for t in (HIDDEN_TAG, REPLACED_TAG):
            if unreal.Name(t) not in tags:
                tags.append(unreal.Name(t))
        actor.set_editor_property("tags", tags)
        done += 1
        if target is not None:
            todo.append((actor, label, loc, size, target, axis))
    # placed only now: the trace for the ground must not stop at a placeholder roof that is still solid
    for actor, label, loc, size, target, axis in todo:
        x, y = loc.x / M, loc.y / M
        if label == "Schrein":
            height = 4.2
        elif label == "Sondierschacht der Gilde":
            height = 6.5
        elif axis == "z":
            height = size[2] / M * (1.15 if "Zelt" in label else 1.0)
        else:
            height = max(size[0], size[1]) / M
        # a placeholder that stands far above today's ground (the pond after the v9 terrain) keeps its own height
        bottom = loc.z - size[2] * 0.5
        g = ground(x, y)
        base = bottom if (g is not None and bottom - g > 500.0) else None
        made = stand(target, x, y, height, "Platzhalter-Ersatz", label, axis=axis, yaw=actor.get_actor_rotation().yaw, sink=0.2,
                     room=0.0, base_z=base)
        log("Ersatz %s (%s, %.1f m) -> %s" % (label, target.get_name(), height, "ok" if made else "kein Boden"))
    log("%d Platzhalter versteckt und ersetzt" % done)


def main():
    if not levels.load_level(WELT):
        log("kann L_Vael nicht öffnen")
        return
    WORLD[0] = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    every = editor.get_all_level_actors()
    old = [a for a in every if unreal.Name(TAG) in a.tags]
    for a in old:
        editor.destroy_actor(a)
    every = editor.get_all_level_actors()
    for a in every:
        if isinstance(a, unreal.VaelRegion):
            o, e = a.get_actor_bounds(False)
            BOXES[str(a.get_editor_property("region_name"))] = ((o.x - e.x) / M, (o.y - e.y) / M, (o.x + e.x) / M, (o.y + e.y) / M)
    log("alt entfernt: %d, Regionen: %s" % (len(old), sorted(BOXES)))
    plant_set()
    replace_placeholders(every)
    landmarks()
    lanterns()
    burnt_groves()
    life()
    stone_paths()
    flush_cells()
    unreal.EditorLoadingAndSavingUtils.save_map(WORLD[0], WELT)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    for k, v in sorted(counts.items()):
        log("%s: %d" % (k, v))


main()
