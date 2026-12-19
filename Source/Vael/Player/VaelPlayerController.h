// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Magic/VaelElementTypes.h"
#include "UI/VaelUISettings.h"
#include "VaelPlayerController.generated.h"

/** Pages of the menu that pauses the game */
UENUM(BlueprintType)
enum class EVaelMenuPage : uint8
{
	/** The grimoire of the group: formulas and quick slots */
	Formulas,
	/** Equipment and backpack of the player */
	Inventory,
	/** Albrun's compendium of creatures, plants and stones */
	Compendium,
	/** The quests of the group */
	Quests,
	/** Class and body of the player: mage or Floromant, man or woman */
	Hero,
	/** A trader's goods, only reached by talking to the trader; not part of the page ring */
	Shop,
	/** The witch's kitchen at the root table of a refugium: brewing potions; only reached at the table */
	Brew,
	/** A bed of a refugium: picking the seed to sow in it; only reached at the bed */
	Sow,
	/** The root board of a refugium: Die Waage of the player and the region, what the beds do; only reached at the board */
	Board,
	/** The Floromant's Keimgeflecht (2026-11-04): herbarium, plant wheel and the plate of a plant with its Erbanlagen; it takes
	 *  the place of the formulas in her page ring */
	Keimgeflecht,
	/** The engineer's building (2026-11-08): weapons, shots, devices, armour; the workbench has all, the field box by a campfire
	 *  only shots and devices; only reached there */
	Craft,
	/** The engineer's Werkrolle (goal 8.11. evening): the leather tool roll with a pocket for every kind of shot and device;
	 *  readying them from the backpack, field crafting, laying a shot into the weapon. It takes the place of the formulas */
	Werkrolle,
	/** A limb of the Adernbaum of the Floromant (2026-12-13), beside her Keimgeflecht */
	Adernbaum
};

/** Where the selection of the Adernbaum stands: the knot (index into UVaelAdernbaumComponent's net), and whether the whole net shows */
USTRUCT()
struct FVaelAstCursor
{
	GENERATED_BODY()

	int32 Knot = 0;
	bool bOverview = false;
};

/** Where the selection of the Keimgeflecht stands: herbarium cards, wheel capsules on the strand, or Erbanlagen on the plate */
UENUM(BlueprintType)
enum class EVaelKeimZone : uint8
{
	Herbarium,
	Wheel,
	Genes,
	/** The crosses at the foot of the plate, where a grown pair's Drachenerbe blooms (2026-11-19) */
	Crosses
};

/** The selection of the Keimgeflecht page */
USTRUCT(BlueprintType)
struct FVaelKeimCursor
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Keimgeflecht")
	EVaelKeimZone Zone = EVaelKeimZone::Herbarium;

	/** Card of the herbarium (index in the repertoire), capsule of the wheel, tier and option of the Erbanlagen */
	UPROPERTY(BlueprintReadOnly, Category="Keimgeflecht")
	int32 Card = 0;
	/** First row of jars the shelf shows */
	int32 ShelfRow = 0;

	UPROPERTY(BlueprintReadOnly, Category="Keimgeflecht")
	int32 Capsule = 0;

	UPROPERTY(BlueprintReadOnly, Category="Keimgeflecht")
	int32 Tier = 0;

	UPROPERTY(BlueprintReadOnly, Category="Keimgeflecht")
	int32 Option = 0;

	/** Medallion of the crosses row on the plate (index into UVaelFloromantComponent::GetPlateCrosses) */
	UPROPERTY(BlueprintReadOnly, Category="Keimgeflecht")
	int32 Cross = 0;

	/** The plant (index in the repertoire) taken from the herbarium to be set into a capsule, -1 while none is carried */
	UPROPERTY(BlueprintReadOnly, Category="Keimgeflecht")
	int32 Carried = -1;

	/** The plant whose plate is shown (index in the repertoire), and whether its shadow side is turned up */
	UPROPERTY(BlueprintReadOnly, Category="Keimgeflecht")
	int32 PlatePlant = 0;

	UPROPERTY(BlueprintReadOnly, Category="Keimgeflecht")
	bool bShadowSide = false;
};

enum class EVaelArtKey : uint8;
class AVaelSharedCamera;
class UVaelAutoAimComponent;
class UVaelFormula;
class UVaelShop;
class AVaelRefugiumClutch;
class AVaelWurzelpfad;
class UVaelQuest;
class UInputMappingContext;
class UInputAction;
struct FInputActionValue;

/**
 *  Player controller for direct twin-stick style controls.
 *  Left stick or WASD moves, right stick or mouse aims, the character turns towards the aim direction.
 *  Face buttons or 1-4 queue elements, right trigger or left click casts them.
 *  Each class plays differently: the shared controls (IMC_VaelPlayer) carry the layout of the class played (IMC_Magier or IMC_Floromant).
 *  Input actions and their key mappings are created in code, no input assets are needed.
 */
UCLASS()
class AVaelPlayerController : public APlayerController
{
	GENERATED_BODY()

	/** Soft lock on enemies while aiming with a gamepad */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UVaelAutoAimComponent> AutoAim;

protected:

	/** Stick deflection below which gamepad input is ignored */
	UPROPERTY(EditAnywhere, Category="Input", meta = (ClampMin = 0, ClampMax = 0.9))
	float StickDeadZone = 0.25f;

	/** Time the leave button has to be held until a co-op player leaves, in seconds */
	UPROPERTY(EditAnywhere, Category="Input", meta = (ClampMin = 0))
	float LeaveHoldTime = 1.0f;

	/** Mouse movement in pixels that switches aiming from the stick to the mouse */
	UPROPERTY(EditAnywhere, Category="Input", meta = (ClampMin = 0))
	float MouseAimThreshold = 3.0f;

	/** MappingContext */
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	/** Move Input Action for WASD */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveKeyboardAction;

	/** Move Input Action for the left stick */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveGamepadAction;

	/** Aim Input Action for the right stick */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> AimStickAction;

	/** Dodge Input Action */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DodgeAction;

	/** Leave co-op Input Action */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LeaveAction;

	/** Queue Element Input Actions: fire, water, earth, air, Mark */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> ElementActions;

	/** Cast the queued elements Input Action */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CastAction;

	/** Discard the queued elements Input Action */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ClearQueueAction;

	/** Interact Input Action: use a chest or another thing close by */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InteractAction;

	/** Drink a healing potion Input Action: Q; on the gamepad L1 / LB drinks while no element is queued */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PotionAction;

	/** Cast a quick slot Input Actions: Z, X, C, V and the d-pad up, right, down, left */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> QuickSlotActions;

	/** Open and close the grimoire Input Action */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> GrimoireAction;

	/** Open and close the big map Input Action: View / Create button or M */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MapAction;

	/** Mapping context active while the grimoire is open, above the game controls */
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MenuMappingContext;

	/** Move the selection in a menu Input Action */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MenuNavigateAction;

	/** Move the selection sideways in the inventory Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> MenuNavigateSideAction;

	/** Switch the right page of the inventory between backpack and bag Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	TObjectPtr<UInputAction> MenuBagAction;

	/** Close a menu Input Action */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MenuCloseAction;

	/** Put the selected formula on a quick slot Input Actions, same keys as the quick slots */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> MenuAssignActions;

	/** Switch the menu page Input Action: L1 / R1 (LB / RB), Q / E */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MenuPageAction;

	/** Confirm in the menu Input Action: Cross / A, Enter, Space */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MenuConfirmAction;

	/** Open the page of class and body Input Action: K */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> HeroAction;

	/** Open the inventory Input Action: I */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InventoryAction;

	/** Spyglass Input Action, held: left stick click or F */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SpyglassAction;

	/** Controls only the mage has (elements, casting, quick slots, potion, interact, dodge, grimoire, spyglass); the classes without own controls use them too */
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MageMappingContext;

	/** Controls of the Floromant, a layout of its own: the hands fire, take root as towers and get their plants from the seed belt */
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> FloromantMappingContext;

	/** Floromant: fire the left / right hand while held (L1 / R1, left / right mouse button) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FireLeftAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FireRightAction;

	/** Floromant: cross both hands while both fire (Cross, Space); tapped a fast shot, held a charged one */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CrossAction;

	/** Floromant: the left / right hand takes root as a tower (L2 / R2, Q / E); both together are the Ruf des Gartens */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> TowerLeftAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> TowerRightAction;

	/** Floromant: page up / down through the seed belt (d-pad up / down tapped, mouse wheel) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> BeltUpAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> BeltDownAction;

	/** Floromant: lay the picked plant on the left / right hand (d-pad left / right, 1 / 2) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PutLeftAction;

	/** Floromant: d-pad up held or 3 turns the medallion of the picked plant */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FlipMedallionAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PutRightAction;

	/** Floromant: reload with Keimpelz (Triangle held, R held) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ReloadAction;

	/** Floromant: the plants of both hands change sides (Triangle tapped, R tapped) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SwapAction;

	/** Floromant: take root or let go (Square, F) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RootAction;

	/** Floromant: Herbarium and repertoire (touchpad, Tab) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> HerbariumAction;

	/** Floromant: rise high or sink back (R3, Left Ctrl) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RiseAction;

	/** Floromant (2026-12-17): Triangle, the third free button of the Adernbaum, and the spyglass held on L3 (tapped, L3 turns the medallion) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SlotTriangleAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FloSpyglassAction;

	// --- Engineer (IMC_Ingenieur): fire, lay a device, turn shot, device and weapon, ignite the mines
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> EngineerMappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> EngFireAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> EngPlaceAction;

	/** The folding shield: L2 / right mouse held a little longer (tapped, they lay the device) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> EngShieldAction;

	/** Without a shield a long press still lays the device, once per press */
	bool bEngHoldPlaced = false;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> EngAmmoNextAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> EngAmmoPrevAction;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> EngAmmoSlotActions;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> EngDeviceNextAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> EngDevicePrevAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> EngWeaponAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> EngIgniteAction;

	bool bEngFireHeld = false;

	/** Floromant: healing potion (d-pad down held, H) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> FloromantPotionAction;

	/** Input Mapping Context while a dialogue is shown */
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> DialogueMappingContext;

	/** Next line of a dialogue Input Action: E, Enter, Space, left mouse button, Cross / A, L1 / LB */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DialogueContinueAction;

	/** Moves through the answers of a dialogue Input Action: W/S, arrow keys, left stick, D-pad */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DialogueSelectAction;

	/** Seconds between two steps while the selection is held in one direction */
	UPROPERTY(EditAnywhere, Category="Input", meta = (ClampMin = 0.05))
	float MenuRepeatInterval = 0.12f;

	/** Seconds after a dialogue opens before a press shows the next line */
	UPROPERTY(EditAnywhere, Category="Input", meta = (ClampMin = 0))
	float DialogueInputDelay = 0.25f;

	/** Seconds a direction has to be held before the selection starts to repeat */
	UPROPERTY(EditAnywhere, Category="Input", meta = (ClampMin = 0.05))
	float MenuRepeatDelay = 0.3f;

public:

	/** Constructor */
	AVaelPlayerController();

	/** Slot of this player (0-3), decides color and spawn spot. Assigned by the game mode. */
	int32 GetPlayerSlot() const { return PlayerSlot; }
	void SetPlayerSlot(int32 NewPlayerSlot) { PlayerSlot = NewPlayerSlot; }

	/** True for the first local player, who owns keyboard and mouse and can't leave */
	bool IsFirstLocalPlayer() const;

	/** Button symbols for the device this player used last */
	EVaelInputGlyphs GetInputGlyphs() const;

	/** Ground point under the mouse cursor while this player aims with the mouse. Returns false when aiming with a gamepad. */
	bool GetMouseAimLocation(FVector& OutLocation) const;

	/** The enemy the gamepad aim is locked on, null if there is none or this player aims with the mouse */
	AActor* GetAimTarget() const;

	/** True while this player has the grimoire open */
	bool IsGrimoireOpen() const { return bGrimoireOpen; }

	/** How far the menu has come up out of the book: 0 still waiting for the book to open, 1 fills the screen */
	float GetGrimoireReveal() const;

	/** True while this player has the big map open; the game goes on under it */
	bool IsMapOpen() const { return bMapOpen; }

	/** Opens or closes the big map; it stays shut while the grimoire is open */
	void ToggleMap();

	/** Which found camp is chosen on the open map */
	int32 GetMapCampSelection() const { return MapCampSelection; }

	/** The whole group travels to a found camp of the map (by its place in the list of found camps); false if there is none */
	bool TravelToCamp(int32 Index);

	/** Opens the list of awake Wurzelpfade at an arch (AVaelWurzelpfad): up and down choose, confirm travels, close shuts it */
	void OpenRootChoice(AVaelWurzelpfad* From);

	/** Shuts the list of Wurzelpfade */
	void CloseRootChoice();

	/** Travels to a row of the open list (and shuts it) */
	void ConfirmRootChoice(int32 Index);

	/** The arch whose list this player has open, null if none */
	AVaelWurzelpfad* GetRootChoiceFrom() const { return RootChoiceFrom.Get(); }

	/** Which destination of the open list is chosen */
	int32 GetRootChoiceSelection() const { return RootChoiceSelection; }

	/** Index of the selected formula in the grimoire, in the order of all formulas */
	int32 GetGrimoireSelection() const { return GrimoireSelection; }

	/** Page of the open menu */
	EVaelMenuPage GetMenuPage() const { return MenuPage; }

	/** Selected row of the inventory page: the ten equipment places first, then the fields of the backpack */
	int32 GetInventorySelection() const { return InventorySelection; }

	/** True while the right page of the inventory shows the bag of materials */
	bool IsMaterialBagShown() const { return BagTab > 0; }

	/** Tab of the right inventory page: 0 backpack of gear, 1 potions, 2 crystals, 3 ingredients, 4 seeds */
	int32 GetBagTab() const { return BagTab; }

	/** Selected field of the material bag, in the order of UVaelMaterialBag::GetStacks */
	int32 GetBagSelection() const { return BagSelection; }

	/** Fields per row of the material bag in the book, the same grid as the backpack */
	static constexpr int32 BagColumns = 7;

	/** The engineer's toolbox (Boris 17.11., like Diablo): its first tab is his armour. The selection of the inventory then
	 *  runs over the five tiles on the lid first (by EVaelArmorPlace), then over the compartments with the pieces he does not
	 *  wear (GetToolboxList) */
	static constexpr int32 NumToolboxTiles = 5;

	/** The built armour pieces of the engineer that lie in the toolbox, not worn: by set, then by place */
	static TArray<const struct FVaelGear*> GetToolboxList(const class UVaelEngineerComponent* Engineer);

	/** Opens the first tab of the inventory and picks a row (VaelMenue Ruestung<n>, for tests) */
	void ShowInventoryRow(int32 Row);

	/** Opens a tab of the bag on the inventory page (VaelMenue Beutel<n>, for tests): 1 potions, 2 crystals, 3 ingredients, 4 seeds */
	void ShowBagTab(int32 Tab);

	/** Switches the right page of the inventory between backpack and bag */
	void OnMenuBag();

	/** Moves the selection of the inventory through the places of the book */
	void NavigateInventory(int32 Right, int32 Down);

	/** The selection on the Keimgeflecht page of a Floromant */
	const FVaelKeimCursor& GetKeimCursor() const { return KeimCursor; }
	const FVaelAstCursor& GetAstCursor() const { return AstCursor; }

	/** Moves the selection of the Adernbaum to the nearest knot that way (also for the test command VaelAdernbaum) */
	void NavigateAst(int32 Right, int32 Down);

	/** Takes the chosen knot; on a taken plant it turns its choice, on a taken art the button it lies on */
	bool ConfirmAst();

	/** Gives the chosen knot back */
	bool ReleaseAst();

	/** Puts the selection on a knot by id */
	void SelectAst(FName Knot);

	/** The whole net or close round the selection */
	void ToggleAstOverview() { AstCursor.bOverview = !AstCursor.bOverview; }

	/** The button of an art on a pad with letters or on the keyboard */
	static FText GetArtKeyLetter(EVaelArtKey Key, EVaelInputGlyphs Glyphs);

	/** Moves the selection of the Keimgeflecht: herbarium grid, strand, Erbanlagen; across the zones from left to right */
	void NavigateKeimgeflecht(int32 Right, int32 Down);

	/** The button of the menu on the Keimgeflecht: take a plant, set it into a capsule, take an Erbanlage. True if it was used */
	bool ConfirmKeimgeflecht();

	/** Cards of the herbarium in the Keimgeflecht (3 columns, 4 rows) and capsules on its strand */
	static constexpr int32 KeimCards = 12;
	static constexpr int32 KeimShelfColumns = 3;
	static constexpr int32 KeimCapsules = 8;

	/** Cross medallions the plate shows in its row (the others are counted as "+n") */
	static constexpr int32 KeimShownCrosses = 4;

	/** Row of the compendium page the player has selected */
	int32 GetCompendiumSelection() const { return CompendiumSelection; }

	/** Row of the page of class and body the player has selected, in the order of UVaelHeroSubsystem::GetListedChoice */
	int32 GetHeroSelection() const { return HeroSelection; }

	/** Row of the shop page the player has selected */
	int32 GetShopSelection() const { return ShopSelection; }

	/** Shop open on the shop page */
	const UVaelShop* GetOpenShop() const { return OpenShop.Get(); }

	/** Opens the shop page for this player right after the current dialogue, or at once without one */
	void OpenShopAfterDialogue(const UVaelShop* Shop);

	/** Presses the confirm button of the open menu page, for tests (VaelMenuOk) */
	void PressMenuConfirm() { OnMenuConfirm(); }

	/** Presses the bag button of the inventory page (square), for tests */
	void PressMenuBag() { OnMenuBag(); }

	/** Opens the brewing page of the witch's kitchen (at the root table) */
	void OpenBrewing();

	/** Tier (tab) and row of the brewing page */
	int32 GetBrewTier() const { return BrewTier; }
	int32 GetBrewSelection() const { return BrewSelection; }

	/** Seconds since the last brew, for the little flourish on the page; large when nothing was brewed */
	float GetSecondsSinceBrew() const;

	/** Opens the seed choice for a bed of a refugium */
	void OpenSowing(AVaelRefugiumClutch* Bed);

	/** Plants the player can sow now (researched, seeds in the bag), in the order of the garden */
	TArray<FName> GetSowChoices() const;
	int32 GetSowSelection() const { return SowSelection; }
	void SetSowSelection(int32 Index) { SowSelection = FMath::Clamp(Index, 0, FMath::Max(GetSowChoices().Num() - 1, 0)); }

	/** On the seed page: the shadow form is chosen instead of the light form */
	bool IsSowingShadow() const { return bSowShadow; }

	/** True on pages that belong to a place (trader, kitchen, bed) and are not part of the page ring */
	bool IsPlacePage() const { return MenuPage == EVaelMenuPage::Shop || MenuPage == EVaelMenuPage::Brew || MenuPage == EVaelMenuPage::Sow || MenuPage == EVaelMenuPage::Board || MenuPage == EVaelMenuPage::Craft; }

	/** The engineer's page of building: at the workbench everything, at the field box only shots and devices */
	void OpenCrafting(bool bAtWorkbench, int32 StartTab = -1);
	int32 GetCraftTab() const { return CraftTab; }

	/** The pocket picked in the Werkrolle, and the pockets in their order (shots, then devices) */
	int32 GetWerkrolleSelection() const { return WerkrolleSelection; }
	static TArray<const struct FVaelGear*> GetWerkrolleList(const class UVaelEngineerComponent* Engineer);
	int32 GetCraftSelection() const { return CraftSelection; }
	bool IsCraftAtWorkbench() const { return bCraftAtWorkbench; }

	/** The pieces of one tab of the building page, in their order; with an engineer, only the formulas of shots he has found */
	static TArray<const struct FVaelGear*> GetCraftList(int32 Tab, const class UVaelEngineerComponent* Engineer = nullptr);

	/** Which tabs open where: the workbench has all, the field box by a campfire shots, devices, refining and mixing */
	static bool IsCraftTabOpen(int32 Tab, bool bAtWorkbench);

	/** The Mischen tab (goal 14.11.): the materials of formulas he has in the bag, and the ones picked for the next mix
	 *  (row 0 of the tab is "mix", the materials follow) */
	static TArray<FName> GetMixList(const class AVaelCharacter* Player);
	const TArray<FName>& GetMixPicks() const { return MixPicks; }

	/** Hint of the last mix, shown on the Mischen tab */
	FText GetMixHintText() const { return MixHint; }

	/** Test hook: like pressing confirm in the menu */
	void PressCraftConfirm() { OnMenuConfirm(); }
	void PressMenuPageForTest(float Direction);

	/** Opens the page of the root board (Die Waage) */
	void OpenBoard() { OpenGrimoire(EVaelMenuPage::Board); }
	void OpenHeroPageForTest() { OpenGrimoire(EVaelMenuPage::Hero); }

	/** What the earth button of the gamepad uses instead of queueing earth right now: something close by, outside of fights or in a safe zone; null if nothing */
	AActor* GetPadInteractTarget() const;

	/** Shows lines of a person one after the other and pauses the game, until the player has read them all. Returns false while the game is paused. */
	bool StartDialogue(const FText& Speaker, const TArray<FText>& Lines);

	/** True while this player reads a dialogue */
	bool IsInDialogue() const { return !DialogueLines.IsEmpty(); }

	/** Closes the dialogue at once, as if all lines were read, and lets the game run again */
	void EndDialogue();

	/** Name of the person speaking */
	const FText& GetDialogueSpeaker() const { return DialogueSpeaker; }

	/** The line shown right now */
	FText GetDialogueLine() const { return DialogueLines.IsValidIndex(DialogueIndex) ? DialogueLines[DialogueIndex] : FText::GetEmpty(); }

	/** After the lines of the current dialogue the player picks one of the answers of the quest's current step, or puts the decision off */
	void OfferChoiceAfterDialogue(const UVaelQuest* Quest);

	/** True while the answers of a quest are shown under the line */
	bool IsChoosing() const;

	/** Labels of the answers shown; the last one puts the decision off */
	TArray<FText> GetChoiceLabels() const;

	/** Answer the player has selected */
	int32 GetChoiceSelection() const { return ChoiceSelection; }

	/** Opens the grimoire and pauses the game. Returns false if another player has it open. */
	bool OpenGrimoire(EVaelMenuPage Page = EVaelMenuPage::Formulas);

	/** Closes the grimoire and lets the game go on */
	void CloseGrimoire();

protected:

	/** Initialization */
	virtual void BeginPlay() override;

	/** Keeps the view on the shared camera */
	virtual void OnPossess(APawn* InPawn) override;

	/** Stops listening to the cast results of the old pawn */
	virtual void OnUnPossess() override;

	/** Initialize input bindings */
	virtual void SetupInputComponent() override;

	/** Update */
	virtual void PlayerTick(float DeltaTime) override;

	/** In an open world the land streams in around the player's figure, not around the shared camera high above the group */
	virtual void GetStreamingSourceLocationAndRotation(FVector& OutLocation, FRotator& OutRotation) const override;

	/** Creates the input actions and maps them to keys */
	void CreateInputAssets();

	/** Creates the actions of the Floromant and its own layout; part of CreateInputAssets */
	void CreateFloromantInput();
	void CreateEngineerInput();

	void OnEngFire(bool bHeld);
	void OnEngPlace();
	void OnEngShield(bool bHeld);
	void OnEngAmmo(int32 Step);
	/** Keyboard 1 to 9: the endless stone, then the pockets of the Werkrolle in their order */
	void OnEngAmmoSlot(int32 SlotIndex);
	void OnEngDevice(int32 Step);
	void OnEngWeapon();
	void OnEngIgnite();
	void UpdateEngineerFire();

	/** Input handlers */
	void OnMoveKeyboard(const FInputActionValue& Value);
	void OnMoveGamepad(const FInputActionValue& Value);
	void OnAimStick(const FInputActionValue& Value);
	void OnAimStickReleased();
	void OnDodge();

	/** The dodge button let go: the engineer's Panzerkugel stops rolling on */
	void OnDodgeReleased();
	void OnLeave();
	void OnElement(EVaelElement Element);
	void OnCast();
	void OnCastReleased();
	void OnClearQueue();

	/** Keeps a held Böe jumping while the cast button stays down */
	void UpdateHeldCast();

	/** True while the cast button is down after a cast; whether the jump of the last cast has started, when it was cast, when the next may go */
	bool bCastHeld = false;
	bool bHeldJumpStarted = false;
	float HeldCastTime = 0.0f;
	float NextHeldCastTime = 0.0f;

	/** Discards queued elements, or drinks a potion on the gamepad when none are queued */
	void DiscardOrDrink();

	/** True if the player carries a seed they can sow and no fight is going on */
	bool CanStartSowing() const;

	/** Sows once the button was held long enough */
	void UpdateSowHold();

	/** The held button was let go */
	void OnSowHoldEnd();

	/** Game time at which the button that sows was pressed, negative while it is not held; and whether its tap still has to act when it is let go */
	float SowHoldStart = -1.0f;
	bool bSowHoldDeferred = false;
	void OnInteract();
	void OnPotion();
	void OnQuickSlot(int32 SlotIndex);
	void OnToggleGrimoire();

	void OnMenuNavigate(const FInputActionValue& Value);
	void OnMenuNavigateReleased();
	void OnMenuNavigateSide(const FInputActionValue& Value);

	void OnMenuClose();
	void OnMenuAssign(int32 SlotIndex);
	void OnMenuPage(const FInputActionValue& Value);
	void OnMenuConfirm();
	void OnToggleInventory();
	void OnToggleHero();

public:
	/** Where a Floromant aims on the ground: the mouse, the enemy the gamepad aim is locked on, or a few steps ahead */
	FVector GetFloromantAim() const;
protected:

	/** Puts the controls of the class the pawn plays now in place */
	void UpdateClassControls();

	/** True while the controls of the Floromant are in place, false for those of the mage; unset before the first pawn */
	TOptional<uint8> ActiveClassControls;

	/** Floromant input handlers */
	void OnFireHand(bool bLeft, bool bHeld);
	void OnCrossStarted();
	void OnCrossEnded();
	void OnTower(bool bLeft);
	void OnPageBelt(int32 Step);
	void OnPutOnHand(bool bLeft);
	void OnFlipMedallion();
	void OnSlotTriangle(bool bDown);

	/** Cross, Square or Triangle of the Floromant goes down or up: whatever knot of the Adernbaum lies on it acts. False if none does */
	bool PressSlot(EVaelArtKey Key, bool bDown);
	void OnReload();
	void OnSwapHands();
	void OnRoot();
	void OnRootReleased();

	FVaelAstCursor AstCursor;

	/** Hands a button to the art of the fire limb that lies on it; false if the button keeps its own work */
	bool UseArtKey(EVaelArtKey Key, bool bDown) const;
	void OnHerbarium();
	void OnRise(bool bPressed);

	/** True while an enemy is close: then Cross is the Kreuzschuss, otherwise it uses what is close by or sows */
	bool IsInFight() const;

	/** Which fire buttons are held (left, right), whether this press of Cross uses or sows instead of crossing, and when each
	 *  tower button was pressed (negative while none waits) */
	bool bFireHeld[2] = { false, false };
	bool bCrossUses = false;
	float TowerPressTime[2] = { -1.0f, -1.0f };

	/** Aimed towers (Boris 2026-11-19): which tower buttons are down, whether both were pressed together (the pair), whether the
	 *  pair was held long enough to aim its seed, and where the mark is */
	bool bTowerDown[2] = { false, false };
	bool bTowerChord = false;
	bool bTowerChordAimed = false;
	float TowerChordStart = -1.0f;
	FVector TowerAimAt = FVector::ZeroVector;

	/** The mark is out and steered by the right stick (Boris 2026-11-19): it moves over the ground where the stick points and
	 *  stays where it was left */
	bool bTowerAimShown = false;
	bool bTowerAimSteered = false;

	/** Where the tower mark is now: moved by the right stick, otherwise wandering out the longer it is held */
	FVector SteerTowerAim(class UVaelFloromantComponent* Floromant, float AimSeconds);

	/** A tower button let go: tapped it plants ahead, held it plants at the mark; both let go: the seed of the pair or the Turmruf */
	void OnTowerReleased(bool bLeft);

	/** Sets single towers once the wait for the other tower button is over, or calls the garden if both came */
	void UpdateTowerChord();
	void OnSpyglassRaised();
	void OnSpyglassLowered();
	void OnDialogueContinue();
	void OnDialogueSelect(const FInputActionValue& Value);

	/** Tells the players what came of a cast */
	void OnCastFinished(EVaelCastResult Result, const UVaelFormula* Formula);

	/** Warns the players that lightning cast while wet hurt the caster */
	void OnLightningBacklash(float Damage);

	/** Moves the pawn by a camera-relative input */
	void ApplyMoveInput(const FVector2D& Input);

	/** Turns a camera-relative input (X right, Y up on screen) into a world direction on the ground */
	FVector InputToWorldDirection(const FVector2D& Input) const;

	/** Turns the pawn towards mouse, right stick or move direction, in that order */
	void UpdateFacing();

	/** Finds the direction from the pawn to the ground point under the mouse cursor */
	bool GetMouseAimDirection(FVector& OutDirection) const;

	/** Makes the shared camera the view target */
	void UseSharedCamera();

	/** Returns the camera shared by all players */
	AVaelSharedCamera* GetSharedCamera() const;

	/** Slot of this player */
	int32 PlayerSlot = INDEX_NONE;

	/** Right stick deflection of this frame */
	FVector2D StickAim = FVector2D::ZeroVector;

	/** World move direction of this frame and of the last frame */
	FVector MoveDirection = FVector::ZeroVector;
	FVector PreviousMoveDirection = FVector::ZeroVector;

	/** Mouse position of the last frame */
	FVector2D LastMousePosition = FVector2D::ZeroVector;

	/** True once LastMousePosition holds a real position */
	bool bHasMousePosition = false;

	/** True if the mouse was used last, false if the gamepad was */
	bool bUsingMouseAim = false;

	/** True while this player has the grimoire open */
	bool bGrimoireOpen = false;

	/** Clock time the menu was opened, seconds it waits for the book, seconds it takes to come up out of it */
	double GrimoireOpenTime = 0.0;
	float GrimoireRevealDelay = 0.0f;
	static constexpr float GrimoireRevealSeconds = 0.28f;

	/** True while this player has the big map open */
	bool bMapOpen = false;

	/** Selected row of the grimoire */
	int32 GrimoireSelection = 0;

	/** Page of the open menu */
	EVaelMenuPage MenuPage = EVaelMenuPage::Formulas;

	/** Selected row of the inventory page */
	int32 InventorySelection = 0;

	bool bMaterialBagShown = false;
	int32 BagTab = 0;

	/** The belt button of the bag: a potion on or off the belt (T, triangle / Y) */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MenuBeltAction;

	void OnMenuBelt();

	/** The potion button: a second press soon after cycles the belt instead of drinking */
	double LastPotionPress = -10.0;
	FTimerHandle PotionTapTimer;
	void UsePotionNow();

	/** Selected field of the material bag */
	int32 BagSelection = 0;

	/** Row of the compendium page the player has selected, counting through the books in order */
	int32 CompendiumSelection = 0;

	/** Selection on the Keimgeflecht page */
	FVaelKeimCursor KeimCursor;

	/** The pages of the ring for this player: the Floromant has her Keimgeflecht in place of the formulas */
	TArray<EVaelMenuPage> GetPageRing() const;

	/** Selected row of the page of class and body */
	int32 HeroSelection = 0;

	/** Chosen found camp on the open map */
	int32 MapCampSelection = 0;

	/** The arch whose list of Wurzelpfade is open, and the chosen destination */
	TWeakObjectPtr<AVaelWurzelpfad> RootChoiceFrom;
	int32 RootChoiceSelection = 0;

	/** Selected row of the shop page, and the shop it shows */
	int32 ShopSelection = 0;
	TWeakObjectPtr<const UVaelShop> OpenShop;

	/** Shop that opens once the current dialogue is read */
	TWeakObjectPtr<const UVaelShop> PendingShop;

	/** Brewing page: tab and row, and when the last potion came out */
	int32 BrewTier = 0;

	/** Building page: tab (weapons, shots, devices, armour), row, and whether it is the workbench or the field box */
	int32 CraftTab = 0;
	int32 WerkrolleSelection = 0;

	/** The Werkrolle: confirm readies from the backpack (or crafts in the field when it is empty), up lays the shot into the
	 *  weapon, down crafts one more in the field */
	void ConfirmWerkrolle();
	void WerkrolleAction(int32 Pad);
	int32 CraftSelection = 0;
	bool bCraftAtWorkbench = true;

	TArray<FName> MixPicks;
	FText MixHint;

	/** Mischen: confirm on row 0 mixes the picked materials, on a material picks it or puts it back */
	void ConfirmMix();
	void TurnCraftTab(int32 Step);

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> EngFieldAction;

	void OnEngField();

public:
	/** The page "Gestalt": one step of height (row 0) or build (row 1) */
	void StepFigure(int32 Row, int32 Step);

protected:
	int32 BrewSelection = 0;
	double LastBrewTime = -100.0;

	/** Seed page: the bed it sows into and the row */
	TWeakObjectPtr<AVaelRefugiumClutch> SowBed;
	int32 SowSelection = 0;
	bool bSowShadow = false;

	/** Dialogue being read: who speaks, the lines and the one shown */
	FText DialogueSpeaker;
	TArray<FText> DialogueLines;
	int32 DialogueIndex = 0;

	/** Real time the dialogue started; the press that opened it must not skip the first line */
	double DialogueStartTime = 0.0;

	/** Quest whose current step asks for an answer at the end of the dialogue, and the answer selected */
	TWeakObjectPtr<const UVaelQuest> ChoiceQuest;
	int32 ChoiceSelection = 0;

	/** Number of rows of the inventory page: equipment places and the items in the backpack */
	int32 GetNumInventoryRows() const;

	/** Real time of the next selection step while a direction is held, 0 when nothing is held */
	double NextNavigateTime = 0.0;

	/** Handle of the cast result delegate of the pawn */
	FDelegateHandle CastFinishedHandle;

	/** Handle of the lightning backlash delegate of the pawn */
	FDelegateHandle BacklashHandle;
};
