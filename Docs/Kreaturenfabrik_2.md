# Kreaturenfabrik 2 – ein Weg für alle Modelle (Plan, 11.12.2026)

Ziel (Boris, 11.12.): Jedes Tripo-Modell geht durch dieselbe Fabrik.

- Die Fabrik erkennt, was es ist: Mensch, Rüstung, Kreatur und deren Körperbau, oder Requisite.
- Am Ende steht ein spielfertiges, sauber bewegtes Modell.
- Neue Wesen und Rüstungen laufen genauso durch.
- Kleine Lebenszeichen lassen sich später ohne neuen Import ergänzen: Atmen, Fingerzucken, Ohrenspiel.

Grundlage ist die Messung in `Docs/Tripo_zu_Animation.md`: Risse kommen von den Gewichten loser Teile, nicht von der Topologie.

## Neu eingebaut (11.12.2026, alles kostenlos)

| Werkzeug | Wo | Wofür |
| --- | --- | --- |
| KawaiiPhysics 1.22 (MIT) | `Plugins/KawaiiPhysics`, aus dem Quelltext gebaut | Schwingteile: Mäntel, Federn, Schweife, Ohren, Riemen; mit Körperkapseln |
| Motion Warping | Unreal-Plugin an | Attacken ziehen zum Ziel (Sprung, Stoß, Biss) |
| Pose Search + Chooser + Blend Stack | Unreal-Plugins an | Motion Matching: weiches Laufen, Stoppen, Drehen |
| Animation Warping + Locomotion Library | Unreal-Plugins an | Füße rutschen nicht, Schrittweite und Drehung passen sich an |
| Robust Weight Transfer (GPL, nur Werkzeug) | `C:/Users/boris/Tools/blender_addons/robust_weight_transfer`, Bibliotheken in `C:/Users/boris/Tools/blender_deps` (scipy, libigl, robust-laplacian; 208 MB) | Gewichte sauber vom Körper bzw. der Vorlage aufs Modell übertragen |

**Noch nicht da:** Epics „Game Animation Sample“ (kostenlos, mehrere GB) gibt es nur über den Epic Games Launcher / Fab mit Boris' Anmeldung.

- Es liefert Hunderte Menschenbewegungen für Motion Matching auf dem Mannequin-Skelett unserer Menschen.
- Platz: Laufwerk C hat noch 40 GB frei. Das reicht, aber knapp.

## Stationen

| Nr. | Station | Was passiert | Werkzeug |
| --- | --- | --- | --- |
| 0 | Steckbrief | Lore, Name, Größe, Körperbau, gewünschte Bewegungen und Lebenszeichen | kreatur.json / mensch.json / ruestung.json / requisite.json |
| 1 | Tripo | Bild → 3D (nur mit Boris' Go) | Tripo |
| 2 | **Erkennen** | Art und Körperbau aus Steckbrief, Ordner oder Form (Füße am Boden, Maße, lose Teile) | `vael_fabrik_erkennen.py`, `vael_fabrik_bestand.py` |
| 3 | Aufbereiten | Bericht; Krümel weg; Dreiecksbudget je Art. Geschlossene Körper (Menschen, glatte Tiere) wahlweise Tripo-Retopologie. Rüstung und Federn bleiben dezimierte Dreiecke | Blender |
| 4 | Skelett | Vorlage je Körperbau, siehe unten | Blender |
| 5 | Gewichte | Übertragung von der Vorlage bzw. dem Grundkörper (Robust Weight Transfer), maßvoll glätten, **lose Teile starr**, höchstens 4 Einflüsse | Blender + Robust Weight Transfer |
| 6 | Schwingteile | Stoffbahnen bekommen einen eigenen Material-Slot (Chaos Cloth). Federn, Schweife, Ohren und Riemen bekommen Knochenketten (KawaiiPhysics) | Blender + Unreal |
| 7 | Dehnungstest | Testposen je Körperbau; über 0,1 % gerissene Kanten = Halt mit Ortsangabe | `vael_dehnungstest.py` (wird verallgemeinert) |
| 8 | Import | Skelettnetz, Physik-Asset mit Kapseln, Material | Unreal-Python |
| 9 | Bewegung | Menschen: Mannequin-Animationen + Motion Matching + Motion Warping. Kreaturen: prozedurale Beine (UVaelLegIKComponent) + Grundbewegungen je Körperbau | Unreal C++ |
| 10 | Lebenszeichen | Schicht über jeder Bewegung, aus dem Steckbrief, ohne neuen Import (siehe unten) | Unreal C++ |

## Arten und Körperbau

| Art | Skelett | Bewegung |
| --- | --- | --- |
| Mensch | UE5-Mannequin (wie Grundkörper und Magier) | Animationen, Motion Matching |
| Rüstung | Skelett des Grundkörpers, Leader Pose | folgt dem Körper exakt |
| Zweibeiner (Affe, Schrat) | Mannequin oder eigene Vorlage | Animationen umgelenkt (IK Retargeter) + IK |
| Vierbeiner | Vorlage Vierbeiner (neu, bisher nur Steckbriefe) | prozedurale Beine + Rumpfwippen |
| Vielbeiner, Spinne | bestehende Vorlagen | prozedurale Beine (UVaelLegIKComponent) |
| Flügler, Falter | bestehende Vorlagen | Flügelschlag-Zyklus + Gleiten |
| Schlange/Raupe | Kette | Wellenbewegung |
| Starr | ein Knochen + Ketten | Schweben, Rollen |
| Requisite | kein Skelett | Wind für Pflanzen über das Material |

## Lebenszeichen (nachträglich, ohne Neuimport)

Ein Block `"leben"` im Steckbrief, z. B. beim Aschenjäger:

```json
"leben": { "atmen": 0.6, "fingerzucken": 0.3, "kopf_wenden": 0.2, "schwingen": "mantel" }
```

- Eine C++-Schicht im AnimInstance legt diese Bewegungen über jede Animation.
- **Atmen:** Brust und Schultern heben sich im Takt, schneller nach Anstrengung.
- **Fingerzucken:** zufällige kleine Krümmungen der Fingerglieder.
- **Kopf wenden:** kurze Blicke.
- **Ohren, Fühler:** zucken.
- Weil das nur Knochendrehungen sind, braucht es keinen neuen Import, nur die Zahl im Steckbrief.

## Reihenfolge

1. Erkennen über den ganzen Bestand (läuft) → `Docs/Fabrik_Bestand.md`.
2. Aschenjäger II als erster Durchlauf mit Station 3–8: Rüstung, Leader Pose, Inseln starr, KawaiiPhysics für den Mantel.
3. Lebenszeichen-Schicht in C++ (Atmen, Finger), am Aschenjäger testen.
4. Die übrigen Rüstungen, dann die Kreaturen nach Körperbau, zuerst die Familien mit den meisten Wesen.

## Nachtlauf 11./12.12.2026: Gewichte aller Kreaturen mit fertigen Clips

`Tools/Kreaturenfabrik/blender/vael_kreatur_gewichte.py` lief über jede Kreatur mit `arbeit/03_animationen.blend` (ohne Humanoide: Kobolde, Orden, Kontorälteste folgen dem Smart-Mesh-Weg). Gespeichert wird nur, wenn die mittlere Dehnung sinkt; das Original liegt daneben als `03_animationen_vor_fabrik.blend`. Danach Export (`Tools/Nachtwesen/bau.py exportieren`) und `Tools/Kreaturenfabrik/unreal/kreatur_mesh_ersetzen.py` am selben Pfad (Skelett, Clips, Physik, Materialien bleiben).

| Kreatur | vorher % | nachher % | schlimmster Clip vorher → nachher |
| --- | --- | --- | --- |
| Bannkatze | 1.99 | 0.81 | 2.99 → 1.39 |
| Donnerbock | 1.61 | 0.81 | 2.75 → 1.88 |
| Donnerwiesel | 1.42 | 1.22 | 3.61 → 3.45 |
| Dornmoloch | 0.77 | 0.21 | 1.61 → 0.48 |
| Dreirachen | 1.10 | 0.65 | 1.73 → 1.16 |
| Grabhirsch | 2.54 | 1.06 | 4.70 → 2.30 |
| Grollhetzer | 1.61 | 1.36 | 3.88 → 3.49 |
| Grottenulm Baby | 0.48 | 0.12 | 0.70 → 0.26 |
| Grottenulm Jugend | 0.72 | 0.18 | 1.07 → 0.30 |
| Grottenulm Licht | 0.87 | 0.46 | 2.03 → 0.84 |
| Grottenulm Schatten | 0.82 | 0.29 | 1.36 → 0.46 |
| Kahlschwinge | 3.70 | 3.29 | 6.86 → 7.45 (ein Clip schlechter) |
| Lawinenschrat | 1.96 | 0.79 | 3.36 → 1.41 |
| Malachitstier | 0.84 | 0.51 | 1.44 → 0.88 |
| Mnemoth | 1.27 | 0.53 | 2.37 → 1.03 |
| Moderglocke | 1.20 | (1.39, nicht gespeichert) | – |
| Peitschenunke | 1.03 | 0.88 | 2.42 → 2.29 |
| Scherbenuhu | 2.29 | 1.88 | 3.55 → 2.61 |
| Schleiermahr | 1.16 | 0.75 | 2.01 → 1.24 |
| Schleimgänger | 0.04 | 0.00 | 0.06 → 0.00 |
| Schnappwurz | 0.63 | 0.52 | 0.93 → 0.99 |
| Sturmhulda | 1.39 | 0.54 | 2.63 → 1.31 |
| Zunderfuchs | 0.71 | 0.38 | 1.29 → 0.93 |

Rankenluchs Groß und Rudelführer liefen schon am 11.12. Die Kahlschwinge bleibt die schwächste (Flügelhaut).

### Fabrik-1-Kreaturen ohne Clips (12.12.2026, Nacht)

Sie bekamen in einer Kopie (`03_blender/<Name>_fabrik2.blend`, Original unverändert) einen Probe-Clip, in dem jeder Knochen um bis zu 18° schwingt; daran misst und überarbeitet `vael_kreatur_gewichte.py`. Gespeichert nur bei Besserung; Export ohne Clip in Ruhehaltung, in Unreal am selben Pfad ersetzt.

| Kreatur | vorher | nachher | |
|---|---|---|---|
| Distelspinne | 1,87 % | 0,83 % | ersetzt |
| Kettenkrabbe | 5,50 % | 3,74 % | ersetzt |
| Schürfameise | 2,28 % | 1,31 % | ersetzt |
| Draculaupe | 1,84 % | 1,39 % | ersetzt |
| Erztochter | 2,62 % | 2,36 % | ersetzt |
| Schleieraffe | 0,32 % | 0,12 % | ersetzt |
| Distelsämling | 0,61 % | 0,53 % | ersetzt |
| Harpyien-Älteste | 0,33 % | 0,26 % | ersetzt |
| Aschenroller | 3,22 % | 3,20 % | nur Kopie, kaum Gewinn |
| Aschharpyie, Erzmutter, Glutkönigin, Glutkriecher, Nosferalter, Sichelpuppe, Spannhornkäfer, Taufalter, Tauraupe | | | schlechter, unverändert |

## Familie „Fee“: die sechs Schatzfeen (15.12.2026)

Neue Körperfamilie in `vael_kreatur_aufbereiten.py`: aufrecht, Arme hängend, ein Flügelpaar hinter dem Rücken, Blick nach −Y.
15 Knochen: root, body, head, je Seite `arm_*`, `leg_*` und `wing_*` mit `_upper` und `_lower`.

- **Skelett** (`passe_fee_an`): sucht Hals (schmalste Stelle), Hände (äußerste Punkte vorne neben der Hüfte), Füße (ohne Schwanz) und die Flügel (Band durch die Flügelspitzen wie `vael_feen_takt.py`).
  - Haltungen, die die Suche nicht versteht, stehen im Steckbrief unter `fee_punkte`: je Kette drei Punkte `[x, z]` in Metern aus der Vorderansicht, dazu `hals_z`.
  - Betroffen sind Elster (auf einem Bein, Münze erhoben), Würger und Laube (Federn hängen bis neben die Hände).
- **Gewichte** (`fee_gewichtung`) teilen nach Lage im Raum:
  - Flügel: hinter dem Rücken oder weiter außen, als Arme und Beine reichen.
  - Körper: über der Flügeloberkante (Rucksack, Waffen), zwischen den Beinen oder weit hinten (Schwanz).
  - Arme und Beine: was eng an ihnen liegt.
  - Danach werden Flächen getrennt, wo Tripo hängende Federn tief unter dem Flügelansatz mit Körper oder Schwanz verschweißt hat.
- **Messung:** `vael_fee_probe.py probe` legt die Clips „Flattern“ (Flügel ±35°) und „Gehen“ an. Dann folgt `vael_kreatur_gewichte.py … 8 0.5 "" nah=1`. Danach exportiert `vael_fee_probe.py export` in Ruhehaltung.
  - Mit `nah=2` blieben die Brücken zwischen Arm und Flügelfedern stehen.
- Die Netze bleiben bei rund 100.000 Dreiecken (`budget_dreiecke` 120000). Reduzieren ohne neu gebackene Normal-Map gibt Flecken im Gesicht.
- Region `Schatzfeen` → `/Game/Vael/Kreaturen/Schatzfeen/<Name>`. Größen aus der Lore-Bibel: Elster 1,2 m, Häher 1,1 m, Hummel 1 m, Köcher 1,3 m, Würger 1,4 m, Laube 1,3 m.

| Fee | Flattern vorher → nachher | Gehen vorher → nachher | Anmerkung |
|---|---|---|---|
| Hummelfee | 0,46 → 0,41 % | 2,72 → 0,94 % | eigener Kopf aufgesetzt, Spielversion 110k |
| Elsterfee | 2,15 → 1,53 % | 3,80 → 1,25 % | Punkte von Hand; zwei Federspitzen bleiben beim Flattern stehen |
| Häherfee | 1,08 → 0,74 % | 3,20 → 1,14 % | |
| Köcherfee | 0,63 → 1,38 % | 4,05 → 2,21 % | Mittel besser, Flattern etwas schlechter |
| Würgerfee | 1,05 → 0,84 % | 2,89 → 1,45 % | Punkte von Hand; Waffen bleiben am Körper |
| Laubenfee | 0,97 → 0,56 % | 4,00 → 1,83 % | Punkte von Hand |
