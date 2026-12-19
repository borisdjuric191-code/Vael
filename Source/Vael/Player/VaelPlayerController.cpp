// Copyright Epic Games, Inc. All Rights Reserved.

#include "Player/VaelPlayerController.h"
#include "UI/VaelWorldMap.h"
#include "World/VaelProgressSubsystem.h"
#include "World/VaelTravel.h"
#include "World/VaelWurzelpfad.h"
#include "Engineer/VaelEngineerComponent.h"
#include "Engineer/VaelEngineerIdeas.h"
#include "Engineer/VaelWorkbench.h"
#include "World/VaelFireSpot.h"
#include "Items/VaelBrewing.h"
#include "Nature/VaelGarden.h"
#include "World/VaelRefugiumClutch.h"
#include "Camera/VaelSharedCamera.h"
#include "Player/VaelAutoAimComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Pawn.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Compendium/VaelCompendiumSubsystem.h"
#include "InputModifiers.h"
#include "InputTriggers.h"
#include "Combat/VaelCombatStatics.h"
#include "Creatures/VaelCreature.h"
#include "EngineUtils.h"
#include "Items/VaelInventory.h"
#include "Items/VaelItemSettings.h"
#include "Items/VaelMaterial.h"
#include "Items/VaelMaterialBag.h"
#include "World/VaelSafeZone.h"
#include "Magic/VaelFloatingGrimoireComponent.h"
#include "Magic/VaelElementComponent.h"
#include "Player/VaelCharacter.h"
#include "Player/VaelHeroSubsystem.h"
#include "Floromant/VaelFloromantComponent.h"
#include "Floromant/VaelFireLimb.h"
#include "Floromant/VaelAdernbaum.h"
#include "Floromant/VaelFloromantSettings.h"
#include "Floromant/VaelPlantArmData.h"
#include "Save/VaelSaveSubsystem.h"
#include "Magic/VaelFormulaAbility.h"
#include "Player/VaelCheatManager.h"
#include "Nature/VaelGarden.h"
#include "Player/VaelInteractable.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Magic/VaelFormula.h"
#include "Magic/VaelGrimoireSubsystem.h"
#include "Magic/VaelMagicSettings.h"
#include "Story/VaelQuestSubsystem.h"
#include "UI/VaelNoticeSubsystem.h"
#include "TimerManager.h"
#include "Creatures/VaelTropfseuche.h"
#include "Creatures/VaelMaden.h"
#include "Creatures/VaelAngst.h"
#include "Vael.h"
#include "VaelGameMode.h"

AVaelPlayerController::AVaelPlayerController()
{
	// configure the controller
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Crosshairs;

	// all players look through the shared camera, never through their own pawn
	bAutoManageActiveCameraTarget = false;

	AutoAim = CreateDefaultSubobject<UVaelAutoAimComponent>(TEXT("AutoAim"));

	CheatClass = UVaelCheatManager::StaticClass();
}

bool AVaelPlayerController::IsFirstLocalPlayer() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const UGameInstance* GameInstance = GetGameInstance();

	return LocalPlayer != nullptr && GameInstance != nullptr && GameInstance->GetFirstGamePlayer() == LocalPlayer;
}

void AVaelPlayerController::BeginPlay()
{
	Super::BeginPlay();

	UseSharedCamera();
}

void AVaelPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	UseSharedCamera();

	if (const AVaelCharacter* VaelCharacter = Cast<AVaelCharacter>(InPawn))
	{
		CastFinishedHandle = VaelCharacter->GetElementComponent()->OnCastFinished.AddUObject(this, &AVaelPlayerController::OnCastFinished);
		BacklashHandle = VaelCharacter->GetElementComponent()->OnLightningBacklash.AddUObject(this, &AVaelPlayerController::OnLightningBacklash);
	}
}

void AVaelPlayerController::OnUnPossess()
{
	if (const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>())
	{
		VaelCharacter->GetElementComponent()->OnCastFinished.Remove(CastFinishedHandle);
		VaelCharacter->GetElementComponent()->OnLightningBacklash.Remove(BacklashHandle);
	}

	CloseGrimoire();

	Super::OnUnPossess();
}

void AVaelPlayerController::SetupInputComponent()
{
	// set up gameplay key bindings
	Super::SetupInputComponent();

	// Only set up input on local player controllers
	if (IsLocalPlayerController())
	{
		CreateInputAssets();

		// Add Input Mapping Context
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(MappingContext, 0);
			ActiveClassControls.Reset();
			UpdateClassControls();
		}

		// Set up action bindings
		if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(InputComponent))
		{
			EnhancedInputComponent->BindAction(MoveKeyboardAction, ETriggerEvent::Triggered, this, &AVaelPlayerController::OnMoveKeyboard);
			EnhancedInputComponent->BindAction(MoveGamepadAction, ETriggerEvent::Triggered, this, &AVaelPlayerController::OnMoveGamepad);

			EnhancedInputComponent->BindAction(AimStickAction, ETriggerEvent::Triggered, this, &AVaelPlayerController::OnAimStick);
			EnhancedInputComponent->BindAction(AimStickAction, ETriggerEvent::Completed, this, &AVaelPlayerController::OnAimStickReleased);
			EnhancedInputComponent->BindAction(AimStickAction, ETriggerEvent::Canceled, this, &AVaelPlayerController::OnAimStickReleased);

			EnhancedInputComponent->BindAction(DodgeAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnDodge);
			EnhancedInputComponent->BindAction(DodgeAction, ETriggerEvent::Completed, this, &AVaelPlayerController::OnDodgeReleased);
			EnhancedInputComponent->BindAction(DodgeAction, ETriggerEvent::Canceled, this, &AVaelPlayerController::OnDodgeReleased);
			EnhancedInputComponent->BindAction(LeaveAction, ETriggerEvent::Triggered, this, &AVaelPlayerController::OnLeave);

			// The element actions are stored in the order of the element enum
			for (int32 ElementIndex = 0; ElementIndex < ElementActions.Num(); ++ElementIndex)
			{
				EnhancedInputComponent->BindAction(ElementActions[ElementIndex], ETriggerEvent::Started, this, &AVaelPlayerController::OnElement, static_cast<EVaelElement>(ElementIndex));
			}

			EnhancedInputComponent->BindAction(CastAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnCast);
			EnhancedInputComponent->BindAction(CastAction, ETriggerEvent::Completed, this, &AVaelPlayerController::OnCastReleased);
			EnhancedInputComponent->BindAction(CastAction, ETriggerEvent::Canceled, this, &AVaelPlayerController::OnCastReleased);
			EnhancedInputComponent->BindAction(ClearQueueAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnClearQueue);
			EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnInteract);
			EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Completed, this, &AVaelPlayerController::OnSowHoldEnd);
			EnhancedInputComponent->BindAction(ClearQueueAction, ETriggerEvent::Completed, this, &AVaelPlayerController::OnSowHoldEnd);
			EnhancedInputComponent->BindAction(PotionAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnPotion);

			for (int32 SlotIndex = 0; SlotIndex < QuickSlotActions.Num(); ++SlotIndex)
			{
				EnhancedInputComponent->BindAction(QuickSlotActions[SlotIndex], ETriggerEvent::Started, this, &AVaelPlayerController::OnQuickSlot, SlotIndex);
			}

			EnhancedInputComponent->BindAction(GrimoireAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnToggleGrimoire);
			EnhancedInputComponent->BindAction(MapAction, ETriggerEvent::Started, this, &AVaelPlayerController::ToggleMap);
			EnhancedInputComponent->BindAction(MenuNavigateAction, ETriggerEvent::Triggered, this, &AVaelPlayerController::OnMenuNavigate);
			EnhancedInputComponent->BindAction(MenuNavigateAction, ETriggerEvent::Completed, this, &AVaelPlayerController::OnMenuNavigateReleased);
			EnhancedInputComponent->BindAction(MenuNavigateSideAction, ETriggerEvent::Triggered, this, &AVaelPlayerController::OnMenuNavigateSide);
			EnhancedInputComponent->BindAction(MenuNavigateSideAction, ETriggerEvent::Completed, this, &AVaelPlayerController::OnMenuNavigateReleased);
			EnhancedInputComponent->BindAction(MenuBagAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnMenuBag);
			EnhancedInputComponent->BindAction(MenuBeltAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnMenuBelt);
			EnhancedInputComponent->BindAction(MenuCloseAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnMenuClose);
			EnhancedInputComponent->BindAction(MenuPageAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnMenuPage);
			EnhancedInputComponent->BindAction(MenuConfirmAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnMenuConfirm);
			EnhancedInputComponent->BindAction(InventoryAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnToggleInventory);
			EnhancedInputComponent->BindAction(HeroAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnToggleHero);
			EnhancedInputComponent->BindAction(SpyglassAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnSpyglassRaised);
			EnhancedInputComponent->BindAction(SpyglassAction, ETriggerEvent::Completed, this, &AVaelPlayerController::OnSpyglassLowered);
			EnhancedInputComponent->BindAction(SpyglassAction, ETriggerEvent::Canceled, this, &AVaelPlayerController::OnSpyglassLowered);
			EnhancedInputComponent->BindAction(DialogueContinueAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnDialogueContinue);
			EnhancedInputComponent->BindAction(DialogueSelectAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnDialogueSelect);

			for (int32 SlotIndex = 0; SlotIndex < MenuAssignActions.Num(); ++SlotIndex)
			{
				EnhancedInputComponent->BindAction(MenuAssignActions[SlotIndex], ETriggerEvent::Started, this, &AVaelPlayerController::OnMenuAssign, SlotIndex);
			}

			// Floromant
			for (const bool bLeftHand : { true, false })
			{
				UInputAction* Fire = bLeftHand ? FireLeftAction : FireRightAction;
				EnhancedInputComponent->BindAction(Fire, ETriggerEvent::Started, this, &AVaelPlayerController::OnFireHand, bLeftHand, true);
				EnhancedInputComponent->BindAction(Fire, ETriggerEvent::Completed, this, &AVaelPlayerController::OnFireHand, bLeftHand, false);
				EnhancedInputComponent->BindAction(Fire, ETriggerEvent::Canceled, this, &AVaelPlayerController::OnFireHand, bLeftHand, false);
				EnhancedInputComponent->BindAction(bLeftHand ? TowerLeftAction : TowerRightAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnTower, bLeftHand);
				EnhancedInputComponent->BindAction(bLeftHand ? TowerLeftAction : TowerRightAction, ETriggerEvent::Completed, this, &AVaelPlayerController::OnTowerReleased, bLeftHand);
				EnhancedInputComponent->BindAction(bLeftHand ? TowerLeftAction : TowerRightAction, ETriggerEvent::Canceled, this, &AVaelPlayerController::OnTowerReleased, bLeftHand);
				EnhancedInputComponent->BindAction(bLeftHand ? PutLeftAction : PutRightAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnPutOnHand, bLeftHand);
			}
			EnhancedInputComponent->BindAction(CrossAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnCrossStarted);
			EnhancedInputComponent->BindAction(CrossAction, ETriggerEvent::Completed, this, &AVaelPlayerController::OnCrossEnded);
			EnhancedInputComponent->BindAction(CrossAction, ETriggerEvent::Canceled, this, &AVaelPlayerController::OnCrossEnded);
			EnhancedInputComponent->BindAction(SwapAction, ETriggerEvent::Triggered, this, &AVaelPlayerController::OnSwapHands);
			EnhancedInputComponent->BindAction(BeltUpAction, ETriggerEvent::Triggered, this, &AVaelPlayerController::OnPageBelt, -1);
			EnhancedInputComponent->BindAction(BeltDownAction, ETriggerEvent::Triggered, this, &AVaelPlayerController::OnPageBelt, 1);
			EnhancedInputComponent->BindAction(FloromantPotionAction, ETriggerEvent::Triggered, this, &AVaelPlayerController::OnPotion);
			EnhancedInputComponent->BindAction(FlipMedallionAction, ETriggerEvent::Triggered, this, &AVaelPlayerController::OnFlipMedallion);
			EnhancedInputComponent->BindAction(ReloadAction, ETriggerEvent::Triggered, this, &AVaelPlayerController::OnReload);
			EnhancedInputComponent->BindAction(RootAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnRoot);
			EnhancedInputComponent->BindAction(RootAction, ETriggerEvent::Completed, this, &AVaelPlayerController::OnRootReleased);
			EnhancedInputComponent->BindAction(RootAction, ETriggerEvent::Canceled, this, &AVaelPlayerController::OnRootReleased);
			EnhancedInputComponent->BindAction(HerbariumAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnHerbarium);
			// Engineer
			EnhancedInputComponent->BindAction(EngFireAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnEngFire, true);
			EnhancedInputComponent->BindAction(EngFireAction, ETriggerEvent::Completed, this, &AVaelPlayerController::OnEngFire, false);
			EnhancedInputComponent->BindAction(EngFireAction, ETriggerEvent::Canceled, this, &AVaelPlayerController::OnEngFire, false);
			EnhancedInputComponent->BindAction(EngPlaceAction, ETriggerEvent::Triggered, this, &AVaelPlayerController::OnEngPlace);
			EnhancedInputComponent->BindAction(EngShieldAction, ETriggerEvent::Triggered, this, &AVaelPlayerController::OnEngShield, true);
			EnhancedInputComponent->BindAction(EngShieldAction, ETriggerEvent::Completed, this, &AVaelPlayerController::OnEngShield, false);
			EnhancedInputComponent->BindAction(EngShieldAction, ETriggerEvent::Canceled, this, &AVaelPlayerController::OnEngShield, false);
			EnhancedInputComponent->BindAction(EngAmmoNextAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnEngAmmo, 1);
			EnhancedInputComponent->BindAction(EngAmmoPrevAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnEngAmmo, -1);
			for (int32 SlotIndex = 0; SlotIndex < EngAmmoSlotActions.Num(); ++SlotIndex)
			{
				EnhancedInputComponent->BindAction(EngAmmoSlotActions[SlotIndex], ETriggerEvent::Started, this, &AVaelPlayerController::OnEngAmmoSlot, SlotIndex);
			}
			EnhancedInputComponent->BindAction(EngDeviceNextAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnEngDevice, 1);
			EnhancedInputComponent->BindAction(EngDevicePrevAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnEngDevice, -1);
			EnhancedInputComponent->BindAction(EngWeaponAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnEngWeapon);
			EnhancedInputComponent->BindAction(EngIgniteAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnEngIgnite);
			EnhancedInputComponent->BindAction(EngFieldAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnEngField);
			EnhancedInputComponent->BindAction(RiseAction, ETriggerEvent::Triggered, this, &AVaelPlayerController::OnRise, true);
			EnhancedInputComponent->BindAction(SlotTriangleAction, ETriggerEvent::Started, this, &AVaelPlayerController::OnSlotTriangle, true);
			EnhancedInputComponent->BindAction(SlotTriangleAction, ETriggerEvent::Completed, this, &AVaelPlayerController::OnSlotTriangle, false);
			EnhancedInputComponent->BindAction(SlotTriangleAction, ETriggerEvent::Canceled, this, &AVaelPlayerController::OnSlotTriangle, false);
			EnhancedInputComponent->BindAction(FloSpyglassAction, ETriggerEvent::Triggered, this, &AVaelPlayerController::OnSpyglassRaised);
			EnhancedInputComponent->BindAction(FloSpyglassAction, ETriggerEvent::Completed, this, &AVaelPlayerController::OnSpyglassLowered);
			EnhancedInputComponent->BindAction(RiseAction, ETriggerEvent::Completed, this, &AVaelPlayerController::OnRise, false);
		}
		else
		{
			UE_LOG(LogVael, Error, TEXT("'%s' Failed to find an Enhanced Input Component! Vael is built to use the Enhanced Input system."), *GetNameSafe(this));
		}
	}
}

void AVaelPlayerController::CreateInputAssets()
{
	if (MappingContext != nullptr)
	{
		return;
	}

	const auto CreateAction = [this](const TCHAR* Name, EInputActionValueType ValueType)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = ValueType;
		return Action;
	};

	MoveKeyboardAction = CreateAction(TEXT("IA_MoveKeyboard"), EInputActionValueType::Axis2D);
	MoveGamepadAction = CreateAction(TEXT("IA_MoveGamepad"), EInputActionValueType::Axis2D);
	AimStickAction = CreateAction(TEXT("IA_AimStick"), EInputActionValueType::Axis2D);
	DodgeAction = CreateAction(TEXT("IA_Dodge"), EInputActionValueType::Boolean);
	LeaveAction = CreateAction(TEXT("IA_Leave"), EInputActionValueType::Boolean);

	// Shared by every class: moving, aiming, leaving, map, inventory and the page of class and body
	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_VaelPlayer"));

	// Each class plays differently: the mage has its own layout, the Floromant its own; only one of the two is active
	MageMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Magier"));
	FloromantMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Floromant"));

	// WASD: a key press arrives on the X axis, swizzle moves it to Y, negate flips the sign
	MappingContext->MapKey(MoveKeyboardAction, EKeys::D);
	MappingContext->MapKey(MoveKeyboardAction, EKeys::A).Modifiers.Add(NewObject<UInputModifierNegate>(MappingContext));
	MappingContext->MapKey(MoveKeyboardAction, EKeys::W).Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(MappingContext));

	FEnhancedActionKeyMapping& BackMapping = MappingContext->MapKey(MoveKeyboardAction, EKeys::S);
	BackMapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(MappingContext));
	BackMapping.Modifiers.Add(NewObject<UInputModifierNegate>(MappingContext));

	// Sticks
	const auto MapStick = [this](const UInputAction* Action, const FKey& StickKey, bool bInvertY)
	{
		UInputModifierDeadZone* DeadZone = NewObject<UInputModifierDeadZone>(MappingContext);
		DeadZone->LowerThreshold = StickDeadZone;

		FEnhancedActionKeyMapping& StickMapping = MappingContext->MapKey(Action, StickKey);
		StickMapping.Modifiers.Add(DeadZone);

		if (bInvertY)
		{
			UInputModifierNegate* InvertY = NewObject<UInputModifierNegate>(MappingContext);
			InvertY->bX = false;
			InvertY->bY = true;
			InvertY->bZ = false;

			StickMapping.Modifiers.Add(InvertY);
		}
	};

	MapStick(MoveGamepadAction, EKeys::Gamepad_Left2D, false);

	// The right stick reports up as negative Y, unlike the left one
	MapStick(AimStickAction, EKeys::Gamepad_Right2D, true);

	// Dodge roll
	MageMappingContext->MapKey(DodgeAction, EKeys::Gamepad_LeftTrigger);
	MageMappingContext->MapKey(DodgeAction, EKeys::SpaceBar);

	// Leave co-op by holding Circle / B
	UInputTriggerHold* HoldTrigger = NewObject<UInputTriggerHold>(MappingContext);
	HoldTrigger->HoldTimeThreshold = LeaveHoldTime;
	HoldTrigger->bIsOneShot = true;

	MappingContext->MapKey(LeaveAction, EKeys::Gamepad_FaceButton_Right).Triggers.Add(HoldTrigger);

	// Elements, laid out like the browser prototype: fire, water, earth, air on Circle, Square, Cross, Triangle (B, X, A, Y) and on 1-4, Mark on R1 (RB) and 5.
	// Circle / B is shared with leaving co-op: a tap queues fire, holding it leaves.
	const FKey ElementPadKeys[] = { EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_RightShoulder };
	const FKey ElementKeyboardKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five };
	const TCHAR* ElementActionNames[] = { TEXT("IA_Element_Fire"), TEXT("IA_Element_Water"), TEXT("IA_Element_Earth"), TEXT("IA_Element_Air"), TEXT("IA_Element_Mark") };

	const int32 NumElementActions = UE_ARRAY_COUNT(ElementActionNames);
	for (int32 ElementIndex = 0; ElementIndex < NumElementActions; ++ElementIndex)
	{
		UInputAction* ElementAction = CreateAction(ElementActionNames[ElementIndex], EInputActionValueType::Boolean);
		ElementActions.Add(ElementAction);

		MageMappingContext->MapKey(ElementAction, ElementPadKeys[ElementIndex]);
		MageMappingContext->MapKey(ElementAction, ElementKeyboardKeys[ElementIndex]);
	}

	// Cast and discard the queued elements
	CastAction = CreateAction(TEXT("IA_Cast"), EInputActionValueType::Boolean);
	MageMappingContext->MapKey(CastAction, EKeys::Gamepad_RightTrigger);
	MageMappingContext->MapKey(CastAction, EKeys::LeftMouseButton);

	ClearQueueAction = CreateAction(TEXT("IA_ClearQueue"), EInputActionValueType::Boolean);
	MageMappingContext->MapKey(ClearQueueAction, EKeys::Gamepad_LeftShoulder);
	MageMappingContext->MapKey(ClearQueueAction, EKeys::RightMouseButton);

	// Interact: E; on the gamepad the earth button (Cross / A) interacts instead when something is close and no fight is going on
	InteractAction = CreateAction(TEXT("IA_Interact"), EInputActionValueType::Boolean);
	MageMappingContext->MapKey(InteractAction, EKeys::E);

	// Healing potion: Q; on the gamepad L1 / LB drinks while no element is queued
	PotionAction = CreateAction(TEXT("IA_Potion"), EInputActionValueType::Boolean);
	MageMappingContext->MapKey(PotionAction, EKeys::Q);

	// Quick slots on Z, X, C, V and the d-pad clockwise from up, like the browser prototype
	const FKey QuickSlotPadKeys[] = { EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Left };
	const FKey QuickSlotKeyboardKeys[] = { EKeys::Z, EKeys::X, EKeys::C, EKeys::V };

	for (int32 SlotIndex = 0; SlotIndex < UE_ARRAY_COUNT(QuickSlotPadKeys); ++SlotIndex)
	{
		UInputAction* QuickSlotAction = CreateAction(*FString::Printf(TEXT("IA_QuickSlot%d"), SlotIndex + 1), EInputActionValueType::Boolean);
		QuickSlotActions.Add(QuickSlotAction);

		MageMappingContext->MapKey(QuickSlotAction, QuickSlotPadKeys[SlotIndex]);
		MageMappingContext->MapKey(QuickSlotAction, QuickSlotKeyboardKeys[SlotIndex]);
	}

	// The grimoire opens and closes while the game is paused; on the controller with Options / Menu, like the menu in Diablo.
	// (Start lets a controller without a player join; once it plays, the same button opens its grimoire.)
	GrimoireAction = CreateAction(TEXT("IA_Grimoire"), EInputActionValueType::Boolean);
	GrimoireAction->bTriggerWhenPaused = true;
	MageMappingContext->MapKey(GrimoireAction, EKeys::Gamepad_Special_Right);
	MageMappingContext->MapKey(GrimoireAction, EKeys::Tab);

	// The big map: View / Create, like the map in Diablo, or M
	MapAction = CreateAction(TEXT("IA_Map"), EInputActionValueType::Boolean);
	MappingContext->MapKey(MapAction, EKeys::Gamepad_Special_Left);
	MappingContext->MapKey(MapAction, EKeys::M);

	// The inventory page of the same menu opens directly with I
	InventoryAction = CreateAction(TEXT("IA_Inventory"), EInputActionValueType::Boolean);
	InventoryAction->bTriggerWhenPaused = true;
	MappingContext->MapKey(InventoryAction, EKeys::I);

	// The page of class and body opens directly with K; on the gamepad it is a page of the menu
	HeroAction = CreateAction(TEXT("IA_Hero"), EInputActionValueType::Boolean);
	HeroAction->bTriggerWhenPaused = true;
	MappingContext->MapKey(HeroAction, EKeys::K);

	// The spyglass is held up while the button is held
	SpyglassAction = CreateAction(TEXT("IA_Spyglass"), EInputActionValueType::Boolean);
	MageMappingContext->MapKey(SpyglassAction, EKeys::Gamepad_LeftThumbstick);
	MageMappingContext->MapKey(SpyglassAction, EKeys::F);

	CreateFloromantInput();
	CreateEngineerInput();

	// Menu controls, only active while the grimoire is open
	MenuMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_VaelMenu"));

	MenuNavigateAction = CreateAction(TEXT("IA_MenuNavigate"), EInputActionValueType::Axis1D);
	MenuNavigateAction->bTriggerWhenPaused = true;

	UInputModifierDeadZone* NavigateDeadZone = NewObject<UInputModifierDeadZone>(MenuMappingContext);
	NavigateDeadZone->LowerThreshold = 0.5f;
	MenuMappingContext->MapKey(MenuNavigateAction, EKeys::Gamepad_LeftY).Modifiers.Add(NavigateDeadZone);
	MenuMappingContext->MapKey(MenuNavigateAction, EKeys::W);
	MenuMappingContext->MapKey(MenuNavigateAction, EKeys::Up);
	MenuMappingContext->MapKey(MenuNavigateAction, EKeys::S).Modifiers.Add(NewObject<UInputModifierNegate>(MenuMappingContext));
	MenuMappingContext->MapKey(MenuNavigateAction, EKeys::Down).Modifiers.Add(NewObject<UInputModifierNegate>(MenuMappingContext));

	// Sideways in the inventory; the pad's cross moves there too, see OnMenuAssign
	MenuNavigateSideAction = CreateAction(TEXT("IA_MenuNavigateSide"), EInputActionValueType::Axis1D);
	MenuNavigateSideAction->bTriggerWhenPaused = true;
	UInputModifierDeadZone* SideDeadZone = NewObject<UInputModifierDeadZone>(MenuMappingContext);
	SideDeadZone->LowerThreshold = 0.5f;
	MenuMappingContext->MapKey(MenuNavigateSideAction, EKeys::Gamepad_LeftX).Modifiers.Add(SideDeadZone);
	MenuMappingContext->MapKey(MenuNavigateSideAction, EKeys::D);
	MenuMappingContext->MapKey(MenuNavigateSideAction, EKeys::Right);
	MenuMappingContext->MapKey(MenuNavigateSideAction, EKeys::A).Modifiers.Add(NewObject<UInputModifierNegate>(MenuMappingContext));
	MenuMappingContext->MapKey(MenuNavigateSideAction, EKeys::Left).Modifiers.Add(NewObject<UInputModifierNegate>(MenuMappingContext));

	MenuBagAction = CreateAction(TEXT("IA_MenuBag"), EInputActionValueType::Boolean);
	MenuBagAction->bTriggerWhenPaused = true;
	MenuMappingContext->MapKey(MenuBagAction, EKeys::Gamepad_FaceButton_Left);
	MenuMappingContext->MapKey(MenuBagAction, EKeys::B);

	// Gürteltaschen: a potion of the bag on or off the belt
	MenuBeltAction = CreateAction(TEXT("IA_MenuBelt"), EInputActionValueType::Boolean);
	MenuMappingContext->MapKey(MenuBeltAction, EKeys::Gamepad_FaceButton_Top);
	MenuMappingContext->MapKey(MenuBeltAction, EKeys::T);

	MenuCloseAction = CreateAction(TEXT("IA_MenuClose"), EInputActionValueType::Boolean);
	MenuCloseAction->bTriggerWhenPaused = true;
	MenuMappingContext->MapKey(MenuCloseAction, EKeys::Gamepad_FaceButton_Right);
	MenuMappingContext->MapKey(MenuCloseAction, EKeys::Escape);

	// Pages: L1 / R1 (LB / RB) and Q / E, left is negative
	MenuPageAction = CreateAction(TEXT("IA_MenuPage"), EInputActionValueType::Axis1D);
	MenuPageAction->bTriggerWhenPaused = true;
	MenuMappingContext->MapKey(MenuPageAction, EKeys::Gamepad_RightShoulder);
	MenuMappingContext->MapKey(MenuPageAction, EKeys::E);
	MenuMappingContext->MapKey(MenuPageAction, EKeys::Gamepad_LeftShoulder).Modifiers.Add(NewObject<UInputModifierNegate>(MenuMappingContext));
	MenuMappingContext->MapKey(MenuPageAction, EKeys::Q).Modifiers.Add(NewObject<UInputModifierNegate>(MenuMappingContext));

	// Confirm: put on or take off the selected item
	MenuConfirmAction = CreateAction(TEXT("IA_MenuConfirm"), EInputActionValueType::Boolean);
	MenuConfirmAction->bTriggerWhenPaused = true;
	MenuMappingContext->MapKey(MenuConfirmAction, EKeys::Gamepad_FaceButton_Bottom);
	MenuMappingContext->MapKey(MenuConfirmAction, EKeys::Enter);
	MenuMappingContext->MapKey(MenuConfirmAction, EKeys::SpaceBar);

	// Dialogues: every button that talks or confirms shows the next line
	DialogueMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_VaelDialogue"));
	DialogueContinueAction = CreateAction(TEXT("IA_DialogueContinue"), EInputActionValueType::Boolean);
	DialogueContinueAction->bTriggerWhenPaused = true;

	for (const FKey& ContinueKey : { EKeys::E, EKeys::Enter, EKeys::SpaceBar, EKeys::LeftMouseButton, EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_LeftShoulder })
	{
		DialogueMappingContext->MapKey(DialogueContinueAction, ContinueKey);
	}

	// Answers at the end of a dialogue: up and down
	DialogueSelectAction = CreateAction(TEXT("IA_DialogueSelect"), EInputActionValueType::Axis1D);
	DialogueSelectAction->bTriggerWhenPaused = true;

	UInputModifierDeadZone* SelectDeadZone = NewObject<UInputModifierDeadZone>(DialogueMappingContext);
	SelectDeadZone->LowerThreshold = 0.5f;
	DialogueMappingContext->MapKey(DialogueSelectAction, EKeys::Gamepad_LeftY).Modifiers.Add(SelectDeadZone);
	for (const FKey& UpKey : { EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up })
	{
		DialogueMappingContext->MapKey(DialogueSelectAction, UpKey);
	}
	for (const FKey& DownKey : { EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down })
	{
		DialogueMappingContext->MapKey(DialogueSelectAction, DownKey).Modifiers.Add(NewObject<UInputModifierNegate>(DialogueMappingContext));
	}

	for (int32 SlotIndex = 0; SlotIndex < UE_ARRAY_COUNT(QuickSlotPadKeys); ++SlotIndex)
	{
		UInputAction* AssignAction = CreateAction(*FString::Printf(TEXT("IA_MenuAssign%d"), SlotIndex + 1), EInputActionValueType::Boolean);
		AssignAction->bTriggerWhenPaused = true;
		MenuAssignActions.Add(AssignAction);

		MenuMappingContext->MapKey(AssignAction, QuickSlotPadKeys[SlotIndex]);
		MenuMappingContext->MapKey(AssignAction, QuickSlotKeyboardKeys[SlotIndex]);
	}
}

void AVaelPlayerController::CreateFloromantInput()
{
	const auto CreateAction = [this](const TCHAR* Name, EInputActionValueType ValueType = EInputActionValueType::Boolean)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = ValueType;
		return Action;
	};
	UInputMappingContext* Context = FloromantMappingContext;
	const float PotionHoldTime = UVaelFloromantSettings::Get()->PotionHoldTime;

	// The hands fire while their button is held
	FireLeftAction = CreateAction(TEXT("IA_Flo_FeuerLinks"));
	Context->MapKey(FireLeftAction, EKeys::Gamepad_LeftShoulder);
	Context->MapKey(FireLeftAction, EKeys::LeftMouseButton);

	FireRightAction = CreateAction(TEXT("IA_Flo_FeuerRechts"));
	Context->MapKey(FireRightAction, EKeys::Gamepad_RightShoulder);
	Context->MapKey(FireRightAction, EKeys::RightMouseButton);

	// Cross and Space (Boris 2026-10-27): the Kreuzschuss, held to charge it; outside of fights it uses what is close by, and held
	// it sows (on the keyboard G does both)
	CrossAction = CreateAction(TEXT("IA_Flo_Kreuzen"));
	Context->MapKey(CrossAction, EKeys::Gamepad_FaceButton_Bottom);
	Context->MapKey(CrossAction, EKeys::SpaceBar);

	// Towers on the triggers and Q / E; both at once call the garden (they wait a moment for each other in UpdateTowerChord)
	TowerLeftAction = CreateAction(TEXT("IA_Flo_TurmLinks"));
	Context->MapKey(TowerLeftAction, EKeys::Gamepad_LeftTrigger);
	Context->MapKey(TowerLeftAction, EKeys::Q);

	TowerRightAction = CreateAction(TEXT("IA_Flo_TurmRechts"));
	Context->MapKey(TowerRightAction, EKeys::Gamepad_RightTrigger);
	Context->MapKey(TowerRightAction, EKeys::E);

	// Seed belt: d-pad up / down and the mouse wheel page, d-pad left / right and 1 / 2 lay the plant on a hand.
	// D-pad down only pages when tapped; held, it drinks a healing potion.
	// D-pad up only pages when tapped; held, the plants of both hands change sides
	BeltUpAction = CreateAction(TEXT("IA_Flo_GuertelHoch"));
	UInputTriggerTap* BeltUpTap = NewObject<UInputTriggerTap>(Context);
	BeltUpTap->TapReleaseTimeThreshold = PotionHoldTime;
	Context->MapKey(BeltUpAction, EKeys::Gamepad_DPad_Up).Triggers.Add(BeltUpTap);

	SwapAction = CreateAction(TEXT("IA_Flo_Tauschen"));
	UInputTriggerHold* SwapHold = NewObject<UInputTriggerHold>(Context);
	SwapHold->HoldTimeThreshold = PotionHoldTime;
	SwapHold->bIsOneShot = true;
	Context->MapKey(SwapAction, EKeys::Gamepad_DPad_Up).Triggers.Add(SwapHold);

	// Turning the medallion of the picked plant to its other form: L3 tapped, 4 on the keyboard (Boris 2026-12-17: Triangle is a free
	// button of the Adernbaum now); held, L3 raises the spyglass
	FlipMedallionAction = CreateAction(TEXT("IA_Flo_Medaillon"));
	Context->MapKey(FlipMedallionAction, EKeys::Four).Triggers.Add(NewObject<UInputTriggerPressed>(Context));
	UInputTriggerTap* MedallionTap = NewObject<UInputTriggerTap>(Context);
	MedallionTap->TapReleaseTimeThreshold = 0.3f;
	Context->MapKey(FlipMedallionAction, EKeys::Gamepad_LeftThumbstick).Triggers.Add(MedallionTap);
	FloSpyglassAction = CreateAction(TEXT("IA_Flo_Fernrohr"));
	UInputTriggerHold* SpyglassHold = NewObject<UInputTriggerHold>(Context);
	SpyglassHold->HoldTimeThreshold = 0.3f;
	SpyglassHold->bIsOneShot = false;
	Context->MapKey(FloSpyglassAction, EKeys::Gamepad_LeftThumbstick).Triggers.Add(SpyglassHold);

	// Triangle and 3: the third free button
	SlotTriangleAction = CreateAction(TEXT("IA_Flo_Dreieck"));
	Context->MapKey(SlotTriangleAction, EKeys::Gamepad_FaceButton_Top);
	Context->MapKey(SlotTriangleAction, EKeys::Three);
	Context->MapKey(BeltUpAction, EKeys::MouseScrollUp).Triggers.Add(NewObject<UInputTriggerPressed>(Context));

	BeltDownAction = CreateAction(TEXT("IA_Flo_GuertelRunter"));
	UInputTriggerTap* BeltTap = NewObject<UInputTriggerTap>(Context);
	BeltTap->TapReleaseTimeThreshold = PotionHoldTime;
	Context->MapKey(BeltDownAction, EKeys::Gamepad_DPad_Down).Triggers.Add(BeltTap);
	Context->MapKey(BeltDownAction, EKeys::MouseScrollDown).Triggers.Add(NewObject<UInputTriggerPressed>(Context));

	FloromantPotionAction = CreateAction(TEXT("IA_Flo_Heiltrank"));
	UInputTriggerHold* PotionHold = NewObject<UInputTriggerHold>(Context);
	PotionHold->HoldTimeThreshold = PotionHoldTime;
	PotionHold->bIsOneShot = true;
	Context->MapKey(FloromantPotionAction, EKeys::Gamepad_DPad_Down).Triggers.Add(PotionHold);
	Context->MapKey(FloromantPotionAction, EKeys::H).Triggers.Add(NewObject<UInputTriggerPressed>(Context));

	PutLeftAction = CreateAction(TEXT("IA_Flo_AufLinks"));
	Context->MapKey(PutLeftAction, EKeys::Gamepad_DPad_Left);
	Context->MapKey(PutLeftAction, EKeys::One);

	PutRightAction = CreateAction(TEXT("IA_Flo_AufRechts"));
	Context->MapKey(PutRightAction, EKeys::Gamepad_DPad_Right);
	Context->MapKey(PutRightAction, EKeys::Two);

	// Reloading with Keimpelz: R3 or R held a little longer (Boris 2026-12-17, the Keimpelz ring of the HUD sits at R3); tapped, R3
	// rises and R changes the plants of both hands
	ReloadAction = CreateAction(TEXT("IA_Flo_Nachladen"));
	RiseAction = CreateAction(TEXT("IA_Flo_Steigen"));
	for (const FKey& ReloadKey : { EKeys::Gamepad_RightThumbstick, EKeys::R })
	{
		UInputTriggerHold* ReloadHold = NewObject<UInputTriggerHold>(Context);
		ReloadHold->HoldTimeThreshold = 0.5f;
		ReloadHold->bIsOneShot = true;
		Context->MapKey(ReloadAction, ReloadKey).Triggers.Add(ReloadHold);

		UInputTriggerTap* Tap = NewObject<UInputTriggerTap>(Context);
		Tap->TapReleaseTimeThreshold = 0.3f;
		Context->MapKey(ReloadKey == EKeys::R ? SwapAction.Get() : RiseAction.Get(), ReloadKey).Triggers.Add(Tap);
	}

	// Dodge on Circle and Shift; holding Circle still leaves co-op (shared controls). Rooted, the dodge dives through the roots to
	// a tower, or tears them out
	Context->MapKey(DodgeAction, EKeys::Gamepad_FaceButton_Right);
	Context->MapKey(DodgeAction, EKeys::LeftShift);

	// Taking root is a choice (Boris 2026-10-27): Square or F roots her feet and lets them go; the Dornenpeitsche gave way to it
	RootAction = CreateAction(TEXT("IA_Flo_Verwurzeln"));
	Context->MapKey(RootAction, EKeys::Gamepad_FaceButton_Left);
	Context->MapKey(RootAction, EKeys::F);

	// Herbarium and repertoire: the touchpad, Tab on the keyboard. A PS5 controller on the PC (DS4Windows) has no own
	// touchpad button for games; its touchpad click can be set to Tab there.
	HerbariumAction = CreateAction(TEXT("IA_Flo_Herbarium"));
	HerbariumAction->bTriggerWhenPaused = true;
	Context->MapKey(HerbariumAction, EKeys::Tab);

	// Rising high: tapping the right stick (R3, mapped above beside the reload), Left Ctrl on the keyboard
	Context->MapKey(RiseAction, EKeys::LeftControl).Triggers.Add(NewObject<UInputTriggerPressed>(Context));

	// The menu on Options / Menu and Escape (the Floromant has no grimoire; its plant book comes later), spyglass on L3 and V,
	// use what is close by with G (on the gamepad Cross does it outside of fights)
	Context->MapKey(GrimoireAction, EKeys::Gamepad_Special_Right);
	Context->MapKey(GrimoireAction, EKeys::Escape);
	Context->MapKey(SpyglassAction, EKeys::V);
	Context->MapKey(InteractAction, EKeys::G);
}

void AVaelPlayerController::CreateEngineerInput()
{
	const auto CreateAction = [this](const TCHAR* Name)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = EInputActionValueType::Boolean;
		return Action;
	};
	EngineerMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Ingenieur"));
	UInputMappingContext* Context = EngineerMappingContext;

	// Fire while held: R2 / left mouse. L2 / right mouse tapped lays the picked device where he aims; held a little longer it
	// fans the folding shield open for as long as it is held (goal 14.11.)
	EngFireAction = CreateAction(TEXT("IA_Ing_Feuern"));
	Context->MapKey(EngFireAction, EKeys::Gamepad_RightTrigger);
	Context->MapKey(EngFireAction, EKeys::LeftMouseButton);
	EngPlaceAction = CreateAction(TEXT("IA_Ing_Legen"));
	EngShieldAction = CreateAction(TEXT("IA_Ing_Schild"));
	for (const FKey& Key : { EKeys::Gamepad_LeftTrigger, EKeys::RightMouseButton })
	{
		UInputTriggerTap* Tap = NewObject<UInputTriggerTap>(Context);
		Tap->TapReleaseTimeThreshold = 0.2f;
		Context->MapKey(EngPlaceAction, Key).Triggers.Add(Tap);

		UInputTriggerHold* Hold = NewObject<UInputTriggerHold>(Context);
		Hold->HoldTimeThreshold = 0.2f;
		Hold->bIsOneShot = false;
		Context->MapKey(EngShieldAction, Key).Triggers.Add(Hold);
	}

	// The shot (goal 16.11.): R1 on, d-pad down back, the mouse wheel both ways; on the keyboard 1 takes the endless stone and
	// 2 to 9 the pockets of the Werkrolle in their order
	EngAmmoNextAction = CreateAction(TEXT("IA_Ing_LadungVor"));
	Context->MapKey(EngAmmoNextAction, EKeys::Gamepad_RightShoulder);
	Context->MapKey(EngAmmoNextAction, EKeys::MouseScrollUp);
	EngAmmoPrevAction = CreateAction(TEXT("IA_Ing_LadungZurueck"));
	Context->MapKey(EngAmmoPrevAction, EKeys::MouseScrollDown);
	Context->MapKey(EngAmmoPrevAction, EKeys::Gamepad_DPad_Down);
	EngAmmoSlotActions.Reset();
	const FKey SlotKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	for (int32 SlotIndex = 0; SlotIndex < UE_ARRAY_COUNT(SlotKeys); ++SlotIndex)
	{
		UInputAction* SlotAction = CreateAction(*FString::Printf(TEXT("IA_Ing_Tasche%d"), SlotIndex + 1));
		Context->MapKey(SlotAction, SlotKeys[SlotIndex]);
		EngAmmoSlotActions.Add(SlotAction);
	}

	// The device: d-pad left / right, Z / C; the weapon: d-pad up, R; ignite every mine: Square, X
	EngDeviceNextAction = CreateAction(TEXT("IA_Ing_GeraetVor"));
	Context->MapKey(EngDeviceNextAction, EKeys::Gamepad_DPad_Right);
	Context->MapKey(EngDeviceNextAction, EKeys::C);
	EngDevicePrevAction = CreateAction(TEXT("IA_Ing_GeraetZurueck"));
	Context->MapKey(EngDevicePrevAction, EKeys::Gamepad_DPad_Left);
	Context->MapKey(EngDevicePrevAction, EKeys::Z);
	EngWeaponAction = CreateAction(TEXT("IA_Ing_Waffe"));
	Context->MapKey(EngWeaponAction, EKeys::Gamepad_DPad_Up);
	Context->MapKey(EngWeaponAction, EKeys::R);
	// The field box by a campfire: Triangle, T
	EngFieldAction = CreateAction(TEXT("IA_Ing_Feldkasten"));
	Context->MapKey(EngFieldAction, EKeys::Gamepad_FaceButton_Top);
	Context->MapKey(EngFieldAction, EKeys::T);

	EngIgniteAction = CreateAction(TEXT("IA_Ing_Zuenden"));
	Context->MapKey(EngIgniteAction, EKeys::Gamepad_FaceButton_Left);
	Context->MapKey(EngIgniteAction, EKeys::X);

	// Shared ones on his layout: dodge on Circle and Space, use on Cross and E, the potion belt on L1 and Q, the menu, the spyglass
	Context->MapKey(DodgeAction, EKeys::Gamepad_FaceButton_Right);
	Context->MapKey(DodgeAction, EKeys::SpaceBar);
	Context->MapKey(InteractAction, EKeys::Gamepad_FaceButton_Bottom);
	Context->MapKey(InteractAction, EKeys::E);
	Context->MapKey(PotionAction, EKeys::Gamepad_LeftShoulder);
	Context->MapKey(PotionAction, EKeys::Q);
	Context->MapKey(GrimoireAction, EKeys::Gamepad_Special_Right);
	Context->MapKey(GrimoireAction, EKeys::Tab);
	Context->MapKey(SpyglassAction, EKeys::Gamepad_LeftThumbstick);
	Context->MapKey(SpyglassAction, EKeys::F);
}

void AVaelPlayerController::OnEngFire(bool bHeld)
{
	// Infested by the Tropfseuche: now and then the body resists and the action is lost
	if (bHeld && (UVaelTropfseuche::Resists(GetPawn()) || UVaelMaden::Resists(GetPawn())))
	{
		return;
	}
	bEngFireHeld = bHeld;
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	UVaelEngineerComponent* Engineer = VaelCharacter != nullptr && VaelCharacter->IsEngineer() ? VaelCharacter->GetEngineer() : nullptr;
	// The bow is drawn while held and looses on release
	if (Engineer != nullptr && Engineer->UsesDraw())
	{
		if (bHeld)
		{
			Engineer->StartDraw();
		}
		else
		{
			UpdateFacing();
			Engineer->ReleaseDraw(GetFloromantAim());
		}
		return;
	}
	if (bHeld)
	{
		UpdateEngineerFire();
	}
}

void AVaelPlayerController::UpdateEngineerFire()
{
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (!bEngFireHeld || VaelCharacter == nullptr || !VaelCharacter->IsEngineer() || VaelCharacter->IsDodging() || VaelCharacter->IsHelpless()
		|| bGrimoireOpen || UGameplayStatics::IsGamePaused(this))
	{
		return;
	}
	if (VaelCharacter->GetEngineer()->UsesDraw())
	{
		UpdateFacing();
		return;
	}
	UpdateFacing();
	VaelCharacter->GetEngineer()->Fire(GetFloromantAim());
}

void AVaelPlayerController::OnEngPlace()
{
	// Infested by the Tropfseuche: now and then the body resists and the action is lost
	if ((UVaelTropfseuche::Resists(GetPawn()) || UVaelMaden::Resists(GetPawn())))
	{
		return;
	}
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	// the Glutkrone has no L2 (Boris 11.12.)
	if (VaelCharacter != nullptr && VaelCharacter->IsEngineer() && !VaelCharacter->IsHelpless() && !VaelCharacter->GetEngineer()->IsColossus())
	{
		UpdateFacing();
		VaelCharacter->GetEngineer()->PlaceDevice(GetFloromantAim());
	}
}

void AVaelPlayerController::OnEngShield(bool bHeld)
{
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	UVaelEngineerComponent* Engineer = VaelCharacter != nullptr && VaelCharacter->IsEngineer() ? VaelCharacter->GetEngineer() : nullptr;
	if (Engineer == nullptr)
	{
		return;
	}
	// the Tripo sets of stage II have their own L2 (26.11.): the Drehtanz, the clutch of the Brutbuechse
	if (Engineer->HandleL2(bHeld && !VaelCharacter->IsHelpless(), GetFloromantAim()))
	{
		return;
	}
	if (Engineer->HasShield())
	{
		Engineer->SetShieldRaised(bHeld && !VaelCharacter->IsHelpless());
		return;
	}
	// Without a shield a long press lays the device as a tap does
	if (bHeld && !bEngHoldPlaced)
	{
		bEngHoldPlaced = true;
		OnEngPlace();
	}
	bEngHoldPlaced = bHeld && bEngHoldPlaced;
}

void AVaelPlayerController::OnEngAmmo(int32 Step)
{
	if (AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>(); VaelCharacter != nullptr && VaelCharacter->IsEngineer())
	{
		VaelCharacter->GetEngineer()->CycleAmmo(Step);
	}
}

void AVaelPlayerController::OnEngAmmoSlot(int32 SlotIndex)
{
	if (AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>(); VaelCharacter != nullptr && VaelCharacter->IsEngineer() && !bGrimoireOpen)
	{
		UVaelEngineerComponent* Engineer = VaelCharacter->GetEngineer();
		const TArray<FName>& Pockets = Engineer->GetPocketKinds();
		Engineer->PickAmmo(SlotIndex == 0 ? VaelEngineerGear::Standard : Pockets.IsValidIndex(SlotIndex - 1) ? Pockets[SlotIndex - 1] : NAME_None);
	}
}

void AVaelPlayerController::OnEngDevice(int32 Step)
{
	if (AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>(); VaelCharacter != nullptr && VaelCharacter->IsEngineer())
	{
		VaelCharacter->GetEngineer()->CycleDevice(Step);
	}
}

void AVaelPlayerController::OnEngWeapon()
{
	if (AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>(); VaelCharacter != nullptr && VaelCharacter->IsEngineer())
	{
		VaelCharacter->GetEngineer()->CycleWeapon();
	}
}

void AVaelPlayerController::OnEngField()
{
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter == nullptr || !VaelCharacter->IsEngineer() || VaelCharacter->IsHelpless() || bGrimoireOpen)
	{
		return;
	}
	// The field box opens by a campfire (or at his workbench, where it is the whole bench)
	for (TActorIterator<AVaelWorkbench> It(GetWorld()); It; ++It)
	{
		if (FVector::Dist2D(It->GetActorLocation(), VaelCharacter->GetActorLocation()) < 700.0f)
		{
			It->Interact(VaelCharacter);
			return;
		}
	}
	for (TActorIterator<AVaelFireSpot> It(GetWorld()); It; ++It)
	{
		if (FVector::Dist2D(It->GetActorLocation(), VaelCharacter->GetActorLocation()) < 650.0f)
		{
			VaelCharacter->GetEngineer()->Restock();
			OpenCrafting(false);
			return;
		}
	}
	UVaelNoticeSubsystem::Post(this, NSLOCTEXT("VaelEngineer", "NoFire", "Den Feldkasten nur an einem Lagerfeuer"), FText::GetEmpty(), FLinearColor(FColor(158, 143, 125)), 2.0f);
}

TArray<const FVaelGear*> AVaelPlayerController::GetCraftList(int32 Tab, const UVaelEngineerComponent* Engineer)
{
	TArray<const FVaelGear*> List;
	for (const FVaelGear& Gear : VaelEngineerGear::GetAll())
	{
		// formulas of shots show only once he has found them by mixing
		if (static_cast<int32>(Gear.Kind) == Tab && (Engineer == nullptr || !Gear.IsFormula() || Engineer->IsFormulaKnown(Gear.Id)))
		{
			List.Add(&Gear);
		}
	}
	return List;
}

bool AVaelPlayerController::IsCraftTabOpen(int32 Tab, bool bAtWorkbench)
{
	return bAtWorkbench || Tab == static_cast<int32>(EVaelGearKind::Ammo) || Tab == static_cast<int32>(EVaelGearKind::Device)
		|| Tab == static_cast<int32>(EVaelGearKind::Refine) || Tab == VaelCraftTabMix || Tab == VaelCraftTabIdeas;
}

void AVaelPlayerController::TurnCraftTab(int32 Step)
{
	do
	{
		CraftTab = (CraftTab + Step + VaelCraftTabCount) % VaelCraftTabCount;
	}
	while (!IsCraftTabOpen(CraftTab, bCraftAtWorkbench));
	CraftSelection = 0;
}

TArray<FName> AVaelPlayerController::GetMixList(const AVaelCharacter* Player)
{
	TArray<FName> List;
	const UVaelMaterialBag* Bag = Player != nullptr ? Player->GetMaterialBag() : nullptr;
	for (const FName Material : VaelEngineerGear::GetMixMaterials())
	{
		const UVaelMaterial* Asset = VaelEngineerGear::LoadMaterial(Material);
		if (Bag != nullptr && Asset != nullptr && Bag->GetCount(Asset) > 0)
		{
			List.Add(Material);
		}
	}
	return List;
}

void AVaelPlayerController::ConfirmMix()
{
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	UVaelEngineerComponent* Engineer = VaelCharacter != nullptr ? VaelCharacter->GetEngineer() : nullptr;
	if (Engineer == nullptr)
	{
		return;
	}
	const TArray<FName> List = GetMixList(VaelCharacter);
	if (CraftSelection > 0)
	{
		// a material: pick it, or put it back
		if (!List.IsValidIndex(CraftSelection - 1))
		{
			return;
		}
		const FName Material = List[CraftSelection - 1];
		if (MixPicks.Contains(Material))
		{
			MixPicks.Remove(Material);
		}
		else if (MixPicks.Num() < 4)
		{
			MixPicks.Add(Material);
		}
		else
		{
			MixHint = NSLOCTEXT("VaelEngineer", "MixFull", "Höchstens vier Teile");
		}
		return;
	}
	// row 0: mix what is picked
	FName Found;
	const EVaelMixResult Result = Engineer->Mix(MixPicks, MixHint, Found);
	const FVaelGear* Gear = VaelEngineerGear::Find(Found);
	FText Title;
	switch (Result)
	{
	case EVaelMixResult::Learned:
		Title = FText::Format(NSLOCTEXT("VaelEngineer", "MixLearned", "Neue Formel: {0}"), Gear != nullptr ? Gear->Name : FText::GetEmpty());
		MixPicks.Reset();
		LastBrewTime = FPlatformTime::Seconds();
		break;
	case EVaelMixResult::Built:
		Title = FText::Format(NSLOCTEXT("VaelEngineer", "MixBuilt", "{0} gemischt"), Gear != nullptr ? Gear->Name : FText::GetEmpty());
		MixPicks.Reset();
		LastBrewTime = FPlatformTime::Seconds();
		break;
	case EVaelMixResult::Tried:
		Title = NSLOCTEXT("VaelEngineer", "MixTried", "Schon versucht: daraus wird nichts");
		break;
	case EVaelMixResult::Missing:
		Title = NSLOCTEXT("VaelEngineer", "MixMissingTitle", "So geht es nicht");
		break;
	default:
		Title = NSLOCTEXT("VaelEngineer", "MixNothing", "Daraus wird nichts");
		break;
	}
	UVaelNoticeSubsystem::Post(this, Title, MixHint, FLinearColor(FColor(206, 140, 70)), 3.0f);
	UE_LOG(LogVael, Log, TEXT("Engineer mix [%s]: %d %s (%s)"), *VaelEngineerGear::GetMixKey(MixPicks.IsEmpty() && Gear != nullptr ? TArray<FName>{ Gear->Hull, Gear->Core } : MixPicks),
		static_cast<int32>(Result), *Found.ToString(), *MixHint.ToString());
}

void AVaelPlayerController::PressMenuPageForTest(float Direction)
{
	OnMenuPage(FInputActionValue(Direction));
}

void AVaelPlayerController::StepFigure(int32 Row, int32 Step)
{
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	UVaelHeroSubsystem* Heroes = UVaelHeroSubsystem::Get(this);
	if (VaelCharacter == nullptr || Heroes == nullptr)
	{
		return;
	}
	FVaelHeroChoice Choice = Heroes->GetChoice(PlayerSlot);
	float& Value = Row == 0 ? Choice.Height : Choice.Build;
	Value = FMath::Clamp(FMath::RoundToFloat((Value + Step * 0.25f) * 4.0f) / 4.0f, -1.0f, 1.0f);
	Heroes->SetChoice(PlayerSlot, Choice);
	VaelCharacter->ApplyFigure(Choice.Height, Choice.Build);
}

void AVaelPlayerController::OpenCrafting(bool bAtWorkbench, int32 StartTab)
{
	bCraftAtWorkbench = bAtWorkbench;
	if (StartTab >= 0)
	{
		CraftTab = StartTab;
	}
	if (!IsCraftTabOpen(CraftTab, bAtWorkbench))
	{
		CraftTab = 1;
	}
	CraftSelection = 0;
	MixPicks.Reset();
	MixHint = FText::GetEmpty();
	OpenGrimoire(EVaelMenuPage::Craft);
}

void AVaelPlayerController::OnEngIgnite()
{
	if (AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>(); VaelCharacter != nullptr && VaelCharacter->IsEngineer())
	{
		VaelCharacter->GetEngineer()->IgniteAll();
	}
}

void AVaelPlayerController::UpdateClassControls()
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	UEnhancedInputLocalPlayerSubsystem* Subsystem = IsLocalPlayerController() ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()) : nullptr;
	if (VaelCharacter == nullptr || Subsystem == nullptr || MageMappingContext == nullptr)
	{
		return;
	}

	const uint8 ClassIndex = static_cast<uint8>(VaelCharacter->GetHeroClass());
	if (ActiveClassControls.IsSet() && ActiveClassControls.GetValue() == ClassIndex)
	{
		return;
	}
	ActiveClassControls = ClassIndex;

	// One layout per class: the mage, the Floromant, the engineer
	UInputMappingContext* Wanted = VaelCharacter->IsFloromant() ? FloromantMappingContext.Get() : VaelCharacter->IsEngineer() ? EngineerMappingContext.Get() : MageMappingContext.Get();
	for (UInputMappingContext* Context : { MageMappingContext.Get(), FloromantMappingContext.Get(), EngineerMappingContext.Get() })
	{
		if (Context != nullptr && Context != Wanted)
		{
			Subsystem->RemoveMappingContext(Context);
		}
	}
	Subsystem->AddMappingContext(Wanted, 0);
	bEngFireHeld = false;

	// Nothing held carries over into the other class
	bFireHeld[0] = bFireHeld[1] = false;
	bCrossUses = false;
	TowerPressTime[0] = TowerPressTime[1] = -1.0f;
}

void AVaelPlayerController::GetStreamingSourceLocationAndRotation(FVector& OutLocation, FRotator& OutRotation) const
{
	if (const APawn* ControlledPawn = GetPawn())
	{
		OutLocation = ControlledPawn->GetActorLocation();
		OutRotation = ControlledPawn->GetActorRotation();
		return;
	}

	Super::GetStreamingSourceLocationAndRotation(OutLocation, OutRotation);
}

void AVaelPlayerController::PlayerTick(float DeltaTime)
{
	UpdateSowHold();
	UpdateClassControls();
	UpdateTowerChord();
	UpdateHeldCast();
	UpdateEngineerFire();

	PreviousMoveDirection = MoveDirection;
	MoveDirection = FVector::ZeroVector;

	// Input handlers run in here
	Super::PlayerTick(DeltaTime);

	// Moving the mouse switches aiming over to the cursor
	float MouseX = 0.f;
	float MouseY = 0.f;
	if (IsFirstLocalPlayer() && GetMousePosition(MouseX, MouseY))
	{
		const FVector2D MousePosition(MouseX, MouseY);
		if (!bHasMousePosition)
		{
			LastMousePosition = MousePosition;
			bHasMousePosition = true;
		}
		else if (!MousePosition.Equals(LastMousePosition, MouseAimThreshold))
		{
			LastMousePosition = MousePosition;
			bUsingMouseAim = true;
		}
	}

	// Gamepad players lock on to enemies; mouse players aim exactly where they point
	const bool bStickAims = StickAim.Size() > 0.5f;
	AutoAim->UpdateTarget(DeltaTime, GetPawn(), bStickAims ? InputToWorldDirection(StickAim) : FVector::ZeroVector, !bUsingMouseAim);

	UpdateFacing();
}

AActor* AVaelPlayerController::GetAimTarget() const
{
	return AutoAim != nullptr ? AutoAim->GetTarget() : nullptr;
}

void AVaelPlayerController::OnMoveKeyboard(const FInputActionValue& Value)
{
	bUsingMouseAim = IsFirstLocalPlayer();
	ApplyMoveInput(Value.Get<FVector2D>());
}

void AVaelPlayerController::OnMoveGamepad(const FInputActionValue& Value)
{
	bUsingMouseAim = false;
	ApplyMoveInput(Value.Get<FVector2D>());
}

void AVaelPlayerController::OnAimStick(const FInputActionValue& Value)
{
	bUsingMouseAim = false;
	StickAim = Value.Get<FVector2D>();
}

void AVaelPlayerController::OnAimStickReleased()
{
	StickAim = FVector2D::ZeroVector;
}

void AVaelPlayerController::OnDodge()
{
	// Infested by the Tropfseuche: now and then the body resists and the action is lost
	if ((UVaelTropfseuche::Resists(GetPawn()) || UVaelMaden::Resists(GetPawn())))
	{
		return;
	}
	// A dodge shakes off part of the maggots
	UVaelMaden::ShakeOff(GetPawn());
	if (AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>())
	{
		// the Glutkrone is a tank: it does not dodge (Boris 11.12.)
		if (VaelCharacter->IsEngineer() && VaelCharacter->GetEngineer()->IsColossus())
		{
			return;
		}
		// The move input of this frame may not have been handled yet
		const FVector Direction = MoveDirection.IsNearlyZero() ? PreviousMoveDirection : MoveDirection;

		// Rooted, the Floromant dives through the roots to the tower that way; with none in reach the dodge tears the roots out
		if (VaelCharacter->IsFloromant() && VaelCharacter->GetFloromant()->IsRooted() && !VaelCharacter->IsHelpless())
		{
			UVaelFloromantComponent* Floromant = VaelCharacter->GetFloromant();
			const FVector Toward = VaelCharacter->GetActorLocation() + Direction.GetSafeNormal2D() * UVaelFloromantSettings::Get()->LeapRange * 0.5f;
			if (Floromant->RootDive(Toward))
			{
				return;
			}
			Floromant->TearOut();
		}
		if (VaelCharacter->StartDodge(Direction) && VaelCharacter->IsEngineer())
		{
			VaelCharacter->GetEngineer()->SetRollHeld(true);
			VaelCharacter->GetEngineer()->OnDodged();
		}
	}
}

void AVaelPlayerController::OnDodgeReleased()
{
	if (AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>(); VaelCharacter != nullptr && VaelCharacter->IsEngineer())
	{
		VaelCharacter->GetEngineer()->SetRollHeld(false);
	}
}

void AVaelPlayerController::OnLeave()
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UGameInstance* GameInstance = GetGameInstance();

	if (LocalPlayer == nullptr || GameInstance == nullptr || IsFirstLocalPlayer())
	{
		return;
	}

	// Removing the player destroys this controller, so wait until input handling is over
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(GameInstance,
		[GameInstance, WeakLocalPlayer = TWeakObjectPtr<ULocalPlayer>(LocalPlayer)]()
		{
			if (ULocalPlayer* LeavingPlayer = WeakLocalPlayer.Get())
			{
				GameInstance->RemoveLocalPlayer(LeavingPlayer);
			}
		}));
}

void AVaelPlayerController::OnElement(EVaelElement Element)
{
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter == nullptr || VaelCharacter->IsDodging() || VaelCharacter->IsHelpless())
	{
		return;
	}

	// On the gamepad the earth button uses what is close by instead, while no fight is going on
	if (Element == EVaelElement::Earth && GetInputGlyphs() != EVaelInputGlyphs::Keyboard)
	{
		if (IVaelInteractable* Interactable = Cast<IVaelInteractable>(GetPadInteractTarget()))
		{
			Interactable->Interact(VaelCharacter);
			return;
		}
	}

	VaelCharacter->GetElementComponent()->AddElement(Element);
}

AActor* AVaelPlayerController::GetPadInteractTarget() const
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	AActor* Target = VaelCharacter != nullptr ? UVaelInteractionSubsystem::FindNearest(VaelCharacter) : nullptr;
	if (Target == nullptr || AVaelSafeZone::IsSafe(GetWorld(), VaelCharacter->GetActorLocation()))
	{
		return Target;
	}

	// In a fight the button stays earth, so a chest or a plant nearby doesn't swallow a spell
	const float CombatRange = UVaelItemSettings::Get()->InteractCombatRange;
	for (TActorIterator<AVaelCreature> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && !It->IsOnPlayerSide() && FVector::Dist2D(It->GetActorLocation(), VaelCharacter->GetActorLocation()) < CombatRange)
		{
			return nullptr;
		}
	}

	return Target;
}

void AVaelPlayerController::OnMenuBelt()
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (!bGrimoireOpen || MenuPage != EVaelMenuPage::Inventory || BagTab != 1 || VaelCharacter == nullptr)
	{
		return;
	}
	const TArray<FVaelMaterialStack> Stacks = VaelCharacter->GetMaterialBag()->GetStacks(BagTab);
	if (Stacks.IsValidIndex(BagSelection))
	{
		VaelCharacter->GetMaterialBag()->ToggleBelt(Stacks[BagSelection].Material);
	}
}

void AVaelPlayerController::UsePotionNow()
{
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter == nullptr)
	{
		return;
	}
	// the potion on the active belt place; with an empty belt the healing potion as before
	const bool bDrank = VaelCharacter->GetMaterialBag()->UseBelt() || VaelCharacter->DrinkPotion();
	// Any potion washes the Tropfseuche out (Boris 2026-11-21: salt, water or a potion)
	if (bDrank && UVaelTropfseuche::Cure(VaelCharacter))
	{
		UE_LOG(LogVael, Log, TEXT("Tropfseuche: a potion washes the infestation off '%s'"), *VaelCharacter->GetName());
	}
	// and cleans off the maggots
	if (bDrank && UVaelMaden::WashOff(VaelCharacter))
	{
		UE_LOG(LogVael, Log, TEXT("Maden: a potion cleans '%s'"), *VaelCharacter->GetName());
	}
}

void AVaelPlayerController::OnPotion()
{
	// Die Gürteltaschen: a second press right after the first turns to the next belt place instead of drinking twice
	const double Now = FPlatformTime::Seconds();
	if (Now - LastPotionPress < 0.3)
	{
		GetWorldTimerManager().ClearTimer(PotionTapTimer);
		LastPotionPress = -10.0;
		if (const AVaelCharacter* Cycler = GetPawn<AVaelCharacter>())
		{
			Cycler->GetMaterialBag()->CycleBelt();
		}
		return;
	}
	LastPotionPress = Now;
	const AVaelCharacter* Holder = GetPawn<AVaelCharacter>();
	const bool bBeltInUse = Holder != nullptr && Holder->GetMaterialBag()->GetBelt().ContainsByPredicate([](const TObjectPtr<const UVaelMaterial>& Potion) { return Potion != nullptr; });
	if (!bBeltInUse)
	{
		UsePotionNow();
		return;
	}
	GetWorldTimerManager().SetTimer(PotionTapTimer, this, &AVaelPlayerController::UsePotionNow, 0.3f, false);
}

void AVaelPlayerController::OnCast()
{
	// Infested by the Tropfseuche: now and then the body resists and the action is lost
	if ((UVaelTropfseuche::Resists(GetPawn()) || UVaelMaden::Resists(GetPawn())))
	{
		return;
	}
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter != nullptr && !VaelCharacter->IsDodging() && !VaelCharacter->IsHelpless())
	{
		// Bring the aim up to date so the spell flies where the player points right now
		UpdateFacing();
		VaelCharacter->GetElementComponent()->CastQueue();
		bCastHeld = true;
		bHeldJumpStarted = false;
		HeldCastTime = GetWorld()->GetTimeSeconds();
	}
}

void AVaelPlayerController::OnCastReleased()
{
	bCastHeld = false;
	if (const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>())
	{
		VaelCharacter->GetElementComponent()->ReleaseHeld();
	}
}

void AVaelPlayerController::UpdateHeldCast()
{
	// A held Böe jumps again a moment after the last jump ends, towards where the player aims then
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	UVaelElementComponent* Elements = VaelCharacter != nullptr ? VaelCharacter->GetElementComponent() : nullptr;
	if (!bCastHeld || Elements == nullptr || !Elements->CanCastHeld() || VaelCharacter->IsHelpless() || UGameplayStatics::IsGamePaused(this))
	{
		return;
	}

	// Wait for the jump of the last cast to start (after its cast animation) and to end
	const float Now = GetWorld()->GetTimeSeconds();
	if (VaelCharacter->IsDodging())
	{
		bHeldJumpStarted = true;
		NextHeldCastTime = Now + UVaelMagicSettings::Get()->HeldGustPause;
		return;
	}

	if (!bHeldJumpStarted)
	{
		// A jump that never came (blocked, cast cut short) ends the hold
		if (Now - HeldCastTime > 1.5f)
		{
			Elements->ReleaseHeld();
		}
		return;
	}

	if (Now >= NextHeldCastTime)
	{
		UpdateFacing();
		bHeldJumpStarted = false;
		HeldCastTime = Now;
		Elements->CastHeld();
	}
}

FVector AVaelPlayerController::GetFloromantAim() const
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter == nullptr)
	{
		return FVector::ZeroVector;
	}

	// Where the mouse points; with the gamepad onto the enemy the aim is locked on, or a few steps ahead
	FVector AimLocation;
	if (!GetMouseAimLocation(AimLocation))
	{
		const AActor* Target = GetAimTarget();
		AimLocation = Target != nullptr ? Target->GetActorLocation()
			: VaelCharacter->GetActorLocation() + UVaelFormulaAbility::GetAimDirection(VaelCharacter) * UVaelFloromantSettings::Get()->ThrowRange * 0.6f;
	}
	return AimLocation;
}

// ---------------------------------------------------------------- Floromant controls

void AVaelPlayerController::OnFireHand(bool bLeft, bool bHeld)
{
	// Infested by the Tropfseuche: now and then the body resists and the action is lost
	if (bHeld && (UVaelTropfseuche::Resists(GetPawn()) || UVaelMaden::Resists(GetPawn())))
	{
		return;
	}
	bFireHeld[bLeft ? 0 : 1] = bHeld;

	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter == nullptr || !VaelCharacter->IsFloromant())
	{
		return;
	}
	if (bHeld)
	{
		UpdateFacing();
	}
	VaelCharacter->GetFloromant()->SetHandFiring(bLeft, bHeld);
}

bool AVaelPlayerController::IsInFight() const
{
	const APawn* PlayerPawn = GetPawn();
	if (PlayerPawn == nullptr)
	{
		return false;
	}
	const float CombatRange = UVaelItemSettings::Get()->InteractCombatRange;
	for (TActorIterator<AVaelCreature> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && !It->IsOnPlayerSide() && FVector::Dist2D(It->GetActorLocation(), PlayerPawn->GetActorLocation()) < CombatRange)
		{
			return true;
		}
	}
	return false;
}

void AVaelPlayerController::OnCrossStarted()
{
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	bCrossUses = false;
	if (VaelCharacter == nullptr || !VaelCharacter->IsFloromant() || VaelCharacter->IsDodging() || VaelCharacter->IsHelpless())
	{
		return;
	}

	// Outside of fights the button uses what is close by (on the gamepad, like the earth button of the mage). Sowing is gone from it
	// (Boris 2026-12-17): seeds go only into the beds of the Refugium, out there plants grow by themselves or from the Keimpelz
	if (!IsInFight())
	{
		if (GetInputGlyphs() != EVaelInputGlyphs::Keyboard)
		{
			if (IVaelInteractable* Interactable = Cast<IVaelInteractable>(GetPadInteractTarget()))
			{
				bCrossUses = true;
				Interactable->Interact(VaelCharacter);
				return;
			}
		}
	}

	// The Kreuzschuss: the hands stop firing and grow together while it charges
	UpdateFacing();
	PressSlot(EVaelArtKey::Cross, true);
}

void AVaelPlayerController::OnCrossEnded()
{
	// A press that used or sowed ends here. Let go before the seed went in it was a tap: the Kreuzschuss after all (Boris
	// 2026-11-06: crossing sometimes did nothing outside fights, the press was waiting to sow)
	if (bCrossUses)
	{
		const bool bWasSowTap = SowHoldStart >= 0.0f;
		bCrossUses = false;
		SowHoldStart = -1.0f;
		AVaelCharacter* Crosser = GetPawn<AVaelCharacter>();
		if (bWasSowTap && Crosser != nullptr && Crosser->IsFloromant() && !Crosser->GetFloromant()->GetFireLimb()->GetArtOn(EVaelArtKey::Cross).IsSet())
		{
			UpdateFacing();
			PressSlot(EVaelArtKey::Cross, true);
			PressSlot(EVaelArtKey::Cross, false);
		}
		return;
	}
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter != nullptr && VaelCharacter->IsFloromant())
	{
		PressSlot(EVaelArtKey::Cross, false);
	}
}

void AVaelPlayerController::OnSwapHands()
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter != nullptr && VaelCharacter->IsFloromant() && !VaelCharacter->IsHelpless())
	{
		VaelCharacter->GetFloromant()->SwapHands();
	}
}

void AVaelPlayerController::OnRoot()
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter != nullptr && VaelCharacter->IsFloromant())
	{
		PressSlot(EVaelArtKey::Square, true);
	}
}

void AVaelPlayerController::OnRootReleased()
{
	PressSlot(EVaelArtKey::Square, false);
}

void AVaelPlayerController::OnSlotTriangle(bool bDown)
{
	PressSlot(EVaelArtKey::Triangle, bDown);
}

bool AVaelPlayerController::PressSlot(EVaelArtKey Key, bool bDown)
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter == nullptr || !VaelCharacter->IsFloromant() || (bDown && VaelCharacter->IsHelpless()))
	{
		return false;
	}
	UVaelFloromantComponent* Floromant = VaelCharacter->GetFloromant();
	const FName Knot = Floromant->GetAdernbaum()->GetSlot(Key);
	if (Knot.IsNone())
	{
		return false;
	}
	if (Knot == TEXT("F_A3") || Knot == TEXT("F_S3"))
	{
		return UseArtKey(Key, bDown);
	}
	// The Kreuzschuss charges while held
	if (Knot == TEXT("kreuzschuss"))
	{
		if (bDown)
		{
			UpdateFacing();
			Floromant->StartCross();
		}
		else
		{
			Floromant->ReleaseCross();
		}
		return true;
	}
	if (!bDown)
	{
		return true;
	}
	if (Knot == TEXT("F_st0"))
	{
		Floromant->ToggleRoot();
	}
	else if (Knot == TEXT("F_st1"))
	{
		Floromant->RootGrip(GetFloromantAim());
	}
	else if (Knot == TEXT("F_st2"))
	{
		Floromant->RootLeap(GetFloromantAim());
	}
	else if (Knot == TEXT("E_st0"))
	{
		Floromant->WingLeap(GetFloromantAim());
	}
	return true;
}

bool AVaelPlayerController::UseArtKey(EVaelArtKey Key, bool bDown) const
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter == nullptr || !VaelCharacter->IsFloromant())
	{
		return false;
	}
	UVaelFireLimbComponent* Limb = VaelCharacter->GetFloromant()->GetFireLimb();
	return bDown ? Limb->PressKey(Key) : Limb->ReleaseKey(Key);
}

void AVaelPlayerController::OnTower(bool bLeft)
{
	// Infested by the Tropfseuche: now and then the body resists and the action is lost
	if ((UVaelTropfseuche::Resists(GetPawn()) || UVaelMaden::Resists(GetPawn())))
	{
		return;
	}
	// L2 / R2 (Boris 2026-11-19): tapped the tower sprouts ahead, held a mark shows where it goes; both pressed together are the
	// pair: held they aim its seed, tapped they are the Turmruf
	const int32 Side = bLeft ? 0 : 1;
	const float Now = GetWorld()->GetTimeSeconds();
	TowerPressTime[Side] = Now;
	bTowerDown[Side] = true;
	const int32 Other = 1 - Side;
	if (!bTowerChord && bTowerDown[Other] && TowerPressTime[Other] >= 0.0f && Now - TowerPressTime[Other] <= UVaelFloromantSettings::Get()->TowerChordDelay)
	{
		bTowerChord = true;
		bTowerChordAimed = false;
		TowerChordStart = Now;
	}
}

void AVaelPlayerController::OnTowerReleased(bool bLeft)
{
	const int32 Side = bLeft ? 0 : 1;
	if (TowerPressTime[Side] < 0.0f)
	{
		return;
	}
	bTowerDown[Side] = false;
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	UVaelFloromantComponent* Floromant = VaelCharacter != nullptr && VaelCharacter->IsFloromant() && !VaelCharacter->IsHelpless() ? VaelCharacter->GetFloromant() : nullptr;
	const float Now = GetWorld()->GetTimeSeconds();
	const float Hold = UVaelFloromantSettings::Get()->TowerAimHold;

	if (bTowerChord)
	{
		// The pair waits for both to be let go
		if (bTowerDown[0] || bTowerDown[1])
		{
			return;
		}
		if (Floromant != nullptr)
		{
			if (bTowerChordAimed)
			{
				Floromant->SowSymbiosis(TowerAimAt);
			}
			else if (Now - TowerChordStart < Hold)
			{
				Floromant->Overgrow();
			}
			Floromant->ShowTowerAim(0, FVector::ZeroVector);
		}
		bTowerChord = false;
		bTowerChordAimed = false;
		bTowerAimShown = false;
		TowerPressTime[0] = TowerPressTime[1] = -1.0f;
		return;
	}

	const bool bAimed = Now - TowerPressTime[Side] >= Hold;
	TowerPressTime[Side] = -1.0f;
	if (Floromant != nullptr)
	{
		if (bAimed)
		{
			Floromant->RootTower(bLeft, &TowerAimAt);
		}
		else
		{
			Floromant->RootTower(bLeft);
		}
		if (!bTowerDown[1 - Side])
		{
			Floromant->ShowTowerAim(0, FVector::ZeroVector);
			bTowerAimShown = false;
		}
	}
}

void AVaelPlayerController::UpdateTowerChord()
{
	if (TowerPressTime[0] < 0.0f && TowerPressTime[1] < 0.0f)
	{
		return;
	}

	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter == nullptr || !VaelCharacter->IsFloromant() || VaelCharacter->IsHelpless())
	{
		TowerPressTime[0] = TowerPressTime[1] = -1.0f;
		bTowerDown[0] = bTowerDown[1] = false;
		bTowerChord = false;
		return;
	}

	// Held: the mark shows where it goes, wandering out the longer it is held; both held: the seed of the pair
	UVaelFloromantComponent* Floromant = VaelCharacter->GetFloromant();
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const float Now = GetWorld()->GetTimeSeconds();
	if (bTowerChord)
	{
		const float Held = Now - TowerChordStart;
		if (bTowerDown[0] && bTowerDown[1] && Held >= Settings->TowerAimHold)
		{
			bTowerChordAimed = true;
			TowerAimAt = SteerTowerAim(Floromant, Held - Settings->TowerAimHold);
			Floromant->ShowTowerAim(3, TowerAimAt);
		}
		return;
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float Held = TowerPressTime[Side] >= 0.0f ? Now - TowerPressTime[Side] : 0.0f;
		if (bTowerDown[Side] && Held >= FMath::Max(Settings->TowerAimHold, Settings->TowerChordDelay))
		{
			TowerAimAt = SteerTowerAim(Floromant, Held - Settings->TowerAimHold);
			Floromant->ShowTowerAim(Side + 1, TowerAimAt);
		}
	}
}

FVector AVaelPlayerController::SteerTowerAim(UVaelFloromantComponent* Floromant, float AimSeconds)
{
	// The mark appears a little way ahead of her
	if (!bTowerAimShown)
	{
		bTowerAimShown = true;
		bTowerAimSteered = false;
		return Floromant->GetTowerAimPoint(0.4f);
	}
	// The right stick moves it over the ground, the way the stick points on the screen; let go, it stays where it is
	if (!bUsingMouseAim && StickAim.SizeSquared() > FMath::Square(0.2f))
	{
		bTowerAimSteered = true;
		const float Yaw = PlayerCameraManager != nullptr ? PlayerCameraManager->GetCameraRotation().Yaw : GetControlRotation().Yaw;
		const FVector Ahead = FRotator(0.0f, Yaw, 0.0f).Vector();
		const FVector Right = FRotator(0.0f, Yaw + 90.0f, 0.0f).Vector();
		const float Speed = 700.0f;
		return Floromant->KeepTowerAim(TowerAimAt + (Ahead * StickAim.Y + Right * StickAim.X) * Speed * GetWorld()->GetDeltaSeconds());
	}
	if (bTowerAimSteered || !bUsingMouseAim)
	{
		return Floromant->KeepTowerAim(TowerAimAt);
	}
	// With the mouse it wanders out the longer it is held
	return Floromant->GetTowerAimPoint(AimSeconds);
}

void AVaelPlayerController::OnPageBelt(int32 Step)
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter != nullptr && VaelCharacter->IsFloromant())
	{
		VaelCharacter->GetFloromant()->PageHandBelt(Step);
	}
}

void AVaelPlayerController::OnFlipMedallion()
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter != nullptr && VaelCharacter->IsFloromant())
	{
		VaelCharacter->GetFloromant()->FlipWheel();
	}
}

void AVaelPlayerController::OnPutOnHand(bool bLeft)
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter != nullptr && VaelCharacter->IsFloromant())
	{
		VaelCharacter->GetFloromant()->PutOnHand(bLeft);
	}
}

void AVaelPlayerController::OnReload()
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter != nullptr && VaelCharacter->IsFloromant())
	{
		VaelCharacter->GetFloromant()->ReloadHands();
	}
}

void AVaelPlayerController::OnRise(bool bPressed)
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter == nullptr || !VaelCharacter->IsFloromant())
	{
		return;
	}

	// A press switches between hovering and up high; or, set so in the project settings, she stays up only while it is held
	UVaelFloromantComponent* Floromant = VaelCharacter->GetFloromant();
	if (UVaelFloromantSettings::Get()->bRiseToggles)
	{
		if (bPressed)
		{
			Floromant->ToggleRise();
		}
	}
	else
	{
		Floromant->SetRiseHeld(bPressed);
	}
}

void AVaelPlayerController::OnHerbarium()
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter != nullptr && VaelCharacter->IsFloromant())
	{
		VaelCharacter->GetFloromant()->OpenHerbarium();
	}
}

void AVaelPlayerController::OnClearQueue()
{
	// On the gamepad a player who carries seeds and stands in peace sows by holding L1 / LB; a short tap acts when the button is let go
	const AVaelCharacter* Sower = GetPawn<AVaelCharacter>();
	if (Sower != nullptr && GetInputGlyphs() != EVaelInputGlyphs::Keyboard && Sower->GetElementComponent()->GetQueue().IsEmpty() && CanStartSowing())
	{
		SowHoldStart = GetWorld()->GetTimeSeconds();
		bSowHoldDeferred = true;
		return;
	}

	DiscardOrDrink();
}

void AVaelPlayerController::DiscardOrDrink()
{
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter == nullptr)
	{
		return;
	}

	// L1 / LB discards queued elements; with none queued it drinks a healing potion. The right mouse button only discards.
	UVaelElementComponent* Elements = VaelCharacter->GetElementComponent();
	if (Elements->GetQueue().IsEmpty() && GetInputGlyphs() != EVaelInputGlyphs::Keyboard)
	{
		OnPotion();
		return;
	}

	Elements->ClearQueue();
}

void AVaelPlayerController::OnInteract()
{
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (IVaelInteractable* Interactable = Cast<IVaelInteractable>(UVaelInteractionSubsystem::FindNearest(VaelCharacter)))
	{
		Interactable->Interact(VaelCharacter);
		return;
	}

	// Nothing to use: held, the button sows a seed
	SowHoldStart = GetWorld()->GetTimeSeconds();
	bSowHoldDeferred = false;
}

bool AVaelPlayerController::CanStartSowing() const
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	const UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(this);
	if (VaelCharacter == nullptr || Garden == nullptr || VaelCharacter->IsHelpless() || !Garden->CanSow(VaelCharacter))
	{
		return false;
	}

	// Not in a fight: there the button keeps doing what it always does
	return !IsInFight();
}

void AVaelPlayerController::UpdateSowHold()
{
	if (SowHoldStart < 0.0f || GetWorld()->GetTimeSeconds() - SowHoldStart < UVaelGardenSettings::Get()->SowHoldSeconds)
	{
		return;
	}

	// Held long enough: the seed goes into the ground, and the tap the button would have meant is dropped
	SowHoldStart = -1.0f;
	bSowHoldDeferred = false;

	if (UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(this))
	{
		Garden->Sow(GetPawn<AVaelCharacter>());
	}
}

void AVaelPlayerController::OnSowHoldEnd()
{
	const bool bWasTap = SowHoldStart >= 0.0f && bSowHoldDeferred;
	SowHoldStart = -1.0f;
	bSowHoldDeferred = false;

	// Let go early: L1 / LB does what a tap always did
	if (bWasTap)
	{
		DiscardOrDrink();
	}
}

void AVaelPlayerController::ApplyMoveInput(const FVector2D& Input)
{
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter == nullptr || VaelCharacter->IsDodging() || VaelCharacter->IsHelpless() || UVaelAngst::IsBound(VaelCharacter))
	{
		return;
	}

	FVector Direction = InputToWorldDirection(Input).GetClampedToMaxSize(1.0f);

	// Confused (Wachbeere): the steps drift off course, the drift itself wanders slowly back and forth
	if (UVaelCombatStatics::HasStatus(VaelCharacter, EVaelStatus::Confused))
	{
		const float Time = GetWorld()->GetTimeSeconds() + PlayerSlot * 1.7f;
		const float Drift = 110.0f * FMath::Sin(Time * 0.9f) + 30.0f * FMath::Sin(Time * 2.3f);
		Direction = Direction.RotateAngleAxis(Drift, FVector::UpVector);
	}

	// Infested by the Tropfseuche: the body pulls a little off course, the stronger the strain the more
	if (const float SeuchenDrift = UVaelTropfseuche::GetDrift(VaelCharacter, GetWorld()->GetTimeSeconds() + PlayerSlot * 2.3f))
	{
		Direction = Direction.RotateAngleAxis(SeuchenDrift, FVector::UpVector);
	}
	// Maggots on the body make it twitch off course, the more the worse
	if (const float MadenDrift = UVaelMaden::GetDrift(VaelCharacter, GetWorld()->GetTimeSeconds() + PlayerSlot * 1.7f))
	{
		Direction = Direction.RotateAngleAxis(MadenDrift, FVector::UpVector);
	}

	// Don't walk out of the area the shared camera can show
	if (const AVaelSharedCamera* SharedCamera = GetSharedCamera())
	{
		Direction = SharedCamera->ConstrainMoveDirection(VaelCharacter->GetActorLocation(), Direction);
	}

	VaelCharacter->AddMovementInput(Direction, 1.0f, false);
	MoveDirection += Direction;

	UE_LOG(LogVael, VeryVerbose, TEXT("Player slot %d: move input %s, pawn at %s"), PlayerSlot, *Input.ToString(), *VaelCharacter->GetActorLocation().ToCompactString());
}

FVector AVaelPlayerController::InputToWorldDirection(const FVector2D& Input) const
{
	const AVaelSharedCamera* SharedCamera = GetSharedCamera();
	const FRotationMatrix YawMatrix(FRotator(0.f, SharedCamera != nullptr ? SharedCamera->GetCameraYaw() : 0.f, 0.f));

	return YawMatrix.GetUnitAxis(EAxis::X) * Input.Y + YawMatrix.GetUnitAxis(EAxis::Y) * Input.X;
}

void AVaelPlayerController::UpdateFacing()
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter == nullptr)
	{
		return;
	}

	FVector Facing = FVector::ZeroVector;

	const AActor* AimTarget = GetAimTarget();

	if (bUsingMouseAim)
	{
		GetMouseAimDirection(Facing);
	}
	else if (AimTarget != nullptr)
	{
		Facing = AimTarget->GetActorLocation() - VaelCharacter->GetActorLocation();
	}
	else if (!StickAim.IsNearlyZero())
	{
		Facing = InputToWorldDirection(StickAim);
	}
	else
	{
		Facing = MoveDirection;
	}

	Facing = Facing.GetSafeNormal2D();
	if (!Facing.IsNearlyZero())
	{
		// The character movement component turns the pawn towards the control rotation
		SetControlRotation(FRotator(0.f, Facing.Rotation().Yaw, 0.f));
	}
}

bool AVaelPlayerController::GetMouseAimDirection(FVector& OutDirection) const
{
	const APawn* ControlledPawn = GetPawn();

	FVector RayOrigin;
	FVector RayDirection;
	if (ControlledPawn == nullptr || !DeprojectMousePositionToWorld(RayOrigin, RayDirection) || FMath::IsNearlyZero(RayDirection.Z))
	{
		return false;
	}

	// Intersect the cursor ray with the ground plane at the pawn's feet
	const FVector PawnLocation = ControlledPawn->GetActorLocation();
	const float GroundHeight = PawnLocation.Z - ControlledPawn->GetSimpleCollisionHalfHeight();
	const float RayLength = (GroundHeight - RayOrigin.Z) / RayDirection.Z;
	if (RayLength <= 0.f)
	{
		return false;
	}

	OutDirection = RayOrigin + RayDirection * RayLength - PawnLocation;
	OutDirection.Z = 0.f;

	return !OutDirection.IsNearlyZero();
}

bool AVaelPlayerController::GetMouseAimLocation(FVector& OutLocation) const
{
	FVector Direction;
	if (!bUsingMouseAim || !GetMouseAimDirection(Direction))
	{
		return false;
	}

	OutLocation = GetPawn()->GetActorLocation() + Direction;
	return true;
}

void AVaelPlayerController::UseSharedCamera()
{
	if (!IsLocalPlayerController())
	{
		return;
	}

	if (AVaelSharedCamera* SharedCamera = GetSharedCamera())
	{
		SetViewTarget(SharedCamera);
	}
}

AVaelSharedCamera* AVaelPlayerController::GetSharedCamera() const
{
	AVaelGameMode* GameMode = GetWorld() != nullptr ? GetWorld()->GetAuthGameMode<AVaelGameMode>() : nullptr;

	return GameMode != nullptr ? GameMode->GetSharedCamera() : nullptr;
}

EVaelInputGlyphs AVaelPlayerController::GetInputGlyphs() const
{
	// Without information the first player uses keyboard and mouse, everybody else a controller
	bool bUsesGamepad = !IsFirstLocalPlayer();
	FString DeviceName;

	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const UInputDeviceSubsystem* InputDevices = UInputDeviceSubsystem::Get();
	if (LocalPlayer != nullptr && InputDevices != nullptr)
	{
		const FHardwareDeviceIdentifier Device = InputDevices->GetMostRecentlyUsedHardwareDevice(LocalPlayer->GetPlatformUserId());
		if (Device.PrimaryDeviceType == EHardwareDevicePrimaryType::Gamepad)
		{
			bUsesGamepad = true;
			DeviceName = Device.HardwareDeviceIdentifier.ToString() + TEXT(" ") + Device.InputClassName.ToString();
		}
		else if (Device.PrimaryDeviceType == EHardwareDevicePrimaryType::KeyboardAndMouse)
		{
			bUsesGamepad = false;
		}
	}

	if (!bUsesGamepad)
	{
		return EVaelInputGlyphs::Keyboard;
	}

	switch (UVaelUISettings::Get()->GamepadGlyphs)
	{
	case EVaelGamepadGlyphPreference::Xbox:
		return EVaelInputGlyphs::Xbox;
	case EVaelGamepadGlyphPreference::PlayStation:
		return EVaelInputGlyphs::PlayStation;
	default:
		break;
	}

	const bool bPlayStation = DeviceName.Contains(TEXT("Dual")) || DeviceName.Contains(TEXT("PlayStation")) || DeviceName.Contains(TEXT("PS4")) || DeviceName.Contains(TEXT("PS5"));
	return bPlayStation ? EVaelInputGlyphs::PlayStation : EVaelInputGlyphs::Xbox;
}

void AVaelPlayerController::OnQuickSlot(int32 SlotIndex)
{
	// Infested by the Tropfseuche: now and then the body resists and the action is lost
	if ((UVaelTropfseuche::Resists(GetPawn()) || UVaelMaden::Resists(GetPawn())))
	{
		return;
	}
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter != nullptr && !VaelCharacter->IsDodging() && !VaelCharacter->IsHelpless() && !UGameplayStatics::IsGamePaused(this))
	{
		// Bring the aim up to date so the spell flies where the player points right now
		UpdateFacing();
		VaelCharacter->GetElementComponent()->CastQuickSlot(SlotIndex);
	}
}

void AVaelPlayerController::OnToggleGrimoire()
{
	if (bGrimoireOpen)
	{
		CloseGrimoire();
	}
	else
	{
		OpenGrimoire();
	}
}

void AVaelPlayerController::ToggleMap()
{
	const bool bWasOpen = bMapOpen;
	bMapOpen = !bMapOpen && !bGrimoireOpen;
	MapCampSelection = 0;
	NextNavigateTime = 0.0;

	// The open map takes the menu keys: up and down choose a camp, confirm travels there
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (InputSubsystem != nullptr && MenuMappingContext != nullptr && bWasOpen != bMapOpen)
	{
		if (bMapOpen)
		{
			InputSubsystem->AddMappingContext(MenuMappingContext, 1);
		}
		else
		{
			InputSubsystem->RemoveMappingContext(MenuMappingContext);
		}
	}
}

bool AVaelPlayerController::TravelToCamp(int32 Index)
{
	const UVaelWorldMap* Map = UVaelWorldMap::ForWorld(GetWorld());
	const UVaelProgressSubsystem* Progress = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UVaelProgressSubsystem>() : nullptr;
	const TArray<FVaelMapLabel> Camps = Progress != nullptr ? Progress->GetFoundCamps(Map) : TArray<FVaelMapLabel>();
	if (!Camps.IsValidIndex(Index))
	{
		return false;
	}

	// The whole group goes, standing round the fire
	int32 Placed = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APawn* Member = It->Get() != nullptr ? It->Get()->GetPawn() : nullptr)
		{
			const float Angle = Placed * HALF_PI + 0.4f;
			VaelTravel::Land(Member, Camps[Index].Location + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * 320.0f);
			++Placed;
		}
	}
	UE_LOG(LogVael, Log, TEXT("Travel: group of %d to %s"), Placed, *Camps[Index].Name.ToString());
	if (bMapOpen)
	{
		ToggleMap();
	}
	return true;
}

void AVaelPlayerController::OpenRootChoice(AVaelWurzelpfad* From)
{
	if (From == nullptr || bGrimoireOpen)
	{
		return;
	}
	if (bMapOpen)
	{
		ToggleMap();
	}
	const bool bWasOpen = RootChoiceFrom.IsValid();
	RootChoiceFrom = From;
	RootChoiceSelection = 0;
	NextNavigateTime = 0.0;
	// The list takes the menu keys like the map: up and down choose, confirm travels
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (!bWasOpen && InputSubsystem != nullptr && MenuMappingContext != nullptr)
	{
		InputSubsystem->AddMappingContext(MenuMappingContext, 1);
	}
}

void AVaelPlayerController::ConfirmRootChoice(int32 Index)
{
	AVaelWurzelpfad* Arch = RootChoiceFrom.Get();
	const TArray<AVaelWurzelpfad*> Ways = Arch != nullptr ? Arch->GetDestinations() : TArray<AVaelWurzelpfad*>();
	CloseRootChoice();
	if (Ways.IsValidIndex(Index))
	{
		Arch->TravelTo(Ways[Index]);
	}
}

void AVaelPlayerController::CloseRootChoice()
{
	if (RootChoiceFrom.IsExplicitlyNull())
	{
		return;
	}
	RootChoiceFrom = nullptr;
	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (InputSubsystem != nullptr && MenuMappingContext != nullptr && !bMapOpen && !bGrimoireOpen)
	{
		InputSubsystem->RemoveMappingContext(MenuMappingContext);
	}
}

bool AVaelPlayerController::OpenGrimoire(EVaelMenuPage Page)
{
	if (bGrimoireOpen || GetPawn<AVaelCharacter>() == nullptr)
	{
		return false;
	}

	// One grimoire for the group: nobody else may open it while the game is paused
	if (UGameplayStatics::IsGamePaused(this))
	{
		return false;
	}

	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (InputSubsystem == nullptr || MenuMappingContext == nullptr)
	{
		return false;
	}

	bGrimoireOpen = true;
	bMapOpen = false;
	MenuPage = Page;
	NextNavigateTime = 0.0;

	// A Floromant opens her Keimgeflecht where the mage finds his formulas
	const AVaelCharacter* Opener = GetPawn<AVaelCharacter>();
	if (MenuPage == EVaelMenuPage::Formulas && Opener != nullptr && Opener->IsFloromant())
	{
		MenuPage = EVaelMenuPage::Keimgeflecht;
	}
	// The engineer unrolls his Werkrolle there
	if (MenuPage == EVaelMenuPage::Formulas && Opener != nullptr && Opener->IsEngineer())
	{
		MenuPage = EVaelMenuPage::Werkrolle;
		WerkrolleSelection = FMath::Clamp(WerkrolleSelection, 0, FMath::Max(GetWerkrolleList(GetPawn<AVaelCharacter>() != nullptr ? GetPawn<AVaelCharacter>()->GetEngineer() : nullptr).Num() - 1, 0));
	}
	// The whole Schwarzglut set lies in his toolbox to be tried out (Boris 17.11.)
	if (Opener != nullptr && Opener->IsEngineer() && Opener->GetEngineer() != nullptr)
	{
		Opener->GetEngineer()->PutTestArmorInToolbox();
	}
	KeimCursor.Carried = -1;

	// The page of class and body starts on what the player plays
	if (const UVaelHeroSubsystem* Heroes = UVaelHeroSubsystem::Get(this))
	{
		const FVaelHeroChoice Current = Heroes->GetChoice(PlayerSlot);
		HeroSelection = (Current.Class == EVaelHeroClass::Engineer ? 4 : Current.Class == EVaelHeroClass::Floromant ? 2 : 0) + (Current.bFemale ? 1 : 0);
	}
	InputSubsystem->AddMappingContext(MenuMappingContext, 1);
	UGameplayStatics::SetGamePaused(this, true);

	// A mage calls the book first; the menu comes up out of it once it lies open
	GrimoireOpenTime = GetWorld()->GetRealTimeSeconds();
	GrimoireRevealDelay = 0.0f;
	if (UVaelFloatingGrimoireComponent* Book = GetPawn<AVaelCharacter>()->GetFloatingGrimoire())
	{
		Book->SetMenuOpen(true);
		GrimoireRevealDelay = Book->GetSecondsUntilOpen();
	}

	return true;
}

float AVaelPlayerController::GetGrimoireReveal() const
{
	return FMath::Clamp((GetWorld()->GetRealTimeSeconds() - GrimoireOpenTime - GrimoireRevealDelay) / GrimoireRevealSeconds, 0.0f, 1.0f);
}

void AVaelPlayerController::CloseGrimoire()
{
	if (!bGrimoireOpen)
	{
		return;
	}

	bGrimoireOpen = false;
	if (const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>())
	{
		VaelCharacter->GetFloatingGrimoire()->SetMenuOpen(false);
	}
	OpenShop.Reset();
	SowBed.Reset();
	if (IsPlacePage())
	{
		MenuPage = EVaelMenuPage::Formulas;
	}

	if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		InputSubsystem->RemoveMappingContext(MenuMappingContext);
	}

	UGameplayStatics::SetGamePaused(this, false);
}

void AVaelPlayerController::OnMenuNavigate(const FInputActionValue& Value)
{
	const float Direction = Value.Get<float>();
	const UGameInstance* GameInstance = GetGameInstance();
	const UVaelGrimoireSubsystem* Grimoire = GameInstance != nullptr ? GameInstance->GetSubsystem<UVaelGrimoireSubsystem>() : nullptr;

	// At an arch: choose among the awake Wurzelpfade
	if (AVaelWurzelpfad* Arch = RootChoiceFrom.Get())
	{
		if (FMath::Abs(Direction) < 0.5f)
		{
			return;
		}
		const double ChoiceNow = FPlatformTime::Seconds();
		if (NextNavigateTime > 0.0 && ChoiceNow < NextNavigateTime)
		{
			return;
		}
		NextNavigateTime = ChoiceNow + (NextNavigateTime > 0.0 ? MenuRepeatInterval : MenuRepeatDelay);
		const int32 NumWays = Arch->GetDestinations().Num();
		if (NumWays > 0)
		{
			RootChoiceSelection = (RootChoiceSelection + (Direction > 0.0f ? -1 : 1) + NumWays) % NumWays;
		}
		return;
	}

	// On the open map: choose among the found camps
	if (!bGrimoireOpen && bMapOpen && FMath::Abs(Direction) >= 0.5f)
	{
		const double MapNow = FPlatformTime::Seconds();
		if (NextNavigateTime > 0.0 && MapNow < NextNavigateTime)
		{
			return;
		}
		NextNavigateTime = MapNow + (NextNavigateTime > 0.0 ? MenuRepeatInterval : MenuRepeatDelay);
		const UVaelProgressSubsystem* Progress = GameInstance != nullptr ? GameInstance->GetSubsystem<UVaelProgressSubsystem>() : nullptr;
		const int32 NumCamps = Progress != nullptr ? Progress->GetFoundCamps(UVaelWorldMap::ForWorld(GetWorld())).Num() : 0;
		if (NumCamps > 0)
		{
			MapCampSelection = (MapCampSelection + (Direction > 0.0f ? -1 : 1) + NumCamps) % NumCamps;
		}
		return;
	}

	if (!bGrimoireOpen || Grimoire == nullptr || FMath::Abs(Direction) < 0.5f)
	{
		return;
	}

	// One step right away, then repeating while held
	const double Now = FPlatformTime::Seconds();
	if (NextNavigateTime > 0.0 && Now < NextNavigateTime)
	{
		return;
	}

	NextNavigateTime = Now + (NextNavigateTime > 0.0 ? MenuRepeatInterval : MenuRepeatDelay);

	// Up on the stick or key is positive and moves the selection up the list
	const int32 Step = Direction > 0.0f ? -1 : 1;

	if (MenuPage == EVaelMenuPage::Keimgeflecht)
	{
		NavigateKeimgeflecht(0, Step);
		return;
	}
	if (MenuPage == EVaelMenuPage::Adernbaum)
	{
		NavigateAst(0, Step);
		return;
	}

	if (MenuPage == EVaelMenuPage::Inventory)
	{
		NavigateInventory(0, Step);
		return;
	}

	if (MenuPage == EVaelMenuPage::Hero)
	{
		HeroSelection = FMath::Clamp(HeroSelection + Step, 0, UVaelHeroSubsystem::NumListedChoices + UVaelHeroSubsystem::NumFigureRows - 1);
		return;
	}

	if (MenuPage == EVaelMenuPage::Craft)
	{
		const AVaelCharacter* Crafter = GetPawn<AVaelCharacter>();
		const int32 Rows = CraftTab == VaelCraftTabMix ? GetMixList(Crafter).Num() + 1 : CraftTab == VaelCraftTabIdeas ? VaelEngineerIdeas::GetAll().Num() : GetCraftList(CraftTab, Crafter != nullptr ? Crafter->GetEngineer() : nullptr).Num();
		CraftSelection = FMath::Clamp(CraftSelection + Step, 0, FMath::Max(Rows - 1, 0));
		return;
	}

	if (MenuPage == EVaelMenuPage::Werkrolle)
	{
		WerkrolleSelection = FMath::Clamp(WerkrolleSelection + Step, 0, FMath::Max(GetWerkrolleList(GetPawn<AVaelCharacter>() != nullptr ? GetPawn<AVaelCharacter>()->GetEngineer() : nullptr).Num() - 1, 0));
		return;
	}

	if (MenuPage == EVaelMenuPage::Brew)
	{
		const int32 NumRecipes = FVaelBrewing::GetRecipes(static_cast<EVaelBrewTier>(BrewTier)).Num();
		BrewSelection = FMath::Clamp(BrewSelection + Step, 0, FMath::Max(NumRecipes - 1, 0));
		return;
	}

	if (MenuPage == EVaelMenuPage::Sow)
	{
		SowSelection = FMath::Clamp(SowSelection + Step, 0, FMath::Max(GetSowChoices().Num() - 1, 0));
		return;
	}

	if (MenuPage == EVaelMenuPage::Shop)
	{
		const int32 NumOffers = OpenShop.IsValid() ? OpenShop->Offers.Num() : 0;
		ShopSelection = FMath::Clamp(ShopSelection + Step, 0, FMath::Max(NumOffers - 1, 0));
		return;
	}

	if (MenuPage == EVaelMenuPage::Compendium)
	{
		const UVaelCompendiumSubsystem* Compendium = UVaelCompendiumSubsystem::Get(this);
		int32 NumEntries = 0;
		for (const EVaelCompendiumBook Book : UVaelCompendiumSubsystem::GetBooks())
		{
			NumEntries += Compendium != nullptr ? Compendium->GetEntries(Book).Num() : 0;
		}

		CompendiumSelection = FMath::Clamp(CompendiumSelection + Step, 0, FMath::Max(NumEntries - 1, 0));
		return;
	}

	const int32 NumFormulas = Grimoire->GetAllFormulas().Num();
	GrimoireSelection = FMath::Clamp(GrimoireSelection + Step, 0, FMath::Max(NumFormulas - 1, 0));
}

void AVaelPlayerController::OnMenuPage(const FInputActionValue& Value)
{
	// At the workbench the page buttons turn its tabs (the field box has only shots and devices)
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Craft)
	{
		const int32 Step = Value.Get<float>() < 0.0f ? -1 : 1;
		TurnCraftTab(Step);
		return;
	}

	// In the kitchen the page buttons turn the tabs of the recipe book
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Brew)
	{
		BrewTier = (BrewTier + (Value.Get<float>() < 0.0f ? 2 : 1)) % 3;
		BrewSelection = 0;
		return;
	}

	if (bGrimoireOpen && !IsPlacePage())
	{
		// The pages in a ring: right goes on, left goes back
		const TArray<EVaelMenuPage> Ring = GetPageRing();
		const int32 NumPages = Ring.Num();
		const int32 Step = Value.Get<float>() < 0.0f ? NumPages - 1 : 1;
		MenuPage = Ring[(FMath::Max(Ring.Find(MenuPage), 0) + Step) % NumPages];
		KeimCursor.Carried = -1;
	}
}

void AVaelPlayerController::OnMenuConfirm()
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();

	if (RootChoiceFrom.IsValid())
	{
		ConfirmRootChoice(RootChoiceSelection);
		return;
	}

	if (!bGrimoireOpen && bMapOpen)
	{
		TravelToCamp(MapCampSelection);
		return;
	}

	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Keimgeflecht)
	{
		ConfirmKeimgeflecht();
		return;
	}
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Adernbaum)
	{
		ConfirmAst();
		return;
	}

	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Werkrolle)
	{
		ConfirmWerkrolle();
		return;
	}

	// Building: the materials go out of the own bag; a built piece of armour is put on instead
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Craft && VaelCharacter != nullptr && VaelCharacter->IsEngineer() && CraftTab == VaelCraftTabMix)
	{
		ConfirmMix();
		return;
	}
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Craft && VaelCharacter != nullptr && VaelCharacter->IsEngineer())
	{
		const TArray<const FVaelGear*> List = GetCraftList(CraftTab, VaelCharacter->GetEngineer());
		if (List.IsValidIndex(CraftSelection))
		{
			UVaelEngineerComponent* Engineer = VaelCharacter->GetEngineer();
			const FVaelGear& Gear = *List[CraftSelection];
			const UVaelEngineerComponent::EBuildBlock Block = Engineer->GetBuildBlock(Gear, bCraftAtWorkbench);
			if (Block == UVaelEngineerComponent::EBuildBlock::Built && Gear.Kind == EVaelGearKind::Armor)
			{
				Engineer->Wear(Gear.Id);
			}
			else if (Block == UVaelEngineerComponent::EBuildBlock::Ok)
			{
				Engineer->Build(Gear.Id, bCraftAtWorkbench);
				LastBrewTime = FPlatformTime::Seconds();
			}
			else
			{
				const FText Why = Block == UVaelEngineerComponent::EBuildBlock::Built ? NSLOCTEXT("VaelEngineer", "Built", "Schon gebaut")
					: Block == UVaelEngineerComponent::EBuildBlock::NeedsFirst ? NSLOCTEXT("VaelEngineer", "NeedsFirst", "Erst das St\u00FCck davor bauen")
					: Block == UVaelEngineerComponent::EBuildBlock::NeedsWorkbench ? NSLOCTEXT("VaelEngineer", "NeedsBench", "Das geht nur an der Werkbank")
					: Block == UVaelEngineerComponent::EBuildBlock::NeedsIdea ? NSLOCTEXT("VaelEngineer", "NeedsIdeaBench", "Dazu fehlt ihm noch die Idee")
					: Block == UVaelEngineerComponent::EBuildBlock::NeedsPlan ? NSLOCTEXT("VaelEngineer", "NeedsPlanBench", "Dazu fehlt der Bauplan")
					: NSLOCTEXT("VaelEngineer", "Missing", "Es fehlen Materialien");
				UVaelNoticeSubsystem::Post(this, Why, FText::GetEmpty(), FLinearColor(FColor(158, 143, 125)), 2.0f);
			}
		}
		return;
	}

	// Brewing: the ingredients go out of the own bag, the potion goes in
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Brew && VaelCharacter != nullptr)
	{
		const TArray<const FVaelRecipe*> Recipes = FVaelBrewing::GetRecipes(static_cast<EVaelBrewTier>(BrewTier));
		if (Recipes.IsValidIndex(BrewSelection))
		{
			const FVaelRecipe& Recipe = *Recipes[BrewSelection];
			const EVaelBrewBlock Block = FVaelBrewing::GetBlock(VaelCharacter, Recipe);
			if (Block == EVaelBrewBlock::None && FVaelBrewing::Brew(GetPawn<AVaelCharacter>(), Recipe))
			{
				LastBrewTime = FPlatformTime::Seconds();
			}
			else
			{
				const FText Why = Block == EVaelBrewBlock::SealedShadow ? NSLOCTEXT("VaelBrewing", "SealedShadow", "Diese Seite öffnet ein Ordenssiegel")
					: Block == EVaelBrewBlock::SealedTwilight ? NSLOCTEXT("VaelBrewing", "SealedTwilight", "Zwielicht erst nach dem Schwur")
					: NSLOCTEXT("VaelBrewing", "Missing", "Es fehlen Zutaten");
				UVaelNoticeSubsystem::Post(this, Why, FText::GetEmpty(), FLinearColor(FColor(158, 143, 125)), 2.0f);
			}
		}
		return;
	}

	// Sowing: one seed from the own bag into the bed
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Sow && VaelCharacter != nullptr)
	{
		const TArray<FName> Choices = GetSowChoices();
		AVaelRefugiumClutch* Bed = SowBed.Get();
		const FVaelSeedPlant* Plant = Choices.IsValidIndex(SowSelection) ? UVaelGardenSubsystem::FindPlant(Choices[SowSelection]) : nullptr;
		FText Why;
		if (Plant != nullptr && !UVaelGardenSubsystem::CanSowForm(VaelCharacter, *Plant, bSowShadow, &Why))
		{
			UVaelNoticeSubsystem::Post(this, Why, FText::GetEmpty(), FLinearColor(FColor(158, 143, 125)), 2.5f);
			return;
		}
		if (Bed != nullptr && Plant != nullptr && Bed->SowFrom(GetPawn<AVaelCharacter>(), Choices[SowSelection], bSowShadow))
		{
			CloseGrimoire();
		}
		return;
	}

	// Buying: from the own purse into the own bag
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Shop && VaelCharacter != nullptr && OpenShop.IsValid() && OpenShop->Offers.IsValidIndex(ShopSelection))
	{
		const FVaelShopOffer& Offer = OpenShop->Offers[ShopSelection];
		const UVaelMaterial* Goods = Offer.Material.LoadSynchronous();
		const int32 Price = OpenShop->GetPrice(this, ShopSelection);
		if (Goods != nullptr && VaelCharacter->GetInventory()->SpendCoins(Price))
		{
			VaelCharacter->GetMaterialBag()->AddMaterial(Goods, 1);
			UE_LOG(LogVael, Log, TEXT("Player %d buys %s for %d coins"), PlayerSlot + 1, *Goods->DisplayName.ToString(), Price);
		}
		else
		{
			UVaelNoticeSubsystem::Post(this, NSLOCTEXT("VaelItems", "NotEnoughCoins", "Nicht genug Gildenmünzen"), FText::GetEmpty(), FLinearColor(FColor(158, 143, 125)), 2.0f);
		}
		return;
	}

	// Class and body: the choice is kept for the slot and taken on at once (the rows of the figure turn with left and right)
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Hero && VaelCharacter != nullptr && HeroSelection >= UVaelHeroSubsystem::NumListedChoices)
	{
		return;
	}
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Hero && VaelCharacter != nullptr)
	{
		FVaelHeroChoice Choice = UVaelHeroSubsystem::GetListedChoice(HeroSelection);
		if (UVaelHeroSubsystem* Heroes = UVaelHeroSubsystem::Get(this))
		{
			// the figure stays as it was set
			const FVaelHeroChoice Before = Heroes->GetChoice(PlayerSlot);
			Choice.Height = Before.Height;
			Choice.Build = Before.Build;
			Heroes->SetChoice(PlayerSlot, Choice);
		}
		GetPawn<AVaelCharacter>()->SetHero(Choice.Class, Choice.bFemale);
		UVaelNoticeSubsystem::Post(this, FText::Format(NSLOCTEXT("VaelHero", "HeroChosen", "Spieler {0} spielt jetzt: {1}"), PlayerSlot + 1, UVaelHeroSubsystem::GetChoiceName(Choice)), FText::GetEmpty(), FLinearColor(FColor(201, 180, 138)), 2.5f);
		return;
	}

	if (!bGrimoireOpen || MenuPage != EVaelMenuPage::Inventory || VaelCharacter == nullptr)
	{
		return;
	}

	// The engineer's toolbox: a tile on the lid takes its piece off, a compartment puts its piece on (in place of the one worn)
	if (!bMaterialBagShown && VaelCharacter->IsEngineer())
	{
		if (UVaelEngineerComponent* Engineer = VaelCharacter->GetEngineer())
		{
			const TArray<const FVaelGear*> Pieces = GetToolboxList(Engineer);
			const FVaelGear* Piece = InventorySelection < NumToolboxTiles ? VaelEngineerGear::Find(Engineer->GetWorn(static_cast<EVaelArmorPlace>(InventorySelection)))
				: Pieces.IsValidIndex(InventorySelection - NumToolboxTiles) ? Pieces[InventorySelection - NumToolboxTiles] : nullptr;
			const bool bOn = InventorySelection >= NumToolboxTiles;
			if (Piece != nullptr && (bOn ? Engineer->Wear(Piece->Id) : Engineer->TakeOff(Piece->Place)))
			{
				UVaelNoticeSubsystem::Post(this, FText::Format(bOn ? NSLOCTEXT("VaelItems", "ArmorOn", "{0} angelegt") : NSLOCTEXT("VaelItems", "ArmorOff", "{0} abgelegt"), Piece->Name),
					FText::GetEmpty(), FLinearColor(FColor(214, 164, 82)), 2.0f);
			}
			// what was put on leaves its compartment: the selection stays on the next one, or goes to the tile if none is left
			const int32 Left = GetToolboxList(Engineer).Num();
			if (InventorySelection >= NumToolboxTiles)
			{
				InventorySelection = Left > 0 ? FMath::Min(InventorySelection, NumToolboxTiles + Left - 1) : static_cast<int32>(Piece != nullptr ? Piece->Place : EVaelArmorPlace::Head);
			}
		}
		return;
	}

	// In the bag the button uses the selected material (drinking, pouring), which is still a placeholder
	if (bMaterialBagShown)
	{
		const TArray<FVaelMaterialStack> Stacks = VaelCharacter->GetMaterialBag()->GetStacks(BagTab);
		BagSelection = FMath::Clamp(BagSelection, 0, FMath::Max(Stacks.Num() - 1, 0));
		if (Stacks.IsValidIndex(BagSelection))
		{
			VaelCharacter->GetMaterialBag()->UseMaterial(Stacks[BagSelection].Material);
		}
		return;
	}

	// Equipment rows take the item off, backpack rows put it on
	UVaelInventory* Inventory = VaelCharacter->GetInventory();
	const int32 NumEquipRows = static_cast<int32>(EVaelEquipSlot::Count);

	if (InventorySelection < NumEquipRows)
	{
		if (!Inventory->Unequip(static_cast<EVaelEquipSlot>(InventorySelection)) && Inventory->GetEquipped(static_cast<EVaelEquipSlot>(InventorySelection)).IsValid())
		{
			UVaelNoticeSubsystem::Post(this, NSLOCTEXT("VaelItems", "BackpackFull", "Rucksack voll"), FText::GetEmpty(), FLinearColor(FColor(158, 143, 125)), 2.0f);
		}
	}
	else
	{
		Inventory->EquipFromBackpack(InventorySelection - NumEquipRows);
	}

	InventorySelection = FMath::Clamp(InventorySelection, 0, FMath::Max(GetNumInventoryRows() - 1, 0));
}

void AVaelPlayerController::OnMenuNavigateSide(const FInputActionValue& Value)
{
	const float Direction = Value.Get<float>();
	// On the page "Gestalt" left and right turn the figure: height and build within the range of the class
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Hero && HeroSelection >= UVaelHeroSubsystem::NumListedChoices && FMath::Abs(Direction) >= 0.5f)
	{
		const double Now = FPlatformTime::Seconds();
		if (NextNavigateTime > 0.0 && Now < NextNavigateTime)
		{
			return;
		}
		NextNavigateTime = Now + 0.18;
		StepFigure(HeroSelection - UVaelHeroSubsystem::NumListedChoices, Direction > 0.0f ? 1 : -1);
		return;
	}
	// On the seed page left and right choose the form: light or shadow (Die Waage)
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Sow && FMath::Abs(Direction) >= 0.5f)
	{
		const double Now = FPlatformTime::Seconds();
		if (NextNavigateTime > 0.0 && Now < NextNavigateTime)
		{
			return;
		}
		NextNavigateTime = Now + 10.0;
		bSowShadow = Direction > 0.0f;
		return;
	}
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Craft && FMath::Abs(Direction) >= 0.5f)
	{
		const double Now = FPlatformTime::Seconds();
		if (NextNavigateTime > 0.0 && Now < NextNavigateTime)
		{
			return;
		}
		NextNavigateTime = Now + 10.0;
		const int32 Step = Direction > 0.0f ? 1 : -1;
		TurnCraftTab(Step);
		return;
	}
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Brew && FMath::Abs(Direction) >= 0.5f)
	{
		// left and right turn the tabs of the recipe book, one step per press
		const double Now = FPlatformTime::Seconds();
		if (NextNavigateTime > 0.0 && Now < NextNavigateTime)
		{
			return;
		}
		NextNavigateTime = Now + 10.0;
		BrewTier = (BrewTier + (Direction > 0.0f ? 1 : 2)) % 3;
		BrewSelection = 0;
		return;
	}
	if (!bGrimoireOpen || (MenuPage != EVaelMenuPage::Inventory && MenuPage != EVaelMenuPage::Keimgeflecht && MenuPage != EVaelMenuPage::Adernbaum) || FMath::Abs(Direction) < 0.5f)
	{
		return;
	}
	if (MenuPage == EVaelMenuPage::Keimgeflecht || MenuPage == EVaelMenuPage::Adernbaum)
	{
		const double Now = FPlatformTime::Seconds();
		if (NextNavigateTime > 0.0 && Now < NextNavigateTime)
		{
			return;
		}
		NextNavigateTime = Now + (NextNavigateTime > 0.0 ? MenuRepeatInterval : MenuRepeatDelay);
		if (MenuPage == EVaelMenuPage::Adernbaum)
		{
			NavigateAst(Direction > 0.0f ? 1 : -1, 0);
		}
		else
		{
			NavigateKeimgeflecht(Direction > 0.0f ? 1 : -1, 0);
		}
		return;
	}

	// One step right away, then repeating while held
	const double Now = FPlatformTime::Seconds();
	if (NextNavigateTime > 0.0 && Now < NextNavigateTime)
	{
		return;
	}

	NextNavigateTime = Now + (NextNavigateTime > 0.0 ? MenuRepeatInterval : MenuRepeatDelay);
	NavigateInventory(Direction > 0.0f ? 1 : -1, 0);
}

void AVaelPlayerController::OnMenuBag()
{
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Inventory)
	{
		// the bag button turns the tabs of the right page: backpack (the engineer's: his armour), potions, crystals,
		// ingredients, seeds
		BagTab = (BagTab + 1) % UVaelMaterialBag::NumTabs;
		bMaterialBagShown = BagTab > 0;
		BagSelection = 0;
	}
	// In the Keimgeflecht the same button turns the plate over: light and shadow form
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Keimgeflecht)
	{
		KeimCursor.bShadowSide = !KeimCursor.bShadowSide;
	}
	// In the Adernbaum it gives the chosen knot back
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Adernbaum)
	{
		ReleaseAst();
	}
}

void AVaelPlayerController::ShowBagTab(int32 Tab)
{
	BagTab = FMath::Clamp(Tab, 0, UVaelMaterialBag::NumTabs - 1);
	bMaterialBagShown = BagTab > 0;
	BagSelection = 0;
}

void AVaelPlayerController::ShowInventoryRow(int32 Row)
{
	BagTab = 0;
	bMaterialBagShown = false;
	InventorySelection = FMath::Max(Row, 0);
}

void AVaelPlayerController::NavigateInventory(int32 Right, int32 Down)
{
	const int32 NumEquip = static_cast<int32>(EVaelEquipSlot::Count);
	constexpr int32 Columns = 7;

	// The bag is a grid of its own on the right page
	if (bMaterialBagShown)
	{
		const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
		const int32 NumFields = VaelCharacter != nullptr ? VaelCharacter->GetMaterialBag()->GetStacks(BagTab).Num() : 0;
		BagSelection = FMath::Clamp(BagSelection, 0, FMath::Max(NumFields - 1, 0));
		const int32 Column = BagSelection % BagColumns;
		const int32 NewColumn = FMath::Clamp(Column + Right, 0, BagColumns - 1);
		const int32 NewField = (BagSelection / BagColumns + Down) * BagColumns + NewColumn;
		if (NewField >= 0 && NewField < NumFields)
		{
			BagSelection = NewField;
		}
		return;
	}

	// The engineer's toolbox: five tiles round the Glutzeichnung, then the compartments
	if (const AVaelCharacter* Holder = GetPawn<AVaelCharacter>(); Holder != nullptr && Holder->IsEngineer())
	{
		const int32 NumPieces = GetToolboxList(Holder->GetEngineer()).Num();
		if (InventorySelection < NumToolboxTiles)
		{
			// by EVaelArmorPlace: up, down, left, right; the left column helmet, arms, legs, the right one chest and shield;
			// -2 goes into the compartments
			static const int32 Tiles[][4] = { { -1, 2, -1, 1 }, { -1, 4, 0, -2 }, { 0, 3, -1, 4 }, { 2, -1, -1, 4 }, { 1, -1, 2, -2 } };
			const int32* Near = Tiles[InventorySelection];
			const int32 Next = Down < 0 ? Near[0] : Down > 0 ? Near[1] : Right < 0 ? Near[2] : Near[3];
			if (Next == -2)
			{
				const int32 Row = InventorySelection == static_cast<int32>(EVaelArmorPlace::Shield) ? 2 : 0;
				const int32 Cell = FMath::Min(Row * Columns, NumPieces - 1);
				InventorySelection = Cell >= 0 ? NumToolboxTiles + Cell : InventorySelection;
			}
			else if (Next >= 0)
			{
				InventorySelection = Next;
			}
			return;
		}
		const int32 Cell = InventorySelection - NumToolboxTiles;
		if (Right < 0 && Cell % Columns == 0)
		{
			InventorySelection = Cell / Columns <= 1 ? static_cast<int32>(EVaelArmorPlace::Chest) : static_cast<int32>(EVaelArmorPlace::Shield);
			return;
		}
		const int32 NewCell = (Cell / Columns + Down) * Columns + FMath::Clamp(Cell % Columns + Right, 0, Columns - 1);
		if (NewCell >= 0 && NewCell < NumPieces)
		{
			InventorySelection = NumToolboxTiles + NewCell;
		}
		return;
	}

	// The mage's painted grimoire (VaelHUD.cpp, MageEquipPlaces) has its rings in other places than the old book of the Floromant
	const AVaelCharacter* Reader = GetPawn<AVaelCharacter>();
	const bool bMageBook = Reader != nullptr && !Reader->IsFloromant();

	if (InventorySelection < NumEquip)
	{
		// Neighbours of each place around the figure, by EVaelEquipSlot: up, down, left, right; none stays
		static const int32 Neighbours[][4] = {
			{ -1, 4, -1, 7 }, { -1, 8, 7, NumEquip }, { -1, 7, 0, 1 }, { 7, 6, 4, 8 }, { 0, 5, -1, 3 },
			{ 4, -1, -1, 6 }, { 3, -1, 5, 9 }, { 2, 3, 0, 1 }, { 1, 9, 3, NumEquip + 2 * Columns }, { 8, -1, 6, NumEquip + 4 * Columns } };
		// the grimoire: left column amulet, weapon, hands, ring; right column chest, offhand, belt, ring; head on top, boots below
		static const int32 MageNeighbours[][4] = {
			{ 7, 4, -1, 1 }, { 3, 6, 0, NumEquip }, { -1, 7, 7, 3 }, { 2, 1, 2, NumEquip }, { 0, 8, -1, 6 },
			{ 8, -1, 8, 9 }, { 1, 9, 4, NumEquip + Columns }, { 2, 0, -1, 2 }, { 4, 5, -1, 9 }, { 6, 5, 8, NumEquip + 2 * Columns } };

		const int32* Near = bMageBook ? MageNeighbours[InventorySelection] : Neighbours[InventorySelection];
		const int32 Next = Down < 0 ? Near[0] : Down > 0 ? Near[1] : Right < 0 ? Near[2] : Near[3];
		InventorySelection = Next >= 0 ? Next : InventorySelection;
		return;
	}

	const int32 Cell = InventorySelection - NumEquip;
	const int32 Column = Cell % Columns;
	const int32 Row = Cell / Columns;
	if (Right < 0 && Column == 0)
	{
		// Back onto the left page, to the ring or offhand beside this row
		InventorySelection = bMageBook ? (Row <= 2 ? 9 : 5) : Row <= 1 ? 1 : Row <= 3 ? 8 : 9;
		return;
	}

	const int32 NumCells = FMath::Max(GetNumInventoryRows() - NumEquip, 1);
	const int32 NewColumn = FMath::Clamp(Column + Right, 0, Columns - 1);
	const int32 NewCell = (Row + Down) * Columns + NewColumn;
	if (NewCell >= 0 && NewCell < NumCells)
	{
		InventorySelection = NumEquip + NewCell;
	}
}

void AVaelPlayerController::OnToggleInventory()
{
	if (!bGrimoireOpen)
	{
		OpenGrimoire(EVaelMenuPage::Inventory);
	}
	else if (MenuPage == EVaelMenuPage::Inventory)
	{
		CloseGrimoire();
	}
	else
	{
		MenuPage = EVaelMenuPage::Inventory;
	}
}

void AVaelPlayerController::OnToggleHero()
{
	if (!bGrimoireOpen)
	{
		OpenGrimoire(EVaelMenuPage::Hero);
	}
	else if (MenuPage == EVaelMenuPage::Hero)
	{
		CloseGrimoire();
	}
	else if (!IsPlacePage())
	{
		MenuPage = EVaelMenuPage::Hero;
	}
}

int32 AVaelPlayerController::GetNumInventoryRows() const
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	return static_cast<int32>(EVaelEquipSlot::Count) + UVaelItemSettings::Get()->BackpackSize;
}

bool AVaelPlayerController::StartDialogue(const FText& Speaker, const TArray<FText>& Lines)
{
	// One thing at a time: no dialogue while the game is paused for a menu or another dialogue
	if (Lines.IsEmpty() || IsInDialogue() || UGameplayStatics::IsGamePaused(this))
	{
		return false;
	}

	UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (InputSubsystem == nullptr || DialogueMappingContext == nullptr)
	{
		return false;
	}

	DialogueSpeaker = Speaker;
	DialogueLines = Lines;
	DialogueIndex = 0;
	DialogueStartTime = FPlatformTime::Seconds();

	InputSubsystem->AddMappingContext(DialogueMappingContext, 2);
	UGameplayStatics::SetGamePaused(this, true);

	return true;
}

void AVaelPlayerController::OnDialogueContinue()
{
	if (!IsInDialogue() || FPlatformTime::Seconds() - DialogueStartTime < DialogueInputDelay)
	{
		return;
	}

	// An answer is given: the person replies, or the decision is put off
	if (IsChoosing())
	{
		TArray<FText> Reply;
		UVaelQuestSubsystem* Quests = UVaelQuestSubsystem::Get(this);
		const UVaelQuest* Quest = ChoiceQuest.Get();
		ChoiceQuest.Reset();

		if (Quests != nullptr && Quests->Choose(Quest, ChoiceSelection, Reply) && !Reply.IsEmpty())
		{
			DialogueLines = Reply;
			DialogueIndex = 0;
			DialogueStartTime = FPlatformTime::Seconds();
			return;
		}

		EndDialogue();
		return;
	}

	if (++DialogueIndex < DialogueLines.Num())
	{
		// The answers appear with the last line; a hasty press must not give one
		if (IsChoosing())
		{
			DialogueStartTime = FPlatformTime::Seconds();
		}
		return;
	}

	// The last line was read
	EndDialogue();
}

void AVaelPlayerController::OnDialogueSelect(const FInputActionValue& Value)
{
	if (IsChoosing() && !FMath::IsNearlyZero(Value.Get<float>()))
	{
		const int32 NumAnswers = GetChoiceLabels().Num();
		ChoiceSelection = (ChoiceSelection + (Value.Get<float>() > 0.0f ? NumAnswers - 1 : 1)) % NumAnswers;
	}
}

void AVaelPlayerController::OfferChoiceAfterDialogue(const UVaelQuest* Quest)
{
	if (!IsInDialogue() || Quest == nullptr)
	{
		return;
	}

	ChoiceQuest = Quest;

	// Putting the decision off is selected first, so nothing is decided by accident
	ChoiceSelection = GetChoiceLabels().Num() - 1;
}

bool AVaelPlayerController::IsChoosing() const
{
	return IsInDialogue() && ChoiceQuest.IsValid() && DialogueIndex == DialogueLines.Num() - 1;
}

TArray<FText> AVaelPlayerController::GetChoiceLabels() const
{
	TArray<FText> Labels;

	const UVaelQuestSubsystem* Quests = UVaelQuestSubsystem::Get(this);
	const FVaelQuestStep* Step = Quests != nullptr && ChoiceQuest.IsValid() ? Quests->GetCurrentStep(ChoiceQuest.Get()) : nullptr;
	if (Step != nullptr)
	{
		for (const FVaelQuestChoice& Choice : Step->Choices)
		{
			Labels.Add(Choice.Label);
		}
	}

	Labels.Add(NSLOCTEXT("VaelStory", "ChoiceLater", "Noch nicht entscheiden"));
	return Labels;
}

void AVaelPlayerController::EndDialogue()
{
	if (!IsInDialogue())
	{
		return;
	}

	DialogueLines.Reset();
	DialogueIndex = 0;
	ChoiceQuest.Reset();

	if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		InputSubsystem->RemoveMappingContext(DialogueMappingContext);
	}

	UGameplayStatics::SetGamePaused(this, false);

	// A trader opens their goods once the talk is over
	if (const UVaelShop* Shop = PendingShop.Get())
	{
		PendingShop.Reset();
		OpenShopAfterDialogue(Shop);
	}
}

void AVaelPlayerController::OpenShopAfterDialogue(const UVaelShop* Shop)
{
	if (Shop == nullptr)
	{
		return;
	}

	if (IsInDialogue())
	{
		PendingShop = Shop;
		return;
	}

	OpenShop = Shop;
	ShopSelection = 0;
	if (!OpenGrimoire(EVaelMenuPage::Shop))
	{
		OpenShop.Reset();
	}
}

void AVaelPlayerController::OpenBrewing()
{
	BrewSelection = FMath::Clamp(BrewSelection, 0, FMath::Max(FVaelBrewing::GetRecipes(static_cast<EVaelBrewTier>(BrewTier)).Num() - 1, 0));
	OpenGrimoire(EVaelMenuPage::Brew);
}

float AVaelPlayerController::GetSecondsSinceBrew() const
{
	return static_cast<float>(FPlatformTime::Seconds() - LastBrewTime);
}

void AVaelPlayerController::OpenSowing(AVaelRefugiumClutch* Bed)
{
	if (Bed == nullptr)
	{
		return;
	}
	if (GetSowChoices().IsEmpty())
	{
		UVaelNoticeSubsystem::Post(this, NSLOCTEXT("VaelGarden", "NoSeeds", "Keine Samen im Beutel"),
			NSLOCTEXT("VaelGarden", "NoSeedsDetail", "Albrun erforscht, was im Keimpelz wächst; dann gibt es Samen."), FLinearColor(FColor(158, 143, 125)), 3.0f);
		return;
	}
	SowBed = Bed;
	SowSelection = 0;
	bSowShadow = false;
	if (!OpenGrimoire(EVaelMenuPage::Sow))
	{
		SowBed.Reset();
	}
}

TArray<FName> AVaelPlayerController::GetSowChoices() const
{
	TArray<FName> Choices;
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	const UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(this);
	const UVaelMaterialBag* Bag = VaelCharacter != nullptr ? VaelCharacter->GetMaterialBag() : nullptr;
	if (Garden == nullptr || Bag == nullptr)
	{
		return Choices;
	}
	for (const FVaelSeedPlant& Plant : UVaelGardenSettings::Get()->Plants)
	{
		if (Garden->IsResearched(Plant.Id) && Bag->GetCount(Plant.Seed.LoadSynchronous()) > 0)
		{
			Choices.Add(Plant.Id);
		}
	}
	return Choices;
}

void AVaelPlayerController::OnMenuNavigateReleased()
{
	NextNavigateTime = 0.0;
}

void AVaelPlayerController::OnMenuClose()
{
	if (!RootChoiceFrom.IsExplicitlyNull())
	{
		CloseRootChoice();
		return;
	}
	if (!bGrimoireOpen && bMapOpen)
	{
		ToggleMap();
		return;
	}
	// A plant carried from the herbarium is put back first
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Keimgeflecht && KeimCursor.Carried >= 0)
	{
		KeimCursor.Carried = -1;
		return;
	}
	CloseGrimoire();
}

TArray<EVaelMenuPage> AVaelPlayerController::GetPageRing() const
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	const bool bFloromant = VaelCharacter != nullptr && VaelCharacter->IsFloromant();
	TArray<EVaelMenuPage> Ring = { bFloromant ? EVaelMenuPage::Keimgeflecht : EVaelMenuPage::Formulas, EVaelMenuPage::Inventory, EVaelMenuPage::Compendium,
		EVaelMenuPage::Quests, EVaelMenuPage::Hero };
	if (bFloromant)
	{
		Ring.Insert(EVaelMenuPage::Adernbaum, 1);
	}
	return Ring;
}

void AVaelPlayerController::NavigateAst(int32 Right, int32 Down)
{
	// The nearest knot in that direction; straight ahead counts more than off to the side. The net's y points down on screen
	const int32 Count = UVaelAdernbaumComponent::Num();
	FVaelAstCursor& C = AstCursor;
	C.Knot = FMath::Clamp(C.Knot, 0, Count - 1);
	const FVector2D Way = FVector2D(Right, Down).GetSafeNormal();
	if (Way.IsNearlyZero())
	{
		return;
	}
	const FVaelAderNodeDef& From = UVaelAdernbaumComponent::Node(C.Knot);
	int32 Best = INDEX_NONE;
	float BestScore = TNumericLimits<float>::Max();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVaelAderNodeDef& To = UVaelAdernbaumComponent::Node(Index);
		const FVector2D Delta(To.X - From.X, To.Y - From.Y);
		const float Distance = Delta.Size();
		if (Index == C.Knot || Distance < 1.0f)
		{
			continue;
		}
		const float Cos = FVector2D::DotProduct(Delta / Distance, Way);
		if (Cos < 0.45f)
		{
			continue;
		}
		// Neighbours in the net are a little nearer than they look
		const bool bLinked = UVaelAdernbaumComponent::Neighbours(C.Knot).Contains(Index);
		const float Score = Distance * (1.0f + 2.5f * (1.0f - Cos)) * (bLinked ? 0.8f : 1.0f);
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Index;
		}
	}
	if (Best != INDEX_NONE)
	{
		C.Knot = Best;
	}
}

void AVaelPlayerController::SelectAst(FName Knot)
{
	const int32 Index = UVaelAdernbaumComponent::Find(Knot);
	if (Index != INDEX_NONE)
	{
		AstCursor.Knot = Index;
	}
}

bool AVaelPlayerController::ConfirmAst()
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter == nullptr || !VaelCharacter->IsFloromant())
	{
		return false;
	}
	UVaelAdernbaumComponent* Tree = VaelCharacter->GetFloromant()->GetAdernbaum();
	UVaelFireLimbComponent* Limb = VaelCharacter->GetFloromant()->GetFireLimb();
	const FLinearColor Grey(FColor(158, 143, 125));
	const FLinearColor Gold(FColor(232, 205, 140));
	const int32 Knot = AstCursor.Knot;
	const FVaelAderNodeDef& Def = UVaelAdernbaumComponent::Node(Knot);
	if (Tree->IsTaken(Knot))
	{
		// A taken plant turns its choice; a taken art moves to the next button
		if (Def.Type == EVaelAderType::Plant && Def.Plant != nullptr && Def.ChoiceA != nullptr)
		{
			const FName Plant(Def.Plant);
			if (UVaelFireLimbComponent::GetChoiceText(Plant, 0).IsEmpty())
			{
				UVaelNoticeSubsystem::Post(this, NSLOCTEXT("VaelAst", "ChoiceNotBuilt", "Die Wahl dieser Pflanze ist noch nicht gebaut"), FText::GetEmpty(), Grey, 2.0f);
				return false;
			}
			Limb->SetChoice(Plant, Limb->GetChoice(Plant) == 1 ? 2 : 1);
			UVaelNoticeSubsystem::Post(this, FText::Format(NSLOCTEXT("VaelAst", "Chosen", "{0}: {1}"), FText::FromString(Def.Name),
				UVaelFireLimbComponent::GetChoiceText(Plant, Limb->GetChoice(Plant) - 1)), FText::GetEmpty(), Gold, 2.0f);
			UVaelSaveSubsystem::RequestSave(this);
			return true;
		}
		// A taken deed moves to the next button: Cross, Square, Triangle, none
		if (UVaelAdernbaumComponent::IsActiveKnot(Knot))
		{
			Limb->StopFlames();
			const EVaelArtKey Key = Tree->CycleSlot(Def.Id);
			const FText Where = Key == EVaelArtKey::None ? NSLOCTEXT("VaelAst", "OffKey", "auf keiner Taste")
				: FText::Format(NSLOCTEXT("VaelAst", "OnKeyNotice", "liegt auf {0}"), GetArtKeyLetter(Key, GetInputGlyphs()));
			UVaelNoticeSubsystem::Post(this, FText::Format(NSLOCTEXT("VaelAst", "Placed", "{0}: {1}"), FText::FromString(Def.Name), Where), FText::GetEmpty(), Gold, 2.0f);
			UVaelSaveSubsystem::RequestSave(this);
			return true;
		}
		return false;
	}
	FText Reason;
	if (!Tree->Take(Knot, &Reason))
	{
		UVaelNoticeSubsystem::Post(this, Reason.IsEmpty() ? NSLOCTEXT("VaelAst", "CannotTake", "Dieser Knoten lässt sich nicht nehmen") : Reason, FText::GetEmpty(), Grey, 2.5f);
		return false;
	}
	// A new deed lies on a free button at once (the tree does that); say which
	const EVaelArtKey NewKey = Tree->GetKeyOf(Def.Id);
	if (NewKey != EVaelArtKey::None)
	{
		UVaelNoticeSubsystem::Post(this, FText::Format(NSLOCTEXT("VaelAst", "NewOnKey", "{0} liegt auf {1}"), FText::FromString(Def.Name), GetArtKeyLetter(NewKey, GetInputGlyphs())), FText::GetEmpty(), Gold, 2.0f);
	}
	UVaelSaveSubsystem::RequestSave(this);
	return true;
}

bool AVaelPlayerController::ReleaseAst()
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	if (VaelCharacter == nullptr || !VaelCharacter->IsFloromant())
	{
		return false;
	}
	UVaelAdernbaumComponent* Tree = VaelCharacter->GetFloromant()->GetAdernbaum();
	FText Reason;
	if (!Tree->Release(AstCursor.Knot, &Reason))
	{
		if (!Reason.IsEmpty())
		{
			UVaelNoticeSubsystem::Post(this, Reason, FText::GetEmpty(), FLinearColor(FColor(158, 143, 125)), 2.0f);
		}
		return false;
	}
	VaelCharacter->GetFloromant()->GetFireLimb()->StopFlames();
	UVaelSaveSubsystem::RequestSave(this);
	return true;
}

FText AVaelPlayerController::GetArtKeyLetter(EVaelArtKey Key, EVaelInputGlyphs Glyphs)
{
	const bool bKeyboard = Glyphs == EVaelInputGlyphs::Keyboard;
	switch (Key)
	{
	case EVaelArtKey::Cross:	return bKeyboard ? NSLOCTEXT("VaelAst", "KeySpace", "Leer") : FText::FromString(TEXT("A"));
	case EVaelArtKey::Square:	return FText::FromString(bKeyboard ? TEXT("F") : TEXT("X"));
	case EVaelArtKey::Triangle:	return FText::FromString(bKeyboard ? TEXT("3") : TEXT("Y"));
	default:					return FText::GetEmpty();
	}
}

void AVaelPlayerController::NavigateKeimgeflecht(int32 Right, int32 Down)
{
	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	const UVaelFloromantComponent* Floromant = VaelCharacter != nullptr ? VaelCharacter->GetFloromant() : nullptr;
	if (Floromant == nullptr)
	{
		return;
	}
	// The shelf shows KeimCards jars at a time and rolls on with the selection, row by row
	const int32 NumCards = Floromant->GetCatalogSize();
	FVaelKeimCursor& C = KeimCursor;
	constexpr int32 Columns = KeimShelfColumns;
	constexpr int32 ShownRows = KeimCards / Columns;
	const int32 NumRows = FMath::DivideAndRoundUp(NumCards, Columns);

	switch (C.Zone)
	{
	case EVaelKeimZone::Herbarium:
	{
		const int32 Column = C.Card % Columns + Right;
		const int32 Row = FMath::Clamp(C.Card / Columns + Down, 0, FMath::Max(NumRows - 1, 0));
		if (Column >= Columns)
		{
			// Out of the right column onto the strand, at the capsule beside that row
			C.Zone = EVaelKeimZone::Wheel;
			C.Capsule = FMath::Clamp((Row - C.ShelfRow) * 2, 0, KeimCapsules - 1);
			break;
		}
		C.Card = FMath::Clamp(Row * Columns + FMath::Max(Column, 0), 0, FMath::Max(NumCards - 1, 0));
		C.ShelfRow = FMath::Clamp(C.ShelfRow, C.Card / Columns - ShownRows + 1, C.Card / Columns);
		C.PlatePlant = C.Card;
		break;
	}
	case EVaelKeimZone::Wheel:
		if (Right < 0)
		{
			C.Zone = EVaelKeimZone::Herbarium;
			C.Card = FMath::Clamp((C.ShelfRow + C.Capsule / 2) * Columns + Columns - 1, 0, FMath::Max(NumCards - 1, 0));
			C.PlatePlant = C.Card;
			break;
		}
		if (Right > 0)
		{
			C.Zone = EVaelKeimZone::Crosses;
			C.Cross = 0;
			break;
		}
		C.Capsule = FMath::Clamp(C.Capsule + Down, 0, KeimCapsules - 1);
		break;
	case EVaelKeimZone::Genes:
		// The Erbanlagen are gone (2026-12-17); the plate shows the plant's knot of the Adernbaum instead
		C.Zone = EVaelKeimZone::Crosses;
		C.Cross = 0;
		break;
	case EVaelKeimZone::Crosses:
	{
		// The medallions stand in a row (as many as the plate shows); up goes back to the last tier, left out of the row to the strand
		TArray<TPair<EVaelSymbiosis, const UVaelPlantArmData*>> Crosses;
		Floromant->GetPlateCrosses(Floromant->GetCatalogPlant(C.PlatePlant), Crosses);
		const int32 Shown = FMath::Min(Crosses.Num(), KeimShownCrosses);
		if (Right < 0 && C.Cross == 0)
		{
			C.Zone = EVaelKeimZone::Wheel;
			C.Capsule = KeimCapsules - 1;
			break;
		}
		C.Cross = FMath::Clamp(C.Cross + Right, 0, FMath::Max(Shown - 1, 0));
		break;
	}
	}

	// The plate shows the plant of the capsule the selection stands on
	if (C.Zone == EVaelKeimZone::Wheel && C.Carried < 0 && C.Capsule < Floromant->GetHandBeltSize())
	{
		const UVaelPlantArmData* InCapsule = Floromant->GetHandBeltPlant(C.Capsule);
		for (int32 Index = 0; Index < Floromant->GetCatalogSize(); ++Index)
		{
			if (Floromant->GetCatalogPlant(Index) == InCapsule && InCapsule != nullptr)
			{
				C.PlatePlant = Index;
			}
		}
	}
}

bool AVaelPlayerController::ConfirmKeimgeflecht()
{
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	UVaelFloromantComponent* Floromant = VaelCharacter != nullptr ? VaelCharacter->GetFloromant() : nullptr;
	if (Floromant == nullptr)
	{
		return false;
	}
	FVaelKeimCursor& C = KeimCursor;
	const FLinearColor Green(FColor(150, 214, 140));
	const FLinearColor Grey(FColor(158, 143, 125));

	switch (C.Zone)
	{
	case EVaelKeimZone::Herbarium:
		// Take the plant of the card and carry it to the strand
		if (Floromant->GetCatalogPlant(C.Card) == nullptr)
		{
			return false;
		}
		C.Carried = C.Card;
		C.Zone = EVaelKeimZone::Wheel;
		return true;
	case EVaelKeimZone::Wheel:
		if (C.Carried < 0)
		{
			return false;
		}
		if (C.Capsule >= Floromant->GetHandBeltSize())
		{
			UVaelNoticeSubsystem::Post(this, NSLOCTEXT("VaelKeim", "Sealed", "Dieser Platz ist noch eine verschlossene Knospe"), FText::GetEmpty(), Grey, 2.0f);
			return false;
		}
		if (UVaelPlantArmData* Plant = Floromant->GetCatalogPlant(C.Carried))
		{
			Floromant->SetWheelPlant(C.Capsule, Plant);
			UVaelNoticeSubsystem::Post(this, FText::Format(NSLOCTEXT("VaelKeim", "Placed", "{0} wächst jetzt auf Platz {1}"), Plant->GetDisplayName(false), C.Capsule + 1),
				FText::GetEmpty(), Green, 2.0f);
			C.PlatePlant = C.Carried;
		}
		C.Carried = -1;
		UVaelSaveSubsystem::RequestSave(this);
		return true;
	case EVaelKeimZone::Genes:
		return false;
	case EVaelKeimZone::Crosses:
	{
		// Let the dragon heritage of a grown pair bloom, or rest again
		TArray<TPair<EVaelSymbiosis, const UVaelPlantArmData*>> Crosses;
		Floromant->GetPlateCrosses(Floromant->GetCatalogPlant(C.PlatePlant), Crosses);
		if (!Crosses.IsValidIndex(C.Cross))
		{
			return false;
		}
		const EVaelSymbiosis Kind = Crosses[C.Cross].Key;
		if (!VaelSymbiosis::HasHeritage(Kind))
		{
			UVaelNoticeSubsystem::Post(this, NSLOCTEXT("VaelKeim", "NoGestalt", "Diese Kreuzung trägt kein Drachenerbe in sich"), FText::GetEmpty(), Grey, 2.0f);
			return false;
		}
		if (!Floromant->IsPairKnown(Kind))
		{
			UVaelNoticeSubsystem::Post(this, NSLOCTEXT("VaelKeim", "PairUnknown", "Lass diese Kreuzung erst einmal wachsen"), FText::GetEmpty(), Grey, 2.0f);
			return false;
		}
		if (Floromant->IsHeritageAwake(Kind))
		{
			Floromant->SetHeritageAwake(Kind, false);
			UVaelNoticeSubsystem::Post(this, FText::Format(NSLOCTEXT("VaelKeim", "GestaltSleeps", "{0} ruht wieder"), VaelSymbiosis::GetHeritageName(Kind)), FText::GetEmpty(), Grey, 2.0f);
		}
		else if (Floromant->SetHeritageAwake(Kind, true))
		{
			UVaelNoticeSubsystem::Post(this, FText::Format(NSLOCTEXT("VaelKeim", "GestaltWakes", "Drachenerbe erblüht: {0}"), VaelSymbiosis::GetHeritageName(Kind)),
				VaelSymbiosis::GetHeritageDescription(Kind), VaelSymbiosis::GetColor(Kind), 3.0f);
		}
		else
		{
			UVaelNoticeSubsystem::Post(this, NSLOCTEXT("VaelKeim", "HeritageKnot", "Das Drachenerbe erblüht erst mit seinem Knoten im Adernbaum"), FText::GetEmpty(), Grey, 2.0f);
			return false;
		}
		UVaelSaveSubsystem::RequestSave(this);
		return true;
	}
	}
	return false;
}

void AVaelPlayerController::OnMenuAssign(int32 SlotIndex)
{
	// In the inventory the cross of the pad moves through the book: up, right, down, left
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Inventory)
	{
		NavigateInventory(SlotIndex == 1 ? 1 : SlotIndex == 3 ? -1 : 0, SlotIndex == 0 ? -1 : SlotIndex == 2 ? 1 : 0);
		return;
	}
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Adernbaum)
	{
		NavigateAst(SlotIndex == 1 ? 1 : SlotIndex == 3 ? -1 : 0, SlotIndex == 0 ? -1 : SlotIndex == 2 ? 1 : 0);
		return;
	}
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Keimgeflecht)
	{
		NavigateKeimgeflecht(SlotIndex == 1 ? 1 : SlotIndex == 3 ? -1 : 0, SlotIndex == 0 ? -1 : SlotIndex == 2 ? 1 : 0);
		return;
	}
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Werkrolle)
	{
		WerkrolleAction(SlotIndex);
		return;
	}
	// The page of building (goal 14.11.): up puts the picked shot into a pocket of the Werkrolle, down takes it out again;
	// on the Mischen tab down puts every picked material back
	if (bGrimoireOpen && MenuPage == EVaelMenuPage::Craft)
	{
		AVaelCharacter* Crafter = GetPawn<AVaelCharacter>();
		UVaelEngineerComponent* Engineer = Crafter != nullptr ? Crafter->GetEngineer() : nullptr;
		if (Engineer == nullptr)
		{
			return;
		}
		if (CraftTab == VaelCraftTabMix)
		{
			if (SlotIndex == 2)
			{
				MixPicks.Reset();
				MixHint = FText::GetEmpty();
			}
			return;
		}
		const TArray<const FVaelGear*> List = GetCraftList(CraftTab, Engineer);
		if (CraftTab != static_cast<int32>(EVaelGearKind::Ammo) || !List.IsValidIndex(CraftSelection) || (SlotIndex != 0 && SlotIndex != 2))
		{
			return;
		}
		const FVaelGear& Gear = *List[CraftSelection];
		FText Said;
		if (SlotIndex == 0)
		{
			Said = Engineer->PutInPocket(Gear.Id) ? FText::Format(NSLOCTEXT("VaelEngineer", "Pocketed", "{0} in eine Tasche der Werkrolle gesteckt"), Gear.Name)
				: NSLOCTEXT("VaelEngineer", "PocketsFull", "Alle Taschen sind belegt: erst eine leeren");
		}
		else
		{
			Engineer->EmptyPocket(Gear.Id);
			Said = FText::Format(NSLOCTEXT("VaelEngineer", "Unpocketed", "{0} zurück in den Rucksack"), Gear.Name);
		}
		UVaelNoticeSubsystem::Post(this, Said, FText::GetEmpty(), FLinearColor(FColor(206, 140, 70)), 2.0f);
		return;
	}

	const AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	const UGameInstance* GameInstance = GetGameInstance();
	const UVaelGrimoireSubsystem* Grimoire = GameInstance != nullptr ? GameInstance->GetSubsystem<UVaelGrimoireSubsystem>() : nullptr;

	if (!bGrimoireOpen || MenuPage != EVaelMenuPage::Formulas || VaelCharacter == nullptr || Grimoire == nullptr || !Grimoire->GetAllFormulas().IsValidIndex(GrimoireSelection))
	{
		return;
	}

	UVaelFormula* Formula = Grimoire->GetAllFormulas()[GrimoireSelection];
	if (!Grimoire->IsFormulaKnown(Formula))
	{
		return;
	}

	// Pressing the slot of the formula again takes it off
	UVaelElementComponent* ElementComponent = VaelCharacter->GetElementComponent();
	ElementComponent->AssignQuickSlot(SlotIndex, ElementComponent->GetQuickSlotFormula(SlotIndex) == Formula ? nullptr : Formula);
}

void AVaelPlayerController::OnCastFinished(EVaelCastResult Result, const UVaelFormula* Formula)
{
	switch (Result)
	{
	case EVaelCastResult::NoFormula:
		UVaelNoticeSubsystem::Post(this, NSLOCTEXT("VaelMagic", "NoFormulaEcho", "Echo: Diese Formel ist versiegelt"),
			NSLOCTEXT("VaelMagic", "NoFormulaEchoDetail", "Ihr Fragment liegt jenseits der Aschenmark."), FLinearColor(FColor(158, 143, 125)));
		break;

	case EVaelCastResult::UnknownFormula:
		UVaelNoticeSubsystem::Post(this, NSLOCTEXT("VaelMagic", "SealedEcho", "Echo einer versiegelten Formel"),
			Formula != nullptr ? Formula->Hint : FText::GetEmpty(), FLinearColor(FColor(201, 180, 138)), 6.0f);
		break;

	case EVaelCastResult::UnstableDischarge:
		UVaelNoticeSubsystem::Post(this, NSLOCTEXT("VaelMagic", "Unstable", "Instabile Entladung"),
			NSLOCTEXT("VaelMagic", "UnstableDetail", "Die Formel entgleitet dir. Versuch es noch einmal."), FLinearColor(FColor(216, 200, 255)));
		break;

	case EVaelCastResult::NotEnoughMana:
		UVaelNoticeSubsystem::Post(this, NSLOCTEXT("VaelMagic", "NoMana", "Zu wenig Mana"), FText::GetEmpty(), FLinearColor(FColor(127, 176, 255)), 1.5f);
		break;

	case EVaelCastResult::MarkAsleep:
		UVaelNoticeSubsystem::Post(this, NSLOCTEXT("VaelMagic", "MarkStirs", "Etwas in dir regt sich"),
			NSLOCTEXT("VaelMagic", "MarkAsleep", "Das Nid schläft noch in dir."), UVaelMagicSettings::Get()->GetElementColor(EVaelElement::Mark), 2.5f);
		break;

	case EVaelCastResult::EmptyQueue:
		UVaelNoticeSubsystem::Post(this, NSLOCTEXT("VaelMagic", "EmptyQuickSlot", "Schnellplatz leer"),
			NSLOCTEXT("VaelMagic", "EmptyQuickSlotDetail", "Im Grimoire belegen (Tab / Ansicht)."), FLinearColor(FColor(158, 143, 125)), 2.5f);
		break;

	default:
		break;
	}
}

void AVaelPlayerController::OnLightningBacklash(float Damage)
{
	UVaelNoticeSubsystem::Post(this, NSLOCTEXT("VaelMagic", "Backlash", "Der Blitz schl\u00E4gt zur\u00FCck"),
		NSLOCTEXT("VaelMagic", "BacklashDetail", "Wer nass einen Blitz wirkt, wird selbst getroffen."), FLinearColor(FColor(214, 236, 255)), 3.0f);
}

void AVaelPlayerController::OnSpyglassRaised()
{
	if (AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>())
	{
		VaelCharacter->SetObserving(true);
	}
}

void AVaelPlayerController::OnSpyglassLowered()
{
	if (AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>())
	{
		VaelCharacter->SetObserving(false);
	}
}

TArray<const FVaelGear*> AVaelPlayerController::GetToolboxList(const UVaelEngineerComponent* Engineer)
{
	TArray<const FVaelGear*> List;
	if (Engineer == nullptr)
	{
		return List;
	}
	for (const FVaelGear& Gear : VaelEngineerGear::GetAll())
	{
		if (Gear.Kind != EVaelGearKind::Armor || !Engineer->HasBuilt(Gear.Id) || Engineer->GetWorn(Gear.Place) == Gear.Id)
		{
			continue;
		}
		// A set is one entry (Boris 26.11.: "sauberer als ein Set"): it stands for its chest, once all four pieces of its stage
		// are built; putting it on puts on the whole set. The shield and pieces of no set stay single
		if (!Gear.Set.IsNone() && Gear.Place != EVaelArmorPlace::Shield)
		{
			if (Gear.Place != EVaelArmorPlace::Chest || Engineer->CountSetBuilt(Gear.Set, Gear.SetStage) < UVaelEngineerComponent::GetSetPieces(Gear.Set, Gear.SetStage).Num())
			{
				continue;
			}
		}
		List.Add(&Gear);
	}
	return List;
}

TArray<const FVaelGear*> AVaelPlayerController::GetWerkrolleList(const UVaelEngineerComponent* Engineer)
{
	// the pockets of shots (goal 14.11.: 4 to 8, filled at the workbench or a campfire), then the devices
	TArray<const FVaelGear*> List;
	if (Engineer != nullptr)
	{
		for (const FName Kind : Engineer->GetPocketKinds())
		{
			if (const FVaelGear* Gear = VaelEngineerGear::Find(Kind))
			{
				List.Add(Gear);
			}
		}
	}
	List.Append(GetCraftList(static_cast<int32>(EVaelGearKind::Device), Engineer));
	return List;
}

void AVaelPlayerController::ConfirmWerkrolle()
{
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	UVaelEngineerComponent* Engineer = VaelCharacter != nullptr && VaelCharacter->IsEngineer() ? VaelCharacter->GetEngineer() : nullptr;
	const TArray<const FVaelGear*> List = GetWerkrolleList(Engineer);
	if (Engineer == nullptr || !List.IsValidIndex(WerkrolleSelection))
	{
		return;
	}
	const FVaelGear& Gear = *List[WerkrolleSelection];
	// From the backpack into the pocket first; with nothing in the backpack he builds in the field
	const int32 Moved = Engineer->ReadyFromStock(Gear.Id);
	if (Moved > 0)
	{
		UVaelNoticeSubsystem::Post(this, FText::Format(NSLOCTEXT("VaelEngineer", "Readied", "{0} \u00D7 {1} in die Rolle gesteckt"), Moved, Gear.Name),
			FText::GetEmpty(), FLinearColor(FColor(206, 140, 70)), 2.0f);
		LastBrewTime = FPlatformTime::Seconds();
		return;
	}
	WerkrolleAction(2);
}

void AVaelPlayerController::WerkrolleAction(int32 Pad)
{
	AVaelCharacter* VaelCharacter = GetPawn<AVaelCharacter>();
	UVaelEngineerComponent* Engineer = VaelCharacter != nullptr && VaelCharacter->IsEngineer() ? VaelCharacter->GetEngineer() : nullptr;
	const TArray<const FVaelGear*> List = GetWerkrolleList(Engineer);
	if (Engineer == nullptr || List.IsEmpty())
	{
		return;
	}
	// Left and right on the cross move along the pockets
	if (Pad == 1 || Pad == 3)
	{
		WerkrolleSelection = FMath::Clamp(WerkrolleSelection + (Pad == 1 ? 1 : -1), 0, List.Num() - 1);
		return;
	}
	const FVaelGear& Gear = *List[FMath::Clamp(WerkrolleSelection, 0, List.Num() - 1)];
	if (Pad == 0)
	{
		// Up: the shot into the weapon
		const bool bLaid = Gear.Kind == EVaelGearKind::Ammo && Engineer->SetAmmo(Gear.Id);
		UVaelNoticeSubsystem::Post(this, bLaid ? FText::Format(NSLOCTEXT("VaelEngineer", "Laid", "{0} eingelegt"), Gear.Name)
			: NSLOCTEXT("VaelEngineer", "NothingToLay", "Davon ist nichts in der Rolle"), FText::GetEmpty(), FLinearColor(FColor(158, 143, 125)), 2.0f);
		return;
	}
	// Down (or confirm with an empty backpack): crafting in the field from the bag
	const UVaelEngineerComponent::EBuildBlock Block = Engineer->GetBuildBlock(Gear, false);
	if (Block == UVaelEngineerComponent::EBuildBlock::Ok && Engineer->Build(Gear.Id, false))
	{
		UVaelNoticeSubsystem::Post(this, FText::Format(NSLOCTEXT("VaelEngineer", "FieldBuilt", "{0} im Feld gefertigt"), Gear.Name),
			FText::GetEmpty(), FLinearColor(FColor(206, 140, 70)), 2.0f);
		LastBrewTime = FPlatformTime::Seconds();
		return;
	}
	const FText Why = Block == UVaelEngineerComponent::EBuildBlock::NeedsPlan ? NSLOCTEXT("VaelEngineer", "NeedsPlan", "Dazu fehlt der Bauplan")
		: Block == UVaelEngineerComponent::EBuildBlock::NeedsIdea ? NSLOCTEXT("VaelEngineer", "NeedsIdea", "Dazu fehlt ihm noch die Idee")
		: Block == UVaelEngineerComponent::EBuildBlock::NeedsWorkbench ? NSLOCTEXT("VaelEngineer", "NeedsBench", "Das geht nur an der Werkbank")
		: Block == UVaelEngineerComponent::EBuildBlock::Full ? NSLOCTEXT("VaelEngineer", "Full", "Rolle und Rucksack sind voll")
		: NSLOCTEXT("VaelEngineer", "Missing", "Es fehlen Materialien");
	UVaelNoticeSubsystem::Post(this, Why, FText::GetEmpty(), FLinearColor(FColor(158, 143, 125)), 2.0f);
}

