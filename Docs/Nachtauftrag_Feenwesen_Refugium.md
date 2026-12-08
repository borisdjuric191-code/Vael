# Nachtauftrag: Feenwesen und Refugium am Urbaum

Bitte heute Nacht selbstständig abarbeiten, in dieser Reihenfolge. Lokal committen ist erlaubt, nach jedem fertigen Punkt einzeln. Pushen ist nicht erlaubt. Die üblichen Ausnahmen bleiben draußen: M_Vael_Schein, die beiden MI_WB_Fels-Materialien und der Ordner Testtier.

**Tripo heute Nacht nur lesen und herunterladen, keine neuen Generierungen.** Wenn ein Modell fehlt oder misslungen ist, notieren und bis morgen warten.

---

## Punkt 0: Bestand prüfen
- In Tripo nachsehen, ob alle 8 Feenwesen fertig sind. Das letzte Modell wurde vermutlich gerade noch gebaut.
- Prüfen, ob alle 8 heruntergeladen sind; was fehlt, herunterladen.
- Je Fee festhalten: Task-ID, Originalbild (Konzeptzeichnung) und 3D-Modell.
- Ergebnis als kurze Tabelle in die Übergabe-Notiz.

| # | Name | Größe | Aussehen | Aufgabe im Hain |
|---|---|---|---|---|
| 1 | Kleeling | 15–20 cm | Körper aus Kleeblättern, vierblättrige Klee-Flügel, grüne Punktaugen | kleine Glücksfeen im Schwarm, passen zu „feengeküsst“ beim Ernten |
| 2 | Laternenfee | 25 cm | rauchgrau bis violett, zerschlissene Mottenflügel, kleine Laterne | leuchtet Wege im dunklen Hain aus, zeigt die Wurzelpfade |
| 3 | Rosenmantis | 30 cm | rosa, lange dünne Glieder wie eine Gottesanbeterin, Fangarme aus Blütenblättern | Wächterin, kämpft im Feenzorn-Schwarm mit |
| 4 | Welkblatt | 40 cm | Gesicht und Haut aus durchscheinendem Herbstlaub, braune Blattflügel | versteckt sich als fallendes Blatt, hilft im Refugium beim Ernten |
| 5 | Fühlermotte | 50 cm | weißes Gesicht unter schwarz-weißer Falterhaube, lange Fühler, Pelzkragen | Nachtbotin, meldet sich, wenn etwas blüht |
| 6 | Pfauenauge | 70 cm | blassrosa Haut mit Sommersprossen, Spitzohren, Pony, irisierende Flügel mit Augenflecken | klappt die Augenflecken auf und schreckt Gegner ab |
| 7 | Schleierfee | 90 cm | opal-minzfarbene Haut, lange weiße Haare unter Schleier, keine Flügel, schwebt | pflegt und gießt die Beete, leuchtet beim Lichtweg |
| 8 | Hainälteste | 1,2 m | langer knochenweißer Kopf mit Rankenhörnern, lange Libellenflügel mit Blattadern | Hüterin des Hains ab Akt II, selten zu sehen |

## Punkt 1: Lore-Bibel, neuer Reiter „Feenwesen“
- In der Lore-Bibel einen neuen Reiter **Feenwesen** anlegen.
- Je Fee ein Eintrag mit:
  - dem **Originalbild aus Tripo** (Konzeptzeichnung),
  - Name, Größe, Aussehen und Aufgabe im Hain (aus der Tabelle oben),
  - kurz, wo man sie im Spiel trifft.
- Eine kurze Einleitung zum Reiter: Jede Fee hat bewusst eine eigene Form und einen eigenen Farbton, damit man sie in der Schrägansicht von oben auseinanderhält.
- Bestehende Bestiarium-Einträge zu Feen (zum Beispiel Ragwurzfee) auf den neuen Reiter verweisen lassen, nichts löschen.

## Punkt 2: Feenwesen ins Spiel einbauen, am Urbaum im Hain
- Alle 8 Modelle über die Kreaturenfabrik in Unreal bringen, mit matten Materialien und im Stil der übrigen Wurzelforst-Wesen.
- Die kleinen Feen (1–3) ohne Skelett bauen, wie die Ragwurzfee: Das Material bewegt Flügel und Beine. Sie bekommen ein kräftiges Leuchten oder eine kräftige Farbe, damit man sie von oben erkennt. Kleelinge fliegen im Schwarm.
- Die größeren Feen (4–8) bekommen ein einfaches Rig mit Schweben, Flügelschlag und einer Geste passend zu ihrer Aufgabe:
  - Pfauenauge klappt die Augenflecken auf,
  - Laternenfee schwenkt die Laterne,
  - Schleierfee gießt.
- Alle am Urbaum verteilen: im Hain, an den Stegen und Baumhäuschen aus Punkt 3, mit ruhigem Verhalten (umherschweben, sitzen, zum Spieler schauen).
- Die Hainälteste nur einmal platzieren, an einem besonderen Ort. Freischaltung ab Akt II vorbereiten, ohne sie fest zu verriegeln.
- Cheat zum Testen, zum Beispiel `VaelSpawn kleeling` usw.
- Im Spiel testen und Bilder machen: Schrägansicht von oben und je Fee eine Nahaufnahme.

## Punkt 3: Refugium am Urbaum ausarbeiten
- Der Urbaum im Wurzelforst ist das Refugium dieser Region (siehe Lore-Bibel, Reiter „Refugium“: Glutkammer, darüber Urbaum, darüber Wolkengarten).
- Form: **viele kleine Baumhäuschen am Urbaum, verbunden mit Stegen**, auf mehreren Höhen den Stamm hinauf.
- Inspiration: die Pinterest-Pinnwand von Boris und seinem Team. **Link: ____________** (bitte vor dem Absenden einfügen). Daraus zuerst ein paar Stilregeln ableiten und in die Übergabe-Notiz schreiben (Holz, Dächer, Laternen, Geländer, Pflanzenbewuchs, Licht), dann bauen.
- Aufbau wie bei der Glutkammer:
  - erst eine Graubox per Skript,
  - dann die Systeme (Beete, Stationen, Rastplatz, Waage-Tafel),
  - dann Gestaltung mit Megascans, Fab und Blender-Wurzeln.
- Die Iso-Kamera braucht offene Häuschen ohne störende Decken; Innenräume mit Licht erzählen.
- Beete für den Hain einplanen. Die Stufen der Geschichte (Keim, Spross, Schwur, Blüte, Erwachen) mit gesperrten Bereichen vorbereiten.

## Punkt 4: Das Refugium muss wirklich begehbar sein
- Die Häuschen und Stege sind **echte begehbare Orte**, nicht nur Kulisse:
  - Kollision auf allen Stegen,
  - Treppen, Leitern oder Rampen zwischen den Ebenen,
  - Türen und Innenräume, die man betreten kann,
  - kein Hängenbleiben, kein Herunterfallen durch Lücken.
- Mit einer Spielfigur ablaufen, also jeden Steg und jedes Häuschen per automatischem Testlauf oder Smoke-Test, und Bilder davon machen.
- Erreichbar wie in der Aschenmark: über **Albruns Wurzelpfade**.
  - Freischaltung wie bei der Glutkammer: Albrun öffnet den Pfad.
  - Ladebildschirm als Wurzeltunnel.
  - Rückweg in die Region.
  - Freischaltung und Reise müssen im Spiel funktionieren, mit Cheat zum schnellen Testen.
- Laut Lore hat jede Region ihr eigenes Refugium. Das Hain-Refugium soll sich wie die anderen anfühlen, mit eigener Note.

## Zum Schluss
- Lokal committen, je Punkt ein eigener Commit.
- Gedächtnis aktualisieren mit einer neuen Übergabe-Notiz für morgen: was fertig ist, was offen ist, was Boris entscheiden muss.
- Bilder aus dem Spiel bereitlegen: alle Feen, das Refugium von oben und von nah, und ein Ablauf vom Betreten über den Wurzelpfad.
- Was nicht klappt oder eine Entscheidung braucht, nicht raten. Aufschreiben und mit dem nächsten Punkt weitermachen.

---

## Stand am Morgen (08.12.2026)

| Punkt | Stand | Commit |
|---|---|---|
| 0 | Bestand geprüft, alle 8 Modelle da | 8b3c8ed31 |
| 1 | Reiter „Feenwesen“ steht; Bilder ließen sich mit diesem Konto nicht hochladen, darum ist die Bildtafel „Feenwesen des Hains“ verlinkt | 0b945e2d3 |
| 2 | Alle 8 Feen am Urbaum: Schwärme bzw. Scharen für 1–3, Gesten für 4–8 (über das Material, ohne Skelett) | 4739613f5 |
| 3 | Refugium L_Urbaum: 4 Ebenen, 7 Hütten, Stilregeln in `Docs/Refugium_Urbaum_Stilregeln.md` | c83558913 |
| 4 | Wurzelpfad hin und zurück mit Tunnelbild, Rundgang ohne Hängenbleiben | 0bc07e26c, 0f4b8943a, d610d0647 |

**Offen:**
- Im Refugium fehlen noch: Beete, Stationen, Waage-Tafel und die gesperrten Bereiche für die Geschichtsstufen.
- Hängebrücken.
- Eigene Hüttenmodelle.
- Gesten, die der Auftrag nannte, aber nicht gebaut sind: Laterne schwenken, Gießen.
- `VaelSpawn` für Feen.
- Nahaufnahmen je Fee.

**Zu entscheiden:**
- Reicht die Geste über das Material oder sollen echte Rigs her?
- Reicht das Wecken durch Berührung oder soll eine Albrun-Szene den Pfad freischalten?
- Die Bilder für die Lore-Bibel vom Besitzerkonto aus einfügen.
- Tunnelbild nachbessern?

**Bilder:** `Docs/Bilder/Refugium/`

**Nachtrag (08.12., nach der Prüfung):**
- Die Gesten der Feen 4–8 sind jetzt alle im Spiel belegt, je Fee mit vier Bildern im Abstand von 0,8 s in `Docs/Bilder/Feen/Gesten_4bis8.png`:
  - Welkblatt faltet die Blattflügel,
  - Fühlermotte zittert und klappt,
  - Pfauenauge reißt die Augenflecken auf,
  - Schleierfee lässt den Schleier leuchten,
  - Hainälteste spreizt die Flügel; sie erscheint erst nach `VaelRefugium 2 Urbaum`.
- Hinweis: `-VaelRefugiumStufe` wirkt nur in Leveln mit einem Gelege-Actor. Im Refugium am Urbaum `VaelRefugium 2 Urbaum` verwenden.
- Lore-Bibel-Bilder: ein zweiter Upload-Versuch scheiterte wieder. Die Lore-Bibel gehört zu einer anderen Organisation („outside_organization“); dieses Konto kann darin lesen und Text bearbeiten, aber keine Bilder speichern. Die Bilder müssen vom Konto der Besitzerin oder des Besitzers eingefügt werden. Sie liegen bereit in `OneDrive/Desktop/Vael/Feenbilder/Fee_*.jpg` und in `Vael_Quellen/<Name>/01_konzept/`.
- **Laterne schwenken und Gießen sind jetzt gebaut:**
  - Die Laternenfee wiegt sich mit der Laterne hin und her, ab und zu weit ausholend; das Licht schwingt mit (`LanternSwing`).
  - Die Schleierfee lässt beim Vorbeugen einen Strahl leuchtender Tropfen auf das Beet vor sich fallen (`DropMaterial`).
  - Beides gilt im Refugium und in der offenen Welt.
  - Bilder: `Docs/Bilder/Feen/Laternenfee_Schwenken.png`, `Docs/Bilder/Feen/Schleierfee_Giessen.png`.
