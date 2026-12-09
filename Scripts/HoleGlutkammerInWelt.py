# Holt die Glutkammer (das Refugium der Aschenmark, bisher das eigene Level L_Glutkammer) in die offene Welt L_Vael, neben das Land
# (Boris 09.12.2026: nur noch eine Karte). Einmal gelaufen am 09.12.2026; danach wird die Glutkammer direkt in L_Vael bearbeitet
# (Ordner "Aschenmark/Glutkammer (innen)", Tag VaelGlutkammer). L_Glutkammer gibt es seitdem nicht mehr, nur noch in der Git-Historie.
#
# - Ort: Scripts/Data/Welt/Innenraeume.json, Einbau: vael_einbau.py (Dach, Nachbearbeitung nur im Raum, Innenraum-Box "Glutkammer")
# - die Waage zählt die Beete der Glutkammer als die Pflanzen in dieser Box (UVaelBalanceSubsystem::RefugiumPlace)
# - hinein: VaelWurzelpfad Glutkammer 1 (springt zur Ankunft, Tag VaelAnkunft_Glutkammer) oder per Lager-Reise; einen Eingang in der
#   Welt hatte die Glutkammer auch vorher nicht
#
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/HoleGlutkammerInWelt.py" -AllowCommandletRendering -unattended -nosplash
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vael_einbau  # noqa: E402

QUELLE = "/Game/Vael/Maps/Refugium/L_Glutkammer"

if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(QUELLE):
    raise RuntimeError("konnte " + QUELLE + " nicht öffnen")
world, versatz, ankunft, neu = vael_einbau.einbauen("Glutkammer", "VaelGlutkammer", "Aschenmark/Glutkammer (innen)", belichtung=0.0)
vael_einbau.speichern(world)
vael_einbau.log("Glutkammer fertig: Ankunft {:.0f} / {:.0f} / {:.0f} m".format(ankunft.x / 100, ankunft.y / 100, ankunft.z / 100))
