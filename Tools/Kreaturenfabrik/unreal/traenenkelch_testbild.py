"""Tränenkelch in a dark scene, for the side-by-side check against 01_konzept/Traenenkelch_v2.png (Boris 2026-12-07:
nothing see-through may come out milky or solid). Full editor, nothing is saved:
  UnrealEditor.exe Vael.uproject -ExecutePythonScript="C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/traenenkelch_testbild.py"
Pictures: Vael_Quellen/Traenenkelch/05_unreal/<view>.png. Optional env VAEL_EV (fixed exposure, EV100, default 1.0).
"""
import os
import time

import unreal

MAP = "/Game/Vael/Maps/Test/L_Kreaturentest"
AUS = "C:/Projekte/Vael_Quellen/Traenenkelch/05_unreal"
EV = float(os.environ.get("VAEL_EV", "1.0"))
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
os.makedirs(AUS, exist_ok=True)

level.load_level(MAP)
for a in actors.get_all_level_actors():
    if isinstance(a, (unreal.DirectionalLight, unreal.SkyAtmosphere, unreal.SkeletalMeshActor, unreal.StaticMeshActor)):
        a.set_is_temporarily_hidden_in_editor(True)
    if isinstance(a, unreal.SkyLight):
        a.light_component.set_intensity(0.15)
        a.light_component.set_light_color(unreal.LinearColor(0.5, 0.65, 0.8, 1.0))

sm = unreal.load_asset("/Game/Vael/Requisiten/Aschenmark/Traenenkelch/SM_Traenenkelch")
pflanze = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0))
pflanze.static_mesh_component.set_static_mesh(sm)
# a faint cold rim light from behind, like the concept's dark studio
rand = actors.spawn_actor_from_class(unreal.SpotLight, unreal.Vector(-400, 150, 350), unreal.Rotator(0, -30, -20))
rand.spot_light_component.set_intensity(1500.0)
rand.spot_light_component.set_light_color(unreal.LinearColor(0.6, 0.75, 1.0, 1.0))
rand.spot_light_component.set_attenuation_radius(1200.0)
rand.spot_light_component.set_outer_cone_angle(50.0)


def kamera(loc, rot, fov):
    cam = actors.spawn_actor_from_class(unreal.CameraActor, loc, rot)
    c = cam.camera_component
    c.set_editor_property("field_of_view", fov)
    pp = c.get_editor_property("post_process_settings")
    pp.set_editor_property("override_auto_exposure_min_brightness", True)
    pp.set_editor_property("override_auto_exposure_max_brightness", True)
    pp.set_editor_property("auto_exposure_min_brightness", EV)
    pp.set_editor_property("auto_exposure_max_brightness", EV)
    c.set_editor_property("post_process_settings", pp)
    return cam


# camera on +X looking back along -X: the flower (Unreal -Y) is on the right, as in the concept
ALLE = [("seite", kamera(unreal.Vector(800, -40, 130), unreal.Rotator(0, 0, 180), 35.0)),
        ("bluete", kamera(unreal.Vector(190, -30, 165), unreal.Rotator(0, 0, 180), 40.0)),
        ("schraeg", kamera(unreal.Vector(380, -420, 170), unreal.Rotator(0, -4, 132), 38.0))]
# new materials compile their shaders first; until then they show the grey fallback (first try 07.12.)
WARTEN = float(os.environ.get("VAEL_WARTEN", "60"))   # seconds
# one view per run (only the first high-res shot of a run is written): env VAEL_ANSICHT
cams = [c for c in ALLE if c[0] == os.environ.get("VAEL_ANSICHT", "seite")]
state = {"start": None, "index": 0}


def tick(delta):
    frame = time.time()
    if state["start"] is None:
        state["start"] = frame
    t = frame - state["start"]
    i = state["index"]
    if i < len(cams) and t >= WARTEN + i * 4:
        label, cam = cams[i]
        unreal.AutomationLibrary.take_high_res_screenshot(1200, 1600, "%s/%s.png" % (AUS, label), camera=cam)
        state["index"] += 1
    if t >= WARTEN + len(cams) * 4 + 6:
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(tick)
