# Sturmzinnen · Ziele für die Nacht (3./4. Dezember 2026)

Abgesprochen mit Boris am 3. Dezember 2026 um etwa 23:50 Uhr. Die Arbeit beginnt am Freitag, 4. Dezember, um 1:30 Uhr.

## Rahmen

- **Ziel:** Die Sturmzinnen werden eine coole Gegend mit toller Landschaft, mehreren Gebieten mit eigenem Wetter, Höhen und Tiefen, Fels, Schnee, Blitzen und der Akademie. Unsere Kreaturen und Pflanzen sollen darin vorkommen.
- **Moodboards:** Pinterest-Pinnwände „Akademie“ und „Region 3“.
- **Tripo:** höchstens **200 Credits** für die Prunkstücke, ohne Retopologie.
- **Fab:** keine Fab-Pakete. Wir bauen nur mit dem, was schon im Projekt liegt. Was ohne Fab nicht klappt, besprechen wir am Morgen.
- **Commits:** über Nacht erlaubt.
  - Diese Dateien werden **nie** mit committet:
    - `M_Vael_Schein`
    - `MI_WB_Fels_Aschenmark`
    - `MI_WB_Fels_Wurzelforst`
    - der Ordner `Kreaturen/Sturmzinnen/Testtier/`

## Look der Akademie (Boris, 3. Dezember)

- Gotisch und düster, aber **nicht schwarz und nicht eintönig**. Man soll sehen, dass hier früher eine helle Akademie war, vor allem innen.
- **Stein:** heller Stein, sturmblau, altes Gold. Darauf liegt der Verfall: Ruß, Risse, Schnee, Eis und Moos. Die Orden-Umbauten mit eisernen Klammern und Wachssiegeln sind dunkler.
- **Licht:** Fenster, Laternen und Kerzen leuchten warm. Es gibt Lichtstrahlen in den Hallen und blaues Glas.
- **Innen:**
  - Teppiche, meist sturmblau mit Gold und zerschlissen
  - Bücherregale, Kanzeln und Lesepulte
  - Treppen, Wendeltreppen und Galerien
  - lange Gänge mit Säulen
- **Außen:** auf der Pupillenkuppe, mit Spitztürmen, Strebebögen, Spitzbogenfenstern, Brücke und Damm, Eisentor mit Laternen und einem Vorhof mit Statuenbrunnen.

## Ziele

### A · Wetter nach Gebieten

- [x] **A1** Neue Wetterlage **„Klar“**: klare Tage und klare Nächte mit **Polarlicht** (grün, blau, rosa). Das Polarlicht kommt vor allem nachts und in reinen Gebieten.
- [x] **A2** Dichterer **Schneesturm**: mehr Flocken, Whiteout und Schneeverwehungen am Boden.
- [x] **A3** **Gewitter** in den Sturmzinnen: Blitze schlagen in Gipfel, Spitzen und die Akademie-Türme ein.
- [x] **A4** Eigene Wettermischung je Gebiet:

  | Gebiet | Wetter |
  | --- | --- |
  | Hörner | meist Schnee und Schneesturm, sehr kalt |
  | Auge und Akademie | öfter Gewitter |
  | Täler und Lager | öfter klar |
  | Pässe | Wind und Nebel |

### B · Landschaft nach Moodboard „Region 3“

- [x] **B1** Fehler beheben:
  - Die Hörner werden bei 256 m flach abgeschnitten. Die Höhenformel wird gesenkt.
  - Der Eispfad gräbt eine Rinne in den Nordhorn-Kamm. Er bekommt Serpentinen oder einen Weg an der Flanke.
- [x] **B2** Mehr **Höhen und Tiefen**: Felsnadeln, Schluchten mit Steintreppen, Bogenbrücken und eine Hängebrücke.
- [x] **B3** **Eis:** Eisbögen, ein gefrorener Wasserfall mit Eishöhle und Eiszapfen an Kanten.
- [x] **B4** **Wald und Fels:** dunkler Schneewald in den Tälern, Felsbrocken und Schneewehen.
- [x] **B5** **Landmarken:** riesige gefrorene Rippen oder Bögen mit Monolithen.

### C · Akademie außen

- [x] **C1** Gotik-Baukasten in Blender auf 4-m-Raster mit folgenden Teilen:
  - Wände mit Spitzbogenfenstern
  - Strebepfeiler
  - Spitztürmchen
  - Bögen und Säulen
  - Treppen
  - Brüstungen
  - Brücke
  - Tor
- [x] **C2** Der Platzhalter-Turm wird durch einen Seherturm aus dem Baukasten ersetzt. Dazu kommen Vorhof, Damm mit Laternen, Tor und warm leuchtende Fenster.
- [x] **C3** **Tripo-Prunkstücke**, zusammen höchstens 200 Credits:
  - Turmkrone oder Sternwarten-Kuppel
  - Statuenbrunnen
  - Eisentor
  - Relikt (Augenlinse)
  - *Erledigt 04.12.: alle vier für 180 Credits erzeugt, exportiert, ohne Retopo auf 20–60 k Dreiecke reduziert, mit Nanite in Unreal und an die Stelle der Platzhalter gesetzt (Krone auf dem Turm, Brunnen im Vorhof, Eisentor über der Treppe, Relikt auf Etage 6).*

### D · Akademie innen

- [x] **D1** Material „Akademie hell“: heller Stein, sturmblau, Gold. Dazu eine verwitterte Variante.
- [x] **D2** Einrichtung: Teppiche, Regale, Kanzeln, Lesepulte, Kerzenleuchter, Galerien und Wendeltreppen.
- [x] **D3** Etage 0 (Torhalle) und Etage 1 (Bibliothek) richtig einrichten. Licht so einstellen, dass nichts mehr überstrahlt.

### E · Leben

- [x] **E1** Die 7 Sturmtiere sinnvoll nach Gebiet verteilen.
- [x] **E2** Die neuen Tripo-Kreaturen exportieren und durch die Kreaturenfabrik bringen:
  - Bannkatze
  - Lawinenschrat
  - Sturmhulda
  - Wolkenschlund, soweit machbar (Nacharbeit siehe Gedächtnis)
  - *Erledigt 04.12.: Bannkatze (6 Beine; das mittlere Paar schwingt im Gang mit, ohne eigenes Fuß-IK), Lawinenschrat (eigener Clip Brüllen) und Sturmhulda (eigener Clip Heulen) sind im Spiel, je 2 Plätze in L_Vael. Ihre Spezialkräfte kommen später. Wolkenschlund: nur exportiert (Vael_Quellen/Wolkenschlund/02_tripo), der Rest der Nacharbeitsliste ist offen.*
- [x] **E3** Die Sturmzinnen-Pflanzen dicht nach Gebiet und Höhe streuen:
  - Blitzbart
  - Bücherschwamm, vor allem an der Akademie
  - Firnglut
  - Firnlilie
  - Glasurblüte
  - Kliffsegel
  - Orgelrohr
  - Raureifdorn
  - Schweigedorn
  - Sturmauge

### F · Abschluss

- [x] **F1** Screenshots aus dem Spiel: Gebiete, jede Wetterlage, die Akademie außen und innen.
  *Erledigt 04.12.: 19 Bilder in Docs/Bilder/Nacht1204_*.jpg*
- [x] **F2** Kurzer Bericht für den Morgen: was fertig ist, was offen ist und was nur Platzhalter ist.
  *Erledigt 04.12.: Docs/Nachtbericht_2026-12-04.md*

**Reihenfolge:** B1 → A → C1/C2 → D → B2–B5 → E → C3 → F. Wenn die Zeit knapp wird, ist Fertiges in jedem Fall committet.
