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
