# Tripo-Prioritätenliste (Stand 29. November 2026)

Was in Vael laut Lore-Bibel (Bestiarium, Herbarium, Erze, Leute) und Ingenieur-Bauliste noch **kein Modell** hat. Von oben nach unten abarbeiten, Erledigtes abhaken.

**Rahmen**
- Credits (Stand 07.12. abends): **17.000** auf dem Tripo-Konto, Abo jetzt **12.000 Credits im Monat**. Pro Modell H3.0 = 40, H3.5 = 60 Credits. Zeichnungen (Nano Banana) gehen über das freie Kontingent (zuletzt etwa 11 von 100 verbraucht).
- Weg je Stück: erst 1 Zeichnung → Freigabe → kostenlose Multiview → 3D. Immer nur 1 Bild pro Klick.
- ⬜ offen · 🟨 erst kurz besprechen (Optik oder Wesen noch nicht fest) · ⛔ wartet auf etwas anderes

---

## Priorität 1: Design steht, fehlt im Spiel oder blockiert anderes

### 1a. Orden der Narbe (Gegnerfraktion, alle Regionen)
Entschieden am 25.11. (Lore-Bibel, Reiter „Leute“). Gebaut ist nur der Prediger als Platzhalter-Optik im Code. Optik entschieden am 29.11. (Lore-Bibel, Reiter „Leute“). Alle 7 Einheiten sind in Tripo fertig, noch nicht exportiert. Offen: Waffen und Geräte (Siegelstab, Weihrauchfass, Turmschild), Export und Einbau.

| # | Figur | Rolle | Hinweis | Status |
|---|---|---|---|---|
| O1 | **Prediger der Narbe** (Grundmodell) | Zauberer, Nid-Elemente | Danach 4 Abwandlungen in Blender: Glut-, Flut-, Knochen-, Sturmprediger | ✅ 29.11. Tripo da3ffb14 (Blender: Mundnaht, Nid an Nägeln) |
| O2 | **Pilger** | einfacher Gläubiger, Masse | zerfetzte Kutte; Augenbinde kommt in Blender dazu | ✅ 29.11. Tripo 6cd6875c |
| O3 | **Wachsmund** | Nahkampf ohne Magie | Mund mit Siegelwachs, nackte Arme; Siegelstab fehlt noch | ✅ 29.11. Tripo a6331466 |
| O4 | **Siegelwächter** | jagt den verdorbensten Spieler | Knochenstummel, Eisenplatten, Siegelketten; Turmschild fehlt noch | ✅ 29.11. Tripo 2946f494 |
| O5 | **Rauchträger** | Unterstützer | Weihrauchfass fehlt noch; Blender: Kamm + Blut am Rücken | ✅ 29.11. Tripo 241e6a1c |
| O6 | **Narbenschwester** | Blutmagie | Blender: hängenden Kamm entfernen, Stola abdunkeln | ✅ 29.11. Tripo bd43c2e3 |
| O7 | **Beichtvater** | Elite | Prunkmantel, Kamm bis zur Stirn | ✅ 29.11. Tripo 53a301b0 |
| – | Seherin, Corvin | Bosse | **kein Tripo**, laut Entscheidung MetaHumans | – |

Gerüst: wenn möglich das Menschen-Rig der Magier-Modelle (wie bei den Kobolden je Rolle ein Modell).

**Ordenswaffen und Geräte (29.11., alle in Tripo, H3.0):** Gemeinsamer Stil: geschwärztes Eisen, Klammernähte, Nid-Adern, Schlitzauge als Kristallfassung; jedes Stück hat ein eigenes Merkmal.

| Stück | Figur | Merkmal | Task | Blender/Unreal offen |
|---|---|---|---|---|
| Siegelstab | Wachsmund | Käfigkopf, Nid hält Wachs flüssig | e4bf352e | Leuchten |
| Weihrauchfass | Rauchträger | Nid-Räuchersteine | 8a1d81d5 | Kette beweglich, violetter Rauch |
| Turmschild | Siegelwächter | zugenähtes Eisenauge | 9eb3a9be | Lider öffnen, Drachenauge dahinter |
| Ritualsichel | Narbenschwester | Nid-Schneide, Blutrinne | 4e247a81 | Leuchten |
| Brandeisen | Narbenschwester | Schlitzaugen-Stempel | bae257e4 | Kopf 90° abwinkeln |
| Predigtbuch | Prediger | schwebend, zugenäht | baf6dd49 | Deckel aufklappen, Seiten flattern |
| Siegelkreis-Stab | Beichtvater | Nidkristall in Drachenklauen | bd5e8a7a | Schaft verlängern, Nid-Blitze zum Ring |

### 1b. Eisenschlund: entschiedene Wesen ohne Modell
Gebaut sind Kobolde (6 Typen), Tropfseuche, Schleimgänger, Schürfameise und Ahnenpanzer, Erztochter, Erzmutter.

| # | Wesen | Kern | Status |
|---|---|---|---|
| E1 | **Sternmaul** | Magnetorgan aus 22 Fühlern, Erzschild, dreht die Minikarte; Schwäche Blitz | ⬜ |
| E2 | **Rippennager** | Wurm aus wirbelartigen Ringen, Neunaugen-Maul, blind, bernsteingelbe Säure | ⬜ |
| E3 | **Drachenbrut: Brut** | Grottenolm/Axolotl mit Urdrachin-Blut, Kiemenkamm wie Hörner | ⬜ |
| E4 | **Drachenbrut: Jungdrache** | gleiche Linie, drachenähnlicher | ⬜ (nach E3) |
| E5 | **Drachenbrut: Alte Brut** (Boss-Vorschlag) | | 🟨 Boss bestätigen |
| E6 | **Verwesende Tote** (2–3, T-Pose) | für Maden und Schleim; Gildenarbeiterin, Kobold, ggf. Ordenspilger. Prompt „ausgezehrt, grau“, nicht blutig | 🟨 Fab-Knochen als Stilvorlage zuerst? |

Die Drachenbrut ist zugleich Voraussetzung für den Olm-/Drachenbrut-Satz des Ingenieurs, Sternmaul für Gräber-Satz und Gewehr.

### 1c. Wurzelforst: Rudelführer
| # | Wesen | Kern | Status |
|---|---|---|---|
| W1 | **Rudelführer der Rankenluchse** (Idee „Blütenmähne“) | Leitluchs ~1,4 m Schulter, Bernstein-Blütenmähne, Rindenkörper glüht innen, schießt Ranken | 🟢 in Unreal (07.12.2026): /Game/Vael/Kreaturen/Wurzelforst/Rudelfuehrer, Skelett + 9 Clips (Sturmzinnen-Werkzeuge), noch ohne Verhalten und nicht platziert. Voraussetzung für Lauscher-Satz II |

---

## Priorität 2: Pflanzen (fehlende Modelle laut Herbarium)

Pflanzen brauchen nur ein Modell, die Schattenform ist eine Materialvariante. Sie sind günstig zu bündeln. Erst wenn alle Pflanzen von Aschenmark, Wurzelforst und Sturmzinnen stehen, werden die Kristall-Mischformen des Eisenschlunds ausgewählt.

| # | Pflanze | Region | Seltenheit | Status |
|---|---|---|---|---|
| P1 | **Tränenkelch** (nur Licht) | Aschenmark | selten | 🟢 in Unreal (07.12.2026, /Game/Vael/Requisiten/Aschenmark), noch nicht platziert |
| P2 | **Fleischkelch** (nur Schatten) | Aschenmark | selten | 🟢 in Unreal (07.12.2026, /Game/Vael/Requisiten/Aschenmark), noch nicht platziert |
| P3 | **Aschblase** (Glasblasen voller Rauch) | Aschenmark, wild | – | ✅ im Spiel (13.12.2026) |
| P4 | **Blasenfarn / Faulgasfarn** | Wurzelforst, Moorufer | häufig | ✅ im Spiel (13.12.2026), Arm fehlt noch |
| P5 | **Honigkanne / Schlundkanne** (Kannenpflanze) | Wurzelforst | besonders | ✅ im Spiel (13.12.2026), Arm fehlt noch auch für die Kannenfalle des Ingenieurs |
| P6 | **Schlundweide** (nur Schatten) | Wurzelforst | selten | ✅ im Spiel (13.12.2026), Arm fehlt noch |
| P7 | **Dracheneiblüte / Narbenei** | Wurzelforst, Eihöhle | legendär | ✅ im Spiel (13.12.2026), Arm fehlt noch |
| P8 | **Morgenglut, Glutwunde, Dämmerkelch** (mythische Saat, Aussehen steht) | Aschenmark | mythisch | ⬜ |

**Pilze:** Flüsterkappe und Riesenpilz (Schleierschirm) sind gebaut. Pfeifenmorchel, Aschenstäubling (Glutschlucker) , Adernflechte-Hauptstück („Brustkorb der Schlafenden“), Laternenglocke, Tränenkelch und Fleischkelch in Unreal (07.12.2026, noch nicht platziert; feines Adernflechten-Geflecht folgt in Blender). Aschblase seit 13.12.2026 im Spiel (Scripts/BuildFloromantPflanzen.py), ebenso die Wetterkerze in den Sturmzinnen. Keimpelz bekommt später einen neuen Look, den Boris mit seiner Partnerin festlegt (bis dahin bleibt das alte Modell). Pilze haben keine Licht- oder Schattenform.

---

## Priorität 3: Ingenieur-Modelle (aus der Bauliste)

| # | Stück | Wesen | Status |
|---|---|---|---|
| I1 | **Rankenbogen** (Grundform; Luchs-, Natter-, Peitschenbogen danach per Blender) | Narbenholz, Rankenfaser | ⬜ |
| I2 | **Lauscher-Satz I** | Rankenluchs + Kahlschwinge (Optik steht: Luchshaube, Zahnketten, Blattkleid) | ⬜ |
| I3 | **Moder-Satz** | Kelchreißer + Moderglocke (Optik steht: Pilzmäuler an den Schultern, Beißer am Rücken) | ⬜ |
| I4 | **Kletten-Satz** | Schleieraffe + Distelspinne (Optik steht: Panda-Schwarz-Weiß, Kletten) | ⬜ |
| I5 | **Pfuhl-Satz** | Pfuhlnatter + Peitschenunke | 🟨 Optik nur Vorschlag |
| I6 | **Falter-Satz** Tau/Blut | Tauraupe/Taufalter, Draculaupe/Nosferalter | 🟨 Licht/Schatten-Regel noch Vorschlag |
| I7 | **Lauscher-Satz II** | + Rudelführer | ⛔ W1 |
| I8 | **Prediger-Satz** (Gier) | Ordenstuch, Siegel, Siegelwachs | ⛔ Orden-Optik (1a) |
| I9 | **Erntewacht-Satz** | Sichelpuppe + ? | 🟨 Wesen festlegen |
| I10 | Eisenschlund-Sätze E1–E5 (Erzpanzer, Gräber, Olm/Drachenbrut, Wirt, Kobold-Hort) | | ⛔ erst die Gegner; Kobold-Hort geht schon |

---

## Priorität 4: Bosse und große Wesen (Idee steht, Details offen)

| # | Wesen | Region | Status |
|---|---|---|---|
| B1 | **Moormutter** (riesige Seeschlange, legt Brut im Sumpf) | Wurzelforst | 🟨 |
| B2 | **Quellwächter** (Hybrid aus Luchs, Kröte, Natter um die Nid-Quelle) | Wurzelforst, später jede Quelle | 🟨 |
| B3 | **Beinhauswächter** + Knochenmonster der Gebeinkammer (Rippenspinne, Schädelbrut, Wirbelpeitsche, Knochenlüster) | Eisenschlund | 🟨 nur Vorschläge; Fab-Skelett als Basis |
| B4 | **Elite-Skelette** bekannter Wesen (z. B. Aschenroller, Rankenluchs) per Bildbearbeitung der alten Zeichnungen | Eisenschlund | 🟨 |

---

## Priorität 5: Sturmzinnen (nur, was es schon gibt)

Wie besprochen nur die vorhandenen Ideen, der Rest wird beim Erstellen besprochen.

| # | Wesen / Ding | Kern | Status |
|---|---|---|---|
| S1 | **Doppeluhu** | „Uh…“ an Punkt A, „…hu!“ an B, dazwischen eine Schallklinge; Gegner, den man zuerst hört | 🟨 |
| S2 | **Donnerwiesel** | reitet auf Blitzen, nur bei Gewitter | 🟨 |
| S3 | **Flickchimäre** | Akademie-Experiment mit Köpfen für Feuer, Frost, Blitz | 🟨 |
| S4 | **Kettenkrabbe, Form „Turm“** (Blitzableiter) | gemeinsamer Bauplan aller Kettenkrabben | 🟨 Grundform zuerst |
| S5 | Orden-Figuren aus 1a als Sturmprediger, erfrorene Pilger | Narbenkloster | ⛔ 1a |
| S6 | Erze **Blitzglas** und **Frostspat** | bisher nur Namen | 🟨 Aussehen festlegen |
| – | Pflanzen | noch keine festgelegt | später besprechen |

---

## Priorität 6: Später

- Wurzelforst-Ideen: **Hainwisper** (kleine Baumgeister), **Blüten-Reh** (Beutetier).
- Eisenschlund-Ideen: **Salvenschwein**, **Erzschlinger**, **Klopfer**.
- Kettenkrabben der anderen Regionen: Dornenpeitsche (Aschenmark), Käfig-Ring (Wurzelforst), Bohrer (Eisenschlund), Karkinos (Herz, Boss).
- Erz **Harzstein** (bisher nur Name).
- Das Herz: **Der Gebundene** (Riesenwolf in Erzketten) und die übrige Region, noch nicht entworfen.

---

## Vorschlag für heute Abend

1. Ordenszeichen bestätigen, dann **Prediger (O1)** → Pilger → Wachsmund. Damit hat die Aschenmark endlich ihren Prediger als echtes Modell.
2. **Sternmaul, Rippennager, Drachenbrut (Brut)**: Die Designs stehen, der Eisenschlund braucht Gegner.
3. **Rudelführer** (schaltet Lauscher II frei).
4. Pflanzen P1–P7 als schnelle Runde zwischendurch.

Grob 10–12 Modelle ≈ 400–700 Credits, also weit unter dem Guthaben.
