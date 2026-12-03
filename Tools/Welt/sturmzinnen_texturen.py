"""
Kachelbare Felstextur der Sturmzinnen (Nachtziel B, 04.12.2026, keine Fab-Pakete): T_SZ_Fels_D / _N, eine Kachel = 4 m.
Schichtgestein mit Klüften: waagrechte Bänder, schräge Risse, grobe Flächen. Farbe hell-neutral, den Ton gibt das Material.

  py Tools/Welt/sturmzinnen_texturen.py C:/Projekte/Vael_Quellen/Sturmzinnen_Landschaft/texturen
"""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import akademie_texturen as at  # noqa: E402

at.OUT = sys.argv[1] if len(sys.argv) > 1 else "C:/Projekte/Vael_Quellen/Sturmzinnen_Landschaft/texturen"
os.makedirs(at.OUT, exist_ok=True)
N = at.N


def fels():
    y, x = np.mgrid[0:N, 0:N] / N
    warp = at.tile_noise(3, 3, 41)
    strata = np.sin((y * 9 + warp * 1.6) * 2 * np.pi) * 0.5 + 0.5          # Schichtbänder
    cracks_a = np.abs(np.sin((x * 5 + y * 2 + at.tile_noise(4, 3, 42) * 0.8) * 2 * np.pi))
    cracks_b = np.abs(np.sin((x * 3 - y * 7 + at.tile_noise(5, 3, 43) * 0.6) * 2 * np.pi))
    crack = np.clip(1.0 - np.minimum(cracks_a, cracks_b) * 14.0, 0, 1)       # dünne dunkle Linien
    coarse = at.tile_noise(6, 4, 44)
    fine = at.tile_noise(40, 3, 45)
    h = 0.45 * coarse + 0.25 * strata + 0.15 * fine - 0.5 * crack
    base = 0.62 + 0.18 * coarse + 0.08 * strata + 0.06 * fine - 0.35 * crack
    tint = at.tile_noise(2, 2, 46) * 0.06 - 0.03
    alb = np.dstack([base * (1 + tint), base, base * (1 - tint)])
    at.save("T_SZ_Fels", alb, h, 7.0)


if __name__ == "__main__":
    fels()
