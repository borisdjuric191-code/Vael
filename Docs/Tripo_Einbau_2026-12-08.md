# Einbau der Tripo-Modelle vom 08.12.2026

Boris: „alles, was wir heute über Tripo erstellt haben, in Vael einbauen“. Reihenfolge: Refugium, dann Hain, dann Tiere.

## 1 Refugium am Urbaum (L_Urbaum)
- `Scripts/ImportRefugiumTripo.py` importiert alle Refugium_*- und Hainwächter-FBX nach `/Game/Vael/Refugium/Urbaum/Tripo/<Name>/SM_RF_<Name>`. Nanite ist an, die Modelle haben keine eigene Kollision. Die Maße stehen in `Scripts/Data/Refugium/tripo_masse.json`.
- `Scripts/BuildUrbaumRefugium.py` baut das Refugium neu auf:
  - Hütten aus Tripo-Hüllen und -Dächern mit Fensterrahmen, Türrahmen und Möbeln.
  - Innenwände: Sie sind nur zu sehen, solange man drinnen steht (Tag `<Dach>_Innen` in `AVaelRefugeView`), kollidieren aber immer.
  - Geländer, Konsolen und Pilzstufen der Wendeltreppen.
  - Sperren als neuer `AVaelRefugeGate`: Dornenwall ab Stufe 2, Schlafknospe ab Stufe 3.
  - Ausguck mit Hängebrücke, Steinkreis mit Saatbeeten, Braustation, Waagetafel und Wäscheleine.
  - Eingangsbogen, Brückentor, Bodengruppen, Feennester sowie Fackel- und Mondglühblüten-Licht.
- Bilder liegen in `Docs/Bilder/Refugium/Tripo_0.png` bis `Tripo_6.png` (`Tools/Refugium/urbaum_bilder.py`, Editoransicht). Die Türen zeigen nach außen.

## 2 Feen und Hainwächter
- Die Feen standen schon im Blockout und in L_Urbaum (`BuildHainFeen.py`, `BuildUrbaumRefugium.py`).
- `Scripts/PlaceHainwaechter.py` stellt die fünf Hainwächter als ruhende Riesen in echter Größe auf:
  - Größen: Schleierweide 10 m, Zunderhüne 7 m, Borkenahn 5,5 m, Moosfels 4 m, Silberläufer 2,8 m.
  - Jeder hat einen unsichtbaren Zylinder als Kollision.
  - Je einer steht 22–34 m um den Urbaum, 16 weitere verteilt über Hain, Forstsaum und Kammweg, abseits der Pfade.
  - Sie stehen in L_Wurzelforst_Blockout und kommen per `PortWurzelforstToWelt.py` nach L_Vael.

## 3 NPC-Tiere
- `Scripts/ImportNpcTiere.py` importiert 38 Modelle nach `/Game/Vael/Tiere/<Region>/<Modell>/SM_Tier_<Modell>`. Die Maße stehen in `Scripts/Data/Tiere/tiere_masse.json`.
- Neue C++-Klasse `AVaelWildlife` (`Source/Vael/World/VaelWildlife.*`). Sie steuert eine Gruppe einer Art, noch ohne Skelett. Der Code bewegt die Modelle:
  - Boden: laufen, äsen, fliehen vor dem Spieler, mit Schrittwippen. Hasen hoppeln.
  - Kriechen: Schnecken.
  - Flug: Kreise mit Schräglage und Flügelschlag-Wippen.
  - Schweben: Quallen und Glimmer, pulsierend.
  - Begleiter: Der Schlackenkäfer rollt seine Kugel.
  - Die Tiere wachen erst auf, wenn der Spieler in der Nähe ist.
- `Scripts/PlaceNpcTiere.py` setzt 104 Gruppen:
  - 33 im Wurzelforst-Blockout (portiert nach L_Vael).
  - 34 in der Aschenmark und 37 in den Sturmzinnen, direkt in L_Vael.
- Blickrichtung: Je Modell aus der Blender-Vorschau abgelesen (Tabelle `BLICK`). Prüfbilder: `Docs/Bilder/Tiere/Richtung.png`.
- Laufprobe: `Docs/Bilder/Tiere/Lauf_1.png` und `Lauf_3.png` (`Tools/Tiere/tiere_lauftest.py`).

## Offen
- Sturmlumme: Boris entscheidet, ob sie stehend neu gezeichnet oder aus der Flugzeichnung gebaut wird.
- Tiere mit Skelett und echten Animationen, Waage-Zahmheit, Vögel auf schlafenden Wächtern sowie Tag und Nacht (Fledermäuse und Eulen nachts).
- Hainwächter: Animation oder Erwachen, König Erstwurz noch ungezeichnet.
- Ein Spieltest in L_Vael selbst steht noch aus (nur L_Urbaum und die Laufprobe sind geprüft).
