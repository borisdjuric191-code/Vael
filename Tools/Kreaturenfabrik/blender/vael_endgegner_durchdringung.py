"""
Vael – Kreaturenfabrik, Endgegner: Durchdringungen messen (Blender)
====================================================================

Boris 16.12.: die Flügel gingen durch Kopf, Arme und durcheinander. Dieses Skript spielt jeden Clip ab und zählt je Bild
die Flügelpunkte, die einem Körperteil (oder dem anderen Flügel) näher als GRENZE_CM kommen, obwohl sie in der Ruhepose
weit weg liegen (die Ansatzstelle am Rücken zählt also nicht). Ausgabe je Clip: schlimmstes Bild, Anzahl, getroffene Teile.

Aufruf: blender -b --factory-startup -P vael_endgegner_durchdringung.py -- <datei.blend> [schritt]
"""
import bpy, sys
import numpy as np
from mathutils.kdtree import KDTree

args = sys.argv[sys.argv.index("--") + 1:]
DATEI = args[0]
SCHRITT = int(args[1]) if len(args) > 1 else 3
GRENZE_CM = 2.5
RUHE_ABSTAND_CM = 8.0

bpy.ops.wm.open_mainfile(filepath=DATEI)
haut = bpy.data.objects["Endgegner"]
arm = bpy.data.objects["SK_Endgegner_Skelett"]
namen = {g.index: g.name for g in haut.vertex_groups}


def teil(name):
    if name.startswith("wing"):
        return "fluegel_" + name[-1]
    for k, t in (("head", "kopf"), ("jaw", "kopf"), ("neck", "hals"), ("upperarm", "arm"), ("lowerarm", "arm"), ("hand", "hand"),
                 ("fingers", "hand"), ("thigh", "bein"), ("calf", "bein"), ("foot", "fuss"), ("ball", "fuss"), ("tail", "schwanz")):
        if name.startswith(k):
            return t
    return "rumpf"


klasse = []
for v in haut.data.vertices:
    g = max(v.groups, key=lambda x: x.weight, default=None)
    klasse.append(teil(namen[g.group]) if g else "rumpf")
klasse = np.array(klasse)


def lage():
    dg = bpy.context.evaluated_depsgraph_get()
    m = haut.evaluated_get(dg).to_mesh()
    P = np.empty(len(m.vertices) * 3)
    m.vertices.foreach_get("co", P)
    haut.evaluated_get(dg).to_mesh_clear()
    return P.reshape(-1, 3)


def baum(P, maske):
    idx = np.nonzero(maske)[0]
    kd = KDTree(len(idx))
    for i in idx:
        kd.insert(P[i], int(i))
    kd.balance()
    return kd


# rest pose: which wing points lie far from everything else (only those count)
arm.animation_data.action = None
for pb in arm.pose.bones:
    pb.rotation_quaternion = (1, 0, 0, 0); pb.location = (0, 0, 0)
bpy.context.view_layer.update()
R = lage()
fl = {s: np.nonzero(klasse == "fluegel_" + s)[0] for s in "lr"}
anders = {s: klasse != "fluegel_" + s for s in "lr"}
frei = {}
for s in "lr":
    kd = baum(R, anders[s])
    frei[s] = np.array([i for i in fl[s] if kd.find(R[i])[2] > RUHE_ABSTAND_CM])

for act in [a for a in bpy.data.actions if a.use_fake_user]:
    arm.animation_data.action = act
    a, b = map(int, act.frame_range)
    schlimm, summe, teile = (0, a), 0, {}
    for f in range(a, b + 1, SCHRITT):
        bpy.context.scene.frame_set(f)
        P = lage()
        n = 0
        for s in "lr":
            kd = baum(P, anders[s])
            for i in frei[s]:
                _, j, d = kd.find(P[i])
                if d < GRENZE_CM:
                    n += 1
                    teile[klasse[j]] = teile.get(klasse[j], 0) + 1
        summe += n
        if n > schlimm[0]:
            schlimm = (n, f)
    print(f"DURCH {act.name}: worst {schlimm[0]} points at frame {schlimm[1]}, total {summe}, parts {dict(sorted(teile.items(), key=lambda x: -x[1]))}")
