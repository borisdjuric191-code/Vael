"""Pictures of the compendium page in the running game (PIE): researches everything, opens the page, turns to each entry.
  set VAEL_EINTRAEGE=Blasenfarn,Wetterkerze     (subject ids)
  UnrealEditor.exe C:/Projekte/Vael/Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/kompendium_bilder.py" -unattended -nosplash -VaelNoSave
Nothing is saved. Pictures: Saved/Kompendium/<subject>.png
"""
import os
import time

import unreal

NAMEN = os.environ.get("VAEL_EINTRAEGE", "Blasenfarn,Honigkanne,Schlundweide,Dracheneibluete,Wetterkerze").split(",")
AUS = "C:/Projekte/Vael/Saved/Kompendium"
os.makedirs(AUS, exist_ok=True)
BUECHER = [unreal.VaelCompendiumBook.BESTIARY, unreal.VaelCompendiumBook.HERBARIUM, unreal.VaelCompendiumBook.FUNGI, unreal.VaelCompendiumBook.STONES]
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
log = lambda t: unreal.log_warning("[Kompendium] %s" % t)

alle = [unreal.load_asset(p) for p in unreal.EditorAssetLibrary.list_assets("/Game/Vael/Compendium")]
alle = [a for a in alle if isinstance(a, unreal.VaelCompendiumEntry)]
alle.sort(key=lambda a: (BUECHER.index(a.get_editor_property("book")), a.get_editor_property("sort_order")))
LISTE = [str(a.get_editor_property("subject_id")) for a in alle]
log("%d entries" % len(LISTE))
level.load_level("/Game/Vael/Maps/L_Vael")


def schritte():
    level.editor_request_begin_play()
    yield 45.0
    welt = ues.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(welt, 0)
    befehl = lambda t: unreal.SystemLibrary.execute_console_command(welt, t, pc)
    befehl("VaelResearch Alle 4")
    yield 1.0
    befehl("VaelMenue Kompendium")
    yield 3.0
    eingabe = [e for e in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem) if not e.get_name().startswith("Default__")][-1]
    aktion = [a for a in unreal.ObjectIterator(unreal.InputAction) if a.get_name() == "IA_MenuNavigate" and pc.get_path_name() in a.get_path_name()]
    log("actions %d" % len(aktion))
    platz = 0
    for n in sorted(NAMEN, key=LISTE.index):
        while platz < LISTE.index(n):
            eingabe.inject_input_vector_for_action(aktion[0], unreal.Vector(-1, 0, 0), [], [])
            platz += 1
            yield 0.45
        yield 1.0
        ziel = "%s/%s.png" % (AUS, n)
        if os.path.exists(ziel):
            os.remove(ziel)
        unreal.AutomationLibrary.take_high_res_screenshot(1920, 1080, ziel)
        yield 5.0
        log("%s %s" % (n, "ok" if os.path.exists(ziel) else "NO PICTURE"))


lauf = schritte()
state = {"weiter": time.time() + 15.0}


def tick(delta):
    if time.time() < state["weiter"]:
        return
    state["weiter"] = time.time() + 999.0
    try:
        state["weiter"] = time.time() + next(lauf)
        return
    except StopIteration:
        log("done")
    except Exception as e:  # noqa: BLE001
        log("ERROR %s" % e)
    unreal.unregister_slate_post_tick_callback(handle)
    level.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(tick)
