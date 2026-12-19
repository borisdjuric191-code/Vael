// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CheatManager.h"
#include "VaelCheatManager.generated.h"

/**
 *  Console commands for testing. Not available in shipping builds.
 */
UCLASS()
class UVaelCheatManager : public UCheatManager
{
	GENERATED_BODY()

public:

	/**
	 *  Queues elements and casts them, aiming along the given world yaw.
	 *  Elements are the letters of the prototype: F fire, W water, E earth, L air, M mark. Example: VaelCast FE 90
	 */
	UFUNCTION(Exec)
	void VaelCast(const FString& Elements, float AimYaw);

	/** Queues elements without casting them, letters as in VaelCast; the orbs stay above the head. Example: VaelQueue W */
	UFUNCTION(Exec)
	void VaelQueue(const FString& Elements);

	/** Puts the player on the ground at a place of the level, in meters. Example: VaelTeleport 31 6 (shallow water of the pond in Aschenmark) */
	UFUNCTION(Exec)
	void VaelTeleport(float X, float Y);

	/** Takes the group into a cave level (or back into the world) as its mouth does. Example: VaelHoehle L_Gildenmine */
	UFUNCTION(Exec)
	void VaelHoehle(const FString& Level);

	/** The group travels to a found camp of the map (0 = first found). Example: VaelReise 1 */
	UFUNCTION(Exec)
	void VaelReise(int32 Index);

	/** Fog of the map: "zeigen" logs how much is seen and which camps are found, "alles" lifts all of it */
	UFUNCTION(Exec)
	void VaelNebel(const FString& What);

	/** Opens or closes the big map of the first player, like its button */
	UFUNCTION(Exec)
	void VaelKarte();

	/** Adds every formula of the game to the grimoire, sealed ones included */
	UFUNCTION(Exec)
	void VaelLearnAll();

	/** Seed garden: gives the player five surprise seeds; with "alles" every plant is researched and its seeds are handed out. "blueht" opens
	 *  every bud as if the plants had bloomed, "stand" logs what is known.
	 *  "kelche" lets a Heilkelch and an Erntekelch grow before her, "pfluecken" uses them, "kelchweg" forgets them, "kelchprobe" measures what they do. Example: VaelSaat alles */
	UFUNCTION(Exec)
	void VaelSaat(const FString& What);

	/** Takes every sown plant in the Aschenmark away again, with its green. Example: VaelSaatWeg */
	UFUNCTION(Exec)
	void VaelSaatWeg();

	/** Refugium: sets the stage the story has reached (1 to 5), the clutches of that stage wake. Example: VaelRefugium 3 */
	UFUNCTION(Exec)
	void VaelRefugium(int32 Stage, const FString& Name = TEXT("Glutkammer"));

	/** Witch's kitchen: gives the player 3 of every ingredient of the Rezeptbuch (and an Ordenssiegel) and opens the brewing page;
	 *  with "nur" it only opens the page. Example: VaelBrauen */
	UFUNCTION(Exec)
	void VaelBrauen(const FString& What = TEXT(""));

	/** Witch's kitchen: brews the potion (ingredients are given) and uses it at once, then logs what works on the player.
	 *  Example: VaelTrinken Leichtfuss */
	UFUNCTION(Exec)
	void VaelTrinken(const FString& PotionId);

	/** Witch's kitchen: puts a training dummy 4 m in front of the player, throws the vials at it and logs its health after 4 s */
	UFUNCTION(Exec)
	void VaelTrankTest(const FString& What = TEXT(""));

	/** The engineer: "material" fills the bag with what his pieces cost, "bauen <Id>" builds one (as at the workbench), "alles" both
	 *  for everything, "test" turns the player into the engineer and tries stone, special shot, trap, mine and turret on dummies,
	 *  "beute" drops a piece of gear for him to take apart. Example: VaelIngenieur test */
	UFUNCTION(Exec)
	void VaelIngenieur(const FString& What = TEXT(""), const FString& Id = TEXT(""));

	/** Damage meter: the player turns into the class and plays a typical rotation for 30 seconds on a dummy that can't fall,
	 *  then the damage per second is logged ("VaelDpsTest: <class> <dps>"). Classes: magier, floromant, ingenieur (only stones
	 *  and what he carries, unprepared), vorbereitet (the engineer with everything built, mines and traps laid first).
	 *  Example: VaelDpsTest magier */
	UFUNCTION(Exec)
	void VaelDpsTest(const FString& Klasse = TEXT("magier"));

	/** Opens the inventory page and turns to the material bag (potions, crystals, ingredients) */
	UFUNCTION(Exec)
	void VaelInventar();

	/** Die Waage: opens the page of the root board */
	UFUNCTION(Exec)
	void VaelTafel();

	/** Puts a potion (id of the Rezeptbuch, brewed first if missing) on the belt. Example: VaelGuertel Leichtfuss */
	UFUNCTION(Exec)
	void VaelGuertel(const FString& PotionId);

	/** Die Waage: "rast" lets the group rest 8 hours (purifies with a Klartrunk or Lichttropfen), "kristall" has Albrun purify a
	 *  Nidkristall; a Klartrunk, a Lichttropfen and a Nidkristall are given first. Example: VaelLaeutern rast */
	UFUNCTION(Exec)
	void VaelLaeutern(const FString& What);

	/** Presses the confirm button of the open menu page, as a test of the pages; logs what the bag holds of brewed potions */
	UFUNCTION(Exec)
	void VaelMenuOk();

	/** Refugium: opens the seed choice of the nearest open bed (after VaelSaat alles there are seeds); with "sofort" the first seed
	 *  is sown into it at once, without the page. Example: VaelBeet sofort */
	UFUNCTION(Exec)
	void VaelBeet(const FString& What = TEXT(""));

	/** Refugium: every awake clutch hatches into a bed now, as if dawn had come */
	UFUNCTION(Exec)
	void VaelSchluepfen();

	/** Every Hain fairy with a gesture (Pfauenauge, Welkblatt, ...) does it now. Example: VaelFeenGeste */
	UFUNCTION(Exec)
	void VaelFeenGeste();

	/**
	 *  Wakes Albruns Wurzelpfad to a refugium (story flag Wurzelpfad.<Name>) and, unless Travel is 0, takes the group there: a hop to
	 *  its arrival inside L_Vael (tag VaelAnkunft_<Name>). Examples: VaelWurzelpfad Urbaum, VaelWurzelpfad Glutkammer
	 */
	UFUNCTION(Exec)
	void VaelWurzelpfad(const FString& Name = TEXT("Urbaum"), int32 Travel = 1);

	/**
	 *  Uses the nearest gate arch of the Wurzelpfade (AVaelWurzelpfad) within 10 m like the interact button: wakes it, or opens its
	 *  list; with Choice >= 0 the list is confirmed at once on that row. Example: VaelBogen, then VaelBogen 0
	 */
	UFUNCTION(Exec)
	void VaelBogen(int32 Choice = -1);

	/** Switches the base look of the player: "Mann" or "Frau". Example: VaelGestalt Frau */
	UFUNCTION(Exec)
	void VaelGestalt(const FString& Look);

	/** The player dodges forward, for pictures of the dodge */
	UFUNCTION(Exec)
	void VaelDodge();

	/** Measures frame times for 5 s and logs them. Example: VaelFrameTest */
	UFUNCTION(Exec)
	void VaelFrameTest();

	/** Combat load test (Boris 2026-11-27: "beim Kaempfen wird es sehr stockend"): spawns a mixed pack of enemies around the player
	 *  (God mode on), casts a different formula at the nearest one every 0.5 s and logs frame times for the given seconds:
	 *  mean, 99th percentile, worst frame and the number of hitches over 33 and 50 ms. Example: VaelLastTest 30 */
	UFUNCTION(Exec)
	void VaelLastTest(float Seconds = 30.0f, int32 Pack = 12);

	/** Co-op load test (night goal 29.11.): up to four local players (mage, Floromant, engineer, mage), the others walk
	 *  about the first like players would; halfway one leaves in the fight and joins again. Then VaelLastTest runs; the log
	 *  says how often a player was outside the picture, how far apart they were and whether join and leave went well */
	UFUNCTION(Exec)
	void VaelKoopTest(int32 Players = 4, float Seconds = 30.0f, int32 Pack = 12, float Roam = 1.0f);

	/** Death test: spawns creatures 6 m ahead and kills them a certain way after a second: normal, feuer, eis, wucht, blitz, erde,
	 *  nid, flieger (harpies shot from the air). Example: VaelTodTest wucht Kriecher 3 */
	/** Aim test: keeps Count creatures (fliers by default) alive 7 m around the player and casts a single shot (Funke, Wassergeschoss,
	 *  Steinbrocken in turn) at where the nearest one is, every 0.6 s, for the given seconds; logs how many casts hit.
	 *  Compare with "vael.AimAssist 0". Example: VaelZielTest 20 Harpyie 3 */
	/** Puts the player beside the dripping tip of a cave nearest to the given place in metres (or to the player), to look at the drops */
	UFUNCTION(Exec)
	void VaelTropfen(float X = 0.0f, float Y = 0.0f);

	UFUNCTION(Exec)
	void VaelZielTest(float Seconds = 20.0f, const FString& Kind = TEXT("Harpyie"), int32 Count = 3);

	/** Every creature kind in turn (one every 7 s), each killed another way (normal, feuer, eis, wucht, blitz, erde, nid);
	 *  logs "TodErgebnis" per kind: dead, and which death it plays */
	UFUNCTION(Exec)
	void VaelTodAlle();

	/** The swarm of the nearest Kettenkrabbe builds this shape now: Turm, Peitsche, Schild, Rad or Falle (ring around the player) */
	UFUNCTION(Exec)
	void VaelKrabbenForm(const FString& Name = TEXT("Turm"));

	/** Picture against smoothness, for weaker graphics cards: hoch (as made, default), mittel (80 % render size, upscaled by TSR,
	 *  shadows and global light one step down), niedrig (65 %, two steps down). Example: VaelGrafik mittel */
	UFUNCTION(Exec)
	void VaelGrafik(const FString& Stufe = TEXT("hoch"));

	/** Looks every half second for scene components with a broken transform (NaN, zero scale, far out) and logs each once */
	UFUNCTION(Exec)
	void VaelNaNSuche();

	UFUNCTION(Exec)
	void VaelTodTest(const FString& Way = TEXT("normal"), const FString& Kind = TEXT("Kriecher"), int32 Count = 3);

	/** Creatures find the stairs: after 10 s (the place streams in) puts the player at PX/PY (m, e.g. onto a wall walk), then
	 *  Count creatures of a kind on the ground at X/Y (m). Logs "TreppenTest" every second (height and distance of each) and at
	 *  the end how many reached the player's level. Example: VaelTreppenTest Kriecher 3 3919.06 4976.85 3907.73 4973.21 30 */
	UFUNCTION(Exec)
	void VaelTreppenTest(const FString& Kind = TEXT("Kriecher"), int32 Count = 3, float X = 0.0f, float Y = 0.0f, float PX = 0.0f,
		float PY = 0.0f, float Seconds = 30.0f);

	/** Turns the player into a mage, a Floromant or the engineer (stand-in): "Magier", "Floromant" or "Ingenieur", then "Mann" or "Frau". Example: VaelKlasse Floromant Frau */
	UFUNCTION(Exec)
	void VaelKlasse(const FString& Class, const FString& Look);

	/** Floromant: rises high or sinks back, like R3 */
	UFUNCTION(Exec)
	void VaelSteigen();

	/** Floromant: the plant of the "links" or "rechts" hand goes into the ground as a tower, like L2 / R2. Example: VaelTurm links */
	UFUNCTION(Exec)
	void VaelTurm(const FString& Hand);

	/** Floromant: both tower buttons held for that many seconds and let go: the seed of the pair flies to the mark, burrows in and
	 *  the pair bursts out of the earth. Example: VaelPaarsaat 1 */
	UFUNCTION(Exec)
	void VaelPaarsaat(float Seconds = 1.0f);

	/** Floromant: shows the mark of an aimed tower for the hands (1 left, 2 right, 3 both) as if held that many seconds. Example: VaelZielmarke 3 0.5 */
	UFUNCTION(Exec)
	void VaelZielmarke(int32 Hands = 3, float Seconds = 0.5f);

	/** Floromant: lets the Drachenerbe of every pair that has one bloom (plant dragon), ignoring her level; "aus" lets them sleep.
	 *  Example: VaelDrachenerbe / VaelDrachenerbe aus */
	UFUNCTION(Exec)
	void VaelDrachenerbe(const FString& State);

	/** Floromant: the Kreuzschuss, like Cross: the hands cross and charge, and let go after the seconds (0 = the short charge).
	 *  Example: VaelKreuzen 1.5 */
	UFUNCTION(Exec)
	void VaelKreuzen(float Seconds = 0.0f);

	/** Turns the medallion of the picked plant on the wheel to its other form (before the vow) */
	UFUNCTION(Exec)
	void VaelMedaillon();

	/** Floromant: the fire limb of her tree. "auf" / "zu" opens all of it without plants, "rinde" grows the Glutrinde, "flammen <s>"
	 *  breathes for the seconds, "treffer <damage>" strikes the bark as the nearest enemy would, "licht", "schatten", "zwielicht"
	 *  set her way. Example: VaelFeuerast flammen 3 */
	UFUNCTION(Exec)
	void VaelFeuerast(const FString& What = TEXT("auf"), float Value = 0.0f);

	/** Floromant: her Adernbaum. "seite <id>" opens the page on a knot, "knoten <id>" selects one, "nehmen F_A3,t_E2" takes knots with
	 *  the way to them, "zurueck" gives all back, "uebersicht" shows the whole net, "offen" / "zu" opens every knot, "punkte <n>" adds deed points, "stufe <n>" sets her level */
	UFUNCTION(Exec)
	void VaelAdernbaum(const FString& What = TEXT("seite"), const FString& InArg = TEXT(""));

	/** Floromant: takes root or lets go, like Square */
	UFUNCTION(Exec)
	void VaelWurzeln();

	/** Floromant: the plants of both hands change sides, like Triangle tapped */
	UFUNCTION(Exec)
	void VaelTauschen();

	/** Floromant: the Turmruf, like L2 + R2 */
	UFUNCTION(Exec)
	void VaelTurmruf();

	/** Floromant: sows the seed of the belt whose name starts like the word, or the picked one, the given metres ahead. Example: VaelSamen Russ 4 */
	UFUNCTION(Exec)
	void VaelSamen(const FString& Seed, float Metres);

	/** Floromant: lays the picked plant of the seed belt of the hands, or the one whose name starts like the word, on "links", "rechts" or "beide" hands. Example: VaelHand beide Glut */
	UFUNCTION(Exec)
	void VaelHand(const FString& Hands, const FString& Plant = TEXT(""));

	/** Floromant: reloads the hands from the Keimpelz pelt; with a number sets the pelt to that share in percent first. Example: VaelNachladen 50 */
	UFUNCTION(Exec)
	void VaelNachladen(float Percent = -1.0f);

	/** Lights a fire the given metres from the figure towards the camera, with the radius in cm; "wand" lights it on the nearest wall ahead instead. It burns 25 s; called again on the same spot it feeds that fire, which grows as a Brandherd. "live" simulates it while the game runs (test). Example: VaelBrand 50 3 */
	UFUNCTION(Exec)
	void VaelBrand(float Radius = 45.0f, float Metres = 3.0f, const FString& Where = TEXT(""));

	/** Floromant: holds the fire button of "links", "rechts" or "beide" hands, or lets go with "aus"; with seconds it lets go by itself after that time (a tap). Example: VaelFeuern beide, VaelFeuern rechts 0.08 */
	UFUNCTION(Exec)
	void VaelFeuern(const FString& Hands, float Seconds = 0.0f);

	/** Sets an ore, a stone or a wild plant (DA_Harvest_<Name>) or a bare model of the factory (Requisiten/<Region>/<Name>) the given metres ahead, to look at it. Examples: VaelErz Russquarz, VaelErz Markdruse 4, VaelErz Saftperle */
	UFUNCTION(Exec)
	void VaelErz(const FString& Name, float Metres = 3.0f);

	/** Floromant: grows any plant by its id at once, the given metres ahead; "schatten" for its shadow form. Example: VaelPflanze Funkenmohn 3 schatten */
	UFUNCTION(Exec)
	void VaelPflanze(const FString& PlantId, float Metres, const FString& Form = TEXT(""));

	/** Seed garden: stands a grown sown plant the given metres ahead just to look at it, never kept in the save; "schatten" for its shadow form. Example: VaelSaatbild Milchstern 3 schatten */
	UFUNCTION(Exec)
	void VaelSaatbild(const FString& PlantId, float Metres = 3.0f, const FString& Form = TEXT(""));

	/** Floromant: uses an ability: "Ruf", "Griff", "Sprung", "Wuchern" or "Peitsche", aimed the given metres ahead. Example: VaelFaehigkeit Ruf */
	UFUNCTION(Exec)
	void VaelFaehigkeit(const FString& Ability, float Metres = 4.0f);

	/** Lets another local player join as if a controller had pressed Start, to test co-op without a second controller; optionally as "Magier" or "Floromant", "Mann" or "Frau". Example: VaelMitspieler Magier Mann */
	/** Shows the panel of the player in the look of another class: "Magier", "Tamer", "Ingenieur", "Prophet", "Floromant"; nothing for the own class. Example: VaelHudKlasse Prophet */
	UFUNCTION(Exec)
	void VaelHudKlasse(const FString& ClassName = TEXT(""));

	/** Sets the sworn way of the player: "Licht", "Schatten", "Zwielicht" or "Keiner" (before the oath). Example: VaelWeg Schatten */
	UFUNCTION(Exec)
	void VaelWeg(const FString& Way);

	/** Gives the player experience. Example: VaelErfahrung 80 */
	UFUNCTION(Exec)
	void VaelErfahrung(float Amount);

	/** Fills the bags: that many rolled items of mixed rarity. Example: VaelRucksack 12 */
	UFUNCTION(Exec)
	void VaelRucksack(int32 Count = 12);

	/** Keeps the floating grimoire out (1) or leaves it to the fight (0); with 2 the inventory opens like from the button. Example: VaelBuch 1 */
	UFUNCTION(Exec)
	void VaelBuch(int32 Mode = 1);

	/** Lets the player figure talk (1), hold the mouth wide open (2) or stop (0): jaw and lips of a head with speaking morph targets (vael_mensch_mund.py). Example: VaelSprechen 1 */
	UFUNCTION(Exec)
	void VaelSprechen(int32 bTalk = 1);

	/** Moves the selection of the open inventory, for testing. Example: VaelInventarSchritt 1 0 */
	UFUNCTION(Exec)
	void VaelInventarSchritt(int32 Right, int32 Down);

	/** Shows the bag of materials on the open inventory */
	UFUNCTION(Exec)
	void VaelBeutel();

	/** Opens a page of the menu: "Formeln", "Inventar", "Kompendium", "Auftraege" or "Gestalt". Example: VaelMenue Inventar */
	UFUNCTION(Exec)
	void VaelMenue(const FString& Page);

	/** Lets another local player join as if a controller had pressed Start, to test co-op without a second controller; optionally as "Magier" or "Floromant", "Mann" or "Frau". Example: VaelMitspieler Magier Mann */
	UFUNCTION(Exec)
	void VaelMitspieler(const FString& Class = TEXT(""), const FString& Look = TEXT(""));

	/** Puts a condition on everything the player can hurt: Wet, Burning or Frozen, for the given seconds. Example: VaelStatus Wet 5 */
	UFUNCTION(Exec)
	void VaelStatus(const FString& Status, float Duration);

	/**
	 *  Spawns creatures 8 m in front of the player: Glutkriecher, Aschharpyie, Aelteste, Prediger, Markprediger (test of the water kit), Koenigin, Waechter or Spannhornkaefer.
	 *  The count is optional (1). Example: VaelSpawn Pfuhlnatter or VaelSpawn Koenigin 2
	 */
	UFUNCTION(Exec)
	void VaelSpawn(const FString& Kind, int32 Count = 1);

	/** Lets the nearest Endgegner play one clip in a loop for 10 s: Lauern, Gang, Flug, Qual, Verhuellen or Schwanzhieb. Example: VaelEndgegnerClip Qual */
	UFUNCTION(Exec)
	void VaelEndgegnerClip(const FString& Clip);

	/** Starts the fight of the nearest Endgegner and jumps to a phase (1..3). Example: VaelEndgegnerPhase 2 */
	UFUNCTION(Exec)
	void VaelEndgegnerPhase(int32 Phase);

	/** Spawns one of every creature kind in a row far ahead and after a few seconds logs every visible engine
	 *  placeholder shape (/Engine/BasicShapes) on them, then removes them: "Platzhalter: <name>: <component> <mesh>" */
	UFUNCTION(Exec)
	void VaelPlatzhalterSuche();

	/** Every grown Pfuhlnatter of the moor lays its brood now; the count is logged */
	UFUNCTION(Exec)
	void VaelNatterBrut();

	/**
	 *  Spawns Schleimgaenger of a strain 6 m in front of the player, lying until they come near: Gruen, Honig, Kaelte, Nid, Rot
	 *  (or Zufall: rolled for the place); body Skelett, Kratzer, Waechter or Aeltester (the infested Kobolde). Example: VaelSchleimgaenger Rot 2 Waechter
	 */
	UFUNCTION(Exec)
	void VaelSchleimgaenger(const FString& Stamm = TEXT("Zufall"), int32 Count = 1, const FString& Koerper = TEXT("Skelett"));

	/** Madenwirte (slime and maggots: armour, strands, shield, maggots falling off) before the player; body as VaelSchleimgaenger.
	 *  Example: VaelMadenwirt 1 Waechter */
	UFUNCTION(Exec)
	void VaelMadenwirt(int32 Count = 1, const FString& Koerper = TEXT("Skelett"));

	/** A slime icicle of living jelly with its drips, hanging 2 m before the player (to look at it); colour Gruen, Rot, Violett, Bernstein, Tuerkis */
	UFUNCTION(Exec)
	void VaelGallert(const FString& Farbe = TEXT("Gruen"));

	/** A maggot nest in a severed ant head on the closest wall near the player */
	UFUNCTION(Exec)
	void VaelMadennest();

	/** Madenhunde (four legs made only of maggots, the maw grabs) before the player */
	UFUNCTION(Exec)
	void VaelMadenhund(int32 Count = 1);

	/** Ants taken over by the maggot mass (heavy, dragged by six legs) before the player */
	UFUNCTION(Exec)
	void VaelMadenameise(int32 Count = 1);

	/** Puts maggots on the own player (0 washes them off) */
	UFUNCTION(Exec)
	void VaelMaden(int32 Count = 6);

	/** A crawling heap of maggots a few metres away */
	UFUNCTION(Exec)
	void VaelMadenSchwarm(int32 Count = 4);

	/** Infests the own figure with a strain of the Tropfseuche (Gruen, Honig, Kaelte, Nid, Rot), "aus" washes it off */
	UFUNCTION(Exec)
	void VaelSeuche(const FString& Stamm = TEXT("Gruen"));

	/** Spawns living Kobolde 6 m in front of the player: Dieb (steals and runs), Waechter (strikes) or Zauberer (false copies, misleading signs); with 1 at the end the player first gets something to steal */
	UFUNCTION(Exec)
	void VaelKobold(const FString& Rolle = TEXT("Dieb"), int32 Count = 1, bool bBeute = false);

	/** Spawns members of the Orden der Narbe 6 m in front of the player: Pilger, Wachsmund, Prediger, Rauchtraeger,
	 *  Narbenschwester, Siegelwaechter, Beichtvater; "alle" spawns one of every rank in a row */
	UFUNCTION(Exec)
	void VaelOrden(const FString& Rang = TEXT("Wachsmund"), int32 Count = 1);

	/** Spawns creatures of the Sturmzinnen 6 m in front of the player (Tools/Sturmzinnen): Donnerbock, Grollhetzer,
	 *  Donnerwiesel, Grabhirsch, Mnemoth, Schleiermahr (Testtier = the tool test); "alle" spawns one of each in a row */
	UFUNCTION(Exec)
	void VaelSturm(const FString& Name = TEXT("Donnerbock"), int32 Count = 1);

	/** Every Sturmzinnen creature about plays one of its own clips now (Beben, Rolle, Trompeten, Steigen,
	 *  Fluegel_Strecken, Aufrichten, Kratzen, Kopfdrehen, Putzen_L, Polarlicht ...); vael.SturmZahm 1 keeps them calm */
	UFUNCTION(Exec)
	void VaelSturmAkt(const FString& Clip);

	/** Spawns Schürfameisen 6 m in front of the player: ore of the colony (Rosteisen, Salzspat, Kernerz …), how many,
	 *  1 = Ahnenpanzer (old, elite, big crystals), 1 = enslaved by the Kobolde (attacks; free ants only fight back) */
	UFUNCTION(Exec)
	void VaelAmeise(const FString& Erz = TEXT("Salzspat"), int32 Count = 3, bool bAhnenpanzer = false, bool bVersklavt = false);

	/** Spawns Erztöchter in front of the player: ore pair 1–5 (1 Schwefelkies+Funkenerz, 2 Rosteisen+Salzspat,
	 *  3 Gruenspan+Drahtsilber, 4 Blutzinnober+Siechglas, 5 Kobaltbluete+Rippenspat), count, enslaved by the Kobolde */
	UFUNCTION(Exec)
	void VaelErztochter(int32 Paar = 1, int32 Count = 1, bool bVersklavt = false);

	/** Erzmutter (boss of the Ameisenbau): spawns her in front of the player if none is there; Modus 0 asleep until a player
	 *  comes near, 1 awake, 2 torn loose at once (phase 2), 3 heart open, 4 dies (to see her death) */
	UFUNCTION(Exec)
	void VaelErzmutter(int32 Modus = 1);

	/** Makes every Distelspinne swell and burst into its swarm right now, to see the burst */
	UFUNCTION(Exec)
	void VaelDistelPlatzen();

	/** Makes an encounter director send a pack ahead of the group right now: the first that has one fitting the place, or only
	 *  those whose name contains Welche (VaelBegegnung Kueste) */
	UFUNCTION(Exec)
	void VaelBegegnung(const FString& Welche = TEXT(""));

	/**
	 *  Lays a scroll in front of the player, 3 m unless a distance in cm is given, that teaches the formula of the elements, letters as in VaelCast.
	 *  Example: VaelScroll EEE
	 */
	UFUNCTION(Exec)
	void VaelScroll(const FString& Elements, float Distance = 300.0f);

	/** Kills every creature in the level */
	UFUNCTION(Exec)
	void VaelKillAll();

	/** Hits every living creature within 30 m of the player once: damage and element (0 fire, 1 water, 2 earth, 3 air), for tests */
	UFUNCTION(Exec)
	void VaelTreffen(float Schaden = 40.0f, int32 Element = 2);

	/** Opens the nearest closed chest within 6 m of the player (walk tests: proves the hoard can be looted) */
	UFUNCTION(Exec)
	void VaelKisteOeffnen();

	/** Studies the samples of the group as if at the camp: every entry with enough samples becomes researched */
	UFUNCTION(Exec)
	void VaelStudy();

	/** Throws the save game away and starts the level from the beginning */
	UFUNCTION(Exec)
	void VaelNeuesSpiel();

	/** Writes the save game now */
	UFUNCTION(Exec)
	void VaelSpeichern();

	/** Sets a compendium entry to a stage: 0 unknown to 4 researched; "Alle" for every entry. Example: VaelResearch Glutkriecher 4 */
	UFUNCTION(Exec)
	void VaelResearch(const FString& Name, int32 Stage);

	/** Chooses the controller symbols of the HUD: Auto, Xbox or PlayStation. Example: VaelGlyphs PlayStation */
	UFUNCTION(Exec)
	void VaelGlyphs(const FString& Glyphs);

	/** Changes the weather of the region the player stands in: Klar, Regen, Sturm, Duerre or Wind. Example: VaelWeather Sturm */
	UFUNCTION(Exec)
	void VaelWeather(const FString& Weather);

	/** Adds heat, moisture or cold to the air where the player stands (Hitze, Feuchte, Kaelte) and shows what the air holds there. Example: VaelAir Feuchte 100 */
	UFUNCTION(Exec)
	void VaelAir(const FString& Kind, float Amount = 50.0f);

	/** Lets a local weather break out where the player stands: Schauer, Gewitter, Aufwind, Windfront, Nebel or Graupel. Example: VaelLocalWeather Gewitter */
	UFUNCTION(Exec)
	void VaelLocalWeather(const FString& Kind);

	/** Sets the clock to an hour (dawn 5–7, day 7–19, dusk 19–21, night 21–5). Example: VaelTime 22 */
	UFUNCTION(Exec)
	void VaelTime(float Hour);

	/** Every person goes to the place of the hour at once, even in sight (to test the day of the settlements) */
	UFUNCTION(Exec)
	void VaelTagesablauf();

	/** A gust of ash blows over the ground near the player */
	UFUNCTION(Exec)
	void VaelAschenboe();

	/** Engineer: pulls the band of the slingshot (or the bow) for the given seconds; 0 lets go (shoots at the aim). Example: VaelSpannen 0.6 */
	UFUNCTION(Exec)
	void VaelSpannen(float Seconds = 1.0f);

	/** Runs the clock this many times as fast, 1 for normal. Example: VaelTimeSpeed 30 */
	UFUNCTION(Exec)
	void VaelTimeSpeed(float Speed);

	/** Sets the corruption of the region the player stands in, 0 to 100. Creatures spawned afterwards may be marked. Example: VaelCorruption 80 */
	UFUNCTION(Exec)
	void VaelCorruption(float Corruption);

	/** Sets the personal corruption of the player, 0 to 100. Example: VaelPlayerCorruption 30 */
	UFUNCTION(Exec)
	void VaelPlayerCorruption(float Corruption);

	/** Puts on or takes off a gear effect for testing until items exist: WeatherWard or WeatherAttunement. Example: VaelGear WeatherWard */
	UFUNCTION(Exec)
	void VaelGear(const FString& Gear);

	/** Moves a quest to a step, counted from 1; a step past the last finishes it. Without arguments lists every quest. Example: VaelQuest Q2_DieBrut 3 */
	UFUNCTION(Exec)
	void VaelQuest(const FString& QuestId = TEXT(""), int32 Step = 0);

	/** Awakens the Mark for the group as in Act III: the fifth element can be chosen and Mark formulas cast */
	UFUNCTION(Exec)
	void VaelAwakenMark();

	/** Seals the Mark source closest to the player, until the offering and its guardian exist */
	UFUNCTION(Exec)
	void VaelSealSource();

	/** Puts materials into the bag of the player, named like their asset without DA_Material_. Example: VaelMaterial Nidkristall 5 */
	UFUNCTION(Exec)
	void VaelMaterial(const FString& Name, int32 Count = 1);

	/** Drops a material as loot on the ground before every player, like a creature would; "alle" drops the four loot items of the kit. Example: VaelLoot Nidtrunk */
	UFUNCTION(Exec)
	void VaelLoot(const FString& Name, int32 Count = 1);

	/** Lets the Mondtropfen of every great Mondtraufe ripen at once, to try picking them */
	UFUNCTION(Exec)
	void VaelMondtraufeReif();

	/** Teleports the player onto the bank before a great Mondtraufe (1 or 2), where it can be picked; VaelTeleport there would land in its tree */
	UFUNCTION(Exec)
	void VaelMondtraufe(int32 Number = 1);

	/** Drops an item for the player at their feet: a rarity (Gewoehnlich, Magisch, Selten) rolls one, otherwise the item asset without DA_Item_. Example: VaelItem Sturmmantel */
	UFUNCTION(Exec)
	void VaelItem(const FString& Name);

	/** Shows the equipment, backpack and the totals of the worn properties on screen, until the inventory screen exists */
	UFUNCTION(Exec)
	void VaelInventory();

	/** Puts on the item from the given field of the backpack, counted from 1. Example: VaelEquip 1 */
	UFUNCTION(Exec)
	void VaelEquip(int32 BackpackField);

	/** Lets a health and a mana moth rise on either side of the player, just out of reach */
	UFUNCTION(Exec)
	void VaelFalter();

	/** Plays the recharge glow on the player as if a moth had just landed: 0 health, 1 mana */
	UFUNCTION(Exec)
	void VaelAufladen(int32 Mana = 0);

	/** Sets the Keimpelz pelt of every Floromant to this share (0 to 1), to watch it empty and grow back in the HUD */
	UFUNCTION(Exec)
	void VaelKeimpelz(float Share = 0.3f);

	/** Every Floromant: corruption in percent, hands laid on in shadow form (0 none, 1 left, 2 both) and the path (l, s, z, or empty to keep) */
	UFUNCTION(Exec)
	void VaelNid(float Percent = 50.0f, int32 ShadowHands = 0, const FString& Way = TEXT(""));

	/** Keimgeflecht page: moves the selection (right, down) and presses the button when Press is 1. Example: VaelKeim 1 0 1 */
	UFUNCTION(Exec)
	void VaelKeim(int32 Right = 0, int32 Down = 0, int32 Press = 0);
};
