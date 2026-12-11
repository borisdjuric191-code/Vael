# Vom Tripo-Modell zur bewegten Figur – Überprüfung 11.12.2026

Anlass: Boris hat einen allgemeinen Ablauf erhalten (QuadriFlow-Remesh, Bake, Automatic Weights mit Glätten, Chaos Cloth oder Knochenketten).
Hier wird er mit unserem Weg abgeglichen und am Aschenjäger II gemessen.

## Unser Weg heute

1. Tripo-GLB, z. B. Aschenjäger II: 978.000 Dreiecke, **1.228 lose Einzelteile** (jede Feder, jede Platte ist eine eigene Insel), eine Textur.
2. Blender (`vael_aschenjaeger_rig.py`): auf 70.000 Dreiecke dezimieren, in Kopf, Brust, Arme und Beine schneiden.
   - Gelenke kommen aus Rasterbildern.
   - Gewicht ist 1/Abstand⁴ zu den drei nächsten Knochen.
   - Danach wird die Figur in die Ruhepose gedreht und als FBX je Teil exportiert.
3. Unreal: Jedes Teil hat ein eigenes Skelett und folgt dem Tripo-Grundkörper per Rotationskopie (`UVaelPoseFollowerAnimInstance`).

## Messung (Dehnungstest, `Tools/Ingenieur/vael_dehnungstest.py`)

- Die Testposen sind ein Laufschritt, ausgestreckte Arme und eine Rumpfdrehung.
- Eine Kante gilt als gerissen, wenn sie mehr als das 1,5-fache länger oder kürzer als das 0,6-fache wird.

| Gewichtung | Lauf | Arme | Drehen | Schlimmste Kante |
| --- | --- | --- | --- | --- |
| heute | 0,30 % | 2,10 % | 0,82 % | ×194 |
| heute + Glätten (Vorschlag Punkt 3) | 0,16 % | 2,44 % | 0,87 % | ×22 |
| vom Grundkörper übertragen | 0,85 % | 4,55 % | 1,09 % | ×96 |
| übertragen + Glätten | 0,35 % | 2,82 % | 1,20 % | ×32 |
| **lose Teile starr** | **0 %** | **0 %** | **0 %** | ×1,4 |
| übertragen + Glätten + lose Teile starr | 0 % | 0,19 % | 0 % | ×3,2 |

**Ergebnis:** Die Risse entstehen nicht durch schlechte Topologie.
- Eine lose Feder oder Platte bekommt an ihren Enden Gewichte von zwei verschiedenen Knochen.
- Wenn sich die Knochen gegeneinander drehen, wird sie zum Splitter auseinandergezogen.
- Glätten mildert die Spitzen, löst es aber nicht.
- Wenn jedes lose Teil als Ganzes einer gemittelten Gewichtung folgt („starr“), reißt nichts mehr.
- Echte Federn und Platten verhalten sich genauso: Sie biegen sich nicht, sie bewegen sich mit.

## Abgleich der vier Punkte

1. **Struktur prüfen:** übernehmen.
   - Ein fester erster Schritt mit Bericht: Dreiecke, Inseln, Materialien, Texturgrößen.
2. **QuadriFlow + Bake:** nicht für Rüstungen.
   - QuadriFlow braucht eine geschlossene, zusammenhängende Fläche. Unsere Rüstungen bestehen aus über 1.000 dünnen Einzelteilen.
   - Der Remesh verschmilzt sie zu Klumpen, und Federn unter der Voxelgröße verschwinden.
   - Der Bake vom alten aufs neue Netz verschmiert dünne Teile.
   - Spiele rendern ohnehin nur Dreiecke. Quads helfen beim Modellieren von Gelenkschleifen, nicht gegen Risse.
   - **Alternative:** Für geschlossene organische Körper (Grundkörper, Kreaturen, Tiere) Tripos eigene Retopologie nehmen: Quad mit Smart Mesh kostet 40 Credits und bringt Textur und Normal mit. An Pfuhlnatter, Beichtvater und Kontorältestem war sie schon sauber.
3. **Automatic Weights + Glätten:** nur teilweise.
   - Blenders Automatik („Bone Heat“) scheitert an losen Teilen.
   - Glätten allein bringt wenig (siehe Tabelle).
   - **Alternative:**
     - Die Gewichte enger, zusammenhängender Teile vom Tripo-Grundkörper übertragen, denn dessen Mixamo-Gewichte sind sauber.
     - Danach maßvoll glätten.
     - **Jedes lose Teil starr machen.**
     - Höchstens 4 Einflüsse je Punkt.
4. **Schwingende Teile:** übernehmen, aber je nach Art des Teils:
   - **Zusammenhängende Stoffbahnen** (Langfinger-Umhang, Magierrobe, Sturmmantel): Chaos Cloth über einen eigenen Material-Slot. Der Stoff stößt an Kapseln des Körpers an.
   - **Federmantel, Schweife, Ohren, Riemen, Taschen:** Knochenketten mit weichen Gewichten (gebaut am AJ II, 7 Ketten × 3 Glieder).
     - Statt unserer eigenen Feder besser Unreals Rigid-Body-Knoten mit Physik-Kapseln an den Beinen, damit der Mantel nicht durch die Beine schlägt.

## Was uns näher an Diablo und PoE bringt (über den Vorschlag hinaus)

1. **Ein Skelett für alles.**
   - Jede Rüstung wird direkt auf das Skelett des Tripo-Grundkörpers geriggt, mit denselben Knochenpositionen. Heute weichen sie bis zu 9 cm ab, an Hand und Kopf am meisten.
   - Im Spiel folgen die Teile per Leader Pose statt per Rotationskopie.
   - So gibt es keine Versätze an Gelenken mehr, die Nähte zwischen den Teilen bleiben zu, und es ist schneller.
2. **Teile entlang loser Inseln schneiden, nicht quer durch Flächen.** Dann liegt nie eine Naht mitten in einer Platte. Am AJ II ist das schon umgesetzt.
3. **Dehnungstest vor jedem Import.**
   - Eine Zahl statt Augenmaß, als Grenze etwa unter 0,1 % gerissene Kanten.
   - So sehen wir Probleme in Blender und nicht erst im Spiel.
4. **Bewegung selbst.** Das Spielgefühl kommt zur Hälfte aus den Animationen:
   - weiche Übergänge,
   - Fuß-IK auf Hängen,
   - Trefferreaktionen,
   - Laufen mit Gewicht.
   - Epics kostenloses „Game Animation Sample“ (Motion Matching, Hunderte Animationen) passt auf das UE5-Mannequin-Skelett, das unser Grundkörper schon nutzt. Ob es mit UE 5.8 sauber läuft, ist zu prüfen.
5. **Tripo-Rig für ganze Rüstungsfiguren** (20 Credits) wäre ein Vergleichsversuch. Die losen Teile bleiben aber dasselbe Problem, also nur mit Inselregel danach.

## Neuer Ablauf (Vorschlag)

1. Bericht über das Tripo-Modell.
2. Dezimieren und Krümel unter 8 Flächen entfernen.
3. In Rüstungsteile schneiden, nach Inseln.
4. Auf die Proportionen des Grundkörpers bringen und auf dessen Skelett setzen.
5. Gewichte vom Grundkörper übertragen und glätten; lose Teile starr machen; höchstens 4 Einflüsse.
6. Schwingteile: Stoffbahnen bekommen einen eigenen Slot für Chaos Cloth, alles andere Ketten.
7. Dehnungstest. Bei Überschreitung bricht der Ablauf ab und meldet die Stelle.
8. Export und Import. Im Spiel Leader Pose, für die Ketten Rigid Body.

Zuerst am Aschenjäger II, dann Langfinger, Glutpanzer, Glutkrone.
