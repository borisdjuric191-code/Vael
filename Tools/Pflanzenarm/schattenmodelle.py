"""
Nachbesserung der neun Tripo-Pflanzen vom 13.12.2026 (acht Schattenformen und die neue Schlotwinde): störende Teile weg,
Erdballen am Boden abgeschnitten, Farben berichtigt, Leuchtmasken, fertiger Export.

  blender -b --factory-startup -P Tools/Pflanzenarm/schattenmodelle.py -- <Name> [bild]

Liest Vael_Quellen/<Name>/02_tripo (Schlotwinde: 02_tripo_v2) und ändert dort nichts. Schreibt 04_export (Schlotwinde:
04_export_v2): SM_<Name>.fbx in Metern mit Ursprung auf Bodenhöhe und T_<Name>_{basecolor,glut,normal,roughness}.
Mit "bild" auch die Vorschau 05_vorschau/<Name>_{vorn,hinten}.png. Maße in den Regeln: Modell 1 hoch, vorn ist -Y, sRGB.
"""
import os
import shutil
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.kdtree import KDTree

ARG = sys.argv[sys.argv.index("--") + 1:]
NAME, BILD = ARG[0], "bild" in ARG
V2 = "_v2" if NAME == "Schlotwinde" else ""
BASIS = "C:/Projekte/Vael_Quellen/%s/" % NAME
TRIPO, OUT, VOR = BASIS + "02_tripo" + V2, BASIS + "04_export" + V2, BASIS + "05_vorschau" + V2
c = lambda h: np.array([int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)], np.float32)
weich = lambda x, a, b: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))


def rauschen(p, freq, oktaven=4, saat=7):
    """Weiches 3D-Rauschen 0..1 an den Punkten p (n, 3)"""
    tab = np.random.default_rng(saat).random((64, 64, 64), np.float32)
    summe, amp, ges = np.zeros(len(p), np.float32), 1.0, 0.0
    for _ in range(oktaven):
        q = p * freq + 11.3
        i = np.floor(q).astype(int)
        f = q - i
        f = f * f * (3 - 2 * f)
        w = np.zeros(len(p), np.float32)
        for dx in (0, 1):
            for dy in (0, 1):
                for dz in (0, 1):
                    g = np.abs(1 - dx - f[:, 0]) * np.abs(1 - dy - f[:, 1]) * np.abs(1 - dz - f[:, 2])
                    w += g * tab[(i[:, 0] + dx) % 64, (i[:, 1] + dy) % 64, (i[:, 2] + dz) % 64]
        summe += amp * w
        ges += amp
        amp *= 0.5
        freq *= 2.03
    return summe / ges


def hsv(rgb):
    mx, mn = rgb.max(-1), rgb.min(-1)
    d = mx - mn
    s = np.where(d > 1e-6, d, 1)
    r, g, b = rgb[:, 0], rgb[:, 1], rgb[:, 2]
    h = np.where(mx == r, ((g - b) / s) % 6, np.where(mx == g, 2 + (b - r) / s, 4 + (r - g) / s)) / 6
    return np.where(d > 1e-6, h, 0), np.where(mx > 1e-6, d / np.maximum(mx, 1e-6), 0), mx


def ton(h, mitte, breite):
    return np.clip(1.6 * (1 - np.abs((h - mitte + 0.5) % 1 - 0.5) / breite), 0, 1)


def verlauf(t, *farben):
    stufen = np.linspace(0, 1, len(farben))
    return np.stack([np.interp(t, stufen, [f[k] for f in farben]) for k in range(3)], -1).astype(np.float32)


def misch(a, b, m):
    return a * (1 - m[:, None]) + b * m[:, None]


def kugel(p, *mitte_radius):
    """1 in den Kugeln (x, y, z, r), weich nach außen"""
    m = np.zeros(len(p), np.float32)
    for x, y, z, r in mitte_radius:
        m = np.maximum(m, 1 - weich(np.linalg.norm(p - np.array([x, y, z], np.float32), axis=1), r * .8, r))
    return m


def russig(rgb, p, bis):
    """Grelle Ziegelbrocken im Boden: verrußt statt orange"""
    h, s, v = hsv(rgb)
    m = ton(h, .03, .07) * weich(s, .45, .6) * weich(v, .2, .35) * (1 - weich(p[:, 2], bis - .03, bis))
    n = rauschen(p, 40)
    return misch(rgb, verlauf(np.clip(v * .8 + (n - .5), 0, 1), c("120c0c"), c("3a2420"), c("6b3a2c")), m)


# ---- Regeln je Pflanze: farbe(rgb, p) -> rgb, glut (0..1); form(bm, farbe_je_punkt) ändert das Netz

def schwelklee(rgb, p):
    h, s, v = hsv(rgb)
    rgb = russig(rgb, p, .155)
    n, fein = rauschen(p, 24), rauschen(p, 85, 3, 3)
    rot = ton(h, .99, .07) * weich(s, .45, .62) * weich(v, .22, .42) * weich(p[:, 2], .17, .22)
    blatt = rot * (1 - weich(p[:, 2], .60, .64))
    knospe = rot * weich(p[:, 2], .60, .64)
    heiss = verlauf(np.clip(v * 1.3 + (n - .5) * .8, 0, 1), c("3a0a08"), c("8c1c0c"), c("d8541c"))
    rgb = misch(rgb, heiss, blatt * .75)
    return rgb, np.clip(blatt * weich(n, .46, .64) * (.4 + .7 * fein) + knospe * .65 * weich(v, .3, .6), 0, 1)


def schwelklee_form(bm, farbe):
    # die zwei Spielzeugschlote werden zu flachen Aschebrocken im Hügel
    h, s, v = hsv(farbe)
    co = np.array([k.co for k in bm.verts], np.float32)
    nah = lambda r: np.logical_or.reduce([np.hypot(co[:, 0] - x, co[:, 1] - y) < r + e for x, y, e in ((-.13, .0, .0), (.208, -.116, -.01))])
    ziegel = (np.abs((h - .03 + .5) % 1 - .5) < .04) & (s > .5) & (v > .35) & (co[:, 2] < .15) & nah(.062)
    ziegel = wachsen(bm, ziegel, 4) & (co[:, 2] < .15) & nah(.07)
    huegel = lambda r: np.interp(r, [0, .1, .2, .3, .34], [.125, .095, .055, .02, .004])
    for k in np.nonzero(ziegel)[0]:
        x, y, z = co[k]
        b = huegel(np.hypot(x, y)) - .012
        bm.verts[k].co.z = min(z, b + max(z - b, 0) * .08)
    print("[Schattenmodelle] Ziegelpunkte", ziegel.sum())


def schwarzmohn(rgb, p):
    h, s, v = hsv(rgb)
    n = rauschen(p, 40)
    lila = ton(h, .78, .12) * weich(s, .25, .4) * weich(v, .25, .45)
    herz = lila * kugel(p, (.025, -.19, .78, .10))
    spalt = lila * kugel(p, (-.195, -.06, .51, .085), (.245, -.04, .565, .085)) * weich(s, .35, .5)
    return rgb, np.clip(herz * .45 * weich(n, .35, .6) + spalt * .7, 0, 1)


def schwarzmohn_form(bm, farbe):
    # der Stängel, der hinter der Blüte ins Leere ragt
    weg = [k for k in bm.verts if .44 < k.co.z < .80 and k.co.y > .045 and abs(k.co.x - STUMPF(k.co.z)[0]) < .022 and abs(k.co.y - STUMPF(k.co.z)[1]) < .022]
    print("[Schattenmodelle] Stumpfpunkte", len(weg), "bis", max([k.co.z for k in weg] or [0]))
    bmesh.ops.delete(bm, geom=weg, context="VERTS")


STUMPF = lambda z: (np.interp(z, [.45, .785], [.083, .096]), np.interp(z, [.45, .785], [.082, .07]))


def faulblatt(rgb, p):
    h, s, v = hsv(rgb)
    n = rauschen(p, 22)
    saft = ton(h, .71, .09) * weich(s, .28, .42) * weich(v, .25, .42) * weich(p[:, 2], .16, .24)
    return rgb, np.clip(saft * .25 * weich(n, .38, .62), 0, 1)


def fluesterhalm(rgb, p):
    h, s, v = hsv(rgb)
    rgb = russig(rgb, p, .20)
    rot = ton(h, .94, .08) * weich(s, .4, .58) * weich(v, .18, .34) * weich(p[:, 2], .72, .78)
    return rgb, np.clip(rot * (.04 + .3 * weich(v, .3, .62) * weich(rauschen(p, 60), .42, .62)), 0, 1)


def blutrose(rgb, p):
    h, s, v = hsv(rgb)
    n, fein = rauschen(p, 22), rauschen(p, 80, 3, 3)
    grau = (1 - weich(s, .18, .32)) * weich(p[:, 2], .33, .37) * (1 - weich(p[:, 2], .83, .88))
    t = np.clip(v * 1.35 + (n - .5) * .45, 0, 1)
    blatt = verlauf(t, c("0c0610"), c("28122c"), c("4a1c3c"), c("8a3246"))
    rgb = misch(rgb, blatt, grau)
    rgb = misch(rgb, rgb * np.array([1.0, .55, .62], np.float32), weich(fein, .58, .68) * grau * .8)
    d = np.linalg.norm(p - np.array(HERZ, np.float32), axis=1)
    rot = ton(h, .97, .06) * weich(s, .55, .72)
    herz = rot * (1 - weich(d, .03, .14)) * weich(p[:, 2], .6, .65)
    tropfen = rot * weich(v, .35, .5) * weich(p[:, 2], .58, .61) * (1 - weich(p[:, 2], .68, .70))
    return rgb, np.clip(herz * (.05 + .33 * weich(v, .4, .85)) + tropfen * .3, 0, 1)


HERZ = (0, -.10, .83)


def gallstern(rgb, p):
    h, s, v = hsv(rgb)
    rgb = russig(rgb, p, .1)
    gelb = ton(h, .115, .05) * weich(s, .5, .7) * weich(v, .5, .7) * weich(p[:, 2], .55, .6)
    return rgb, np.clip(gelb * .12, 0, 1)


def wundtrieb(rgb, p):
    h, s, v = hsv(rgb)
    rgb = russig(rgb, p, .14)
    n, fein = rauschen(p, 26), rauschen(p, 90, 3, 3)
    geripp = (1 - weich(s, .16, .26)) * weich(v, .3, .42) * weich(p[:, 2], .68, .70) * weich(p[:, 0], .0, .03)
    rgb = misch(rgb, verlauf(np.clip(v * .9 + (n - .5) * .9, 0, 1), c("120a10"), c("35202e"), c("6b4238"), c("96683e")), geripp)
    gold = ton(h, .11, .05) * weich(s, .45, .6) * weich(p[:, 2], .55, .6)                                  # welkes Gold etwas tiefer
    rgb = misch(rgb, rgb * np.array([.82, .66, .55], np.float32), gold)
    wunde = ton(h, .965, .07) * weich(s, .5, .68) * weich(v, .25, .42) * weich(p[:, 2], .15, .2) * (1 - weich(p[:, 2], .60, .64))
    return rgb, np.clip(wunde * (.12 + .5 * weich(fein, .45, .7) * weich(v, .3, .6)), 0, 1)


def wuergwinde(rgb, p):
    h, s, v = hsv(rgb)
    schlund = ton(h, .965, .06) * weich(s, .6, .78) * weich(v, .3, .5) * weich(p[:, 2], .58, .62)
    n = rauschen(p, 14)
    stein = ton(h, .03, .06) * weich(s, .35, .5) * (1 - weich(p[:, 2], .62, .66))
    rgb = misch(rgb, rgb * np.array([.72, .62, .6], np.float32), stein * weich(n, .4, .6))
    return rgb, np.clip(schlund * (.12 + .4 * weich(v, .4, .75) * weich(rauschen(p, 30), .3, .65)), 0, 1)


def schlotwinde(rgb, p):
    h, s, v = hsv(rgb)
    orange = ton(h, .055, .035) * weich(s, .65, .78) * weich(v, .5, .65) * weich(p[:, 2], .25, .3)
    return rgb, np.clip(orange * .22, 0, 1)


def schlotwinde_form(bm, farbe):
    # die Lampionfrüchte liegen auf dem Boden auf, statt mit dem Erdballen zu versinken
    # jede Frucht wird als Ganzes gehoben, ihr Stiel geht weich mit
    h, sa, v = hsv(farbe)
    co = np.array([k.co for k in bm.verts], np.float32)
    frucht = np.nonzero((ton(h, .05, .04) > .5) & (sa > .5) & (v > .4) & (co[:, 2] < .17) & (np.hypot(co[:, 0], co[:, 1]) > .13))[0]
    baum = KDTree(len(frucht))
    for i, k in enumerate(frucht):
        baum.insert(co[k], i)
    baum.balance()
    hub, offen = np.full(len(frucht), -1.0, np.float32), set(range(len(frucht)))
    while offen:
        stapel = [offen.pop()]
        gruppe = list(stapel)
        while stapel:
            for _, i, _ in baum.find_range(co[frucht[stapel.pop()]], .012):
                if i in offen:
                    offen.remove(i)
                    stapel.append(i)
                    gruppe.append(i)
        punkte = co[frucht[gruppe]]
        hub[gruppe] = max(0, .078 - punkte[:, 2].min()) if len(gruppe) > 60 else 0
        if len(gruppe) > 60:
            print("[Schattenmodelle] Frucht", len(gruppe), punkte.mean(0).round(3), "gehoben", hub[gruppe[0]].round(3))
    stiel = ~((ton(h, .0, .5) > 0) & (v < .22))                             # der dunkle Erdballen bleibt liegen
    for k in bm.verts:
        _, i, d = baum.find(k.co)
        if co[k.index, 2] < .3 and (stiel[k.index] or d < .01):
            k.co.z += float(hub[i]) * (1 - float(weich(d, .012, .085)))


# boden: Höhe im Modell, an der später die Erde steht; darunter bleibt nur ein schmaler Rand
PLAN = {
    "Schwelklee": dict(farbe=schwelklee, form=schwelklee_form, boden=.03, cm=45, glut="ff4a14"),
    "Schwarzmohn": dict(farbe=schwarzmohn, form=schwarzmohn_form, boden=.165, cm=90, glut="a860e0"),
    "Faulblatt": dict(farbe=faulblatt, boden=.03, cm=60, glut="7a4ad0"),
    "Fluesterhalm": dict(farbe=fluesterhalm, boden=.15, cm=130, glut="c01838"),
    "Blutrose": dict(farbe=blutrose, boden=.055, cm=85, glut="ff1428"),
    "Gallstern": dict(farbe=gallstern, boden=.022, cm=95, glut="e8a020"),
    "Wundtrieb": dict(farbe=wundtrieb, boden=.03, cm=70, glut="d81430"),
    "Wuergwinde": dict(farbe=wuergwinde, boden=.02, cm=150, glut="ff1030"),
    "Schlotwinde": dict(farbe=schlotwinde, form=schlotwinde_form, boden=.072, cm=150, glut="ff6a10"),
}


def wachsen(bm, auswahl, ringe):
    """Auswahl um Nachbarringe erweitern, über die aufgetrennten UV-Nähte hinweg"""
    orte = {}
    for k in bm.verts:
        orte.setdefault(tuple(round(x, 5) for x in k.co), []).append(k.index)
    for _ in range(ringe):
        neu = auswahl.copy()
        for i in np.nonzero(auswahl)[0]:
            for e in bm.verts[i].link_edges:
                neu[orte[tuple(round(x, 5) for x in e.other_vert(bm.verts[i]).co)]] = True
        auswahl = neu
    return auswahl


def ortskarte(me, n):
    """Für jeden Bildpunkt der Textur der Ort auf dem Modell; der Rand wird mitgefüllt"""
    karte = np.full((n, n, 3), np.nan, np.float32)
    me.calc_loop_triangles()
    uv = np.empty(len(me.loops) * 2, np.float32)
    me.uv_layers.active.data.foreach_get("uv", uv)
    uv = uv.reshape(-1, 2) * n - .5
    co = np.array([v.co for v in me.vertices], np.float32)
    for t in me.loop_triangles:
        a, b, d = uv[list(t.loops)]
        x0, y0 = np.maximum(np.floor(np.minimum(np.minimum(a, b), d)).astype(int) - 2, 0)
        x1, y1 = np.minimum(np.ceil(np.maximum(np.maximum(a, b), d)).astype(int) + 3, n)
        det = (b[1] - d[1]) * (a[0] - d[0]) + (d[0] - b[0]) * (a[1] - d[1])
        if abs(det) < 1e-9 or x1 <= x0 or y1 <= y0:
            continue
        X, Y = np.meshgrid(np.arange(x0, x1), np.arange(y0, y1))
        u = ((b[1] - d[1]) * (X - d[0]) + (d[0] - b[0]) * (Y - d[1])) / det
        w = ((d[1] - a[1]) * (X - d[0]) + (a[0] - d[0]) * (Y - d[1])) / det
        q = 1 - u - w
        puffer = 2.5 * max(np.linalg.norm(a - b), np.linalg.norm(b - d), np.linalg.norm(a - d)) / abs(det)
        feld = karte[y0:y1, x0:x1]
        innen = (u >= -1e-3) & (w >= -1e-3) & (q >= -1e-3)
        nah = (u >= -puffer) & (w >= -puffer) & (q >= -puffer) & np.isnan(feld[..., 0])
        k = innen | nah
        i, j, l = t.vertices
        feld[k] = (u[..., None] * co[i] + w[..., None] * co[j] + q[..., None] * co[l])[k]
    return karte


def bild(name, daten, pfad):
    n = daten.shape[0]
    im = bpy.data.images.new(name, n, n)
    im.pixels.foreach_set(np.concatenate([daten, np.ones((n, n, 1), np.float32)], -1).astype(np.float32).ravel())
    im.filepath_raw, im.file_format = pfad, "PNG"
    im.save()
    return im


os.makedirs(OUT, exist_ok=True)
plan = PLAN[NAME]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath="%s/%s.fbx" % (TRIPO, NAME))
sc = bpy.context.scene
ob = max([o for o in sc.objects if o.type == "MESH"], key=lambda o: len(o.data.vertices))
me = ob.data
me.transform(ob.matrix_world)
ob.parent, ob.matrix_world = None, Matrix()
for o in [o for o in sc.objects if o is not ob]:
    bpy.data.objects.remove(o)
ob.name = me.name = "SM_" + NAME

quelle = bpy.data.images.load("%s/%s.fbm/%s_basecolor.jpg" % (TRIPO, NAME, NAME))
n = quelle.size[0]
px = np.empty(n * n * 4, np.float32)
quelle.pixels.foreach_get(px)
px = px.reshape(n, n, 4)[..., :3]
ort = ortskarte(me, n)                                                      # Orte vor dem Verformen: so gelten die Regeln
da = ~np.isnan(ort[..., 0])
neu, glut = px.copy(), np.zeros((n, n), np.float32)
neu[da], glut[da] = plan["farbe"](px[da], ort[da])
b_farbe = bild("farbe", np.clip(neu, 0, 1), "%s/T_%s_basecolor.png" % (OUT, NAME))
b_glut = bild("glut", np.repeat(np.clip(glut, 0, 1)[..., None], 3, -1), "%s/T_%s_glut.png" % (OUT, NAME))
for art in ("normal", "roughness"):
    shutil.copy("%s/%s.fbm/%s_%s.jpg" % (TRIPO, NAME, NAME, art), "%s/T_%s_%s.jpg" % (OUT, NAME, art))

bm = bmesh.new()
bm.from_mesh(me)
bm.verts.ensure_lookup_table()
bm.verts.index_update()
if plan.get("form"):
    uvl = bm.loops.layers.uv.active
    farbe = np.zeros((len(bm.verts), 3), np.float32)
    for k in bm.verts:
        if k.link_loops:
            u = k.link_loops[0][uvl].uv
            farbe[k.index] = px[min(int(u.y % 1 * n), n - 1), min(int(u.x % 1 * n), n - 1)]
    plan["form"](bm, farbe)
tief = plan["boden"]
bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, max(tief - .05, .004)), plane_no=(0, 0, 1),
                       clear_inner=True)
bm.to_mesh(me)
bm.free()
oben = max(v.co.z for v in me.vertices)
mass = plan["cm"] / 100 / (oben - tief)
me.transform(Matrix.Scale(mass, 4) @ Matrix.Translation((0, 0, -tief)))
me.update()

bpy.context.view_layer.objects.active = ob
ob.select_set(True)
me.calc_loop_triangles()
if len(me.loop_triangles) > 60000:
    mod = ob.modifiers.new("Budget", "DECIMATE")
    mod.ratio = 60000 / len(me.loop_triangles)
    bpy.ops.object.modifier_apply(modifier=mod.name)

mat = bpy.data.materials.new("M_" + NAME)
me.materials.clear()
me.materials.append(mat)
mat.use_nodes = True
nt = mat.node_tree
bsdf = nt.nodes["Principled BSDF"]


def tex(im, daten=True):
    t = nt.nodes.new("ShaderNodeTexImage")
    t.image = im
    if daten:
        im.colorspace_settings.name = "Non-Color"
    return t.outputs[0]


nt.links.new(tex(b_farbe, False), bsdf.inputs["Base Color"])
nt.links.new(tex(bpy.data.images.load("%s/T_%s_roughness.jpg" % (OUT, NAME))), bsdf.inputs["Roughness"])
nm = nt.nodes.new("ShaderNodeNormalMap")
nt.links.new(tex(bpy.data.images.load("%s/T_%s_normal.jpg" % (OUT, NAME))), nm.inputs["Color"])
nt.links.new(nm.outputs[0], bsdf.inputs["Normal"])
bpy.ops.export_scene.fbx(filepath="%s/SM_%s.fbx" % (OUT, NAME), use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                         apply_scale_options="FBX_SCALE_ALL", bake_anim=False, mesh_smooth_type="FACE")
me.calc_loop_triangles()
print("[Schattenmodelle] %s: %d Dreiecke, %.0f cm, Glut %.2f %% der Textur" % (NAME, len(me.loop_triangles), plan["cm"], (glut[da] > .25).mean() * 100))

if BILD:
    os.makedirs(VOR, exist_ok=True)
    m = nt.nodes.new("ShaderNodeVectorMath")
    m.operation = "SCALE"
    m.inputs[0].default_value = [((x + .055) / 1.055) ** 2.4 if x > .04045 else x / 12.92 for x in c(plan["glut"])]
    nt.links.new(tex(b_glut), m.inputs["Scale"])
    nt.links.new(m.outputs[0], bsdf.inputs["Emission Color"])
    bsdf.inputs["Emission Strength"].default_value = 1.2
    H, B = plan["cm"] / 100, max(ob.dimensions.x, ob.dimensions.y)
    bpy.ops.mesh.primitive_plane_add(size=40)
    bo = bpy.data.materials.new("Asche")
    bo.use_nodes = True
    k, bb = bo.node_tree.nodes, bo.node_tree.nodes["Principled BSDF"]
    ns, cr, bu, tc = k.new("ShaderNodeTexNoise"), k.new("ShaderNodeValToRGB"), k.new("ShaderNodeBump"), k.new("ShaderNodeTexCoord")
    ns.inputs["Scale"].default_value, ns.inputs["Detail"].default_value = 14, 12
    cr.color_ramp.elements[0].color, cr.color_ramp.elements[1].color = (.03, .026, .023, 1), (.13, .112, .098, 1)
    lk = bo.node_tree.links.new
    lk(tc.outputs["Object"], ns.inputs["Vector"]), lk(ns.outputs[0], cr.inputs[0]), lk(cr.outputs[0], bb.inputs["Base Color"])
    lk(ns.outputs[0], bu.inputs["Height"]), lk(bu.outputs[0], bb.inputs["Normal"])
    bu.inputs["Distance"].default_value, bb.inputs["Roughness"].default_value = .01, .95
    bpy.context.object.data.materials.append(bo)
    sc.render.engine, sc.cycles.samples, sc.cycles.use_denoising = "CYCLES", 64, True
    w = bpy.data.worlds.new("W")
    sc.world, w.use_nodes = w, True
    w.node_tree.nodes["Background"].inputs[0].default_value = (.34, .33, .34, 1)
    kam = bpy.data.cameras.new("k")
    ko = bpy.data.objects.new("k", kam)
    sc.collection.objects.link(ko)
    sc.camera, kam.lens = ko, 60
    halter = bpy.data.objects.new("h", None)
    sc.collection.objects.link(halter)
    ko.parent = halter
    for kraft, farbe, dreh in ((4.2, (1, .9, .78), (.75, .15, -.75)), (2.4, (.7, .8, 1), (-1.0, 0, .4))):
        l = bpy.data.lights.new("l", "SUN")
        l.energy, l.color, l.angle = kraft, farbe, .08
        lo = bpy.data.objects.new("l", l)
        lo.rotation_euler, lo.parent = dreh, halter
        sc.collection.objects.link(lo)
    d = Vector((0, -1, .28)).normalized()
    ko.location = Vector((0, 0, H * .48)) + d * max(B / 24 * 60 * 1.12, H / 30 * 60 * 1.12)
    ko.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
    sc.render.resolution_x, sc.render.resolution_y = 800, 1000
    sc.view_settings.view_transform, sc.view_settings.look = "AgX", "AgX - Medium High Contrast"
    for seite, grad in (("vorn", 0), ("hinten", 3.14159)):
        halter.rotation_euler.z = grad
        sc.render.filepath = "%s/%s_%s.png" % (VOR, NAME, seite)
        bpy.ops.render.render(write_still=True)
