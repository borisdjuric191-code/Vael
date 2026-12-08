# Übergabe Refugium-Assets (Stand 08.12.2026)

## Was fertig ist
Alle Tripo-Assets für das Urbaum-Refugium sind erstellt und als FBX (Blender, 4K-Texturen, ~45–50k Vertices, normiert auf 1 m Breite) exportiert. Jeder Ordner hat `01_konzept` (Zeichnungen, Prompts.md, Multiviews) und `02_tripo` (Name.fbx + Name.fbm + Name_Vorschau.jpg).

**Runde 1 (9 Prioritätspunkte):**
| Ordner (C:\Projekte\Vael_Quellen\) | Modelle |
|---|---|
| Refugium_Daecher | Dach_Rindenschindel, Dach_Pilzhut, Dach_Lebendholz |
| Refugium_Konsolen | Konsole_Wurzelbogen, Konsole_Astfaecher |
| Refugium_Gelaender | Gelaender_Wurzelgeflecht, Gelaender_Silberast |
| Refugium_Pilzstufen | Pilzstufe_Zunderschwamm, Pilzstufe_Perlmuttporling |
| Refugium_Rahmen | Tuer_Wurzelbogen, Tuer_Silberast, Fenster_Wurzelrund, Fenster_Silberspitzoval |
| Refugium_Licht | Licht_Gluehpilzlaterne, Licht_Fackelpfosten, Licht_Mondgluehbluete |
| Refugium_Moebel | Moebel_Moosbett, Baumscheibentisch, Wandregal, Kraeuterbank, Hohlstammregal |
| Refugium_Stationen | Saatbeet, Braustation, Waagetafel |
| Refugium_Deko | Weidenkorb, Tontoepfe, Kraeuterbuendel, Waescheleine, Haengebruecke, Seilknoten |

**Runde 2 (7 Punkte, 15 Modelle):**
| Ordner | Modelle |
|---|---|
| Refugium_Huetten | Huette_Wurzelgeflecht, Huette_Silberflechtwerk, Huette_Lehmfachwerk, Plattform_Baumscheibe, Plattform_Baumpilz, Steg_Plankensteg, Steg_Brueckentor |
| Refugium_Hain | Sperre_Schlafknospe, Sperre_Dornenwall, Hain_Eingangsbogen, Boden_Pilzgruppe, Boden_Farnstein, Boden_Steinkreis, Feennest_Astloch, Feennest_Kokon |

Tripo-Task-IDs aller Modelle stehen im Gedächtnis `C:\Users\boris\.claude\projects\C--Projekte-Vael\memory\refugium-tripo-assets.md`.

## Stand Tripo
- Credits: 14105 (Start des Tages 16580). Freie Bilder: 61/100.
- Runde-2-Modelle hat Boris live in Tripo verfolgt; von Claude nicht einzeln begutachtet.
- Hinweis: Huette_Silberflechtwerk hat vorne mehrere große Bogenöffnungen statt 1 Tür + 2 Fenster – passt evtl. nicht exakt zu den Rahmen. Neue Zeichnung nur auf Boris' Wunsch.

## Was offen ist
1. **Einbau in L_Urbaum** – ausdrücklich noch NICHT starten, erst wenn Boris es sagt.
   Regel: begehbare Geometrie (Decks, Plattformböden, Wände mit Türlücken) bleibt eigenes Kit / einfache Kollision; Tripo-Modelle sind Optik. Hütten = Tripo-Hülle + eigene einfache Kollision; Stufen/Plattformen mit unsichtbaren Box-Kollisionen; Geländermodule teilen sich Pfosten; Lichter = Emissive-Material + Point Light; Fackelflamme als Effekt im Spiel.
2. **Wächterwesen des Hains** (Brainstorm-Feedback gegeben, Umsetzung im anderen Konto): Baumwesen, keine Feen (Feen lehnen Gewalt ab). Ideen: im Ruhezustand Teil der Landschaft, erwachen nach Waage-Wert; Abwehr = bannen/festhalten/verschließen statt töten; Aussehen zeigt Stimmung (Blüten ruhig, Dornen wachsam); zwei Linien (dunkles Wurzelholz schwer/langsam, Silberast schlank) + unbewegliche Wacht-Säulen; vom Urbaum geweckt, von Feen gepflegt, nicht befehligt; Vertrauen zu Albrun wächst mit Story-Stufen; nicht besiegbar, schenken Rinde/Harz/Samen; braucht Rig + schwere Animationen inkl. Aufstehen/Zurücksinken.

## Feste Regeln (gelten weiter)
- Tripo nur mit Boris' Zustimmung; nie doppelt generieren; 3D erst nach ausdrücklichem Go.
- Keine Vorschaubilder schicken – Boris verfolgt Tripo live.
- Stil: so realistisch/detailliert wie möglich, unperfekt, natürlich; nie kindlich/cartoony/comichaft; verschnörkelt (Spiralen, Flechtwerk, Moos, kleine rosa/weiße Blüten, Bartflechten/Efeu); dunkles Wurzelholz vs. Silberast mit Perlmuttpilzen.
- Antworten auf Deutsch; Albrun ist nicht-binär (nur „Albrun“, nie er/sie); kein Fallschaden; keine Franchise-Namen.
- Commits nur lokal, nie pushen; die bekannten Ausnahme-Assets (M_Vael_Schein, MI_WB_Fels_Aschenmark, MI_WB_Fels_Wurzelforst, Kreaturen/Sturmzinnen/Testtier) nie committen; Testtier-Löschung entscheidet Boris.
- Nie bauen, während ein -game-Test läuft.
- Abschlussnachricht endet mit Frage + Antwortmöglichkeiten im Klartext (Remote Control).

## Tripo-Arbeitsweise (für Claude)
- Bildseite `studio.tripo3d.ai/de/workspace/generate-image` (Nano Banana 2); Multiview über Button „Multiview-Bild“ in der Bildkarte; multiview_1 = links, _2 = hinten, _3 = rechts.
- 3D-Seite `/de/workspace/generate`, Würfel-Modus (Vorne/Links/Rechts/Zurück), „Geometrie und Textur“: Ultra aus, Textur an, 4K, Beleuchtung entfernen an, PBR an, 100000 Polygone → 55 Credits. Zeigt der Knopf einen anderen Preis (z. B. 40), Seite neu laden.
- Export auf `/de/3d-model/<id>`: FBX, 4k. Hilfsskripte liegen in sessionStorage (`__h`, `__x`, nur im Browser-Tab) und als Kopie in `C:ProjekteVael_Quellen_Tripo_Werkzeug` (`tripo_hol.sh`: Download, Umbenennen per Blender, Vorschau; Pfade im Skript zeigen noch auf den alten Scratchpad und müssen angepasst werden). Export-Links laufen schnell ab: direkt nach dem Export herunterladen.
