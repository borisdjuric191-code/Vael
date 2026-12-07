"""Tripo humanoid test (2026-12-07): joins a Tripo Auto-Rig FBX (mesh + Mixamo skeleton) with Tripo's free preset
animations (separate FBX files holding only skeleton + action) into one FBX for Unreal, plus the colour texture as PNG.

  blender -b --factory-startup -P tripo_humanoid_export.py -- <rig.fbx> <ausgabe_ordner> <Name> <Aktion>=<anim.fbx> ...

The walk is made in-place: the Hips drift along the walking direction is removed (only the straight trend, the
bobbing stays). Output: <ausgabe_ordner>/SK_<Name>.fbx (actions named <Aktion>) and T_<Name>_basecolor.png.
"""
import os
import sys

import bpy

a = sys.argv[sys.argv.index("--") + 1:]
rig_fbx, aus, name = a[0], a[1], a[2]
anims = [x.split("=", 1) for x in a[3:]]
os.makedirs(aus, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=rig_fbx)
arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
meshes = [o for o in bpy.data.objects if o.type == "MESH"]
# the rig file brings its own (rest pose) action: drop it
for act in list(bpy.data.actions):
    bpy.data.actions.remove(act)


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
for aktion, datei in anims:
    vorher = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=datei)
    neu = set(bpy.data.objects) - vorher
    src = next(o for o in neu if o.type == "ARMATURE")
    act = src.animation_data.action
    act.name = aktion
    act.use_fake_user = True
    for o in neu:
        bpy.data.objects.remove(o)
    if aktion.lower().startswith("geh"):
        in_place(act)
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
