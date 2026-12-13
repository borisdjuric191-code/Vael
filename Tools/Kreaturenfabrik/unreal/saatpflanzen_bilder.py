"""Pictures of the sown plants in the running game (PIE, L_Vael): each one stands on the ash ground as in the seed garden
(cheat VaelSaatbild, never in the save) and once as the Floromant's fighting plant (VaelPflanze). The level is never saved; the game writes its save while it runs, so that file is kept aside and put back.
  set VAEL_PFLANZEN=Glimmklee:s,Schlotwinde:l   light form id and form (s shadow, l light); default: the nine of 13.12.2026
  set VAEL_STUNDEN=12,23
  set VAEL_ORT=x,y                              metres
  UnrealEditor.exe C:/Projekte/Vael/Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/saatpflanzen_bilder.py" -unattended
Pictures: Vael_Quellen/Saatpflanzen_Schatten/<Name>_<garten|kampf>_<hour>.png
"""
import os
import shutil
import time

import unreal

ALLE = "Glimmklee:s,Funkenmohn:s,Taublatt:s,Windhalm:s,Russrose:s,Milchstern:s,Hainschoessling:s,Schlotwinde:s,Schlotwinde:l"
PFLANZEN = [p.split(":") for p in os.environ.get("VAEL_PFLANZEN", ALLE).split(",")]
STUNDEN = [float(h) for h in os.environ.get("VAEL_STUNDEN", "12,23").split(",")]
ORT = os.environ.get("VAEL_ORT", "")
ARTEN = os.environ.get("VAEL_ARTEN", "garten,kampf").split(",")
HOEHE = {"Glimmklee": 45, "Funkenmohn": 90, "Taublatt": 60, "Windhalm": 130, "Russrose": 85, "Milchstern": 95, "Hainschoessling": 70, "Schlotwinde": 150}
AUS = "C:/Projekte/Vael_Quellen/Saatpflanzen_Schatten"
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
os.makedirs(AUS, exist_ok=True)
STAND = "C:/Projekte/Vael/Saved/SaveGames/VaelGruppe.sav"
BEISEITE = AUS + "/VaelGruppe_vor_den_Bildern.sav"
if os.path.exists(STAND):
    shutil.copy2(STAND, BEISEITE)


def log(t):
    unreal.log_warning("[SaatBilder] " + t)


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
    befehl("God")
    befehl("VaelTimeSpeed 0")
    befehl("VaelWeather Klar")
    befehl("VaelCorruption 0")
    if ORT:
        befehl("VaelTeleport %s %s" % tuple(ORT.split(",")))
        yield 25.0
    figur = unreal.GameplayStatics.get_player_pawn(welt, 0)
    log("player at %s" % figur.get_actor_location())
    klassen = {"garten": "VaelSownPlant", "kampf": "VaelPlant"}
    for n, form in PFLANZEN:
        for art in ARTEN:
            klasse = getattr(unreal, klassen[art])
            alt = set(a.get_name() for a in unreal.GameplayStatics.get_all_actors_of_class(welt, klasse))
            wort = "schatten" if form == "s" else "licht"
            befehl("%s %s 3 %s" % ("VaelSaatbild" if art == "garten" else "VaelPflanze", n, wort))
            yield 3.0
            neu = [a for a in unreal.GameplayStatics.get_all_actors_of_class(welt, klasse) if a.get_name() not in alt]
            if not neu:
                log("%s %s %s: NOT THERE" % (n, wort, art))
                continue
            pflanze, hoch = neu[0], HOEHE[n]
            l = pflanze.get_actor_location() - unreal.Vector(0, 0, 50.0 if art == "kampf" else 0.0)    # its capsule stands 50 above the ground
            for c in pflanze.get_components_by_class(unreal.StaticMeshComponent):
                if c.static_mesh is not None and not isinstance(c, unreal.InstancedStaticMeshComponent):
                    o, e, _ = unreal.SystemLibrary.get_component_bounds(c)
                    log("%s %s: %s, %s, overlay %s, foot %.0f top %.0f" % (n, art, c.static_mesh.get_name(), [m.get_base_material().get_name() for m in c.get_materials()],
                                                                        c.get_editor_property("overlay_material"), o.z - e.z - l.z, o.z + e.z - l.z))
            figur.set_actor_hidden_in_game(True)
            f = (figur.get_actor_location() - l)
            f = unreal.Vector(f.x, f.y, 0.0).normal()
            weit = max(hoch, 70)
            ort = l + f * (weit * 2.4) + unreal.Vector(0, 0, weit * 1.0)
            mitte = l + unreal.Vector(0, 0, hoch * 0.45)
            auge = [c for c in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.CameraActor) if c.actor_has_tag("FPKamera")][0]
            auge.set_actor_location_and_rotation(ort, unreal.MathLibrary.find_look_at_rotation(ort, mitte), False, True)
            auge.camera_component.set_editor_property("constrain_aspect_ratio", False)
            auge.camera_component.set_editor_property("field_of_view", 42.0)
            for h in STUNDEN:
                befehl("VaelWeather Klar")
                befehl("VaelTime %g" % h)
                pc.set_view_target_with_blend(auge)
                yield 5.0
                name = n if form == "l" else n + "_Schatten"
                ziel = "%s/%s_%s_%02d.png" % (AUS, name, art, int(h))
                if os.path.exists(ziel):
                    os.remove(ziel)
                unreal.AutomationLibrary.take_high_res_screenshot(1280, 960, ziel, auge)
                yield 5.0
                log("%s %s" % (os.path.basename(ziel), "ok" if os.path.exists(ziel) else "NO PICTURE"))
            if unreal.SystemLibrary.is_valid(pflanze):
                pflanze.destroy_actor()
            pc.set_view_target_with_blend(figur)
            figur.set_actor_hidden_in_game(False)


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
