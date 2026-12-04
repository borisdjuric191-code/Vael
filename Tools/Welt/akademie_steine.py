"""Steinbibliothek aus den Tripo-Prunkstücken (Boris 04.12.2026: "schneide wirklich Ziegel für Ziegel heraus, damit wir das
als eigenes Design verwenden können").

Die Steine der Tripo-Modelle sind in die Farbtextur gemalt (die Geometrie darunter ist glatt). Darum werden die Modelle zuerst
orthografisch und unbeleuchtet erfasst (Tools/Welt/akademie_erfassen.py, 200 Pixel je Meter, Albedo + Tiefe). Dieses Skript
sucht darin die Fugen (dunkle, schmale Täler in der Helligkeit plus Sprünge in der Tiefe), trennt jeden Stein als eigene Fläche
heraus und legt ihn als Bild mit Alpha-Maske in die Bibliothek:

    Vael_Quellen/Akademie/steine/<Art>/<Quelle>_<nr>.png      Stein mit Maske, 200 px je Meter
    Vael_Quellen/Akademie/steine/<Art>/steine.json            Maße (m), Ton, Quelle, Lage im Bild
    Vael_Quellen/Akademie/steine/<Art>/_kontrolle_<Quelle>.png  Erfassung mit eingefärbten Steinen zum Prüfen

Arten: quader (Mauersteine), platten (Bodenplatten), schuppen (Schiefer der Helme).

    py Tools/Welt/akademie_steine.py <Erfassungsordner>
"""
import json
import os
import sys

import numpy as np
from PIL import Image
from scipy import ndimage as ndi

ERF = sys.argv[1] if len(sys.argv) > 1 else "C:/Projekte/Vael_Quellen/Akademie/erfassung"
AUS = "C:/Projekte/Vael_Quellen/Akademie/steine"
PPM = 200.0

# Art: [(Erfassung, Ausschnitt x0, y0, x1, y1 in Pixeln oder None, Fugengröße px)]
QUELLEN = {
    "quader": [("ruine_mY", None, 9), ("ruine_pX", None, 9), ("ruine_mX", None, 9), ("ruine_pY", None, 9),
               ("fassade_mY", None, 9), ("fassade_pX", None, 9), ("fassade_mX", None, 9), ("fassade_pY", None, 9),
               ("kuppel_mY", (0, 2300, 3199, 4408), 9), ("turmhelm_mY", (0, 2200, 1600, 3410), 9)],
    "platten": [("ruine_pZ", None, 11)],
    "schuppen": [("kuppel_mY", (300, 300, 2900, 2050), 7), ("turmhelm_mY", (150, 250, 1450, 2150), 7)],
}
# erlaubte Steinmaße je Art in Metern (kurze Seite min, lange Seite max)
SCHWELLE = {"quader": 0.02, "platten": 0.03, "schuppen": 0.03}
MASSE = {"quader": (0.16, 1.6), "platten": (0.25, 2.2), "schuppen": (0.06, 0.6)}


def laden(name, box):
    a = np.asarray(Image.open(os.path.join(ERF, name + "_albedo.png")).convert("RGBA")).astype(float) / 255
    h = np.asarray(Image.open(os.path.join(ERF, name + "_hoehe.png"))).astype(float)
    h = h / (65535.0 if h.max() > 255 else 255.0)
    if box:
        x0, y0, x1, y1 = box
        a, h = a[y0:y1, x0:x1], h[y0:y1, x0:x1]
    return a, h


def steine_finden(a, h, fuge, art):
    rgb, alpha = a[..., :3], a[..., 3]
    lum = rgb @ np.array([0.3, 0.59, 0.11])
    # Fugen: schmale dunkle Täler (Black-Top-Hat) relativ zum Umfeld
    glatt = ndi.gaussian_filter(lum, 0.8)
    tal = ndi.grey_closing(glatt, size=(fuge, fuge)) - glatt
    fugen = tal > SCHWELLE[art]
    # einzelne Punkte (Poren) sind keine Fugen
    lab0, n0 = ndi.label(fugen)
    groesse = ndi.sum(fugen, lab0, np.arange(n0 + 1))
    fugen = groesse[lab0] >= 25
    # unterbrochene Fugen schließen: Lager- und Stoßfugen laufen waagrecht und senkrecht, Plattenfugen in alle Richtungen
    if art == "quader":
        fugen = fugen | ndi.binary_closing(fugen, structure=np.ones((1, 17))) | ndi.binary_closing(fugen, structure=np.ones((17, 1)))
    else:
        fugen = ndi.binary_closing(fugen, structure=np.ones((5, 5)))
    # Sprünge in der Tiefe (vorstehende Gesimse, gekippte Steine)
    gy, gx = np.gradient(ndi.gaussian_filter(h, 1.0))
    fugen |= np.hypot(gx, gy) > 0.003
    # Farbiges (Gold, Glas, Moos) gehört nicht zu den Steinen
    mx, mn = rgb.max(2), rgb.min(2)
    satt = (mx - mn) / np.maximum(mx, 1e-3)
    fremd = (alpha < 0.9) | (lum < 0.15)
    if art != "schuppen":
        fremd |= satt > 0.28
    fugen = fugen | ndi.binary_dilation(fremd, iterations=2)
    stein = ~fugen
    lab, n = ndi.label(stein)
    lo, hi = MASSE[art]
    out = []
    for i, sl in enumerate(ndi.find_objects(lab), start=1):
        if sl is None:
            continue
        m = lab[sl] == i
        hh, ww = m.shape
        kurz, lang = min(hh, ww) / PPM, max(hh, ww) / PPM
        if kurz < lo or lang > hi or lang / max(kurz, 1e-3) > 5.5:
            continue
        fuell = m.sum() / m.size
        if fuell < (0.55 if art != "platten" else 0.45):
            continue
        # eben genug (ein Stein auf einer Fläche, nicht über eine Kante)
        if h[sl][m].std() > 0.02:
            continue
        # Glas und Schatten aussortieren: Mauersteine und Platten sind hell und eher warm, Schuppen dürfen blau sein
        mittel = rgb[sl][m].mean(0)
        if art != "schuppen" and (mittel.mean() < 0.33 or mittel[2] > mittel[0] + 0.02):
            continue
        # Maske um die halbe Fuge wachsen lassen, damit die Kante vom Stein selbst kommt
        m2 = ndi.binary_dilation(lab[sl] == i, iterations=1)
        out.append((sl, m2, rgb[sl], lum[sl][m].mean(), fuell, lum[sl][m].std()))
    return lab, out


def main():
    for art, liste in QUELLEN.items():
        ziel = os.path.join(AUS, art)
        os.makedirs(ziel, exist_ok=True)
        for f in os.listdir(ziel):
            if f.endswith(".png") or f.endswith(".json"):
                os.remove(os.path.join(ziel, f))
        info = []
        for name, box, fuge in liste:
            a, h = laden(name, box)
            lab, steine = steine_finden(a, h, fuge, art)
            kontrolle = (a[..., :3] * 0.55 * 255).astype(np.uint8)
            r = np.random.default_rng(1)
            for k, (sl, m, rgb, ton, fuell, streu) in enumerate(steine):
                bild = np.dstack([rgb, m.astype(float)])
                datei = "%s_%03d.png" % (name, k)
                Image.fromarray((bild * 255).astype(np.uint8)).save(os.path.join(ziel, datei))
                hh, ww = m.shape
                info.append({"datei": datei, "quelle": name, "breite_m": round(ww / PPM, 3), "hoehe_m": round(hh / PPM, 3),
                             "ton": round(float(ton), 3), "fuell": round(float(fuell), 3), "streu": round(float(streu), 3), "lage": [int(sl[1].start), int(sl[0].start)]})
                farbe = r.integers(60, 255, 3)
                ks = kontrolle[sl]
                ks[m] = (ks[m] * 0.5 + farbe * 0.5).astype(np.uint8)
            Image.fromarray(kontrolle).save(os.path.join(ziel, "_kontrolle_%s.png" % name))
            print("[Steine] %-9s %-12s %4d Steine" % (art, name, len(steine)))
        with open(os.path.join(ziel, "steine.json"), "w", encoding="utf-8") as fh:
            json.dump(info, fh, indent=1)
        print("[Steine] %s: %d Steine gesamt" % (art, len(info)))


if __name__ == "__main__":
    main()
