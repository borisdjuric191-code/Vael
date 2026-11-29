"""
Schreibt die Kristalle, Augen und das Herz der Erzmutter fürs Spiel.

Quelle: <praefix>_zeilen.json aus erzmutter_kristalle.py (Modus 'zeilen', Tripo-Raum: Länge 1, Kopf bei -X, Fuß unten
mittig). Umrechnung in den Raum des Fabrik-Modells (Erzmutter.blend nach ameise_rig.py, Blick nach -Y): +90° um Z drehen
(kreatur.json drehung_z_grad), mal Länge des Modells. Jeder Kristall hängt am Knochen, der die nächste Ecke des
Körpers am stärksten trägt (so wandert er mit Bein, Kopf oder Hinterleib).

  blender -b <Erzmutter.blend> -P Tools/Ameisen/erzmutter_fassungen_export.py -- <zeilen.json> <Source/Vael/Creatures>
Schreibt VaelErzmutterFassungen.inl und VaelErzmutterAugen.inl.
"""
import json
import math
import os
import sys

import bpy
from mathutils import Matrix, Vector
from mathutils.kdtree import KDTree

args = sys.argv[sys.argv.index("--") + 1:]
ZEILEN, ZIEL = args[0], args[1]
D = json.load(open(ZEILEN, encoding="utf-8"))
obj = next(o for o in bpy.data.objects if o.type == "MESH" and o.name.startswith("SK_"))
me = obj.data
P = [obj.matrix_world @ v.co for v in me.vertices]
lo = Vector((min(p.x for p in P), min(p.y for p in P), min(p.z for p in P)))
hi = Vector((max(p.x for p in P), max(p.y for p in P), max(p.z for p in P)))
# Fühler (neu, vorne) nicht mitzählen: Länge aus dem Körper ohne Fühler
koerper = [p for p, v in zip(P, me.vertices) if not any(obj.vertex_groups[g.group].name.startswith("antenna") and g.weight > 0.5 for g in v.groups)]
L = max(p.y for p in koerper) - min(p.y for p in koerper)
dreh = Matrix.Rotation(math.radians(90), 3, "Z")
print("LAENGE", round(L, 3))


def ort(v):
    return dreh @ Vector(v) * L


def achse(v):
    return (dreh @ Vector(v)).normalized()


kd = KDTree(len(P))
for i, p in enumerate(P):
    kd.insert(p, i)
kd.balance()
namen = {g.index: g.name for g in obj.vertex_groups}


def knochen(p):
    gew = {}
    for _, i, d in kd.find_n(p, 6):
        for g in me.vertices[i].groups:
            n = namen[g.group]
            if n != "root":
                gew[n] = gew.get(n, 0.0) + g.weight / (0.02 + d)
    return max(gew, key=gew.get) if gew else "body"


def f(v):
    return "FVector({:.4f}, {:.4f}, {:.4f})".format(*v)


zeilen = []
zaehl = {}
for r in D["kristalle"]:
    p = ort(r["p"])
    b = knochen(p)
    zaehl[b] = zaehl.get(b, 0) + 1
    zeilen.append('\t{{TEXT("{}"), TEXT("{}"), {}, {}, {}, {:.4f}f, {:.4f}f, {}, {}}},'.format(
        b, r["zone"], f(p), f(achse(r["z"])), f(achse(r["x"])), r["breite"] * L, r["laenge"] * L, r["grad"],
        "true" if r["haupt"] else "false"))
with open(os.path.join(ZIEL, "VaelErzmutterFassungen.inl"), "w", encoding="utf-8") as fh:
    fh.write("// Erzeugt von Tools/Ameisen/erzmutter_fassungen_export.py – nicht von Hand ändern.\n")
    fh.write("// Kristalle der Erzmutter im Raum des Blender-Modells (Meter, Blick nach -Y, Fuß unten mittig): Knochen, Zone,\n")
    fh.write("// Fuß, Achse (Wuchsrichtung), Seite zum Körper (+X, die gebogenen Stücke legen ihre Spitze nach -X an), Breite,\n")
    fh.write("// Länge (Meter), Biegung in Grad (0 = gerade), Hauptsäule der Fassung (sonst Nebenspitze).\n")
    fh.write("\n".join(zeilen) + "\n")
with open(os.path.join(ZIEL, "VaelErzmutterAugen.inl"), "w", encoding="utf-8") as fh:
    fh.write("// Erzeugt von Tools/Ameisen/erzmutter_fassungen_export.py – nicht von Hand ändern.\n")
    fh.write("// Augen der Erzmutter (Mitte, Normale, Radius in Metern) im Raum des Blender-Modells.\n")
    for a in D["augen"]:
        fh.write("\t{{{}, {}, {:.4f}f}},\n".format(f(ort(a["p"])), f(achse(a["n"])), a["r"] * L))
with open(os.path.join(ZIEL, "VaelErzmutterHerz.inl"), "w", encoding="utf-8") as fh:
    fh.write("// Erzeugt von Tools/Ameisen/erzmutter_fassungen_export.py – nicht von Hand ändern.\n")
    fh.write("// Herz der Erzmutter (Mitte) und seine Fenster je Seite im Raum des Blender-Modells (Meter).\n")
    for c in [D["kern"]] + D["fenster"]:
        fh.write("\t{},\n".format(f(ort(c))))
print("KNOCHEN", zaehl)
print("AUGEN", len(D["augen"]), "KRISTALLE", len(zeilen))
