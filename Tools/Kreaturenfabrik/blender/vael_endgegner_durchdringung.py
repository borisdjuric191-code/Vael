"""
Vael – Kreaturenfabrik, Endgegner: Durchdringungen messen (Blender)
====================================================================

Boris 16.12.: die Flügel gingen durch Kopf, Arme und durcheinander, der Schwanz durch den Körper. Dieses Skript spielt
jeden Clip ab und misst je Bild, wie viele Punkte eines Teils WIRKLICH in einem anderen Teil stecken (nicht nur
anliegen): für jeden Punkt die nächste Fläche des anderen Teils; liegt er hinter ihrer Normalen tiefer als TIEFE_CM,
steckt er drin. Geprüft werden
  linker Flügel  gegen Körper, Kopf, Arme, rechten Flügel und Schwanz
  rechter Flügel gegen Körper, Kopf, Arme und Schwanz
  Schwanz        gegen Körper, Kopf und Arme
  Arme/Hände     gegen Kopf und Rumpf (Hände dürfen anliegen, nicht eintauchen)
Punkte, die schon in der Ruhepose nah am anderen Teil liegen (Ansatzstellen), zählen nicht.

Aufruf: blender -b --factory-startup -P vael_endgegner_durchdringung.py -- <datei.blend> [schritt] [clip,clip|-] [bild]
Ausgabe je Clip: DURCH <clip>: worst <n> at <frame>, je Teil die Summe; mit "bild" zusätzlich die Bildnummern.
"""
import bpy, sys
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

args = sys.argv[sys.argv.index("--") + 1:]
DATEI = args[0]
SCHRITT = int(args[1]) if len(args) > 1 else 3
NUR = set(args[2].split(",")) if len(args) > 2 and args[2] != "-" else None
TIEFE_CM = 0.6
RUHE_ABSTAND_CM = 6.0

bpy.ops.wm.open_mainfile(filepath=DATEI)
haut = bpy.data.objects["Endgegner"]
arm = bpy.data.objects["SK_Endgegner_Skelett"]
namen = {g.index: g.name for g in haut.vertex_groups}


def teil(name):
    if name.startswith("wing"):
        return "fluegel_" + name[-1]
    if name.startswith("tail"):
        return "schwanz"
    for k in ("upperarm", "lowerarm", "hand", "fingers"):
        if name.startswith(k):
            return "arm"
    for k in ("head", "jaw", "neck"):
        if name.startswith(k):
            return "kopf"
    return "rumpf"


me = haut.data
klasse = []
for v in me.vertices:
    g = max(v.groups, key=lambda x: x.weight, default=None)
    klasse.append(teil(namen[g.group]) if g else "rumpf")
klasse = np.array(klasse)
polys = [tuple(p.vertices) for p in me.polygons]
poly_klasse = np.array([klasse[p[0]] for p in polys])

PRUEF = [("fluegel_l", ("rumpf", "kopf", "arm", "fluegel_r", "schwanz")),
         ("fluegel_r", ("rumpf", "kopf", "arm", "schwanz")),
         ("schwanz", ("rumpf", "kopf", "arm")),
         ("arm", ("rumpf", "kopf"))]


def lage():
    dg = bpy.context.evaluated_depsgraph_get()
    ev = haut.evaluated_get(dg)
    m = ev.to_mesh()
    P = np.empty(len(m.vertices) * 3)
    m.vertices.foreach_get("co", P)
    ev.to_mesh_clear()
    return P.reshape(-1, 3)


RICHTUNGEN = [Vector(v).normalized() for v in ((0.3, 0.2, 1), (1, -0.4, 0.1), (-0.7, 1, -0.3), (0.2, -1, -0.5), (-1, -0.3, 0.6))]


def drin(p, b):
    """ray parity in five directions (majority): the normal test alone is fooled behind open seams of a part"""
    ungerade = 0
    for r in RICHTUNGEN:
        o, n = p.copy(), 0
        while n < 40:
            loc, _, _, _ = b.ray_cast(o, r, 2000.0)
            if loc is None:
                break
            n += 1
            o = loc + r * 0.01
        ungerade += n % 2
    return ungerade >= 3


def baum(P, teile):
    auswahl = [polys[i] for i in np.nonzero(np.isin(poly_klasse, teile))[0]]
    return BVHTree.FromPolygons([Vector(p) for p in P], auswahl, all_triangles=False)


# rest pose: only points that lie away from the other parts count (seams excluded)
arm.animation_data.action = None
for pb in arm.pose.bones:
    pb.rotation_quaternion = (1, 0, 0, 0); pb.location = (0, 0, 0)
bpy.context.view_layer.update()
R = lage()
pruef_punkte = []
for wer, gegen in PRUEF:
    b = baum(R, gegen)
    idx = np.nonzero(klasse == wer)[0][::2]
    frei = []
    for i in idx:
        h = b.find_nearest(Vector(R[i]), 1e9)
        if h[0] is None or h[3] > RUHE_ABSTAND_CM:
            frei.append(int(i))
    pruef_punkte.append((wer, gegen, frei))
    print(f"PRUEF {wer} gegen {gegen}: {len(frei)} points")

for act in [a for a in bpy.data.actions if NUR is None or a.name in NUR]:
    arm.animation_data.action = act
    a, e = map(int, act.frame_range)
    schlimm, summe, bilder = (0, a), {}, []
    for f in range(a, e + 1, SCHRITT):
        bpy.context.scene.frame_set(f)
        P = lage()
        n_bild = 0
        for wer, gegen, frei in pruef_punkte:
            b = baum(P, gegen)
            n = 0
            for i in frei:
                p = Vector(P[i])
                loc, nor, _, d = b.find_nearest(p, 30.0)
                if loc is not None and (p - loc).dot(nor) < -TIEFE_CM and drin(p, b):
                    n += 1
            summe[wer] = summe.get(wer, 0) + n
            n_bild += n
        bilder.append((f, n_bild))
        if n_bild > schlimm[0]:
            schlimm = (n_bild, f)
    print(f"DURCH {act.name}: worst {schlimm[0]} at {schlimm[1]}, {summe}")
    if "bild" in args:
        print("   ", " ".join(f"{f}:{n}" for f, n in bilder if n))
