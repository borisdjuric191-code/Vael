# Three ground layers of the Aschenmark from the Fab scans (Boris 09.12.2026: "mit den 3 Bodenflächen experimentieren, damit
# der Boden nicht so monoton ist, und für die Wege etwas anderes"). Runs after aschenmark_boden.py and overwrites:
#   L0 Asche   <- Ash Pile (Quixel), pale fine ash with lumps and drifts
#   L2 Schlacke<- Lava Stone Ripple (Quixel), ropy cooled lava
#   L7 Weg     <- Icelandic Lava Sand (Quixel), dark trodden lava sand: the paths read dark against the pale ash
# Same packing as aschenmark_boden.py (BH: albedo + height, NR: normal XY + roughness + occlusion), 2048 px.
# The scans' normal maps are checked against their own height and flipped in Y if they point the other way.
#
#   blender -b --factory-startup -P Tools/Welt/aschenmark_boden_fab.py -- C:/Projekte/Vael_Quellen/Aschenmark/boden C:/Projekte/Vael_Quellen/Aschenmark_Kulisse/fab

import os
import sys

import bpy
import numpy as np

args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
root = args[0] if args else "C:/Projekte/Vael_Quellen/Aschenmark/boden"
fab = args[1] if len(args) > 1 else "C:/Projekte/Vael_Quellen/Aschenmark_Kulisse/fab"
OUT = os.path.join(root, "export")
S = 2048


def load(path):
    image = bpy.data.images.load(path)
    image.colorspace_settings.name = "Non-Color"
    w, h = image.size
    a = np.array(image.pixels[:], dtype=np.float32).reshape(h, w, 4)
    bpy.data.images.remove(image)
    while a.shape[0] > S:
        a = (a[0::2, 0::2] + a[1::2, 0::2] + a[0::2, 1::2] + a[1::2, 1::2]) * 0.25
    return a


def save(a, name):
    image = bpy.data.images.new(name, S, S, alpha=True, float_buffer=False)
    image.colorspace_settings.name = "Non-Color"
    image.pixels.foreach_set(np.ascontiguousarray(np.clip(a, 0, 1)).astype(np.float32).ravel())
    image.filepath_raw = os.path.join(OUT, name + ".png")
    image.file_format = "PNG"
    image.save()
    bpy.data.images.remove(image)


def grade(rgb, saturation, tint, gain):
    grey = rgb.mean(axis=2, keepdims=True)
    return (grey + (rgb - grey) * saturation) * np.array(tint) * gain


def scan(folder):
    files = os.listdir(os.path.join(fab, folder))

    def get(kind):
        name = next(f for f in files if f.endswith("_" + kind + ".jpg"))
        return load(os.path.join(fab, folder, name))
    rgb = get("BaseColor")[..., :3]
    height = get("Displacement")[..., 0]
    normal = get("Normal")
    rough = get("Roughness")[..., 0]
    ao = get("AO")[..., 0]
    nx, ny = normal[..., 0], normal[..., 1]
    # which way is Y: compare with the slope of the scan's own height (image rows run top to bottom in Blender's buffer)
    dy = np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)
    if np.mean((ny - 0.5) * -dy) < 0:
        ny = 1.0 - ny
        print("[BodenFab] %s: Normal Y gedreht" % folder)
    return rgb, height, nx, ny, rough, ao


def layer(index, albedo, height, nx, ny, rough, ao):
    height = (height - height.min()) / max(height.max() - height.min(), 1e-5)
    save(np.dstack([albedo, height]), "L{}_BH".format(index))
    save(np.dstack([nx, ny, rough, ao]), "L{}_NR".format(index))
    print("[BodenFab] L%d: Helligkeit %.3f" % (index, float(albedo.mean())))


# 0 Asche: the ash pile, a touch warmer, as bright as the ash before it (mean 0.30)
rgb, h, nx, ny, r, ao = scan("AshPile")
layer(0, grade(rgb, 0.5, (1.0, 0.98, 0.95), 1.19), h, nx, ny, np.clip(r * 1.05, 0, 1), ao)

# 2 Schlacke: the ropy lava as it is, a little rust in the hollows
rgb, h, nx, ny, r, ao = scan("LavaRipple")
hollow = np.clip((0.45 - (h - h.min()) / max(h.max() - h.min(), 1e-5)) * 3, 0, 1)
rgb = rgb * (1 - hollow[..., None] * 0.25) + np.array([0.22, 0.11, 0.05]) * hollow[..., None] * 0.25
layer(2, grade(rgb, 0.8, (1.0, 0.97, 0.95), 0.68), h, nx, ny, r, ao)

# 7 Weg: dark lava sand, trodden: flatter height, a little smoother
rgb, h, nx, ny, r, ao = scan("LavaSand")
layer(7, grade(rgb, 0.6, (1.0, 0.96, 0.92), 1.45), h * 0.6, nx * 0.7 + 0.15, ny * 0.7 + 0.15, np.clip(r * 0.92, 0, 1), ao)
