"""Herz: the Tripo models (Boris + partner 16.12.2026: "die sehen alle tadellos aus ... durch die vorherigen ersetzen").

Reads Vael_Quellen/Herz/02_tripo/<Name>/<Name>.fbx (renamed Tripo exports), and writes 04_export/SM_HZ_<Name>.fbx:
  - real size (the Tripo model is 1 m on its longest side), standing on z = 0, centred, front turned from -Y to +X
  - fewer faces (Nanite in Unreal; the candles stand by the hundred)
  - candles: Tripo drew them unlit on purpose; a flame (slot 1 "Flamme", UV channel 1 U = 1 at the root .. 0 at the tip,
    as the old candles) is set on every wick tip. A wick tip = a dark texel that is the highest point around and has red wax
    just below it
  - the mirror: the dark glass becomes its own slot 1 "Spiegel" (UV channel 1 U = 0 at the frame .. 1 in the middle) for the
    portal material
  - the textures are copied to 04_export/Tripo/<Name>_<map>.jpg for BuildHerzTeile.py
  - mirrored in Y like herz_teile.export (Unreal turns +Y into -Y)

    blender.exe -b --factory-startup -P Tools/Herz/herz_tripo.py -- [nur=Name,Name] [bilder=<dir>]
"""
import bpy
import bmesh
import json
import math
import os
import shutil
import sys
import numpy as np
from mathutils import Vector, Matrix
from mathutils.kdtree import KDTree

QUELLE = "C:/Projekte/Vael_Quellen/Herz/02_tripo"
ZIEL = "C:/Projekte/Vael_Quellen/Herz/04_export"

# name: (side that gets the size, size m, faces, flame height m or 0, extra)
# KERZEN: candle radius (m) for the search of candle tops, lowest share of the height a flame may sit at, most flames
KERZEN = {
    "Kerze_Hoch": (0.25, 0.8, 1),
    "Kerze_Halb": (0.2, 0.5, 1),
    "Kerze_Stumpf": (0.2, 0.3, 1),
    "Kerzengruppe_Klein": (0.06, 0.2, 99),
    "Kerzengruppe_Gross": (0.06, 0.15, 99),
    "Kerzenaltar": (0.045, 0.75, 99),
    "Kerzenstaender": (0.07, 0.82, 9),
    "Wachskante": (0.1, 0.85, 8),
}
MODELLE = {
    "Kerze_Hoch": ("z", 1.6, 30000, 0.20, None),
    "Kerze_Halb": ("z", 0.75, 30000, 0.17, None),
    "Kerze_Stumpf": ("xy", 0.7, 20000, 0.15, None),
    "Kerzengruppe_Klein": ("xy", 1.2, 50000, 0.13, None),
    "Kerzengruppe_Gross": ("xy", 2.2, 90000, 0.13, None),
    "Kerzenaltar": ("xy", 2.0, 90000, 0.10, None),
    "Kerzenstaender": ("z", 2.6, 90000, 0.12, None),
    "Wachskante": ("xy", 2.6, 60000, 0.10, None),
    "Spiegel_mit_Stufen": ("z", 8.5, 150000, 0.0, "glas"),
    "Verhuellte_Liegend": ("xy", 2.4, 120000, 0.0, None),
}

args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
opts = dict(a.split("=", 1) for a in args if "=" in a)
NUR = set(opts["nur"].split(",")) if "nur" in opts else None
BILDER = opts.get("bilder")


def log(t):
    print("TRIPO " + t, flush=True)


def lade_bild(path):
    img = bpy.data.images.load(path)
    w, h = img.size
    px = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(px)
    return px.reshape(h, w, 4)[:, :, :3], w, h


def farben_je_vertex(obj, px, w, h):
    """Mean texel colour per vertex (sampled at its loops' UVs)"""
    me = obj.data
    uv = np.empty(len(me.loops) * 2, dtype=np.float32)
    me.uv_layers[0].data.foreach_get("uv", uv)
    uv = uv.reshape(-1, 2)
    vi = np.empty(len(me.loops), dtype=np.int64)
    me.loops.foreach_get("vertex_index", vi)
    x = np.clip((uv[:, 0] % 1.0) * (w - 1), 0, w - 1).astype(np.int64)
    y = np.clip((uv[:, 1] % 1.0) * (h - 1), 0, h - 1).astype(np.int64)
    col = px[y, x]
    out = np.zeros((len(me.vertices), 3), dtype=np.float64)
    cnt = np.zeros(len(me.vertices))
    np.add.at(out, vi, col)
    np.add.at(cnt, vi, 1)
    return out / np.maximum(cnt, 1)[:, None]


def dochte(obj, col, name):
    """Flame places in the scaled model (m): wick tips (a dark texel, the highest point around, red wax just below), then the
    tops of candles that show no wick (the highest red point within a candle radius)"""
    radius, zmin_anteil, most = KERZEN[name]
    me = obj.data
    co = np.empty(len(me.vertices) * 3)
    me.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3)
    zmin = co[:, 2].min() + zmin_anteil * (co[:, 2].max() - co[:, 2].min())
    lum = col.max(axis=1)
    dunkel = lum < 0.16
    rot = (col[:, 0] > 0.18) & (col[:, 0] > 2.2 * col[:, 1])
    kd2 = KDTree(len(co))           # flat (z = 0) for XY neighbourhoods
    for i, c in enumerate(co):
        kd2.insert((c[0], c[1], 0.0), i)
    kd2.balance()
    order = np.argsort(-co[:, 2])
    tips = []
    g = max(0.012, radius * 0.2)

    def frei(p, abstand):
        return all((p[0] - t[0]) ** 2 + (p[1] - t[1]) ** 2 > abstand ** 2 for t in tips)

    for i in order:                  # wicks
        p = co[i]
        if p[2] < zmin:
            break
        if not dunkel[i] or not frei(p, 2.0 * radius):
            continue
        if any(co[j][2] > p[2] + 1e-4 for _, j, _ in kd2.find_range((p[0], p[1], 0.0), g)):
            continue
        wachs = [j for _, j, _ in kd2.find_range((p[0], p[1], 0.0), 4.0 * g) if rot[j] and p[2] - 8 * g < co[j][2] < p[2] - 0.2 * g]
        if len(wachs) < 6:
            continue
        tips.append(Vector(p))
    for i in order:                  # candle tops without a wick
        p = co[i]
        if p[2] < zmin:
            break
        if not rot[i] or not frei(p, 1.6 * radius):
            continue
        if any(co[j][2] > p[2] + 1e-4 and not dunkel[j] for _, j, _ in kd2.find_range((p[0], p[1], 0.0), radius)):
            continue                 # (a wick standing above does not count)
        tips.append(Vector(p) + Vector((0, 0, 0.01)))
    if len(tips) > most:             # keep the ones nearest the middle
        tips.sort(key=lambda t: t.x * t.x + t.y * t.y)
        tips = tips[:most]
    return tips


def flamme(bm, uv1, spitze, hoehe, slot):
    """A teardrop flame standing on the wick tip; UV1 U = 1 at the root .. 0 at the tip"""
    rows = []
    n = 8
    for k in range(1, 8):
        v = k / 8
        rr = hoehe * 0.3 * math.sin(math.pi * v ** 0.7) * (1 - v * 0.3)
        rows.append([bm.verts.new(spitze + Vector((math.cos(2 * math.pi * i / n) * rr, math.sin(2 * math.pi * i / n) * rr,
                                                    hoehe * 0.05 + v * hoehe))) for i in range(n)])
    top = bm.verts.new(spitze + Vector((0, 0, hoehe * 1.08)))
    bot = bm.verts.new(spitze + Vector((0, 0, hoehe * 0.02)))
    faces = []
    for j in range(len(rows) - 1):
        for i in range(n):
            f = bm.faces.new((rows[j][i], rows[j][(i + 1) % n], rows[j + 1][(i + 1) % n], rows[j + 1][i]))
            faces.append((f, [1 - j / 7, 1 - j / 7, 1 - (j + 1) / 7, 1 - (j + 1) / 7]))
    for i in range(n):
        f = bm.faces.new((rows[-1][i], rows[-1][(i + 1) % n], top))
        faces.append((f, [1 - 6 / 7, 1 - 6 / 7, 0.0]))
        f = bm.faces.new((rows[0][(i + 1) % n], rows[0][i], bot))
        faces.append((f, [1.0, 1.0, 1.0]))
    for f, us in faces:
        f.material_index = slot
        f.smooth = True
        for loop, u in zip(f.loops, us):
            loop[uv1].uv = (u, 0.0)


def glas(obj, col):
    """The dark glass of the mirror: front-facing (+X after the turn), above the steps, dark red, inside the frame"""
    me = obj.data
    lo = Vector([min(v.co[i] for v in me.vertices) for i in range(3)])
    hi = Vector([max(v.co[i] for v in me.vertices) for i in range(3)])
    zmin = lo.z + 0.22 * (hi.z - lo.z)
    sel = []
    for p in me.polygons:
        c = p.center
        if p.normal.x < 0.75 or c.z < zmin:
            continue
        rgb = sum((col[v] for v in p.vertices), np.zeros(3)) / len(p.vertices)
        if rgb.max() > 0.35 or rgb[0] < 1.3 * rgb[2]:
            continue
        sel.append(p.index)
    # the glass is one big face region: keep the faces near the biggest cluster's centre
    if not sel:
        return 0
    cs = np.array([me.polygons[i].center for i in sel])
    mid = np.median(cs, axis=0)
    ay = np.percentile(np.abs(cs[:, 1] - mid[1]), 97)
    az = np.percentile(np.abs(cs[:, 2] - mid[2]), 97)
    uv1 = me.uv_layers["UV1"]
    n = 0
    for i, c in zip(sel, cs):
        d = math.sqrt(((c[1] - mid[1]) / ay) ** 2 + ((c[2] - mid[2]) / az) ** 2)
        if d > 1.05:
            continue
        p = me.polygons[i]
        p.material_index = 1
        for li in p.loop_indices:
            v = me.vertices[me.loops[li].vertex_index].co
            dd = math.sqrt(((v.y - mid[1]) / ay) ** 2 + ((v.z - mid[2]) / az) ** 2)
            uv1.data[li].uv = (max(0.0, 1.0 - dd), 0.0)
        n += 1
    return n


def baue(name):
    seite, groesse, faces, flammen_h, extra = MODELLE[name]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=f"{QUELLE}/{name}/{name}.fbx")
    obs = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    obj = obs[0]
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    for o in obs:
        o.select_set(True)
    if len(obs) > 1:
        bpy.ops.object.join()
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    me = obj.data
    # size and place
    lo = Vector([min(v.co[i] for v in me.vertices) for i in range(3)])
    hi = Vector([max(v.co[i] for v in me.vertices) for i in range(3)])
    ist = (hi.z - lo.z) if seite == "z" else max(hi.x - lo.x, hi.y - lo.y)
    s = groesse / ist
    me.transform(Matrix.Translation(Vector((-(lo.x + hi.x) / 2, -(lo.y + hi.y) / 2, -lo.z))))
    me.transform(Matrix.Scale(s, 4))
    me.transform(Matrix.Rotation(math.radians(90.0), 4, "Z"))      # Tripo front -Y -> +X
    me.update()
    # fewer faces
    if len(me.polygons) > faces:
        mod = obj.modifiers.new("dec", "DECIMATE")
        mod.ratio = faces / len(me.polygons)
        bpy.ops.object.modifier_apply(modifier=mod.name)
    me = obj.data
    # slots: 0 = the Tripo surface, 1 = flame or glass
    me.materials.clear()
    me.materials.append(bpy.data.materials.new("Tripo"))
    me.materials.append(bpy.data.materials.new("Spiegel" if extra == "glas" else "Flamme"))
    for p in me.polygons:
        p.material_index = 0
    me.uv_layers[0].name = "UV0"
    me.uv_layers.new(name="UV1")
    for d in me.uv_layers["UV1"].data:
        d.uv = (0.0, 0.0)
    px, w, h = lade_bild(f"{QUELLE}/{name}/{name}.fbm/{name}_basecolor.jpg")
    col = farben_je_vertex(obj, px, w, h)
    info = ""
    if flammen_h > 0:
        tips = dochte(obj, col, name)
        bm = bmesh.new()
        bm.from_mesh(me)
        uv1 = bm.loops.layers.uv["UV1"]
        uv0 = bm.loops.layers.uv["UV0"]
        for t in tips:
            flamme(bm, uv1, t, flammen_h, 1)
        for f in bm.faces:
            if f.material_index == 1:
                for loop in f.loops:
                    loop[uv0].uv = (0.0, 0.0)
        bm.to_mesh(me)
        bm.free()
        info = f"{len(tips)} Flammen"
    elif extra == "glas":
        info = f"{glas(obj, col)} Glasflaechen"
    # mirror Y for Unreal (as herz_teile.export)
    me.transform(Matrix.Scale(-1.0, 4, (0.0, 1.0, 0.0)))
    me.flip_normals()
    me.update()
    obj.name = "SM_HZ_" + name
    me.name = obj.name
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    path = f"{ZIEL}/SM_HZ_{name}.fbx"
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                             apply_scale_options="FBX_SCALE_ALL", bake_anim=False, mesh_smooth_type="FACE", path_mode="STRIP")
    os.makedirs(f"{ZIEL}/Tripo", exist_ok=True)
    for karte in ("basecolor", "normal", "roughness", "metallic"):
        q = f"{QUELLE}/{name}/{name}.fbm/{name}_{karte}.jpg"
        if os.path.exists(q):
            shutil.copy2(q, f"{ZIEL}/Tripo/T_HZ_{name}_{karte}.jpg")
    lo = Vector([min(v.co[i] for v in me.vertices) for i in range(3)])
    hi = Vector([max(v.co[i] for v in me.vertices) for i in range(3)])
    log(f"{name}: {len(me.polygons)} Flaechen, {hi.x-lo.x:.2f} x {hi.y-lo.y:.2f} x {hi.z-lo.z:.2f} m, {info}")
    if BILDER:
        bild(obj, name, px)
    return obj


def bild(obj, name, px):
    """A check picture: textured surface, flames glowing"""
    sc = bpy.context.scene
    tex = bpy.data.images.load(f"{QUELLE}/{name}/{name}.fbm/{name}_basecolor.jpg")
    m0 = obj.data.materials[0]
    m0.use_nodes = True
    nt = m0.node_tree
    t = nt.nodes.new("ShaderNodeTexImage")
    t.image = tex
    uvn = nt.nodes.new("ShaderNodeUVMap")
    uvn.uv_map = "UV0"
    nt.links.new(uvn.outputs[0], t.inputs[0])
    nt.links.new(t.outputs[0], nt.nodes["Principled BSDF"].inputs[0])
    m1 = obj.data.materials[1]
    m1.use_nodes = True
    e = m1.node_tree.nodes["Principled BSDF"]
    e.inputs["Emission Color"].default_value = (1.0, 0.5, 0.1, 1)
    e.inputs["Emission Strength"].default_value = 8.0
    lo = Vector([min(v.co[i] for v in obj.data.vertices) for i in range(3)])
    hi = Vector([max(v.co[i] for v in obj.data.vertices) for i in range(3)])
    c = (lo + hi) / 2
    r = max(hi - lo) * 1.5
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.location = c + Vector((r * 0.8, r * 0.45, r * 0.6))
    cam.rotation_euler = (c - cam.location).to_track_quat("-Z", "Y").to_euler()
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 3
    sc.collection.objects.link(sun)
    sun.rotation_euler = (0.7, 0.3, 0.9)
    wd = bpy.data.worlds.new("w")
    sc.world = wd
    wd.color = (0.05, 0.05, 0.05)
    sc.render.engine = "BLENDER_EEVEE"
    sc.render.resolution_x = sc.render.resolution_y = 420
    sc.render.filepath = f"{BILDER}/{name}.png"
    bpy.ops.render.render(write_still=True)


for n in MODELLE:
    if NUR and n not in NUR:
        continue
    baue(n)
log("fertig")
