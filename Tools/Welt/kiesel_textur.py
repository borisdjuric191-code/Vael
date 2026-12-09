# A tileable pebble ground for the beaches (Boris 09.12.2026: "beim Maul steinige Strände"; the project has no gravel
# surface). Rounded stones of 2-9 cm in grey, brown and bluish grey with dark gaps, made from a jittered Voronoi pattern:
# the distance to the stone's edge gives the dome. Writes Saved/Gelaende/strand/T_Strand_Kiesel.png: RGB colour (sRGB),
# A height (0 gap .. 1 top). Meant for ~1.5 m per tile (Scripts/StrandBoden.py).
#   py Tools/Welt/kiesel_textur.py
import os

import numpy as np
from PIL import Image

SIZE = 1024
CELL = 24                # px per jitter cell: ~3.5 cm at 1.5 m per tile
OUT = "C:/Projekte/Vael/Saved/Gelaende/strand/T_Strand_Kiesel.png"


def main():
    rng = np.random.default_rng(1209)
    n = SIZE // CELL + (1 if SIZE % CELL else 0)
    n = SIZE // CELL
    step = SIZE / n
    # one stone per cell, jittered; some cells merge into bigger stones by sharing a point far off-centre
    jitter = rng.uniform(0.15, 0.85, (n, n, 2))
    pts = (np.stack(np.meshgrid(np.arange(n), np.arange(n), indexing="ij"), -1) + jitter) * step      # [i, j] -> (x, y)
    size = rng.uniform(0.55, 1.9, (n, n)) ** 1.2   # very different stone sizes (weighted Voronoi)
    tone = rng.random((n, n))
    yy, xx = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32)
    ci, cj = (xx // step).astype(int), (yy // step).astype(int)
    f1 = np.full((SIZE, SIZE), 1e9, np.float32)
    f2 = np.full((SIZE, SIZE), 1e9, np.float32)
    own = np.zeros((SIZE, SIZE, 2), int)
    for di in (-1, 0, 1):
        for dj in (-1, 0, 1):
            i, j = ci + di, cj + dj
            wi, wj = i % n, j % n
            # wrap: the point of a neighbour cell over the edge sits a whole tile further
            px = pts[wi, wj, 0] + (i - wi) * step
            py = pts[wi, wj, 1] + (j - wj) * step
            d = np.hypot(xx - px, yy - py) / size[wi, wj]
            closer = d < f1
            f2 = np.where(closer, f1, np.minimum(f2, d))
            own[closer] = np.stack([wi, wj], -1)[closer]
            f1 = np.where(closer, d, f1)
    edge = (f2 - f1) * 0.5                         # px to the border between two stones
    dome = np.clip(edge / (step * 0.42), 0, 1)
    # round stones: a dome over the distance to the stone's centre, cut where the neighbour begins
    centre = np.clip(1.0 - f1 / (step * 0.44), 0, 1)
    height = np.minimum(np.sqrt(1.0 - (1.0 - centre) ** 2), np.sqrt(1.0 - (1.0 - dome) ** 2))
    height *= np.clip(edge / 2.0, 0, 1)            # gaps of a couple of px
    t = tone[own[..., 0], own[..., 1]]
    # muted, natural tones (linear): mostly grey, some warm brown-grey, some cool blue-grey, few dark and few pale
    base = np.where((t < 0.5)[..., None], [0.20, 0.195, 0.19], np.where((t < 0.72)[..., None], [0.22, 0.19, 0.155],
           np.where((t < 0.88)[..., None], [0.165, 0.18, 0.20], np.where((t < 0.95)[..., None], [0.075, 0.072, 0.07],
                                                                       [0.34, 0.33, 0.31]))))
    base = base * (0.8 + 0.4 * rng.random((n, n))[own[..., 0], own[..., 1]])[..., None]
    # granite-like speckle, stronger on some stones
    speck = rng.normal(0, 1, (SIZE, SIZE)) * (0.04 + 0.1 * rng.random((n, n))[own[..., 0], own[..., 1]])
    # baked light from the upper left on the round tops, dark gaps (occlusion)
    gy, gx = np.gradient(height * 9.0)
    nz = 1.0 / np.sqrt(gx * gx + gy * gy + 1.0)
    shade = np.clip((-gx * -0.45 + -gy * -0.45 + 0.77) * nz, 0, 1)
    occl = 0.35 + 0.65 * np.clip(height * 1.6, 0, 1)
    col = base * (0.55 + 0.6 * shade)[..., None] * occl[..., None] * (1.0 + speck[..., None])
    col = np.clip(col, 0, 1)
    srgb = np.where(col <= 0.0031308, col * 12.92, 1.055 * col ** (1 / 2.4) - 0.055)
    rgba = np.dstack([srgb, height[..., None]])
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    Image.fromarray((rgba * 255).round().astype(np.uint8), "RGBA").save(OUT)
    print("[Kiesel] {} ({} Steine)".format(OUT, n * n))


main()
