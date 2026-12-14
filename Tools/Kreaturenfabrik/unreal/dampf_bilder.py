"""Pictures of the Dampf crossings of the Floromant (AVaelSteamCrossing) in the running game (PIE, L_Vael).
  set VAEL_SZENEN=drache,mohn,glocken,auge,rose,glashaus,schlot   (schatten: both hands in shadow form)
  UnrealEditor.exe C:/Projekte/Vael/Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/dampf_bilder.py" -unattended
Pictures: Vael_Quellen/Dampf/<scene>_<n>.png
"""
import os
import shutil
import time

import unreal

STUNDE = float(os.environ.get("VAEL_STUNDE", "17.5"))
ORT = os.environ.get("VAEL_ORT", "1040,1077")
SZENEN = os.environ.get("VAEL_SZENEN", "drache,mohn,glocken,auge,rose,glashaus,schlot").split(",")
GEGNER = os.environ.get("VAEL_GEGNER", "luchs")
AUS = "C:/Projekte/Vael_Quellen/Dampf"
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
os.makedirs(AUS, exist_ok=True)
STAND = "C:/Projekte/Vael/Saved/SaveGames/VaelGruppe.sav"
BEISEITE = AUS + "/VaelGruppe_vor_den_Bildern.sav"
if os.path.exists(STAND):
    shutil.copy2(STAND, BEISEITE)


def log(t):
    unreal.log_warning("[Dampf] " + t)


level.load_level("/Game/Vael/Maps/L_Vael")
auge0 = actors.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(0, 0, 0))
auge0.set_editor_property("is_spatially_loaded", False)
auge0.set_editor_property("tags", [unreal.Name("FPKamera")])
auge0.camera_component.set_mobility(unreal.ComponentMobility.MOVABLE)


def schritte():
    """Generator: every yield is the number of seconds to wait"""
    level.editor_request_begin_play()
    yield 60.0
    welt = ues.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(welt, 0)
    befehl = lambda t: unreal.SystemLibrary.execute_console_command(welt, t, pc)
    for t in ("God", "VaelTimeSpeed 0", "VaelWeather Klar", "VaelCorruption 0", "VaelKlasse Floromant " + ("Mann" if "mann" in SZENEN else "Frau")):
        befehl(t)
    yield 5.0
    befehl("VaelTeleport %s %s" % tuple(ORT.split(",")))
    yield 25.0
    figur = unreal.GameplayStatics.get_player_pawn(welt, 0)
    log("player %s at %s" % (figur.get_name(), figur.get_actor_location()))
    auge = [c for c in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.CameraActor) if c.actor_has_tag("FPKamera")][0]
    auge.camera_component.set_editor_property("constrain_aspect_ratio", False)
    auge.camera_component.set_editor_property("field_of_view", 55.0)

    halt_da = []

    def stelle(vorn, rechts, hoch, ziel_vorn=0.0, ziel_hoch=20.0):
        """Camera relative to the figure in cm, looking at a point before it"""
        # the place and direction she had at the start; she turns with the look of the controller, the camera does not
        p = figur.get_actor_location()
        v, r = (halt_da[0].get_forward_vector(), halt_da[0].get_right_vector()) if halt_da else (figur.get_actor_forward_vector(), figur.get_actor_right_vector())
        ort = p + v * vorn + r * rechts + unreal.Vector(0, 0, hoch)
        ziel = p + v * ziel_vorn + unreal.Vector(0, 0, ziel_hoch)
        auge.set_actor_location_and_rotation(ort, unreal.MathLibrary.find_look_at_rotation(ort, ziel), False, True)
        pc.set_view_target_with_blend(auge)

    def bild(name):
        ziel = "%s/%s.png" % (AUS, name)
        if os.path.exists(ziel):
            os.remove(ziel)
        unreal.AutomationLibrary.take_high_res_screenshot(1280, 960, ziel, auge)
        return ziel

    spielkamera = pc.get_view_target()
    befehl("VaelTime %g" % STUNDE)
    yield 3.0
    # she stays where she stands, and nobody else comes along
    for _ in range(40):
        if figur.character_movement.is_moving_on_ground():
            break
        yield 0.5
    figur.character_movement.set_editor_property("max_walk_speed", 0.0)
    figur.character_movement.stop_movement_immediately()
    yield 1.0
    log("stands: %s at %s" % (figur.character_movement.is_moving_on_ground(), figur.get_actor_location().z))
    halt_da.append(unreal.Rotator(0, 0, figur.get_actor_rotation().yaw))
    pc.set_control_rotation(unreal.Rotator(0, -3, figur.get_actor_rotation().yaw))
    pc.set_ignore_look_input(True)

    def leeren():
        for a in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelCreature):
            a.destroy_actor()
    leeren()
    unreal.SystemLibrary.execute_console_command(welt, "ShowHUD", pc)
    wer = "Mann" if "mann" in SZENEN else "Frau"

    def foto(name):
        z = bild(name)
        yield 2.5
        log("%s %s" % (os.path.basename(z), "ok" if os.path.exists(z) else "NO PICTURE"))

    def gegner_vor(n, weit):
        alle = lambda: list(unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelCreature))
        da = set(a.get_name() for a in alle())
        leeren()
        da = set(a.get_name() for a in alle())
        befehl("VaelSpawn %s %d" % (GEGNER, n))
        yield 0.5
        gegner_vor.neu = [a for a in alle() if a.get_name() not in da]
        p, v, r = figur.get_actor_location(), halt_da[0].get_forward_vector(), halt_da[0].get_right_vector()
        for k, a in enumerate(gegner_vor.neu):
            a.set_editor_property("custom_time_dilation", 0.02)
            a.set_actor_location(p + v * (weit + 60.0 * (k % 2)) + r * (120.0 * (k - (n - 1) * 0.5)) + unreal.Vector(0, 0, 40.0), False, True)

    def raeumen():
        for a in gegner_vor.neu:
            if unreal.SystemLibrary.is_valid(a):
                a.destroy_actor()

    stand = lambda: [(a.get_name().split("_")[0], round(a.get_health()), str(a.get_status_text())) for a in gegner_vor.neu if unreal.SystemLibrary.is_valid(a)]
    ganz = lambda: stelle(560.0, 170.0, 70.0, 0.0, 12.0)

    # scene: left hand, right hand, enemies ahead (cm), pictures (seconds after the press, camera vorn/rechts/hoch, looking at vorn/hoch)
    TAFEL = {
        "drache": ("Taublatt", "Glutdistel", 700.0, ((1.5, (60, 820, 170), (480, 80)), (2.3, (-420, 420, 250), (450, 60)), (3.0, (330, 640, 110), (420, 90)))),
        "mohn": ("Taublatt", "Funkenmohn", 650.0, ((1.35, (60, 620, 150), (650, 60)), (2.4, (-420, 420, 230), (560, 60)), (4.0, (-420, 420, 230), (560, 60)))),
        "glocken": ("Glutdistel", "Mondtraufe", 650.0, ((2.0, (-60, 700, 130), (640, 150)), (4.2, (-420, 300, 120), (600, 140)))),
        "auge": ("Glimmklee", "Wachbeere", 750.0, ((2.0, (900, 260, 60), (300, 130)), (3.6, (760, -160, 90), (300, 140)), (5.2, (-450, 420, 190), (420, 110)))),
        "rose": ("Glutdistel", "Russrose", 420.0, ((1.85, (-420, 420, 190), (400, 90)), (3.2, (-100, 640, 140), (420, 100)), (4.35, (-100, 640, 140), (420, 100)))),
        "glashaus": ("Russrose", "Glimmklee", 700.0, ((2.2, (-520, 520, 190), (130, 90)), (4.5, (560, 430, 120), (130, 90)))),
        "schlot": ("Raureifdorn", "Firnglut", 620.0, ((1.9, (-330, 620, 120), (470, 220)), (4.2, (-900, 900, 130), (470, 620)), (9.5, (-700, 500, 120), (470, 330)), (12.0, (-250, 260, 150), (480, 150)))),
    }
    befehl("VaelWeg " + ("schatten" if "schatten" in SZENEN else "licht"))
    for szene in [s for s in SZENEN if s in TAFEL]:
        links, rechts, weit, bilder = TAFEL[szene]
        befehl("VaelHand links " + links)
        befehl("VaelHand rechts " + rechts)
        yield 3.0
        # once unseen for the shaders, once for the pictures
        for runde in (0, 1):
            yield from gegner_vor(3, weit)
            stelle(*bilder[0][1], *bilder[0][2])
            yield 0.4
            vor = stand()
            befehl("VaelKreuzen 0")
            if runde == 0:
                yield 21.0 if szene == "schlot" else 14.0
                raeumen()
                continue
            t0 = time.time()
            for k, (wann, ort, ziel) in enumerate(bilder):
                stelle(*ort, *ziel)
                rest = wann + 0.4 - (time.time() - t0)
                if rest > 0:
                    yield rest
                log("%s %d at %.1f s" % (szene, k + 1, time.time() - t0))
                bild("%s%s_%d" % (szene, "_schatten" if "schatten" in SZENEN else "", k + 1))
                yield 0.6
            yield 3.0
            log("%s: %s -> %s" % (szene, vor, stand()))
            raeumen()
            yield 14.0 if szene == "schlot" else 8.0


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
