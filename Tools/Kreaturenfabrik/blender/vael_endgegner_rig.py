"""
Vael – Kreaturenfabrik, Endgegner (Blender)
===========================================

Baut das Skelett des Endgegners (Region Herz) aus dem reduzierten Tripo-Modell:
- Körper mit Unreal-ähnlichen Knochennamen (pelvis, spine_01..05, neck, head, clavicle/upperarm/lowerarm/hand, thigh/calf/foot/ball),
  damit Menschen-Animationen später per Retargeting passen;
- Kiefer, Finger (ein Knochen je Hand, für Krallen-Greifen), Flügel je Seite (Ober-, Unterarm, vier Fingerstrahlen à 3 Glieder),
  ein langer Schwanz aus vielen Gliedern, dessen Mittellinie am Modell entlang verfolgt wird.
Gelenke kommen aus groben Bildschirm-Schätzungen (Vorder-/Seitenansicht) und werden in die Mitte des Gliedes geschnappt.

Aufruf:
  blender -b --factory-startup -P vael_endgegner_rig.py -- <ordner> [pruefen]
<ordner> = C:\\Projekte\\Vael_Quellen\\Endgegner (liest 03_blender\\Endgegner_niedrig.blend, schreibt 03_blender\\Endgegner_rig.blend).
"pruefen" rendert nur Kontrollbilder der Knochen (03_blender\\pruefen_*.png) und bindet nicht.
"""
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Vector, Matrix
from mathutils.kdtree import KDTree

args = sys.argv[sys.argv.index("--") + 1:]
ORDNER = args[0]
NUR_PRUEFEN = "pruefen" in args[1:]
HOEHE_CM = 300.0          # final height incl. horns
K = 0.0010454             # metres per pixel of the 900x1100 front/side reference renders (model 1 m tall)
SCHWANZ_GLIEDER = 26


def log(*a): print("[Endgegner]", *a)


def px(u, v):
    """reference pixel (front render) -> world x, z at 1 m scale"""
    return (u - 450) * K, 0.5 + (550 - v) * K


bpy.ops.wm.open_mainfile(filepath=os.path.join(ORDNER, "03_blender", "Endgegner_niedrig.blend"))
for o in list(bpy.data.objects):
    if o.name != "Endgegner":
        bpy.data.objects.remove(o)
obj = bpy.data.objects["Endgegner"]
V = np.array([v.co[:] for v in obj.data.vertices])
kd = KDTree(len(V))
for i, c in enumerate(V):
    kd.insert(c, i)
kd.balance()


def snap(u, v, yg, r=0.02, yr=0.07):
    """column through (x,z) of the front view: centre of the limb in depth near yg"""
    x, z = px(u, v)
    for rr, yy in ((r, yr), (r * 1.6, yr * 1.6)):
        m = ((V[:, 0] - x) ** 2 + (V[:, 2] - z) ** 2 < rr * rr) & (np.abs(V[:, 1] - yg) < yy)
        if m.sum() >= 6:
            ys = V[m, 1]
            return Vector((x, (ys.min() + ys.max()) / 2, z))
    log("WARN no verts at", u, v)
    return Vector((x, yg, z))


def spiegel(p):
    return Vector((-p.x, p.y, p.z))


# ---------- joints (left side = +X; right side snapped separately from mirrored guesses) ----------
J = {}
spine = [("pelvis", 450, 565, -0.050), ("spine_01", 450, 520, -0.052), ("spine_02", 450, 475, -0.056),
         ("spine_03", 450, 430, -0.064), ("spine_04", 450, 388, -0.074), ("spine_05", 450, 350, -0.085),
         ("neck_01", 450, 325, -0.110), ("neck_02", 450, 298, -0.155), ("head", 450, 262, -0.215)]
for n, u, v, y in spine:
    if n.startswith(("pelvis", "spine")):
        # the chest column is cut by sternum groove and back spikes: lay the spine as a smooth hunched line instead
        J[n] = Vector((0, y + 0.005, px(u, v)[1]))
    else:
        J[n] = snap(u, v, y, r=0.025, yr=0.06)
J["head_end"] = Vector((0, J["head"].y + 0.01, px(450, 168)[1]))
J["jaw"] = J["head"] + Vector((0, -0.01, -0.015))
J["jaw_end"] = Vector((0, -0.275, px(450, 318)[1]))

seite = {  # name: (u, v, y guess) for the LEFT side
    "clavicle": (472, 332, -0.070), "upperarm": (545, 345, -0.075), "lowerarm": (612, 505, -0.080),
    "hand": (622, 668, -0.100), "fingers": (620, 722, -0.105), "fingers_end": (614, 798, -0.105),
    "thigh": (497, 585, -0.040), "calf": (525, 775, -0.030), "foot": (545, 962, -0.005),
    "wing_01": (568, 362, 0.040), "wing_02": (655, 388, 0.025), "wing_03": (728, 152, -0.090),
    # four finger rays from the wing wrist, 3 links each (two inner points + claw tip)
    "wingf1_a": (872, 420, -0.02), "wingf1_b": (872, 650, 0.03), "wingf1_end": (745, 972, 0.09),
    "wingf2_a": (790, 430, 0.00), "wingf2_b": (752, 610, 0.04), "wingf2_end": (722, 765, 0.07),
    "wingf3_a": (765, 360, 0.00), "wingf3_b": (728, 510, 0.03), "wingf3_end": (700, 635, 0.06),
    "wingf4_a": (720, 320, 0.01), "wingf4_b": (690, 440, 0.03), "wingf4_end": (640, 545, 0.05),
}
for n, (u, v, y) in seite.items():
    yr = 0.09 if n.startswith("wing") else 0.06
    J[n + "_l"] = snap(u, v, y, yr=yr)
    J[n + "_r"] = snap(900 - u, v, y, yr=yr)
for s in "lr":
    f = J["foot_" + s]
    J["ball_" + s] = Vector((f.x * 1.04, f.y - 0.075, 0.018))
    J["ball_end_" + s] = Vector((f.x * 1.06, f.y - 0.125, 0.012))


# ---------- tail: march along the tube from its root ----------
def schwanz_verfolgen(start, richtung, schritt_min=0.006, max_len=3.0):
    p, d = Vector(start), Vector(richtung).normalized()
    pfad, r, laenge = [p.copy()], 0.035, 0.0
    while laenge < max_len:
        schritt = max(schritt_min, 0.55 * r)
        q = p + d * schritt
        idx = [i for (_, i, _) in kd.find_range(q, 2.2 * r + schritt)]
        if not idx:
            break
        P = V[idx]
        rel = P - np.array(q[:])
        dd = np.array(d[:])
        along = rel @ dd
        perp = np.linalg.norm(rel - np.outer(along, dd), axis=1)
        m = (np.abs(along) < schritt * 0.6) & (perp < 1.9 * r)
        if m.sum() < 5:
            break
        # centre of the cross-section: middle of its extent along two perpendicular axes
        S = P[m]
        a1 = Vector(dd).orthogonal().normalized(); a2 = Vector(dd).cross(a1).normalized()
        c1, c2 = S @ np.array(a1[:]), S @ np.array(a2[:])
        c = Vector(q) + a1 * ((c1.min() + c1.max()) / 2 - Vector(q).dot(a1)) + a2 * ((c2.min() + c2.max()) / 2 - Vector(q).dot(a2))
        r_neu = max(0.006, 0.5 * max(c1.max() - c1.min(), c2.max() - c2.min()))
        if r_neu > 1.8 * r:   # hit another body part (foot, ground loop): keep the old radius, go straight
            c = q
        else:
            r = 0.7 * r + 0.3 * r_neu
        d_neu = (c - p).normalized()
        d = (d * 0.55 + d_neu * 0.45).normalized()
        laenge += (c - p).length
        p = c
        pfad.append(p.copy())
    log(f"tail traced: {len(pfad)} points, {laenge:.3f} m, last radius {r:.4f}")
    return pfad


wurzel = J["pelvis"] + Vector((0, 0.11, -0.03))
pfad = schwanz_verfolgen(wurzel, (0, 0.45, -1))


def gleich_teilen(pfad, n):
    L = [0.0]
    for a, b in zip(pfad, pfad[1:]):
        L.append(L[-1] + (b - a).length)
    out = []
    for k in range(n + 1):
        t = L[-1] * k / n
        i = max(1, next((j for j, l in enumerate(L) if l >= t), len(L) - 1))
        f = (t - L[i - 1]) / max(1e-9, L[i] - L[i - 1])
        out.append(pfad[i - 1].lerp(pfad[i], f))
    return out


tail = gleich_teilen(pfad, SCHWANZ_GLIEDER)

# ---------- armature ----------
arm_data = bpy.data.armatures.new("SK_Endgegner_Skelett")
arm = bpy.data.objects.new("SK_Endgegner_Skelett", arm_data)
bpy.context.scene.collection.objects.link(arm)
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode="EDIT")
eb = arm_data.edit_bones


def knochen(name, kopf, schwanz, eltern=None, verbunden=False):
    b = eb.new(name)
    b.head, b.tail = Vector(kopf), Vector(schwanz)
    if (b.tail - b.head).length < 1e-4:
        b.tail = b.head + Vector((0, 0, 0.01))
    if eltern:
        b.parent = eb[eltern]
        b.use_connect = verbunden
    b.roll = 0
    return b


root = knochen("root", (0, 0, 0), (0, 0.05, 0))
knochen("pelvis", J["pelvis"], J["spine_01"], "root")
kette = ["pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "neck_02", "head"]
for a, b, nxt in zip(kette[1:], kette[2:] + ["head_end"], kette[3:] + ["head_end", None]):
    pass
for i in range(1, len(kette)):
    n = kette[i]
    ziel = J[kette[i + 1]] if i + 1 < len(kette) else J["head_end"]
    knochen(n, J[n], ziel, kette[i - 1], verbunden=True)
knochen("jaw", J["jaw"], J["jaw_end"], "head")
for s in "lr":
    knochen(f"clavicle_{s}", J[f"clavicle_{s}"], J[f"upperarm_{s}"], "spine_05")
    knochen(f"upperarm_{s}", J[f"upperarm_{s}"], J[f"lowerarm_{s}"], f"clavicle_{s}", True)
    knochen(f"lowerarm_{s}", J[f"lowerarm_{s}"], J[f"hand_{s}"], f"upperarm_{s}", True)
    knochen(f"hand_{s}", J[f"hand_{s}"], J[f"fingers_{s}"], f"lowerarm_{s}", True)
    knochen(f"fingers_{s}", J[f"fingers_{s}"], J[f"fingers_end_{s}"], f"hand_{s}", True)
    knochen(f"thigh_{s}", J[f"thigh_{s}"], J[f"calf_{s}"], "pelvis")
    knochen(f"calf_{s}", J[f"calf_{s}"], J[f"foot_{s}"], f"thigh_{s}", True)
    knochen(f"foot_{s}", J[f"foot_{s}"], J[f"ball_{s}"], f"calf_{s}", True)
    knochen(f"ball_{s}", J[f"ball_{s}"], J[f"ball_end_{s}"], f"foot_{s}", True)
    knochen(f"wing_01_{s}", J[f"wing_01_{s}"], J[f"wing_02_{s}"], "spine_05")
    knochen(f"wing_02_{s}", J[f"wing_02_{s}"], J[f"wing_03_{s}"], f"wing_01_{s}", True)
    knochen(f"wing_03_{s}", J[f"wing_03_{s}"], J[f"wing_03_{s}"] + (J[f"wing_03_{s}"] - J[f"wing_02_{s}"]).normalized() * 0.03,
            f"wing_02_{s}", True)
    for f in range(1, 5):
        pts = [J[f"wing_03_{s}"], J[f"wingf{f}_a_{s}"], J[f"wingf{f}_b_{s}"], J[f"wingf{f}_end_{s}"]]
        eltern = f"wing_03_{s}"
        for g in range(3):
            n = f"wing_finger{f}_{g + 1:02d}_{s}"
            knochen(n, pts[g], pts[g + 1], eltern, verbunden=(g > 0))
            eltern = n
eltern = "pelvis"
for i in range(SCHWANZ_GLIEDER):
    n = f"tail_{i + 1:02d}"
    knochen(n, tail[i], tail[i + 1], eltern, verbunden=(i > 0))
    eltern = n
bpy.ops.object.mode_set(mode="OBJECT")
log("bones", len(arm_data.bones))


# ---------- check renders: bones as red tubes over an x-ray body ----------
def pruefbilder():
    sc = bpy.context.scene
    mat = bpy.data.materials.new("Rot"); mat.diffuse_color = (1, 0.1, 0.05, 1)
    tubes = []
    for b in arm_data.bones:
        h, t = arm.matrix_world @ b.head_local, arm.matrix_world @ b.tail_local
        cu = bpy.data.curves.new(b.name, "CURVE"); cu.dimensions = "3D"; cu.bevel_depth = 0.004
        sp = cu.splines.new("POLY"); sp.points.add(1)
        sp.points[0].co = (*h, 1); sp.points[1].co = (*t, 1)
        o = bpy.data.objects.new("T_" + b.name, cu); o.data.materials.append(mat); o.color = (1, 0.1, 0.05, 1)
        sc.collection.objects.link(o); tubes.append(o)
    obj.color = (0.6, 0.6, 0.6, 1)
    sc.render.engine = "BLENDER_WORKBENCH"
    sh = sc.display.shading
    sh.light = "STUDIO"; sh.color_type = "OBJECT"; sh.show_xray = True; sh.xray_alpha = 0.35
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam")); sc.collection.objects.link(cam); sc.camera = cam
    cam.data.type = "ORTHO"; cam.data.ortho_scale = 1.15
    sc.render.resolution_x, sc.render.resolution_y = 900, 1100
    for name, ang in (("vorne", 0), ("seite", 90), ("oben", None)):
        if ang is None:
            cam.location = (0, 0, 10); cam.rotation_euler = (0, 0, 0); sc.render.resolution_y = 900
        else:
            a = math.radians(ang)
            cam.location = Vector((math.sin(a) * 10, -math.cos(a) * 10, 0.5)); cam.rotation_euler = (math.radians(90), 0, a)
        sc.render.filepath = os.path.join(ORDNER, "03_blender", f"pruefen_{name}.png")
        bpy.ops.render.render(write_still=True)
    for o in tubes:
        bpy.data.objects.remove(o)


if NUR_PRUEFEN:
    pruefbilder()
    log("DONE check")
    sys.exit(0)


# ---------- real size (cm like Unreal), bind with Blender's heat weights ----------
def gruppe_von(name):
    for k, g in (("tail", "Schwanz"), ("wing", "Fluegel"), ("upperarm", "Arm"), ("lowerarm", "Arm"), ("hand", "Arm"),
                 ("fingers", "Arm"), ("thigh", "Bein"), ("calf", "Bein"), ("foot", "Bein"), ("ball", "Bein")):
        if name.startswith(k):
            return g
    return "Rumpf"


def beruehrungen(obj):
    """vertices pulled hard by two limbs that should not touch (tail on foot, wing on arm, wing tip on tail)"""
    namen = {g.index: g.name for g in obj.vertex_groups}
    paare = {}
    for v in obj.data.vertices:
        s = {}
        for g in v.groups:
            if g.weight > 0.2:
                k = gruppe_von(namen[g.group])
                s[k] = s.get(k, 0) + g.weight
        ks = sorted(k for k in s if k != "Rumpf")
        for i in range(len(ks)):
            for j in range(i + 1, len(ks)):
                paare[(ks[i], ks[j])] = paare.get((ks[i], ks[j]), 0) + 1
    log("mixed limb weights:", paare)


def schwanz_bein_entkoppeln(obj):
    """tail root and buttocks/thighs share skin after heat weighting: the weaker of the two goes to the pelvis,
    so lifting a leg does not drag the tail base and a whipping tail does not pull the thigh"""
    gi = {g.name: g.index for g in obj.vertex_groups}
    namen = {i: n for n, i in gi.items()}
    pel = obj.vertex_groups["pelvis"]
    n = 0
    for v in obj.data.vertices:
        t = [(g.group, g.weight) for g in v.groups if namen[g.group].startswith("tail_")]
        b = [(g.group, g.weight) for g in v.groups if namen[g.group].startswith("thigh_")]
        st, sb = sum(w for _, w in t), sum(w for _, w in b)
        if st > 0.05 and sb > 0.05:
            schwach = t if st < sb else b
            for gidx, w in schwach:
                obj.vertex_groups[gidx].remove([v.index])
                pel.add([v.index], w, "ADD")
            n += 1
    log("tail/thigh decoupled on", n, "verts")


sc = bpy.context.scene
sc.unit_settings.scale_length = 1.0 / 100
f = HOEHE_CM / max(v.co.z for v in obj.data.vertices)
for o in (obj, arm):
    o.select_set(False)
obj.data.transform(Matrix.Scale(f, 4))
obj.matrix_world = Matrix.Identity(4)
arm.scale = (f, f, f)
bpy.context.view_layer.objects.active = arm
arm.select_set(True)
bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
arm_data.bones["root"].use_deform = False
log(f"scaled x{f:.1f}: height {HOEHE_CM} cm")

bpy.ops.object.select_all(action="DESELECT")
obj.select_set(True); arm.select_set(True)
bpy.context.view_layer.objects.active = arm
bpy.ops.object.parent_set(type="ARMATURE_AUTO")
leer = [g.name for g in obj.vertex_groups if not any(g.index == x.group for v in list(obj.data.vertices)[::7] for x in v.groups)]
log("groups", len(obj.vertex_groups), "empty-looking:", leer[:20])
schwanz_bein_entkoppeln(obj)
beruehrungen(obj)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ORDNER, "03_blender", "Endgegner_rig.blend"))
log("DONE rig")
