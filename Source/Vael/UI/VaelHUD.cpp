// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/VaelHUD.h"
#include "World/VaelBalance.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Combat/VaelCombatStatics.h"
#include "Compendium/VaelCompendiumSettings.h"
#include "Compendium/VaelCompendiumSubsystem.h"
#include "Creatures/VaelCreature.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Camera/PlayerCameraManager.h"
#include "UI/VaelWorldMap.h"
#include "World/VaelProgressSubsystem.h"
#include "TextureResource.h"
#include "World/VaelSafeZone.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Magic/VaelElementComponent.h"
#include "Magic/VaelFloatingGrimoireComponent.h"
#include "Magic/VaelFormula.h"
#include "Items/VaelInventory.h"
#include "Items/VaelItemGroups.h"
#include "Items/VaelItemSettings.h"
#include "Items/VaelMaterial.h"
#include "Items/VaelMaterialBag.h"
#include "Nature/VaelHarvestable.h"
#include "Story/VaelQuestSubsystem.h"
#include "Magic/VaelGrimoireSubsystem.h"
#include "Player/VaelInteractable.h"
#include "Story/VaelNpc.h"
#include "Magic/VaelMagicSettings.h"
#include "Player/VaelCharacter.h"
#include "Combat/VaelHitFeedbackSubsystem.h"
#include "Player/VaelPlayerController.h"
#include "Player/VaelHeroSubsystem.h"
#include "UI/VaelPlayerHUDWidget.h"
#include "VaelAssets.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Blueprint/UserWidget.h"
#include "Floromant/VaelFloromantComponent.h"
#include "Floromant/VaelPlant.h"
#include "UI/VaelNoticeSubsystem.h"
#include "UI/VaelCombatTextSubsystem.h"
#include "VaelGameMode.h"
#include "World/VaelRegion.h"
#include "World/VaelIndoorLevel.h"
#include "World/VaelLocalWeather.h"
#include "World/VaelTimeOfDay.h"

#define LOCTEXT_NAMESPACE "VaelHUD"

namespace
{
	/** Color from 8 bit sRGB values */
	FLinearColor Rgb(uint8 R, uint8 G, uint8 B, uint8 A = 255)
	{
		return FLinearColor(FColor(R, G, B, A));
	}

	/** Colors of the browser prototype */
	const FLinearColor PanelColor = Rgb(13, 9, 10, 199);
	const FLinearColor RimColor = Rgb(77, 59, 45);
	const FLinearColor BoneColor = Rgb(234, 220, 196);
	const FLinearColor DimColor = Rgb(168, 151, 138);
	const FLinearColor EmberColor = Rgb(232, 105, 44);
	const FLinearColor SlotColor = Rgb(34, 26, 22);
	const FLinearColor GlyphColor = Rgb(20, 13, 11);

	/** Saft of the Floromant in place of the mana of the mage */
	const FLinearColor SaftColor = Rgb(214, 92, 160);
	const FLinearColor SaftBackColor = Rgb(46, 14, 34);


	/** Order of the elements in the legend and the queue */
	const EVaelElement LegendElements[] = { EVaelElement::Fire, EVaelElement::Water, EVaelElement::Earth, EVaelElement::Air, EVaelElement::Mark };

	/** Height of the HUD layout in units */
	constexpr float ReferenceHeight = 1080.0f;

	/** Points around a circle */
	constexpr int32 CircleSides = 28;

	/** Slate font sizes are points: a text height of one pixel is three quarters of a point */
	constexpr float HudFontPointsPerPixel = 0.75f;

	/** Fonts of the painted HUD (OFL), the same as the player panels */
	const TCHAR* TextFontPath = TEXT("/Game/Vael/UI/Fonts/AlegreyaSans-Regular.AlegreyaSans-Regular");
	const TCHAR* TitleFontPath = TEXT("/Game/Vael/UI/Fonts/AlmendraSC-Regular.AlmendraSC-Regular");

	/** The open grimoire of the inventory, as painted: its picture and the places on it in scene units (Tools/HUD/vael_hud_gemalt.py, inventory_mage) */
	const TCHAR* BookPicturePath = TEXT("/Game/Vael/UI/HUD/Gemalt/T_HUD_Gemalt_Inventar_Magier.T_HUD_Gemalt_Inventar_Magier");
	/** The engineer's opened toolbox (inventory_engineer), the places the same */
	const TCHAR* ToolboxPicturePath = TEXT("/Game/Vael/UI/HUD/Gemalt/T_HUD_Gemalt_Inventar_Ingenieur.T_HUD_Gemalt_Inventar_Ingenieur");
	constexpr float BookAspect = 16.0f / 9.0f;
	constexpr float BookSceneWidth = 3.5556f;
	constexpr float BookFigureX = -0.8f;
	constexpr float BookFigureZ = -0.12f;
	constexpr float BookHeadingZ = 0.83f;
	constexpr int32 BookBackpackColumns = 7;
	constexpr float BookBackpackStep = 0.17f;
	constexpr float BookBackpackTop = -0.01f;

	/** Places of the equipment around the figure, by EVaelEquipSlot */
	const FVector2D BookEquipPlaces[] = { FVector2D(-0.5, 0.26), FVector2D(0.5, 0.26), FVector2D(0.0, 0.5), FVector2D(0.0, -0.07), FVector2D(-0.5, -0.1),
		FVector2D(-0.5, -0.46), FVector2D(0.0, -0.33), FVector2D(0.0, 0.2), FVector2D(0.5, -0.1), FVector2D(0.5, -0.46) };

	/** The mage's painted grimoire (T_HUD_Tripo_Magier_Inventar, 1344x768): pixels of it per scene unit of the old book, and the
	 *  rings of the equipment by EVaelEquipSlot (x, y, radius in pixels): weapon and offhand at the hips, head on top, chest and
	 *  amulet at the shoulders, hands and belt where the gloves were painted, rings below, the boots under the figure */
	constexpr float MagePixelsPerUnit = 378.0f;
	const FVector3f MageEquipPlaces[] = { FVector3f(348.5f, 286.5f, 25), FVector3f(582, 286.5f, 25), FVector3f(465.5f, 171, 25), FVector3f(557.5f, 206.5f, 25),
		FVector3f(338, 362, 25), FVector3f(468.5f, 575, 19), FVector3f(592, 362, 25), FVector3f(374, 206.5f, 25), FVector3f(346, 430, 19), FVector3f(592.5f, 430, 19) };
	/** The cool light of the mage's painted menus (the glow Tripo gave the open tab) */
	const FLinearColor MageGlowColor = FLinearColor(0.42f, 0.82f, 1.0f);

	/** Colors of the map */
	const FLinearColor MapNameColor = Rgb(246, 236, 212);
	const FLinearColor MapNewsColor = Rgb(255, 207, 107);
	const FLinearColor MapCampColor = Rgb(150, 220, 140);

	FLinearColor WithAlpha(FLinearColor Color, float Alpha)
	{
		Color.A *= Alpha;
		return Color;
	}
}

void AVaelHUD::BeginPlay()
{
	Super::BeginPlay();

	Font = GEngine != nullptr ? GEngine->GetLargeFont() : nullptr;

	// The fonts of the painted HUD; without them the engine font is drawn as before
	const auto MakeComposite = [this](const TCHAR* Path) -> TSharedPtr<const FCompositeFont>
	{
		UFontFace* Face = Cast<UFontFace>(VaelAssets::LoadOptional(FSoftObjectPath(Path)));
		if (Face == nullptr)
		{
			return nullptr;
		}
		FontFaces.Add(Face);
		TSharedRef<FCompositeFont> Composite = MakeShared<FCompositeFont>();
		Composite->DefaultTypeface.Fonts.Add_GetRef(FTypefaceEntry(TEXT("Regular"))).Font = FFontData(Face);
		return Composite;
	};
	BookPicture = Cast<UTexture2D>(VaelAssets::LoadOptional(FSoftObjectPath(BookPicturePath)));
	ToolboxPicture = Cast<UTexture2D>(VaelAssets::LoadOptional(FSoftObjectPath(ToolboxPicturePath)));
	const auto LoadMagePicture = [](const TCHAR* Name)
	{
		return Cast<UTexture2D>(VaelAssets::LoadOptional(FSoftObjectPath(FString::Printf(TEXT("/Game/Vael/UI/HUD/Gemalt/T_HUD_Tripo_Magier_%s.T_HUD_Tripo_Magier_%s"), Name, Name))));
	};
	MageInventoryPicture = LoadMagePicture(TEXT("Inventar"));
	MageFormulaPicture = LoadMagePicture(TEXT("Formeln"));
	MageMenuPicture = LoadMagePicture(TEXT("Menue"));
	MageHudPicture = LoadMagePicture(TEXT("HUD"));
	for (int32 Rarity = 0; Rarity < 5; ++Rarity)
	{
		ItemFrames.Add(Cast<UTexture2D>(VaelAssets::LoadOptional(FSoftObjectPath(FString::Printf(TEXT("/Game/Vael/UI/HUD/Gemalt/T_HUD_Gemalt_Itemrahmen_%d.T_HUD_Gemalt_Itemrahmen_%d"), Rarity, Rarity)))));
	}
	for (const TCHAR* Piece : { TEXT("Helm"), TEXT("Brust"), TEXT("Arme"), TEXT("Beine"), TEXT("Schild"), TEXT("Bauplan") })
	{
		UTexture2D* Picture = Cast<UTexture2D>(VaelAssets::LoadOptional(FSoftObjectPath(FString::Printf(TEXT("/Game/Vael/UI/HUD/Ruestung/T_Ruestung_Schwarzglut_%s.T_Ruestung_Schwarzglut_%s"), Piece, Piece))));
		if (FCString::Strcmp(Piece, TEXT("Bauplan")) == 0)
		{
			BlueprintPicture = Picture;
		}
		else
		{
			ArmorPictures.Add(Picture);
		}
	}
	for (const TCHAR* Kind : { TEXT("Weapon"), TEXT("Offhand"), TEXT("Head"), TEXT("Chest"), TEXT("Hands"), TEXT("Feet"), TEXT("Belt"), TEXT("Amulet"), TEXT("Ring") })
	{
		ItemIcons.Add(Cast<UTexture2D>(VaelAssets::LoadOptional(FSoftObjectPath(FString::Printf(TEXT("/Game/Vael/UI/HUD/Items/T_Item_%s.T_Item_%s"), Kind, Kind)))));
	}

	TextFont = MakeComposite(TextFontPath);
	TitleFont = MakeComposite(TitleFontPath);
	if (TextFont.IsValid())
	{
		RuntimeFont = NewObject<UFont>(this);
		RuntimeFont->FontCacheType = EFontCacheType::Runtime;
		RuntimeFont->CompositeFont = *TextFont;
	}

	if (UVaelGrimoireSubsystem* Grimoire = GetGrimoire())
	{
		FormulaLearnedHandle = Grimoire->OnFormulaLearned.AddUObject(this, &AVaelHUD::OnFormulaLearned);
	}
}

void AVaelHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UVaelGrimoireSubsystem* Grimoire = GetGrimoire())
	{
		Grimoire->OnFormulaLearned.Remove(FormulaLearnedHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void AVaelHUD::OnFormulaLearned(const UVaelFormula* Formula, const FText& Reason)
{
	// Every player has a HUD, but only the first one draws and posts
	const AVaelPlayerController* OwningController = Cast<AVaelPlayerController>(GetOwningPlayerController());
	if (Formula == nullptr || OwningController == nullptr || !OwningController->IsFirstLocalPlayer())
	{
		return;
	}

	const FLinearColor Color = Formula->Elements.IsEmpty() ? BoneColor : UVaelMagicSettings::Get()->GetElementColor(Formula->Elements.Last());
	UVaelNoticeSubsystem::Post(this, FText::Format(LOCTEXT("NewFormula", "Neue Formel: {0}"), Formula->DisplayName), Reason, Color, 5.0f);
}

void AVaelHUD::DrawHUD()
{
	Super::DrawHUD();

	// The screen is shared: the first player draws for everybody
	const AVaelPlayerController* OwningController = Cast<AVaelPlayerController>(GetOwningPlayerController());
	if (Canvas == nullptr || Font == nullptr || OwningController == nullptr || !OwningController->IsFirstLocalPlayer())
	{
		return;
	}

	UiScale = Canvas->ClipY / ReferenceHeight * UVaelUISettings::Get()->HudScale;

	float FontWidth = 0.0f;
	Canvas->TextSize(Font, TEXT("Ag"), FontWidth, FontBaseHeight);
	FontBaseHeight = FMath::Max(FontBaseHeight, 1.0f);

	TArray<const AVaelPlayerController*> PlayerControllers;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const AVaelPlayerController* VaelController = Cast<AVaelPlayerController>(It->Get());
		if (VaelController != nullptr && VaelController->GetPawn<AVaelCharacter>() != nullptr)
		{
			PlayerControllers.Add(VaelController);
		}
	}

	PlayerControllers.Sort([](const AVaelPlayerController& A, const AVaelPlayerController& B) { return A.GetPlayerSlot() < B.GetPlayerSlot(); });

	DrawWeather();
	DrawHurtEdges();
	DrawCreatureHealthBars();
	DrawCombatTexts();

	// Top right: the mini map, under it the region and the quests
	const float CornerGap = 10.0f * UiScale;
	UpdateMapFog(PlayerControllers);
	const float MapBottom = DrawMiniMap(PlayerControllers, 16.0f * UiScale);
	const float RegionBottom = DrawRegionInfo(MapBottom > 16.0f * UiScale ? MapBottom + CornerGap : MapBottom);
	DrawQuestTracker(RegionBottom + CornerGap);

	// Bottom right: the belt of potions of the first player (Gürteltaschen)
	if (!PlayerControllers.IsEmpty())
	{
		DrawBelt(PlayerControllers[0]->GetPawn<AVaelCharacter>());
	}

	// One panel per player, side by side at the bottom

	const int32 NumPanels = SyncPlayerWidgets(PlayerControllers) ? 0 : PlayerControllers.Num();
	if (NumPanels > 0)
	{
		const float Gap = 12.0f * UiScale;
		const float Width = FMath::Min(PanelWidth * UiScale, (Canvas->ClipX - 24.0f * UiScale - (NumPanels - 1) * Gap) / NumPanels);
		const float Height = PanelHeight * UiScale;
		const float Top = Canvas->ClipY - Height - 12.0f * UiScale;
		const float Left = (Canvas->ClipX - (NumPanels * Width + (NumPanels - 1) * Gap)) * 0.5f;

		for (int32 PanelIndex = 0; PanelIndex < NumPanels; ++PanelIndex)
		{
			DrawPlayerPanel(PlayerControllers[PanelIndex], PlayerControllers[PanelIndex]->GetPawn<AVaelCharacter>(), Left + PanelIndex * (Width + Gap), Top, Width, Height);
		}
	}

	DrawNpcMarkers();
	DrawInteractPrompts(PlayerControllers);
	DrawFormulaNames(PlayerControllers);
	DrawAimTargets(PlayerControllers);
	for (const AVaelPlayerController* WheelController : PlayerControllers)
	{
		DrawEngineerWheel(WheelController);
		DrawEngineerIdea(WheelController);
	}
	DrawObservation(PlayerControllers);

	float NoticeTop = 70.0f * UiScale;
	DrawBossBar(NoticeTop);
	DrawNotices(NoticeTop);

	// The big map of whoever opened it, unless the grimoire covers everything anyway
	const bool bAnyGrimoire = PlayerControllers.ContainsByPredicate([](const AVaelPlayerController* PlayerController) { return PlayerController->IsGrimoireOpen(); });
	if (!bAnyGrimoire)
	{
		for (const AVaelPlayerController* PlayerController : PlayerControllers)
		{
			if (PlayerController->IsMapOpen())
			{
				DrawBigMap(PlayerController, PlayerControllers);
				break;
			}
		}
	}

	for (const AVaelPlayerController* PlayerController : PlayerControllers)
	{
		if (PlayerController->IsGrimoireOpen())
		{
			DrawGrimoireReveal(PlayerController);
			break;
		}
	}

	for (const AVaelPlayerController* PlayerController : PlayerControllers)
	{
		if (PlayerController->IsInDialogue())
		{
			DrawDialogue(PlayerController);
			break;
		}
	}
	DrawRootChoice(PlayerControllers);
	DrawRootTunnel();
}

bool AVaelHUD::SyncPlayerWidgets(const TArray<const AVaelPlayerController*>& PlayerControllers)
{
	UClass* WidgetClass = VaelAssets::LoadOptionalClass(UVaelUISettings::Get()->PlayerHUDWidget);
	if (WidgetClass == nullptr || !WidgetClass->IsChildOf(UVaelPlayerHUDWidget::StaticClass()))
	{
		WidgetClass = UVaelPlayerHUDWidget::StaticClass();
	}

	// Menus and dialogues are painted under the widgets: the panels step aside while one is open
	bool bMenuOpen = false;
	for (const AVaelPlayerController* PlayerController : PlayerControllers)
	{
		bMenuOpen |= PlayerController->IsGrimoireOpen() || PlayerController->IsInDialogue();
	}

	PlayerWidgets.RemoveAll([&PlayerControllers](const TObjectPtr<UVaelPlayerHUDWidget>& Widget)
	{
		const bool bGone = Widget == nullptr || !PlayerControllers.Contains(Widget->GetPlayer());
		if (bGone && Widget != nullptr)
		{
			Widget->RemoveFromParent();
		}
		return bGone;
	});

	for (const AVaelPlayerController* PlayerController : PlayerControllers)
	{
		const bool bHasWidget = PlayerWidgets.ContainsByPredicate([PlayerController](const TObjectPtr<UVaelPlayerHUDWidget>& Widget) { return Widget->GetPlayer() == PlayerController; });
		if (!bHasWidget)
		{
			if (UVaelPlayerHUDWidget* Widget = CreateWidget<UVaelPlayerHUDWidget>(GetOwningPlayerController(), WidgetClass))
			{
				Widget->SetPlayer(const_cast<AVaelPlayerController*>(PlayerController));
				Widget->AddToViewport(-10);
				PlayerWidgets.Add(Widget);
			}
		}
	}

	for (UVaelPlayerHUDWidget* Widget : PlayerWidgets)
	{
		Widget->SetVisibility(bMenuOpen ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}

	return !PlayerWidgets.IsEmpty();
}

void AVaelHUD::SetPanelPreview(const UObject* WorldContext, int32 PlayerSlot, const FString& ClassName)
{
	const UWorld* World = WorldContext != nullptr ? WorldContext->GetWorld() : nullptr;
	const APlayerController* First = World != nullptr ? World->GetFirstPlayerController() : nullptr;
	const AVaelHUD* Hud = First != nullptr ? Cast<AVaelHUD>(First->GetHUD()) : nullptr;
	if (Hud == nullptr)
	{
		return;
	}

	for (UVaelPlayerHUDWidget* Widget : Hud->PlayerWidgets)
	{
		if (Widget->GetPlayer() != nullptr && Widget->GetPlayer()->GetPlayerSlot() == PlayerSlot)
		{
			Widget->SetPreviewClass(ClassName);
		}
	}
}

void AVaelHUD::DrawPlayerPanel(const AVaelPlayerController* PlayerController, const AVaelCharacter* Player, float X, float Y, float Width, float Height)
{
	const float S = UiScale;
	const EVaelInputGlyphs Glyphs = PlayerController->GetInputGlyphs();
	const UVaelElementComponent* Elements = Player->GetElementComponent();
	const UVaelMagicSettings* MagicSettings = UVaelMagicSettings::Get();
	const AVaelGameMode* GameMode = GetWorld()->GetAuthGameMode<AVaelGameMode>();

	DrawBox(X, Y, Width, Height, PanelColor);
	DrawFrame(X, Y, Width, Height, RimColor);
	DrawBox(X, Y, Width, 3.0f * S, GameMode != nullptr ? GameMode->GetPlayerColor(PlayerController->GetPlayerSlot()) : BoneColor);

	// Health on the left, mana on the right
	const float OrbRadius = FMath::Min(34.0f * S, Width * 0.09f);
	const float OrbY = Y + Height * 0.5f + 4.0f * S;
	DrawOrb(FVector2D(X + OrbRadius + 12.0f * S, OrbY), OrbRadius, Player->GetHealth() / FMath::Max(Player->GetMaxHealth(), 1.0f),
		Player->IsDowned() ? Rgb(85, 85, 85) : Rgb(163, 36, 43), Rgb(42, 13, 14), FText::AsNumber(FMath::CeilToInt(Player->GetHealth())));
	const bool bFloromant = Player->IsFloromant();
	DrawOrb(FVector2D(X + Width - OrbRadius - 12.0f * S, OrbY), OrbRadius, Player->GetMana() / FMath::Max(Player->GetMaxMana(), 1.0f),
		bFloromant ? SaftColor : Rgb(42, 95, 184), bFloromant ? SaftBackColor : Rgb(13, 24, 48), FText::AsNumber(FMath::FloorToInt(Player->GetMana())));

	const float CenterX = X + Width * 0.5f;
	const float InnerWidth = Width - (OrbRadius * 2.0f + 24.0f * S) * 2.0f;

	DrawLabel(FText::Format(LOCTEXT("PlayerLabel", "Spieler {0} \u00B7 {1}"), PlayerController->GetPlayerSlot() + 1, GetDeviceName(Glyphs)),
		CenterX, Y + 7.0f * S, 12.0f * S, DimColor, 0.5f, InnerWidth);

	// Healing potions above the health orb, with the button that drinks them
	const FText PotionButton = Glyphs == EVaelInputGlyphs::Keyboard ? LOCTEXT("PotionKeyboard", "Q")
		: Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("PotionPlayStation", "L1") : LOCTEXT("PotionXbox", "LB");
	const int32 NumPotions = Player->GetPotionCount();
	DrawLabel(FText::Format(LOCTEXT("PotionCount", "{0} \u00B7 Tr\u00E4nke {1}"), PotionButton, NumPotions), X + 8.0f * S, Y + 7.0f * S, 12.0f * S,
		NumPotions > 0 ? Rgb(150, 214, 140) : Rgb(108, 94, 82));

	// A Floromant shows seeds instead of elements, queue and quick slots
	if (bFloromant)
	{
		DrawLabel(LOCTEXT("SaftLabel", "Saft"), X + Width - 8.0f * S, Y + 7.0f * S, 12.0f * S, SaftColor, 1.0f);
		DrawSeedLegend(PlayerController, Player, CenterX, Y, InnerWidth);
		return;
	}
	if (Player->IsEngineer())
	{
		DrawEngineerLegend(PlayerController, Player, CenterX, Y, InnerWidth);
		return;
	}

	// Legend: which button queues which element; Mark stays dim while it sleeps
	const UVaelGrimoireSubsystem* LegendGrimoire = GetGrimoire();
	const bool bMarkAwake = LegendGrimoire != nullptr && LegendGrimoire->IsMarkAwakened();
	const float LegendRadius = 10.5f * S;
	const float LegendSpacing = 27.0f * S;
	for (int32 ElementIndex = 0; ElementIndex < UE_ARRAY_COUNT(LegendElements); ++ElementIndex)
	{
		const EVaelElement Element = LegendElements[ElementIndex];
		DrawElementButton(Glyphs, Element, FVector2D(CenterX + (ElementIndex - 2) * LegendSpacing, Y + 37.0f * S), LegendRadius, Element == EVaelElement::Mark && !bMarkAwake ? 0.3f : 1.0f);
	}

	// Queue: unlocked slots, locked ones dashed with their number
	const TArray<EVaelElement>& Queue = Elements->GetQueue();
	const float SlotRadius = 11.0f * S;
	for (int32 SlotIndex = 0; SlotIndex < VaelElements::MaxQueueSlots; ++SlotIndex)
	{
		const FVector2D SlotCenter(CenterX + (SlotIndex - 2) * LegendSpacing, Y + 66.0f * S);

		if (SlotIndex >= Elements->GetNumSlots())
		{
			DrawDisc(SlotCenter, SlotRadius, Rgb(22, 17, 15));
			DrawRing(SlotCenter, SlotRadius, Rgb(58, 46, 38), 1.0f * S, true);
			DrawLabel(FText::AsNumber(SlotIndex + 1), SlotCenter.X, SlotCenter.Y - 6.0f * S, 11.0f * S, Rgb(74, 60, 50), 0.5f);
			continue;
		}

		const bool bFilled = Queue.IsValidIndex(SlotIndex);
		DrawDisc(SlotCenter, SlotRadius, bFilled ? MagicSettings->GetElementColor(Queue[SlotIndex]) : SlotColor);

		// Elements from the environment get a golden rim
		const bool bFromEnvironment = bFilled && Elements->IsFromEnvironment(SlotIndex);
		DrawRing(SlotCenter, SlotRadius, bFromEnvironment ? Rgb(246, 231, 166) : RimColor, (bFromEnvironment ? 2.5f : 1.0f) * S);
	}

	// What the queue adds up to
	FText ComboText;
	FLinearColor ComboColor = Rgb(108, 94, 82);
	const UVaelGrimoireSubsystem* Grimoire = GetGrimoire();
	const UVaelFormula* QueuedFormula = Grimoire != nullptr && !Queue.IsEmpty() ? Grimoire->FindFormula(Queue) : nullptr;

	if (Queue.IsEmpty())
	{
		ComboText = FText::Format(LOCTEXT("ChooseElements", "Elemente w\u00E4hlen \u00B7 {0}: Grimoire"), GetGrimoireButtonName(Glyphs));
	}
	else if (QueuedFormula != nullptr && Grimoire->IsFormulaKnown(QueuedFormula))
	{
		ComboText = FText::Format(LOCTEXT("KnownCombo", "{0} \u00B7 {1}"), QueuedFormula->DisplayName, GetCastButtonName(Glyphs));
		ComboColor = BoneColor;
	}
	else if (QueuedFormula != nullptr && QueuedFormula->Source == EVaelFormulaSource::Free)
	{
		ComboText = FText::Format(LOCTEXT("UnknownCombo", "Unbekannt \u00B7 {0} zum Experimentieren"), GetCastButtonName(Glyphs));
		ComboColor = Rgb(158, 143, 125);
	}
	else
	{
		ComboText = LOCTEXT("SealedCombo", "Versiegelt");
		ComboColor = Rgb(158, 143, 125);
	}

	DrawLabel(ComboText, CenterX, Y + 81.0f * S, 14.0f * S, ComboColor, 0.5f, InnerWidth);

	// Quick slots with their formula, cooldown and button
	const float QuickSize = 30.0f * S;
	const float QuickGap = 6.0f * S;
	const float QuickLeft = CenterX - (4.0f * QuickSize + 3.0f * QuickGap) * 0.5f;
	const float QuickTop = Y + 100.0f * S;

	for (int32 SlotIndex = 0; SlotIndex < UVaelElementComponent::NumQuickSlots; ++SlotIndex)
	{
		const float QuickX = QuickLeft + SlotIndex * (QuickSize + QuickGap);
		DrawBox(QuickX, QuickTop, QuickSize, QuickSize, Rgb(29, 22, 19));
		DrawFrame(QuickX, QuickTop, QuickSize, QuickSize, RimColor);

		if (const UVaelFormula* Formula = Elements->GetQuickSlotFormula(SlotIndex))
		{
			const int32 NumDots = Formula->Elements.Num();
			for (int32 DotIndex = 0; DotIndex < NumDots; ++DotIndex)
			{
				DrawDisc(FVector2D(QuickX + QuickSize * 0.5f + (DotIndex - (NumDots - 1) * 0.5f) * 8.0f * S, QuickTop + QuickSize * 0.5f - 4.0f * S), 4.0f * S,
					MagicSettings->GetElementColor(Formula->Elements[DotIndex]));
			}

			const float Cooldown = Elements->GetQuickSlotCooldownFraction(SlotIndex);
			if (Cooldown > 0.0f)
			{
				DrawBox(QuickX, QuickTop, QuickSize, QuickSize * Cooldown, Rgb(0, 0, 0, 166));
			}
		}

		DrawQuickSlotLabel(Glyphs, SlotIndex, FVector2D(QuickX + QuickSize * 0.5f, QuickTop + QuickSize - 6.0f * S), 9.0f * S, DimColor);
	}

	// Corruption of the mage along the bottom edge, only once the Mark has touched them
	if (Player->GetCorruption() > 0.0f)
	{
		const float BarLeft = X + OrbRadius * 2.0f + 20.0f * S;
		const float BarWidth = Width - (OrbRadius * 2.0f + 20.0f * S) * 2.0f;
		DrawBox(BarLeft, Y + Height - 6.0f * S, BarWidth, 3.0f * S, Rgb(28, 18, 32));
		DrawBox(BarLeft, Y + Height - 6.0f * S, BarWidth * Player->GetCorruption() / 100.0f, 3.0f * S, Rgb(162, 77, 255));
	}

	// Down: the panel darkens and shows how far the help has come
	if (Player->IsDowned())
	{
		DrawBox(X, Y, Width, Height, Rgb(0, 0, 0, 140));
		DrawLabel(LOCTEXT("Downed", "Gefallen"), CenterX, Y + Height * 0.5f - 14.0f * S, 20.0f * S, Rgb(255, 138, 128), 0.5f);

		const float BarWidth = InnerWidth * 0.8f;
		DrawBox(CenterX - BarWidth * 0.5f, Y + Height * 0.5f + 14.0f * S, BarWidth, 4.0f * S, Rgb(40, 32, 28));
		DrawBox(CenterX - BarWidth * 0.5f, Y + Height * 0.5f + 14.0f * S, BarWidth * Player->GetReviveFraction(), 4.0f * S, Rgb(246, 231, 166));
	}
}

void AVaelHUD::DrawBossBar(float& InOutTop)
{
	const AVaelCreature* Boss = nullptr;
	for (TActorIterator<AVaelCreature> It(GetWorld()); It; ++It)
	{
		if (It->IsBossFightActive())
		{
			Boss = *It;
			break;
		}
	}

	if (Boss == nullptr)
	{
		return;
	}

	const float S = UiScale;
	const float Width = FMath::Min(520.0f * S, Canvas->ClipX * 0.5f);
	const float Left = (Canvas->ClipX - Width) * 0.5f;
	const float Top = 22.0f * S;

	DrawBox(Left - 4.0f * S, Top - 4.0f * S, Width + 8.0f * S, 36.0f * S, Rgb(13, 9, 10, 191));
	DrawBox(Left, Top + 18.0f * S, Width, 10.0f * S, Rgb(42, 21, 18));
	DrawBox(Left, Top + 18.0f * S, Width * FMath::Clamp(Boss->GetHealth() / FMath::Max(Boss->GetMaxHealth(), 1.0f), 0.0f, 1.0f), 10.0f * S, Rgb(210, 85, 31));

	const FText Status = Boss->GetStatusText();
	const FText Title = Status.IsEmpty() ? Boss->GetCreatureName() : FText::Format(LOCTEXT("BossWithStatus", "{0}  \u00B7 {1}"), Boss->GetCreatureName(), Status);
	DrawLabel(Title, Canvas->ClipX * 0.5f, Top - 2.0f * S, 16.0f * S, BoneColor, 0.5f);

	InOutTop = Top + 56.0f * S;
}

void AVaelHUD::DrawNotices(float Top)
{
	UVaelNoticeSubsystem* Notices = GetWorld()->GetSubsystem<UVaelNoticeSubsystem>();
	if (Notices == nullptr)
	{
		return;
	}

	const float S = UiScale;
	const double Now = FPlatformTime::Seconds();
	float Y = Top;

	for (const FVaelNotice& Notice : Notices->GetActiveNotices())
	{
		// Fades in quickly and out slowly
		const float Age = static_cast<float>(Now - Notice.StartTime);
		const float Alpha = FMath::Clamp(FMath::Min(Age / 0.3f, (Notice.Duration - Age) / 0.6f), 0.0f, 1.0f);

		DrawLabel(Notice.Title, Canvas->ClipX * 0.5f, Y, 24.0f * S, WithAlpha(Notice.Color, Alpha), 0.5f, Canvas->ClipX * 0.8f);
		Y += 30.0f * S;

		if (!Notice.Detail.IsEmpty())
		{
			DrawLabel(Notice.Detail, Canvas->ClipX * 0.5f, Y, 15.0f * S, WithAlpha(Rgb(217, 202, 179), Alpha), 0.5f, Canvas->ClipX * 0.8f);
			Y += 24.0f * S;
		}

		Y += 6.0f * S;
	}
}

void AVaelHUD::DrawCreatureHealthBars()
{
	const float S = UiScale;
	const float NormalWidth = 40.0f * S;
	const float EliteWidth = 70.0f * S;
	const float Height = 5.0f * S;

	for (TActorIterator<AVaelCreature> It(GetWorld()); It; ++It)
	{
		const AVaelCreature* Creature = *It;
		// Elites always show their bar, hurt or not, framed in gold with their name above
		const bool bElite = Creature->IsElite();
		if (Creature->IsDead() || Creature->IsHidden() || Creature->IsBossFightActive() || (!bElite && Creature->GetHealth() >= Creature->GetMaxHealth()))
		{
			continue;
		}

		const FVector ScreenPosition = Canvas->Project(Creature->GetActorLocation() + FVector(0.0f, 0.0f, Creature->GetHealthBarHeight()));
		if (ScreenPosition.Z <= 0.0f)
		{
			continue;
		}

		const float Width = bElite ? EliteWidth : NormalWidth;
		const float Left = ScreenPosition.X - Width * 0.5f;
		const float Top = ScreenPosition.Y;

		if (bElite)
		{
			DrawBox(Left - 3.0f * S, Top - 3.0f * S, Width + 6.0f * S, Height + 6.0f * S, Rgb(214, 168, 74, 230));
			DrawLabel(Creature->GetCreatureName(), ScreenPosition.X, Top - 19.0f * S, 13.0f * S, Rgb(232, 196, 112), 0.5f);
		}
		DrawBox(Left - 1.0f * S, Top - 1.0f * S, Width + 2.0f * S, Height + 2.0f * S, Rgb(13, 9, 10, 200));
		DrawBox(Left, Top, Width * FMath::Clamp(Creature->GetHealth() / FMath::Max(Creature->GetMaxHealth(), 1.0f), 0.0f, 1.0f), Height, Creature->IsMarked() ? Rgb(162, 77, 255) : Rgb(196, 64, 48));

		// Conditions as small dots in front of the bar
		float DotX = Left - 5.0f * S;
		const auto DrawConditionDot = [this, &DotX, Top, Height, S, Creature](EVaelStatus Status, const FLinearColor& Color)
		{
			if (UVaelCombatStatics::HasStatus(Creature, Status))
			{
				DrawDisc(FVector2D(DotX, Top + Height * 0.5f), 3.0f * S, Color);
				DotX -= 8.0f * S;
			}
		};

		DrawConditionDot(EVaelStatus::Wet, Rgb(63, 157, 240));
		DrawConditionDot(EVaelStatus::Burning, Rgb(255, 122, 46));
		DrawConditionDot(EVaelStatus::Frozen, Rgb(191, 232, 255));
	}

	// Plants of the Floromant that fire has hurt, in their green
	for (TActorIterator<AVaelPlant> It(GetWorld()); It; ++It)
	{
		const AVaelPlant* Plant = *It;
		if (Plant->IsWithering() || Plant->GetHealthFraction() >= 1.0f)
		{
			continue;
		}

		const FVector ScreenPosition = Canvas->Project(Plant->GetActorLocation() + FVector(0.0f, 0.0f, 110.0f));
		if (ScreenPosition.Z <= 0.0f)
		{
			continue;
		}

		const float Left = ScreenPosition.X - NormalWidth * 0.4f;
		DrawBox(Left - 1.0f * S, ScreenPosition.Y - 1.0f * S, NormalWidth * 0.8f + 2.0f * S, Height + 2.0f * S, Rgb(13, 9, 10, 200));
		DrawBox(Left, ScreenPosition.Y, NormalWidth * 0.8f * FMath::Clamp(Plant->GetHealthFraction(), 0.0f, 1.0f), Height, Rgb(120, 200, 110));
	}
}

void AVaelHUD::DrawGrimoireReveal(const AVaelPlayerController* PlayerController)
{
	const float Reveal = PlayerController->GetGrimoireReveal();
	if (Reveal <= 0.0f)
	{
		return;
	}

	if (Reveal >= 1.0f)
	{
		DrawGrimoire(PlayerController);
		return;
	}

	// The page grows out of the book floating before the mage until it fills the screen
	const FVector2D Middle(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
	FVector2D Start = Middle;
	const AVaelCharacter* Player = PlayerController->GetPawn<AVaelCharacter>();
	if (const UVaelFloatingGrimoireComponent* Book = Player != nullptr ? Player->GetFloatingGrimoire() : nullptr)
	{
		const FVector OnScreen = Canvas->Project(Book->GetBookCentre());
		Start = FVector2D(OnScreen.X, OnScreen.Y);
	}

	const float Eased = FMath::SmoothStep(0.0f, 1.0f, Reveal);
	const FVector2D Centre = FMath::Lerp(Start, Middle, Eased);
	const float Scale = FMath::Lerp(GrimoireRevealStartScale, 1.0f, Eased);

	DrawBox(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, Rgb(9, 6, 7, FMath::RoundToInt(168.0f * Eased)));

	bMenuBackdropHidden = true;
	Canvas->Canvas->PushAbsoluteTransform(FTranslationMatrix(FVector(-Middle.X, -Middle.Y, 0.0f)) * FScaleMatrix(FVector(Scale, Scale, 1.0f)) * FTranslationMatrix(FVector(Centre.X, Centre.Y, 0.0f)));
	DrawGrimoire(PlayerController);
	Canvas->Canvas->PopTransform();
	bMenuBackdropHidden = false;
}

void AVaelHUD::DrawGrimoire(const AVaelPlayerController* PlayerController)
{
	const UVaelGrimoireSubsystem* Grimoire = GetGrimoire();
	const AVaelCharacter* Player = PlayerController->GetPawn<AVaelCharacter>();
	if (Grimoire == nullptr || Player == nullptr)
	{
		return;
	}

	if (PlayerController->GetMenuPage() == EVaelMenuPage::Inventory)
	{
		DrawInventory(PlayerController);
		return;
	}

	if (PlayerController->GetMenuPage() == EVaelMenuPage::Compendium)
	{
		DrawCompendium(PlayerController);
		return;
	}

	if (PlayerController->GetMenuPage() == EVaelMenuPage::Quests)
	{
		DrawQuestLog(PlayerController);
		return;
	}

	if (PlayerController->GetMenuPage() == EVaelMenuPage::Shop)
	{
		DrawShop(PlayerController);
		return;
	}

	if (PlayerController->GetMenuPage() == EVaelMenuPage::Brew)
	{
		DrawBrewing(PlayerController);
		return;
	}

	if (PlayerController->GetMenuPage() == EVaelMenuPage::Craft)
	{
		DrawCrafting(PlayerController);
		return;
	}

	if (PlayerController->GetMenuPage() == EVaelMenuPage::Werkrolle)
	{
		DrawWerkrolle(PlayerController);
		return;
	}

	if (PlayerController->GetMenuPage() == EVaelMenuPage::Sow)
	{
		DrawSowing(PlayerController);
		return;
	}

	if (PlayerController->GetMenuPage() == EVaelMenuPage::Board)
	{
		DrawBoard(PlayerController);
		return;
	}

	if (PlayerController->GetMenuPage() == EVaelMenuPage::Hero)
	{
		DrawHeroPage(PlayerController);
		return;
	}

	if (PlayerController->GetMenuPage() == EVaelMenuPage::Adernbaum)
	{
		DrawAdernbaum(PlayerController);
		return;
	}

	if (PlayerController->GetMenuPage() == EVaelMenuPage::Keimgeflecht)
	{
		DrawKeimgeflecht(PlayerController);
		return;
	}

	if (MageFormulaPicture != nullptr && UsesMageMenus(Player))
	{
		DrawMageFormulas(PlayerController);
		return;
	}

	const float S = UiScale;
	const EVaelInputGlyphs Glyphs = PlayerController->GetInputGlyphs();
	const UVaelElementComponent* Elements = Player->GetElementComponent();
	const UVaelMagicSettings* MagicSettings = UVaelMagicSettings::Get();
	const TArray<TObjectPtr<UVaelFormula>>& Formulas = Grimoire->GetAllFormulas();

	DrawBox(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, Rgb(9, 6, 7, 168));

	const float RowHeight = 48.0f * S;
	const float RowGap = 6.0f * S;
	const int32 NumVisibleRows = FMath::Min(GrimoireVisibleRows, Formulas.Num());
	const float Width = FMath::Min(GrimoireWidth * S, Canvas->ClipX - 32.0f * S);
	const float Height = 150.0f * S + NumVisibleRows * (RowHeight + RowGap) + 50.0f * S;
	const float Left = (Canvas->ClipX - Width) * 0.5f;
	const float Top = FMath::Max(16.0f * S, (Canvas->ClipY - Height) * 0.5f);
	const float Padding = 28.0f * S;

	DrawWindow(EVaelWindow::Parchment, Left, Top, Width, Height, PlayerController);
	DrawFrame(Left, Top, Width, Height, RimColor);
	DrawFrame(Left - 5.0f * S, Top - 5.0f * S, Width + 10.0f * S, Height + 10.0f * S, Rgb(42, 31, 25));

	DrawLabel(FText::Format(LOCTEXT("GrimoireEyebrow", "GRIMOIRE DER GRUPPE \u00B7 SPIELER {0}"), PlayerController->GetPlayerSlot() + 1), Left + Padding, Top + 22.0f * S, 12.0f * S, EmberColor);
	DrawLabel(LOCTEXT("GrimoireTitle", "Formeln"), Left + Padding, Top + 40.0f * S, 36.0f * S, BoneColor);
	DrawMenuTabs(PlayerController, Left + Width - Padding, Top + 22.0f * S);
	DrawLabel(LOCTEXT("GrimoireNote", "Bekannte Formeln auf einen Schnellplatz legen: Zeile w\u00E4hlen und den Schnellplatz dr\u00FCcken. Schnellformeln kosten mehr Mana und k\u00FChlen ab, von Hand gewirkte Kombos sind st\u00E4rker."),
		Left + Padding, Top + 88.0f * S, 13.0f * S, DimColor, 0.0f, Width - 2.0f * Padding);

	// Rows around the selection
	const int32 Selection = FMath::Clamp(PlayerController->GetGrimoireSelection(), 0, FMath::Max(Formulas.Num() - 1, 0));
	const int32 FirstRow = FMath::Clamp(Selection - NumVisibleRows / 2, 0, FMath::Max(Formulas.Num() - NumVisibleRows, 0));
	const float ListTop = Top + 120.0f * S;
	int32 NumKnown = 0;

	for (const UVaelFormula* Formula : Formulas)
	{
		NumKnown += Grimoire->IsFormulaKnown(Formula) ? 1 : 0;
	}

	for (int32 RowIndex = FirstRow; RowIndex < FirstRow + NumVisibleRows; ++RowIndex)
	{
		const UVaelFormula* Formula = Formulas[RowIndex];
		const bool bKnown = Grimoire->IsFormulaKnown(Formula);
		const float RowTop = ListTop + (RowIndex - FirstRow) * (RowHeight + RowGap);
		const float RowLeft = Left + Padding;
		const float RowWidth = Width - 2.0f * Padding;

		DrawBox(RowLeft, RowTop, RowWidth, RowHeight, Rgb(29, 22, 19));
		if (RowIndex == Selection)
		{
			DrawFrame(RowLeft, RowTop, RowWidth, RowHeight, EmberColor, 2.0f * S);
		}

		// Elements of the combination, hidden until known
		const bool bShowElements = bKnown || Formula->Source == EVaelFormulaSource::Start;
		for (int32 DotIndex = 0; DotIndex < Formula->Elements.Num(); ++DotIndex)
		{
			const FVector2D DotCenter(RowLeft + 18.0f * S + DotIndex * 20.0f * S, RowTop + RowHeight * 0.5f);
			if (bShowElements)
			{
				DrawDisc(DotCenter, 8.0f * S, MagicSettings->GetElementColor(Formula->Elements[DotIndex]));
			}
			else
			{
				DrawDisc(DotCenter, 8.0f * S, Rgb(44, 36, 32));
				DrawRing(DotCenter, 8.0f * S, Rgb(90, 70, 54), 1.0f * S, true);
			}
		}

		// Name and description, or what is known about a missing formula
		FText Name = LOCTEXT("UnknownName", "???");
		FText Description;
		if (bKnown)
		{
			Name = Formula->DisplayName;
			Description = Formula->Description;
		}
		else if (Formula->Source == EVaelFormulaSource::Mark)
		{
			Description = LOCTEXT("MarkUnknown", "Erwacht mit dem Nid.");
		}
		else if (Formula->Source == EVaelFormulaSource::Free)
		{
			Description = FText::Format(LOCTEXT("FreeUnknown", "{0} Elemente \u00B7 durch Experimentieren entdeckbar"), Formula->Elements.Num());
		}
		else if (Grimoire->HasEcho(Formula))
		{
			Name = FText::Format(LOCTEXT("SealedEchoed", "Versiegelt \u00B7 {0}"), Formula->DisplayName);
			Description = Formula->Hint;
		}
		else
		{
			Description = LOCTEXT("SealedUnknown", "Versiegelt. Wirke die Kombo, um ihr Echo zu h\u00F6ren.");
		}

		const float TextLeft = RowLeft + 100.0f * S;
		const float SlotsWidth = 4.0f * 30.0f * S + 12.0f * S;
		const float TextWidth = RowWidth - 100.0f * S - SlotsWidth;

		DrawLabel(Name, TextLeft, RowTop + 5.0f * S, 16.0f * S, bKnown ? BoneColor : Rgb(124, 109, 97), 0.0f, TextWidth);
		DrawLabel(Description, TextLeft, RowTop + 26.0f * S, 12.0f * S, DimColor, 0.0f, TextWidth);

		// How to cast it by hand, in the symbols of this player's device
		if (bKnown)
		{
			float HowX = TextLeft + FMath::Min(MeasureLabel(Name, 16.0f * S), TextWidth * 0.5f) + 16.0f * S;
			for (const EVaelElement Element : Formula->Elements)
			{
				DrawElementButton(Glyphs, Element, FVector2D(HowX, RowTop + 14.0f * S), 8.0f * S);
				HowX += 20.0f * S;
			}

			DrawLabel(FText::Format(LOCTEXT("HowCast", "\u00B7 {0}"), GetCastButtonName(Glyphs)), HowX - 4.0f * S, RowTop + 7.0f * S, 12.0f * S, Rgb(201, 180, 138));
		}

		// Quick slots: lit if this formula sits there
		for (int32 SlotIndex = 0; SlotIndex < UVaelElementComponent::NumQuickSlots; ++SlotIndex)
		{
			const float SlotX = RowLeft + RowWidth - SlotsWidth + 8.0f * S + SlotIndex * 30.0f * S;
			const float SlotY = RowTop + (RowHeight - 26.0f * S) * 0.5f;
			const bool bOnSlot = bKnown && Elements->GetQuickSlotFormula(SlotIndex) == Formula;

			DrawBox(SlotX, SlotY, 26.0f * S, 26.0f * S, bOnSlot ? EmberColor : Rgb(42, 32, 27, bKnown ? 255 : 90));
			DrawFrame(SlotX, SlotY, 26.0f * S, 26.0f * S, bOnSlot ? EmberColor : RimColor);
			DrawQuickSlotLabel(Glyphs, SlotIndex, FVector2D(SlotX + 13.0f * S, SlotY + 13.0f * S), 10.0f * S, bOnSlot ? Rgb(27, 13, 6) : WithAlpha(BoneColor, bKnown ? 1.0f : 0.3f));
		}
	}

	// Footer
	const float FooterY = Top + Height - 34.0f * S;
	DrawLabel(FText::Format(LOCTEXT("KnownCount", "{0} von {1} Formeln bekannt"), NumKnown, Formulas.Num()), Left + Padding, FooterY, 13.0f * S, DimColor);

	const FText CloseHint = Glyphs == EVaelInputGlyphs::Keyboard ? LOCTEXT("CloseKeyboard", "W / S: w\u00E4hlen \u00B7 Z X C V: belegen \u00B7 Tab / Esc: schlie\u00DFen")
		: Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("ClosePlayStation", "Linker Stick: w\u00E4hlen \u00B7 Steuerkreuz: belegen \u00B7 \u25CB / Options: schlie\u00DFen")
		: LOCTEXT("CloseXbox", "Linker Stick: w\u00E4hlen \u00B7 Steuerkreuz: belegen \u00B7 B / Men\u00FC: schlie\u00DFen");
	DrawLabel(CloseHint, Left + Width - Padding, FooterY, 13.0f * S, DimColor, 1.0f);

	DrawMaterialBag(Player, Left, Top, Width, Height);
}

void AVaelHUD::DrawShop(const AVaelPlayerController* PlayerController)
{
	const UVaelShop* Shop = PlayerController->GetOpenShop();
	const AVaelCharacter* Player = PlayerController->GetPawn<AVaelCharacter>();
	if (Shop == nullptr || Player == nullptr)
	{
		return;
	}

	const float S = UiScale;
	const EVaelInputGlyphs Glyphs = PlayerController->GetInputGlyphs();
	const int32 Coins = Player->GetInventory()->GetCoins();

	DrawBox(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, Rgb(9, 6, 7, 168));

	const float RowHeight = 34.0f * S;
	const float Width = FMath::Min(GrimoireWidth * 0.8f * S, Canvas->ClipX - 32.0f * S);
	const float Height = FMath::Min(150.0f * S + FMath::Max(Shop->Offers.Num(), 1) * RowHeight + 40.0f * S, Canvas->ClipY - 32.0f * S);
	const float Left = (Canvas->ClipX - Width) * 0.5f;
	const float Top = (Canvas->ClipY - Height) * 0.5f;
	const float Padding = 28.0f * S;

	DrawWindow(EVaelWindow::Iron, Left, Top, Width, Height, PlayerController);
	DrawFrame(Left, Top, Width, Height, RimColor);
	DrawFrame(Left - 5.0f * S, Top - 5.0f * S, Width + 10.0f * S, Height + 10.0f * S, Rgb(42, 31, 25));

	DrawLabel(FText::Format(LOCTEXT("ShopEyebrow", "NUR GEGEN GILDENMÜNZEN · SPIELER {0}"), PlayerController->GetPlayerSlot() + 1), Left + Padding, Top + 22.0f * S, 12.0f * S, EmberColor);
	DrawLabel(Shop->Title, Left + Padding, Top + 40.0f * S, 36.0f * S, BoneColor);
	DrawLabel(FText::Format(LOCTEXT("ShopCoins", "{0} Gildenmünzen"), Coins), Left + Width - Padding, Top + 56.0f * S, 14.0f * S, Rgb(232, 205, 140), 1.0f);

	// Goods: name, what the bag holds of it, price; the selected row is lit
	const float ListTop = Top + 100.0f * S;
	for (int32 Index = 0; Index < Shop->Offers.Num(); ++Index)
	{
		const FVaelShopOffer& Offer = Shop->Offers[Index];
		const UVaelMaterial* Goods = Offer.Material.LoadSynchronous();
		if (Goods == nullptr)
		{
			continue;
		}

		const float RowY = ListTop + Index * RowHeight;
		const bool bSelected = Index == PlayerController->GetShopSelection();
		const int32 Price = Shop->GetPrice(this, Index);
		const bool bAffordable = Coins >= Price;

		if (bSelected)
		{
			DrawBox(Left + Padding - 8.0f * S, RowY - 4.0f * S, Width - 2.0f * Padding + 16.0f * S, RowHeight - 4.0f * S, Rgb(44, 32, 26));
			DrawFrame(Left + Padding - 8.0f * S, RowY - 4.0f * S, Width - 2.0f * Padding + 16.0f * S, RowHeight - 4.0f * S, EmberColor);
		}

		DrawDisc(FVector2D(Left + Padding + 6.0f * S, RowY + 11.0f * S), 6.0f * S, Goods->Color);
		DrawLabel(Goods->DisplayName, Left + Padding + 22.0f * S, RowY + 2.0f * S, 16.0f * S, bAffordable ? BoneColor : DimColor);
		DrawLabel(FText::Format(LOCTEXT("ShopOwned", "im Beutel: {0}"), Player->GetMaterialBag()->GetCount(Goods)), Left + Width * 0.55f, RowY + 5.0f * S, 12.0f * S, DimColor);
		DrawLabel(FText::Format(LOCTEXT("ShopPrice", "{0} Münzen"), Price), Left + Width - Padding, RowY + 3.0f * S, 15.0f * S, bAffordable ? Rgb(232, 205, 140) : Rgb(140, 70, 60), 1.0f);
	}

	// What the selected thing is good for
	if (Shop->Offers.IsValidIndex(PlayerController->GetShopSelection()))
	{
		if (const UVaelMaterial* Selected = Shop->Offers[PlayerController->GetShopSelection()].Material.LoadSynchronous())
		{
			DrawWrappedLabel(Selected->Description, Left + Padding, ListTop + Shop->Offers.Num() * RowHeight + 8.0f * S, 13.0f * S, Rgb(205, 189, 166), Width - 2.0f * Padding);
		}
	}

	const FText Confirm = Glyphs == EVaelInputGlyphs::Keyboard ? LOCTEXT("ShopConfirmKeyboard", "Enter") : Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("ShopConfirmPlayStation", "✕") : LOCTEXT("ShopConfirmXbox", "A");
	const FText Close = Glyphs == EVaelInputGlyphs::Keyboard ? LOCTEXT("ShopCloseKeyboard", "Esc") : Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("ShopClosePlayStation", "○") : LOCTEXT("ShopCloseXbox", "B");
	DrawLabel(FText::Format(LOCTEXT("ShopFooter", "{0}: kaufen · {1}: schließen"), Confirm, Close), Left + Width - Padding, Top + Height - 30.0f * S, 13.0f * S, DimColor, 1.0f);
}

void AVaelHUD::DrawMaterialBag(const AVaelCharacter* Player, float PanelLeft, float PanelTop, float PanelWidthOnScreen, float PanelHeightOnScreen)
{
	const float S = UiScale;
	const float Width = 250.0f * S;
	const float Padding = 18.0f * S;
	const float RowHeight = 22.0f * S;
	const TArray<FVaelMaterialStack> Stacks = Player->GetMaterialBag()->GetStacks();

	// Right of the grimoire if there is room, otherwise over its left edge
	const float RightX = PanelLeft + PanelWidthOnScreen + 16.0f * S;
	const float Left = RightX + Width <= Canvas->ClipX - 16.0f * S ? RightX : FMath::Max(16.0f * S, PanelLeft - Width - 16.0f * S);
	const float Height = FMath::Min(PanelHeightOnScreen, 64.0f * S + FMath::Max(Stacks.Num(), 1) * RowHeight + 12.0f * S);

	DrawBox(Left, PanelTop, Width, Height, Rgb(23, 17, 15));
	DrawFrame(Left, PanelTop, Width, Height, RimColor);

	DrawLabel(LOCTEXT("BagEyebrow", "MATERIALBEUTEL"), Left + Padding, PanelTop + 18.0f * S, 12.0f * S, EmberColor);

	if (Stacks.IsEmpty())
	{
		DrawLabel(LOCTEXT("BagEmpty", "Noch leer. Gefallene Kreaturen lassen Teile zurück."), Left + Padding, PanelTop + 44.0f * S, 12.0f * S, DimColor, 0.0f, Width - 2.0f * Padding);
		return;
	}

	const int32 MaxRows = FMath::Max(1, FMath::FloorToInt((Height - 64.0f * S) / RowHeight));
	for (int32 Index = 0; Index < FMath::Min(Stacks.Num(), MaxRows); ++Index)
	{
		const FVaelMaterialStack& Stack = Stacks[Index];
		const float RowY = PanelTop + 44.0f * S + Index * RowHeight;

		DrawDisc(FVector2D(Left + Padding + 5.0f * S, RowY + 8.0f * S), 5.0f * S, Stack.Material->Color);
		DrawLabel(Stack.Material->DisplayName, Left + Padding + 18.0f * S, RowY, 14.0f * S, BoneColor, 0.0f, Width - 2.0f * Padding - 60.0f * S);
		DrawLabel(FText::AsNumber(Stack.Count), Left + Width - Padding, RowY, 14.0f * S, BoneColor, 1.0f);
	}
}

void AVaelHUD::DrawGroupBackdrop(const FVector2D& Center, float Half, const FLinearColor& GroupColor)
{
	// dark ground, then rings of the colour stacked from the edge in, so it is brightest behind the middle and the
	// corners stay dark: the thing stands in a pool of its own light
	DrawBox(Center.X - Half, Center.Y - Half, Half * 2.0f, Half * 2.0f, FLinearColor(0.035f, 0.028f, 0.024f, 0.92f));
	constexpr int32 Rings = 9;
	for (int32 Ring = 0; Ring < Rings; ++Ring)
	{
		const float T = static_cast<float>(Ring) / Rings;
		DrawDisc(Center, Half * (1.05f - 0.9f * T), FLinearColor(GroupColor.R, GroupColor.G, GroupColor.B, 0.075f + 0.02f * T));
	}
	DrawBox(Center.X - Half, Center.Y - Half, Half * 2.0f, Half * 0.08f, FLinearColor(GroupColor.R, GroupColor.G, GroupColor.B, 0.25f));
}

void AVaelHUD::DrawElementButton(EVaelInputGlyphs Glyphs, EVaelElement Element, const FVector2D& Center, float Radius, float Alpha)
{
	DrawDisc(Center, Radius, WithAlpha(UVaelMagicSettings::Get()->GetElementColor(Element), Alpha));
	DrawButtonSymbol(Glyphs, Element, Center, Radius, WithAlpha(GlyphColor, Alpha));
}

void AVaelHUD::DrawButtonSymbol(EVaelInputGlyphs Glyphs, EVaelElement Element, const FVector2D& Center, float Radius, const FLinearColor& Color)
{
	// PlayStation face buttons are shapes: circle fire, square water, cross earth, triangle air
	if (Glyphs == EVaelInputGlyphs::PlayStation && Element != EVaelElement::Mark)
	{
		const float Size = Radius * 0.5f;
		const float Thickness = FMath::Max(1.5f, Radius * 0.2f);

		switch (Element)
		{
		case EVaelElement::Fire:
			DrawRing(Center, Size, Color, Thickness);
			break;
		case EVaelElement::Water:
			DrawFrame(Center.X - Size, Center.Y - Size, Size * 2.0f, Size * 2.0f, Color, Thickness);
			break;
		case EVaelElement::Earth:
			DrawSegment(Center + FVector2D(-Size, -Size), Center + FVector2D(Size, Size), Color, Thickness);
			DrawSegment(Center + FVector2D(Size, -Size), Center + FVector2D(-Size, Size), Color, Thickness);
			break;
		default:
		{
			const FVector2D Top = Center + FVector2D(0.0f, -Size * 1.1f);
			const FVector2D Right = Center + FVector2D(Size * 1.05f, Size * 0.75f);
			const FVector2D Left = Center + FVector2D(-Size * 1.05f, Size * 0.75f);
			DrawSegment(Top, Right, Color, Thickness);
			DrawSegment(Right, Left, Color, Thickness);
			DrawSegment(Left, Top, Color, Thickness);
			break;
		}
		}
		return;
	}

	const FText Label = GetElementButtonName(Glyphs, Element);
	const float TextHeight = Radius * (Label.ToString().Len() > 1 ? 0.9f : 1.3f);
	DrawLabel(Label, Center.X, Center.Y - TextHeight * 0.55f, TextHeight, Color, 0.5f);
}

void AVaelHUD::DrawQuickSlotLabel(EVaelInputGlyphs Glyphs, int32 SlotIndex, const FVector2D& Center, float Size, const FLinearColor& Color)
{
	if (Glyphs == EVaelInputGlyphs::Keyboard)
	{
		static const TCHAR* Keys[] = { TEXT("Z"), TEXT("X"), TEXT("C"), TEXT("V") };
		DrawLabel(FText::FromString(Keys[SlotIndex % 4]), Center.X, Center.Y - Size * 0.6f, Size * 1.1f, Color, 0.5f);
		return;
	}

	// D-pad arrows: up, right, down, left
	const float Angle = UE_HALF_PI * SlotIndex - UE_HALF_PI;
	const FVector2D Forward(FMath::Cos(Angle), FMath::Sin(Angle));
	const FVector2D Side(-Forward.Y, Forward.X);
	const float Half = Size * 0.45f;

	DrawPolygon({ Center + Forward * Half, Center - Forward * Half * 0.7f + Side * Half, Center - Forward * Half * 0.7f - Side * Half }, Color);
}

void AVaelHUD::DrawWindow(EVaelWindow Kind, float X, float Y, float Width, float Height, const AVaelPlayerController* PlayerController)
{
	// Parchment for knowledge, dark iron with gold filigree for the system, the material of the class for the character; in the
	// engineer's menu (Boris 17.11.: everything but the page Gestalt in his style) the parchment is his workshop window
	const AVaelCharacter* WindowPlayer = PlayerController != nullptr ? PlayerController->GetPawn<AVaelCharacter>() : nullptr;
	if (Kind == EVaelWindow::Parchment && WindowPlayer != nullptr && WindowPlayer->IsEngineer() && PlayerController->IsGrimoireOpen())
	{
		DrawEngineerWindow(X, Y, Width, Height);
		return;
	}
	const TCHAR* Names[] = { TEXT("MI_HUD_Fenster_Pergament"), TEXT("MI_HUD_Fenster_Eisen"), TEXT("MI_HUD_Fenster_Klasse") };
	const int32 Index = static_cast<int32>(Kind);
	if (WindowMaterials.Num() < 3)
	{
		WindowMaterials.SetNum(3);
	}

	if (WindowMaterials[Index] == nullptr)
	{
		const FString Path = FString::Printf(TEXT("/Game/Vael/UI/HUD/%s.%s"), Names[Index], Names[Index]);
		if (UMaterialInterface* Parent = Cast<UMaterialInterface>(VaelAssets::LoadOptional(FSoftObjectPath(Path))))
		{
			WindowMaterials[Index] = UMaterialInstanceDynamic::Create(Parent, this);
		}
	}

	UMaterialInstanceDynamic* Window = WindowMaterials[Index];
	if (Window == nullptr)
	{
		DrawBox(X, Y, Width, Height, Rgb(23, 17, 15));
		return;
	}

	Window->SetScalarParameterValue(TEXT("Aspect"), Width / FMath::Max(Height, 1.0f));
	if (Kind == EVaelWindow::Class)
	{
		const AVaelCharacter* Player = PlayerController != nullptr ? PlayerController->GetPawn<AVaelCharacter>() : nullptr;
		const FLinearColor ClassColor = Player != nullptr && Player->IsFloromant() ? FLinearColor(FColor(0xC9, 0x7A, 0x9E)) : FLinearColor(FColor(0x4A, 0x74, 0xA8));
		Window->SetVectorParameterValue(TEXT("ClassColor"), ClassColor);
	}
	DrawMaterialSimple(Window, X, Y, Width, Height);
}

void AVaelHUD::DrawBox(float X, float Y, float Width, float Height, const FLinearColor& Color)
{
	// The dark backdrop of a menu page stays behind while the page grows
	if (bMenuBackdropHidden && Width >= Canvas->ClipX && Height >= Canvas->ClipY)
	{
		return;
	}

	FCanvasTileItem Tile(FVector2D(X, Y), FVector2D(Width, Height), Color);
	Tile.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Tile);
}

void AVaelHUD::DrawFrame(float X, float Y, float Width, float Height, const FLinearColor& Color, float Thickness)
{
	DrawBox(X, Y, Width, Thickness, Color);
	DrawBox(X, Y + Height - Thickness, Width, Thickness, Color);
	DrawBox(X, Y + Thickness, Thickness, Height - 2.0f * Thickness, Color);
	DrawBox(X + Width - Thickness, Y + Thickness, Thickness, Height - 2.0f * Thickness, Color);
}

void AVaelHUD::DrawDisc(const FVector2D& Center, float Radius, const FLinearColor& Color)
{
	FCanvasNGonItem Disc(Center, FVector2D(Radius, Radius), CircleSides, Color);
	Disc.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Disc);
}

void AVaelHUD::DrawRing(const FVector2D& Center, float Radius, const FLinearColor& Color, float Thickness, bool bDashed)
{
	for (int32 Side = 0; Side < CircleSides; ++Side)
	{
		if (bDashed && Side % 2 == 1)
		{
			continue;
		}

		const float AngleA = UE_TWO_PI * Side / CircleSides;
		const float AngleB = UE_TWO_PI * (Side + 1) / CircleSides;
		DrawSegment(Center + FVector2D(FMath::Cos(AngleA), FMath::Sin(AngleA)) * Radius, Center + FVector2D(FMath::Cos(AngleB), FMath::Sin(AngleB)) * Radius, Color, Thickness);
	}
}

void AVaelHUD::DrawOrb(const FVector2D& Center, float Radius, float Fill, const FLinearColor& FillColor, const FLinearColor& BackColor, const FText& Value)
{
	DrawDisc(Center, Radius, BackColor);

	// The filled part is the circle cut off at the fill line
	const float FillLine = Center.Y + Radius - 2.0f * Radius * FMath::Clamp(Fill, 0.0f, 1.0f);
	TArray<FVector2D> Circle;
	for (int32 Side = 0; Side < CircleSides * 2; ++Side)
	{
		const float Angle = UE_TWO_PI * Side / (CircleSides * 2);
		Circle.Add(Center + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
	}

	TArray<FVector2D> Filled;
	for (int32 PointIndex = 0; PointIndex < Circle.Num(); ++PointIndex)
	{
		const FVector2D& Current = Circle[PointIndex];
		const FVector2D& Next = Circle[(PointIndex + 1) % Circle.Num()];
		const bool bCurrentInside = Current.Y >= FillLine;
		const bool bNextInside = Next.Y >= FillLine;

		if (bCurrentInside)
		{
			Filled.Add(Current);
		}

		if (bCurrentInside != bNextInside)
		{
			const float T = (FillLine - Current.Y) / (Next.Y - Current.Y);
			Filled.Add(FMath::Lerp(Current, Next, T));
		}
	}

	DrawPolygon(Filled, FillColor);

	// A little shine and a rim
	DrawDisc(Center + FVector2D(-Radius * 0.3f, -Radius * 0.4f), Radius * 0.3f, Rgb(255, 255, 255, 25));
	DrawRing(Center, Radius, Rgb(90, 70, 54), 2.0f * UiScale);

	DrawLabel(Value, Center.X, Center.Y - 8.0f * UiScale, 14.0f * UiScale, BoneColor, 0.5f);
}

void AVaelHUD::DrawPolygon(const TArray<FVector2D>& Points, const FLinearColor& Color)
{
	if (Points.Num() < 3)
	{
		return;
	}

	// Convex shapes only: a fan from the first point
	TArray<FCanvasUVTri> Triangles;
	for (int32 PointIndex = 1; PointIndex + 1 < Points.Num(); ++PointIndex)
	{
		FCanvasUVTri& Triangle = Triangles.AddDefaulted_GetRef();
		Triangle.V0_Pos = Points[0];
		Triangle.V1_Pos = Points[PointIndex];
		Triangle.V2_Pos = Points[PointIndex + 1];
		Triangle.V0_Color = Color;
		Triangle.V1_Color = Color;
		Triangle.V2_Color = Color;
	}

	FCanvasTriangleItem TriangleItem(Triangles, GWhiteTexture);
	TriangleItem.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(TriangleItem);
}

void AVaelHUD::DrawSegment(const FVector2D& Start, const FVector2D& End, const FLinearColor& Color, float Thickness)
{
	FCanvasLineItem Line(Start, End);
	Line.SetColor(Color);
	Line.LineThickness = Thickness;
	Line.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Line);
}

FSlateFontInfo AVaelHUD::GetSlateFont(float PixelHeight) const
{
	const TSharedPtr<const FCompositeFont>& Composite = bTitleText && TitleFont.IsValid() ? TitleFont : TextFont;
	return FSlateFontInfo(Composite, FMath::Max(1.0f, PixelHeight * HudFontPointsPerPixel));
}

void AVaelHUD::DrawTitle(const FText& Text, float X, float Y, float PixelHeight, const FLinearColor& Color, float Alignment, float MaxWidth)
{
	TGuardValue<bool> TitleGuard(bTitleText, true);
	DrawLabel(Text, X, Y, PixelHeight, Color, Alignment, MaxWidth);
}

void AVaelHUD::DrawLabel(const FText& Text, float X, float Y, float PixelHeight, const FLinearColor& Color, float Alignment, float MaxWidth)
{
	if (Text.IsEmpty() || Color.A <= 0.0f)
	{
		return;
	}

	FString String = Text.ToString();

	// The fonts of the painted HUD, drawn sharp at their size
	if (TextFont.IsValid() && RuntimeFont != nullptr && FSlateApplication::IsInitialized())
	{
		const FSlateFontInfo SlateFont = GetSlateFont(PixelHeight);
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		float TextWidth = Measure->Measure(String, SlateFont).X;
		if (MaxWidth > 0.0f && TextWidth > MaxWidth)
		{
			while (String.Len() > 1 && TextWidth > MaxWidth)
			{
				String.LeftChopInline(1);
				TextWidth = Measure->Measure(String + TEXT("..."), SlateFont).X;
			}
			String += TEXT("...");
		}

		FCanvasTextItem SlateText(FVector2D(X - TextWidth * Alignment, Y), FText::FromString(String), SlateFont, Color);
		SlateText.Font = RuntimeFont;
		if (bLabelShadow)
		{
			SlateText.EnableShadow(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f * Color.A), FVector2D(1.0f, 1.0f) * FMath::Max(1.0f, FMath::RoundToFloat(PixelHeight / 14.0f)));
		}
		Canvas->DrawItem(SlateText);
		return;
	}
	const float Scale = GetTextScale(PixelHeight);

	float Width = 0.0f;
	float Height = 0.0f;
	Canvas->TextSize(Font, String, Width, Height, Scale, Scale);

	// Too long: cut words off the end
	if (MaxWidth > 0.0f && Width > MaxWidth)
	{
		while (String.Len() > 1 && Width > MaxWidth)
		{
			String.LeftChopInline(1);
			Canvas->TextSize(Font, String + TEXT("..."), Width, Height, Scale, Scale);
		}
		String += TEXT("...");
	}

	FCanvasTextItem TextItem(FVector2D(X - Width * Alignment, Y), FText::FromString(String), Font, Color);
	TextItem.Scale = FVector2D(Scale, Scale);
	if (bLabelShadow)
	{
		TextItem.EnableShadow(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f * Color.A));
	}
	Canvas->DrawItem(TextItem);
}

float AVaelHUD::MeasureLabel(const FText& Text, float PixelHeight)
{
	if (TextFont.IsValid() && RuntimeFont != nullptr && FSlateApplication::IsInitialized())
	{
		return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text.ToString(), GetSlateFont(PixelHeight)).X;
	}

	const float Scale = GetTextScale(PixelHeight);

	float Width = 0.0f;
	float Height = 0.0f;
	Canvas->TextSize(Font, Text.ToString(), Width, Height, Scale, Scale);

	return Width;
}

float AVaelHUD::GetTextScale(float PixelHeight) const
{
	return PixelHeight / FontBaseHeight;
}

FText AVaelHUD::GetCastButtonName(EVaelInputGlyphs Glyphs)
{
	switch (Glyphs)
	{
	case EVaelInputGlyphs::Keyboard: return LOCTEXT("CastKeyboard", "Klick");
	case EVaelInputGlyphs::PlayStation: return LOCTEXT("CastPlayStation", "R2");
	default: return LOCTEXT("CastXbox", "RT");
	}
}

FText AVaelHUD::GetGrimoireButtonName(EVaelInputGlyphs Glyphs)
{
	switch (Glyphs)
	{
	case EVaelInputGlyphs::Keyboard: return LOCTEXT("GrimoireKeyboard", "Tab");
	case EVaelInputGlyphs::PlayStation: return LOCTEXT("GrimoirePlayStation", "Options");
	default: return LOCTEXT("GrimoireXbox", "Menü");
	}
}

FText AVaelHUD::GetElementButtonName(EVaelInputGlyphs Glyphs, EVaelElement Element)
{
	if (Glyphs == EVaelInputGlyphs::Keyboard)
	{
		return FText::AsNumber(static_cast<int32>(Element) + 1);
	}

	if (Element == EVaelElement::Mark)
	{
		return Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("MarkPlayStation", "R1") : LOCTEXT("MarkXbox", "RB");
	}

	// Xbox face buttons in the order of the elements
	static const TCHAR* XboxButtons[] = { TEXT("B"), TEXT("X"), TEXT("A"), TEXT("Y") };
	return FText::FromString(XboxButtons[static_cast<int32>(Element) % 4]);
}

FText AVaelHUD::GetDeviceName(EVaelInputGlyphs Glyphs)
{
	switch (Glyphs)
	{
	case EVaelInputGlyphs::Keyboard: return LOCTEXT("DeviceKeyboard", "Tastatur");
	case EVaelInputGlyphs::PlayStation: return LOCTEXT("DevicePlayStation", "PlayStation");
	default: return LOCTEXT("DeviceXbox", "Controller");
	}
}

UVaelGrimoireSubsystem* AVaelHUD::GetGrimoire() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance != nullptr ? GameInstance->GetSubsystem<UVaelGrimoireSubsystem>() : nullptr;
}

float AVaelHUD::DrawRegionInfo(float Top)
{
	// The region the first player stands in
	const APawn* FirstPawn = GetOwningPawn();
	const AVaelRegion* Region = FirstPawn != nullptr ? AVaelRegion::GetRegionAt(GetWorld(), FirstPawn->GetActorLocation()) : nullptr;
	if (Region == nullptr)
	{
		return Top;
	}

	// As wide as the mini map above it
	const float S = UiScale;
	const float Width = FMath::Max(240.0f, UVaelUISettings::Get()->MiniMapSize) * S;
	const float Height = 150.0f * S;
	const float Left = Canvas->ClipX - Width - 16.0f * S;
	const float Padding = 12.0f * S;

	DrawBox(Left, Top, Width, Height, Rgb(13, 9, 10, 190));
	DrawFrame(Left, Top, Width, Height, RimColor);

	DrawTitle(Region->GetRegionName(), Left + Padding, Top + 6.0f * S, 24.0f * S, BoneColor, 0.0f, Width - 2.0f * Padding);
	// The weather and the time of day, like "Wetter: Klar · Nacht 23:10"
	FText TimeText = FText::GetEmpty();
	if (const UVaelTimeOfDay* Clock = UVaelTimeOfDay::Get(this))
	{
		const FText PhaseNames[] = { LOCTEXT("PhaseDawn", "Morgen"), LOCTEXT("PhaseDay", "Tag"), LOCTEXT("PhaseDusk", "Abend"), LOCTEXT("PhaseNight", "Nacht") };
		const int32 Minutes = FMath::FloorToInt(Clock->GetHour() * 60.0f);
		TimeText = FText::Format(LOCTEXT("TimeLine", " · {0} {1}:{2}"), PhaseNames[static_cast<int32>(Clock->GetPhase())], FText::AsNumber(Minutes / 60), FText::FromString(FString::Printf(TEXT("%02d"), Minutes % 60)));
	}
	// Under the earth there is no weather
	const APawn* LinePawn = GetOwningPawn();
	const FText WeatherText = (AVaelIndoorLevel::IsIndoor(GetWorld()) || (LinePawn != nullptr && AVaelIndoorLevel::IsIndoorAt(GetWorld(), LinePawn->GetActorLocation())))
		? FText::Format(LOCTEXT("IndoorLine", "Unter Tage{0}"), TimeText)
		: FText::Format(LOCTEXT("WeatherLine", "Wetter: {0}{1}"), AVaelRegion::GetWeatherName(Region->GetWeather()), TimeText);
	DrawLabel(WeatherText, Left + Padding, Top + 40.0f * S, 16.0f * S, Rgb(222, 208, 186));

	// Die Waage: the own balance and the region's, the same bar for both
	const float BarWidth = Width - 2.0f * Padding;
	DrawPlayerBalance(FirstPawn, LOCTEXT("BalanceSelf", "Deine Waage"), Left + Padding, Top + 64.0f * S, BarWidth);
	const UVaelBalanceSubsystem* Balance = UVaelBalanceSubsystem::Get(this);
	const bool bRefugiumRegion = Region->GetRegionName().ToString() == UVaelBalanceSubsystem::RefugiumRegion;
	const float RegionValue = bRefugiumRegion && Balance != nullptr && Balance->GetRefugiumRegionValue() >= 0.0f ? Balance->GetRefugiumRegionValue() : Region->GetCorruption();
	DrawBalanceBar(FText::Format(LOCTEXT("BalanceRegion", "Waage: {0}"), Region->GetRegionName()), RegionValue, Left + Padding, Top + 100.0f * S, BarWidth, 7.0f * S,
		0.0f, 0.0f, Balance != nullptr && bRefugiumRegion ? Balance->GetRefugiumDrift() : 0.0f);
	return Top + Height;
}

namespace
{
	/** An objective with its count, like "Glutkriecher besiegen 3/6" */
	FText GetObjectiveLine(const FVaelQuestStep& Step, const FVaelQuestProgress& Progress)
	{
		return Step.Count > 1 ? FText::Format(LOCTEXT("ObjectiveCount", "{0} {1}/{2}"), Step.Objective, Progress.Count, Step.Count) : Step.Objective;
	}

	/** Color of quest titles: warm parchment, like the notices */
	const FLinearColor QuestTitleColor(FLinearColor(FColor(232, 205, 140)));
}

void AVaelHUD::DrawQuestTracker(float Top)
{
	const UVaelQuestSubsystem* Quests = UVaelQuestSubsystem::Get(this);
	if (Quests == nullptr)
	{
		return;
	}

	const TArray<const UVaelQuest*> Open = Quests->GetOpenQuests();
	if (Open.IsEmpty())
	{
		return;
	}

	// Under the region box, right aligned like it; at most three quests
	const float S = UiScale;
	const float Width = FMath::Max(240.0f, UVaelUISettings::Get()->MiniMapSize) * S;
	const float Right = Canvas->ClipX - 16.0f * S;
	float Y = Top;

	for (int32 Index = 0; Index < FMath::Min(Open.Num(), 3); ++Index)
	{
		const UVaelQuest* Quest = Open[Index];
		const FVaelQuestStep* Step = Quests->GetCurrentStep(Quest);

		DrawLabel(Quest->Title, Right, Y, 17.0f * S, Quest->bMainQuest ? QuestTitleColor : Rgb(196, 180, 164), 1.0f, Width);
		DrawLabel(GetObjectiveLine(*Step, Quests->GetProgress(Quest)), Right, Y + 21.0f * S, 16.0f * S, BoneColor, 1.0f, Width);
		Y += 48.0f * S;
	}
}

FText AVaelHUD::GetQuestObjectiveLine(const FVaelQuestStep& Step, const FVaelQuestProgress& Progress)
{
	return GetObjectiveLine(Step, Progress);
}

bool AVaelHUD::UsesMageMenus(const AVaelCharacter* Player) const
{
	return Player != nullptr && !Player->IsFloromant() && !Player->IsEngineer();
}

void AVaelHUD::DrawQuestLog(const AVaelPlayerController* PlayerController)
{
	const UVaelQuestSubsystem* Quests = UVaelQuestSubsystem::Get(this);
	if (Quests == nullptr)
	{
		return;
	}

	if (MageMenuPicture != nullptr && UsesMageMenus(PlayerController->GetPawn<AVaelCharacter>()))
	{
		DrawMageQuestLog(PlayerController);
		return;
	}

	const float S = UiScale;
	DrawBox(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, Rgb(9, 6, 7, 168));

	const float Width = FMath::Min(GrimoireWidth * S, Canvas->ClipX - 32.0f * S);
	const float Height = FMath::Min(640.0f * S, Canvas->ClipY - 32.0f * S);
	const float Left = (Canvas->ClipX - Width) * 0.5f;
	const float Top = (Canvas->ClipY - Height) * 0.5f;
	const float Padding = 28.0f * S;
	const float Bottom = Top + Height - Padding;
	const float TextWidth = Width - 2.0f * Padding;

	DrawWindow(EVaelWindow::Parchment, Left, Top, Width, Height, PlayerController);
	DrawFrame(Left, Top, Width, Height, RimColor);
	DrawFrame(Left - 5.0f * S, Top - 5.0f * S, Width + 10.0f * S, Height + 10.0f * S, Rgb(42, 31, 25));

	DrawLabel(LOCTEXT("QuestsEyebrow", "DIE GANZE GRUPPE TEILT IHRE AUFTRÄGE"), Left + Padding, Top + 22.0f * S, 12.0f * S, EmberColor);
	DrawLabel(LOCTEXT("QuestsTitle", "Aufträge"), Left + Padding, Top + 40.0f * S, 36.0f * S, BoneColor);
	DrawMenuTabs(PlayerController, Left + Width - Padding, Top + 22.0f * S);

	float Y = Top + 100.0f * S;
	const TArray<const UVaelQuest*> Open = Quests->GetOpenQuests();

	if (Open.IsEmpty())
	{
		DrawLabel(LOCTEXT("QuestsNone", "Gerade wartet kein Auftrag."), Left + Padding, Y, 14.0f * S, DimColor);
		Y += 30.0f * S;
	}

	// Open quests: title, giver, what it is about, then the steps so far and the current one
	for (const UVaelQuest* Quest : Open)
	{
		if (Y > Bottom - 60.0f * S)
		{
			break;
		}

		const FVaelQuestProgress Progress = Quests->GetProgress(Quest);
		const FText Kind = Quest->bMainQuest ? LOCTEXT("QuestMain", "Hauptgeschichte")
			: Quest->bContract ? FText::Format(LOCTEXT("QuestContract", "Kontrakt, {0} Münzen"), Quest->CoinReward)
			: LOCTEXT("QuestSide", "Nebenauftrag");

		DrawLabel(Quest->Title, Left + Padding, Y, 20.0f * S, Quest->bMainQuest ? QuestTitleColor : BoneColor);
		DrawLabel(FText::Format(LOCTEXT("QuestGiver", "{0} · {1}"), Kind, Quest->GiverName), Left + Width - Padding, Y + 5.0f * S, 12.0f * S, DimColor, 1.0f);
		Y += 28.0f * S;

		if (!Quest->Summary.IsEmpty())
		{
			Y = DrawWrappedLabel(Quest->Summary, Left + Padding, Y, 13.0f * S, Rgb(205, 189, 166), TextWidth) + 4.0f * S;
		}

		for (int32 StepIndex = 0; StepIndex <= Progress.Step && Quest->Steps.IsValidIndex(StepIndex); ++StepIndex)
		{
			const bool bCurrent = StepIndex == Progress.Step;
			const FVaelQuestStep& Step = Quest->Steps[StepIndex];
			const FText Line = bCurrent ? GetObjectiveLine(Step, Progress) : Step.Objective;

			DrawLabel(bCurrent ? LOCTEXT("QuestStepNow", "›") : LOCTEXT("QuestStepDone", "·"), Left + Padding + 4.0f * S, Y, 14.0f * S, bCurrent ? EmberColor : DimColor);
			DrawLabel(Line, Left + Padding + 20.0f * S, Y, 14.0f * S, bCurrent ? BoneColor : DimColor, 0.0f, TextWidth - 20.0f * S);
			Y += 20.0f * S;
		}

		Y += 16.0f * S;
	}

	// Finished quests, only by name
	TArray<FString> Finished;
	for (const UVaelQuest* Quest : Quests->GetQuests())
	{
		if (Quests->GetProgress(Quest).bDone)
		{
			Finished.Add(Quest->Title.ToString());
		}
	}

	if (!Finished.IsEmpty() && Y < Bottom - 30.0f * S)
	{
		DrawLabel(LOCTEXT("QuestsDone", "ERLEDIGT"), Left + Padding, Y, 12.0f * S, EmberColor);
		DrawWrappedLabel(FText::FromString(FString::Join(Finished, TEXT(" · "))), Left + Padding, Y + 18.0f * S, 13.0f * S, DimColor, TextWidth);
	}
}

void AVaelHUD::DrawHurtEdges()
{
	const AVaelCharacter* Player = Cast<AVaelCharacter>(GetOwningPawn());
	const UVaelHitFeedbackSubsystem* Feedback = GetWorld()->GetSubsystem<UVaelHitFeedbackSubsystem>();
	if (Player == nullptr || Feedback == nullptr)
	{
		return;
	}

	FVector From;
	const float Hurt = Feedback->GetHurtEdge(From);
	const float Share = Player->GetHealth() / FMath::Max(Player->GetMaxHealth(), 1.0f);
	const float Now = static_cast<float>(FPlatformTime::Seconds());
	// low health: a heartbeat at the edges, two beats then a pause
	const float Beat = FMath::Fmod(Now * 1.1f, 1.0f);
	const float Heart = FMath::Max(FMath::Exp(-FMath::Square((Beat - 0.1f) / 0.05f)), 0.7f * FMath::Exp(-FMath::Square((Beat - 0.32f) / 0.05f)));
	const float Low = Share < 0.3f && Share > 0.0f ? (1.0f - Share / 0.3f) * (0.35f + 0.5f * Heart) : 0.0f;
	if (Hurt <= 0.01f && Low <= 0.01f)
	{
		return;
	}

	// the side of the blow: where the striker stands on the screen, seen from the player
	FVector2D Dir = FVector2D::ZeroVector;
	if (!From.IsZero())
	{
		const FVector A = Project(Player->GetActorLocation());
		const FVector B = Project(From);
		if (A.Z > 0.0f && B.Z > 0.0f)
		{
			Dir = FVector2D(B.X - A.X, B.Y - A.Y).GetSafeNormal();
		}
	}

	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const float Depth = H * 0.16f;
	constexpr int32 Bands = 16;
	// left, right, top, bottom
	const FVector2D Normals[4] = { FVector2D(-1.0, 0.0), FVector2D(1.0, 0.0), FVector2D(0.0, -1.0), FVector2D(0.0, 1.0) };
	for (int32 Edge = 0; Edge < 4; ++Edge)
	{
		const float Side = Dir.IsZero() ? 0.75f : 0.25f + 0.95f * FMath::Max(static_cast<float>(FVector2D::DotProduct(Dir, Normals[Edge])), 0.0f);
		const float Alpha = FMath::Min(Hurt * Side * 0.55f + Low * 0.4f, 0.8f);
		if (Alpha <= 0.005f)
		{
			continue;
		}
		const float Reach = Depth * (0.7f + 0.5f * FMath::Min(Hurt * Side + Low, 1.0f));
		for (int32 Band = 0; Band < Bands; ++Band)
		{
			// each band lies over the outer ones, so the edge is darkest at the rim and fades inward
			const float T = (Band + 1) / static_cast<float>(Bands);
			const float Thick = Reach * T;
			const FLinearColor Color(0.42f, 0.015f, 0.01f, Alpha / Bands * 1.6f);
			switch (Edge)
			{
			case 0: DrawBox(0.0f, 0.0f, Thick, H, Color); break;
			case 1: DrawBox(W - Thick, 0.0f, Thick, H, Color); break;
			case 2: DrawBox(0.0f, 0.0f, W, Thick * 0.7f, Color); break;
			default: DrawBox(0.0f, H - Thick * 0.7f, W, Thick * 0.7f, Color); break;
			}
		}
	}
}

void AVaelHUD::DrawWeather()
{
	const APawn* FirstPawn = GetOwningPawn();
	const AVaelRegion* Region = FirstPawn != nullptr ? AVaelRegion::GetRegionAt(GetWorld(), FirstPawn->GetActorLocation()) : nullptr;
	if (Region == nullptr)
	{
		return;
	}

	const EVaelWeather Weather = Region->GetWeather();
	const double Now = FPlatformTime::Seconds();

	// Placeholder until there are particles: a drought bleaches the land in a warm glare
	if (Weather == EVaelWeather::Drought)
	{
		DrawBox(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, Rgb(255, 170, 80, 28));
	}

	// A darker sky under the rain; the rain itself falls in the world (AVaelWeatherRain)
	if (Weather == EVaelWeather::Rain || Weather == EVaelWeather::Storm || AVaelLocalWeather::IsRainingAt(GetWorld(), FirstPawn->GetActorLocation()))
	{
		const bool bStorm = Weather == EVaelWeather::Storm;
		DrawBox(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, bStorm ? Rgb(10, 14, 24, 60) : Rgb(20, 26, 34, 35));
	}

	// Snow pales the picture, a blizzard turns it white
	if (Weather == EVaelWeather::Snow)
	{
		DrawBox(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, Rgb(210, 222, 240, 22));
	}
	else if (Weather == EVaelWeather::Blizzard)
	{
		DrawBox(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, Rgb(226, 236, 248, 60));
	}

	// Frost creeps in from the edges as the first player gets cold
	if (const AVaelCharacter* ColdPlayer = Cast<AVaelCharacter>(FirstPawn))
	{
		const float Frost = FMath::Clamp((ColdPlayer->GetCold() - 30.0f) / 70.0f, 0.0f, 1.0f);
		if (Frost > 0.0f)
		{
			// Soft from the edge inwards: thin layers, each a little fainter and further in
			const float Depth = FMath::Min(Canvas->ClipX, Canvas->ClipY) * (0.06f + 0.12f * Frost);
			constexpr int32 FrostLayers = 10;
			for (int32 Layer = 0; Layer < FrostLayers; ++Layer)
			{
				const float Inner = Depth * Layer / FrostLayers;
				const float Band = Depth / FrostLayers;
				const float Share = 1.0f - static_cast<float>(Layer) / FrostLayers;
				const FLinearColor Ice = Rgb(222, 238, 255, static_cast<uint8>((14.0f + 26.0f * Frost) * Share));
				DrawBox(Inner, Inner, Canvas->ClipX - 2.0f * Inner, Band, Ice);
				DrawBox(Inner, Canvas->ClipY - Inner - Band, Canvas->ClipX - 2.0f * Inner, Band, Ice);
				DrawBox(Inner, Inner + Band, Band, Canvas->ClipY - 2.0f * (Inner + Band), Ice);
				DrawBox(Canvas->ClipX - Inner - Band, Inner + Band, Band, Canvas->ClipY - 2.0f * (Inner + Band), Ice);
			}
		}
	}

	// A flash across the screen when lightning strikes
	const float SinceLightning = static_cast<float>(Now - Region->GetLastLightningTime());
	if (SinceLightning >= 0.0f && SinceLightning < 0.3f)
	{
		DrawBox(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, FLinearColor(0.85f, 0.9f, 1.0f, 0.35f * (1.0f - SinceLightning / 0.3f)));
	}
}


void AVaelHUD::DrawCombatTexts()
{
	UVaelCombatTextSubsystem* CombatTexts = GetWorld()->GetSubsystem<UVaelCombatTextSubsystem>();
	if (CombatTexts == nullptr)
	{
		return;
	}

	const UVaelUISettings* Settings = UVaelUISettings::Get();
	const double Now = GetWorld()->GetTimeSeconds();
	const float Duration = FMath::Max(Settings->CombatTextDuration, 0.01f);

	for (const FVaelCombatText& CombatText : CombatTexts->GetActiveTexts())
	{
		const FVector ScreenPosition = Canvas->Project(CombatText.Location);
		if (ScreenPosition.Z <= 0.0f)
		{
			continue;
		}

		// Rises steadily, stays solid for the first half and fades in the second
		const float Age = FMath::Clamp(static_cast<float>(Now - CombatText.StartTime) / Duration, 0.0f, 1.0f);
		const float Alpha = Age < 0.5f ? 1.0f : 1.0f - (Age - 0.5f) * 2.0f;
		const float Size = CombatText.Size * UiScale;

		DrawLabel(CombatText.Text, ScreenPosition.X, ScreenPosition.Y - Settings->CombatTextRise * UiScale * Age - Size * 0.5f, Size, WithAlpha(CombatText.Color, Alpha), 0.5f);
	}
}

void AVaelHUD::DrawFormulaNames(const TArray<const AVaelPlayerController*>& PlayerControllers)
{
	const UVaelUISettings* UISettings = UVaelUISettings::Get();
	const UVaelGrimoireSubsystem* Grimoire = GetGrimoire();
	if (UISettings->FormulaNameSize <= 0.0f || Grimoire == nullptr)
	{
		return;
	}

	const float S = UiScale;

	for (const AVaelPlayerController* PlayerController : PlayerControllers)
	{
		const AVaelCharacter* Player = PlayerController->GetPawn<AVaelCharacter>();
		if (Player == nullptr || Player->IsDowned() || PlayerController->IsGrimoireOpen())
		{
			continue;
		}

		const TArray<EVaelElement>& Queue = Player->GetElementComponent()->GetQueue();
		if (Queue.IsEmpty())
		{
			continue;
		}

		const FVector Screen = Project(Player->GetActorLocation() + FVector(0.0f, 0.0f, UISettings->FormulaNameHeight), false);
		if (Screen.Z <= 0.0f)
		{
			continue;
		}

		// A known formula shows its name, bright in the color of its element; anything else stays small and pale
		const UVaelFormula* Formula = Grimoire->FindFormula(Queue);
		const float NameSize = UISettings->FormulaNameSize * S;

		if (Formula != nullptr && Grimoire->IsFormulaKnown(Formula))
		{
			const FLinearColor ElementColor = UVaelMagicSettings::Get()->GetElementColor(Formula->DamageElement);
			DrawLabel(Formula->DisplayName, Screen.X, Screen.Y - NameSize, NameSize, FMath::Lerp(ElementColor, FLinearColor::White, 0.35f), 0.5f);
		}
		else
		{
			const FText Unknown = Formula != nullptr && Formula->Source == EVaelFormulaSource::Free ? LOCTEXT("FormulaNameUnknown", "Unbekannt") : LOCTEXT("FormulaNameSealed", "Versiegelt");
			DrawLabel(Unknown, Screen.X, Screen.Y - NameSize * 0.7f, NameSize * 0.7f, Rgb(158, 143, 125), 0.5f);
		}
	}
}

void AVaelHUD::DrawInteractPrompts(const TArray<const AVaelPlayerController*>& PlayerControllers)
{
	const float S = UiScale;

	for (const AVaelPlayerController* PlayerController : PlayerControllers)
	{
		// On the gamepad the earth button interacts, but not in a fight
		const EVaelInputGlyphs Glyphs = PlayerController->GetInputGlyphs();
		const AActor* Target = Glyphs == EVaelInputGlyphs::Keyboard ? UVaelInteractionSubsystem::FindNearest(PlayerController->GetPawn<AVaelCharacter>()) : PlayerController->GetPadInteractTarget();
		const IVaelInteractable* Interactable = Cast<IVaelInteractable>(Target);
		if (Interactable == nullptr)
		{
			continue;
		}

		const FVector Screen = Project(Target->GetActorLocation() + FVector(0.0f, 0.0f, 120.0f), false);
		if (Screen.Z <= 0.0f)
		{
			continue;
		}

		// The button in the symbols of the player's device: E, or the earth button drawn as on the pad
		const bool bKeyboard = Glyphs == EVaelInputGlyphs::Keyboard;
		const FText Prompt = bKeyboard ? FText::Format(LOCTEXT("InteractPrompt", "E · {0}"), Interactable->GetInteractPrompt()) : Interactable->GetInteractPrompt();
		const float SymbolWidth = bKeyboard ? 0.0f : 24.0f * S;
		const float Width = MeasureLabel(Prompt, 14.0f * S) + 20.0f * S + SymbolWidth;
		const float Left = Screen.X - Width * 0.5f;

		DrawBox(Left, Screen.Y - 12.0f * S, Width, 26.0f * S, Rgb(23, 17, 15, 220));
		DrawFrame(Left, Screen.Y - 12.0f * S, Width, 26.0f * S, RimColor);
		if (!bKeyboard)
		{
			DrawButtonSymbol(Glyphs, EVaelElement::Earth, FVector2D(Left + 18.0f * S, Screen.Y + 1.0f * S), 8.5f * S, BoneColor);
		}
		DrawLabel(Prompt, Left + 10.0f * S + SymbolWidth, Screen.Y - 7.0f * S, 14.0f * S, BoneColor, 0.0f);
	}
}

void AVaelHUD::DrawMenuTabs(const AVaelPlayerController* PlayerController, float Right, float Y)
{
	const float S = UiScale;
	const EVaelInputGlyphs Glyphs = PlayerController->GetInputGlyphs();
	const EVaelMenuPage OpenPage = PlayerController->GetMenuPage();

	const FText Switch = Glyphs == EVaelInputGlyphs::Keyboard ? LOCTEXT("TabsKeyboard", "Q / E")
		: Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("TabsPlayStation", "L1 / R1")
		: LOCTEXT("TabsXbox", "LB / RB");

	// Right aligned, last page first: the pages, then the switch buttons; the open page is lit
	const AVaelCharacter* TabPlayer = PlayerController->GetPawn<AVaelCharacter>();
	const bool bFloromant = TabPlayer != nullptr && TabPlayer->IsFloromant();
	const bool bEngineer = TabPlayer != nullptr && TabPlayer->IsEngineer();
	TArray<TPair<EVaelMenuPage, FText>> Pages =
	{
		{ EVaelMenuPage::Hero, LOCTEXT("TabHero", "GESTALT") },
		{ EVaelMenuPage::Quests, LOCTEXT("TabQuests", "AUFTRÄGE") },
		{ EVaelMenuPage::Compendium, LOCTEXT("TabCompendium", "KOMPENDIUM") },
		{ EVaelMenuPage::Inventory, LOCTEXT("TabInventory", "INVENTAR") },
		bFloromant ? TPair<EVaelMenuPage, FText>(EVaelMenuPage::Keimgeflecht, LOCTEXT("TabKeim", "KEIMGEFLECHT"))
			: bEngineer ? TPair<EVaelMenuPage, FText>(EVaelMenuPage::Werkrolle, LOCTEXT("TabWerkrolle", "WERKROLLE"))
			: TPair<EVaelMenuPage, FText>(EVaelMenuPage::Formulas, LOCTEXT("TabFormulas", "FORMELN")),
	};
	if (bFloromant)
	{
		Pages.Insert(TPair<EVaelMenuPage, FText>(EVaelMenuPage::Adernbaum, LOCTEXT("TabAst", "ADERNBAUM")), 4);
	}

	float X = Right;
	for (const TPair<EVaelMenuPage, FText>& Page : Pages)
	{
		DrawLabel(Page.Value, X, Y, 13.0f * S, Page.Key == OpenPage ? EmberColor : DimColor, 1.0f);
		X -= MeasureLabel(Page.Value, 13.0f * S) + 18.0f * S;
	}

	DrawLabel(Switch, X, Y, 13.0f * S, bEngineer ? Rgb(214, 164, 82) : Rgb(201, 180, 138), 1.0f);
}

void AVaelHUD::DrawSeedLegend(const AVaelPlayerController* PlayerController, const AVaelCharacter* Player, float CenterX, float Y, float InnerWidth)
{
	// Fallback while WBP_SpielerHUD is missing: the seed belt and the plants standing
	const float S = UiScale;
	const UVaelFloromantComponent* Floromant = Player->GetFloromant();
	const int32 NumSeeds = Floromant->GetBeltSize();
	const float Spacing = 70.0f * S;
	for (int32 Index = 0; Index < NumSeeds; ++Index)
	{
		const FVector2D Center(CenterX + (Index - (NumSeeds - 1) * 0.5f) * Spacing, Y + 40.0f * S);
		const bool bPicked = Index == Floromant->GetBeltSelection();
		DrawDisc(Center, 9.0f * S, Floromant->GetBeltColor(Index) * (bPicked ? 1.0f : 0.45f));
		DrawLabel(Floromant->GetBeltName(Index), Center.X, Center.Y + 13.0f * S, 11.0f * S, bPicked ? BoneColor : DimColor, 0.5f);
	}

	DrawLabel(FText::Format(LOCTEXT("PlantCount", "Pflanzen {0} / {1}"), Floromant->GetNumPlants(), UVaelFloromantSettings::Get()->MaxPlants),
		CenterX, Y + 90.0f * S, 13.0f * S, Rgb(150, 214, 140), 0.5f, InnerWidth);
}

void AVaelHUD::DrawHeroPage(const AVaelPlayerController* PlayerController)
{
	const EVaelInputGlyphs Glyphs = PlayerController->GetInputGlyphs();
	const float S = UiScale;

	DrawBox(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, Rgb(9, 6, 7, 168));

	const float RowHeight = 58.0f * S;
	const int32 NumRows = UVaelHeroSubsystem::NumListedChoices;
	const float Width = FMath::Min(GrimoireWidth * S, Canvas->ClipX - 32.0f * S);
	const float Height = 150.0f * S + (NumRows + UVaelHeroSubsystem::NumFigureRows) * RowHeight + 70.0f * S;
	const float Left = (Canvas->ClipX - Width) * 0.5f;
	const float Top = FMath::Max(16.0f * S, (Canvas->ClipY - Height) * 0.5f);
	const float Padding = 28.0f * S;

	DrawWindow(EVaelWindow::Class, Left, Top, Width, Height, PlayerController);
	DrawFrame(Left, Top, Width, Height, RimColor);
	DrawFrame(Left - 5.0f * S, Top - 5.0f * S, Width + 10.0f * S, Height + 10.0f * S, Rgb(42, 31, 25));

	DrawLabel(FText::Format(LOCTEXT("HeroEyebrow", "KLASSE UND K\u00D6RPER \u00B7 SPIELER {0}"), PlayerController->GetPlayerSlot() + 1), Left + Padding, Top + 22.0f * S, 12.0f * S, EmberColor);
	DrawLabel(LOCTEXT("HeroTitle", "Gestalt"), Left + Padding, Top + 40.0f * S, 36.0f * S, BoneColor);
	DrawMenuTabs(PlayerController, Left + Width - Padding, Top + 22.0f * S);

	const FText Confirm = Glyphs == EVaelInputGlyphs::Keyboard ? LOCTEXT("HeroConfirmKeyboard", "Enter")
		: Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("HeroConfirmPlayStation", "Kreuz") : LOCTEXT("HeroConfirmXbox", "A");
	DrawLabel(FText::Format(LOCTEXT("HeroNote", "Zeile w\u00E4hlen, {0} \u00FCbernimmt sofort. Gilt f\u00FCr diesen Spielplatz, bis jemand anderes gew\u00E4hlt wird."), Confirm),
		Left + Padding, Top + 88.0f * S, 13.0f * S, DimColor, 0.0f, Width - 2.0f * Padding);

	const AVaelCharacter* Player = PlayerController->GetPawn<AVaelCharacter>();
	const FText Descriptions[] =
	{
		LOCTEXT("HeroMage", "Geist \u00B7 w\u00E4hlt Elemente und wirkt Formeln"),
		LOCTEXT("HeroMage", "Geist \u00B7 w\u00E4hlt Elemente und wirkt Formeln"),
		LOCTEXT("HeroFloromant", "Wuchs \u00B7 wirft Samen, die zu Pflanzen wachsen: Glutdistel, Wurzelwand, Tr\u00E4nenkelch"),
		LOCTEXT("HeroFloromant", "Wuchs \u00B7 wirft Samen, die zu Pflanzen wachsen: Glutdistel, Wurzelwand, Tr\u00E4nenkelch"),
		LOCTEXT("HeroEngineer", "Geschick \u00B7 baut alles selbst: Schleuder, Bogen, Ladungen, Fallen, Minen, R\u00FCstung"),
		LOCTEXT("HeroEngineer", "Geschick \u00B7 baut alles selbst: Schleuder, Bogen, Ladungen, Fallen, Minen, R\u00FCstung"),
	};

	for (int32 Row = 0; Row < NumRows; ++Row)
	{
		const FVaelHeroChoice Choice = UVaelHeroSubsystem::GetListedChoice(Row);
		const float RowTop = Top + 130.0f * S + Row * RowHeight;
		const bool bSelected = Row == PlayerController->GetHeroSelection();
		const bool bPlayed = Player != nullptr && Player->GetHeroClass() == Choice.Class && Player->GetBaseLook() == (Choice.bFemale ? 1 : 0);
		const FLinearColor ClassColor = Choice.Class == EVaelHeroClass::Floromant ? SaftColor : Choice.Class == EVaelHeroClass::Engineer ? Rgb(196, 138, 58) : Rgb(42, 95, 184);

		DrawBox(Left + Padding, RowTop, Width - 2.0f * Padding, RowHeight - 6.0f * S, bSelected ? Rgb(52, 38, 30) : Rgb(29, 22, 19));
		DrawBox(Left + Padding, RowTop, 4.0f * S, RowHeight - 6.0f * S, ClassColor);
		if (bSelected)
		{
			DrawFrame(Left + Padding, RowTop, Width - 2.0f * Padding, RowHeight - 6.0f * S, EmberColor);
		}

		DrawLabel(UVaelHeroSubsystem::GetChoiceName(Choice), Left + Padding + 16.0f * S, RowTop + 7.0f * S, 20.0f * S, bSelected ? BoneColor : DimColor);
		DrawLabel(Descriptions[Row], Left + Padding + 16.0f * S, RowTop + 31.0f * S, 12.0f * S, DimColor, 0.0f, Width - 2.0f * Padding - 140.0f * S);
		if (bPlayed)
		{
			DrawLabel(LOCTEXT("HeroPlayed", "gespielt"), Left + Width - Padding - 12.0f * S, RowTop + 10.0f * S, 13.0f * S, Rgb(150, 214, 140), 1.0f);
		}
	}

	// The figure (like the creation in Diablo): height and build within the range of the class, left and right turn them
	if (Player != nullptr)
	{
		const float FigureTop = Top + 150.0f * S + NumRows * RowHeight + 8.0f * S;
		const EVaelHeroClass Class = Player->GetHeroClass();
		const float Values[] = { Player->GetFigureHeight(), Player->GetFigureBuild() };
		const FText Labels[] = { LOCTEXT("FigureHeight", "Gr\u00F6\u00DFe"), LOCTEXT("FigureBuild", "Statur") };
		const FText Words[] = {
			FText::Format(LOCTEXT("HeightWord", "{0} %"), FText::AsNumber(FMath::RoundToInt(Values[0] * 5.0f))),
			UVaelHeroSubsystem::GetBuildWord(Class, Values[1]) };
		for (int32 Row = 0; Row < UVaelHeroSubsystem::NumFigureRows; ++Row)
		{
			const float RowTop = FigureTop + Row * RowHeight;
			const bool bSelected = PlayerController->GetHeroSelection() == NumRows + Row;
			DrawBox(Left + Padding, RowTop, Width - 2.0f * Padding, RowHeight - 6.0f * S, bSelected ? Rgb(52, 38, 30) : Rgb(29, 22, 19));
			if (bSelected)
			{
				DrawFrame(Left + Padding, RowTop, Width - 2.0f * Padding, RowHeight - 6.0f * S, EmberColor);
			}
			DrawLabel(Labels[Row], Left + Padding + 16.0f * S, RowTop + 15.0f * S, 18.0f * S, bSelected ? BoneColor : DimColor);
			const float BarLeft = Left + Padding + 140.0f * S;
			const float BarWidth = Width - 2.0f * Padding - 340.0f * S;
			const float BarY = RowTop + RowHeight * 0.5f - 3.0f * S;
			DrawBox(BarLeft, BarY, BarWidth, 4.0f * S, Rgb(60, 48, 40));
			for (int32 Tick = 0; Tick <= 8; ++Tick)
			{
				DrawBox(BarLeft + BarWidth * Tick / 8.0f - 1.0f, BarY - 3.0f * S, 2.0f, 10.0f * S, Rgb(90, 74, 60));
			}
			const float Knob = BarLeft + BarWidth * (Values[Row] + 1.0f) * 0.5f;
			DrawDisc(FVector2D(Knob, BarY + 2.0f * S), 8.0f * S, bSelected ? EmberColor : BoneColor);
			DrawLabel(Words[Row], Left + Width - Padding - 16.0f * S, RowTop + 15.0f * S, 16.0f * S, bSelected ? BoneColor : DimColor, 1.0f);
		}
		DrawLabel(LOCTEXT("FigureNote", "Links und rechts formen die Gestalt, in der Spanne der Klasse: der Magier hager, die Floromantin zierlich, der Ingenieur st\u00E4mmig."),
			Left + Padding, FigureTop + UVaelHeroSubsystem::NumFigureRows * RowHeight + 4.0f * S, 12.0f * S, DimColor, 0.0f, Width - 2.0f * Padding);
	}
}

void AVaelHUD::DrawInventory(const AVaelPlayerController* PlayerController)
{
	const AVaelCharacter* Player = PlayerController->GetPawn<AVaelCharacter>();
	const UVaelInventory* Inventory = Player->GetInventory();
	const EVaelInputGlyphs Glyphs = PlayerController->GetInputGlyphs();
	const int32 BackpackSize = UVaelItemSettings::Get()->BackpackSize;
	const int32 NumEquip = static_cast<int32>(EVaelEquipSlot::Count);
	const int32 Selection = PlayerController->GetInventorySelection();

	DrawBox(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, Rgb(9, 6, 7, 190));

	// The open grimoire, a picture of 16:9 (Tools/HUD/vael_hud_gemalt.py, inventory_mage); places on it are given in its scene units
	const float PictureWidth = FMath::Min(Canvas->ClipX, Canvas->ClipY * BookAspect);
	const float Unit = PictureWidth / BookSceneWidth;
	const FVector2D Middle(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
	const auto At = [Middle, Unit](float X, float Z) { return FVector2D(Middle.X + X * Unit, Middle.Y - Z * Unit); };
	const FVector2D PictureSize(PictureWidth, PictureWidth / BookAspect);

	const bool bToolbox = Player->IsEngineer() && ToolboxPicture != nullptr;
	// The mage's own grimoire (Boris 18.11., painted by Tripo, Tools/HUD/vael_tripo_magier.py): its places are given in pixels of
	// the 1344x768 picture, Px turns them into the screen
	const bool bMageBook = !bToolbox && !Player->IsFloromant() && MageInventoryPicture != nullptr;
	const auto Px = [&At](float X, float Y) { return At((X - 672.0f) / MagePixelsPerUnit, (384.0f - Y) / MagePixelsPerUnit); };
	const float PxUnit = 1.0f / MagePixelsPerUnit;
	const FLinearColor Pick = bMageBook ? MageGlowColor : EmberColor;
	if (UTexture2D* Picture = bToolbox ? ToolboxPicture.Get() : bMageBook ? MageInventoryPicture.Get() : BookPicture.Get())
	{
		Canvas->K2_DrawTexture(Picture, Middle - PictureSize * 0.5f, PictureSize, FVector2D::ZeroVector, FVector2D::UnitVector, FLinearColor::White, BLEND_Translucent);
	}

	// Text sizes follow the book
	const float T = Unit / 540.0f;
	const FLinearColor Ink = Rgb(22, 13, 8);
	const FLinearColor FadedInk = Rgb(48, 31, 19);
	const FLinearColor EmptyIcon(0.1f, 0.075f, 0.055f, 0.42f);

	const auto DrawItemIcon = [this, Unit](EVaelItemSlot Slot, const FVector2D& Center, float Size, const FLinearColor& Color)
	{
		const int32 Index = static_cast<int32>(Slot);
		if (ItemIcons.IsValidIndex(Index) && ItemIcons[Index] != nullptr)
		{
			const FVector2D Extent(Size * Unit);
			Canvas->K2_DrawTexture(ItemIcons[Index], Center - Extent * 0.5f, Extent, FVector2D::ZeroVector, FVector2D::UnitVector, Color, BLEND_Translucent);
		}
	};

	// Left page: what is worn, around the figure; the empty places show what belongs there. The engineer's lid is his own
	// (Boris 17.11.): the Glutzeichnung of his armour with the tiles of its places
	if (bToolbox)
	{
		DrawToolboxLid(PlayerController, At, Unit, T);
	}
	const FVector2D LeftHead = At(BookFigureX, BookHeadingZ);
	if (!bToolbox)
	{
	const FText PlayerLine = FText::Format(LOCTEXT("InventoryPlayer", "Spieler {0} · {1} Gildenmünzen"), PlayerController->GetPlayerSlot() + 1, Inventory->GetCoins());
	if (bMageBook)
	{
		// no room on the painted page: under the book
		const FVector2D Note = Px(236.0f, 694.0f);
		DrawLabel(PlayerLine, Note.X, Note.Y, 17.0f * T, DimColor, 0.0f);
	}
	else
	{
	DrawTitle(LOCTEXT("InventoryTitle", "Ausrüstung"), LeftHead.X, LeftHead.Y, 40.0f * T, Ink, 0.5f);
	const FVector2D LeftNote = At(BookFigureX, BookHeadingZ - 0.2f);
	DrawLabel(PlayerLine, LeftNote.X, LeftNote.Y - 9.0f * T, 18.0f * T, FadedInk, 0.5f);
	}

	for (int32 Index = 0; Index < NumEquip; ++Index)
	{
		const EVaelEquipSlot EquipSlot = static_cast<EVaelEquipSlot>(Index);
		const FVaelItem& Item = Inventory->GetEquipped(EquipSlot);
		const FVector2D& Place = BookEquipPlaces[Index];
		const FVector2D Center = bMageBook ? Px(MageEquipPlaces[Index].X, MageEquipPlaces[Index].Y) : At(BookFigureX + Place.X, BookFigureZ + Place.Y);
		// the rings of the painted grimoire: the sign fills the opening, the selection lies round the ring
		const float RingRadius = MageEquipPlaces[Index].Z;

		const EVaelItemSlot Kind = EquipSlot == EVaelEquipSlot::Ring1 || EquipSlot == EVaelEquipSlot::Ring2 ? EVaelItemSlot::Ring : static_cast<EVaelItemSlot>(Index);
		DrawItemIcon(Kind, Center, bMageBook ? RingRadius * 1.45f * PxUnit : 0.16f, Item.IsValid() ? VaelItems::GetRarityColor(Item.Rarity) : FLinearColor(0.42f, 0.36f, 0.3f, 0.5f));
		if (Index == Selection)
		{
			DrawRing(Center, bMageBook ? (RingRadius + 5.0f) * PxUnit * Unit : 0.125f * Unit, Pick, 3.0f * T);
			if (bMageBook)
			{
				DrawRing(Center, (RingRadius + 8.0f) * PxUnit * Unit, WithAlpha(Pick, 0.35f), 4.0f * T);
			}
		}
	}
	}

	// Right page, lower half: the backpack, or the bag of materials
	const float RightX = -BookFigureX;
	const FVector2D RightHead = At(RightX, BookHeadingZ);
	const bool bBag = PlayerController->IsMaterialBagShown();
	const FText Close = Glyphs == EVaelInputGlyphs::Keyboard ? LOCTEXT("InvCloseKeyboard", "I / Esc") : Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("InvClosePlayStation", "Kreis") : LOCTEXT("InvCloseXbox", "B");
	const FText BagKey = Glyphs == EVaelInputGlyphs::Keyboard ? LOCTEXT("BagKeyboard", "B") : Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("BagPlayStation", "Viereck") : LOCTEXT("BagXbox", "X");
	const FVector2D Hint = bMageBook ? Px(1132.0f, 694.0f) : At(RightX, -0.815f);
	const float HintAlign = bMageBook ? 1.0f : 0.5f;
	const FLinearColor HintColor = bMageBook ? DimColor : FadedInk;
	// fields of the backpack and the bag: the painted 7x5 of the grimoire, or the grid of the old book
	const auto GridCenter = [&](int32 Column, int32 Row)
	{
		return bMageBook ? Px(882.0f + (Column - 3) * 43.0f, 431.0f + Row * 38.5f)
			: At(RightX + (Column - (BookBackpackColumns - 1) * 0.5f) * BookBackpackStep, BookBackpackTop - Row * BookBackpackStep);
	};
	const float GridScale = bMageBook ? 38.5f * PxUnit / BookBackpackStep : 1.0f;
	// what is selected, on the parchment of the right page (the grimoire's is a smaller sheet, its text a bit smaller)
	const FVector2D DetailAt = bMageBook ? Px(738.0f, 224.0f) : At(RightX - 0.56f, 0.5f);
	const float DetailWidth = (bMageBook ? 294.0f * PxUnit : 1.12f) * Unit;
	const float DetailT = bMageBook ? T * 0.74f : T;

	// The container of the class (Boris 2026-11-07): the mage keeps his things in the pockets of his grimoire, the Floromant
	// in the glasses of her herbarium; the page takes a green glass tint for her and the fields become jars
	const bool bHerbarium = Player->IsFloromant();
	if (bHerbarium)
	{
		DrawBox(Middle.X - PictureSize.X * 0.5f, Middle.Y - PictureSize.Y * 0.5f, PictureSize.X, PictureSize.Y, FLinearColor(0.05f, 0.22f, 0.16f, 0.22f));
	}

	// Tabs of the right page: backpack of gear, potions, crystals, ingredients, seeds (the bag button turns them); the engineer's
	// toolbox holds his armour in place of the backpack
	const int32 Tab = PlayerController->GetBagTab();
	{
		const FText TabNames[] = { bToolbox ? LOCTEXT("TabArmor", "Rüstung") : LOCTEXT("TabGear", "Ausrüstung"), LOCTEXT("TabPotions", "Tränke"), LOCTEXT("TabCrystals", "Kristalle"),
			LOCTEXT("TabIngredients", "Zutaten"), LOCTEXT("TabSeeds", "Saat") };
		const int32 NumTabs = UE_ARRAY_COUNT(TabNames);
		const float TabStep = 0.25f;
		for (int32 Index = 0; Index < NumTabs && bMageBook; ++Index)
		{
			// the painted tabs of the grimoire: the open one glows
			const FVector2D TabAt = Px(761.0f + Index * 63.0f, 172.0f);
			const bool bOn = Index == Tab;
			const float TabW = 54.0f * PxUnit * Unit;
			const float TabH = 60.0f * PxUnit * Unit;
			if (bOn)
			{
				DrawBox(TabAt.X - TabW * 0.5f, TabAt.Y - TabH * 0.5f, TabW, TabH, WithAlpha(MageGlowColor, 0.16f));
				DrawFrame(TabAt.X - TabW * 0.5f - 2.0f * T, TabAt.Y - TabH * 0.5f - 2.0f * T, TabW + 4.0f * T, TabH + 4.0f * T, MageGlowColor, 2.0f * T);
				DrawFrame(TabAt.X - TabW * 0.5f - 6.0f * T, TabAt.Y - TabH * 0.5f - 6.0f * T, TabW + 12.0f * T, TabH + 12.0f * T, WithAlpha(MageGlowColor, 0.3f), 3.0f * T);
			}
			DrawLabel(TabNames[Index], TabAt.X, TabAt.Y - 8.0f * T, 14.0f * T, bOn ? FLinearColor::White : BoneColor * FLinearColor(1, 1, 1, 0.75f), 0.5f, TabW * 0.92f);
		}
		for (int32 Index = 0; Index < NumTabs && !bMageBook; ++Index)
		{
			const FVector2D TabAt = At(RightX + (Index - (NumTabs - 1) * 0.5f) * TabStep, BookHeadingZ - 0.26f);
			const bool bOn = Index == Tab;
			const float TabW = TabStep * Unit * 0.94f;
			const float TabH = 26.0f * T;
			DrawBox(TabAt.X - TabW * 0.5f, TabAt.Y - TabH * 0.5f, TabW, TabH, bOn ? (bHerbarium ? FLinearColor(0.12f, 0.3f, 0.2f, 0.75f) : bToolbox ? FLinearColor(0.3f, 0.06f, 0.03f, 0.8f) : FLinearColor(0.34f, 0.16f, 0.08f, 0.7f)) : FLinearColor(0.1f, 0.07f, 0.05f, 0.25f));
			DrawFrame(TabAt.X - TabW * 0.5f, TabAt.Y - TabH * 0.5f, TabW, TabH, bOn ? EmberColor : FLinearColor(0.3f, 0.22f, 0.14f, 0.6f), bOn ? 2.0f * T : 1.0f);
			DrawLabel(TabNames[Index], TabAt.X, TabAt.Y - 10.0f * T, 16.0f * T, bOn ? BoneColor : FadedInk, 0.5f);
		}
	}

	// The belt: four places for potions, on the left page under the figure
	if (!bToolbox)
	{
		const UVaelMaterialBag* BeltBag = Player->GetMaterialBag();
		const FVector2D BeltHead = At(BookFigureX, -0.6f);
		if (!bMageBook)
		DrawLabel(bHerbarium ? LOCTEXT("BeltTitleFlo", "Gläser am Gürtel") : bToolbox ? LOCTEXT("BeltTitleEngineer", "Werkzeuggürtel") : LOCTEXT("BeltTitleMage", "Gürteltaschen"), BeltHead.X, BeltHead.Y - 10.0f * T, 18.0f * T, FadedInk, 0.5f);
		for (int32 Place = 0; Place < UVaelMaterialBag::BeltSize; ++Place)
		{
			// the grimoire's four painted squares under the figure, the boots' ring between them
			static const float MageBeltX[] = { 357.5f, 419.5f, 517.0f, 579.5f };
			const FVector2D Center = bMageBook ? Px(MageBeltX[FMath::Min(Place, 3)], 575.0f) : At(BookFigureX + (Place - 1.5f) * 0.17f, -0.7f);
			const UVaelMaterial* Potion = BeltBag->GetBelt().IsValidIndex(Place) ? BeltBag->GetBelt()[Place].Get() : nullptr;
			const float Half = bMageBook ? 21.0f * PxUnit * Unit : 0.06f * Unit;
			if (Potion != nullptr)
			{
				FVaelMaterialStack BeltStack;
				BeltStack.Material = Potion;
				BeltStack.Count = BeltBag->GetCount(Potion);
				if (bHerbarium)
				{
					DrawBagJar(BeltStack, Center, Half, T);
				}
				else
				{
					DrawBagField(BeltStack, Center, Half, T, 0.0f);
				}
			}
			else if (!bMageBook)
			{
				DrawBox(Center.X - Half, Center.Y - Half, Half * 2.0f, Half * 2.0f, FLinearColor(0.1f, 0.07f, 0.05f, 0.35f));
			}
			if (!bMageBook || Place == BeltBag->GetActiveBelt())
			{
				DrawFrame(Center.X - Half, Center.Y - Half, Half * 2.0f, Half * 2.0f, Place == BeltBag->GetActiveBelt() ? Pick : FLinearColor(0.3f, 0.22f, 0.14f, 0.7f),
					Place == BeltBag->GetActiveBelt() ? 3.0f * T : 1.0f);
			}
		}
	}

	if (bToolbox && !bBag)
	{
		DrawTitle(LOCTEXT("ArmorTitle", "Rüstung"), RightHead.X, RightHead.Y, 40.0f * T, Ink, 0.5f);
		DrawToolboxArmor(PlayerController, At, Unit, T);
		const FText Confirm = Glyphs == EVaelInputGlyphs::Keyboard ? LOCTEXT("ConfirmKeyboard", "Enter") : Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("ConfirmPlayStation", "Kreuz") : LOCTEXT("ConfirmXbox", "A");
		const FText Action = Selection < AVaelPlayerController::NumToolboxTiles ? LOCTEXT("ActionTakeOff", "ablegen") : LOCTEXT("ActionPutOn", "anlegen");
		DrawLabel(FText::Format(LOCTEXT("ArmorFooter", "{0}: {1} · {2}: nächster Reiter · {3}: schließen"), Confirm, Action, BagKey, Close), Hint.X, Hint.Y, 17.0f * T, HintColor, HintAlign);
	}
	else if (bBag)
	{
		const FText BagTitles[] = { FText::GetEmpty(), LOCTEXT("BagTitlePotions", "Tränke"), LOCTEXT("BagTitleCrystals", "Kristalle"), LOCTEXT("BagTitleIngredients", "Zutaten"), LOCTEXT("BagTitleSeeds", "Saat") };
		if (!bMageBook)
		{
			DrawTitle(BagTitles[FMath::Clamp(Tab, 0, 4)], RightHead.X, RightHead.Y, 40.0f * T, Ink, 0.5f);
		}

		// Lower half: the fields of the tab in the grid of the backpack, scrolled so the selected row is in sight
		const TArray<FVaelMaterialStack> Stacks = Player->GetMaterialBag()->GetStacks(Tab);
		const int32 BagSelection = FMath::Clamp(PlayerController->GetBagSelection(), 0, FMath::Max(Stacks.Num() - 1, 0));
		const int32 VisibleRows = FMath::Max(1, BackpackSize / BookBackpackColumns);
		const int32 FirstRow = FMath::Max(0, BagSelection / BookBackpackColumns - (VisibleRows - 1));
		const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 2.4f);

		for (int32 Field = 0; Field < VisibleRows * BookBackpackColumns; ++Field)
		{
			const int32 Column = Field % BookBackpackColumns;
			const int32 Row = Field / BookBackpackColumns;
			const int32 Index = (FirstRow + Row) * BookBackpackColumns + Column;
			if (!Stacks.IsValidIndex(Index))
			{
				break;
			}

			const FVector2D Center = GridCenter(Column, Row);
			if (bHerbarium)
			{
				DrawBagJar(Stacks[Index], Center, 0.075f * Unit, T);
			}
			else
			{
				DrawBagField(Stacks[Index], Center, 0.075f * GridScale * Unit, T * GridScale, Pulse);
			}
			// on the belt: a small buckle in the corner
			if (Player->GetMaterialBag()->GetBelt().Contains(Stacks[Index].Material))
			{
				DrawDisc(Center + FVector2D(-0.055f * Unit, -0.055f * Unit) * GridScale, 5.0f * T * GridScale, Pick);
			}
			if (Index == BagSelection)
			{
				const float Half = 0.08f * GridScale * Unit;
				DrawFrame(Center.X - Half, Center.Y - Half, Half * 2.0f, Half * 2.0f, Pick, 3.0f * T);
			}
		}

		// Upper half: what the selected material is
		if (Stacks.IsEmpty())
		{
			const FText EmptyTexts[] = { FText::GetEmpty(), LOCTEXT("EmptyPotions", "Noch keine Tränke. Am Wurzeltisch der Glutkammer wird gebraut."),
				LOCTEXT("EmptyCrystals", "Noch keine Kristalle."), LOCTEXT("BagEmpty", "Noch leer. Gefallene Kreaturen lassen Teile zurück."),
				LOCTEXT("EmptySeeds", "Noch keine Saat. Albrun erforscht, was im Keimpelz wächst.") };
			DrawWrappedLabel(EmptyTexts[FMath::Clamp(Tab, 0, 4)], DetailAt.X, DetailAt.Y + 30.0f * DetailT, 21.0f * DetailT, FadedInk, DetailWidth);
		}
		else
		{
			DrawMaterialDetails(Stacks[BagSelection], DetailAt.X, DetailAt.Y, DetailWidth, DetailT);
		}

		const FText Confirm = Glyphs == EVaelInputGlyphs::Keyboard ? LOCTEXT("ConfirmKeyboard", "Enter") : Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("ConfirmPlayStation", "Kreuz") : LOCTEXT("ConfirmXbox", "A");
		const bool bUsable = Stacks.IsValidIndex(BagSelection) && Stacks[BagSelection].Material->Use != EVaelMaterialUse::None;
		const FText BeltKey = Glyphs == EVaelInputGlyphs::Keyboard ? LOCTEXT("BeltKeyboard", "T") : Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("BeltPlayStation", "Dreieck") : LOCTEXT("BeltXbox", "Y");
		const FText Footer = Tab == 1 && bUsable ? FText::Format(LOCTEXT("BagFooterPotion", "{0}: benutzen · {1}: an den Gürtel · {2}: nächster Reiter · {3}: schließen"), Confirm, BeltKey, BagKey, Close)
			: bUsable ? FText::Format(LOCTEXT("BagFooterUse", "{0}: benutzen · {1}: nächster Reiter · {2}: schließen"), Confirm, BagKey, Close)
			: FText::Format(LOCTEXT("BagFooter", "{0}: nächster Reiter · {1}: schließen"), BagKey, Close);
		DrawLabel(Footer, Hint.X, Hint.Y, 17.0f * T, HintColor, HintAlign);
	}
	else
	{
		if (!bMageBook)
		{
			DrawTitle(LOCTEXT("BackpackTitle", "Rucksack"), RightHead.X, RightHead.Y, 40.0f * T, Ink, 0.5f);
		}

		for (int32 Index = 0; Index < BackpackSize; ++Index)
		{
			const int32 Column = Index % BookBackpackColumns;
			const int32 Row = Index / BookBackpackColumns;
			const FVector2D Center = GridCenter(Column, Row);
			if (Inventory->GetBackpack().IsValidIndex(Index))
			{
				const FVaelItem& Item = Inventory->GetBackpack()[Index];
				DrawItemIcon(Item.Slot, Center, 0.125f * GridScale, VaelItems::GetRarityColor(Item.Rarity));
			}
			if (NumEquip + Index == Selection)
			{
				const float Half = 0.08f * GridScale * Unit;
				DrawFrame(Center.X - Half, Center.Y - Half, Half * 2.0f, Half * 2.0f, Pick, 3.0f * T);
			}
		}

		// Upper half: the selected item, compared with what it would replace
		const FVaelItem* Selected = nullptr;
		if (Selection < NumEquip)
		{
			Selected = &Inventory->GetEquipped(static_cast<EVaelEquipSlot>(Selection));
		}
		else if (Inventory->GetBackpack().IsValidIndex(Selection - NumEquip))
		{
			Selected = &Inventory->GetBackpack()[Selection - NumEquip];
		}

		if (Selected == nullptr || !Selected->IsValid())
		{
			const FText Empty = Selection < NumEquip
				? FText::Format(LOCTEXT("NothingWorn", "{0}: nichts angelegt"), GetEquipSlotName(static_cast<EVaelEquipSlot>(Selection)))
				: FText::Format(LOCTEXT("InventoryNote", "{0} von {1} Feldern belegt"), Inventory->GetBackpack().Num(), BackpackSize);
			DrawLabel(Empty, DetailAt.X + DetailWidth * 0.5f, DetailAt.Y + 30.0f * DetailT, 21.0f * DetailT, FadedInk, 0.5f, DetailWidth);
		}
		else
		{
			DrawItemDetails(Inventory, *Selected, Selection >= NumEquip, DetailAt.X, DetailAt.Y, DetailWidth, DetailT);
		}

		const FText Confirm = Glyphs == EVaelInputGlyphs::Keyboard ? LOCTEXT("ConfirmKeyboard", "Enter") : Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("ConfirmPlayStation", "Kreuz") : LOCTEXT("ConfirmXbox", "A");
		const FText Action = Selection < NumEquip ? LOCTEXT("ActionUnequip", "ablegen") : LOCTEXT("ActionEquip", "anlegen");
		DrawLabel(FText::Format(LOCTEXT("InventoryFooter", "{0}: {1} · {2}: nächster Reiter · {3}: schließen"), Confirm, Action, BagKey, Close), Hint.X, Hint.Y, 17.0f * T, HintColor, HintAlign);
	}

	DrawMenuTabs(PlayerController, Middle.X + PictureSize.X * 0.47f, 6.0f * UiScale);
}

void AVaelHUD::DrawBagField(const FVaelMaterialStack& Stack, const FVector2D& Center, float Half, float T, float Pulse)
{
	const UVaelMaterial* Material = Stack.Material;
	const FLinearColor RarityColor = VaelItems::GetRarityColor(Material->Rarity);
	const int32 RarityLevel = static_cast<int32>(Material->Rarity);

	// Rarer things shimmer: a soft breathing glow in the rarity color behind the field, stronger for each step of rarity
	if (RarityLevel > 0)
	{
		const float Glow = Half * (1.08f + 0.04f * Pulse);
		DrawBox(Center.X - Glow, Center.Y - Glow, Glow * 2.0f, Glow * 2.0f, WithAlpha(RarityColor, (0.1f + 0.06f * RarityLevel) * (0.6f + 0.4f * Pulse)));
	}
	// The painted frame of its rarity round the field (Boris 17.11., heavy item frames); inside it, the colour of its group
	// glows behind the picture (a background that lifts the thing out, a colour per kind)
	UTexture2D* FramePicture = ItemFrames.IsValidIndex(RarityLevel) ? ItemFrames[RarityLevel].Get() : nullptr;
	const float Inner = FramePicture != nullptr ? Half * 0.86f : Half;
	DrawGroupBackdrop(Center, Inner, VaelItemGroups::GetColor(VaelItemGroups::GetGroup(Material)));

	UTexture2D* Icon = Material->Icon.IsNull() ? nullptr : Material->Icon.LoadSynchronous();
	if (Icon != nullptr)
	{
		const FVector2D Extent(Inner * 1.95f);
		Canvas->K2_DrawTexture(Icon, Center - Extent * 0.5f, Extent, FVector2D::ZeroVector, FVector2D::UnitVector, FLinearColor::White, BLEND_Translucent);
	}
	else
	{
		DrawDisc(Center, Half * 0.42f, Material->Color);
	}

	if (FramePicture != nullptr)
	{
		const FVector2D Extent(Half * 2.15f);
		Canvas->K2_DrawTexture(FramePicture, Center - Extent * 0.5f, Extent, FVector2D::ZeroVector, FVector2D::UnitVector, FLinearColor::White, BLEND_Translucent);
	}
	else
	{
		DrawFrame(Center.X - Half, Center.Y - Half, Half * 2.0f, Half * 2.0f, RarityLevel > 0 ? RarityColor : FLinearColor(0.45f, 0.36f, 0.26f, 0.9f), FMath::Max(1.0f, 2.0f * T));
	}

	DrawWaySign(Material->Way, Center + FVector2D(Inner * 0.66f, -Inner * 0.66f), Half * 0.2f);

	if (Stack.Count > 1)
	{
		DrawLabel(FText::AsNumber(Stack.Count), Center.X + Inner * 0.9f, Center.Y + Inner * 0.4f, 16.0f * T, BoneColor, 1.0f);
	}
}

void AVaelHUD::DrawBagJar(const FVaelMaterialStack& Stack, const FVector2D& Center, float Half, float T)
{
	// A jar of the Floromant's herbarium: round glass, the thing inside, a cork, the rim glinting
	const UVaelMaterial* Material = Stack.Material;
	const FLinearColor RarityColor = VaelItems::GetRarityColor(Material->Rarity);
	const FVector2D Belly = Center + FVector2D(0.0f, Half * 0.12f);
	DrawBox(Center.X - Half * 0.28f, Center.Y - Half * 1.02f, Half * 0.56f, Half * 0.3f, Rgb(122, 84, 52));
	DrawBox(Center.X - Half * 0.36f, Center.Y - Half * 0.78f, Half * 0.72f, Half * 0.18f, FLinearColor(0.75f, 0.9f, 0.85f, 0.35f));
	DrawDisc(Belly, Half * 0.86f, FLinearColor(0.08f, 0.16f, 0.13f, 0.85f));
	UTexture2D* Icon = Material->Icon.IsNull() ? nullptr : Material->Icon.LoadSynchronous();
	if (Icon != nullptr)
	{
		const FVector2D Extent(Half * 1.4f);
		Canvas->K2_DrawTexture(Icon, Belly - Extent * 0.5f, Extent, FVector2D::ZeroVector, FVector2D::UnitVector, FLinearColor::White, BLEND_Translucent);
	}
	else
	{
		DrawDisc(Belly, Half * 0.45f, Material->Color);
	}
	DrawRing(Belly, Half * 0.86f, static_cast<int32>(Material->Rarity) > 0 ? RarityColor : FLinearColor(0.7f, 0.9f, 0.85f, 0.6f), FMath::Max(1.0f, 2.0f * T), false);
	DrawDisc(Belly + FVector2D(-Half * 0.42f, -Half * 0.3f), Half * 0.12f, FLinearColor(1.0f, 1.0f, 1.0f, 0.5f));
	DrawWaySign(Material->Way, Center + FVector2D(Half * 0.66f, -Half * 0.6f), Half * 0.18f);
	if (Stack.Count > 1)
	{
		DrawLabel(FText::AsNumber(Stack.Count), Center.X + Half * 0.95f, Center.Y + Half * 0.4f, 16.0f * T, BoneColor, 1.0f);
	}
}

void AVaelHUD::DrawBelt(const AVaelCharacter* Player)
{
	// The belt in the game, bottom right: four places, the active one lit; the potion button uses it, pressed twice it turns
	const UVaelMaterialBag* Bag = Player != nullptr ? Player->GetMaterialBag() : nullptr;
	if (Bag == nullptr || !Bag->GetBelt().ContainsByPredicate([](const TObjectPtr<const UVaelMaterial>& Potion) { return Potion != nullptr; }))
	{
		return;
	}
	const float S = UiScale;
	const float Half = 20.0f * S;
	const float Step = 48.0f * S;
	const float Right = Canvas->ClipX - 24.0f * S;
	const float Y = Canvas->ClipY - 60.0f * S;
	for (int32 Place = 0; Place < UVaelMaterialBag::BeltSize; ++Place)
	{
		const FVector2D Center(Right - (UVaelMaterialBag::BeltSize - Place) * Step + Half, Y);
		const UVaelMaterial* Potion = Bag->GetBelt().IsValidIndex(Place) ? Bag->GetBelt()[Place].Get() : nullptr;
		const bool bActive = Place == Bag->GetActiveBelt();
		DrawBox(Center.X - Half, Center.Y - Half, Half * 2.0f, Half * 2.0f, Rgb(16, 11, 10, 210));
		if (Potion != nullptr)
		{
			FVaelMaterialStack Stack;
			Stack.Material = Potion;
			Stack.Count = Bag->GetCount(Potion);
			if (Player->IsFloromant())
			{
				DrawBagJar(Stack, Center, Half, S * 0.7f);
			}
			else
			{
				DrawBagField(Stack, Center, Half, S * 0.7f, 0.0f);
			}
		}
		DrawFrame(Center.X - Half, Center.Y - Half, Half * 2.0f, Half * 2.0f, bActive ? EmberColor : RimColor, bActive ? 2.5f * S : 1.0f);
	}
}

void AVaelHUD::DrawWaySign(EVaelWay Way, const FVector2D& Center, float Radius)
{
	// Light a sun with rays, shadow a crescent, twilight a disc half light and half shadow; neutral things carry no sign
	const FLinearColor LightColor(1.0f, 0.82f, 0.42f);
	const FLinearColor ShadowColor(0.42f, 0.16f, 0.72f);
	const FLinearColor Ground(0.1f, 0.07f, 0.05f, 1.0f);

	switch (Way)
	{
	case EVaelWay::Light:
		DrawDisc(Center, Radius * 0.62f, LightColor);
		for (int32 Ray = 0; Ray < 8; ++Ray)
		{
			const float Angle = Ray * UE_TWO_PI / 8.0f;
			const FVector2D Direction(FMath::Cos(Angle), FMath::Sin(Angle));
			DrawSegment(Center + Direction * Radius * 0.8f, Center + Direction * Radius * 1.25f, LightColor, FMath::Max(1.0f, Radius * 0.18f));
		}
		break;
	case EVaelWay::Shadow:
		DrawDisc(Center, Radius, ShadowColor);
		DrawDisc(Center + FVector2D(Radius * 0.45f, -Radius * 0.25f), Radius * 0.82f, Ground);
		break;
	case EVaelWay::Twilight:
		DrawDisc(Center, Radius, ShadowColor);
		DrawPolygon({ Center + FVector2D(0.0f, -Radius), Center + FVector2D(-Radius * 0.7f, -Radius * 0.7f), Center + FVector2D(-Radius, 0.0f),
			Center + FVector2D(-Radius * 0.7f, Radius * 0.7f), Center + FVector2D(0.0f, Radius) }, LightColor);
		break;
	default:
		break;
	}
}

void AVaelHUD::DrawMaterialDetails(const FVaelMaterialStack& Stack, float X, float Y, float Width, float T)
{
	const UVaelMaterial* Material = Stack.Material;
	const FLinearColor RarityColor = VaelItems::GetRarityColor(Material->Rarity);
	const FLinearColor TitleColor = Material->Rarity == EVaelRarity::Common ? FLinearColor(Rgb(22, 13, 8)) : FLinearColor(RarityColor.R * 0.2f, RarityColor.G * 0.17f, RarityColor.B * 0.17f);
	const FLinearColor Ink = Rgb(22, 13, 8);
	const FLinearColor FadedInk = Rgb(48, 31, 19);

	DrawTitle(Material->DisplayName, X, Y, 30.0f * T, TitleColor, 0.0f);
	Y += 36.0f * T;

	// Category · rarity · element · way, what is not set is left out
	TArray<FText> Facts = { VaelItemGroups::GetName(VaelItemGroups::GetGroup(Material)), UEnum::GetDisplayValueAsText(Material->Rarity) };
	if (Material->bHasElement)
	{
		Facts.Add(GetElementName(Material->Element));
	}
	if (Material->Way != EVaelWay::Neutral)
	{
		Facts.Add(FText::Format(LOCTEXT("MaterialWay", "Weg: {0}"), UEnum::GetDisplayValueAsText(Material->Way)));
	}
	DrawLabel(FText::Join(FText::FromString(TEXT(" · ")), Facts), X, Y, 18.0f * T, FadedInk, 0.0f, Width);
	Y += 30.0f * T;

	DrawWrappedLabel(Material->Description, X, Y, 17.0f * T, Ink, Width);
}

FText AVaelHUD::GetElementName(EVaelElement Element)
{
	switch (Element)
	{
	case EVaelElement::Fire:	return LOCTEXT("ElementFire", "Feuer");
	case EVaelElement::Water:	return LOCTEXT("ElementWater", "Wasser");
	case EVaelElement::Earth:	return LOCTEXT("ElementEarth", "Erde");
	case EVaelElement::Air:		return LOCTEXT("ElementAir", "Luft");
	default:					return LOCTEXT("ElementNid", "Nid");
	}
}

void AVaelHUD::DrawItemDetails(const UVaelInventory* Inventory, const FVaelItem& Selected, bool bFromBackpack, float X, float Y, float Width, float T)
{
	// The rarity colours are made for dark ground: on parchment they are drawn deeper
	const auto OnPage = [](EVaelRarity Rarity) { const FLinearColor Color = VaelItems::GetRarityColor(Rarity); return Rarity == EVaelRarity::Common ? FLinearColor(Rgb(22, 13, 8)) : FLinearColor(Color.R * 0.2f, Color.G * 0.17f, Color.B * 0.17f); };
	const FLinearColor Ink = Rgb(22, 13, 8);
	const FLinearColor FadedInk = Rgb(48, 31, 19);

	DrawTitle(Selected.DisplayName, X, Y, 30.0f * T, OnPage(Selected.Rarity), 0.0f);
	Y += 36.0f * T;
	DrawLabel(FText::Format(LOCTEXT("ItemKind", "{0} · {1}"), UEnum::GetDisplayValueAsText(Selected.Rarity), GetItemSlotName(Selected.Slot)), X, Y, 18.0f * T, FadedInk);
	Y += 30.0f * T;

	// A backpack item is compared with what it would replace: the first place of its kind, unless one is free
	const FVaelItem* Compared = nullptr;
	if (bFromBackpack)
	{
		TArray<EVaelEquipSlot> EquipSlots;
		VaelItems::GetEquipSlots(Selected.Slot, EquipSlots);

		bool bFreePlace = false;
		for (const EVaelEquipSlot EquipSlot : EquipSlots)
		{
			bFreePlace |= !Inventory->GetEquipped(EquipSlot).IsValid();
		}

		if (!bFreePlace && !EquipSlots.IsEmpty())
		{
			Compared = &Inventory->GetEquipped(EquipSlots[0]);
		}
	}

	const auto StatValue = [](const FVaelItem* Item, EVaelItemStat Stat)
	{
		float Value = 0.0f;
		if (Item != nullptr)
		{
			for (const FVaelItemStatValue& Each : Item->Stats)
			{
				Value += Each.Stat == Stat ? Each.Value : 0.0f;
			}
		}
		return Value;
	};

	// Properties of both; gains green, losses red
	TArray<EVaelItemStat> Stats;
	for (const FVaelItemStatValue& Each : Selected.Stats)
	{
		Stats.AddUnique(Each.Stat);
	}
	if (Compared != nullptr)
	{
		for (const FVaelItemStatValue& Each : Compared->Stats)
		{
			Stats.AddUnique(Each.Stat);
		}
	}

	for (const EVaelItemStat Stat : Stats)
	{
		const float Value = StatValue(&Selected, Stat);
		const float Difference = Value - StatValue(Compared, Stat);

		FVaelItemStatValue Shown;
		Shown.Stat = Stat;
		Shown.Value = Value != 0.0f ? Value : StatValue(Compared, Stat);

		// A property only the worn item has is shown greyed out
		DrawLabel(VaelItems::DescribeStat(Shown), X, Y, 21.0f * T, Value != 0.0f ? Ink : FadedInk, 0.0f, Width - 80.0f * T);

		if (Compared != nullptr && FMath::Abs(Difference) >= 0.5f)
		{
			const bool bBetter = Difference > 0.0f;
			const FText Amount = FText::AsNumber(FMath::RoundToInt(FMath::Abs(Difference)));
			DrawLabel(FText::Format(bBetter ? LOCTEXT("StatUp", "▲ {0}") : LOCTEXT("StatDown", "▼ {0}"), Amount),
				X + Width, Y, 21.0f * T, bBetter ? Rgb(34, 92, 30) : Rgb(130, 26, 20), 1.0f);
		}

		Y += 27.0f * T;
	}

	if (const FVaelLegendaryAbility* Ability = Selected.GetLegendaryAbility())
	{
		Y += 6.0f * T;
		DrawLabel(Ability->Description, X, Y, 19.0f * T, OnPage(EVaelRarity::Legendary), 0.0f, Width);
		Y += 30.0f * T;
	}

	if (Compared != nullptr)
	{
		DrawLabel(FText::Format(LOCTEXT("ComparedWith", "Verglichen mit: {0}"), Compared->DisplayName), X, Y + 4.0f * T, 17.0f * T, FadedInk, 0.0f, Width);
	}
}

FText AVaelHUD::GetEquipSlotName(EVaelEquipSlot EquipSlot)
{
	switch (EquipSlot)
	{
	case EVaelEquipSlot::Weapon:	return LOCTEXT("EquipWeapon", "Waffe");
	case EVaelEquipSlot::Offhand:	return LOCTEXT("EquipOffhand", "Nebenhand");
	case EVaelEquipSlot::Head:		return LOCTEXT("EquipHead", "Kopf");
	case EVaelEquipSlot::Chest:		return LOCTEXT("EquipChest", "Brust");
	case EVaelEquipSlot::Hands:		return LOCTEXT("EquipHands", "Hände");
	case EVaelEquipSlot::Feet:		return LOCTEXT("EquipFeet", "Füße");
	case EVaelEquipSlot::Belt:		return LOCTEXT("EquipBelt", "Gürtel");
	case EVaelEquipSlot::Amulet:	return LOCTEXT("EquipAmulet", "Amulett");
	default:						return LOCTEXT("EquipRing", "Ring");
	}
}

void AVaelHUD::DrawNpcMarkers()
{
	const float S = UiScale;

	for (TActorIterator<AVaelNpc> It(GetWorld()); It; ++It)
	{
		const FVector Screen = Project(It->GetActorLocation() + FVector(0.0f, 0.0f, 150.0f), false);
		if (Screen.Z <= 0.0f || It->IsAsleep())
		{
			continue;
		}

		DrawLabel(It->GetDisplayName(), Screen.X, Screen.Y, 13.0f * S, Rgb(246, 231, 166, 140), 0.5f);

		// Gerede: what the person mutters, over the name
		const FText Gossip = It->GetGossipLine();
		if (!Gossip.IsEmpty())
		{
			DrawLabel(FText::Format(LOCTEXT("NpcGossip", "„{0}“"), Gossip), Screen.X, Screen.Y - 22.0f * S, 14.0f * S, Rgb(205, 189, 166, 220), 0.5f);
		}

		// Someone with news to tell carries a bobbing "!", like in the prototype
		if (It->HasNews())
		{
			const float Bob = FMath::Sin(GetWorld()->GetRealTimeSeconds() * 4.0f) * 3.0f * S;
			DrawLabel(LOCTEXT("NpcNews", "!"), Screen.X, Screen.Y - 30.0f * S + Bob, 24.0f * S, Rgb(255, 207, 107), 0.5f);
		}
	}
}

void AVaelHUD::DrawDialogue(const AVaelPlayerController* PlayerController)
{
	const float S = UiScale;
	const EVaelInputGlyphs Glyphs = PlayerController->GetInputGlyphs();

	// A dark panel low on the screen, like the dialogue of the prototype
	DrawBox(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, Rgb(9, 6, 7, 90));

	const float Width = FMath::Min(760.0f * S, Canvas->ClipX - 32.0f * S);
	// Answers to pick from make the panel taller
	const TArray<FText> Answers = PlayerController->IsChoosing() ? PlayerController->GetChoiceLabels() : TArray<FText>();
	const float AnswerHeight = 30.0f * S;

	const float Height = 160.0f * S + Answers.Num() * AnswerHeight;
	const float Left = (Canvas->ClipX - Width) * 0.5f;
	const float Top = Canvas->ClipY - Height - 0.04f * Canvas->ClipY - PanelHeight * S;
	const float Padding = 26.0f * S;

	DrawWindow(EVaelWindow::Parchment, Left, Top, Width, Height, PlayerController);
	DrawFrame(Left, Top, Width, Height, RimColor);
	DrawFrame(Left - 5.0f * S, Top - 5.0f * S, Width + 10.0f * S, Height + 10.0f * S, Rgb(42, 31, 25));

	DrawLabel(PlayerController->GetDialogueSpeaker(), Left + Padding, Top + 16.0f * S, 26.0f * S, EmberColor);
	DrawLabel(PlayerController->GetDialogueLine(), Left + Padding, Top + 52.0f * S, 19.0f * S, BoneColor, 0.0f, Width - 2.0f * Padding);

	if (!Answers.IsEmpty())
	{
		// The selected answer is lit, like a row of the shop
		const float AnswersTop = Top + Height - 34.0f * S - Answers.Num() * AnswerHeight;
		for (int32 Index = 0; Index < Answers.Num(); ++Index)
		{
			const float RowY = AnswersTop + Index * AnswerHeight;
			const bool bSelected = Index == PlayerController->GetChoiceSelection();
			if (bSelected)
			{
				DrawBox(Left + Padding - 8.0f * S, RowY - 2.0f * S, Width - 2.0f * Padding + 16.0f * S, AnswerHeight - 4.0f * S, Rgb(48, 34, 26));
			}
			DrawLabel(FText::Format(LOCTEXT("DialogueAnswer", "› {0}"), Answers[Index]), Left + Padding, RowY + 2.0f * S, 16.0f * S, bSelected ? BoneColor : DimColor);
		}

		const FText Pick = Glyphs == EVaelInputGlyphs::Keyboard ? LOCTEXT("DialoguePickKeyboard", "W/S: wählen · Enter: antworten")
			: Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("DialoguePickPlayStation", "Stick: wählen · ✕: antworten")
			: LOCTEXT("DialoguePickXbox", "Stick: wählen · A: antworten");
		DrawLabel(Pick, Left + Width - Padding, Top + Height - 26.0f * S, 13.0f * S, DimColor, 1.0f);
		return;
	}

	const FText Continue = Glyphs == EVaelInputGlyphs::Keyboard ? LOCTEXT("DialogueKeyboard", "Weiter mit Klick, Enter oder E")
		: Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("DialoguePlayStation", "Weiter mit ✕")
		: LOCTEXT("DialogueXbox", "Weiter mit A");
	DrawLabel(Continue, Left + Width - Padding, Top + Height - 26.0f * S, 13.0f * S, DimColor, 1.0f);
}

FText AVaelHUD::GetItemSlotName(EVaelItemSlot Slot)
{
	TArray<EVaelEquipSlot> EquipSlots;
	VaelItems::GetEquipSlots(Slot, EquipSlots);
	return EquipSlots.IsEmpty() ? FText::GetEmpty() : GetEquipSlotName(EquipSlots[0]);
}

namespace
{
	/** Look of a book of the compendium series: its name, the color of the cover and of its trim and seal */
	struct FCompendiumBookLook
	{
		FText Name;
		FLinearColor Cover;
		FLinearColor Trim;
	};

	FCompendiumBookLook GetCompendiumBookLook(EVaelCompendiumBook Book)
	{
		switch (Book)
		{
		case EVaelCompendiumBook::Herbarium:
			return { LOCTEXT("BookHerbarium", "Herbarium"), Rgb(48, 70, 38), Rgb(132, 168, 96) };
		case EVaelCompendiumBook::Stones:
			return { LOCTEXT("BookStones", "Buch der Gesteine"), Rgb(58, 60, 66), Rgb(160, 162, 172) };
		case EVaelCompendiumBook::Fungi:
			return { LOCTEXT("BookFungi", "Pilzbuch"), Rgb(56, 36, 70), Rgb(176, 142, 204) };
		default:
			return { LOCTEXT("BookBestiary", "Bestiarium"), Rgb(92, 42, 30), Rgb(196, 112, 82) };
		}
	}

	/** Color of the focus circle of a spyglass and of the progress of watching */
	const FLinearColor SpyglassColor = Rgb(232, 205, 140, 220);
}

float AVaelHUD::DrawWrappedLabel(const FText& Text, float X, float Y, float PixelHeight, const FLinearColor& Color, float MaxWidth)
{
	const float LineHeight = PixelHeight * 1.3f;

	TArray<FString> Paragraphs;
	Text.ToString().ParseIntoArray(Paragraphs, TEXT("\n"), false);

	for (const FString& Paragraph : Paragraphs)
	{
		TArray<FString> Words;
		Paragraph.ParseIntoArrayWS(Words);

		FString Line;
		for (const FString& Word : Words)
		{
			const FString Longer = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
			if (!Line.IsEmpty() && MeasureLabel(FText::FromString(Longer), PixelHeight) > MaxWidth)
			{
				DrawLabel(FText::FromString(Line), X, Y, PixelHeight, Color);
				Y += LineHeight;
				Line = Word;
			}
			else
			{
				Line = Longer;
			}
		}

		DrawLabel(FText::FromString(Line), X, Y, PixelHeight, Color);
		Y += LineHeight;
	}

	return Y;
}

void AVaelHUD::DrawBookCover(EVaelCompendiumBook Book, float X, float Y, float Width, float Height, bool bLit)
{
	const float S = UiScale;
	const FCompendiumBookLook Look = GetCompendiumBookLook(Book);
	const float Light = bLit ? 1.0f : 0.5f;

	// Cover with a darker spine and a pressed frame
	DrawBox(X, Y, Width, Height, Look.Cover * (bLit ? 1.0f : 0.6f));
	DrawBox(X, Y, Width * 0.12f, Height, Look.Cover * 0.55f);
	DrawFrame(X + Width * 0.18f, Y + Height * 0.06f, Width * 0.76f, Height * 0.88f, Look.Trim * Light, 1.5f * S);

	// The leather strap that holds it shut, with its buckle
	DrawBox(X, Y + Height * 0.58f, Width, Height * 0.09f, Rgb(40, 26, 18));
	DrawFrame(X + Width * 0.78f, Y + Height * 0.555f, Width * 0.12f, Height * 0.135f, Rgb(170, 150, 110) * Light, 2.0f * S);

	// The seal and its sign: claws for the beasts, a leaf for the plants, a mushroom cap for the fungi, a crystal for the stones
	const FVector2D Seal(X + Width * 0.56f, Y + Height * 0.33f);
	const float R = Width * 0.2f;
	const FLinearColor Sign = Rgb(30, 20, 15);

	DrawDisc(Seal, R, Look.Trim * (bLit ? 0.9f : 0.45f));
	DrawRing(Seal, R, Sign, 1.5f * S);

	if (Book == EVaelCompendiumBook::Bestiary)
	{
		for (int32 Claw = -1; Claw <= 1; ++Claw)
		{
			DrawSegment(Seal + FVector2D(Claw * 0.35f * R - 0.2f * R, -0.55f * R), Seal + FVector2D(Claw * 0.35f * R + 0.2f * R, 0.55f * R), Sign, 2.0f * S);
		}
	}
	else if (Book == EVaelCompendiumBook::Herbarium)
	{
		DrawPolygon({ Seal + FVector2D(0.0f, -0.65f * R), Seal + FVector2D(0.38f * R, 0.0f), Seal + FVector2D(0.0f, 0.65f * R), Seal + FVector2D(-0.38f * R, 0.0f) }, Sign);
		DrawSegment(Seal + FVector2D(0.0f, -0.5f * R), Seal + FVector2D(0.0f, 0.75f * R), Look.Trim * Light, 1.0f * S);
	}
	else if (Book == EVaelCompendiumBook::Fungi)
	{
		TArray<FVector2D> Cap;
		for (int32 Corner = 0; Corner <= 8; ++Corner)
		{
			const float Angle = UE_PI * Corner / 8.0f;
			Cap.Add(Seal + FVector2D(-FMath::Cos(Angle) * 0.62f * R, 0.05f * R - FMath::Sin(Angle) * 0.5f * R));
		}

		DrawPolygon(Cap, Sign);
		DrawBox(Seal.X - 0.12f * R, Seal.Y + 0.05f * R, 0.24f * R, 0.55f * R, Sign);
	}
	else
	{
		TArray<FVector2D> Crystal;
		for (int32 Corner = 0; Corner < 6; ++Corner)
		{
			const float Angle = UE_TWO_PI * Corner / 6.0f + UE_HALF_PI;
			Crystal.Add(Seal + FVector2D(FMath::Cos(Angle) * 0.4f * R, FMath::Sin(Angle) * 0.62f * R));
		}

		DrawPolygon(Crystal, Sign);
	}

	DrawLabel(Look.Name, X + Width * 0.5f, Y + Height + 6.0f * S, 12.0f * S, bLit ? BoneColor : DimColor, 0.5f, Width * 1.6f);
}

void AVaelHUD::DrawCompendium(const AVaelPlayerController* PlayerController)
{
	const UVaelCompendiumSubsystem* Compendium = UVaelCompendiumSubsystem::Get(this);
	if (Compendium == nullptr)
	{
		return;
	}

	const EVaelInputGlyphs Glyphs = PlayerController->GetInputGlyphs();
	const float S = UiScale;

	DrawBox(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, Rgb(9, 6, 7, 168));

	const float RowHeight = 28.0f * S;
	const int32 NumVisibleRows = 12;
	const float CoverHeight = 104.0f * S;
	const float CoverWidth = 76.0f * S;
	const float Width = FMath::Min(GrimoireWidth * S, Canvas->ClipX - 32.0f * S);
	const float Height = 150.0f * S + CoverHeight + 40.0f * S + NumVisibleRows * RowHeight + 20.0f * S;
	const float Left = (Canvas->ClipX - Width) * 0.5f;
	const float Top = FMath::Max(16.0f * S, (Canvas->ClipY - Height) * 0.5f);
	const float Padding = 28.0f * S;

	DrawWindow(EVaelWindow::Parchment, Left, Top, Width, Height, PlayerController);
	DrawFrame(Left, Top, Width, Height, RimColor);
	DrawFrame(Left - 5.0f * S, Top - 5.0f * S, Width + 10.0f * S, Height + 10.0f * S, Rgb(42, 31, 25));

	DrawLabel(LOCTEXT("CompendiumEyebrow", "ALBRUNS KOMPENDIUM · DIE GANZE GRUPPE FORSCHT MIT"), Left + Padding, Top + 22.0f * S, 12.0f * S, EmberColor);
	DrawLabel(LOCTEXT("CompendiumTitle", "Kompendium"), Left + Padding, Top + 40.0f * S, 36.0f * S, BoneColor);
	DrawMenuTabs(PlayerController, Left + Width - Padding, Top + 22.0f * S);

	// The rows: a header per book, then its entries; only the entries can be selected
	struct FCompendiumRow
	{
		EVaelCompendiumBook Book;
		const UVaelCompendiumEntry* Entry = nullptr;
		bool bHeader = false;
	};

	TArray<FCompendiumRow> Rows;
	TArray<int32> EntryRows;

	const TConstArrayView<EVaelCompendiumBook> CompendiumBooks = UVaelCompendiumSubsystem::GetBooks();
	for (const EVaelCompendiumBook Book : CompendiumBooks)
	{
		Rows.Add({ Book, nullptr, true });

		const TArray<const UVaelCompendiumEntry*> Entries = Compendium->GetEntries(Book);
		if (Entries.IsEmpty())
		{
			Rows.Add({ Book, nullptr, false });
		}

		for (const UVaelCompendiumEntry* Entry : Entries)
		{
			EntryRows.Add(Rows.Num());
			Rows.Add({ Book, Entry, false });
		}
	}

	const int32 Selection = EntryRows.IsEmpty() ? INDEX_NONE : EntryRows[FMath::Clamp(PlayerController->GetCompendiumSelection(), 0, EntryRows.Num() - 1)];
	const UVaelCompendiumEntry* Selected = Selection != INDEX_NONE ? Rows[Selection].Entry : nullptr;

	// The books side by side, the open one lit
	const float ListLeft = Left + Padding;
	const float ListWidth = (Width - 2.0f * Padding) * 0.45f;
	const float CoverTop = Top + 100.0f * S;
	const float BookSlot = ListWidth / CompendiumBooks.Num();

	for (int32 BookIndex = 0; BookIndex < CompendiumBooks.Num(); ++BookIndex)
	{
		const float CoverLeft = ListLeft + BookIndex * BookSlot + (BookSlot - CoverWidth) * 0.5f;
		DrawBookCover(CompendiumBooks[BookIndex], CoverLeft, CoverTop, CoverWidth, CoverHeight, Selected != nullptr && Selected->Book == CompendiumBooks[BookIndex]);
	}

	// The list below the books
	const float ListTop = CoverTop + CoverHeight + 40.0f * S;
	const int32 FirstRow = FMath::Clamp(Selection - NumVisibleRows / 2, 0, FMath::Max(Rows.Num() - NumVisibleRows, 0));

	for (int32 Row = FirstRow; Row < FMath::Min(FirstRow + NumVisibleRows, Rows.Num()); ++Row)
	{
		const float RowTop = ListTop + (Row - FirstRow) * RowHeight;
		const FCompendiumRow& Item = Rows[Row];
		const FCompendiumBookLook Look = GetCompendiumBookLook(Item.Book);

		if (Item.bHeader)
		{
			DrawLabel(Look.Name.ToUpper(), ListLeft, RowTop + 9.0f * S, 12.0f * S, Look.Trim);
			continue;
		}

		if (Item.Entry == nullptr)
		{
			DrawLabel(LOCTEXT("CompendiumBookEmpty", "noch keine Einträge"), ListLeft + 16.0f * S, RowTop + 6.0f * S, 13.0f * S, DimColor);
			continue;
		}

		const FVaelResearchProgress Progress = Compendium->GetProgress(Item.Entry->SubjectId);
		const bool bKnown = Progress.Stage != EVaelResearchStage::Unknown;

		DrawBox(ListLeft, RowTop, ListWidth, RowHeight - 3.0f * S, Rgb(29, 22, 19));
		if (Row == Selection)
		{
			DrawFrame(ListLeft, RowTop, ListWidth, RowHeight - 3.0f * S, EmberColor, 2.0f * S);
		}

		DrawDisc(FVector2D(ListLeft + 12.0f * S, RowTop + RowHeight * 0.45f), 4.0f * S, Look.Trim);
		DrawLabel(bKnown ? Item.Entry->DisplayName : LOCTEXT("CompendiumUnknownName", "? ? ?"), ListLeft + 24.0f * S, RowTop + 5.0f * S, 15.0f * S,
			bKnown ? BoneColor : DimColor, 0.0f, ListWidth - 90.0f * S);

		// One pip per stage reached
		for (int32 Pip = 0; Pip < 4; ++Pip)
		{
			const FVector2D PipCenter(ListLeft + ListWidth - (52.0f - Pip * 13.0f) * S, RowTop + RowHeight * 0.45f);
			if (static_cast<int32>(Progress.Stage) > Pip)
			{
				DrawDisc(PipCenter, 4.0f * S, Look.Trim);
			}
			else
			{
				DrawRing(PipCenter, 4.0f * S, DimColor, 1.0f * S);
			}
		}
	}

	// What the group knows about the selected entry; what is still hidden shows how to find out
	const float DetailLeft = ListLeft + ListWidth + 28.0f * S;
	const float DetailWidth = Left + Width - Padding - DetailLeft;
	const float DetailBottom = Top + Height - 20.0f * S;
	float Y = CoverTop;

	if (Selected == nullptr)
	{
		DrawWrappedLabel(LOCTEXT("CompendiumNothing", "Noch keine Einträge. Albrun wartet auf eure Funde."), DetailLeft, Y, 14.0f * S, DimColor, DetailWidth);
		return;
	}

	const FVaelResearchProgress Progress = Compendium->GetProgress(Selected->SubjectId);
	const bool bKnown = Progress.Stage != EVaelResearchStage::Unknown;

	DrawLabel(bKnown ? Selected->DisplayName : LOCTEXT("CompendiumUnknownKind", "Unbekannt"), DetailLeft, Y, 24.0f * S, bKnown ? BoneColor : DimColor, 0.0f, DetailWidth);
	Y += 32.0f * S;
	DrawLabel(FText::Format(LOCTEXT("CompendiumMeta", "{0} · {1}"), Selected->Region, UVaelCompendiumSubsystem::GetStageWord(Progress.Stage, Selected->Book)), DetailLeft, Y, 13.0f * S, GetCompendiumBookLook(Selected->Book).Trim);
	Y += 28.0f * S;

	const FText SpyglassButton = Glyphs == EVaelInputGlyphs::Keyboard ? LOCTEXT("SpyglassKey", "F") : LOCTEXT("SpyglassPad", "L3");
	const int32 ObservedPercent = FMath::RoundToInt(Compendium->GetObservationShare(Selected->SubjectId) * 100.0f);

	struct FCompendiumSection
	{
		FText Title;
		FText Text;
		EVaelResearchStage Stage;
		FText Hint;
	};

	const FText StudyHint = FText::Format(LOCTEXT("HintStudy", "Proben im Lager untersuchen: {0} von {1} gesammelt."), Progress.Samples, Selected->StudyCount);
	const FCompendiumSection Sections[] =
	{
		{ LOCTEXT("SectionGlimpse", "Erster Eindruck"), Selected->Glimpse, EVaelResearchStage::Sighted, LOCTEXT("HintSight", "Noch nie gesehen.") },
		{ LOCTEXT("SectionBehaviour", "Verhalten"), Selected->Behaviour, EVaelResearchStage::Observed,
			FText::Format(LOCTEXT("HintObserve", "Beobachten: in Ruhe aus der Nähe, oder ungesehen durchs Fernglas ({0} halten). {1} %"), SpyglassButton, ObservedPercent) },
		{ LOCTEXT("SectionWeakness", "Schwächen und Beute"), Selected->Weakness, EVaelResearchStage::Defeated, LOCTEXT("HintDefeat", "Besiegen, pflücken oder abbauen.") },
		{ LOCTEXT("SectionUses", "Nutzen"), Selected->Uses, EVaelResearchStage::Researched, StudyHint },
		{ LOCTEXT("SectionMarked", "Unter dem Nid"), Selected->MarkedForm, EVaelResearchStage::Researched, FText::GetEmpty() },
		{ LOCTEXT("SectionAlbrun", "Albruns Randnotiz"), Selected->AlbrunNote, EVaelResearchStage::Researched, FText::GetEmpty() },
	};

	bool bShowedHint = false;
	for (const FCompendiumSection& Section : Sections)
	{
		if (Y > DetailBottom || Section.Text.IsEmpty())
		{
			continue;
		}

		const bool bOpen = Progress.Stage >= Section.Stage;
		if (!bOpen && bShowedHint)
		{
			continue;
		}

		DrawLabel(Section.Title.ToUpper(), DetailLeft, Y, 11.0f * S, bOpen ? EmberColor : DimColor);
		Y += 16.0f * S;

		if (bOpen)
		{
			const bool bAlbrun = Section.Stage == EVaelResearchStage::Researched && &Section == &Sections[UE_ARRAY_COUNT(Sections) - 1];
			Y = DrawWrappedLabel(Section.Text, DetailLeft, Y, 14.0f * S, bAlbrun ? Rgb(201, 180, 138) : BoneColor, DetailWidth) + 10.0f * S;
		}
		else
		{
			Y = DrawWrappedLabel(Section.Hint, DetailLeft, Y, 13.0f * S, DimColor, DetailWidth) + 10.0f * S;
			bShowedHint = true;
		}
	}
}

void AVaelHUD::DrawAimTargets(const TArray<const AVaelPlayerController*>& PlayerControllers)
{
	const AVaelGameMode* GameMode = GetWorld()->GetAuthGameMode<AVaelGameMode>();
	const float S = UiScale;

	for (const AVaelPlayerController* PlayerController : PlayerControllers)
	{
		const AActor* Target = PlayerController->GetAimTarget();
		if (Target == nullptr)
		{
			continue;
		}

		// A ring on the ground around the target's feet, a little wider than its body, broken into four arcs
		const FLinearColor Color = GameMode != nullptr ? GameMode->GetPlayerColor(PlayerController->GetPlayerSlot()) : BoneColor;
		const FVector Feet = Target->GetActorLocation() - FVector(0.0f, 0.0f, Target->GetSimpleCollisionHalfHeight() - 4.0f);
		const float Radius = Target->GetSimpleCollisionRadius() + 30.0f;
		const float Spin = GetWorld()->GetTimeSeconds() * 1.5f;

		FVector2D Previous = FVector2D::ZeroVector;
		for (int32 Side = 0; Side <= CircleSides; ++Side)
		{
			const float Angle = Spin + UE_TWO_PI * Side / CircleSides;
			const FVector OnScreen = Canvas->Project(Feet + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Radius);
			const FVector2D Point(OnScreen.X, OnScreen.Y);

			if (Side > 0 && Side % 7 != 0)
			{
				DrawSegment(Previous, Point, Color, 2.5f * S);
			}

			Previous = Point;
		}
	}
}

void AVaelHUD::DrawObservation(const TArray<const AVaelPlayerController*>& PlayerControllers)
{
	const UVaelCompendiumSubsystem* Compendium = UVaelCompendiumSubsystem::Get(this);
	const UVaelCompendiumSettings* Settings = UVaelCompendiumSettings::Get();
	const float S = UiScale;

	for (const AVaelPlayerController* PlayerController : PlayerControllers)
	{
		const AVaelCharacter* Player = PlayerController->GetPawn<AVaelCharacter>();
		if (Player == nullptr || !Player->IsObserving())
		{
			continue;
		}

		// The focus circle lies on the ground
		const FVector Focus = Player->GetFocusLocation() + FVector(0.0f, 0.0f, 6.0f);
		FVector2D Previous = FVector2D::ZeroVector;

		for (int32 Side = 0; Side <= CircleSides; ++Side)
		{
			const float Angle = UE_TWO_PI * Side / CircleSides;
			const FVector OnScreen = Canvas->Project(Focus + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Settings->SpyglassFocusRadius);
			const FVector2D Point(OnScreen.X, OnScreen.Y);

			if (Side > 0 && Side % 2 == 0)
			{
				DrawSegment(Previous, Point, SpyglassColor, 2.0f * S);
			}

			Previous = Point;
		}

		if (Compendium == nullptr)
		{
			continue;
		}

		// Above every creature, plant, fungus and stone in the circle, how far its kind has been watched
		TArray<TPair<FName, FVector>> Watched;

		for (TActorIterator<AVaelCreature> It(GetWorld()); It; ++It)
		{
			if (!It->IsDead() && !It->IsOnPlayerSide() && FVector::Dist2D(It->GetActorLocation(), Focus) <= Settings->SpyglassFocusRadius + It->GetSimpleCollisionRadius())
			{
				Watched.Emplace(It->GetCompendiumId(), It->GetActorLocation() + FVector(0.0f, 0.0f, It->GetSimpleCollisionHalfHeight() + 60.0f));
			}
		}

		for (TActorIterator<AVaelHarvestable> It(GetWorld()); It; ++It)
		{
			FVector Origin;
			FVector Extent;
			It->GetActorBounds(true, Origin, Extent);

			if (FVector::Dist2D(It->GetActorLocation(), Focus) <= Settings->SpyglassFocusRadius + Extent.X)
			{
				Watched.Emplace(It->GetCompendiumId(), FVector(Origin.X, Origin.Y, Origin.Z + Extent.Z + 40.0f));
			}
		}

		for (const TPair<FName, FVector>& Each : Watched)
		{
			const FName SubjectId = Each.Key;
			if (Compendium->FindEntry(SubjectId) == nullptr)
			{
				continue;
			}

			const FVector Above = Canvas->Project(Each.Value);
			const FVector2D Center(Above.X, Above.Y);
			const float Share = Compendium->GetObservationShare(SubjectId);
			const float Radius = 13.0f * S;

			DrawRing(Center, Radius, Rgb(40, 30, 24, 200), 4.0f * S);

			const int32 LitSides = FMath::RoundToInt(Share * CircleSides);
			for (int32 Side = 0; Side < LitSides; ++Side)
			{
				const float AngleA = UE_TWO_PI * Side / CircleSides - UE_HALF_PI;
				const float AngleB = UE_TWO_PI * (Side + 1) / CircleSides - UE_HALF_PI;
				DrawSegment(Center + FVector2D(FMath::Cos(AngleA), FMath::Sin(AngleA)) * Radius, Center + FVector2D(FMath::Cos(AngleB), FMath::Sin(AngleB)) * Radius, SpyglassColor, 3.0f * S);
			}

			DrawLabel(Share >= 1.0f ? LOCTEXT("Observed", "beobachtet") : LOCTEXT("Observing", "beobachten …"), Center.X, Center.Y + Radius + 4.0f * S, 11.0f * S, SpyglassColor, 0.5f);
		}
	}
}

// ---------------------------------------------------------------- Map

FVector2D AVaelHUD::FMapView::ToScreen(const FVector2D& World) const
{
	const FVector2D Offset = World - Center;
	return Origin + FVector2D(FVector2D::DotProduct(Offset, Right), -FVector2D::DotProduct(Offset, Up)) * PixelsPerCm;
}

FVector2D AVaelHUD::FMapView::ToWorld(const FVector2D& Screen) const
{
	const FVector2D Offset = (Screen - Origin) / PixelsPerCm;
	return Center + Right * Offset.X - Up * Offset.Y;
}

const UVaelWorldMap* AVaelHUD::GetLevelMap()
{
	if (!bLevelMapLookedUp)
	{
		bLevelMapLookedUp = true;
		WholeLevelMap = const_cast<UVaelWorldMap*>(UVaelWorldMap::ForWorld(GetWorld()));
		WholeLevelPicture = WholeLevelMap != nullptr ? VaelAssets::LoadOptional(WholeLevelMap->Picture) : nullptr;
		LevelMap = WholeLevelMap;
		MapPicture = WholeLevelPicture;
	}
	// Inside a bounded indoor place with a map of its own (the caves of the Eisenschlund inside L_Vael) that map is shown; inside one
	// without (the halls of the refugia, the Seherturm: beside the land since 2026-12-09) none, the world map would show the group off
	// its edge
	const APawn* Pawn = GetOwningPawn();
	const AVaelIndoorLevel* Place = Pawn != nullptr ? AVaelIndoorLevel::FindAt(GetWorld(), Pawn->GetActorLocation()) : nullptr;
	if (Place != nullptr && Place->bWholeLevel)
	{
		Place = nullptr;
	}
	if (Place != MapPlace.Get())
	{
		MapPlace = Place;
		UVaelWorldMap* PlaceMap = Place != nullptr ? VaelAssets::LoadOptional(Place->PlaceMap) : nullptr;
		LevelMap = Place != nullptr ? PlaceMap : WholeLevelMap.Get();
		MapPicture = PlaceMap != nullptr ? VaelAssets::LoadOptional(PlaceMap->Picture) : (Place != nullptr ? nullptr : WholeLevelPicture.Get());
	}

	return MapPicture != nullptr ? LevelMap.Get() : nullptr;
}

AVaelHUD::FMapView AVaelHUD::MakeMapView(const FVector2D& Center, const FVector2D& Origin, float PixelsPerCm) const
{
	FMapView View;
	View.Center = Center;
	View.Origin = Origin;
	View.PixelsPerCm = PixelsPerCm;

	// Up on the screen is where the camera looks, flat on the ground
	const APlayerController* PlayerController = GetOwningPlayerController();
	const float Yaw = PlayerController != nullptr && PlayerController->PlayerCameraManager != nullptr ? PlayerController->PlayerCameraManager->GetCameraRotation().Yaw : 0.0f;
	View.Up = FVector2D(FMath::Cos(FMath::DegreesToRadians(Yaw)), FMath::Sin(FMath::DegreesToRadians(Yaw)));
	View.Right = FVector2D(-View.Up.Y, View.Up.X);
	return View;
}

void AVaelHUD::UpdateMapFog(const TArray<const AVaelPlayerController*>& PlayerControllers)
{
	const UVaelWorldMap* Map = GetLevelMap();
	UVaelProgressSubsystem* Progress = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UVaelProgressSubsystem>() : nullptr;
	if (Map == nullptr || !Map->bFogOfWar || Progress == nullptr)
	{
		return;
	}
	for (const AVaelPlayerController* PlayerController : PlayerControllers)
	{
		if (const APawn* Pawn = PlayerController->GetPawn())
		{
			Progress->RevealMap(Map, FVector2D(Pawn->GetActorLocation()), UVaelUISettings::Get()->MapRevealRadius);
		}
	}

	const double Now = GetWorld()->GetRealTimeSeconds();
	if (FogTexture != nullptr && (FogTextureVersion == Progress->GetFogVersion() || Now < NextFogUpload))
	{
		return;
	}
	NextFogUpload = Now + 0.2;
	constexpr int32 N = UVaelWorldMap::FogCells;
	if (FogTexture == nullptr)
	{
		FogTexture = UTexture2D::CreateTransient(N, N, PF_B8G8R8A8, TEXT("VaelMapFog"));
		FogTexture->Filter = TF_Bilinear;
		FogTexture->AddressX = TA_Clamp;
		FogTexture->AddressY = TA_Clamp;
		FogTexture->SRGB = true;
		FogTexture->UpdateResource();
	}
	FogTextureVersion = Progress->GetFogVersion();

	// Dark ash over what nobody has seen, clear where the group has been
	const TArray<uint8>* Cells = Progress->GetMapFog(Map);
	uint8* Pixels = new uint8[N * N * 4];
	for (int32 Index = 0; Index < N * N; ++Index)
	{
		const uint8 Seen = Cells != nullptr ? (*Cells)[Index] : 0;
		Pixels[Index * 4 + 0] = 14;
		Pixels[Index * 4 + 1] = 15;
		Pixels[Index * 4 + 2] = 19;
		Pixels[Index * 4 + 3] = static_cast<uint8>((255 - Seen) * 245 / 255);
	}
	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, N, N);
	FogTexture->UpdateTextureRegions(0, 1, Region, N * 4, 4, Pixels, [](uint8* Data, const FUpdateTextureRegion2D* Regions)
	{
		delete[] Data;
		delete Regions;
	});

	// The painted map: every seen cell lifts the fog where it lies on the painting, a little wider so no holes stay between cells
	if (!Map->HasPaintedMap())
	{
		return;
	}
	if (PaintedFogTexture == nullptr)
	{
		PaintedFogTexture = UTexture2D::CreateTransient(N, N, PF_B8G8R8A8, TEXT("VaelPaintedMapFog"));
		PaintedFogTexture->Filter = TF_Bilinear;
		PaintedFogTexture->AddressX = TA_Clamp;
		PaintedFogTexture->AddressY = TA_Clamp;
		PaintedFogTexture->SRGB = true;
		PaintedFogTexture->UpdateResource();
	}
	const TArray<FVector2f>& OnPainted = Map->GetFogCellsOnPainted();
	TArray<uint8> Seen;
	Seen.SetNumZeroed(N * N);
	if (Cells != nullptr)
	{
		for (int32 Index = 0; Index < N * N; ++Index)
		{
			const uint8 Value = (*Cells)[Index];
			if (Value == 0)
			{
				continue;
			}
			const FVector2f P = OnPainted[Index] * N;
			const int32 CX = FMath::FloorToInt(P.X);
			const int32 CY = FMath::FloorToInt(P.Y);
			for (int32 DY = -2; DY <= 2; ++DY)
			{
				for (int32 DX = -2; DX <= 2; ++DX)
				{
					const int32 X = CX + DX;
					const int32 Y = CY + DY;
					if (X < 0 || Y < 0 || X >= N || Y >= N)
					{
						continue;
					}
					const float Falloff = FMath::Clamp(2.6f - FMath::Sqrt(static_cast<float>(DX * DX + DY * DY)), 0.0f, 1.0f);
					uint8& Old = Seen[Y * N + X];
					Old = FMath::Max<uint8>(Old, static_cast<uint8>(Value * Falloff));
				}
			}
		}
	}
	uint8* PaintedPixels = new uint8[N * N * 4];
	for (int32 Index = 0; Index < N * N; ++Index)
	{
		PaintedPixels[Index * 4 + 0] = 14;
		PaintedPixels[Index * 4 + 1] = 15;
		PaintedPixels[Index * 4 + 2] = 19;
		PaintedPixels[Index * 4 + 3] = static_cast<uint8>((255 - Seen[Index]) * 235 / 255);
	}
	FUpdateTextureRegion2D* PaintedRegion = new FUpdateTextureRegion2D(0, 0, 0, 0, N, N);
	PaintedFogTexture->UpdateTextureRegions(0, 1, PaintedRegion, N * 4, 4, PaintedPixels, [](uint8* Data, const FUpdateTextureRegion2D* Regions)
	{
		delete[] Data;
		delete Regions;
	});
}

void AVaelHUD::DrawMapPicture(const FMapView& View, const FVector2D (&Corners)[4], float Alpha, UTexture2D* Texture)
{
	UTexture2D* Source = Texture != nullptr ? Texture : MapPicture.Get();
	const FTexture* Resource = Source != nullptr ? Source->GetResource() : nullptr;
	if (Resource == nullptr || LevelMap == nullptr)
	{
		return;
	}

	// The picture is laid by the world points under the corners, so any turn and scale of the view works
	FVector2D PictureCorners[4];
	for (int32 Index = 0; Index < 4; ++Index)
	{
		PictureCorners[Index] = LevelMap->WorldToPicture(View.ToWorld(Corners[Index]));
	}

	const FLinearColor Tint(1.0f, 1.0f, 1.0f, Alpha);
	const int32 Order[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
	TArray<FCanvasUVTri> Triangles;
	for (const auto& Triangle : Order)
	{
		FCanvasUVTri& Tri = Triangles.AddDefaulted_GetRef();
		Tri.V0_Pos = Corners[Triangle[0]];
		Tri.V1_Pos = Corners[Triangle[1]];
		Tri.V2_Pos = Corners[Triangle[2]];
		Tri.V0_UV = PictureCorners[Triangle[0]];
		Tri.V1_UV = PictureCorners[Triangle[1]];
		Tri.V2_UV = PictureCorners[Triangle[2]];
		Tri.V0_Color = Tint;
		Tri.V1_Color = Tint;
		Tri.V2_Color = Tint;
	}

	FCanvasTriangleItem Picture(Triangles, Resource);
	Picture.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Picture);
}

void AVaelHUD::DrawMapMarkers(const FMapView& View, const TArray<const AVaelPlayerController*>& PlayerControllers, float MarkerScale, const FBox2D* Clip)
{
	const float S = UiScale * MarkerScale;
	const FLinearColor Outline = Rgb(13, 9, 10, 230);
	const auto IsInside = [Clip](const FVector2D& Point, float Margin)
	{
		return Clip == nullptr || (Point.X >= Clip->Min.X + Margin && Point.X <= Clip->Max.X - Margin && Point.Y >= Clip->Min.Y + Margin && Point.Y <= Clip->Max.Y - Margin);
	};

	// Safe camps: a green ring as wide as the camp
	for (TActorIterator<AVaelSafeZone> It(GetWorld()); It; ++It)
	{
		const FVector2D Point = View.ToScreen(FVector2D(It->GetActorLocation()));
		if (IsInside(Point, 6.0f * S))
		{
			DrawRing(Point, FMath::Max(5.0f * S, It->GetRadius() * View.PixelsPerCm), WithAlpha(MapCampColor, 0.85f), 2.0f * S);
		}
	}

	// People: small light dots, gold with a "!" when they have news
	for (TActorIterator<AVaelNpc> It(GetWorld()); It; ++It)
	{
		const FVector2D Point = View.ToScreen(FVector2D(It->GetActorLocation()));
		if (!IsInside(Point, 4.0f * S) || It->IsAsleep())
		{
			continue;
		}

		if (It->HasNews())
		{
			DrawDisc(Point, 5.0f * S, Outline);
			DrawDisc(Point, 3.5f * S, MapNewsColor);
			DrawTitle(LOCTEXT("MapNews", "!"), Point.X, Point.Y - 24.0f * S, 18.0f * S, MapNewsColor, 0.5f);
		}
		else
		{
			DrawDisc(Point, 3.5f * S, Outline);
			DrawDisc(Point, 2.5f * S, BoneColor);
		}
	}

	// Players: arrows in their colours pointing where they look; on the mini map kept at the rim when they are outside it
	const AVaelGameMode* GameMode = GetWorld()->GetAuthGameMode<AVaelGameMode>();
	for (const AVaelPlayerController* PlayerController : PlayerControllers)
	{
		const APawn* Pawn = PlayerController->GetPawn();
		if (Pawn == nullptr)
		{
			continue;
		}

		const FVector2D Feet(Pawn->GetActorLocation());
		FVector2D Point = View.ToScreen(Feet);
		if (Clip != nullptr)
		{
			Point.X = FMath::Clamp(Point.X, Clip->Min.X + 8.0f * S, Clip->Max.X - 8.0f * S);
			Point.Y = FMath::Clamp(Point.Y, Clip->Min.Y + 8.0f * S, Clip->Max.Y - 8.0f * S);
		}

		const FVector2D Forward = (View.ToScreen(Feet + FVector2D(Pawn->GetActorForwardVector()) * 100.0f) - View.ToScreen(Feet)).GetSafeNormal();
		const FVector2D Side(-Forward.Y, Forward.X);
		const FLinearColor Color = GameMode != nullptr ? GameMode->GetPlayerColor(PlayerController->GetPlayerSlot()) : BoneColor;
		const float Half = 9.0f * S;
		const float Rim = 2.0f * S;
		DrawPolygon({ Point + Forward * (Half + Rim), Point - Forward * (Half * 0.7f + Rim) + Side * (Half + Rim), Point - Forward * (Half * 0.7f + Rim) - Side * (Half + Rim) }, Outline);
		DrawPolygon({ Point + Forward * Half, Point - Forward * Half * 0.7f + Side * Half, Point - Forward * Half * 0.7f - Side * Half }, Color);
	}
}

float AVaelHUD::DrawMiniMap(const TArray<const AVaelPlayerController*>& PlayerControllers, float Top)
{
	const UVaelWorldMap* Map = GetLevelMap();
	if (Map == nullptr)
	{
		return Top;
	}

	const UVaelUISettings* Settings = UVaelUISettings::Get();
	const float S = UiScale;
	const float Size = Settings->MiniMapSize * S;
	const float Left = Canvas->ClipX - Size - 16.0f * S;

	// Centred on the middle of the group, like the shared camera
	FVector2D Center = FVector2D::ZeroVector;
	int32 NumPlayers = 0;
	for (const AVaelPlayerController* PlayerController : PlayerControllers)
	{
		if (const APawn* Pawn = PlayerController->GetPawn())
		{
			Center += FVector2D(Pawn->GetActorLocation());
			++NumPlayers;
		}
	}
	if (NumPlayers == 0)
	{
		return Top;
	}
	Center /= NumPlayers;

	const FVector2D Origin(Left + Size * 0.5f, Top + Size * 0.5f);
	const FMapView View = MakeMapView(Center, Origin, Size * 0.5f / Settings->MiniMapRange);

	DrawBox(Left - 4.0f * S, Top - 4.0f * S, Size + 8.0f * S, Size + 8.0f * S, Rgb(13, 9, 10, 220));
	const FVector2D Corners[4] = { FVector2D(Left, Top), FVector2D(Left + Size, Top), FVector2D(Left + Size, Top + Size), FVector2D(Left, Top + Size) };
	DrawMapPicture(View, Corners, 1.0f);
	if (Map->bFogOfWar && FogTexture != nullptr)
	{
		DrawMapPicture(View, Corners, 1.0f, FogTexture);
	}
	DrawFrame(Left, Top, Size, Size, RimColor, 2.0f * S);
	DrawFrame(Left - 4.0f * S, Top - 4.0f * S, Size + 8.0f * S, Size + 8.0f * S, Rgb(42, 31, 25), 1.0f * S);

	const FBox2D Clip(FVector2D(Left, Top), FVector2D(Left + Size, Top + Size));
	DrawMapMarkers(View, PlayerControllers, 1.0f, &Clip);

	// North on the rim: the map turns with the camera
	const FVector2D NorthDirection = (View.ToScreen(Center + FVector2D(0.0f, -1000.0f)) - Origin).GetSafeNormal();
	const float Reach = (Size * 0.5f - 11.0f * S) / FMath::Max(FMath::Abs(NorthDirection.X), FMath::Abs(NorthDirection.Y));
	const FVector2D North = Origin + NorthDirection * Reach;
	DrawDisc(North, 9.0f * S, Rgb(13, 9, 10, 230));
	DrawTitle(LOCTEXT("MapNorth", "N"), North.X, North.Y - 9.0f * S, 16.0f * S, EmberColor, 0.5f);

	// Which button opens the whole map
	DrawLabel(FText::Format(LOCTEXT("MiniMapHint", "{0}: Karte"), GetMapButtonName(PlayerControllers[0]->GetInputGlyphs())),
		Left + Size - 6.0f * S, Top + Size - 22.0f * S, 14.0f * S, WithAlpha(BoneColor, 0.85f), 1.0f);

	return Top + Size + 4.0f * S;
}

void AVaelHUD::DrawBigMap(const AVaelPlayerController* PlayerController, const TArray<const AVaelPlayerController*>& PlayerControllers)
{
	const UVaelWorldMap* Map = GetLevelMap();
	if (Map == nullptr)
	{
		return;
	}

	const float S = UiScale;
	DrawBox(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, Rgb(9, 6, 7, 170));

	// A large panel; the land in it turned like the camera and the mini map, as big as the panel allows
	const float MapPanelHeight = Canvas->ClipY * UVaelUISettings::Get()->BigMapScreenShare;
	const float MapPanelWidth = FMath::Min(Canvas->ClipX - 64.0f * S, MapPanelHeight * 1.6f);
	const FVector2D PanelMin((Canvas->ClipX - MapPanelWidth) * 0.5f, (Canvas->ClipY - MapPanelHeight) * 0.5f + 14.0f * S);
	const FVector2D PanelMax = PanelMin + FVector2D(MapPanelWidth, MapPanelHeight);

	// The painted world map, when the level map has one; otherwise the terrain picture turned like the camera
	if (Map->HasPaintedMap() && PaintedMapOwner != Map)
	{
		PaintedMapOwner = Map;
		PaintedMapPicture = VaelAssets::LoadOptional(Map->PaintedPicture);
	}
	UTexture2D* Painted = Map->HasPaintedMap() ? PaintedMapPicture.Get() : nullptr;
	if (Painted != nullptr)
	{
		DrawPaintedBigMap(PlayerController, PlayerControllers, Map, Painted, PanelMin, PanelMax);
	}
	else
	{
	const bool bHasFocus = Map->FocusMax.X > Map->FocusMin.X && Map->FocusMax.Y > Map->FocusMin.Y;
	const FVector2D FocusMin = bHasFocus ? Map->FocusMin : Map->WorldMin;
	const FVector2D FocusMax = bHasFocus ? Map->FocusMax : Map->WorldMin + FVector2D(Map->WorldSize);
	const FVector2D PanelCenter = (PanelMin + PanelMax) * 0.5f;
	FMapView View = MakeMapView((FocusMin + FocusMax) * 0.5f, PanelCenter, 1.0f);
	FVector2D Extent = FVector2D::ZeroVector;
	for (const FVector2D& Corner : { FocusMin, FVector2D(FocusMax.X, FocusMin.Y), FocusMax, FVector2D(FocusMin.X, FocusMax.Y) })
	{
		Extent = FVector2D::Max(Extent, (View.ToScreen(Corner) - PanelCenter).GetAbs());
	}
	View.PixelsPerCm = FMath::Min((MapPanelWidth * 0.5f - 12.0f * S) / FMath::Max(Extent.X, 1.0f), (MapPanelHeight * 0.5f - 12.0f * S) / FMath::Max(Extent.Y, 1.0f));

	DrawBox(PanelMin.X - 6.0f * S, PanelMin.Y - 6.0f * S, MapPanelWidth + 12.0f * S, MapPanelHeight + 12.0f * S, Rgb(13, 9, 10, 235));
	const FVector2D Corners[4] = { PanelMin, FVector2D(PanelMax.X, PanelMin.Y), PanelMax, FVector2D(PanelMin.X, PanelMax.Y) };
	DrawMapPicture(View, Corners, 1.0f);
	if (Map->bFogOfWar && FogTexture != nullptr)
	{
		DrawMapPicture(View, Corners, 1.0f, FogTexture);
	}
	DrawFrame(PanelMin.X, PanelMin.Y, MapPanelWidth, MapPanelHeight, RimColor, 2.0f * S);
	const UVaelProgressSubsystem* Progress = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UVaelProgressSubsystem>() : nullptr;
	DrawFrame(PanelMin.X - 6.0f * S, PanelMin.Y - 6.0f * S, MapPanelWidth + 12.0f * S, MapPanelHeight + 12.0f * S, Rgb(42, 31, 25), 1.0f * S);

	// Names of the areas and places: areas large and bright, places small and a little dimmer.
	// The big names first; a smaller one that would overlap a name already written moves below it.
	const FBox2D Clip(PanelMin, PanelMax);
	TArray<const FVaelMapLabel*> Labels;
	for (const FVaelMapLabel& Label : Map->Labels)
	{
		// Under the fog only the names of the great areas
		if (Label.Size >= 2 || Progress == nullptr || Progress->GetRevealed(Map, Label.Location) > 0.3f)
		{
			Labels.Add(&Label);
		}
	}
	Labels.StableSort([](const FVaelMapLabel& A, const FVaelMapLabel& B) { return A.Size > B.Size; });
	TArray<FBox2D> Written;
	for (const FVaelMapLabel* Label : Labels)
	{
		const FVector2D Point = View.ToScreen(Label->Location);
		if (!Clip.IsInside(Point))
		{
			continue;
		}

		const float Height = (Label->Size >= 2 ? 32.0f : Label->Size == 1 ? 24.0f : 16.0f) * S;
		float HalfWidth = 0.0f;
		{
			TGuardValue<bool> TitleGuard(bTitleText, true);
			HalfWidth = MeasureLabel(Label->Name, Height) * 0.5f;
		}
		FBox2D Box(FVector2D(Point.X - HalfWidth, Point.Y - Height * 0.5f), FVector2D(Point.X + HalfWidth, Point.Y + Height * 0.6f));
		for (const FBox2D& Other : Written)
		{
			if (Box.Intersect(Other))
			{
				Box = Box.ShiftBy(FVector2D(0.0f, Other.Max.Y - Box.Min.Y + 2.0f * S));
			}
		}
		Written.Add(Box);
		DrawTitle(Label->Name, Point.X, Box.Min.Y, Height, Label->Size == 0 ? WithAlpha(MapNameColor, 0.85f) : MapNameColor, 0.5f);
	}

	DrawMapMarkers(View, PlayerControllers, 1.25f, &Clip);

	// Found camps: a fire to travel to, the chosen one ringed
	const TArray<FVaelMapLabel> Camps = Progress != nullptr ? Progress->GetFoundCamps(Map) : TArray<FVaelMapLabel>();
	for (int32 Index = 0; Index < Camps.Num(); ++Index)
	{
		const FVector2D Point = View.ToScreen(Camps[Index].Location);
		if (!Clip.IsInside(Point))
		{
			continue;
		}
		const bool bChosen = Index == PlayerController->GetMapCampSelection();
		DrawDisc(Point, (bChosen ? 11.0f : 8.0f) * S, Rgb(13, 9, 10, 235));
		DrawDisc(Point, (bChosen ? 8.0f : 6.0f) * S, bChosen ? EmberColor : WithAlpha(EmberColor, 0.75f));
		DrawDisc(Point + FVector2D(0.0f, -2.0f * S), 2.5f * S, Rgb(255, 230, 170));
		if (bChosen)
		{
			DrawRing(Point, 16.0f * S, EmberColor, 2.0f * S);
			DrawTitle(Camps[Index].Name, Point.X, Point.Y + 18.0f * S, 20.0f * S, EmberColor, 0.5f);
		}
	}
	if (Camps.Num() > 0)
	{
		DrawLabel(LOCTEXT("BigMapTravel", "Hoch/Runter: Lager wählen · Bestätigen: dorthin reisen"),
			PanelMin.X, PanelMin.Y - 30.0f * S, 17.0f * S, WithAlpha(EmberColor, 0.9f), 0.0f);
	}
	}

	// Die Waage of the region and of the player, on a dark strip at the foot of the map
	if (const AVaelRegion* MapRegion = PlayerController->GetPawn() != nullptr ? AVaelRegion::GetRegionAt(GetWorld(), PlayerController->GetPawn()->GetActorLocation()) : nullptr)
	{
		const float StripW = FMath::Min(MapPanelWidth - 24.0f * S, 760.0f * S);
		const float StripX = PanelMin.X + 12.0f * S;
		const float StripY = PanelMax.Y - 62.0f * S;
		DrawBox(StripX - 8.0f * S, StripY - 8.0f * S, StripW + 16.0f * S, 58.0f * S, Rgb(13, 9, 10, 215));
		const UVaelBalanceSubsystem* MapBalance = UVaelBalanceSubsystem::Get(this);
		const float Half = (StripW - 24.0f * S) * 0.5f;
		DrawBalanceBar(FText::Format(LOCTEXT("MapBalanceRegion", "Waage: {0}"), MapRegion->GetRegionName()), MapRegion->GetCorruption(), StripX, StripY, Half, 8.0f * S, 0.0f, 0.0f,
			MapBalance != nullptr && MapRegion->GetRegionName().ToString() == UVaelBalanceSubsystem::RefugiumRegion ? MapBalance->GetRefugiumDrift() : 0.0f);
		DrawPlayerBalance(PlayerController->GetPawn(), LOCTEXT("MapBalanceSelf", "Deine Waage"), StripX + Half + 24.0f * S, StripY, Half);
	}

	DrawTitle(Map->Title, Canvas->ClipX * 0.5f, PanelMin.Y - 50.0f * S, 38.0f * S, BoneColor, 0.5f);
	DrawLabel(FText::Format(LOCTEXT("BigMapClose", "{0}: Karte schließen"), GetMapButtonName(PlayerController->GetInputGlyphs())),
		PanelMax.X, PanelMin.Y - 30.0f * S, 17.0f * S, BoneColor, 1.0f);
}

void AVaelHUD::DrawPaintedBigMap(const AVaelPlayerController* PlayerController, const TArray<const AVaelPlayerController*>& PlayerControllers,
	const UVaelWorldMap* Map, UTexture2D* Painted, const FVector2D& PanelMin, const FVector2D& PanelMax)
{
	const float S = UiScale;
	const FTexture* Resource = Painted->GetResource();
	if (Resource == nullptr)
	{
		return;
	}

	// The painted sheet as large as the panel allows, north up
	const FVector2D PanelSize = PanelMax - PanelMin;
	const float Aspect = Painted->GetSizeY() > 0 ? static_cast<float>(Painted->GetSizeX()) / Painted->GetSizeY() : 1.0f;
	const float Height = FMath::Min(PanelSize.Y, PanelSize.X / Aspect);
	const FVector2D SheetSize(Height * Aspect, Height);
	const FVector2D SheetMin = (PanelMin + PanelMax - SheetSize) * 0.5f;
	const auto ToScreen = [Map, SheetMin, SheetSize](const FVector2D& World)
	{
		return SheetMin + Map->WorldToPainted(World) * SheetSize;
	};

	DrawBox(SheetMin.X - 6.0f * S, SheetMin.Y - 6.0f * S, SheetSize.X + 12.0f * S, SheetSize.Y + 12.0f * S, Rgb(13, 9, 10, 235));
	FCanvasTileItem Sheet(SheetMin, Resource, SheetSize, FLinearColor::White);
	Sheet.BlendMode = SE_BLEND_Opaque;
	Canvas->DrawItem(Sheet);
	// The fog bent onto the painting: dark ash where the group has not been yet
	if (Map->bFogOfWar && PaintedFogTexture != nullptr && PaintedFogTexture->GetResource() != nullptr)
	{
		FCanvasTileItem Fog(SheetMin, PaintedFogTexture->GetResource(), SheetSize, FLinearColor::White);
		Fog.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Fog);
	}
	DrawFrame(SheetMin.X, SheetMin.Y, SheetSize.X, SheetSize.Y, RimColor, 2.0f * S);
	const FBox2D Clip(SheetMin, SheetMin + SheetSize);

	// Names: the great areas always, the rest once the group has been there; smaller ones move below bigger ones they would cover
	const UVaelProgressSubsystem* Progress = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UVaelProgressSubsystem>() : nullptr;
	TArray<const FVaelMapLabel*> Labels;
	for (const FVaelMapLabel& Label : Map->Labels)
	{
		if (Label.Size >= 2 || !Map->bFogOfWar || Progress == nullptr || Progress->GetRevealed(Map, Label.Location) > 0.3f)
		{
			Labels.Add(&Label);
		}
	}
	Labels.StableSort([](const FVaelMapLabel& A, const FVaelMapLabel& B) { return A.Size > B.Size; });
	TArray<FBox2D> Written;
	for (const FVaelMapLabel* Label : Labels)
	{
		const FVector2D Point = ToScreen(Label->Location);
		if (!Clip.IsInside(Point))
		{
			continue;
		}
		const float TextHeight = (Label->Size >= 2 ? 30.0f : Label->Size == 1 ? 21.0f : 15.0f) * S;
		float HalfWidth = 0.0f;
		{
			TGuardValue<bool> TitleGuard(bTitleText, true);
			HalfWidth = MeasureLabel(Label->Name, TextHeight) * 0.5f;
		}
		FBox2D Box(FVector2D(Point.X - HalfWidth, Point.Y - TextHeight * 0.5f), FVector2D(Point.X + HalfWidth, Point.Y + TextHeight * 0.6f));
		for (const FBox2D& Other : Written)
		{
			if (Box.Intersect(Other))
			{
				Box = Box.ShiftBy(FVector2D(0.0f, Other.Max.Y - Box.Min.Y + 2.0f * S));
			}
		}
		Written.Add(Box);
		// Dark ink on the light parchment
		const FLinearColor Ink = Label->Size >= 2 ? Rgb(52, 30, 22) : Label->Size == 1 ? Rgb(44, 32, 26) : Rgb(44, 32, 26, 215);
		DrawTitle(Label->Name, Point.X, Box.Min.Y, TextHeight, Ink, 0.5f);
	}

	// Found camps: a fire to travel to, the chosen one ringed
	const TArray<FVaelMapLabel> Camps = Progress != nullptr ? Progress->GetFoundCamps(Map) : TArray<FVaelMapLabel>();
	for (int32 Index = 0; Index < Camps.Num(); ++Index)
	{
		const FVector2D Point = ToScreen(Camps[Index].Location);
		if (!Clip.IsInside(Point))
		{
			continue;
		}
		const bool bChosen = Index == PlayerController->GetMapCampSelection();
		DrawDisc(Point, (bChosen ? 11.0f : 8.0f) * S, Rgb(13, 9, 10, 235));
		DrawDisc(Point, (bChosen ? 8.0f : 6.0f) * S, bChosen ? EmberColor : WithAlpha(EmberColor, 0.75f));
		DrawDisc(Point + FVector2D(0.0f, -2.0f * S), 2.5f * S, Rgb(255, 230, 170));
		if (bChosen)
		{
			DrawRing(Point, 16.0f * S, EmberColor, 2.0f * S);
			DrawBox(Point.X - MeasureLabel(Camps[Index].Name, 20.0f * S) * 0.5f - 6.0f * S, Point.Y + 17.0f * S, MeasureLabel(Camps[Index].Name, 20.0f * S) + 12.0f * S, 26.0f * S, Rgb(13, 9, 10, 200));
			DrawTitle(Camps[Index].Name, Point.X, Point.Y + 18.0f * S, 20.0f * S, EmberColor, 0.5f);
		}
	}
	if (Camps.Num() > 0)
	{
		DrawLabel(LOCTEXT("BigMapTravel", "Hoch/Runter: Lager wählen · Bestätigen: dorthin reisen"),
			PanelMin.X, PanelMin.Y - 30.0f * S, 17.0f * S, WithAlpha(EmberColor, 0.9f), 0.0f);
	}

	// Players: arrows in their colours, pointing where they look on the bent map
	const AVaelGameMode* GameMode = GetWorld()->GetAuthGameMode<AVaelGameMode>();
	const FLinearColor Outline = Rgb(13, 9, 10, 230);
	for (const AVaelPlayerController* Other : PlayerControllers)
	{
		const APawn* Pawn = Other->GetPawn();
		if (Pawn == nullptr)
		{
			continue;
		}
		// Kept on painted land: where the painted coast differs from the terrain the arrow waits at the nearest shore
		const FVector2D Feet(Pawn->GetActorLocation());
		const FVector2D Point = SheetMin + Map->SnapToPaintedLand(Map->WorldToPainted(Feet)) * SheetSize;
		const FVector2D Forward = (ToScreen(Feet + FVector2D(Pawn->GetActorForwardVector()) * 2000.0f) - ToScreen(Feet)).GetSafeNormal();
		const FVector2D Side(-Forward.Y, Forward.X);
		const FLinearColor Color = GameMode != nullptr ? GameMode->GetPlayerColor(Other->GetPlayerSlot()) : BoneColor;
		const float Half = 11.0f * S;
		const float Rim = 2.0f * S;
		DrawPolygon({ Point + Forward * (Half + Rim), Point - Forward * (Half * 0.7f + Rim) + Side * (Half + Rim), Point - Forward * (Half * 0.7f + Rim) - Side * (Half + Rim) }, Outline);
		DrawPolygon({ Point + Forward * Half, Point - Forward * Half * 0.7f + Side * Half, Point - Forward * Half * 0.7f - Side * Half }, Color);
	}
}

FText AVaelHUD::GetMapButtonName(EVaelInputGlyphs Glyphs)
{
	switch (Glyphs)
	{
	case EVaelInputGlyphs::Keyboard: return LOCTEXT("MapKeyboard", "M");
	case EVaelInputGlyphs::PlayStation: return LOCTEXT("MapPlayStation", "Create");
	default: return LOCTEXT("MapXbox", "Ansicht");
	}
}

#undef LOCTEXT_NAMESPACE
