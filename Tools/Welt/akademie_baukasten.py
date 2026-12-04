"""
Gotik-Baukasten der alten Akademie (Sturmzinnen, Nachtziel 04.12.2026, Moodboard "Akademie": gotisch und düster, aber man
sieht, dass hier früher eine helle Akademie war - heller Stein, Sturmblau, altes Gold; Verfall und Orden-Umbauten darüber).
Alle Teile auf einem 4-m-Raster, Ursprung unten in der Mitte, Vorderseite -Y (zum Raum bzw. nach außen), Maße in Metern.

Materialslots (das Material in Unreal macht Ruß, Schnee oben, Moos unten nach Weltlage; UVs sind Box-Projektion in Metern / 2):
  0 Stein  heller Akademiestein          4 Dach   sturmblauer Schiefer
  1 Dunkel Ruß/Eisen, Orden-Klammern     5 Holz   Türen, Regale, Pulte
  2 Gold   altes Gold, Zierbänder        6 Stoff  Teppiche, Banner (sturmblau/gold)
  3 Glas   Bleiglas, leuchtet warm/blau  7 Glut   Kerzen- und Laternenflammen
Vertexfarbe R: 0..1 Höhe im Teil (für Verlauf), G: Zufall je Teil.

Außen: SM_GA_Wand, SM_GA_Wand_Fenster, SM_GA_Wand_Fenster_Hoch, SM_GA_Wand_Bruch, SM_GA_Wand_Niedrig, SM_GA_Wand_Rosette (8 m),
       SM_GA_Strebepfeiler, SM_GA_Fiale, SM_GA_Ecktuermchen, SM_GA_Turmhelm, SM_GA_Dach, SM_GA_Dach_Bruch, SM_GA_Giebel,
       SM_GA_Gesims, SM_GA_Saeule, SM_GA_Bogen, SM_GA_Treppe, SM_GA_Bruestung, SM_GA_Bruecke, SM_GA_Brueckenpfeiler,
       SM_GA_Tor, SM_GA_Laterne, SM_GA_Boden, SM_GA_Truemmer_A/B
Innen: SM_GA_Regal, SM_GA_Regal_Leer, SM_GA_Kanzel, SM_GA_Lesepult, SM_GA_Teppich, SM_GA_Teppich_Lang, SM_GA_Kerzenstaender,
       SM_GA_Kronleuchter, SM_GA_Wendeltreppe, SM_GA_Galerie, SM_GA_Buecherstapel, SM_GA_Banner, SM_GA_Orden_Klammer

Run:
  blender -b --factory-startup -P Tools/Welt/akademie_baukasten.py -- C:/Projekte/Vael_Quellen/Akademie/export
"""
import bpy, bmesh, sys, os, math, random
from mathutils import Vector, Matrix, geometry, noise

args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = args[0] if args else "C:/Projekte/Vael_Quellen/Akademie/export"
os.makedirs(OUT, exist_ok=True)

SLOTS = ["Stein", "Dunkel", "Gold", "Glas", "Dach", "Holz", "Stoff", "Glut"]

# Verfall in der Geometrie (Boris 04.12. nachmittags: "noch zu perfekt … es fehlen abgebröckelte Teile … muss nahtlos mit den
# Tripo-Teilen verschmelzen"): ausgebrochene Steine als Krater, vorstehende Bruchsteine wie am Tripo-Turmhelm, und an frei
# stehenden Teilen abgeschlagene Kanten. Wände bleiben an ihren Stoßkanten (x = +-2 m) heil, damit Nachbarteile dicht anschließen.
VERFALL = {  # Name: (Krater je 10 m², Bruchsteine je 10 m², Kanten frei)
    "SM_GA_Wand": (1.6, 2.2, False), "SM_GA_Wand_Fenster": (1.6, 2.2, False), "SM_GA_Wand_Fenster_Hoch": (1.6, 2.2, False),
    "SM_GA_Wand_Bruch": (2.2, 2.6, False), "SM_GA_Wand_Fenster_Bruch": (2.2, 2.6, False), "SM_GA_Wand_Niedrig": (1.8, 2.2, False),
    "SM_GA_Wand_Rosette": (1.4, 2.0, False), "SM_GA_Strebepfeiler": (1.5, 1.5, True), "SM_GA_Giebel": (1.4, 1.6, False),
    "SM_GA_Saeule": (1.2, 1.0, True), "SM_GA_Saeule_Hoch": (1.2, 1.0, True), "SM_GA_Bogen": (1.2, 1.4, False),
    "SM_GA_Bruestung": (1.5, 1.0, True), "SM_GA_Brueckenpfeiler": (1.6, 2.0, True), "SM_GA_Ecktuermchen": (1.2, 1.6, True),
    "SM_GA_Tor": (1.0, 1.2, False),
}
STEIN, DUNKEL, GOLD, GLAS, DACH, HOLZ, STOFF, GLUT = range(8)


def log(text):
    print("AKADEMIE " + text, flush=True)


class Kit:
    """Sammelt Dreiecke/Vierecke mit Materialindex; am Ende Box-UVs und Vertexfarben"""

    def __init__(self, name):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        self.name = name
        self.bm = bmesh.new()
        self.rnd = random.Random(hash(name) & 0xffff)

    # ---- Grundformen
    def face(self, pts, mat):
        try:
            f = self.bm.faces.new([self.bm.verts.new(p) for p in pts])
            f.material_index = mat
            return f
        except ValueError:
            return None

    def box(self, c, s, mat, yaw=0.0, pitch=0.0, roll=0.0):
        rot = Matrix.Rotation(yaw, 3, "Z") @ Matrix.Rotation(pitch, 3, "Y") @ Matrix.Rotation(roll, 3, "X")
        hx, hy, hz = s[0] / 2, s[1] / 2, s[2] / 2
        P = lambda x, y, z: Vector(c) + rot @ Vector((x, y, z))
        v = [P(-hx, -hy, -hz), P(hx, -hy, -hz), P(hx, hy, -hz), P(-hx, hy, -hz),
             P(-hx, -hy, hz), P(hx, -hy, hz), P(hx, hy, hz), P(-hx, hy, hz)]
        for q in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)):
            self.face([v[i] for i in q], mat)

    def prism(self, outline, z0, z1, mat, cap_bottom=True, cap_top=True, top_scale=1.0, top_shift=(0, 0)):
        """Senkrechtes Prisma über einem Umriss in XY (gegen den Uhrzeigersinn); oben optional verjüngt/verschoben"""
        cx = sum(p[0] for p in outline) / len(outline)
        cy = sum(p[1] for p in outline) / len(outline)
        lo = [Vector((x, y, z0)) for x, y in outline]
        hi = [Vector((cx + (x - cx) * top_scale + top_shift[0], cy + (y - cy) * top_scale + top_shift[1], z1)) for x, y in outline]
        n = len(outline)
        for i in range(n):
            j = (i + 1) % n
            self.face([lo[i], lo[j], hi[j], hi[i]], mat)
        if cap_bottom:
            self.face(list(reversed(lo)), mat)
        if cap_top and top_scale > 0.001:
            self.face(hi, mat)
        elif cap_top:
            tip = Vector((cx + top_shift[0], cy + top_shift[1], z1))
            for i in range(n):
                self.face([hi[i], hi[(i + 1) % n], tip], mat)

    def pyramid(self, outline, z0, z1, mat, apex_shift=(0, 0)):
        cx = sum(p[0] for p in outline) / len(outline) + apex_shift[0]
        cy = sum(p[1] for p in outline) / len(outline) + apex_shift[1]
        tip = Vector((cx, cy, z1))
        lo = [Vector((x, y, z0)) for x, y in outline]
        for i in range(len(lo)):
            self.face([lo[i], lo[(i + 1) % len(lo)], tip], mat)

    def lathe(self, profile, c, mat, sides=12):
        """(radius, z) von unten nach oben, um Z gedreht"""
        rows = [[Vector(c) + Vector((math.cos(2 * math.pi * s / sides) * r, math.sin(2 * math.pi * s / sides) * r, z)) for s in range(sides)]
                for r, z in profile]
        for a, b in zip(rows, rows[1:]):
            for s in range(sides):
                t = (s + 1) % sides
                self.face([a[s], a[t], b[t], b[s]], mat)

    def slab(self, outer, holes, y0, y1, mat, side_mat=None):
        """Platte in der XZ-Ebene (Punkte (x, z)), mit Löchern, von y0 (vorn) bis y1 (hinten)"""
        side_mat = mat if side_mat is None else side_mat
        loops = [[Vector((x, z, 0.0)) for x, z in outer]] + [[Vector((x, z, 0.0)) for x, z in h] for h in holes]
        tris = geometry.tessellate_polygon(loops)
        flat = [p for loop in loops for p in loop]
        for a, b, c in tris:
            pa, pb, pc = flat[a], flat[b], flat[c]
            front = [Vector((p.x, y0, p.y)) for p in (pa, pb, pc)]
            back = [Vector((p.x, y1, p.y)) for p in (pa, pb, pc)]
            n = (front[1] - front[0]).cross(front[2] - front[0])
            if n.y > 0:
                front.reverse()
            else:
                back.reverse()
            self.face(front, mat)
            self.face(back, mat)
        for loop in [outer] + holes:
            for i in range(len(loop)):
                (xa, za), (xb, zb) = loop[i], loop[(i + 1) % len(loop)]
                self.face([Vector((xa, y0, za)), Vector((xb, y0, zb)), Vector((xb, y1, zb)), Vector((xa, y1, za))], side_mat)

    def tube(self, pts, r, mat, sides=8):
        for a, b in zip(pts, pts[1:]):
            d = (Vector(b) - Vector(a))
            L = d.length
            if L < 1e-5:
                continue
            m = (Vector(a) + Vector(b)) / 2
            yaw = math.atan2(d.y, d.x)
            pitch = -math.asin(max(-1.0, min(1.0, d.z / L)))
            self.box(m, (L + r, r * 2, r * 2), mat, yaw=yaw, pitch=pitch)

    # ---- Abschluss
    def _brocken(self, bm, c, r, plaett, rot, rnd):
        """zackiger Brocken (für Krater und vorstehende Steine): verbeulte Ikosphäre"""
        out = bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.0)
        vs = out["verts"]
        sk = Vector((r * rnd.uniform(0.8, 1.3), r * plaett, r * rnd.uniform(0.6, 1.0)))
        seed = Vector((rnd.uniform(0, 99), rnd.uniform(0, 99), rnd.uniform(0, 99)))
        for v in vs:
            k = 1 + 0.32 * noise.noise(v.co * 1.7 + seed) + 0.12 * noise.noise(v.co * 4.1 + seed)
            # flache Bruchflächen: Werte stufig abschneiden
            p = v.co * k
            p = Vector((max(-1.05, min(1.05, p.x)), max(-0.95, min(0.95, p.y)), max(-1.0, min(0.9, p.z))))
            v.co = Vector(c) + rot @ Vector((p.x * sk.x, p.y * sk.y, p.z * sk.z))
        return vs

    def verfall(self):
        """Krater, Bruchsteine, Kantenbruch nach VERFALL; Krater werden später per Boolean abgezogen"""
        from mathutils.bvhtree import BVHTree
        regel = VERFALL.get(self.name)
        self.cutter = None
        if not regel:
            return
        krater_d, stein_d, frei = regel
        bm = self.bm
        bm.faces.ensure_lookup_table()
        tree = BVHTree.FromBMesh(bm)
        xs = [v.co.x for v in bm.verts]; ys = [v.co.y for v in bm.verts]; zs = [v.co.z for v in bm.verts]
        x0, x1, y0, y1, z0, z1 = min(xs), max(xs), min(ys), max(ys), min(zs), max(zs)
        rnd = random.Random(hash(self.name + "verfall") & 0xffff)
        cut = bmesh.new()
        neue = []
        # Treffer auf Steinflächen suchen: Strahlen von vorn/hinten (und bei frei stehenden Teilen von den Seiten)
        richtungen = [(Vector((0, 1, 0)), "y-"), (Vector((0, -1, 0)), "y+")]
        if frei:
            richtungen += [(Vector((1, 0, 0)), "x-"), (Vector((-1, 0, 0)), "x+")]
        for d, seite in richtungen:
            if seite[0] == "y":
                flaeche = (x1 - x0) * (z1 - z0)
            else:
                flaeche = (y1 - y0) * (z1 - z0)
            for art, dichte in (("krater", krater_d), ("stein", stein_d)):
                for _ in range(int(round(flaeche / 10.0 * dichte * rnd.uniform(0.7, 1.3)))):
                    for _versuch in range(8):
                        rand = 0.0 if frei else 0.45        # Stoßkanten der Wände heil lassen
                        if seite[0] == "y":
                            o = Vector((rnd.uniform(x0 + rand, x1 - rand), (y0 - 5) if seite == "y-" else (y1 + 5), rnd.uniform(z0 + 0.2, z1 - 0.3)))
                        else:
                            o = Vector(((x0 - 5) if seite == "x-" else (x1 + 5), rnd.uniform(y0, y1), rnd.uniform(z0 + 0.2, z1 - 0.3)))
                        hit, nrm, idx, dist = tree.ray_cast(o, d, 20.0)
                        if hit is None or bm.faces[idx].material_index != STEIN or nrm.dot(d) > -0.8:
                            continue
                        rot = Matrix.Rotation(math.atan2(nrm.x, -nrm.y), 3, "Z") @ Matrix.Rotation(rnd.uniform(-0.5, 0.5), 3, "Y")
                        if art == "krater":
                            r = rnd.uniform(0.16, 0.36)
                            self._brocken(cut, hit + nrm * r * 0.25, r, 0.55, rot, rnd)
                        else:
                            r = rnd.uniform(0.18, 0.4)
                            tief = rnd.uniform(0.03, 0.08)
                            vs = self._brocken(bm, hit - nrm * (r * 0.28 - tief), r, 0.28, rot, rnd)
                            neue.extend(f for v in vs for f in v.link_faces)
                            bm.faces.ensure_lookup_table()
                        break
        for f in set(neue):
            f.material_index = STEIN
        # Kantenbruch an frei stehenden Teilen: Brocken auf den senkrechten Außenkanten und der Oberkante
        if frei:
            for _ in range(int((z1 - z0) * 1.1) + 2):
                ex = rnd.choice((x0, x1)); ey = rnd.choice((y0, y1))
                r = rnd.uniform(0.12, 0.28)
                self._brocken(cut, (ex, ey, rnd.uniform(z0 + 0.3, z1 - 0.1)), r, 1.0, Matrix.Rotation(rnd.uniform(0, 6.3), 3, "Z"), rnd)
            for _ in range(2):
                r = rnd.uniform(0.15, 0.3)
                self._brocken(cut, (rnd.uniform(x0, x1), rnd.choice((y0, y1)), z1), r, 1.0, Matrix.Rotation(rnd.uniform(0, 6.3), 3, "Z"), rnd)
        if len(cut.verts):
            self.cutter = cut
        else:
            cut.free()

    def finish(self):
        bm = self.bm
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0008)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        self.verfall()
        if self.cutter is not None:
            # Krater abziehen (exakter Boolean auf einem Hilfsobjekt), danach wieder als bmesh weiter
            me = bpy.data.meshes.new(self.name + "_roh"); bm.to_mesh(me); bm.free()
            obj = bpy.data.objects.new(self.name + "_roh", me); bpy.context.scene.collection.objects.link(obj)
            cm = bpy.data.meshes.new("Krater"); self.cutter.to_mesh(cm); self.cutter.free()
            for p in cm.polygons:
                p.material_index = STEIN
            for s_ in SLOTS:
                m_ = bpy.data.materials.get(s_) or bpy.data.materials.new(s_)
                me.materials.append(m_); cm.materials.append(m_)
            co = bpy.data.objects.new("Krater", cm); bpy.context.scene.collection.objects.link(co)
            mod = obj.modifiers.new("Krater", "BOOLEAN")
            mod.operation = "DIFFERENCE"; mod.solver = "EXACT"; mod.object = co
            mod.use_self = True; mod.use_hole_tolerant = True; mod.material_mode = "TRANSFER"
            bpy.context.view_layer.objects.active = obj
            dg = bpy.context.evaluated_depsgraph_get()
            ev = obj.evaluated_get(dg)
            bm = bmesh.new(); bm.from_mesh(ev.to_mesh()); ev.to_mesh_clear()
            bpy.data.objects.remove(obj, do_unlink=True); bpy.data.objects.remove(co, do_unlink=True)
            self.bm = bm
            for layer in list(bm.loops.layers.uv):
                bm.loops.layers.uv.remove(layer)
            for layer in list(bm.loops.layers.color):
                bm.loops.layers.color.remove(layer)
            bpy.data.meshes.remove(me); bpy.data.meshes.remove(cm)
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
                if ax == 0:
                    loop[uv].uv = (p.y / 2.0, p.z / 2.0)
                elif ax == 1:
                    loop[uv].uv = (p.x / 2.0, p.z / 2.0)
                else:
                    loop[uv].uv = (p.x / 2.0, p.y / 2.0)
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
        path = os.path.join(OUT, self.name + ".fbx")
        bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                                 apply_scale_options="FBX_SCALE_ALL", bake_anim=False, mesh_smooth_type="FACE", colors_type="LINEAR")
        log("{}: {} Dreiecke".format(self.name, sum(len(p.vertices) - 2 for p in mesh.polygons)))


# ---------------------------------------------------------------- Formen

def lancet(w, spring, n=10, x0=0.0, z0=0.0):
    """Spitzbogen (gleichseitig): Breite w, Kämpferhöhe spring über z0; Punkte gegen den Uhrzeigersinn ab unten links"""
    r = w
    pts = [(x0 - w / 2, z0), (x0 + w / 2, z0), (x0 + w / 2, z0 + spring)]
    # rechter Bogen: Mittelpunkt am linken Kämpfer
    cxl = x0 - w / 2
    apex_ang = math.acos((w / 2) / r)
    for k in range(1, n + 1):
        a = apex_ang * k / n
        pts.append((cxl + r * math.cos(a), z0 + spring + r * math.sin(a)))
    cxr = x0 + w / 2
    for k in range(n - 1, -1, -1):
        a = apex_ang * k / n
        pts.append((cxr - r * math.cos(a), z0 + spring + r * math.sin(a)))
    pts = pts[:-1] + [(x0 - w / 2, z0 + spring)]
    # doppelte Spitze entfernen
    out = []
    for p in pts:
        if not out or (abs(out[-1][0] - p[0]) > 1e-4 or abs(out[-1][1] - p[1]) > 1e-4):
            out.append(p)
    return out


def circle(cx, cz, r, n=20):
    return [(cx + r * math.cos(2 * math.pi * k / n), cz + r * math.sin(2 * math.pi * k / n)) for k in range(n)]


def wall_base(k, w=4.0, h=8.0, d=0.9, holes=(), top=None):
    """Wand: Sockel, Fläche (mit Löchern), Gesimsband und Gold-Zierlinie; Vorderseite -Y"""
    outer = top if top else [(-w / 2, 0.0), (w / 2, 0.0), (w / 2, h), (-w / 2, h)]
    k.slab(outer, list(holes), -d / 2, d / 2, STEIN)
    k.box((0, -d / 2 - 0.12, 0.35), (w, 0.3, 0.7), STEIN)               # Sockel
    if not top:
        k.box((0, -d / 2 - 0.1, h - 0.35), (w, 0.26, 0.3), STEIN)       # Gesims
        k.box((0, -d / 2 - 0.235, h - 0.52), (w, 0.03, 0.06), GOLD)     # alte Goldlinie
        k.box((0, d / 2 + 0.1, h - 0.35), (w, 0.26, 0.3), STEIN)


def goldrippe(k, a, b, r=0.07, abstand=0.7, aussen=None):
    """Goldene Rippe wie an den Graten des Tripo-Turmhelms: Rundstab mit Knoten und nach außen stehenden Krabben (Blattknollen)"""
    a, b = Vector(a), Vector(b)
    k.tube([a, b], r, GOLD, 8)
    L = (b - a).length
    n = max(1, int(L / abstand))
    for i in range(1, n):
        p = a + (b - a) * (i / n)
        k.lathe([(0.0, -r * 1.3), (r * 1.7, -r * 0.6), (r * 1.7, r * 0.6), (0.0, r * 1.3)], p, GOLD, 6)        # Knoten
        if aussen is not None and i % 2 == 1:
            o = Vector(aussen).normalized()
            k.lathe([(0.0, 0.0), (r * 1.6, r * 0.8), (r * 1.2, r * 2.8), (0.0, r * 3.6)], p + o * r * 0.5, GOLD, 6)  # Krabbe


def spitzhaube(k, w, z_apex, z_spring, y, d=0.22):
    """Spitze Steinhaube über einem Fenster wie am Tripo-Turmhelm: zwei schräge Balken, Schultersteine, Kreuzblume oben"""
    hw = w / 2 + 0.38
    top = Vector((0.0, y, z_apex + 0.55))
    for sx in (-1, 1):
        fuss = Vector((sx * hw, y, z_spring + 0.35))
        m = (fuss + top) / 2
        L = (top - fuss).length + 0.25
        pitch = math.atan2(top.z - fuss.z, abs(top.x - fuss.x))
        k.box(m, (L, d, 0.26), STEIN, yaw=0.0, pitch=pitch * sx)
        k.box((sx * (hw + 0.05), y, z_spring + 0.25), (0.5, d + 0.06, 0.22), STEIN)                     # Schulterstein
    k.lathe([(0.0, 0.0), (0.12, 0.05), (0.15, 0.22), (0.07, 0.35), (0.0, 0.42)], (top.x, top.y, top.z - 0.05), STEIN, 8)


def window_fill(k, w, spring, x0, z0, d):
    """Maßwerk in einem Spitzbogenfenster (04.12.: reicher): zwei Lanzetten, darüber ein Kreis mit Vierpass, Mittelpfosten,
    dahinter Bleiglas-Mosaik (Glas-Slot trägt T_GA_Mosaik)"""
    glass = lancet(w * 0.98, spring, 12, x0, z0)
    k.slab(glass, [], 0.02, 0.06, GLAS)
    sub_w = w * 0.40
    subs = [lancet(sub_w, spring * 0.96, 8, x0 + sx * w * 0.235, z0 + 0.04) for sx in (-1, 1)]
    ring_z = z0 + spring + w * 0.6
    ring = circle(x0, ring_z, w * 0.17, 20)
    # Maßwerkplatte: das ganze Fenster in Stein, ausgespart die beiden Lanzetten und der Kreis
    k.slab(lancet(w * 0.99, spring, 12, x0, z0), subs + [ring], -0.09, 0.01, STEIN)
    # Vierpass im Kreis
    lobes = [circle(x0 + dx * w * 0.075, ring_z + dz * w * 0.075, w * 0.05, 12) for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1))]
    k.slab(circle(x0, ring_z, w * 0.171, 20), lobes, -0.06, 0.0, STEIN)
    # Nasen (Dreipass-Anklang) in den Lanzettköpfen: kleine Steinkugeln am Bogen
    for sx in (-1, 1):
        cx = x0 + sx * w * 0.235
        for zz in (z0 + spring * 0.96 + 0.04 + sub_w * 0.35,):
            for side in (-1, 1):
                k.box((cx + side * sub_w * 0.33, -0.05, zz - sub_w * 0.12), (0.07, 0.08, 0.07), STEIN)
    # Goldene Rosette in der Mitte des Vierpasses
    k.slab(circle(x0, ring_z, w * 0.035, 10), [], -0.1, -0.06, GOLD)


def wand():
    k = Kit("SM_GA_Wand")
    wall_base(k)
    k.box((-1.95, -0.5, 4), (0.1, 0.1, 8), STEIN)
    k.finish()


def wand_fenster(name="SM_GA_Wand_Fenster", h=8.0, w_win=1.7, spring=3.4, z_win=1.4):
    k = Kit(name)
    hole = lancet(w_win, spring, 10, 0.0, z_win)
    wall_base(k, h=h, holes=[hole])
    window_fill(k, w_win, spring, 0.0, z_win, 0.9)
    # Laibung mit Profil: ein Rahmen aus Stein vorn
    frame_o = lancet(w_win + 0.5, spring, 10, 0.0, z_win - 0.15)
    k.slab(frame_o, [hole], -0.62, -0.45, STEIN)
    k.box((0, -0.62, z_win - 0.12), (w_win + 0.7, 0.35, 0.24), STEIN)                  # Sohlbank
    apex = max(p[1] for p in frame_o)
    if apex + 0.95 < h - 0.6:                                                           # Platz bis zum Gesims
        spitzhaube(k, w_win + 0.5, apex, z_win + spring, -0.66)
    k.finish()


def wand_bruch():
    """Eingestürzte Wand: gezackte Oberkante, halbes Fenster, Brocken davor"""
    k = Kit("SM_GA_Wand_Bruch")
    rnd = random.Random(7)
    top = [(-2.0, 0.0), (2.0, 0.0), (2.0, 3.1)]
    x = 2.0
    while x > -2.0:
        x -= rnd.uniform(0.35, 0.8)
        top.append((max(x, -2.0), rnd.uniform(2.2, 5.6) + (1.5 if x < -0.5 else 0.0)))
    top.append((-2.0, 6.4))
    k.slab(top, [], -0.45, 0.45, STEIN)
    k.box((0, -0.57, 0.35), (4.0, 0.3, 0.7), STEIN)
    for i in range(6):
        s = rnd.uniform(0.4, 1.0)
        k.box((rnd.uniform(-1.8, 1.8), rnd.uniform(-2.2, -0.8), s * 0.35), (s, s * 0.8, s * 0.7), STEIN,
              yaw=rnd.uniform(0, 3), pitch=rnd.uniform(-0.3, 0.3))
    k.finish()


def wand_niedrig():
    """Kameraseite innen: niedrige Brüstungsmauer 1,4 m"""
    k = Kit("SM_GA_Wand_Niedrig")
    k.slab([(-2.0, 0.0), (2.0, 0.0), (2.0, 1.4), (-2.0, 1.4)], [], -0.45, 0.45, STEIN)
    k.box((0, 0, 1.47), (4.0, 1.05, 0.14), STEIN)
    k.box((0, -0.53, 1.36), (4.0, 0.02, 0.05), GOLD)
    k.finish()


def wand_rosette():
    """8 m breite Stirnwand mit Fensterrose (Hauptfassade), 12 m hoch"""
    k = Kit("SM_GA_Wand_Rosette")
    rose = circle(0.0, 7.4, 2.6, 28)
    door = lancet(2.6, 2.4, 8, 0.0, 0.0)
    wall_base(k, w=8.0, h=12.0, d=1.1, holes=[rose])
    k.slab(circle(0.0, 7.4, 3.0, 28), [rose], -0.8, -0.55, STEIN)                       # Rahmen
    k.slab(circle(0.0, 7.4, 2.55, 28), [], 0.0, 0.05, GLAS)
    for i in range(12):                                                                  # Speichen
        a = 2 * math.pi * i / 12
        k.tube([(math.cos(a) * 0.5, 0.0, 7.4 + math.sin(a) * 0.5), (math.cos(a) * 2.5, 0.0, 7.4 + math.sin(a) * 2.5)], 0.07, STEIN)
    k.slab(circle(0.0, 7.4, 0.55, 14), [circle(0.0, 7.4, 0.35, 14)], -0.15, 0.15, GOLD)
    for i in range(12):
        a = 2 * math.pi * (i + 0.5) / 12
        k.slab(circle(math.cos(a) * 1.7, 7.4 + math.sin(a) * 1.7, 0.45, 10), [circle(math.cos(a) * 1.7, 7.4 + math.sin(a) * 1.7, 0.36, 10)], -0.1, 0.1, STEIN)
    k.finish()


def strebepfeiler():
    """Strebepfeiler, 3 Stufen, oben eine Fiale; steht vor der Wand (-Y), 10 m hoch"""
    k = Kit("SM_GA_Strebepfeiler")
    steps = [(0.0, 3.6, 1.6), (3.6, 6.6, 1.25), (6.6, 9.0, 0.95)]
    for z0, z1, depth in steps:
        k.box((0, -depth / 2, (z0 + z1) / 2), (1.0, depth, z1 - z0), STEIN)
        k.prism([(-0.5, -depth), (0.5, -depth), (0.5, 0.0), (-0.5, 0.0)], z1, z1 + 0.5, STEIN, top_scale=1.0, top_shift=(0, 0.0)) if False else None
        # Wasserschlag: schräge Kappe
        k.face([Vector((-0.5, -depth, z1)), Vector((0.5, -depth, z1)), Vector((0.5, -depth + 0.4, z1 + 0.45)), Vector((-0.5, -depth + 0.4, z1 + 0.45))], STEIN)
    fiale(k, (0, -0.45, 9.0), 0.7, 3.4)
    k.finish()


def fiale(k, at, w, h):
    x, y, z = at
    sq = [(x - w / 2, y - w / 2), (x + w / 2, y - w / 2), (x + w / 2, y + w / 2), (x - w / 2, y + w / 2)]
    k.prism(sq, z, z + h * 0.35, STEIN)
    k.pyramid(sq, z + h * 0.35, z + h, STEIN)
    for i, (cx, cy) in enumerate(sq):                                                    # Krabben an den Kanten
        for t in (0.3, 0.55, 0.8):
            px = cx + (x - cx) * t
            py = cy + (y - cy) * t
            k.box((px, py, z + h * 0.35 + (h * 0.65) * t), (0.14, 0.14, 0.14), STEIN, yaw=0.785)
    k.lathe([(0.0, z + h), (0.09, z + h + 0.08), (0.09, z + h + 0.2), (0.0, z + h + 0.28)], (x, y, 0), GOLD, 8)


def fiale_teil():
    k = Kit("SM_GA_Fiale")
    fiale(k, (0, 0, 0), 0.9, 4.5)
    k.finish()


def ecktuermchen():
    """Achteckiges Ecktürmchen, 3 m, 12 m hoch, spitzer blauer Helm"""
    k = Kit("SM_GA_Ecktuermchen")
    octo = [(1.5 * math.cos(math.pi / 8 + i * math.pi / 4), 1.5 * math.sin(math.pi / 8 + i * math.pi / 4)) for i in range(8)]
    k.prism(octo, 0.0, 12.0, STEIN)
    for z in (4.0, 8.0, 11.6):
        k.prism([(x * 1.08, y * 1.08) for x, y in octo], z, z + 0.4, STEIN)
    k.prism([(x * 1.08, y * 1.08) for x, y in octo], 11.0, 11.06, GOLD) if False else None
    for i in range(0, 8, 2):                                                             # schmale Fensterschlitze
        a = math.pi / 8 + i * math.pi / 4 + math.pi / 8
        c = Vector((math.cos(a) * 1.42, math.sin(a) * 1.42, 0))
        k.box((c.x, c.y, 9.4), (0.12, 0.35, 1.4), GLAS, yaw=a)
    k.pyramid([(x * 1.12, y * 1.12) for x, y in octo], 12.0, 18.5, DACH)
    for x, y in octo:
        goldrippe(k, (x * 1.13, y * 1.13, 12.0), (0, 0, 18.4), 0.045, 0.55, aussen=(x, y, 0.5))
    k.lathe([(0.0, 18.4), (0.1, 18.5), (0.1, 19.0), (0.2, 19.2), (0.0, 19.5)], (0, 0, 0), GOLD, 8)
    k.finish()


def turmhelm():
    """Großer achteckiger Turmhelm, 10 m breit, 20 m hoch, mit Gauben und Goldspitze"""
    k = Kit("SM_GA_Turmhelm")
    R = 5.0
    octo = [(R * math.cos(math.pi / 8 + i * math.pi / 4), R * math.sin(math.pi / 8 + i * math.pi / 4)) for i in range(8)]
    k.prism([(x * 1.05, y * 1.05) for x, y in octo], 0.0, 0.6, STEIN)
    k.pyramid(octo, 0.6, 20.0, DACH)
    for x, y in octo:                                                                    # goldene Gratrippen wie am Tripo-Helm
        goldrippe(k, (x * 1.01, y * 1.01, 0.6), (0, 0, 19.9), 0.09, 0.9, aussen=(x, y, 1.2))
    for z, s in ((6.0, 0.72), (12.0, 0.42)):                                             # Goldringe
        k.prism([(x * s * 1.01, y * s * 1.01) for x, y in octo], z, z + 0.15, GOLD)
    for i in range(0, 8, 2):                                                             # Gauben
        a = math.pi / 8 + i * math.pi / 4 + math.pi / 8
        c = Vector((math.cos(a) * 3.9, math.sin(a) * 3.9, 3.2))
        k.box(c, (0.6, 1.4, 1.8), STEIN, yaw=a)
        k.box(c + Vector((math.cos(a) * 0.31, math.sin(a) * 0.31, 0)), (0.05, 0.8, 1.2), GLAS, yaw=a)
    k.lathe([(0.0, 19.8), (0.18, 20.0), (0.18, 21.0), (0.35, 21.3), (0.35, 21.6), (0.0, 22.2)], (0, 0, 0), GOLD, 10)
    k.box((0, 0, 22.6), (0.08, 0.08, 1.6), GOLD)
    k.box((0, 0, 22.9), (0.08, 0.9, 0.08), GOLD)
    k.finish()


def dach(name="SM_GA_Dach", broken=False):
    """Satteldach über 4 m Länge (entlang X) und 12 m Spannweite (Y), Traufe bei 0, First 6 m"""
    k = Kit(name)
    rnd = random.Random(3)
    for side in (-1, 1):
        if broken and side == 1:
            # Loch: nur Sparren und ein paar Schieferreste
            for x in (-1.5, 0.0, 1.5):
                k.tube([(x, 6.2 * side, -0.2), (x, 0.0, 6.0)], 0.12, HOLZ)
            k.face([Vector((-2, 6.2, -0.2)), Vector((-0.8, 6.2, -0.2)), Vector((-0.8, 3.5, 2.7)), Vector((-2, 3.0, 3.2))], DACH)
            continue
        a, b = Vector((-2.0, 6.2 * side, -0.2)), Vector((2.0, 6.2 * side, -0.2))
        c, d = Vector((2.0, 0.0, 6.0)), Vector((-2.0, 0.0, 6.0))
        k.face([a, b, c, d] if side < 0 else [b, a, d, c], DACH)
        off = Vector((0, 0, -0.25))
        k.face([b + off, a + off, d + off, c + off] if side < 0 else [a + off, b + off, c + off, d + off], DACH)
    if broken:
        k.box((0, 0, 6.05), (4.0, 0.35, 0.3), DUNKEL)
    else:
        goldrippe(k, (-2.0, 0, 6.12), (2.0, 0, 6.12), 0.1, 0.66, aussen=(0, 0, 1))         # Firstrippe wie am Tripo-Helm
    k.finish()


def giebel():
    """Giebelwand (Stirnseite des Dachs, 12 m breit), mit kleinem Spitzbogenfenster"""
    k = Kit("SM_GA_Giebel")
    hole = lancet(1.2, 1.6, 8, 0.0, 1.6)
    k.slab([(-6.2, 0.0), (6.2, 0.0), (0.0, 6.2)], [hole], -0.45, 0.45, STEIN)
    k.slab(lancet(1.15, 1.6, 8, 0.0, 1.6), [], 0.0, 0.05, GLAS)
    fiale(k, (0, 0, 6.0), 0.6, 2.6)
    k.finish()


def gesims():
    """Zinnenkranz / Brüstung oben auf einer Mauer, 4 m"""
    k = Kit("SM_GA_Gesims")
    k.box((0, 0, 0.2), (4.0, 1.2, 0.4), STEIN)
    for x in (-1.5, -0.5, 0.5, 1.5):
        k.slab(lancet(0.55, 0.5, 6, x, 0.4) if False else [(x - 0.3, 0.4), (x + 0.3, 0.4), (x + 0.3, 1.2), (x, 1.5), (x - 0.3, 1.2)], [], -0.6, -0.35, STEIN)
    k.finish()


def saeule(name="SM_GA_Saeule", h=8.0):
    """Bündelpfeiler mit Kapitell und Basis"""
    k = Kit(name)
    k.lathe([(0.75, 0.0), (0.75, 0.3), (0.6, 0.45), (0.55, 0.5)], (0, 0, 0), STEIN, 12)
    for i in range(4):
        a = i * math.pi / 2 + math.pi / 4
        k.lathe([(0.2, 0.5), (0.2, h - 0.7)], (math.cos(a) * 0.36, math.sin(a) * 0.36, 0), STEIN, 8)
    k.lathe([(0.42, 0.5), (0.42, h - 0.7)], (0, 0, 0), STEIN, 10)
    k.lathe([(0.45, h - 0.7), (0.8, h - 0.2), (0.85, h)], (0, 0, 0), STEIN, 12)
    k.lathe([(0.47, h - 0.75), (0.47, h - 0.65)], (0, 0, 0), GOLD, 12)
    k.finish()


def bogen():
    """Spitzbogen über 4 m (Arkade), Kämpfer 4 m, für Gänge und Kreuzgang; Säulen bei X = ±2"""
    k = Kit("SM_GA_Bogen")
    inner = lancet(3.2, 4.0, 12, 0.0, 0.0)
    outer = [(-2.4, 0.0), (-1.6, 0.0)] + [p for p in inner if p[1] > 0.01 and p[0] > -1.6 + 1e-3 and p[0] < 1.6 - 1e-3]
    top = [(-2.4, 0.0), (-1.6, 0.0), (-1.6, 4.0)]
    arc = [p for p in inner[3:-1]]
    top += arc + [(1.6, 4.0), (1.6, 0.0), (2.4, 0.0), (2.4, 7.4), (-2.4, 7.4)]
    k.slab(top, [], -0.5, 0.5, STEIN)
    k.box((0, -0.55, 7.2), (4.8, 0.2, 0.25), STEIN)
    k.finish()


def treppe():
    """Treppenlauf 4 m breit, 4 m lang (+X hinauf), 2 m Steigung, mit Wangen"""
    k = Kit("SM_GA_Treppe")
    n = 12
    for i in range(n):
        x0 = -2.0 + 4.0 * i / n
        k.box((x0 + 4.0 / n / 2, 0, (i + 1) * 2.0 / n / 2), (4.0 / n, 3.6, (i + 1) * 2.0 / n), STEIN)
    for side in (-1, 1):
        k.slab([(-2.0, 0.0), (2.0, 0.0), (2.0, 3.0), (-2.0, 1.0)], [], side * 1.8 - 0.2, side * 1.8 + 0.2, STEIN) if False else None
        k.face([Vector((-2.0, side * 2.0, 0.0)), Vector((2.0, side * 2.0, 0.0)), Vector((2.0, side * 2.0, 2.9)), Vector((-2.0, side * 2.0, 0.9))], STEIN)
        k.box((0, side * 1.9, 1.2), (4.0, 0.2, 2.4), STEIN, pitch=-math.atan2(2.0, 4.0) * 0.0)
    k.finish()


def bruestung(name="SM_GA_Bruestung"):
    """Balustrade 4 m: Docken, Handlauf, Sockel"""
    k = Kit(name)
    k.box((0, 0, 0.12), (4.0, 0.5, 0.24), STEIN)
    k.box((0, 0, 1.02), (4.0, 0.42, 0.16), STEIN)
    for i in range(10):
        x = -1.8 + i * 0.4
        k.lathe([(0.1, 0.24), (0.15, 0.35), (0.08, 0.55), (0.14, 0.75), (0.08, 0.92), (0.1, 0.94)], (x, 0, 0), STEIN, 8)
    for x in (-2.0, 2.0):
        k.box((x, 0, 0.6), (0.36, 0.52, 1.2), STEIN)
    k.finish()


def bruecke():
    """Brückenfeld 8 m (entlang X), 5 m breit: Gewölbebogen, Fahrbahn, Brüstungen; Fahrbahn oben bei 0"""
    k = Kit("SM_GA_Bruecke")
    arc = lancet(6.0, 0.5, 10, 0.0, -9.0)
    side = [(-4.0, -9.0), (-3.0, -9.0)] + [p for p in arc[3:-1]] + [(3.0, -9.0), (4.0, -9.0), (4.0, 0.0), (-4.0, 0.0)]
    for y0, y1 in ((-2.5, -1.5), (1.5, 2.5)):
        k.slab(side, [], y0, y1, STEIN) if False else None
    # Bogen als dicke Platte quer (Ansicht entlang Y)
    pts = [(x, z) for x, z in side]
    loops = [[Vector((x, z, 0)) for x, z in pts]]
    tris = geometry.tessellate_polygon(loops)
    flat = loops[0]
    for a, b, c in tris:
        for y in (-2.5, 2.5):
            tri = [Vector((flat[i].x, y, flat[i].y)) for i in (a, b, c)]
            n = (tri[1] - tri[0]).cross(tri[2] - tri[0])
            if (n.y > 0) != (y > 0):
                tri.reverse()
            k.face(tri, STEIN)
    for i in range(len(pts)):
        (xa, za), (xb, zb) = pts[i], pts[(i + 1) % len(pts)]
        k.face([Vector((xa, -2.5, za)), Vector((xb, -2.5, zb)), Vector((xb, 2.5, zb)), Vector((xa, 2.5, za))], STEIN)
    for y in (-2.3, 2.3):
        k.box((0, y, 0.55), (8.0, 0.4, 1.1), STEIN)
        k.box((0, y, 1.15), (8.0, 0.55, 0.14), STEIN)
    k.box((0, 0, -0.02), (8.0, 4.2, 0.05), STEIN)
    k.finish()


def brueckenpfeiler():
    k = Kit("SM_GA_Brueckenpfeiler")
    k.prism([(-1.2, -2.6), (1.2, -2.6), (1.2, 2.6), (-1.2, 2.6)], -14.0, 0.0, STEIN)
    for y in (-1, 1):                                                                    # Eisbrecher-Spitzen
        k.prism([(-1.2, 2.6 * y), (1.2, 2.6 * y), (0.0, 4.2 * y)] if y > 0 else [(1.2, -2.6), (-1.2, -2.6), (0.0, -4.2)], -14.0, -6.0, STEIN,
                top_scale=1.0)
        k.pyramid([(-1.2, 2.6 * y), (1.2, 2.6 * y), (0.0, 4.2 * y)] if y > 0 else [(1.2, -2.6), (-1.2, -2.6), (0.0, -4.2)], -6.0, -4.0, STEIN)
    k.finish()


def tor():
    """Portal mit Spitzbogen, Gewände, Flügeltüren aus Holz mit Eisenbändern, Wappenfeld aus Gold; 7 m breit, 9 m hoch"""
    k = Kit("SM_GA_Tor")
    opening = lancet(3.6, 3.2, 12, 0.0, 0.0)
    k.slab([(-3.5, 0.0), (3.5, 0.0), (3.5, 8.6), (0.0, 9.6), (-3.5, 8.6)], [opening], -0.7, 0.7, STEIN)
    for s in (0.25, 0.5, 0.75):                                                          # gestufte Gewände
        ring_o = lancet(3.6 + s * 2.0, 3.2, 12, 0.0, 0.0)
        ring_i = lancet(3.6 + (s - 0.25) * 2.0, 3.2, 12, 0.0, 0.0)
        k.slab(ring_o, [ring_i], -0.7 - s * 0.6, -0.7 - (s - 0.25) * 0.6, STEIN)
    k.slab(lancet(3.55, 3.2, 12, 0.0, 0.0), [], 0.2, 0.42, HOLZ)
    for z in (0.8, 1.9, 3.0):
        k.box((0, 0.1, z), (3.4, 0.08, 0.14), DUNKEL)
    k.box((0, 0.1, 1.6), (0.08, 0.12, 3.2), DUNKEL)
    k.slab(circle(0.0, 6.5, 0.75, 16), [], -1.2, -0.95, GOLD)                          # Wappen der Akademie
    fiale(k, (-3.2, -0.2, 8.6), 0.8, 3.0)
    fiale(k, (3.2, -0.2, 8.6), 0.8, 3.0)
    k.finish()


def laterne():
    """Laterne auf schmiedeeisernem Pfosten, 3,4 m; Glas leuchtet warm"""
    k = Kit("SM_GA_Laterne")
    k.lathe([(0.25, 0.0), (0.25, 0.3), (0.12, 0.4), (0.08, 0.5), (0.06, 2.6)], (0, 0, 0), DUNKEL, 8)
    k.box((0.25, 0, 2.6), (0.6, 0.06, 0.06), DUNKEL)
    c = (0.5, 0.0, 2.25)
    k.lathe([(0.0, 0.0), (0.2, 0.05), (0.2, 0.08)], c, DUNKEL, 6)
    k.lathe([(0.17, 0.08), (0.17, 0.55)], c, GLAS, 6)
    k.lathe([(0.03, 0.12), (0.05, 0.3), (0.0, 0.45)], c, GLUT, 6)
    k.lathe([(0.22, 0.55), (0.0, 0.85)], c, DUNKEL, 6)
    k.finish()


def boden():
    k = Kit("SM_GA_Boden")
    rnd = random.Random(9)
    for i in range(4):
        for j in range(4):
            mat = STEIN if (i + j) % 2 == 0 else DUNKEL
            k.box((-1.5 + i, -1.5 + j, -0.1 + rnd.uniform(-0.015, 0.015)), (0.97, 0.97, 0.2), mat, yaw=rnd.uniform(-0.01, 0.01))
    k.finish()


def truemmer(name, seed):
    k = Kit(name)
    rnd = random.Random(seed)
    for i in range(rnd.randint(5, 8)):
        s = rnd.uniform(0.5, 1.6)
        k.box((rnd.uniform(-1.6, 1.6), rnd.uniform(-1.6, 1.6), s * 0.3), (s * 1.4, s, s * 0.7), STEIN,
              yaw=rnd.uniform(0, 3), pitch=rnd.uniform(-0.4, 0.4), roll=rnd.uniform(-0.3, 0.3))
    saeule_stueck = rnd.random() < 0.6
    if saeule_stueck:
        k.box((0.3, 0.2, 0.45), (2.4, 0.9, 0.9), STEIN, yaw=rnd.uniform(0, 3))
    k.finish()


def wand_fenster_bruch():
    """Fensterwand mit abgebrochener Ecke (Boris 04.12.: abgebrochene Wandteile): Oberkante links gezackt bis 5 m herab,
    das Fenster selbst bleibt, das Maßwerk ist halb ausgebrochen, Brocken davor"""
    k = Kit("SM_GA_Wand_Fenster_Bruch")
    rnd = random.Random(17)
    w_win, spring, z_win = 1.7, 3.4, 1.4
    hole = lancet(w_win, spring, 10, 0.0, z_win)
    top = [(-2.0, 0.0), (2.0, 0.0), (2.0, 8.0), (1.2, 8.0)]
    x = 1.2
    while x > -2.0:
        x -= rnd.uniform(0.25, 0.6)
        xx = max(x, -2.0)
        floor = 6.6 if abs(xx) < 1.15 else 4.6
        top.append((xx, max(floor, rnd.uniform(floor, 7.9) - (1.4 if xx < -1.2 else 0.0))))
    top.append((-2.0, 4.8))
    k.slab(top, [hole], -0.45, 0.45, STEIN)
    k.box((0, -0.57, 0.35), (4.0, 0.3, 0.7), STEIN)
    k.slab(lancet(w_win + 0.5, spring, 10, 0.0, z_win - 0.15), [hole], -0.62, -0.45, STEIN)
    k.box((0, -0.62, z_win - 0.12), (w_win + 0.7, 0.35, 0.24), STEIN)
    # halbes Maßwerk: rechte Lanzette steht noch, links nur Stümpfe, Glas nur noch in Scherben rechts
    k.slab(lancet(w_win * 0.48, spring * 0.96, 8, w_win * 0.25, z_win), [lancet(w_win * 0.38, spring * 0.92, 8, w_win * 0.25, z_win + 0.05)],
           -0.09, 0.01, STEIN)
    k.slab(lancet(w_win * 0.44, spring * 0.92, 8, w_win * 0.25, z_win + 0.05), [], 0.02, 0.05, GLAS)
    k.box((0, 0, z_win + 0.9), (0.14, 0.4, 1.8), STEIN, roll=0.05)
    for i in range(9):
        sz = rnd.uniform(0.25, 0.8)
        k.box((rnd.uniform(-2.2, 0.8), rnd.uniform(-2.0, -0.7), sz * 0.3), (sz * 1.3, sz, sz * 0.6), STEIN,
              yaw=rnd.uniform(0, 3), pitch=rnd.uniform(-0.4, 0.4), roll=rnd.uniform(-0.3, 0.3))
    k.finish()


def boden_bruch():
    """4 x 4 m Boden mit gesprungenen, gekippten und fehlenden Platten und Schutt in den Löchern"""
    k = Kit("SM_GA_Boden_Bruch")
    rnd = random.Random(23)
    for i in range(4):
        for j in range(4):
            mat = STEIN if (i + j) % 2 == 0 else DUNKEL
            cx, cy = -1.5 + i, -1.5 + j
            roll = rnd.random()
            if roll < 0.12:                                        # fehlt: Loch mit Schutt
                k.box((cx, cy, -0.25), (0.97, 0.97, 0.1), DUNKEL)
                for _ in range(3):
                    sz = rnd.uniform(0.15, 0.35)
                    k.box((cx + rnd.uniform(-0.3, 0.3), cy + rnd.uniform(-0.3, 0.3), -0.18), (sz, sz * 0.8, sz * 0.5), STEIN,
                          yaw=rnd.uniform(0, 3), pitch=rnd.uniform(-0.5, 0.5))
            elif roll < 0.35:                                      # gesprungen: zwei Hälften, eine abgesackt
                cut = rnd.uniform(-0.25, 0.25)
                k.box((cx - 0.245 + cut / 2, cy, -0.1), (0.475 + cut, 0.97, 0.2), mat, yaw=rnd.uniform(-0.02, 0.02))
                k.box((cx + 0.245 + cut / 2, cy, -0.14), (0.475 - cut, 0.97, 0.2), mat, pitch=rnd.uniform(-0.08, 0.08),
                      roll=rnd.uniform(-0.05, 0.05))
            elif roll < 0.5:                                       # gekippt
                k.box((cx, cy, -0.08), (0.97, 0.97, 0.2), mat, pitch=rnd.uniform(-0.07, 0.07), roll=rnd.uniform(-0.07, 0.07))
            else:
                k.box((cx, cy, -0.1 + rnd.uniform(-0.015, 0.015)), (0.97, 0.97, 0.2), mat, yaw=rnd.uniform(-0.01, 0.01))
    k.finish()


# ---------------------------------------------------------------- innen

def regal(name="SM_GA_Regal", books=True):
    """Hohes Bücherregal 3,6 m breit, 4,5 m hoch, 0,7 m tief, Rücken zur Wand (+Y)"""
    k = Kit(name)
    rnd = random.Random(11 if books else 12)
    k.box((0, 0.3, 2.25), (3.6, 0.1, 4.5), HOLZ)
    for x in (-1.8, 0.0, 1.8):
        k.box((x, 0.0, 2.25), (0.12, 0.7, 4.5), HOLZ)
    for z in (0.1, 1.0, 1.9, 2.8, 3.7):
        k.box((0, 0.0, z), (3.6, 0.7, 0.08), HOLZ)
    k.box((0, -0.05, 4.55), (3.9, 0.85, 0.2), HOLZ)
    k.box((0, -0.36, 4.42), (3.7, 0.02, 0.05), GOLD)
    if books:
        for z in (0.14, 1.04, 1.94, 2.84):
            x = -1.72
            while x < 1.7:
                if abs(x) < 0.08:
                    x += 0.1
                    continue
                if rnd.random() < 0.12:                                                  # Lücke, umgefallenes Buch
                    k.box((x + 0.2, -0.05, z + 0.06), (0.4, 0.5, 0.1), STOFF, yaw=0.1)
                    x += 0.45
                    continue
                w = rnd.uniform(0.05, 0.12)
                h = rnd.uniform(0.55, 0.8)
                k.box((x + w / 2, -0.05, z + h / 2), (w, rnd.uniform(0.4, 0.55), h), STOFF if rnd.random() < 0.7 else HOLZ,
                      roll=0.0, pitch=0.0, yaw=0.0)
                x += w + 0.008
    k.finish()


def kanzel():
    """Kanzel: achteckiger Korb auf einer Säule, Treppchen, Schalldeckel; 4,5 m"""
    k = Kit("SM_GA_Kanzel")
    octo = [(0.9 * math.cos(math.pi / 8 + i * math.pi / 4), 0.9 * math.sin(math.pi / 8 + i * math.pi / 4)) for i in range(8)]
    k.lathe([(0.3, 0.0), (0.22, 0.3), (0.22, 1.6), (0.9, 2.0)], (0, 0, 0), STEIN, 8)
    k.prism(octo, 2.0, 3.2, HOLZ)
    k.prism([(x * 1.06, y * 1.06) for x, y in octo], 3.2, 3.3, GOLD)
    k.box((0.0, -0.92, 3.4), (0.8, 0.5, 0.08), HOLZ, pitch=0.3)                         # Pult
    for i in range(6):
        k.box((1.2 + i * 0.35, 0.0, 0.17 + i * 0.33), (0.35, 0.9, 0.34 + i * 0.66 * 0.5), STEIN)
    k.pyramid([(x * 1.3, y * 1.3) for x, y in octo], 4.8, 5.6, HOLZ)
    k.box((0, 0.95, 4.2), (0.2, 0.15, 1.4), HOLZ)
    k.finish()


def lesepult():
    k = Kit("SM_GA_Lesepult")
    k.lathe([(0.35, 0.0), (0.3, 0.06), (0.06, 0.12), (0.06, 1.0), (0.12, 1.05)], (0, 0, 0), HOLZ, 8)
    k.box((0, 0, 1.12), (0.7, 0.5, 0.06), HOLZ, roll=0.45)
    k.box((0, -0.02, 1.16), (0.55, 0.38, 0.05), STOFF, roll=0.45)                       # aufgeschlagenes Buch
    k.box((0, -0.02, 1.19), (0.5, 0.34, 0.02), GOLD, roll=0.45)
    k.finish()


def teppich(name="SM_GA_Teppich", length=4.0, width=2.6):
    """Zerschlissener Teppich (sturmblau mit Goldborte): flach, Ränder ausgefranst, Mitte leicht gewellt"""
    k = Kit(name)
    rnd = random.Random(len(name))
    nx, ny = int(length / 0.25), int(width / 0.25)
    grid = []
    for i in range(nx + 1):
        row = []
        for j in range(ny + 1):
            x = -length / 2 + length * i / nx
            y = -width / 2 + width * j / ny
            z = 0.015 + 0.02 * noise.noise(Vector((x * 0.8, y * 0.8, 1.3)))
            row.append(Vector((x, y, z)))
        grid.append(row)
    for i in range(nx):
        for j in range(ny):
            edge = i == 0 or j == 0 or i == nx - 1 or j == ny - 1
            if edge and rnd.random() < 0.35:
                continue                                                                 # ausgefranst
            border = i <= 1 or j <= 1 or i >= nx - 2 or j >= ny - 2
            k.face([grid[i][j], grid[i + 1][j], grid[i + 1][j + 1], grid[i][j + 1]], GOLD if border and not edge else STOFF)
    k.finish()


def kerzenstaender():
    """Hoher Kerzenständer (Eisen) mit fünf Kerzen, 2 m"""
    k = Kit("SM_GA_Kerzenstaender")
    k.lathe([(0.35, 0.0), (0.3, 0.05), (0.05, 0.15), (0.04, 1.6), (0.08, 1.65)], (0, 0, 0), DUNKEL, 8)
    for i in range(5):
        a = i * 2 * math.pi / 5
        p = Vector((math.cos(a) * 0.35, math.sin(a) * 0.35, 1.7)) if i else Vector((0, 0, 1.85))
        if i:
            k.tube([(0, 0, 1.62), (p.x, p.y, 1.66)], 0.02, DUNKEL)
        k.lathe([(0.07, 0.0), (0.07, 0.03)], p, DUNKEL, 8)
        h = 0.18 + 0.1 * (i % 2)
        k.lathe([(0.03, 0.03), (0.03, h)], p, STOFF, 6)                                  # Wachs (Stoff-Slot = cremeweiß)
        k.lathe([(0.0, h), (0.012, h + 0.02), (0.0, h + 0.07)], p, GLUT, 5)
    k.finish()


def kronleuchter():
    """Radleuchter, hängt 3 m vom Ursprung nach unten, 3 m Durchmesser"""
    k = Kit("SM_GA_Kronleuchter")
    k.box((0, 0, -1.5), (0.04, 0.04, 3.0), DUNKEL)
    k.lathe([(1.5, -3.0), (1.55, -2.95), (1.5, -2.9), (1.45, -2.95)], (0, 0, 0), DUNKEL, 24)
    for i in range(4):
        a = i * math.pi / 2
        k.tube([(0, 0, -0.2), (math.cos(a) * 1.5, math.sin(a) * 1.5, -2.95)], 0.015, DUNKEL)
    for i in range(12):
        a = i * 2 * math.pi / 12
        p = Vector((math.cos(a) * 1.5, math.sin(a) * 1.5, -2.9))
        k.lathe([(0.03, 0.0), (0.03, 0.16)], p, STOFF, 6)
        k.lathe([(0.0, 0.16), (0.012, 0.18), (0.0, 0.24)], p, GLUT, 5)
    k.finish()


def wendeltreppe():
    """Wendeltreppe um eine Spindel, 4 m Durchmesser, 8 m hoch (eine Etage), mit Geländer"""
    k = Kit("SM_GA_Wendeltreppe")
    k.lathe([(0.35, 0.0), (0.35, 8.2)], (0, 0, 0), STEIN, 10)
    n = 32
    for i in range(n):
        a = i * 2 * math.pi / 22
        z = 8.0 * (i + 1) / n
        mid = Vector((math.cos(a + 0.14) * 1.15, math.sin(a + 0.14) * 1.15, z - 0.12))
        k.box(mid, (1.7, 0.55, 0.24), STEIN, yaw=a + 0.14)
        p = Vector((math.cos(a) * 1.95, math.sin(a) * 1.95, z))
        k.box(p + Vector((0, 0, 0.5)), (0.05, 0.05, 1.0), DUNKEL)
        a2 = (i + 1) * 2 * math.pi / 22
        q = Vector((math.cos(a2) * 1.95, math.sin(a2) * 1.95, 8.0 * (i + 2) / n))
        if i < n - 1:
            k.tube([p + Vector((0, 0, 1.0)), q + Vector((0, 0, 1.0))], 0.035, GOLD)
    k.finish()


def galerie():
    """Galerieboden 4x4 m auf 5 m Höhe (Ursprung unten, Konsolen an der Wand +Y), Brüstung vorne (-Y)"""
    k = Kit("SM_GA_Galerie")
    k.box((0, 0, 5.0), (4.0, 4.0, 0.3), HOLZ)
    k.box((0, -2.0, 4.85), (4.0, 0.25, 0.4), STEIN)
    for x in (-1.5, 0.5):
        k.box((x, 1.6, 4.3), (0.35, 0.8, 1.1), STEIN, roll=0.0)
    for i in range(9):
        x = -1.8 + i * 0.45
        k.lathe([(0.06, 5.15), (0.09, 5.3), (0.05, 5.7), (0.08, 6.0)], (x, -1.9, 0), DUNKEL, 6)
    k.box((0, -1.9, 6.05), (4.0, 0.14, 0.08), GOLD)
    k.finish()


def buecherstapel():
    k = Kit("SM_GA_Buecherstapel")
    rnd = random.Random(5)
    z = 0.0
    for i in range(rnd.randint(4, 7)):
        h = rnd.uniform(0.05, 0.11)
        k.box((rnd.uniform(-0.04, 0.04), rnd.uniform(-0.04, 0.04), z + h / 2), (rnd.uniform(0.3, 0.42), rnd.uniform(0.22, 0.3), h), STOFF,
              yaw=rnd.uniform(-0.4, 0.4))
        z += h
    k.box((0.45, 0.1, 0.04), (0.4, 0.3, 0.08), STOFF, yaw=0.7)
    k.box((0.45, 0.1, 0.085), (0.36, 0.26, 0.01), GOLD, yaw=0.7)
    k.finish()


def banner():
    """Zerrissenes Banner (sturmblau, Goldsaum) an einer Stange, 1,6 x 4 m, hängt nach unten"""
    k = Kit("SM_GA_Banner")
    k.box((0, 0, 0), (1.9, 0.08, 0.08), DUNKEL)
    rnd = random.Random(21)
    cols = 8
    prev = None
    for j in range(13):
        z = -0.1 - j * 0.3
        row = []
        for i in range(cols + 1):
            x = -0.8 + 1.6 * i / cols
            y = 0.04 * math.sin(i * 1.3 + j * 0.7)
            row.append(Vector((x, y, z)))
        if prev:
            for i in range(cols):
                if j > 9 and rnd.random() < 0.5:
                    continue
                k.face([prev[i], prev[i + 1], row[i + 1], row[i]], GOLD if i == 0 or i == cols - 1 else STOFF)
        prev = row
    k.finish()


def orden_klammer():
    """Eiserne Klammer des Ordens über eine Mauerkante, mit Wachssiegel; 1,2 m"""
    k = Kit("SM_GA_Orden_Klammer")
    k.box((0, -0.55, 0.0), (0.25, 0.12, 1.2), DUNKEL)
    k.box((0, 0.0, 0.62), (0.25, 1.2, 0.12), DUNKEL)
    k.box((0, 0.55, 0.0), (0.25, 0.12, 1.2), DUNKEL)
    for z in (-0.4, 0.4):
        k.lathe([(0.0, 0.0), (0.06, 0.01), (0.06, 0.05), (0.0, 0.06)], (0, -0.62, z), DUNKEL, 6)
    k.lathe([(0.16, 0.0), (0.2, 0.02), (0.18, 0.07), (0.0, 0.08)], (0, -0.63, 0.1), GLUT, 10)  # rotes Wachssiegel (Glut-Slot dunkelrot)
    k.finish()


# ---------------------------------------------------------------- Burgtürme (04.12. abends)
# Boris' Partnerin: "nicht wie ein Kirchenturm bzw. Kirchengebäude, sondern mehr wie eine Akademie mit mehreren Türmen" -
# Moodboard "Akademie": eine Gruppe verschieden hoher Rund- und Ecktürme mit schlanken, spitzen Schieferhelmen, Wehrgänge mit
# Pechnasen, der Hauptturm nicht in der Mitte. Dafür stapelbare Rundturm-Geschosse (8 m), ein Kranz mit Pechnasen und Zinnen,
# ein spitzer Kegelhelm mit Goldgraten wie am Tripo-Turmhelm, ein Wehrgang für die eckigen Türme und ein Rundturm-Stumpf.

RT = 3.2           # Radius der Rundtürme (6,4 m Durchmesser)


def _ring(r, n=16, phase=0.0):
    """Vieleck um die Mitte; eine Seite zeigt genau nach -Y (vorn)"""
    return [(r * math.cos(-math.pi / 2 + math.pi / n + phase + i * 2 * math.pi / n), r * math.sin(-math.pi / 2 + math.pi / n + phase + i * 2 * math.pi / n))
            for i in range(n)]


def _drehen(k, n0, winkel):
    """alle seit n0 angelegten Punkte um Z drehen (die Formen werden vorn gebaut und dann an ihren Platz gedreht)"""
    k.bm.verts.ensure_lookup_table()
    rot = Matrix.Rotation(winkel, 3, "Z")
    for v in k.bm.verts[n0:]:
        v.co = rot @ v.co


def _rundfenster(k, winkel, z0, w, spring, r=RT):
    """Spitzbogenfenster auf der Rundung: tiefe Steinlaibung, Bleiglas, Mittelpfosten, Sohlbank, Spitzhaube"""
    n0 = len(k.bm.verts)
    yf = -r * math.cos(math.pi / 16)
    k.slab(lancet(w + 0.42, spring, 10, 0.0, z0 - 0.14), [lancet(w, spring, 10, 0.0, z0)], yf - 0.24, yf + 0.05, STEIN)
    k.slab(lancet(w, spring, 10, 0.0, z0), [], yf - 0.06, yf - 0.03, GLAS)
    k.box((0.0, yf - 0.12, z0 + spring * 0.55), (0.09, 0.1, spring * 1.1), STEIN)                 # Mittelpfosten
    k.box((0.0, yf - 0.3, z0 - 0.12), (w + 0.6, 0.32, 0.2), STEIN)                               # Sohlbank
    apex = max(p[1] for p in lancet(w + 0.42, spring, 10, 0.0, z0 - 0.14))
    spitzhaube(k, w + 0.42, apex, z0 + spring, yf - 0.3, d=0.18)
    _drehen(k, n0, winkel)


def rundturm(name="SM_GA_Rundturm", fuss=False):
    """Rundturm-Geschoss, 8 m hoch, Ø 6,4 m, zwei Fenster und Schießscharten in verschiedener Höhe; stapelbar, beim Stapeln
    verdreht stellen, dann sitzen die Fenster nie übereinander"""
    k = Kit(name)
    k.prism(_ring(RT), 0.0, 8.0, STEIN, cap_bottom=False)
    k.prism(_ring(RT * 1.05), 7.55, 7.9, STEIN)                                                  # Gurtgesims
    k.prism(_ring(RT * 1.055), 7.52, 7.56, GOLD)                                                 # alte Goldlinie
    if fuss:                                                                                      # Anlauf: der Turm wächst aus dem Fels
        k.prism(_ring(RT * 1.28), 0.0, 3.2, STEIN, top_scale=0.8)
        k.prism(_ring(RT * 1.02), 3.2, 3.5, STEIN)
    _rundfenster(k, 0.0, 4.2 if fuss else 2.0, 0.8, 1.9)
    _rundfenster(k, math.radians(157.5), 4.6, 0.62, 1.2)
    for a in (67.5, 247.5):                                                                       # Schießscharten
        n0 = len(k.bm.verts)
        yf = -RT * math.cos(math.pi / 16)
        k.box((0, yf - 0.06, 3.2), (0.42, 0.2, 1.5), STEIN)
        k.box((0, yf - 0.17, 3.2), (0.1, 0.04, 1.1), GLAS)
        _drehen(k, n0, math.radians(a))
    k.finish()


def rundturm_kranz(name="SM_GA_Rundturm_Kranz", bruch=False):
    """Kranz oben auf dem Rundturm: Pechnasen (gestufte Konsolen), vorkragende Brüstung, Zinnen; 2,9 m hoch.
    bruch: ein Stück Brüstung samt Konsolen abgestürzt, einzelne Zinnen abgebrochen, Schutt auf dem Wehrgang"""
    k = Kit(name)
    rnd = random.Random(19)
    luecke = (5, 6, 7) if bruch else ()
    R2 = RT + 0.7
    n = 16
    seite = 2 * R2 * math.sin(math.pi / n) + 0.06
    for i in range(n):
        a = -math.pi / 2 + i * 2 * math.pi / n
        c, s = math.cos(a), math.sin(a)
        for rr, zz, tief, hh in ((RT + 0.12, 0.25, 0.3, 0.5), (RT + 0.32, 0.6, 0.55, 0.3)):     # Konsole, zwei Stufen
            if i == 6 and rr > RT + 0.2:
                continue
            k.box((c * rr, s * rr, zz), (tief, 0.34, hh), STEIN, yaw=a)
        if i in luecke:                                                                          # abgestürzt: nur ein Stumpf
            if i != 6:
                k.box((c * (R2 - 0.2), s * (R2 - 0.2), 1.0 + 0.15 * rnd.random()), (0.42, seite * 0.7, 0.3 + 0.3 * rnd.random()), STEIN,
                      yaw=a + rnd.uniform(-0.15, 0.15), pitch=rnd.uniform(-0.2, 0.2))
            continue
        k.box((c * (R2 - 0.2), s * (R2 - 0.2), 1.45), (0.42, seite, 1.1), STEIN, yaw=a)        # Brüstung
        if i % 2 == 0:
            if bruch and i in (2, 12):                                                           # abgebrochene Zinne
                k.box((c * (R2 - 0.2), s * (R2 - 0.2), 2.12), (0.42, seite * 0.6, 0.3), STEIN, yaw=a + 0.2, pitch=0.25)
            else:
                k.box((c * (R2 - 0.2), s * (R2 - 0.2), 2.4), (0.42, seite * 0.92, 0.85), STEIN, yaw=a)  # Zinne
        k.box((c * (R2 - 0.18), s * (R2 - 0.18), 0.94), (0.5, seite, 0.12), STEIN, yaw=a)      # Gesims unter der Brüstung
    k.prism(_ring(R2 - 0.3), 0.75, 0.9, STEIN)                                                   # Wehrgang
    if bruch:                                                                                    # Schutt auf dem Wehrgang
        for _ in range(9):
            a = rnd.uniform(-0.3, 1.6)
            r = rnd.uniform(1.0, R2 - 0.6)
            g = rnd.uniform(0.2, 0.5)
            k.box((math.cos(a) * r, math.sin(a) * r, 0.9 + g * 0.3), (g, g * 0.8, g * 0.6), STEIN, yaw=rnd.uniform(0, 3), pitch=rnd.uniform(-0.4, 0.4))
    k.finish()


def kegelhelm(name="SM_GA_Kegelhelm", bruch=False):
    """Spitzer Schieferhelm für die Rundtürme, 14 m hoch, unten ausgestellt, Goldgrate wie am Tripo-Turmhelm, zwei Gauben.
    bruch: Sturmloch in der Schieferhaut (Sparren sichtbar, innen dunkel), Spitze schief"""
    k = Kit(name)
    R, H = RT + 0.2, 14.0
    prof = [(R * 1.06, 0.0), (R * 0.93, 0.55), (R * 0.8, 1.6), (R * 0.56, 5.0), (R * 0.3, 9.0), (R * 0.06, 13.2), (0.0, H)]
    if bruch:
        prof = [(R * 1.06, 0.0), (R * 0.93, 0.55), (R * 0.8, 1.6), (R * 0.68, 3.2), (R * 0.56, 5.0), (R * 0.43, 7.0), (R * 0.3, 9.0),
                (R * 0.06, 13.2), (0.0, H)]
    k.lathe(prof, (0, 0, 0), DACH, 16)
    loch = lambda a, z: bruch and -0.15 < a < 1.0 and 1.7 < z < 8.6
    if bruch:
        weg = [f for f in k.bm.faces if f.material_index == DACH and loch(math.atan2(f.calc_center_median().y, f.calc_center_median().x),
                                                                                f.calc_center_median().z)]
        bmesh.ops.delete(k.bm, geom=weg, context="FACES")
        k.lathe([(r * 0.93, z) for r, z in prof[:-1]] + [(0.0, H - 0.6)], (0, 0, 0), DUNKEL, 16)   # dunkles Inneres
        for a in (0.1, 0.45, 0.8):                                                               # Sparren im Loch
            k.tube([(math.cos(a) * R * 0.8, math.sin(a) * R * 0.8, 1.6), (math.cos(a) * R * 0.3, math.sin(a) * R * 0.3, 9.0)], 0.09, HOLZ, 6)
        for z in (3.2, 5.0, 7.0):
            r = R * {3.2: 0.68, 5.0: 0.56, 7.0: 0.43}[z]
            k.tube([(math.cos(-0.1) * r, math.sin(-0.1) * r, z), (math.cos(0.95) * r, math.sin(0.95) * r, z)], 0.06, HOLZ, 6)
    k.face([Vector((math.cos(2 * math.pi * s / 16) * R * 1.06, math.sin(2 * math.pi * s / 16) * R * 1.06, 0.0)) for s in reversed(range(16))], DACH)
    for i in range(0, 16, 2):
        a = 2 * math.pi * i / 16
        if bruch and -0.15 < a < 1.0:
            continue
        c, s = math.cos(a), math.sin(a)
        pts = [Vector((c * r * 1.015, s * r * 1.015, z)) for r, z in prof[1:-1]] + [Vector((0, 0, H - 0.1))]
        for p, q in zip(pts, pts[1:]):
            goldrippe(k, p, q, 0.05, 0.6, aussen=(c, s, 0.4))
    for z in (1.6, 5.0) if not bruch else (1.6,):                                                 # Goldringe
        r = R * (0.8 if z < 2 else 0.56) * 1.01
        k.prism([(r * math.cos(2 * math.pi * s / 16), r * math.sin(2 * math.pi * s / 16)) for s in range(16)], z - 0.06, z + 0.06, GOLD)
    for winkel in (0.0, math.pi):                                                                  # Gauben mit spitzem Dach
        n0 = len(k.bm.verts)
        y = -R * 0.72
        k.box((0, y, 2.6), (0.9, 1.0, 1.4), STEIN)
        k.slab(lancet(0.5, 0.6, 6, 0.0, 2.1), [], y - 0.52, y - 0.48, GLAS)
        k.face([Vector((-0.5, y - 0.5, 3.3)), Vector((0.5, y - 0.5, 3.3)), Vector((0.0, y - 0.5, 4.0))], DACH)
        k.face([Vector((-0.5, y - 0.5, 3.3)), Vector((0.0, y - 0.5, 4.0)), Vector((0.0, y + 0.6, 3.6)), Vector((-0.5, y + 0.6, 3.0))], DACH)
        k.face([Vector((0.5, y - 0.5, 3.3)), Vector((0.5, y + 0.6, 3.0)), Vector((0.0, y + 0.6, 3.6)), Vector((0.0, y - 0.5, 4.0))], DACH)
        _drehen(k, n0, winkel)
    k.lathe([(0.0, H - 0.2), (0.12, H), (0.12, H + 0.6), (0.26, H + 0.85), (0.26, H + 1.1), (0.0, H + 1.5)], (0, 0, 0), GOLD, 10)
    if bruch:                                                                                    # Spitze vom Sturm geknickt
        k.box((0.25, 0, H + 1.9), (0.07, 0.07, 1.4), GOLD, pitch=0.5)
    else:
        k.box((0, 0, H + 2.1), (0.07, 0.07, 1.4), GOLD)
        k.lathe([(0.0, -0.18), (0.16, 0.0), (0.0, 0.18)], (0, 0, H + 2.85), GOLD, 8)               # Stern / Kugel der Akademie
    k.finish()


def maschikuli(name="SM_GA_Maschikuli", bruch=False):
    """Wehrgang für die eckigen Türme, 4 m: Pechnasen unter einer vorkragenden Zinnenbrüstung; sitzt oben auf der Wand
    (z = 0 auf der Mauerkrone), Außenseite -Y. bruch: Brüstung zur Hälfte abgestürzt, eine Konsole fehlt, Schutt"""
    k = Kit(name)
    rnd = random.Random(23)
    for x in (-1.6, -0.8, 0.0, 0.8, 1.6):
        if bruch and x > 0.5:
            continue
        k.box((x, -0.6, -0.45), (0.36, 0.3, 0.6), STEIN)
        k.box((x, -0.82, 0.0), (0.36, 0.62, 0.34), STEIN)
    if bruch:
        k.box((-1.0, -0.95, 0.75), (2.02, 0.42, 1.2), STEIN)
        x = 0.0
        while x < 2.0:                                                                           # gezackte Bruchkante
            w = rnd.uniform(0.25, 0.5)
            k.box((x + w / 2, -0.95, 0.15 + rnd.uniform(0.1, 0.9) * (1 - x / 2.4) / 2), (w, 0.42, rnd.uniform(0.2, 1.0) * (1 - x / 2.4)), STEIN,
                  pitch=rnd.uniform(-0.15, 0.15))
            x += w
        k.box((-1.0, -0.97, 0.2), (2.02, 0.5, 0.12), STEIN)
        k.box((-1.0, -1.2, 1.1), (2.02, 0.02, 0.05), GOLD)
        k.box((-1.25, -0.95, 1.75), (1.1, 0.42, 0.85), STEIN)
        for _ in range(6):
            g = rnd.uniform(0.2, 0.45)
            k.box((rnd.uniform(-1.6, 1.8), rnd.uniform(-0.6, 0.3), 0.22 + g * 0.3), (g, g * 0.8, g * 0.6), STEIN, yaw=rnd.uniform(0, 3),
                  pitch=rnd.uniform(-0.4, 0.4))
    else:
        k.box((0, -0.95, 0.75), (4.02, 0.42, 1.2), STEIN)                                         # Brüstung
        k.box((0, -0.97, 0.2), (4.02, 0.5, 0.12), STEIN)
        k.box((0, -1.2, 1.1), (4.02, 0.02, 0.05), GOLD)
        for x in (-1.25, 1.25):                                                                  # Zinnen
            k.box((x, -0.95, 1.75), (1.1, 0.42, 0.85), STEIN)
    k.box((0, -0.3, 0.1), (4.02, 1.6, 0.25), STEIN)                                              # Wehrgang
    k.finish()


def rundturm_stumpf():
    """eingestürzter Rundturm: hohle Mauer aus 16 Stücken mit gezackter Oberkante, innen dunkel"""
    k = Kit("SM_GA_Rundturm_Stumpf")
    rnd = random.Random(31)
    n = 16
    seite = 2 * RT * math.sin(math.pi / n) + 0.1
    for i in range(n):
        a = -math.pi / 2 + i * 2 * math.pi / n
        hoehe = max(1.0, 9.0 - abs(math.sin(a * 0.5 + 0.6)) * 7.0 + rnd.uniform(-1.2, 1.2))
        k.box((math.cos(a) * (RT - 0.4), math.sin(a) * (RT - 0.4), hoehe / 2), (0.8, seite, hoehe), STEIN, yaw=a)
        for _ in range(2):                                                                        # lose Steine oben
            s = rnd.uniform(0.25, 0.5)
            k.box((math.cos(a) * (RT - 0.4), math.sin(a) * (RT - 0.4), hoehe + s * 0.3), (s, s * 1.2, s * 0.7), STEIN,
                  yaw=a + rnd.uniform(-0.4, 0.4), pitch=rnd.uniform(-0.3, 0.3))
    k.prism(_ring(RT * 1.25), 0.0, 2.2, STEIN, top_scale=0.84)
    _rundfenster(k, 0.0, 3.0, 0.8, 1.9, r=RT - 0.1)
    for i in range(8):                                                                           # Schutt um den Fuß
        s = rnd.uniform(0.5, 1.1)
        a = rnd.uniform(0, 2 * math.pi)
        r = rnd.uniform(RT + 0.6, RT + 2.6)
        k.box((math.cos(a) * r, math.sin(a) * r, s * 0.3), (s, s * 0.8, s * 0.6), STEIN, yaw=rnd.uniform(0, 3), pitch=rnd.uniform(-0.3, 0.3))
    k.finish()


def erker():
    """Erkertürmchen, das aus einem Turm herauswächst (Boris 04.12.: "verzweige auch einzelne Türme"): steinerne Kragkonsole
    als umgekehrter Kegel, runder Schaft mit Schlitzfenstern, spitzer Schieferhelm mit Goldspitze. Ursprung an der Turmwand,
    das Türmchen steht nach -Y hinaus; 4,5 m Schaft über dem Ursprung, Konsole 2,6 m darunter"""
    k = Kit("SM_GA_Erker")
    c = (0.0, -1.15, 0.0)
    r = 1.2
    k.lathe([(0.0, -2.6), (0.35, -2.2), (0.8, -1.2), (r * 1.08, -0.2), (r * 1.08, 0.0)], c, STEIN, 12)
    k.lathe([(r * 1.08, 0.0), (r, 0.0), (r, 4.5), (r * 1.1, 4.5), (r * 1.1, 4.8), (0.0, 4.8)], c, STEIN, 12)
    k.box((0.0, -0.1, 1.8), (1.6, 1.4, 4.2), STEIN)                                               # Anschluss an die Turmwand
    for a in (0.0, 60.0, -60.0):                                                                  # Schlitzfenster
        n0 = len(k.bm.verts)
        k.box((0.0, -r - 0.01, 2.6), (0.14, 0.06, 0.95), GLAS)
        _drehen(k, n0, math.radians(a))
        k.bm.verts.ensure_lookup_table()
        for v in k.bm.verts[n0:]:
            v.co.y += c[1]
    k.prism([(r * 1.04 * math.cos(2 * math.pi * i / 12), c[1] + r * 1.04 * math.sin(2 * math.pi * i / 12)) for i in range(12)], 4.25, 4.33, GOLD)
    k.lathe([(r * 1.2, 4.8), (r * 0.95, 5.3), (r * 0.45, 7.2), (0.05, 9.2), (0.0, 9.3)], c, DACH, 12)
    for i in range(0, 12, 3):
        a = 2 * math.pi * i / 12
        goldrippe(k, (c[0] + math.cos(a) * r * 1.17, c[1] + math.sin(a) * r * 1.17, 4.85), (c[0], c[1], 9.2), 0.035, 0.5,
                  aussen=(math.cos(a), math.sin(a), 0.4))
    k.lathe([(0.0, 9.2), (0.07, 9.3), (0.07, 9.7), (0.15, 9.85), (0.0, 10.1)], c, GOLD, 8)
    k.finish()


def steg():
    """Schmale Brücke zwischen zwei Türmen, 8 m lang (X, beim Setzen auf die Spannweite gestreckt), 2,6 m breit: Gehweg oben
    bei 0, Brüstung mit kleinen Zinnen, darunter ein flacher Bogen mit Rippen"""
    k = Kit("SM_GA_Steg")
    unten = [(x / 10.0, -0.5 - 1.6 * (x / 40.0) ** 2) for x in range(36, -37, -4)]
    k.slab([(-4.0, 0.0), (4.0, 0.0), (4.0, -2.1)] + unten + [(-4.0, -2.1)], [], -1.1, 1.1, STEIN)
    for y in (-1.15, 1.15):
        k.box((0, y, 0.5), (8.0, 0.32, 1.0), STEIN)
        for x in (-3.0, -1.0, 1.0, 3.0):
            k.box((x, y, 1.2), (0.7, 0.34, 0.45), STEIN)
        k.box((0, y * 1.07, -0.12), (8.0, 0.08, 0.06), GOLD)
    for x in (-3.0, -1.0, 1.0, 3.0):                                                              # Gurtrippen unter dem Bogen
        z = -0.5 - 1.6 * (x / 4.0) ** 2
        k.box((x, 0, z - 0.08), (0.3, 2.3, 0.2), STEIN)
    k.finish()


VERFALL["SM_GA_Steg"] = (1.0, 0.8, False)
NEU_2 = [erker, steg]
# Verfall (04.12. abends, Boris: "mit einigen Details, abgebröckelten Teilen verbessern")
VERFALL.update({"SM_GA_Rundturm": (2.2, 2.6, False), "SM_GA_Rundturm_Fuss": (2.4, 2.8, False), "SM_GA_Maschikuli": (1.6, 1.2, False),
                "SM_GA_Maschikuli_Bruch": (2.0, 1.4, False), "SM_GA_Steg": (1.6, 1.2, False)})
NEU_3 = [lambda: rundturm_kranz("SM_GA_Rundturm_Kranz_Bruch", True), lambda: kegelhelm("SM_GA_Kegelhelm_Bruch", True),
         lambda: maschikuli("SM_GA_Maschikuli_Bruch", True), lambda: rundturm(), lambda: rundturm("SM_GA_Rundturm_Fuss", True),
         maschikuli, steg]


VERFALL.update({"SM_GA_Rundturm": (2.2, 2.6, False), "SM_GA_Rundturm_Fuss": (2.4, 2.8, False), "SM_GA_Maschikuli": (1.6, 1.2, False),
                "SM_GA_Rundturm_Stumpf": (2.0, 2.0, False)})
NEU = [lambda: rundturm(), lambda: rundturm("SM_GA_Rundturm_Fuss", True), rundturm_kranz, kegelhelm, maschikuli, rundturm_stumpf] + NEU_2


# ---------------------------------------------------------------- Brocken (04.12. abends)
# Boris: "verteile unregelmäßig Brocken überall in der Akademie, am stärksten dort, wo etwas herausgebrochen ist".
# Einzelne Brocken (zackiger Bruchstein und abgeschlagene Mauersteine) und fertig gehäufte Felder, damit auf der Insel nicht
# tausende Einzelteile stehen: Haufen (dicht, bis 1 m hoch, unter Breschen) und Streu (locker, flach).

def _mauerstein(k, c, groesse, rnd, yaw=0.0, pitch=0.0, roll=0.0):
    """abgeschlagener Mauerstein: Quader mit verschobenen Ecken (geteilte Punkte, darum nicht über Kit.box)"""
    out = bmesh.ops.create_cube(k.bm, size=1.0)
    rot = Matrix.Rotation(yaw, 3, "Z") @ Matrix.Rotation(pitch, 3, "Y") @ Matrix.Rotation(roll, 3, "X")
    for v in out["verts"]:
        p = Vector((v.co.x * groesse[0], v.co.y * groesse[1], v.co.z * groesse[2]))
        p += Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-1, 1))) * min(groesse) * 0.16
        v.co = Vector(c) + rot @ p
    for f in {f for v in out["verts"] for f in v.link_faces}:
        f.material_index = STEIN


def _bruchstein(k, c, r, rnd):
    vs = k._brocken(k.bm, c, r, rnd.uniform(0.5, 0.9), Matrix.Rotation(rnd.uniform(0, 6.3), 3, "Z") @ Matrix.Rotation(rnd.uniform(-0.5, 0.5), 3, "Y"), rnd)
    for f in {f for v in vs for f in v.link_faces}:
        f.material_index = STEIN


def _stein(k, x, y, z, g, rnd):
    if rnd.random() < 0.45:
        _mauerstein(k, (x, y, z), (g * rnd.uniform(1.0, 1.7), g * rnd.uniform(0.7, 1.1), g * rnd.uniform(0.5, 0.8)), rnd,
                    yaw=rnd.uniform(0, 6.3), pitch=rnd.uniform(-0.5, 0.5), roll=rnd.uniform(-0.4, 0.4))
    else:
        _bruchstein(k, (x, y, z), g * 0.6, rnd)


def brocken(nr):
    """einzelner Brocken um 0,6 m; Ursprung am Boden"""
    k = Kit("SM_GA_Brocken_%d" % nr)
    rnd = random.Random(300 + nr)
    _bruchstein(k, (0, 0, 0.14), 0.36 + 0.06 * nr, rnd)
    if nr % 2 == 0:
        _mauerstein(k, (0.5, 0.1, 0.12), (0.5, 0.32, 0.24), rnd, yaw=0.4, pitch=0.3)
    for _ in range(1 + nr % 3):                                                                   # Splitter daneben
        a = rnd.uniform(0, 6.3)
        _stein(k, math.cos(a) * 0.6, math.sin(a) * 0.6, 0.04, 0.2, rnd)
    k.finish()


def schutthaufen(nr):
    """dichter Haufen, Ø 5 m, Mitte bis 1 m hoch: Mauersteine und Bruchstein durcheinander, große unten"""
    k = Kit("SM_GA_Schutthaufen_%d" % nr)
    rnd = random.Random(400 + nr)
    for i in range(34):
        r = 2.5 * math.sqrt(rnd.random())
        a = rnd.uniform(0, 2 * math.pi)
        hoch = max(0.0, 1.0 - r / 2.5)
        g = rnd.uniform(0.25, 0.7) * (0.7 + 0.5 * (1 - hoch))
        _stein(k, math.cos(a) * r * (1.0 + 0.25 * (nr % 2)), math.sin(a) * r, hoch * rnd.uniform(0.3, 0.9) + g * 0.15, g, rnd)
    k.finish()


def schuttstreu(nr):
    """lockere Streu, Ø 6 m: kleine Steine und Splitter flach verteilt"""
    k = Kit("SM_GA_Schuttstreu_%d" % nr)
    rnd = random.Random(500 + nr)
    for i in range(14):
        r = 3.0 * math.sqrt(rnd.random())
        a = rnd.uniform(0, 2 * math.pi)
        g = rnd.uniform(0.12, 0.42)
        _stein(k, math.cos(a) * r, math.sin(a) * r, g * 0.1, g, rnd)
    k.finish()


NEU_4 = [lambda n=n: brocken(n) for n in range(1, 5)] + [lambda n=n: schutthaufen(n) for n in range(1, 4)] + \
        [lambda n=n: schuttstreu(n) for n in range(1, 4)]


if __name__ == "__main__":
    if len(args) > 1 and args[1] in ("neu", "neu2", "neu3", "neu4"):
        for build in {"neu": NEU, "neu2": NEU_2, "neu3": NEU_3, "neu4": NEU_4}[args[1]]:
            build()
        log("fertig")
        sys.exit(0)
    builds = NEU + NEU_4 + [wand, lambda: wand_fenster(), lambda: wand_fenster("SM_GA_Wand_Fenster_Hoch", h=12.0, w_win=2.0, spring=6.2, z_win=1.6),
              wand_bruch, wand_fenster_bruch, wand_niedrig, wand_rosette, strebepfeiler, fiale_teil, ecktuermchen, turmhelm,
              lambda: dach(), lambda: dach("SM_GA_Dach_Bruch", True), giebel, gesims, lambda: saeule(), lambda: saeule("SM_GA_Saeule_Hoch", 12.0),
              bogen, treppe, lambda: bruestung(), bruecke, brueckenpfeiler, tor, laterne, boden, boden_bruch,
              lambda: truemmer("SM_GA_Truemmer_A", 1), lambda: truemmer("SM_GA_Truemmer_B", 2),
              lambda: regal(), lambda: regal("SM_GA_Regal_Leer", False), kanzel, lesepult, lambda: teppich(),
              lambda: teppich("SM_GA_Teppich_Lang", 12.0, 2.8), kerzenstaender, kronleuchter, wendeltreppe, galerie, buecherstapel,
              banner, orden_klammer]
    only = args[1] if len(args) > 1 else ""
    for build in builds:
        try:
            build()
        except Exception as error:  # noqa: BLE001
            import traceback
            traceback.print_exc()
            log("FEHLER: {}".format(error))
    log("fertig")
