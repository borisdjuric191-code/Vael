# Refugium am Urbaum – Stilregeln und Bau

Die Stilregeln stammen von der Pinterest-Wand „Refugium Hain“ (15 Pins, angesehen am 07.12.2026). Danach wurde das Refugium gebaut wie die Glutkammer: als eigenes Level, mit einem Bauskript.

## Stilregeln (aus der Pinterest-Wand)

1. **Gewachsen, nicht gebaut.** Die Häuser sitzen am Stamm, als wären sie aus ihm herausgewachsen. Es gibt keine geraden Fassaden: alles ist rund, schief und organisch.
2. **Viele kleine Hütten statt eines großen Hauses.** Runde Hütten mit spitzen Rinden- oder Pilzhutdächern, in Gruppen am Stamm verteilt.
3. **Mehrere Ebenen den Stamm hinauf.** Rundgalerien und Plankenstege mit geschwungenen Holzgeländern. Die Treppen folgen der Rinde.
4. **Bögen und Türen.** Spitzbogige, organische Durchgänge, hinter denen warmes Licht leuchtet. Am Boden gibt es Wurzelbögen als Eingänge.
5. **Bewachsen.** Moos, Efeu, hängende Pflanzen und Farn überall, auch auf Dächern (Moosmützen) und Geländern.
6. **Gemütliches Inneres.** Moosbetten, Regale, Kerzen bzw. Lichterblüten, Holzmöbel, Hocker um einen runden Tisch.
7. **Licht:**
   - Bernsteinfarbene Laternen gegen kühlen, grün-türkisen Nebel.
   - Lichtstrahlen durch die Krone.
   - Dazu kleine, kalte Feenlichter.
8. **Farben:**
   - Dunkle Rinde und Moosgrün.
   - Warmes Orange in Fenstern und Laternen.
   - Türkis im Nebel.
9. **Unperfekt mit mehr Fantasy.** Leicht schiefe Dächer, unregelmäßige Planken, Riesenbäume als Waldwand ringsum.

## Umsetzung im Spiel

- **Level:**
  - Das Level liegt unter `/Game/Vael/Maps/Refugium/L_Urbaum`. Gebaut wird es mit `Scripts/BuildUrbaumRefugium.py` (Commandlet, siehe Kopf des Skripts).
  - Bei jedem Lauf wird das Level neu gebaut.
  - Der Wurzelpfad-Rückweg steht in `Scripts/Data/Refugium/urbaum_rueckweg.json`.
- **Aufbau:**
  - Der Urbaum steht in der Mitte (Skalierung 0,6, unsichtbarer Stammzylinder als Kollision).
  - Alle Ebenen liegen auf der Südwesthälfte des Stamms, also auf der Seite, auf die die Kamera schaut:

    | Ebene | Höhe | Hütten |
    |---|---|---|
    | Boden | 0 m | Werkstatt, Vorratshütte |
    | 1 | 4,5 m | Schlafhütte mit Rastplatz, Stube |
    | 2 | 9 m | Schlafhütte |
    | 3 | 13,5 m | Stube |
    | 4 | 18 m | Schrein; Platz der Hainältesten (erscheint erst ab Akt II, Refugium-Stufe 2) |

  - Am Boden führt eine gerade Treppe nach Ebene 1. Danach winden sich die Treppen an der Rinde entlang (1→2, 2→3, 3→4). Der Fuß jeder Wendeltreppe ist seitlich offen.
- **Durchsicht:** `AVaelRefugeView` blendet eine Ebene aus, solange sie die Figur verdeckt, und das Dach einer Hütte, solange jemand darin ist.
- **Hütten:**
  - Die Tür liegt am Boden nach außen, auf den Ebenen zur Seite des Stegs. Sie ist mindestens einen Meter breit.
  - Die Wände zur Kamera sind niedrig (1,05 m), damit man ins Innere sieht.
- **Feen:** Drei Kleeling-Schwärme, zwei Laternenfeen-Scharen und zwei Rosenmantis-Scharen. Dazu kommen Einzelfeen mit Gesten:
  - Welkblatt ×2
  - Fühlermotte ×2
  - Pfauenauge ×2
  - Schleierfee ×2
  - Hainälteste ×1
- **Rückweg:** Albruns Wurzelknoten liegt am Boden 32 m südwestlich vom Stamm, am Ende des Laternenwegs. Er führt mit dem Wurzeltunnel-Bild zurück in den Wurzelforst.
- **Geprüft (07.12.2026):** Mit `-VaelShowcaseWalkTo` wurde ein Rundgang über 28 Wegpunkte durchlaufen, ohne Hängenbleiben:
  - vom Spielerstart über alle vier Treppen bis Ebene 4,
  - dabei in die Hütten A, C, D und E hinein.

## Offen

- Lichtstrahlen durch die Krone sind kaum zu sehen (Glutkammer-Mesh). Der Nebel ist seit dem zweiten Bau sichtbar.
- Die Hütten sind aus Grundformen gebaut (Zylinder, Kegel, Kisten). Eigene Tripo-Hütten oder Rindendächer wären der nächste Schritt (nur mit Zustimmung, Tripo-Regel).
- Hängebrücken zwischen den Ebenen (Pin 6, 11) sind noch nicht gebaut.

## Punkt 4: Albruns Wurzelpfad (Hin- und Rückweg)

- **Wurzelknoten in der offenen Welt:**
  - Er liegt am Urbaum im Wurzelforst, 22 m südwestlich vom Stamm, also zur Kamera hin.
  - In L_Vael steht er etwa bei 3260 / 699 m (`VaelTeleport 3256.5 695.5` stellt die Figur davor).
  - Gesetzt wird er mit `Scripts/PlaceUrbaumWurzelpfad.py` im Blockout und kommt mit `PortWurzelforstToWelt.py` in die Welt.
- **Freischalten:**
  - Der Knoten schläft (schwaches grünes Licht, Hinweis „Ein Wurzelknoten schläft hier …“).
  - Die erste Berührung weckt ihn: Story-Flag `Wurzelpfad.Urbaum`, Nachricht, warmes Licht.
  - Ab dann trägt er die Figur durch den Wurzeltunnel (Ladebild `T_Wurzeltunnel`) ins Refugium, mit Ankunft am Spielerstart.
- **Rückweg:**
  - Der Knoten am Ende des Laternenwegs im Refugium führt zurück.
  - Die Figur landet 4 m vor dem Knoten in der Welt, also außerhalb seines Mundes, damit sie nicht gleich wieder zurückreist.
- **Reihenfolge beim Neubau** (Editor geschlossen): `PlaceUrbaumWurzelpfad.py` → `BuildHainFeen.py` → `BuildUrbaumRefugium.py` → `PortWurzelforstToWelt.py`.
- **Cheat zum Testen:** `VaelWurzelpfad Urbaum` setzt das Flag und reist sofort.
- **Geprüft (08.12.2026):**
  - Hin: wecken, dann betreten, dann Reise nach L_Urbaum.
  - Zurück: Landung bei 3259 / 697 m in L_Vael.
  - Das Tunnelbild ist während der Reise zu sehen (`Docs/Bilder/Refugium/Wurzelpfad_Tunnel.png`).
- **Hainälteste:** Sie kommt nur noch einmal vor, auf Ebene 4 des Refugiums, und erscheint erst ab Stufe 2 (Akt II). Am Urbaum der offenen Welt steht sie nicht mehr.
