"""Gibt einem Tripo-FBX-Export den Vael-Namen, ohne die Texturverweise zu brechen.

Tripo liefert tripo_convert_<id>.fbx + tripo_convert_<id>.fbm/<task>_basecolor.jpg usw.
Das Skript schreibt <Name>.fbx + <Name>.fbm/<Name>_basecolor.jpg usw. in denselben Ordner
und setzt alle Pfade im FBX auf die neuen relativen Namen. Geometrie bleibt Byte für Byte gleich.

Aufruf:
  blender.exe -b --factory-startup -P tripo_fbx_umbenennen.py -- <tripo.fbx> <Name> [--alt-loeschen]
"""
import os
import re
import shutil
import sys

import addon_utils

addon_utils.enable("io_scene_fbx")
from io_scene_fbx import encode_bin, parse_fbx  # noqa: E402

ARRAY_ADD = {
    ord("f"): "add_float32_array",
    ord("d"): "add_float64_array",
    ord("l"): "add_int64_array",
    ord("i"): "add_int32_array",
    ord("b"): "add_bool_array",
    ord("c"): "add_byte_array",
}
SCALAR_ADD = {
    ord("Y"): "add_int16",
    ord("C"): "add_char",  # parse_fbx liest 'C' als 1-Byte-bytes
    ord("B"): "add_int8",
    ord("I"): "add_int32",
    ord("F"): "add_float32",
    ord("D"): "add_float64",
    ord("L"): "add_int64",
    ord("R"): "add_bytes",
}


def umwandeln(elem, ersetzen):
    neu = encode_bin.FBXElem(elem.id)
    for typ, wert in zip(elem.props_type, elem.props):
        if typ == ord("S"):
            neu.add_string(ersetzen(wert))
        elif typ in SCALAR_ADD:
            getattr(neu, SCALAR_ADD[typ])(wert)
        elif typ in ARRAY_ADD:
            getattr(neu, ARRAY_ADD[typ])(wert)
        else:
            raise ValueError("Unbekannter FBX-Typ %r in %r" % (chr(typ), elem.id))
    for kind in elem.elems:
        neu.elems.append(umwandeln(kind, ersetzen))
    return neu


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    quelle, name = os.path.abspath(args[0]), args[1]
    alt_loeschen = "--alt-loeschen" in args
    ordner = os.path.dirname(quelle)
    alt_stamm = os.path.splitext(os.path.basename(quelle))[0]
    alt_fbm = os.path.join(ordner, alt_stamm + ".fbm")
    neu_fbm = os.path.join(ordner, name + ".fbm")
    os.makedirs(neu_fbm, exist_ok=True)

    # Texturen kopieren: <task>_basecolor.jpg -> <Name>_basecolor.jpg
    umbenannt = {}
    aufgaben_ids = set()
    for datei in sorted(os.listdir(alt_fbm)):
        m = re.match(r"^(.*?)_([a-z]+)(\.[a-z]+)$", datei)
        neu_datei = name + "_" + m.group(2) + m.group(3) if m else datei
        if m:
            aufgaben_ids.add(m.group(1))
        shutil.copy2(os.path.join(alt_fbm, datei), os.path.join(neu_fbm, neu_datei))
        umbenannt[datei] = neu_datei

    def ersetzen(wert):
        text = wert.decode("utf8", "surrogateescape")
        for alt, neu in umbenannt.items():
            if alt in text:
                # absolute Server-Pfade und relative Pfade auf den neuen relativen Pfad setzen
                if "/" in text or "\\" in text:
                    text = name + ".fbm/" + neu
                else:
                    text = text.replace(alt, neu)
        text = text.replace(alt_stamm, name)
        for aufgabe in aufgaben_ids:  # Material-/Texturnamen wie <task>_basecolor
            text = text.replace(aufgabe, name)
        text = re.sub(r"tripo_mat_[0-9a-f]+", "M_" + name, text)
        text = re.sub(r"tripo_(node|mesh)_[0-9a-f-]+", name, text)
        return text.encode("utf8", "surrogateescape")

    wurzel, version = parse_fbx.parse(quelle)
    neu_wurzel = encode_bin.FBXElem(b"")
    for kind in wurzel.elems:
        neu_wurzel.elems.append(umwandeln(kind, ersetzen))
    ziel = os.path.join(ordner, name + ".fbx")
    encode_bin.write(ziel, neu_wurzel, version)

    # Prüfen: neu einlesen, alle Texturpfade müssen existieren
    pruef, _ = parse_fbx.parse(ziel)
    pfade = set()

    def sammeln(e):
        for typ, wert in zip(e.props_type, e.props):
            if typ == ord("S") and re.search(rb"\.(jpg|png)$", wert):
                pfade.add(wert.decode("utf8"))
        for k in e.elems:
            sammeln(k)

    sammeln(pruef)
    fehlt = [p for p in pfade if not os.path.exists(os.path.join(ordner, p))]
    print("FBX geschrieben:", ziel)
    print("Texturpfade:", sorted(pfade))
    if fehlt:
        raise SystemExit("Fehlende Texturen: %r" % fehlt)

    if alt_loeschen:
        os.remove(quelle)
        shutil.rmtree(alt_fbm)
        print("Alte Tripo-Dateien entfernt.")


main()
