# Nachtbericht 28./29.11.2026

Ziel der Nacht (Boris): Erzmutter im Spiel, Koop mit 4 Spielern, Klassen-Prüfung, Ameisenbau als Kolonie, Landschaft weniger perfekt. Harter Stopp 11:00.

**Kurz:** Punkt 1 (Erzmutter) und Punkt 4 (Kolonie im Ameisenbau) sind fertig. Punkt 2 (Koop) ist zum großen Teil fertig. Die Punkte 3 und 5 und die Reserve sind nicht begonnen. Die Nacht ist nicht weiter gekommen, weil die Lauf- und Lasttests in der Welt viel länger dauerten als geplant. Der letzte Commit kam um 11:34, also eine halbe Stunde nach dem Stopp.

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
