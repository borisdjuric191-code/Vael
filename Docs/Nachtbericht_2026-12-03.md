# Nachtbericht 03.12.2026: Die 7 Sturmzinnen-Kreaturen

**Kurz:** Der Tripo-Export der 7 Modelle ist **blockiert**: Das Browser-Pane ist bei Tripo nicht angemeldet. Ohne die Modelle konnten Donnerbock & Co. noch nicht durch die Werkstatt laufen. Stattdessen ist die **ganze Werkstatt** gebaut und an einem Testtier (dem Rankenluchs-Mesh) von Anfang bis Ende geprüft. Dazu kommen die **Daten aller 7 Kreaturen in Unreal**, die **Wolkenwolle** des Grollhetzers und **alle vier Haupt-Angriffe** (im Spiel getestet). Sobald die GLBs da sind, läuft pro Tier nur noch die Werkzeugkette durch. Tripo wurde nicht benutzt, es wurden keine Credits verbraucht und keine neuen Bilder oder Modelle erzeugt.

Smoke-Test: 0 Fehler, 0 Warnungen. Commits auf `main`, gepusht: `cf84cafc8` (Werkzeuge, Daten, Cheat), Wolkenwolle, `c578a4f3d` (drei Haupt-Angriffe), `199288dcd` (Wolkensprung).

## 0. Tripo-Export: wartet auf dich

- Im Browser-Pane von Claude ist Tripo nicht angemeldet: Auf /assets steht nur „Sign up“. Auf Claude in Chrome (dein angemeldeter Chrome) durfte ich ohne deine Zustimmung nicht wechseln.
- **Du musst eins davon tun:** dich im Browser-Pane bei Tripo anmelden **oder** mir erlauben, Claude in Chrome zu benutzen. Danach exportiere ich die 7 GLBs nach `Vael_Quellen/<Name>/02_tripo` (ohne Credits; falls doch welche anfallen, breche ich ab).
- Schon erledigt: Den Ordner Runenmammut habe ich in **Mnemoth** umbenannt. Jede Kreatur hat eine `kreatur.json` mit Familie, Größe, Tripo-Task, starren Teilen, dünnen Teilen (für `wand=`), Aussehen und der Unreal-Liste.

## 1. Die Werkstatt `Tools/Sturmzinnen` (das Orden-Verfahren für Vierbeiner)

Gegen das Verbiegen und Abreißen nutzt sie dasselbe Verfahren wie bei den Orden-Menschen: eine neue geschlossene Haut und Bone Heat. Pro Tier laufen diese Schritte:

1. `tier_vorbereiten.py <Name>`: Laden, Größe (WESEN-Tabelle: Donnerbock 1,9 m, Grabhirsch 2,9 m, Mnemoth 5 m …) und Messbilder `01_*`.
2. `tier_skelett.py <Name>`: Ein gemeinsames Vierbeiner-Skelett. Es hat Wirbelsäule, Hals- und Schwanzkette, Kiefer, Schulterblatt, Knie und Sprunggelenk. Extras gibt es als Ketten (Rüssel, Flügel) oder als starre Teile (Geweih, Hauer, Gabeln), dazu Kontrollbilder `02_knochen_*`.
3. `tier_clips.py <Name>`: Füße mit IK. Clips: Stehen_Idle, Gehen, Rennen (Galopp, Trab oder Hoppeln), Angriff (Rammstoß/Sprung), Stampfen, Treffer, Tod.
4. `orden_huelle.py <Name>`: neue geschlossene Haut, ~40k Dreiecke.
5. `tier_waerme.py <Name>`: Bone Heat mit Schärfung an Knie, Sprunggelenk, Schulter und Becken, starren Teilen auf einem Knochen und Messung von Dehnung und Lücken pro Clip.
6. `tier_export.py` und `05_unreal_import.py`: Import nach `/Game/Vael/Kreaturen/Sturmzinnen/<Name>`.

**Ergebnis am Testtier:**
- Lücken ≤ 0,7 cm, Dehnung 1,9–7. Der höchste Wert liegt in der Achsel beim Galopp, ein Riss ist nicht zu sehen.
- Im Spiel spawnt es, läuft, stampft und greift an.
- Dünne Klingen verschwinden in der Voxel-Haut. Deshalb laufen Schleier, Flughaut und Eisfäden über `wand=` oder als eigene Teile.

![Skelett am Testtier](Bilder/Sturm_Testtier_Skelett.png)
![Clips am Testtier](Bilder/Sturm_Testtier_Clips.png)

## 2. Unreal: Daten für alle 7

- `AVaelSturmTier` mit einer Datenklasse pro Kreatur (Donnerbock, Grollhetzer, Donnerwiesel, Grabhirsch, Mnemoth, Schleiermahr). Mnemoth und Schleiermahr sind Eliten.
- Die Scherbenuhu-Daten kommen mit dem Flügler-Weg, sobald das Modell da ist.
- Cheat: `VaelSturm <Name> [Anzahl]`, `VaelSturm alle`. **Neu:** `VaelSturm Donnerwiesel 3` stellt die drei im Dreieck um dich auf.

## 3. Wolkenwolle (Grollhetzer)

Die Wolle besteht aus kleinen, dichten, fast schwarzen Wolkenbällchen. Es sind dieselben Wolkenkarten wie bei der Dampfwolke des Magiers, und sie sitzen auf den Knochen. Weil sie nicht zum gehäuteten Mesh gehören, kann beim Bewegen nichts reißen.

- Bei jedem Sprung und jedem Treffer reißen Bällchen ab, schießen nach oben und sammeln sich 3,8 m über ihm zu einer Gewitterwolke.
- Die Wolle wächst in 6 s pro Bällchen nach. Beim Tod steigt alles auf einmal auf.
- Am Testtier liest sich die Wolle noch als grauer Rauch auf dem Rücken. Dichte und Dunkelheit stimme ich am echten Grollhetzer ab.

![Wolkenwolle](Bilder/Sturm_Wolkenwolle.png)

## 4. Haupt-Angriffe (alle vier, im Spiel getestet)

Getestet am Testtier: `-dpcvars=vael.SturmTestKraft=1..4` gibt ihm den jeweiligen Angriff.

- **Donnerbock – Schmiedstampfen:**
  - Das Stampfen wirft einen Ring aus Stein und Staub und dazu glühende Tropfen.
  - 3–5 Glutpfützen bleiben 6 s liegen (Feuer, 6 Schaden/s).
  - *Offen:* Die Pfützen sehen noch wie normales Feuer mit Rauch aus. Für „geschmolzenes Metall“ braucht es ein eigenes Glut-Pfützen-Material (Material-Durchgang).
  ![Schmiedstampfen](Bilder/Sturm_Schmiedstampfen.png)
- **Donnerwiesel – Blitzdreieck:**
  - Drei Wiesel innerhalb von 15 m schließen ein Dreieck.
  - Steht jemand darin, knistert zuerst 0,7 s lang ein dunkler Warnblitz die Kanten entlang. Dann schlagen Blitze die Kanten entlang und in jeden, der drin steht und nicht rollt (7 Luft, alle 2,6 s).
  ![Blitzdreieck](Bilder/Sturm_Blitzdreieck.png)
- **Grabhirsch – Nadelschauer:**
  - Er schüttelt sich, und feine Eisnadeln fliegen flach nach allen Seiten.
  - Am Boden bleiben Eissplitter zurück (Radius ~3,6 m). Wer in 4,5 m Nähe steht und nicht rollt, wird 2 s verlangsamt.
  ![Nadelschauer](Bilder/Sturm_Nadelschauer.png)
- **Grollhetzer – Wolkensprung:**
  - Seine Sprünge schleudern Wolle in die Gewitterwolke.
  - Ab 6 Bällchen schlägt die Wolke alle 5 s einen türkisen Blitz in jeden unter ihr (9 Luft).
  - *Offen:* Die Sprünge werden mit weniger Wolle noch nicht niedriger.
  ![Wolkensprung](Bilder/Sturm_Wolkensprung.png)

## 5. Was noch fehlt (alles hängt an den Tripo-Modellen)

- Pro Kreatur die Gelenkpunkte eintragen und die Werkzeugkette durchlaufen. Zuerst kommt der Donnerbock als Pilot, dann der Rest. Danach folgen die Unreal-Bilder.
- Sonderteile:
  - Donnerwiesel: Schwanzgabel.
  - Grabhirsch: Geweih und Eisfäden starr am Kopf.
  - Mnemoth: Rüsselkette, 4 Hauer als eigene Teile, `T_Mnemoth_Zahnzeichen` (schon importiert).
  - Schleiermahr: Flügel mit Hakenkrallen und Fliegen-Clip.
  - Scherbenuhu: Flügler-Weg mit Fliegen und Rufen.
- Material-Durchgänge (Nähte, Knochen, Gabelspitzen, Frost, Hauerband, Schleiermahr ohne Gesichter, Prismen und Polarlicht).
- Das Testtier (`Content/Vael/Kreaturen/Sturmzinnen/Testtier`) ist **nicht** committet. Es ist nur ein Werkzeugtest. Wenn die echten Tiere drin sind, lösche ich es zusammen mit seiner Datenklasse.
- Drei geänderte Assets, die nicht von heute Nacht stammen (`M_Vael_Schein`, `MI_WB_Fels_Aschenmark`, `MI_WB_Fels_Wurzelforst`), habe ich nicht angefasst und nicht committet.
