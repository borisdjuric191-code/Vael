"""A plant or fungus with its game logic (AVaelHarvestable) in a Simulate run of the editor, as a series of pictures.
Generalised from traenenkelch_spieltest.py (2026-12-07) for the plants that come one after the other.
  set VAEL_NAME=Pfeifenmorchel  (data /Game/Vael/Nature/DA_Harvest_<Name>, pictures Vael_Quellen/<Name>/05_unreal/spiel_<n>.png)
  set VAEL_WETTER=STORM         (optional: weather of the region once Simulate runs, e.g. STORM, WIND, RAIN)
  set VAEL_DUNKEL=1             (optional: night look, sun off)
  set VAEL_ABSTAND / VAEL_HOEHE / VAEL_ZIEL_HOEHE   camera distance and heights in cm (model space)
  set VAEL_BILDER / VAEL_TAKT   number of pictures and seconds between them
  UnrealEditor.exe Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/pflanze_spieltest.py" -unattended
The scene is set up in the editor world before Simulate copies it; nothing is saved.
"""
import glob
import os
import shutil
import time

import unreal

E = os.environ.get
NAME = E("VAEL_NAME", "Pfeifenmorchel")
MAP = "/Game/Vael/Maps/Test/L_Kreaturentest"
AUS = "C:/Projekte/Vael_Quellen/%s/05_unreal" % NAME
SHOTS = "C:/Projekte/Vael/Saved/Screenshots/WindowsEditor"
WARTEN = float(E("VAEL_WARTEN", "60"))
BILDER = int(E("VAEL_BILDER", "8"))
TAKT = float(E("VAEL_TAKT", "0.5"))
WETTER = E("VAEL_WETTER", "")
DUNKEL = E("VAEL_DUNKEL", "") == "1"
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def log(t):
    unreal.log("[Vael] " + t)


for alt in glob.glob(SHOTS + "/*.png"):
    os.remove(alt)
level.load_level(MAP)
for a in actors.get_all_level_actors():
    if isinstance(a, unreal.SkeletalMeshActor):
        a.set_actor_hidden_in_game(True)
    if DUNKEL:
        if isinstance(a, (unreal.DirectionalLight, unreal.SkyAtmosphere)):
            a.set_actor_hidden_in_game(True)
            if isinstance(a, unreal.DirectionalLight):
                a.light_component.set_visibility(False)
        if isinstance(a, unreal.SkyLight):
            a.light_component.set_intensity(0.1)
    if isinstance(a, unreal.StaticMeshActor) and a.get_actor_location().z > 1.0:
        a.set_actor_hidden_in_game(True)   # reference cube and props; the floor stays
pflanze = actors.spawn_actor_from_class(unreal.VaelHarvestable, unreal.Vector(0, 0, 0))
pflanze.set_editor_property("data", unreal.load_asset("/Game/Vael/Nature/DA_Harvest_%s" % NAME))
pp = actors.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
pp.set_editor_property("unbound", True)
s = pp.get_editor_property("settings")
s.set_editor_property("override_auto_exposure_min_brightness", True)
s.set_editor_property("override_auto_exposure_max_brightness", True)
s.set_editor_property("auto_exposure_min_brightness", 1.0)
s.set_editor_property("auto_exposure_max_brightness", 1.0)
pp.set_editor_property("settings", s)
state = {"start": time.time(), "phase": "laden", "bild": 0, "naechstes": 0.0, "wetter": False}


def tick(delta):
    jetzt = time.time() - state["start"]
    if state["phase"] == "laden" and jetzt > 5.0:
        ues.set_level_viewport_camera_info(unreal.Vector(300, 0, 60), unreal.Rotator(0, -5, 180))
        level.editor_play_simulate()
        state["phase"] = "warten"
        state["naechstes"] = jetzt + WARTEN
        return
    if state["phase"] == "warten" and WETTER and not state["wetter"] and jetzt > 12.0:
        # the storm needs its time to rise (and the fungus to hear it) while the shaders compile
        state["wetter"] = True
        welt = ues.get_game_world()
        for r in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelRegion):
            r.set_weather(getattr(unreal.VaelWeather, WETTER))
            log("Wetter %s in %s" % (WETTER, r.get_name()))
    if state["phase"] == "warten" and jetzt >= state["naechstes"]:
        welt = ues.get_game_world()
        if state["bild"] == 0:
            kamera(welt)
        # only the first HighResShot of an editor session is written (07.12.); the plain shot works every time
        unreal.SystemLibrary.execute_console_command(welt, "HighResShot 1600x900" if state["bild"] == 0 else "Shot")
        state["bild"] += 1
        state["naechstes"] = jetzt + TAKT
        if state["bild"] >= BILDER:
            state["phase"] = "ende"
            state["naechstes"] = jetzt + 6.0
        return
    if state["phase"] == "ende" and jetzt >= state["naechstes"]:
        state["phase"] = "aus"
        try:
            os.makedirs(AUS, exist_ok=True)
            for i, p in enumerate(sorted(glob.glob(SHOTS + "/*.png"))):
                shutil.copy(p, "%s/spiel_%d.png" % (AUS, i))
            log("Bilder: %d" % len(glob.glob(SHOTS + "/*.png")))
        finally:
            unreal.unregister_slate_post_tick_callback(handle)
            level.editor_request_end_play()
            unreal.SystemLibrary.quit_editor()


def kamera(welt):
    """from the model's +X side whatever way the plant was turned (VaryModel turns every one by its place)"""
    for a in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelHarvestable):
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            if c.get_name() == "Model":
                m = c.get_world_transform()
                ort = m.transform_location(unreal.Vector(float(E("VAEL_ABSTAND", "160")), 0.0, float(E("VAEL_HOEHE", "45"))))
                blick = unreal.MathLibrary.find_look_at_rotation(
                    ort, m.transform_location(unreal.Vector(0.0, 0.0, float(E("VAEL_ZIEL_HOEHE", "30")))))
                ues.set_level_viewport_camera_info(ort, blick)
                log("Kamera %s -> %s" % (ort, blick))
                return


def sicher(delta):
    # one error must not hang the editor (07.12.: a failing tick repeated until the timeout)
    try:
        tick(delta)
    except Exception as e:
        unreal.log_error("[Vael] Spieltest: %s" % e)
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(sicher)
