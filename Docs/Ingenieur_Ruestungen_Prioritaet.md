# Ingenieur-Rüstungen: Prioritätenliste (Vorschlag, 10.12.2026)

Boris 10.12.: „aus den ganzen neuen Wesen Rüstungen bauen, beziehungsweise auch die weiblichen Rüstungen“. Grundlage ist
die Bauliste in `Docs/Ingenieur_Tripo_Bauliste.md`; dort bleibt der Stand jeder Rüstung. Diese Liste sagt nur, **in welcher
Reihenfolge** gebaut wird. Tripo wie immer nur mit Boris' Go, je Modell höchstens 45 Credits.

## Nachtrag 10.12. abends: MetaHuman fällt weg

Boris hat entschieden: keine Gesichts-Nahaufnahmen, alle Figuren kommen von Tripo (Memory „story-ohne-gesichter“).
Der Magier ist schon umgestellt (Tripo Smart Mesh mit Fingern, `vael_mensch_tripo_rig.py`). Der Ingenieur trägt noch
`MH_Ingenieur`, weil das Rüstungssystem daran hängt. **Damit ändert sich Phase 0:**

- Die Rüstungen selbst bleiben, wie sie sind: eigene Tripo-Teile (Kopf, Brust, Arme, Beine, UnterarmL) auf eigenem Skelett,
  die dem Grundkörper über die Knochendrehungen folgen. Nur **was darunter sichtbar bleibt**, ist bisher der MetaHuman
  (Gesicht, Haare, Hände, Hemd, Beine) und wird über `GetMetaHumanBody()` ausgeblendet.
- Neu braucht der Ingenieur dafür einen **Tripo-Grundkörper mit Fingern**, wie der Magier: einfache Arbeitskleidung,
  A-Haltung mit gespreizten Fingern, in Blender zerlegt in Kopf, Rumpf, Arme, Beine, Hände, geschnitten dort, wo Stoff
  überlappt. Die Rüstung blendet dann diese Teile aus statt der MetaHuman-Bereiche.
- Damit entfällt Boris' Schritt im MetaHuman Creator: **die Ingenieurin bekommt ihren Grundkörper ebenfalls von Tripo.**
- Kosten je Grundkörper etwa 140 Credits (Bild 10, Smart Mesh 100, Textur 20, Rig 20), also über der 45er-Grenze: braucht
  Boris' ausdrückliches Go.

### Phase 0 neu

| # | Schritt | Wer | Anmerkung |
|---|---|---|---|
| 0.1 | Referenzbild Ingenieur-Grundkörper (Mann), dann 3D | ich, nach Go | ≈140 Credits; Gesicht wie bisher beim Ingenieur |
| 0.2 | Referenzbild Ingenieurin-Grundkörper, dann 3D | ich, nach Go | ≈140 Credits; ersetzt den MetaHuman-Creator-Schritt |
| 0.3 | Code: Rüstung blendet Teile des Tripo-Grundkörpers aus; Quarz- und Spürbrille auf den Tripo-Kopf | ich | kostet nichts |
| 0.4 | Vier fertige Sätze prüfen (Glutpanzer, Glutkrone, Aschenjäger I/II, Langfinger): sitzen Gesicht und Hände des neuen Körpers? | ich | kostet nichts |
| 0.5 | Glutpanzer Frau als erstes Frauenstück | ich | Modell schon da (`Ruestung_Frau/03_teile`) |

Dasselbe Teile-Prinzip gilt dann für die Roben des Magiers (Entscheidung von Boris und Partnerin steht aus, 11.12.).

Die alte Phase 0 unten ist damit überholt; Phase 1 und 2 bleiben in ihrer Reihenfolge.

## Empfehlung: nicht erst alle Männer, dann alle Frauen

Ab jetzt wird jede **neue** Rüstung gleich **als Paar** gebaut: aus derselben Zeichnung je eine Mehrfachansicht für den Mann
und für die Frau, dann beide in einem Zug durch Zerlegen, Rig und Import. Die vier fertigen Sätze bekommen ihre Frauenform
einmal am Stück nachgereicht.

Warum:
1. **Die Ingenieurin hat noch keinen Körper.** Es gibt `MH_Ingenieur` (Mann) und `MH_Floromantin`, aber keinen Ingenieurin-
   MetaHuman; wer die Ingenieurin wählt, bekommt den einfachen Körper ohne MetaHuman. Ohne diesen Körper kann keine
   Frauenrüstung angepasst werden. Das ist der einzige echte Engpass und kommt deshalb zuerst.
2. **Das Anpassen ist die Arbeit, nicht das Modell.** Jede Rüstung braucht ein eigenes Rig-Profil (Größe, Hals, Hüfte,
   welche Teile welche MetaHuman-Bereiche ersetzen). Baut man Mann und Frau zusammen, wird das Profil einmal verstanden und
   zweimal angewendet. Später nachgeholt muss man sich in jeden Satz neu hineindenken.
3. **Gleicher Stil.** Aus derselben Zeichnung zur selben Zeit sehen beide Fassungen wie ein Satz aus. Nachgereichte
   Frauenmodelle weichen erfahrungsgemäß ab (andere Tripo-Version, andere Textur).
4. **Spielerinnen sehen früh etwas.** Mit „erst alle Männer“ hätte die Ingenieurin über viele Wochen gar keine Rüstung.

Der Preis: Eine neue Rüstung kostet zwei Tripo-Modelle (etwa 90 statt 45 Credits) und braucht etwas länger, bis sie
überhaupt im Spiel ist.

## Phase 0: Ingenieurin als Grundlage (einmalig)

| # | Schritt | Wer | Anmerkung |
|---|---|---|---|
| 0.1 | Ingenieurin-MetaHuman anlegen | **Boris** im MetaHuman Creator | Wie bei der Floromantin; MetaHuman-Klasse für `BaseLook == 1` beim Ingenieur eintragen |
| 0.2 | Frauen-Rig-Profil in den Rig-Skripten | ich | Maße der Ingenieurin statt 169,8 cm Mann; Brust, Taille, Hüfte; Haltung wie bei `UPRIGHT` prüfen |
| 0.3 | **Glutpanzer Frau** als Probestück | ich | Modell ist schon da (17.11., 40 Credits, von Boris abgenommen) und in Teile sortiert (`Ruestung_Frau/03_teile`). Kostet keine Credits; offen nur die ausgefranste Kante oben links am Panzer |

Ist 0.3 im Spiel, steht der Weg für alle weiteren Frauenrüstungen.

## Phase 1: Frauenform der fertigen Sätze

In der Reihenfolge, in der Spieler sie bekommen:

| Prio | Satz | Grund | Tripo |
|---|---|---|---|
| 1 | **Langfinger-Kluft** (A11) | die allererste Rüstung, jede Ingenieurin trägt sie | neues Frauenmodell, Gesicht frei wie beim Mann |
| 2 | **Aschenjäger I** (A3) | erster Kampfsatz der Aschenmark | neues Frauenmodell |
| 3 | Glutpanzer Frau (aus 0.3) | schon gebaut | – |
| 4 | **Aschenjäger II** (A5) | Ausbau von 2, gleiche Teile plus Älteste | Frauenmodell aus der Zeichnung von A5 |
| 5 | **Glutkrone** (A7) | Ausbau des Glutpanzers | Frauenmodell aus der Zeichnung von A7 |

## Phase 2: neue Rüstungen, immer als Paar

Reihenfolge nach dem Weg durch die Welt; zuerst, was Spieler früh tragen, und nur Sätze, deren Wesen schon im Spiel sind.

| Prio | Satz | Wesen | Stand der Idee |
|---|---|---|---|
| 1 | **Prediger-Satz** (A10) | Prediger der Narbe | erster Schattensatz (Gier), schon in der Aschenmark; Orden-Optik noch ausarbeiten |
| 2 | **Lauscher-Satz I** (W12) | Rankenluchs + Kahlschwinge | entschieden 25.11.; erster Wurzelforst-Satz |
| 3 | **Kletten-Satz** (W17) | Schleieraffe + Distelspinne | Idee angenommen; beide Wesen fertig |
| 4 | **Pfuhl-Satz** (W14) | Pfuhlnatter + Peitschenunke | Idee angenommen, Optik offen |
| 5 | **Moder-Satz** (W16) | Kelchreißer + Moderglocke | Völlerei (Essen), Idee angenommen |
| 6 | **Lauscher-Satz II** (W13) | + Rudelführer | Rudelführer ist gebaut (`AVaelRudelfuehrer`), also frei |
| 7 | **Falter-Satz** (W15) | Tauraupe/Taufalter, Draculaupe/Blutfalter | Licht und Schatten als zwei Fassungen; Völlerei (Trinken) |
| 8 | **Kettenkrabben-Satz** (neu, Küste) | Kettenkrabbe (+ ein Küstenwesen) | Vorschlag unten |
| 9 | **Erntewacht-Satz** (A6) | Sichelpuppe + 1–2 Wesen | Wesen noch festlegen |
| 10 | **Sturmzinnen-Sätze** (neu) | Gewitter- und Eis-Familie | erst wenn die Wesen im Spiel sind, Vorschlag unten |
| 11 | **Eisenschlund E1–E5** | Ameisen, Erzmutter, Sternmaul, Drachenbrut, Maden, Kobolde | Ideen angenommen 25.11.; Kobold-Hort ist Boris' Favorit und könnte vorgezogen werden |

### Vorschlag: Kettenkrabben-Satz („Gliederpanzer“)

- **Optik:** schwere, überlappende Platten aus dem dunklen Krabbenpanzer mit Seepocken und Kalkkruste, die wie die Krabben
  selbst ineinander greifen; die türkisen Mulden als Gelenkpunkte an Schultern, Ellbogen und Knien. Eine große Schere
  als Schulterstück auf der Schildseite.
- **Wirkung (Idee):** Bei schweren Treffern hakt der Panzer die Platten zu einem Schildwall vor dem Ingenieur zusammen,
  wie die Krabben selbst. Im Koop haken sich zwei Träger zu einer Kette, die zieht und schützt.
- Passt zur Waffe **Dornenglied** aus der Bauliste (Kette als Dornenpeitsche).

### Vorschlag: Sturmzinnen

- **Gewitter-Satz:** Donnerwiesel + Grollhetzer (Blitzgabeln als Hörner, dunkle Wolkenwolle als Kragen).
- **Raureif-Satz:** Grabhirsch + ein Wesen der Eisfamilie (Reifpelz, Eiszapfen-Nadeln).
- Beide erst, wenn die Wesen exportiert und im Spiel sind; je Familie ein Satz, damit Eis und Gewitter getrennt bleiben.

## Arbeitsweg je Rüstung (Paar)

1. Zeichnung (Nano Banana, frei) bis Boris zufrieden ist.
2. Mehrfachansicht Mann und Frau aus derselben Zeichnung (frei).
3. Boris gibt das Go, dann 2 Tripo-Modelle (je bis 45 Credits).
4. Zerlegen in Kopf, Brust, Arme, Beine (und Schild), Rig-Profil Mann und Frau, Import.
5. Im Spiel: Vorder- und Rückansicht, Bewegung, kein Rucksack (siehe Regel), Rezepte und Wirkung.
6. Stand in `Docs/Ingenieur_Tripo_Bauliste.md` eintragen.

## Nachtrag 11.12.: Grundkörper aus Tripo sind da

- Ingenieur (kräftiger Handwerker, Anfang 40) und Ingenieurin (kräftige Handwerkerin, Anfang 30): Leinenhemd, Arbeitshose, Gürtel, Hosenträger, Stiefel.
- Tripo: Bilder `d8aebbba` (Mann) und `b126aca2` (Frau); Smart Mesh P2.0 + Textur + Humanoid-Rig (Mixamo, 65 Knochen mit Fingern). Projekte `e307e3a4` (Mann) und `5c96833f` (Frau). Insgesamt 300 Credits (10645 → 10345).
- Quellen: `C:\Projekte\Vael_Quellen\Ingenieur\Grundkoerper\{Mann,Frau}` (mensch.json, 02_tripo, 03_blender, 04_export, 05_pruefung, 06_spiel).
- In Unreal: `/Game/Vael/Characters/Menschen/IngenieurMann` und `IngenieurFrau` (SK_*_Koerper / SK_*_Kopf auf SK_Mannequin). Finger beugen sich (Blender-Prüfung). Im Spiel mit `-VaelLook=IngenieurMann` bzw. `IngenieurFrau` sauber gesehen.
- Noch offen aus Phase 0: im Code statt MetaHuman benutzen (Klasse Ingenieur), Rüstungsteile verdecken Teile des Tripo-Körpers, Brillen auf den Tripo-Kopf. Beide sind gleich groß skaliert (1,82 m, gleiches Skelett).

## Nachtrag 11.12.: Ingenieur spielt auf seinem Tripo-Körper

- Code: Klasse Ingenieur nimmt `EngineerBodyMeshes/EngineerHeadMeshes` (IngenieurMann/-Frau) statt des MetaHumans. Rüstungskörper (Glutpanzer, Glutkrone, Aschenjäger I/II, Langfinger) folgen dem Grundkörper; `UVaelEngineerComponent::UpdateBaseCovered` versteckt darunter Beine/Arme (Knochen) und unter dem Helm den Kopf. Die Quarzbrille sitzt auf dem Tripo-Kopf (`TripoEyePoint`).
- Fehler behoben: beim Körperwechsel blieben die eingefärbten Materialien des alten Körpers hängen (Magierrobe fleckig auf dem Ingenieur).
- Cheat: `VaelIngenieur tragen <Satz>[2]`, z. B. `tragen Schwarzglut`, `tragen Aschenjaeger2`.
- Im Spiel geprüft: Mann/Frau bloß, Glutpanzer, Glutkrone, Aschenjäger, Langfinger, Quarzbrille, Wechsel zurück zum Magier.
- Boris 11.12.: Sätze werden nur ganz angelegt und ersetzen dann den ganzen Grundkörper (er animiert unsichtbar weiter); sichtbar bleibt nur, was die Rüstung frei lässt (Langfinger: Gesicht, kein Kopfteil). Damit ist auch das Hemd in den Brustöffnungen weg.
- Offen: Zopf der Ingenieurin bleibt weg (Boris 11.12.: so lassen). MetaHuman-Inhalte (`MH_*`) können jetzt gelöscht werden – nur nach Rückfrage.
