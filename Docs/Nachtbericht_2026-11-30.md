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
