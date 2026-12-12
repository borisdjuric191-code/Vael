"""12.12.2026 (Boris: Drehtanz des Aschenjaeger II als Federkokon im Dreifachsturm): the parts AVaelFeatherStorm is built from.

    SM_AJ2_Feder    one feather, quill at the origin, 100 cm along +X, its upper side +Z, the tip bending down
    SM_AJ2_Huelle   the dark core under the feathers: a ribbed cocoon 100 high, 1 cm radius at its widest (scaled in code)
    SM_AJ2_Wirbel   a wind funnel 100 high, 50 radius at the top: slot 0 ribbons of ash, slot 1 the thin shell
    T_AJ2_Feder     R light and dark of the barbs, G where the red of the mantle sits, B the shaft, A the fringed outline
    T_AJ2_Wind      R streaks that tile along u and v

Written to Vael_Quellen/Effekte/Federsturm.
    blender -b --factory-startup -P vael_federsturm.py
"""
import math
import os

import bpy
import bmesh
import numpy as np

OUT = "C:/Projekte/Vael_Quellen/Effekte/Federsturm"
rng = np.random.default_rng(12)


def smooth(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def noise1(x, cells, seed, wrap=False):
    r = np.random.default_rng(seed).random(cells + 1)
    if wrap:
        r[-1] = r[0]
    p = np.clip(x, 0, 0.99999) * cells
    i = p.astype(int)
    f = p - i
    f = f * f * (3 - 2 * f)
    return r[i] * (1 - f) + r[i + 1] * f


def save(name, rgba):
    h, w = rgba.shape[:2]
    img = bpy.data.images.new(name, w, h, alpha=True)
    img.alpha_mode = "CHANNEL_PACKED"
    img.colorspace_settings.name = "Non-Color"
    img.pixels.foreach_set(rgba.astype(np.float32).ravel())
    img.filepath_raw = OUT + "/" + name + ".png"
    img.file_format = "PNG"
    img.save()


def feather_texture():
    w, h = 1024, 256
    u, v = np.meshgrid((np.arange(w) + 0.5) / w, (np.arange(h) + 0.5) / h)
    side = v - 0.5
    d = np.abs(side) * 2
    upper = side > 0
    # each barb leaves the shaft and runs slanting towards the tip
    at = np.clip(u - d * 0.085, 0, 1)
    edge = np.where(upper, 0.80, 0.62) * smooth(at, 0.09, 0.30) * (1 - smooth(at, 0.62, 0.985) ** 1.4)
    for s, part in ((1, upper), (2, ~upper)):
        barb = noise1(at, 260, 10 + s) * 0.10 + noise1(at, 46, 20 + s) * 0.10
        edge = np.where(part, edge * (1 - barb), edge)
        # splits where the barbs have come apart
        for k in range(5):
            c = rng.uniform(0.28, 0.86)
            width = rng.uniform(0.004, 0.011)
            deep = rng.uniform(0.25, 0.6)
            gap = np.abs(at - c) < width * np.clip((d - deep * edge) / 0.4, 0, 1) * 2
            edge = np.where(part & gap, np.minimum(edge, deep * edge), edge)
    shaft_w = 0.045 * (1 - u) + 0.008
    shaft = np.clip(1 - d / shaft_w, 0, 1)
    down = (at < 0.17) & (d < 0.35 * noise1(at, 120, 77)) & (at > 0.05)
    alpha = ((d < edge) | (d < shaft_w) & (u < 0.97) | down).astype(float)
    light = 0.42 + 0.34 * noise1(at, 300, 31) * noise1(at, 70, 32) + 0.22 * noise1(at, 14, 33)
    light *= 0.72 + 0.28 * (1 - d)
    light *= np.where(upper, 1.0, 0.82)
    light = np.maximum(light, shaft * 0.95)
    # the painted red: a ragged patch on the outer half
    red = smooth(at + 0.09 * (noise1(at, 90, 41) - 0.5) + 0.05 * (noise1(v, 9, 42) - 0.5), 0.50, 0.58)
    red *= 1 - 0.75 * smooth(at + 0.06 * (noise1(at, 120, 43) - 0.5), 0.86, 0.93)
    red *= 0.75 + 0.25 * noise1(at, 200, 44)
    save("T_AJ2_Feder", np.dstack([light, red, shaft, alpha]))


def wind_texture():
    n = 512
    u, v = np.meshgrid((np.arange(n) + 0.5) / n, (np.arange(n) + 0.5) / n)
    out = np.zeros((n, n))
    # long thin streaks along u, broken and drifting, seamless both ways
    for k, (cu, cv, amp) in enumerate(((3, 22, 0.45), (5, 47, 0.33), (9, 96, 0.22))):
        g = np.random.default_rng(60 + k).random((cv, cu))
        pu, pv = u * cu, v * cv
        iu, iv = pu.astype(int), pv.astype(int)
        fu, fv = pu - iu, pv - iv
        fu, fv = fu * fu * (3 - 2 * fu), fv * fv * (3 - 2 * fv)
        a = g[iv % cv, iu % cu] * (1 - fu) + g[iv % cv, (iu + 1) % cu] * fu
        b = g[(iv + 1) % cv, iu % cu] * (1 - fu) + g[(iv + 1) % cv, (iu + 1) % cu] * fu
        out += amp * (a * (1 - fv) + b * fv)
    out = smooth(out, 0.36, 0.78)
    save("T_AJ2_Wind", np.dstack([out, out, out, np.ones_like(out)]))


def finish(name, bm, uv, slots, flip=False):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    for s in slots:
        me.materials.append(bpy.data.materials.new(name + "_" + s))
    for p in me.polygons:
        p.use_smooth = True
    ob = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(ob)
    for o in bpy.context.scene.objects:
        o.select_set(o == ob)
    bpy.context.view_layer.objects.active = ob
    ob.scale = (0.01, 0.01, 0.01)
    bpy.ops.object.transform_apply(scale=True)
    bpy.ops.export_scene.fbx(filepath=OUT + "/" + name + ".fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_ALL", axis_forward="-Y", axis_up="Z", mesh_smooth_type="FACE", use_tspace=False)
    print("[Federsturm]", name, len(me.polygons), "faces")
    bpy.data.objects.remove(ob)


def grid(bm, uv, pts, uvs, mat, close=False):
    rows = [[bm.verts.new(p) for p in r] for r in pts]
    for i in range(len(rows) - 1):
        for j in range(len(rows[0]) - 1):
            idx = ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))
            f = bm.faces.new([rows[a][b] for a, b in idx])
            f.material_index = mat
            for loop, (a, b) in zip(f.loops, idx):
                loop[uv].uv = uvs[a][b]


def feather():
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UV")
    nu, nv = 12, 4
    pts, uvs = [], []
    for i in range(nu + 1):
        t = i / nu
        r, q = [], []
        for j in range(nv + 1):
            s = j / nv * 2 - 1
            # roofed along the shaft, curving down and a little sideways to the tip
            z = -7.0 * t * t - 1.6 * abs(s) * (1 - 0.5 * t)
            r.append((100 * t, s * 12.5 + 3.5 * t * t, z))
            q.append((t, j / nv))
        pts.append(r)
        uvs.append(q)
    grid(bm, uv, pts, uvs, 0)
    finish("SM_AJ2_Feder", bm, uv, ("Feder",))


def cocoon():
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UV")
    nz, ns = 60, 28
    pts, uvs = [], []
    for i in range(nz + 1):
        t = i / nz
        # bottom, knees, hips, chest, shoulders, neck
        r = float(np.interp(t, [0, 0.04, 0.2, 0.45, 0.72, 0.86, 0.95, 1.0], [0.1, 0.38, 0.62, 0.84, 1.0, 0.93, 0.6, 0.42]))
        r *= 1 + 0.05 * abs(math.sin(t * math.pi * 11))
        pts.append([(math.cos(2 * math.pi * k / ns) * r * 100, math.sin(2 * math.pi * k / ns) * r * 100, t * 100) for k in range(ns + 1)])
        uvs.append([(k / ns * 4, t * 6) for k in range(ns + 1)])
    grid(bm, uv, pts, uvs, 0)
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=0.001)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    finish("SM_AJ2_Huelle", bm, uv, ("Huelle",))


def funnel(t):
    return 50 * (0.30 + 0.16 * t + 0.54 * t ** 1.9)


def vortex():
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UV")
    for k in range(11):
        start = rng.uniform(0, 2 * math.pi)
        z0 = rng.uniform(0.0, 0.55)
        rise = rng.uniform(0.18, 0.45)
        turns = rng.uniform(0.6, 1.25)
        width = rng.uniform(4.5, 11)
        off = rng.uniform(0.86, 1.14)
        n = 44
        pts, uvs = [], []
        for i in range(n + 1):
            t = i / n
            z = min(z0 + rise * t, 1.0)
            a = start + turns * 2 * math.pi * t
            r = funnel(z) * off * (1 + 0.05 * math.sin(5 * t + k))
            wide = width * math.sin(math.pi * min(max(t, 0.02), 0.98)) ** 0.6
            r2, q = [], []
            for j in range(3):
                s = j - 1
                r2.append((math.cos(a) * (r + s * wide * 0.22), math.sin(a) * (r + s * wide * 0.22), z * 100 + s * wide * 0.5))
                q.append((t, j / 2))
            pts.append(r2)
            uvs.append(q)
        grid(bm, uv, pts, uvs, 0)
    ns, nz = 36, 12
    pts, uvs = [], []
    for i in range(nz + 1):
        t = i / nz
        pts.append([(math.cos(2 * math.pi * s / ns) * funnel(t), math.sin(2 * math.pi * s / ns) * funnel(t), t * 100) for s in range(ns + 1)])
        uvs.append([(s / ns, t) for s in range(ns + 1)])
    grid(bm, uv, pts, uvs, 1)
    finish("SM_AJ2_Wirbel", bm, uv, ("Band", "Schleier"))


os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
feather_texture()
wind_texture()
feather()
cocoon()
vortex()
