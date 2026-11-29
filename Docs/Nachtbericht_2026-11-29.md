# Nachtbericht 28./29.11.2026

Ziel der Nacht (Boris): Erzmutter im Spiel, Koop mit 4 Spielern, Klassen-Prüfung, Ameisenbau als Kolonie, Landschaft weniger perfekt. Harter Stopp 11:00.

**Kurz:** In der Nacht wurden Punkt 1 (Erzmutter) und Punkt 4 (Kolonie im Ameisenbau) fertig, Punkt 2 (Koop) zum großen Teil. Die Nacht hing lange an einer Freigabe-Abfrage, die niemand bestätigen konnte. Boris hat danach bis 18:00 verlängert. Bis dahin kamen dazu (siehe „Nachtrag am Tag“ unten):
- Punkt 3 (Klassen-Prüfung)
- Punkt 5 (Landschaft)
- Erzadern und Beute für die Kolonie

## Nachtrag am Tag (bis 18:00)

**3. Klassen-Prüfung** (Commit bb0bfab21)
- **Smoke-Test:** 165 Schritte, alle 55 Formeln, alle Floromant-Arme, Türme und 41 Paare. 0 Fehler, 0 Warnungen.
- **Alter FAILED-Zähler:** Das war kein Fehler im Spiel. Seit den Schnappwurz-Paaren gibt es 41 statt 38 Paare, die Zahl stand fest im Test. Jetzt zählt der Test nach dem Enum: 41 von 41.
- **Ingenieur:** Alle 25 Testbefehle sind hintereinander gelaufen, ohne eine einzige Warnung im Log, darunter Bauen (67 Teile), Fallen, Minen, Turm, Sicheln, Drehtanz, Glutkrone, Rauchschritt, Sprengmeister, Nid, Verlangen, Schilde, Brillen, Sätze und Rüstungen. Fallen und Waffen treffen die Puppen, das steht so im Log.
- **Fühlt sich schwach an:** Im Smoke-Test machen „Dampfwolke“ und „Lehmgolem“ 0 Schaden an den Predigern. Das liegt am Testaufbau, nicht an einem Fehler:
  - Dampfwolke wirkt nur um den Zaubernden (2,4 Felder), die Prediger stehen 4 m weg.
  - Der Lehmgolem lockt erst und stampft innerhalb von 10 s, der Testschritt ist kürzer.
  - Bei Sandsturm, Nebelschleier und Steinkreis ist 0 Schaden ebenfalls erwartet.
  - Im Spiel fühlen sich diese fünf als Kontrollzauber vermutlich schwach an, wenn man Schaden erwartet. Das ist eine Designfrage für dich.
- **Vorladen:** Was beim Beitreten eines Mitspielers erst während des Spiels geladen wurde (Ingenieur-MetaHuman, Rüstungsbilder usw.), steht jetzt in `Config/VaelPreload.txt` (+214 Einträge). Ein frischer Checkout lädt das beim Levelstart.

**5. Landschaft weniger perfekt** (Commit 809ebc356)
- **Werkzeuge:** Der Planer `Tools/Welt/welt_bodendetail.py` liest Höhenkarten und Wege-Masken, `Scripts/PlaceBodenDetail.py` setzt die Teile als Instanzen in 128-m-Zellen. Das Skript lässt sich wiederholen (Tag VaelBodenDetail).
- **Aschenmark:**
  - 3239 Bruchplatten in Flecken auf flachem Boden
  - 2955 Kiesel, gehäuft an den Wegrändern (ein unregelmäßiger Rand)
  - 341 Geröllteile am Fuß steiler Hänge, 172 Felsnasen an steilen Hängen
  - 65 Pfützen in Senken
  - Wege, Lichtungen, Siedlungen, Lager und alle bisherigen Kulissenteile bleiben frei.
- **Wurzelforst:** Pfützen, Geröll, Felsnasen und Kiesel, keine Bruchplatten.
- Nichts davon hat Kollision, es blockiert also keinen Weg.
- Die Felsfarbe ist je Region eine eigene Material-Instanz (`MI_WB_Fels_Aschenmark`, `MI_WB_Fels_Wurzelforst`).
- **Leistung:** Lasttest im Lager mit 1 Spieler: 62 fps, vorher 58. Das liegt in der Schwankung, es gibt also keine Einbuße.
- **Bilder:** Die Platten liegen flach und leicht schief auf dem Boden. Das Geröll im Wurzelforst wirkte zuerst wie schwarze Kugelhaufen; ich habe es heller gemacht, das ist nicht neu fotografiert. Eine Pfütze wirkt aus der Iso-Sicht wie ein dunkles Loch.

**4. Kolonie, Rest**
- **Beute:**
  - Jede Arbeiterin gibt mit 45 % ein Stück ihres Erzes, ein Ahnenpanzer immer 1 bis 2.
  - Eine Erztochter gibt immer 1 bis 3 Stück Leit-Erz und mit 70 % Begleit-Erz.
  - Die Erzmutter gibt 3 bis 5 Kernerz und je mit 50 % ein Stück jedes Erzes des Baus.
- **Erzadern:** Die Erzstellen des Ameisenbaus waren schon erntbar. Neu sind drei Kernerz-Adern rund um die Kammer der Erzmutter, die einzigen im Bau.

**Reserve**
- **a. Albrun und Gerede:** war schon gebaut (Paket 4, Oktober). Der Smoke-Test prüft das mit.
- **b. Erztochter-Feinschliff:** Im Testkampf wurde der Spieler nach etwa 9 s überrannt, obwohl er sich nicht wehrt: Tochter, drei Begleiterinnen und ihr erster Ruf schon nach 4 s. Jetzt kommt der erste Ruf erst nach 12 s und der erste Sprung nach 8 s; die Spieler können zuerst die Begleiterinnen ausdünnen. Ob das reicht, zeigt nur dein Test mit echtem Kampf.
- Außerdem schwebte einmal eine orange Warnscheibe in der Luft (Zielpunkt eines Splitters auf einem Block der Testkarte), nicht weiter verfolgt.
- **Koop, Höhlen-Messung geklärt:** Die vielen „außerhalb“-Werte in der Höhle entstehen erst nach dem Wiederbeitreten. Die Messung rechnet dann mit einer veralteten Kamera: Laut Log liegen alle Spieler über dem Bildrand, auf den Bildern stehen aber alle vier im Bild. Der Beitretende landet richtig neben dem ersten Spieler, und es gibt keinen Sprung im Positionswächter. Das ist ein Fehler im Test, nicht im Spiel.
- **Grafikstufe (Reserve c):** Zwei Versuche ohne Gewinn, die Stufen bleiben, wie sie sind.
  - Günstigere Schatten-Strahlen, halbe Lumen-Reflexionen und gröberer Volumen-Nebel: 13,7 → 13,5 ms GPU bei 1 Spieler.
  - Dieselben Einstellungen in „mittel“: mit 4 Spielern 51 fps, die alte „mittel“-Stufe 53 fps.
  - Grund: Mit 4 Spielern bremst nicht die Grafikkarte (15 ms), sondern die CPU (Spiel-Thread und Render-Thread je etwa 18 ms). Grafikstufen entlasten nur die Grafikkarte und können dort nicht helfen. Hilfe für die CPU heißt: weniger Teile je Spielfigur (siehe Koop).
- **Koop, Ursache der Mehrkosten gefunden:** Mit `VaelKoopTest 4 30 12 0` bleiben die Mitspieler dicht beim ersten, die Kamera bleibt nah. Ergebnis:
  - dicht beieinander (0,9 m): 55 fps, Game-Thread 16,9 ms
  - verteilt (5,3 m): 56 fps, Game-Thread 17,0 ms
  - 1 Spieler: 60–62 fps, Game-Thread 13–14 ms
  - Es liegt also nicht am Zoom der Kamera, sondern an jeder Spielfigur selbst: etwa 1 ms pro zusätzlichem Spieler.
  - Laut Trace geht die Zeit vor allem in das Rendern der vielen MetaHuman-Teile (Körper, Kopf, Haare, Kleidung), ihre Animation, die Bewegung und das HUD.
  - Weniger ginge nur mit gröberen MetaHuman-Stufen oder seltener aktualisierter Animation der Mitspieler. Das würde man sehen, deshalb entscheidest du.
  - Versuch, ohne sichtbare Änderung: gröbere Detailstufe für das MetaHuman-Gesicht der Mitspieler. Ergebnis 54–55 fps mit und ohne, also kein Gewinn. Das Gesicht wird aus der Iso-Entfernung schon von selbst grob gezeichnet. Der Versuch ist wieder entfernt.
  - Weitere Messungen, alle mit 4 Spielern im Lager (55 fps als Basis):
    - gröbere Skelett-Detailstufe für alle: 53 fps
    - Haare ohne Strähnen: 55 fps
    - beides zusammen: 54 fps
    - vier Magier, vier Floromanten, vier Ingenieure: 52–54 fps; ein einzelner Ingenieur-Lauf mit 47 fps ließ sich nicht wiederholen (Ladehänger am Anfang)
  - Ergebnis: Die Kosten pro Figur hängen weder an Grafik-Detailstufen noch an Haaren noch an der Klasse. Es ist die allgemeine Arbeit je Figur auf der CPU (Bewegung, Animation, Übergabe an den Renderer, HUD). Einen Schalter, der ohne sichtbare Folgen etwas bringt, gibt es nicht; deshalb habe ich keinen eingebaut. Der nächste Schritt wäre ein gezielter Trace pro Komponente der Figur.
  - Ein Trace-Vergleich zeigt: Mit 4 Spielern hilft der Spiel-Thread bei Render-Aufgaben mit (Lumen, Raytracing-Geometrie der animierten MetaHumans). Letzter Versuch: die Helden-MetaHumans aus dem Hardware-Raytracing nehmen. Ergebnis 52–53 fps ohne, 51–52 fps mit, also kein Gewinn. Auch dieser Versuch ist wieder entfernt.
  - Dank Regions-Cache und Vorladeliste läuft der Koop mit 4 Spielern jetzt mit 55 fps statt 43–46 fps.

## Was fertig ist

**1. Erzmutter im Spiel** (Commits a8b216f25, e766a0aad)
- **Modell:**
  - Das Tripo-Modell lief durch die Kreaturenfabrik.
  - Fühler hat sie neu bekommen (Skript `Tools/Ameisen/erzmutter_fuehler.py`).
  - Das Skelett hat 6 Beine, Kiefer, Fühler, Kopf, Brust und einen eigenen Hinterleib-Knochen.
  - Weil ihr Hinterleib am Boden liegt und das rechte Vorderbein angehoben ist, stehen Füße und Hüften von Hand in `rig.json`.
- **Kristalle:**
  - 473 Kernerz-Kristalle sitzen genau wie im Blender-Look: der Grat auf dem Hinterleib, an den Flanken angelegt, gebogene Stücke an Beinen und Kopf.
  - Sie werden mit Kopf, Beinen und Hinterleib mitbewegt.
- **Augen:** 10 lebende Augen wie bei den Töchtern. Sie sind milchig, atmen Licht und folgen im Kampf dem Ziel.
- **Herz:**
  - Es pocht im Doppelschlag.
  - Mit jedem Schlag läuft eine Lichtwelle vom Herzen nach außen durch die Kristalle.
  - Beide Herzfenster leuchten im Takt.
- **Kampf in zwei Phasen** (mein Vorschlag, alle Werte im Datenobjekt änderbar):
  - **Verankert:** Kristallfesseln halten den Hinterleib im Fels, sie dreht sich nur.
    - Kristallsaat: Kernerz-Säulen brechen unter den Spielern aus dem Boden.
    - Biss gegen alle, die nah herankommen.
    - Ruf: Arbeiterinnen und eine Tochter kommen aus dem Fels.
  - **Losgerissen** (unter 60 % Leben): Die Fesseln platzen und der Boden springt auf. Danach geht sie langsam auf ihr Ziel zu, stampft einen Schockring und wirft Splitterfächer.
  - **Herz als Schwachstelle:** Alle 11 s öffnet es sich für 3,5 s, dann gibt es 2,5-fachen Schaden. Sonst dämpft die Kristallschale jeden Treffer auf 55 %. Die Schale wird mit jedem abgebrochenen Kristall dünner.
  - Sie wacht nur bei freier Sicht auf und sät nur so (nicht durch den Fels).
- **Tod:**
  - Das Herz flackert und erlischt.
  - Die Kristalle platzen vom Herzen nach außen ab, Kernerz fällt für jeden Spieler.
  - Die Fesseln brechen, der nackte Körper versinkt.
- **Bosskammer:** Sie erscheint in der großen Nordkammer des Ameisenbaus, mit zwei Töchtern als Wache und Kernerz-Arbeiterinnen. Das ist in L_Vael getestet: Lauftest 135/135, Erzmutter und Kolonie entstehen.
- **Bestiarium:** Eintrag in der Lore-Bibel (Tab Bestiarium, nach der Erztochter).
- **Bilder** in `Docs/Bilder`:
  - `Erzmutter_verankert.png` (noch mit den alten, zu großen Fesseln)
  - `Erzmutter_losgerissen.png`
  - `Erzmutter_Herz_offen.png`
  - `Erzmutter_Tod.png`

**4. Ameisenbau als Kolonie** (mit Punkt 1)
- An jedem Gegnerplatz im Ameisenbau arbeitet jetzt eine Gruppe aus 3 bis 5 Schürfameisen eines Erzes. Ab und zu ist ein Ahnenpanzer dabei.
- An jedem dritten Platz bewacht eine Erztochter desselben Leit-Erzes die Gruppe.
- Ganz im Norden liegt die Kammer der Erzmutter.
- Kobolde (Treiber) können weiter an denselben Plätzen leben.
- Erzadern und eigene Beute für die Kolonie habe ich nicht gebaut.

**2. Koop mit 4 Spielern** (Commit ac2d9e6d0)
- **Neuer Testbefehl `VaelKoopTest 4`:**
  - Drei Mitspieler (Floromant, Ingenieur, Magier) treten bei und laufen herum.
  - Nach der Hälfte verlässt einer mitten im Kampf das Spiel und tritt wieder bei.
  - Danach läuft der Lasttest, und es wird gezählt, ob alle im Bild sind.
- **Behobener Fehler:** Höhlen-Durchgänge (`AVaelPassage`) nahmen nur den Spieler mit, der hineinlief. Die anderen blieben zurück, und die gemeinsame Kamera konnte nicht alle zeigen. Jetzt geht die ganze Gruppe durch, wie schon bei den Höhleneingängen.
- **Leistung:** Jede Region suchte für jeden Spieler in jedem Bild alle Regionen ab. Das passiert jetzt nur noch einmal pro Bild. 4 Spieler im Lager: 46 → 51 fps.

## Messwerte

Lager in L_Vael, 12 Gegner, alle 0,5 s ein Zauber:

| Test | fps | Game-Thread | p99 | Spieler außerhalb des Bildes |
|---|---|---|---|---|
| 1 Spieler | 58 | 16,0 ms | 30 ms | – |
| 4 Spieler vorher | 46 / 43 | 21,9 / 23,0 ms | 35 ms | 0 |
| 4 Spieler nachher (3 Läufe) | 51 / 48 / 43 | 18,9 / 20,5 / 22,5 ms | 32–61 ms | 0 |
| 4 Spieler im Ameisenbau | 68 | 12 ms | 22 ms | siehe unten |

- Verlassen und Wiederbeitreten klappen, der Spieler kommt wieder. Das Beitreten selbst kostet einmal einen Hänger von etwa 60 ms (Held und MetaHuman entstehen).
- Der Rest der Mehrkosten pro Spieler sitzt im Game-Thread-Teil des Renderns (SceneRender 7 → 12 ms) sowie in Bewegung, Skelett-Meshes, Haaren und HUD. Ohne Haar-Strähnen ist es nur 1 bis 2 ms schneller, die Haare sind also nicht die Hauptursache.
- **Höhle:** Auf den Bildern stehen alle vier sauber im Bild. Die Zählung meldet trotzdem rund 45 % „außerhalb“. Das ist vermutlich ein Fehler der Messung in Höhlen, nicht der Kamera; nicht geklärt.
- Die Lager-Werte schwanken von Lauf zu Lauf um ±4 fps.
- Smoke-Test: 0 Fehler. Nur der alte FAILED-Zähler bei den Floromant-Paaren meldet sich wie vorher (41 von 38).

## Nicht geschafft (Zeit)
- **3. Klassen-Prüfung** (Magier, Floromant, Ingenieur, alter FAILED-Zähler): nicht begonnen.
- **5. Landschaft weniger perfekt** (Aschenmark, Wurzelforst): nicht begonnen.
- **Reserve** (Albrun, Erztochter-Feinschliff, Grafikstufe): nicht begonnen.
- **Koop, Rest:** Die Ursache des großen SceneRender-Anteils mit 4 Spielern ist nicht gefunden. Die Höhlen-Messung oben ist offen.

## Bitte im Editor testen
1. **Erzmutter:** `VaelErzmutter 1` (wach), `VaelErzmutter 2` (losgerissen), `VaelErzmutter 3` (Herz offen), `VaelErzmutter 4` (Tod).
   - Gefallen dir Kampf, Werte und das Herzfenster?
   - Sind die Fesseln, also die Kernerz-Säulen um den Hinterleib, so richtig?
2. **Im Ameisenbau** (L_Vael, über den Förderturm): Wirkt die Kolonie lebendig? Ist der Weg zur Erzmutter richtig?
3. **Koop:** Mit vier Controllern beitreten, durch einen Höhlen-Durchgang gehen: Kommt jetzt die ganze Gruppe mit? Oder `VaelKoopTest 4` in der Konsole.
4. **Fühler der Erzmutter:** Sie sind einfache Röhren. Reicht das, oder sollen sie feiner werden?

## Entscheidungen für dich
- Zwei-Phasen-Kampf, Herzfenster alle 11 s, Schale 55 %, Leben 4200: alles umschaltbar in `UVaelErzmutterData`.
- Soll die Gruppe bei Durchgängen immer zusammen reisen? So ist es jetzt gebaut, wie bei den Höhleneingängen.
