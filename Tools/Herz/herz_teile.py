"""
Region 5, das Herz: builds the pieces of the heart chamber and of the Aorta procedurally (no Tripo) and exports them as FBX.
Moodboard: Pinterest board "herz" (Boris + partner, H1..H25): thread curtains from far above (H7-H9), a red pool (H7, H9, H12),
a shaft of light with dust (H11, H20, H21), candles and a mirror portal on steps (H10, H6), cloth flowing over the floor (H16, H25),
veiled figures (H4, H5, H17), hands pressing through a skin (H24). Everything red, the Nid violet in the glow.

Architecture in final place (metres, origin = middle of the chamber floor, +X north, +Y east; the game camera looks from the
south-west, so whatever stands south-west of a walkway stays low):
  SM_HZ_Kammerboden   the chamber floor: an elliptic bowl (75 x 65 m) of muscle, fibres running to the middle, hole for the basin
  SM_HZ_Kammerwand    the wall ring: up to 40 m in the north-east, 4 m on the camera side, open in the south-west to the Aorta
  SM_HZ_Becken        the stepped hollow in the middle (rings of steps down to the pool, the hollow itself)
  SM_HZ_Nidspiegel    the surface of the thick Nid in the hollow (where the veiled soul lies, later)
  SM_HZ_Aorta         the way down from the Tiefster Schacht: floor and walls of a ringed vessel, ~300 m, 25 m deep
Pieces (pivot at the bottom middle unless noted, +X = front):
  SM_HZ_Papillarmuskel  a muscle column (22 m) with the heart strings fanning up from its knot (0 Muskel, 1 Faden)
  SM_HZ_Sehnenfaeden    a span of heart strings, 1 m long along +X (scaled per span by the layout; 0 Faden)
  SM_HZ_Fadenvorhang    a swagged curtain of threads with beads, 16 m wide, hanging DOWN from its pivot (0 Faden, 1 Perle)
  SM_HZ_Kerzen_A/B/C    clusters of melted red candles on a pool of wax (0 Wachs, 1 Docht, 2 Flamme)
  SM_HZ_Kerze           one tall candle (0 Wachs, 1 Docht, 2 Flamme)
  SM_HZ_Tuchbahn        a red cloth falling from 16 m and flowing far over the floor (0 Tuch)
  SM_HZ_Tuchhaufen      cloth heaped on the floor (0 Tuch)
  SM_HZ_Verhuellte_A/B  a standing shape under red cloth, arms down / arms raised (0 Tuch)
  SM_HZ_Haendewand      a skin, 10 x 7 m, with hands and faces pressing through from behind (0 Haut)
  SM_HZ_Spiegel         an oval frame, 6 m, on three round steps (0 Rahmen, 1 Spiegel, 2 Stufe)
  SM_HZ_Klappe          a torn cusp of the heart valve, hanging (0 Haut)
  SM_HZ_Lichtkegel      an open cone of light, 40 m, hanging down from its pivot (0 Licht)

Masks: vertex colour R/G and UV channel 1 (U = R, V = G): floor/walls/steps R = veins, G = height share; threads R = glint;
cloth R = fold depth; skin R = stretch; candles R = height on the candle (wax glows under the flame); cone G = 0 top .. 1 bottom.

Run:
  blender -b --factory-startup -P herz_teile.py -- <output folder> [nur=Name,Name]
"""
import bpy, bmesh, sys, os, math, random
from mathutils import Vector, noise

args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = next((a for a in args if not a.startswith("nur=")), "C:/Projekte/Vael_Quellen/Herz/04_export")
NUR = next((a[4:].split(",") for a in args if a.startswith("nur=")), None)
os.makedirs(OUT, exist_ok=True)

# the plan of the place, shared with the Unreal layout (Scripts/BuildHerz.py reads Herz_Plan.json)
RX, RY = 75.0, 65.0            # chamber ellipse half axes (m)
BECKEN_R = 24.0                # outer radius of the stepped hollow
POOL_R = 9.5
STUFEN = [(BECKEN_R + 0.5, 0.0), (21.0, -0.45), (18.0, -0.9), (15.0, -1.35), (12.0, -1.8)]   # step edges (radius, height)
MUND = math.radians(225.0)     # the Aorta comes in from the south-west
MUND_BREITE = math.radians(13.0)
KAMERA = Vector((-1.0, -1.0, 0.0)).normalized()     # where the camera stands, seen from what it looks at
WAND_HOCH, WAND_NIEDRIG = 40.0, 4.0
AORTA = [(-262, -268, 26), (-262, -236, 25), (-252, -200, 23), (-232, -168, 21), (-206, -146, 18), (-176, -132, 15),
         (-150, -122, 12), (-128, -108, 9), (-110, -96, 6), (-94, -84, 3.5), (-80, -72, 1.5), (-62, -56, 0.0), (-50, -46, 0.0)]


def log(text):
    print("HERZ " + text, flush=True)


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def new_object(name, slots):
    mesh = bpy.data.meshes.new(name)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    for slot in slots:
        mat = bpy.data.materials.get(slot) or bpy.data.materials.new(slot)
        obj.data.materials.append(mat)
    return obj


def smooth(a, b, x):
    t = max(0.0, min(1.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def ridge(p, scale, seed=0.0):
    """1 on thin lines where gradient noise crosses zero (veins), 0 elsewhere"""
    n = noise.noise(p * scale + Vector((seed, seed * 0.37, seed * 0.11)))
    return max(0.0, 1.0 - abs(n) * 9.0)


class Builder:
    """Faces with UVs, vertex colour, the mask in UV channel 1 and a material index in one bmesh"""

    def __init__(self):
        self.bm = bmesh.new()
        self.uv = self.bm.loops.layers.uv.new("UVMap")
        self.col = self.bm.loops.layers.color.new("Col")
        self.mask = self.bm.loops.layers.uv.new("Maske")

    def grid(self, rows, material, uv_of, mask_of, closed_u=False, flip=False):
        verts = [[self.bm.verts.new(p) for p in row] for row in rows]
        nu = len(rows[0])
        last_u = nu if closed_u else nu - 1
        for j in range(len(rows) - 1):
            for i in range(last_u):
                i2 = (i + 1) % nu
                quad = [(j, i), (j, i2), (j + 1, i2), (j + 1, i)]
                if flip:
                    quad.reverse()
                try:
                    face = self.bm.faces.new([verts[a][b] for a, b in quad])
                except ValueError:
                    continue
                face.material_index = material
                for loop, (jj, ii) in zip(face.loops, quad):
                    iu = nu if (closed_u and ii == 0 and i == nu - 1) else ii
                    loop[self.uv].uv = uv_of(jj, iu)
                    m = mask_of(jj, ii)
                    m, m2 = m if isinstance(m, tuple) else (m, m)
                    loop[self.col] = (m, m2, 0.0, 1.0)
                    loop[self.mask].uv = (m, m2)
        return verts

    def tube(self, points, radii, material, sides=8, v_scale=1.0, mask_of=None, cap=True, rough=0.0, seed=0.0):
        rows, lengths, prev = [], [0.0], None
        for a, b in zip(points, points[1:]):
            lengths.append(lengths[-1] + (b - a).length)
        for k, p in enumerate(points):
            t = (points[min(k + 1, len(points) - 1)] - points[max(k - 1, 0)]).normalized()
            if prev is None:
                helper = Vector((0, 0, 1)) if abs(t.z) < 0.9 else Vector((1, 0, 0))
                prev = t.cross(helper).normalized()
            n = (prev - t * prev.dot(t)).normalized()
            prev = n
            b = t.cross(n)
            row = []
            for s in range(sides):
                ang = 2 * math.pi * s / sides
                d = n * math.cos(ang) + b * math.sin(ang)
                q = p + d * radii[k]
                if rough > 0.0:
                    q += d * radii[k] * rough * noise.noise(q * 1.3 + Vector((seed, 0, 0)))
                row.append(q)
            rows.append(row)
        total = max(lengths[-1], 1e-4)
        verts = self.grid(rows, material, uv_of=lambda j, i: (i / sides, lengths[j] * v_scale),
                          mask_of=(lambda j, i: mask_of(lengths[j] / total)) if mask_of else (lambda j, i: 0.0), closed_u=True)
        if cap and len(points) > 1:
            tip = self.bm.verts.new(points[-1] + (points[-1] - points[-2]).normalized() * radii[-1] * 0.5)
            for s in range(sides):
                try:
                    face = self.bm.faces.new((verts[-1][s], verts[-1][(s + 1) % sides], tip))
                    face.material_index = material
                    m = mask_of(1.0) if mask_of else 0.0
                    for loop in face.loops:
                        loop[self.uv].uv = (s / sides, total * v_scale)
                        loop[self.col] = (m, m, 0.0, 1.0)
                        loop[self.mask].uv = (m, m)
                except ValueError:
                    pass
        return verts

    def blob(self, centre, radii, material, rings=6, sides=8, mask=0.0, squash=None):
        """A small closed ellipsoid (beads, drips, wax drops)"""
        rows = []
        for r in range(1, rings):
            phi = math.pi * r / rings
            row = []
            for s in range(sides):
                th = 2 * math.pi * s / sides
                d = Vector((math.sin(phi) * math.cos(th), math.sin(phi) * math.sin(th), math.cos(phi)))
                row.append(centre + Vector((d.x * radii[0], d.y * radii[1], d.z * radii[2])))
            rows.append(row)
        verts = self.grid(rows, material, uv_of=lambda j, i: (i / sides, j / rings), mask_of=lambda j, i: mask, closed_u=True, flip=True)
        top = self.bm.verts.new(centre + Vector((0, 0, radii[2])))
        bot = self.bm.verts.new(centre - Vector((0, 0, radii[2])))
        for s in range(sides):
            for ring, pole, order in ((verts[0], top, 1), (verts[-1], bot, -1)):
                a, b = ring[s], ring[(s + 1) % sides]
                try:
                    face = self.bm.faces.new((a, b, pole) if order < 0 else (b, a, pole))
                    face.material_index = material
                    for loop in face.loops:
                        loop[self.col] = (mask, mask, 0.0, 1.0)
                        loop[self.mask].uv = (mask, mask)
                except ValueError:
                    pass

    def finish(self, obj, normals=True):
        bmesh.ops.remove_doubles(self.bm, verts=self.bm.verts, dist=0.0005)
        if normals:
            bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces)
        self.bm.to_mesh(obj.data)
        self.bm.free()
        for poly in obj.data.polygons:
            poly.use_smooth = True


def export(obj):
    # Blender is right-handed, Unreal left-handed: the FBX import turns +Y into -Y. Mirror here so the plan's east stays east
    # (the Aorta in the south-west, the high wall in the north-east, where the camera does not stand)
    from mathutils import Matrix
    obj.data.transform(Matrix.Scale(-1.0, 4, (0.0, 1.0, 0.0)))
    obj.data.flip_normals()
    obj.data.update()
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    path = os.path.join(OUT, obj.name + ".fbx")
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                             apply_scale_options="FBX_SCALE_ALL", bake_anim=False, mesh_smooth_type="FACE", colors_type="LINEAR")
    tris = sum(len(p.vertices) - 2 for p in obj.data.polygons)
    lo = [min(v.co[i] for v in obj.data.vertices) for i in range(3)]
    hi = [max(v.co[i] for v in obj.data.vertices) for i in range(3)]
    log(f"{obj.name}: {tris} Dreiecke, {hi[0]-lo[0]:.1f} x {hi[1]-lo[1]:.1f} x {hi[2]-lo[2]:.1f} m -> {path}")


# ================================================================ the flesh

def muscle(p, seed=0.0):
    """Height of muscle fibres on a surface point (m): long bundles along one direction, crossed by finer ones"""
    return 0.55 * noise.noise(Vector((p.x * 0.09, p.y * 0.09, p.z * 0.02)) + Vector((seed, 0, 0))) \
        + 0.25 * noise.noise(p * 0.35 + Vector((0, seed, 0))) + 0.08 * noise.noise(p * 1.3)


def boden_hoehe(x, y):
    """The chamber floor: a shallow bowl rising to the walls, fibres running to the middle"""
    e = math.sqrt((x / RX) ** 2 + (y / RY) ** 2)
    r = math.hypot(x, y)
    a = math.atan2(y, x)
    rise = 3.2 * smooth(0.62, 1.0, e) ** 1.5
    fibre = 0.18 * math.sin(a * 46.0 + 3.0 * noise.noise(Vector((x * 0.03, y * 0.03, 0)))) * smooth(BECKEN_R, BECKEN_R + 12, r)
    lumps = 0.22 * noise.noise(Vector((x * 0.07, y * 0.07, 1.7))) + 0.06 * noise.noise(Vector((x * 0.4, y * 0.4, 3.1)))
    return rise + fibre + lumps * smooth(BECKEN_R - 1, BECKEN_R + 6, r)


def build_kammerboden():
    obj = new_object("SM_HZ_Kammerboden", ["Fleisch"])
    b = Builder()
    nr, na = 70, 256
    rows = []
    for j in range(nr + 1):
        t = j / nr
        row = []
        for i in range(na):
            a = 2 * math.pi * i / na
            # from the rim of the hollow out to just beyond the wall
            ex, ey = math.cos(a) * RX * 1.06, math.sin(a) * RY * 1.06
            inner = Vector((math.cos(a) * BECKEN_R, math.sin(a) * BECKEN_R, 0))
            outer = Vector((ex, ey, 0))
            p = inner.lerp(outer, t ** 1.15)
            p.z = boden_hoehe(p.x, p.y)
            row.append(p)
        rows.append(row)
    veins = lambda j, i: (ridge(rows[j][i] * 1.0, 0.05, 2.0) * 0.8 + ridge(rows[j][i], 0.16, 5.0) * 0.4, rows[j][i].z / 4.0)
    b.grid(rows, 0, uv_of=lambda j, i: (rows[j][i % na].x / 8.0, rows[j][i % na].y / 8.0), mask_of=veins, closed_u=True, flip=True)
    b.finish(obj, normals=False)
    return obj


def wand_hoehe(a):
    d = Vector((math.cos(a), math.sin(a), 0))
    facing = d.dot(KAMERA)                      # 1 = between the camera and the room
    return WAND_NIEDRIG + (WAND_HOCH - WAND_NIEDRIG) * (1.0 - smooth(-0.15, 0.55, facing))


def im_mund(a):
    diff = math.atan2(math.sin(a - MUND), math.cos(a - MUND))
    return abs(diff) < MUND_BREITE


def build_kammerwand():
    """One ring of wall: trabeculae (muscle cords) running up, bulging bands, cut open for the Aorta"""
    obj = new_object("SM_HZ_Kammerwand", ["Fleisch"])
    b = Builder()
    na, nv = 420, 90
    segments, current = [], []
    for i in range(na + 1):
        a = MUND + MUND_BREITE + (2 * math.pi - 2 * MUND_BREITE) * i / na
        current.append(a)
    rows = []
    for k in range(nv + 1):
        v = k / nv
        row = []
        for a in current:
            h = wand_hoehe(a)
            z = v * h
            base = Vector((math.cos(a) * RX * 1.03, math.sin(a) * RY * 1.03, 0))
            inward = -Vector((math.cos(a) / RX, math.sin(a) / RY, 0)).normalized()
            # the top leans into the room (a vault that is never closed), trabeculae stand out as cords
            lean = 7.0 * smooth(0.45, 1.0, v) ** 2 * (h / WAND_HOCH)
            cords = 0.9 * max(0.0, math.sin(a * 95.0 + 2.5 * noise.noise(Vector((a * 3.0, z * 0.05, 0))))) ** 3
            cords += 0.6 * max(0.0, math.sin(a * 41.0 + z * 0.08)) ** 4
            bulge = muscle(base + Vector((0, 0, z)), 1.3) * 1.4
            p = base + inward * (lean + cords + bulge) + Vector((0, 0, z + 0.4 * noise.noise(base * 0.2 + Vector((0, 0, z * 0.1)))))
            # the low wall on the camera side ends in a thick rolled lip
            if h < 12.0:
                p += inward * 1.2 * smooth(0.6, 1.0, v)
            p.z -= 0.6
            row.append(p)
        rows.append(row)
    mask = lambda j, i: (min(1.0, ridge(rows[j][i], 0.06, 9.0) + 0.6 * ridge(rows[j][i], 0.22, 4.0)), j / nv)
    b.grid(rows, 0, uv_of=lambda j, i: (current[i] * RX / 6.0, rows[j][i].z / 6.0), mask_of=mask)
    b.finish(obj, normals=False)
    # walls face the room: recalc would turn the open ring at random, so set it by hand
    for poly in obj.data.polygons:
        centre = poly.center
        inward = -Vector((centre.x, centre.y, 0)).normalized()
        if poly.normal.dot(inward) < 0:
            poly.flip()
    return obj


def pool_r(a):
    """The rim of the Nid pool at angle a (Boris + partner 16.12.: not a perfect circle, gently irregular): two soft lobes,
    a bay, small wobbles; between 7 and 10.5 m so the lip never reaches the lowest step (12 m)"""
    r = POOL_R - 0.4 + 1.0 * math.sin(2 * a + 0.7) + 0.6 * math.sin(3 * a + 2.1) + 0.35 * math.sin(5 * a + 4.0) \
        + 0.45 * noise.noise(Vector((math.cos(a) * 1.3, math.sin(a) * 1.3, 7.7)))
    return max(7.0, min(10.5, r))


def build_becken():
    """Rings of uneven steps down to the hollow, the hollow itself under the Nid"""
    obj = new_object("SM_HZ_Becken", ["Fleisch"])
    b = Builder()
    na = 220
    rows = []
    for (r0, z0), (r1, z1) in zip(STUFEN, STUFEN[1:]):
        for (rr, zz) in ((r0, z0), (r0 - 0.15, z1 + 0.04), (r1 + 0.3, z1)):
            row = []
            for i in range(na):
                a = 2 * math.pi * i / na
                wob = 0.6 * noise.noise(Vector((math.cos(a) * 2.0, math.sin(a) * 2.0, rr * 0.3)))
                p = Vector((math.cos(a) * (rr + wob), math.sin(a) * (rr + wob), zz + 0.05 * noise.noise(Vector((a * 9, rr, 0)))))
                if rr >= BECKEN_R:
                    p.z = boden_hoehe(p.x, p.y) - 0.02
                row.append(p)
            rows.append(row)
    # the lip of the hollow and its bowl down to 1.6 m under the surface
    # the lip follows the irregular rim of the pool (pool_r); deeper down the bowl becomes rounder again
    for key, zz, am_rand in ((12.0, -1.8, False), (1.2, -1.95, True), (0.4, -2.1, True), (-0.5, -3.2, True), (6.0, -3.9, False),
                             (2.5, -4.2, False), (0.3, -4.25, False)):
        row = []
        for i in range(na):
            a = 2 * math.pi * i / na
            rr = pool_r(a) + key if am_rand else key
            wob = (0.4 if key == 12.0 else 0.15) * noise.noise(Vector((math.cos(a) * 3.0, math.sin(a) * 3.0, zz * 0.5)))
            row.append(Vector((math.cos(a) * (rr + wob), math.sin(a) * (rr + wob), zz)))
        rows.append(row)
    mask = lambda j, i: (ridge(rows[j][i], 0.12, 3.0) * 0.7, 0.0)
    b.grid(rows, 0, uv_of=lambda j, i: (rows[j][i % na].x / 6.0, rows[j][i % na].y / 6.0), mask_of=mask, closed_u=True, flip=True)
    b.finish(obj, normals=False)
    return obj


def build_nidspiegel():
    obj = new_object("SM_HZ_Nidspiegel", ["Nid"])
    b = Builder()
    na, nr = 128, 24
    rows = []
    for j in range(nr + 1):
        row = []
        for i in range(na):
            a = 2 * math.pi * i / na
            r = (pool_r(a) + 1.0) * (1.0 - j / nr) + 0.01
            row.append(Vector((math.cos(a) * r, math.sin(a) * r, -2.0 + 0.04 * noise.noise(Vector((math.cos(a) * r * 0.3, math.sin(a) * r * 0.3, 0))))))
        rows.append(row)
    b.grid(rows, 0, uv_of=lambda j, i: (rows[j][i % na].x / 10.0, rows[j][i % na].y / 10.0),
           mask_of=lambda j, i: (j / nr, 0.0), closed_u=True)
    b.finish(obj, normals=False)
    for poly in obj.data.polygons:
        if poly.normal.z < 0:
            poly.flip()
    return obj


# ================================================================ the Aorta

def aorta_spline(samples_per=10):
    pts = [Vector(p) for p in AORTA]
    out = []
    for k in range(len(pts) - 1):
        p0, p1, p2, p3 = pts[max(k - 1, 0)], pts[k], pts[k + 1], pts[min(k + 2, len(pts) - 1)]
        for s in range(samples_per):
            t = s / samples_per
            t2, t3 = t * t, t * t * t
            out.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2 + (-p0 + 3 * p1 - 3 * p2 + p3) * t3))
    out.append(pts[-1])
    return out


def build_aorta():
    """Floor and both walls of the vessel. Width breathes between 9 and 17 m; rings (folds of the vessel wall) every ~3.5 m;
    the wall on the camera side stays low, the far wall rises to 22 m and leans over"""
    obj = new_object("SM_HZ_Aorta", ["Fleisch"])
    b = Builder()
    path = aorta_spline(14)
    lengths = [0.0]
    for p, q in zip(path, path[1:]):
        lengths.append(lengths[-1] + (q - p).length)
    total = lengths[-1]
    profile = []          # (lateral share -1..1 across, height, leaning) for the cross-section; walls left and right
    cross = []
    for k in range(-14, 15):
        cross.append(k / 14.0)
    rows = []
    for j, p in enumerate(path):
        s = lengths[j]
        tangent = (path[min(j + 1, len(path) - 1)] - path[max(j - 1, 0)])
        tangent.z = 0
        tangent.normalize()
        side = Vector((-tangent.y, tangent.x, 0))       # left of the walking direction
        half = 6.5 + 2.8 * math.sin(s * 0.045 + 1.0) + 1.2 * noise.noise(Vector((s * 0.05, 0, 0)))
        ring = max(0.0, math.cos(s * 2 * math.pi / 3.6)) ** 6       # a fold of the vessel wall
        row = []
        # left wall top -> left wall foot -> floor -> right wall foot -> right wall top
        for wall_side, order in ((1, range(12, -1, -1)), (0, None), (-1, range(0, 13))):
            if wall_side == 0:
                for c in range(-10, 11):
                    u = c / 10.0
                    q = p + side * (u * half)
                    q.z = p.z + 0.12 * noise.noise(q * 0.3) + 0.25 * ring * (1 - abs(u)) * 0.2 - 0.15 * (1 - u * u)
                    row.append((q, 0.0, ridge(q, 0.15, 1.0) * 0.6))
                continue
            facing = (side * wall_side).dot(KAMERA)
            h = 3.2 + 19.0 * (1.0 - smooth(-0.2, 0.5, facing))
            for k in order:
                v = k / 12.0
                z = v * h
                out = half + 1.6 * math.sin(v * math.pi * 0.5) - (4.5 * (h / 22.0)) * smooth(0.5, 1.0, v) ** 2
                out -= 1.3 * ring * math.sin(v * math.pi) * (h / 22.0 + 0.3)
                q = p + side * wall_side * out
                q.z = p.z + z
                q += side * wall_side * (0.5 * noise.noise(q * 0.18) + 0.25 * noise.noise(q * 0.6))
                row.append((q, v, min(1.0, ridge(q, 0.07, 7.0) + 0.5 * ridge(q, 0.25, 2.0))))
        rows.append(row)
    pts = [[c[0] for c in row] for row in rows]
    b.grid(pts, 0, uv_of=lambda j, i: (i / 6.0, lengths[j] / 6.0), mask_of=lambda j, i: (rows[j][i][2], rows[j][i][1]))
    b.finish(obj, normals=False)
    for poly in obj.data.polygons:
        # floor up, walls into the vessel
        j_near = min(range(0, len(path), 7), key=lambda j: (path[j] - poly.center).length)
        axis = path[j_near]
        inward = Vector((axis.x - poly.center.x, axis.y - poly.center.y, 0))
        want = Vector((0, 0, 1)) if poly.center.z - axis.z < 0.6 else inward.normalized()
        if poly.normal.dot(want) < 0:
            poly.flip()
    log(f"Aorta {total:.0f} m lang")
    return obj


# ================================================================ heart strings and curtains

def faden_kurve(a, b, sag, n=24, seed=0.0):
    pts = []
    for k in range(n + 1):
        t = k / n
        p = a.lerp(b, t)
        p.z -= sag * 4 * t * (1 - t)
        p += noise.noise_vector(p * 0.08 + Vector((seed, 0, 0))) * 0.3 * math.sin(t * math.pi)
        pts.append(p)
    return pts


def build_papillarmuskel():
    """A column of muscle rising from the floor, twisted, its knot at 22 m; from it the heart strings fan up and out"""
    obj = new_object("SM_HZ_Papillarmuskel", ["Muskel", "Faden"])
    b = Builder()
    random.seed(41)
    h = 22.0
    # the column itself: a lathe with twisted fibres, roots spreading at the foot
    nv, na = 70, 40
    rows = []
    for k in range(nv + 1):
        v = k / nv
        z = -0.5 + v * (h + 0.5)
        r = 1.8 + 2.6 * (1 - smooth(0.0, 0.22, v)) ** 2 - 0.5 * smooth(0.3, 0.8, v) + 0.9 * smooth(0.82, 0.93, v) * (1 - smooth(0.93, 1.0, v))
        r = max(r * (1 - smooth(0.97, 1.0, v) * 0.85), 0.15)
        row = []
        for i in range(na):
            a = 2 * math.pi * i / na
            twist = a + v * 2.4
            fib = 0.25 * max(0.0, math.sin(twist * 9)) ** 2 + 0.15 * noise.noise(Vector((math.cos(a) * 2, math.sin(a) * 2, z * 0.4)))
            roots = 1.2 * max(0.0, math.sin(a * 5 + 0.7)) ** 4 * (1 - smooth(0.0, 0.12, v))
            rr = r + fib + roots
            row.append(Vector((math.cos(a) * rr, math.sin(a) * rr, z)))
        rows.append(row)
    b.grid(rows, 0, uv_of=lambda j, i: (i / na * 4, j / nv * 6), mask_of=lambda j, i: (ridge(rows[j][i], 0.5, 1.0) * 0.6, j / nv), closed_u=True, flip=True)
    knot = Vector((0, 0, h - 0.6))
    # the strings: thin, many, fanning up to 36-42 m and out to 16-26 m, a few splitting in two
    for k in range(34):
        a = 2 * math.pi * k / 34 + random.uniform(-0.1, 0.1)
        reach = random.uniform(14.0, 26.0)
        top = Vector((math.cos(a) * reach, math.sin(a) * reach, random.uniform(36.0, 42.0)))
        start = knot + Vector((math.cos(a) * 0.8, math.sin(a) * 0.8, random.uniform(-0.4, 0.4)))
        pts = faden_kurve(start, top, -random.uniform(0.5, 2.5), 30, k)
        rad = random.uniform(0.035, 0.08)
        b.tube(pts, [rad * (1.6 - 0.6 * t / len(pts)) for t in range(len(pts))], 1, sides=5, v_scale=0.5,
               mask_of=lambda t: 0.6 + 0.4 * math.sin(t * 40.0) ** 8, cap=False)
    b.finish(obj)
    return obj


def build_sehnenfaeden():
    """A span of heart strings 1 m along +X (the layout stretches it across the room); some sag, a few beads of Nid on them"""
    obj = new_object("SM_HZ_Sehnenfaeden", ["Faden", "Perle"])
    b = Builder()
    random.seed(7)
    for k in range(9):
        off = Vector((0, random.uniform(-0.03, 0.03), random.uniform(-0.03, 0.03)))
        pts = []
        sag = random.uniform(0.02, 0.09)
        for s in range(41):
            t = s / 40
            pts.append(Vector((t, 0, 0)) + off * (1 - abs(2 * t - 1)) * 3 - Vector((0, 0, sag * 4 * t * (1 - t))))
        b.tube(pts, [0.0022] * len(pts), 0, sides=4, v_scale=8.0, mask_of=lambda t: 0.7, cap=False)
        for s in range(3):
            t = random.uniform(0.2, 0.8)
            c = Vector((t, 0, 0)) + off * (1 - abs(2 * t - 1)) * 3 - Vector((0, 0, sag * 4 * t * (1 - t) + 0.004))
            b.blob(c, (0.004, 0.004, 0.007), 1, rings=4, sides=5, mask=1.0)
    b.finish(obj)
    return obj


def build_fadenvorhang():
    """H7/H8/H9: from a rail at the top, strands hang 26 m down; swags of threads loop between hanging points; beads glint"""
    obj = new_object("SM_HZ_Fadenvorhang", ["Faden", "Perle"])
    b = Builder()
    random.seed(19)
    width, drop = 16.0, 26.0
    # vertical strands, gathered into folds
    for k in range(120):
        y = -width / 2 + width * (k + random.uniform(-0.3, 0.3)) / 120
        fold = 0.6 * math.sin(y * 1.7) + 0.3 * math.sin(y * 4.1)
        length = drop * random.uniform(0.75, 1.0) * (0.85 + 0.15 * math.cos(y * 0.4))
        pts = []
        for s in range(31):
            t = s / 30
            pts.append(Vector((fold * t + 0.2 * noise.noise(Vector((y, t * 3, 0))), y + 0.15 * math.sin(t * 6 + y), -t * length)))
        b.tube(pts, [0.016] * len(pts), 0, sides=3, v_scale=0.5, mask_of=lambda t: 0.5, cap=False)
        for s in range(int(length / 1.3)):
            if random.random() < 0.55:
                t = random.uniform(0.05, 0.98)
                i = min(int(t * 30), 29)
                c = pts[i].lerp(pts[i + 1], t * 30 - i)
                b.blob(c, (0.05, 0.05, 0.07), 1, rings=3, sides=4, mask=random.random())
    # swags: loops of beaded strands draped between points on the rail
    for layer in range(5):
        z0 = -layer * 3.5 - 0.4
        n = 5 + layer
        for k in range(n):
            y0 = -width / 2 + width * k / n
            y1 = y0 + width / n
            sag = random.uniform(2.5, 5.0) + layer
            for strand in range(5):
                a = Vector((0.3 + strand * 0.08, y0, z0 - strand * 0.12))
                c = Vector((0.3 + strand * 0.08, y1, z0 - strand * 0.12))
                pts = faden_kurve(a, c, sag + strand * 0.35, 28, layer * 10 + k)
                b.tube(pts, [0.02] * len(pts), 0, sides=3, v_scale=0.5, mask_of=lambda t: 0.6, cap=False)
                for s in range(0, len(pts), 2):
                    if random.random() < 0.6:
                        b.blob(pts[s], (0.045, 0.045, 0.045), 1, rings=3, sides=4, mask=random.random())
    b.finish(obj)
    return obj


# ================================================================ candles

def kerze(b, base, height, radius, seed, lean=0.0):
    """One melted candle: uneven body, a crater at the top, runs of wax down the side, a drip-foot; wick; flame"""
    rnd = random.Random(seed)
    nv, na = 16, 14
    rows = []
    melt = rnd.uniform(0.0, 0.25)
    for k in range(nv + 1):
        v = k / nv
        z = v * height
        row = []
        for i in range(na):
            a = 2 * math.pi * i / na
            r = radius * (1.0 + 0.06 * noise.noise(Vector((math.cos(a), math.sin(a), z * 3 + seed))))
            # runs of wax: bumps that grow towards the foot
            r += radius * 0.35 * max(0.0, math.sin(a * 3 + seed)) ** 6 * (1 - v) ** 0.5
            r += radius * 0.6 * (1 - smooth(0.0, 0.12, v)) ** 2          # the foot spreads
            p = Vector((math.cos(a) * r, math.sin(a) * r, z)) + Vector((lean * z, 0, 0))
            row.append(base + p)
        rows.append(row)
    # the top: a crater with a lip leaning to one side (melt)
    rim = []
    for i in range(na):
        a = 2 * math.pi * i / na
        drop = melt * height * max(0.0, math.cos(a - seed)) ** 2
        rim.append(base + Vector((math.cos(a) * radius * 0.92 + lean * height, math.sin(a) * radius * 0.92, height - drop + radius * 0.15)))
    rows.append(rim)
    inner = [base + Vector((math.cos(2 * math.pi * i / na) * radius * 0.5 + lean * height, math.sin(2 * math.pi * i / na) * radius * 0.5,
                            height - radius * 0.25)) for i in range(na)]
    rows.append(inner)
    b.grid(rows, 0, uv_of=lambda j, i: (i / na, j / nv), mask_of=lambda j, i: (min(1.0, (rows[j][i % na].z - base.z) / height), 0.0),
           closed_u=True, flip=True)
    top = base + Vector((lean * height, 0, height - radius * 0.25))
    # wick and flame (a teardrop that reads from above)
    b.tube([top, top + Vector((0, 0, radius * 0.6))], [radius * 0.08, radius * 0.06], 1, sides=4, cap=True)
    fl = top + Vector((0, 0, radius * 0.75))
    fh = max(radius * 2.2, 0.09)
    rows = []
    for k in range(1, 8):
        v = k / 8
        rr = fh * 0.32 * math.sin(math.pi * v ** 0.7) * (1 - v * 0.3)
        rows.append([fl + Vector((math.cos(2 * math.pi * i / 8) * rr, math.sin(2 * math.pi * i / 8) * rr, v * fh)) for i in range(8)])
    b.grid(rows, 2, uv_of=lambda j, i: (i / 8, j / 7), mask_of=lambda j, i: (1.0 - j / 7.0, 0.0), closed_u=True, flip=True)
    return height


def wachslache(b, centre, radius, seed):
    """A flat, irregular pool of hardened wax with drops at its rim"""
    rnd = random.Random(seed)
    na, nr = 40, 5
    rows = []
    for j in range(nr + 1):
        t = 1 - j / nr
        row = []
        for i in range(na):
            a = 2 * math.pi * i / na
            r = radius * t * (0.75 + 0.25 * noise.noise(Vector((math.cos(a) * 2, math.sin(a) * 2, seed))) + 0.12 * math.sin(a * 7 + seed))
            row.append(centre + Vector((math.cos(a) * r, math.sin(a) * r, 0.03 + 0.05 * (1 - t) ** 0.5 + 0.02 * rnd.random())))
        rows.append(row)
    b.grid(rows, 0, uv_of=lambda j, i: (i / na, j / nr), mask_of=lambda j, i: (0.0, 0.0), closed_u=True)


def build_kerzen(name, count, spread, tall, seed):
    obj = new_object(name, ["Wachs", "Docht", "Flamme"])
    b = Builder()
    rnd = random.Random(seed)
    wachslache(b, Vector((0, 0, -0.02)), spread * 1.15, seed)
    placed = []
    for k in range(count):
        for _ in range(30):
            a = rnd.uniform(0, 2 * math.pi)
            d = spread * math.sqrt(rnd.random())
            c = Vector((math.cos(a) * d, math.sin(a) * d, 0))
            r = rnd.uniform(0.07, 0.15) * (1.2 if k < 3 else 1.0)
            if all((c - q).length > r + rr + 0.03 for q, rr in placed):
                break
        placed.append((c, r))
        # the middle ones are tall, the rim short and burnt down
        h = tall * (1.0 - 0.75 * (d / spread)) * rnd.uniform(0.6, 1.1) + 0.12
        kerze(b, c, h, r, seed * 31 + k, lean=rnd.uniform(-0.06, 0.06))
    b.finish(obj)
    return obj


def build_kerze_einzeln():
    obj = new_object("SM_HZ_Kerze", ["Wachs", "Docht", "Flamme"])
    b = Builder()
    wachslache(b, Vector((0, 0, -0.02)), 0.6, 3)
    kerze(b, Vector((0, 0, 0)), 1.6, 0.17, 77)
    b.finish(obj)
    return obj


# ================================================================ cloth

def falten(u, v, seed, depth):
    return depth * (0.6 * math.sin(u * 5.5 + 1.3 * noise.noise(Vector((u * 0.7, v * 0.3, seed)))) + 0.4 * math.sin(u * 13.0 + v * 0.8 + seed))


def build_tuchbahn():
    """H16: a long red cloth falling from 16 m and spreading over the floor far into the room (+X), folds radiating"""
    obj = new_object("SM_HZ_Tuchbahn", ["Tuch"])
    b = Builder()
    nu, nv = 60, 110
    rows = []
    fall, floor_len = 16.0, 20.0
    for k in range(nv + 1):
        t = k / nv
        s = t * (fall + floor_len)
        row = []
        for i in range(nu + 1):
            u = i / nu * 2 - 1
            if s < fall:
                w = 2.2 + 1.6 * (s / fall) ** 1.5
                p = Vector((0.25 * math.sin(s * 0.3), u * w, fall - s))
                p.x += falten(u * w, s, 1.0, 0.35 * (0.3 + s / fall))
            else:
                f = s - fall
                w = 3.8 + 5.5 * (f / floor_len) ** 0.8
                bend = 1.0 - smooth(0.0, 1.6, f)
                p = Vector((f + 0.4 * bend, u * w * (1 + 0.15 * math.sin(f * 0.3)), 0.06 + bend * 0.9))
                p.z += max(0.0, falten(u * w, f, 2.0, 0.28 * (1.0 - f / floor_len * 0.6)))
                p.x += 1.2 * abs(u) ** 2 * math.sin(u * 3 + f * 0.2) - 1.5 * abs(u) ** 3   # the hem curls back at the sides
            row.append(p)
        rows.append(row)
    mask = lambda j, i: (0.5 + 0.5 * math.sin((i / nu * 2 - 1) * 13.0), 0.0)
    b.grid(rows, 0, uv_of=lambda j, i: (i / nu * 3, j / nv * 8), mask_of=mask)
    b.finish(obj)
    return obj


def build_tuchhaufen():
    """H25 foot: cloth heaped in soft glossy folds"""
    obj = new_object("SM_HZ_Tuchhaufen", ["Tuch"])
    b = Builder()
    nr, na = 30, 90
    rows = []
    for j in range(nr + 1):
        t = j / nr
        row = []
        for i in range(na):
            a = 2 * math.pi * i / na
            r = 3.2 * (1 - t) + 0.05
            h = 1.1 * (t ** 0.6) * (1 - 0.3 * t) + 0.25 * max(0.0, math.sin(a * 6 + t * 7)) * (1 - t) ** 0.3
            r += 0.6 * noise.noise(Vector((math.cos(a) * 1.5, math.sin(a) * 1.5, t * 2)))
            row.append(Vector((math.cos(a) * r, math.sin(a) * r, h + 0.04)))
        rows.append(row)
    b.grid(rows, 0, uv_of=lambda j, i: (i / na * 4, j / nr * 2), mask_of=lambda j, i: (0.5 + 0.5 * math.sin(i * 0.4 + j), 0.0),
           closed_u=True)
    b.finish(obj)
    return obj


def capsule_d(p, a, b, r):
    ab = b - a
    t = max(0.0, min(1.0, (p - a).dot(ab) / ab.length_squared))
    return (p - (a + ab * t)).length - r


def build_verhuellte(name, arms_up):
    """H5/H17/H25: a standing body under red cloth, no face. A body of capsules (head, neck, shoulders, chest, arms down or raised
    high) is draped: at each height and direction the cloth lies on the outermost body point at or above it (cloth falls straight
    down from what holds it up), plus thickness, folds and a hem that spreads over the floor"""
    obj = new_object(name, ["Tuch"])
    b = Builder()
    V = Vector
    body = [(V((0, 0, 1.98)), V((0, 0, 2.1)), 0.13),            # head (tilted forward a little)
            (V((0, 0, 1.75)), V((0, 0, 1.92)), 0.07),           # neck
            (V((0, -0.2, 1.62)), V((0, 0.2, 1.62)), 0.09),      # shoulders
            (V((0, 0, 1.0)), V((0, 0, 1.55)), 0.17),            # chest
            (V((0, 0, 0.1)), V((0, 0, 1.0)), 0.15)]             # hips and legs (held together by the cloth)
    if arms_up:
        for s in (-1, 1):
            body.append((V((0, s * 0.22, 1.62)), V((0.12, s * 0.55, 2.15)), 0.06))
            body.append((V((0.12, s * 0.55, 2.15)), V((0.2, s * 0.78, 2.75)), 0.05))
            body.append((V((0.2, s * 0.78, 2.75)), V((0.22, s * 0.84, 2.95)), 0.06))     # hands lift the cloth high
    else:
        for s in (-1, 1):
            body.append((V((0, s * 0.24, 1.6)), V((0.05, s * 0.3, 1.1)), 0.06))
            body.append((V((0.05, s * 0.3, 1.1)), V((0.22, s * 0.16, 0.85)), 0.055))      # hands folded before the belly
    top = 3.0 if arms_up else 2.24
    nv, na = 96, 96
    # outermost body radius per (height, direction)
    def body_r(z, a):
        d = V((math.cos(a), math.sin(a), 0))
        best = -1.0
        r = 0.0
        while r < 1.3:
            p = V((d.x * r, d.y * r, z))
            if min(capsule_d(p, c0, c1, rr) for c0, c1, rr in body) < 0:
                best = r
            r += 0.02
        return best
    heights = [top * (1 - (k / nv) ** 0.9) for k in range(nv + 1)]
    held = [[-1.0] * na for _ in heights]
    for k, z in enumerate(heights):
        for i in range(na):
            held[k][i] = body_r(z, 2 * math.pi * i / na)
    # what holds the cloth: the outermost point at this height or above; then rounded so it drapes instead of stepping
    R = [[0.0] * na for _ in heights]
    for i in range(na):
        m = 0.0
        for k in range(len(heights)):
            m = max(m, held[k][i])
            R[k][i] = m
    floor_r = [[max(held[k][i], 0.0) + 0.03 for i in range(na)] for k in range(len(heights))]
    for _ in range(10):
        N = [row[:] for row in R]
        for k in range(1, len(heights) - 1):
            for i in range(na):
                v = (R[k - 1][i] + 2 * R[k][i] + R[k + 1][i]) * 0.25
                h = (R[k][(i - 1) % na] + 2 * v + R[k][(i + 1) % na]) * 0.25
                N[k][i] = max(h, floor_r[k][i], R[k][i] * 0.9)
        R = N
    rows = []
    for k, z in enumerate(heights):
        row = []
        for i in range(na):
            a = 2 * math.pi * i / na
            body_here = max(held[k][i], 0.0)
            free = smooth(0.02, 0.25, R[k][i] - body_here)         # folds only where the cloth hangs free of the body
            r = R[k][i] + 0.03 + 0.08 * free * (1 - z / top) + 0.7 * smooth(0.5, 0.0, z) ** 1.5
            r += (0.04 + 0.08 * (1 - z / top)) * free * math.sin(a * 9 + 0.8 * noise.noise(V((math.cos(a), math.sin(a), z * 1.5))))
            if z < 0.06:
                r += 0.25 * noise.noise(V((math.cos(a) * 2, math.sin(a) * 2, 4.0)))
            row.append(V((math.cos(a) * r, math.sin(a) * r, max(0.02, z))))
        rows.append(row)
    vs = b.grid(rows, 0, uv_of=lambda j, i: (i / na * 3, j / nv * 3), mask_of=lambda j, i: (0.5 + 0.5 * math.sin(i * 0.9), 0.0),
                closed_u=True, flip=True)
    tip = b.bm.verts.new(V((0, 0, top + 0.02)))
    for i in range(na):
        try:
            f = b.bm.faces.new((vs[0][i], vs[0][(i + 1) % na], tip))
            f.material_index = 0
        except ValueError:
            pass
    b.finish(obj)
    return obj


# ================================================================ the skin of hands (H24), the valve, the mirror, the light

def hand_sdf(p, hand):
    """Distance-like value of a hand pressing forward (+X): a palm and five fingers, or a face"""
    c, scale, kind, rot = hand
    q = p - c
    q = Vector((q.x, q.y * math.cos(rot) + q.z * math.sin(rot), -q.y * math.sin(rot) + q.z * math.cos(rot))) / scale
    if kind == "gesicht":
        d = math.sqrt((q.y / 0.75) ** 2 + (q.z / 1.0) ** 2) - 1.0
        return max(0.0, -d) ** 0.5 * 0.9 + 0.25 * max(0.0, 1 - ((q.y) ** 2 + (q.z + 0.2) ** 2) * 6)
    palm = max(0.0, 1.0 - math.sqrt((q.y / 0.5) ** 2 + (q.z / 0.6) ** 2))
    best = palm ** 0.6 * 0.55
    for f, (fy, length, spread) in enumerate(((-0.35, 1.0, -0.45), (-0.17, 1.35, -0.15), (0.02, 1.45, 0.0), (0.2, 1.35, 0.15), (0.36, 1.05, 0.4))):
        base = Vector((0, fy, 0.5))
        tip = base + Vector((0, math.sin(spread) * length, math.cos(spread) * length))
        if f == 0:
            base, tip = Vector((0, -0.45, -0.1)), Vector((0, -1.15, 0.5))
        ab = tip - base
        t = max(0.0, min(1.0, (Vector((0, q.y, q.z)) - base).dot(ab) / ab.length_squared))
        d = (Vector((0, q.y, q.z)) - (base + ab * t)).length
        best = max(best, max(0.0, 1.0 - d / 0.13) ** 0.5 * 0.5 * (1 - 0.3 * t))
    return best


def build_haendewand():
    obj = new_object("SM_HZ_Haendewand", ["Haut"])
    b = Builder()
    random.seed(24)
    hands = []
    for k in range(13):
        hands.append((Vector((0, random.uniform(-4.3, 4.3), random.uniform(1.0, 6.2))), random.uniform(0.32, 0.5),
                      "hand", random.uniform(-0.7, 0.7)))
    for k in range(3):
        hands.append((Vector((0, random.uniform(-3.0, 3.0), random.uniform(2.2, 5.0))), random.uniform(0.35, 0.45), "gesicht", 0.0))
    nu, nv = 200, 140
    rows, masks = [], []
    for k in range(nv + 1):
        z = 7.0 * k / nv
        row, mrow = [], []
        for i in range(nu + 1):
            y = -5.0 + 10.0 * i / nu
            p = Vector((0, y, z))
            push = max(hand_sdf(p, h) * h[1] for h in hands)
            sag = 0.25 * noise.noise(Vector((0, y * 0.4, z * 0.4)))
            edge = smooth(0.0, 0.6, min(z, 7.0 - z, y + 5.0, 5.0 - y))
            row.append(Vector((push * 0.9 * edge + sag, y, z)))
            mrow.append(min(1.0, push * 2.2))
        rows.append(row)
        masks.append(mrow)
    b.grid(rows, 0, uv_of=lambda j, i: (i / nu * 3, j / nv * 2), mask_of=lambda j, i: (masks[j][i], ridge(rows[j][i], 0.6, 2.0)))
    b.finish(obj)
    return obj


def build_klappe():
    """One cusp of the heart valve, torn: a pale pocket of skin hanging from a rim, a ragged lower edge"""
    obj = new_object("SM_HZ_Klappe", ["Haut"])
    b = Builder()
    nu, nv = 50, 40
    rows = []
    for k in range(nv + 1):
        v = k / nv
        row = []
        for i in range(nu + 1):
            u = i / nu * 2 - 1
            w = 5.5 * math.sqrt(max(0.0, 1 - u * u * 0.85))
            depth = 3.2 * math.sin(math.pi * (u + 1) / 2) * math.sin(math.pi * v * 0.9)
            tear = 1.4 * max(0.0, noise.noise(Vector((u * 3, 0, 1)))) * smooth(0.6, 1.0, v)
            z = 9.0 * (1 - v) - tear
            row.append(Vector((depth + 0.3 * noise.noise(Vector((u * 2, v * 2, 0))), u * 6.0, z)))
        rows.append(row)
    b.grid(rows, 0, uv_of=lambda j, i: (i / nu * 2, j / nv * 2), mask_of=lambda j, i: (0.3 + 0.7 * (j / nv), ridge(rows[j][i], 0.5, 3)))
    b.finish(obj)
    return obj


def build_spiegel():
    """H10: an oval frame on three round steps; the frame thick with knotted ornament (later: the portal she opens)"""
    obj = new_object("SM_HZ_Spiegel", ["Rahmen", "Spiegel", "Stufe"])
    b = Builder()
    ah, aw = 3.2, 2.1        # half height and half width of the oval
    zc = 1.2 + ah
    na, nr = 160, 14
    rows = []
    for k in range(nr + 1):
        t = 2 * math.pi * k / nr
        row = []
        for i in range(na):
            a = 2 * math.pi * i / na
            orn = 0.12 * max(0.0, math.sin(a * 26)) ** 2 + 0.08 * noise.noise(Vector((math.cos(a) * 4, math.sin(a) * 4, t)))
            crown = 0.9 * smooth(0.6, 1.0, math.sin(a)) ** 2      # the top swells into a crest
            rr = 0.32 + orn + crown * 0.35
            ring = Vector((math.cos(a) * aw, 0, math.sin(a) * ah))
            out = Vector((math.cos(a) / aw, 0, math.sin(a) / ah)).normalized()
            p = ring + out * (rr + 0.05 + rr * math.cos(t)) + Vector((0, rr * 0.8 * math.sin(t), 0)) + Vector((0, 0, zc))
            row.append(Vector((p.y, p.x, p.z)))        # frame faces +X
        rows.append(row)
    b.grid(rows, 0, uv_of=lambda j, i: (i / na * 8, j / nr), mask_of=lambda j, i: (0.0, 0.0), closed_u=True)
    # the mirror inside
    rows = []
    for k in range(13):
        s = 1 - k / 12 + 0.001
        rows.append([Vector((0.05, math.cos(2 * math.pi * i / 64) * aw * s, zc + math.sin(2 * math.pi * i / 64) * ah * s)) for i in range(64)])
    b.grid(rows, 1, uv_of=lambda j, i: (0.5 + rows[j][i % 64].y / (2 * aw), 0.5 + (rows[j][i % 64].z - zc) / (2 * ah)),
           mask_of=lambda j, i: (j / 12.0, 0.0), closed_u=True)
    # three half-round steps in front
    for s, (r, h) in enumerate(((4.4, 0.4), (3.5, 0.8), (2.6, 1.2))):
        rows = []
        for (rr, zz) in ((r, 0.0), (r, h), (r - 0.05, h), (0.05, h)):
            row = []
            for i in range(41):
                a = -math.pi / 2 + math.pi * i / 40
                row.append(Vector((math.cos(a) * rr * 0.9 + 0.3, math.sin(a) * rr, zz)))
            rows.append(row)
        b.grid(rows, 2, uv_of=lambda j, i: (i / 40 * 3, j), mask_of=lambda j, i: (0.0, 0.0), flip=True)
    b.finish(obj)
    return obj


def build_lichtkegel():
    obj = new_object("SM_HZ_Lichtkegel", ["Licht"])
    b = Builder()
    nv, na = 20, 32
    rows = []
    for k in range(nv + 1):
        v = k / nv
        r = 1.4 + 8.5 * v
        rows.append([Vector((math.cos(2 * math.pi * i / na) * r, math.sin(2 * math.pi * i / na) * r, -40.0 * v)) for i in range(na)])
    b.grid(rows, 0, uv_of=lambda j, i: (i / na, j / nv), mask_of=lambda j, i: (0.0, j / nv), closed_u=True)
    b.finish(obj, normals=False)
    return obj


BUILDERS = {
    "SM_HZ_Kammerboden": build_kammerboden, "SM_HZ_Kammerwand": build_kammerwand, "SM_HZ_Becken": build_becken,
    "SM_HZ_Nidspiegel": build_nidspiegel, "SM_HZ_Aorta": build_aorta, "SM_HZ_Papillarmuskel": build_papillarmuskel,
    "SM_HZ_Sehnenfaeden": build_sehnenfaeden, "SM_HZ_Fadenvorhang": build_fadenvorhang,
    "SM_HZ_Kerzen_A": lambda: build_kerzen("SM_HZ_Kerzen_A", 9, 0.55, 0.7, 1),
    "SM_HZ_Kerzen_B": lambda: build_kerzen("SM_HZ_Kerzen_B", 18, 0.95, 1.0, 2),
    "SM_HZ_Kerzen_C": lambda: build_kerzen("SM_HZ_Kerzen_C", 32, 1.5, 1.3, 3),
    "SM_HZ_Kerze": build_kerze_einzeln, "SM_HZ_Tuchbahn": build_tuchbahn, "SM_HZ_Tuchhaufen": build_tuchhaufen,
    "SM_HZ_Verhuellte_A": lambda: build_verhuellte("SM_HZ_Verhuellte_A", False),
    "SM_HZ_Verhuellte_B": lambda: build_verhuellte("SM_HZ_Verhuellte_B", True),
    "SM_HZ_Haendewand": build_haendewand, "SM_HZ_Klappe": build_klappe, "SM_HZ_Spiegel": build_spiegel,
    "SM_HZ_Lichtkegel": build_lichtkegel,
}


def plan():
    """What the Unreal layout needs to know about the architecture"""
    import json
    path = aorta_spline(14)
    data = {"rx": RX, "ry": RY, "becken_r": BECKEN_R, "pool_r": POOL_R, "mund_grad": math.degrees(MUND), "wand_hoch": WAND_HOCH,
            "wand_niedrig": WAND_NIEDRIG, "aorta": [[round(p.x, 2), round(p.y, 2), round(p.z, 2)] for p in path],
            "wand": [[round(math.degrees(a), 1), round(wand_hoehe(a), 1)] for a in [i * math.pi / 36 for i in range(72)]],
            "teich": [round(pool_r(i * math.pi / 36), 2) for i in range(72)],      # rim of the pool every 5 degrees
            # the step edges of the hollow (as build_becken): per step its upper and lower height and the edge radius every 5 degrees
            "stufen": [{"oben": z0, "unten": z1, "r": [round(r0 + 0.6 * noise.noise(Vector((math.cos(i * math.pi / 36) * 2.0,
                                                                                         math.sin(i * math.pi / 36) * 2.0, r0 * 0.3))), 2)
                                                         for i in range(72)]}
                       for (r0, z0), (r1, z1) in zip(STUFEN, STUFEN[1:])],
            # the chamber floor's height (m) on a 2 m grid from -84 to 84, row = x, column = y (the layout sets things on it)
            "boden": {"von": -84.0, "schritt": 2.0, "n": 85,
                      "z": [[round(boden_hoehe(-84.0 + 2.0 * i, -84.0 + 2.0 * j), 2) for j in range(85)] for i in range(85)]}}
    with open(os.path.join(OUT, "Herz_Plan.json"), "w", encoding="utf-8") as f:
        json.dump(data, f, indent=1)
    log("Plan geschrieben")


for name, build in BUILDERS.items():
    if NUR and name not in NUR:
        continue
    clear_scene()
    obj = build()
    export(obj)
plan()
log("fertig")
