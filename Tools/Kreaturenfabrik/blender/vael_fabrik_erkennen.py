"""Kreaturenfabrik 2, Station 2 "Erkennen" (11.12.2026).

Misst jedes Tripo-Modell und ordnet es ein: Mensch, Rüstung, Kreatur (mit Körperbau), Requisite.
Steckbriefe (kreatur.json, mensch.json, requisite.json) und Ordnernamen gehen vor; ohne sie entscheidet die Form:
Bodenkontakte (wie viele Füße stehen auf), Höhe zu Länge, Spannweite, lose Teile.

Aufruf:
  blender -b --factory-startup -P vael_fabrik_erkennen.py -- <liste.json> <ausgabe.json>
liste.json: [{"name": ..., "datei": ..., "ordner": ...}, ...]; die Ausgabe hängt je Modell ein Messergebnis an.
"""
import bpy, json, math, os, sys, time
import numpy as np

sys.path.append("C:/Users/boris/Tools/blender_deps")
from scipy import ndimage
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

args = sys.argv[sys.argv.index("--") + 1:]
LISTE, AUSGABE = args[0], args[1]


def laden(pfad):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    if pfad.lower().endswith(".glb") or pfad.lower().endswith(".gltf"):
        bpy.ops.import_scene.gltf(filepath=pfad)
    else:
        bpy.ops.import_scene.fbx(filepath=pfad)
    bpy.context.view_layer.update()


def punkte_und_kanten():
    """Alle Punkte in Weltlage und alle Kanten (über alle Meshes, Indizes fortlaufend)"""
    alle, kanten, versatz, dreiecke = [], [], 0, 0
    for o in bpy.data.objects:
        if o.type != "MESH":
            continue
        me = o.data
        n = len(me.vertices)
        co = np.empty(n * 3, dtype=np.float32)
        me.vertices.foreach_get("co", co)
        co = co.reshape(n, 3)
        m = np.array(o.matrix_world, dtype=np.float32)
        co = co @ m[:3, :3].T + m[:3, 3]
        e = np.empty(len(me.edges) * 2, dtype=np.int64)
        me.edges.foreach_get("vertices", e)
        alle.append(co)
        kanten.append(e.reshape(-1, 2) + versatz)
        versatz += n
        me.calc_loop_triangles()
        dreiecke += len(me.loop_triangles)
    return np.concatenate(alle), np.concatenate(kanten), dreiecke


def inseln(n, kanten):
    g = coo_matrix((np.ones(len(kanten), dtype=np.int8), (kanten[:, 0], kanten[:, 1])), shape=(n, n))
    k, lab = connected_components(g, directed=False)
    groesse = np.bincount(lab)
    return k, groesse


def bodenkontakte(p, hoehe, ausdehnung):
    """Getrennte Flecken, mit denen das Modell auf dem Boden steht (Füße, Bauch, Sockel)"""
    unten = p[p[:, 2] < p[:, 2].min() + max(0.035 * hoehe, 1e-4)]
    if len(unten) < 3:
        return 0, []
    zelle = max(ausdehnung * 0.02, 1e-4)
    ij = np.floor((unten[:, :2] - unten[:, :2].min(0)) / zelle).astype(int)
    gitter = np.zeros(ij.max(0) + 3, dtype=bool)
    gitter[ij[:, 0] + 1, ij[:, 1] + 1] = True
    gitter = ndimage.binary_dilation(gitter)
    lab, k = ndimage.label(gitter)
    flaechen = sorted((int((lab == i).sum()) for i in range(1, k + 1)), reverse=True)
    # winzige Flecken (Krallenspitzen neben dem Fuß, Krümel) zählen nicht
    gross = [f for f in flaechen if f >= max(4, 0.08 * flaechen[0])]
    return len(gross), gross


def messen(pfad):
    laden(pfad)
    rig = [o for o in bpy.data.objects if o.type == "ARMATURE"]
    p, kanten, dreiecke = punkte_und_kanten()
    lo, hi = p.min(0), p.max(0)
    groesse = hi - lo
    hoehe = float(groesse[2])
    # Länge = längere waagrechte Seite, Breite = kürzere
    laenge, breite = float(max(groesse[0], groesse[1])), float(min(groesse[0], groesse[1]))
    k, insel_groessen = inseln(len(p), kanten)
    fuesse, flecken = bodenkontakte(p, hoehe, max(laenge, breite))
    # Wie viel steckt oben: Anteil der Punkte in der oberen Hälfte (Vögel im Flug, Bäume, Laternen)
    oben = float((p[:, 2] > lo[2] + 0.5 * hoehe).mean())
    # Mittelachse: Breite des Modells auf Bauchhöhe zu seiner größten Breite (Arme/Flügel weit draußen?)
    return {
        "dreiecke": int(dreiecke), "punkte": int(len(p)),
        "hoehe": round(hoehe, 3), "laenge": round(laenge, 3), "breite": round(breite, 3),
        "inseln": int(k), "groesste_insel_anteil": round(float(insel_groessen.max() / len(p)), 3),
        "fuesse": fuesse, "fussflecken": flecken[:10], "oben_anteil": round(oben, 3),
        "rig_knochen": int(sum(len(a.data.bones) for a in rig)),
    }


def form_raten(m):
    """Körperbau nur aus der Form (wenn kein Steckbrief etwas sagt)"""
    h, l, b, f = m["hoehe"], m["laenge"], m["breite"], m["fuesse"]
    if f == 0 or (f <= 2 and b > 1.6 * h and l > 1.6 * h):
        return "Fluegler"
    if f == 1:
        # ein großer Fleck: Schlange, Raupe, Sockel, Pflanze, Schwebendes
        return "Schlange/Raupe" if l > 2.5 * h else "Starr"
    if f == 2:
        return "Zweibeiner" if h > 0.8 * l else "Vogel/Zweibeiner"
    if f in (3, 4, 5):
        return "Vierbeiner"
    if f in (6, 7):
        return "Vielbeiner"
    return "Spinne"


ergebnisse = []
liste = json.load(open(LISTE, encoding="utf-8"))
for eintrag in liste:
    t = time.time()
    try:
        eintrag["messung"] = messen(eintrag["datei"])
        eintrag["form"] = form_raten(eintrag["messung"])
    except Exception as e:  # ein kaputtes Modell soll den Rest nicht aufhalten
        eintrag["fehler"] = repr(e)
    eintrag["sekunden"] = round(time.time() - t, 1)
    ergebnisse.append(eintrag)
    print("ERKANNT", eintrag["name"], eintrag.get("form"), eintrag.get("messung", {}).get("fuesse"), eintrag.get("fehler", ""))
    json.dump(ergebnisse, open(AUSGABE, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
