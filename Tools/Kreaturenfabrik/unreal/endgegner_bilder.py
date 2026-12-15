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
AUS = "C:/Projekte/Vael_Quellen/Endgegner/05_unreal"
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
os.makedirs(AUS, exist_ok=True)
STAND = "C:/Projekte/Vael/Saved/SaveGames/VaelGruppe.sav"
BEISEITE = AUS + "/VaelGruppe_vor_den_Bildern.sav"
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

    def stelle(vorn, rechts, hoch, ziel_hoch=0.0):
        p, v, r = boss.get_actor_location(), boss.get_actor_forward_vector(), boss.get_actor_right_vector()
        ort = p + v * vorn + r * rechts + unreal.Vector(0, 0, hoch)
        ziel = p + unreal.Vector(0, 0, ziel_hoch)
        auge.set_actor_location_and_rotation(ort, unreal.MathLibrary.find_look_at_rotation(ort, ziel), False, True)
        pc.set_view_target_with_blend(auge)

    def bild(name):
        ziel = "%s/%s.png" % (AUS, name)
        if os.path.exists(ziel):
            os.remove(ziel)
        unreal.AutomationLibrary.take_high_res_screenshot(960, 1080, ziel, auge)

    for clip in CLIPS:
        befehl("VaelEndgegnerClip " + clip)
        weit = 900.0 if clip in ("Flug", "Schweifspeer", "Gang", "Packen", "Fluegelstrecken") else 750.0
        for k, warte in enumerate((1.2, 0.7)):
            yield warte
            stelle(weit, 330.0 if k == 0 else -330.0, 90.0, 10.0)
            yield 0.4
            bild("%s_%d" % (clip, k))
            yield 2.0
        log("%s done" % clip)
    befehl("VaelEndgegnerClip Lauern")
    yield 1.5
    stelle(260.0, 80.0, 100.0, 92.0)
    yield 0.4
    bild("Kopf")
    yield 2.0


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
