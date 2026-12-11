"""Spannhornkäfer-Angriff (Boris 2026-12-11: "sieht aus wie ein Zylinder, ersetze den Platzhalter").

Baut drei kleine Meshes für Unreal, alle mit Punktfarben (R = Schale, G = Seide, B = Dorn) statt Texturen:
  SM_Spannhorn_Dornnuss   was der Käfer mit seiner Seidenschleuder wirft: eine harte, längliche Dornnuss mit acht
                          Rippen, gekrümmten Dornen und zwei Seidenwicklungen, deren lose Enden hinterherwehen.
                          Flugrichtung +X, echte Größe (26 cm lang), Ursprung in der Mitte.
  SM_Spannhorn_Splitter   ein gebogenes Schalenstück mit Dornstummel: fliegt beim Aufschlag auseinander.
  SM_Spannhorn_Faden      der Seidenfaden zwischen den Hörnern: drei verdrillte Fasern, so groß wie der Engine-
                          Zylinder (Höhe 1 m entlang Z, Mitte im Ursprung, Durchmesser 1 m), damit der Code ihn
                          wie bisher dehnt (Skalierung 0.016 = 1,6 cm dick).

    blender -b --factory-startup -P vael_spannhorn_geschoss.py -- <ausgabeordner>
"""
import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

AUS = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "C:/Projekte/Vael_Quellen/Spannhornkaefer/07_geschoss"
os.makedirs(AUS, exist_ok=True)
rng = random.Random(1211)

SCHALE = (1.0, 0.0, 0.0, 1.0)
SEIDE = (0.0, 1.0, 0.0, 1.0)
DORN = (0.0, 0.0, 1.0, 1.0)


def leeren():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def farbe_setzen(bm, faces, farbe):
    schicht = bm.loops.layers.color.get("Col") or bm.loops.layers.color.new("Col")
    for f in faces:
        for loop in f.loops:
            loop[schicht] = farbe


def objekt(name, bm):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    for p in me.polygons:
        p.use_smooth = True
    return ob


def exportieren(ob, datei):
    for o in bpy.context.scene.objects:
        o.select_set(o == ob)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=os.path.join(AUS, datei), use_selection=True, apply_scale_options="FBX_SCALE_UNITS",
                             axis_forward="-Y", axis_up="Z", mesh_smooth_type="FACE", colors_type="LINEAR", add_leaf_bones=False)
    print("GESCHOSS export", datei, len(ob.data.polygons), "Flächen", tuple(round(v, 3) for v in ob.dimensions))


def nuss_radius(u, w):
    """Radius der Nuss an der Stelle u (0 hinten .. 1 Spitze) und im Winkel w: Ei-Form, vorne spitzer, acht Rippen,
    leicht unregelmäßig (keine gedrechselte Form)"""
    huelle = math.sin(math.pi * min(max(u, 0.0), 1.0)) ** 0.62 * (1.0 - 0.28 * u)
    rippe = 1.0 + 0.085 * abs(math.cos(4.0 * w + 0.35 * math.sin(7.0 * u))) ** 3 - 0.03
    beule = 1.0 + 0.035 * math.sin(3.0 * w + 5.0 * u) * math.sin(11.0 * u + 1.3)
    return 0.078 * huelle * rippe * beule


def dornnuss():
    leeren()
    bm = bmesh.new()
    laenge, ringe, seiten = 0.26, 34, 32
    reihen = []
    for i in range(ringe + 1):
        u = i / ringe
        x = -laenge * 0.5 + laenge * u
        krumm = 0.012 * math.sin(math.pi * u) ** 2            # ein wenig gebogen, nicht schnurgerade
        reihe = []
        for j in range(seiten):
            w = 2.0 * math.pi * j / seiten
            r = nuss_radius(u, w)
            reihe.append(bm.verts.new((x, math.cos(w) * r, math.sin(w) * r + krumm)))
        reihen.append(reihe)
    hinten = bm.verts.new((-laenge * 0.5 - 0.004, 0.0, 0.0))
    vorne = bm.verts.new((laenge * 0.5 + 0.018, 0.0, 0.004))      # Spitze ein wenig länger als die Hülle
    schale = []
    for i in range(ringe):
        for j in range(seiten):
            a, b = reihen[i][j], reihen[i][(j + 1) % seiten]
            c, d = reihen[i + 1][(j + 1) % seiten], reihen[i + 1][j]
            schale.append(bm.faces.new((a, b, c, d)))
    for j in range(seiten):
        schale.append(bm.faces.new((hinten, reihen[0][(j + 1) % seiten], reihen[0][j])))
        schale.append(bm.faces.new((vorne, reihen[-1][j], reihen[-1][(j + 1) % seiten])))
    bmesh.ops.recalc_face_normals(bm, faces=schale)
    farbe_setzen(bm, schale, SCHALE)

    # gekrümmte Dornen auf den Rippen, nach hinten geneigt, unterschiedlich lang
    dornen = []
    for k in range(34):
        u = rng.uniform(0.16, 0.86)
        rippe = rng.randrange(8)
        w = rippe * math.pi / 4.0 + rng.uniform(-0.12, 0.12)
        r = nuss_radius(u, w)
        x = -laenge * 0.5 + laenge * u
        fuss = Vector((x, math.cos(w) * r * 0.96, math.sin(w) * r * 0.96 + 0.012 * math.sin(math.pi * u) ** 2))
        aus = Vector((0.0, math.cos(w), math.sin(w)))
        lang = rng.uniform(0.018, 0.042) * (1.25 if 0.35 < u < 0.7 else 0.9)
        dicke = lang * 0.2
        neigung = Vector((-0.55, 0.0, 0.0))
        glieder = 4
        punkte = []
        for g in range(glieder + 1):
            t = g / glieder
            mitte = fuss + (aus * (1.0 - 0.35 * t * t) + neigung * t * t) * lang * t
            punkte.append((mitte, dicke * (1.0 - t) + 0.0006))
        ringe_d = []
        for mitte, rad in punkte:
            q1 = aus.cross(Vector((1.0, 0.0, 0.0))).normalized()
            q2 = aus.cross(q1).normalized()
            ringe_d.append([bm.verts.new(mitte + (q1 * math.cos(a) + q2 * math.sin(a)) * rad)
                            for a in (2.0 * math.pi * s / 5 for s in range(5))])
        for g in range(glieder):
            for s in range(5):
                dornen.append(bm.faces.new((ringe_d[g][s], ringe_d[g][(s + 1) % 5], ringe_d[g + 1][(s + 1) % 5], ringe_d[g + 1][s])))
        spitze = bm.verts.new(punkte[-1][0] + (aus * 0.3 + neigung) .normalized() * dicke * 0.8)
        for s in range(5):
            dornen.append(bm.faces.new((ringe_d[-1][s], ringe_d[-1][(s + 1) % 5], spitze)))
    farbe_setzen(bm, dornen, DORN)

    # zwei Seidenwicklungen, schräg um den Bauch der Nuss, aus mehreren Fäden, mit losen Enden nach hinten
    seide = []
    for band, (u0, schraeg) in enumerate(((0.38, 0.22), (0.6, -0.18))):
        for faden in range(3):
            stuetz = []
            schritte = 40
            for s in range(schritte + 1):
                w = 2.0 * math.pi * s / schritte * 1.08 + faden * 0.5
                u = u0 + schraeg * math.sin(w) * 0.25 + faden * 0.012
                r = nuss_radius(u, w) + 0.0035 + 0.0012 * faden
                x = -laenge * 0.5 + laenge * u
                stuetz.append(Vector((x, math.cos(w) * r, math.sin(w) * r + 0.012 * math.sin(math.pi * u) ** 2)))
            # loses Ende: weht nach hinten und hängt ein wenig
            ende = stuetz[-1]
            for s in range(1, 9):
                t = s / 8.0
                stuetz.append(ende + Vector((-0.11 * t, 0.012 * math.sin(t * 5.0 + faden), -0.018 * t * t)))
            seide += rohr(bm, stuetz, 0.0016 - 0.0003 * faden)
    farbe_setzen(bm, seide, SEIDE)
    ob = objekt("SM_Spannhorn_Dornnuss", bm)
    exportieren(ob, "SM_Spannhorn_Dornnuss.fbx")


def rohr(bm, punkte, radius, seiten=4):
    faces, ringe = [], []
    for i, p in enumerate(punkte):
        vor = (punkte[min(i + 1, len(punkte) - 1)] - punkte[max(i - 1, 0)]).normalized()
        q1 = vor.cross(Vector((0.0, 0.0, 1.0)))
        if q1.length < 1e-4:
            q1 = vor.cross(Vector((0.0, 1.0, 0.0)))
        q1.normalize()
        q2 = vor.cross(q1).normalized()
        ringe.append([bm.verts.new(p + (q1 * math.cos(a) + q2 * math.sin(a)) * radius)
                      for a in (2.0 * math.pi * s / seiten for s in range(seiten))])
    for i in range(len(ringe) - 1):
        for s in range(seiten):
            faces.append(bm.faces.new((ringe[i][s], ringe[i][(s + 1) % seiten], ringe[i + 1][(s + 1) % seiten], ringe[i + 1][s])))
    return faces


def splitter():
    """Ein Stück Schale: ein gebogenes Blatt mit Dicke, eine Rippe und ein Dornstummel; Mitte im Ursprung"""
    leeren()
    bm = bmesh.new()
    nu, nw = 8, 7
    oben, unten = [], []
    for i in range(nu + 1):
        u = i / nu
        ro, ru = [], []
        for j in range(nw + 1):
            w = -0.6 + 1.2 * j / nw
            zacke = 1.0 - 0.25 * abs(math.sin(i * 1.7 + j * 2.3))
            r = 0.05
            x = (u - 0.5) * 0.07 * zacke
            y = math.sin(w) * r
            z = math.cos(w) * r - r + 0.004 * abs(math.cos(4.0 * w))
            ro.append(bm.verts.new((x, y, z)))
            ru.append(bm.verts.new((x, y * 0.92, z - 0.006)))
        oben.append(ro)
        unten.append(ru)
    faces = []
    for i in range(nu):
        for j in range(nw):
            faces.append(bm.faces.new((oben[i][j], oben[i + 1][j], oben[i + 1][j + 1], oben[i][j + 1])))
            faces.append(bm.faces.new((unten[i][j], unten[i][j + 1], unten[i + 1][j + 1], unten[i + 1][j])))
    for i in range(nu):
        for a, b in ((oben[i][0], oben[i + 1][0]), (oben[i][nw], oben[i + 1][nw])):
            pass
    rand = []
    for i in range(nu):
        rand.append(bm.faces.new((oben[i][0], unten[i][0], unten[i + 1][0], oben[i + 1][0])))
        rand.append(bm.faces.new((oben[i][nw], oben[i + 1][nw], unten[i + 1][nw], unten[i][nw])))
    for j in range(nw):
        rand.append(bm.faces.new((oben[0][j], oben[0][j + 1], unten[0][j + 1], unten[0][j])))
        rand.append(bm.faces.new((oben[nu][j], unten[nu][j], unten[nu][j + 1], oben[nu][j + 1])))
    bmesh.ops.recalc_face_normals(bm, faces=faces + rand)
    farbe_setzen(bm, faces + rand, SCHALE)
    stummel = rohr(bm, [Vector((0.0, 0.0, 0.002)), Vector((-0.004, 0.0, 0.012)), Vector((-0.011, 0.0, 0.019))], 0.0035, 5)
    farbe_setzen(bm, stummel, DORN)
    ob = objekt("SM_Spannhorn_Splitter", bm)
    exportieren(ob, "SM_Spannhorn_Splitter.fbx")


def faden():
    """Drei verdrillte Fasern in einem Zylinder von 1 m Höhe und 1 m Durchmesser, wie der Engine-Zylinder"""
    leeren()
    bm = bmesh.new()
    faces = []
    for f in range(3):
        punkte = []
        for s in range(61):
            t = s / 60.0
            w = 2.0 * math.pi * f / 3.0 + t * 2.0 * math.pi * 9.0      # neun Drehungen auf der ganzen Länge
            punkte.append(Vector((math.cos(w) * 0.22, math.sin(w) * 0.22, t - 0.5)))
        faces += rohr(bm, punkte, 0.26, 5)
    for v in bm.verts:   # die Enden schräg stehender Ringe dürfen nicht über die Hornspitzen hinausragen
        v.co.z = min(max(v.co.z, -0.5), 0.5)
    farbe_setzen(bm, faces, SEIDE)
    ob = objekt("SM_Spannhorn_Faden", bm)
    exportieren(ob, "SM_Spannhorn_Faden.fbx")


dornnuss()
splitter()
faden()
print("GESCHOSS fertig", AUS)
