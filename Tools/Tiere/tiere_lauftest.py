"""Runtime check of AVaelWildlife (08.12.2026): a few groups on the open ground of L_Urbaum, Simulate, two pictures of
the running game a few seconds apart (nothing is saved).
  UnrealEditor.exe Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Tiere/tiere_lauftest.py" -unattended
Pictures: C:/Projekte/Vael/Docs/Bilder/Tiere/Lauf_<n>.png
"""
import json
import math
import time

import unreal

AUS = "C:/Projekte/Vael/Docs/Bilder/Tiere"
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
masse = json.load(open("C:/Projekte/Vael/Scripts/Data/Tiere/tiere_masse.json", encoding="utf-8"))
level.load_level("/Game/Vael/Maps/Refugium/L_Urbaum")
MID = unreal.Vector(math.cos(math.radians(110)) * 3300, math.sin(math.radians(110)) * 3300, 0)
TESTS = [  # name, move, size, count, front_yaw, offset
    ("Moosgeweihhirsch", "GROUND", 250, 1, 180.0, (0, 0)),
    ("Aschenbock", "GROUND", 150, 2, 180.0, (500, 300)),
    ("Farnhase", "GROUND", 55, 2, 180.0, (-400, 300)),
    ("Bluetenkitz", "GROUND", 100, 1, 0.0, (300, -400)),
    ("Pfeifmurmel", "GROUND", 50, 2, 90.0, (-300, -300)),
    ("Speiertaube", "FLIGHT", 60, 3, 90.0, (0, 0)),
    ("Gewitterqualle", "HOVER", 120, 2, 90.0, (0, 0)),
    ("Schlackenkaefer", "GROUND", 40, 1, 180.0, (200, 600)),
]
for name, move, size, count, front, (dx, dy) in TESTS:
    a = actors.spawn_actor_from_class(unreal.VaelWildlife, MID + unreal.Vector(dx, dy, 100), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
    a.set_editor_property("animal_mesh", unreal.load_asset(masse[name]["mesh"]))
    a.set_editor_property("move", getattr(unreal.VaelWildlifeMove, move))
    a.set_editor_property("size", float(size))
    a.set_editor_property("count", count)
    a.set_editor_property("radius", 900.0)
    a.set_editor_property("speed", 120.0 if move != "FLIGHT" else 500.0)
    a.set_editor_property("front_yaw", front)
    a.set_editor_property("flee_distance", 0.0)
    a.set_editor_property("graze_time", unreal.Vector2D(0.5, 1.5))
    if move == "FLIGHT":
        a.set_editor_property("heights", unreal.Vector2D(400.0, 700.0))
    if move == "HOVER":
        a.set_editor_property("heights", unreal.Vector2D(300.0, 500.0))
        a.set_editor_property("bob", 25.0)
        a.set_editor_property("step_rate", 0.3)
    if name == "Schlackenkaefer":
        a.set_editor_property("companion_mesh", unreal.load_asset(masse["Schlackenkugel"]["mesh"]))
        a.set_editor_property("companion_size", 45.0)
cam_at = MID + unreal.Vector(-1700, -1100, 900)
cam = actors.spawn_actor_from_class(unreal.CameraActor, cam_at, unreal.MathLibrary.find_look_at_rotation(cam_at, MID + unreal.Vector(0, 0, 100)))
cam.camera_component.set_editor_property("constrain_aspect_ratio", False)
ues.set_level_viewport_camera_info(cam_at, unreal.MathLibrary.find_look_at_rotation(cam_at, MID))
state = {"t": time.time(), "phase": 0, "next": 20.0}


def tick(delta):
    now = time.time() - state["t"]
    if now < state["next"]:
        return
    p = state["phase"]
    state["phase"] += 1
    if p == 0:
        state["next"] = now + 60.0
        level.editor_play_simulate()
    elif p in (1, 2, 3):
        state["next"] = now + 6.0
        welt = ues.get_game_world()
        pie_cam = None
        for c in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.CameraActor):
            pie_cam = c
        unreal.AutomationLibrary.take_high_res_screenshot(1600, 900, "%s/Lauf_%d.png" % (AUS, p), pie_cam)
        unreal.log("[Vael] Lauf %d" % p)
    else:
        unreal.unregister_slate_post_tick_callback(handle)
        level.editor_request_end_play()
        unreal.SystemLibrary.quit_editor()


def safe(delta):
    try:
        tick(delta)
    except Exception as e:  # noqa: BLE001
        unreal.log_error("[Vael] Lauftest: %s" % e)
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(safe)
