"""Test of the Floromant's seeds in the running game (PIE, L_Vael): what enemies drop before and after plants have bloomed, the
sow page and a bed of the Glutkammer with pictures. The save game is kept aside and put back.
  UnrealEditor.exe C:/Projekte/Vael/Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/saat_probe.py" -unattended
Log: [SaatProbe]; pictures: Vael_Quellen/Saatprobe
"""
import os
import shutil
import time

import unreal

ORT = os.environ.get("VAEL_ORT", "1040,1077")
AUS = "C:/Projekte/Vael_Quellen/Saatprobe"
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
os.makedirs(AUS, exist_ok=True)
STAND = "C:/Projekte/Vael/Saved/SaveGames/VaelGruppe.sav"
BEISEITE = AUS + "/VaelGruppe_vor_den_Bildern.sav"
if os.path.exists(STAND):
    shutil.copy2(STAND, BEISEITE)


def log(t):
    unreal.log_warning("[SaatProbe] " + t)


level.load_level("/Game/Vael/Maps/L_Vael")
auge0 = actors.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(0, 0, 0))
auge0.set_editor_property("is_spatially_loaded", False)
auge0.set_editor_property("tags", [unreal.Name("FPKamera")])
auge0.camera_component.set_mobility(unreal.ComponentMobility.MOVABLE)


# read before the game starts: the asset library answers nothing while it runs
stoffe = [unreal.load_asset(p) for p in unreal.EditorAssetLibrary.list_assets("/Game/Vael/Items/Materials", False)]


def schritte():
    """Generator: every yield is the number of seconds to wait"""
    level.editor_request_begin_play()
    yield 60.0
    welt = ues.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(welt, 0)
    befehl = lambda t: unreal.SystemLibrary.execute_console_command(welt, t, pc)
    for t in ("God", "VaelTimeSpeed 0", "VaelWeather Klar", "VaelTime 12", "VaelKlasse Floromant Frau"):
        befehl(t)
    yield 5.0
    figur = unreal.GameplayStatics.get_player_pawn(welt, 0)
    beutel = lambda: figur.get_component_by_class(unreal.VaelMaterialBag)
    tasche = lambda: {s.get_name().replace("DA_Material_", ""): beutel().get_count(s) for s in stoffe if isinstance(s, unreal.VaelMaterial)}

    def jagd(wer, zahl):
        """Spawns and kills, returns what came into the bag"""
        befehl("VaelTeleport %s %s" % tuple(ORT.split(",")))
        yield 4.0
        vorher = tasche()
        for d in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelMaterialDrop):
            d.destroy_actor()
        for _ in range(3):
            befehl("VaelSpawn %s %d" % (wer, zahl // 3))
            yield 1.5
            befehl("VaelKillAll")
            yield 3.0
        nachher = tasche()
        boden = {}
        for d in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelMaterialDrop):
            n = str(d.get_editor_property("model").static_mesh.get_name())
            boden[n] = boden.get(n, 0) + 1
        gear = len(unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelItemDrop))
        log("%d x %s gave %s, on the ground %s, gear %d" % (zahl, wer, {k: n - vorher.get(k, 0) for k, n in nachher.items() if n != vorher.get(k, 0)}, boden, gear))

    befehl("VaelSaat stand")
    yield from jagd("Glutkriecher", 24)
    befehl("VaelSaat alles")
    befehl("VaelSaat blueht")
    yield 2.0
    yield from jagd("Glutkriecher", 24)
    yield from jagd("Prediger", 12)
    yield from jagd("Koenigin", 3)
    befehl("VaelKlasse Magier Frau")
    yield 4.0
    figur = unreal.GameplayStatics.get_player_pawn(welt, 0)
    log("as a mage, for comparison:")
    yield from jagd("Glutkriecher", 24)
    yield from jagd("Koenigin", 3)
    befehl("VaelKlasse Floromant Frau")
    yield 4.0
    figur = unreal.GameplayStatics.get_player_pawn(welt, 0)
    yield from jagd("Prediger", 12)
    if os.environ.get("VAEL_NUR_BEUTE"):
        return
    befehl("VaelWurzelpfad Glutkammer")
    yield 25.0
    log("at %s" % (figur.get_actor_location(),))
    befehl("VaelSaat alles")

    def bild(name):
        # with the interface, as the player sees it
        ziel = "%s/%s.png" % (AUS, name)
        if os.path.exists(ziel):
            os.remove(ziel)
        befehl('Shot SHOWUI filename="%s"' % ziel)
        return ziel

    yield 8.0
    befehl("VaelBeet 14")
    yield 4.0
    bild("Saeseite")
    yield 4.0
    befehl("VaelMenuOk")
    yield 3.0
    for n in ("Schnappwurz", "Wachbeere", "Schweigedorn", "Mondtraufe"):
        befehl("VaelBeet " + n)
        yield 0.5
    beete = lambda: list(unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelSownPlant))
    log("sown %s" % [(str(b.get_name()), b.get_actor_location().to_tuple()) for b in beete()])
    yield 9.0
    auge = [c for c in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.CameraActor) if c.actor_has_tag("FPKamera")][0]
    auge.camera_component.set_editor_property("constrain_aspect_ratio", False)
    auge.camera_component.set_editor_property("field_of_view", 50.0)
    for b in beete():
        p = b.get_actor_location()
        q = p + (figur.get_actor_location() - p).normal() * 330.0
        q.z = p.z + 190.0
        auge.set_actor_location_and_rotation(q, unreal.MathLibrary.find_look_at_rotation(q, p + unreal.Vector(0, 0, 60)), False, True)
        pc.set_view_target_with_blend(auge)
        yield 4.0
        ziel = "%s/Beet_%s.png" % (AUS, str(b.get_component_by_class(unreal.StaticMeshComponent).static_mesh.get_name()))
        if os.path.exists(ziel):
            os.remove(ziel)
        unreal.AutomationLibrary.take_high_res_screenshot(1280, 960, ziel, auge)
        yield 4.0
    befehl("VaelSaat stand")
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
