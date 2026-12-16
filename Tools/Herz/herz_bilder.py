"""Pictures of the heart chamber and the Aorta in the running game (PIE, L_Vael), from the game camera's angle and a few wide ones.
  UnrealEditor.exe C:/Projekte/Vael/Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Herz/herz_bilder.py" -unattended
Pictures: Vael_Quellen/Herz/05_unreal/<name>.png. The level is not saved; the save game is put back.
"""
import math
import os
import shutil
import time

import unreal

AUS = "C:/Projekte/Vael_Quellen/Herz/05_unreal"
NUR = [n for n in os.environ.get("VAEL_NUR", "").split(",") if n]
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
os.makedirs(AUS, exist_ok=True)
STAND = "C:/Projekte/Vael/Saved/SaveGames/VaelGruppe.sav"
BEISEITE = AUS + "/VaelGruppe_vor_den_Bildern.sav"
if os.path.exists(STAND):
    shutil.copy2(STAND, BEISEITE)
import json  # noqa: E402
AORTA = json.load(open("C:/Projekte/Vael_Quellen/Herz/04_export/Herz_Plan.json", encoding="utf-8"))["aorta"]

# (name, target in plan metres, how: ("spiel", distance m) = the game camera, or ("frei", camera in plan metres, fov))
BILDER = [
    ("Spiel_Teich", (-13.0, -13.0, -1.2), ("spiel", 30.0)),
    ("Spiel_Stufen", (-30.0, -26.0, 0.3), ("spiel", 40.0)),
    ("Spiel_Mund", (-48.0, -42.0, 0.3), ("spiel", 32.0)),
    ("Spiel_Aorta_Mitte", tuple(AORTA[80]), ("spiel", 28.0)),
    ("Spiel_Aorta_Oben", tuple(AORTA[9]), ("spiel", 28.0)),
    ("Weit_Kammer", (8.0, 8.0, 8.0), ("frei", (-62.0, -58.0, 20.0), 75.0)),
    ("Nah_Seele", (0.0, 0.0, -1.0), ("frei", (-17.0, -8.0, 2.2), 55.0)),
    ("Oben_Teich", (0.0, 0.0, -2.0), ("frei", (-0.5, -0.5, 30.0), 80.0)),
    ("Nah_Verhuellte", (0.0, 0.0, -1.7), ("frei", (-5.0, -5.0, 0.5), 55.0)),
    ("Ganz_Nah_Verhuellte", (0.0, 0.0, -1.8), ("frei", (-2.6, -2.6, -1.3), 60.0)),
    ("Spiegel", (30.0, 30.0, 5.0), ("frei", (16.0, 13.0, 3.0), 60.0)),
    ("Aorta_Blick", tuple(AORTA[60]), ("frei", tuple(a + b for a, b in zip(AORTA[30], (0.0, 0.0, 6.0))), 70.0)),
]


def log(t):
    unreal.log_warning("[HerzBilder] " + t)


level.load_level("/Game/Vael/Maps/L_Vael")
auge0 = actors.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(0, 0, 0))
auge0.set_editor_property("is_spatially_loaded", False)
auge0.set_editor_property("tags", [unreal.Name("FPKamera")])
auge0.camera_component.set_mobility(unreal.ComponentMobility.MOVABLE)


def schritte():
    level.editor_request_begin_play()
    yield 60.0
    welt = ues.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(welt, 0)
    befehl = lambda t: unreal.SystemLibrary.execute_console_command(welt, t, pc)
    for t in ("God", "VaelTimeSpeed 0"):
        befehl(t)
    yield 3.0
    befehl("VaelWurzelpfad Herz")
    yield 20.0
    ankunft = [a for a in unreal.GameplayStatics.get_all_actors_with_tag(welt, "VaelAnkunft_Herz")]
    if not ankunft:
        log("ERROR no VaelAnkunft_Herz")
        return
    a9 = AORTA[9]      # the arrival stands 1.2 m above the Aorta's 10th point (BuildHerz.baue_aorta)
    o = ankunft[0].get_actor_location() - unreal.Vector(a9[0] * 100.0, a9[1] * 100.0, a9[2] * 100.0 + 120.0)
    W = lambda p: unreal.Vector(o.x + p[0] * 100.0, o.y + p[1] * 100.0, o.z + p[2] * 100.0)
    log("Herz origin %s" % o)
    figur = unreal.GameplayStatics.get_player_pawn(welt, 0)
    auge = [c for c in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.CameraActor) if c.actor_has_tag("FPKamera")][0]
    auge.camera_component.set_editor_property("constrain_aspect_ratio", False)
    unreal.SystemLibrary.execute_console_command(welt, "ShowHUD", pc)
    for name, ziel, wie in BILDER:
        if NUR and name not in NUR:
            continue
        # float there: the cell under the target may not be streamed in yet, a falling figure would land back up the Aorta
        figur.character_movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
        figur.character_movement.stop_movement_immediately()
        # in the free pictures the figure waits out of sight below (it still streams the cells in)
        figur.set_actor_location(W((ziel[0], ziel[1], ziel[2] + (1.0 if wie[0] == "spiel" else -12.0))), False, True)
        yield 12.0
        t = W(ziel)
        if wie[0] == "spiel":
            d = wie[1] * 100.0
            ort = unreal.Vector(t.x - 0.5 * d, t.y - 0.5 * d, t.z + 0.7071 * d)
            fov = 50.0
        else:
            ort, fov = W(wie[1]), wie[2]
        auge.camera_component.set_editor_property("field_of_view", fov)
        auge.set_actor_location_and_rotation(ort, unreal.MathLibrary.find_look_at_rotation(ort, t), False, True)
        pc.set_view_target_with_blend(auge)
        yield 2.5
        ziel_datei = "%s/%s.png" % (AUS, name)
        if os.path.exists(ziel_datei):
            os.remove(ziel_datei)
        unreal.AutomationLibrary.take_high_res_screenshot(1280, 800, ziel_datei, auge)
        yield 2.5
        log("%s done" % name)


lauf = schritte()
state = {"weiter": time.time() + 20.0, "an": True, "ende": False}


def tick(delta):
    if not state["an"] or time.time() < state["weiter"]:
        return
    if state["ende"]:
        state["an"] = False
        unreal.unregister_slate_post_tick_callback(handle)
        if os.path.exists(BEISEITE):
            shutil.copy2(BEISEITE, STAND)
        log("save game put back")
        unreal.SystemLibrary.quit_editor()
        return
    state["weiter"] = time.time() + 999.0     # the shot pumps Slate and calls this again
    try:
        state["weiter"] = time.time() + next(lauf)
        return
    except StopIteration:
        log("done")
    except Exception as e:  # noqa: BLE001
        log("ERROR %s" % e)
    level.editor_request_end_play()
    state["ende"] = True
    state["weiter"] = time.time() + 10.0


handle = unreal.register_slate_post_tick_callback(tick)
