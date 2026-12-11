"""
The Quarzbrille pushed up on the brow (Langfinger, Boris 11.12.2026: "die Brille sitzt auf der einen Seite im Gesicht und auf der
anderen sehr weit abstehend"): the rigid Tripo goggles (SM_Ing_Quarzbrille.fbx, origin between the eyes, +X ahead, +Z up) are
set on the Tripo head of the engineer as the game sets them (UVaelEngineerComponent::AttachQuartzGoggles: eye point + offsets,
tilted back), centred on the head, and the braided band behind the cups is laid onto the head (hair) all the way round.
The result goes back into the frame of the goggles, so the game places it exactly like the plain ones.

  blender -b <Grundkoerper>/<Mann|Frau>/03_blender/Ingenieur<G>.blend -P vael_quarzbrille_stirn.py -- <out.fbx> [render.png|-] [gap cm]
  (11.12.2026: Mann gap 0.25, Frau -0.3; the woman's goggles sit 1.5 cm across in the game, TripoBrowShift)
Out: C:/Projekte/Vael_Quellen/Ingenieur/Quarzbrille/03_stirn/SM_Ing_Quarzbrille_Stirn_<Mann|Frau>.fbx
"""
import bpy, sys, math, numpy as np
from mathutils import Matrix, Vector

SRC = "C:/Projekte/Vael_Quellen/Ingenieur/Tripo_Werkstuecke/SM_Ing_Quarzbrille.fbx"
# as in VaelEngineerComponent.cpp: TripoEyePoint, QuartzGogglesOffset, TripoBrowOffset, TripoBrowPitch (UE component cm, +Y ahead)
EYE = Vector((0.0, 9.8, 168.6))
OFFSET = Vector((0.0, 1.2, 0.2)) + Vector((0.0, -0.4, 4.6))
PITCH = 45.0
GAP = 0.25          # cm between band and hair (an optional third argument: below 0 the band presses into the hair)
BAND_FROM, BAND_FULL = -2.5, -5.0   # local x (cm): the band starts to follow the head here, fully from here

args = sys.argv[sys.argv.index("--") + 1:]
out = args[0]
render = args[1] if len(args) > 1 and args[1] != "-" else None
GAP = float(args[2]) if len(args) > 2 else GAP
head = [o for o in bpy.data.objects if o.name.endswith("_Kopf")][0]
for o in list(bpy.data.objects):
    if o is not head and o.type == "MESH":
        bpy.data.objects.remove(o)

# the head in UE component space: the export turns it half round (UE x, y = -blend x, -blend y; checked in game 11.12.)
F = Matrix(((-1, 0, 0), (0, -1, 0), (0, 0, 1)))
hv = np.array([(F @ (head.matrix_world @ v.co))[:] for v in head.data.vertices])
# centre of the head across, at the brow
brow = hv[np.abs(hv[:, 2] - (EYE.z + 7.0)) < 2.0]
centre_x = float((brow[:, 0].min() + brow[:, 0].max()) / 2)
print("QB head centre x %.2f" % centre_x)

bpy.ops.import_scene.fbx(filepath=SRC)
g = [o for o in bpy.context.selected_objects if o.type == "MESH"][0]
me = g.data
p = math.radians(PITCH)
P = Matrix(((math.cos(p), 0, -math.sin(p)), (0, 1, 0), (math.sin(p), 0, math.cos(p))))
R = Matrix(((0, -1, 0), (1, 0, 0), (0, 0, 1))) @ P      # goggles frame -> component (local X -> +Y ahead)
# centred on the skull (under the hair it may sit a little to one side of the eye point)
at = EYE + OFFSET + Vector((centre_x, 0, 0))
toL = lambda v: Vector((v.x, -v.y, v.z)) * 100.0          # blender import (m) -> UE local cm
fromL = lambda v: Vector((v.x, -v.y, v.z)) / 100.0
local = [toL(v.co) for v in me.vertices]
world = [R @ l + at for l in local]

# lay the band round the head: each side runs from where it leaves the cup back round the head along its outline (hair), level
# at the front and a little lower at the back, as a strap pushed up onto the brow does; across and up it keeps its own width
side_of = lambda l: 1 if l.y > 0 else -1            # local +y is component -x
band = [i for i, l in enumerate(local) if l.x < BAND_FROM]
centre = {}
for s in (1, -1):
    idx = [i for i in band if side_of(local[i]) == s]
    xs = np.array([local[i].x for i in idx]); ys = np.array([local[i].y for i in idx]); zs = np.array([local[i].z for i in idx])
    bins = {}
    for x, y, z in zip(xs, ys, zs):
        bins.setdefault(int(math.floor(x)), []).append((y, z))
    centre[s] = {k: (float(np.mean([a for a, _ in v])), float(np.mean([b for _, b in v]))) for k, v in bins.items()}
def mid(s, x):
    k = int(math.floor(x)); c = centre[s]
    while k not in c and k < 0: k += 1
    return c.get(k, (8.0 * s, 0.0))
cxy = Vector((centre_x, float((brow[:, 1].min() + brow[:, 1].max()) / 2)))
# the outline of the head (hair) by rays from its middle outward
from mathutils.bvhtree import BVHTree
tree = BVHTree.FromObject(head, bpy.context.evaluated_depsgraph_get())
def head_radius(ang, z):
    o = F @ Vector((cxy.x, cxy.y, z)); d = F @ Vector((math.cos(ang), math.sin(ang), 0.0))
    far = o + d * 40.0
    hit = tree.ray_cast(far, -d, 40.0)     # from outside inward: the outer surface, hair over the ears included
    return (40.0 - hit[3]) if hit[0] is not None else 9.0
world2 = list(world)
for s in (1, -1):
    y0, z0 = mid(s, BAND_FROM)
    start = R @ Vector((BAND_FROM, y0, z0)) + at
    a0 = math.atan2(start.y - cxy.y, start.x - cxy.x)
    back = -math.pi / 2              # the back of the head (component -Y)
    dirn = 1 if s > 0 else -1        # local +y side is component -x: from the front (+90 deg) round that side to the back (-90 deg)
    # walk the outline from the start, in small steps, keeping the arc length
    path = [(0.0, a0)]; ang = a0; length = 0.0; prev = None
    while length < 30.0:
        z = start.z - 3.0 * min(1.0, abs(ang - a0) / max(1e-3, abs(((back - a0 + math.pi) % (2 * math.pi)) - math.pi)))
        r = head_radius(ang, z) + GAP
        pt = Vector((cxy.x + r * math.cos(ang), cxy.y + r * math.sin(ang), z))
        if prev is not None: length += (pt - prev).length
        path.append((length, ang, pt)) if prev is not None else path.__setitem__(0, (0.0, ang, pt))
        prev = pt; ang += dirn * 0.01
    # the band reaches just round to the back of the head, where the two ends meet
    to_back = next((e[0] for e in path[1:] if math.cos(e[1] - back) > 0.999), path[-1][0])
    dmax = max(BAND_FROM - local[i].x for i in band if side_of(local[i]) == s)
    stretch = (to_back + 0.4) / dmax
    print("QB side", s, "to the back %.1f, band %.1f, stretch %.2f" % (to_back, dmax, stretch))
    for i in band:
        l = local[i]
        if side_of(l) != s: continue
        d = (BAND_FROM - l.x) * stretch
        my, mz = mid(s, l.x)
        k = next((n for n, e in enumerate(path) if e[0] >= d), len(path) - 1)
        _, ang, pt = path[k]
        outward = Vector((math.cos(ang), math.sin(ang), 0.0))
        target = pt + outward * ((l.y - my) * s) + Vector((0, 0, l.z - mz))
        t = min(1.0, max(0.0, (BAND_FROM - l.x) / (BAND_FROM - BAND_FULL))); t = t * t * (3 - 2 * t)
        world2[i] = world[i].lerp(target, t)
Rinv = R.inverted()
moved = 0
for v, w, l in zip(me.vertices, world2, local):
    new = Rinv @ (w - at)
    moved += (new - l).length > 0.01
    v.co = fromL(new)
print("QB moved %d of %d vertices" % (moved, len(me.vertices)))
g.name = "SM_Ing_Quarzbrille_Stirn"

if render:
    # for inspection only: the fitted goggles placed back on the head
    show = bpy.data.objects.new("show", me.copy()); bpy.context.scene.collection.objects.link(show)
    for v in show.data.vertices:
        v.co = F @ (R @ toL(v.co) + at)
    g.hide_render = True
    for o in bpy.data.objects:
        if o.type == "ARMATURE":
            o.hide_render = True
    sc = bpy.context.scene
    sc.render.engine = "BLENDER_WORKBENCH"; sc.display.shading.light = "STUDIO"; sc.display.shading.color_type = "OBJECT"
    head.color = (0.8, 0.6, 0.5, 1); show.color = (0.1, 0.3, 0.9, 1)
    sc.render.resolution_x = sc.render.resolution_y = 500
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam
    cam.data.type = "ORTHO"; cam.data.ortho_scale = 34
    tgt = Vector((0, -2, 170))
    for name, d in (("f", Vector((0, -1, 0))), ("t", Vector((0, -0.3, 1))), ("l", Vector((1, -0.2, 0))), ("r", Vector((-1, -0.2, 0))), ("b", Vector((0, 1, 0.3)))):
        cam.location = tgt + d.normalized() * 60
        cam.rotation_euler = (tgt - cam.location).to_track_quat("-Z", "Y").to_euler()
        sc.render.filepath = render.replace(".png", "_%s.png" % name); bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(show)

for o in bpy.data.objects:
    o.select_set(o == g)
bpy.context.view_layer.objects.active = g
bpy.ops.export_scene.fbx(filepath=out, use_selection=True, object_types={"MESH"}, path_mode="COPY", embed_textures=False, mesh_smooth_type="FACE")
print("QB exported", out)
