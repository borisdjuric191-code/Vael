"""
Vael – Kreaturenfabrik 2, Feen: Probebewegung und Export (15.12.2026)
====================================================================

Fabrik-1-Kreaturen ohne Clips brauchen für vael_kreatur_gewichte.py eine Bewegung, an der gemessen wird. Dieses Skript
legt sie an und exportiert danach das Ergebnis in Ruhehaltung.

  probe   <03_blender/Name.blend> <arbeit.blend>   Kopie mit den Clips "Flattern" (Flügel ±35 Grad) und "Gehen"
                                                  (Beine ±25, Arme ±15, Kopf ±10 Grad)
  export  <arbeit.blend> <04_export/SK_Name.fbx>  ohne Clip, in Ruhehaltung, wie "binden" in vael_kreatur_aufbereiten.py

Ablauf je Fee:
  vael_kreatur_aufbereiten.py vorbereiten / binden  →  probe  →  vael_kreatur_gewichte.py <arbeit.blend> 8 0.5 "" nah=2
  →  export
"""
import bpy, math, os, sys

args = sys.argv[sys.argv.index("--") + 1:]
modus, quelle, ziel = args[0], args[1], args[2]
bpy.ops.wm.open_mainfile(filepath=quelle)
arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")

if modus == "probe":
    from mathutils import Quaternion, Vector
    # Zwei echte Bewegungen statt Zufallsschwingen: Flattern (Flügel schlagen um die Blickachse) und Gehen
    # (Beine und Arme pendeln gegengleich um die Querachse, Kopf und Rumpf drehen leicht mit).
    def welt_um(pb, achse, winkel):
        lokal = pb.bone.matrix_local.to_3x3().inverted() @ Vector(achse)
        return Quaternion(lokal.normalized(), winkel)
    def seite(n):
        return 1 if "_L_" in n else -1
    def flattern(pb, w):
        n = pb.name
        if n.startswith("wing_"):
            weite = math.radians(35 if n.endswith("upper") else 15)
            return welt_um(pb, (0, seite(n), 0), weite * math.sin(w - (0 if n.endswith("upper") else .8)))
        if n == "body":
            return welt_um(pb, (1, 0, 0), math.radians(4) * math.sin(2 * w))
        return Quaternion()
    def gehen(pb, w):
        n, R = pb.name, math.radians
        if n.startswith("leg_"):
            if n.endswith("upper"):
                return welt_um(pb, (1, 0, 0), R(25) * seite(n) * math.sin(w))
            return welt_um(pb, (1, 0, 0), -R(15) * (1 + math.sin(w + seite(n) * 1.5)))
        if n.startswith("arm_"):
            return welt_um(pb, (1, 0, 0), -R(15 if n.endswith("upper") else 10) * seite(n) * math.sin(w))
        if n == "head":
            return welt_um(pb, (0, 0, 1), R(10) * math.sin(w))
        if n == "body":
            return welt_um(pb, (0, 0, 1), R(5) * math.sin(w))
        if n.startswith("wing_"):
            return welt_um(pb, (0, seite(n), 0), R(8) * math.sin(2 * w))
        return Quaternion()
    arm.animation_data_create()
    bilder = 40
    for name, fn in (("Flattern", flattern), ("Gehen", gehen)):
        act = bpy.data.actions.new(name)
        act.use_fake_user = True
        arm.animation_data.action = act
        for pb in arm.pose.bones:
            pb.rotation_mode = "QUATERNION"
            for f in range(0, bilder + 1, 4):
                pb.rotation_quaternion = fn(pb, 2 * math.pi * f / bilder)
                pb.keyframe_insert("rotation_quaternion", frame=f + 1)
    for pb in arm.pose.bones:
        pb.rotation_quaternion = Quaternion()
    bpy.ops.wm.save_as_mainfile(filepath=ziel)
    print("[Vael] Probe-Clips angelegt:", ziel)

elif modus == "export":
    if arm.animation_data:
        arm.animation_data.action = None
    for a in list(bpy.data.actions):
        bpy.data.actions.remove(a)
    for pb in arm.pose.bones:
        pb.matrix_basis.identity()
    haut = [o for o in bpy.data.objects if o.type == "MESH" and o.find_armature() == arm]
    bpy.ops.object.select_all(action="DESELECT")
    for o in [arm] + haut:
        o.select_set(True)
    bpy.context.view_layer.objects.active = arm
    os.makedirs(os.path.dirname(ziel), exist_ok=True)
    bpy.ops.export_scene.fbx(
        filepath=ziel, use_selection=True, object_types={"ARMATURE", "MESH"},
        apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL",
        add_leaf_bones=False, bake_anim=False, path_mode="COPY", embed_textures=True,
        mesh_smooth_type="FACE",
    )
    print("[Vael] exportiert:", ziel)
