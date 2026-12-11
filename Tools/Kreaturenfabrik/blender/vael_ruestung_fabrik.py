"""Kreaturenfabrik 2, Stationen 4-7 für Rüstungen (11.12.2026, zuerst am Aschenjäger II).

Nimmt die geschnittenen, geriggten Rüstungsteile (FBX je Teil, wie sie vael_aschenjaeger_rig.py schreibt) und
1. passt sie an die Proportionen des Tripo-Grundkörpers an: jeder Knochen wird auf Lage, Richtung und Länge des gleichnamigen
   Körperknochens gezogen (die Rüstung wächst oder schrumpft dabei mit), danach ist das die Ruhepose;
2. setzt sie auf das Skelett des Grundkörpers (88 Knochen, gleiche Ruhepose: im Spiel folgt jedes Teil dem Körper exakt);
   Schwingketten (mantel_*) bleiben als Kinder ihrer Eltern erhalten;
3. Gewichte: vom Grundkörper übertragen (Robust Weight Transfer: nächste Fläche mit Lagen- und Winkelgrenze, der Rest
   über einen Punktwolken-Laplace ergänzt), Kettengewichte bleiben; jedes lose Teil (Feder, Platte) wird starr (gemittelt);
   höchstens 4 Einflüsse;
4. Dehnungstest in drei Posen; schreibt die Teile als FBX.

Aufruf: blender -b --factory-startup -P vael_ruestung_fabrik.py -- <rig_ordner_ein> <ordner_aus> <PREFIX> [mann|frau]
"""
import bpy, bmesh, math, os, shutil, sys, json
import numpy as np
from mathutils import Matrix, Vector

sys.path.append("C:/Users/boris/Tools/blender_deps")
sys.path.append("C:/Users/boris/Tools/blender_addons/robust_weight_transfer")
import scipy.sparse as sps
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree
from weighttransfer import find_matches_closest_surface, inpaint

args = sys.argv[sys.argv.index("--") + 1:]
EIN, AUS, PREFIX = args[0], args[1], args[2]
GESCHLECHT = args[3] if len(args) > 3 else "mann"
KOERPER = "C:/Projekte/Vael_Quellen/Ingenieur/Grundkoerper/{}/04_export".format("Mann" if GESCHLECHT == "mann" else "Frau")
KOERPER_NAME = "SK_Ingenieur{}".format("Mann" if GESCHLECHT == "mann" else "Frau")
TEILE = ["Kopf", "Brust", "Arme", "Beine"]
# lose Teile bis zu dieser Größe (Diagonale, m) bewegen sich als Ganzes: Federn, Platten, Schnallen; größere (Hosenbein,
# Ärmel, Mantelbahn) biegen sich mit den Gelenken
STARR_BIS = 0.25
# Längenänderung je Knochen begrenzen: nur die Gelenklage muss genau stimmen
STRECKUNG = (0.85, 1.2)
# Übertragung: Punkte weiter als das vom Körper oder mit stärker abweichender Flächenrichtung werden ergänzt statt kopiert
ABSTAND, WINKEL = 0.06, 60.0
EINFLUESSE = 4
GLAETTEN = 20
KETTE = "mantel_"


def log(*a):
    print("FABRIK", *a)


def importieren(pfad):
    vorher = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=pfad)
    return [o for o in bpy.data.objects if o not in vorher]


def welt_kopf(arm, name):
    return arm.matrix_world @ arm.data.bones[name].head_local


# ---------------------------------------------------------------- laden
bpy.ops.wm.read_factory_settings(use_empty=True)
rig, teile = None, {}
for t in TEILE:
    pfad = os.path.join(EIN, "SKM_Ing_{}_{}.fbx".format(PREFIX, t))
    neu = importieren(pfad)
    a = [o for o in neu if o.type == "ARMATURE"][0]
    m = [o for o in neu if o.type == "MESH"][0]
    if rig is None:
        rig = a
        rig.name = "Ruestung_Rig"
    else:
        mw = m.matrix_world.copy()
        m.parent = rig
        m.matrix_world = mw
        bpy.data.objects.remove(a)
    for mod in m.modifiers:
        if mod.type == "ARMATURE":
            mod.object = rig
    m.name = "SKM_Ing_{}_{}".format(PREFIX, t)
    teile[t] = m
neu = importieren(os.path.join(KOERPER, KOERPER_NAME + "_Koerper.fbx"))
koerper_rig = [o for o in neu if o.type == "ARMATURE"][0]
koerper_rig.name = "Koerper_Rig"
koerper = [o for o in neu if o.type == "MESH"][0]
kopf_neu = importieren(os.path.join(KOERPER, KOERPER_NAME + "_Kopf.fbx"))
kopf = [o for o in kopf_neu if o.type == "MESH"][0]
for o in kopf_neu:
    if o.type == "ARMATURE":
        o.name = "Kopf_Rig"
log("geladen", {t: len(m.data.vertices) for t, m in teile.items()}, "Körper", len(koerper.data.vertices), "Kopf", len(kopf.data.vertices))

# ---------------------------------------------------------------- 1. an den Körper anpassen
bpy.context.view_layer.objects.active = rig
bpy.ops.object.mode_set(mode="POSE")
inv = rig.matrix_world.inverted()


def im_rig(p_welt):
    return inv @ p_welt


koerper_knochen = set(koerper_rig.data.bones.keys())


def tiefe(b):
    n = 0
    while b.parent:
        b, n = b.parent, n + 1
    return n


for pb in rig.pose.bones:
    pb.bone.inherit_scale = "NONE"
gezogen = []
for pb in sorted(rig.pose.bones, key=lambda p: tiefe(p.bone)):
    n = pb.name
    if n not in koerper_knochen or n.startswith(KETTE):
        continue
    b = pb.bone
    kopf_ziel = im_rig(welt_kopf(koerper_rig, n))
    # das Kind, auf das der Knochen zeigt (beide Skelette haben es)
    kinder = [c for c in b.children if c.name in koerper_knochen and not c.name.startswith(KETTE)]
    rest = b.matrix_local.copy()
    rot = rest.to_3x3().normalized()
    R = Matrix.Identity(3)
    s = 1.0
    if kinder:
        y = rot.col[1]
        c = max(kinder, key=lambda c: (c.head_local - b.head_local).normalized().dot(y))
        richtung_a = c.head_local - b.head_local
        richtung_b = im_rig(welt_kopf(koerper_rig, c.name)) - kopf_ziel
        if richtung_a.length > 1e-4 and richtung_b.length > 1e-4:
            R = richtung_a.rotation_difference(richtung_b).to_matrix()
            s = min(max(richtung_b.length / richtung_a.length, STRECKUNG[0]), STRECKUNG[1])
    # Länge nur entlang des Knochens (seine Y-Achse), quer bleibt die Rüstung so dick wie sie ist
    S = Matrix.Diagonal((1.0, s, 1.0))
    M = (R @ rot @ S).to_4x4()
    M.translation = kopf_ziel
    pb.matrix = M
    bpy.context.view_layer.update()
    gezogen.append((n, round((kopf_ziel - b.head_local).length * rig.matrix_world.to_scale()[0], 3), round(s, 2)))
log("angepasst", gezogen[:12])
bpy.ops.object.mode_set(mode="OBJECT")
for m in teile.values():
    bpy.context.view_layer.objects.active = m
    for mod in list(m.modifiers):
        if mod.type == "ARMATURE":
            bpy.ops.object.modifier_apply(modifier=mod.name)

# ---------------------------------------------------------------- 2. Körperskelett (Maßstab 1) mit den Ketten
arm_data = bpy.data.armatures.new("root")
neu_rig = bpy.data.objects.new("root", arm_data)
bpy.context.scene.collection.objects.link(neu_rig)
bpy.context.view_layer.objects.active = neu_rig
bpy.ops.object.mode_set(mode="EDIT")
for b in koerper_rig.data.bones:
    eb = arm_data.edit_bones.new(b.name)
    w = koerper_rig.matrix_world @ b.matrix_local
    loc, q, _ = w.decompose()
    eb.head = loc
    eb.tail = loc + q @ Vector((0, max(b.length * koerper_rig.matrix_world.to_scale()[0], 0.005), 0))
    eb.roll = 0.0
    eb.matrix = Matrix.Translation(loc) @ q.to_matrix().to_4x4()
    eb.length = max(b.length * koerper_rig.matrix_world.to_scale()[0], 0.005)
for b in koerper_rig.data.bones:
    if b.parent:
        arm_data.edit_bones[b.name].parent = arm_data.edit_bones[b.parent.name]
# Ketten: Lage aus dem angepassten Rüstungsrig (gepostet), Eltern wie dort
ketten = [pb for pb in rig.pose.bones if pb.name.startswith(KETTE)]
for pb in sorted(ketten, key=lambda p: tiefe(p.bone)):
    eb = arm_data.edit_bones.new(pb.name)
    eb.head = rig.matrix_world @ pb.head
    eb.tail = rig.matrix_world @ pb.tail
    eb.parent = arm_data.edit_bones[pb.parent.name]
bpy.ops.object.mode_set(mode="OBJECT")
log("Skelett", len(arm_data.bones), "Knochen, davon Ketten", len(ketten))

# ---------------------------------------------------------------- 3. Gewichte


def welt_netz(o):
    """Punkte, Dreiecke, Normalen in Weltlage (Dreiecke aus einer Kopie)"""
    me = o.data
    n = len(me.vertices)
    co = np.empty(n * 3, np.float64); me.vertices.foreach_get("co", co); co = co.reshape(n, 3)
    M = np.array(o.matrix_world)
    co = co @ M[:3, :3].T + M[:3, 3]
    me.calc_loop_triangles()
    tri = np.empty(len(me.loop_triangles) * 3, np.int64); me.loop_triangles.foreach_get("vertices", tri)
    nor = np.empty(n * 3, np.float64); me.vertices.foreach_get("normal", nor); nor = nor.reshape(n, 3)
    nor = nor @ np.linalg.inv(M[:3, :3])
    nor /= np.maximum(np.linalg.norm(nor, axis=1, keepdims=True), 1e-9)
    return co, tri.reshape(-1, 3), nor


namen = sorted(set(g.name for g in koerper.vertex_groups) | set(g.name for g in kopf.vertex_groups))
spalte = {n: i for i, n in enumerate(namen)}
quellen_v, quellen_f, quellen_n, quellen_w, versatz = [], [], [], [], 0
for o in (koerper, kopf):
    v, f, nn = welt_netz(o)
    w = np.zeros((len(v), len(namen)))
    gi = {g.index: g.name for g in o.vertex_groups}
    for vert in o.data.vertices:
        for ge in vert.groups:
            w[vert.index, spalte[gi[ge.group]]] += ge.weight
    quellen_v.append(v); quellen_f.append(f + versatz); quellen_n.append(nn); quellen_w.append(w); versatz += len(v)
V1, F1, N1, W1 = np.concatenate(quellen_v), np.concatenate(quellen_f), np.concatenate(quellen_n), np.concatenate(quellen_w)
W1 /= np.maximum(W1.sum(1, keepdims=True), 1e-9)


def nachbarschaft(V, nachbarn=10):
    baum = cKDTree(V)
    _, idx = baum.query(V, k=nachbarn + 1)
    n = len(V)
    zeilen = np.repeat(np.arange(n), nachbarn)
    return sps.csr_matrix((np.full(n * nachbarn, 1.0 / nachbarn), (zeilen, idx[:, 1:].ravel())), shape=(n, n))


def glaetten(V, W, runden=GLAETTEN, staerke=0.5):
    """Weiche Übergänge zwischen den Knochen (über Nachbarpunkte, auch über lose Teile hinweg): wo Schulterplatte und
    Mantel aneinanderstoßen, springt die Gewichtung sonst und die Fläche reißt beim Armheben"""
    A = nachbarschaft(V)
    for _ in range(runden):
        W = (1 - staerke) * W + staerke * (A @ W)
    return W


def ergaenzen(V, W, fest, nachbarn=10, runden=300):
    """Gewichte der Punkte ohne guten Körpertreffer aus ihren Nachbarn (auch über lose Teile hinweg) ausbreiten:
    eine harmonische Ergänzung über den k-nächsten-Nachbarn-Graphen (die libigl-Lösung scheitert an doppelten Punkten)"""
    baum = cKDTree(V)
    _, idx = baum.query(V, k=nachbarn + 1)
    n = len(V)
    zeilen = np.repeat(np.arange(n), nachbarn)
    A = sps.csr_matrix((np.full(n * nachbarn, 1.0 / nachbarn), (zeilen, idx[:, 1:].ravel())), shape=(n, n))
    W = W.copy()
    frei = ~fest
    for _ in range(runden):
        W[frei] = (A @ W)[frei]
    return W


def inseln(m):
    n = len(m.data.vertices)
    e = np.empty(len(m.data.edges) * 2, np.int64); m.data.edges.foreach_get("vertices", e); e = e.reshape(-1, 2)
    g = sps.coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(n, n))
    return connected_components(g, directed=False)[1]


kettennamen = [pb.name for pb in ketten]
alle_gruppen = namen + kettennamen
for t, m in teile.items():
    V2, F2, N2 = welt_netz(m)
    # Kettengewichte der Rüstung bleiben (Mantel): ihr Anteil k
    K = np.zeros((len(V2), len(kettennamen)))
    gi = {g.index: g.name for g in m.vertex_groups}
    for vert in m.data.vertices:
        for ge in vert.groups:
            n = gi[ge.group]
            if n.startswith(KETTE):
                K[vert.index, kettennamen.index(n)] += ge.weight
    k = np.clip(K.sum(1), 0, 1)
    passt, W2 = find_matches_closest_surface(V1, F1, N1, V2, N2, W1, ABSTAND ** 2, WINKEL, True)
    W2 = ergaenzen(V2, W2, passt)
    W2 = np.clip(np.nan_to_num(W2), 0, None)
    W2 /= np.maximum(W2.sum(1, keepdims=True), 1e-9)
    W = np.concatenate([W2 * (1 - k)[:, None], K], axis=1)
    W = glaetten(V2, W)
    # lose Teile starr: jede Insel bis STARR_BIS Punkte bekommt das Mittel ihrer Gewichte
    lab = inseln(m)
    zahl = np.bincount(lab)
    lo = np.full((zahl.size, 3), np.inf); hi = np.full((zahl.size, 3), -np.inf)
    np.minimum.at(lo, lab, V2); np.maximum.at(hi, lab, V2)
    gross = np.linalg.norm(hi - lo, axis=1)
    klein = gross[lab] <= STARR_BIS
    summe = np.zeros((zahl.size, W.shape[1]))
    np.add.at(summe, lab, W)
    mittel = summe / zahl[:, None]
    W[klein] = mittel[lab[klein]]
    # höchstens EINFLUESSE je Punkt
    if W.shape[1] > EINFLUESSE:
        schwach = np.argpartition(W, -EINFLUESSE, axis=1)[:, :-EINFLUESSE]
        np.put_along_axis(W, schwach, 0.0, axis=1)
    W /= np.maximum(W.sum(1, keepdims=True), 1e-9)
    for g in list(m.vertex_groups):
        m.vertex_groups.remove(g)
    for j, n in enumerate(alle_gruppen):
        spalte_w = W[:, j]
        idx = np.nonzero(spalte_w > 1e-3)[0]
        if idx.size == 0:
            continue
        vg = m.vertex_groups.new(name=n)
        for i in idx:
            vg.add([int(i)], float(spalte_w[i]), "REPLACE")
    mw = m.matrix_world.copy()
    m.parent = neu_rig
    m.matrix_world = mw
    mod = m.modifiers.new("Skelett", "ARMATURE")
    mod.object = neu_rig
    log(t, "Punkte", len(V2), "vom Körper kopiert", int(passt.sum()), "ergänzt", int((~passt).sum()),
        "Mantelanteil", round(float(k.mean()), 2), "starr", int(klein.sum()), "Inseln", int(zahl.size), "davon starr", int((gross <= STARR_BIS).sum()))

# ---------------------------------------------------------------- 4. Dehnungstest
POSEN = {
    "Lauf": [("thigh_l", (1, 0, 0), -60), ("calf_l", (1, 0, 0), 75), ("thigh_r", (1, 0, 0), 35), ("calf_r", (1, 0, 0), 20)],
    "Arme": [("upperarm_l", (1, 0, 0), -75), ("lowerarm_l", (1, 0, 0), -80), ("upperarm_r", (1, 0, 0), 45), ("upperarm_r", (0, 1, 0), -40)],
    "Drehen": [("spine_03", (0, 0, 1), 25), ("spine_05", (0, 0, 1), 20), ("pelvis", (1, 0, 0), -15)],
    "Faust": [("index_01_l", (1, 0, 0), 70), ("middle_01_l", (1, 0, 0), 70), ("ring_01_l", (1, 0, 0), 70), ("pinky_01_l", (1, 0, 0), 70)],
}


def laengen(m, kanten):
    dg = bpy.context.evaluated_depsgraph_get()
    me = m.evaluated_get(dg).to_mesh()
    co = np.empty(len(me.vertices) * 3); me.vertices.foreach_get("co", co); co = co.reshape(-1, 3)
    m.evaluated_get(dg).to_mesh_clear()
    return np.linalg.norm(co[kanten[:, 0]] - co[kanten[:, 1]], axis=1)


kanten = {}
for t, m in teile.items():
    e = np.empty(len(m.data.edges) * 2, np.int64); m.data.edges.foreach_get("vertices", e); kanten[t] = e.reshape(-1, 2)
ruhe = {t: laengen(m, kanten[t]) for t, m in teile.items()}
bpy.context.view_layer.objects.active = neu_rig
bpy.ops.object.mode_set(mode="POSE")
ergebnis = {}
for name, drehungen in POSEN.items():
    for pb in neu_rig.pose.bones:
        pb.matrix_basis = Matrix()
    bpy.context.view_layer.update()
    for b, achse, grad in drehungen:
        pb = neu_rig.pose.bones[b]
        h = pb.head.copy()
        pb.matrix = Matrix.Translation(h) @ Matrix.Rotation(math.radians(grad), 4, Vector(achse)) @ Matrix.Translation(-h) @ pb.matrix
        bpy.context.view_layer.update()
    gesamt = schlecht = 0
    schlimmste = 1.0
    for t, m in teile.items():
        l1 = laengen(m, kanten[t])
        ok = ruhe[t] > 1e-5
        r = l1[ok] / ruhe[t][ok]
        boese = np.nonzero(ok)[0][(r > 1.5) | (r < 0.6)]
        if boese.size:
            gi = {g.index: g.name for g in m.vertex_groups}
            wo = {}
            for e in boese[:4000]:
                for vi in kanten[t][e]:
                    v = m.data.vertices[int(vi)]
                    if v.groups:
                        top = max(v.groups, key=lambda g: g.weight)
                        wo[gi[top.group]] = wo.get(gi[top.group], 0) + 1
            log("  riss", name, t, boese.size, sorted(wo.items(), key=lambda x: -x[1])[:6])
        gesamt += r.size
        schlecht += int(((r > 1.5) | (r < 0.6)).sum())
        if r.size:
            schlimmste = max(schlimmste, float(r.max()), float(1 / max(r.min(), 1e-6)))
    ergebnis[name] = (round(100.0 * schlecht / max(gesamt, 1), 2), round(schlimmste, 1))
for pb in neu_rig.pose.bones:
    pb.matrix_basis = Matrix()
bpy.ops.object.mode_set(mode="OBJECT")
log("DEHNUNG", " | ".join("{}: {} % gerissen, schlimmste x{}".format(n, *v) for n, v in ergebnis.items()))

# ---------------------------------------------------------------- Export
os.makedirs(AUS, exist_ok=True)
for o in (rig, koerper_rig, koerper, kopf) + tuple(o for o in kopf_neu if o.type == "ARMATURE"):
    if o.name in bpy.data.objects:
        bpy.data.objects.remove(o)
for t, m in teile.items():
    bpy.ops.object.select_all(action="DESELECT")
    neu_rig.select_set(True)
    m.select_set(True)
    bpy.context.view_layer.objects.active = neu_rig
    bpy.ops.export_scene.fbx(filepath=os.path.join(AUS, m.name + ".fbx"), use_selection=True, object_types={"ARMATURE", "MESH"},
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL", add_leaf_bones=False, bake_anim=False,
                             use_armature_deform_only=False, mesh_smooth_type="FACE", path_mode="STRIP", armature_nodetype="NULL")
if os.path.isdir(os.path.join(EIN, "Texturen")):
    shutil.copytree(os.path.join(EIN, "Texturen"), os.path.join(AUS, "Texturen"), dirs_exist_ok=True)
json.dump({"dehnung": ergebnis}, open(os.path.join(AUS, "fabrik_bericht.json"), "w"), indent=1)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(AUS, "Ruestung_Fabrik.blend"))
log("fertig", AUS)
