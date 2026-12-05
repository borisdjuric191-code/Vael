"""
Fels, Eis, Wald und Landmarken der Sturmzinnen (Nachtziel B2-B5, 04.12.2026, Moodboard "Region 3": Felsnadeln, Schluchten mit
Steintreppen, Eisbögen, gefrorener Wasserfall mit Eishöhle, Eiszapfen, dunkler Schneewald, Felsbrocken, Schneewehen, riesige
gefrorene Rippen mit Monolithen). Selbst gebaut, keine Fab-Pakete. Ursprung unten in der Mitte (Eiszapfen: oben), Maße in Metern.

Materialslots: 0 Fels  1 Eis  2 Knochen  3 Rune (leuchtet)  4 Rinde  5 Nadeln  6 Schnee
Vertexfarbe R: 0..1 Höhe im Teil, G: Zufall je Teil. UVs: Box-Projektion in Metern / 4.

  blender -b --factory-startup -P Tools/Welt/sturmzinnen_felsen.py -- C:/Projekte/Vael_Quellen/Sturmzinnen_Landschaft/export
"""
import bpy, bmesh, sys, os, math, random
from mathutils import Vector, Matrix, noise

args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = args[0] if args else "C:/Projekte/Vael_Quellen/Sturmzinnen_Landschaft/export"
os.makedirs(OUT, exist_ok=True)

SLOTS = ["Fels", "Eis", "Knochen", "Rune", "Rinde", "Nadeln", "Schnee"]
FELS, EIS, KNOCHEN, RUNE, RINDE, NADELN, SCHNEE = range(7)


def log(text):
    print("FELSEN " + text, flush=True)


class Teil:
    def __init__(self, name, seed=1):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        self.name = name
        self.bm = bmesh.new()
        self.rnd = random.Random(seed)

    def face(self, pts, mat):
        try:
            f = self.bm.faces.new(pts)
            f.material_index = mat
            return f
        except ValueError:
            return None

    def verts(self, pts):
        return [self.bm.verts.new(p) for p in pts]

    def rings(self, rows, mat, cap_top=True, cap_bottom=True):
        """rows: Liste von Punktringen (gleich viele Punkte), unten nach oben"""
        vr = [self.verts(r) for r in rows]
        n = len(rows[0])
        for a, b in zip(vr, vr[1:]):
            for i in range(n):
                j = (i + 1) % n
                self.face([a[i], a[j], b[j], b[i]], mat)
        if cap_bottom:
            self.face(list(reversed(vr[0])), mat)
        if cap_top:
            top = vr[-1]
            c = sum((v.co for v in top), Vector()) / n
            tip = self.bm.verts.new(c + Vector((0, 0, 0.01)))
            for i in range(n):
                self.face([top[i], top[(i + 1) % n], tip], mat)

    def sweep(self, path, radius, mat, sides=10, squash=1.0, bump=0.0, seed=0.0):
        """Rohr entlang path (Punkte), Radius je Punkt (Liste), Querschnitt in der Ebene senkrecht zum Pfad"""
        rows = []
        for k, p in enumerate(path):
            p = Vector(p)
            d = (Vector(path[min(k + 1, len(path) - 1)]) - Vector(path[max(k - 1, 0)])).normalized()
            side = d.cross(Vector((0, 0, 1)))
            if side.length < 1e-4:
                side = Vector((1, 0, 0))
            side.normalize()
            up = side.cross(d).normalized()
            row = []
            for s in range(sides):
                a = 2 * math.pi * s / sides
                r = radius[k] * (1.0 + bump * noise.noise(Vector((math.cos(a) * 1.3, math.sin(a) * 1.3, k * 0.35 + seed))))
                row.append(p + side * math.cos(a) * r + up * math.sin(a) * r * squash)
            rows.append(row)
        self.rings(rows, mat)

    def finish(self):
        bm = self.bm
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.001)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        uv = bm.loops.layers.uv.new("UVMap")
        col = bm.loops.layers.color.new("Col")
        zs = [v.co.z for v in bm.verts] or [0.0]
        z0, z1 = min(zs), max(zs)
        g = self.rnd.random()
        for f in bm.faces:
            n = f.normal
            ax = max(range(3), key=lambda i: abs(n[i]))
            for loop in f.loops:
                p = loop.vert.co
                loop[uv].uv = ((p.y, p.z) if ax == 0 else (p.x, p.z) if ax == 1 else (p.x, p.y))
                loop[uv].uv = (loop[uv].uv[0] / 4.0, loop[uv].uv[1] / 4.0)
                loop[col] = ((p.z - z0) / max(z1 - z0, 0.01), g, 0.0, 1.0)
        mesh = bpy.data.meshes.new(self.name)
        bm.to_mesh(mesh)
        bm.free()
        obj = bpy.data.objects.new(self.name, mesh)
        bpy.context.scene.collection.objects.link(obj)
        for s in SLOTS:
            obj.data.materials.append(bpy.data.materials.get(s) or bpy.data.materials.new(s))
        for p in mesh.polygons:
            p.use_smooth = False
        bpy.ops.object.select_all(action="DESELECT")
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, self.name + ".fbx"), use_selection=True, object_types={"MESH"},
                                 apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL", bake_anim=False, mesh_smooth_type="FACE",
                                 colors_type="LINEAR")
        log("{}: {} Dreiecke".format(self.name, sum(len(p.vertices) - 2 for p in mesh.polygons)))


def n3(x, y, z):
    return noise.noise(Vector((x, y, z)))


# ---------------------------------------------------------------- Fels

def felsnadel(name, height, base, seed, lean=0.08, sides=14, rows=16):
    """Felsnadel: kantig, mit Absätzen, verjüngt sich, neigt sich leicht, Spitze zerklüftet"""
    t = Teil(name, seed)
    rnd = t.rnd
    ledges = sorted(rnd.uniform(0.2, 0.8) for _ in range(3))
    out = []
    lean_dir = rnd.uniform(0, 6.28)
    for k in range(rows + 1):
        u = k / rows
        z = height * u
        r = base * (1.0 - 0.82 * u ** 0.85)
        for l in ledges:                                           # Absätze: kurz breiter, dann eingezogen
            if abs(u - l) < 0.03:
                r *= 1.12
        shift = Vector((math.cos(lean_dir), math.sin(lean_dir), 0)) * height * lean * u * u
        row = []
        for s in range(sides):
            a = 2 * math.pi * s / sides
            facet = 1.0 + 0.22 * n3(math.cos(a) * 1.7 + seed, math.sin(a) * 1.7, u * 4.0) + 0.1 * n3(a * 3, u * 12, seed)
            if k == rows:
                facet *= rnd.uniform(0.3, 1.1)                    # zerklüftete Spitze
            row.append(Vector((math.cos(a) * r * facet, math.sin(a) * r * facet, z + (rnd.uniform(-0.4, 0.4) if 0 < k < rows else 0))) + shift)
        out.append(row)
    t.rings(out, FELS)
    t.finish()


def block(t, center, size, rot, rnd, flat=0.6):
    """Ein kantiger Felsblock (Boris 05.12.2026: "Felsen brauchen Ecken und Kanten, unperfekt"): konvexe Hülle aus
    verschobenen Quaderecken und ein paar Punkten dazwischen, also ebene Bruchflächen und scharfe Kanten. Flach schattiert,
    damit das Material auf jede nach oben zeigende Fläche Schnee legen kann."""
    sx, sy, sz = size
    pts = []
    for cx in (-1, 1):
        for cy in (-1, 1):
            for cz in (-1, 1):
                corner = Vector((cx * sx * rnd.uniform(0.55, 1.0), cy * sy * rnd.uniform(0.55, 1.0), cz * sz * rnd.uniform(0.6, 1.0)))
                # Ecke abgeschlagen: statt der Ecke drei Punkte, je einer auf einer Achse eingezogen (sonst sah es nach Kiste aus)
                for axis in range(3):
                    p = corner.copy()
                    p[axis] *= rnd.uniform(0.5, 0.85)
                    pts.append(p)
    for _ in range(10):
        d = Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-1, 1)))
        pts.append(Vector((d.x * sx, d.y * sy, d.z * sz)) * rnd.uniform(0.75, 1.05))
    # die Oberseite etwas abgeflacht: dort sammelt sich Schnee
    pts = [Vector((p.x, p.y, min(p.z, sz * flat + rnd.uniform(-0.1, 0.1) * sz))) for p in pts]
    vs = [t.bm.verts.new(rot @ p + center) for p in pts]
    res = bmesh.ops.convex_hull(t.bm, input=vs)
    for g in res.get("geom_interior", []) + res.get("geom_unused", []):
        if isinstance(g, bmesh.types.BMVert) and g.is_valid and not g.link_faces:
            t.bm.verts.remove(g)
    for f in t.bm.faces:
        f.material_index = FELS


def rotation(rnd, tilt=12.0):
    return (Matrix.Rotation(rnd.uniform(0, 2 * math.pi), 3, "Z") @ Matrix.Rotation(math.radians(rnd.uniform(-tilt, tilt)), 3, "X")
            @ Matrix.Rotation(math.radians(rnd.uniform(-tilt, tilt)), 3, "Y"))


def felsbrocken(name, size, seed):
    """kantiger Brocken aus einem hohen Block und einem kleineren, der dagegen lehnt (Ursprung unten). Bis 05.12. ein einzelner
    flacher Block, der im Spiel wie eine Platte im Schnee aussah."""
    t = Teil(name, seed)
    block(t, Vector((0, 0, size * 0.4)), (size, size * 0.75, size * 0.85), rotation(t.rnd, 10.0), t.rnd, flat=0.85)
    a = t.rnd.uniform(0, 6.28)
    block(t, Vector((math.cos(a) * size * 0.45, math.sin(a) * size * 0.45, size * 0.2)), (size * 0.55, size * 0.45, size * 0.45),
          rotation(t.rnd, 25.0), t.rnd, flat=0.7)
    t.finish()


def felshaufen(name, size, seed, laenge=1.0, bloecke=14):
    """aneinandergehäufte Felsblöcke, die einen Hügel oder Grat bilden (Moodboard Region 3: zerklüftete Berge, Schnee auf jedem
    Vorsprung). Große Blöcke unten, kleinere obendrauf und an den Flanken; laenge > 1 zieht den Haufen zu einem Grat."""
    t = Teil(name, seed)
    rnd = t.rnd
    for i in range(bloecke):
        u = i / max(bloecke - 1, 1)
        a = rnd.uniform(0, 2 * math.pi)
        r = size * rnd.uniform(0.0, 0.55) * (1.0 - 0.5 * u)
        x, y = math.cos(a) * r * laenge, math.sin(a) * r
        top = size * 0.75 * max(0.0, 1.0 - (r / (size * 0.6)) ** 2) ** 0.5            # höher zur Mitte
        k = size * rnd.uniform(0.22, 0.42) * (1.15 - 0.6 * u)
        z = max(0.0, top * rnd.uniform(0.25, 0.85) * u) + k * 0.3
        block(t, Vector((x, y, z)), (k * rnd.uniform(0.9, 1.5), k * rnd.uniform(0.7, 1.1), k * rnd.uniform(0.6, 1.0)),
              rotation(rnd, 18.0), rnd, flat=rnd.uniform(0.45, 0.8))
    # Spitze: ein, zwei hochkant gestellte Platten, damit der Haufen eine zerklüftete Silhouette bekommt
    for _ in range(rnd.randint(1, 2)):
        k = size * rnd.uniform(0.16, 0.26)
        block(t, Vector((rnd.uniform(-0.15, 0.15) * size * laenge, rnd.uniform(-0.1, 0.1) * size, size * rnd.uniform(0.45, 0.65))),
              (k * 0.5, k * 0.9, k * 1.6), rotation(rnd, 25.0), rnd, flat=0.9)
    t.finish()


def felstreppe():
    """Steintreppe für Schluchten: 3 m breit, 4 m lang (+X hinauf), 2 m Steigung, unregelmäßige Stufen, Fels drunter"""
    t = Teil("SM_SZ_Felstreppe", 3)
    rnd = t.rnd
    n = 10
    for i in range(n):
        x0 = -2.0 + 4.0 * i / n
        x1 = x0 + 4.0 / n + 0.05
        top = 2.0 * (i + 1) / n + rnd.uniform(-0.03, 0.03)
        w = 1.5 + rnd.uniform(-0.15, 0.1)
        y0, y1 = -w, w
        pts = [Vector((x0, y0, -1.2)), Vector((x1, y0, -1.2)), Vector((x1, y1, -1.2)), Vector((x0, y1, -1.2)),
               Vector((x0, y0, top)), Vector((x1, y0, top)), Vector((x1, y1, top)), Vector((x0, y1, top))]
        v = t.verts(pts)
        for q in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)):
            t.face([v[j] for j in q], FELS)
    t.finish()


# ---------------------------------------------------------------- Eis

def eisbogen():
    """Eisbogen: 22 m Spannweite (X), 13 m hoch, dick am Fuß, dünn oben, knotig"""
    t = Teil("SM_SZ_Eisbogen", 5)
    path, rad = [], []
    for k in range(29):
        u = k / 28
        a = math.pi * u
        path.append((-11.0 * math.cos(a), 0.6 * math.sin(a * 2.0), 13.0 * math.sin(a) - 0.6))
        rad.append(2.6 - 1.5 * math.sin(a))
    t.sweep(path, rad, EIS, sides=12, squash=0.8, bump=0.25, seed=2.0)
    for x in (-11.0, 11.0):                                        # Eisfüße
        felsfuss = [[Vector((x + math.cos(2 * math.pi * s / 10) * r, math.sin(2 * math.pi * s / 10) * r * 0.9, z)) for s in range(10)]
                    for r, z in ((3.6, -0.6), (3.2, 0.6), (2.6, 1.6))]
        t.rings(felsfuss, FELS, cap_top=False)
    t.finish()


def eiszapfen():
    """Eiszapfen-Reihe 4 m (X), hängt vom Ursprung nach unten (bis 3 m), für Kanten, Brücken und Felsdächer"""
    t = Teil("SM_SZ_Eiszapfen", 7)
    rnd = t.rnd
    x = -2.0
    while x < 2.0:
        L = rnd.uniform(0.4, 3.0) * (0.5 + 0.5 * math.sin((x + 2.0) / 4.0 * math.pi))
        r = rnd.uniform(0.06, 0.2) * (0.6 + L / 3.0)
        y = rnd.uniform(-0.25, 0.25)
        rows = [[Vector((x + math.cos(2 * math.pi * s / 6) * r * f, y + math.sin(2 * math.pi * s / 6) * r * f, -L * (1 - f) - 0.0))
                 for s in range(6)] for f in (1.0, 0.55, 0.2)]
        rows[0] = [p + Vector((0, 0, 0.05)) for p in rows[0]]
        t.rings(rows, EIS, cap_bottom=False)
        x += rnd.uniform(0.15, 0.4)
    # Eiskruste oben
    crust = [Vector((-2.1, -0.35, 0.0)), Vector((2.1, -0.35, 0.0)), Vector((2.1, 0.35, 0.0)), Vector((-2.1, 0.35, 0.0)),
             Vector((-2.1, -0.35, 0.2)), Vector((2.1, -0.35, 0.2)), Vector((2.1, 0.35, 0.2)), Vector((-2.1, 0.35, 0.2))]
    v = t.verts(crust)
    for q in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)):
        t.face([v[j] for j in q], EIS)
    t.finish()


def eisfall():
    """Gefrorener Wasserfall 16 m breit, 22 m hoch, Vorderseite -Y, mit Eishöhle (Mündung 5 m breit, 5 m hoch, 9 m tief)"""
    t = Teil("SM_SZ_Eisfall", 9)
    rnd = t.rnd
    x = -8.0
    while x < 8.0:
        w = rnd.uniform(0.5, 1.1)
        cave = abs(x) < 2.8
        z_start = rnd.uniform(4.6, 5.4) if cave else -0.5
        path, rad = [], []
        for k in range(13):
            u = k / 12
            z = z_start + (22.0 - z_start) * u
            bulge = -1.6 * math.sin(u * math.pi * 0.9) * (1.0 - 0.4 * abs(x) / 8.0) - 0.5 * (1 - u) ** 3 * (not cave)
            path.append((x + 0.2 * math.sin(u * 7 + x), bulge, z))
            rad.append(w * (0.85 + 0.3 * n3(x, u * 5, 1.0)) * (1.2 - 0.4 * u))
        if cave:                                                   # über der Höhle hängen Zapfen frei herunter
            path.insert(0, (x, path[0][1], z_start - rnd.uniform(0.8, 2.2)))
            rad.insert(0, 0.05)
        t.sweep(path, rad, EIS, sides=8, squash=0.7, bump=0.2, seed=x)
        x += w * 1.2
    # Eiswulst am Fuß, mit Lücke für die Höhle
    for x0, x1 in ((-8.5, -2.6), (2.6, 8.5)):
        mx = (x0 + x1) / 2
        rows = [[Vector((mx + math.cos(2 * math.pi * s / 10) * (x1 - x0) / 2 * f, -1.8 + math.sin(2 * math.pi * s / 10) * 2.0 * f, z))
                 for s in range(10)] for f, z in ((1.0, -0.4), (0.8, 1.2), (0.4, 2.0))]
        t.rings(rows, EIS)
    # Höhle: Gewölbe aus Fels und Eis, nach hinten (+Y) 9 m, Boden eben
    sides = 9
    rows = []
    for k in range(6):
        y = -0.8 + k * 2.0
        r = 3.0 - 0.25 * k
        row = [Vector((math.cos(math.pi * s / (sides - 1)) * r * 1.05, y, math.sin(math.pi * s / (sides - 1)) * r * 1.65 - 0.2))
               for s in range(sides)]
        rows.append(row)
    vr = [t.verts(r) for r in rows]
    for a, b in zip(vr, vr[1:]):
        for i in range(sides - 1):
            t.face([a[i], b[i], b[i + 1], a[i + 1]], FELS if i in (0, sides - 2) else EIS)    # innen sichtbar
    back = vr[-1]
    t.face(back, FELS)
    floor = t.verts([Vector((-3.2, -1.0, 0.0)), Vector((3.2, -1.0, 0.0)), Vector((2.0, 9.5, 0.0)), Vector((-2.0, 9.5, 0.0))])
    t.face(floor, EIS)
    # Felsmantel um die Höhle (damit man nicht ins Gelände schaut)
    shell = []
    for k in range(6):
        y = -0.8 + k * 2.0
        r = 3.9 - 0.2 * k
        shell.append([Vector((math.cos(math.pi * s / (sides - 1)) * r * 1.05, y, math.sin(math.pi * s / (sides - 1)) * r * 1.6 - 0.2))
                      for s in range(sides)])
    vs = [t.verts(r) for r in shell]
    for a, b in zip(vs, vs[1:]):
        for i in range(sides - 1):
            t.face([a[i + 1], b[i + 1], b[i], a[i]], FELS)
    t.finish()


# ---------------------------------------------------------------- Landmarken

def rippe():
    """Riesige gefrorene Rippe: steigt 26 m auf und biegt sich über 18 m nach +X, verjüngt; zwei gespiegelt = Bogen"""
    t = Teil("SM_SZ_Rippe", 11)
    path, rad = [], []
    for k in range(25):
        u = k / 24
        a = u * math.pi * 0.55
        path.append((18.0 * (1 - math.cos(a)) ** 1.2, 1.5 * math.sin(u * 3.0), 26.0 * math.sin(a) / math.sin(math.pi * 0.55) - 1.0))
        rad.append(2.2 * (1 - u) ** 0.8 + 0.35)
    t.sweep(path, rad, KNOCHEN, sides=10, squash=0.65, bump=0.18, seed=4.0)
    # Eisbehang an der Unterseite
    for k in range(6, 22, 3):
        p = Vector(path[k])
        L = 1.0 + 0.15 * k
        rows = [[p + Vector((math.cos(2 * math.pi * s / 6) * 0.3 * f, math.sin(2 * math.pi * s / 6) * 0.3 * f, -rad[k] * 0.5 - L * (1 - f)))
                 for s in range(6)] for f in (1.0, 0.4, 0.05)]
        t.rings(rows, EIS, cap_bottom=False)
    t.finish()


def monolith(name, seed):
    """Monolith 3 x 1,4 x 11 m, leicht verdreht, Runen leuchten sturmblau"""
    t = Teil(name, seed)
    rnd = t.rnd
    rows = []
    for k in range(7):
        u = k / 6
        tw = 0.12 * u
        s = 1.0 - 0.18 * u
        pts = [(-1.5, -0.7), (1.5, -0.7), (1.5, 0.7), (-1.5, 0.7)]
        rows.append([Vector((x * s * math.cos(tw) - y * s * math.sin(tw), x * s * math.sin(tw) + y * s * math.cos(tw), 11.0 * u - 0.8))
                     for x, y in pts])
    tip = rows[-1]
    rows[-1] = [p + Vector((0, 0, rnd.uniform(-0.8, 0.6))) for p in tip]
    t.rings(rows, FELS)
    # Runen auf der Vorderseite (-Y): kurze Striche
    for k in range(9):
        z = 1.5 + k * 0.95
        u = (z + 0.8) / 11.0
        s = 1.0 - 0.18 * u
        tw = 0.12 * u
        for _ in range(rnd.randint(1, 3)):
            x = rnd.uniform(-1.0, 1.0) * s
            w, h = rnd.choice(((0.5, 0.08), (0.08, 0.45), (0.3, 0.3)))
            c = Vector((x * math.cos(tw) + 0.7 * s * math.sin(tw), x * math.sin(tw) - 0.7 * s * math.cos(tw) - 0.03, z))
            v = t.verts([c + Vector((-w / 2, 0, -h / 2)), c + Vector((w / 2, 0, -h / 2)), c + Vector((w / 2, 0, h / 2)), c + Vector((-w / 2, 0, h / 2))])
            t.face(v, RUNE)
    t.finish()


# ---------------------------------------------------------------- Wald, Schnee

def tanne(name, height, seed):
    """Dunkle Tanne: Stamm, 6-8 gezackte, hängende Etagen; Schnee macht das Material oben"""
    t = Teil(name, seed)
    rnd = t.rnd
    rows = [[Vector((math.cos(2 * math.pi * s / 6) * r, math.sin(2 * math.pi * s / 6) * r, z)) for s in range(6)]
            for r, z in ((0.32 * height / 12, -0.3), (0.22 * height / 12, height * 0.5), (0.05, height * 0.98))]
    t.rings(rows, RINDE)
    tiers = rnd.randint(6, 8)
    for i in range(tiers):
        u = i / tiers
        z0 = height * (0.14 + 0.8 * u)
        r = height * 0.33 * (1 - u) ** 0.9 + 0.5
        h = height * 0.2 * (1 - 0.5 * u)
        n = 16
        ring = []
        for s in range(n):
            a = 2 * math.pi * s / n + rnd.uniform(-0.08, 0.08)
            rr = r * (1.0 if s % 2 == 0 else 0.68) * rnd.uniform(0.85, 1.1)
            ring.append(Vector((math.cos(a) * rr, math.sin(a) * rr, z0 - (0.35 * r if s % 2 == 0 else 0.1 * r))))
        apex = Vector((rnd.uniform(-0.1, 0.1), rnd.uniform(-0.1, 0.1), z0 + h))
        v = t.verts(ring)
        top = t.bm.verts.new(apex)
        for s in range(n):
            t.face([v[s], v[(s + 1) % n], top], NADELN)
        inner = t.bm.verts.new(Vector((0, 0, z0 - 0.1 * r)))
        for s in range(n):
            t.face([v[(s + 1) % n], v[s], inner], NADELN)
    t.finish()


def schneewehe(name, seed, L=10.0, W=5.0, H=1.6):
    """Schneewehe: weiche Düne mit Kamm, Lee-Seite steiler (+Y)"""
    t = Teil(name, seed)
    nx, ny = 20, 10
    grid = []
    for i in range(nx + 1):
        row = []
        for j in range(ny + 1):
            x = -L / 2 + L * i / nx
            y = -W / 2 + W * j / ny
            ex = 1 - (2 * i / nx - 1) ** 2
            v = j / ny
            prof = math.sin(v * math.pi) ** (0.8 if v < 0.65 else 1.6)
            z = H * ex * prof * (1 + 0.2 * n3(x * 0.3, y * 0.3, seed)) - 0.3
            row.append(Vector((x, y, z)))
        grid.append(t.verts(row))
    for i in range(nx):
        for j in range(ny):
            t.face([grid[i][j], grid[i + 1][j], grid[i + 1][j + 1], grid[i][j + 1]], SCHNEE)
    t.finish()


if __name__ == "__main__":
    builds = [
        lambda: felsnadel("SM_SZ_Felsnadel_A", 34.0, 7.0, 1),
        lambda: felsnadel("SM_SZ_Felsnadel_B", 22.0, 5.5, 2, lean=0.14),
        lambda: felsnadel("SM_SZ_Felsnadel_C", 48.0, 9.0, 3, lean=0.05, sides=16, rows=20),
        lambda: felsbrocken("SM_SZ_Felsbrocken_A", 2.4, 4),
        lambda: felsbrocken("SM_SZ_Felsbrocken_B", 4.2, 5),
        lambda: felsbrocken("SM_SZ_Felsbrocken_C", 1.4, 6),
        lambda: felshaufen("SM_SZ_Felshaufen_A", 7.0, 41, bloecke=10),
        lambda: felshaufen("SM_SZ_Felshaufen_B", 13.0, 42, bloecke=16),
        lambda: felshaufen("SM_SZ_Felshaufen_C", 22.0, 43, bloecke=22),
        lambda: felshaufen("SM_SZ_Felsgrat", 16.0, 44, laenge=2.6, bloecke=28),
        felstreppe, eisbogen, eiszapfen, eisfall, rippe,
        lambda: monolith("SM_SZ_Monolith_A", 12),
        lambda: monolith("SM_SZ_Monolith_B", 13),
        lambda: tanne("SM_SZ_Tanne_A", 12.0, 21),
        lambda: tanne("SM_SZ_Tanne_B", 16.0, 22),
        lambda: tanne("SM_SZ_Tanne_C", 9.0, 23),
        lambda: schneewehe("SM_SZ_Schneewehe_A", 31),
        lambda: schneewehe("SM_SZ_Schneewehe_B", 32, 14.0, 6.0, 2.2),
    ]
    for build in builds:
        try:
            build()
        except Exception as error:  # noqa: BLE001
            import traceback
            traceback.print_exc()
            log("FEHLER: {}".format(error))
    log("fertig")
