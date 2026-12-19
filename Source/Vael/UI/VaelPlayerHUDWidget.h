// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "Floromant/VaelFloromantSettings.h"
#include "UI/VaelHUDClassData.h"
#include "UI/VaelUISettings.h"
#include "VaelPlayerHUDWidget.generated.h"

enum class EVaelArtKey : uint8;
class AVaelCharacter;
class AVaelPlayerController;
class UFontFace;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture2D;

/**
 *  Panel of one player at the bottom of the shared screen: life vessel, ability bar and class vessel in a frame of the class,
 *  class name, level and sworn way above, the tail of the Urdrachin as experience bar below.
 *  Player 1 sits bottom left, player 2 bottom right, players 3 and 4 above them. Everything is painted in design pixels
 *  of a 1920 × 1080 screen and scales with the screen; the look of each class comes from its UVaelHUDClassData.
 *  WBP_SpielerHUD is made from this class, so its pictures and colours can be tuned in the editor.
 */
UCLASS()
class UVaelPlayerHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Constructor */
	UVaelPlayerHUDWidget(const FObjectInitializer& ObjectInitializer);

	/** Player whose panel this is */
	void SetPlayer(AVaelPlayerController* InPlayer);
	AVaelPlayerController* GetPlayer() const { return Player.Get(); }

	/** Shows the look of another class, like "Tamer", to judge it before the class can be played; empty for the own class */
	void SetPreviewClass(const FString& ClassName) { PreviewClass = ClassName; }

	/** Size of the panel in design pixels */
	static constexpr float PanelWidth = 880.0f;
	static constexpr float PanelHeight = 230.0f;

protected:

	//~Begin UUserWidget
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	//~End UUserWidget

	/** Shared pictures and materials of every class */
	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UMaterialInterface> LifeVesselMaterial;

	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UMaterialInterface> CooldownMaterial;

	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UMaterialInterface> TailMaterial;

	/** Wreath of Nid veins grown over the silver rim of the Nid slot, the heart the veins of the frame start from */
	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UMaterialInterface> VeinHeartMaterial;

	/** Veins of the awakened Nid that seize the other buttons with the corruption, drawn with VeinHeartMaterial:
	 *  around a slot coming from the right or from the left (the side of the Nid slot), and around a round button */
	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> SlotGripFromRight;

	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> SlotGripFromLeft;

	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> RoundGrip;

	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UMaterialInterface> MedallionMaterial;

	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UMaterialInterface> BadgeMaterial;

	/** Painted glass, metal and claw of the life vessel, over the liquid; without it the drawn placeholder and the claw silhouette show */
	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> LifeVesselPicture;

	/** The painted pod of root wood the plant wheel of the Floromant rolls in */
	UPROPERTY(Transient)
	TSoftObjectPtr<UTexture2D> PlantWheelPicture;

	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> ClawTexture;

	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> ClawThornsTexture;

	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> DragonHeadTexture;

	/** Badges of the three ways: light, shadow, twilight */
	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> PathTextures[3];

	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> PotionIcon;

	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> DodgeIcon;

	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> SeedIcon;

	/** The furry green bar of the Floromant's Keimpelz pelt over the top of the panel, an instance of M_HUD_Pelz */
	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UMaterialInterface> KeimpelzBarMaterial;

	/** Round menu buttons at the edge: Adernbaum, Rezeptbuch, Karte */
	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> MenuIcons[3];

	/** Fonts (OFL): titles IM Fell English SC, text Alegreya Sans */
	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UFontFace> TitleFontFace;

	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UFontFace> TextFontFace;

	/** Font of the labels: the same hand as the titles, the small texts keep the plainer one */
	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UFontFace> LabelFontFace;

	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UFontFace> TextBoldFontFace;

	/** Ground and text colour of the panel */
	UPROPERTY(EditDefaultsOnly, Category="Look")
	FLinearColor GroundColor;

	UPROPERTY(EditDefaultsOnly, Category="Look")
	FLinearColor TextColor;

private:

	/** Everything a frame of painting needs, gathered in the tick so painting stays read only */
	struct FSlotState
	{
		FText Name;
		const FSlateBrush* Icon = nullptr;
		const FSlateBrush* Painting = nullptr;
		EVaelHUDButton Button = EVaelHUDButton::Cross;
		FText KeyboardKey;
		FLinearColor IconColor = FLinearColor::White;
		float CooldownLeft = 0.0f;
		bool bLit = false;
		bool bDim = false;
		/** The awakened Nid slot swells with each beat */
		float Scale = 1.0f;
		/** The Nid slot: the veins grow over its rim */
		bool bNidHeart = false;
		/** The wipe shows a share, not seconds (the plant bar of a hand, a reload) */
		bool bNoSeconds = false;
	};

	/** A button with an art of the fire limb on it shows the art; false if it keeps its own work */
	static bool ShowFireArt(const class UVaelFloromantComponent* Floromant, EVaelArtKey Key, FSlotState& State, float& Total);

	/** The knot of the Adernbaum on a free button (2026-12-17); returns the knot so a case can show its own look */
	static FName ShowSlot(const class UVaelFloromantComponent* Floromant, EVaelArtKey Key, FSlotState& State, float& Total);

	struct FStripEntry
	{
		FLinearColor Color = FLinearColor::White;
		bool bFilled = false;
		bool bPicked = false;
		FText Label;
		/** The ink picture of a plant on the plant wheel */
		const FSlateBrush* Picture = nullptr;
		/** The other side of its medallion, its form, and whether it has only its light */
		const FSlateBrush* OtherPicture = nullptr;
		bool bShadowSide = false;
		bool bLightOnly = false;
	};

	/** Look of the class the panel shows, the own or the previewed one */
	UVaelHUDClassData* FindClassData(const AVaelCharacter* Character) const;

	/** Makes the instances and brushes of a class once it is shown */
	void ApplyClassData(UVaelHUDClassData* Data);

	/** Brush of a picture, loaded once; null while the picture is missing */
	const FSlateBrush* GetTextureBrush(const TSoftObjectPtr<UTexture2D>& Texture);

	/** Brush of a picture loaded before, for painting */
	const FSlateBrush* FindTextureBrush(const TSoftObjectPtr<UTexture2D>& Texture) const;

	/** Brush around a material instance; keeps the material alive with the widget */
	void SetMaterialBrush(FSlateBrush& Brush, UMaterialInterface* Material);

	/** Index of the Nid slot among the abilities of a class, or INDEX_NONE */
	static int32 FindNidSlot(const UVaelHUDClassData* Data);

	/** Builds the fonts from the font faces */
	void BuildFonts();

	/** A small round button: its ground and the painted rim of the class where there is one */
	void PaintMedallion(FSlateWindowElementList& Out, int32 Layer, const FVector2f& Center, float Radius, const FLinearColor& Tint) const;

	/** Painting helpers, all in design pixels of the panel */
	void PaintBox(FSlateWindowElementList& Out, int32 Layer, const FSlateBrush* Brush, const FVector2f& Position, const FVector2f& Size, const FLinearColor& Tint = FLinearColor::White) const;
	void PaintText(FSlateWindowElementList& Out, int32 Layer, const FText& Text, const FSlateFontInfo& Font, const FVector2f& Position, const FLinearColor& Color, float Alignment = 0.0f, float MaxWidth = 0.0f) const;
	void PaintButton(FSlateWindowElementList& Out, int32 Layer, EVaelHUDButton Button, const FText& KeyboardKey, const FVector2f& Center, float Radius) const;
	void PaintLines(FSlateWindowElementList& Out, int32 Layer, const TArray<FVector2f>& Points, const FLinearColor& Color, float Thickness) const;

	TWeakObjectPtr<AVaelPlayerController> Player;
	FString PreviewClass;

	/** Class shown right now and its instances */
	UPROPERTY(Transient)
	TObjectPtr<UVaelHUDClassData> ShownData;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FrameInstance;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ClassVesselInstance;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LifeVesselInstance;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TailInstance;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> CooldownInstances;

	/** Nid veins seizing each ability slot, and the round buttons: dodge, the three menus, potion */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> SlotGripInstances;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> RoundGripInstances;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DodgeCooldownInstance;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> KeimpelzBarInstance;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> VeinHeartInstance;

	/** Pictures loaded for the brushes */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> LoadedResources;

	TMap<FSoftObjectPath, TSharedPtr<FSlateBrush>> TextureBrushes;
	FSlateBrush FrameBrush;
	FSlateBrush ClassVesselBrush;
	FSlateBrush LifeVesselBrush;
	FSlateBrush TailBrush;
	FSlateBrush SlotBrush;
	FSlateBrush MedallionBrush;
	FSlateBrush BadgeBrush;
	FSlateBrush DodgeCooldownBrush;
	FSlateBrush KeimpelzBarBrush;
	FSlateBrush VeinHeartBrush;
	TArray<FSlateBrush> CooldownBrushes;
	TArray<FSlateBrush> SlotGripBrushes;
	TArray<FSlateBrush> RoundGripBrushes;

	FSlateFontInfo TitleFont;
	FSlateFontInfo LabelFont;
	FSlateFontInfo SmallFont;
	FSlateFontInfo NumberFont;

	/** Gathered in the tick */
	TArray<FSlotState> Slots;
	TArray<FStripEntry> Strip;
	TArray<FStripEntry> QuickSlots;
	FText StripLabel;

	/** Colors of the elements the surroundings give right now, looked up a few times a second */
	TArray<FLinearColor> NearbyElements;
	float NextNearbyCheck = 0.0f;
	FText PlayerLine;
	FText LevelText;
	FText PotionText;
	FText HealthText;
	FText ResourceText;

	/** The Keimpelz pelt of a Floromant: shown at all, and its number */
	bool bShowKeimpelz = false;
	FText KeimpelzText;
	/** The heat bar of the Glutkrone (Boris 11.12.): the heat in his plates 0..60 (shown gliding), its pressure stage 1..3,
	 *  and whether he is drawing a fire in right now */
	bool bShowGlutBar = false;
	float GlutBarHeat = 0.0f;
	int32 GlutBarStage = 1;
	bool bGlutBarDrawing = false;

	/** The pelt as shown: its fill glides after the real one; how much it is growing back now, and the flash after Keimpelz was taken */
	float ShownKeimpelz = -1.0f;
	float KeimpelzGrowing = 0.0f;
	float KeimpelzShed = 0.0f;
	float LastKeimpelzTarget = 0.0f;

	/** Floromant: her moth is the Nid heart (no Nid slot); how hard it glows on the beat now, and the corruption shown (0 to 1) */
	bool bMothHeart = false;
	float MothBeat = 0.0f;
	float ShownCorruption = 0.0f;
	/** The Saft vessel's own colours, kept to blend them towards the Nid */
	bool bVesselColorsKept = false;
	FLinearColor VesselLiquid = FLinearColor::Black;
	FLinearColor VesselSurface = FLinearColor::Black;
	EVaelInputGlyphs Glyphs = EVaelInputGlyphs::Keyboard;
	int32 PlayerSlot = 0;
	EVaelPath Path = EVaelPath::None;

	/** The plant wheel of a Floromant (Boris 2026-11-04): where it has rolled to (eases towards the picked place) */
	mutable float WheelRoll = 0.0f;

	/** Seconds since a medallion was turned, from the Floromant, for the coin turn on the wheel */
	float WheelFlipAge = 10.0f;

	/** Paints the plant wheel: the picked plant big in its frame, its neighbours above and below smaller, rolling */
	void PaintPlantWheel(FSlateWindowElementList& Out, int32 Layer, const FVector2f& Center, const FLinearColor& Frame, const FLinearColor& Bright, const FLinearColor& DimText) const;
	float DodgeLeft = 0.0f;
	/** Phase (0..1) of the heartbeat of the Nid slot; the veins of the frame beat with it */
	float NidBeatPhase = 0.0f;
	bool bHasPlayer = false;

	/** True while the frame of the class is the painted one: its corners and middle are part of the picture */
	bool bPaintedFrame = false;

	/** The mage's HUD painted by Tripo (Boris 18.11., Tools/HUD/vael_tripo_magier.py, cut out of 1_HUD.png): the frame with the two
	 *  orbs, seven squares (the six abilities and the potion), the seal with three holes (the queued elements) */
	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> MageHudPicture;

	/** A plain white picture for boxes of one colour */
	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> WhiteTexture;

	/** For the Nid veins over the painted mage HUD (Boris 18.11.): where the frame is (R) and its gems (G), and the veins grown
	 *  from the R1 square (Tools/HUD/vael_tripo_magier.py, adern); laid with the picture into the frame material of the class */
	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> MageHudMask;

	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> MageHudVeins;

	/** The dragon head of the painted menu frame, cut out, crowning the HUD like the menu */
	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> MageDragonHead;

	/** The painted healing potion (the item picture of the Heiltrank) in the potion square */
	UPROPERTY(EditDefaultsOnly, Category="Look")
	TSoftObjectPtr<UTexture2D> MagePotionPicture;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MageFrameInstance;

	FSlateBrush MageFrameBrush;

	/** True while the painted mage HUD is shown in place of the drawn frame; the shares of the orbs and of the experience */
	bool bMageHud = false;
	float LifeShare = 1.0f;
	float ClassShare = 1.0f;
	float ExperienceShare = 0.0f;

	/** Paints the mage's HUD; O is the top left corner of the panel */
	int32 PaintMageHud(FSlateWindowElementList& Out, int32 Layer, const FVector2f& O) const;
};
