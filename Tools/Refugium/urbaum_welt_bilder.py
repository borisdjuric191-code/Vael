"""Pictures of the refuge at the real Urbaum in L_Vael and of the hall inside the trunk (08.12.2026), from the editor world.
  UnrealEditor.exe Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Refugium/urbaum_welt_bilder.py" -unattended
Like urbaum_bilder.py: one camera actor per picture, the editor view (the refuge view hides nothing here). Nothing is saved.
Pictures: C:/Projekte/Vael/Docs/Bilder/Refugium/Welt_<n>.png
"""
import math
import os
import time

import unreal

MAP = "/Game/Vael/Maps/L_Vael"
AUS = "C:/Projekte/Vael/Docs/Bilder/Refugium"
WARTEN = 120.0
T = (327600.0, 71500.0, 1399.0)       # the Urbaum
H = (-60000.0, 71500.0, 10000.0)      # the hall (BuildUrbaumRefugium.py)
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def at(o, a, r, z):
    return unreal.Vector(o[0] + math.cos(math.radians(a)) * r, o[1] + math.sin(math.radians(a)) * r, o[2] + z)


def iso(p, distance=2900.0):
    """where the game camera stands for a player at p (looks north-east, 45 degrees down)"""
    d = distance * 0.7071
    return unreal.Vector(p.x - d * 0.7071, p.y - d * 0.7071, p.z + d)


top = at(T, 240.0, 700.0, 1650.0)
room_a = at(H, 281.25, 2450.0, 0.0)
hall_mid = at(H, 45.0, 400.0, 200.0)
ANSICHTEN = [
    (at(T, 225.0, 4600.0, 4300.0), at(T, 225.0, 300.0, 900.0)),     # 0 the tree and the climb from the camera side
    (at(T, 210.0, 3100.0, 900.0), at(T, 215.0, 900.0, 650.0)),      # 1 lower climb, huts on the ground and floor 1
    (at(T, 235.0, 2300.0, 2700.0), at(T, 235.0, 450.0, 1600.0)),    # 2 upper floors and the Kronenpforte
    (iso(top), top),                                                 # 3 game view at the Kronenpforte
    (at(T, 330.0, 2700.0, 1400.0), at(T, 310.0, 1050.0, 560.0)),    # 4 lookout and hanging bridge
    (iso(hall_mid, 4200.0), hall_mid),                               # 5 the hall in the game's view
    (at(H, 225.0, 1000.0, 1300.0), at(H, 30.0, 1700.0, 700.0)),     # 6 galleries, wall stair, windows
    (at(H, 245.0, 500.0, 600.0), at(H, 60.0, 1150.0, 50.0)),        # 7 garden, brew station, pool
    (iso(room_a), room_a),                                           # 8 Schlafkammer in the game's view
    (at(H, 190.0, 4600.0, 4000.0), at(H, 200.0, 1400.0, 0.0)),      # 9 Schrein and Feenkammer from above
]
NUR = [int(x) for x in os.environ.get("VAEL_BILDER", "").split(",") if x.strip()]   # only these pictures (all when empty)
if NUR:
    ANSICHTEN = [ANSICHTEN[i] for i in NUR]
level.load_level(MAP)
descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
kameras = []
for ort, ziel in ANSICHTEN:
    k = actors.spawn_actor_from_class(unreal.CameraActor, ort, unreal.MathLibrary.find_look_at_rotation(ort, ziel))
    k.camera_component.set_editor_property("constrain_aspect_ratio", False)
    k.camera_component.set_editor_property("field_of_view", 70.0)
    kameras.append(k)
state = {"start": time.time(), "bild": 0, "naechstes": WARTEN}


def tick(delta):
    jetzt = time.time() - state["start"]
    if jetzt < state["naechstes"]:
        return
    i = state["bild"]
    if i < len(kameras):
        state["bild"] += 1
        state["naechstes"] = jetzt + 12.0   # set first: the shot pumps Slate and calls this again
        ziel = "%s/Welt_%d.png" % (AUS, NUR[i] if NUR else i)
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
