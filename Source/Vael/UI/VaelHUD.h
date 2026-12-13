// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Compendium/VaelCompendiumEntry.h"
#include "Items/VaelItemTypes.h"
#include "Magic/VaelElementTypes.h"
#include "UI/VaelUISettings.h"
#include "VaelHUD.generated.h"

enum class EVaelArtKey : uint8;
class AVaelCharacter;
class AVaelPlayerController;
class UFont;
class UVaelFormula;
class UVaelGrimoireSubsystem;
class UVaelWorldMap;
class UTexture2D;
struct FCompositeFont;
struct FVaelQuestProgress;
struct FVaelQuestStep;
enum class EVaelWay : uint8;
struct FSlateFontInfo;

/**
 *  HUD of the shared screen, drawn by the first local player for everybody, like the browser prototype:
 *  one panel per player at the bottom with health, mana, element legend in the symbols of the player's device,
 *  element queue and quick slots; a health bar for a boss at the top, notices below it,
 *  small health bars over hurt creatures and the grimoire while a player has it open;
 *  in the top right corner the mini map of the level, below it the region and the quests; the big map while a player has it open.
 *  Drawn with the canvas only, no widget assets needed.
 */
UCLASS()
class AVaelHUD : public AHUD
{
	GENERATED_BODY()

public:

	/** Draws everything */
	virtual void DrawHUD() override;

	/** Lets the panel of a player show the look of another class, like "Tamer"; empty for the own class */
	static void SetPanelPreview(const UObject* WorldContext, int32 PlayerSlot, const FString& ClassName);

protected:

	/** Initialization */
	virtual void BeginPlay() override;

	/** Cleanup */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Width of a player panel at HUD scale 1 */
	UPROPERTY(EditAnywhere, Category="Layout", meta = (ClampMin = 100))
	float PanelWidth = 380.0f;

	/** Height of a player panel at HUD scale 1 */
	UPROPERTY(EditAnywhere, Category="Layout", meta = (ClampMin = 50))
	float PanelHeight = 142.0f;

	/** Width of the grimoire at HUD scale 1 */
	UPROPERTY(EditAnywhere, Category="Layout", meta = (ClampMin = 200))
	float GrimoireWidth = 820.0f;

	/** Rows of the grimoire visible at once */
	UPROPERTY(EditAnywhere, Category="Layout", meta = (ClampMin = 3))
	int32 GrimoireVisibleRows = 11;

private:

	/** Albruns Wurzelpfad: the root tunnel over the whole screen while the group travels (VaelHUDTunnel.cpp) */
	void DrawRootTunnel();

	/** The list of awake Wurzelpfade of whoever stands at an arch with it open (AVaelWurzelpfad) */
	void DrawRootChoice(const TArray<const AVaelPlayerController*>& PlayerControllers);

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> TunnelTexture;

	/** Shows newly learned formulas as notices */
	void OnFormulaLearned(const UVaelFormula* Formula, const FText& Reason);

	// Parts of the HUD
	void DrawPlayerPanel(const AVaelPlayerController* PlayerController, const AVaelCharacter* Player, float X, float Y, float Width, float Height);
	void DrawBossBar(float& InOutTop);
	void DrawNotices(float Top);
	void DrawCreatureHealthBars();

	/** Red edges of the screen: brighter on the side a blow came from, a slow dark pulse while the first player's health is low */
	void DrawHurtEdges();
	void DrawGrimoire(const AVaelPlayerController* PlayerController);

	/** Draws the menu, on its way up out of the floating book while that has just opened */
	void DrawGrimoireReveal(const AVaelPlayerController* PlayerController);

	/** Shows over chests and other usable things which button uses them, for every player close enough */
	void DrawInteractPrompts(const TArray<const AVaelPlayerController*>& PlayerControllers);

	/** Shows above every mage what their queued elements add up to: the name of the formula in the color of its element, or that it is unknown or sealed */
	void DrawFormulaNames(const TArray<const AVaelPlayerController*>& PlayerControllers);

	/** Draws the material bag of the player next to the open grimoire */
	void DrawMaterialBag(const AVaelCharacter* Player, float PanelLeft, float PanelTop, float PanelWidthOnScreen, float PanelHeightOnScreen);

	/** Draws the page names of the menu and the buttons that switch between them, right aligned */
	void DrawMenuTabs(const AVaelPlayerController* PlayerController, float Right, float Y);

	/** Name, properties and comparison of an item on a page of the grimoire; T scales the text with the book */
	void DrawItemDetails(const class UVaelInventory* Inventory, const struct FVaelItem& Selected, bool bFromBackpack, float X, float Y, float Width, float T);

	/** One field of the material bag: icon (or a disc in its color), a frame and shimmer in the color of its rarity, its way sign and count */
	void DrawBagField(const struct FVaelMaterialStack& Stack, const FVector2D& Center, float Half, float T, float Pulse);

	/** The ground of a field in the bag: dark, with the colour of the thing's group glowing behind its middle */
	void DrawGroupBackdrop(const FVector2D& Center, float Half, const FLinearColor& GroupColor);

	/** Small sign of a way: sun for light, crescent for shadow, half and half for twilight, nothing for neutral */
	void DrawWaySign(EVaelWay Way, const FVector2D& Center, float Radius);

	/** Tooltip of a material in the bag: name, category, rarity, element, way and description */
	void DrawMaterialDetails(const struct FVaelMaterialStack& Stack, float X, float Y, float Width, float T);

	static FText GetElementName(EVaelElement Element);

	/** Draws the inventory page of the menu: equipment, backpack and the selected item compared with what it would replace */
	void DrawInventory(const AVaelPlayerController* PlayerController);

	/** Draws the compendium page of the menu: the three books, their entries and what the group knows about the selected one */
	void DrawCompendium(const AVaelPlayerController* PlayerController);

	/** The page of the quests in the grimoire: open quests with their steps, then the finished ones */
	void DrawQuestLog(const AVaelPlayerController* PlayerController);

	/** The mage's painted menus (Boris 18.11., VaelHUDMage.cpp): the formula page and the quests in the painted menu frame */
	void DrawMageFormulas(const AVaelPlayerController* PlayerController);
	void DrawMageQuestLog(const AVaelPlayerController* PlayerController);

	/** Whether a player sees the mage's painted menus: the mage, and the classes without menus of their own */
	bool UsesMageMenus(const AVaelCharacter* Player) const;

	/** A painted sign of /Game/Vael/UI/HUD/Zauber by name (T_Zauber_<Name>), null if there is none; and the one of a formula */
	UTexture2D* GetSpellPicture(FName Name);
	UTexture2D* GetFormulaPicture(const UVaelFormula* Formula);

	/** An objective with its count, like "Glutkriecher besiegen 3/6" */
	static FText GetQuestObjectiveLine(const FVaelQuestStep& Step, const FVaelQuestProgress& Progress);

	/** Page of a trader: goods, prices, the purse and what the bag holds of each */
	void DrawShop(const AVaelPlayerController* PlayerController);

	/** The witch's kitchen at the root table of a refugium: tabs of the Rezeptbuch, recipes, the chosen combination (VaelHUDBrewing.cpp) */
	void DrawBrewing(const AVaelPlayerController* PlayerController);

	/** The engineer's building page at the workbench or the field box (VaelHUDCrafting.cpp) */
	void DrawCrafting(const AVaelPlayerController* PlayerController);

	/** Its Mischen tab: materials, picked parts, the hint of the last try (goal 14.11.) */
	void DrawCraftMix(const AVaelPlayerController* PlayerController, float Left, float Top, float Width, float Height, float BodyTop);

	/** The sketchbook of the engineer (craft tab Ideen, goal 16.11.): ideas he has had, riddles of those still hidden */
	void DrawCraftIdeas(const AVaelPlayerController* PlayerController, float Left, float Top, float Width, float Height, float BodyTop);

	/** The engineer's Werkrolle (UI/VaelHUDWerkrolle.cpp) */
	void DrawWerkrolle(const AVaelPlayerController* PlayerController);

	/** The seed choice of a bed of a refugium (VaelHUDBrewing.cpp) */
	void DrawSowing(const AVaelPlayerController* PlayerController);

	/** A round vial with its liquid; Glow lights a soft halo of the liquid around it */
	void DrawFlask(const FVector2D& Center, float Size, const FLinearColor& Liquid, float Glow);

	/** One field of a combination: picture in a gold frame, what the bag holds of it against what is needed */
	void DrawIngredientField(const class UVaelMaterial* Material, const FVector2D& Center, float Half, int32 Have, int32 Need, float T);

	/** Page of class and body: mage or Floromant, man or woman */
	void DrawHeroPage(const AVaelPlayerController* PlayerController);

	/** Kinds of menu windows: parchment for knowledge, dark iron for the system, the class material for the character */
	enum class EVaelWindow : uint8 { Parchment, Iron, Class };

	/** Background of a menu window in its material; a dark box while the material is missing. In the engineer's menu the
	 *  parchment becomes his workshop window (DrawEngineerWindow) */
	void DrawWindow(EVaelWindow Kind, float X, float Y, float Width, float Height, const class AVaelPlayerController* PlayerController);

	/** The engineer's menu window (UI/VaelHUDToolbox.cpp, Boris 17.11.): red work leather on dark iron, a brass edge with rivets,
	 *  iron brackets on the corners and a gear with a coal over the top, like his HUD frame */
	void DrawEngineerWindow(float X, float Y, float Width, float Height);

	static FLinearColor WithAlphaOf(FLinearColor Color, float Alpha);

	/** A gear lying flat: toothed rim, hub and, if Ember, a coal in the middle */
	void DrawGear(const FVector2D& Center, float Radius, int32 Teeth, const FLinearColor& Color, bool bEmber);

	/** The lid of the engineer's toolbox (UI/VaelHUDToolbox.cpp, Boris 17.11.): the Glutzeichnung of his armour on the soot
	 *  plate, the five tiles of the places like Diablo with a line from each to its piece on the drawing, the belt below.
	 *  At places a point of the picture in its scene units */
	void DrawToolboxLid(const AVaelPlayerController* PlayerController, TFunctionRef<FVector2D(float, float)> At, float Unit, float T);

	/** The first tab of the toolbox: the pieces he does not wear in the compartments, the picked one (on a tile or in a
	 *  compartment) on the manual with its big picture, like at the smith in Monster Hunter */
	void DrawToolboxArmor(const AVaelPlayerController* PlayerController, TFunctionRef<FVector2D(float, float)> At, float Unit, float T);

	/** The picture of an armour piece, None for pieces without one */
	UTexture2D* GetArmorPicture(const struct FVaelGear& Piece) const;

	/** Instances of the window materials, by kind */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UMaterialInstanceDynamic>> WindowMaterials;

	/** Keeps one panel widget per player; returns false while WBP_SpielerHUD is missing, then the old panels are drawn */
	bool SyncPlayerWidgets(const TArray<const class AVaelPlayerController*>& PlayerControllers);

	/** Panel widgets of the players */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UVaelPlayerHUDWidget>> PlayerWidgets;

	/** Middle of the panel of a Floromant: the seeds on their buttons, the picked one and the plants standing */
	void DrawSeedLegend(const AVaelPlayerController* PlayerController, const AVaelCharacter* Player, float CenterX, float Y, float InnerWidth);

	/** The engineer instead of elements: weapon and reload, the shot, the device (VaelHUDEngineer.cpp) */
	void DrawEngineerWheel(const AVaelPlayerController* PlayerController);

	/** The moment of an idea: a brass card over his panel with the sketch of the thought (goal 16.11.) */
	void DrawEngineerIdea(const AVaelPlayerController* PlayerController);
	void DrawEngineerLegend(const AVaelPlayerController* PlayerController, const AVaelCharacter* Player, float CenterX, float Y, float InnerWidth);

	/** Draws a closed book of the compendium series: cover in its color, strap and seal; lit if it is the open one */
	void DrawBookCover(EVaelCompendiumBook Book, float X, float Y, float Width, float Height, bool bLit);

	/** Draws the focus circle of every raised spyglass and how far the creatures in it have been watched */
	void DrawObservation(const TArray<const AVaelPlayerController*>& PlayerControllers);

	/** Rings under the enemies the players aim is locked on, in the color of each player */
	void DrawAimTargets(const TArray<const AVaelPlayerController*>& PlayerControllers);

	/** Draws text broken into lines no wider than the width; returns the Y below the last line */
	float DrawWrappedLabel(const FText& Text, float X, float Y, float PixelHeight, const FLinearColor& Color, float MaxWidth);

	/** Draws the names of the people in the level and a "!" over those with news */
	void DrawNpcMarkers();

	/** Draws the dialogue a player is reading */
	void DrawDialogue(const AVaelPlayerController* PlayerController);

	/** Name of an equipment place, like "Brust" */
	static FText GetEquipSlotName(EVaelEquipSlot EquipSlot);

	/** Name of the place an item is worn at */
	static FText GetItemSlotName(EVaelItemSlot Slot);

	/** Region box with name, weather and corruption at the top right, from Top down; returns the Y below it */
	float DrawRegionInfo(float Top);

	/** Die Waage: one balance bar with its three zones, the twilight band, a marker that flares (Flare 0..1) and an arrow for the drift (VaelHUDBalance.cpp) */
	void DrawBalanceBar(const FText& Label, float Value, float X, float Y, float Width, float Height, float Flare, float FlareDelta, float Drift);

	/** A jar of the Floromant's herbarium in the inventory: glass, the thing inside, a cork */
	void DrawBagJar(const struct FVaelMaterialStack& Stack, const FVector2D& Center, float Half, float T);

	/** The belt of potions in the game, bottom right */
	void DrawBelt(const class AVaelCharacter* Player);

	/** The page of the root board of a refugium: both balances, the beds and what they do, how to sink and rise (VaelHUDBalance.cpp) */
	void DrawBoard(const AVaelPlayerController* PlayerController);

	/** The balance of a player with its flare from the last change; returns the bottom */
	float DrawPlayerBalance(const AActor* Player, const FText& Label, float X, float Y, float Width);

	/** The open quests under the region box, main story first */
	void DrawQuestTracker(float Top);

	/** Where and how a map is drawn: the world point in the middle, its place on screen, the scale and the screen directions in the world */
	struct FMapView
	{
		FVector2D Center = FVector2D::ZeroVector;
		FVector2D Origin = FVector2D::ZeroVector;
		float PixelsPerCm = 1.0f;
		/** World direction of screen up (the camera looks along it) and of screen right */
		FVector2D Up = FVector2D(1.0f, 0.0f);
		FVector2D Right = FVector2D(0.0f, 1.0f);

		FVector2D ToScreen(const FVector2D& World) const;
		FVector2D ToWorld(const FVector2D& Screen) const;
	};

	/** The map of this level, null if the level has none (Project Settings > Vael UI > Level Maps) */
	const UVaelWorldMap* GetLevelMap();

	/** Map view turned like the camera, so up on the map is up on the screen */
	FMapView MakeMapView(const FVector2D& Center, const FVector2D& Origin, float PixelsPerCm) const;

	/** The mini map in the top right corner, centred on the group; returns the Y below it, or the top if the level has no map */
	float DrawMiniMap(const TArray<const AVaelPlayerController*>& PlayerControllers, float Top);

	/** The whole map of the level over the screen, with the names of the places, while a player has it open */
	void DrawBigMap(const AVaelPlayerController* PlayerController, const TArray<const AVaelPlayerController*>& PlayerControllers);

	/** The big map on the painted picture: north up, not turning; places, camps and players pinned on it through the anchors */
	void DrawPaintedBigMap(const AVaelPlayerController* PlayerController, const TArray<const AVaelPlayerController*>& PlayerControllers,
		const UVaelWorldMap* Map, UTexture2D* Painted, const FVector2D& PanelMin, const FVector2D& PanelMax);

	/** Draws the part of the map picture (or another picture over the same square, like the fog) under the four screen corners (clockwise) */
	void DrawMapPicture(const FMapView& View, const FVector2D (&Corners)[4], float Alpha, UTexture2D* Texture = nullptr);

	/** Lifts the fog round the players and brings the fog picture up to date */
	void UpdateMapFog(const TArray<const AVaelPlayerController*>& PlayerControllers);

	/** The fog over the map, one pixel per fog cell; null on maps without fog */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> FogTexture;

	/** The same fog bent onto the painted world map, if the level map has one */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> PaintedFogTexture;

	uint32 FogTextureVersion = 0;
	double NextFogUpload = 0.0;

	/** Players as arrows in their colours, people with news and safe camps; with a box, markers outside it are left off or, players, kept at its edge */
	void DrawMapMarkers(const FMapView& View, const TArray<const AVaelPlayerController*>& PlayerControllers, float MarkerScale, const FBox2D* Clip);

	/** Name of the button that opens the map, for the device */
	static FText GetMapButtonName(EVaelInputGlyphs Glyphs);
	void DrawCombatTexts();
	void DrawWeather();

	// Element symbols
	void DrawElementButton(EVaelInputGlyphs Glyphs, EVaelElement Element, const FVector2D& Center, float Radius, float Alpha = 1.0f);
	void DrawButtonSymbol(EVaelInputGlyphs Glyphs, EVaelElement Element, const FVector2D& Center, float Radius, const FLinearColor& Color);
	void DrawQuickSlotLabel(EVaelInputGlyphs Glyphs, int32 SlotIndex, const FVector2D& Center, float Size, const FLinearColor& Color);

	// Shapes
	void DrawBox(float X, float Y, float Width, float Height, const FLinearColor& Color);
	void DrawFrame(float X, float Y, float Width, float Height, const FLinearColor& Color, float Thickness = 1.0f);
	void DrawDisc(const FVector2D& Center, float Radius, const FLinearColor& Color);
	void DrawRing(const FVector2D& Center, float Radius, const FLinearColor& Color, float Thickness, bool bDashed = false);
	void DrawOrb(const FVector2D& Center, float Radius, float Fill, const FLinearColor& FillColor, const FLinearColor& BackColor, const FText& Value);
	void DrawPolygon(const TArray<FVector2D>& Points, const FLinearColor& Color);
	void DrawSegment(const FVector2D& Start, const FVector2D& End, const FLinearColor& Color, float Thickness);

	/** Draws text with its top at Y. Alignment: 0 left of X, 0.5 centered on X, 1 right of X. Shortens the text to the maximum width. */
	void DrawLabel(const FText& Text, float X, float Y, float PixelHeight, const FLinearColor& Color, float Alignment = 0.0f, float MaxWidth = 0.0f);

	/** Like DrawLabel, in the title font (IM Fell English SC) */
	void DrawTitle(const FText& Text, float X, float Y, float PixelHeight, const FLinearColor& Color, float Alignment = 0.0f, float MaxWidth = 0.0f);

	/** Width of a text at the given height in pixels */
	float MeasureLabel(const FText& Text, float PixelHeight);

	/** Text scale for a font height in pixels */
	float GetTextScale(float PixelHeight) const;

	/** Name of a button for the device: cast, grimoire */
	static FText GetCastButtonName(EVaelInputGlyphs Glyphs);
	static FText GetGrimoireButtonName(EVaelInputGlyphs Glyphs);
	static FText GetElementButtonName(EVaelInputGlyphs Glyphs, EVaelElement Element);
	static FText GetDeviceName(EVaelInputGlyphs Glyphs);

	UVaelGrimoireSubsystem* GetGrimoire() const;

	/** Pixels per HUD unit for the current canvas */
	float UiScale = 1.0f;

	/** Size of the menu page when it starts to grow out of the floating book, and whether full-screen boxes are skipped meanwhile */
	static constexpr float GrimoireRevealStartScale = 0.08f;
	bool bMenuBackdropHidden = false;

	/** Font used for all text while the font faces below are missing */
	UPROPERTY(Transient)
	TObjectPtr<UFont> Font;

	/** Text and title fonts of the painted HUD (Alegreya Sans, IM Fell English SC): sharp at every size, unlike the scaled engine font */
	TSharedPtr<const FCompositeFont> TextFont;
	TSharedPtr<const FCompositeFont> TitleFont;

	/** Keeps the loaded font faces */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> FontFaces;

	/** Font of the runtime font cache: canvas text drawn with a Slate font still needs a font of that cache type */
	UPROPERTY(Transient)
	TObjectPtr<UFont> RuntimeFont;

	/** True while DrawTitle draws */
	bool bTitleText = false;

	/** Slate font for a text height in pixels, in the title font while bTitleText is set */
	FSlateFontInfo GetSlateFont(float PixelHeight) const;

	/** Map of the level and its picture, looked up once */
	UPROPERTY(Transient)
	TObjectPtr<UVaelWorldMap> LevelMap;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> MapPicture;

	/** The painted world map of the level map, if it has one, and the map it was loaded for */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> PaintedMapPicture;

	UPROPERTY(Transient)
	TObjectPtr<const UVaelWorldMap> PaintedMapOwner;

	/** The open grimoire of the inventory */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> BookPicture;

	/** The engineer's opened toolbox in its place (Boris 17.11.: his bag is no book), the same places as the grimoire */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> ToolboxPicture;

	/** The mage's painted menus (Tools/HUD/vael_tripo_magier.py): the grimoire of his inventory, the formula page, the menu frame, the HUD */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> MageInventoryPicture;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> MageFormulaPicture;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> MageMenuPicture;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> MageHudPicture;

	/** Painted signs of the elements and formulas, looked up when first drawn (null where none is painted) */
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UTexture2D>> SpellPictures;

	/** The pieces of the Schwarzglut set by EVaelArmorPlace (Tools/Ingenieur/vael_glutpanzer_bilder.py), and its Glutzeichnung */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> ArmorPictures;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> BlueprintPicture;

	/** 26.11.: the pictures of every Tripo set by "<Set>[2]_<Piece>" (Aschenjaeger, Aschenjaeger2, Schwarzglut2 = Glutkrone), loaded when first shown */
	UPROPERTY(Transient)
	mutable TMap<FString, TObjectPtr<UTexture2D>> SetPictures;
	UTexture2D* GetSetPicture(FName Set, int32 Stage, const TCHAR* Piece) const;

	/** The painted frames of the fields of the bag by rarity (Tools/HUD/vael_hud_gemalt.py, item_frame): iron, steel, gold,
	 *  black iron with embers, copper; their opening is 0.8 of the picture */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> ItemFrames;

	/** Signs of the items by EVaelItemSlot */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> ItemIcons;

	/** Pictures of the Keimgeflecht (/Game/Vael/UI/Keimgeflecht, made by Scripts/CreateKeimgeflechtKit.py), loaded when first drawn */
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UTexture2D>> KeimPictures;

	/** A picture of the Keimgeflecht by name, null if it is missing */
	UTexture2D* GetKeimPicture(FName Name);

	/** The Floromant's Keimgeflecht page: herbarium, strand with the wheel capsules, the plate of a plant with its Erbanlagen */
	void DrawKeimgeflecht(const AVaelPlayerController* PlayerController);

	/** A limb of the Adernbaum (VaelHUDAdernbaum.cpp), and the sign of a button an art lies on */
	void DrawAdernbaum(const AVaelPlayerController* PlayerController);
	void DrawAstKey(EVaelInputGlyphs Glyphs, EVaelArtKey Key, const FVector2D& Center, float Radius, const FLinearColor& Color);

	/** Motion of the Keimgeflecht: when the chosen glass started to swing, when the carried plant was taken, when an Erbanlage
	 *  bloomed (by plant and tier) and which one each tier had last time */
	int32 KeimSwingCard = INDEX_NONE;
	float KeimSwingTime = -10.0f;
	int32 KeimCarried = INDEX_NONE;
	float KeimCarryTime = -10.0f;
	TMap<FString, int32> KeimSeenGenes;
	TMap<FString, float> KeimBloomTimes;
	/** Labels get a dark drop shadow (off for ink written on the parchment of the Keimgeflecht) */
	bool bLabelShadow = true;

	/** How fast the two strands of the Keimgeflecht wind round each other (radians per second) */
	static constexpr float KeimStrandSpin = 0.3f;

	/** The two strands of the Keimgeflecht, drawn live so they wind round each other: living wood and shadow root as bark
	 *  bands, between them even dotted rungs, leaves on the light strand */
	void DrawKeimStrand(float OX, float K, float Time);

	/** When the page was opened (the vines grow out of the frame then) and last drawn */
	float KeimOpenTime = -10.0f;
	float KeimLastDraw = -10.0f;

	/** The living vines round the frame of the Keimgeflecht: they grow in when the page opens, slither slowly, their leaves
	 *  nod, their tendrils curl and uncurl, shoots hang from the top and swing */
	void DrawKeimVines(float OX, float K, float Time);

	bool bLevelMapLookedUp = false;

	/** The map of the level and, inside a bounded indoor place (the caves inside L_Vael), that place's own map */
	UPROPERTY(Transient)
	TObjectPtr<UVaelWorldMap> WholeLevelMap;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> WholeLevelPicture;

	TWeakObjectPtr<const AActor> MapPlace;

	/** Height of the font at scale 1, in pixels */
	float FontBaseHeight = 1.0f;

	/** Handle of the grimoire delegate */
	FDelegateHandle FormulaLearnedHandle;
};
