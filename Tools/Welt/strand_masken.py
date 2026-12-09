# Strand masks for the ground materials (09.12.2026): from Saved/Gelaende/Kueste_<landscape>.u8 (written by kuesten_form.py)
# one RGBA picture per landscape, texel = landscape vertex: R black ash sand, G gravel (the Maul), B mud flat (Wurzelforst),
# A grey shingle (coves of the Sturmzinnen). Cliffs get nothing: the ground material already shows rock on steep slopes.
# The material gates them by height and slope, so only the low, flat strip by the water turns to beach.
# Run with the engine's python (not -I, it needs PIL): python strand_masken.py
import json
import os

from PIL import Image, ImageFilter

DIR = "C:/Projekte/Vael/Saved/Gelaende"
OUT = DIR + "/strand"
CHANNEL = {4: 0, 3: 1, 5: 2, 2: 3}          # Asche, Geroell, Watt, Bucht


def main():
    os.makedirs(OUT, exist_ok=True)
    meta = json.load(open(DIR + "/Gelaende.json"))
    for name in ("Aschenmark_Gelaende", "Wurzelforst_Gelaende", "Sturmzinnen_Gelaende"):
        sx, sy = meta[name]["size"]
        kind = open("{}/Kueste_{}.u8".format(DIR, name), "rb").read()
        bands = []
        for value in (4, 3, 5, 2):
            mask = Image.frombytes("L", (sx, sy), bytes(255 if k == value else 0 for k in kind))
            bands.append(mask.filter(ImageFilter.GaussianBlur(3)))
        # x = landscape i (world X), y = landscape j (world Y)
        Image.merge("RGBA", bands).save("{}/T_Strand_{}.png".format(OUT, name.split("_")[0]))
        print(name, "ok")


main()
