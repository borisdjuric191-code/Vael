# A tileable pebble ground for the beaches (Boris 09.12.2026: "beim Maul steinige Strände"; the project has no gravel
# surface). Version 2 (Boris: "strukturierter, verschiedene Größen, wirkt zu flach"): oval, flattish stones in three sizes (1-3 cm,
# 3-6 cm, 6-16 cm) laid over each other, partly sunk, the big cobbles in bands as the waves sort them; dark grit between.
# Writes, for ~2.4 m per tile (Scripts/StrandBoden.py):
#   Saved/Gelaende/strand/T_Strand_Kiesel.png    RGB colour (sRGB), A height (0 deepest gap .. 1 top of the highest stone)
#   Saved/Gelaende/strand/T_Strand_Kiesel_N.png  tangent space normal (DirectX: green down), from the height
#   py Tools/Welt/kiesel_textur.py
import os

import numpy as np
from PIL import Image

SIZE = 2048
TILE_CM = 240.0
OUT = "C:/Projekte/Vael/Saved/Gelaende/strand/T_Strand_Kiesel.png"
OUT_N = "C:/Projekte/Vael/Saved/Gelaende/strand/T_Strand_Kiesel_N.png"
RELIEF_CM = 6.0              # height of the highest stone over the deepest gap; the normal is made for this relief


def main():
    rng = np.random.default_rng(1209)
    px = SIZE / TILE_CM                                   # px per cm
    height = np.zeros((SIZE, SIZE), np.float32)          # cm over the grit between the stones
    owner = np.full((SIZE, SIZE), -1, np.int32)
    rim = np.zeros((SIZE, SIZE), np.float32)             # 0 at a stone's centre .. 1 at its edge
    # where the waves left the coarse stones: slow tileable bands
    yy, xx = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32) * (2 * np.pi / SIZE)
    sort = 0.5 + 0.3 * np.sin(xx * 2 + 1.3) * np.cos(yy * 3 + 0.4) + 0.2 * np.sin(xx * 5 + yy * 4)
    # three sizes, each laid over the one before: a bed of small pebbles, middle ones, big cobbles in the coarse bands
    layers = [(0.6, 1.6, 40000, 0.0, None), (1.6, 3.2, 4800, 0.3, 0.35), (3.2, 8.0, 520, 0.6, 0.5)]
    stones = []
    for r_lo, r_hi, count, sunk, coarse in layers:
        for _ in range(count):
            x, y = rng.uniform(0, SIZE, 2)
            if coarse is not None and sort[int(y), int(x)] < rng.uniform(coarse - 0.25, coarse + 0.25):
                continue
            r = r_lo * (r_hi / r_lo) ** (rng.random() ** 1.6)          # many small, few big
            rx, ry = r, r * rng.uniform(0.55, 0.95)                       # oval, flattish
            thick = ry * rng.uniform(0.55, 0.9)
            base = -thick * rng.uniform(0.1, sunk + 0.15)                 # partly sunk into the bed
            ang = rng.uniform(0, np.pi)
            stones.append((x, y, rx * px, ry * px, ang, thick, base))
    for sid, (x, y, rx, ry, ang, thick, base) in enumerate(stones):
        e = int(np.ceil(rx)) + 1
        ix = np.arange(int(x) - e, int(x) + e + 1)
        iy = np.arange(int(y) - e, int(y) + e + 1)
        dx = ix[None, :] - x
        dy = iy[:, None] - y
        ca, sa = np.cos(ang), np.sin(ang)
        q = ((dx * ca + dy * sa) / rx) ** 2 + ((-dx * sa + dy * ca) / ry) ** 2
        inside = q < 1.0
        z = base + thick * np.sqrt(np.clip(1.0 - q, 0, 1)) ** 0.8
        wy, wx = np.ix_(iy % SIZE, ix % SIZE)
        cur = height[wy, wx]
        top = inside & (z > cur)
        height[wy, wx] = np.where(top, z, cur)
        owner[wy, wx] = np.where(top, sid, owner[wy, wx])
        rim[wy, wx] = np.where(top, np.sqrt(np.clip(q, 0, 1)), rim[wy, wx])
    height = np.maximum(height, 0)
    n = len(stones)

    # colour per stone: muted grey, warm brown-grey, cool blue-grey, few dark (basalt), few pale (quartz), granite speckle
    t = rng.random(n)
    tone = np.where((t < 0.42)[:, None], [0.20, 0.195, 0.19], np.where((t < 0.66)[:, None], [0.23, 0.195, 0.16],
           np.where((t < 0.84)[:, None], [0.16, 0.175, 0.195], np.where((t < 0.94)[:, None], [0.07, 0.068, 0.066],
                                                                      [0.36, 0.35, 0.33]))))
    tone = tone * (0.75 + 0.5 * rng.random(n))[:, None]
    speck_of = 0.03 + 0.12 * rng.random(n)
    has = owner >= 0
    o = np.where(has, owner, 0)
    grit = np.array([0.09, 0.085, 0.08])                  # dark grit and shell sand between the stones
    base = np.where(has[..., None], tone[o], grit)
    speck = rng.normal(0, 1, (SIZE, SIZE)) * np.where(has, speck_of[o], 0.2)
    # only occlusion is baked (light comes from the normal map and the relief): darker rims and gaps
    occl = np.where(has, 1.0 - 0.45 * rim ** 4, 0.45) * (0.55 + 0.45 * np.clip(height / 3.0, 0, 1))
    col = np.clip(base * occl[..., None] * (1.0 + speck[..., None]), 0, 1)
    srgb = np.where(col <= 0.0031308, col * 12.92, 1.055 * col ** (1 / 2.4) - 0.055)
    hn = np.clip(height / RELIEF_CM, 0, 1)
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    Image.fromarray((np.dstack([srgb, hn[..., None]]) * 255).round().astype(np.uint8), "RGBA").save(OUT)

    # normal from the height, wrapping at the tile edge; DirectX: red right, green down
    h_cm = hn * RELIEF_CM
    dx = (np.roll(h_cm, -1, 1) - np.roll(h_cm, 1, 1)) * px / 2
    dy = (np.roll(h_cm, -1, 0) - np.roll(h_cm, 1, 0)) * px / 2
    nz = 1.0 / np.sqrt(dx * dx + dy * dy + 1.0)
    nrm = np.dstack([-dx * nz, -dy * nz, nz]) * 0.5 + 0.5
    Image.fromarray((nrm * 255).round().astype(np.uint8), "RGB").save(OUT_N)
    print("[Kiesel] {} und {} ({} Steine, höchster {:.1f} cm)".format(OUT, OUT_N, n, height.max()))


main()
