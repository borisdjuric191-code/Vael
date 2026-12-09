# Offene Welt L_Vael · Übergabe (Stand 13. November 2026)

> **Seit 09.12.2026 gibt es nur noch eine Karte: L_Vael.**
> - Editor und Spiel starten darin.
> - Gelöscht sind die Werkstatt-Karten L_Aschenmark, L_Wurzelforst_Blockout und L_Eisenschlund, die Innenkarten L_Glutkammer, L_Urbaum und L_Seherturm sowie die Probekarten.
> - Glutkammer, Halle im Urbaum, Seherturm und Höhlen liegen als Innenräume südlich neben dem Land (`Scripts/Data/Welt/Innenraeume.json`, `Scripts/vael_einbau.py`). Man betritt sie über Türen ohne Ladebild.
> - Die Port-Skripte und die Skripte der Werkstatt-Karten liegen in `Scripts/Archiv/Werkstattkarten` und laufen nicht mehr.
> - Was unten über Werkstatt-Karten und Ports steht, ist Geschichte.

Die Welt besteht aus vier Regionen im Ring um das Herz, offen verbunden in **L_Vael**. Übersichtskarte: `Docs/Karte/vael_regionen.png` (auch in der Lore-Bibel, Reiter „Weltkarte“). Vorgehen von Boris: erst alle Karten grob, Details (Dörfer, Häuschen, NPC-Plätze, Nähte) später mit Liebe.

## Regionen und wo sie herkommen

| Region | Gelände (Daten) | Bau in L_Vael | Tag (ein neuer Lauf ersetzt nur das) |
| --- | --- | --- | --- |
| I Aschenmark | `Tools/Welt/aschenmark_welt.py` (Blender) | `Scripts/BuildVaelWelt.py` + `PortAschenmarkToWelt.py`, `AusbauAschenmark.py`, `FillAschenmark.py`, `PlaceErze.py` | verschieden, siehe Skriptköpfe |
| II Wurzelforst | Werkstatt `L_Wurzelforst_Blockout`; `Tools/Welt/wurzelforst_welt.py` | `Scripts/PortWurzelforstToWelt.py` (kopiert den Blockout gedreht hinein) | `VaelWurzelforst` |
| III Sturmzinnen | `Tools/Welt/sturmzinnen_welt.py` | `Scripts/BuildSturmzinnen.py` | `VaelSturmzinnen` |
| IV Eisenschlund | `Tools/Welt/eisenschlund_welt.py`, Felsteile `Tools/Welt/eisenschlund_fels.py` (Blender) | `Scripts/BuildEisenschlund.py`, dann `Scripts/BuildEisenschlundSchluchten.py` | `VaelEisenschlund`, `VaelSchluchten` |

Danach immer: `py Tools/Welt/vael_karte.py` + `Scripts/CreateWorldMaps.py` (Minikarte/Weltkarte) und für die Übersicht `py Tools/Welt/vael_regionen_karte.py`.

**Wichtig beim Ausfüllen:** Dinge, die Skripte setzen, verschwinden beim nächsten Lauf des jeweiligen Skripts. Neues von Hand im Editor oder mit eigenem Tag/Ordner setzen, nicht in die Ordner der Skripte. Im Wurzelforst wird im Blockout gearbeitet und danach `PortWurzelforstToWelt.py` laufen gelassen.

## Wichtige Stellen (Weltmeter: X Norden, Y Osten)

- Übergänge: Aschenpass (2016 / 965), Seilbrücke über die Lücke (3802 / 2732), Nackenstieg (2902 / 5830), Schlackentor-Stollen (Aschenmark 1131 / 2288 ⇄ Eisenschlund 1150 / 2690, `AVaelPassage`).
- Testen: `VaelTeleport <X> <Y>` (Meter), `VaelWeather Schnee|Blizzard|...`, Lauftest `-VaelStreamTest` (Route 1–27, 100+, 200+, 300+).
- Das Spiel startet man für Tests mit `UnrealEditor.exe ... -game`, nicht mit `UnrealEditor-Cmd.exe -game` (das startet nicht).

## Offen (für den Feinschliff)

- Sturmzinnen und Eisenschlund: keine Gegner, Orte sind graue Platzhalter (Akademie, Grubenstadt, Schmelzen ...), Nid-Quellen nur Scheiben.
- Eisenschlund-Schluchten: zweiter Durchgang (15.11.).
  - Ein unsichtbares Schattendach (wirft nur Schatten) macht die Schlucht dunkel. Durch Lücken fallen Lichtkegel.
  - Laternen mit warmen Lichtpfützen.
  - Dunkler, kühler Boden-Decal (`M_ES_Schluchtboden`).
  - Geröll am Rand, der freie Weg ist ~10 m breit.
  - Rauere Wände mit gezackter Krone.
  - Offen: Das Geröll sind ~4500 einzelne Actors; besser später als Instanzen oder mit Nanite. Bis jetzt nur ein paar Bilder angesehen.
  - Höhlen: eigene Innenlevel aus einem Baukasten und einem Textgrundriss, siehe `Docs/Eisenschlund_Hoehlen.md`. Die erste ist die Gildenmine (`L_Gildenmine`), ihr Eingang liegt am Kernerz-Stollen.
  - Der Wetter-Vorschlag (Staub, Glutregen, Rostregen, Beben) ist noch nicht gebaut.
- Nähte: Bodentextur-Kante am Aschenpass, Küstensprung (siehe `Scripts/Data/Welt/AM_Naht.json`).
- Das Herz (Region V) in der Mitte ist noch nicht entworfen.
