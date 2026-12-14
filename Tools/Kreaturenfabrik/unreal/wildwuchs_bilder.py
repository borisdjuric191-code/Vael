"""Pictures of the four arms that leave something in the world (Blasenfarn, Honigkanne, Aschblase, Wetterkerze) in the running
game (PIE, L_Vael). The level is never saved; the save game is kept aside and put back.
  set VAEL_SZENEN=blasen,kanne,rauch,kerze   (plus schatten for the shadow forms)
  UnrealEditor.exe C:/Projekte/Vael/Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/wildwuchs_bilder.py" -unattended
Pictures: Vael_Quellen/Wildwuchs/<scene>_<n>.png
"""
import os
import shutil
import time

import unreal

STUNDE = float(os.environ.get("VAEL_STUNDE", "17.5"))
ORT = os.environ.get("VAEL_ORT", "1040,1077")
SZENEN = os.environ.get("VAEL_SZENEN", "blasen,kanne,rauch,kerze").split(",")
GEGNER = os.environ.get("VAEL_GEGNER", "luchs")
AUS = "C:/Projekte/Vael_Quellen/Wildwuchs"
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
os.makedirs(AUS, exist_ok=True)
STAND = "C:/Projekte/Vael/Saved/SaveGames/VaelGruppe.sav"
BEISEITE = AUS + "/VaelGruppe_vor_den_Bildern.sav"
if os.path.exists(STAND):
    shutil.copy2(STAND, BEISEITE)


def log(t):
    unreal.log_warning("[Wild] " + t)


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
    for t in ("VaelTimeSpeed 0", "VaelWeather Klar", "VaelCorruption 0", "VaelKlasse Floromant " + ("Mann" if "mann" in SZENEN else "Frau")):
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

    def gegner_vor(n, weit, still=True):
        alle = lambda: list(unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelCreature))
        da = set(a.get_name() for a in alle())
        leeren()
        da = set(a.get_name() for a in alle())
        befehl("VaelSpawn %s %d" % (GEGNER, n))
        yield 0.5
        gegner_vor.neu = [a for a in alle() if a.get_name() not in da]
        p, v, r = figur.get_actor_location(), halt_da[0].get_forward_vector(), halt_da[0].get_right_vector()
        for k, a in enumerate(gegner_vor.neu):
            a.set_editor_property("custom_time_dilation", 0.02 if still else 1.0)
            a.set_actor_location(p + v * (weit + 60.0 * (k % 2)) + r * (120.0 * (k - (n - 1) * 0.5)) + unreal.Vector(0, 0, 40.0), False, True)

    def raeumen():
        for a in gegner_vor.neu:
            if unreal.SystemLibrary.is_valid(a):
                a.destroy_actor()

    stand = lambda: [(a.get_name().split("_")[0], round(a.get_health()), str(a.get_status_text())) for a in gegner_vor.neu if unreal.SystemLibrary.is_valid(a)]
    ganz = lambda: stelle(560.0, 170.0, 70.0, 0.0, 12.0)

    # scene: plant, enemies, how far ahead (cm), do they stand still, pictures (seconds after the shot, camera vorn/rechts/hoch, looking at vorn/hoch)
    TAFEL = {
        "blasen": ("Blasenfarn", 3, 330.0, False, ((0.8, (-250, 360, 90), (60, 20)), (2.0, (-250, 360, 90), (60, 20)), (3.4, (-250, 360, 90), (60, 20)), (5.0, (-380, 330, 160), (150, 10)))),
        "kanne": ("Honigkanne", 4, 620.0, False, ((1.2, (150, 420, 110), (560, 20)), (3.0, (150, 520, 190), (560, 10)), (5.0, (250, -420, 160), (560, 10)))),
        "rauch": ("Aschblase", 3, 600.0, False, ((0.25, (-230, 260, 110), (350, 60)), (1.4, (-380, 420, 190), (480, 50)), (3.2, (-380, 420, 190), (480, 50)))),
        "kerze": ("Wetterkerze", 3, 330.0, False, ((1.2, (60, 420, 90), (290, 90)), (2.6, (-330, 420, 170), (250, 70)), (4.0, (-330, 420, 170), (250, 70)), (5.4, (-330, 420, 170), (250, 70)), (6.8, (-330, 420, 170), (250, 70)))),
    }
    befehl("VaelWeg " + ("schatten" if "schatten" in SZENEN else "licht"))
    leben = lambda: "%d of %d" % (figur.get_health(), figur.get_max_health())
    for szene in [s for s in SZENEN if s in TAFEL]:
        pflanze, zahl, weit, still, bilder = TAFEL[szene]
        befehl("VaelHand rechts " + pflanze)
        yield 4.0
        # the hand itself, aiming
        stelle(40.0, 260.0, 75.0, 65.0, 40.0)
        befehl("VaelFeuern rechts 0.45")
        yield 0.5
        bild("%s%s_hand" % (szene, "_schatten" if "schatten" in SZENEN else ""))
        yield 17.0
        yield from gegner_vor(zahl, weit, still)
        stelle(*bilder[0][1], *bilder[0][2])
        yield 0.4
        vor, meins = stand(), leben()
        befehl("VaelFeuern rechts 0.45")
        t0 = time.time()
        for k, (wann, ort, ziel) in enumerate(bilder):
            stelle(*ort, *ziel)
            rest = wann - (time.time() - t0)
            if rest > 0:
                yield rest
            log("%s %d at %.1f s, enemies %s" % (szene, k + 1, time.time() - t0, [(round(a.get_distance_to(figur)), str(a.get_status_text())) for a in gegner_vor.neu if unreal.SystemLibrary.is_valid(a)]))
            bild("%s%s_%d" % (szene, "_schatten" if "schatten" in SZENEN else "", k + 1))
            yield 0.4
        yield 4.0
        log("%s: enemies %s -> %s, she %s -> %s" % (szene, vor, stand(), meins, leben()))
        raeumen()
        yield 9.0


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
