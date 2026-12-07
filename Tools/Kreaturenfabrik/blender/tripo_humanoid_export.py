"""Tripo humanoid test (2026-12-07): joins a Tripo Auto-Rig FBX (mesh + Mixamo skeleton) with Tripo's free preset
animations (separate FBX files holding only skeleton + action) into one FBX for Unreal, plus the colour texture as PNG.

  blender -b --factory-startup -P tripo_humanoid_export.py -- <rig.fbx> <ausgabe_ordner> <Name> <Aktion>=<anim.fbx> ...

The walk is made in-place: the Hips drift along the walking direction is removed (only the straight trend, the
bobbing stays); it is the action whose name or file says geh/lauf/schleich, and its real speed is printed (for
MoveClipSpeed). Output: <ausgabe_ordner>/SK_<Name>.fbx (actions named <Aktion>) and T_<Name>_basecolor.png.

  <Aktion>=<anim.fbx>@<von>-<bis>*<tempo>   optional: keep only frames von..bis and play them <tempo> times faster
            (Tripo presets are long; the game uses the clip length as the attack time)
  --namen   game bone names: "mixamorig:" dropped, Head -> head, RightHand -> hand_r, LeftHand -> hand_l (the Kobold
            code looks with "head" and throws from "hand_r")
"""
import os
import sys

import bpy

a = sys.argv[sys.argv.index("--") + 1:]
NAMEN = "--namen" in a
a = [x for x in a if not x.startswith("--")]
rig_fbx, aus, name = a[0], a[1], a[2]
anims = [x.split("=", 1) for x in a[3:]]
UMBENENNEN = {"Head": "head", "RightHand": "hand_r", "LeftHand": "hand_l"}


def neuer_name(alt):
    kurz = alt.split(":", 1)[-1]
    return UMBENENNEN.get(kurz, kurz)


def alle_fcurves(act):
    for fc in getattr(act, "fcurves", []) or []:
        yield fc
    for layer in getattr(act, "layers", []):
        for strip in layer.strips:
            for bag in strip.channelbags:
                for fc in bag.fcurves:
                    yield fc
os.makedirs(aus, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=rig_fbx)
arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
meshes = [o for o in bpy.data.objects if o.type == "MESH"]
# the rig file brings its own (rest pose) action: drop it
for act in list(bpy.data.actions):
    bpy.data.actions.remove(act)
if NAMEN:
    # renaming bones renames the mesh vertex groups with them
    for b in arm.data.bones:
        b.name = neuer_name(b.name)


def in_place(act):
    """removes the linear drift of the root bone's location channels (walk -> walk on the spot)"""
    for fc in act.fcurves if hasattr(act, "fcurves") else []:
        _strip(fc)
    for layer in getattr(act, "layers", []):
        for strip in layer.strips:
            for bag in strip.channelbags:
                for fc in bag.fcurves:
                    _strip(fc)


def _strip(fc):
    if "Hips" not in fc.data_path or not fc.data_path.endswith("location"):
        return
    pts = fc.keyframe_points
    if len(pts) < 2:
        return
    x0, y0 = pts[0].co
    x1, y1 = pts[-1].co
    drift = y1 - y0
    # only channels that really travel (more than a few cm over the clip); up/down bobbing stays
    werte = [p.co[1] for p in pts]
    if abs(drift) < 0.25 * (max(werte) - min(werte) + 1e-6) or abs(drift) < 1.0:
        return
    for p in pts:
        k = (p.co[0] - x0) / (x1 - x0)
        p.co[1] -= drift * k
        p.handle_left[1] -= drift * k
        p.handle_right[1] -= drift * k
    print("INFO in-place", fc.data_path, fc.array_index, "drift", round(drift, 2))


arm.animation_data_create()
def zuschneiden(act, von, bis, tempo):
    """keeps the keys of frames von..bis (Tripo presets are keyed every frame) and squeezes them by tempo"""
    for fc in alle_fcurves(act):
        pts = fc.keyframe_points
        for i in reversed(range(len(pts))):
            if pts[i].co[0] < von - 0.01 or pts[i].co[0] > bis + 0.01:
                pts.remove(pts[i], fast=True)
        for p in pts:
            for punkt in (p.co, p.handle_left, p.handle_right):
                punkt[0] = 1.0 + (punkt[0] - von) / tempo
        fc.update()
    # whole frames: Unreal refuses a clip that ends between two frames
    act.frame_range = (1.0, 1.0 + round((bis - von) / tempo))


for aktion, datei in anims:
    schnitt = None
    if "@" in datei:
        datei, schnitt = datei.split("@", 1)
    vorher = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=datei)
    neu = set(bpy.data.objects) - vorher
    src = next(o for o in neu if o.type == "ARMATURE")
    act = src.animation_data.action
    act.name = aktion
    act.use_fake_user = True
    for o in neu:
        bpy.data.objects.remove(o)
    if NAMEN:
        for fc in alle_fcurves(act):
            if fc.data_path.startswith('pose.bones["'):
                bone, rest = fc.data_path[12:].split('"]', 1)
                fc.data_path = 'pose.bones["%s"]%s' % (neuer_name(bone), rest)
    if any(w in (aktion + os.path.basename(datei)).lower() for w in ("geh", "lauf", "schleich")):
        # real walking speed: the hips in world space over the clip
        arm.animation_data.action = act
        if hasattr(arm.animation_data, "action_slot") and act.slots:
            arm.animation_data.action_slot = act.slots[0]
        hips = next(p for p in arm.pose.bones if p.name.split(":")[-1] == "Hips")
        f0, f1 = int(act.frame_range[0]), int(act.frame_range[1])
        bpy.context.scene.frame_set(f0)
        p0 = (arm.matrix_world @ hips.head).copy()
        bpy.context.scene.frame_set(f1)
        p1 = arm.matrix_world @ hips.head
        sek = (f1 - f0) / bpy.context.scene.render.fps
        print("INFO Gang %s: %.1f cm in %.2f s = %.1f cm/s (Modell 1 m hoch)" % (aktion, (p1 - p0).length * 100, sek,
                                                                         (p1 - p0).length * 100 / sek))
        arm.animation_data.action = None
        in_place(act)
    if schnitt:
        bereich, _, tempo = schnitt.partition("*")
        von, bis = (float(x) for x in bereich.split("-"))
        act.use_frame_range = True
        zuschneiden(act, von, bis, float(tempo or 1.0))
    print("INFO action", aktion, tuple(act.frame_range))

# remove leftovers of the animation imports (meshless armatures' data, unused images)
for d in list(bpy.data.armatures):
    if d.users == 0:
        bpy.data.armatures.remove(d)

# colour texture
for img in bpy.data.images:
    if img.size[0] > 0:
        img.filepath_raw = os.path.join(aus, "T_%s_basecolor.png" % name)
        img.file_format = "PNG"
        img.save()
        print("INFO texture", img.name, tuple(img.size))
        break

# export: all actions on this armature
first = bpy.data.actions[0]
arm.animation_data.action = first
if hasattr(arm.animation_data, "action_slot") and first.slots:
    arm.animation_data.action_slot = first.slots[0]
bpy.ops.object.select_all(action="DESELECT")
arm.select_set(True)
for m in meshes:
    m.select_set(True)
bpy.context.view_layer.objects.active = arm
bpy.ops.export_scene.fbx(filepath=os.path.join(aus, "SK_%s.fbx" % name), use_selection=True,
                         object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=True,
                         bake_anim_use_all_actions=True, bake_anim_use_nla_strips=False, bake_anim_simplify_factor=0.0,
                         path_mode="STRIP", embed_textures=False)
print("INFO exported", name, [x.name for x in bpy.data.actions])
