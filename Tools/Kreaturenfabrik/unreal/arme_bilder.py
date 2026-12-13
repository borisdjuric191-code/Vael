"""Pictures of the Floromant's plant arms in the running game (PIE, L_Vael): hands at rest and firing at an enemy, and the tower.
The level is never saved; the game writes its save while it runs, so that file is kept aside and put back.
  set VAEL_ARME=Russrose:s,Russrose:l     light form id and form (s shadow, l light)
  set VAEL_STUNDE=12
  set VAEL_ORT=1040,1077                  metres
  set VAEL_SZENEN=ruhe,feuer,tipp,turm
  UnrealEditor.exe C:/Projekte/Vael/Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/arme_bilder.py" -unattended
Pictures: Vael_Quellen/Pflanzenarme/<Id>_<form>_<scene>.png
"""
import os
import shutil
import time

import unreal

ARME = [p.split(":") for p in os.environ.get("VAEL_ARME", "Russrose:s").split(",")]
STUNDE = float(os.environ.get("VAEL_STUNDE", "12"))
ORT = os.environ.get("VAEL_ORT", "1040,1077")
SZENEN = os.environ.get("VAEL_SZENEN", "ruhe,feuer,turm").split(",")
GEGNER = os.environ.get("VAEL_GEGNER", "spinne")
AUS = "C:/Projekte/Vael_Quellen/Pflanzenarme"
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
os.makedirs(AUS, exist_ok=True)
STAND = "C:/Projekte/Vael/Saved/SaveGames/VaelGruppe.sav"
BEISEITE = AUS + "/VaelGruppe_vor_den_Bildern.sav"
if os.path.exists(STAND):
    shutil.copy2(STAND, BEISEITE)


def log(t):
    unreal.log_warning("[ArmBilder] " + t)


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
    for t in ("God", "VaelTimeSpeed 0", "VaelWeather Klar", "VaelCorruption 0", "VaelKlasse Floromant Frau"):
        befehl(t)
    yield 5.0
    befehl("VaelTeleport %s %s" % tuple(ORT.split(",")))
    yield 25.0
    figur = unreal.GameplayStatics.get_player_pawn(welt, 0)
    log("player %s at %s" % (figur.get_name(), figur.get_actor_location()))
    auge = [c for c in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.CameraActor) if c.actor_has_tag("FPKamera")][0]
    auge.camera_component.set_editor_property("constrain_aspect_ratio", False)
    auge.camera_component.set_editor_property("field_of_view", 40.0)

    def stelle(vorn, rechts, hoch, ziel_vorn=0.0, ziel_hoch=20.0):
        """Camera relative to the figure in cm, looking at a point before it"""
        p, v, r = figur.get_actor_location(), figur.get_actor_forward_vector(), figur.get_actor_right_vector()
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

    for n, form in ARME:
        kurz = n + ("_Schatten" if form == "s" else "_Licht")
        # back to the place each time: whoever falls wakes up in the camp, where nothing fires
        befehl("VaelTeleport %s %s" % tuple(ORT.split(",")))
        yield 3.0
        befehl("VaelWeg " + ("schatten" if form == "s" else "licht"))
        befehl("VaelHand beide " + n)
        befehl("VaelWeather Klar")
        befehl("VaelTime %g" % STUNDE)
        yield 4.0
        teile = {}
        for c in figur.get_components_by_class(unreal.StaticMeshComponent):
            if c.static_mesh is not None and "Pflanzenarm" in c.static_mesh.get_path_name():
                teile[c.static_mesh.get_name()] = teile.get(c.static_mesh.get_name(), 0) + 1
        log("%s at %s parts: %s" % (kurz, figur.get_actor_location().to_tuple(), teile))
        if "ruhe" in SZENEN:
            stelle(330.0, 110.0, 80.0, 0.0, 40.0)
            yield 3.0
            z = bild(kurz + "_ruhe")
            yield 4.0
            log("%s %s" % (os.path.basename(z), "ok" if os.path.exists(z) else "NO PICTURE"))
        pc.set_view_target_with_blend(figur)
        if "feuer" in SZENEN or "tipp" in SZENEN:
            wesen = lambda: list(unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelCreature))
            vorher = set(a.get_name() for a in wesen())
            befehl("VaelSpawn %s 3" % GEGNER)
            yield 1.5
            gegner = [a for a in wesen() if a.get_name() not in vorher]
            # three dummies in a fan before her, so every arm has someone to hit (only these are removed again)
            p, v, r = figur.get_actor_location(), figur.get_actor_forward_vector(), figur.get_actor_right_vector()
            for k, a in enumerate(gegner):
                a.set_editor_property("custom_time_dilation", 0.02)     # they stand nearly still and don't strike back
                a.set_actor_location(p + v * (430.0 + 60.0 * (k % 2)) + r * (170.0 * (k - 1)) + unreal.Vector(0, 0, 40.0), False, True)
            stand = lambda: [(a.get_name().split("_")[0], round(a.get_health()), str(a.get_status_text())) for a in gegner if unreal.SystemLibrary.is_valid(a)]
            log("%s before %s" % (kurz, stand()))
            for szene, sekunden, warte in (("tipp", 0.1, 0.9), ("feuer", 0.0, 1.6)):
                if szene not in SZENEN:
                    continue
                befehl("VaelFeuern beide %g" % sekunden)
                stelle(-330.0, 330.0, 190.0, 230.0, 0.0)
                yield warte
                z = bild(kurz + "_" + szene)
                yield 2.0
                log("%s %s %s" % (os.path.basename(z), "ok" if os.path.exists(z) else "NO PICTURE", stand()))
                befehl("VaelFeuern aus")
                yield 1.5
                z = bild(kurz + "_" + szene + "_danach")
                yield 2.0
                log("%s after %s" % (kurz, stand()))
            for a in gegner:
                if unreal.SystemLibrary.is_valid(a):
                    a.destroy_actor()
            pc.set_view_target_with_blend(figur)
            yield 2.0
        if "probe" in SZENEN:
            # what the arm does, in numbers (Milchstern: blows with and without starlight, the curse leaps behind her; Hain: corruption)
            def puppen(orte):
                alle = lambda: list(unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelCreature))
                da = set(a.get_name() for a in alle())
                befehl("VaelSpawn %s %d" % (GEGNER, len(orte)))
                yield 1.5
                puppen.neu = [a for a in alle() if a.get_name() not in da]
                p, v = figur.get_actor_location(), figur.get_actor_forward_vector()
                for a, vorn in zip(puppen.neu, orte):
                    a.set_editor_property("custom_time_dilation", 0.02)
                    a.set_actor_location(p + v * vorn + unreal.Vector(0, 0, 40.0), False, True)
            lebt = lambda: [round(a.get_health(), 1) for a in puppen.neu if unreal.SystemLibrary.is_valid(a)]
            zonen = lambda: [[round(z.get_distance_to(a)) for a in puppen.neu if unreal.SystemLibrary.is_valid(a)]
                             for z in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelArmZone)]
            def weg():
                for a in puppen.neu:
                    if unreal.SystemLibrary.is_valid(a):
                        a.destroy_actor()
            if n == "Milchstern" and form == "l":
                for mit in (False, True):
                    yield from puppen([450.0])
                    if mit:
                        befehl("VaelHand beide Milchstern")
                        yield 2.0
                        befehl("VaelFeuern beide 0.5")
                        yield 2.0
                    befehl("VaelHand beide Windhalm")
                    yield 2.0
                    for _ in range(4):
                        vor = lebt()
                        befehl("VaelFeuern links 0.1")
                        yield 1.0
                        log("probe starlight %s zones %s: %s -> %s" % (mit, zonen(), vor, lebt()))
                    weg()
                    yield 1.0
                befehl("VaelHand beide " + n)
                yield 3.0
            elif n == "Milchstern":
                # one ahead, worn down first, one beside her and out of the cone: only the leap can reach that one
                yield from puppen([450.0, 450.0])
                puppen.neu[1].set_actor_location(figur.get_actor_location() + figur.get_actor_forward_vector() * 350.0
                                                 + figur.get_actor_right_vector() * 480.0 + unreal.Vector(0, 0, 40.0), False, True)
                befehl("VaelHand beide Windhalm")
                yield 2.0
                for _ in range(60):
                    if not lebt() or lebt()[0] < 25.0:
                        break
                    befehl("VaelFeuern links 0.1")
                    yield 0.8
                befehl("VaelHand beide " + n)
                yield 12.0
                for _ in range(14):
                    log("probe curse: health ahead, beside %s, zones (distances) %s" % (lebt(), zonen()))
                    if lebt() and lebt()[0] > 0.0:
                        befehl("VaelFeuern beide 0.1")
                    yield 1.2
                weg()
                befehl("VaelHand beide " + n)
                yield 2.0
            elif n == "Hainschoessling" and form == "l":
                befehl("VaelCorruption 50")
                yield 1.0
                for _ in range(5):
                    werte = [round(r.get_corruption(), 2) for r in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelRegion)] if hasattr(unreal.VaelRegion, "get_corruption") else "?"
                    log("probe cleanse: corruption %s, circles %d" % (werte, len(unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelArmZone))))
                    befehl("VaelFeuern beide 1.5")
                    yield 2.5
                befehl("VaelCorruption 0")
        if "turm" in SZENEN:
            alt = set(a.get_name() for a in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelPlantTower))
            befehl("VaelTurm rechts")
            yield 4.0
            neu = [a for a in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelPlantTower) if a.get_name() not in alt]
            if not neu:
                log("%s: no tower" % kurz)
            else:
                o = neu[0].get_actor_location()
                weg = (figur.get_actor_location() - o)
                weg = unreal.Vector(weg.x, weg.y, 0.0).normal()
                ort = o + weg * 520.0 + unreal.Vector(0, 0, 190.0)
                auge.set_actor_location_and_rotation(ort, unreal.MathLibrary.find_look_at_rotation(ort, o + unreal.Vector(0, 0, 130.0)), False, True)
                pc.set_view_target_with_blend(auge)
                figur.set_actor_hidden_in_game(True)
                yield 4.0
                z = bild(kurz + "_turm")
                yield 4.0
                log("%s %s" % (os.path.basename(z), "ok" if os.path.exists(z) else "NO PICTURE"))
                neu[0].destroy_actor()
                figur.set_actor_hidden_in_game(False)
                pc.set_view_target_with_blend(figur)
            yield 6.0

    if "menue" in SZENEN:
        # the shelf of the Keimgeflecht: first page, then rolled down to the last row, the last plant carried to the strand
        befehl("VaelMenue Formeln")
        yield 4.0
        z = bild("Menue_oben")
        yield 4.0
        for _ in range(12):
            befehl("VaelKeim 0 1")
            yield 0.2
        yield 2.0
        z = bild("Menue_unten")
        yield 4.0
        befehl("VaelKeim 0 0 1")
        yield 2.0
        z = bild("Menue_tragen")
        yield 4.0
        c = pc.get_editor_property("keim_cursor") if hasattr(pc, "keim_cursor") else None
        log("menu %s" % c)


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
