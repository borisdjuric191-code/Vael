"""Pictures of the six plants of 13.12.2026 in the running game (PIE, L_Vael): teleports the player to a placed plant, sets the
hour, then one close picture (own camera) and one through the game camera.
  set VAEL_PFLANZEN=Blasenfarn,Aschblase   (default: all six)
  set VAEL_STUNDEN=12,23                   hours of the day
  UnrealEditor.exe C:/Projekte/Vael/Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/floromant_pflanzen_bilder.py" -unattended
Nothing is saved. Pictures: Vael_Quellen/<Name>/05_unreal/<hour>_<nah|spiel>.png
"""
import math
import os
import time

import unreal

NAMEN = os.environ.get("VAEL_PFLANZEN", "Blasenfarn,Honigkanne,Schlundweide,Dracheneibluete,Wetterkerze,Aschblase").split(",")
STUNDEN = [float(h) for h in os.environ.get("VAEL_STUNDEN", "12,23").split(",")]
HOEHE = {"Blasenfarn": 150, "Honigkanne": 130, "Schlundweide": 300, "Dracheneibluete": 165, "Wetterkerze": 155, "Aschblase": 110}
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def log(t):
    unreal.log_warning("[FPBilder] " + t)


level.load_level("/Game/Vael/Maps/L_Vael")
descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
wanted = [d.guid for d in descs if "VaelHarvestable" in str(d.native_class) or any(n in str(d.label) for n in NAMEN)]
unreal.WorldPartitionBlueprintLibrary.load_actors(wanted)
ORT = {}
for a in actors.get_all_level_actors():
    if isinstance(a, unreal.VaelHarvestable):
        data = a.get_editor_property("data")
        for n in NAMEN:
            if data is not None and data.get_name() == "DA_Harvest_" + n:
                ORT.setdefault(n, a.get_actor_location())
auge0 = actors.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(0, 0, 0))
auge0.set_editor_property("is_spatially_loaded", False)
auge0.set_editor_property("tags", [unreal.Name("FPKamera")])
auge0.camera_component.set_mobility(unreal.ComponentMobility.MOVABLE)
log("places: %s" % {n: (round(v.x), round(v.y), round(v.z)) for n, v in ORT.items()})


def schritte():
    """Generator: every yield is the number of seconds to wait"""
    level.editor_request_begin_play()
    yield 60.0
    versatz = None
    for n in NAMEN:
        if n not in ORT:
            log("no place for " + n)
            continue
        o = ORT[n]
        erst = True
        for h in STUNDEN:
            welt = ues.get_game_world()
            pc = unreal.GameplayStatics.get_player_controller(welt, 0)
            befehl = lambda t: unreal.SystemLibrary.execute_console_command(welt, t, pc)
            if erst:
                befehl("God")
                befehl("VaelTeleport %d %d" % (o.x / 100 - 2, o.y / 100 - 2))
                yield 25.0
            befehl("VaelTimeSpeed 0")
            befehl("VaelTime %g" % h)
            befehl("VaelCorruption %d" % (80 if n == "Schlundweide" else 0))
            befehl("VaelWeather Klar")
            yield 8.0
            best = None
            for a in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelHarvestable):
                d = a.get_editor_property("data")
                if d is not None and d.get_name() == "DA_Harvest_" + n:
                    l = a.get_actor_location()
                    q = math.hypot(l.x - o.x, l.y - o.y)
                    if best is None or q < best[0]:
                        best = (q, l)
            if best is None:
                log(n + " is not streamed in")
                continue
            l, hoch = best[1], HOEHE[n]
            aus = "C:/Projekte/Vael_Quellen/%s/05_unreal" % n
            os.makedirs(aus, exist_ok=True)
            figur = unreal.GameplayStatics.get_player_pawn(welt, 0)
            if versatz is None:     # once, before our own camera takes over
                versatz = unreal.GameplayStatics.get_player_camera_manager(welt, 0).get_camera_location() - figur.get_actor_location()
            kamera = l + versatz
            for art in ("nah", "spiel"):
                ziel = "%s/%02d_%s.png" % (aus, int(h), art)
                if os.path.exists(ziel):
                    os.remove(ziel)
                if art == "nah":
                    # from the side of the game camera, flatter and closer
                    f = unreal.Vector(kamera.x - l.x, kamera.y - l.y, 0.0)
                    f = f.normal() if f.length() > 1.0 else unreal.Vector(-0.7, -0.7, 0)
                    mitte = l + unreal.Vector(0, 0, hoch * 0.5)
                    ort = l + f * (hoch * 2.3) + unreal.Vector(0, 0, hoch * 1.1)
                    figur.set_actor_hidden_in_game(True)
                else:
                    figur.set_actor_hidden_in_game(False)
                    ort = kamera
                    mitte = l
                # the camera comes along from the editor world (placed below, never saved) and is moved here
                auge = [c for c in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.CameraActor) if c.actor_has_tag("FPKamera")][0]
                auge.set_actor_location_and_rotation(ort, unreal.MathLibrary.find_look_at_rotation(ort, mitte), False, True)
                auge.camera_component.set_editor_property("constrain_aspect_ratio", False)
                auge.camera_component.set_editor_property("field_of_view", 45.0 if art == "nah" else 60.0)
                pc.set_view_target_with_blend(auge)
                yield 5.0
                unreal.AutomationLibrary.take_high_res_screenshot(1600, 900, ziel, auge)
                yield 6.0
                log("%s %s %s" % (n, h, "ok" if os.path.exists(ziel) else "NO PICTURE"))
                pc.set_view_target_with_blend(figur)
            erst = False


lauf = schritte()
state = {"weiter": time.time() + 20.0, "an": True}


def tick(delta):
    if not state["an"] or time.time() < state["weiter"]:
        return
    state["weiter"] = time.time() + 999.0     # the shot pumps Slate and calls this again
    try:
        state["weiter"] = time.time() + next(lauf)
        return
    except StopIteration:
        log("done")
    except Exception as e:  # noqa: BLE001
        log("ERROR %s" % e)
    state["an"] = False
    unreal.unregister_slate_post_tick_callback(handle)
    level.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(tick)
