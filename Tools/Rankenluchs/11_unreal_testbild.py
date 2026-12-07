"""Rankenluchs (and its larger kin) in the Unreal renderer: a row of skeletal meshes, each playing one clip, in a
Simulate run of L_Kreaturentest; a few pictures from the side and from the game camera's angle.
  set VAEL_TIERE=/Game/Vael/Kreaturen/Rankenluchs/SK_Rankenluchs:A_Rankenluchs_Laufen,A_Rankenluchs_Rennen,A_Rankenluchs_Stehen_Idle
  set VAEL_AUS=C:/Users/boris/Desktop/Vael_Rankenluchs/vorschau/unreal
  UnrealEditor.exe Vael.uproject -ExecCmds="py C:/Projekte/Vael/Tools/Rankenluchs/11_unreal_testbild.py" -unattended
"""
import glob
import os
import shutil
import time

import unreal

E = os.environ.get
SHOTS = "C:/Projekte/Vael/Saved/Screenshots/WindowsEditor"
AUS = E("VAEL_AUS", "C:/Users/boris/Desktop/Vael_Rankenluchs/vorschau/unreal")
TIERE = E("VAEL_TIERE", "/Game/Vael/Kreaturen/Rankenluchs/SK_Rankenluchs:A_Rankenluchs_Laufen,A_Rankenluchs_Rennen,A_Rankenluchs_Stehen_Idle")
ABSTAND = float(E("VAEL_ABSTAND", "220"))
level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def log(t):
    unreal.log("[Vael] " + t)


for alt in glob.glob(SHOTS + "/*.png"):
    os.remove(alt)
level.load_level("/Game/Vael/Maps/Test/L_Kreaturentest")
for a in actors.get_all_level_actors():
    if isinstance(a, unreal.SkeletalMeshActor) or (isinstance(a, unreal.StaticMeshActor) and a.get_actor_location().z > 1.0):
        a.set_actor_hidden_in_game(True)
reihe = []
y = 0.0
for eintrag in TIERE.split(";"):
    mesh, clips = eintrag.split(":")
    # "mesh@1.5" shows the mesh at the size the game gives it (BodyScale)
    mesh, groesse = (mesh.split("@") + ["1"])[:2]
    skm = unreal.load_asset(mesh)
    ordner = mesh.rsplit("/", 1)[0]
    for clip in clips.split(","):
        a = actors.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(y, 0, 0))
        a.set_actor_scale3d(unreal.Vector(float(groesse), float(groesse), float(groesse)))
        k = a.skeletal_mesh_component
        k.set_skinned_asset_and_update(skm)
        k.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        k.set_editor_property("animation_data", unreal.SingleAnimationPlayData(anim_to_play=unreal.load_asset(ordner + "/" + clip), saved_looping=True, saved_playing=True))
        reihe.append(y)
        y += ABSTAND
mitte = sum(reihe) / len(reihe)
state = {"start": time.time(), "phase": "laden", "bild": 0, "naechstes": 0.0}
def kamera(i):
    """side view from -Y (heads to the right), then the game camera from above at an angle"""
    weit = 0.62 * (reihe[-1] - reihe[0]) + 170
    if i % 2 == 0:
        hoch = float(E("VAEL_HOEHE", "45"))
        ort, ziel = unreal.Vector(mitte, -weit, hoch + 10), unreal.Vector(mitte, 0, hoch)
    else:
        ort, ziel = unreal.Vector(mitte - weit * 0.45, -weit * 0.8, weit * 0.95), unreal.Vector(mitte, 0, 30)
    ues.set_level_viewport_camera_info(ort, unreal.MathLibrary.find_look_at_rotation(ort, ziel))


def tick(delta):
    jetzt = time.time() - state["start"]
    if state["phase"] == "laden" and jetzt > 5.0:
        level.editor_play_simulate()
        state["phase"] = "warten"
        state["naechstes"] = jetzt + float(E("VAEL_WARTEN", "50"))
        return
    if state["phase"] == "warten" and jetzt >= state["naechstes"]:
        welt = ues.get_game_world()
        kamera(state["bild"])
        unreal.SystemLibrary.execute_console_command(welt, "HighResShot 1600x900" if state["bild"] == 0 else "Shot")
        state["bild"] += 1
        state["naechstes"] = jetzt + 0.6
        if state["bild"] >= int(E("VAEL_BILDER", "4")):
            state["phase"] = "ende"
            state["naechstes"] = jetzt + 5.0
        return
    if state["phase"] == "ende" and jetzt >= state["naechstes"]:
        state["phase"] = "aus"
        try:
            os.makedirs(AUS, exist_ok=True)
            for i, p in enumerate(sorted(glob.glob(SHOTS + "/*.png"))):
                shutil.copy(p, "%s/bild_%d.png" % (AUS, i))
            log("Bilder: %d" % len(glob.glob(SHOTS + "/*.png")))
        finally:
            unreal.unregister_slate_post_tick_callback(handle)
            level.editor_request_end_play()
            unreal.SystemLibrary.quit_editor()


def sicher(delta):
    try:
        tick(delta)
    except Exception as e:
        unreal.log_error("[Vael] Testbild: %s" % e)
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(sicher)
