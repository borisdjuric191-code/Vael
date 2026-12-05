"""Fichten für die Sturmzinnen (Boris 05.12.2026, Option B: "gescannter Fichtenzweig und Stamm, selber zusammenbauen").

Aufbau einer Fichte:
- Stammfuß: der gescannte Fichtenstamm (Megascans "Spruce Tree Trunk", mit Wurzelanlauf), Material "Stamm"
- Stamm darüber: verjüngter Zylinder, Material "Rinde"
- unten am Stamm dürre, kahle Äste: der gescannte "Common Spruce Branch" (ein Ast ohne Nadeln), Material "Ast"
- Krone: Astquirle alle ~45 cm; jeder Ast hängt durch und hebt die Spitze; an ihm sitzen Zweigkarten aus dem
  Nadel-Atlas "Norway Spruce" (6 freigestellte Zweige, 3 x 2), Material "Nadeln"

Aufruf: blender -b --factory-startup -P sturmzinnen_fichte.py
Ausgabe: Vael_Quellen/Sturmzinnen_Fab2/Fichte_Export/SM_SZ_Fichte_{A,B,C}.fbx (Fuß bei z=0, Meter)
"""
import math
import os
import random

import bpy
import bmesh
from mathutils import Matrix, Vector

QUELLE = "C:/Projekte/Vael_Quellen/Sturmzinnen_Fab2"
AUS = os.path.join(QUELLE, "Fichte_Export")
STAMM_FBX = os.path.join(QUELLE, "Fichte_Stamm", "Spruce_Tree_Trunk_ugghcjqfa_Mid.fbx")
AST_FBX = os.path.join(QUELLE, "Fichte_Zweig", "Common_Spruce_Branch_uehjadvfa_Mid.fbx")

# Atlas: 3 Spalten x 2 Reihen, Zweigfuß unten, Spitze oben; Zelle 683 x 1024 px
ZELLEN = [(c / 3.0, r / 2.0, (c + 1) / 3.0, (r + 1) / 2.0) for r in range(2) for c in range(3)]
ZELL_SEITE = (1.0 / 3.0) / (1.0 / 2.0)     # Breite / Höhe einer Zelle


def import_mesh(path):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=path)
    new = [o for o in bpy.data.objects if o not in before and o.type == 'MESH']
    obj = new[0]
    bpy.context.view_layer.objects.active = obj
    for o in bpy.data.objects:
        o.select_set(o == obj)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    for o in list(bpy.data.objects):
        if o not in before and o != obj:
            bpy.data.objects.remove(o, do_unlink=True)
    return obj


class Baum:
    def __init__(self, seed):
        self.rnd = random.Random(seed)
        self.bm = bmesh.new()
        self.uv = self.bm.loops.layers.uv.new("UVMap")
        self.mats = ["Nadeln", "Rinde", "Stamm", "Ast"]

    def quad(self, pts, uvs, mat):
        vs = [self.bm.verts.new(p) for p in pts]
        f = self.bm.faces.new(vs)
        f.material_index = mat
        for loop, uv in zip(f.loops, uvs):
            loop[self.uv].uv = uv
        return f

    def karte(self, base, tip_dir, up, laenge):
        """Zweigkarte: Fuß bei base, Spitze in tip_dir, Fläche quer zu up (up = ungefähr Flächennormale)"""
        rnd = self.rnd
        u0, v0, u1, v1 = rnd.choice(ZELLEN)
        t = tip_dir.normalized()
        side = t.cross(up).normalized()
        breite = laenge * ZELL_SEITE
        a = base - side * breite * 0.5
        b = base + side * breite * 0.5
        c = b + t * laenge
        d = a + t * laenge
        self.quad([a, b, c, d], [(u0, v0), (u1, v0), (u1, v1), (u0, v1)], 0)

    def ring(self, z, r, n, v):
        return [(Vector((math.cos(2 * math.pi * i / n) * r, math.sin(2 * math.pi * i / n) * r, z)), i / n * 2.0, v) for i in range(n + 1)]

    def stamm(self, z0, r0, hoehe, n=10):
        rows = []
        steps = max(4, int(hoehe / 1.0))
        for s in range(steps + 1):
            f = s / steps
            z = z0 + (hoehe - z0) * f
            r = max(0.02, r0 * (1.0 - f) ** 0.9)
            rows.append(self.ring(z, r, n, z / 1.5))
        for a, b in zip(rows, rows[1:]):
            for i in range(n):
                self.quad([a[i][0], a[i + 1][0], b[i + 1][0], b[i][0]],
                          [(a[i][1], a[i][2]), (a[i + 1][1], a[i][2]), (b[i + 1][1], b[i][2]), (b[i][1], b[i][2])], 1)

    def ast_bahn(self, start, azimut, laenge, neigung, haengen):
        """Punkte eines Fichtenasts: geht schräg ab, hängt durch, die Spitze hebt sich wieder"""
        d = Vector((math.cos(azimut), math.sin(azimut), 0.0))
        pts = []
        n = max(3, int(laenge / 0.25))
        for i in range(n + 1):
            t = i / n
            p = start + d * laenge * t
            p.z += laenge * (math.sin(neigung) * t - haengen * t * t + haengen * 0.55 * t ** 4)
            pts.append(p)
        return pts

    def zweige(self, pts, groesse):
        rnd = self.rnd
        oben = Vector((0, 0, 1))
        for i in range(1, len(pts)):
            p, q = pts[i - 1], pts[i]
            richtung = (q - p).normalized()
            seite = richtung.cross(oben).normalized()
            k = groesse * (0.75 + 0.5 * (1.0 - i / len(pts)))
            for sub in (0.0, 0.33, 0.66):                   # dicht wie eine echte Fichte: drei Stellen je Abschnitt
                at = p.lerp(q, sub)
                # Seitentriebe links und rechts, flach, leicht nach vorn; um die Triebachse verdreht für Volumen
                for s in (-1, 1):
                    tip = (richtung * rnd.uniform(0.35, 0.7) + seite * s * rnd.uniform(0.6, 1.0)
                           + oben * rnd.uniform(-0.15, 0.2)).normalized()
                    roll = rnd.uniform(-0.9, 0.9)
                    up = (oben * math.cos(roll) + tip.cross(oben).normalized() * math.sin(roll)).normalized()
                    self.karte(at, tip, up, k * rnd.uniform(0.8, 1.2))
                # Behänge nach unten (Fichtenzweige hängen) und schräg nach oben
                tip = (richtung * 0.35 + Vector((0, 0, -1)) * rnd.uniform(0.5, 1.0) + seite * rnd.uniform(-0.4, 0.4)).normalized()
                self.karte(at, tip, (seite + richtung * rnd.uniform(-0.5, 0.5)).normalized(), k * rnd.uniform(0.7, 1.0))
                if rnd.random() < 0.5:
                    tip = (richtung * 0.5 + oben * rnd.uniform(0.3, 0.7) + seite * rnd.uniform(-0.5, 0.5)).normalized()
                    self.karte(at, tip, seite, k * rnd.uniform(0.6, 0.9))
        # Triebspitze
        end = pts[-1]
        richtung = (pts[-1] - pts[-2]).normalized()
        self.karte(end - richtung * 0.05, (richtung + Vector((0, 0, 0.25))).normalized(), oben, groesse * 1.05)

    def finish(self, name):
        mesh = bpy.data.meshes.new(name)
        self.bm.normal_update()
        self.bm.to_mesh(mesh)
        self.bm.free()
        obj = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(obj)
        for m in self.mats:
            mesh.materials.append(bpy.data.materials.get(m) or bpy.data.materials.new(m))
        return obj


def fichte(name, hoehe, seed):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    b = Baum(seed)
    rnd = b.rnd
    k = hoehe / 14.0

    # Stammfuß aus dem Scan: auf ~0,9 m Breite bei 12-m-Baum skaliert
    fuss = import_mesh(STAMM_FBX)
    fs = 0.55 * k
    fuss.scale = (fs, fs, fs * 0.9)
    fuss.rotation_euler = (0, 0, rnd.uniform(0, 6.28))
    bpy.context.view_layer.objects.active = fuss
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    fuss.data.materials.clear()
    fuss.data.materials.append(bpy.data.materials.new("Stamm"))
    top = [v.co for v in fuss.data.vertices if v.co.z > max(w.co.z for w in fuss.data.vertices) - 0.15]
    r_top = sum(math.hypot(c.x, c.y) for c in top) / max(1, len(top))
    z_top = max(v.co.z for v in fuss.data.vertices)

    b.stamm(z_top - 0.2, r_top * 1.05, hoehe)

    # dürre Äste unten (der gescannte kahle Ast), quer abstehend und hängend
    kahl_bis = hoehe * rnd.uniform(0.16, 0.24)
    aeste = []
    z = z_top + 0.2
    while z < kahl_bis:
        for _ in range(rnd.randint(2, 4)):
            a = rnd.uniform(0, 6.28)
            aeste.append((z + rnd.uniform(-0.1, 0.1), a))
        z += rnd.uniform(0.35, 0.6)

    # Krone: Quirle; Astlänge nimmt nach oben ab (schmale Fichtenkrone)
    breit = 0.24 * hoehe
    z = kahl_bis
    while z < hoehe - 0.4:
        rel = (z - kahl_bis) / (hoehe - kahl_bis)
        laenge = breit * (1.0 - rel) ** 0.95 + 0.25
        n = rnd.randint(5, 7) if rel < 0.85 else 4
        off = rnd.uniform(0, 6.28)
        r_stamm = r_top * (1.0 - z / hoehe) ** 0.9
        for i in range(n):
            a = off + 2 * math.pi * i / n + rnd.uniform(-0.25, 0.25)
            start = Vector((math.cos(a) * r_stamm, math.sin(a) * r_stamm, z))
            neigung = math.radians(rnd.uniform(-8, 8) + 25 * rel)          # oben steigen die Äste
            haengen = rnd.uniform(0.18, 0.32) * (1.0 - rel * 0.7)
            pts = b.ast_bahn(start, a, laenge * rnd.uniform(0.85, 1.1), neigung, haengen)
            b.zweige(pts, (0.6 + 0.3 * (1.0 - rel)) * k ** 0.5)
        z += rnd.uniform(0.38, 0.52) * k ** 0.4
    # Wipfeltrieb: senkrechte Karten über Kreuz
    spitze = Vector((0, 0, hoehe - 0.55))
    for a in (0.0, math.pi / 2, math.pi / 4):
        b.karte(spitze, Vector((0, 0, 1)), Vector((math.cos(a), math.sin(a), 0)), 0.8 * k ** 0.5)

    krone = b.finish(name)

    # kahle Äste als Kopien des Scans
    ast = import_mesh(AST_FBX)
    dec = ast.modifiers.new("weniger", 'DECIMATE')
    dec.ratio = 0.12                                  # 3400 -> ~400 Flächen je dürrem Ast
    bpy.context.view_layer.objects.active = ast
    bpy.ops.object.modifier_apply(modifier=dec.name)
    ast.data.materials.clear()
    ast.data.materials.append(bpy.data.materials.new("Ast"))
    teile = [krone, fuss]
    for zz, a in aeste:
        c = ast.copy()
        c.data = ast.data.copy()
        bpy.context.scene.collection.objects.link(c)
        lang = rnd.uniform(0.6, 1.1) * k
        r = r_top * (1.0 - zz / hoehe)
        # Ast liegt entlang X, Mitte im Ursprung: Fuß an den Stamm schieben, leicht hängend
        m = (Matrix.Translation((0, 0, zz)) @ Matrix.Rotation(a, 4, 'Z') @ Matrix.Translation((r + 0.61 * lang * 0.95, 0, 0))
             @ Matrix.Rotation(math.radians(rnd.uniform(8, 25)), 4, 'Y') @ Matrix.Rotation(rnd.uniform(0, 6.28), 4, 'X')
             @ Matrix.Scale(lang, 4))
        c.matrix_world = m
        teile.append(c)
    bpy.data.objects.remove(ast, do_unlink=True)

    for o in bpy.data.objects:
        o.select_set(o in teile)
    bpy.context.view_layer.objects.active = krone
    bpy.ops.object.join()
    krone.name = name
    # gleiche Materialnamen zusammenfassen (Stamm.001 usw.)
    mesh = krone.data
    namen = ["Nadeln", "Rinde", "Stamm", "Ast"]
    remap = {}
    for i, m in enumerate(mesh.materials):
        remap[i] = namen.index(m.name.split(".")[0])
    neu = [remap[p.material_index] for p in mesh.polygons]
    mesh.materials.clear()                     # setzt die Indizes auf 0 zurück, darum danach neu setzen
    for n in namen:
        mesh.materials.append(bpy.data.materials.get(n))
    mesh.polygons.foreach_set("material_index", neu)
    for m in list(bpy.data.materials):
        if m.users == 0:
            bpy.data.materials.remove(m)

    # Kollision nur am Stamm (UCX_ = konvexe Hülle für Unreal): durch die Äste kann man hindurchgehen
    cb = bmesh.new()
    r = r_top * 1.1
    unten = [cb.verts.new((math.cos(i * math.pi / 4) * r, math.sin(i * math.pi / 4) * r, 0.0)) for i in range(8)]
    oben_v = [cb.verts.new((math.cos(i * math.pi / 4) * r * 0.8, math.sin(i * math.pi / 4) * r * 0.8, 3.5)) for i in range(8)]
    cb.faces.new(unten[::-1])
    cb.faces.new(oben_v)
    for i in range(8):
        j = (i + 1) % 8
        cb.faces.new((unten[i], unten[j], oben_v[j], oben_v[i]))
    cm = bpy.data.meshes.new("UCX_" + name + "_00")
    cb.to_mesh(cm)
    cb.free()
    ucx = bpy.data.objects.new("UCX_" + name + "_00", cm)
    bpy.context.scene.collection.objects.link(ucx)

    os.makedirs(AUS, exist_ok=True)
    for o in bpy.data.objects:
        o.select_set(o in (krone, ucx))
    bpy.ops.export_scene.fbx(filepath=os.path.join(AUS, name + ".fbx"), use_selection=True, apply_scale_options='FBX_SCALE_UNITS',
                             mesh_smooth_type='FACE', add_leaf_bones=False, bake_anim=False)
    print("FICHTE", name, len(mesh.polygons), "Flächen", [round(d, 2) for d in krone.dimensions])


fichte("SM_SZ_Fichte_A", 12.0, 31)
fichte("SM_SZ_Fichte_B", 16.0, 32)
fichte("SM_SZ_Fichte_C", 9.0, 33)
