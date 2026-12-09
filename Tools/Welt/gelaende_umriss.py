"""09.12.2026 (Boris: "Machen wir A"): bends the ground of L_Vael towards outline v9 of the painted map, as recommended in
Docs/Gelaendeplan_Umriss.md: South Aschenmark, the Wurzelforst (tail ridge, west and north), the Sturmzinnen (north, jaw).
The Eisenschlund and the north-east of the Aschenmark keep today's ground (there the outline follows the game later).

Input  Saved/Gelaende/<Landscape>.r16 + Gelaende.json   (Scripts/GelaendeExport.py, heights as they are in the level)
       Docs/Karte/vael_gelaendeplan.png                   (grey stays land, red becomes sea, green new land, blue sea)
       Scripts/Data/Welt/Vael_Karte.json                  (camps and place labels: they stay on land, 45 m round them)
Output Saved/Gelaende/<Landscape>_neu.r16, Saved/Gelaende/Umbau.json (new coast walls, the area that changed) and
       Saved/Gelaende/Umbau_Vorschau.png is drawn by Scripts/GelaendeImport.py's dry run.

Ground: where red sinks the land falls to a beach and a sea floor down to -12 m, where green rises new land grows from a
beach to 3..9 m (low noise); the coast itself wanders a little (noise, ~8 m) so it is no pixel line of the plan.
    blender.exe -b --factory-startup -P C:/Projekte/Vael/Tools/Welt/gelaende_umriss.py
"""
import json
import math
import os

import bpy
import numpy as np

ROOT = "C:/Projekte/Vael"
DIR = ROOT + "/Saved/Gelaende"
PLAN = ROOT + "/Docs/Karte/vael_gelaendeplan.png"
KARTE = ROOT + "/Scripts/Data/Welt/Vael_Karte.json"
N = 1024
WORLD_MIN = (-110000.0, -48000.0)   # cm, X north, Y east (Vael_Karte.json)
WORLD_SIZE = 710000.0
PX_M = WORLD_SIZE / N / 100.0       # metres per plan pixel (6.93)
KEEP_RADIUS = 45.0                  # metres of land kept round camps and places
LANDSCAPES = ("Aschenmark_Gelaende", "Wurzelforst_Gelaende", "Sturmzinnen_Gelaende")
SEA, GREY, RED, GREEN = 0, 1, 2, 3


def log(text):
    print("[Umriss] " + text, flush=True)


def to_px(xcm, ycm):
    """world cm -> plan pixel (column, row), north up"""
    return (ycm - WORLD_MIN[1]) / WORLD_SIZE * N, N - (xcm - WORLD_MIN[0]) / WORLD_SIZE * N


def to_world(col, row):
    return WORLD_MIN[0] + (N - row) / N * WORLD_SIZE, WORLD_MIN[1] + col / N * WORLD_SIZE


def load_plan():
    image = bpy.data.images.load(PLAN)
    w, h = image.size
    px = np.empty(w * h * 4, dtype=np.float32)
    image.pixels.foreach_get(px)
    rgb = (px.reshape(h, w, 4)[::-1, :, :3] * 255.0).astype(np.int32)   # Blender stores bottom row first
    colours = {SEA: (46, 70, 82), GREY: (154, 146, 132), RED: (210, 60, 48), GREEN: (79, 160, 72)}
    dist = np.stack([((rgb - np.array(c)) ** 2).sum(axis=2) for c in colours.values()])
    cls = np.argmin(dist, axis=0).astype(np.uint8)
    unknown = dist.min(axis=0) > 900               # labels, circles, text: filled from the neighbours
    cls[:70, :] = np.where(unknown[:70, :], SEA, cls[:70, :])
    for _ in range(12):
        if not unknown.any():
            break
        best = np.full(cls.shape, 255, dtype=np.uint8)
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            shifted = np.roll(np.roll(cls, dy, 0), dx, 1)
            ok = np.roll(np.roll(~unknown, dy, 0), dx, 1)
            best = np.where(unknown & ok & (best == 255), shifted, best)
        fill = unknown & (best != 255)
        cls[fill] = best[fill]
        unknown &= ~fill
    return cls


def box_px(info):
    x0, y0 = info["location"][0], info["location"][1]
    s = info["scale"][0]
    x1, y1 = x0 + (info["size"][0] - 1) * s, y0 + (info["size"][1] - 1) * s
    c0, r1 = to_px(x0, y0)
    c1, r0 = to_px(x1, y1)
    return int(math.floor(c0)), int(math.floor(r0)), int(math.ceil(c1)), int(math.ceil(r1))


def dilate(a, r):
    out = a.copy()
    for _ in range(r):
        grown = out.copy()
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            grown |= np.roll(np.roll(out, dy, 0), dx, 1)
        out = grown
    return out


def blur(a, r):
    out = a.astype(np.float32)
    for axis in (0, 1):
        acc = np.zeros_like(out)
        for k in range(-r, r + 1):
            acc += np.roll(out, k, axis)
        out = acc / (2 * r + 1)
    return out


def signed_distance(land, steps=60):
    """metres to the coast of a boolean land grid, + on land, - on sea (8-neighbour growth, capped)"""
    def grow(mask):
        d = np.full(mask.shape, float(steps), dtype=np.float32)
        front = mask.copy()
        reached = mask.copy()
        d[mask] = 0.0
        for i in range(1, steps):
            nxt = front.copy()
            for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
                nxt |= np.roll(np.roll(front, dy, 0), dx, 1)
            new = nxt & ~reached
            d[new] = i
            reached |= new
            front = new | front
            if not new.any():
                break
        return d
    return (grow(~land) - grow(land)) * PX_M


def noise(shape_y, shape_x, cell, seed, xs=None, ys=None):
    """smooth value noise 0..1, sampled at world metres (xs, ys arrays) with cells of `cell` metres"""
    rng = np.random.default_rng(seed)
    grid = rng.random((2048, 2048)).astype(np.float32)
    gx, gy = xs / cell, ys / cell
    ix, iy = np.floor(gx).astype(np.int64), np.floor(gy).astype(np.int64)
    fx, fy = gx - ix, gy - iy
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    ix, iy = ix % 2047, iy % 2047
    a, b = grid[iy, ix], grid[iy, ix + 1]
    c, d = grid[iy + 1, ix], grid[iy + 1, ix + 1]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def bilinear(field, col, row):
    c0 = np.clip(np.floor(col).astype(np.int64), 0, N - 2)
    r0 = np.clip(np.floor(row).astype(np.int64), 0, N - 2)
    fc, fr = np.clip(col - c0, 0, 1), np.clip(row - r0, 0, 1)
    return ((field[r0, c0] * (1 - fc) + field[r0, c0 + 1] * fc) * (1 - fr)
            + (field[r0 + 1, c0] * (1 - fc) + field[r0 + 1, c0 + 1] * fc) * fr)


def flood_sea(land):
    """sea reachable from the map border (inland pools are no sea)"""
    sea = np.zeros(land.shape, dtype=bool)
    sea[0, :] = ~land[0, :]
    sea[-1, :] = ~land[-1, :]
    sea[:, 0] = ~land[:, 0]
    sea[:, -1] = ~land[:, -1]
    while True:
        grown = sea.copy()
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            grown |= np.roll(np.roll(sea, dy, 0), dx, 1)
        grown &= ~land
        if (grown == sea).all():
            return sea
        sea = grown


def coast_walls(h, info, sea_coarse, active_fine, level=-1.0):
    """wall segments (world m) along the line where the new ground crosses `level`, only next to open sea and in the area
    that was rebuilt; marching squares, chained and thinned to pieces of at most ~30 m"""
    s = info["scale"][0] / 100.0
    ox, oy = info["location"][0] / 100.0, info["location"][1] / 100.0
    above = h > level
    mixed = (above[:-1, :-1] != above[1:, :-1]) | (above[:-1, :-1] != above[:-1, 1:]) | (above[:-1, :-1] != above[1:, 1:])
    mixed &= active_fine[:-1, :-1]
    ys, xs = np.nonzero(mixed)
    # only where open sea is near (no moor pools)
    wx, wy = ox + xs * s, oy + ys * s
    col, row = to_px(wx * 100.0, wy * 100.0)
    near_sea = bilinear(sea_coarse.astype(np.float32), col, row) > 0.05
    ys, xs = ys[near_sea], xs[near_sea]
    segs = []
    for y, x in zip(ys.tolist(), xs.tolist()):
        v = [h[y, x], h[y, x + 1], h[y + 1, x + 1], h[y + 1, x]]
        corners = [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]   # (dx, dy) in quads
        pts = []
        for i in range(4):
            a, b = v[i], v[(i + 1) % 4]
            if (a > level) != (b > level):
                t = (level - a) / (b - a)
                (ax, ay), (bx, by) = corners[i], corners[(i + 1) % 4]
                pts.append((x + ax + (bx - ax) * t, y + ay + (by - ay) * t))
        if len(pts) >= 2:
            segs.append((pts[0], pts[1]))
            if len(pts) == 4:
                segs.append((pts[2], pts[3]))
    # chain
    key = lambda p: (round(p[0], 3), round(p[1], 3))
    ends = {}
    for i, (a, b) in enumerate(segs):
        ends.setdefault(key(a), []).append(i)
        ends.setdefault(key(b), []).append(i)
    used = [False] * len(segs)
    chains = []
    for i in range(len(segs)):
        if used[i]:
            continue
        used[i] = True
        chain = [segs[i][0], segs[i][1]]
        for forward in (True, False):
            while True:
                tip = chain[-1] if forward else chain[0]
                nxt = None
                for j in ends.get(key(tip), []):
                    if not used[j]:
                        nxt = j
                        break
                if nxt is None:
                    break
                used[nxt] = True
                a, b = segs[nxt]
                other = b if key(a) == key(tip) else a
                if forward:
                    chain.append(other)
                else:
                    chain.insert(0, other)
        chains.append(chain)
    walls = []
    step = max(1, int(round(25.0 / s)))
    for chain in chains:
        if len(chain) * s < 150.0:      # islets nobody reaches need no wall
            continue
        picked = chain[::step]
        if picked[-1] != chain[-1]:
            picked.append(chain[-1])
        for a, b in zip(picked, picked[1:]):
            # landscape quads: first index runs along X (north), second along Y (east)
            walls.append([round(ox + a[0] * s, 2), round(oy + a[1] * s, 2), round(ox + b[0] * s, 2), round(oy + b[1] * s, 2)])
    return walls


def main():
    meta = json.load(open(DIR + "/Gelaende.json"))
    cls = load_plan()
    log("Plan: grau {} rot {} gruen {}".format(int((cls == GREY).sum()), int((cls == RED).sum()), int((cls == GREEN).sum())))

    # where the ground is rebuilt: the three landscapes, without the north-east of the Aschenmark
    active = np.zeros((N, N), dtype=bool)
    for name in LANDSCAPES:
        c0, r0, c1, r1 = box_px(meta[name])
        active[max(r0, 0):min(r1, N - 1) + 1, max(c0, 0):min(c1, N - 1) + 1] = True
    am = box_px(meta["Aschenmark_Gelaende"])
    ne_col = 245
    ne_row = 752
    active[am[1]:ne_row, ne_col:am[2] + 1] = False
    es = box_px(meta["Eisenschlund_Gelaende_West"])
    active[es[1]:es[3] + 1, es[0]:es[2] + 1] = False

    today = (cls == GREY) | (cls == RED)
    target = np.where(active, (cls == GREY) | (cls == GREEN), today)
    open_today = flood_sea(today)
    target |= ~today & ~open_today           # inland water (moor pools, ponds) is no sea
    # camps and places stay on land
    karte = json.load(open(KARTE, encoding="utf-8"))
    keep = [c["world"] for c in karte["camps"]] + [l["world"] for l in karte["labels"] if l.get("size", 1) < 2]
    rr, cc = np.mgrid[0:N, 0:N]
    for x, y in keep:
        col, row = to_px(x, y)
        near = (cc - col) ** 2 + (rr - row) ** 2 < (KEEP_RADIUS / PX_M) ** 2
        target |= near & today
    # what Scripts/GelaendeImport.py found under water that must stay (campaign path, route, guardians): 30 m of land round it
    schutz = json.load(open(DIR + "/Schutz.json")) if os.path.exists(DIR + "/Schutz.json") else []
    for x, y, _label in schutz:
        col, row = to_px(x, y)
        target |= ((cc - col) ** 2 + (rr - row) ** 2 < (30.0 / PX_M) ** 2) & today
    log("Schutzstellen: {}".format(len(schutz)))
    # a kept place that ends up on a small island gets a land bridge (35 m wide) to the nearest big land
    for x, y in keep:
        col, row = to_px(x, y)
        c, r = int(round(col)), int(round(row))
        if not (0 <= c < N and 0 <= r < N) or not target[r, c] or not active[r, c]:
            continue
        part = np.zeros((N, N), dtype=bool)
        part[r, c] = True
        for _ in range(400):
            grown = part.copy()
            for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                grown |= np.roll(np.roll(part, dy, 0), dx, 1)
            grown &= target
            if (grown == part).all() or grown.sum() > 6000:
                part = grown
                break
            part = grown
        if part.sum() > 6000:
            continue
        others = np.argwhere(target & ~dilate(part, 3))
        if not len(others):
            continue
        near = others[np.argmin((others[:, 0] - r) ** 2 + (others[:, 1] - c) ** 2)]
        steps = int(max(abs(near[0] - r), abs(near[1] - c))) + 1
        for k in range(steps + 1):
            rr0 = int(round(r + (near[0] - r) * k / steps))
            cc0 = int(round(c + (near[1] - c) * k / steps))
            target[max(rr0 - 2, 0):rr0 + 3, max(cc0 - 2, 0):cc0 + 3] = True
        log("Landbruecke zu {:.0f} / {:.0f} m ({} px)".format(x / 100.0, y / 100.0, steps))
    sd = signed_distance(target)
    # grown by a pixel first, so thin spits and islands get the full weight inside
    # sinking land leans down over ~60 m inland, so old hills end in a slope and not in a wall
    sink = blur(dilate(active & today & ~target, 2), 8)
    # new land only grows out of today's open sea: moor pools and ponds inside the land stay water
    open_today = flood_sea(today)
    rise = blur(dilate(active & target & open_today, 1), 2)
    sea_open = flood_sea(target)
    log("aktiv {} px, sinkt {} px, steigt {} px".format(int(active.sum()), int((active & today & ~target).sum()),
                                                        int((active & target & ~today).sum())))

    umbau = {"walls": [], "active_rect": [ne_col, ne_row], "landscapes": {}}
    for name in LANDSCAPES:
        info = meta[name]
        sx, sy = info["size"]
        # always from the ground as it was before the rebuild (Saved/Gelaende/vorher, kept by the first run)
        source = DIR + "/vorher" if os.path.exists("{}/vorher/{}.r16".format(DIR, name)) else DIR
        raw = np.fromfile("{}/{}.r16".format(source, name), dtype="<u2").reshape(sy, sx)
        h = (raw.astype(np.float32) - 32768.0) / 128.0          # metres (scale z 100)
        s = info["scale"][0]
        ii, jj = np.meshgrid(np.arange(sx), np.arange(sy))       # ii along landscape X (north), jj along Y (east)
        wx = info["location"][0] + ii * s                          # cm
        wy = info["location"][1] + jj * s
        col, row = to_px(wx, wy)
        mx, my = wx / 100.0, wy / 100.0
        d = bilinear(sd, col, row) + (noise(sy, sx, 70.0, 11, mx, my) - 0.5) * 16.0
        w_sink = bilinear(sink, col, row)
        w_rise = bilinear(rise, col, row)
        act = bilinear(active.astype(np.float32), col, row) > 0.5
        w_sink = np.where(act, np.clip(w_sink * 1.6, 0, 1), 0.0)
        w_rise = np.where(act, np.clip(w_rise * 1.6, 0, 1), 0.0)
        floor = np.maximum(-12.0, d * 0.15)
        low = np.where(d < 0, floor, 0.3 + d * 0.25)
        inland = 3.0 + 6.0 * noise(sy, sx, 260.0, 23, mx, my)
        high = np.where(d < 0, floor, np.minimum(inland, 0.3 + d * 0.1))
        h1 = h - w_sink * np.maximum(0.0, h - low)
        h2 = h1 + w_rise * np.maximum(0.0, high - h1)
        changed = np.abs(h2 - h) > 0.05
        out = np.clip(np.round(h2 * 128.0 + 32768.0), 0, 65535).astype("<u2")
        out.tofile("{}/{}_neu.r16".format(DIR, name))
        walls = coast_walls(h2, info, sea_open, act)
        umbau["walls"] += walls
        umbau["landscapes"][name] = {"changed": int(changed.sum()), "sunk": int(((h >= 0) & (h2 < 0)).sum()),
                                     "risen": int(((h < 0) & (h2 >= 0)).sum()), "walls": len(walls)}
        log("{}: {}".format(name, umbau["landscapes"][name]))
    np.packbits(active).tofile(DIR + "/Umbau_aktiv.bin")
    json.dump(umbau, open(DIR + "/Umbau.json", "w"))
    log("fertig, {} Kuestenwaende".format(len(umbau["walls"])))


if __name__ == "__main__" and os.environ.get("VAEL_UMRISS_NUR_LADEN") != "1":
    main()
