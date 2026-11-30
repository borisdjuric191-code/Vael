"""Half-joint helper bones for the Orden rigs (Boris 2026-11-30: "die Arme sind immer noch verbeult").

Unreal skins linearly: a bone bent 90 degrees pinches the skin on the inside of the joint and flattens it on the
outside (the elbow "dent"), and a forearm twisted at the wrist wrings like a sweet wrapper. Games answer this with
helper bones that sit in the joint and turn half as far as the limb (half-joints). Here:

  ellbogen_<s>     at the elbow, child of upperarm_<s>, turns halfway towards lowerarm_<s>
  handgelenk_<s>   at the wrist, child of lowerarm_<s>, turns halfway towards hand_<s> (also takes half the twist)

They are driven when the clips are baked (schleimgaenger_clips.pose_setzen_mannequin calls helfer_setzen), so every
clip carries them and Unreal needs no extra logic; orden_gewichte.py gives them the skin around the joints.

Adds them to arbeit/02_skelett.blend (before kobold_clips.py):
    blender -b --factory-startup -P Tools/Nachtwesen/orden_helfer.py -- O_<Rang>
"""
import os
import sys

import bpy
from mathutils import Vector

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import gemein  # noqa: E402

# helper name, the bone it hangs on (parent), the bone it follows halfway
HELFER = (("ellbogen_", "upperarm_", "lowerarm_"), ("handgelenk_", "lowerarm_", "hand_"))
HELFER_NAMEN = tuple(h + s for h, _, _ in HELFER for s in ("l", "r"))


def hinzufuegen(arm):
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")
    eb = arm.data.edit_bones
    neu = 0
    for helfer, eltern, folgt in HELFER:
        for s in ("l", "r"):
            if helfer + s in eb:
                continue
            a, b = eb[eltern + s], eb[folgt + s]
            richtung = ((a.tail - a.head).normalized() + (b.tail - b.head).normalized()).normalized()
            h = eb.new(helfer + s)
            h.head = b.head.copy()
            h.tail = b.head + richtung * 0.4 * min(a.length, b.length)
            h.roll = 0.0
            h.align_roll(b.z_axis)
            h.parent = a
            h.use_connect = False
            h.use_deform = True
            neu += 1
    bpy.ops.object.mode_set(mode="OBJECT")
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
    return neu


def main():
    name = sys.argv[sys.argv.index("--") + 1]
    obj, arm = gemein.oeffnen(name, "02_skelett.blend")
    n = hinzufuegen(arm)
    for h in HELFER_NAMEN:
        if h not in obj.vertex_groups:
            obj.vertex_groups.new(name=h)
    gemein.speichern(name, "02_skelett.blend")
    gemein.log(name, "Halbgelenke: %d neu" % n)


if __name__ == "__main__":
    main()
