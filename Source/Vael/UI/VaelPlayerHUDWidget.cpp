// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/VaelPlayerHUDWidget.h"
#include "Misc/App.h"
#include "Floromant/VaelSymbiosis.h"
#include "Engineer/VaelEngineerComponent.h"
#include "Engineer/VaelEngineerGear.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Floromant/VaelFloromantComponent.h"
#include "Floromant/VaelFireLimb.h"
#include "Floromant/VaelAdernbaum.h"
#include "Floromant/VaelFloromantSettings.h"
#include "Floromant/VaelPlantArmComponent.h"
#include "Floromant/VaelPlantArmData.h"
#include "Framework/Application/SlateApplication.h"
#include "Items/VaelMaterialBag.h"
#include "Magic/VaelElementComponent.h"
#include "Magic/VaelEnvironmentStatics.h"
#include "Magic/VaelFormula.h"
#include "Magic/VaelGrimoireSubsystem.h"
#include "Magic/VaelMagicSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Player/VaelCharacter.h"
#include "Player/VaelPlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "VaelAssets.h"

#define LOCTEXT_NAMESPACE "VaelPlayerHUD"

namespace
{
	/** Folder of the shared pictures and materials, made by Scripts/CreateHudKit.py */
	const TCHAR* HudFolder = TEXT("/Game/Vael/UI/HUD");

	template<typename T>
	TSoftObjectPtr<T> HudAsset(const FString& Name, const FString& SubFolder = FString())
	{
		const FString Folder = SubFolder.IsEmpty() ? FString(HudFolder) : FString(HudFolder) / SubFolder;
		return TSoftObjectPtr<T>(FSoftObjectPath(FString::Printf(TEXT("%s/%s.%s"), *Folder, *Name, *Name)));
	}

	/** Layout of the panel in design pixels, from its top left corner */
	constexpr float FrameTop = 28.0f;
	constexpr float VesselSize = 182.0f;
	constexpr float ClawSize = 178.0f;
	const FVector2f LifeCenter(94.0f, 132.0f);
	const FVector2f ClassCenter(786.0f, 132.0f);
	constexpr float SlotSize = 76.0f;
	constexpr float SlotGap = 6.0f;
	constexpr float SlotTop = 116.0f;
	constexpr float StripTop = 92.0f;
	constexpr float TailLeft = 206.0f;
	constexpr float TailRight = 664.0f;
	constexpr float TailTop = 212.0f;
	constexpr float TailHeight = 14.0f;
	constexpr float CornerSize = 34.0f;

	/** Painted vessels are rendered a little larger than their mask, with room for the claw; see Tools/HUD/vael_hud_gemalt.py */
	constexpr float VesselPictureScale = 1.16f;

	/** The awakened Nid slot beats like a heart: seconds of one beat and how dark it gets between them */
	constexpr float NidBeatSeconds = 2.6f;
	constexpr float NidBeatDim = 0.66f;
	/** At full corruption the heart races: seconds of one beat, how dark between beats, how bright and swollen at the peak */
	constexpr float NidBeatSecondsCorrupt = 1.6f;
	constexpr float NidBeatDimCorrupt = 0.45f;
	constexpr float NidBeatPeakCorrupt = 1.6f;
	constexpr float NidSwell = 0.04f;
	constexpr float NidSwellCorrupt = 0.1f;
	/** How far the veins already reach out of the awakened Nid slot without any corruption (share of their length) */
	constexpr float NidAwakenedReach = 0.4f;
	constexpr float NidHeartAwakenedReach = 0.7f;
	/** Design pixels of the wreath of veins around the Nid slot (texture T_HUD_Adern_Herz, rim at about 40 from its middle) */
	constexpr float NidHeartSize = 130.0f;
	/** Corruption at which the veins seize the slots beside the Nid slot, how much later each slot farther away, and over how much
	 *  corruption one grip grows closed */
	constexpr float NidGripFirst = 0.1f;
	constexpr float NidGripStep = 0.15f;
	constexpr float NidGripSpread = 0.3f;
	/** Design pixels of a slot grip (T_HUD_Adern_Griff_A/B, 100 around the middle of the slot) */
	constexpr float SlotGripSize = 100.0f;
	/** Round grips (T_HUD_Adern_Ring, ring at 0.3 of its size): dodge, the three menus, potion; when each is seized */
	constexpr float RoundGripDelays[] = { 0.2f, 0.35f, 0.42f, 0.49f, 0.7f };
	constexpr float RoundGripRing = 0.3f;

	/** Margin to the edge of the screen and between stacked panels */
	constexpr float ScreenMargin = 20.0f;
	constexpr float StackGap = 12.0f;

	/** Slate font sizes are points at 96 dpi: a size of 0.75 per pixel of height */
	constexpr float PointsPerPixel = 0.75f;

	/** Material parameters */
	const FName FillParameter(TEXT("Fill"));
	const FName FillTopParameter(TEXT("FillTop"));
	const FName RemainingParameter(TEXT("Remaining"));
	const FName CorruptionParameter(TEXT("Corruption"));
	const FName VeinReachParameter(TEXT("VeinReach"));
	const FName NidBeatParameter(TEXT("NidBeat"));
	const FName VeinsParameter(TEXT("Veins"));
	const FName LightParameter(TEXT("Light"));
	const FName ShadowParameter(TEXT("Shadow"));
	const FName TwilightParameter(TEXT("Twilight"));
	const FName GlassAmountParameter(TEXT("GlassAmount"));

	/** Colour from 8 bit sRGB values */
	FLinearColor Hex(uint8 R, uint8 G, uint8 B, uint8 A = 255)
	{
		return FLinearColor(FColor(R, G, B, A));
	}

	FSlateFontInfo MakeFont(UFontFace* Face, float PixelHeight)
	{
		if (Face == nullptr)
		{
			return FCoreStyle::GetDefaultFontStyle("Regular", FMath::RoundToInt(PixelHeight * PointsPerPixel));
		}

		TSharedRef<FCompositeFont> Composite = MakeShared<FCompositeFont>();
		FTypefaceEntry& Entry = Composite->DefaultTypeface.Fonts.Add_GetRef(FTypefaceEntry(TEXT("Regular")));
		Entry.Font = FFontData(Face);
		return FSlateFontInfo(Composite, PixelHeight * PointsPerPixel);
	}
}

UVaelPlayerHUDWidget::UVaelPlayerHUDWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	LifeVesselMaterial = HudAsset<UMaterialInterface>(TEXT("MI_HUD_Gefaess_Leben"));
	LifeVesselPicture = HudAsset<UTexture2D>(TEXT("T_HUD_Gemalt_Leben"), TEXT("Gemalt"));
	PlantWheelPicture = HudAsset<UTexture2D>(TEXT("T_HUD_Gemalt_Rad_Floromant"), TEXT("Gemalt"));
	CooldownMaterial = HudAsset<UMaterialInterface>(TEXT("M_HUD_Wisch"));
	TailMaterial = HudAsset<UMaterialInterface>(TEXT("MI_HUD_Schwanz"));
	VeinHeartMaterial = HudAsset<UMaterialInterface>(TEXT("M_HUD_Adern_Herz"));
	SlotGripFromRight = HudAsset<UTexture2D>(TEXT("T_HUD_Adern_Griff_A"), TEXT("Formen"));
	SlotGripFromLeft = HudAsset<UTexture2D>(TEXT("T_HUD_Adern_Griff_B"), TEXT("Formen"));
	RoundGrip = HudAsset<UTexture2D>(TEXT("T_HUD_Adern_Ring"), TEXT("Formen"));
	MedallionMaterial = HudAsset<UMaterialInterface>(TEXT("MI_HUD_Medaillon"));
	BadgeMaterial = HudAsset<UMaterialInterface>(TEXT("MI_HUD_Abzeichen"));
	ClawTexture = HudAsset<UTexture2D>(TEXT("T_HUD_Klaue"), TEXT("Formen"));
	ClawThornsTexture = HudAsset<UTexture2D>(TEXT("T_HUD_Klaue_Dornen"), TEXT("Formen"));
	DragonHeadTexture = HudAsset<UTexture2D>(TEXT("T_HUD_Drachenkopf"), TEXT("Formen"));
	PathTextures[0] = HudAsset<UTexture2D>(TEXT("T_HUD_Weg_Licht"), TEXT("Formen"));
	PathTextures[1] = HudAsset<UTexture2D>(TEXT("T_HUD_Weg_Schatten"), TEXT("Formen"));
	PathTextures[2] = HudAsset<UTexture2D>(TEXT("T_HUD_Weg_Zwielicht"), TEXT("Formen"));
	PotionIcon = HudAsset<UTexture2D>(TEXT("T_Symbol_Trank"), TEXT("Symbole"));
	DodgeIcon = HudAsset<UTexture2D>(TEXT("T_Symbol_Ausweichen"), TEXT("Symbole"));
	SeedIcon = HudAsset<UTexture2D>(TEXT("T_Symbol_Saat"), TEXT("Symbole"));
	KeimpelzBarMaterial = HudAsset<UMaterialInterface>(TEXT("MI_HUD_Pelz"));
	MenuIcons[0] = HudAsset<UTexture2D>(TEXT("T_Symbol_Adernbaum"), TEXT("Symbole"));
	MenuIcons[1] = HudAsset<UTexture2D>(TEXT("T_Symbol_Rezeptbuch"), TEXT("Symbole"));
	MenuIcons[2] = HudAsset<UTexture2D>(TEXT("T_Symbol_Karte"), TEXT("Symbole"));
	MageHudPicture = HudAsset<UTexture2D>(TEXT("T_HUD_Tripo_Magier_HUD"), TEXT("Gemalt"));
	MageHudMask = HudAsset<UTexture2D>(TEXT("T_HUD_Tripo_Magier_Maske"), TEXT("Gemalt"));
	MageHudVeins = HudAsset<UTexture2D>(TEXT("T_HUD_Tripo_Magier_Adern"), TEXT("Gemalt"));
	MageDragonHead = HudAsset<UTexture2D>(TEXT("T_HUD_Tripo_Magier_Drachenkopf"), TEXT("Gemalt"));
	MagePotionPicture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/Vael/Items/Icons/Bilder/T_Icon_Heiltrank.T_Icon_Heiltrank")));
	WhiteTexture = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture")));
	TitleFontFace = TSoftObjectPtr<UFontFace>(FSoftObjectPath(TEXT("/Game/Vael/UI/Fonts/AlmendraSC-Regular.AlmendraSC-Regular")));
	LabelFontFace = TSoftObjectPtr<UFontFace>(FSoftObjectPath(TEXT("/Game/Vael/UI/Fonts/Almendra-Regular.Almendra-Regular")));
	TextFontFace = TSoftObjectPtr<UFontFace>(FSoftObjectPath(TEXT("/Game/Vael/UI/Fonts/AlegreyaSans-Regular.AlegreyaSans-Regular")));
	TextBoldFontFace = TSoftObjectPtr<UFontFace>(FSoftObjectPath(TEXT("/Game/Vael/UI/Fonts/AlegreyaSans-Bold.AlegreyaSans-Bold")));
	GroundColor = Hex(0x15, 0x12, 0x0F);
	TextColor = Hex(0xE9, 0xDF, 0xCC);
}

bool UVaelPlayerHUDWidget::ShowFireArt(const UVaelFloromantComponent* Floromant, EVaelArtKey Key, FSlotState& State, float& Total)
{
	const UVaelFireLimbComponent* Limb = Floromant != nullptr ? Floromant->FindFireLimb() : nullptr;
	const TOptional<EVaelFireArt> Art = Limb != nullptr ? Limb->GetArtOn(Key) : TOptional<EVaelFireArt>();
	if (!Art.IsSet())
	{
		return false;
	}
	if (Art.GetValue() == EVaelFireArt::Flames)
	{
		State.Name = NSLOCTEXT("VaelPlayerHUD", "FlamesSlot", "Flammenwerfer");
		State.bLit = Limb->IsBreathing();
	}
	else
	{
		State.Name = NSLOCTEXT("VaelPlayerHUD", "BarkSlot", "Glutrinde");
		State.bLit = Limb->HasBark();
		// While it stands the wipe shows how much is broken off, after it the seconds until it can grow again
		State.bNoSeconds = Limb->HasBark();
		State.CooldownLeft = Limb->HasBark() ? 1.0f - Limb->GetBarkFraction() : Limb->GetBarkCooldown();
		Total = Limb->HasBark() ? 1.0f : UVaelFloromantSettings::Get()->BarkCooldown;
	}
	return true;
}

FName UVaelPlayerHUDWidget::ShowSlot(const UVaelFloromantComponent* Floromant, EVaelArtKey Key, FSlotState& State, float& Total)
{
	const FName Knot = Floromant != nullptr ? Floromant->GetAdernbaum()->GetSlot(Key) : NAME_None;
	if (Knot.IsNone())
	{
		State.bDim = true;
		State.bNoSeconds = true;
		return Knot;
	}
	const int32 Index = UVaelAdernbaumComponent::Find(Knot);
	State.Name = FText::FromString(UVaelAdernbaumComponent::Node(Index).Name);
	if (Knot == TEXT("F_st0"))
	{
		State.bLit = Floromant->IsRooted();
	}
	else if (Knot == TEXT("F_st1") || Knot == TEXT("F_st2") || Knot == TEXT("E_st0"))
	{
		const EVaelHUDAbility Ability = Knot == TEXT("F_st1") ? EVaelHUDAbility::RootGrip : Knot == TEXT("F_st2") ? EVaelHUDAbility::RootLeap : EVaelHUDAbility::WingLeap;
		State.CooldownLeft = Floromant->GetCooldownLeft(Ability);
		Total = Floromant->GetCooldownDuration(Ability);
	}
	return Knot;
}

void UVaelPlayerHUDWidget::SetPlayer(AVaelPlayerController* InPlayer)
{
	Player = InPlayer;
}

void UVaelPlayerHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	SetVisibility(ESlateVisibility::HitTestInvisible);
	BuildFonts();

	// Shared pictures, loaded once so painting only looks them up
	for (const TSoftObjectPtr<UTexture2D>& Texture : { LifeVesselPicture, PlantWheelPicture, ClawTexture, ClawThornsTexture, DragonHeadTexture, PathTextures[0], PathTextures[1], PathTextures[2],
		PotionIcon, DodgeIcon, SeedIcon, MenuIcons[0], MenuIcons[1], MenuIcons[2], MageHudPicture, WhiteTexture, MageDragonHead, MagePotionPicture })
	{
		GetTextureBrush(Texture);
	}

	if (UMaterialInterface* Life = VaelAssets::LoadOptional(LifeVesselMaterial))
	{
		LifeVesselInstance = UMaterialInstanceDynamic::Create(Life, this);
		SetMaterialBrush(LifeVesselBrush, LifeVesselInstance);

		// The painted glass lies over the liquid: the drawn glass steps back
		if (FindTextureBrush(LifeVesselPicture) != nullptr)
		{
			LifeVesselInstance->SetScalarParameterValue(GlassAmountParameter, 0.0f);
		}
	}
	if (UMaterialInterface* Tail = VaelAssets::LoadOptional(TailMaterial))
	{
		TailInstance = UMaterialInstanceDynamic::Create(Tail, this);
		SetMaterialBrush(TailBrush, TailInstance);
	}
	SetMaterialBrush(MedallionBrush, VaelAssets::LoadOptional(MedallionMaterial));
	SetMaterialBrush(BadgeBrush, VaelAssets::LoadOptional(BadgeMaterial));

	if (UMaterialInterface* Wipe = VaelAssets::LoadOptional(CooldownMaterial))
	{
		DodgeCooldownInstance = UMaterialInstanceDynamic::Create(Wipe, this);
		SetMaterialBrush(DodgeCooldownBrush, DodgeCooldownInstance);
	}
	if (UMaterialInterface* Pelt = VaelAssets::LoadOptional(KeimpelzBarMaterial))
	{
		KeimpelzBarInstance = UMaterialInstanceDynamic::Create(Pelt, this);
		SetMaterialBrush(KeimpelzBarBrush, KeimpelzBarInstance);
	}
	if (UMaterialInterface* Heart = VaelAssets::LoadOptional(VeinHeartMaterial))
	{
		VeinHeartInstance = UMaterialInstanceDynamic::Create(Heart, this);
		SetMaterialBrush(VeinHeartBrush, VeinHeartInstance);

		UTexture2D* Ring = VaelAssets::LoadOptional(RoundGrip);
		RoundGripBrushes.SetNum(UE_ARRAY_COUNT(RoundGripDelays));
		for (FSlateBrush& Brush : RoundGripBrushes)
		{
			UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Heart, this);
			Instance->SetTextureParameterValue(VeinsParameter, Ring);
			RoundGripInstances.Add(Instance);
			SetMaterialBrush(Brush, Instance);
		}
	}
}

void UVaelPlayerHUDWidget::BuildFonts()
{
	UFontFace* Title = VaelAssets::LoadOptional(TitleFontFace);
	UFontFace* Text = VaelAssets::LoadOptional(TextFontFace);
	UFontFace* Bold = VaelAssets::LoadOptional(TextBoldFontFace);
	UFontFace* Label = VaelAssets::LoadOptional(LabelFontFace);
	for (UFontFace* Face : { Title, Text, Bold, Label })
	{
		if (Face != nullptr)
		{
			LoadedResources.Add(Face);
		}
	}

	TitleFont = MakeFont(Title, 30.0f);
	LabelFont = MakeFont(Label != nullptr ? Label : Text, 18.0f);
	SmallFont = MakeFont(Text, 13.0f);
	NumberFont = MakeFont(Bold != nullptr ? Bold : Text, 18.0f);
}

void UVaelPlayerHUDWidget::SetMaterialBrush(FSlateBrush& Brush, UMaterialInterface* Material)
{
	Brush = FSlateBrush();
	if (Material != nullptr)
	{
		// the brush does not keep its material alive; without this the garbage collector takes it and painting crashes
		LoadedResources.AddUnique(Material);
		Brush.SetResourceObject(Material);
		Brush.ImageSize = FVector2D(64.0f, 64.0f);
		Brush.DrawAs = ESlateBrushDrawType::Image;
	}
}

const FSlateBrush* UVaelPlayerHUDWidget::GetTextureBrush(const TSoftObjectPtr<UTexture2D>& Texture)
{
	if (Texture.IsNull())
	{
		return nullptr;
	}

	if (const TSharedPtr<FSlateBrush>* Found = TextureBrushes.Find(Texture.ToSoftObjectPath()))
	{
		return Found->Get();
	}

	UTexture2D* Loaded = VaelAssets::LoadOptional(Texture);
	if (Loaded == nullptr)
	{
		return nullptr;
	}

	LoadedResources.Add(Loaded);
	TSharedPtr<FSlateBrush> Brush = MakeShared<FSlateBrush>();
	Brush->SetResourceObject(Loaded);
	Brush->ImageSize = FVector2D(Loaded->GetSizeX(), Loaded->GetSizeY());
	TextureBrushes.Add(Texture.ToSoftObjectPath(), Brush);
	return Brush.Get();
}

const FSlateBrush* UVaelPlayerHUDWidget::FindTextureBrush(const TSoftObjectPtr<UTexture2D>& Texture) const
{
	const TSharedPtr<FSlateBrush>* Found = TextureBrushes.Find(Texture.ToSoftObjectPath());
	return Found != nullptr ? Found->Get() : nullptr;
}

UVaelHUDClassData* UVaelPlayerHUDWidget::FindClassData(const AVaelCharacter* Character) const
{
	FString Name = PreviewClass;
	if (Name.IsEmpty())
	{
		Name = Character != nullptr && Character->IsFloromant() ? TEXT("Floromant") : Character != nullptr && Character->IsEngineer() ? TEXT("Ingenieur") : TEXT("Magier");
	}

	const FString DataPath = FString::Printf(TEXT("%s/DA_HUDKlasse_%s.DA_HUDKlasse_%s"), *UVaelUISettings::Get()->HUDClassFolder, *Name, *Name);
	return Cast<UVaelHUDClassData>(VaelAssets::LoadOptional(FSoftObjectPath(DataPath)));
}

void UVaelPlayerHUDWidget::ApplyClassData(UVaelHUDClassData* Data)
{
	ShownData = Data;
	FrameInstance = nullptr;
	ClassVesselInstance = nullptr;
	CooldownInstances.Reset();
	CooldownBrushes.Reset();
	SlotGripInstances.Reset();
	SlotGripBrushes.Reset();

	if (Data == nullptr)
	{
		return;
	}

	// The painted frame where there is one, laid into its material for the veins and the ways; the drawn one otherwise
	UTexture2D* FramePicture = VaelAssets::LoadOptional(Data->FramePicture);
	UMaterialInterface* FramePictureMaterial = VaelAssets::LoadOptional(Data->FramePictureMaterial);
	if (FramePicture != nullptr && FramePictureMaterial != nullptr)
	{
		FrameInstance = UMaterialInstanceDynamic::Create(FramePictureMaterial, this);
		FrameInstance->SetTextureParameterValue(TEXT("Picture"), FramePicture);
		if (UTexture2D* FrameMask = VaelAssets::LoadOptional(Data->FrameMask))
		{
			FrameInstance->SetTextureParameterValue(TEXT("Mask"), FrameMask);
		}
		bPaintedFrame = true;
	}
	else if (UMaterialInterface* Frame = VaelAssets::LoadOptional(Data->FrameMaterial))
	{
		FrameInstance = UMaterialInstanceDynamic::Create(Frame, this);
		bPaintedFrame = false;
	}
	SetMaterialBrush(FrameBrush, FrameInstance);

	// The mage's painted HUD goes into the same frame material, so the Nid veins creep over it from his R1 square as before
	MageFrameInstance = nullptr;
	UTexture2D* MagePicture = VaelAssets::LoadOptional(MageHudPicture);
	UTexture2D* MageMask = VaelAssets::LoadOptional(MageHudMask);
	UTexture2D* MageVeins = VaelAssets::LoadOptional(MageHudVeins);
	if (FramePictureMaterial != nullptr && MagePicture != nullptr && MageMask != nullptr && MageVeins != nullptr)
	{
		MageFrameInstance = UMaterialInstanceDynamic::Create(FramePictureMaterial, this);
		MageFrameInstance->SetTextureParameterValue(TEXT("Picture"), MagePicture);
		MageFrameInstance->SetTextureParameterValue(TEXT("Mask"), MageMask);
		MageFrameInstance->SetTextureParameterValue(TEXT("Veins"), MageVeins);
	}
	SetMaterialBrush(MageFrameBrush, MageFrameInstance);

	if (UMaterialInterface* Vessel = VaelAssets::LoadOptional(Data->VesselMaterial))
	{
		ClassVesselInstance = UMaterialInstanceDynamic::Create(Vessel, this);
		bVesselColorsKept = false;
		if (GetTextureBrush(Data->VesselPicture) != nullptr)
		{
			ClassVesselInstance->SetScalarParameterValue(GlassAmountParameter, 0.0f);
		}
	}
	SetMaterialBrush(ClassVesselBrush, ClassVesselInstance);
	GetTextureBrush(Data->SlotPicture);
	GetTextureBrush(Data->MedallionPicture);
	GetTextureBrush(Data->DragonPicture);
	GetTextureBrush(Data->DragonTailPicture);
	GetTextureBrush(Data->ScalesPicture);
	SetMaterialBrush(SlotBrush, VaelAssets::LoadOptional(Data->SlotMaterial));

	GetTextureBrush(Data->CornerOrnament);
	GetTextureBrush(Data->CenterOrnament);
	GetTextureBrush(Data->BarEnd);
	GetTextureBrush(Data->ClassIcon);

	UMaterialInterface* Wipe = VaelAssets::LoadOptional(CooldownMaterial);
	for (const FVaelHUDAbilitySlot& Ability : Data->Abilities)
	{
		GetTextureBrush(Ability.Icon);
		GetTextureBrush(Ability.Painting);
		UMaterialInstanceDynamic* Instance = Wipe != nullptr ? UMaterialInstanceDynamic::Create(Wipe, this) : nullptr;
		CooldownInstances.Add(Instance);
		SetMaterialBrush(CooldownBrushes.AddDefaulted_GetRef(), Instance);
	}

	// The veins reach every other slot from the side of the Nid slot
	const int32 NidIndex = FindNidSlot(Data);
	UMaterialInterface* Heart = VaelAssets::LoadOptional(VeinHeartMaterial);
	SlotGripBrushes.SetNum(Data->Abilities.Num());
	for (int32 Index = 0; Index < Data->Abilities.Num(); ++Index)
	{
		// Without a Nid slot (Floromant): the Nid roots come from her heart, the moth in the middle, and seize the hands
		const bool bHand = Data->Abilities[Index].Ability == EVaelHUDAbility::HandLeft || Data->Abilities[Index].Ability == EVaelHUDAbility::HandRight;
		const bool bSeizable = NidIndex != INDEX_NONE ? Index != NidIndex : bHand;
		UMaterialInstanceDynamic* Instance = Heart != nullptr && bSeizable ? UMaterialInstanceDynamic::Create(Heart, this) : nullptr;
		if (Instance != nullptr)
		{
			Instance->SetTextureParameterValue(VeinsParameter, VaelAssets::LoadOptional(NidIndex == INDEX_NONE || Index < NidIndex ? SlotGripFromRight : SlotGripFromLeft));
		}
		SlotGripInstances.Add(Instance);
		SetMaterialBrush(SlotGripBrushes[Index], Instance);
	}
}

int32 UVaelPlayerHUDWidget::FindNidSlot(const UVaelHUDClassData* Data)
{
	return Data != nullptr ? Data->Abilities.IndexOfByPredicate([](const FVaelHUDAbilitySlot& Ability) { return Ability.Ability == EVaelHUDAbility::ElementNid; }) : INDEX_NONE;
}

void UVaelPlayerHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const AVaelPlayerController* Controller = Player.Get();
	const AVaelCharacter* Character = Controller != nullptr ? Controller->GetPawn<AVaelCharacter>() : nullptr;
	bHasPlayer = Character != nullptr;
	if (!bHasPlayer)
	{
		return;
	}

	UVaelHUDClassData* Data = FindClassData(Character);
	if (Data != ShownData)
	{
		ApplyClassData(Data);
	}
	if (ShownData == nullptr)
	{
		return;
	}

	const float Time = GetWorld()->GetRealTimeSeconds();
	PlayerSlot = Controller->GetPlayerSlot();
	Glyphs = Controller->GetInputGlyphs();
	Path = Character->GetPath();
	DodgeLeft = Character->GetDodgeCooldownFraction();

	PlayerLine = FText::Format(LOCTEXT("PlayerLine", "Spieler {0} · Stufe {1}"), PlayerSlot + 1, Character->GetLevel());
	LevelText = FText::AsNumber(Character->GetLevel());
	PotionText = FText::AsNumber(Character->GetPotionCount());
	HealthText = FText::AsNumber(FMath::CeilToInt(Character->GetHealth()));

	// Vessels: life for everyone; the class vessel holds mana or Saft, or moves on its own for classes that can't be played yet
	const float LifeFill = Character->GetHealth() / FMath::Max(Character->GetMaxHealth(), 1.0f);
	if (LifeVesselInstance != nullptr)
	{
		LifeVesselInstance->SetScalarParameterValue(FillParameter, LifeFill);
	}

	float ClassFill = Character->GetMana() / FMath::Max(Character->GetMaxMana(), 1.0f);
	float ClassFillTop = 0.0f;
	ResourceText = FText::AsNumber(FMath::FloorToInt(Character->GetMana()));
	const UVaelEngineerComponent* VesselEngineer = Character->IsEngineer() ? Character->GetEngineer() : nullptr;
	if (ShownData->Resource == EVaelHUDResource::Ammo && VesselEngineer != nullptr && PreviewClass.IsEmpty())
	{
		// The pouch: how many special shots of the kind in the weapon are left (endless stones fill it), above it the reload
		const FName Shot = VesselEngineer->GetAmmo();
		const bool bStandard = Shot == VaelEngineerGear::Standard;
		ClassFill = bStandard ? 1.0f : VesselEngineer->GetCarried(Shot) / 30.0f;
		ClassFillTop = 1.0f - VesselEngineer->GetReloadLeft() / FMath::Max(VesselEngineer->GetInterval(), 0.01f);
		ResourceText = bStandard ? FText::FromString(TEXT("\u221E")) : FText::AsNumber(VesselEngineer->GetCarried(Shot));
	}
	else if (ShownData->Resource != EVaelHUDResource::Mana)
	{
		ClassFill = 0.55f + 0.35f * FMath::Sin(Time * 0.4f + PlayerSlot);
		ClassFillTop = 0.5f + 0.4f * FMath::Sin(Time * 0.3f + 1.7f);
		ResourceText = FText::AsNumber(FMath::RoundToInt(ClassFill * 100.0f));
	}
	LifeShare = LifeFill;
	ClassShare = ClassFill;
	ExperienceShare = Character->GetExperienceFraction();
	bMageHud = PreviewClass.IsEmpty() && !Character->IsFloromant() && !Character->IsEngineer() && ShownData->Resource == EVaelHUDResource::Mana
		&& FindTextureBrush(MageHudPicture) != nullptr && FindTextureBrush(WhiteTexture) != nullptr;
	if (ClassVesselInstance != nullptr)
	{
		ClassVesselInstance->SetScalarParameterValue(FillParameter, ClassFill);
		ClassVesselInstance->SetScalarParameterValue(FillTopParameter, ClassFillTop);
	}

	// The heart of the Sleeper beats faster the more corrupt the player is
	const float Corruption = FMath::Clamp(Character->GetCorruption() / 100.0f, 0.0f, 1.0f);
	NidBeatPhase = FMath::Frac(NidBeatPhase + InDeltaTime / FMath::Lerp(NidBeatSeconds, NidBeatSecondsCorrupt, Corruption));
	const UVaelGrimoireSubsystem* Grimoire = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UVaelGrimoireSubsystem>() : nullptr;
	const bool bNidAwakened = Grimoire != nullptr && Grimoire->IsMarkAwakened();
	const int32 NidIndex = FindNidSlot(ShownData);
	const bool bNidSlot = NidIndex != INDEX_NONE;

	// Around the awakened slot itself the wreath is nearly grown at once
	if (VeinHeartInstance != nullptr)
	{
		VeinHeartInstance->SetScalarParameterValue(CorruptionParameter, Corruption);
		VeinHeartInstance->SetScalarParameterValue(VeinReachParameter, bNidAwakened ? FMath::Lerp(NidHeartAwakenedReach, 1.0f, Corruption) : Corruption);
		VeinHeartInstance->SetScalarParameterValue(NidBeatParameter, NidBeatPhase);
	}

	// The awakened Nid takes the other buttons one after the other: first its neighbours, the farther the later
	auto Seize = [&](UMaterialInstanceDynamic* Instance, float Delay)
	{
		if (Instance != nullptr)
		{
			Instance->SetScalarParameterValue(CorruptionParameter, Corruption);
			Instance->SetScalarParameterValue(VeinReachParameter, bNidSlot && bNidAwakened ? FMath::Clamp((Corruption - Delay) / NidGripSpread, 0.0f, 1.0f) : 0.0f);
			Instance->SetScalarParameterValue(NidBeatParameter, NidBeatPhase);
		}
	};
	// The Floromant has no Nid slot (Lore-Bibel "Die drei Wege": her shadow forms are her way to the Nid). Her heart is the
	// moth in the middle of her frame; its roots seize a hand at once while it holds a shadow form, a little more with the
	// corruption, and at high corruption also the light hands and the round buttons
	const UVaelFloromantComponent* NidFloromant = !bNidSlot && Character->IsFloromant() ? Character->GetFloromant() : nullptr;
	bMothHeart = NidFloromant != nullptr && bPaintedFrame;
	if (bMothHeart)
	{
		// The Nid rises in her Saft: the sap in the bud turns from its own colour towards deep violet with the corruption
		if (ClassVesselInstance != nullptr)
		{
			if (!bVesselColorsKept)
			{
				ClassVesselInstance->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("LiquidColor")), VesselLiquid);
				ClassVesselInstance->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("SurfaceColor")), VesselSurface);
				bVesselColorsKept = true;
			}
			const float Tint = FMath::SmoothStep(0.0f, 1.0f, Corruption) * 0.75f;
			ClassVesselInstance->SetVectorParameterValue(TEXT("LiquidColor"), FMath::Lerp(VesselLiquid, Hex(0x3A, 0x10, 0x48), Tint));
			ClassVesselInstance->SetVectorParameterValue(TEXT("SurfaceColor"), FMath::Lerp(VesselSurface, Hex(0x9B, 0x5D, 0xE5), Tint));
		}
		if (KeimpelzBarInstance != nullptr)
		{
			KeimpelzBarInstance->SetScalarParameterValue(TEXT("Nid"), Corruption);
		}
		// Her Nid are roots, not blood vessels: one dark wine violet for the frame, the wreath and every grip
		const FLinearColor RootColor = Hex(0x3E, 0x10, 0x3A);
		for (UMaterialInstanceDynamic* Instance : { FrameInstance.Get(), VeinHeartInstance.Get() })
		{
			if (Instance != nullptr)
			{
				Instance->SetVectorParameterValue(TEXT("VeinBlood"), RootColor);
			}
		}
		for (const TArray<TObjectPtr<UMaterialInstanceDynamic>>* Grips : { &SlotGripInstances, &RoundGripInstances })
		{
			for (UMaterialInstanceDynamic* Instance : *Grips)
			{
				if (Instance != nullptr)
				{
					Instance->SetVectorParameterValue(TEXT("VeinBlood"), RootColor);
				}
			}
		}
		MothBeat =Corruption > 0.0f ? FMath::Pow(FMath::Max(0.0f, FMath::Sin(NidBeatPhase * 2.0f * UE_PI)), 6.0f) * (0.4f + 0.6f * Corruption) : 0.0f;
		for (int32 Index = 0; Index < SlotGripInstances.Num(); ++Index)
		{
			UMaterialInstanceDynamic* Instance = SlotGripInstances[Index];
			if (Instance == nullptr || !ShownData->Abilities.IsValidIndex(Index))
			{
				continue;
			}
			const bool bLeftHand = ShownData->Abilities[Index].Ability == EVaelHUDAbility::HandLeft;
			const UVaelPlantArmComponent* Hand = NidFloromant->FindHand(bLeftHand);
			const bool bShadowHand = Hand != nullptr && Hand->IsShadowForm() && Hand->GetPlant() != nullptr && !Hand->GetPlant()->IsLightOnly();
			Instance->SetScalarParameterValue(CorruptionParameter, FMath::Max(Corruption, bShadowHand ? 0.55f : 0.0f));
			Instance->SetScalarParameterValue(VeinReachParameter, bShadowHand ? FMath::Lerp(0.7f, 1.0f, Corruption) : FMath::Clamp((Corruption - 0.55f) / 0.3f, 0.0f, 1.0f));
			Instance->SetScalarParameterValue(NidBeatParameter, NidBeatPhase);
		}
		for (int32 Index = 0; Index < RoundGripInstances.Num(); ++Index)
		{
			if (UMaterialInstanceDynamic* Instance = RoundGripInstances[Index])
			{
				Instance->SetScalarParameterValue(CorruptionParameter, Corruption);
				Instance->SetScalarParameterValue(VeinReachParameter, FMath::Clamp((Corruption - 0.5f - RoundGripDelays[Index] * 0.4f) / NidGripSpread, 0.0f, 1.0f));
				Instance->SetScalarParameterValue(NidBeatParameter, NidBeatPhase);
			}
		}
	}
	else
	{
		MothBeat = 0.0f;
		for (int32 Index = 0; Index < SlotGripInstances.Num(); ++Index)
		{
			Seize(SlotGripInstances[Index], NidGripFirst + NidGripStep * (FMath::Abs(Index - NidIndex) - 1));
		}
		for (int32 Index = 0; Index < RoundGripInstances.Num(); ++Index)
		{
			Seize(RoundGripInstances[Index], RoundGripDelays[Index]);
		}
	}
	ShownCorruption = Corruption;

	// Frame: Nid veins creep in with the corruption, out of the Nid slot where the class has one: once it is awakened thin threads
	// already reach over the frame, and corruption makes them thicker and their beat harder; after the oath the way changes the frame
	for (UMaterialInstanceDynamic* Frame : { FrameInstance.Get(), MageFrameInstance.Get() })
	{
		if (Frame == nullptr)
		{
			continue;
		}
		Frame->SetScalarParameterValue(CorruptionParameter, Corruption);
		Frame->SetScalarParameterValue(VeinReachParameter, bNidSlot && bNidAwakened ? FMath::Lerp(NidAwakenedReach, 1.0f, Corruption) : Corruption);
		Frame->SetScalarParameterValue(NidBeatParameter, NidBeatPhase);
		Frame->SetScalarParameterValue(LightParameter, Path == EVaelPath::Light ? 1.0f : 0.0f);
		Frame->SetScalarParameterValue(ShadowParameter, Path == EVaelPath::Shadow ? 1.0f : 0.0f);
		Frame->SetScalarParameterValue(TwilightParameter, Path == EVaelPath::Twilight ? 1.0f : 0.0f);
	}

	if (TailInstance != nullptr)
	{
		TailInstance->SetScalarParameterValue(FillParameter, Character->GetExperienceFraction());
		if (ShownData != nullptr && ShownData->bDragonInFrame)
		{
			// The scales glow in the colour of the class instead of the old bronze
			TailInstance->SetVectorParameterValue(TEXT("ScaleColor"), ShownData->FrameColor * 1.6f);
		}
	}
	if (DodgeCooldownInstance != nullptr)
	{
		DodgeCooldownInstance->SetScalarParameterValue(RemainingParameter, DodgeLeft);
	}

	// Abilities
	const UVaelElementComponent* Elements = Character->GetElementComponent();
	const UVaelFloromantComponent* Floromant = Character->GetFloromant();
	const UVaelMagicSettings* MagicSettings = UVaelMagicSettings::Get();
	const TArray<EVaelElement>& Queue = Elements->GetQueue();
	const UVaelFormula* QueuedFormula = Grimoire != nullptr && !Queue.IsEmpty() ? Grimoire->FindFormula(Queue) : nullptr;
	const bool bPlayable = PreviewClass.IsEmpty();

	Slots.Reset();
	for (int32 Index = 0; Index < ShownData->Abilities.Num(); ++Index)
	{
		const FVaelHUDAbilitySlot& Ability = ShownData->Abilities[Index];
		FSlotState& State = Slots.AddDefaulted_GetRef();
		State.Name = Ability.Name;
		State.Icon = FindTextureBrush(Ability.Icon);
		State.Painting = FindTextureBrush(Ability.Painting);
		State.Button = Ability.Button;
		State.KeyboardKey = Ability.KeyboardKey;
		State.IconColor = State.Painting != nullptr ? FLinearColor::White : TextColor;

		float Total = 0.0f;
		switch (Ability.Ability)
		{
		case EVaelHUDAbility::ElementFire:
		case EVaelHUDAbility::ElementWater:
		case EVaelHUDAbility::ElementEarth:
		case EVaelHUDAbility::ElementAir:
		case EVaelHUDAbility::ElementNid:
		{
			const EVaelElement Element = static_cast<EVaelElement>(static_cast<int32>(Ability.Ability) - static_cast<int32>(EVaelHUDAbility::ElementFire));
			State.IconColor = State.Painting != nullptr ? FLinearColor::White : MagicSettings->GetElementColor(Element);
			State.bLit = bPlayable && Queue.Contains(Element);
			State.bDim = Element == EVaelElement::Mark && (Grimoire == nullptr || !Grimoire->IsMarkAwakened());
			if (Element == EVaelElement::Mark && !State.bDim && State.Painting != nullptr)
			{
				// The heart of the Sleeper: a double beat, the only picture of the bar that lives; the veins of the frame start from it.
				// The more corrupt the player, the harder it beats and swells, warm and red at the peak: a temptation to press it
				const float Beat = NidBeatPhase * NidBeatSeconds;
				const float Pulse = FMath::Max(FMath::Exp(-FMath::Square((Beat - 0.2f) / 0.1f)), 0.7f * FMath::Exp(-FMath::Square((Beat - 0.55f) / 0.12f)));
				const float Light = FMath::Lerp(FMath::Lerp(NidBeatDim, NidBeatDimCorrupt, Corruption), FMath::Lerp(1.0f, NidBeatPeakCorrupt, Corruption), Pulse);
				const float Warm = Pulse * Corruption;
				State.IconColor = FLinearColor(Light * (1.0f + 0.2f * Warm), Light * (1.0f - 0.15f * Warm), Light * (1.0f + 0.05f * Warm));
				State.Scale = 1.0f + Pulse * FMath::Lerp(NidSwell, NidSwellCorrupt, Corruption);
			}
			if (Element == EVaelElement::Mark)
			{
				State.bNidHeart = true;
			}
			break;
		}
		case EVaelHUDAbility::Cast:
			State.bLit = bPlayable && !Queue.IsEmpty();
			if (QueuedFormula != nullptr && Grimoire->IsFormulaKnown(QueuedFormula))
			{
				State.Name = QueuedFormula->DisplayName;
			}
			break;
		case EVaelHUDAbility::HandLeft:
		case EVaelHUDAbility::HandRight:
		{
			// The plant on the hand in its colour; the dark wipe shows how empty its plant bar is
			const UVaelPlantArmComponent* Hand = Floromant != nullptr ? Floromant->FindHand(Ability.Ability == EVaelHUDAbility::HandLeft) : nullptr;
			const UVaelPlantArmData* HandPlant = Hand != nullptr ? Hand->GetPlant() : nullptr;
			if (HandPlant != nullptr)
			{
				const bool bShadowForm = Hand->IsShadowForm();
				State.Name = HandPlant->GetDisplayName(bShadowForm);
				State.IconColor = HandPlant->GetColor(bShadowForm);
				// The ink picture of the plant on the hand fills the slot (2026-11-04)
				if (const FSlateBrush* Picture = GetTextureBrush(bShadowForm && !HandPlant->WheelShadowPicture.IsNull() ? HandPlant->WheelShadowPicture : HandPlant->WheelPicture))
				{
					State.Painting = Picture;
					State.IconColor = FLinearColor::White;
				}
				State.bLit = Hand->IsFiring();
				State.CooldownLeft = 1.0f - Hand->GetBarFraction();
				Total = 1.0f;
			}
			else
			{
				State.bDim = true;
			}
			State.bNoSeconds = true;
			break;
		}
		case EVaelHUDAbility::Reload:
		{
			if (ShowFireArt(Floromant, EVaelArtKey::Triangle, State, Total))
			{
				break;
			}
			// Triangle is a free button now; while it is empty it still shows how the reload on R3 stands
			if (Floromant != nullptr && !Floromant->GetAdernbaum()->GetSlot(EVaelArtKey::Triangle).IsNone())
			{
				ShowSlot(Floromant, EVaelArtKey::Triangle, State, Total);
				break;
			}
			// Lights while a hand lacks shots and the pelt can fill it; the wipe runs while the stalks draw the moss in
			const UVaelPlantArmComponent* Hands[] = { Floromant != nullptr ? Floromant->FindHand(true) : nullptr, Floromant != nullptr ? Floromant->FindHand(false) : nullptr };
			for (const UVaelPlantArmComponent* Hand : Hands)
			{
				if (Hand != nullptr)
				{
					State.CooldownLeft = FMath::Max(State.CooldownLeft, Hand->GetReloadLeft());
					State.bLit = State.bLit || Hand->GetMissingShots() > 0;
				}
			}
			State.bLit = State.bLit && Floromant->GetKeimpelz() >= 1.0f;
			State.bDim = Floromant == nullptr || Floromant->GetKeimpelz() < 1.0f;
			Total = 1.0f;
			State.bNoSeconds = true;
			break;
		}
		case EVaelHUDAbility::Cross:
		{
			if (ShowFireArt(Floromant, EVaelArtKey::Cross, State, Total))
			{
				break;
			}
			if (ShowSlot(Floromant, EVaelArtKey::Cross, State, Total) != TEXT("kreuzschuss"))
			{
				break;
			}
			State.Name = FText::GetEmpty();
			// The pair the two hands would grow: its name once she has grown it, else a question
			const UVaelPlantArmComponent* Left = Floromant != nullptr ? Floromant->FindHand(true) : nullptr;
			const UVaelPlantArmComponent* Right = Floromant != nullptr ? Floromant->FindHand(false) : nullptr;
			const EVaelSymbiosis Kind = Left != nullptr && Right != nullptr ? VaelSymbiosis::Find(Left->GetPlant(), Right->GetPlant()) : EVaelSymbiosis::None;
			if (Kind == EVaelSymbiosis::None)
			{
				State.bDim = true;
			}
			else
			{
				State.Name = Floromant->IsPairKnown(Kind) ? VaelSymbiosis::GetName(Kind) : FText::FromString(TEXT("?"));
			}
			break;
		}
		case EVaelHUDAbility::Root:
			if (!ShowFireArt(Floromant, EVaelArtKey::Square, State, Total))
			{
				ShowSlot(Floromant, EVaelArtKey::Square, State, Total);
			}
			break;
		case EVaelHUDAbility::EngFire:
		case EVaelHUDAbility::EngPlace:
		case EVaelHUDAbility::EngIgnite:
		case EVaelHUDAbility::EngAmmo:
		case EVaelHUDAbility::EngWeapon:
		case EVaelHUDAbility::EngDevice:
		{
			const UVaelEngineerComponent* Eng = Character->IsEngineer() ? Character->GetEngineer() : nullptr;
			if (Eng == nullptr || !bPlayable)
			{
				break;
			}
			const FVaelGear* Weapon = Eng->GetWeapon();
			const FVaelGear* Device = Eng->GetDevice().IsNone() ? nullptr : VaelEngineerGear::Find(Eng->GetDevice());
			switch (Ability.Ability)
			{
			case EVaelHUDAbility::EngFire:
				// The weapon in hand, its shot in colour, the wipe while it reloads
				State.Name = Weapon != nullptr ? Weapon->Name : State.Name;
				State.IconColor = State.Painting != nullptr ? FLinearColor::White : Eng->GetAmmoColor();
				State.CooldownLeft = Eng->GetReloadLeft();
				Total = Eng->GetInterval();
				State.bNoSeconds = true;
				// the whole Aschenjaeger throws the Doppelsichel; the slot is dim while it is out, lit once a catch made the next throw faster
				if (Eng->UsesDoubleSickle())
				{
					State.Name = Eng->HasSickleCatchBonus() ? NSLOCTEXT("VaelPlayerHUD", "SickleSlotCaught", "Doppelsichel · gefangen")
						: NSLOCTEXT("VaelPlayerHUD", "SickleSlot", "Doppelsichel");
					State.bDim = Eng->GetFlyingSickle() != nullptr;
					State.bLit = Eng->HasSickleCatchBonus();
					State.CooldownLeft = 0.0f;
				}
				// stage II (26.11.): the Drehtanz with its turns
				if (Eng->IsWhirling())
				{
					State.Name = Eng->HasTornado() ? NSLOCTEXT("VaelPlayerHUD", "WhirlTornado", "Tornado · loslassen = Aschenteufel")
						: FText::Format(NSLOCTEXT("VaelPlayerHUD", "WhirlSlot", "Drehtanz {0}/8"), Eng->GetWhirlStacks());
					State.bLit = true;
				}
				break;
			case EVaelHUDAbility::EngPlace:
			case EVaelHUDAbility::EngDevice:
				State.Name = Device != nullptr ? FText::Format(NSLOCTEXT("VaelPlayerHUD", "EngDeviceSlot", "{0} \u00D7{1}"), Device->Name, Eng->GetCarried(Device->Id)) : State.Name;
				State.IconColor = State.Painting != nullptr ? FLinearColor::White : Device != nullptr ? Device->Color : TextColor;
				State.bDim = Device == nullptr || Eng->GetCarried(Device->Id) <= 0;
				// the kept devices (Lockpfeife, Wurfhaken) show no count but the wipe until they are ready again
				if (Device != nullptr && Device->IsKeptDevice())
				{
					State.Name = Device->Name;
					State.CooldownLeft = Eng->GetDeviceReadyIn(Device->Id);
					Total = Device->Cooldown;
				}
				// Nid charges of the Saugkreis (Orden 25.11.): shown beside the device, the slot lit while the Überdruck is armed
				if (Eng->GetNidCharges() > 0 || Eng->IsOvercharged())
				{
					State.Name = FText::Format(NSLOCTEXT("VaelPlayerHUD", "EngNidCharges", "{0} · Nid {1}/5{2}"), State.Name, Eng->GetNidCharges(),
						Eng->IsOvercharged() ? NSLOCTEXT("VaelPlayerHUD", "EngOvercharged", " · Überdruck") : FText::GetEmpty());
					State.bLit = State.bLit || Eng->IsOvercharged();
				}
				// the Glutkrone has no L2 (Boris 11.12.): the slot shows the tank instead, and the heat of the next Glutei
				if (Eng->IsColossus())
				{
					State.Name = NSLOCTEXT("VaelPlayerHUD", "ColossusSlot", "Koloss · Leben ×2");
					State.IconColor = State.Painting != nullptr ? FLinearColor::White : FLinearColor(1.0f, 0.4f, 0.1f);
					State.bDim = false;
					State.bLit = Eng->GetBroodHeat() >= 2.0f / 3.0f;
					State.CooldownLeft = 0.0f;
				}
				break;
			case EVaelHUDAbility::EngIgnite:
				State.bDim = Eng->GetNumPlaced() <= 0;
				State.bLit = Eng->GetNumPlaced() > 0;
				break;
			case EVaelHUDAbility::EngAmmo:
				State.Name = Eng->GetAmmoName();
				State.IconColor = State.Painting != nullptr ? FLinearColor::White : Eng->GetAmmoColor();
				State.bLit = Eng->GetAmmo() != VaelEngineerGear::Standard;
				break;
			default:
				State.Name = Weapon != nullptr ? Weapon->Name : State.Name;
				break;
			}
			break;
		}
		case EVaelHUDAbility::Placeholder:
			break;
		default:
			if (bPlayable && Floromant != nullptr)
			{
				State.CooldownLeft = Floromant->GetCooldownLeft(Ability.Ability);
				Total = Floromant->GetCooldownDuration(Ability.Ability);
			}
			break;
		}

		if (CooldownInstances.IsValidIndex(Index) && CooldownInstances[Index] != nullptr)
		{
			CooldownInstances[Index]->SetScalarParameterValue(RemainingParameter, Total > 0.0f ? FMath::Clamp(State.CooldownLeft / Total, 0.0f, 1.0f) : 0.0f);
		}
	}

	// The small strip above the abilities
	Strip.Reset();
	QuickSlots.Reset();
	StripLabel = FText::GetEmpty();
	if (ShownData->Strip != EVaelHUDStrip::ElementQueue || !bPlayable)
	{
		NearbyElements.Reset();
	}
	else if (GetWorld()->GetTimeSeconds() >= NextNearbyCheck)
	{
		// Elements the surroundings give right now: drawn from there they make the formula cheaper and stronger
		NextNearbyCheck = GetWorld()->GetTimeSeconds() + 0.25f;
		NearbyElements.Reset();
		for (const EVaelElement Element : { EVaelElement::Fire, EVaelElement::Water, EVaelElement::Earth, EVaelElement::Air, EVaelElement::Mark })
		{
			if ((Element != EVaelElement::Mark || (Grimoire != nullptr && Grimoire->IsMarkAwakened())) && UVaelEnvironmentStatics::IsElementInEnvironment(Character, Element))
			{
				NearbyElements.Add(MagicSettings->GetElementColor(Element));
			}
		}
	}

	if (ShownData->Strip == EVaelHUDStrip::ElementQueue)
	{
		for (int32 Index = 0; Index < Elements->GetNumSlots(); ++Index)
		{
			FStripEntry& Entry = Strip.AddDefaulted_GetRef();
			Entry.bFilled = bPlayable && Queue.IsValidIndex(Index);
			Entry.Color = Entry.bFilled ? MagicSettings->GetElementColor(Queue[Index]) : FLinearColor::White;
			Entry.bPicked = Entry.bFilled && Elements->IsFromEnvironment(Index);
		}
		for (int32 Index = 0; Index < UVaelElementComponent::NumQuickSlots; ++Index)
		{
			FStripEntry& Entry = QuickSlots.AddDefaulted_GetRef();
			const UVaelFormula* Formula = bPlayable ? Elements->GetQuickSlotFormula(Index) : nullptr;
			Entry.bFilled = Formula != nullptr && !Formula->Elements.IsEmpty();
			Entry.Color = Entry.bFilled ? MagicSettings->GetElementColor(Formula->Elements[0]) : FLinearColor::White;
			Entry.bPicked = Entry.bFilled && Elements->GetQuickSlotCooldownFraction(Index) <= 0.0f;
		}
		StripLabel = Queue.IsEmpty() || !bPlayable ? LOCTEXT("ChooseElements", "Elemente wählen")
			: QueuedFormula != nullptr && Grimoire->IsFormulaKnown(QueuedFormula) ? QueuedFormula->DisplayName : LOCTEXT("Unknown", "Unbekannte Formel");
	}
	else if (ShownData->Strip == EVaelHUDStrip::SeedBelt && Floromant != nullptr)
	{
		for (int32 Index = 0; Index < Floromant->GetBeltSize(); ++Index)
		{
			FStripEntry& Entry = Strip.AddDefaulted_GetRef();
			Entry.bFilled = true;
			Entry.Color = Floromant->GetBeltColor(Index);
			Entry.bPicked = Index == Floromant->GetBeltSelection();
			Entry.Label = Floromant->GetBeltName(Index);
		}
		StripLabel = Floromant->GetBeltName(Floromant->GetBeltSelection());
	}
	else if (ShownData->Strip == EVaelHUDStrip::HandBelt && Floromant != nullptr)
	{
		// The seed belt of the hands: the picked plant is laid on a hand with the d-pad left / right
		WheelFlipAge = Floromant->GetWheelFlipAge();
		for (int32 Index = 0; Index < Floromant->GetHandBeltSize(); ++Index)
		{
			// Each medallion shows its own side: the path decides it, before the vow the side she turned it to
			const bool bShadowForm = Floromant->IsWheelShadow(Index);
			const UVaelPlantArmData* BeltPlant = Floromant->GetHandBeltPlant(Index);
			FStripEntry& Entry = Strip.AddDefaulted_GetRef();
			Entry.bShadowSide = bShadowForm;
			Entry.bLightOnly = BeltPlant != nullptr && BeltPlant->IsLightOnly();
			Entry.bFilled = BeltPlant != nullptr;
			Entry.Color = BeltPlant != nullptr ? BeltPlant->GetColor(bShadowForm) : FLinearColor::Gray;
			Entry.bPicked = Index == Floromant->GetHandBeltSelection();
			Entry.Label = BeltPlant != nullptr ? BeltPlant->GetDisplayName(bShadowForm) : FText::GetEmpty();
			if (BeltPlant != nullptr)
			{
				const bool bShadowPicture = bShadowForm && !BeltPlant->IsLightOnly() && !BeltPlant->WheelShadowPicture.IsNull();
				Entry.Picture = GetTextureBrush(bShadowPicture ? BeltPlant->WheelShadowPicture : BeltPlant->WheelPicture);
				Entry.OtherPicture = GetTextureBrush(bShadowPicture ? BeltPlant->WheelPicture : BeltPlant->WheelShadowPicture);
			}
		}
		const UVaelPlantArmData* Picked = Floromant->GetHandBeltPlant(Floromant->GetHandBeltSelection());
		StripLabel = Picked != nullptr ? Picked->GetDisplayName(Floromant->IsWheelShadow(Floromant->GetHandBeltSelection())) : FText::GetEmpty();
	}

	// The Glutkrone's heat over the panel (Boris 11.12.): where the pressure of the sack stands
	{
		const UVaelEngineerComponent* GlutEng = Character->IsEngineer() ? Character->GetEngineer() : nullptr;
		bShowGlutBar = bPlayable && GlutEng != nullptr && GlutEng->IsColossus();
		if (bShowGlutBar)
		{
			const float Heat = GlutEng->GetBroodHeat() * 60.0f;
			// it glides after the heat, but drops at once when an egg is born
			GlutBarHeat = Heat < GlutBarHeat - 10.0f ? Heat : FMath::FInterpTo(GlutBarHeat, Heat, InDeltaTime, 8.0f);
			GlutBarStage = GlutEng->GetHeatStage();
			bGlutBarDrawing = GlutEng->GetFireDraw() > 0.2f;
		}
	}

	// The Keimpelz pelt of a Floromant, as a furry bar over the panel that shrinks to the left and grows back to the right
	bShowKeimpelz = bPlayable && Character->IsFloromant() && Floromant != nullptr && KeimpelzBarInstance != nullptr;
	if (bShowKeimpelz)
	{
		// The fur glides after the real fill, so strands draw back and grow out softly instead of jumping. Growing lights its
		// edge in fresh green while it fills, taking Keimpelz flashes it pale for a moment
		const float Target = Floromant->GetKeimpelzFraction();
		if (ShownKeimpelz < 0.0f)
		{
			ShownKeimpelz = Target;
		}
		const float Step = FMath::FInterpTo(ShownKeimpelz, Target, InDeltaTime, 5.0f) - ShownKeimpelz;
		if (Target < ShownKeimpelz - 0.01f)
		{
			KeimpelzShed = 1.0f;
		}
		ShownKeimpelz += Step;
		KeimpelzShed = FMath::Max(0.0f, KeimpelzShed - InDeltaTime * 1.6f);
		const bool bGrowing = Target < 0.999f && (Target > LastKeimpelzTarget + KINDA_SMALL_NUMBER || Step > 0.0001f);
		KeimpelzGrowing = FMath::FInterpTo(KeimpelzGrowing, bGrowing ? 1.0f : 0.0f, InDeltaTime, bGrowing ? 3.0f : 1.5f);
		LastKeimpelzTarget = Target;
		KeimpelzBarInstance->SetScalarParameterValue(FillParameter, ShownKeimpelz);
		KeimpelzBarInstance->SetScalarParameterValue(TEXT("Growing"), KeimpelzGrowing * (0.55f + 0.45f * FMath::Sin(Time * 3.0f)));
		KeimpelzBarInstance->SetScalarParameterValue(TEXT("Shed"), KeimpelzShed * KeimpelzShed);
		KeimpelzText = FText::AsNumber(FMath::FloorToInt(Floromant->GetKeimpelz()));
	}
}

// ---------------------------------------------------------------- Painting

void UVaelPlayerHUDWidget::PaintBox(FSlateWindowElementList& Out, int32 Layer, const FSlateBrush* Brush, const FVector2f& Position, const FVector2f& Size, const FLinearColor& Tint) const
{
	if (Brush == nullptr || Brush->GetResourceObject() == nullptr)
	{
		return;
	}
	FSlateDrawElement::MakeBox(Out, Layer, GetCachedGeometry().ToPaintGeometry(Size, FSlateLayoutTransform(Position)), Brush, ESlateDrawEffect::None, Tint);
}

void UVaelPlayerHUDWidget::PaintText(FSlateWindowElementList& Out, int32 Layer, const FText& Text, const FSlateFontInfo& InFont, const FVector2f& Position, const FLinearColor& Color, float Alignment, float MaxWidth) const
{
	if (Text.IsEmpty())
	{
		return;
	}

	// Too wide for its place: the text gets smaller instead of running into its neighbours
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	FSlateFontInfo Font = InFont;
	FVector2f Size = FVector2f(Measure->Measure(Text, Font));
	if (MaxWidth > 0.0f && Size.X > MaxWidth)
	{
		Font.Size = FMath::Max(5.0f, Font.Size * MaxWidth / Size.X);
		Size = FVector2f(Measure->Measure(Text, Font));
	}
	const FVector2f TopLeft(Position.X - Size.X * Alignment, Position.Y);

	// A soft dark shadow keeps the text readable on bright ground
	FSlateDrawElement::MakeText(Out, Layer, GetCachedGeometry().ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft + FVector2f(1.0f, 1.5f))), Text, Font, ESlateDrawEffect::None, FLinearColor(0.0f, 0.0f, 0.0f, 0.75f * Color.A));
	FSlateDrawElement::MakeText(Out, Layer + 1, GetCachedGeometry().ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)), Text, Font, ESlateDrawEffect::None, Color);
}

void UVaelPlayerHUDWidget::PaintMedallion(FSlateWindowElementList& Out, int32 Layer, const FVector2f& Center, float Radius, const FLinearColor& Tint) const
{
	const FSlateBrush* Painted = ShownData != nullptr ? FindTextureBrush(ShownData->MedallionPicture) : nullptr;
	if (Painted == nullptr)
	{
		PaintBox(Out, Layer, &MedallionBrush, Center - FVector2f(Radius), FVector2f(Radius * 2.0f), Tint);
		return;
	}

	// Dark ground inside, the painted rim of the class around it
	PaintBox(Out, Layer, &MedallionBrush, Center - FVector2f(Radius * 0.85f), FVector2f(Radius * 1.7f), FLinearColor(0.2f, 0.18f, 0.16f));
	PaintBox(Out, Layer + 1, Painted, Center - FVector2f(Radius * 1.2f), FVector2f(Radius * 2.4f));
}

void UVaelPlayerHUDWidget::PaintLines(FSlateWindowElementList& Out, int32 Layer, const TArray<FVector2f>& Points, const FLinearColor& Color, float Thickness) const
{
	FSlateDrawElement::MakeLines(Out, Layer, GetCachedGeometry().ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Thickness);
}

void UVaelPlayerHUDWidget::PaintButton(FSlateWindowElementList& Out, int32 Layer, EVaelHUDButton Button, const FText& KeyboardKey, const FVector2f& Center, float Radius) const
{
	// A bright badge with a dark symbol: the PlayStation shapes on a controller, the key on the keyboard
	PaintBox(Out, Layer, &BadgeBrush, Center - FVector2f(Radius), FVector2f(Radius * 2.0f));
	const FLinearColor Ink = GroundColor;
	const float R = Radius * 0.48f;

	FText Label;
	if (Glyphs == EVaelInputGlyphs::Keyboard)
	{
		Label = KeyboardKey;
	}
	else
	{
		switch (Button)
		{
		case EVaelHUDButton::Cross:
			if (Glyphs == EVaelInputGlyphs::PlayStation)
			{
				PaintLines(Out, Layer + 1, { Center + FVector2f(-R, -R), Center + FVector2f(R, R) }, Ink, 2.0f);
				PaintLines(Out, Layer + 1, { Center + FVector2f(-R, R), Center + FVector2f(R, -R) }, Ink, 2.0f);
				return;
			}
			Label = LOCTEXT("XboxA", "A");
			break;
		case EVaelHUDButton::Circle:
			if (Glyphs == EVaelInputGlyphs::PlayStation)
			{
				TArray<FVector2f> Ring;
				for (int32 Step = 0; Step <= 20; ++Step)
				{
					const float Angle = Step * 2.0f * UE_PI / 20.0f;
					Ring.Add(Center + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * R * 1.05f);
				}
				PaintLines(Out, Layer + 1, Ring, Ink, 2.0f);
				return;
			}
			Label = LOCTEXT("XboxB", "B");
			break;
		case EVaelHUDButton::Square:
			if (Glyphs == EVaelInputGlyphs::PlayStation)
			{
				PaintLines(Out, Layer + 1, { Center + FVector2f(-R, -R), Center + FVector2f(R, -R), Center + FVector2f(R, R), Center + FVector2f(-R, R), Center + FVector2f(-R, -R) }, Ink, 2.0f);
				return;
			}
			Label = LOCTEXT("XboxX", "X");
			break;
		case EVaelHUDButton::Triangle:
			if (Glyphs == EVaelInputGlyphs::PlayStation)
			{
				PaintLines(Out, Layer + 1, { Center + FVector2f(0.0f, -R * 1.1f), Center + FVector2f(R * 1.1f, R * 0.8f), Center + FVector2f(-R * 1.1f, R * 0.8f), Center + FVector2f(0.0f, -R * 1.1f) }, Ink, 2.0f);
				return;
			}
			Label = LOCTEXT("XboxY", "Y");
			break;
		case EVaelHUDButton::R1:		Label = Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("R1", "R1") : LOCTEXT("RB", "RB"); break;
		case EVaelHUDButton::R2:		Label = Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("R2", "R2") : LOCTEXT("RT", "RT"); break;
		case EVaelHUDButton::L1:		Label = Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("L1", "L1") : LOCTEXT("LB", "LB"); break;
		case EVaelHUDButton::L1R1:		Label = Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("L1R1", "L1+R1") : LOCTEXT("LBRB", "LB+RB"); break;
		case EVaelHUDButton::L2:		Label = Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("L2", "L2") : LOCTEXT("LT", "LT"); break;
		case EVaelHUDButton::L2R2:		Label = Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("L2R2", "L2+R2") : LOCTEXT("LTRT", "LT+RT"); break;
		case EVaelHUDButton::DPad:		Label = LOCTEXT("DPad", "✥"); break;
		}
	}

	FSlateFontInfo Font = SmallFont;
	Font.Size = FMath::Max(6.0f, Radius * (Label.ToString().Len() > 2 ? 0.55f : 0.85f));
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FVector2f Size = FVector2f(Measure->Measure(Label, Font));
	FSlateDrawElement::MakeText(Out, Layer + 1, GetCachedGeometry().ToPaintGeometry(Size, FSlateLayoutTransform(Center - Size * 0.5f)), Label, Font, ESlateDrawEffect::None, Ink);
}

int32 UVaelPlayerHUDWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Base = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (!bHasPlayer || ShownData == nullptr)
	{
		return Base;
	}

	// Where this panel sits: player 1 bottom left, player 2 bottom right, players 3 and 4 above them
	const FVector2f Screen = FVector2f(AllottedGeometry.GetLocalSize());
	const bool bRight = PlayerSlot % 2 == 1;
	const float Row = static_cast<float>(PlayerSlot / 2);
	const FVector2f O(bRight ? Screen.X - PanelWidth - ScreenMargin : ScreenMargin, Screen.Y - PanelHeight - ScreenMargin * 0.6f - Row * (PanelHeight + StackGap));
	const FLinearColor Frame = ShownData->FrameColor;
	const FLinearColor DimText = TextColor.CopyWithNewOpacity(0.7f);
	int32 L = Base + 1;
	if (bMageHud)
	{
		return PaintMageHud(OutDrawElements, L, O);
	}

	// Frame of the class with its Nid veins
	PaintBox(OutDrawElements, L, &FrameBrush, O + FVector2f(0.0f, FrameTop), FVector2f(PanelWidth, PanelHeight - FrameTop));

	// Corner and centre ornaments
	const FSlateBrush* Corner = bPaintedFrame ? nullptr : FindTextureBrush(ShownData->CornerOrnament);
	if (Corner != nullptr)
	{
		for (const FVector2f& At : { FVector2f(-8.0f, FrameTop - 8.0f), FVector2f(PanelWidth - CornerSize + 8.0f, FrameTop - 8.0f),
			FVector2f(-8.0f, PanelHeight - CornerSize + 6.0f), FVector2f(PanelWidth - CornerSize + 8.0f, PanelHeight - CornerSize + 6.0f) })
		{
			PaintBox(OutDrawElements, L + 4, Corner, O + At, FVector2f(CornerSize), Frame);
		}
	}
	if (!bPaintedFrame)
	{
		PaintBox(OutDrawElements, L + 4, FindTextureBrush(ShownData->CenterOrnament), O + FVector2f(PanelWidth * 0.5f - 22.0f, FrameTop - 22.0f), FVector2f(44.0f), Frame);
	}

	// The vessels, each held by a claw of the Urdrachin; on the way of shadow the claws grow thorns
	const FLinearColor ClawColor(0.11f, 0.085f, 0.07f, 1.0f);
	const FSlateBrush* Pictures[] = { FindTextureBrush(LifeVesselPicture), FindTextureBrush(ShownData->VesselPicture) };
	const FVector2f Centers[] = { LifeCenter, ClassCenter };
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const FVector2f ClawAt = O + Centers[Index] - FVector2f(ClawSize * 0.5f, ClawSize * 0.5f - 6.0f);
		if (Pictures[Index] == nullptr)
		{
			PaintBox(OutDrawElements, L + 1, FindTextureBrush(ClawTexture), ClawAt, FVector2f(ClawSize), ClawColor);
		}
		if (Path == EVaelPath::Shadow)
		{
			PaintBox(OutDrawElements, L + 4, FindTextureBrush(ClawThornsTexture), ClawAt, FVector2f(ClawSize), FLinearColor(0.2f, 0.14f, 0.24f));
		}
		const float PictureSize = VesselSize * VesselPictureScale;
		PaintBox(OutDrawElements, L + 3, Pictures[Index], O + Centers[Index] - FVector2f(PictureSize * 0.5f), FVector2f(PictureSize));
	}
	PaintBox(OutDrawElements, L + 2, &LifeVesselBrush, O + LifeCenter - FVector2f(VesselSize * 0.5f), FVector2f(VesselSize));
	PaintBox(OutDrawElements, L + 2, &ClassVesselBrush, O + ClassCenter - FVector2f(VesselSize * 0.5f), FVector2f(VesselSize));
	PaintText(OutDrawElements, L + 5, HealthText, NumberFont, O + LifeCenter + FVector2f(0.0f, 26.0f), TextColor, 0.5f);
	PaintText(OutDrawElements, L + 5, ResourceText, NumberFont, O + ClassCenter + FVector2f(0.0f, 26.0f), TextColor, 0.5f);

	// Level badge on the class vessel
	const FVector2f LevelAt = O + ClassCenter + FVector2f(52.0f, -70.0f);
	PaintMedallion(OutDrawElements, L + 4, LevelAt, 17.0f, Frame);
	PaintText(OutDrawElements, L + 5, LevelText, NumberFont, LevelAt - FVector2f(0.0f, 11.0f), TextColor, 0.5f);

	// Class name, player and level, the sworn way
	const float TitleTop = bPaintedFrame ? 48.0f : FrameTop + 6.0f;
	PaintText(OutDrawElements, L + 5, ShownData->ClassName, TitleFont, O + FVector2f(190.0f, TitleTop), TextColor);
	// In the painted frame the seal stands in the middle: the line goes to the right of it
	PaintText(OutDrawElements, L + 5, PlayerLine, LabelFont, O + FVector2f(bPaintedFrame ? 484.0f : 190.0f, bPaintedFrame ? TitleTop + 8.0f : FrameTop + 40.0f), DimText);
	if (Path != EVaelPath::None)
	{
		const int32 Way = static_cast<int32>(Path) - 1;
		const FLinearColor WayColor = Path == EVaelPath::Light ? Hex(0xE1, 0xBD, 0x52) : Path == EVaelPath::Shadow ? Hex(0x9B, 0x5D, 0xE5) : Hex(0xC9, 0x9A, 0x8E);
		PaintBox(OutDrawElements, L + 4, FindTextureBrush(PathTextures[Way]), O + (bPaintedFrame ? FVector2f(346.0f, 52.0f) : FVector2f(648.0f, FrameTop + 10.0f)), FVector2f(30.0f), WayColor);
	}

	// Floromant: the moth painted in the middle of her frame is her Nid heart. A wreath of Nid roots grows round it with the
	// corruption; twilight shows the 40-60 % she must keep as a ring round it, light seals it with a thin gold ring
	if (bMothHeart)
	{
		const FVector2f Moth = O + FVector2f(432.0f, 74.0f);
		if (ShownCorruption > 0.0f && VeinHeartInstance != nullptr)
		{
			const float HeartSize = 150.0f;
			PaintBox(OutDrawElements, L + 3, &VeinHeartBrush, Moth - FVector2f(HeartSize * 0.5f), FVector2f(HeartSize));
		}
		if (Path == EVaelPath::Twilight || Path == EVaelPath::Light)
		{
			// An ellipse round the wings; a full turn from the top, clockwise, is 100 % corruption
			const FVector2f Radius(48.0f, 31.0f);
			auto RingPoint = [&](float Share) { const float A = Share * 2.0f * UE_PI - UE_HALF_PI; return Moth + FVector2f(FMath::Cos(A) * Radius.X, FMath::Sin(A) * Radius.Y); };
			auto Arc = [&](float From, float To, const FLinearColor& Color, float Thickness)
			{
				TArray<FVector2f> Points;
				const int32 Steps = FMath::Max(2, FMath::CeilToInt32((To - From) * 64.0f));
				for (int32 Step = 0; Step <= Steps; ++Step)
				{
					Points.Add(RingPoint(FMath::Lerp(From, To, Step / static_cast<float>(Steps))));
				}
				PaintLines(OutDrawElements, L + 4, Points, Color, Thickness);
			};
			if (Path == EVaelPath::Light)
			{
				Arc(0.0f, 1.0f, Hex(0xE1, 0xBD, 0x52).CopyWithNewOpacity(0.75f), 1.5f);
			}
			else
			{
				// The ring in dusk, the allowed window brighter, the corruption so far in violet; outside the window it warns
				const bool bInside = ShownCorruption >= 0.4f && ShownCorruption <= 0.6f;
				Arc(0.0f, 1.0f, Hex(0x6A, 0x5A, 0x7A).CopyWithNewOpacity(0.55f), 1.0f);
				Arc(0.4f, 0.6f, Hex(0xC9, 0x9A, 0x8E), 2.0f);
				Arc(0.0f, FMath::Max(ShownCorruption, 0.005f), Hex(0x9B, 0x5D, 0xE5) * (bInside ? 1.0f + MothBeat * 0.6f : 1.6f + MothBeat), 2.5f);
				for (const float Mark : { 0.4f, 0.6f })
				{
					const FVector2f Out = (RingPoint(Mark) - Moth).GetSafeNormal();
					PaintLines(OutDrawElements, L + 4, { RingPoint(Mark) - Out * 4.0f, RingPoint(Mark) + Out * 4.0f }, Hex(0xF2, 0xD9, 0x8A), 1.5f);
				}
			}
		}
	}

	// The Glutkrone's heat: a bar over the panel in three parts (to 20, to 40, to 60), the part he is in glowing, the heat
	// filling it from the left; over it the pressure the sack shoots with
	if (bShowGlutBar)
	{
		const FVector2f BarAt = O + FVector2f(206.0f, -14.0f);
		const float BarWidth = 400.0f;
		const float Mid = BarAt.Y + 7.0f;
		const float Pulse = 0.5f + 0.5f * FMath::Sin(static_cast<float>(FPlatformTime::Seconds()) * (bGlutBarDrawing ? 9.0f : 3.0f));
		PaintLines(OutDrawElements, L + 6, { FVector2f(BarAt.X - 2.0f, Mid), FVector2f(BarAt.X + BarWidth + 2.0f, Mid) }, FLinearColor(0.02f, 0.015f, 0.01f, 0.85f), 16.0f);
		const FLinearColor Parts[3] = { Hex(0x6E, 0x22, 0x10), Hex(0xC2, 0x4A, 0x12), Hex(0xFF, 0x8A, 0x1E) };
		for (int32 Part = 0; Part < 3; ++Part)
		{
			const float X0 = BarAt.X + BarWidth * Part / 3.0f + 1.5f;
			const float X1 = BarAt.X + BarWidth * (Part + 1) / 3.0f - 1.5f;
			// the empty part dim, the heat in it bright; the part of the pressure he shoots with now breathes
			PaintLines(OutDrawElements, L + 7, { FVector2f(X0, Mid), FVector2f(X1, Mid) }, Parts[Part].CopyWithNewOpacity(0.22f), 10.0f);
			const float Fill = FMath::Clamp((GlutBarHeat - 20.0f * Part) / 20.0f, 0.0f, 1.0f);
			if (Fill > 0.0f)
			{
				const float Lit = Part + 1 == GlutBarStage ? 1.0f + 0.35f * Pulse : 0.85f;
				PaintLines(OutDrawElements, L + 8, { FVector2f(X0, Mid), FVector2f(FMath::Lerp(X0, X1, Fill), Mid) }, Parts[Part] * Lit, 10.0f);
			}
		}
		static const FText Stages[3] = { NSLOCTEXT("VaelPlayerHUD", "GlutStage1", "Druck I"), NSLOCTEXT("VaelPlayerHUD", "GlutStage2", "Druck II"), NSLOCTEXT("VaelPlayerHUD", "GlutStage3", "Druck III · schnell") };
		const FText Label = FText::Format(NSLOCTEXT("VaelPlayerHUD", "GlutBar", "Glut {0}/60 · {1}{2}"), FMath::FloorToInt(GlutBarHeat), Stages[FMath::Clamp(GlutBarStage, 1, 3) - 1],
			bGlutBarDrawing ? NSLOCTEXT("VaelPlayerHUD", "GlutDrawing", " · nimmt Feuer auf") : FText::GetEmpty());
		PaintText(OutDrawElements, L + 9, Label, LabelFont, FVector2f(BarAt.X + BarWidth * 0.5f, BarAt.Y - 16.0f), TextColor, 0.5f);
	}

	// The Keimpelz pelt over the top of the panel, its number in the middle
	if (bShowKeimpelz)
	{
		// In the painted frame of the Floromant (overhaul 2026-11-04) the pelt lies in the moss groove along its top edge
		const bool bInGroove = bPaintedFrame;
		// (2026-11-04: the rendered fur of 408 x 40 overhangs the groove a little, its roots on the groove floor; the groove
		// ends before the menu medallions)
		const FVector2f BarAt = O + (bInGroove ? FVector2f(205.0f, 15.0f) : FVector2f(196.0f, -20.0f));
		const FVector2f BarSize = bInGroove ? FVector2f(408.0f, 40.0f) : FVector2f(488.0f, 40.0f);
		PaintBox(OutDrawElements, L + 6, &KeimpelzBarBrush, BarAt, BarSize);
		PaintText(OutDrawElements, L + 7, KeimpelzText, NumberFont, BarAt + FVector2f(BarSize.X * 0.5f, bInGroove ? 12.0f : 7.0f), TextColor, 0.5f);
	}

	// Nid veins wound round a round button once the Nid has seized it, between its plate and its symbol
	auto PaintRoundGrip = [&](int32 GripIndex, const FVector2f& At, float Radius)
	{
		if (RoundGripInstances.IsValidIndex(GripIndex) && RoundGripBrushes.IsValidIndex(GripIndex))
		{
			const float Size = (Radius + 2.0f) / RoundGripRing;
			PaintBox(OutDrawElements, L + 4, &RoundGripBrushes[GripIndex], At - FVector2f(Size * 0.5f), FVector2f(Size));
		}
	};

	// Round menu buttons on the upper edge: Adernbaum, Rezeptbuch, Karte
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FVector2f At = bPaintedFrame ? O + FVector2f(626.0f + Index * 30.0f, 48.0f) : O + FVector2f(548.0f + Index * 34.0f, FrameTop);
		PaintMedallion(OutDrawElements, L + 3, At, 14.0f, Frame);
		PaintRoundGrip(1 + Index, At, 14.0f);
		PaintBox(OutDrawElements, L + 5, FindTextureBrush(MenuIcons[Index]), At - FVector2f(9.0f), FVector2f(18.0f), TextColor);
	}

	// Strip above the abilities: element queue and quick slots, or the seed belt
	const int32 NumSlots = Slots.Num();
	const float BarWidth = NumSlots * SlotSize + FMath::Max(NumSlots - 1, 0) * SlotGap;
	const float BarLeft = PanelWidth * 0.5f - BarWidth * 0.5f;
	if (!Strip.IsEmpty())
	{
		const bool bWheel = ShownData->Strip == EVaelHUDStrip::HandBelt;
		if (bWheel)
		{
			PaintPlantWheel(OutDrawElements, L + 3, O + FVector2f(PanelWidth + 74.0f, SlotTop + SlotSize * 0.5f - 6.0f), Frame, TextColor, DimText);
		}
		const bool bSeeds = ShownData->Strip == EVaelHUDStrip::SeedBelt || ShownData->Strip == EVaelHUDStrip::HandBelt;
		const float Dot = bSeeds ? 20.0f : 16.0f;
		const float Step = Dot + 6.0f;
		for (int32 Index = 0; !bWheel && Index < Strip.Num(); ++Index)
		{
			const FStripEntry& Entry = Strip[Index];
			const FVector2f At = O + FVector2f(BarLeft + Index * Step, StripTop);
			PaintBox(OutDrawElements, L + 3, &MedallionBrush, At, FVector2f(Dot), Entry.bPicked ? TextColor : Frame * 0.7f);
			if (bSeeds)
			{
				PaintBox(OutDrawElements, L + 4, FindTextureBrush(SeedIcon), At + FVector2f(3.0f), FVector2f(Dot - 6.0f), Entry.Color);
			}
			else if (Entry.bFilled)
			{
				PaintBox(OutDrawElements, L + 4, &BadgeBrush, At + FVector2f(3.0f), FVector2f(Dot - 6.0f), Entry.Color);
			}
		}
		if (bSeeds && !bWheel && Glyphs != EVaelInputGlyphs::Keyboard)
		{
			PaintButton(OutDrawElements, L + 4, EVaelHUDButton::DPad, FText::GetEmpty(), O + FVector2f(BarLeft + Strip.Num() * Step + 8.0f, StripTop + Dot * 0.5f), 9.0f);
		}
		if (!bWheel)
		{
			PaintText(OutDrawElements, L + 5, StripLabel, SmallFont, O + FVector2f(BarLeft + Strip.Num() * Step + (bSeeds ? 24.0f : 6.0f), StripTop + 1.0f), DimText);
		}

		// Small glowing badges left of the queue for the elements the surroundings give right now
		for (int32 Index = 0; Index < NearbyElements.Num(); ++Index)
		{
			const FVector2f At = O + FVector2f(BarLeft - 8.0f - (Index + 1) * 13.0f, StripTop + 3.0f);
			PaintBox(OutDrawElements, L + 4, &BadgeBrush, At, FVector2f(10.0f), NearbyElements[Index] * 1.4f);
		}

		for (int32 Index = 0; Index < QuickSlots.Num(); ++Index)
		{
			const FStripEntry& Entry = QuickSlots[Index];
			const FVector2f At = O + FVector2f(BarLeft + BarWidth - (QuickSlots.Num() - Index) * 22.0f, StripTop);
			PaintBox(OutDrawElements, L + 3, &SlotBrush, At, FVector2f(18.0f), Frame * 0.7f);
			if (Entry.bFilled)
			{
				PaintBox(OutDrawElements, L + 4, &BadgeBrush, At + FVector2f(4.0f), FVector2f(10.0f), Entry.bPicked ? Entry.Color : Entry.Color * 0.4f);
			}
		}
	}

	// Ability slots: picture, button badge, name below, cooldown as a dark wipe with the seconds
	for (int32 Index = 0; Index < NumSlots; ++Index)
	{
		const FSlotState& State = Slots[Index];
		const FVector2f At = O + FVector2f(BarLeft + Index * (SlotSize + SlotGap), SlotTop);
		// With a painted rim the drawn slot is only the dark ground inside it
		const bool bPaintedSlot = FindTextureBrush(ShownData->SlotPicture) != nullptr;
		const float Inset = bPaintedSlot ? 7.0f : 0.0f;
		// A box inside the slot, Margin from its edge, swollen around the middle by the beat of the Nid slot
		const FVector2f Middle = At + FVector2f(SlotSize * 0.5f);
		auto BoxAt = [&](float Margin) { return Middle - FVector2f((SlotSize * 0.5f - Margin) * State.Scale); };
		auto BoxSize = [&](float Margin) { return FVector2f((SlotSize - 2.0f * Margin) * State.Scale); };
		PaintBox(OutDrawElements, L + 2, &SlotBrush, BoxAt(Inset), BoxSize(Inset), bPaintedSlot ? FLinearColor(0.25f, 0.22f, 0.2f) : State.bLit ? FLinearColor(1.4f, 1.3f, 1.15f) : FLinearColor::White);
		const FLinearColor IconTint = State.IconColor * (State.bDim ? 0.35f : 1.0f);
		if (State.Painting != nullptr)
		{
			PaintBox(OutDrawElements, L + 3, State.Painting, BoxAt(Inset), BoxSize(Inset), IconTint);
		}
		else
		{
			PaintBox(OutDrawElements, L + 3, State.Icon, BoxAt(14.0f), BoxSize(14.0f), IconTint);
		}
		if (const FSlateBrush* Rim = FindTextureBrush(ShownData->SlotPicture))
		{
			PaintBox(OutDrawElements, L + 4, Rim, BoxAt(-5.0f), BoxSize(-5.0f), State.bLit ? FLinearColor(1.5f, 1.4f, 1.25f) : FLinearColor::White);
		}
		if (State.bNidHeart && VeinHeartInstance != nullptr)
		{
			const float HeartMargin = (SlotSize - NidHeartSize) * 0.5f;
			PaintBox(OutDrawElements, L + 5, &VeinHeartBrush, BoxAt(HeartMargin), BoxSize(HeartMargin));
		}
		if (SlotGripInstances.IsValidIndex(Index) && SlotGripInstances[Index] != nullptr)
		{
			// Seized by the Nid: veins wound tight round the silver rim
			PaintBox(OutDrawElements, L + 5, &SlotGripBrushes[Index], Middle - FVector2f(SlotGripSize * 0.5f), FVector2f(SlotGripSize));
		}

		if (State.CooldownLeft > 0.0f && CooldownBrushes.IsValidIndex(Index))
		{
			PaintBox(OutDrawElements, L + 5, &CooldownBrushes[Index], At + FVector2f(4.0f), FVector2f(SlotSize - 8.0f));
			if (!State.bNoSeconds)
			{
				PaintText(OutDrawElements, L + 6, FText::AsNumber(FMath::CeilToInt(State.CooldownLeft)), NumberFont, At + FVector2f(SlotSize * 0.5f, SlotSize * 0.5f - 12.0f), TextColor, 0.5f);
			}
		}

		PaintButton(OutDrawElements, L + 6, State.Button, State.KeyboardKey, At + FVector2f(SlotSize - 10.0f, SlotSize - 10.0f), 13.0f);
		PaintText(OutDrawElements, L + 5, State.Name, SmallFont, At + FVector2f(SlotSize * 0.5f, SlotSize + (ShownData->bDragonInFrame ? -1.0f : 1.0f)), DimText, 0.5f, SlotSize - 4.0f);
	}

	// Potion and dodge as round buttons beside the vessels
	const FVector2f PotionAt = O + FVector2f(160.0f, 190.0f);
	PaintMedallion(OutDrawElements, L + 3, PotionAt, 18.0f, Frame);
	PaintRoundGrip(4, PotionAt, 18.0f);
	PaintBox(OutDrawElements, L + 5, FindTextureBrush(PotionIcon), PotionAt - FVector2f(11.0f), FVector2f(22.0f), Hex(0xD9, 0x57, 0x4A));
	PaintBox(OutDrawElements, L + 5, &BadgeBrush, PotionAt + FVector2f(6.0f, -22.0f), FVector2f(16.0f));
	PaintText(OutDrawElements, L + 6, PotionText, SmallFont, PotionAt + FVector2f(14.0f, -22.0f), GroundColor, 0.5f);

	// Above the head of the dragon where the frame brings one
	const FVector2f DodgeAt = O + (ShownData->bDragonInFrame ? FVector2f(712.0f, 164.0f) : FVector2f(718.0f, 190.0f));
	PaintMedallion(OutDrawElements, L + 3, DodgeAt, 17.0f, Frame);
	PaintRoundGrip(0, DodgeAt, 17.0f);
	PaintBox(OutDrawElements, L + 5, FindTextureBrush(DodgeIcon), DodgeAt - FVector2f(11.0f), FVector2f(22.0f), TextColor);
	if (DodgeLeft > 0.0f)
	{
		PaintBox(OutDrawElements, L + 6, &DodgeCooldownBrush, DodgeAt - FVector2f(15.0f), FVector2f(30.0f));
	}

	// Experience: the tail of the Urdrachin, from the end ornament of the class to a small dragon head
	const float TailEnd = ShownData->bDragonInFrame || bPaintedFrame ? 650.0f : TailRight;
	PaintBox(OutDrawElements, L + 3, &TailBrush, O + FVector2f(TailLeft, TailTop), FVector2f(TailEnd - TailLeft, TailHeight));
	if (ShownData->bDragonInFrame)
	{
		PaintBox(OutDrawElements, L + 4, FindTextureBrush(ShownData->ScalesPicture), O + FVector2f(TailLeft, TailTop), FVector2f(TailEnd - TailLeft, TailHeight));
		PaintBox(OutDrawElements, L + 6, FindTextureBrush(ShownData->DragonPicture), O + FVector2f(630.0f, 125.0f), FVector2f(140.0f, 120.0f));
		PaintBox(OutDrawElements, L + 6, FindTextureBrush(ShownData->DragonTailPicture), O + FVector2f(110.0f, 118.0f), FVector2f(140.0f, 120.0f));
	}
	else if (bPaintedFrame && !ShownData->ScalesPicture.IsNull())
	{
		// The vine of the Floromant over her experience (overhaul 2026-11-04)
		PaintBox(OutDrawElements, L + 4, FindTextureBrush(ShownData->ScalesPicture), O + FVector2f(TailLeft, TailTop), FVector2f(TailEnd - TailLeft, TailHeight));
	}
	else if (!bPaintedFrame)
	{
		// (the painted Floromant frame has the channel of the experience in its wood, without the old end pieces)
		PaintBox(OutDrawElements, L + 4, FindTextureBrush(ShownData->BarEnd), O + FVector2f(TailLeft - 28.0f, TailTop - 7.0f), FVector2f(28.0f), Frame);
		PaintBox(OutDrawElements, L + 4, FindTextureBrush(DragonHeadTexture), O + FVector2f(TailRight - 2.0f, TailTop - 9.0f), FVector2f(32.0f), Frame);
	}

	return L + 8;
}

#undef LOCTEXT_NAMESPACE

// ---------------------------------------------------------------- Plant wheel (Floromant)

int32 UVaelPlayerHUDWidget::PaintMageHud(FSlateWindowElementList& Out, int32 L, const FVector2f& O) const
{
	// Places are pixels of the painted sheet 1_HUD.png; the picture is the part HudX0..+HudW, HudY0..+HudH of it (vael_tripo_magier.py,
	// HUD_X0 ...), as wide as the panel and standing on its bottom
	constexpr float HudX0 = 168.0f;
	constexpr float HudY0 = 200.0f;
	constexpr float HudW = 1016.0f;
	constexpr float HudH = 348.0f;
	const float K = PanelWidth / HudW;
	// the squares of the picture against the slots of the drawn HUD, for the veins made for those
	const float SquareScale = 76.0f * K / SlotSize;
	// the tail of experience lies under the picture: two layers below everything else
	const int32 Under = L;
	L += 2;
	// lifted a little: the bottom ornaments of the picture hung off the screen
	const FVector2f TopLeft = O + FVector2f(0.0f, PanelHeight - HudH * K - 90.0f);
	const auto P = [&TopLeft, K](float X, float Y) { return TopLeft + FVector2f(X - HudX0, Y - HudY0) * K; };
	const FSlateBrush* White = FindTextureBrush(WhiteTexture);
	const FLinearColor DimText = TextColor.CopyWithNewOpacity(0.7f);
	const FLinearColor GlowLine(0.42f, 0.82f, 1.0f);
	const auto PaintFrameLines = [&](const FVector2f& At, const FVector2f& Size, const FLinearColor& Color, float Thick)
	{
		PaintBox(Out, L + 3, White, At, FVector2f(Size.X, Thick), Color);
		PaintBox(Out, L + 3, White, At + FVector2f(0.0f, Size.Y - Thick), FVector2f(Size.X, Thick), Color);
		PaintBox(Out, L + 3, White, At, FVector2f(Thick, Size.Y), Color);
		PaintBox(Out, L + 3, White, At + FVector2f(Size.X - Thick, 0.0f), FVector2f(Thick, Size.Y), Color);
	};

	PaintBox(Out, L, MageFrameInstance != nullptr ? &MageFrameBrush : FindTextureBrush(MageHudPicture), TopLeft, FVector2f(HudW, HudH) * K);

	// Experience: the glowing scales of the Urdrachin's tail, as before, run under the lower edge of the frame from orb to orb;
	// the painted tail and the wax seals lie over them. The dragon's head, cut from the painted menu frame, crowns the HUD
	const FVector2f TailAt = P(330.0f, 504.0f);
	const FVector2f TailSize(690.0f * K, 15.0f);
	PaintBox(Out, Under, &TailBrush, TailAt, TailSize);
	PaintBox(Out, Under + 1, FindTextureBrush(ShownData->ScalesPicture), TailAt, TailSize);
	PaintBox(Out, L + 3, FindTextureBrush(MageDragonHead), P(677.0f - 112.0f, 166.0f), FVector2f(224.0f, 87.0f) * K);

	// The orbs are painted full: what is spent darkens from the top like empty glass, a bright line on the surface
	const auto PaintOrb = [&](const FVector2f& C, float R, float Share, const FLinearColor& Surface, const FText& Value)
	{
		const float Level = C.Y + R - 2.0f * R * FMath::Clamp(Share, 0.0f, 1.0f);
		for (float Y = C.Y - R; Y < Level; Y += 2.0f)
		{
			const float Row = FMath::Min(2.0f, Level - Y);
			const float Dy = Y + Row * 0.5f - C.Y;
			const float Half = FMath::Sqrt(FMath::Max(R * R - Dy * Dy, 0.0f));
			PaintBox(Out, L + 1, White, FVector2f(C.X - Half, Y), FVector2f(Half * 2.0f, Row), FLinearColor(0.012f, 0.016f, 0.03f, 0.84f));
		}
		if (Share > 0.02f && Share < 0.98f)
		{
			const float Dy = Level - C.Y;
			const float Half = FMath::Sqrt(FMath::Max(R * R - Dy * Dy, 0.0f)) * 0.94f;
			PaintBox(Out, L + 2, White, FVector2f(C.X - Half, Level - 1.0f), FVector2f(Half * 2.0f, 2.0f), Surface);
		}
		PaintText(Out, L + 4, Value, NumberFont, C + FVector2f(0.0f, R * 0.18f), TextColor, 0.5f);
	};
	PaintOrb(P(270.0f, 390.0f), 50.0f * K, LifeShare, FLinearColor(1.0f, 0.5f, 0.42f, 0.9f), HealthText);
	PaintOrb(P(1080.0f, 390.0f), 50.0f * K, ClassShare, FLinearColor(0.55f, 0.85f, 1.0f, 0.9f), ResourceText);

	// Class, player and level above the frame
	PaintText(Out, L + 4, ShownData->ClassName, TitleFont, P(330.0f, 196.0f), TextColor);
	PaintText(Out, L + 4, PlayerLine, LabelFont, P(800.0f, 204.0f), DimText);

	// The seven squares: the six abilities, the potion last
	static const float SquareX[] = { 418.5f, 503.5f, 591.5f, 676.5f, 762.5f, 846.5f, 933.5f };
	const float Inner = 56.0f * K;
	const int32 NumAbilities = FMath::Min(Slots.Num(), 6);
	for (int32 Index = 0; Index < NumAbilities; ++Index)
	{
		const FSlotState& State = Slots[Index];
		const FVector2f Middle = P(SquareX[Index], 414.0f);
		const float Size = Inner * State.Scale;
		const FVector2f At = Middle - FVector2f(Size * 0.5f);
		const FLinearColor IconTint = State.IconColor * (State.bDim ? 0.35f : 1.0f);
		if (State.Painting != nullptr)
		{
			PaintBox(Out, L + 1, State.Painting, At, FVector2f(Size), IconTint);
		}
		else
		{
			PaintBox(Out, L + 1, State.Icon, Middle - FVector2f(Size * 0.32f), FVector2f(Size * 0.64f), IconTint);
		}
		if (State.bLit)
		{
			PaintFrameLines(At - FVector2f(3.0f), FVector2f(Size + 6.0f), GlowLine, 2.0f);
			PaintFrameLines(At - FVector2f(6.0f), FVector2f(Size + 12.0f), GlowLine.CopyWithNewOpacity(0.3f), 3.0f);
		}
		if (State.bNidHeart && VeinHeartInstance != nullptr)
		{
			const float Heart = NidHeartSize * SquareScale;
			PaintBox(Out, L + 2, &VeinHeartBrush, Middle - FVector2f(Heart * 0.5f), FVector2f(Heart));
		}
		// the Nid seizes the other squares from the side of R1, the farther the later (the grips are set in the tick)
		if (SlotGripInstances.IsValidIndex(Index) && SlotGripInstances[Index] != nullptr)
		{
			const float Grip = SlotGripSize * SquareScale;
			PaintBox(Out, L + 3, &SlotGripBrushes[Index], Middle - FVector2f(Grip * 0.5f), FVector2f(Grip));
		}
		if (State.CooldownLeft > 0.0f && CooldownBrushes.IsValidIndex(Index))
		{
			PaintBox(Out, L + 2, &CooldownBrushes[Index], At, FVector2f(Size));
			if (!State.bNoSeconds)
			{
				PaintText(Out, L + 4, FText::AsNumber(FMath::CeilToInt(State.CooldownLeft)), NumberFont, Middle - FVector2f(0.0f, 12.0f), TextColor, 0.5f);
			}
		}
		PaintButton(Out, L + 4, State.Button, State.KeyboardKey, Middle + FVector2f(Inner * 0.5f - 3.0f), 11.0f);
	}
	{
		const FVector2f Middle = P(SquareX[6], 414.0f);
		if (const FSlateBrush* Potion = FindTextureBrush(MagePotionPicture))
		{
			PaintBox(Out, L + 1, Potion, Middle - FVector2f(Inner * 0.48f), FVector2f(Inner * 0.96f));
		}
		else
		{
			PaintBox(Out, L + 1, FindTextureBrush(PotionIcon), Middle - FVector2f(Inner * 0.36f), FVector2f(Inner * 0.72f), Hex(0xD9, 0x57, 0x4A));
		}
		PaintBox(Out, L + 3, &BadgeBrush, Middle + FVector2f(Inner * 0.5f - 13.0f, -Inner * 0.5f - 3.0f), FVector2f(16.0f));
		PaintText(Out, L + 4, PotionText, SmallFont, Middle + FVector2f(Inner * 0.5f - 5.0f, -Inner * 0.5f - 3.0f), GroundColor, 0.5f);
	}

	// The seal: the elements queued for the next formula sit in its three holes, its name below
	static const float HoleX[] = { 654.0f, 677.0f, 701.0f };
	for (int32 Index = 0; Index < 3 && Index < Strip.Num(); ++Index)
	{
		if (Strip[Index].bFilled)
		{
			const float Hole = 17.0f * K;
			PaintBox(Out, L + 2, &BadgeBrush, P(HoleX[Index], 311.0f) - FVector2f(Hole * 0.5f), FVector2f(Hole), Strip[Index].Color * 1.3f);
		}
	}
	PaintText(Out, L + 4, StripLabel, SmallFont, P(677.0f, 343.0f), DimText, 0.5f, 160.0f);

	// The quick formulas among the faint signs on the right, the elements nearby among those on the left
	for (int32 Index = 0; Index < QuickSlots.Num(); ++Index)
	{
		const FStripEntry& Entry = QuickSlots[Index];
		const FVector2f At = P(850.0f + Index * 30.0f, 335.0f) - FVector2f(11.0f * K);
		PaintBox(Out, L + 1, White, At, FVector2f(22.0f * K), FLinearColor(0.015f, 0.02f, 0.04f, 0.75f));
		PaintFrameLines(At, FVector2f(22.0f * K), FLinearColor(0.55f, 0.58f, 0.62f, 0.8f), 1.0f);
		if (Entry.bFilled)
		{
			PaintBox(Out, L + 2, &BadgeBrush, At + FVector2f(4.0f * K), FVector2f(14.0f * K), Entry.bPicked ? Entry.Color : Entry.Color * 0.4f);
		}
	}
	for (int32 Index = 0; Index < NearbyElements.Num(); ++Index)
	{
		PaintBox(Out, L + 2, &BadgeBrush, P(440.0f + Index * 22.0f, 335.0f) - FVector2f(6.0f * K), FVector2f(12.0f * K), NearbyElements[Index] * 1.4f);
	}

	// Dodge in the small ring at the right (the level stands in the line above the frame)
	const FVector2f DodgeAt = P(975.0f, 472.0f);
	PaintBox(Out, L + 2, FindTextureBrush(DodgeIcon), DodgeAt - FVector2f(10.0f), FVector2f(20.0f), TextColor);
	if (DodgeLeft > 0.0f)
	{
		PaintBox(Out, L + 3, &DodgeCooldownBrush, DodgeAt - FVector2f(13.0f), FVector2f(26.0f));
	}

	return L + 6;
}

void UVaelPlayerHUDWidget::PaintPlantWheel(FSlateWindowElementList& Out, int32 Layer, const FVector2f& Center, const FLinearColor& Frame, const FLinearColor& Bright, const FLinearColor& DimText) const
{
	const int32 Count = Strip.Num();
	if (Count == 0)
	{
		return;
	}
	int32 Picked = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Picked = Strip[Index].bPicked ? Index : Picked;
	}

	// The wheel rolls the short way round to the picked place, easing in with a small overshoot
	const auto Wrap = [Count](float Value)
	{
		Value = FMath::Fmod(Value, static_cast<float>(Count));
		Value += Value < -Count * 0.5f ? Count : 0.0f;
		Value -= Value > Count * 0.5f ? Count : 0.0f;
		return Value;
	};
	const float DeltaTime = FMath::Min(static_cast<float>(FApp::GetDeltaTime()), 0.1f);
	WheelRoll = FMath::Fmod(WheelRoll + Wrap(Picked - WheelRoll) * FMath::Min(1.0f, DeltaTime * 11.0f) + Count, static_cast<float>(Count));

	// Medallions of the path: gold rimmed on the light path, dark red on the shadow path, plain before the vow
	const FLinearColor PathRim = Path == EVaelPath::Light ? FLinearColor(1.0f, 0.85f, 0.45f) : Path == EVaelPath::Shadow ? FLinearColor(0.6f, 0.08f, 0.1f) : Frame;
	const float Spacing = 72.0f;
	const float BigRadius = 42.0f;
	const float SmallRadius = 23.0f;

	// The frame of the wheel: the painted pod of root wood it rolls in, or a dark slot without it
	if (const FSlateBrush* Pod = FindTextureBrush(PlantWheelPicture))
	{
		PaintBox(Out, Layer, Pod, Center - FVector2f(70.0f, 120.0f), FVector2f(140.0f, 240.0f));
	}
	else
	{
		PaintBox(Out, Layer, &MedallionBrush, Center - FVector2f(BigRadius + 12.0f), FVector2f((BigRadius + 12.0f) * 2.0f), FLinearColor(0.05f, 0.05f, 0.04f, 0.65f));
	}

	// Back to front: the far ones first, the picked one last on top
	TArray<int32, TInlineAllocator<8>> Order;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Order.Add(Index);
	}
	Order.Sort([&](int32 X, int32 Y) { return FMath::Abs(Wrap(X - WheelRoll)) > FMath::Abs(Wrap(Y - WheelRoll)); });
	for (const int32 Index : Order)
	{
		const float Offset = Wrap(Index - WheelRoll);
		const float Near = FMath::Abs(Offset);
		if (Near > 1.6f)
		{
			continue;
		}
		const FStripEntry& Entry = Strip[Index];
		const float Blend = FMath::Min(Near, 1.0f);
		const float Radius = FMath::Lerp(BigRadius, SmallRadius, Blend) * (1.0f - 0.25f * FMath::Max(Near - 1.0f, 0.0f));
		const float Fade = FMath::Clamp(1.0f - 0.45f * Near, 0.0f, 1.0f);
		const FVector2f At = Center + FVector2f(0.0f, Offset * Spacing);
		// Before the vow a medallion turned to its shadow side gets a dark red rim
		const FLinearColor SideRim = Path == EVaelPath::None && Entry.bShadowSide ? FLinearColor(0.55f, 0.07f, 0.09f) : PathRim;
		const FLinearColor Rim = FMath::Lerp(SideRim * 1.3f, Frame * 0.7f, Blend) * Fade;
		PaintMedallion(Out, Layer + 1, At, Radius, Rim);

		// Just turned, the picked medallion spins like a coin: it narrows, shows its other side and widens again
		const float TurnSeconds = 0.36f;
		const bool bTurning = Entry.bPicked && WheelFlipAge < TurnSeconds;
		const float Width = bTurning ? FMath::Max(FMath::Abs(FMath::Cos(UE_PI * WheelFlipAge / TurnSeconds)), 0.05f) : 1.0f;
		const FSlateBrush* Face = bTurning && WheelFlipAge < TurnSeconds * 0.5f && Entry.OtherPicture != nullptr ? Entry.OtherPicture : Entry.Picture;
		if (Entry.bFilled && Face != nullptr)
		{
			// The ink painting of the plant fills the medallion
			const FVector2f Half(Radius * 0.8f * Width, Radius * 0.8f);
			PaintBox(Out, Layer + 1, Face, At - Half, Half * 2.0f, FLinearColor(Fade, Fade, Fade, 1.0f));
		}
		else if (Entry.bFilled)
		{
			// No painting yet: the seed in the plant colour
			PaintBox(Out, Layer + 3, FindTextureBrush(SeedIcon), At - FVector2f(Radius * 0.62f), FVector2f(Radius * 1.24f), Entry.Color * Fade * (Near < 0.5f ? 1.25f : 0.8f));
		}
		else
		{
			// An empty place: only the dark socket
			PaintBox(Out, Layer + 3, &MedallionBrush, At - FVector2f(Radius * 0.5f), FVector2f(Radius), FLinearColor(0.08f, 0.07f, 0.06f, Fade));
		}
	}

	// The picked plant's name beside the wheel, the d-pad that turns it below
	const FStripEntry& Shown = Strip[Picked];

	// In the twilight the right hand grows the shadow form: a small dark medallion of it hangs at the picked one
	if (Path == EVaelPath::Twilight && Shown.bFilled && !Shown.bLightOnly && Shown.OtherPicture != nullptr)
	{
		const FVector2f Twin = Center + FVector2f(BigRadius * 0.78f, BigRadius * 0.62f);
		PaintMedallion(Out, Layer + 4, Twin, 15.0f, FLinearColor(0.55f, 0.07f, 0.09f));
		PaintBox(Out, Layer + 4, Shown.OtherPicture, Twin - FVector2f(12.0f), FVector2f(24.0f));
	}
	// A plant of the light only (Mondtraufe) says so under its name
	if (Shown.bLightOnly)
	{
		PaintText(Out, Layer + 5, NSLOCTEXT("VaelHUD", "LightOnly", "nur Licht"), SmallFont, Center + FVector2f(BigRadius + 70.0f, 12.0f), FLinearColor(1.0f, 0.82f, 0.9f));
	}
	PaintText(Out, Layer + 5, Shown.Label, LabelFont, Center + FVector2f(BigRadius + 16.0f, -12.0f), Bright);
	if (Glyphs != EVaelInputGlyphs::Keyboard)
	{
		PaintButton(Out, Layer + 5, EVaelHUDButton::DPad, FText::GetEmpty(), Center + FVector2f(BigRadius + 24.0f, 20.0f), 8.0f);
	}
	PaintText(Out, Layer + 5, FText::FromString(FString::Printf(TEXT("%d/%d"), Picked + 1, Count)), SmallFont, Center + FVector2f(BigRadius + 38.0f, 12.0f), DimText);
}
