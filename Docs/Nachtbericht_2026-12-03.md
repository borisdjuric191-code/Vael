# Nachtbericht 03.12.2026: Die 7 Sturmzinnen-Kreaturen

**Kurz:** Alle 7 Sturmzinnen-Kreaturen sind im Spiel: Donnerbock, Grollhetzer, Donnerwiesel, Grabhirsch, Mnemoth, Schleiermahr und Scherbenuhu. Jede hat eine neue geschlossene Haut (Orden-Verfahren), ein eigenes Skelett mit Bone Heat, gebackene Clips, Texturen, eine Datenklasse und einen Spawn-Cheat. Jede ist im Testlevel `L_Kreaturentest` aufgenommen und trägt jetzt ihr eigenes Material (Abschnitt 5). Dazu kommen die vier Haupt-Angriffe und die Wolkenwolle des Grollhetzers aus der Nacht.

Tripo: Du hast die 7 Modelle selbst exportiert, als FBX-Zips im Download-Ordner. Der Export war kostenlos (die Credits blieben bei 10770). Es wurden keine neuen Bilder oder Modelle erzeugt.

Smoke-Test: siehe Abschnitt 7. Die Commits liegen auf `main` und sind gepusht.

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

## 5. Material-Durchgänge

Neues Eltern-Material `M_Sturm_Kreatur` und, für den Schleiermahr, `M_Sturm_Kreatur_Haut` (Subsurface). Beide liegen in `/Game/Vael/Materialien`. Sie nutzen dieselben vier Tripo-Texturen wie bisher. Die Werte stehen pro Tier in `Tools/Sturmzinnen/sturm_material.py` (`EINSTELLUNG`). Der Import (`05_unreal_import.py`) richtet sie bei jedem Neu-Import wieder ein. Nachstellen geht mit `sturm_material.py <Name>` im Commandlet.

So funktioniert es: Zwei **Farbschlüssel** wählen die Texel nahe einer Farbe der gebackenen Textur aus, zum Beispiel die rostroten Nähte. Diese Stellen leuchten dann, glänzen oder werden matt. Schlüssel 1 flammt mit dem Glühen der Kreatur auf (`GlowAttack` beim Angriff). Bei Schlüssel 2 läuft eine langsame Welle aus zwei Farben über den Körper (Polarlicht). Dazu kommen Entsättigen/Tönen, Rauheit, Metall und Frost auf nach oben zeigenden Flächen.

| Kreatur | Material |
|---|---|
| Donnerbock | rostrote Nähte glühen wie eine Esse und flammen beim Aufbäumen auf |
| Grollhetzer | ganz entsättigt und sturmgrau, matter. Die hellen Knochen leuchten türkis, die hellsten Stellen weiß |
| Donnerwiesel | Blitzstreifen und Gabelspitzen tragen kaltes blaues Leuchten und werden beim Angriff heller |
| Grabhirsch | Blutgeweih nass (glänzend) und dunkelrot glühend, beim Angriff stärker; Frost wächst auf dem Rücken |
| Mnemoth | Hauerbänder glimmen bernsteinfarben |
| Schleiermahr | rosige, leicht durchscheinende Haut (Subsurface). Nur die rosa Augen leuchten (etwa 400 Texel), **keine Gesichter** |
| Scherbenuhu | Prismen poliert, Polarlicht läuft durch sie: A grün-blau, B (35 % der Uhus) rosa-gold-weiß, im Spiel gewürfelt |

![Donnerbock](Bilder/Sturm_Donnerbock_Material.png)
![Grollhetzer](Bilder/Sturm_Grollhetzer_Material.png)
![Donnerwiesel](Bilder/Sturm_Donnerwiesel_Material.png)
![Grabhirsch](Bilder/Sturm_Grabhirsch_Material.png)
![Mnemoth](Bilder/Sturm_Mnemoth_Material.png)
![Schleiermahr](Bilder/Sturm_Schleiermahr_Material.png)
![Scherbenuhu](Bilder/Sturm_Scherbenuhu_Material.png)

Dabei ist mir aufgefallen:
- Auf der Schattenseite wirkt der Grollhetzer noch blau. Das kommt vom Himmelslicht im Testlevel, nicht vom Material; die Sonnenseite ist grau.
- Das blaue Licht des Magiers leuchtet durch die Schleier-Haut des Schleiermahrs. Steht er direkt davor, erscheint ein weißer Fleck. Wenn dich das stört: `HautDurch` senken.
- Adern, Rippen und Schmutz beim Schleiermahr sind nur so weit da, wie sie in der Tripo-Textur stecken. Eigene Masken dafür gibt es nicht.
- Das Glutpfützen-Material (geschmolzenes Metall) beim Schmiedstampfen fehlt noch.

## 5b. Eigene Bewegungen (Nachmittag 03.12.)

Jedes Tier hat jetzt neben dem Vierbeiner-Gang eigene Bewegungen. Wenn es ruhig steht und kein Spieler in der Nähe ist, spielt es alle paar Sekunden eine davon. Die Eule tut das nur, solange sie sitzt.

Zum Anschauen:
- `vael.SturmZahm 1` macht die Tiere zahm: Sie ignorieren dich und machen nur ihre Eigenheiten.
- `VaelSturmAkt <Clip>` lässt alle Sturmtiere sofort einen Clip spielen. Die Clips stehen in der Tabelle.

| Tier | Clips (tier_clips.py) | Was sonst noch läuft |
|---|---|---|
| Donnerbock | `Beben`: schüttelt sich, Kopf und Rückenstacheln rattern | Die Stacheln vibrieren immer leicht und beim Beben stark (Vertex-Farbe G, `Beben`). Die Nähte zwischen den Platten glühen rot, je heißer er wird: Laufen, Angriff, Beben (`Hitze`, `Key1Heiss`). Dampf steigt vom Rücken. Hitzeschwaden steigen vom Boden um ihn herum. |
| Mammut (Mnemoth) | `Trompeten`: hebt den Rüssel und trompetet, die Luft bebt | Gang ist schwer (`schwer`). Bei jedem Tritt zittert der Boden: Staub und ein Kamera-Wackeln, das mit der Entfernung abnimmt. Zöpfe und Haare schwappen nach (Feder auf dem Becken-Ruck) und wehen im Wind. Der Rüssel schwingt mit. **Zeichen:** Jeder Zauber, den ein Spieler in seiner Nähe wirkt, wird als Zeichen in der Farbe seines Elements in die Stoßzähne geritzt. Das Zeichen blitzt beim Einritzen auf. Danach leuchten alle Zeichen desselben Elements wieder auf, sobald jemand es wirkt. Der Platz eines Zauberzeichens auf dem Zahn ist immer derselbe. Ein paar alte Zeichen trägt es schon von Anfang an. Die Zeichen sind die 16 Zeichen aus `T_Mnemoth_Zahnzeichen` (keine Runen, Zeichen_Regeln.md). |
| Schleiermahr | `Steigen`: bäumt sich auf und rudert mit den Vorderhufen. `Fluegel_Strecken`: Flügel weit auf, dann wieder an | Eleganter Pferdeschritt mit angelegten Flügeln. Der Schleier weht im Wind, stärker im Lauf. |
| Scherbenuhu | `Kopfdrehen`: dreht den Kopf weit über die Schulter nach hinten und legt ihn schräg. `Putzen_L/R`: hebt einen Flügel und putzt mit dem Schnabel innen | **Neuer Angriff `Polarlicht`:** Die Eule steigt auf, breitet die Flügel und ruft. Um ihre Beute fällt ein Polarlicht-Vorhang aus dem Himmel: grün-blau, bei Variante B rosa-gold. Wer drinnen steht, bekommt alle 0,5 s Kälteschaden und wird verlangsamt (Abklingzeit 12 s). |
| Grollhetzer | `Aufrichten`: setzt sich auf die Hinterbeine und schaut. `Kratzen`: kratzt sich mit dem Hinterlauf | Gehen ist Hoppeln wie ein Hase, Rennen sind Sprünge wie ein Känguru. Die Ohren zucken, der Schwanz wedelt. **Die Wolle** sitzt jetzt auf dem Skelett: Jeder Bausch hängt an einer weichen Feder hinter seinem Knochen und schwingt nach jedem Sprung nach. Der Wind zupft immer wieder kleine Fetzen ab, beim Rennen mehr. |
| Donnerwiesel | `Rolle`: springt hoch, rollt sich in der Luft zur Kugel und öffnet sich zur Landung | Der lange Schwanz wedelt. Während der Rolle springen Funken zwischen Fell und Rückenfortsätzen hin und her. |

![Donnerbock beim Beben](Bilder/Sturm_Bewegung_Donnerbock_Beben.png)
![Mnemoth: Feuerzeichen auf den Stoßzähnen](Bilder/Sturm_Bewegung_Mnemoth_Zeichen.png)
![Schleiermahr steigt](Bilder/Sturm_Bewegung_Schleiermahr_Steigen.png)
![Scherbenuhu dreht den Kopf](Bilder/Sturm_Bewegung_Scherbenuhu_Kopfdrehen.png)
![Polarlicht um den Spieler (Variante B)](Bilder/Sturm_Bewegung_Scherbenuhu_Polarlicht.png)
![Grollhetzer richtet sich auf](Bilder/Sturm_Bewegung_Grollhetzer_Aufrichten.png)
![Donnerwiesel rollt sich, mit Funken](Bilder/Sturm_Bewegung_Donnerwiesel_Rolle.png)

Dabei ist mir aufgefallen:
- Die Nähte des Donnerbocks kommen nicht aus der Textur, dort ist kaum Rot. `tier_bewegung.py` berechnet deshalb die Spalten zwischen den Platten aus der Geometrie (Verdeckung, ohne Fell, Kopf und Stacheln) und legt sie in die Vertex-Farbe B. In Ruhe glühen sie dunkelrot, beim Beben hell.
- Beim Grollhetzer hängt über dem Rücken ein dunkler Dunst aus Wolkenkarten. Den gab es schon vor dieser Runde.
- Kamera-Wackeln, Zopf-Schwappen und Woll-Nachschwingen sieht man auf Standbildern kaum. Am besten im Spiel anschauen.

Technik:
- `tier_bewegung.py` schreibt die Vertex-Farbe „Bewegung“: R markiert lose Masse (Zöpfe, Haar, Schleier, Wolle), G steife Spitzen (Stacheln), B die Nähte des Donnerbocks. Dazu kommt die UV-Map „Zeichen“ auf den Stoßzähnen.
- `M_Sturm_Kreatur` liest beides in World Position Offset und Emissive.
- Gesteuert wird das in `Source/Vael/Creatures/VaelSturmEigenart.cpp`.
- Den Polarlicht-Vorhang zeichnet `AVaelPolarlicht` mit dem Material `M_Sturm_Polarlicht` (`Tools/Sturmzinnen/polarlicht_material.py`).

## 5c. Tiere direkt in den Level setzen (Nachmittag 03.12.)

Wer `SK_<Name>` in den Level zieht, bekommt nur ein steifes Mesh ohne Verhalten. Deshalb gibt es jetzt:
- in jedem Tierordner `BP_<Name>`, z. B. `/Game/Vael/Kreaturen/Sturmzinnen/Mnemoth/BP_Mnemoth`. Hineinziehen, und das Tier lebt. Im Editor sieht man sein Modell gleich.
- dazu die C++-Klassen `AVaelDonnerbock`, `AVaelGrollhetzer`, `AVaelDonnerwiesel`, `AVaelGrabhirsch`, `AVaelMnemoth`, `AVaelSchleiermahr` und `AVaelScherbenuhu` (auch unter „Place Actors“). `VaelSturm` spawnt jetzt ebenfalls diese Klassen.
- Die Blueprints legt `Tools/Sturmzinnen/sturm_blueprints.py` an.

Verhalten ohne Befehle:
- **Angriff:** Kommt ein Spieler in ihre Reichweite (16–20 m), greifen sie an.
- **Rache:** Wer ein Tier verletzt, wird 15 s lang bis 60 m weit verfolgt, auch von weiter weg.
- **Streifen:** Ist niemand da, laufen sie im Schritt zu immer neuen Punkten um ihren Startplatz und machen dort ihre eigenen Bewegungen.

| Tier | Streif-Radius |
|---|---|
| Mammut | 18 m |
| Wiesel | 9 m, unruhig mit kurzen Pausen |
| andere | 12 m |
| Eule | bleibt auf ihrem Platz und lauert |

Im Spiel getestet: Die BPs wurden in eine Kopie des Testlevels gesetzt. Die Tiere griffen den Spieler an und besiegten ihn. Danach zogen sie von selbst 5–19 m weiter. Die Kopie habe ich danach gelöscht.

## 5d. Ruckeln, Polarlicht-Spur, lebhafteres Donnerwiesel (Abend 03.12.)

**Ruckeln mit vielen Wesen.** Gemessen mit `csvprofile` im Spiel (`-game`, 1280×720), 21 Sturmtiere im Kampf gegen den Spieler:

| | ohne Tiere | 21 Tiere vorher | 21 Tiere nachher |
|---|---|---|---|
| Bildzeit Median | 9,2 ms | 12,1 ms | 11,1 ms |
| Bildzeit 95 % | 10,7 ms | 16,9 ms | 15,7 ms |

- Die großen Einzelruckler (30–40 ms) kommen in den ersten Sekunden. Dann werden Shader erstellt, die zum ersten Mal sichtbar werden (`NumShadersCreated`). Danach läuft es ruhig.
- Im Editor (PIE) ist alles deutlich teurer, und nach Material-Änderungen werden die Shader dort beim ersten Auftauchen kompiliert.
- Geändert:
  - Splitter (`AVaelDebrisBurst`): Ort, Drehung und Größe jedes Teils werden mit einem Aufruf gesetzt statt mit drei. Das wirkt für alle Effekte im Spiel.
  - Mnemoth-Schritte: nur noch eine Niagara-Staubwolke statt eines Actors mit acht Teilen pro Fuß und Schritt.
  - Alle Nachtwesen: `bEnableUpdateRateOptimizations` an, damit kleine oder ferne Wesen seltener animieren.
  - Schon vorher in dieser Runde: Material-Parameter werden nur bei sichtbarer Änderung gesendet. Dampf, Wolle-Wolken, Funken und Zeichen-Textur laufen nur, wenn das Tier gesehen wird.

**Polarlicht der Scherbenuhu.** Ja, der Vorhang gehört zur Eule. Er legt sich nicht mehr als Ring um den Spieler.
- Die Eule zieht von ihrem Platz über die Beute hinweg weiter (650 cm/s, etwa 2 s).
- Hinter ihr fällt der Vorhang Säule für Säule entlang ihres Wegs, als leicht gebogene Wand.
- Wer die Wand berührt, bekommt Kälte-Schaden und wird verlangsamt.
- Vorher kam der Angriff praktisch nie, weil fliegende Wesen immer ihren Sturzflug vorziehen. Neu ist `bFirstWhenReady` an `FVaelNightAttack`: Die Eule zieht den Vorhang, sobald er bereit ist (alle 12 s, bis 11 m Abstand).

**Donnerwiesel.**
- Neues lebhaftes Stehen (6 s Schleife): Es sieht links und rechts, schnuppert in kurzen Stößen, duckt sich kurz und schlägt mit dem Schweif große S-Bögen und kleine Zuckungen.
- Neue eigene Akte: `Schnuppern` (Nase am Boden) und `Maennchen` (richtet sich auf und sieht sich um), neben der `Rolle`.
- `BP_Donnerwiesel` wurde beim Neu-Import gelöscht und von `sturm_blueprints.py` neu angelegt (gleicher Pfad).

## 5e. Neue Haut für die älteren Tripo-Wesen (Abend 03.12.)

Boris: die Methode der Ordensfiguren (Retopologie + Bake) für alle Tripo-Wesen, damit nichts mehr reißt. Erst geprüft,
wo es überhaupt reißen kann (24 animierte Wesen, ohne Orden und Sturmzinnen, die schon die neue Haut haben):

- **Lose Körperstücke:** nur Distelspinne (319 Stücke) und Distelsämling (506). Der Schleimgänger hat 214 Stücke, ist
  aber ein Fab-Skelett (keine Tripo-Figur), seine Knochen sind gewollt einzelne Teile.
- **Gewollte Extrastücke**, je an einem Knochen: Kelchreißer (Mäuler), Moderglocke (Fäden), Erzmutter (Kristalle),
  Kahlschwinge, Schnappwurz.
- **Nahtstellen:** In 7 sonst geschlossenen Modellen lagen deckungsgleiche Punkte an verschiedenen Knochen
  (Glutkönigin 36, Draculaupe 18, Tauraupe 17, Schleieraffe 11, Aschharpyie 8, Sichelpuppe 8, Harpyien-Älteste 6).
  Dort klafft beim Bewegen ein Spalt.
- Alle anderen Wesen sind schon eine geschlossene Haut ohne solche Nähte.

**Distelspinne: neue Haut** (`Tools/Kreaturenfabrik/blender/vael_neue_haut.py`)
- Aufbau: Voxel-Hülle (5 mm) mit 8 mm Wand, auf 20 000 Dreiecke vereinfacht. Farbe, Normal und Rauheit in 4K gebacken.
- Die Wand ist nötig, weil die Tripo-Blätter einseitig sind. Ohne Dicke zerfiel die Hülle in Fetzen, und die Normalen kippten.
- Gewichte nach den bestehenden Bein-Regeln (`bein_bereich`), leicht geglättet.
- `Docs/Bilder/Haut_Distelspinne_alt_neu.png`, links alt, rechts neu, gleiche Testpose: Die alten Blattscherben lösen sich, die neue Haut bleibt ganz.

**Distelsämling**
- Eine eigene Hülle bei 2500 Dreiecken zerfiel: Die dünnen Beine wurden zu losen Stacheln.
- Deshalb gebaut aus der neuen Haut der Distelspinne (`von=`), verkleinert, auf 2500 Dreiecke vereinfacht, mit ihren Karten in 1K.
- `Docs/Bilder/Haut_Distelsaemling_alt_neu.png`

**Die 7 Nahtstellen-Wesen** (`vael_naehte_schliessen.py`): Die Zwillingspunkte bekommen das Mittel ihrer Gewichte.
Das Mesh in Unreal ist sonst unverändert (gleiche Punktzahl vor und nach dem Import).

Unreal: `vael_kreatur_import.py` nimmt bei neuer Haut die Karten aus `03_blender/haut` und dreht dort das Grün der
Normal-Karte um. Smoke-Test: **0 Fehler, 0 Warnungen**.

## 6. Offen

- Der Schleiermahr hat einen Fliegen-Clip, nutzt ihn im Spiel aber noch nicht: Er läuft und springt wie ein Pferd. Fliegen braucht eigene Logik (Abheben, Schleierwurf).
- Das Donnerwiesel ist klein: Seine Beine messen 0,31 m. Bei 6,5 m/s spielt sein Galopp gut dreifach schnell. Das ist eine Frage fürs Balancing (langsamer oder größer).
- Die Wolle des Grollhetzers wird mit weniger Wolle noch nicht niedriger im Sprung.
- Das Testtier (`Content/Vael/Kreaturen/Sturmzinnen/Testtier` und `UVaelSturmTesttierData`) ist nicht committet. Löschen kann man es jetzt, das habe ich nicht ohne dich getan.
- Die drei fremden geänderten Assets (`M_Vael_Schein`, `MI_WB_Fels_Aschenmark`, `MI_WB_Fels_Wurzelforst`) habe ich nicht angefasst und nicht committet.

## 7. Smoke-Test

`-VaelSmokeTest` nach dem letzten Build und Import: **0 Fehler, 0 Warnungen**. Auch nach den eigenen Bewegungen (Nachmittag): **0 Fehler, 0 Warnungen**, keine Material-Compilerfehler. Nach Abschnitt 5d (Abend): **0 Fehler, 0 Warnungen**, keine Material-Compilerfehler.
