"""Pictures of the fire limb of the Floromant in the running game (PIE, L_Vael): the Glutrinde closing, breaking, and the
Flammenwerfer. The level is never saved; the save game is kept aside and put back.
  set VAEL_SZENEN=rinde,bruch,flammen,wege,mann
  UnrealEditor.exe C:/Projekte/Vael/Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/feuerast_bilder.py" -unattended
Pictures: Vael_Quellen/Feuerast/<scene>.png
"""
import os
import shutil
import time

import unreal

STUNDE = float(os.environ.get("VAEL_STUNDE", "17.5"))
ORT = os.environ.get("VAEL_ORT", "1040,1077")
SZENEN = os.environ.get("VAEL_SZENEN", "rinde,bruch,flammen,wege").split(",")
GEGNER = os.environ.get("VAEL_GEGNER", "spinne")
AUS = "C:/Projekte/Vael_Quellen/Feuerast"
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
os.makedirs(AUS, exist_ok=True)
STAND = "C:/Projekte/Vael/Saved/SaveGames/VaelGruppe.sav"
BEISEITE = AUS + "/VaelGruppe_vor_den_Bildern.sav"
if os.path.exists(STAND):
    shutil.copy2(STAND, BEISEITE)


def log(t):
    unreal.log_warning("[Feuerast] " + t)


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
    auge.camera_component.set_editor_property("field_of_view", 40.0)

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
    befehl("VaelFeuerast auf")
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

    if "rinde" in SZENEN or "bruch" in SZENEN:
        # once unseen, so the shaders are there
        ganz()
        befehl("VaelFeuerast rinde")
        yield 45.0
        befehl("VaelFeuerast treffer 300")
        yield 24.0
        befehl("VaelFeuerast rinde")
        yield 0.75
        ganz()
        yield from foto(wer + "_rinde_1_waechst")
        leeren()
        ganz()
        yield 0.5
        yield from foto(wer + "_rinde_2_zu")
        stelle(150.0, 45.0, 78.0, 0.0, 70.0)
        yield 1.0
        yield from foto(wer + "_rinde_3_gesicht")
        stelle(-540.0, 170.0, 110.0, 0.0, 12.0)
        yield 1.0
        yield from foto(wer + "_rinde_4_hinten")
    if "bruch" in SZENEN:
        ganz()
        yield from gegner_vor(1, 260.0)
        log("before the blow %s" % stand())
        for k, treffer in enumerate((20, 22, 22)):
            befehl("VaelFeuerast treffer %d" % treffer)
            ganz()
            yield 0.16
            yield from foto("%s_bruch_%d" % (wer, k + 1))
            log("striker %s" % stand())
        befehl("VaelFeuerast treffer 30")
        yield 0.2
        yield from foto(wer + "_bruch_4_ende")
        yield 2.0
        yield from foto(wer + "_bruch_5_danach")
        raeumen()
    if "flammen" in SZENEN or "wege" in SZENEN:
        pc.set_view_target_with_blend(spielkamera)
        wege = (["ohne"] if "flammen" in SZENEN else []) + (["licht", "schatten", "zwielicht"] if "wege" in SZENEN else [])
        befehl("VaelFeuerast flammen 2")
        yield 30.0
        for weg in wege:
            if weg == "ohne":
                befehl("VaelFeuerast zu")
            else:
                befehl("VaelFeuerast auf")
                befehl("VaelFeuerast " + weg)
            yield from gegner_vor(3, 430.0)
            log("%s before %s" % (weg, stand()))
            befehl("VaelFeuerast flammen 5")
            stelle(-480.0, 330.0, 200.0, 210.0, 0.0)
            yield 1.4
            yield from foto("%s_flammen_%s_hinten" % (wer, weg))
            stelle(200.0, 640.0, 90.0, 190.0, 20.0)
            yield 0.3
            yield from foto("%s_flammen_%s_seite" % (wer, weg))
            yield 2.0
            log("%s after %s" % (weg, stand()))
            raeumen()
            yield 16.0
        befehl("VaelFeuerast zu")
        befehl("VaelFeuerast flammen 5")
        yield 9.0
        befehl("VaelFeuerast flammen 3")
        stelle(105.0, 0.0, 120.0, 5.0, 42.0)
        yield 0.12
        yield from foto(wer + "_herz_waechst")
        yield 0.7
        yield from foto(wer + "_herz")
        yield 14.0
        befehl("VaelFeuerast flammen 4")
        stelle(330.0, 230.0, 90.0, 90.0, 25.0)
        yield 1.1
        yield from foto(wer + "_koepfe_nah")
        stelle(225.0, 120.0, 50.0, 175.0, 48.0)
        yield 0.2
        yield from foto(wer + "_duese")
        yield 14.0
        befehl("VaelFeuerast rinde")
        yield 2.0
        befehl("VaelFeuerast flammen 4")
        stelle(330.0, 230.0, 90.0, 90.0, 25.0)
        yield 1.6
        yield from foto(wer + "_rinde_koepfe")
    if "seite" in SZENEN:
        befehl("VaelFeuerast zu")
        unreal.SystemLibrary.execute_console_command(welt, "ShowHUD", pc)
        pc.set_view_target_with_blend(spielkamera)
        aus = AUS.replace("/", "\\")
        for name, offen, zahl in (("Seite_1", "zu", 0), ("Seite_2", "zu", 10), ("Seite_3", "auf", 11), ("Seite_4", "auf", 120), ("Seite_5", "auf", 121)):
            befehl("VaelFeuerast " + offen)
            befehl("VaelFeuerast seite %d" % zahl)
            yield 2.0
            befehl('Shot SHOWUI filename="%s/%s"' % (AUS, name))
            yield 2.5
        # put the page away and use both arts with the real keys
        befehl("VaelFeuerast schliessen")
        yield 3.0
        befehl("VaelFeuerast taste 3.05")
        yield 2.0
        befehl('Shot SHOWUI filename="%s/Tasten_rinde"' % AUS)
        yield 2.0
        befehl("VaelFeuerast taste 1.7")
        yield 1.6
        befehl('Shot SHOWUI filename="%s/Tasten_flammen"' % AUS)
        yield 4.0
    if "kelche" in SZENEN:
        # Heilkelch and Erntekelch: closed, found under a moth, measured, and how they look on the page
        def gross(name):
            befehl('Shot SHOWUI filename="%s/%s"' % (AUS, name))
        befehl("DisableAllScreenMessages")
        befehl("VaelFeuerast zu")
        befehl("VaelSaat blueht")
        befehl("VaelSaat kelchweg")
        befehl("VaelSaat kelchprobe")
        unreal.SystemLibrary.execute_console_command(welt, "ShowHUD", pc)
        pc.set_view_target_with_blend(spielkamera)
        befehl("VaelFeuerast seite 0")
        yield 2.0
        gross("Kelche_Seite_zu")
        yield 2.5
        befehl("VaelFeuerast schliessen")
        yield 2.0
        # a real moth and its rain
        befehl("VaelSpawn Taufalter 1")
        yield 35.0
        log("under the moth grew %d cups" % len(unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelRainBloom)))
        leeren()
        for b in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelRainBloom):
            b.destroy_actor()
        befehl("VaelSaat kelche")
        yield 3.0
        unreal.SystemLibrary.execute_console_command(welt, "ShowHUD", pc)
        stelle(430.0, 60.0, 40.0, 60.0, -10.0)
        yield 0.3
        yield from foto("Kelche_im_Regen")
        unreal.SystemLibrary.execute_console_command(welt, "ShowHUD", pc)
        pc.set_view_target_with_blend(spielkamera)
        befehl("VaelSaat pfluecken")
        yield 2.2
        gross("Kelche_gefunden")
        yield 3.0
        befehl("VaelErfahrung 60000")
        yield 4.0
        befehl("VaelSaat kelchprobe")
        unreal.SystemLibrary.execute_console_command(welt, "ShowHUD", pc)
        stelle(380.0, 60.0, 50.0, 0.0, 10.0)
        yield 1.0
        befehl("VaelSaat kelchprobe")
        yield 0.5
        yield from foto("Kelche_Heilung")
        unreal.SystemLibrary.execute_console_command(welt, "ShowHUD", pc)
        pc.set_view_target_with_blend(spielkamera)
        befehl("VaelFeuerast seite 0")
        yield 2.0
        gross("Kelche_Seite_offen")
        yield 3.0
        befehl("VaelFeuerast schliessen")
    if "pflanzen" in SZENEN:
        befehl("VaelFeuerast auf")
        befehl("VaelWeg licht")
        for pflanze, wahl, dauer in (("Glutdistel", 1, 5), ("Glutdistel", 2, 2), ("Harzkolben", 1, 1), ("Harzkolben", 2, 1), ("Funkenmohn", 1, 1), ("Funkenmohn", 2, 1), ("Firnglut", 1, 1), ("Firnglut", 2, 1), ("Glimmklee", 1, 3)):
            befehl("VaelFeuerast wahl_%s %d" % (pflanze, wahl))
            befehl("VaelHand beide " + pflanze)
            yield 4.0
            yield from gegner_vor(3, 430.0)
            if pflanze == "Funkenmohn":
                # the capsule comes down somewhere ahead: one after the other along the way
                for k, a in enumerate(gegner_vor.neu):
                    a.set_actor_location(figur.get_actor_location() + halt_da[0].get_forward_vector() * (450.0 + 350.0 * k), False, True)
            vor = stand()
            befehl("VaelFeuern beide %g" % dauer)
            stelle(-480.0, 330.0, 200.0, 210.0, 0.0)
            yield dauer * 0.8 + 0.3
            yield from foto("Pflanze_%s_%d" % (pflanze, wahl))
            if pflanze == "Harzkolben":
                befehl("VaelFeuerast flammen 1")
            yield 3.0
            log("%s %d: %s -> %s" % (pflanze, wahl, vor, stand()))
            befehl("VaelFeuern aus")
            raeumen()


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
