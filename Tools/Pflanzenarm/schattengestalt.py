"""
Schattenformen der Aschenmark-Pflanzen mit eigener Gestalt (Boris 13.12.2026): nicht nur umgefärbt, auch verformt
(welke Blätter, hängender Kopf, sackende Kelche), alles aus dem vorhandenen Modell, ohne Tripo.

  blender -b --factory-startup -P Tools/Pflanzenarm/schattengestalt.py -- <Name> <Ausgabeordner>

Liest Vael_Quellen/<Name>/04_export. Schreibt T_<Name>_Schatten_basecolor.png, T_<Name>_Schatten_glut.png (Leuchtmaske),
SM_<Name>_Schatten.fbx und die Vorschau <Name>_Licht_und_Schatten.png. Farben sind sRGB, Maße Meter, vorn ist -Y.
"""
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

NAME, OUT = sys.argv[sys.argv.index("--") + 1:][:2]
QUELLE = "C:/Projekte/Vael_Quellen/%s/04_export/SM_%s.fbx" % (NAME, NAME)
os.makedirs(OUT, exist_ok=True)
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
    """Helligkeit der alten Textur -> neue Farbe, die gemalten Feinheiten bleiben"""
    stufen = np.linspace(0, 1, len(farben))
    return np.stack([np.interp(t, stufen, [f[k] for f in farben]) for k in range(3)], -1).astype(np.float32)


def misch(a, b, m):
    return a * (1 - m[:, None]) + b * m[:, None]


# ---- Gestaltung je Pflanze: farben(rgb, pos) -> rgb, glut (0..1), rau; form(co) -> co

def schwelklee(rgb, p):
    h, s, v = hsv(rgb)
    n, fein = rauschen(p, 26), rauschen(p, 90, 3, 3)
    blatt = ton(h, 0.42, 0.10) * weich(s, .25, .45) * weich(p[:, 2], .02, .06)
    rand = ton(h, 0.10, 0.075) * weich(s, .5, .7) * weich(v, .45, .65)
    aus = verlauf(np.clip(v * 1.1, 0, 1), c("0a0809"), c("2a2422"), c("6a5e58"))                     # Erde: kalte Asche
    aus = misch(aus, verlauf(np.clip(v * 1.25 + (n - .5) * .5, 0, 1), c("0c070c"), c("3a1a34"), c("7a3a5a")), blatt)
    riss = weich(1 - np.abs(fein - .5) * 2, .95, .995) * blatt * weich(n, .52, .64)                       # Glutadern im Blatt
    stiel = rand * weich(p[:, 2], .27, .31)                                                               # die Flammenknospen
    saum = rand * (1 - stiel)
    aus = misch(aus, verlauf(np.clip(v + (n - .5), 0, 1), c("140608"), c("5c120e"), c("d04a18")), saum)
    aus = misch(aus, verlauf(np.clip(v * .9 + (fein - .5), 0, 1), c("0e080c"), c("2c1826"), c("6a3448")), stiel)
    aus = misch(aus, np.broadcast_to(c("d83a1a"), aus.shape), riss)
    return aus, np.clip(saum * weich(n, .50, .66) * weich(v, .6, .85) + riss * .8 + stiel * .7 * weich(fein, .60, .72), 0, 1), .75


def schwelklee_form(co):
    r = np.hypot(co[:, 0], co[:, 1])
    oben = weich(co[:, 2], .05, .14) * (1 - weich(co[:, 2], .27, .33))
    n = np.stack([rauschen(co, 14, 2, k) - .5 for k in (1, 2, 3)], -1)
    co[:, 2] -= oben * weich(r, .06, .26) * .075                           # Blätter hängen nach außen herab
    co += n * np.array([.05, .05, .04]) * oben[:, None]                     # und rollen sich ein
    k = weich(co[:, 2], .26, .42)                                           # die erloschenen Dochte neigen sich
    co[:, 0] += k * k * .05 + k * k * .25 * co[:, 0]
    co[:, 1] -= k * k * .05
    co[:, 2] -= k * .03
    return co


def schwarzmohn(rgb, p):
    h, s, v = hsv(rgb)
    n, fein = rauschen(p, 9), rauschen(p, 60, 3, 3)
    bluete = np.clip(ton(h, 0.04, 0.12) + ton(h, .97, .05), 0, 1) * weich(s, .5, .7) * weich(p[:, 2], .38, .46)
    hell = (weich(v, .9, .99) * ton(h, 0.12, 0.05) > .5) & (p[:, 2] > .4)
    herz = np.median(p[hell], 0)                                            # die Mitte der Blüte
    gelb = weich(v, .7, .9) * ton(h, 0.10, 0.07) * (1 - weich(np.linalg.norm(p - herz, axis=1), .055, .125)) * weich(p[:, 2], .4, .5)
    gruen = ton(h, 0.36, 0.17) * weich(s, .2, .4) * (1 - bluete)
    boden = 1 - weich(p[:, 2], .05, .12)
    aus = verlauf(np.clip(v * 1.1, 0, 1), c("0a0809"), c("2a2422"), c("6a5e58"))
    # Seide: fast schwarz, im Streiflicht pflaumenblau, an den hellen Falten weinrot
    aus = misch(aus, verlauf(np.clip((v - .45) * 1.5 + (n - .5) * .45, 0, 1), c("07050b"), c("140a1c"), c("2e1030"), c("74183c")), bluete)
    aus = misch(aus, verlauf(np.clip(v * 1.3, 0, 1), c("0a0f12"), c("1e3036"), c("5a6a70")), gruen * (1 - boden))
    kapsel = gruen * weich(p[:, 2], .42, .5)
    aus = misch(aus, verlauf(np.clip(v * 1.3 + (fein - .5) * .6, 0, 1), c("16101e"), c("4a3a66"), c("b4a0c8")), kapsel)
    aus = misch(aus, verlauf(np.clip((v - .7) * 3 + (fein - .5) * .4, 0, 1), c("6a4a78"), c("cbb0d8"), c("f4e8f0")), gelb)
    return aus, np.clip(gelb * .55, 0, 1), .42


def schwarzmohn_form(co):
    # der ganze obere Trieb nickt nach vorn, der Kopf hängt wie eingeschlafen
    z0, z1, w = .36, .72, math.radians(46)
    t = np.clip((co[:, 2] - z0) / (z1 - z0), 0, 1)
    a = t * t * (3 - 2 * t) * w
    y, dz = co[:, 1].copy(), co[:, 2] - z0
    m = co[:, 2] > z0
    co[m, 1] = (y * np.cos(a) - dz * np.sin(a) * .9)[m]
    co[m, 2] = (z0 + dz * np.cos(a) * .95 + y * np.sin(a))[m]
    n = np.stack([rauschen(co, 11, 2, k) - .5 for k in (1, 2, 3)], -1)
    co += n * .022 * weich(co[:, 2], .12, .3)[:, None]                       # knittrig, welk
    return co


def faulblatt(rgb, p):
    h, s, v = hsv(rgb)
    n, fein = rauschen(p, 10), rauschen(p, 55, 4, 3)
    blau = ton(h, 0.54, 0.10) * weich(s, .3, .5)
    wasser = blau * weich(v, .78, .9) * (1 - weich(s, .62, .78)) * weich(p[:, 2], .2, .26)
    saum = blau * weich(v, .6, .75) * weich(s, .5, .65) * (1 - wasser) * ton(h, .495, .035)
    aus = verlauf(np.clip(v * 1.1, 0, 1), c("0a0809"), c("2a2422"), c("6a5e58"))
    t = np.clip(v * 1.05 + (n - .5) * .5, 0, 1)
    aus = misch(aus, verlauf(t, c("0e060e"), c("2c1028"), c("561a3c"), c("8a3048")), blau)
    faul = weich(rauschen(p, 16, 4, 5), .57, .66) * blau * (1 - wasser)                                    # Faulstellen: Rost und Ocker
    aus = misch(aus, verlauf(np.clip(fein * 1.5 - .25, 0, 1), c("140b07"), c("5c3818"), c("a87a34")), faul)
    aus = misch(aus, verlauf(np.clip((v - .75) * 4 + (n - .5) * 1.2, 0, 1), c("1c0a28"), c("482460"), c("8a5ea0")), wasser)   # trüber Faultau
    aus = misch(aus, verlauf(np.clip(fein * 1.4 - .2, 0, 1), c("180609"), c("56121e"), c("94382a")), saum * .7)
    return aus, np.clip(wasser * weich(n, .4, .65), 0, 1) * .3, .34


def faulblatt_form(co):
    r = np.hypot(co[:, 0], co[:, 1])
    oben = weich(co[:, 2], .12, .25)
    co[:, 2] -= oben * weich(r, .08, .40) * .11                             # die Kelche sacken nach außen ab
    n = np.stack([rauschen(co, 9, 3, k) - .5 for k in (1, 2, 3)], -1)
    co += n * np.array([.07, .07, .075]) * oben[:, None]                    # Ränder verziehen sich
    return co


PLAN = {"Glimmklee": (schwelklee, schwelklee_form, "ff3a10"), "Funkenmohn": (schwarzmohn, schwarzmohn_form, "c890e8"),
        "Taublatt": (faulblatt, faulblatt_form, "8a4ac0")}


def ortskarte(me, n):
    """Für jeden Bildpunkt der Textur der Ort auf dem Modell (Meter); der Rand wird mitgefüllt"""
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


bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=QUELLE)
sc = bpy.context.scene
licht = max([o for o in sc.objects if o.type == "MESH"], key=lambda o: len(o.data.vertices))
licht.data.transform(licht.matrix_world)
licht.parent = None
licht.matrix_world = Matrix()
tief = min(v.co.z for v in licht.data.vertices)
licht.data.transform(Matrix.Translation((0, 0, -tief)))
farben, form, glutfarbe = PLAN[NAME]

quelle = next(i for i in bpy.data.images if "basecolor" in i.name)
n = quelle.size[0]
px = np.empty(n * n * 4, np.float32)
quelle.pixels.foreach_get(px)
px = px.reshape(n, n, 4)[..., :3]
ort = ortskarte(licht.data, n)
da = ~np.isnan(ort[..., 0])
neu, glut = px * .3, np.zeros((n, n), np.float32)
neu[da], glut[da], rau = farben(px[da], ort[da])
glut3 = np.repeat(glut[..., None], 3, -1)
b_farbe = bild("schatten", np.clip(neu, 0, 1), os.path.join(OUT, "T_%s_Schatten_basecolor.png" % NAME))
b_glut = bild("glut", np.clip(glut3, 0, 1), os.path.join(OUT, "T_%s_Schatten_glut.png" % NAME))
b_glut.colorspace_settings.name = "Non-Color"

schatten = licht.copy()
schatten.data = licht.data.copy()
schatten.name = "SM_%s_Schatten" % NAME
sc.collection.objects.link(schatten)
co = np.empty(len(schatten.data.vertices) * 3, np.float32)
schatten.data.vertices.foreach_get("co", co)
schatten.data.vertices.foreach_set("co", form(co.reshape(-1, 3).copy()).ravel())
schatten.data.update()

mat = licht.data.materials[0].copy()
mat.name = "M_%s_Schatten" % NAME
schatten.data.materials.clear()
schatten.data.materials.append(mat)
nt = mat.node_tree
bsdf = next(k for k in nt.nodes if k.type == "BSDF_PRINCIPLED")
for e in ("Base Color", "Roughness", "Metallic", "Emission Color"):
    for l in list(bsdf.inputs[e].links):
        nt.links.remove(l)
t = nt.nodes.new("ShaderNodeTexImage")
t.image = b_farbe
nt.links.new(t.outputs[0], bsdf.inputs["Base Color"])
g = nt.nodes.new("ShaderNodeTexImage")
g.image = b_glut
nt.links.new(g.outputs[0], bsdf.inputs["Emission Strength"]) if False else None
m = nt.nodes.new("ShaderNodeVectorMath")
m.operation = "SCALE"
m.inputs[0].default_value = [((x + .055) / 1.055) ** 2.4 if x > .04045 else x / 12.92 for x in c(glutfarbe)]
nt.links.new(g.outputs[0], m.inputs["Scale"])
nt.links.new(m.outputs[0], bsdf.inputs["Emission Color"])
bsdf.inputs["Emission Strength"].default_value = 1.3
bsdf.inputs["Roughness"].default_value = rau
bsdf.inputs["Metallic"].default_value = 0
for k in licht.data.materials[0].node_tree.nodes:
    if k.type == "BSDF_PRINCIPLED":
        k.inputs["Emission Strength"].default_value = 0

bpy.ops.object.select_all(action="DESELECT")
schatten.select_set(True)
bpy.context.view_layer.objects.active = schatten
bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, "SM_%s_Schatten.fbx" % NAME), use_selection=True, mesh_smooth_type="FACE")

# Vorschau: links Licht, rechts Schatten, auf Asche
mass = licht.dimensions
B, H = max(mass.x, schatten.dimensions.x, .5), max(mass.z, .5)
licht.location.x, schatten.location.x = -.62 * B, .62 * B
bpy.ops.mesh.primitive_plane_add(size=40, location=(0, 0, .015 * H))
bo = bpy.data.materials.new("Asche")
bo.use_nodes = True
bb = bo.node_tree.nodes["Principled BSDF"]
ns, cr, bu = bo.node_tree.nodes.new("ShaderNodeTexNoise"), bo.node_tree.nodes.new("ShaderNodeValToRGB"), bo.node_tree.nodes.new("ShaderNodeBump")
ns.inputs["Scale"].default_value, ns.inputs["Detail"].default_value = 14, 12
cr.color_ramp.elements[0].color, cr.color_ramp.elements[1].color = (.018, .015, .013, 1), (.085, .072, .062, 1)
tc = bo.node_tree.nodes.new("ShaderNodeTexCoord")
bo.node_tree.links.new(tc.outputs["Object"], ns.inputs["Vector"])
bo.node_tree.links.new(ns.outputs[0], cr.inputs[0])
bo.node_tree.links.new(cr.outputs[0], bb.inputs["Base Color"])
bo.node_tree.links.new(ns.outputs[0], bu.inputs["Height"])
bu.inputs["Distance"].default_value = .01
bo.node_tree.links.new(bu.outputs[0], bb.inputs["Normal"])
bb.inputs["Roughness"].default_value = .95
bpy.context.object.data.materials.append(bo)
sc.render.engine = "CYCLES"
sc.cycles.samples, sc.cycles.use_denoising = 128, True
w = bpy.data.worlds.new("W")
sc.world = w
w.use_nodes = True
w.node_tree.nodes["Background"].inputs[0].default_value = (.16, .15, .15, 1)
for typ, kraft, farbe, dreh in (("SUN", 3.2, (1, .88, .74), (.75, .15, -.75)), ("SUN", 1.6, (.7, .8, 1), (-1.0, 0, .4))):
    l = bpy.data.lights.new("l", typ)
    l.energy, l.color, l.angle = kraft, farbe, .08
    lo = bpy.data.objects.new("l", l)
    lo.rotation_euler = dreh
    sc.collection.objects.link(lo)
kam = bpy.data.cameras.new("k")
ko = bpy.data.objects.new("k", kam)
sc.collection.objects.link(ko)
sc.camera = ko
kam.lens = 60
ziel = Vector((0, 0, H * .47))
d = Vector((0, -1, .42)).normalized()
ko.location = ziel + d * max(B * 2.45 / 36 * 60 * 1.08, H * 1.25 / 20.25 * 60 * 1.1)
ko.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
sc.render.resolution_x, sc.render.resolution_y = 1600, 900
sc.view_settings.view_transform = "AgX"
sc.view_settings.look = "AgX - Medium High Contrast"
sc.render.filepath = os.path.join(OUT, "%s_Licht_und_Schatten.png" % NAME)
bpy.ops.render.render(write_still=True)
print("[Schattengestalt] fertig", NAME, "Glut %.3f" % glut[da].mean())
