# Morgenbericht Sturmzinnen – Nacht 3./4. Dezember 2026

Abgearbeitet wurde die Liste in [Sturmzinnen_Nachtziele.md](Sturmzinnen_Nachtziele.md) in der dort genannten Reihenfolge. **Alle Punkte A–F sind abgehakt.**

**Commits:**

| Commit | Inhalt |
| --- | --- |
| 6757e4a17 | Hörner und Wege repariert, Wetter je Gebiet (Klar mit Polarlicht, Blizzard, Gipfelblitze), Gotik-Baukasten, Akademie außen, Seherturm innen, Fels, Eis, Wald und Landmarken |
| 4f63e8208 | Innenmaterialien ohne Schnee, Teppiche und Galerien, Innenbelichtung, Schneeboden, wärmere Fenster |
| 43ea2ca1e | Sieben Sturmtiere nach Gebiet (19 Spawner), dichtere Pflanzen, Bücherschwamm an der Akademie |
| c92dc0c54 | Bannkatze, Lawinenschrat und Sturmhulda im Spiel; Tripo-Prunkstücke an der Akademie |

**Rahmen eingehalten:**

- **Tripo:** 180 von 200 Credits verbraucht, ohne Retopo. Es wurde nichts mehr nachgeneriert, Exporte sind kostenlos.
- **Fab:** keine Fab-Pakete.
- **Nicht angefasst:** Die vier gesperrten Dateien (`M_Vael_Schein`, die beiden `MI_WB_Fels_*`, `Testtier/`) sind in keinem Commit.

## Fertig

### A – Wetter

- Neue Wetterlage **Klar**: tags klar, nachts mit Polarlicht in Grün, Blau und Rosa.
- Dichterer **Schneesturm** mit Whiteout.
- **Gewitter**: Blitze schlagen in Gipfel und in die Akademie-Krone ein.
- Eigene Wettermischung je Gebiet.

### B – Gelände

- Hörner und Wege repariert.
- Felsnadeln, Schluchten mit Treppen und Brücken.
- Eisbögen, gefrorener Wasserfall, Eiszapfen.
- Schneewald, Felsbrocken, Landmarken (Rippen und Monolithe).

### C – Akademie

- Gotik-Baukasten auf 4-m-Raster.
- Der Seherturm ersetzt den alten Platzhalter. Dazu kommen Vorhof, Damm mit Laternen und warm leuchtende Fenster.
- **Tripo-Prunkstücke** (C3):
  - **Turmkrone/Kuppel**: 16 × 16 × 22 m, auf 48 m Höhe, mit Blitzziel an der Spitze.
  - **Brunnen** im Vorhof: 7 m.
  - **Eisentor** am Vorhof: 8 × 7,9 m.
  - **Relikt (Augenlinse)** im Seherturm.

### D – Innenräume

- Material „Akademie hell“ in heller und verwitterter Fassung.
- Einrichtung: Teppiche, Regale, Kanzeln, Pulte, Leuchter, Galerien und Wendeltreppen.
- Torhalle und Bibliothek eingerichtet, das Licht überstrahlt nicht mehr.

### E – Tiere und Pflanzen

- **Sieben Sturmtiere** sind nach Gebiet verteilt.
- Drei **neue Tripo-Kreaturen** sind durch die ganze Fabrik gelaufen: Skelett, Clips, Hülle, Wärme, Export, Import, Blueprint, Material und Spawner. Insgesamt gibt es jetzt 25 Spawner.

| Tier | Rolle | Leben | Platz | Eigenheit |
| --- | --- | --- | --- | --- |
| **Bannkatze** | normal, zu zweit | 120 | Ruinen um die Akademie | sechs Beine (das mittlere Paar schwingt mit), Schnuppern |
| **Lawinenschrat** | Elite, allein | 800 | Schneehänge unter den Hörnern | Brüllen, Beben, betäubender Stampfer |
| **Sturmhulda** | Elite | 520 | bei einem Grollhetzer-Rudel und am Blitzfeld | Heulen, Blitzschimmer (Luft-Angriffe) |

- Pflanzen dicht nach Gebiet und Höhe gestreut, dazu Bücherschwamm an der Akademie.

### F – Screenshots und dieser Bericht

## Bilder

### Akademie

![Akademie bei Tag](Bilder/Nacht1204_Akademie_Tag.jpg)
![Turmkrone (Tripo-Kuppel)](Bilder/Nacht1204_Akademie_Krone.jpg)
![Akademie im Gewitter](Bilder/Nacht1204_Akademie_Gewitter.jpg)
![Akademie nachts im Schnee](Bilder/Nacht1204_Akademie_Nacht_Schnee.jpg)
![Vorhof mit Tripo-Brunnen und Eisentor](Bilder/Nacht1204_Vorhof_Brunnen_Tor.jpg)
![Innen: Torhalle](Bilder/Nacht1204_Innen_Torhalle.jpg)

### Gebiete und Wetter

![Blitzfeld im Gewitter](Bilder/Nacht1204_Blitzfeld_Gewitter.jpg)
![Zahnreihe im Wind](Bilder/Nacht1204_Zahnreihe_Wind.jpg)
![Archiv im Regen](Bilder/Nacht1204_Archiv_Regen.jpg)
![Horngletscher im Schneesturm](Bilder/Nacht1204_Gletscher_Schneesturm.jpg)
![Eisfeld, klare Nacht](Bilder/Nacht1204_Eisfeld_Nacht_klar.jpg)
![Frostspat bei Schnee](Bilder/Nacht1204_Frostspat_Schnee.jpg)

### Neue Kreaturen

![Bannkatze an ihrem Platz](Bilder/Nacht1204_Bannkatze_am_Platz.jpg)
![Bannkatze Nahaufnahme](Bilder/Nacht1204_Neu_Bannkatze.jpg)
![Sturmhulda Nahaufnahme](Bilder/Nacht1204_Neu_Sturmhulda.jpg)
![Lawinenschrat Nahaufnahme](Bilder/Nacht1204_Neu_Lawinenschrat.jpg)
![Clips Bannkatze](Bilder/Nacht1204_Clips_Bannkatze.jpg)
![Clips Lawinenschrat](Bilder/Nacht1204_Clips_Lawinenschrat.jpg)
![Clips Sturmhulda](Bilder/Nacht1204_Clips_Sturmhulda.jpg)

## Offen

- **Spezialkräfte der neuen Tiere** fehlen noch. Bisher kämpfen sie nur mit Biss, Stampfer und Elementen:
  - Bannkatze: Bann.
  - Lawinenschrat: Lawinengebrüll mit Druckwelle.
  - Sturmhulda: Jagdruf und Gleiten.
- **Bannkatze:**
  - Das mittlere Beinpaar schwingt mit, hat aber keine Fuß-IK.
  - Die oberen Stirnaugen sollten noch ausgeblendet werden.
- **Lawinenschrat:** Die Brust bläht sich beim Brüllen nur über Knochen. Morphs dafür fehlen.
- **Sturmhulda:** Die Flughäute haben keine eigenen Knochen.
- **Wolkenschlund** (vierte Tripo-Kreatur) ist nur exportiert und noch nicht durch die Fabrik.
- **Kamera und Teleport:**
  - **Eisfall**: zwei Bildversuche sind gescheitert. Die Kamera stand im Fels bzw. zeigte nur einen Hang.
  - Das Bibliotheks-Bild landete in der Torhalle, weil der Teleport Etage 1 nicht erreicht.
  - Der Gebietsname zeigt auf Etage 1 noch „Torhalle“.
- **Testtier-Ordner**: Ob er gelöscht wird, entscheidest du. Er ist weiter unangetastet.
- **Ohne Fab**:
  - Felsen und Eis sehen aus der Nähe kantig und low-poly aus (siehe Frostspat-Bild).
  - Das Fensterglas wirkt flach orange.

## Nur Platzhalter

- **Blitzfeld**: dunkle Zylinder als Blitzsteine, brauner Boden.
- **Seherturm**: Die alten Siegel- und Bosskreis-Kästen stehen noch.
- **Frostspat und Eisblöcke**: einfache Quader (siehe Bild).
- Tiefe Wolken bzw. Nebel nahe der Kamera beim Bannkatzen-Platz.
- Die Nahaufnahme vom Lawinenschrat ist zu nah gewählt.
