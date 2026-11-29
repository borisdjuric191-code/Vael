# Plans the ground detail of the open world (night goal 29.11. point 5: "landscape less perfect, like the caves"):
# broken slabs, pebbles, rubble at the foot of slopes, rock noses on steep slopes, puddles in hollows, an irregular edge
# along the roads. Writes Scripts/Data/Welt/Welt_Bodendetail.json for Scripts/PlaceBodenDetail.py (same format as
# AM_Fuellung.json: meshes + parts [name, x, y, z, yaw, nx, ny, nz, scale] in metres).
#
#   py Tools/Welt/welt_bodendetail.py            (venv with numpy + pillow: C:/Users/boris/Tools/wf_generator_venv)
#
# Aschenmark (AM_Hoehen.r16, 1 m): roads (T_AM_Wege R) and clearings (G) stay free, also the settlements, camps, places
# and every piece of the scenery fill (AM_Fuellung.json); pebbles gather along the road edges.
# Wurzelforst (WF_Welt_Hoehen.r16, 2 m): only puddles in hollows, rubble at slope feet, rock noses and a few pebbles;
# nothing has collision, so no path is blocked. Same seed = same result.

import json
import math
import os

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
WELT = os.path.join(ROOT, "Scripts", "Data", "Welt")
PARTS = "/Game/Vael/Maps/Hoehlen/Teile"
rng = np.random.default_rng(2911)

MESHES = {
    "Platte": ["SM_HK_Platte_A", "SM_HK_Platte_B", "SM_HK_Platte_C", "SM_HK_Platte_D"],
    "Kiesel": ["SM_HK_Kiesel_A", "SM_HK_Kiesel_B", "SM_HK_Kiesel_C"],
    "Geroell": ["SM_HK_Geroell_A", "SM_HK_Geroell_B"],
    "Felsnase": ["SM_HK_Felsnase_A", "SM_HK_Felsnase_B"],
    "Pfuetze": ["SM_HK_Pfuetze_A", "SM_HK_Pfuetze_B", "SM_HK_Pfuetze_C"],
}


def slope_and_normal(H, step):
    gx, gy = np.gradient(H, step)
    n = np.stack([-gx, -gy, np.ones_like(H)], axis=-1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    slope = np.degrees(np.arccos(np.clip(n[..., 2], -1, 1)))
    return slope, n


def box_mean(A, r):
    # mean over a (2r+1)^2 window via integral image
    P = np.pad(A, r + 1, mode="edge").cumsum(0).cumsum(1)
    k = 2 * r + 1
    S = P[k:, k:] - P[:-k, k:] - P[k:, :-k] + P[:-k, :-k]
    return S[: A.shape[0], : A.shape[1]] / (k * k)


def box_max(A, r):
    out = A.copy()
    for dx in range(-r, r + 1, max(1, r // 3)):
        for dy in range(-r, r + 1, max(1, r // 3)):
            out = np.maximum(out, np.roll(np.roll(A, dx, 0), dy, 1))
    return out


def noise(shape, cell):
    small = rng.random((shape[0] // cell + 2, shape[1] // cell + 2))
    img = Image.fromarray((small * 255).astype(np.uint8)).resize((shape[1] + cell, shape[0] + cell), Image.BICUBIC)
    return np.asarray(img, dtype=np.float32)[: shape[0], : shape[1]] / 255.0


def plan(H, step, origin, region, free, kiesel_edge=None):
    """H[x, y] heights (m), step (m), origin (m) of H[0, 0]; free[x, y] True where things may lie"""
    slope, normal = slope_and_normal(H, step)
    r6 = max(1, int(round(6 / step)))
    hollow = H - box_mean(H, max(2, int(round(9 / step))))
    steep_near = box_max(slope, r6)
    patches = noise(H.shape, max(4, int(round(40 / step))))
    parts = []

    def add(kind, i, j, scale, jitter=0.5, tilt=True, sink=0.0):
        x = origin[0] + (i + rng.uniform(-jitter, jitter)) * step
        y = origin[1] + (j + rng.uniform(-jitter, jitter)) * step
        ii, jj = min(max(int(round(i)), 0), H.shape[0] - 1), min(max(int(round(j)), 0), H.shape[1] - 1)
        nx, ny, nz = normal[ii, jj] if tilt else (0.0, 0.0, 1.0)
        if tilt:
            # a little crooked: imperfect, never broken
            nx, ny = nx + rng.uniform(-0.05, 0.05), ny + rng.uniform(-0.05, 0.05)
            length = math.sqrt(nx * nx + ny * ny + nz * nz)
            nx, ny, nz = nx / length, ny / length, nz / length
        name = MESHES[kind][rng.integers(len(MESHES[kind]))]
        parts.append([name, round(float(x), 2), round(float(y), 2), round(float(H[ii, jj] - sink), 2), round(float(rng.uniform(0, 360)), 1),
                      round(float(nx), 4), round(float(ny), 4), round(float(nz), 4), round(float(scale), 3)])

    stride = max(1, int(round(6 / step)))
    counts = {k: 0 for k in MESHES}
    for i in range(stride, H.shape[0] - stride, stride):
        for j in range(stride, H.shape[1] - stride, stride):
            ci = i + int(rng.integers(-stride // 2, stride // 2 + 1))
            cj = j + int(rng.integers(-stride // 2, stride // 2 + 1))
            if not free[ci, cj]:
                continue
            s, h = slope[ci, cj], hollow[ci, cj]
            roll = rng.random()
            if h < -0.35 and s < 6 and roll < 0.55:
                add("Pfuetze", ci, cj, rng.uniform(0.8, 1.7), tilt=False, sink=0.02)
                counts["Pfuetze"] += 1
            elif s < 18 and steep_near[ci, cj] > 32 and roll < 0.5:
                for _ in range(int(rng.integers(1, 3))):
                    add("Geroell", ci + rng.uniform(-1, 1), cj + rng.uniform(-1, 1), rng.uniform(0.7, 1.4), sink=0.1)
                    counts["Geroell"] += 1
            elif 28 < s < 48 and roll < 0.14:
                add("Felsnase", ci, cj, rng.uniform(0.8, 1.6), sink=0.25)
                counts["Felsnase"] += 1
            elif s < 10 and patches[ci, cj] > 0.8 and region == "Aschenmark" and roll < 0.3:
                # a patch of broken slabs, close together
                for _ in range(int(rng.integers(2, 6))):
                    add("Platte", ci + rng.uniform(-1.5, 1.5) * 2 / step, cj + rng.uniform(-1.5, 1.5) * 2 / step, rng.uniform(0.7, 1.3), sink=0.04)
                    counts["Platte"] += 1
            elif kiesel_edge is not None and kiesel_edge[ci, cj] and roll < 0.7:
                add("Kiesel", ci, cj, rng.uniform(0.7, 1.3), sink=0.02)
                counts["Kiesel"] += 1
            elif s < 20 and roll < (0.08 if region == "Aschenmark" else 0.04):
                add("Kiesel", ci, cj, rng.uniform(0.7, 1.2), sink=0.02)
                counts["Kiesel"] += 1
    print(region, counts)
    return parts


def aschenmark():
    SX, SY = 2017, 2521
    raw = np.fromfile(os.path.join(WELT, "AM_Hoehen.r16"), dtype="<u2")
    H = ((raw.astype(np.float32) - 32768.0) / 128.0).reshape(SY, SX).T          # H[x, y], 1 m
    # rows = x / 2, columns = y / 2 (as MASK in aschenmark_fuellung.py; PIL reads top-down like Blender's flipped pixels)
    wege = np.asarray(Image.open(os.path.join(WELT, "T_AM_Wege.png")).convert("RGB"), dtype=np.float32) / 255.0
    road = np.kron(wege[..., 0], np.ones((2, 2)))[:SX, :SY]
    clearing = np.kron(wege[..., 1], np.ones((2, 2)))[:SX, :SY]
    free = (road < 0.15) & (clearing < 0.2) & (H > 1.5)
    edge = (road > 0.02) & (road < 0.15)
    orte = json.load(open(os.path.join(WELT, "AM_Orte.json"), encoding="utf-8"))
    keep = [(p["x"], p["y"], 28.0) for group in ("camps", "places", "sources") for p in orte.get(group, {}).values() if isinstance(p, dict) and "x" in p]
    for s in json.load(open(os.path.join(WELT, "AM_Siedlungen.json"), encoding="utf-8"))["siedlungen"]:
        keep.append((s["mitte"]["x"], s["mitte"]["y"], s.get("radius", 15.0) + 14.0))
    X, Y = np.meshgrid(np.arange(SX), np.arange(SY), indexing="ij")
    for x, y, r in keep:
        x0, x1, y0, y1 = int(max(0, x - r)), int(min(SX, x + r + 1)), int(max(0, y - r)), int(min(SY, y + r + 1))
        free[x0:x1, y0:y1] &= (X[x0:x1, y0:y1] - x) ** 2 + (Y[x0:x1, y0:y1] - y) ** 2 > r * r
    # every piece of the scenery fill keeps its spot
    fill = os.path.join(WELT, "AM_Fuellung.json")
    if os.path.exists(fill):
        for t in json.load(open(fill, encoding="utf-8"))["teile"]:
            x, y = int(t[1]), int(t[2])
            free[max(0, x - 2):x + 3, max(0, y - 2):y + 3] = False
    return plan(H, 1.0, (0.0, 0.0), "Aschenmark", free, edge)


def wurzelforst():
    info = json.load(open(os.path.join(WELT, "WF_Welt.json"), encoding="utf-8"))
    NX, NY = info["punkte"]
    step = info["schritt_cm"] / 100.0
    raw = np.fromfile(os.path.join(WELT, "WF_Welt_Hoehen.r16"), dtype="<u2")
    H = ((raw.astype(np.float32) - 32768.0) / 128.0).reshape(NY, NX).T          # H[x, y], 2 m
    free = H > 1.5
    # the band where it joins the Aschenmark stays as it is
    free[: int(info.get("uebergang_m", 240) / step), :] = False
    return plan(H, step, (info["ursprung_cm"][0] / 100.0, info["ursprung_cm"][1] / 100.0), "Wurzelforst", free)


def main():
    parts = aschenmark() + wurzelforst()
    meshes = {}
    for kind, names in MESHES.items():
        for name in names:
            meshes[name] = {"mesh": "{0}/{1}.{1}".format(PARTS, name), "art": kind, "kollision": False,
                            "materials": ["{0}/MI_HK_Pfuetze.MI_HK_Pfuetze".format(PARTS)] if kind == "Pfuetze" else []}
    out = os.path.join(WELT, "Welt_Bodendetail.json")
    json.dump({"info": "Tools/Welt/welt_bodendetail.py", "meshes": meshes, "teile": parts}, open(out, "w", encoding="utf-8"))
    print("TEILE", len(parts), "->", out)


main()
