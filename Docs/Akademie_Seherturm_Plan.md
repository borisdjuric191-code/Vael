# Seherturm der alten Akademie · Plan (Stand 3. Dezember 2026)

Entschieden mit Boris am 3. Dezember 2026. Ein Entwurf, Namen sind Arbeitstitel.

## Idee

Das Auge der Urdrachin ist kein Kratersee mehr, sondern der Grund der alten Akademie.

- **Pupille:** Auf einem Hügel in der Mitte steht der **Seherturm**, die Spitze der Akademie.
- **Graben:** Um den Hügel liegt ein Wassergraben, die Feuchtigkeit des Auges. Er fließt durch die **Tränenrinne** zum Tränenkanal mit der versiegelten Nid-Quelle ab.
- **Relikt:** Ganz oben im Turm liegt ein seltenes Relikt, das aus dem Drachenauge entstanden ist. Mein Vorschlag als Arbeitstitel: die **Augenlinse**, die versteinerte Linse des Drachenauges.
- **Story:** In der Kampagne gehört die Akademie **Corvin und dem Orden**. Die Spieler müssen sie erst erobern, Etage für Etage nach oben.

## Gebaut (3. Dezember 2026, Platzhalter)

- Gelände in `Tools/Welt/sturmzinnen_welt.py`:
  - Kraterrand bei etwa 150 m Radius
  - Graben 4 m tief, Wasserspiegel auf 24 m, außen 105 m Radius
  - Pupillenhügel mit ebener Kuppe auf 34 m, Radius 45 m
  - Tränenrinne zum Tränenkanal (4060 / 5105)
  - Damm „Turmweg“ vom Lager „Akademie am Auge“ zum Turmtor
- In `Scripts/BuildSturmzinnen.py`:
  - Turm, 32 m breit und 62 m hoch, mit geborstener, schiefer Krone
  - Turmtor zum Damm und der TargetPoint „Seherturm Eingang“ (Tag `VaelSeherturmEingang`) für den späteren Übergang
  - Sechs Trümmer im Graben
  - Wasser in Graben und Rinne
- Der alte Ort „Seherturm des Ordens“ heißt jetzt **Ordenswache**, ein Vorposten vor dem Auge.

## Aufbau: außen offene Welt, innen Etagen-Dungeons

| Teil | Wo | Warum |
| --- | --- | --- |
| Turm-Silhouette, Graben, Damm, Tor, Vorhof, Häuser auf dem Rand | offene Welt L_Vael | Wahrzeichen der Sturmzinnen, von weit sichtbar, kein Ladebildschirm |
| Jede Etage innen | eigenes Innenlevel, wie die Eisenschlund-Höhlen | Iso-Kamera verdeckt nichts, eigenes Licht und Wetter je Etage, gut zu bauen und zu testen |
| Treppen zwischen den Etagen | Übergang (`AVaelPassage`), die ganze Gruppe wechselt gemeinsam | Koop mit 4 Spielern |

Innen darf der Turm größer sein als außen. Die Etagen gehen **nach oben** zum Relikt. Optional gibt es unter dem Turm Gewölbe zum Tränenkanal.

## Etagen (Vorschlag)

Der Orden wird nach oben hin mächtiger, so wie die Ränge in der Lore-Bibel.

| Etage | Raum | Orden | Besonderes |
| --- | --- | --- | --- |
| 0 | Torhalle und Turmfuß | Pilger, Wachsmund | Tor vom Damm; Graben-Wasser dringt ein |
| 1 | Bibliothek und Lesesäle | Prediger, Pilger | verbrannte Regale, Predigten von den Kanzeln |
| 2 | Hörsäle der Elemente | Rauchträger, Prediger | Weihrauch füllt die Säle, Brandmal hält länger |
| 3 | Klausur der Narbenschwestern | Narbenschwester, Pilger | Blutritual-Räume, Pilger werden geopfert |
| 4 | Siegelhallen | Siegelwächter, Wachsmund | versiegelte Türen, Schildwälle in engen Gängen |
| 5 | Beichtgewölbe | Beichtvater (Elite), alle Ränge | holt gefallene Brüder zurück |
| 6 | Sternwarte an der Spitze | Seherin (Boss) | das Relikt; der Sturm bricht durch die geborstene Krone herein |

Je höher, desto mehr Sturm dringt durch Risse in den Wänden. Oben ist das Wetter der Sturmzinnen im Raum.

## Bauweise (wie die Höhlen)

1. **Baukasten in Blender** auf 4-m-Raster im Akademie-Stil (heller Stein, sturmblau, altes Gold):
   - Wände gerade, als Ecke und mit Fenster, je ganz, angeschlagen und eingestürzt
   - Bodenplatten ganz und mit Loch
   - Bögen, Säulen, Wendeltreppen, Regale und Kanzeln
   - Schutt und Orden-Umbauten (eiserne Klammern, Wachssiegel, Nid-Adern)
2. **Grundriss je Etage als Textraster** (`Scripts/Data/Seherturm/Etage_<n>.json`). Ein Skript baut daraus das Level, so wie `BuildHoehle.py`.
3. **Kameraseite niedrig:** Wände zur Kamera hin bleiben niedrig, so wie in den Höhlen.
4. **Tripo** nur für Prunkstücke, und nur mit Zustimmung: Relikt, Sternwarten-Kuppel, Statuen der Akademiemeister, Orden-Altar.

## Offen (Entscheidung Boris)

- Anzahl der Etagen (Vorschlag 7) und ob es unten die Gewölbe zum Tränenkanal gibt
- Name und Wirkung des Relikts
- Das Lager „Akademie am Auge“ liegt auf dem Rand, obwohl der Orden die Akademie hält. Vorschlag: Bis zur Eroberung ist es das Lager der vertriebenen Gelehrten. Danach wird die Akademie zum sicheren Hub.
- Ist die Seherin der Endgegner des Turms? Und tritt Corvin hier schon auf oder erst im Narbenkloster?
