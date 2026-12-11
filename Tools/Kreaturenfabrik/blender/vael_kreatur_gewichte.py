"""Kreaturenfabrik 2, Station 5+7 für Kreaturen mit fertigen Clips (11.12.2026, zuerst an den Rankenluchsen).

Öffnet die Arbeitsdatei einer Kreatur (Skelett, Haut, Animationen), misst über ALLE Clips, wie stark die Haut reißt,
überarbeitet die Gewichte und misst noch einmal:
- Glätten entlang der Haut (Kanten), damit Übergänge zwischen Knochen weich werden (Schulter, Hals, Schwanz);
- lose kleine Teile (Mähnenblüten, Blätter, Krallen) starr: sie folgen als Ganzes;
- höchstens 4 Einflüsse.
Skelett, Clips und alles andere bleiben unverändert. Gespeichert wird nur, wenn die Messung besser ist.

Aufruf: blender -b --factory-startup -P vael_kreatur_gewichte.py -- <arbeit.blend> [glaetten_runden] [staerke] [schutz]
schutz: Knochen, deren Grenze scharf bleiben soll (Kiefer: Ober- und Unterlippe dürfen sich nicht verschmieren), Komma-getrennt
"""
import bpy, os, shutil, sys
import numpy as np

sys.path.append("C:/Users/boris/Tools/blender_deps")
import scipy.sparse as sps
from scipy.sparse.csgraph import connected_components

args = sys.argv[sys.argv.index("--") + 1:]
DATEI = args[0]
RUNDEN = int(args[1]) if len(args) > 1 else 8
STAERKE = float(args[2]) if len(args) > 2 else 0.5
SCHUTZ = set(args[3].split(",")) if len(args) > 3 and args[3] else {"kiefer", "zunge"}
STARR_BIS = 0.06  # Diagonale loser Teile, Anteil der Körperlänge
EINFLUESSE = 4


def log(*a):
    print("GEWICHTE", *a)


bpy.ops.wm.open_mainfile(filepath=DATEI)
arm = next(o for o in bpy.data.objects if o.type == "ARMATURE" and o.animation_data is not None) if any(
    o.type == "ARMATURE" and o.animation_data for o in bpy.data.objects) else next(o for o in bpy.data.objects if o.type == "ARMATURE")
haut = [o for o in bpy.data.objects if o.type == "MESH" and o.find_armature() == arm and len(o.data.vertices) > 200]
log("Skelett", arm.name, "Häute", [(m.name, len(m.data.vertices)) for m in haut])
clips = [a for a in bpy.data.actions if a.users > 0 or a.use_fake_user]
if arm.animation_data is None:
    arm.animation_data_create()
start_clip = arm.animation_data.action


def kanten(m):
    e = np.empty(len(m.data.edges) * 2, np.int64)
    m.data.edges.foreach_get("vertices", e)
    return e.reshape(-1, 2)


def lage(m):
    dg = bpy.context.evaluated_depsgraph_get()
    me = m.evaluated_get(dg).to_mesh()
    c = np.empty(len(me.vertices) * 3)
    me.vertices.foreach_get("co", c)
    m.evaluated_get(dg).to_mesh_clear()
    return c.reshape(-1, 3)


def clip_setzen(a):
    arm.animation_data.action = a
    if a is not None and hasattr(arm.animation_data, "action_slot") and len(a.slots):
        arm.animation_data.action_slot = a.slots[0]


E = {m.name: kanten(m) for m in haut}


def naht_paare(m):
    """Punktpaare an derselben Stelle: das rohe Tripo-Netz ist an jeder Texturnaht aufgetrennt. Sie gelten als
    verbunden (für Inseln und Glätten), sonst würden Hautflecken als „lose Teile“ starr und die Nähte klafften"""
    co = np.empty(len(m.data.vertices) * 3); m.data.vertices.foreach_get("co", co)
    schluessel = np.round(co.reshape(-1, 3) / 1e-5).astype(np.int64)
    _, ids = np.unique(schluessel, axis=0, return_inverse=True)
    ids = ids.ravel()
    ordnung = np.argsort(ids, kind="stable")
    gleich = ids[ordnung][1:] == ids[ordnung][:-1]
    return np.stack([ordnung[:-1][gleich], ordnung[1:][gleich]], 1)


NAHT = {m.name: naht_paare(m) for m in haut}
for m in haut:
    log(m.name, "Nahtpaare", len(NAHT[m.name]))


def koerper_laenge():
    co = np.concatenate([np.array([v.co for v in m.data.vertices]) for m in haut])
    return float(np.linalg.norm(co.max(0) - co.min(0)))


KOERPER = koerper_laenge()


def messen():
    """Je Clip der Anteil gerissener Kanten im schlimmsten Bild; Mittel und Maximum über alle Clips"""
    clip_setzen(None)
    for pb in arm.pose.bones:
        pb.matrix_basis.identity()
    bpy.context.view_layer.update()
    ruhe = {}
    for m in haut:
        p = lage(m)
        ruhe[m.name] = np.linalg.norm(p[E[m.name][:, 0]] - p[E[m.name][:, 1]], axis=1)
    werte = []
    for a in clips:
        clip_setzen(a)
        f0, f1 = (int(x) for x in a.frame_range)
        schlimm = 0.0
        for f in range(f0, f1 + 1, max(1, (f1 - f0) // 12)):
            bpy.context.scene.frame_set(f)
            gesamt = boese = 0
            for m in haut:
                p = lage(m)
                nh = NAHT[m.name]
                if len(nh):
                    luecke = np.linalg.norm(p[nh[:, 0]] - p[nh[:, 1]], axis=1)
                    gesamt += len(nh)
                    boese += int((luecke > 0.005 * KOERPER).sum())
                l = np.linalg.norm(p[E[m.name][:, 0]] - p[E[m.name][:, 1]], axis=1)
                ok = ruhe[m.name] > 1e-6
                r = l[ok] / ruhe[m.name][ok]
                gesamt += r.size
                # nur Dehnung zählt als Riss: gestauchte Haut in Falten (Achsel, Kniekehle) ist natürlich
                boese += int((r > 1.5).sum())
            schlimm = max(schlimm, boese / max(gesamt, 1))
        werte.append((a.name, round(100 * schlimm, 2)))
    clip_setzen(start_clip)
    return werte


def gewichte_lesen(m):
    namen = [g.name for g in m.vertex_groups]
    W = np.zeros((len(m.data.vertices), len(namen)))
    for v in m.data.vertices:
        for ge in v.groups:
            W[v.index, ge.group] = ge.weight
    return namen, W


def gewichte_schreiben(m, namen, W):
    for g in list(m.vertex_groups):
        m.vertex_groups.remove(g)
    for j, n in enumerate(namen):
        vg = m.vertex_groups.new(name=n)
        idx = np.nonzero(W[:, j] > 1e-3)[0]
        for i in idx:
            vg.add([int(i)], float(W[i, j]), "REPLACE")


vorher = messen()
log("VORHER", vorher)

# Abstand zweier Knochen im Baum (Zahl der Glieder dazwischen): Haut darf nur Knochen verbinden, die nah verwandt sind.
# Tripo verschweißt, was sich im Modell berührt (Kinn auf der Brust, Bauchfell an den Beinen); solche Stellen hingen
# an Kiefer UND Unterarm und rissen beim Gehen zu Gummifäden (Großluchs: x22).
knochen = [b.name for b in arm.data.bones]
kidx = {n: i for i, n in enumerate(knochen)}
pfad = {}
for b in arm.data.bones:
    kette, x = [], b
    while x is not None:
        kette.append(x.name)
        x = x.parent
    pfad[b.name] = kette


def baum_abstand(a, b):
    pa, pb = pfad[a], pfad[b]
    gemein = set(pa) & set(pb)
    if not gemein:
        return 99
    return min(pa.index(g) + pb.index(g) for g in gemein)


BA = np.array([[baum_abstand(a, b) for b in knochen] for a in knochen])
NAH = int(next((a.split("=")[1] for a in sys.argv if a.startswith("nah=")), "3"))
geschnitten = 0

for m in haut:
    import bmesh
    namen, W = gewichte_lesen(m)
    deform = np.array([n in kidx for n in namen])
    spalte_k = np.array([kidx.get(n, -1) for n in namen])
    def haupt_knochen(W):
        Wd = np.where(deform[None, :], W, -1)
        return spalte_k[Wd.argmax(1)]
    # 1. ferne Knochen weg: nur Knochen höchstens NAH Glieder vom stärksten
    h = haupt_knochen(W)
    for j in np.nonzero(deform)[0]:
        fern = BA[h, spalte_k[j]] > NAH
        W[fern, j] = 0.0
    # 2. Brücken schneiden: Flächen, deren Punkte an weit entfernten Knochen hängen
    h = haupt_knochen(W)
    bm = bmesh.new(); bm.from_mesh(m.data); bm.verts.ensure_lookup_table()
    weg = []
    for f in bm.faces:
        ks = {int(h[v.index]) for v in f.verts}
        if len(ks) > 1 and max(BA[a, b] for a in ks for b in ks) > NAH + 1:
            weg.append(f)
    if weg:
        bmesh.ops.delete(bm, geom=weg, context="FACES_ONLY")
        for kante in [x for x in bm.edges if not x.link_faces]:
            bm.edges.remove(kante)  # Punkte bleiben, damit die Gewichte-Indizes stimmen
        bm.to_mesh(m.data); m.data.update()
    bm.free()
    geschnitten += len(weg)
    # Punkte bleiben erhalten (nur Flächen weg), also passen W und Indizes; Kanten neu lesen
    e = kanten(m)
    E[m.name] = e
    n = len(m.data.vertices)
    # 3. Glätten entlang der Haut, aber nur über Kanten zwischen nah verwandten Knochen
    h = haupt_knochen(W)
    gut = BA[h[e[:, 0]], h[e[:, 1]]] <= NAH
    eg = np.concatenate([e[gut], NAHT[m.name]])
    A = sps.coo_matrix((np.ones(len(eg) * 2), (np.r_[eg[:, 0], eg[:, 1]], np.r_[eg[:, 1], eg[:, 0]])), shape=(n, n)).tocsr()
    grad = np.asarray(A.sum(1)).ravel()
    A = sps.diags(1.0 / np.maximum(grad, 1)) @ A
    geschuetzt = np.array([nm in SCHUTZ for nm in namen])
    fest = (W[:, geschuetzt].sum(1) > 0.05) if geschuetzt.any() else np.zeros(n, bool)
    fest |= grad == 0
    for _ in range(RUNDEN):
        neu = (1 - STAERKE) * W + STAERKE * (A @ W)
        W[~fest] = neu[~fest]
    # 4. lose kleine Teile starr
    en = np.concatenate([e, NAHT[m.name]])
    g = sps.coo_matrix((np.ones(len(en)), (en[:, 0], en[:, 1])), shape=(n, n))
    k, lab = connected_components(g, directed=False)
    co = np.empty(n * 3); m.data.vertices.foreach_get("co", co); co = co.reshape(-1, 3)
    laenge = float(np.linalg.norm(co.max(0) - co.min(0)))
    lo = np.full((k, 3), np.inf); hi = np.full((k, 3), -np.inf)
    np.minimum.at(lo, lab, co); np.maximum.at(hi, lab, co)
    klein = np.linalg.norm(hi - lo, axis=1)[lab] <= STARR_BIS * laenge
    zahl = np.bincount(lab)
    summe = np.zeros((k, W.shape[1])); np.add.at(summe, lab, W)
    W[klein] = (summe / zahl[:, None])[lab[klein]]
    nh = NAHT[m.name]
    if len(nh):
        for _ in range(3):
            mittel = 0.5 * (W[nh[:, 0]] + W[nh[:, 1]])
            W[nh[:, 0]] = mittel; W[nh[:, 1]] = mittel
    # 5. höchstens EINFLUESSE je Punkt
    Wd = W[:, deform]
    if Wd.shape[1] > EINFLUESSE:
        schwach = np.argpartition(Wd, -EINFLUESSE, axis=1)[:, :-EINFLUESSE]
        np.put_along_axis(Wd, schwach, 0.0, axis=1)
    Wd /= np.maximum(Wd.sum(1, keepdims=True), 1e-9)
    W[:, deform] = Wd
    gewichte_schreiben(m, namen, W)
    log(m.name, "Brücken geschnitten", len(weg), "Inseln", k, "starr", int(klein.sum()), "geschützt", int(fest.sum()))

nachher = messen()
log("NACHHER", nachher)
v = np.mean([x for _, x in vorher]); nh = np.mean([x for _, x in nachher])
log("MITTEL vorher {:.2f} % nachher {:.2f} %, schlimmster Clip vorher {} nachher {}".format(
    v, nh, max(x for _, x in vorher), max(x for _, x in nachher)))
if nh < v and "--probe" not in sys.argv:
    shutil.copy2(DATEI, DATEI.replace(".blend", "_vor_fabrik.blend"))
    bpy.ops.wm.save_as_mainfile(filepath=DATEI)
    log("gespeichert", DATEI)
else:
    log("nicht gespeichert")
