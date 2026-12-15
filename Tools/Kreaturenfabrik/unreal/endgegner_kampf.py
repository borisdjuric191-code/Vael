"""Pictures of the Endgegner (AVaelEndgegner) in the running game (PIE, L_Vael): every clip from the front-side, plus the head.
  UnrealEditor.exe C:/Projekte/Vael/Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/endgegner_bilder.py" -unattended
Pictures: Vael_Quellen/Endgegner/05_unreal/<clip>_<n>.png. The level is not saved; the save game is put back.
"""
import os
import shutil
import time

import unreal

STUNDE = float(os.environ.get("VAEL_STUNDE", "15"))
ORT = os.environ.get("VAEL_ORT", "1040,1077")
CLIPS = os.environ.get("VAEL_CLIPS", "Lauern,Gang,Flug,Qual,Verhuellen,Schweifspeer,Schrei,Hoernerreissen,Wuergen,Packen,Fluegelstrecken,Nidgeschoss").split(",")
AUS = "C:/Projekte/Vael_Quellen/Endgegner/06_kampf"
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
os.makedirs(AUS, exist_ok=True)
STAND = "C:/Projekte/Vael/Saved/SaveGames/VaelGruppe.sav"
BEISEITE = AUS + "/VaelGruppe_vor_dem_Kampf.sav"
if os.path.exists(STAND):
    shutil.copy2(STAND, BEISEITE)


def log(t):
    unreal.log_warning("[Endgegner] " + t)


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
    for t in ("God", "VaelTimeSpeed 0", "VaelWeather Klar", "VaelCorruption 0"):
        befehl(t)
    yield 5.0
    befehl("VaelTeleport %s %s" % tuple(ORT.split(",")))
    yield 25.0
    befehl("VaelTime %g" % STUNDE)
    figur = unreal.GameplayStatics.get_player_pawn(welt, 0)
    auge = [c for c in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.CameraActor) if c.actor_has_tag("FPKamera")][0]
    auge.camera_component.set_editor_property("constrain_aspect_ratio", False)
    auge.camera_component.set_editor_property("field_of_view", 50.0)
    for a in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelCreature):
        a.destroy_actor()
    unreal.SystemLibrary.execute_console_command(welt, "ShowHUD", pc)
    befehl("VaelSpawn Endgegner")
    yield 3.0
    boss = [a for a in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelCreature) if "Endgegner" in a.get_class().get_name()]
    if not boss:
        log("ERROR no boss spawned")
        return
    boss = boss[0]
    figur.set_actor_hidden_in_game(True)
    log("boss at %s" % boss.get_actor_location())

    def bild(name):
        ziel = "%s/%s.png" % (AUS, name)
        if os.path.exists(ziel):
            os.remove(ziel)
        unreal.AutomationLibrary.take_high_res_screenshot(1280, 900, ziel, auge)

    # the fight: the player stands close, the boss starts its fight; pictures from above every few seconds per phase
    def oben(n):
        p = boss.get_actor_location()
        ort = p + unreal.Vector(-2000, -2000, 2600)
        auge.set_actor_location_and_rotation(ort, unreal.MathLibrary.find_look_at_rotation(ort, p), False, True)
        pc.set_view_target_with_blend(auge)
        yield 0.3
        bild("Kampf_%s" % n)

    figur.set_actor_hidden_in_game(False)
    figur.set_actor_location(boss.get_actor_location() + boss.get_actor_forward_vector() * 380.0 + unreal.Vector(0, 0, 50), False, True)
    befehl("VaelEndgegnerPhase 1")
    for k in range(6):
        yield 5.0
        log("phase1 t=%d boss=%s player=%s" % (k * 5, boss.get_actor_location(), figur.get_actor_location()))
        figur.set_actor_location(boss.get_actor_location() + boss.get_actor_forward_vector() * 380.0 + unreal.Vector(0, 0, 50), False, True)
        yield from oben("1_%d" % k)
    befehl("VaelEndgegnerPhase 2")
    for k in range(7):
        yield 5.0
        log("phase2 t=%d boss=%s" % (k * 5, boss.get_actor_location()))
        figur.set_actor_location(boss.get_actor_location() + boss.get_actor_forward_vector() * 380.0 + unreal.Vector(0, 0, 50), False, True)
        yield from oben("2_%d" % k)
    befehl("VaelEndgegnerPhase 3")
    for k in range(7):
        yield 5.0
        log("phase3 t=%d boss=%s" % (k * 5, boss.get_actor_location()))
        figur.set_actor_location(boss.get_actor_location() + boss.get_actor_forward_vector() * 380.0 + unreal.Vector(0, 0, 50), False, True)
        yield from oben("3_%d" % k)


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
    # the game writes its save once more when it ends: wait for that, then put the old one back
    level.editor_request_end_play()
    state["ende"] = True
    state["weiter"] = time.time() + 10.0


handle = unreal.register_slate_post_tick_callback(tick)
