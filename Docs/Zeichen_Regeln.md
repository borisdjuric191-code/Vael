# Zeichen, Runen, Symbole – Regeln für Vael

Stand 2026-12-02 (Boris): Nichts in Vael darf echten Runen, Schriftzeichen oder Hass-Symbolen gleichen. Das gilt für
alles: Zauberzeichen, Gravuren auf Kreaturen, Wappen, Siegel, Inschriften und Symbole in Konzeptbildern (Tripo/Nano Banana).

## Warum

- Der Mnemoth-Entwurf v2 hatte auf der Stirn die Othala-Rune, die Neonazis nutzen. Seine Stoßzähne zeigten
  Futhark-artige Runen.
- Die alten Wetterruf-Zeichen (gerade Stämme mit gespiegelten Ästen) ergaben Algiz („Lebensrune“), eine umgedrehte
  Algiz („Todesrune“) und einen Hagal-Stern.

## Was nie vorkommen darf

- Echte Runen jeder Reihe (Futhark, Armanen), vor allem Othala/Odal, Sowilo/Sig (auch doppelt), Algiz, Tiwaz/Tyr,
  Hagal und Eihwaz.
- Wolfsangel, Hakenkreuz und jede Hakenform mit Drehsymmetrie, Triskele, Schwarze Sonne/Sonnenrad, Keltenkreuz
  (Kreis mit Kreuz), Eisernes Kreuz als Abzeichen, Totenkopf im SS-Stil.
- Zahlen- und Buchstabencodes (88, 18, 14, 28 …) als Inschrift.
- Echte Buchstaben und Ziffern anderer Schriften als „magische“ Zeichen (z. B. Arabisch, Hebräisch, Tifinagh,
  Kyrillisch).

## Vaels eigene Zeichensprache

Vaels Zauberzeichen sind **geschwungen wie Wind**, nicht eckig geritzt wie Runen. Der Generator
`Tools/Zauber/vael_zeichen.py` baut jedes Zeichen aus drei Teilen:

1. einem gebogenen Hauptstrich mit nur einer Krümmungsrichtung, der sich an einem Ende einrollt,
2. höchstens einem Nebenbogen, der den Hauptstrich nicht berührt,
3. genau einem Punkt außen an der Schulter des Bogens.

Er enthält keine geraden Striche, keine Kreuzungen und keine Gabeln.

Ein Prüfer im Generator verwirft jedes Zeichen, das

- spiegelsymmetrisch ist (fast alle Runen sind es),
- drehsymmetrisch ist (Hakenkreuz, Triskele, Sonnenrad),
- Striche kreuzen oder sich berühren lässt,
- einen Punkt so setzt, dass er sich wie ein Fragezeichen, ein Gesicht/Umlaut oder ein arabisches ب liest.

Danach prüft immer noch ein Mensch das Ergebnis: `Tools/Zauber/zeichen_vorschau.png` zeigt alle 16 Zeichen nummeriert.

## Ablauf

- **Zeichen neu bauen:**
  `python Tools/Zauber/vael_zeichen.py Scripts/Data/Zauber`
  schreibt `T_Vael_Zeichen.png`, `T_Mnemoth_Zahnzeichen.png` und die Vorschau.
- **Einspielen (Editor geschlossen):**
  `UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script=C:/Projekte/Vael/Scripts/ImportVaelZeichen.py -unattended -nosplash`
- **Konzeptbilder:** in jeden Prompt mit Gravuren „abstract invented glyphs, no real runes or letters“ schreiben.
  Jedes Bild vor dem 3D-Schritt auf Symbole absuchen. Im Zweifel entfernen (Edit) oder durch unsere Zeichen ersetzen.

## Wo die Zeichen genutzt werden

- **Wetterruf** (Hagel, Regen, Gewitter): Die Zeichen steigen aus Mund und Händen zur Wolke.
  Sie liegen in `T_Vael_Zeichen` (Atlas 4×4) und werden über `M_Vael_Zeichen` gezeigt.
- **Mnemoth:** `T_Mnemoth_Zahnzeichen`, dieselben 16 Zeichen als Band mit 2 Reihen zu 8, waagrecht kachelbar.
  Es windet sich um die Stoßzähne und leuchtet, sobald er einen Zauber spiegelt. Er ritzt sich genau die Zeichen ein,
  die er bei den Magiern gesehen hat. Die Täfelchen in seinen Zöpfen nutzen einzelne Zellen davon.
