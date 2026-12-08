"""Pictures of the refugium L_Urbaum straight from the editor world (08.12.2026, after the Tripo models went in).
  UnrealEditor.exe Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Refugium/urbaum_bilder.py" -unattended
Simulate ran at about one frame a second here and its shots never landed, so this takes the editor view with
a camera actor per picture (the inner walls the refuge view hides in play are all visible). Nothing is saved.
Pictures: C:/Projekte/Vael/Docs/Bilder/Refugium/Tripo_<n>.png
"""
import math
import os
import time

import unreal

MAP = "/Game/Vael/Maps/Refugium/L_Urbaum"
AUS = "C:/Projekte/Vael/Docs/Bilder/Refugium"
WARTEN = 40.0
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def polar(a, r, z):
    return unreal.Vector(math.cos(math.radians(a)) * r, math.sin(math.radians(a)) * r, z)


# (camera, target)
ANSICHTEN = [
    (polar(225.0, 4300.0, 3000.0), polar(225.0, 600.0, 700.0)),     # overview from the camera side
    (polar(195.0, 3300.0, 650.0), polar(200.0, 1900.0, 150.0)),     # ground huts, garden, gate
    (polar(222.0, 2300.0, 1150.0), polar(222.0, 1000.0, 550.0)),    # floor 1 huts and railings
    (polar(235.0, 2000.0, 2300.0), polar(245.0, 800.0, 1450.0)),    # upper floors, fungus stairs
    (polar(330.0, 2300.0, 1050.0), polar(312.0, 1000.0, 470.0)),    # lookout and hanging bridge
    (polar(150.0, 3500.0, 900.0), polar(160.0, 2600.0, 50.0)),      # stone circle with the seed beds
    (polar(225.0, 3600.0, 350.0), polar(225.0, 2500.0, 250.0)),     # arch and bridge gate on the way in
]
level.load_level(MAP)
kameras = []
for ort, ziel in ANSICHTEN:
    k = actors.spawn_actor_from_class(unreal.CameraActor, ort, unreal.MathLibrary.find_look_at_rotation(ort, ziel))
    k.camera_component.set_editor_property("constrain_aspect_ratio", False)
    k.camera_component.set_editor_property("field_of_view", 75.0)
    kameras.append(k)
state = {"start": time.time(), "bild": 0, "naechstes": WARTEN}


def tick(delta):
    jetzt = time.time() - state["start"]
    if jetzt < state["naechstes"]:
        return
    i = state["bild"]
    if i < len(kameras):
        state["bild"] += 1
        state["naechstes"] = jetzt + 8.0   # set first: the shot pumps Slate and calls this again
        ziel = "%s/Tripo_%d.png" % (AUS, i)
        if os.path.exists(ziel):
            os.remove(ziel)
        unreal.AutomationLibrary.take_high_res_screenshot(1600, 900, ziel, kameras[i])
        unreal.log("[Vael] Bild %d angefordert" % i)
        return
    unreal.unregister_slate_post_tick_callback(handle)
    unreal.SystemLibrary.quit_editor()


def sicher(delta):
    try:
        tick(delta)
    except Exception as e:
        unreal.log_error("[Vael] Bilder: %s" % e)
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(sicher)
