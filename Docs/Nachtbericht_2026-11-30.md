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
- **Erledigt:** Brandeisen-Kopf 90° als Stempel; Siegelkreis-Stab länger; Turmschild-Lider als eigene Teile mit Auge dahinter (öffnen sich beim Versiegeln); Predigtbuch-Deckel klappt auf; fliederfarbene Stoffe (Narbenschwester, Beichtvater, Siegelwächter, Prediger) abgedunkelt; Pilger-Augenbinde; Nid-Schmutz an den Fingerspitzen des Predigers; Rauchwolke dunkel statt pink.
- **Offen:** Kamm der Narbenschwester hängt noch frei über der Kapuze; Kamm und Blut am Rücken des Rauchträgers. Beides braucht ein neues Mesh und damit einen Neuimport der fertigen Figur (die alten Assets müssten dafür gelöscht werden – frage ich vorher).
- **Offen:** Der Gang ist noch der gebückte Schlurfschritt der Untoten; ein aufrechter, feierlicher Schritt für den Orden fehlt.
- **Offen:** Runen auf der Stola beim Zaubern, Nid-Blitze am Siegelkreis-Stab, echtes Leuchten der Kristalle (Material), violetter Rauch aus dem Weihrauchfass.
- **Offen:** Die Figuren stehen noch nirgends in der Welt (nur per Cheat).

## Technik
- Rig: `Tools/Nachtwesen` (Kobold-Pipeline), Namen `O_<Rang>`, Quellen `Vael_Quellen/Orden/<Rang>`. Neu: GLB-Import, rechter Arm einzeln (`<gelenk>_r`), `armnaehe` (Mantel bleibt am Körper), `schwebt` (Beine ohne Gewicht).
- Waffen: `orden_waffen.py` (Blender) und `orden_waffen_import.py` → `/Game/Vael/Requisiten/Orden`. Rechte Hand +90° Roll, linke Hand −90° (gespiegelter Knochen).
- Texturen: `orden_texturen.py` + `orden_texturen_import.py`.
- Code: `Creatures/VaelOrden.*` (AVaelOrdensmann, UVaelOrden*Data, AVaelSiegelkreis), `FindTarget` ist jetzt virtuell.
- Bilder: `Docs/Bilder/Orden_Spieltest_1.png`, `Orden_Waffen_Spieltest.png`, `Orden_Pilger_Augenbinde.png`.
