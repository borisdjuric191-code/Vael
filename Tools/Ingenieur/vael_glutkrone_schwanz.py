"""
Glutkrone tail (2026-12-11, Boris: "dickeren flexiblen Schwanz", "lade es runter und baue es ein").

Replaces the thin 6-link sting SKM_Ing_GK_Stachel. Tripo task 6da0e348 (H3.0) gives a straight tail 1.0 long along +X:
the brass-riveted collar at -X, the closed laying spike at +X. This script
  - cuts it down to TRIS triangles,
  - scales it to LENGTH m and bends it into its rest pose behind the armour's lower back (armour coordinates as in
    vael_aschenjaeger_rig.py: +Y his back, +Z up, collar at ROOT), sagging towards the ground,
  - gives it a chain Schwanz_0..9 under schwanz_root (like stachel_root) plus three flaps Klappe_0..2 at the spike, which the
    game opens when the egg comes out,
  - writes T_Ing_GK_Schwanz_{Farbe,Normal,Maske}.png (Maske: R glow from the orange seams of the colour map, G roughness,
    B metallic) and SKM_Ing_GK_Schwanz.fbx.

  blender -b --factory-startup -P vael_glutkrone_schwanz.py
Then Tools/Ingenieur/unreal_glutkrone_schwanz_import.py in the editor's commandlet.
"""
import bpy, bmesh, math, os
import numpy as np
from mathutils import Vector

SRC = "C:/Projekte/Vael_Quellen/Ingenieur/Glutkrone/07_schwanz/fbx/tripo_convert_c7146593-187d-4dc8-888e-af1b07fa3285.fbx"
OUT = "C:/Projekte/Vael_Quellen/Ingenieur/Glutkrone/07_schwanz"
TRIS = 24000
LENGTH = 1.6
# where the collar sits on the armour (metres, armour coordinates; 11.12. Boris: higher, on the back, the collar sunk ~10 cm
# into the back plate so the two read as one welded piece) and how the tail droops: its angle below the horizontal
# at the root and at the tip (it bends evenly between)
ROOT = Vector((0.0, 0.21, 1.36))
DROOP_ROOT = 4.0
DROOP_TIP = 72.0
BONES = 10
# the spike starts at this fraction of the length; past FLAP_FROM its three sectors hang on the flaps
FLAP_FROM = 0.80
FLAPS = 3


def log(t):
    print("SCHWANZ " + t)


def curve(s):
    """Point, tangent and up-normal of the rest pose at s in [0, 1] (integrated, the angle runs evenly)"""
    steps = 200
    p = Vector(ROOT)
    n = max(1, int(round(s * steps)))
    ds = s / n if n else 0.0
    ang = math.radians(DROOP_ROOT)
    for k in range(n):
        a = math.radians(DROOP_ROOT + (DROOP_TIP - DROOP_ROOT) * (k + 0.5) * ds)
        p += Vector((0.0, math.cos(a), -math.sin(a))) * (ds * LENGTH)
    ang = math.radians(DROOP_ROOT + (DROOP_TIP - DROOP_ROOT) * s)
    t = Vector((0.0, math.cos(ang), -math.sin(ang)))
    up = Vector((0.0, math.sin(ang), math.cos(ang)))
    return p, t, up


bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SRC)
o = [x for x in bpy.data.objects if x.type == "MESH"][0]
bpy.context.view_layer.objects.active = o
o.select_set(True)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

# --- cut down
dec = o.modifiers.new("dec", "DECIMATE")
dec.ratio = min(1.0, TRIS / max(1, sum(len(p.vertices) - 2 for p in o.data.polygons)))
bpy.ops.object.modifier_apply(modifier="dec")
log("tris %d" % sum(len(p.vertices) - 2 for p in o.data.polygons))

# --- the axis: x from -0.5 (collar) to 0.5 (tip), centre line at y 0, z = mid height
zs = [v.co.z for v in o.data.vertices]
zmid = (min(zs) + max(zs)) * 0.5
S = {}
for v in o.data.vertices:
    s = v.co.x + 0.5
    S[v.index] = (min(max(s, 0.0), 1.0), v.co.y, v.co.z - zmid)
for v in o.data.vertices:
    s, u, w = S[v.index]
    p, t, up = curve(s)
    # Tripo's +Y is the tail's left side; the armour's +X is his left: keep the handedness (side = up x tangent)
    side = up.cross(t)
    v.co = p + side * (u * LENGTH) + up * (w * LENGTH)
o.data.update()

# --- skeleton
arm = bpy.data.armatures.new("GK_Schwanz_Skelett")
rig = bpy.data.objects.new("GK_Schwanz_Skelett", arm)
bpy.context.scene.collection.objects.link(rig)
bpy.ops.object.select_all(action="DESELECT")
bpy.context.view_layer.objects.active = rig
bpy.ops.object.mode_set(mode="EDIT")
root = arm.edit_bones.new("schwanz_root")
root.head, root.tail = Vector((0, 0, 0)), Vector((0, 0, 0.1))
parent = root
joints = [curve(k / BONES)[0] for k in range(BONES + 1)]
for k in range(BONES):
    eb = arm.edit_bones.new("Schwanz_%d" % k)
    eb.head, eb.tail = joints[k], joints[k + 1]
    eb.parent = parent
    eb.use_connect = k > 0
    parent = eb
pf, tf, upf = curve(FLAP_FROM)
sidef = upf.cross(tf)
for k in range(FLAPS):
    a = 2.0 * math.pi * k / FLAPS
    out = upf * math.cos(a) + sidef * math.sin(a)
    eb = arm.edit_bones.new("Klappe_%d" % k)
    eb.head = pf + out * 0.02
    eb.tail = curve(1.0)[0] + out * 0.02
    eb.parent = arm.edit_bones["Schwanz_%d" % (BONES - 1)]
bpy.ops.object.mode_set(mode="OBJECT")
log("joints " + str([[round(c, 3) for c in j] for j in joints]))

groups = [o.vertex_groups.new(name="Schwanz_%d" % k) for k in range(BONES)]
flaps = [o.vertex_groups.new(name="Klappe_%d" % k) for k in range(FLAPS)]
for v in o.data.vertices:
    s, u, w = S[v.index]
    t = min(max(s * BONES - 0.5, 0.0), BONES - 1.0)
    a = int(t)
    b = min(a + 1, BONES - 1)
    f = t - a
    ws = {groups[a]: 1.0 - f}
    if b != a:
        ws[groups[b]] = ws.get(groups[b], 0.0) + f
    # the spike: its three sectors on the flaps, faded in over the first bit
    flap = min(max((s - FLAP_FROM) / 0.04, 0.0), 1.0)
    if flap > 0.0:
        ang = math.atan2(u, w) % (2.0 * math.pi)
        k = int(round(ang / (2.0 * math.pi / FLAPS))) % FLAPS
        ws = {g: x * (1.0 - flap) for g, x in ws.items()}
        ws[flaps[k]] = flap
    for g, x in ws.items():
        if x > 0.01:
            g.add([v.index], x, "REPLACE")

# --- textures: colour and normal as they are, a mask with the glow from the orange seams
os.makedirs(os.path.join(OUT, "Texturen"), exist_ok=True)
imgs = {}
for m in o.data.materials:
    for nd in m.node_tree.nodes:
        if nd.type == "TEX_IMAGE" and nd.image is not None:
            for key in ("basecolor", "normal", "roughness", "metallic"):
                if nd.image.name.endswith(key) or key in nd.image.name:
                    imgs[key] = nd.image


def pixels(img):
    a = np.empty(img.size[0] * img.size[1] * 4, dtype=np.float32)
    img.pixels.foreach_get(a)
    return a.reshape(img.size[1], img.size[0], 4)


def save(arr, name, colour):
    h, w = arr.shape[:2]
    im = bpy.data.images.new(name, w, h, alpha=False)
    if not colour:
        im.colorspace_settings.name = "Non-Color"
    im.pixels.foreach_set(arr.astype(np.float32).ravel())
    im.filepath_raw = os.path.join(OUT, "Texturen", name + ".png")
    im.file_format = "PNG"
    im.save()


col = pixels(imgs["basecolor"])
save(col, "T_Ing_GK_Schwanz_Farbe", True)
save(pixels(imgs["normal"]), "T_Ing_GK_Schwanz_Normal", False)
r, g, b = col[..., 0], col[..., 1], col[..., 2]
# the seams are orange-red, the plates grey: glow where red beats blue clearly
glow = np.clip((r - b - 0.10) * 4.0, 0.0, 1.0) * np.clip(r * 2.0, 0.0, 1.0)
rough = pixels(imgs["roughness"])[..., 0] if "roughness" in imgs else np.full(r.shape, 0.8)
metal = pixels(imgs["metallic"])[..., 0] if "metallic" in imgs else np.zeros(r.shape)
mask = np.stack([glow, rough, metal, np.ones_like(r)], axis=-1)
save(mask, "T_Ing_GK_Schwanz_Maske", False)
log("glow mean %.3f, share >0.5: %.3f" % (float(glow.mean()), float((glow > 0.5).mean())))

# --- export
o.name = o.data.name = "SKM_Ing_GK_Schwanz"
o.parent = rig
am = o.modifiers.new("Skelett", "ARMATURE")
am.object = rig
bpy.ops.object.select_all(action="DESELECT")
rig.select_set(True)
o.select_set(True)
bpy.context.view_layer.objects.active = rig
bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, o.name + ".fbx"), use_selection=True, object_types={"ARMATURE", "MESH"},
                         apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL", add_leaf_bones=False, bake_anim=False,
                         use_armature_deform_only=False, mesh_smooth_type="FACE", path_mode="STRIP", armature_nodetype="NULL")
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "Schwanz.blend"))
cs = [v.co for v in o.data.vertices]
log("box %s %s" % ([round(min(c[i] for c in cs), 3) for i in range(3)], [round(max(c[i] for c in cs), 3) for i in range(3)]))
