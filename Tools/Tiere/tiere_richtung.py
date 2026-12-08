"""Which way does each NPC animal model look in Unreal? (08.12.2026) All Tripo animals in a grid at yaw 0 in L_Urbaum
(far off the refuge, nothing saved), one editor picture straight from above: up in the picture is +X, right is +Y.
Rows of 8 in name order, first row at the top.
  UnrealEditor.exe Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Tiere/tiere_richtung.py" -unattended
Picture: C:/Projekte/Vael/Docs/Bilder/Tiere/Richtung.png
"""
import json
import os
import time

import unreal

MASSE = "C:/Projekte/Vael/Scripts/Data/Tiere/tiere_masse.json"
AUS = "C:/Projekte/Vael/Docs/Bilder/Tiere"
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
os.makedirs(AUS, exist_ok=True)
level.load_level("/Game/Vael/Maps/Refugium/L_Urbaum")
masse = json.load(open(MASSE, encoding="utf-8"))
X0, Y0, Z0 = 20000.0, 0.0, 30000.0
floor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(X0 - 1600, Y0, Z0 - 5), unreal.Rotator(0, 0, 0))
floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane.Plane"))
floor.set_actor_scale3d(unreal.Vector(60, 60, 1))
light = actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(X0, Y0, Z0 + 2500), unreal.Rotator(roll=0.0, pitch=-60.0, yaw=30.0))
light.light_component.set_intensity(12.0)
COLS = 8
for i, name in enumerate(sorted(masse)):
    m = masse[name]
    row, col = divmod(i, COLS)
    x = X0 - row * 330.0
    y = Y0 + (col - (COLS - 1) / 2.0) * 330.0
    a = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, Z0 - m["min"][2] * 1.5), unreal.Rotator(0, 0, 0))
    a.static_mesh_component.set_static_mesh(unreal.load_asset(m["mesh"]))
    a.set_actor_scale3d(unreal.Vector(1.5, 1.5, 1.5))
    t = actors.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(x + 120, y, Z0 + 5), unreal.Rotator(roll=0.0, pitch=90.0, yaw=180.0))
    t.text_render.set_text(name)
    t.text_render.set_world_size(28.0)
    t.text_render.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
    t.text_render.set_text_render_color(unreal.Color(255, 255, 0, 255))
cam_at = unreal.Vector(X0 - 660, Y0, Z0 + 2600)
cam = actors.spawn_actor_from_class(unreal.CameraActor, cam_at, unreal.Rotator(roll=0.0, pitch=-89.9, yaw=0.0))
cam.camera_component.set_editor_property("constrain_aspect_ratio", False)
cam.camera_component.set_editor_property("field_of_view", 60.0)
state = {"t": time.time(), "done": False}


def tick(delta):
    if time.time() - state["t"] < 35.0:
        return
    if not state["done"]:
        state["done"] = True
        state["t"] = time.time() - 25.0
        unreal.AutomationLibrary.take_high_res_screenshot(2400, 1350, AUS + "/Richtung.png", cam)
        return
    unreal.unregister_slate_post_tick_callback(handle)
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(tick)
