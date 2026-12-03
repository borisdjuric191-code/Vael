"""Puts the clip check frames of a creature side by side: one row per clip (vorschau/clips -> vorschau/kontakt_<ansicht>.png).
    python Tools/Sturmzinnen/kontakt.py <Name> [seite|spiel]"""
import glob
import os
import sys
from PIL import Image, ImageDraw

QUELLEN = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))), "Vael_Quellen")
name = sys.argv[1]
ansicht = sys.argv[2] if len(sys.argv) > 2 else "seite"
ordner = os.path.join(QUELLEN, name, "vorschau", "clips")
zeilen = {}
for f in sorted(glob.glob(os.path.join(ordner, "*_%s_*.png" % ansicht))):
    clip = os.path.basename(f).rsplit("_%s_" % ansicht, 1)[0]
    zeilen.setdefault(clip, []).append(f)
w = h = 300
bild = Image.new("RGB", (w * max(len(v) for v in zeilen.values()), h * len(zeilen)), (60, 60, 60))
d = ImageDraw.Draw(bild)
for r, (clip, fs) in enumerate(zeilen.items()):
    for c, f in enumerate(fs):
        bild.paste(Image.open(f).convert("RGB").resize((w, h)), (c * w, r * h))
    d.text((6, r * h + 6), clip, fill=(255, 255, 0))
ziel = os.path.join(QUELLEN, name, "vorschau", "kontakt_%s.png" % ansicht)
bild.save(ziel)
print(ziel)
