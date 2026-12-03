# Nachtbericht 03.12.2026: Die 7 Sturmzinnen-Kreaturen

**Kurz:** Alle 7 Sturmzinnen-Kreaturen sind im Spiel: Donnerbock, Grollhetzer, Donnerwiesel, Grabhirsch, Mnemoth, Schleiermahr und Scherbenuhu. Jede hat eine neue geschlossene Haut (Orden-Verfahren), ein eigenes Skelett mit Bone Heat, gebackene Clips, Texturen, eine Datenklasse und einen Spawn-Cheat. Jede ist im Testlevel `L_Kreaturentest` aufgenommen. Dazu kommen die vier Haupt-Angriffe und die Wolkenwolle des Grollhetzers aus der Nacht.

Tripo: Du hast die 7 Modelle selbst exportiert, als FBX-Zips im Download-Ordner. Der Export war kostenlos (die Credits blieben bei 10770). Es wurden keine neuen Bilder oder Modelle erzeugt.

Smoke-Test: siehe Abschnitt 6. Die Commits liegen auf `main` und sind gepusht.

## 1. Was du testen kannst

`VaelSturm <Name>` spawnt eine Kreatur neben dir. `VaelSturm alle` spawnt alle, `VaelSturm Donnerwiesel 3` stellt drei Wiesel im Dreieck um dich auf.

| Kreatur | Gang | Besonderes | Haupt-Angriff |
|---|---|---|---|
| Donnerbock | Galopp | Hörner starr am Kopf | Schmiedstampfen (Glutpfützen) |
| Grollhetzer | Hoppeln (Känguru-Hinterbeine) | Wolkenwolle auf den Knochen, schwebender Wolkenklumpen aus dem Modell entfernt | Wolkensprung (Gewitterwolke) |
| Donnerwiesel | Galopp | Geweih starr, Schwanzgabel als eigenes Teil am Schwanzende | Blitzdreieck (zu dritt) |
| Grabhirsch | Galopp | Blutgeweih mit Eisfäden starr am Kopf | Nadelschauer |
| Mnemoth (Elite) | Trab | Rüssel als Kette mit 5 Knochen, 4 Hauer starr am Kopf, `T_Mnemoth_Zahnzeichen` bleibt erhalten | Hauerstoß, Stampfen |
| Schleiermahr (Elite) | Galopp | Fledermausflügel mit 3 Ketten je Seite (Arm und zwei Finger durch die Flughaut), Hakenkralle starr, eigener **Fliegen**-Clip | Ansprung, Stampfen |
| Scherbenuhu | fliegt (Kahlschwinge-Weg) | Vogel-Skelett, Flügel mit Arm und zwei Federketten | Sturz mit den Fängen, **Rufen** (Kältering, kurzes Betäuben) |

Der Scherbenuhu sitzt still am Boden, bis du ihm auf 9 m nahe kommst. Dann fliegt er auf, stößt herab und ruft.

## 2. Die Werkstatt `Tools/Sturmzinnen`

Kette pro Tier: `tier_vorbereiten` → `tier_skelett` → `tier_clips <Name> neu` → `orden_huelle` → `tier_waerme` → `tier_export` → `05_unreal_import`.

Neu in dieser Runde:
- **Gelenke pro Seite** (`vorne_l/r`, `hinten_l/r`): Der Donnerbock hebt ein Vorderbein, der Grabhirsch setzt ein Hinterbein zurück. Für die Gänge stellt `tier_clips` beide Füße eines Paars symmetrisch hin, damit kein Gang mit einem gehobenen Bein beginnt.
- **Brücken trennen** (`tier_waerme`): Die Voxel-Haut schweißt zusammen, was sich berührt, zum Beispiel ein Vorderbein an die Brust, Bauchfell an die Beine oder einen Hornbogen an den Hals. In Bewegung dehnt sich das zu Gummihäuten. Diese Flächen werden jetzt geschnitten, Regeln nach Körperteil:
  - Unterbein an Rumpf oder an ein anderes Bein
  - Horn an alles außer dem Kopf
  - Schleier vom Kopf auf der Brust
  - Flügel am Bein
  - Federn am Schwanz
  - Die Dehnung fiel dadurch von bis zu 65 auf meist 2–10 (beim Uhu an den Federn bis 14). In den Nahbildern ist kein Riss zu sehen.
- **Flügel:** Ketten mit `spiegeln` und `innen=y`. Flügelknochen tragen nichts, was näher an der Körpermitte liegt als y. Vorher flog ein Stück Schleier von der Flanke mit dem Flügel davon.
- **Vögel:** `vogel=True` baut ein Zweibein-Skelett. `tier_clips` hat eigene Vogel-Clips: Stehen_Idle, Fliegen, Flug_Vor, Angriff, Rufen, Treffer, Tod.
- **Tripo-Texturen:** `tier_export` entfernt Tripos Original-JPGs, und der Import löscht alte Assets zuerst. Ohne das sah der Donnerbock im Spiel verchromt aus, weil eine alte 2048er Metallic-Map hängen blieb.
- **Clip-Geschwindigkeiten** sind aus Beinhöhe, Schrittlänge und Standzeit berechnet. Die Füße rutschen so nicht über den Boden.

## 3. Im Spiel (L_Kreaturentest)

![Donnerbock](Bilder/Sturm_Donnerbock_Spiel.png)
![Grollhetzer](Bilder/Sturm_Grollhetzer_Spiel.png)
![Donnerwiesel](Bilder/Sturm_Donnerwiesel_Spiel.png)
![Grabhirsch](Bilder/Sturm_Grabhirsch_Spiel.png)
![Mnemoth](Bilder/Sturm_Mnemoth_Spiel.png)
![Schleiermahr](Bilder/Sturm_Schleiermahr_Spiel.png)
![Scherbenuhu](Bilder/Sturm_Scherbenuhu_Spiel.png)

## 4. Haupt-Angriffe (aus der Nacht, im Spiel getestet)

- **Donnerbock – Schmiedstampfen:** ein Ring aus Stein und Staub, glühende Tropfen und 3–5 Glutpfützen (6 s, Feuer).
- **Donnerwiesel – Blitzdreieck:** Drei Wiesel innerhalb von 15 m schließen ein Dreieck. Erst kommt 0,7 s lang ein Warnknistern, dann schlagen Blitze in jeden, der drin steht und nicht rollt.
- **Grabhirsch – Nadelschauer:** Eisnadeln fliegen nach allen Seiten, Splitter bleiben am Boden, und wer nah steht, wird 2 s verlangsamt.
- **Grollhetzer – Wolkensprung:** Sprünge schleudern Wolle in die Gewitterwolke. Ab 6 Bällchen schlägt sie alle 5 s einen Blitz.

![Schmiedstampfen](Bilder/Sturm_Schmiedstampfen.png)
![Blitzdreieck](Bilder/Sturm_Blitzdreieck.png)
![Nadelschauer](Bilder/Sturm_Nadelschauer.png)
![Wolkensprung](Bilder/Sturm_Wolkensprung.png)

## 5. Offen

- **Material-Durchgänge (Schritt 4) sind noch nicht gemacht.** Die Tiere tragen ihre gebackenen Tripo-Texturen in einem einfachen Material. Es fehlen:
  - Nähte und Glutpfützen-Material beim Donnerbock
  - türkise Knochen und weiße Augen beim Grollhetzer (er wirkt noch sehr blau und glänzend)
  - geladene Gabelspitzen beim Donnerwiesel
  - Frost und rote Augen beim Grabhirsch
  - Hauerband-Leuchten beim Mnemoth
  - rosige, durchscheinende Haut beim Schleiermahr, **ohne Gesichter**
  - Prismen und Polarlicht beim Scherbenuhu
- Der Schleiermahr hat einen Fliegen-Clip, nutzt ihn im Spiel aber noch nicht: Er läuft und springt wie ein Pferd. Fliegen braucht eigene Logik (Abheben, Schleierwurf).
- Das Donnerwiesel ist klein: Seine Beine messen 0,31 m. Bei 6,5 m/s spielt sein Galopp gut dreifach schnell. Das ist eine Frage fürs Balancing (langsamer oder größer).
- Die Wolle des Grollhetzers wird mit weniger Wolle noch nicht niedriger im Sprung.
- Das Testtier (`Content/Vael/Kreaturen/Sturmzinnen/Testtier` und `UVaelSturmTesttierData`) ist nicht committet. Löschen kann man es jetzt, das habe ich nicht ohne dich getan.
- Die drei fremden geänderten Assets (`M_Vael_Schein`, `MI_WB_Fels_Aschenmark`, `MI_WB_Fels_Wurzelforst`) habe ich nicht angefasst und nicht committet.

## 6. Smoke-Test

`-VaelSmokeTest` nach dem letzten Build und Import: **0 Fehler, 0 Warnungen**.
