"""09.12.2026 (Boris: "logische Strände und Klippen"): gives every coast of Aschenmark, Wurzelforst and Sturmzinnen a shape
of its own. Run after Tools/Welt/gelaende_umriss.py was put into the level (it starts from the ground as it is now).

Coast types (Saved/Gelaende/Kueste_<Landscape>.u8, one byte per landscape vertex, for the ground and the scenery later):
    1 Klippe     Sturmzinnen outside the mouth: 14..34 m rock wall straight into deep water, a flat top behind it
    2 Bucht      small pebble coves between the cliffs (about every few hundred metres, and where camps/places are)
    3 Geroell    the mouth (between the jaws): wide stony beaches of round stones, shallow water, tide pools
    4 Asche      Aschenmark: wide flat black ash beaches like volcanic coasts
    5 Watt       Wurzelforst: very flat mud flats, shallow water far out, roots and moss later
Within ~70 m of camps, places and protected things (Schutz.json) the ground stays as it is.

Input  Saved/Gelaende/<Landscape>.r16 + Gelaende.json (Scripts/GelaendeExport.py, the ground in the level now)
Output Saved/Gelaende/<Landscape>_neu.r16, Kueste_<Landscape>.u8, Umbau.json + Umbau_aktiv.bin (Scripts/GelaendeImport.py)
    blender.exe -b --factory-startup -P C:/Projekte/Vael/Tools/Welt/kuesten_form.py
"""
import json
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
os.environ["VAEL_UMRISS_NUR_LADEN"] = "1"
import gelaende_umriss as U  # noqa: E402

DIR = U.DIR
LANDSCAPES = ("Aschenmark_Gelaende", "Wurzelforst_Gelaende", "Sturmzinnen_Gelaende")
KLIPPE, BUCHT, GEROELL, ASCHE, WATT = 1, 2, 3, 4, 5
MAUL = (440, 330, 800, 425)          # plan pixels (col0, row0, col1, row1): the mouth between the jaws
REACH = 70.0                          # metres of coast band that is shaped
KEEP = 35.0                           # metres round camps/places that stay as they are (then 25 m of fade)


def log(text):
    print("[Kueste] " + text, flush=True)


def distance(mask, steps, s):
    """metres from every cell to the nearest True cell (8-neighbour growth, capped at steps)"""
    d = np.full(mask.shape, float(steps), dtype=np.float32)
    reached = mask.copy()
    front = mask.copy()
    d[mask] = 0.0
    for i in range(1, steps):
        grown = front.copy()
        grown[1:, :] |= front[:-1, :]
        grown[:-1, :] |= front[1:, :]
        grown[:, 1:] |= front[:, :-1]
        grown[:, :-1] |= front[:, 1:]
        grown[1:, 1:] |= front[:-1, :-1]
        grown[:-1, :-1] |= front[1:, 1:]
        grown[1:, :-1] |= front[:-1, 1:]
        grown[:-1, 1:] |= front[1:, :-1]
        new = grown & ~reached
        if not new.any():
            break
        d[new] = i
        reached |= new
        front = new
    return d * s


def open_sea(sea, factor=4):
    """sea cells connected to the edge of the landscape (moor pools and ponds are no sea); on a coarser grid"""
    h, w = sea.shape
    small = sea[::factor, ::factor].copy()
    reach = np.zeros_like(small)
    reach[0, :] = small[0, :]
    reach[-1, :] = small[-1, :]
    reach[:, 0] = small[:, 0]
    reach[:, -1] = small[:, -1]
    while True:
        grown = reach.copy()
        grown[1:, :] |= reach[:-1, :]
        grown[:-1, :] |= reach[1:, :]
        grown[:, 1:] |= reach[:, :-1]
        grown[:, :-1] |= reach[:, 1:]
        grown &= small
        if (grown == reach).all():
            break
        reach = grown
    big = np.repeat(np.repeat(reach, factor, 0), factor, 1)[:h, :w]
    return big & sea


def smooth(t):
    t = np.clip(t, 0.0, 1.0)
    return t * t * (3 - 2 * t)


def box_blur(a, r):
    """mean over a (2r+1)^2 window, edges clamped (cumulative sums, fast on big grids)"""
    out = a.astype(np.float32)
    for axis in (0, 1):
        pad = [(0, 0), (0, 0)]
        pad[axis] = (r + 1, r)
        c = np.cumsum(np.pad(out, pad, mode="edge"), axis=axis, dtype=np.float64)
        n = out.shape[axis]
        hi = np.take(c, np.arange(2 * r + 1, 2 * r + 1 + n), axis=axis)
        lo = np.take(c, np.arange(0, n), axis=axis)
        out = ((hi - lo) / (2 * r + 1)).astype(np.float32)
    return out


class Grid:
    """one landscape: heights in metres, world metres of every vertex, plan pixels"""
    def __init__(self, name, info):
        self.name, self.info = name, info
        self.sx, self.sy = info["size"]
        self.s = info["scale"][0] / 100.0
        # from the ground after the outline rebuild (Saved/Gelaende/umriss), so a rerun never shapes twice
        source = DIR + "/umriss" if os.path.exists("{}/umriss/{}.r16".format(DIR, name)) else DIR
        raw = np.fromfile("{}/{}.r16".format(source, name), dtype="<u2").reshape(self.sy, self.sx)
        self.h = (raw.astype(np.float32) - 32768.0) / 128.0
        ii, jj = np.meshgrid(np.arange(self.sx), np.arange(self.sy))
        self.mx = info["location"][0] / 100.0 + ii * self.s
        self.my = info["location"][1] / 100.0 + jj * self.s
        self.col, self.row = U.to_px(self.mx * 100.0, self.my * 100.0)

    def sample(self, mx, my):
        """heights of this landscape at world metres (NaN outside)"""
        i = np.round((mx - self.info["location"][0] / 100.0) / self.s).astype(np.int64)
        j = np.round((my - self.info["location"][1] / 100.0) / self.s).astype(np.int64)
        inside = (i >= 0) & (i < self.sx) & (j >= 0) & (j < self.sy)
        out = np.full(mx.shape, np.nan, dtype=np.float32)
        out[inside] = self.h[j[inside], i[inside]]
        return out


def main():
    meta = json.load(open(DIR + "/Gelaende.json"))
    karte = json.load(open(U.KARTE, encoding="utf-8"))
    keep = [c["world"] for c in karte["camps"]] + [l["world"] for l in karte["labels"] if l.get("size", 1) < 2]
    if os.path.exists(DIR + "/Schutz.json"):
        keep += [[a[0], a[1]] for a in json.load(open(DIR + "/Schutz.json"))]
    keep = np.array(keep, dtype=np.float64) / 100.0     # metres
    umbau = {"walls": [], "landscapes": {}}
    active = np.zeros((U.N, U.N), dtype=bool)
    grids = {n: Grid(n, meta[n]) for n in list(LANDSCAPES) + ["Eisenschlund_Gelaende_West"]}

    # open sea over the whole world on the plan grid: land of every landscape, plus the plan's land where no landscape is
    covered = np.zeros((U.N, U.N), dtype=bool)
    land_plan = np.zeros((U.N, U.N), dtype=bool)
    for g in grids.values():
        rr = np.clip(g.row.astype(np.int64), 0, U.N - 1)
        cc = np.clip(g.col.astype(np.int64), 0, U.N - 1)
        covered[rr, cc] = True
        np.logical_or.at(land_plan, (rr, cc), g.h >= 0.0)
    cls = U.load_plan()
    land_plan |= ~covered & ((cls == U.GREY) | (cls == U.RED))
    sea_plan = U.flood_sea(land_plan)

    for name in LANDSCAPES:
        g = grids[name]
        info, h, mx, my, col, row, s = g.info, g.h, g.mx, g.my, g.col, g.row, g.s
        sx, sy = g.sx, g.sy
        c0, r0, c1, r1 = U.box_px(info)
        active[max(r0, 0):min(r1, U.N - 1) + 1, max(c0, 0):min(c1, U.N - 1) + 1] = True
        # land of another landscape on top: not this one's coast, and not shaped
        other = np.zeros(h.shape, dtype=bool)
        for oname, og in grids.items():
            if oname != name:
                oh = og.sample(mx, my)
                other |= np.nan_to_num(oh, nan=-1e9) >= 0.0
        rr = np.clip(row.astype(np.int64), 0, U.N - 1)
        cc = np.clip(col.astype(np.int64), 0, U.N - 1)
        # generous: every water cell within ~20 m of the open sea on the coarse plan counts, so the coast follows the
        # fine ground and not the 7 m pixels of the plan (moor pools lie farther inside)
        open_here = U.dilate(sea_plan, 3)[rr, cc]
        # the coast follows a smoothed water line, not the 7 m steps of the plan pixels
        # (14 m and a little in favour of land, so the 7 m pixel steps vanish but thin land bridges stay; a slow wobble of a few metres keeps it from looking drawn with a ruler)
        level = box_blur(np.clip(h, -6.0, 6.0), max(2, int(14.0 / s))) + 0.6 + 1.0 * (U.noise(sy, sx, 70.0, 41, mx, my) - 0.5)
        sea = (level < 0.0) & ~other & open_here
        land = ~sea
        steps = int(REACH / s) + 2
        d_land = distance(sea, steps, s)      # on land: metres to the sea
        d_sea = distance(land, steps, s)      # in the sea: metres to the land
        # signed and smoothed over ~10 m: the 8-neighbour growth counts in whole cells, and its chessboard steps showed as a
        # zigzag lip along the water (09.12.2026)
        d = box_blur(np.where(land, d_land, -d_sea), max(2, int(5.0 / s)))
        near = (np.abs(d) < REACH) & ~other

        # which coast, as soft weights (types blend over ~40 m instead of a seam)
        base = {"Aschenmark_Gelaende": ASCHE, "Wurzelforst_Gelaende": WATT}.get(name, KLIPPE)
        in_maul = ((col >= MAUL[0]) & (col <= MAUL[2]) & (row >= MAUL[1]) & (row <= MAUL[3])).astype(np.float32)
        cove = (U.noise(sy, sx, 140.0, 31, mx, my) > 0.74).astype(np.float32)
        r = max(1, int(20.0 / s))
        w_maul = box_blur(in_maul, r)
        w_cove = box_blur(cove, r) * (1.0 - w_maul) if base == KLIPPE else np.zeros(h.shape, dtype=np.float32)
        w_base = 1.0 - w_maul - w_cove
        kind = np.zeros(h.shape, dtype=np.uint8)
        stack = np.stack([w_base, w_cove, w_maul])
        pick = np.array([base, BUCHT, GEROELL], dtype=np.uint8)[np.argmax(stack, axis=0)]
        kind[near] = pick[near]

        # what stays: near camps, places and protected things (feathered over 40 m)
        calm = np.ones(h.shape, dtype=np.float32)
        for kx, ky in keep:
            if not (mx.min() - KEEP - 25 <= kx <= mx.max() + KEEP + 25 and my.min() - KEEP - 25 <= ky <= my.max() + KEEP + 25):
                continue
            dist = np.sqrt((mx - kx) ** 2 + (my - ky) ** 2)
            calm = np.minimum(calm, smooth((dist - KEEP) / 25.0))
        band = np.where(d >= 0, 1.0 - smooth((d - REACH * 0.6) / (REACH * 0.4)), 1.0 - smooth((-d - REACH * 0.6) / (REACH * 0.4)))
        w = band * calm * (~other)

        def profile(kk):
            if kk == KLIPPE:
                top = 14.0 + 20.0 * U.noise(sy, sx, 180.0, 37, mx, my)
                cliff_land = np.maximum(h, np.where(d < 12.0, -3.0 + (top + 3.0) * smooth(d / 12.0),
                                                    top - np.maximum(0.0, d - 25.0) * 0.35))
                # the foot goes on below the water without a jump (-3 m at the line, then steeply down), exact for 15 m
                foot = np.maximum(-18.0, -3.0 + d * 0.6)
                t = smooth((-d - 15.0) / 15.0)
                return np.where(d >= 0, cliff_land, foot * (1.0 - t) + np.minimum(h, foot) * t)
            slope, sea_slope, floor = {BUCHT: (0.12, 0.15, -8.0), GEROELL: (0.10, 0.10, -8.0),
                                       ASCHE: (0.07, 0.08, -10.0), WATT: (0.035, 0.025, -4.0)}[kk]
            # one continuous line through the water: 0.25 m at the coast line, the beach slope on land, the shore slope
            # in the water (the water itself meets it ~2-10 m out). Within ~15 m of the line on both sides it is exact
            # (the stepped shelves of the outline rebuild go), further away it only lowers the old ground, blended softly.
            beach = 0.25 + d * np.where(d >= 0, slope, sea_slope)
            shore = np.maximum(floor, beach)
            exact = (1.0 - smooth((np.abs(d) - 12.0) / 14.0)) * np.where(d >= 0, 1.0 - smooth((h - 2.0) / 3.0), 1.0)
            loose = np.where(d >= 0, np.maximum(np.minimum(h, beach), h - 8.0), np.minimum(h, shore))
            return shore * exact + loose * (1.0 - exact)

        shaped = w_base * profile(base) + w_maul * profile(GEROELL)
        if base == KLIPPE:
            shaped += w_cove * profile(BUCHT)
        out = h + (shaped - h) * w
        changed = np.abs(out - h) > 0.05
        np.clip(np.round(out * 128.0 + 32768.0), 0, 65535).astype("<u2").tofile("{}/{}_neu.r16".format(DIR, name))
        kind.tofile("{}/Kueste_{}.u8".format(DIR, name))
        # walls only along open sea, never where another landscape carries on
        walls = U.coast_walls(np.where(other, 5.0, out), info, U.dilate(sea_plan, 2), ~other)
        umbau["walls"] += walls
        counts = {n: int(((kind == v) & (d >= 0) & (d < 5)).sum()) for n, v in
                  (("Klippe", KLIPPE), ("Bucht", BUCHT), ("Geroell", GEROELL), ("Asche", ASCHE), ("Watt", WATT))}
        umbau["landscapes"][name] = {"changed": int(changed.sum()), "kueste": counts, "walls": len(walls),
                                     "sunk": int(((h >= 0) & (out < 0)).sum()), "risen": int(((h < 0) & (out >= 0)).sum())}
        log("{}: {}".format(name, umbau["landscapes"][name]))
    es = U.box_px(meta["Eisenschlund_Gelaende_West"])
    active[es[1]:es[3] + 1, es[0]:es[2] + 1] = False
    np.packbits(active).tofile(DIR + "/Umbau_aktiv.bin")
    json.dump(umbau, open(DIR + "/Umbau.json", "w"))
    log("fertig, {} Kuestenwaende".format(len(umbau["walls"])))


main()
