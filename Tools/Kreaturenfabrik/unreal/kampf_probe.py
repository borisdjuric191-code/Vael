"""Two checks of the Floromant in the running game (PIE, L_Vael):
  1. Do the Kelche stay open after saving, ending the game and loading it again?
  2. The Flammenwerfer and the Glutrinde in a real fight, with enemies that move and strike.
The level is never saved; the save game is kept aside and put back at the end.
  set VAEL_GEGNER=luchs
  UnrealEditor.exe C:/Projekte/Vael/Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/kampf_probe.py" -unattended
Pictures: Vael_Quellen/Kampfprobe/<name>.png, numbers in the log ([Probe] and VaelSaat)
"""
import os
import shutil
import time

import unreal

GEGNER = os.environ.get("VAEL_GEGNER", "luchs")
ORT = os.environ.get("VAEL_ORT", "1040,1077")
AUS = "C:/Projekte/Vael_Quellen/Kampfprobe"
STAND = "C:/Projekte/Vael/Saved/SaveGames/VaelGruppe.sav"
BEISEITE = AUS + "/VaelGruppe_vor_der_Probe.sav"
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
os.makedirs(AUS, exist_ok=True)
shutil.copy2(STAND, BEISEITE)


def log(t):
    unreal.log_warning("[Probe] " + t)


level.load_level("/Game/Vael/Maps/L_Vael")
auge0 = actors.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(0, 0, 0))
auge0.set_editor_property("is_spatially_loaded", False)
auge0.set_editor_property("tags", [unreal.Name("FPKamera")])
auge0.camera_component.set_mobility(unreal.ComponentMobility.MOVABLE)


class Spiel:
    pass


def beginnen(s):
    level.editor_request_begin_play()
    yield 60.0
    s.welt = ues.get_game_world()
    s.pc = unreal.GameplayStatics.get_player_controller(s.welt, 0)
    s.befehl = lambda t: unreal.SystemLibrary.execute_console_command(s.welt, t, s.pc)


def enden():
    level.editor_request_end_play()
    yield 12.0


def schritte():
    """Generator: every yield is the number of seconds to wait"""
    s = Spiel()
    yield from beginnen(s)
    s.befehl("VaelKlasse Floromant Frau")
    yield 5.0
    s.befehl("VaelErfahrung 200000")
    yield 2.0
    log("--- before: forget, then find both Kelche")
    s.befehl("VaelSaat kelchweg")
    s.befehl("VaelSaat kelche")
    yield 4.0
    s.befehl("VaelSaat pfluecken")
    yield 1.0
    s.befehl("VaelSaat kelchprobe")
    vorher = os.path.getmtime(STAND)
    yield 15.0
    log("the game wrote its save by itself: %s" % (os.path.getmtime(STAND) > vorher))
    yield from enden()
    log("--- game over, save of %d bytes; loading it again" % os.path.getsize(STAND))

    yield from beginnen(s)
    # the class is chosen anew at every start (page Gestalt), the rest has to come out of the save
    s.befehl("VaelKlasse Floromant Frau")
    yield 4.0
    s.befehl("VaelSaat kelchprobe")
    yield 1.0

    # --- the fight
    for t in ("VaelTimeSpeed 0", "VaelTime 16", "VaelWeather Klar", "VaelCorruption 0", "VaelTeleport %s %s" % tuple(ORT.split(","))):
        s.befehl(t)
    yield 25.0
    pc, welt, befehl = s.pc, s.welt, s.befehl
    figur = unreal.GameplayStatics.get_player_pawn(welt, 0)
    log("player %s, health %d of %d" % (figur.get_name(), figur.get_health(), figur.get_max_health()))
    auge = [c for c in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.CameraActor) if c.actor_has_tag("FPKamera")][0]
    auge.camera_component.set_editor_property("constrain_aspect_ratio", False)
    auge.camera_component.set_editor_property("field_of_view", 50.0)
    befehl("VaelFeuerast auf")
    unreal.SystemLibrary.execute_console_command(welt, "ShowHUD", pc)
    figur.character_movement.set_editor_property("max_walk_speed", 0.0)
    vorn = figur.get_actor_forward_vector()
    seite = figur.get_actor_right_vector()

    def bild(name, weit=260.0, quer=-420.0, hoch=130.0, ziel=120.0):
        p = figur.get_actor_location()
        ort = p - vorn * weit + seite * quer + unreal.Vector(0, 0, hoch)
        auge.set_actor_location_and_rotation(ort, unreal.MathLibrary.find_look_at_rotation(ort, p + vorn * ziel), False, True)
        pc.set_view_target_with_blend(auge)
        unreal.AutomationLibrary.take_high_res_screenshot(1280, 960, "%s/%s.png" % (AUS, name), auge)

    alle = lambda: list(unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelCreature))

    def gegner(n, weit):
        for a in alle():
            a.destroy_actor()
        da = set(a.get_name() for a in alle())
        befehl("VaelSpawn %s %d" % (GEGNER, n))
        yield 0.5
        gegner.neu = [a for a in alle() if a.get_name() not in da]
        p = figur.get_actor_location()
        for k, a in enumerate(gegner.neu):
            a.set_actor_location(p + vorn * weit + seite * (170.0 * (k - (n - 1) * 0.5)) + unreal.Vector(0, 0, 40.0), False, True)

    da = lambda: [a for a in gegner.neu if unreal.SystemLibrary.is_valid(a)]
    stand = lambda: "%s, she %d" % (["%d at %d" % (a.get_health(), a.get_distance_to(figur)) for a in da()], figur.get_health())

    befehl("VaelWeg licht")

    # she keeps her face to the nearest one, like a player would
    def zielen():
        nah = sorted(((a.get_distance_to(figur), k) for k, a in enumerate(da()) if a.get_health() > 0))
        if nah:
            ziel = da()[nah[0][1]].get_actor_location()
            r = unreal.MathLibrary.find_look_at_rotation(figur.get_actor_location(), ziel)
            pc.set_control_rotation(unreal.Rotator(0, -3, r.yaw))

    for name, vorher, waehrend, dauer in (("ohne", None, None, 14), ("rinde", "VaelFeuerast rinde", None, 14), ("flammen", None, "VaelFeuerast flammen 5", 9)):
        befehl("VaelErfahrung 1")
        yield 25.0      # she recovers, the bark too
        yield from gegner(3, 330.0)
        if vorher:
            befehl(vorher)
            yield 1.5
        log("%s starts: %s" % (name, stand()))
        t0 = time.time()
        for k in range(dauer):
            zielen()
            if waehrend and k == 1:
                befehl(waehrend)
            if k in (2, 4, 7):
                bild("%s_%d" % (name, k))
            yield 1.0
            log("%s %.0f s: %s" % (name, time.time() - t0, stand()))
            if name == "rinde" and k % 4 == 3:
                befehl("VaelFeuerast treffer 0.01")
        for a in da():
            a.destroy_actor()
    log("done")


lauf = schritte()
state = {"weiter": time.time() + 20.0, "an": True, "ende": False}


def tick(delta):
    if not state["an"] or time.time() < state["weiter"]:
        return
    if state["ende"]:
        state["an"] = False
        unreal.unregister_slate_post_tick_callback(handle)
        shutil.copy2(BEISEITE, STAND)
        log("save game put back")
        unreal.SystemLibrary.quit_editor()
        return
    state["weiter"] = time.time() + 999.0     # a picture pumps Slate and calls this again
    try:
        state["weiter"] = time.time() + next(lauf)
        return
    except StopIteration:
        pass
    except Exception as e:  # noqa: BLE001
        log("ERROR %s" % e)
    level.editor_request_end_play()
    state["ende"] = True
    state["weiter"] = time.time() + 10.0


handle = unreal.register_slate_post_tick_callback(tick)
