"""08.12.2026: the NPC animals of Wurzelforst, Aschenmark and Sturmzinnen (Tripo models of 08.12., imported by
Scripts/ImportNpcTiere.py) as AVaelWildlife groups: each group one kind round a home, walking, grazing and fleeing,
or circling in the air, or drifting. No skeleton yet, the code moves the static meshes.

  Wurzelforst -> L_Vael (places in cm of the old blockout L_Wurzelforst_Blockout, turned into the world as
                 PortWurzelforstToWelt.py did, on the ground; the blockout is gone since 09.12.2026)
  Aschenmark, Sturmzinnen -> L_Vael (world metres of AM_Orte.json / SZ_Orte.json)

Everything is tagged VaelNpcTiere (Outliner folder <Region>/NPC-Tiere); a new run replaces only that.
Which way each Tripo model looks was read from its Blender previews (02_tripo/<Name>_Vorschau.jpg: the view that
shows the face): Blender -Y -> front_yaw 180, +Y -> 0, +X -> 90, -X -> -90 (Unreal X = Blender Y, Unreal Y = -Blender X).
Sturmlumme is still missing (Boris decides standing redraw or flight model). Funkenmuecken and Schneeglimmer drift as
small swarms.
    UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=Scripts/PlaceNpcTiere.py -unattended -nosplash
"""
import json
import os

import unreal

MASSE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Data", "Tiere", "tiere_masse.json")
TAG = "VaelNpcTiere"
WELT = "/Game/Vael/Maps/L_Vael"
M = 100.0
editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
G, C, F, H = "GROUND", "CRAWL", "FLIGHT", "HOVER"

# which way the face looks (see above)
FRONT = {"-Y": 180.0, "+Y": 0.0, "+X": 90.0, "-X": -90.0}
# the Eisenschlund models came straight from Tripo as FBX (11.12.2026): the importer only mirrors Blender Y, so
# Blender -Y lies at Unreal +Y (FrontYaw -90) and Blender +X stays +X (FrontYaw 0)
FRONT_FBX = {"-Y": -90.0, "+Y": 90.0, "+X": 0.0, "-X": 180.0}
DIREKT_FBX = {"Erzbock", "Schlackeneidechse", "Rostkroete", "Haldenschliefer", "Schachtratte", "Glimmerspinne",
              "Schmelzhuhn", "Funkenschmaetzer", "Kanarienfink", "Stollenflatter", "Kernerzfalter"}


def front_yaw(name):
    return (FRONT_FBX if name in DIREKT_FBX else FRONT)[BLICK[name]]
BLICK = {
    "Aschenbock": "-Y", "Aschenhase": "-Y", "Blitzschwalbe": "+X", "Bluetenkitz": "+Y", "Bluetenreh": "-Y",
    "Brandungsrobbe": "+X", "Farnhase": "-Y", "Feldschaf": "-Y", "Firnochse": "-Y", "Flechtenkauz_Flug": "+X",
    "Flechtenkauz": "+X", "Foliantenratte": "+X", "Funkenfink_Flug": "+X", "Funkenmuecken": "+X", "Gewitterqualle": "+X",
    "Glockeneule_Flug": "+X", "Glutmotte": "-X", "Gratsegler": "+X", "Kerzenschnecke": "+Y", "Kiefernhaeher": "+X",
    "Kohlenechse": "-Y", "Moosgeweihhirsch": "-Y", "Nebelreiher_Flug": "+X", "Nebelreiher": "-Y", "Pfeifmurmel": "+X",
    "Raureifhuhn": "+X", "Russkraehe_Flug": "+X", "Schlackenkaefer": "-Y", "Schneeglimmer": "+X", "Silberhoernchen": "-Y",
    "Speiertaube": "+X", "Spiralschnecke": "-Y", "Strohmaus": "+X", "Tauschnaepper_Flug": "+X", "Tauschnaepper": "+Y",
    "Zinnenflatter": "+X", "Zunderigel": "+Y",
    # Eisenschlund (11.12.2026, read off Blender top and front views; the Kernerzfalter is laid flat at import)
    "Erzbock": "-Y", "Schlackeneidechse": "-Y", "Rostkroete": "-Y", "Haldenschliefer": "-Y", "Schachtratte": "-Y",
    "Glimmerspinne": "-Y", "Schmelzhuhn": "+X", "Funkenschmaetzer": "-Y", "Kanarienfink": "-Y", "Stollenflatter": "-Y",
    "Kernerzfalter": "+Y",
}

# kind: move, size cm, count, radius cm, speed, flee distance, flee speed, bob cm, steps/s, heights cm (fliers), graze s
ART = {
    # Wurzelforst
    "Moosgeweihhirsch": dict(move=G, size=250, count=1, radius=3000, speed=110, flee=1500, flee_speed=650, bob=3, step=1.6),
    "Bluetenreh": dict(move=G, size=160, count=2, radius=2200, speed=100, flee=1300, flee_speed=700, bob=3, step=1.9),
    "Bluetenkitz": dict(move=G, size=100, count=1, radius=1200, speed=100, flee=1300, flee_speed=600, bob=4, step=2.4),
    "Farnhase": dict(move=G, size=55, count=2, radius=1500, speed=90, flee=800, flee_speed=600, bob=14, step=2.5),
    "Spiralschnecke": dict(move=C, size=35, count=3, radius=300, speed=5, flee=0, flee_speed=5, bob=0, step=0, graze=(8, 25)),
    "Zunderigel": dict(move=G, size=45, count=2, radius=700, speed=35, flee=350, flee_speed=110, bob=1.5, step=4),
    "Silberhoernchen": dict(move=G, size=45, count=2, radius=900, speed=170, flee=800, flee_speed=700, bob=8, step=3, graze=(2, 6)),
    "Tauschnaepper": dict(move=G, size=18, count=3, radius=500, speed=60, flee=500, flee_speed=300, bob=4, step=4, graze=(1, 4)),
    "Nebelreiher": dict(move=G, size=130, count=1, radius=900, speed=35, flee=1300, flee_speed=160, bob=1.5, step=1.0, graze=(8, 20)),
    "Flechtenkauz_Flug": dict(move=F, size=110, count=1, radius=2500, speed=600, heights=(1500, 2600), bob=8, step=1.2),
    "Tauschnaepper_Flug": dict(move=F, size=30, count=4, radius=900, speed=500, heights=(400, 900), bob=6, step=6),
    "Nebelreiher_Flug": dict(move=F, size=180, count=1, radius=4000, speed=550, heights=(1200, 2200), bob=10, step=0.9),
    # Aschenmark
    "Aschenhase": dict(move=G, size=55, count=2, radius=1500, speed=90, flee=800, flee_speed=620, bob=14, step=2.5),
    "Kohlenechse": dict(move=G, size=60, count=2, radius=900, speed=150, flee=600, flee_speed=500, bob=0.5, step=5, graze=(3, 12)),
    "Feldschaf": dict(move=G, size=130, count=5, radius=1400, speed=45, flee=500, flee_speed=250, bob=2, step=1.6, graze=(6, 18)),
    "Aschenbock": dict(move=G, size=150, count=2, radius=1800, speed=80, flee=1100, flee_speed=520, bob=3, step=1.8),
    "Strohmaus": dict(move=G, size=15, count=3, radius=500, speed=120, flee=400, flee_speed=320, bob=2, step=6, graze=(1, 5)),
    "Kerzenschnecke": dict(move=C, size=30, count=3, radius=300, speed=4, flee=0, flee_speed=4, bob=0, step=0, graze=(8, 25)),
    "Glutmotte": dict(move=F, size=25, count=5, radius=400, speed=250, heights=(100, 350), bob=6, step=5),
    "Schlackenkaefer": dict(move=G, size=40, count=1, radius=900, speed=25, flee=0, flee_speed=25, bob=0.5, step=3, graze=(2, 6),
                            companion="Schlackenkugel", companion_size=45),
    "Russkraehe_Flug": dict(move=F, size=100, count=4, radius=2500, speed=650, heights=(1500, 3000), bob=8, step=1.8),
    "Funkenfink_Flug": dict(move=F, size=28, count=5, radius=800, speed=520, heights=(300, 800), bob=6, step=6),
    "Glockeneule_Flug": dict(move=F, size=110, count=1, radius=3000, speed=550, heights=(2000, 3000), bob=8, step=1.2),
    # Sturmzinnen
    "Firnochse": dict(move=G, size=280, count=3, radius=2500, speed=60, flee=900, flee_speed=400, bob=2.5, step=1.3, graze=(6, 18)),
    "Pfeifmurmel": dict(move=G, size=50, count=3, radius=800, speed=80, flee=900, flee_speed=400, bob=5, step=4, graze=(3, 10)),
    "Raureifhuhn": dict(move=F, size=60, count=4, radius=700, speed=450, heights=(200, 600), bob=6, step=4),
    "Gratsegler": dict(move=F, size=300, count=2, radius=5000, speed=750, heights=(3000, 6000), bob=4, step=0.4),
    "Brandungsrobbe": dict(move=G, size=180, count=3, radius=900, speed=40, flee=900, flee_speed=200, bob=6, step=1.2, graze=(8, 25)),
    "Gewitterqualle": dict(move=H, size=120, count=3, radius=1500, speed=40, heights=(300, 900), bob=30, step=0.3),
    "Kiefernhaeher": dict(move=F, size=55, count=3, radius=1200, speed=480, heights=(600, 1500), bob=6, step=3),
    "Blitzschwalbe": dict(move=F, size=40, count=6, radius=1500, speed=900, heights=(800, 2000), bob=5, step=5),
    "Zinnenflatter": dict(move=F, size=50, count=5, radius=900, speed=500, heights=(500, 1500), bob=10, step=6),
    "Foliantenratte": dict(move=G, size=35, count=3, radius=700, speed=150, flee=600, flee_speed=450, bob=2, step=5, graze=(2, 6)),
    "Speiertaube": dict(move=F, size=60, count=6, radius=1200, speed=550, heights=(1500, 2500), bob=6, step=3),
    "Funkenmuecken": dict(move=H, size=12, count=12, radius=400, speed=120, heights=(100, 400), bob=8, step=2),
    "Schneeglimmer": dict(move=H, size=15, count=10, radius=500, speed=60, heights=(100, 400), bob=10, step=0.8),
    # Eisenschlund (11.12.2026, Tripo models of 11.12., only spread by FillNpcTiere.py)
    "Erzbock": dict(move=G, size=170, count=3, radius=2200, speed=90, flee=1200, flee_speed=650, bob=3, step=1.8, graze=(5, 15)),
    "Schlackeneidechse": dict(move=G, size=75, count=2, radius=900, speed=160, flee=600, flee_speed=520, bob=0.5, step=5, graze=(3, 12)),
    "Rostkroete": dict(move=G, size=32, count=2, radius=400, speed=60, flee=400, flee_speed=220, bob=12, step=1.5, graze=(6, 20)),
    "Haldenschliefer": dict(move=G, size=55, count=4, radius=700, speed=80, flee=700, flee_speed=450, bob=3, step=4, graze=(4, 12)),
    "Schachtratte": dict(move=G, size=32, count=3, radius=600, speed=150, flee=500, flee_speed=450, bob=2, step=6, graze=(2, 6)),
    "Glimmerspinne": dict(move=G, size=28, count=2, radius=350, speed=70, flee=300, flee_speed=260, bob=0.3, step=8, graze=(3, 10)),
    "Schmelzhuhn": dict(move=G, size=60, count=4, radius=700, speed=50, flee=500, flee_speed=300, bob=3, step=3, graze=(2, 8)),
    "Funkenschmaetzer": dict(move=F, size=30, count=4, radius=900, speed=500, heights=(300, 900), bob=6, step=6),
    "Kanarienfink": dict(move=F, size=22, count=5, radius=700, speed=450, heights=(200, 700), bob=6, step=7),
    "Stollenflatter": dict(move=F, size=45, count=5, radius=900, speed=520, heights=(400, 1200), bob=10, step=6),
    "Kernerzfalter": dict(move=F, size=20, count=5, radius=400, speed=200, heights=(100, 350), bob=8, step=5),
}

# Wurzelforst: kit world cm (creature spots of WF_Kreaturen.json, the ground of the blockout)
HAIN = [(-93400, -77200, 908), (-110800, -85200, 876), (-116200, -60400, 792), (-83200, -88600, 794), (-97000, -97200, 806)]
SAUM = [(-83400, 7200, 495), (-70200, 26200, 511), (-113000, 16000, 502), (-44800, 27400, 479), (-100000, 7400, 491), (-58400, 6000, 491)]
MOOR = [(-78600, -20200, 42), (-86600, -34400, 52), (-97000, -21600, 42), (-69200, -40800, 53)]
KAMM = [(-69200, -116800, 2588), (-79800, -130400, 3262), (-92800, -121600, 2766)]
WURZELFORST = [
    ("Moosgeweihhirsch", [HAIN[0], SAUM[2], HAIN[4]]),
    ("Bluetenreh", [HAIN[1], SAUM[0]]),
    ("Bluetenkitz", [(HAIN[1][0] + 400, HAIN[1][1] + 300, HAIN[1][2]), (SAUM[0][0] + 400, SAUM[0][1] - 300, SAUM[0][2])]),
    ("Farnhase", [SAUM[1], SAUM[3], HAIN[2], KAMM[0]]),
    ("Spiralschnecke", [HAIN[3], SAUM[4], MOOR[3]]),
    ("Zunderigel", [HAIN[2], SAUM[5], KAMM[2]]),
    ("Silberhoernchen", [HAIN[0], HAIN[3], SAUM[1], SAUM[4]]),
    ("Tauschnaepper", [HAIN[4], SAUM[3]]),
    ("Nebelreiher", [MOOR[0], MOOR[1], MOOR[2]]),
    ("Flechtenkauz_Flug", [HAIN[1], KAMM[1]]),
    ("Tauschnaepper_Flug", [HAIN[2], SAUM[2], SAUM[5]]),
    ("Nebelreiher_Flug", [MOOR[2], MOOR[3]]),
]


def am(name, dx=0.0, dy=0.0):
    p = AM["places"].get(name) or AM["zones"].get(name) or AM["camps"].get(name)
    return (p["x"] + dx, p["y"] + dy, p["z"])


def sz(name, dx=0.0, dy=0.0):
    p = SZ["orte"].get(name) or SZ["lager"].get(name)
    return (p["x"] + dx, p["y"] + dy, p["z"])


def ascheplaetze():
    cl = [(c["x"], c["y"], c["z"]) for c in AM["clearings"]]
    fire = [(c["x"] + 25.0, c["y"] + 20.0, c["z"]) for c in AM["sources"]["Feuer"]]
    return [
        ("Aschenhase", [cl[2], cl[6], cl[10], am("Glutfelder", 60, -40)]),
        ("Kohlenechse", [cl[3], cl[4], am("Schlackenhalden", 40, 30), am("Obsidianbruch", -40, 20)]),
        ("Feldschaf", [am("Ascheäcker", 60, 40), (cl[1][0] + 40, cl[1][1] - 60, cl[1][2])]),
        ("Aschenbock", [cl[11], cl[12], am("Windkante", -50, 30)]),
        ("Strohmaus", [am("Ascheäcker", 20, -30), am("Gildenspeicher", 30, 30), cl[0]]),
        ("Kerzenschnecke", [am("Ruinen von Kesselgrund", 25, -20), am("Kathedrale des Ordens", 40, 30), am("Teich", 20, 25)]),
        ("Glutmotte", fire[:4]),
        ("Schlackenkaefer", [am("Schlackenhalden", -30, 40), cl[8], cl[9]]),
        ("Russkraehe_Flug", [am("Ascheäcker"), am("Ruinen von Kesselgrund"), am("Schlackenhalden")]),
        ("Funkenfink_Flug", [cl[5], am("Glutfelder"), am("Teich", 30, 0)]),
        ("Glockeneule_Flug", [am("Kathedrale des Ordens"), am("Gildenspeicher")]),
    ]


def sturmplaetze():
    ufer = [(p["x"], p["y"], p["z"]) for ring in SZ["kueste"] for p in ring]
    land = [p for p in ufer if p[2] > 8.0]
    meer = [p for p in ufer if p[2] < -10.0]
    return [
        ("Firnochse", [sz("Wetterwarte", 80, -60), sz("Lückenwacht", 60, 90), sz("Frostspat-Bruch", -50, 60)]),
        ("Pfeifmurmel", [sz("Zahnreihe", 30, 40), sz("Kliffhütte", -40, 50), sz("Hornbiwak", 50, -40), sz("Gipfel", -30, 20)]),
        ("Raureifhuhn", [sz("Zahnreihe", -50, -30), sz("Hornbiwak", -40, 40), sz("Zum Nackenstieg", 40, -40)]),
        ("Gratsegler", [sz("Gipfel"), sz("Zahnreihe")]),
        ("Brandungsrobbe", [land[i * len(land) // 5] for i in range(1, 5)]),
        ("Gewitterqualle", [meer[i * len(meer) // 4] for i in range(1, 4)]),
        ("Kiefernhaeher", [sz("Lückenwacht", -50, -50), sz("Wetterwarte", -60, 50), sz("Ordenswache", 50, 50)]),
        ("Blitzschwalbe", [sz("Blitzfeld"), sz("Wetterwarte")]),
        ("Zinnenflatter", [sz("Archiv im Fels"), sz("Sturmglocken"), sz("Doppeluhu-Horste")]),
        ("Foliantenratte", [sz("Archiv im Fels", 15, 15), sz("Akademie am Auge", -30, 30)]),
        ("Speiertaube", [sz("Akademie am Auge"), sz("Sturmglocken"), sz("Ordenswache")]),
        ("Funkenmuecken", [sz("Blitzfeld", 20, 20), sz("Blitzfeld", -30, -10)]),
        ("Schneeglimmer", [sz("Horngletscher", 20, 0), sz("Eisfeld", -20, 20), sz("Gipfel", 10, -20)]),
    ]


def log(text):
    unreal.log_warning("[NpcTiere] " + text)


def spawn(name, at, region, number, masse):
    a = ART[name]
    mesh = unreal.load_asset(masse[name]["mesh"])
    actor = editor.spawn_actor_from_class(unreal.VaelWildlife, unreal.Vector(*at), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
    actor.set_editor_property("animal_mesh", mesh)
    actor.set_editor_property("move", getattr(unreal.VaelWildlifeMove, a["move"]))
    actor.set_editor_property("size", float(a["size"]))
    actor.set_editor_property("count", int(a["count"]))
    actor.set_editor_property("radius", float(a["radius"]))
    actor.set_editor_property("speed", float(a["speed"]))
    actor.set_editor_property("flee_distance", float(a.get("flee", 0.0)))
    actor.set_editor_property("flee_speed", float(a.get("flee_speed", a["speed"])))
    actor.set_editor_property("bob", float(a["bob"]))
    actor.set_editor_property("step_rate", float(a["step"]))
    if "heights" in a:
        actor.set_editor_property("heights", unreal.Vector2D(*[float(v) for v in a["heights"]]))
    if "graze" in a:
        actor.set_editor_property("graze_time", unreal.Vector2D(*[float(v) for v in a["graze"]]))
    if "companion" in a:
        actor.set_editor_property("companion_mesh", unreal.load_asset(masse[a["companion"]]["mesh"]))
        actor.set_editor_property("companion_size", float(a["companion_size"]))
    actor.set_editor_property("front_yaw", front_yaw(name))
    actor.set_actor_label("Tier_{}_{}".format(name, number))
    actor.set_folder_path("{}/NPC-Tiere".format(region))
    actor.set_editor_property("tags", [unreal.Name(TAG)])
    return actor


def clear():
    old = [a for a in editor.get_all_level_actors() if unreal.Name(TAG) in a.get_editor_property("tags")]
    for actor in old:
        editor.destroy_actor(actor)
    return len(old)


def main():
    masse = json.load(open(MASSE, encoding="utf-8"))
    # all regions into the open world
    if not levels.load_level(WELT):
        log("NOTE konnte " + WELT + " nicht öffnen")
        return
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    try:
        descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
        unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    except Exception as error:  # noqa: BLE001
        log("NOTE konnte nicht alle Actors laden: {}".format(error))
    removed = clear()
    counts = {"Wurzelforst": 0}
    for name, spots in WURZELFORST:
        for i, (bx, by, bz) in enumerate(spots):
            # the blockout turned into the world (PortWurzelforstToWelt.to_world), then down onto the ground
            x, y = 250000.0 - by, bx + 175100.0
            hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, bz + 300.0), unreal.Vector(x, y, bz - 3000.0),
                                                         unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
            z = hit.to_tuple()[4].z if hit is not None else bz
            spawn(name, (x, y, z + 50.0), "Wurzelforst", i + 1, masse)
            counts["Wurzelforst"] += 1
    for region, plan in (("Aschenmark", ascheplaetze()), ("Sturmzinnen", sturmplaetze())):
        counts[region] = 0
        for name, spots in plan:
            for i, (x, y, z) in enumerate(spots):
                spawn(name, (x * M, y * M, (max(z, 0.0) + 0.5) * M), region, i + 1, masse)
                counts[region] += 1
    unreal.EditorLoadingAndSavingUtils.save_map(world, WELT)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("Welt: {} ({} alte entfernt)".format(counts, removed))


AM = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "Data", "Welt", "AM_Orte.json"), encoding="utf-8"))
SZ = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "Data", "Welt", "SZ_Orte.json"), encoding="utf-8"))
# FillNpcTiere.py only borrows ART, BLICK and spawn()
if os.environ.get("VAEL_TIERE_NUR_LADEN") != "1":
    main()
