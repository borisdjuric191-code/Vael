"""Sturmzinnen creatures (2026-12-03), step 6: export/SK_<Name>.fbx with every clip (tangents along, as for the
Orden skins) and the baked skin maps of tier_huelle (export/haut/T_*) as the textures next to it.
    blender -b --factory-startup -P Tools/Sturmzinnen/tier_export.py -- <Name>
Then in Unreal (editor closed): UnrealEditor-Cmd Vael.uproject -run=pythonscript
    -script="C:/Projekte/Vael/Tools/Nachtwesen/05_unreal_import.py <Name>"   -> /Game/Vael/Kreaturen/Sturmzinnen/<Name>
"""
import glob
import os
import shutil
import sys

HIER = os.path.dirname(os.path.abspath(__file__))
sys.path.append(os.path.join(os.path.dirname(HIER), "Nachtwesen"))
import bau  # noqa: E402
import gemein  # noqa: E402

name = sys.argv[sys.argv.index("--") + 1]
bau.TANGENTEN = True
bau.exportieren(name)
for datei in glob.glob(gemein.ordner(name, "export", "haut", "T_*.png")):
    shutil.copyfile(datei, gemein.ordner(name, "export", os.path.basename(datei)))
    gemein.log(name, "Haut-Textur:", os.path.basename(datei))
# bau.exportieren copies Tripo's own maps next to the FBX as T_*.jpg; they belong to the old UV layout and the import
# prefers JPG, so they would land on the new skin (the Donnerbock came out chrome): only the baked maps stay
for datei in glob.glob(gemein.ordner(name, "export", "T_*.jpg")):
    os.remove(datei)
    gemein.log(name, "Tripo-Textur entfernt:", os.path.basename(datei))
