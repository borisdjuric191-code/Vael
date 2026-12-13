# Draft of the Glutrinde (defence of the fire limb): the two scanned bark pieces that lie in the project (NiagaraExamples) as plates
# on the Floromantin, laid like shingles along each limb, with a charred layer and embers below. No new model is needed.
#   blender -b C:/Projekte/Vael_Quellen/FloromantinFrau/03_blender/FloromantinFrau.blend -P glutrinde_entwurf.py -- <glow 0..1> <out.png> [back]
import bpy, sys, math, random
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree

arg = sys.argv[sys.argv.index("--") + 1:]
GLUT, AUS, HINTEN = float(arg[0]), arg[1], len(arg) > 2
Q = "C:/Projekte/Vael_Quellen/Glutrinde/"
rng = random.Random(7)
root, koerper = bpy.data.objects["root"], bpy.data.objects["SK_FloromantinFrau_Koerper"]
dg = bpy.context.evaluated_depsgraph_get()
ev = koerper.evaluated_get(dg); me = ev.to_mesh(); M = ev.matrix_world
ort = [M @ v.co for v in me.vertices]
namen = [g.name for g in koerper.vertex_groups]


def glied_von(p):
    gr = {}
    for i in p.vertices:
        for g in me.vertices[i].groups:
            gr[namen[g.group]] = gr.get(namen[g.group], 0) + g.weight
    return max(gr, key=gr.get)


# one tree per limb, so that no plate reaches over to the other leg or from the arm to the ribs
TEIL = lambda n: n if n[-2:] not in ("_l", "_r") else ("bein" if n.split("_")[0] in ("thigh", "calf") else "arm") + n[-2:]
teil_von = [TEIL(glied_von(p)) if not glied_von(p).startswith(("spine", "pelvis", "neck")) else "rumpf" for p in me.polygons]
baeume = {t: BVHTree.FromPolygons(ort, [tuple(p.vertices) for p, q in zip(me.polygons, teil_von) if q == t]) for t in set(teil_von)}
bone = lambda n: root.matrix_world @ root.data.bones[n].head_local
GLIED = {}
for s in "lr":
    GLIED["upperarm_" + s] = (bone("upperarm_" + s), bone("lowerarm_" + s), 0.8)
    GLIED["clavicle_" + s] = (bone("clavicle_" + s), bone("upperarm_" + s), 0.95)
    GLIED["thigh_" + s] = (bone("thigh_" + s), bone("calf_" + s), 0.95)
    GLIED["calf_" + s] = (bone("calf_" + s), bone("foot_" + s), 0.72)
for n, gross in (("pelvis", 0.95), ("spine_01", 0.75), ("spine_02", 0.75), ("spine_03", 0.8), ("spine_04", 0.95), ("spine_05", 0.95)):
    GLIED[n] = (Vector((0, 0, 150)), Vector((0, 0, 80)), gross)

# places: random faces with a spacing
fl = []
for p in me.polygons:
    n = glied_von(p)
    if n in GLIED:
        c = sum((ort[i] for i in p.vertices), Vector()) / len(p.vertices)
        a, b, _ = GLIED[n]
        t = (c - a).dot(b - a) / (b - a).length_squared
        nrm = (M.to_3x3() @ p.normal).normalized()
        if n.startswith("upperarm") and t > 0.82 or n.startswith("calf") and t > 0.86:
            continue
        if n.startswith(("thigh", "calf")) and nrm.x * (1 if n.endswith("_l") else -1) < -0.97:
            continue
        fl.append((c, nrm, n))
rng.shuffle(fl)
platz = []
for c, n, g in fl:
    r = 5.2 * GLIED[g][2]
    if all((c - q[0]).length > r or n.dot(q[1]) < 0.0 for q in platz):
        platz.append((c, n, g))
print("PLATES", len(platz))


def bild_mat(name, stamm):
    m = bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree; b = nt.nodes["Principled BSDF"]
    t = nt.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(Q + stamm + "_2K_D.exr")
    h = nt.nodes.new("ShaderNodeHueSaturation"); h.inputs["Saturation"].default_value = 0.9; h.inputs["Value"].default_value = 0.95
    nt.links.new(t.outputs["Color"], h.inputs["Color"])
    # charred towards the rim of each plate (vertex colour "Rand"), a thin line of embers right at it
    vc = nt.nodes.new("ShaderNodeVertexColor"); vc.layer_name = "Rand"
    mix = nt.nodes.new("ShaderNodeMixRGB"); mix.inputs[2].default_value = (0.012, 0.009, 0.008, 1)
    nt.links.new(vc.outputs["Color"], mix.inputs[0]); nt.links.new(h.outputs["Color"], mix.inputs[1]); nt.links.new(mix.outputs[0], b.inputs["Base Color"])
    nm = nt.nodes.new("ShaderNodeTexImage"); nm.image = bpy.data.images.load(Q + stamm + "_2K_N.exr"); nm.image.colorspace_settings.name = "Non-Color"
    nn = nt.nodes.new("ShaderNodeNormalMap"); nt.links.new(nm.outputs["Color"], nn.inputs["Color"]); nt.links.new(nn.outputs[0], b.inputs["Normal"])
    b.inputs["Roughness"].default_value = 0.85
    return m


stuecke = []
for stamm in ("Pine_Bark_Piece_wjtsdevs", "Pine_Bark_Piece_wjtuebms"):
    vorher = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=Q + "S_" + stamm + ".fbx")
    o = [x for x in set(bpy.data.objects) - vorher if x.type == "MESH"][0]
    bpy.context.view_layer.update()
    P = np.array([o.matrix_world @ v.co for v in o.data.vertices]); P -= (P.max(0) + P.min(0)) / 2
    print("PIECE", stamm, P.max(0) - P.min(0), len(P))
    achsen = np.argsort(-(P.max(0) - P.min(0)))          # long, wide, thick
    P = P[:, achsen]
    if np.linalg.det(np.eye(3)[:, achsen]) < 0:
        P[:, 1] *= -1
    P /= (P[:, 0].max() - P[:, 0].min())
    uv = o.data.uv_layers.active.data
    stuecke.append((P, [tuple(p.vertices) for p in o.data.polygons], [tuple(uv[i].uv) for p in o.data.polygons for i in p.loop_indices], bild_mat(stamm, "T_" + stamm)))
    for x in set(bpy.data.objects) - vorher:
        bpy.data.objects.remove(x)

for k, (c, n, g) in enumerate(platz):
    P, polys, uvs, mat = stuecke[k % 2]
    baum = baeume[TEIL(g) if g[-2:] in ("_l", "_r") else "rumpf"]
    a, b, gross = GLIED[g]
    laengs = (b - a).normalized(); laengs = (laengs - n * laengs.dot(n))
    if laengs.length < 0.2:
        continue
    laengs.normalize()
    laengs = Matrix.Rotation(rng.uniform(-0.28, 0.28), 3, n) @ laengs
    quer = n.cross(laengs)
    L = rng.uniform(11.5, 16.0) * gross
    breit = (P[:, 1].max() - P[:, 1].min())
    W = rng.uniform(6.0, 8.2) * gross / breit
    dick = P[:, 2].max() - P[:, 2].min()
    D = rng.uniform(1.0, 1.7) / dick
    heb = rng.uniform(0.1, 0.6)
    V = []
    for u, v, w in P:
        q = c + laengs * (u * L) + quer * (v * W)
        treff = baum.ray_cast(q + n * 9.0, -n, 18.0)
        basis = treff[0] if treff[0] is not None else q - n * 3.5
        # the lower end stands off a little, like shingles
        V.append(q.lerp(basis, 0.93) + n * ((w - P[:, 2].min()) * D + heb + (u + 0.5) * 1.1))
    m = bpy.data.meshes.new("Platte"); m.from_pydata(V, [], polys)
    ul = m.uv_layers.new(name="UV")
    ul.data.foreach_set("uv", [x for t in uvs for x in t])
    vc = m.color_attributes.new("Rand", "FLOAT_COLOR", "POINT")
    r2 = np.maximum(np.abs(P[:, 0]) * 2, np.abs(P[:, 1]) * 2 / breit)
    rand = np.clip((r2 - 0.62) / 0.38, 0, 1) ** 1.3
    for i, x in enumerate(rand):
        vc.data[i].color = (x, x, x, 1)
    m.materials.append(mat); m.shade_smooth()
    o = bpy.data.objects.new("Platte", m); bpy.context.collection.objects.link(o)

# the layer below: the body a finger thick, charred, with glowing cracks
bpy.ops.object.select_all(action="DESELECT")
unter = koerper.copy(); unter.data = koerper.data.copy(); bpy.context.collection.objects.link(unter)
idx = {i for i, n in enumerate(namen) if n in GLIED}
import bmesh
bm = bmesh.new(); bm.from_mesh(unter.data); dl = bm.verts.layers.deform.active
weg = [v for v in bm.verts if (not v[dl].items()) or max(v[dl].items(), key=lambda t: t[1])[0] not in idx]
bmesh.ops.delete(bm, geom=weg, context="VERTS")
bm.normal_update()
for v in bm.verts:
    v.co += v.normal * (0.9 / koerper.matrix_world.to_scale().x)
bm.to_mesh(unter.data); bm.free()
g = bpy.data.materials.new("Glut"); g.use_nodes = True
nt = g.node_tree; b = nt.nodes["Principled BSDF"]; b.inputs["Base Color"].default_value = (0.012, 0.008, 0.006, 1); b.inputs["Roughness"].default_value = 0.9
tc = nt.nodes.new("ShaderNodeTexCoord")
ns = nt.nodes.new("ShaderNodeTexNoise"); ns.inputs["Scale"].default_value = 0.22; ns.inputs["Detail"].default_value = 6
nt.links.new(tc.outputs["Object"], ns.inputs["Vector"])
rp = nt.nodes.new("ShaderNodeValToRGB"); e = rp.color_ramp.elements
e[0].position, e[0].color = 0.47, (0, 0, 0, 1); e[1].position, e[1].color = 0.74, (1.0, 0.22, 0.02, 1)
z = e.new(0.6); z.color = (0.45, 0.025, 0.001, 1)
nt.links.new(ns.outputs[0], rp.inputs[0]); nt.links.new(rp.outputs[0], b.inputs["Emission Color"]); b.inputs["Emission Strength"].default_value = 3.2 * GLUT
unter.data.materials.clear(); unter.data.materials.append(g)

# picture
sc = bpy.context.scene
for o in list(bpy.data.objects):
    if o.type in ("LIGHT", "CAMERA"):
        bpy.data.objects.remove(o)
root.hide_render = True
sc.render.engine = "CYCLES"; sc.cycles.samples = 96; sc.cycles.use_denoising = True
sc.render.resolution_x, sc.render.resolution_y = 1000, 1300
w = bpy.data.worlds.new("W"); w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.055, 0.065, 1); w.node_tree.nodes["Background"].inputs[1].default_value = 0.7; sc.world = w
sc.view_settings.view_transform = "AgX"
def licht(p, e, f, s):
    l = bpy.data.lights.new("L", "AREA"); l.energy = e; l.color = f; l.size = s
    o = bpy.data.objects.new("L", l); o.location = p; o.rotation_euler = (Vector((0, 0, 105)) - Vector(p)).to_track_quat("-Z", "Y").to_euler(); bpy.context.collection.objects.link(o)
v = 1 if HINTEN else -1
licht((-190, 230 * v, 260), 1700000, (1.0, 0.93, 0.84), 120)
licht((220, -160 * v, 200), 700000, (0.7, 0.82, 1.0), 90)
cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam")); bpy.context.collection.objects.link(cam); sc.camera = cam
cam.data.lens = 70; cam.data.clip_end = 5000
cam.location = (110, 400 * v, 135)
cam.rotation_euler = (Vector((0, 0, 92)) - cam.location).to_track_quat("-Z", "Y").to_euler()
sc.render.filepath = AUS
bpy.ops.render.render(write_still=True)
