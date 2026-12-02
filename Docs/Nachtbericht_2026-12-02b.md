# Nachtbericht 02.12.2026 (zweite Liste): Maden, Madennest, Gallert, zehn neue Arme

Alles aus der Liste ist gebaut, getestet, committet und gepusht. Smoke-Test: 0 Fehler, 0 Warnungen. Tripo wurde nicht benutzt.

## 1. Maden befallen ihre Wirte (wie der Tatarigami)

Vorbild war das Bild von Boris: eine dunkle, wimmelnde Wurmmasse mit roten Augen, die über den Körper fließt.

- **Madenhülle (`UVaelMadenHuelle`):** Jeder Knochen bekommt einen Ärmel aus Wurmsträngen. Dazu kommen eine Kruste und zwei rote Augen. Einzelne Stränge hängen herab oder greifen nach außen. Die Hülle ist Rüstung: Treffer reißen Maden ab, und Wasser wäscht sie herunter.
- **Madenwirt (Menschenform, Skelett):** Er kämpft mit Keule oder Faust aus Strängen, die er aus der Masse formt (große Reichweite). Er hebt einen Schild aus einer Wurmkuppel, die Schüsse wirklich abblockt.
- **Madenameise (6 Beine):** Ihr schwerer Körper hängt tief und wird von den Beinen über den Boden geschleift. Ihre Bisse setzen Maden auf den Spieler und stoßen ihn weg. Sie ist langsam und eine Elite.
- **Madenhund (4 Beine, neu):** Er ist schnell, sein Leib besteht nur aus Maden. Er reißt ein riesiges Maul auf und springt den Spieler an. Dann hält er ihn in einem Geflecht fest, zieht ihn heran und stößt ihn weg, bedeckt mit Maden. Danach wird er wieder zum Vierbeiner. Stirbt er, zerfällt er in drei Madenhaufen.
- Cheats: `VaelMadenwirt`, `VaelMadenameise`, `VaelMadenhund`, `VaelMaden`, `VaelMadenSchwarm`

![Madenwirt](Bilder/Maden_Madenwirt_Skelett.png) ![Madenameise](Bilder/Maden_Madenameise.png) ![Madenhund](Bilder/Maden_Madenhund_Geflecht.png)

Spieltest bei Tag am Teich (`VaelTeleport 40 -10`, `VaelMadenameise 1`, `VaelMadenhund 1`):
- Der Madenhund packte die Spielerin zweimal (Log: „seizes“).
- Die Maden auf ihr stiegen von 2 auf 6 auf 10, und ihre Gesundheit fiel auf 53.

![Spieltest Madenhund und Madenameise](Bilder/Maden_Spieltest_Hund_Ameise.png)

Spieltest Madenwirt (`VaelMadenwirt 1 Skelett`, dann `VaelTreffen 60 0`):
- Das Skelett wird umhüllt (117 Stränge auf 21 Knochen, Rüstung 101) und erhebt sich als Madenwirt.
- Ein Treffer reißt 4 Madenhaufen ab (Rüstung 62 von 101).
- Seine Schläge setzen der Spielerin Maden auf (6, dann 8, dann 10) und stecken sie mit der Tropfseuche an.

![Spieltest Madenwirt](Bilder/Maden_Spieltest_Madenwirt.png)

### Nachtrag (Boris, 02.12. vormittags): Maden weiß-gelblich

Das Bild aus Prinzessin Mononoke war nur ein Vorbild dafür, wie sich die Masse bewegt und verteilt. Die Maden selbst bleiben, wie ursprünglich besprochen, weiß-gelblich.

- **Made:** Jede Made der Masse ist jetzt die ursprüngliche cremefarbene Made, etwas länger gezogen (16 cm, 12 Ringe, kleiner dunkler Kopf; `Tools/Maden/wurm_modell.py`). Die langen dunkelroten Würmer mit glühenden Spitzen gibt es nicht mehr.
- **Einheitliche, flüssige Masse:** Es sind mehr und kürzere Maden als vorher, die flach auf dem Körper liegen. Ein Wirt trägt rund 250, der Hund rund 1500 in zwei Schichten. Sie winden sich schnell und gleiten an sich entlang. Die Kruste darüber ist cremefarben und kriecht schneller.
- **Schnell:**
  - Die Masse überflutet einen Körper in gut einer halben Sekunde.
  - Der Schild strömt in einer Viertelsekunde aus der Brust zu einer dichten, kreisenden Kuppel.
  - Der Hund formt sich aus einem Haufen am Boden.
  - Beim Packen fließt die halbe Masse über die Beute, nach dem Stoß ist er in etwa 0,4 s wieder ein Vierbeiner.
- **Leuchten:**
  - Unter der Masse leuchten Schleim und Herzlicht nicht mehr, sonst färben sie die hellen Maden orange.
  - Die roten Augen sind klein und schwach.

![Madenwirt weiß](Bilder/Maden_Weiss_Madenwirt.png) ![Schild](Bilder/Maden_Weiss_Schild.png)
![Madenhund](Bilder/Maden_Weiss_Madenhund.png) ![Madenhund packt](Bilder/Maden_Weiss_Madenhund_Geflecht.png)

## 2. Madennest im abgetrennten Ameisenkopf

- Ein abgetrennter Ameisenkopf hat sich in eine Höhlenwand gebissen (Blender-Modell `Tools/Maden/ameisenkopf.py`, Material der Schürfameise).
- Aus dem Halsstumpf quillt ein Klumpen Maden, ein Vorhang hängt herab und am Boden liegt ein Haufen. Ein rotes Licht pulsiert.
- Das Nest schickt Madenhaufen zu den Spielern. Wasser verdoppelt den Schaden gegen es.
- Es steht bei 30 % der Schleimgänger-Plätze im Eisenschlund an der nächsten Wand (`NestChance`).
- Cheat: `VaelMadennest`
- Spieltest ohne Cheat in L_Vael (Gebeinkammer, `VaelTeleport -1905 3168`), mit der Chance nur für den Test auf 1 (`-ini:Game:[/Script/Vael.VaelMadenSettings]:NestChance=1.0`):
  - Beim Betreten entstehen die Schleimgänger an 2 Plätzen.
  - Dazu je ein Nest an der nächsten Wand (Log: „Madennest on the wall“ bei X −187550 und X −190815).
  - Mit der normalen Chance von 30 % gab es in einem früheren Lauf kein Nest, es ist also wirklich Zufall.

![Madennest](Bilder/Maden_Nest_Ameisenkopf.png)

## 3. Tropfstein als lebendiger Gallert

- Alle 43 Schleimzapfen in L_Vael tragen jetzt `M_Gallert` (`Scripts/BuildGallert.py`).
  - Der Gallert ist nicht durchsichtig, aber Licht dringt ein.
  - Im dunklen Kern wandern Adern langsam nach unten, Bläschen steigen auf und blitzen.
  - Hellere und dunklere Wolken treiben darin, der Rand glänzt nass, und der Zapfen atmet träge.
  - Es gibt eine Instanz je Schleimfarbe.
- Die Tropfen der leuchtenden Zapfen sind jetzt Gallert:
  - Sie schwellen langsam unter der Spitze an und hängen schwer durch.
  - Sie reißen an einem Faden ab.
  - Unten landen sie als zitternder Klumpen, der versinkt, statt zu spritzen.
- Cheat zum Anschauen: `VaelGallert Gruen` (auch `Rot`, `Violett`, `Bernstein`, `Tuerkis`)

![Gallert-Tropfen](Bilder/Gallert_Tropfen.png) ![Gallert-Faden](Bilder/Gallert_Faden.png)

## 4. Die zehn Sturmzinnen-Pflanzen als Arme der Floromantin

Jede Pflanze kämpft auf ihre eigene Art. Keine davon nimmt einem der zwölf bisherigen Arme etwas weg (Windhalm, Glutdistel, Taublatt, Harzkolben, Feenragwurz, Glimmklee, Rußrose, Funkenmohn, Schlotwinde, Mondtraufe, Wachbeere, Schnappwurz).

| Pflanze | Lichtform | Schattenform |
| --- | --- | --- |
| Raureifdorn | Reifnadeln in einer Linie. Der dritte Treffer innerhalb von 4 s friert ein (neu: Frost stapelt sich) | Frostbiss: schon der zweite |
| Blitzbart | Blitz auf den Feind vorn, springt auf 3 weitere. Jeder **nasse** Feind in der Nähe bekommt einen eigenen Blitz (passt zum Taublatt) | Aschbart: springt weiter, setzt in Brand |
| Kliffsegel | Böe wirft Feinde weit zurück. Der Aufwind hebt sie hoch, und sie **gleitet** langsam herab (neu: Beweglichkeit) | Sturzsegel: wirft die Feinde hoch und betäubt sie |
| Glasurblüte | Porzellanglasur auf dem Verbündeten, der sie am nötigsten hat. Sie schluckt Schaden und zerspringt am Ende in Scherben, die Feinde schneiden und betäuben | Scherbenblüte: glasiert einen Feind, verlangsamt ihn und lässt ihn zerspringen |
| Orgelrohr | Tiefer Ton in einem langen Kegel. Er **bricht jeden Angriff ab**, und je mehr Feinde er trifft, desto härter trifft er jeden (Resonanz) | Klagerohr: Furcht statt Betäubung |
| Bücherschwamm | Sporenwolke. Alle darin sind **markiert** und nehmen mehr Schaden von allem | Tintenfäule: die Sporen faulen zusätzlich |
| Firnlilie | **Eiswand** aus 5 Säulen quer über den Weg. Sie hält Gegner wirklich auf, wer sie berührt, wird langsam | Firngrab: Eis bricht unter bis zu 5 Feinden hervor und friert sie ein |
| Firnglut | Glut im Schnee. Verbündete in ihrer Wärme tauen auf und gehen frei. Feinde brennen, gefrorene **zerspringen** für dreifachen Schaden (passt zu Raureifdorn und Firngrab) | nur Lichtform |
| Schweigedorn | Dorn bringt einen Feind zum **Verstummen**: Sein Hieb bricht ab, und 4 s lang machen seine Schläge nur 30 % Schaden | nur Lichtform |
| Sturmauge | Sturmauge am Zielort. Der Wind hält die Feinde auf dem Ring, aus dem stillen Kern heraus und von außen herein. Auf dem Ring schlagen Blitze ein | Nidauge: Blitze schlagen doppelt so oft ein |

Technik:

- `EVaelArmSpecial` und Werte im Arm-Datenasset (`SpecialRange`, `SpecialRadius`, `SpecialSeconds`, `SpecialCount`, `SpecialDamage`).
- Der Code liegt in `Source/Vael/Floromant/VaelArmSpecial.*`.
- Es geht über `VaelSymbiosis::FireShot`, also wirkt jede Fähigkeit auch aus einem gepflanzten Turm (die Gleitböe nur aus der Hand).
- Neu an Kreaturen: `Silence()`. Neu am Spieler: `GetHeartShieldLeft()`.
- Assets erzeugt `Scripts/BuildSturmzinnenArme.py`:
  - je Pflanze `DA_Pflanze_*`, `DA_Pflanzenarm_*` und `MI_Halm_*`;
  - die Halme des Windhalms mit der Textur der Pflanze, an jeder Fingerspitze die Pflanze selbst in klein.
- Alle zehn liegen im Gürtel der Hände (`HandBelt`).

![Sturmauge](Bilder/Arm_Sturmauge.png) ![Firnlilie](Bilder/Arm_Firnlilie.png)
![Bücherschwamm](Bilder/Arm_Buecherschwamm.png) ![Firnglut](Bilder/Arm_Firnglut.png)

Zum Ausprobieren: `VaelKlasse Floromant Frau`, `VaelTeleport 40 -10` (im Lager feuern die Hände nicht), `VaelSpawn Glutkriecher 3`, `VaelHand beide Sturmauge`, `VaelFeuern beide 1.5`. `VaelHand` findet jetzt auch Assetnamen, etwa `VaelHand beide Buecher`.

## Nachtrag 2: Madenfontäne, Schwappen und Wellenhund

**Zentrum ist das Herz.** Es sitzt in der Brust am Schwerpunkt des Körpers. Von dort fließt die Fontäne natürlich über die Schultern den ganzen Körper hinab. Aus dem Kopf müsste alles erst über das Gesicht laufen und der Kopf würde zum Wasserspeier.

**Der Kreislauf der Maden am Wirt.** Jede Made läuft in 2,6 bis 3,8 s einmal herum:

1. Sie schießt aus dem Herzen in einem Bogen zur Schulter.
2. Sie fließt am Körper hinab.
3. Sie fällt zu Boden.
4. Sie kriecht zurück zum Wirt.
5. Sie klettert an den Füßen wieder hinein.

Je mehr er sammelt, desto höher und schwerer steigt die Fontäne und desto schneller läuft der Kreislauf.

**Schwappen und Schwanken.**
- Die Masse hängt wie an einer gedämpften Feder an den Knochen. Bei jeder Bewegung schwappt sie nach, oben stärker als unten.
- Bei jedem Schritt schaukelt der Wirt zur Seite und neigt sich nach vorn.
- Jeder Fußtritt gibt der Masse einen Stoß.

**Keine Lücken mehr.**
- In jedem Glied sitzt ein voller Kern unter den kriechenden Maden, und die Kruste ist geschlossen, solange die Masse heil ist. Das Skelett sieht man erst, wenn die Rüstung zerrissen oder abgewaschen ist.
- Das Schild ist eine geschlossene Kuppel mit Kern.
- Bei der Keule füllt ein Kern Schaft und Knoten.

**Ausholen.** Vor dem Schlag steigen die Maden von den Füßen durch das Herz in die Hand. Dort türmen sie sich zu einer Kugel, dann schlägt die gestreckte Keule zu.

**Madenhund, nur noch der Kopf.** Die Beine sind weg. Ein kriechender Madenhügel rollt auf den Feind zu. Dann steigt ein Hals aus Maden auf, der Kopf bricht wie eine Welle über ihm herein und schnappt zu. Danach sinkt er in den Hügel zurück.

![Fontäne](Bilder/Maden_Fontaene_Wirt.png) ![Sammeln](Bilder/Maden_Sammeln_vor_Schlag.png)
![Keule](Bilder/Maden_Keule.png) ![Schild](Bilder/Maden_Schild_geschlossen.png)
![Welle kriecht](Bilder/Maden_Welle_kriecht.png) ![Welle bricht](Bilder/Maden_Welle_bricht.png)

Offen: Sollen die kleinen roten Augen, der rote Schlund des Hundes und das rote Nestlicht bleiben?

## Offen, für Boris

- **Schattenformen** der zehn Pflanzen: Die Arme zeigen bisher nur die violette Tönung. Die richtigen Formen machen wir wie besprochen gemeinsam über Tripo.
- **Arm-Look:** Die Halme sind die des Windhalms mit der Textur der Pflanze, die Pflanze selbst sitzt verkleinert an der Fingerspitze. Eigene Arm-Teile (wie bei Taublatt oder Schnappwurz) wären der nächste Schritt, wenn dir die Fähigkeiten gefallen.
- **Keimgeflecht:** Jede der zehn hat jetzt ihre Tafel mit lateinischem Namen und drei Figuren (meine Vorschläge, etwa *Oculus tempestatis* für das Sturmauge). Die Erbanlagen sind noch die gemeinsamen Platzhalter.
- **Symbiosen** (Kreuzungen) mit den neuen Pflanzen gibt es noch keine. Jede Hand feuert für sich.
- **Werte** (Schaden, Saft, Abklingzeiten) sind erste Vorschläge.
