# Nachtbericht 30.11.2026 – Orden der Narbe im Spiel

## Kurz
Alle sieben Ordensfiguren und alle sieben Waffen und Geräte sind aus Tripo exportiert, in Blender gerichtet, gerigt und mit Animationen versehen, in Unreal eingebaut und als Gegner spielbar. Test: Konsole `VaelOrden alle` oder `VaelOrden <Rang> <Anzahl>`.

## Gebaut
| Rang | Verhalten im Spiel | Waffe / Gerät |
|---|---|---|
| Pilger | kein Kämpfer, betet, flieht 5 s, wenn er getroffen wird | – (Augenbinde gemalt) |
| Wachsmund | Nahkampf, der Schlag mit dem Siegelstab betäubt kurz („Versiegelt!“) | Siegelstab |
| Prediger | Nid-Geschosse, Linie aus Knochenstacheln, das Buch klappt beim Zaubern auf | schwebendes Predigtbuch |
| Rauchträger | wirft eine dunkle Nid-Rauchwolke: der Orden darin macht 35 % mehr Schaden, Spieler werden verwirrt | Weihrauchfass |
| Narbenschwester | drei Blutgeschosse, jeder Zauber kostet 5 % ihres Lebens; beim Tod brechen Knochenstacheln im Ring aus | Ritualsichel |
| Siegelwächter | geht auf den Spieler mit der höchsten Verderbnis; schwerer Schlag betäubt und verlangsamt, je verdorbener desto länger; die Lider des Schilds öffnen sich | Turmschild (zugenähtes Auge) |
| Beichtvater | schwebt (keine Schritte), legt Siegelkreise, die Mana saugen und je nach Verderbnis Schaden machen | Siegelkreis-Stab |

Brandeisen ist als Modell da (Kopf in Blender zum Stempel abgewinkelt), aber noch keiner Figur in die Hand gegeben.

## Korrekturen aus euren Notizen
- **Erledigt:** Brandeisen-Kopf 90° als Stempel; Siegelkreis-Stab länger; Turmschild-Lider als eigene Teile mit Auge dahinter (öffnen sich beim Versiegeln); Predigtbuch-Deckel klappt auf; fliederfarbene Stoffe (Narbenschwester, Beichtvater, Siegelwächter, Prediger) abgedunkelt; Nid-Schmutz an den Fingerspitzen des Predigers; Rauchwolke dunkel statt pink.
- **Offen:** Runen auf der Stola beim Zaubern, Nid-Blitze am Siegelkreis-Stab, echtes Leuchten der Kristalle (Material), violetter Rauch aus dem Weihrauchfass.
- **Offen:** Die Figuren stehen noch nirgends in der Welt (nur per Cheat).

## Technik
- Rig: `Tools/Nachtwesen` (Kobold-Pipeline), Namen `O_<Rang>`, Quellen `Vael_Quellen/Orden/<Rang>`. Neu: GLB-Import, rechter Arm einzeln (`<gelenk>_r`), `armnaehe` (Mantel bleibt am Körper), `schwebt` (Beine ohne Gewicht).
- Waffen: `orden_waffen.py` (Blender) und `orden_waffen_import.py` → `/Game/Vael/Requisiten/Orden`. Rechte Hand +90° Roll, linke Hand −90° (gespiegelter Knochen).
- Texturen: `orden_texturen.py` + `orden_texturen_import.py`.
- Code: `Creatures/VaelOrden.*` (AVaelOrdensmann, UVaelOrden*Data, AVaelSiegelkreis), `FindTarget` ist jetzt virtuell.
- Bilder: `Docs/Bilder/Orden_Spieltest_1.png`, `Orden_Waffen_Spieltest.png`, `Orden_Pilger_Augenbinde.png`.

## Nachtrag 30.11. (nach Boris' Test)
- **Eigene Bewegungen** (`Tools/Nachtwesen/orden_clips.py`): Orden_Idle (steif aufrecht, Hände gefaltet, Kopf schief, ruckartiges Umdrehen des Kopfes), Beten (Pilger), Schreiten (langsamer, feierlicher Schritt, der Kopf bleibt fast still), Predigen (Arme heben sich mit offenen Händen, Zittern, ruckartiger Stoß; ersetzt das Kobold-Zaubern bei Prediger, Narbenschwester, Beichtvater). Der Orden geht jetzt langsam und bedacht statt zu schlurfen.
- **Narbenschwester:** der frei hängende Kamm ist entfernt (`orden_korrektur.py`), neu gerigt und neu importiert; der Kamm läuft über Schädel und Nacken und endet an der Kapuze.
- **Augenbinde des Pilgers** wieder entfernt (Boris).
- Bilder: `Docs/Bilder/Orden_Bewegungen.png`, `Orden_Narbenschwester_Kamm.png`.

## Nachtrag 2 – Waffen wirklich halten (30.11.)
- Die Waffe sitzt fest in der Handfläche, die Finger sind darum geschlossen, sie dreht mit der Hand. Geprüft in Blender (`orden_clips.py`, `waffe_anhaengen`: Waffe am Handknochen mitgerendert), in Unreal wird sie kurz nach dem Erscheinen einmal in der Ruhehaltung ausgerichtet (`PlaceInPalm`), weil die Handknochen bei einigen Rigs in Unreal anders verdreht sind.
- Neue Clips: Halten_Idle / Halten_Schreiten (Wachsmund, Rauchträger, Narbenschwester), Hieb (Wachsmund), Schwenken (Rauchträger), Schnitt und Blutschnitt (Narbenschwester zieht die Sichel über das eigene Handgelenk), Schild_Idle / Schild_Schreiten / Schildstoss (Siegelwächter geduckt hinter dem Schild, langsamer: 38 statt 58), Stab_Idle / Stab_Gleiten / Stab_Predigen (Beichtvater, langsamer Hals-Schwenk links/rechts, langsamer: 40 statt 55).
- Bilder: `Docs/Bilder/Orden_Schild_Haltung.png`, `Orden_Stab_Griff.png`, `Orden_Beichtvater_Stab.png`.

## Nachtrag 3 – keine Risse, Charakter (30.11.)
- Gewichte neu (`Tools/Nachtwesen/orden_gewichte.py`, misst je Clip Dehnung und Lücken vorher/nachher): Kopf ab der Halsmitte samt Kiefer, weiche Übergänge, getrennte Hüllen (Ärmel/Arm, Kiefer/Zähne) bewegen sich gemeinsam, Rumpf stärker gewichtet (Flanke reißt nicht mehr mit dem Arm), Arm-/Hand-Reichweite für Wachsmund und Siegelwächter. Lücken von bis zu 75 cm auf meist 1–4 cm. Meshes neu importiert mit `orden_reimport.py` (Animationen und Texturen bleiben).
- Eigener Tod `Orden_Tod` (auf die Knie sinken, nach vorn zusammensacken, Arme am Körper), Beichtvater `Stab_Tod`, `Stabstoss`, `Stab_Beschwoeren` (linke Hand bleibt am Mantel, sie ist im Modell damit verwachsen).
- Wachsmund wuchtig: `Wucht_Idle`, `Wucht_Schreiten` (breitbeinig, harter Tritt, Schulterrollen), `Wucht_Hieb`, `Wucht_Stoss` (Schulterstoß).
- Prediger wie der Magier, nur unheimlicher: `Prediger_Idle` (Hände vor der Brust, kriechende Finger, murmelndes Nicken), `Prediger_Gehen` (Armschwung), `Nidgeschoss` (zwei Finger ausholen, Kopfzucken, Schnapp nach vorn), `Knochenruf` (bückt sich, reißt die Linie aus dem Boden), `Krallenhieb`.
- Achtung: `orden_texturen.py` malt beim Pilger noch die Augenbinde; nicht für den Pilger laufen lassen. `04_export.py` überschreibt die abgedunkelten Texturen im export-Ordner (in Unreal unverändert).

## Nachtrag 4 – Griff und Gelenke (30.11.)
- Unterarm wie Gummi: Ellbogen und Handgelenk waren über den halben Unterarm verschmiert. Jetzt knöcherne Gelenke (`ketten_schaerfen` in `orden_gewichte.py`: schmale Übergänge an Ellbogen, Handgelenk, Knie, Knöchel; Finger mit weichem Verlauf, damit sie sich einrollen). Handgelenk-Drehungen in den Clips auf höchstens 50° begrenzt.
- Waffe in der Faust: der Schaft läuft durch die Höhlung der geschlossenen Hand (`fausthoehle` in `orden_clips.py`, geprüft mit Draufsicht), Finger stärker geschlossen (80°, Narbenschwester 115°, Beichtvater 100°).
- Lebendiger: Atem hebt die Schultern, Nachgreifen am Griff (Finger lockern und schließen sich wieder), langsames Umschauen beim Wachsmund.
- Geänderte Animationen an Ort und Stelle ersetzt mit `orden_anim_ersetzen.py` (nichts gelöscht).

## Nachtrag 5 – Halbgelenke, Armschlauch, Daumen (30.11.)
- Neue Hilfsknochen `ellbogen_l/r` und `handgelenk_l/r` (`orden_helfer.py`): drehen beim Backen halb mit (`helfer_setzen` in `schleimgaenger_clips.py`), die Haut am Gelenk geht in drei Stufen. Hält das Volumen, keine Ellbogen-Delle, kein Verdrillen am Handgelenk.
- `armschlauch` (`orden_gewichte.py`): der ganze Arm unterhalb der Schulter gehört dem Arm (über die Oberfläche gesucht), der Bizeps beult beim Heben nicht mehr ein.
- Daumen von Messbildern abgelesen (`DAUMEN`), sie hängen an der Hand statt am Fingerknochen und knicken nicht mehr falsch.
- Faust: Handflächenseite kommt aus den eingerollten Fingern; die Sichel liegt entlang der Krümmungsachse der Finger.
- Alle sieben Figuren neu aufgebaut (02 → Clips → Gewichte), Meshes und benutzte Clips in Unreal ersetzt.

## Nachtrag 6 – Gewichte, die das Modell lesen (30.11.)
- `Tools/Nachtwesen/orden_waerme.py`: Blenders Bone Heat (Wärme fließt von jedem Knochen durch das Körpervolumen) auf einer wasserdichten Voxel-Ersatzhülle (Tripo-Meshes sind offen und geschichtet), dann per Datenübertragung aufs echte Modell. Ersetzt die Abstands-Gewichte. Ergebnis: Dehnung je Clip meist auf ein Drittel (Pilger-Beten 14 → 3, Wachsmund-Hieb 12,7 → 5,6, Prediger-Gang 8,9 → 3,1), Lücken klein.
- Narbenschwester braucht eine gröbere Hülle (2 cm), das Skript fällt selbst darauf zurück.
- Reihenfolge jetzt: orden_helfer → kobold_clips → kobold_lebend_clips → orden_clips → orden_waerme → orden_clips (Griffe) → 04_export → orden_reimport.

## Nachtrag 7 – echte Fingerglieder (30.11.)
- `orden_finger.py`: die Waffenhand bekommt je Finger drei Glieder (`finger_<k>_<1..3>_<s>`) und den Daumen mit zwei (`daumen_1..2_<s>`), aus dem Modell erkannt (k-means über die Fingerpunkte, Daumen aus den Messbildern). Der alte Fingerknochen bewegt dort keine Haut mehr, er misst nur noch.
- Beim Backen rollt `finger_setzen` jedes Glied um seinen Anteil ein (0,5 / 0,65 / 0,45 der Griffkrümmung), so legen sich die Finger um den Schaft und lassen eine Röhre frei; der Daumen schließt mit.
- Der Griff sitzt im Mittelpunkt des Fingerbogens (Kreis durch die eingerollten Glieder).
- Beichtvater (schwebt): die Beine rechnen bei Bone Heat mit, ihr Anteil geht ans Becken.
- Die feinen hellen Linien in Nahaufnahmen der Kutten sind ausgefranste Stoffkanten des Tripo-Modells, keine Risse (in Blender sauber, aus normaler Entfernung wie vorher).

## Nachtrag 8 – neue Haut statt Tripo-Stückwerk (Wachsmund, 30.11.)
- `Tools/Nachtwesen/orden_huelle.py`: wie in Spielen bei Scans und KI-Modellen üblich, bekommt die Figur eine neue, geschlossene Haut: Voxel-Hülle (5 mm) des Originals, auf 40 000 Dreiecke vereinfacht, neu abgewickelt, Farbe, Normal-Map und Rauheit vom Original gebacken (Cycles). Die Haut ersetzt das Mesh in `03_animationen.blend`, das Original bleibt in `03_original.blend`. Gebackene Texturen in `export/haut/`.
- Ergebnis: keine einzige Lücke mehr (0,0 cm in allen Clips), Arme ohne Beulen, Griff mit Fingergliedern sitzt.
- Unreal: `orden_reimport.py O_Wachsmund texturen` ersetzt Mesh und Texturen und trägt die neue Normal-Map ins Material ein.
- Reihenfolge für weitere Figuren: orden_helfer → orden_finger → kobold_clips → kobold_lebend_clips → orden_clips → orden_huelle → orden_waerme → orden_clips → 04_export → orden_reimport <Name> texturen (+ orden_anim_ersetzen, falls Knochen neu).

## Nachtrag 9 – neue Haut für sechs Figuren (30.11.)
- Pilger, Wachsmund, Prediger, Rauchträger, Siegelwächter, Beichtvater haben jetzt die geschlossene Haut (`orden_huelle.py`): in allen Clips 0,0–0,2 cm Lücke, Dehnung meist 2–4.
- Ellbogen nach Bone Heat schärfer verteilt (`ellbogen_schaerfen` in `orden_waerme.py`): der Unterarm biegt sich beim Beugen nicht mehr mit.
- Narbenschwester noch auf dem Tripo-Mesh: ihr Stoff ist offen und dünner als ein Voxel; mit Wandstärke (`wand=0.004`) entsteht die Form, aber das Backen wird fleckig und Bone Heat scheitert bei feinerem Raster. Braucht eine eigene Lösung.

## Nachtrag 10 – Narbenschwester mit neuer Haut (30.11.)
- Ihr Stoff ist offen und dünner als ein Voxel. Lösung: vor der Voxel-Hülle eine 12 mm dicke Wand (`orden_huelle.py ... wand=0.012`, mehr als zwei Voxel, damit sie sicher geschlossen ist), danach bleibt nur die äußere Haut (der Hohlraum fliegt raus), die Strahlen beim Backen um die halbe Wand länger.
- Bei Bone Heat war durch die Wand Ärmel und Kutte zusammengewachsen: `arm_reichweite` in `orden_waerme.py` lässt die Armknochen ab 20 cm vom Arm auslaufen (34 cm null). Ergebnis: keine Lücke, Dehnung 4–10.
- Alle sieben Orden-Figuren haben jetzt die geschlossene Haut.

## Nachtrag 11 – der Orden kämpft zusammen (30.11.)
Entscheidungen von Boris: Gebet gibt Schutz und Angriff, nicht zu stark, stapelt mit der Zahl der Pilger; Blutopfer stärkt die Narbenschwester selbst; der Beichtvater (Distanz, Schlachtfeldkontrolle) erweckt Gefallene; Märtyrer-Raserei ja.
- **Gebet:** jeder betende Pilger im Umkreis von 6,5 m gibt den Ordenskämpfern eine Stufe: 6 % mehr Schaden und 6 % weniger Schaden genommen, höchstens 4 Stufen. Sichtbar als pulsierende violette Nid-Fäden von den Händen des Pilgers zu jedem Gestärkten.
- **Flucht ins Messer:** ein getroffener Pilger läuft zur nächsten Narbenschwester oder zum Beichtvater und betet dort weiter.
- **Märtyrer:** stirbt ein Pilger durch Spielerhand, geraten die Kämpfer im Umkreis von 8 m 6 s in Raserei (30 % mehr Schaden, „Raserei!“). Geopferte Pilger lösen das nicht aus.
- **Blutopfer (Narbenschwester):** alle 22 s geht sie zum nächsten Pilger und zieht ihm die Sichel über die Kehle: 30 % Leben zurück, der nächste Blutschnitt hat doppelt so viele Geschosse und kostet kein Blut („Blutopfer!“).
- **Absolution (Beichtvater):** ein Bruder, der vor höchstens 45 s gefallen ist, steht wieder auf, ein betender Pilger gibt dafür sein Leben; alle 28 s („Absolution!“, der Gefallene steht mit der Aufsteh-Bewegung auf).
- Werte in `UVaelOrdenData` (Kategorie Orden|Gemeinschaft), Code in `Creatures/VaelOrden.cpp`.
- Test: `VaelOrden alle` plus `VaelOrden pilger 3`; Blutopfer allein: `VaelOrden narb 1`, `VaelOrden pilger 2`.
- Noch offen: Brandmal des Wachsmunds, Aufstellung (Schildwall vorn, Pilger in der Mitte), Predigt-Antrieb, eigene Bewegung fürs Blutopfer (nutzt jetzt den Sichelschnitt).

## Nachtrag 12 – Brandmal und Aufstellung (30.11.)
- **Brandeisen** in der linken Faust des Wachsmunds, Kopf nach unten am Bein getragen (Griff in Blender berechnet wie bei den Waffen, `ZWEITE` in `orden_clips.py`).
- **Brandmal** (eigene Bewegung: das Eisen nach vorn unten auf das kniende Opfer gedrückt): nur gegen einen versiegelten Spieler. Das Siegel gilt jetzt für den ganzen Orden: versiegelt ein Wachsmund oder Siegelwächter jemanden, ist er für alle Wachsmünder in der Nähe so lange versiegelt, wie die Verlangsamung hält. Das Mal = Zustand „Markiert“ (nimmt mehr Schaden von allem), 8 s; stand der Wachsmund im Rauch des Rauchträgers, glüht das Eisen und das Mal hält 14 s („Glühendes Brandmal!“). Wasser (nass) löscht es („Brandmal gelöscht“). Prediger, Narbenschwester und Beichtvater zielen bevorzugt auf Gebrandmarkte.
- **Aufstellung:** der Siegelwächter stellt sich zwischen die Beute und die, die er schützt (Zauberer, Pilger), und tritt erst vor, wenn die Beute näher als 3,8 m kommt. Pilger halten sich in der Mitte ihrer Brüder.
- Getestet: Brandmal glühend gesetzt (Wachsmund im Rauch), Aufstellung im Gruppenbild.
- Noch offen: Predigt-Antrieb des Predigers, Schild hält Geschosse auf, eigene Opferbewegung.

## Nachtrag 13 – Aura, Predigt, Schild, Blutopfer (30.11.)
- **Gebets-Aura statt Linien** (Boris): um die Füße jedes gestärkten Kämpfers kreist ein Ring aus glimmenden Nid-Lichtern; je stärker der Buff, desto größer, heller, schneller und unruhiger wabert er (violett = Gebet, blutrot = Raserei, hell aufflackernd = Predigt).
- **Predigt-Antrieb:** jeder Zauber des Predigers bringt die nächsten Angriffe der Brüder im Umkreis von 8 m um 1,5 s näher.
- **Schild hält Geschosse auf:** der Turmschild des Siegelwächters hat einen Block, in den die Geschosse der Spieler laufen (getestet: alle Funken des Magiers blieben hängen); die eigenen Ordensgeschosse fliegen durch.
- **Blutopfer** mit eigener Bewegung: die linke Hand packt den Pilger, die Sichel fährt quer über die Kehle (Schnitt bei 0,6 s).
