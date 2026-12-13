# The Glutrinde (defence of the fire limb, Boris 2026-12-13): a sealed armour of bark over the whole Floromant, face and hands too,
# with two glowing slits for the eyes and embers in the cracks. Built from the two scanned bark pieces that lie in the project.
# One skeletal mesh on the skeleton of the figure with two materials:
#   Rinde  the plates, each as stiff as its bone        Glut  the charred layer below and the slits
# Vertex colour: R = when its patch breaks off (1 first, 0 last; C++ has the same table, Source/Vael/Floromant/VaelFireLimb.cpp),
#   (the layer below and the slits carry the value of their patch too), G = charred rim of a plate, B = glow of the eye slits, A = when it grows (0 first: hands and feet, 1 last: face)
#   blender -b <FloromantinFrau.blend|FloromantMann.blend> -P glutrinde_bauen.py -- Frau|Mann [picture folder]
import bpy, bmesh, sys, math, random
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

arg = sys.argv[sys.argv.index("--") + 1:]
WER, BILDER = arg[0], arg[1] if len(arg) > 1 else None
Q = "C:/Projekte/Vael_Quellen/Glutrinde/"
AUGEN = {"Frau": ((-5.05, 170.0), (3.65, 170.0)), "Mann": ((-4.05, 170.5), (3.85, 170.5))}[WER]
MITTE_X = (AUGEN[0][0] + AUGEN[1][0]) / 2
rng = random.Random(11)
root = bpy.data.objects["root"]
koerper = [o for o in bpy.data.objects if o.name.endswith("_Koerper")][0]
kopf = [o for o in bpy.data.objects if o.name.endswith("_Kopf")][0]
for o in list(bpy.data.objects):
    if o.type in ("LIGHT", "CAMERA"):
        bpy.data.objects.remove(o)

# patch -> when it breaks (1 = first). Keep in step with VaelFireLimb.cpp
FLECKEN = {"upperarm_l": .97, "thigh_r": .93, "spine_02": .89, "lowerarm_r": .85, "calf_l": .81, "clavicle_r": .77, "hand_l": .73,
           "spine_04": .69, "foot_r": .65, "thigh_l": .61, "lowerarm_l": .57, "spine_01": .53, "calf_r": .49, "upperarm_r": .45,
           "clavicle_l": .41, "hand_r": .37, "spine_03": .33, "pelvis": .29, "foot_l": .25, "spine_05": .21, "neck_01": .17, "head": .08}
ERSATZ = {"ball_l": "foot_l", "ball_r": "foot_r", "neck_02": "neck_01"}
bone = lambda n: root.matrix_world @ root.data.bones[n].head_local

# ---- the hull: figure with hair and clothes as one closed, smoothed skin
bpy.ops.object.select_all(action="DESELECT")
quellen = []
for o in (koerper, kopf):
    c = o.copy(); c.data = o.data.copy(); bpy.context.collection.objects.link(c); c.select_set(True); quellen.append(c)
bpy.context.view_layer.objects.active = quellen[0]
bpy.ops.object.join()
vorlage = quellen[0]
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
gname = [g.name for g in vorlage.vertex_groups]
kd = KDTree(len(vorlage.data.vertices)); gewicht = []
for i, v in enumerate(vorlage.data.vertices):
    kd.insert(vorlage.matrix_world @ v.co, i)
    gewicht.append({gname[g.group]: g.weight for g in v.groups if g.weight > 0.01})
kd.balance()
huelle = vorlage.copy(); huelle.data = vorlage.data.copy(); bpy.context.collection.objects.link(huelle)
for m in list(huelle.modifiers):
    huelle.modifiers.remove(m)
bpy.ops.object.select_all(action="DESELECT"); huelle.select_set(True); bpy.context.view_layer.objects.active = huelle
vg = huelle.vertex_groups.new(name="dick")                 # the fingers stay thin, else they grow into one mitten
for i, g in enumerate(gewicht):
    vg.add([i], 1.0 - 0.9 * min(1.0, 1.3 * (g.get("hand_l", 0) + g.get("hand_r", 0))), "REPLACE")
m = huelle.modifiers.new("dick", "SOLIDIFY"); m.thickness = 0.9; m.offset = 0.0; m.vertex_group = "dick"       # single layers (hair, clothes) get a body
m = huelle.modifiers.new("netz", "REMESH"); m.mode = "VOXEL"; m.voxel_size = 0.55
m = huelle.modifiers.new("glatt", "SMOOTH"); m.iterations = 5; m.factor = 0.5
m = huelle.modifiers.new("weniger", "DECIMATE"); m.ratio = 0.13
for m in list(huelle.modifiers):
    bpy.ops.object.modifier_apply(modifier=m.name)
bm = bmesh.new(); bm.from_mesh(huelle.data)      # only what can be seen from outside: the biggest island
inseln, rest = [], set(bm.verts)
while rest:
    st = [rest.pop()]; ins = set(st)
    while st:
        for e in st.pop().link_edges:
            for v in e.verts:
                if v in rest:
                    rest.discard(v); ins.add(v); st.append(v)
    inseln.append(ins)
inseln.sort(key=len, reverse=True)
bmesh.ops.delete(bm, geom=[v for i in inseln[1:] for v in i], context="VERTS")
bmesh.ops.triangulate(bm, faces=bm.faces[:])
bm.normal_update()
hv = [v.co.copy() for v in bm.verts]; hn = [v.normal.copy() for v in bm.verts]
bm.verts.index_update()
hf = [tuple(v.index for v in f.verts) for f in bm.faces]
bm.free()
print("HULL", len(hv), len(hf))


def gew(p):
    g = {}
    for co, i, d in kd.find_n(p, 4):
        for n, w in gewicht[i].items():
            g[n] = g.get(n, 0) + w / (d + 0.3)
    s = sum(g.values())
    top = sorted(g.items(), key=lambda t: -t[1])[:4]
    s = sum(w for _, w in top)
    return {n: w / s for n, w in top}


hw = [gew(p) for p in hv]
fl_glied = []
for f in hf:
    g = {}
    for i in f:
        for n, w in hw[i].items():
            n = ERSATZ.get(n, n); g[n] = g.get(n, 0) + w
    fl_glied.append(max(g, key=g.get))
TEIL = lambda n: "kopf" if n in ("head", "neck_01") else "rumpf" if n[-2:] not in ("_l", "_r") or n.startswith("clavicle") else ("bein" if n.split("_")[0] in ("thigh", "calf", "foot") else "arm") + n[-2:]
baeume = {}
for t in set(TEIL(n) for n in fl_glied):
    # neighbours count in, so that plates at a joint find ground on both sides
    baeume[t] = BVHTree.FromPolygons(hv, [f for f, n in zip(hf, fl_glied) if TEIL(n) == t or (t in ("kopf", "rumpf") and TEIL(n) in ("kopf", "rumpf"))])

# limb -> direction of the bark, size of the plates
GLIED = {"head": (Vector((0, 0, -1)), 0.5), "neck_01": (Vector((0, 0, -1)), 0.6), "pelvis": (Vector((0, 0, -1)), 0.95)}
for n, g in (("spine_01", .8), ("spine_02", .8), ("spine_03", .85), ("spine_04", .95), ("spine_05", .95)):
    GLIED[n] = (Vector((0, 0, -1)), g)
for s in "lr":
    for a, b, g in (("clavicle", "upperarm", .9), ("upperarm", "lowerarm", .8), ("lowerarm", "hand", .66), ("thigh", "calf", .95), ("calf", "foot", .74), ("foot", "ball", .55)):
        GLIED[a + "_" + s] = (bone(b + "_" + s) - bone(a + "_" + s), g)
    GLIED["hand_" + s] = (bone("hand_" + s) - bone("lowerarm_" + s), .23)


def im_schlitz(p, weit=1.0):
    """Inside one of the two eye slits: narrow, rising outwards like an angry look"""
    if p.y > -8:
        return False
    for k, (x, z) in enumerate(AUGEN):
        aussen = -1 if k == 0 else 1
        dx, dz = (p.x - x) * aussen, p.z - z
        dz -= 0.26 * dx
        if (dx / (2.5 * weit)) ** 2 + (dz / (0.5 * weit)) ** 2 < 1:
            return True
    return False


# ---- the plates
def stueck(stamm):
    vorher = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=Q + "S_" + stamm + ".fbx")
    o = [x for x in set(bpy.data.objects) - vorher if x.type == "MESH"][0]
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    m = o.modifiers.new("weniger", "DECIMATE"); m.ratio = 0.5       # 1600 of them; the normal map keeps the furrows
    bpy.ops.object.modifier_apply(modifier=m.name)
    bpy.context.view_layer.update()
    P = np.array([o.matrix_world @ v.co for v in o.data.vertices]); P -= (P.max(0) + P.min(0)) / 2
    achsen = np.argsort(-(P.max(0) - P.min(0))); P = P[:, achsen]
    dreh = np.linalg.det(np.eye(3)[:, achsen]) < 0
    if dreh:
        P[:, 1] *= -1
    P /= (P[:, 0].max() - P[:, 0].min())
    uv = o.data.uv_layers.active.data
    polys, uvs = [], []
    for p in o.data.polygons:
        a, b, c = (P[i] for i in p.vertices[:3])
        n = np.cross(b - a, c - a); n /= max(np.linalg.norm(n), 1e-9)
        if n[2] < -0.25:                         # the side that lies on the body is never seen
            continue
        polys.append(tuple(p.vertices)); uvs.append([tuple(uv[i].uv) for i in p.loop_indices])
    for x in set(bpy.data.objects) - vorher:
        bpy.data.objects.remove(x)
    print("PIECE", stamm, len(P), "verts", len(polys), "faces of the outside")
    return P, polys, uvs


STUECKE = [stueck("Pine_Bark_Piece_wjtsdevs"), stueck("Pine_Bark_Piece_wjtuebms")]
NAME = ["Pine_Bark_Piece_wjtsdevs", "Pine_Bark_Piece_wjtuebms"]
V, F, UV, MAT, COL, W = [], [], [], [], [], []


def wachs(p, n):
    """0 grows first (hands and feet), 1 last (face)"""
    if n.startswith(("hand", "lowerarm", "upperarm")):
        return 0.02 + 0.5 * min((bone("upperarm_l").x - abs(p.x)) / (bone("upperarm_l").x - 52.0), 1.0) * -1 + 0.5
    return min(max(p.z / 185.0, 0), 1) * 0.92 + (0.08 if n == "head" and p.y < -8 else 0)


def platte(c, n, glied, laengs, L, breite, dicke, heb, schief=0.28, welches=None, fest=False):
    k = rng.randrange(2) if welches is None else welches
    P, polys, uvs = STUECKE[k]
    laengs = laengs - n * laengs.dot(n)
    if laengs.length < 0.15:
        return False
    laengs.normalize(); laengs = Matrix.Rotation(rng.uniform(-schief, schief), 3, n) @ laengs
    quer = n.cross(laengs)
    b0 = P[:, 1].max() - P[:, 1].min(); d0 = P[:, 2].max() - P[:, 2].min()
    baum = baeume[TEIL(glied)]
    pts = []
    for u, v, w in P:
        q = c + laengs * (u * L) + quer * (v * breite / b0)
        tr = baum.ray_cast(q + n * (L * 0.7), -n, L * 1.5)
        basis = tr[0] if tr[0] is not None else q - n * L * 0.3
        pts.append(q.lerp(basis, 0.94) + n * ((w - P[:, 2].min()) * dicke / d0 + heb + (u + 0.5) * heb * 1.2))
    if not fest and glied == "head" and any(im_schlitz(p, 1.12) for p in pts + [sum((pts[i] for i in f), Vector()) / len(f) for f in polys]):
        return False
    start = len(V)
    g = hw[min(range(len(hv)), key=lambda i: 0)] if False else gew(c - n * 0.5)
    r2 = np.maximum(np.abs(P[:, 0]) * 2, np.abs(P[:, 1]) * 2 / b0)
    rand = np.clip((r2 - 0.62) / 0.38, 0, 1) ** 1.3
    bruch = FLECKEN[glied] + rng.uniform(-0.018, 0.018)
    for p, r in zip(pts, rand):
        V.append(p); W.append(g); COL.append((bruch, r, 0.0, wachs(p, glied)))
    for f, t in zip(polys, uvs):
        F.append(tuple(start + i for i in f)); UV.append(t); MAT.append(k)
    return True


reihe = list(range(len(hf))); rng.shuffle(reihe)
gitter, zahl = {}, {}
for i in reihe:
    f, glied = hf[i], fl_glied[i]
    c = (hv[f[0]] + hv[f[1]] + hv[f[2]]) / 3
    n = (hn[f[0]] + hn[f[1]] + hn[f[2]]).normalized()
    richtung, gross = GLIED[glied]
    gesicht = glied == "head" and c.y < -9 and abs(c.x - MITTE_X) < 8 and c.z > 157
    if gesicht:
        gross = 0.42
    r = 5.0 * gross
    z = tuple(int(math.floor(x / 6)) for x in c)
    nah = [q for dx in (-1, 0, 1) for dy in (-1, 0, 1) for dz in (-1, 0, 1) for q in gitter.get((z[0] + dx, z[1] + dy, z[2] + dz), ())]
    if any((c - q[0]).length < max(r, 0.8 * q[2]) and n.dot(q[1]) > 0 for q in nah):
        continue
    if platte(c, n, glied, richtung, rng.uniform(11.5, 15.5) * gross, rng.uniform(6.6, 8.8) * gross, rng.uniform(1.1, 1.8) * gross + 0.15, rng.uniform(0.1, 0.5) * gross + 0.1,
              schief=0.14 if gesicht else 0.28):
        gitter.setdefault(z, []).append((c, n, r)); zahl[glied] = zahl.get(glied, 0) + 1

# the face gets its look from a few big plates: two brows that lean into the glance, a ridge over the nose
kopfbaum = baeume["kopf"]


def vorn(x, z):
    t = kopfbaum.ray_cast(Vector((x, -60, z)), Vector((0, 1, 0)), 100)
    return t[0], t[1]


for k, (x, z) in enumerate(AUGEN):
    a = -1 if k == 0 else 1
    for dx, dz, L, B in ((0.2, 1.9, 7.4, 2.6), (2.6, 3.3, 6.2, 2.8), (0.4, -2.3, 6.4, 2.8)):
        p, n = vorn(x + a * dx, z + dz + 0.26 * dx)
        if p is not None:
            n = (n + Vector((0, -1.5, 0))).normalized()
            platte(p, n, "head", Vector((a, 0, 0.3 if dz > 0 else 0.14)), L, B, 1.1, 0.35, schief=0.04, welches=0, fest=True)
for z, L in ((173.5, 7.0), (167.2, 6.5)):
    p, n = vorn(MITTE_X, z)
    platte(p, (n + Vector((0, -2, 0))).normalized(), "head", Vector((0, 0, -1)), L, 2.5, 1.4, 0.5, schief=0.03, welches=0, fest=True)
print("PLATES", sum(zahl.values()), zahl)

# ---- the layer below and the two slits
start = len(V)
for p, n, w in zip(hv, hn, hw):
    glied = ERSATZ.get(max(w, key=w.get), max(w, key=w.get))
    V.append(p + n * 0.45); W.append(w); COL.append((FLECKEN[glied], 1.0 if glied == "head" and p.y < -9 and p.z > 157 else 0.0, 0.0, wachs(p, glied)))
for f in hf:
    F.append(tuple(start + i for i in f)); MAT.append(2)
    UV.append([((hv[i].x + hv[i].y * 0.6) / 30, hv[i].z / 30) for i in f])
kopfw = {"head": 1.0}
for k, (x, z) in enumerate(AUGEN):
    a = -1 if k == 0 else 1
    ring, start = [], len(V)
    N = 22
    for i in range(N + 1):
        t = -1 + 2 * i / N
        h = 0.34 * (1 - abs(t) ** 2.6)
        risse = (rng.uniform(0.45, 1.0), 0, rng.uniform(0.6, 1.1))     # a torn crack, no drawn almond
        for s in (-1, 0, 1):
            px, pz = x + a * t * 2.6, z + 0.26 * t * 2.6 + s * h * risse[s + 1]
            p, _ = vorn(px, pz)
            V.append(p + Vector((0, -0.62, 0))); W.append(kopfw); COL.append((FLECKEN["head"], 0.0, (1.0 - 0.6 * abs(s)) * (1.0 - 0.75 * abs(t) ** 2), 0.97))
    for i in range(N):
        for s in (0, 1):
            q = [start + i * 3 + s, start + (i + 1) * 3 + s, start + (i + 1) * 3 + s + 1, start + i * 3 + s + 1]
            if a < 0:
                q.reverse()
            F.append(tuple(q)); MAT.append(2); UV.append([(0.5, 0.5)] * 4)

me = bpy.data.meshes.new("SK_Glutrinde_" + WER)
me.from_pydata(V, [], F)
ul = me.uv_layers.new(name="UVMap"); ul.data.foreach_set("uv", [x for t in UV for uv in t for x in uv])
vc = me.color_attributes.new("Farbe", "FLOAT_COLOR", "CORNER")
vc.data.foreach_set("color", [x for p in me.polygons for i in p.vertices for x in COL[i]])
for p, i in zip(me.polygons, MAT):
    p.material_index = i
ob = bpy.data.objects.new("SK_Glutrinde_" + WER, me); bpy.context.collection.objects.link(ob)
for g in koerper.vertex_groups:
    ob.vertex_groups.new(name=g.name)
for i, w in enumerate(W):
    for n, x in w.items():
        ob.vertex_groups[n].add([i], x, "REPLACE")
me.shade_smooth()
print("MESH", len(V), "verts", sum(len(f) - 2 for f in F), "tris")


def mat_rinde(stamm):
    m = bpy.data.materials.new("Rinde_" + ("A" if stamm == NAME[0] else "B")); m.use_nodes = True
    nt = m.node_tree; b = nt.nodes["Principled BSDF"]; b.inputs["Roughness"].default_value = 0.85
    t = nt.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(Q + "T_" + stamm + "_2K_D.exr")
    h = nt.nodes.new("ShaderNodeHueSaturation"); h.inputs["Saturation"].default_value = 0.9; h.inputs["Value"].default_value = 0.95
    vcn = nt.nodes.new("ShaderNodeVertexColor"); vcn.layer_name = "Farbe"; sp = nt.nodes.new("ShaderNodeSeparateColor")
    mix = nt.nodes.new("ShaderNodeMixRGB"); mix.inputs[2].default_value = (0.012, 0.009, 0.008, 1)
    nt.links.new(t.outputs[0], h.inputs["Color"]); nt.links.new(vcn.outputs[0], sp.inputs[0]); nt.links.new(sp.outputs[1], mix.inputs[0])
    nt.links.new(h.outputs[0], mix.inputs[1]); nt.links.new(mix.outputs[0], b.inputs["Base Color"])
    nm = nt.nodes.new("ShaderNodeTexImage"); nm.image = bpy.data.images.load(Q + "T_" + stamm + "_2K_N.exr"); nm.image.colorspace_settings.name = "Non-Color"
    nn = nt.nodes.new("ShaderNodeNormalMap"); nt.links.new(nm.outputs[0], nn.inputs["Color"]); nt.links.new(nn.outputs[0], b.inputs["Normal"])
    return m


def mat_glut():
    m = bpy.data.materials.new("Glut"); m.use_nodes = True
    nt = m.node_tree; b = nt.nodes["Principled BSDF"]; b.inputs["Base Color"].default_value = (0.012, 0.008, 0.006, 1); b.inputs["Roughness"].default_value = 0.9
    tc = nt.nodes.new("ShaderNodeTexCoord"); ns = nt.nodes.new("ShaderNodeTexNoise"); ns.inputs["Scale"].default_value = 0.22; ns.inputs["Detail"].default_value = 6
    nt.links.new(tc.outputs["Object"], ns.inputs["Vector"])
    rp = nt.nodes.new("ShaderNodeValToRGB"); e = rp.color_ramp.elements
    e[0].position, e[0].color = 0.47, (0, 0, 0, 1); e[1].position, e[1].color = 0.74, (1.0, 0.22, 0.02, 1)
    z = e.new(0.6); z.color = (0.45, 0.025, 0.001, 1)
    nt.links.new(ns.outputs[0], rp.inputs[0])
    vcn = nt.nodes.new("ShaderNodeVertexColor"); vcn.layer_name = "Farbe"; sp = nt.nodes.new("ShaderNodeSeparateColor"); nt.links.new(vcn.outputs[0], sp.inputs[0])
    dunkel = nt.nodes.new("ShaderNodeMixRGB"); dunkel.inputs[2].default_value = (0.05, 0.004, 0, 1); nt.links.new(sp.outputs[1], dunkel.inputs[0]); nt.links.new(rp.outputs[0], dunkel.inputs[1])
    auge = nt.nodes.new("ShaderNodeMixRGB"); auge.inputs[2].default_value = (4.2, 1.0, 0.09, 1); nt.links.new(sp.outputs[2], auge.inputs[0]); nt.links.new(dunkel.outputs[0], auge.inputs[1])
    nt.links.new(auge.outputs[0], b.inputs["Emission Color"]); b.inputs["Emission Strength"].default_value = 3.2
    return m


for m in (mat_rinde(NAME[0]), mat_rinde(NAME[1]), mat_glut()):
    me.materials.append(m)
am = ob.modifiers.new("Armature", "ARMATURE"); am.object = root; ob.parent = root
bpy.data.objects.remove(vorlage); bpy.data.objects.remove(huelle)

if BILDER:
    sc = bpy.context.scene; root.hide_render = True
    sc.render.engine = "CYCLES"; sc.cycles.samples = 80; sc.cycles.use_denoising = True
    w = bpy.data.worlds.new("W"); w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.055, 0.065, 1); w.node_tree.nodes["Background"].inputs[1].default_value = 0.7; sc.world = w
    sc.view_settings.view_transform = "AgX"
    for p, e, f, s in (((-190, -230, 260), 1700000, (1.0, 0.93, 0.84), 120), ((220, 160, 200), 700000, (0.7, 0.82, 1.0), 90)):
        l = bpy.data.lights.new("L", "AREA"); l.energy = e; l.color = f; l.size = s
        x = bpy.data.objects.new("L", l); x.location = p; x.rotation_euler = (Vector((0, 0, 105)) - Vector(p)).to_track_quat("-Z", "Y").to_euler(); bpy.context.collection.objects.link(x)
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam")); bpy.context.collection.objects.link(cam); sc.camera = cam; cam.data.clip_end = 5000
    for name, ort, ziel, linse, br, ho in (("ganz", (110, -400, 135), (0, 0, 92), 70, 1000, 1300), ("gesicht", (45, -170, 172), (0, -5, 165), 110, 1000, 1000), ("hinten", (-150, 400, 150), (0, 0, 92), 70, 800, 1040)):
        cam.location = ort; cam.data.lens = linse; cam.rotation_euler = (Vector(ziel) - Vector(ort)).to_track_quat("-Z", "Y").to_euler()
        sc.render.resolution_x, sc.render.resolution_y = br, ho; sc.render.filepath = "%s/Glutrinde_%s_%s.png" % (BILDER, WER, name)
        bpy.ops.render.render(write_still=True)

bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); root.hide_viewport = False; root.select_set(True); bpy.context.view_layer.objects.active = root
root.name = "root"
bpy.ops.export_scene.fbx(filepath=Q + "SK_Glutrinde_%s.fbx" % WER, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, bake_anim=False,
                         mesh_smooth_type="FACE", path_mode="STRIP", colors_type="LINEAR", use_armature_deform_only=False, apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE")
