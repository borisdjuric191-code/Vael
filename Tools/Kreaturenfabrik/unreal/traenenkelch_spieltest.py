"""Tränenkelch with its game logic (AVaelHarvestable + UVaelTearDripComponent: dancing heart light, drops, rings), in a
dark Simulate run of the editor; a series of pictures one second apart shows the drops falling and the heart wandering.
  UnrealEditor.exe Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/traenenkelch_spieltest.py" -unattended
The scene is set up in the editor world before Simulate copies it (Python cannot spawn deferred into the game world);
nothing is saved. Pictures: Vael_Quellen/Traenenkelch/05_unreal/spiel_<n>.png
"""
import glob
import os
import shutil
import time

import unreal

MAP = "/Game/Vael/Maps/Test/L_Kreaturentest"
AUS = "C:/Projekte/Vael_Quellen/Traenenkelch/05_unreal"
SHOTS = "C:/Projekte/Vael/Saved/Screenshots/WindowsEditor"
WARTEN = float(os.environ.get("VAEL_WARTEN", "60"))
BILDER = 5
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def log(t):
    unreal.log("[Vael] " + t)


for alt in glob.glob(SHOTS + "/*.png"):
    os.remove(alt)
level.load_level(MAP)
for a in actors.get_all_level_actors():
    if isinstance(a, (unreal.DirectionalLight, unreal.SkyAtmosphere, unreal.SkeletalMeshActor)):
        a.set_actor_hidden_in_game(True)
        if isinstance(a, unreal.DirectionalLight):
            a.light_component.set_visibility(False)
    if isinstance(a, unreal.SkyLight):
        a.light_component.set_intensity(0.1)
    if isinstance(a, unreal.StaticMeshActor) and a.get_actor_location().z > 1.0:
        a.set_actor_hidden_in_game(True)   # reference cube and props; the floor stays, the heart lights it
pflanze = actors.spawn_actor_from_class(unreal.VaelHarvestable, unreal.Vector(0, 0, 0))
pflanze.set_editor_property("data", unreal.load_asset("/Game/Vael/Nature/DA_Harvest_Traenenkelch"))
pp = actors.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
pp.set_editor_property("unbound", True)
s = pp.get_editor_property("settings")
s.set_editor_property("override_auto_exposure_min_brightness", True)
s.set_editor_property("override_auto_exposure_max_brightness", True)
s.set_editor_property("auto_exposure_min_brightness", 1.0)
s.set_editor_property("auto_exposure_max_brightness", 1.0)
pp.set_editor_property("settings", s)
state = {"start": time.time(), "phase": "laden", "bild": 0, "naechstes": 0.0}


def tick(delta):
    jetzt = time.time() - state["start"]
    if state["phase"] == "laden" and jetzt > 5.0:
        # camera on +X looking back: the flower (model -Y) on the right, as in the concept
        ues.set_level_viewport_camera_info(unreal.Vector(820, -40, 140), unreal.Rotator(0, -2, 180))
        level.editor_play_simulate()
        state["phase"] = "warten"
        state["naechstes"] = jetzt + WARTEN
        return
    if state["phase"] == "warten" and jetzt >= state["naechstes"]:
        welt = ues.get_game_world()
        if state["bild"] == 0:
            kamera(welt)
        # only the first HighResShot of an editor session is written (07.12.); the plain shot works every time
        unreal.SystemLibrary.execute_console_command(welt, "HighResShot 1600x900" if state["bild"] == 0 else "Shot")
        state["bild"] += 1
        state["naechstes"] = jetzt + 1.0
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
    """from the flower's side whatever way the plant was turned (VaryModel turns every one by its place)"""
    for a in unreal.GameplayStatics.get_all_actors_of_class(welt, unreal.VaelHarvestable):
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            if c.get_name() == "Model":
                m = c.get_world_transform()
                ort = m.transform_location(unreal.Vector(float(os.environ.get("VAEL_ABSTAND", "430")), -30.0, 150.0))
                blick = unreal.MathLibrary.find_look_at_rotation(ort, m.transform_location(unreal.Vector(0.0, -30.0, 130.0)))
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
