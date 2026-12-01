# Nachtbericht 1./2. Dezember 2026: Die zehn Sturmzinnen-Pflanzen im Spiel

Alle zehn Saatpflanzen aus Tripo stehen jetzt in L_Vael, 150 Stück in ihren Zonen. Man kann sie pflücken (gibt ihre Samen), sie tragen ihre Kompendium-Einträge und leuchten in ihren Farben, nachts stärker. Smoke-Test: 0 Fehler, 0 Warnungen.

## Was im Spiel ist

| Pflanze | Seltenheit | Zone im Spiel | Stück | Was leuchtet / Besonderes |
| --- | --- | --- | --- | --- |
| Raureifdorn | häufig | Hörner (Hornbiwak, Eispfad, Gletscher) | 33 | rosa Knospen im Eis, nachts deutlich |
| Blitzbart | häufig | Kieferklippen (Blitzfeld, Zahnreihe) | 34 | weißblaue Spitzen flackern; jeder dritte Platz noch auf seinem Fels |
| Kliffsegel | häufig | Kieferklippen, direkt an der Kante | 15 | goldene Samenschirme; Segel schwingen am stärksten; jeder dritte auf Fels |
| Glasurblüte | häufig | Kraterrand der Akademie, Archiv im Fels | 22 | Blüten glänzen wie Glasur, Goldstaubgefäße |
| Orgelrohr | besonders | Kieferklippen | 13 | korallrote Blütenränder glühen |
| Bücherschwamm | besonders | Akademie, Archiv im Fels | 11 | Goldschnitt metallisch |
| Firnlilie | besonders | Hörner | 11 | rosa Herzen der Eisglocken |
| Firnglut | selten | Hörner | 4 | Flammenblüten mit glühendem Kern, flackert; welkt über 30 % Verderbnis; Feuerquelle für den Magier |
| Schweigedorn | selten | Seherpfad zum Seherturm des Ordens | 6 | nur da bei Verderbnis über 70 % (getestet mit 85 %) |
| Sturmauge | legendär | am Tränenkanal | 1 | goldenes Auge, Blitzadern flackern |

- **Pflücken** gibt `<Pflanze>-Samen` (häufig 1–2, sonst 1; Sturmauge 50 %), nachwachsen 150 s bis 15 min je Seltenheit. Säen geht noch nicht: das kommt mit den Floromant-Armen. Im Text steht, dass Albrun sie erst ziehen muss.
- **Kompendium (Herbarium):** zehn neue Einträge mit allen Stufen. Aussehen, Zone, Element, Arm und Schattenform aus dem Herbarium, dazu Albruns Notizen (von mir geschrieben, bitte lesen).
- **Material:** ein gemeinsames Pflanzenmaterial `M_SZ_Pflanze`, je Pflanze `MI_SZ_<Name>` mit den Farbmasken. Die Pflanzen wiegen sich im Wind. Ein Regler `Schatten` (0–1) für die Schattenformen ist schon vorbereitet: schwarzviolett mit rotem Glühen. Er wird noch nicht benutzt.
- **Fels:** Blitzbart und Kliffsegel ohne Felssockel (Schnitt in Blender), die Fassung mit Fels bleibt als `SM_<Name>_Fels` und wächst an jedem dritten Platz.

## Nebenbei repariert

- **Boden der Sturmzinnen** war im Spiel ein graues Schachbrett: `M_SZ_Boden` kompilierte nicht, weil `BuildSturmzinnen.py` den Schneegrenzen-Parameter bei jedem Lauf neu anlegte (neue interne Id). Das Skript behält ihn jetzt, das Material ist neu gebaut: Gras, Fels und Schnee sind wieder da.

## Bilder

`Docs/Bilder/SZ_Pflanzen_*.png`: Modelle von drei Seiten (`_Modelle_1/2`), Spielbilder bei Tag, bei Nacht (Raureifdorn, Firnlilie, Orgelrohr) und der Schweigedorn bei 85 % Verderbnis.

## Bitte testen

- `VaelTeleport 4552 5362` (Raureifdorn, Hörner), `VaelTeleport 3210 5085` (Blitzbart), `VaelTeleport 3079 4801` (Kliffsegel), `VaelTeleport 3854 5190` (Glasurblüte), `VaelTeleport 3171 5188` (Orgelrohr), `VaelTeleport 3769 5420` (Bücherschwamm), `VaelTeleport 4568 5559` (Firnlilie), `VaelTeleport 4602 5412` (Firnglut), `VaelTeleport 4019 5137` (Sturmauge), `VaelTeleport 4180 4671` + `VaelCorruption 85` (Schweigedorn). Nachts: `VaelTime 23`.
- Größen gefallen? (Raureifdorn 1,4 m, Blitzbart 1 m, Kliffsegel 1,9 m, Glasurblüte 1,2 m, Orgelrohr 1,7 m, Bücherschwamm 0,9 m, Firnlilie 1,3 m, Firnglut 0,8 m, Schweigedorn 1,3 m, Sturmauge 1,8 m; jede ±15 %.)
- Leuchten zu stark oder zu schwach? Die Werte stehen oben in `Scripts/BuildSturmzinnenPflanzen.py` (PLANTS).

## Meine Entscheidungen (bitte prüfen)

- **Pilgerstiege** gibt es auf der Karte noch nicht: Den Schweigedorn habe ich an den Seherpfad zum Seherturm des Ordens gesetzt.
- **Mengen** pro Zone und das Sturmauge nur einmal am Tränenkanal.
- **Beute** sind nur die Samen. Zutaten für Rezepte (Blätter, Tau, Pollen …) stehen noch nicht im Herbarium/Rezeptbuch, darum keine erfundenen Namen.
- Albruns Notizen und die Samenbeschreibungen.

## Noch offen (Blender/Unreal-Liste aus dem Herbarium)

Nicht gemacht heute Nacht: durchscheinendes Eis (Raureifdorn, Firnlilie), Haarstreifen am Blitzbart, Polarlicht auf den Firnlilien-Glocken (die Farbmaske fing auch die Blätter), Sturmauge-Auge als eigenes Teil, das dem Spieler folgt, Effekte (Funken, Sporen, Blitzbögen, Heulton), Schattenformen im Spiel, Floromant-Arme und Säen. Die Sturmzinnen-Pflanzen haben keine Kollision (wie die anderen Erntepflanzen).

## Nachtrag 2. Dezember: Zielumriss und offene Punkte

**Zielumriss (Boris):** Das Gelände folgt noch nicht der Form der gemalten Tripo-Karte (Umriss v9). Die Pflanzen stehen jetzt nur noch auf Land, das auch nach dem Umbau Land bleibt, mit mindestens ~20 m Abstand zur künftigen Küste. Das Kliffsegel steht an der künftigen Küste. Maske: `Tools/Welt/sturmzinnen_zielumriss.py` aus `Docs/Karte/vael_gelaendeplan.png` → `Scripts/Data/Welt/SZ_Zielumriss.json`. Vorher lagen u. a. ein Kliffsegel-Platz an der Südküste und Plätze am Eisfeld auf künftigem Meer. Jetzt 161 Pflanzen.

**Erledigt aus der offenen Liste:**

| Punkt | Wie |
| --- | --- |
| Schattenformen | ab 55 % Verderbnis der Region beginnt die Wandlung, ab 75 % ganz: schwarzviolett mit rotem Glühen, eigener Name beim Pflücken (Frostbiss, Aschbart, Sturzsegel, Scherbenblüte, Klagerohr, Tintenfäule, Firngrab, Nidauge). Bild `SZ_Pflanzen_Frostbiss_Vergleich.png`. |
| durchscheinend | Eis des Raureifdorns, Firnlilien-Glocken, Kliffsegel-Häute (rosa gegen das Licht), Firnglut-Blüten, Orgelrohr-Knochen (Subsurface im Material) |
| Polarlicht | Firnlilien-Glocken schimmern in wandernden Bändern türkis/violett; die Maske gilt nur oberhalb von 40 % der Höhe, die Blätter bleiben dunkel |
| Haarfransen | Blitzbart: 2500 dünne Faserstreifen in Blender (`fransen` in `requisite.json`), auch an der Fels-Fassung. Bild `SZ_Pflanzen_Blitzbart_Fransen.png`. |
| Effekte | Firnglut Funken, Bücherschwamm Goldsporen, Kliffsegel Samen im Wind, Raureifdorn Frosthauch, Blitzbögen am Blitzbart und Sturmauge (im Sturm öfter) |
| Töne | selbst erzeugt, ohne Sounddateien: Orgelrohr heult (jede Pflanze in eigener Tonhöhe, im Sturm lauter), Firnlilie klingt wie Glasglocken, Raureifdorn klirrt leise, Schweigedorn summt gedämpft, Blitzbart knistert |
| Auge folgt | das Sturmauge dreht seine Blüte zum nächsten Spieler (18 m Reichweite) |

**Fehler behoben:** Tripo-Erntepflanzen, die schon im Level gespeichert waren, bekamen im Spiel keine eigene Materialkopie. Darum kamen Nachtleuchten und Schattenform nie an. Das betraf auch Saftperle/Eiterperle und die Erze. Außerdem eine Namenskollision `MakeAttack` (Orden/Kobold) beim Kompilieren.

**Bitte prüfen:** Ob das Auge des Sturmauges wirklich zu dir schaut (aus der Spielkamera nicht sicher zu erkennen; sonst ist `face` in `BEHAVIOUR` um 180° zu drehen). Die Firnlilien-Glocken wirken nachts noch recht hell. Töne anhören: `VaelTeleport 3276 4898` (Orgelrohr), `VaelTeleport 4265 5086` (Firnlilie). Schattenformen: `VaelCorruption 80`.

**Noch offen:** Floromant-Arme und Säen der zehn Pflanzen (die Arme stehen im Herbarium nur als Vorschlag), Pupille des Sturmauges nach Verderbnis, Schneeschmelz-Kreis der Firnglut.
