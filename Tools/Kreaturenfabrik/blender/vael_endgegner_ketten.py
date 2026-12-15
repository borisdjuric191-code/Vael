"""
Vael – Kreaturenfabrik, Endgegner: Ketten und Gewichte (Blender)
================================================================

Baut die Ketten der Zeichnung aus echten Gliedern an das geriggte Modell (03_blender\\Endgegner_rig.blend):
- ein Kettengürtel um die Hüfte (schräg, vorn tiefer), starr am Becken;
- drei Hängeketten am Gürtel mit schweren Eisengewichten (vorn: Haken-Gewicht knapp über dem Boden, links: lang bis
  auf den Boden mit großem Stachelgewicht, rechts hinten: Gewicht auf Kniehöhe);
- eine Kette vom Halsband über die Brust mit Stachelgewicht auf Kniehöhe.
Jede Hängekette bekommt eine eigene Knochenkette (chain_<x>_NN, je ~10 cm), damit sie in Unreal mit Physik schwingt
und schleift; jedes Glied hängt starr an genau einem Knochen, also verformt sich kein Glied.

Aufruf: blender -b --factory-startup -P vael_endgegner_ketten.py -- <ordner>
Schreibt 03_blender\\Endgegner_ketten.blend und Kontrollbilder 03_blender\\ketten_*.png.
"""
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Vector, Matrix

ORDNER = sys.argv[sys.argv.index("--") + 1]
GLIED_L, GLIED_B, DRAHT = 7.0, 4.6, 1.25           # cm: outer length, outer width, wire thickness
SCHRITT = GLIED_L - 2 * DRAHT                         # link pitch
KNOCHEN_CM = 10.0


def log(*a): print("[Ketten]", *a)


bpy.ops.wm.open_mainfile(filepath=os.path.join(ORDNER, "03_blender", "Endgegner_rig.blend"))
haut = bpy.data.objects["Endgegner"]
arm = bpy.data.objects["SK_Endgegner_Skelett"]
V = np.array([v.co[:] for v in haut.data.vertices])
B = {b.name: (b.head_local.copy(), b.tail_local.copy()) for b in arm.data.bones}

# ---------- link and weight meshes ----------
bm_all = bmesh.new()
glieder = []   # (vertex index range, bone name)


def glied(bm, mitte, richtung, quer):
    """one oval link: a torus stretched along 'richtung', ring plane spanned by richtung and quer"""
    r = DRAHT / 2
    a, b = GLIED_L / 2 - r, GLIED_B / 2 - r
    d, q = richtung.normalized(), quer.normalized()
    n = d.cross(q).normalized()
    ringe, seg = 14, 6
    rows = []
    for i in range(ringe):
        t = 2 * math.pi * i / ringe
        # stadium-like centre line: ellipse with flattened sides
        c = mitte + d * (a * math.copysign(abs(math.cos(t)) ** 0.6, math.cos(t))) + q * (b * math.copysign(abs(math.sin(t)) ** 0.8, math.sin(t)))
        tang = (-d * a * math.sin(t) + q * b * math.cos(t)).normalized()
        out = tang.cross(n).normalized()
        rows.append([bm.verts.new(c + (out * math.cos(s) + n * math.sin(s)) * r) for s in (2 * math.pi * k / seg for k in range(seg))])
    for i in range(ringe):
        for k in range(seg):
            bm.faces.new((rows[i][k], rows[(i + 1) % ringe][k], rows[(i + 1) % ringe][(k + 1) % seg], rows[i][(k + 1) % seg]))
    return [v for row in rows for v in row]


def kette_entlang(bm, punkte, knochen_von):
    """links along a polyline, alternately turned 90 degrees; knochen_von(arc length) -> bone name"""
    L = [0.0]
    for p, q in zip(punkte, punkte[1:]):
        L.append(L[-1] + (q - p).length)
    s, k, out = SCHRITT / 2, 0, []
    while s < L[-1] - SCHRITT / 2:
        i = next(j for j, l in enumerate(L) if l >= s)
        f = (s - L[i - 1]) / max(1e-6, L[i] - L[i - 1])
        p = punkte[i - 1].lerp(punkte[i], f)
        d = (punkte[i] - punkte[i - 1]).normalized()
        quer = d.orthogonal() if k % 2 == 0 else d.cross(d.orthogonal())
        # keep the first orientation stable: use world-up/forward based normal
        ref = Vector((0, 0, 1)) if abs(d.z) < 0.8 else Vector((0, 1, 0))
        q0 = d.cross(ref).normalized()
        quer = q0 if k % 2 == 0 else d.cross(q0).normalized()
        vs = glied(bm, p, d, quer)
        out.append((vs, knochen_von(s)))
        s += SCHRITT
        k += 1
    return out


def gewicht(bm, oben, radius, hoehe, stacheln=8, stachel=5.0):
    """heavy iron weight hanging below 'oben': eye ring, barrel with flange, spikes around"""
    vs = []
    mitte = oben - Vector((0, 0, hoehe / 2 + 2.5))
    r = bmesh.ops.create_cone(bm, cap_ends=True, segments=16, radius1=radius, radius2=radius * 0.8, depth=hoehe,
                              matrix=Matrix.Translation(mitte))
    vs += r["verts"]
    r = bmesh.ops.create_cone(bm, cap_ends=True, segments=16, radius1=radius * 1.18, radius2=radius * 1.18, depth=hoehe * 0.18,
                              matrix=Matrix.Translation(mitte + Vector((0, 0, hoehe * 0.15))))
    vs += r["verts"]
    for i in range(stacheln):
        t = 2 * math.pi * i / stacheln
        dirv = Vector((math.cos(t), math.sin(t), 0))
        base = mitte + dirv * radius * 1.05 + Vector((0, 0, hoehe * 0.15 * (1 if i % 2 else -1)))
        rot = dirv.to_track_quat("Z", "Y").to_matrix().to_4x4()
        r = bmesh.ops.create_cone(bm, cap_ends=True, segments=6, radius1=radius * 0.28, radius2=0.0, depth=stachel,
                                  matrix=Matrix.Translation(base + dirv * stachel / 2) @ rot)
        vs += r["verts"]
    # bottom spike
    r = bmesh.ops.create_cone(bm, cap_ends=True, segments=6, radius1=radius * 0.35, radius2=0.0, depth=stachel,
                              matrix=Matrix.Translation(mitte - Vector((0, 0, hoehe / 2 + stachel / 2))) @ Matrix.Rotation(math.pi, 4, "X"))
    vs += r["verts"]
    # eye ring on top
    vs += glied(bm, oben - Vector((0, 0, 1.0)), Vector((0, 0, 1)), Vector((1, 0, 0)))
    return vs


# ---------- belt path around the waist ----------
mitte_xy = Vector((0, B["pelvis"][0].y, 0))


def guertel_punkte(z_vorne, z_hinten, n=56):
    pts = []
    for i in range(n):
        t = 2 * math.pi * i / n                       # t=0 at the front (-Y), counter-clockwise seen from above
        d = Vector((math.sin(t), -math.cos(t), 0))
        z = z_hinten + (z_vorne - z_hinten) * (0.5 + 0.5 * math.cos(t)) + 2.0 * math.sin(t)  # slanted, slightly lower on one hip
        rel = V[:, :2] - np.array(mitte_xy[:2])
        dist = np.linalg.norm(rel, axis=1)
        m = (np.abs(V[:, 2] - z) < 2.5) & (dist < 32) & (dist > 1e-3)
        cosang = (rel[m] @ np.array(d[:2])) / dist[m]
        sel = dist[m][cosang > math.cos(math.radians(7))]
        r = float(sel.max()) if len(sel) else 16.0
        pts.append((d, r, z))
    rs = np.array([p[1] for p in pts])
    rs = np.maximum(rs, np.convolve(np.r_[rs[-3:], rs, rs[:3]], np.ones(7) / 7, "valid"))   # bridge over gaps, never into the skin
    out = [mitte_xy + d * (r + DRAHT * 1.6) + Vector((0, 0, z)) for (d, _, z), r in zip(pts, rs)]
    return out + [out[0]]


guertel = guertel_punkte(z_vorne=146.0, z_hinten=156.0)
glieder += kette_entlang(bm_all, guertel, lambda s: "pelvis")
log("belt links", len(glieder))


def am_guertel(winkel_grad):
    """belt point closest to a direction (0 = front, 90 = creature's left/+X)"""
    t = math.radians(winkel_grad)
    d = Vector((math.sin(t), -math.cos(t), 0))
    return max(guertel[:-1], key=lambda p: (p - mitte_xy).to_2d().normalized().dot(d.to_2d()))


# ---------- hanging chains with bones ----------
arm.select_set(True)
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode="EDIT")
eb = arm.data.edit_bones
neue_knochen = {}


def haengekette(name, start, unten_z, eltern, gewicht_r, gewicht_h, versatz=Vector((0, 0, 0))):
    ende = Vector((start.x, start.y, unten_z)) + versatz
    laenge = (ende - start).length
    n = max(2, round(laenge / KNOCHEN_CM))
    pts = [start.lerp(ende, i / n) for i in range(n + 1)]
    namen = []
    for i in range(n):
        b = eb.new(f"chain_{name}_{i + 1:02d}")
        b.head, b.tail = pts[i], pts[i + 1]
        b.parent = eb[eltern] if i == 0 else eb[namen[-1]]
        b.use_connect = i > 0
        namen.append(b.name)
    neue_knochen[name] = (pts, namen)
    return pts, namen, laenge


ketten_def = [
    # name, start, lowest z (cm), parent, weight radius, weight height, offset of the lower end
    ("vorne", am_guertel(14) + Vector((0, -1.5, -1)), 22.0, "pelvis", 6.0, 10.0, Vector((3, -6, 0))),
    ("links", am_guertel(75) + Vector((1.5, 0, -1)), 9.0, "pelvis", 8.5, 13.0, Vector((6, -4, 0))),
    ("rechts", am_guertel(-115) + Vector((-1.5, 1, -1)), 78.0, "pelvis", 6.5, 10.0, Vector((-3, 2, 0))),
]
# collar: front-most point of the collar ring
m = (np.abs(V[:, 0]) < 3) & (V[:, 2] > 205) & (V[:, 2] < 232)
kragen = V[m][np.argmin(V[m][:, 1])]
ketten_def.append(("hals", Vector(kragen) + Vector((-5, -2.5, -2)), 88.0, "neck_01", 6.5, 10.0, Vector((-9, -12, 0))))

kettendaten = []
for name, start, uz, eltern, gr, gh, vs in ketten_def:
    pts, namen, laenge = haengekette(name, start, uz + gh + 6, eltern, gr, gh, vs)
    kettendaten.append((name, pts, namen, gr, gh))
    log(f"chain {name}: {laenge:.0f} cm, {len(namen)} bones")
bpy.ops.object.mode_set(mode="OBJECT")

for name, pts, namen, gr, gh in kettendaten:
    seg = (pts[-1] - pts[0]).length / len(namen)
    glieder += kette_entlang(bm_all, pts, lambda s, namen=namen, seg=seg: namen[min(len(namen) - 1, int(s / seg))])
    vs = gewicht(bm_all, pts[-1], gr, gh)
    glieder.append((vs, namen[-1]))

kette = bpy.data.meshes.new("Endgegner_Ketten")
bm_all.to_mesh(kette)
ko = bpy.data.objects.new("Endgegner_Ketten", kette)
bpy.context.scene.collection.objects.link(ko)
# vertex groups by link (bmesh vertex order == mesh order)
idx = {v: i for i, v in enumerate(bm_all.verts)}
gruppen = {}
for vs, bone in glieder:
    g = gruppen.get(bone) or ko.vertex_groups.new(name=bone)
    gruppen[bone] = g
    g.add([idx[v] for v in vs], 1.0, "REPLACE")
bm_all.free()
mod = ko.modifiers.new("Armature", "ARMATURE"); mod.object = arm
ko.parent = arm
for p in kette.polygons:
    p.use_smooth = True
mat = bpy.data.materials.new("M_Endgegner_Kette")
mat.use_nodes = True
bsdf = mat.node_tree.nodes["Principled BSDF"]
bsdf.inputs["Base Color"].default_value = (0.11, 0.06, 0.038, 1)
bsdf.inputs["Metallic"].default_value = 0.85
bsdf.inputs["Roughness"].default_value = 0.78
kette.materials.append(mat)
log("chain mesh tris", sum(len(p.vertices) - 2 for p in kette.polygons))
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ORDNER, "03_blender", "Endgegner_ketten.blend"))

# ---------- check renders ----------
sc = bpy.context.scene
sc.render.engine = "BLENDER_EEVEE"
w = bpy.data.worlds.new("W"); sc.world = w; w.color = (0.25, 0.25, 0.25)
sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN")); sc.collection.objects.link(sun)
sun.data.energy = 3; sun.rotation_euler = (math.radians(50), 0, math.radians(30))
cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam")); sc.collection.objects.link(cam); sc.camera = cam
cam.data.type = "ORTHO"; cam.data.ortho_scale = 210
sc.render.resolution_x, sc.render.resolution_y = 900, 1100
for nm, ang in (("vorne", 0), ("seite", 90), ("hinten", 180)):
    a = math.radians(ang)
    cam.location = Vector((math.sin(a) * 1000, -math.cos(a) * 1000, 105)); cam.rotation_euler = (math.radians(90), 0, a)
    cam.data.clip_end = 3000
    sc.render.filepath = os.path.join(ORDNER, "03_blender", f"ketten_{nm}.png")
    bpy.ops.render.render(write_still=True)
log("DONE")
