"""
Glutkrone: away with the floating bits (2026-12-11, Boris: "ein paar klitzekleine schwebende Teilchen").

The Tripo armour of the Glutkrone carries crumbs: slivers of a few triangles (smaller than 3.5 cm) that sit loose on the
surface and peel away as the pieces bend, and a few shards that float free beside the hand, the hip and over the shoulder.
This takes them out of SKM_Ing_GK_{Arme,Beine,Brust,Kopf}.fbx. A shard is a group of islands (closer than 1.5 cm to each
other) apart from the body; the hands, though apart in the rest pose, and the band over the hips stay (bigger than 25 cm).

Run after vael_aschenjaeger_rig.py RIG_PROFILE=GK and vael_glutkrone_unterpanzer.py; each piece is kept first as
*_vor_Reinigung.fbx (once). Then Tools/Ingenieur/unreal_glutkrone_brust_import.py with VAEL_TEILE=Arme,Beine,Brust,Kopf.

  blender -b --factory-startup -P vael_glutkrone_reinigen.py
"""
import bpy, bmesh, os, shutil
from mathutils import Vector
from mathutils.kdtree import KDTree

RIG = "C:/Projekte/Vael_Quellen/Ingenieur/Glutkrone/05_rig"
PIECES = ["Arme", "Beine", "Brust", "Kopf"]
CRUMB_SIZE = 0.035
CRUMB_VERTS = 30
TOUCH = 0.015
SHARD_SIZE = 0.25
# Bigger loose plates the size rule keeps, by piece: the box (min, max, in m) their middle lies in. Boris 11.12.: "ein großes
# Teil hinter dem Hintern ... fliegt mit" - the 30 cm plate that hangs apart below the right hand (Arme), in four islands
# and the plate that hangs 45 cm behind the pelvis (Beine), with two slivers behind the waist (Brust), which he drags along
LOOSE = {"Arme": [((-0.64, -0.40, 0.70), (-0.40, -0.05, 0.93))],
         "Beine": [((-0.40, 0.38, 0.70), (0.20, 0.60, 1.10))],
         "Brust": [((-0.40, 0.37, 0.95), (0.00, 0.50, 1.15))]}


def log(t):
    print("REINIGEN " + t)


bpy.ops.wm.read_factory_settings(use_empty=True)
meshes = {}
for piece in PIECES:
    path = os.path.join(RIG, "SKM_Ing_GK_%s.fbx" % piece)
    keep = os.path.join(RIG, "SKM_Ing_GK_%s_vor_Reinigung.fbx" % piece)
    if not os.path.exists(keep):
        shutil.copyfile(path, keep)
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=path)
    new = [o for o in bpy.data.objects if o not in before]
    mesh = [o for o in new if o.type == "MESH"][0]
    rig = [o for o in new if o.type == "ARMATURE"][0]
    meshes[piece] = (mesh, rig)

# every island of every piece, in world space
pts, owner, islands = [], [], []
bms = {}
for piece, (o, _) in meshes.items():
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bm.verts.ensure_lookup_table()
    bms[piece] = bm
    base = len(pts)
    pts += [o.matrix_world @ v.co for v in bm.verts]
    seen = set()
    for v in bm.verts:
        if v.index in seen:
            continue
        stack, comp = [v], []
        seen.add(v.index)
        while stack:
            x = stack.pop()
            comp.append(base + x.index)
            for e in x.link_edges:
                y = e.other_vert(x)
                if y.index not in seen:
                    seen.add(y.index)
                    stack.append(y)
        islands.append((piece, base, comp))
owner = [0] * len(pts)
for k, (_, _, comp) in enumerate(islands):
    for i in comp:
        owner[i] = k
kd = KDTree(len(pts))
for i, p in enumerate(pts):
    kd.insert(p, i)
kd.balance()


def size_of(vs):
    lo = Vector((min(pts[i].x for i in vs), min(pts[i].y for i in vs), min(pts[i].z for i in vs)))
    hi = Vector((max(pts[i].x for i in vs), max(pts[i].y for i in vs), max(pts[i].z for i in vs)))
    return (hi - lo).length


# groups of islands that touch
parent = list(range(len(islands)))


def find(a):
    while parent[a] != a:
        parent[a] = parent[parent[a]]
        a = parent[a]
    return a


for k, (_, _, comp) in enumerate(islands):
    for i in comp[::max(1, len(comp) // 300)]:
        for (_, j, _) in kd.find_range(pts[i], TOUCH):
            a, b = find(k), find(owner[j])
            if a != b:
                parent[a] = b
groups = {}
for k in range(len(islands)):
    groups.setdefault(find(k), []).append(k)
body = max(groups.values(), key=lambda ks: sum(len(islands[k][2]) for k in ks))

drop = set()
for ks in groups.values():
    if ks is body:
        continue
    vs = [i for k in ks for i in islands[k][2]]
    if size_of(vs) < SHARD_SIZE:
        drop.update(ks)
        log("shard of %d islands, %.2f m, at %s" % (len(ks), size_of(vs), [round(x, 2) for x in sum((pts[i] for i in vs), Vector()) / len(vs)]))
crumbs = 0
for k, (_, _, comp) in enumerate(islands):
    if k not in drop and len(comp) <= CRUMB_VERTS and size_of(comp) < CRUMB_SIZE:
        drop.add(k)
        crumbs += 1
log("crumbs %d" % crumbs)
for k, (piece, _, comp) in enumerate(islands):
    mid = sum((pts[i] for i in comp), Vector()) / len(comp)
    for lo, hi in LOOSE.get(piece, []):
        if k not in drop and all(lo[a] < mid[a] < hi[a] for a in range(3)):
            drop.add(k)
            log("loose plate in %s: %d verts at %s" % (piece, len(comp), [round(x, 2) for x in mid]))

for piece, (o, rig) in meshes.items():
    bm = bms[piece]
    gone = [bm.verts[i - islands[k][1]] for k in drop if islands[k][0] == piece for i in islands[k][2]]
    bmesh.ops.delete(bm, geom=gone, context="VERTS")
    bm.to_mesh(o.data)
    o.data.update()
    log("%s: -%d verts, %d left" % (piece, len(gone), len(o.data.vertices)))
    bpy.ops.object.select_all(action="DESELECT")
    rig.select_set(True)
    o.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.export_scene.fbx(filepath=os.path.join(RIG, "SKM_Ing_GK_%s.fbx" % piece), use_selection=True, object_types={"ARMATURE", "MESH"},
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL", add_leaf_bones=False, bake_anim=False,
                             use_armature_deform_only=False, mesh_smooth_type="FACE", path_mode="STRIP", armature_nodetype="NULL")
