# Archiv: Skripte der alten Werkstatt-Karten

Seit dem 09.12.2026 gibt es nur noch eine Karte: **L_Vael**. Darin liegen alle Regionen, die Höhlen des Eisenschlunds, die Glutkammer, die Halle im Urbaum und der Seherturm.

Die Skripte hier bauten früher in die Werkstatt-Karten L_Aschenmark, L_Wurzelforst_Blockout, L_Glutkammer, L_Urbaum, L_Weltprobe oder L_GlutkammerProbe. Die Port-Skripte kopierten diese Karten dann nach L_Vael. Die Karten sind gelöscht. Ihr Inhalt steckt in L_Vael und wird dort direkt bearbeitet.

**Diese Skripte nicht mehr laufen lassen.**
- Sie suchen Karten, die es nicht mehr gibt.
- Die beiden Port-Skripte würden außerdem überschreiben, was inzwischen in L_Vael geändert wurde.

Wer etwas davon wieder braucht, richtet es auf L_Vael aus. Als Vorlage dienen:
- `Scripts/vael_einbau.py`: setzt einen Innenraum neben das Land.
- `Scripts/BuildUrbaumRefugium.py` und `Scripts/PlaceNpcTiere.py`: bauen direkt in L_Vael. Punkte aus dem alten Wurzelforst-Blockout rechnet PlaceNpcTiere in Weltkoordinaten um.

Die gelöschten Karten stehen noch in der Git-Historie (letzter Stand vor dem Commit „Nur noch eine Karte“).
