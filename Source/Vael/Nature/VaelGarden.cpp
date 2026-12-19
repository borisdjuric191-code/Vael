// Copyright Epic Games, Inc. All Rights Reserved.

#include "Nature/VaelGarden.h"
#include "Floromant/VaelFloromantSettings.h"
#include "World/VaelBalance.h"
#include "AbilitySystemComponent.h"
#include "Combat/VaelAttributeSet.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Creatures/VaelCreature.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Items/VaelMaterial.h"
#include "Items/VaelMaterialBag.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Nature/VaelHarvestable.h"
#include "Nature/VaelRainBloom.h"
#include "Player/VaelCharacter.h"
#include "Save/VaelSaveGame.h"
#include "Save/VaelSaveSubsystem.h"
#include "Story/VaelNpc.h"
#include "UI/VaelCombatTextSubsystem.h"
#include "UI/VaelNoticeSubsystem.h"
#include "UObject/ConstructorHelpers.h"
#include "Vael.h"
#include "VaelAssets.h"
#include "TimerManager.h"
#include "World/VaelGround.h"
#include "World/VaelRegion.h"
#include "Floromant/VaelAdernbaum.h"
#include "Floromant/VaelFloromantComponent.h"
#include "Floromant/VaelPlantArmComponent.h"
#include "Floromant/VaelPlantArmData.h"

#define LOCTEXT_NAMESPACE "VaelGarden"

namespace
{
	/** Size of the engine shapes in cm */
	constexpr float GardenShapeSize = 100.0f;

	/** Height of the pot in cm, and how big the grown plant is shown in it */
	constexpr float GardenPotHeight = 45.0f;
	constexpr float GardenPotPlantScale = 0.55f;

	/** The green is projected this far up and down from the ground in cm, so it also climbs the foot of walls */
	constexpr float GreenDepth = 160.0f;

	/** Seconds between two looks at how far the green should reach, and how fast it follows, in cm per second at least */
	constexpr float GreenAskInterval = 0.5f;
	constexpr float GreenFollowSpeed = 25.0f;

	/** Tufts sprout once the green has passed them by this share, keep this far from the plant in cm,
	 *  stand at most this much higher or lower than it and take this many seconds to grow up */
	constexpr float TuftBehindEdge = 0.85f;
	constexpr float TuftMinDistance = 90.0f;

	/** Tufts keep this far in cm from everything that is sown or can be gathered, so nothing is overgrown */
	constexpr float TuftClearance = 90.0f;
	constexpr float TuftMaxHeightDifference = 120.0f;
	constexpr float TuftGrowSeconds = 3.0f;

	const FLinearColor GardenNoticeColor(0.6f, 1.0f, 0.55f);
	const FLinearColor GardenSproutColor(0.35f, 0.9f, 0.4f);

	/** Name of the map as the save knows it */
	FName GardenLevelName(const UWorld* World)
	{
		return FName(*UWorld::RemovePIEPrefix(World->GetMapName()));
	}

	FVaelLootEntry GardenSeeds(const TSoftObjectPtr<UVaelMaterial>& Seed, int32 Count)
	{
		FVaelLootEntry Entry;
		Entry.Material = Seed;
		Entry.Chance = 1.0f;
		Entry.MinCount = Count;
		Entry.MaxCount = Count;
		return Entry;
	}

	/** One plant by weight, null if every weight is 0 */
	const FVaelSeedPlant* PickWeighted(const TArray<FVaelSeedPlant>& Plants, TFunctionRef<float(const FVaelSeedPlant&)> Weight)
	{
		float Total = 0.0f;
		for (const FVaelSeedPlant& Plant : Plants)
		{
			Total += Weight(Plant);
		}
		const FVaelSeedPlant* Picked = nullptr;
		float Roll = FMath::FRand() * Total;
		for (const FVaelSeedPlant& Plant : Plants)
		{
			const float Share = Weight(Plant);
			if (Share <= 0.0f)
			{
				continue;
			}
			Picked = &Plant;
			Roll -= Share;
			if (Roll <= 0.0f)
			{
				break;
			}
		}
		return Picked;
	}
}

UVaelGardenSettings::UVaelGardenSettings()
{
	SurpriseSeed = TSoftObjectPtr<UVaelMaterial>(FSoftObjectPath(TEXT("/Game/Vael/Items/Materials/DA_Material_Ueberraschungssaat.DA_Material_Ueberraschungssaat")));

	const auto Ingredient = [](const TCHAR* Name)
	{
		return TSoftObjectPtr<UVaelMaterial>(FSoftObjectPath(FString::Printf(TEXT("/Game/Vael/Items/Materials/DA_Material_%s.DA_Material_%s"), Name, Name)));
	};

	const auto Add = [this, &Ingredient](const TCHAR* Id, const FText& Name, const TCHAR* ShadowId, const FText& ShadowName, EVaelPlantRarity Rarity, float Chance, const FLinearColor& Glow, float Strength,
		std::initializer_list<const TCHAR*> LightHarvest, std::initializer_list<const TCHAR*> ShadowHarvest)
	{
		FVaelSeedPlant& Plant = Plants.AddDefaulted_GetRef();
		Plant.Id = Id;
		Plant.DisplayName = Name;
		Plant.ShadowName = ShadowName;
		Plant.Rarity = Rarity;
		Plant.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(TEXT("/Game/Vael/Requisiten/Aschenmark/%s/SM_%s.SM_%s"), Id, Id, Id)));
		Plant.ShadowMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(TEXT("/Game/Vael/Requisiten/Aschenmark/%s/SM_%s.SM_%s"), Id, ShadowId, ShadowId)));
		Plant.Seed = TSoftObjectPtr<UVaelMaterial>(FSoftObjectPath(FString::Printf(TEXT("/Game/Vael/Items/Materials/DA_Material_Samen_%s.DA_Material_Samen_%s"), Id, Id)));
		Plant.Chance = Chance;
		Plant.GlowColor = Glow;
		Plant.GlowStrength = Strength;

		for (const TCHAR* Harvest : LightHarvest)
		{
			Plant.LightHarvest.Add(Ingredient(Harvest));
		}
		for (const TCHAR* Harvest : ShadowHarvest)
		{
			Plant.ShadowHarvest.Add(Ingredient(Harvest));
		}
	};

	// The common ones first; the grove sapling is the rare prize. Shadow forms and harvest as in the Herbarium of the Lore-Bibel.
	Add(TEXT("Glimmklee"), LOCTEXT("Glimmklee", "Glimmklee"), TEXT("Schwelklee"), LOCTEXT("Schwelklee", "Schwelklee"), EVaelPlantRarity::Common, 1.0f, FLinearColor(1.0f, 0.62f, 0.15f), 1800.0f,
		{ TEXT("Glimmblatt"), TEXT("Glimmstaub") }, { TEXT("Schwelblatt"), TEXT("Schwelstaub") });
	Add(TEXT("Russrose"), LOCTEXT("Russrose", "Rußrose"), TEXT("Blutrose"), LOCTEXT("Blutrose", "Blutrose"), EVaelPlantRarity::Special, 0.8f, FLinearColor(0.2f, 1.0f, 0.5f), 1700.0f,
		{ TEXT("Russbluetenblatt"), TEXT("RosenherzNektar") }, { TEXT("Blutblatt"), TEXT("Blutnektar") });
	Add(TEXT("Taublatt"), LOCTEXT("Taublatt", "Taublatt"), TEXT("Faulblatt"), LOCTEXT("Faulblatt", "Faulblatt"), EVaelPlantRarity::Common, 0.9f, FLinearColor(0.3f, 0.85f, 1.0f), 1800.0f,
		{ TEXT("Blatttau") }, { TEXT("Faultau") });
	Add(TEXT("Milchstern"), LOCTEXT("Milchstern", "Milchstern"), TEXT("Gallstern"), LOCTEXT("Gallstern", "Gallstern"), EVaelPlantRarity::Special, 0.8f, FLinearColor(0.85f, 0.8f, 1.0f), 2000.0f,
		{ TEXT("Sternmilch"), TEXT("Sternpollen") }, { TEXT("Gallmilch"), TEXT("Gallpollen") });
	Add(TEXT("Funkenmohn"), LOCTEXT("Funkenmohn", "Funkenmohn"), TEXT("Schwarzmohn"), LOCTEXT("Schwarzmohn", "Schwarzmohn"), EVaelPlantRarity::Special, 0.8f, FLinearColor(1.0f, 0.4f, 0.1f), 2000.0f,
		{ TEXT("Knistersamen"), TEXT("Mohnbluetenblatt") }, { TEXT("Schwarzfunken"), TEXT("Schwarzmohnblatt") });
	Add(TEXT("Windhalm"), LOCTEXT("Windhalm", "Windhalm"), TEXT("Fluesterhalm"), LOCTEXT("Fluesterhalm", "Flüsterhalm"), EVaelPlantRarity::Common, 0.8f, FLinearColor(0.4f, 0.95f, 1.0f), 1700.0f,
		{ TEXT("Silberhalm"), TEXT("Halmsamen") }, { TEXT("Fluesterfaser"), TEXT("Raunsamen") });
	Add(TEXT("Schlotwinde"), LOCTEXT("Schlotwinde", "Schlotwinde"), TEXT("Wuergwinde"), LOCTEXT("Wuergwinde", "Würgwinde"), EVaelPlantRarity::Common, 0.7f, FLinearColor(1.0f, 0.8f, 0.2f), 350.0f,
		{ TEXT("Trichterpollen"), TEXT("Rankenfaser") }, { TEXT("Wuergranke"), TEXT("Dornpollen") });
	Add(TEXT("Hainschoessling"), LOCTEXT("Hainschoessling", "Hainschössling"), TEXT("Wundtrieb"), LOCTEXT("Wundtrieb", "Wundtrieb"), EVaelPlantRarity::Legendary, 0.15f, FLinearColor(1.0f, 0.88f, 0.4f), 3200.0f,
		{ TEXT("Hainblatt"), TEXT("Lichttropfen") }, { TEXT("Narbenholz"), TEXT("Narbensaft") });

	// The plants of the other regions that have an arm of the Floromant (Boris 2026-12-13). They have no ingredients for the
	// kitchen yet, so their harvest gives seeds.
	struct FMore { const TCHAR* Id; FText Name; FText Shadow; const TCHAR* Region; EVaelPlantRarity Rarity; float Chance; FLinearColor Glow; };
	const EVaelPlantRarity Common = EVaelPlantRarity::Common, Special = EVaelPlantRarity::Special, Rare = EVaelPlantRarity::Rare, Legendary = EVaelPlantRarity::Legendary;
	const FMore More[] = {
		{ TEXT("Glutdistel"), LOCTEXT("Glutdistel", "Glutdistel"), FText(), TEXT("Aschenmark"), Common, 1.0f, FLinearColor(1.0f, 0.35f, 0.08f) },
		{ TEXT("Harzkolben"), LOCTEXT("Harzkolben", "Harzkolben"), LOCTEXT("Pechkolben", "Pechkolben"), TEXT("Wurzelforst"), Common, 0.9f, FLinearColor(1.0f, 0.55f, 0.15f) },
		{ TEXT("Wachbeere"), LOCTEXT("Wachbeere", "Wachbeere"), LOCTEXT("Lauerbeere", "Lauerbeere"), TEXT("Wurzelforst"), Common, 0.9f, FLinearColor(1.0f, 0.6f, 0.45f) },
		{ TEXT("Schnappwurz"), LOCTEXT("Schnappwurz", "Schnappwurz"), LOCTEXT("Wuergmaul", "Würgmaul"), TEXT("Wurzelforst"), Common, 0.8f, FLinearColor(1.0f, 0.5f, 0.4f) },
		{ TEXT("Feenragwurz"), LOCTEXT("Feenragwurz", "Feenragwurz"), LOCTEXT("Stichragwurz", "Stichragwurz"), TEXT("Wurzelforst"), Special, 0.8f, FLinearColor(0.8f, 1.0f, 0.75f) },
		{ TEXT("Mondtraufe"), LOCTEXT("Mondtraufe", "Mondtraufe"), FText(), TEXT("Wurzelforst"), Rare, 0.4f, FLinearColor(1.0f, 0.7f, 0.85f) },
		{ TEXT("Raureifdorn"), LOCTEXT("Raureifdorn", "Raureifdorn"), LOCTEXT("Frostbiss", "Frostbiss"), TEXT("Sturmzinnen"), Common, 0.9f, FLinearColor(0.7f, 0.85f, 1.0f) },
		{ TEXT("Blitzbart"), LOCTEXT("Blitzbart", "Blitzbart"), LOCTEXT("Aschbart", "Aschbart"), TEXT("Sturmzinnen"), Common, 0.9f, FLinearColor(0.7f, 0.9f, 1.0f) },
		{ TEXT("Kliffsegel"), LOCTEXT("Kliffsegel", "Kliffsegel"), LOCTEXT("Sturzsegel", "Sturzsegel"), TEXT("Sturmzinnen"), Common, 0.9f, FLinearColor(1.0f, 0.85f, 0.45f) },
		{ TEXT("Glasurbluete"), LOCTEXT("Glasurbluete", "Glasurblüte"), LOCTEXT("Scherbenbluete", "Scherbenblüte"), TEXT("Sturmzinnen"), Common, 0.8f, FLinearColor(1.0f, 0.65f, 0.7f) },
		{ TEXT("Orgelrohr"), LOCTEXT("Orgelrohr", "Orgelrohr"), LOCTEXT("Klagerohr", "Klagerohr"), TEXT("Sturmzinnen"), Special, 0.8f, FLinearColor(1.0f, 0.55f, 0.45f) },
		{ TEXT("Firnlilie"), LOCTEXT("Firnlilie", "Firnlilie"), LOCTEXT("Firngrab", "Firngrab"), TEXT("Sturmzinnen"), Special, 0.8f, FLinearColor(0.5f, 0.95f, 0.9f) },
		{ TEXT("Firnglut"), LOCTEXT("Firnglut", "Firnglut"), FText(), TEXT("Sturmzinnen"), Rare, 0.4f, FLinearColor(1.0f, 0.6f, 0.3f) },
		{ TEXT("Schweigedorn"), LOCTEXT("Schweigedorn", "Schweigedorn"), LOCTEXT("Schweigedorn", "Schweigedorn"), TEXT("Sturmzinnen"), Rare, 0.4f, FLinearColor(0.75f, 0.1f, 0.3f) },
		{ TEXT("Sturmauge"), LOCTEXT("Sturmauge", "Sturmauge"), LOCTEXT("Nidauge", "Nidauge"), TEXT("Sturmzinnen"), Legendary, 0.15f, FLinearColor(0.9f, 0.8f, 0.4f) },
		// the four whose arms leave something in the world (2026-12-14); the shadow of the Aschblase has no name of its own yet
		{ TEXT("Blasenfarn"), LOCTEXT("Blasenfarn", "Blasenfarn"), LOCTEXT("Faulgasfarn", "Faulgasfarn"), TEXT("Wurzelforst"), Common, 0.9f, FLinearColor(0.9f, 0.85f, 0.65f) },
		{ TEXT("Honigkanne"), LOCTEXT("Honigkanne", "Honigkanne"), LOCTEXT("Schlundkanne", "Schlundkanne"), TEXT("Wurzelforst"), Special, 0.8f, FLinearColor(1.0f, 0.6f, 0.15f) },
		{ TEXT("Aschblase"), LOCTEXT("Aschblase", "Aschblase"), FText(), TEXT("Aschenmark"), Common, 0.9f, FLinearColor(0.75f, 0.78f, 0.82f) },
		{ TEXT("Wetterkerze"), LOCTEXT("Wetterkerze", "Wetterkerze"), LOCTEXT("Irrkerze", "Irrkerze"), TEXT("Sturmzinnen"), Special, 0.8f, FLinearColor(1.0f, 0.52f, 0.14f) },
	};
	for (const FMore& Entry : More)
	{
		Add(Entry.Id, Entry.Name, Entry.Id, Entry.Shadow, Entry.Rarity, Entry.Chance, Entry.Glow, 450.0f, {}, {});
		FVaelSeedPlant& Plant = Plants.Last();
		Plant.Region = Entry.Region;
		Plant.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(TEXT("/Game/Vael/Requisiten/%s/%s/SM_%s.SM_%s"), Entry.Region, Entry.Id, Entry.Id, Entry.Id)));
		Plant.ShadowMesh.Reset();	// the light model under the overlay until they have their own
	}
	Plants.FindByPredicate([](const FVaelSeedPlant& Plant) { return Plant.Id == TEXT("Schweigedorn"); })->bShadowOnly = true;

	// Limb of the Adernbaum and level of every plant (Vael_Quellen/Skilltree/Entwurf5: levels x1.5, max level 100, Boris 2026-12-17)
	const auto Limb = [this](EVaelElement Element, std::initializer_list<TPair<const TCHAR*, int32>> Entries)
	{
		for (const TPair<const TCHAR*, int32>& Entry : Entries)
		{
			FVaelSeedPlant* Plant = Plants.FindByPredicate([&Entry](const FVaelSeedPlant& Other) { return Other.Id == Entry.Key; });
			check(Plant != nullptr);
			Plant->Element = Element;
			Plant->Level = Entry.Value;
		}
	};
	Limb(EVaelElement::Fire, { { TEXT("Glutdistel"), 1 }, { TEXT("Glimmklee"), 1 }, { TEXT("Harzkolben"), 18 }, { TEXT("Funkenmohn"), 20 }, { TEXT("Wetterkerze"), 35 }, { TEXT("Firnglut"), 66 } });
	Limb(EVaelElement::Water, { { TEXT("Taublatt"), 1 }, { TEXT("Russrose"), 11 }, { TEXT("Milchstern"), 15 }, { TEXT("Wachbeere"), 18 }, { TEXT("Honigkanne"), 18 }, { TEXT("Raureifdorn"), 36 }, { TEXT("Mondtraufe"), 47 }, { TEXT("Firnlilie"), 57 } });
	Limb(EVaelElement::Earth, { { TEXT("Schlotwinde"), 6 }, { TEXT("Schnappwurz"), 23 }, { TEXT("Glasurbluete"), 42 }, { TEXT("Hainschoessling"), 45 }, { TEXT("Schweigedorn"), 66 } });
	Limb(EVaelElement::Air, { { TEXT("Windhalm"), 5 }, { TEXT("Aschblase"), 10 }, { TEXT("Blasenfarn"), 15 }, { TEXT("Feenragwurz"), 36 }, { TEXT("Blitzbart"), 38 }, { TEXT("Kliffsegel"), 39 }, { TEXT("Orgelrohr"), 48 }, { TEXT("Sturmauge"), 70 } });

	ShadowOverlay = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Vael/Effects/M_Vael_Schattenform.M_Vael_Schattenform")));

	// The green around sown plants: a decal made by Scripts/CreateGardenMaterials.py, and moss and grass of the Megascans pack
	GreenMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Vael/Effects/M_Vael_Gruen.M_Vael_Gruen")));

	const auto AddGreen = [this](const TCHAR* Folder, const TCHAR* Name)
	{
		GreenMeshes.Add(TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(TEXT("/Game/%s/%s.%s"), Folder, Name, Name))));
	};

	// Mostly grass, some moss and flowers; models that are missing are left out
	const TCHAR* StyleHex = TEXT("StyleHex_Studio/Free_Packs/FREE_Stylized_Grass_Flowers_Foliage/Meshes");
	AddGreen(StyleHex, TEXT("SM_Fol_Grass_Clump_1"));
	AddGreen(StyleHex, TEXT("SM_Fol_Grass_Clump_2"));
	AddGreen(StyleHex, TEXT("SM_Fol_Grass_Clump_3"));
	AddGreen(StyleHex, TEXT("SM_Fol_Flower_Clump_1"));
	AddGreen(StyleHex, TEXT("SM_Fol_Flower_Clump_2"));
	AddGreen(StyleHex, TEXT("SM_Fol_Flower_Clump_3"));
	AddGreen(StyleHex, TEXT("SM_Fol_Flower_Clump_4"));
	AddGreen(TEXT("Megascans/3D_Assets/IcelandicMossClusters"), TEXT("SM_IcelandicMossClusters_00"));
}

UVaelGardenSubsystem* UVaelGardenSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext != nullptr ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World != nullptr ? World->GetGameInstance() : nullptr;
	return GameInstance != nullptr ? GameInstance->GetSubsystem<UVaelGardenSubsystem>() : nullptr;
}

const FVaelSeedPlant* UVaelGardenSubsystem::FindPlant(FName PlantId)
{
	return UVaelGardenSettings::Get()->Plants.FindByPredicate([PlantId](const FVaelSeedPlant& Plant) { return Plant.Id == PlantId; });
}

FName UVaelGardenSubsystem::PickSurprise(const AVaelCharacter* Planter) const
{
	const TArray<FVaelSeedPlant>& Plants = UVaelGardenSettings::Get()->Plants;

	// Only what the planter is grown enough for and may sow; while something of that is still unknown the seed becomes one of
	// those, after that anything
	const int32 Level = Planter != nullptr ? Planter->GetLevel() : 1;
	const bool bLightOath = Planter != nullptr && Planter->GetPath() == EVaelPath::Light;
	const auto Fits = [Level, bLightOath](const FVaelSeedPlant& Plant) { return Plant.Level <= Level && !(bLightOath && Plant.bShadowOnly); };
	const bool bAllKnown = !Plants.ContainsByPredicate([this, &Fits](const FVaelSeedPlant& Plant) { return Fits(Plant) && !IsResearched(Plant.Id); });
	const auto Counts = [this, bAllKnown, &Fits](const FVaelSeedPlant& Plant) { return Fits(Plant) && (bAllKnown || !IsResearched(Plant.Id)); };

	const FVaelSeedPlant* Picked = PickWeighted(Plants, [&Counts](const FVaelSeedPlant& Plant) { return Counts(Plant) ? Plant.Chance : 0.0f; });
	return Picked != nullptr ? Picked->Id : FName(NAME_None);
}

bool UVaelGardenSubsystem::HasBloomed(FName PlantId, bool bShadow) const
{
	return (bShadow ? BloomedShadow : BloomedLight).Contains(PlantId) || (!bShadow && UVaelGardenSettings::Get()->StartPlants.Contains(PlantId));
}

int32 UVaelGardenSubsystem::GetNumBloomed() const
{
	return UVaelGardenSettings::Get()->Plants.FilterByPredicate([this](const FVaelSeedPlant& Plant) { return HasBloomed(Plant.Id); }).Num();
}

void UVaelGardenSubsystem::Bloom(FName PlantId, bool bShadow, const AActor* Source, bool bQuiet)
{
	const FVaelSeedPlant* Plant = FindPlant(PlantId);
	if (Plant == nullptr || HasBloomed(PlantId, bShadow))
	{
		return;
	}

	const bool bNewPlant = !HasBloomed(PlantId);
	(bShadow ? BloomedShadow : BloomedLight).Add(PlantId);
	UE_LOG(LogVael, Log, TEXT("Garden: %s (%s) has bloomed for the first time"), *PlantId.ToString(), bShadow ? TEXT("shadow") : TEXT("light"));

	if (!bQuiet)
	{
		UVaelNoticeSubsystem::Post(Source,
			FText::Format(LOCTEXT("FirstBloom", "{0} blüht zum ersten Mal"), bShadow ? Plant->ShadowName : Plant->DisplayName),
			bNewPlant ? LOCTEXT("FirstBloomDetail", "Ihre Knospe im Adernbaum ist offen. Ab jetzt lassen auch Gegner ihre Samen fallen.")
				: LOCTEXT("SecondFormDetail", "Die zweite Hälfte ihrer Knospe im Adernbaum ist offen."),
			bShadow ? UVaelGardenSettings::Get()->ShadowGlowColor : Plant->GlowColor, 6.0f);
		UVaelSaveSubsystem::RequestSave(Source);
	}
}

void UVaelGardenSubsystem::FindCup(FName Cup, const AActor* Source)
{
	if (FoundCups.Contains(Cup))
	{
		return;
	}
	FoundCups.Add(Cup);
	UE_LOG(LogVael, Log, TEXT("Garden: %s found for the first time"), *Cup.ToString());

	// Only a group with a Floromant has something to do with it now; for a later one it stays found
	const AVaelCharacter* Floromant = nullptr;
	for (FConstPlayerControllerIterator It = Source->GetWorld()->GetPlayerControllerIterator(); It && Floromant == nullptr; ++It)
	{
		const AVaelCharacter* Player = It->Get() != nullptr ? It->Get()->GetPawn<AVaelCharacter>() : nullptr;
		Floromant = Player != nullptr && Player->IsFloromant() ? Player : nullptr;
	}
	if (Floromant != nullptr)
	{
		const bool bHeal = Cup == TEXT("Heilkelch");
		const int32 Needed = UVaelGardenSettings::Get()->CupLevel;
		const FText Effect = bHeal ? LOCTEXT("HealCup", "Ihre Pflanzen heilen und trinken jetzt mehr.") : LOCTEXT("HarvestCup", "Gegner lassen jetzt mehr Samen fallen.");
		UVaelNoticeSubsystem::Post(Source,
			FText::Format(LOCTEXT("CupFound", "{0} im Adernbaum"), bHeal ? LOCTEXT("Heilkelch", "Heilkelch") : LOCTEXT("Erntekelch", "Erntekelch")),
			Floromant->GetLevel() >= Needed ? Effect : FText::Format(LOCTEXT("CupLater", "Er öffnet sich auf Stufe {0}."), FText::AsNumber(Needed)),
			bHeal ? FLinearColor(1.0f, 0.93f, 0.72f) : FLinearColor(0.55f, 0.85f, 1.0f), 6.0f);
	}
	UVaelSaveSubsystem::RequestSave(Source);
}

bool UVaelGardenSubsystem::IsCupOpen(FName Cup, const AVaelCharacter* Floromant) const
{
	return FoundCups.Contains(Cup) && Floromant != nullptr && Floromant->IsFloromant() && Floromant->GetLevel() >= UVaelGardenSettings::Get()->CupLevel;
}

const FVaelSeedPlant* UVaelGardenSubsystem::PickEnemySeed(TOptional<EVaelElement> Element, const FString& Region) const
{
	const UVaelGardenSettings* Settings = UVaelGardenSettings::Get();
	return PickWeighted(Settings->Plants, [this, Settings, &Element, &Region](const FVaelSeedPlant& Plant)
	{
		return !HasBloomed(Plant.Id) ? 0.0f : Plant.Chance
			* (Element.IsSet() && Element.GetValue() == Plant.Element ? Settings->SameElementWeight : 1.0f)
			* (Plant.Region == Region ? Settings->SameRegionWeight : 1.0f);
	});
}

int32 UVaelGardenSubsystem::GiveEnemySeeds(AVaelCharacter* Player, const AActor* Enemy, float Chance, int32 Sure, TOptional<EVaelElement> Element) const
{
	if (Player == nullptr || Player->GetMaterialBag() == nullptr || Enemy == nullptr)
	{
		return 0;
	}

	const AVaelRegion* Region = AVaelRegion::GetRegionAt(Enemy->GetWorld(), Enemy->GetActorLocation());
	const FString RegionName = Region != nullptr ? Region->GetRegionName().ToString() : FString();
	int32 NumGiven = 0;
	const bool bHarvestCup = IsCupOpen(TEXT("Erntekelch"), Player);
	if (bHarvestCup)
	{
		Chance *= UVaelGardenSettings::Get()->HarvestCupChance;
		Sure += Sure > 0 ? 1 : 0;
	}
	for (int32 Left = Sure + (FMath::FRand() < Chance ? 1 : 0); Left > 0; --Left)
	{
		const FVaelSeedPlant* Plant = PickEnemySeed(Element, RegionName);
		const UVaelMaterial* Seed = Plant != nullptr ? VaelAssets::LoadOptional(Plant->Seed) : nullptr;
		if (Seed == nullptr)
		{
			continue;
		}
		const int32 Number = bHarvestCup && FMath::FRand() < UVaelGardenSettings::Get()->HarvestCupDouble ? 2 : 1;
		Player->GetMaterialBag()->AddMaterial(Seed, Number);
		UVaelCombatTextSubsystem::PostPickup(Enemy, Number > 1 ? FText::Format(LOCTEXT("SeedTwice", "2 × {0}"), Seed->DisplayName) : Seed->DisplayName, Plant->GlowColor);
		UE_LOG(LogVael, Log, TEXT("Garden: '%s' drops a seed of %s"), *GetNameSafe(Enemy), *Plant->Id.ToString());
		NumGiven += Number;
	}

	// Samenernte of her Adernbaum (2026-12-17): now and then the enemy leaves a seed of a plant on her hands
	const UVaelAdernbaumComponent* Tree = UVaelAdernbaumComponent::Of(Player);
	const UVaelFloromantComponent* Floromant = Player->IsFloromant() ? Player->GetFloromant() : nullptr;
	if (Tree != nullptr && Floromant != nullptr && Tree->IsTaken(FName(TEXT("L_st0"))) && FMath::FRand() < UVaelGardenSettings::Get()->HarvestKnotChance)
	{
		const UVaelPlantArmComponent* Hand = Floromant->FindHand(FMath::RandBool());
		FString Id = Hand != nullptr && Hand->GetPlant() != nullptr ? Hand->GetPlant()->GetName() : FString();
		Id.RemoveFromStart(TEXT("DA_Pflanzenarm_"));
		const FVaelSeedPlant* Plant = Id.IsEmpty() ? nullptr : FindPlant(FName(*Id));
		if (const UVaelMaterial* Seed = Plant != nullptr ? VaelAssets::LoadOptional(Plant->Seed) : nullptr)
		{
			Player->GetMaterialBag()->AddMaterial(Seed, 1);
			UVaelCombatTextSubsystem::PostPickup(Enemy, Seed->DisplayName, Plant->GlowColor);
			UE_LOG(LogVael, Log, TEXT("Garden: Samenernte, '%s' drops a seed of her %s"), *GetNameSafe(Enemy), *Plant->Id.ToString());
			++NumGiven;
		}
	}
	return NumGiven;
}

const FVaelSeedPlant* UVaelGardenSubsystem::FindUnknownSeed(const AVaelCharacter* Player) const
{
	const UVaelMaterialBag* Bag = Player != nullptr ? Player->GetMaterialBag() : nullptr;
	return Bag == nullptr ? nullptr : UVaelGardenSettings::Get()->Plants.FindByPredicate([this, Bag](const FVaelSeedPlant& Plant)
	{
		return !IsResearched(Plant.Id) && Bag->GetCount(VaelAssets::LoadOptional(Plant.Seed)) > 0;
	});
}

void UVaelGardenSubsystem::Research(FName PlantId, const AActor* Source)
{
	const FVaelSeedPlant* Plant = FindPlant(PlantId);
	if (Plant == nullptr)
	{
		return;
	}

	const UVaelGardenSettings* Settings = UVaelGardenSettings::Get();
	const bool bNew = !Researched.Contains(PlantId);
	Researched.Add(PlantId);

	UVaelMaterialBag::GiveToGroup(Source, { GardenSeeds(Plant->Seed, Settings->SeedsPerStudy) });

	UVaelNoticeSubsystem::Post(Source,
		FText::Format(bNew ? LOCTEXT("Researched", "Albrun hat erforscht: {0}") : LOCTEXT("GrownAgain", "Wieder gewachsen: {0}"), Plant->DisplayName),
		FText::Format(LOCTEXT("ResearchedDetail", "{0} Samen für jeden. Gesät wird in den Beeten der Glutkammer."), FText::AsNumber(Settings->SeedsPerStudy)), Plant->GlowColor, 6.0f);

	UVaelSaveSubsystem::RequestSave(Source);

	UE_LOG(LogVael, Log, TEXT("Garden: %s researched, %d kinds known"), *PlantId.ToString(), Researched.Num());
}

bool UVaelGardenSubsystem::CanSow(const AVaelCharacter* Player) const
{
	// Die Waage (Boris, 7 November 2026): seeds go only into the beds of a refugium, the refugium steers its region
	if (Player != nullptr)
	{
		return false;
	}
	const UVaelMaterialBag* Bag = Player != nullptr ? Player->GetMaterialBag() : nullptr;
	if (Bag == nullptr)
	{
		return false;
	}

	for (const FVaelSeedPlant& Plant : UVaelGardenSettings::Get()->Plants)
	{
		if (IsResearched(Plant.Id) && Bag->GetCount(Plant.Seed.LoadSynchronous()) > 0)
		{
			return true;
		}
	}

	return false;
}

AVaelSownPlant* UVaelGardenSubsystem::Sow(AVaelCharacter* Player)
{
	UVaelMaterialBag* Bag = Player != nullptr ? Player->GetMaterialBag() : nullptr;
	if (Bag == nullptr)
	{
		return nullptr;
	}

	const UVaelGardenSettings* Settings = UVaelGardenSettings::Get();
	UWorld* World = Player->GetWorld();

	// The researched kind the player carries most of
	const FVaelSeedPlant* Picked = nullptr;
	const UVaelMaterial* PickedSeed = nullptr;
	int32 MostSeeds = 0;
	for (const FVaelSeedPlant& Plant : Settings->Plants)
	{
		const UVaelMaterial* Seed = IsResearched(Plant.Id) ? Plant.Seed.LoadSynchronous() : nullptr;
		const int32 Count = Seed != nullptr ? Bag->GetCount(Seed) : 0;
		if (Count > MostSeeds)
		{
			Picked = &Plant;
			PickedSeed = Seed;
			MostSeeds = Count;
		}
	}

	if (Picked == nullptr)
	{
		return nullptr;
	}

	FVector Ground = Player->GetActorLocation() + Player->GetActorForwardVector() * Settings->SowDistance;
	if (!AVaelCreature::FindGround(World, Ground, Ground))
	{
		return nullptr;
	}

	// Plants need room
	const FName Level = GardenLevelName(World);
	for (const FVaelSavedPlant& Other : Sown)
	{
		if (Other.Level == Level && FVector::Dist2D(Other.Location, Ground) < Settings->SowSpacing)
		{
			UVaelCombatTextSubsystem::PostReaction(Player, LOCTEXT("NoRoom", "Kein Platz"));
			return nullptr;
		}
	}

	// How much new ground it covers: all of its share if no other plant stands within the spacing, less the closer the nearest one
	float NearestPlant = Settings->CleanseSpacing;
	for (const FVaelSavedPlant& Other : Sown)
	{
		if (Other.Level == Level)
		{
			NearestPlant = FMath::Min(NearestPlant, FVector::Dist2D(Other.Location, Ground));
		}
	}
	const float NewGround = FMath::Square(NearestPlant / Settings->CleanseSpacing);

	if (!Bag->RemoveMaterial(PickedSeed, 1))
	{
		return nullptr;
	}

	// The seed takes on what is in the one who sows it
	const bool bShadow = Picked->TakesShadow(RollShadowForm(Player->GetCorruption()));

	const float Yaw = FMath::FRandRange(0.0f, 360.0f);
	AVaelSownPlant* Plant = AVaelSownPlant::Plant(World, Picked->Id, Ground, Yaw, false, bShadow);
	if (Plant == nullptr)
	{
		Bag->AddMaterial(PickedSeed, 1);
		return nullptr;
	}

	FVaelSavedPlant& Saved = Sown.AddDefaulted_GetRef();
	Saved.Level = Level;
	Saved.Plant = Picked->Id;
	Saved.Location = Ground;
	Saved.Yaw = Yaw;
	Saved.SownAt = Clock;
	Saved.bShadow = bShadow;

	// Every light plant takes a little of the corruption out of its land; a shadow form tames the Mark but doesn't heal it
	AVaelRegion* Region = bShadow ? nullptr : AVaelRegion::GetRegionAt(World, Ground);
	if (Region != nullptr)
	{
		// Plants at the spacing all over the region take all of its corruption
		const float Area = Region->GetArea();
		const float FullShare = Area > 0.0f ? 100.0f * FMath::Square(Settings->CleanseSpacing / 100.0f) / Area : Settings->CleansePerPlant;
		Region->AddCorruption(-FullShare * NewGround);

		UE_LOG(LogVael, Log, TEXT("Garden: %s sown, region of %.0f m2, takes %.2f of its corruption (%.0f %% new ground)"), *Picked->Id.ToString(), Area, FullShare * NewGround, NewGround * 100.0f);
	}

	// Nothing may hide the new plant: tufts of its neighbours make room
	for (TActorIterator<AVaelSownPlant> It(World); It; ++It)
	{
		It->ClearTuftsNear(Ground, TuftClearance);
	}

	UVaelCombatTextSubsystem::PostPickup(Player, FText::Format(LOCTEXT("Sown", "{0} gesät"), Plant->GetFormName()), bShadow ? Settings->ShadowGlowColor : Picked->GlowColor);
	UVaelSaveSubsystem::RequestSave(Player);

	return Plant;
}

bool UVaelGardenSubsystem::CanSowForm(const AVaelCharacter* Player, const FVaelSeedPlant& Plant, bool bShadow, FText* OutWhy)
{
	const auto Why = [OutWhy](const FText& Text) { if (OutWhy != nullptr) { *OutWhy = Text; } return false; };
	if (Player == nullptr)
	{
		return false;
	}
	bShadow |= Plant.bShadowOnly;
	if (bShadow && !Plant.HasShadowForm())
	{
		return Why(LOCTEXT("NoShadowForm", "Diese Pflanze hat keine Schattenform."));
	}
	const EVaelPath Path = Player->GetPath();
	if (bShadow && Path == EVaelPath::Light)
	{
		return Why(LOCTEXT("ShadowSealed", "Dein Lichtschwur versiegelt die Schattenformen."));
	}
	if (Path == EVaelPath::Twilight)
	{
		// the twilight path keeps its balance between 40 and 60: a sowing that would push it out is refused
		const float Corruption = UVaelBalanceSubsystem::GetPlayer(Player);
		if (bShadow && Corruption + 3.0f > UVaelBalanceSubsystem::TwilightHigh)
		{
			return Why(LOCTEXT("TwilightTooDark", "Deine Waage stünde über 60 %. Erst läutern."));
		}
	}
	return true;
}

bool UVaelGardenSubsystem::TurnPlant(AVaelCharacter* Player, bool bToShadow, float Radius)
{
	UWorld* World = Player != nullptr ? Player->GetWorld() : nullptr;
	if (World == nullptr)
	{
		return false;
	}
	const FName Level = GardenLevelName(World);
	FVaelSavedPlant* Nearest = nullptr;
	float Best = Radius;
	for (FVaelSavedPlant& Saved : Sown)
	{
		const float Distance = FVector::Dist2D(Saved.Location, Player->GetActorLocation());
		if (Saved.Level == Level && !Saved.bHarvested && Distance < Best)
		{
			Nearest = &Saved;
			Best = Distance;
		}
	}
	const FVaelSeedPlant* Kind = Nearest != nullptr ? FindPlant(Nearest->Plant) : nullptr;
	if (Nearest == nullptr || Kind == nullptr || !Kind->HasShadowForm() || Kind->bShadowOnly || Nearest->bShadow == bToShadow)
	{
		return false;
	}

	// The plant grows on in its other form: the actor is replaced in the growth it had
	bool bGrown = false;
	for (TActorIterator<AVaelSownPlant> It(World); It; ++It)
	{
		if (FVector::Dist2D(It->GetActorLocation(), Nearest->Location) < 30.0f)
		{
			bGrown = It->IsGrown();
			It->Destroy();
		}
	}
	Nearest->bShadow = bToShadow;
	AVaelSownPlant* Turned = AVaelSownPlant::Plant(World, Nearest->Plant, Nearest->Location, Nearest->Yaw, bGrown, bToShadow);
	UVaelCombatTextSubsystem::PostPickup(Player, FText::Format(LOCTEXT("Turned", "{0} wächst nun als {1}"), Kind->DisplayName,
		bToShadow ? Kind->ShadowName : Kind->DisplayName), bToShadow ? UVaelGardenSettings::Get()->ShadowGlowColor : Kind->GlowColor);
	UVaelSaveSubsystem::RequestSave(Player);
	return Turned != nullptr;
}

AVaelSownPlant* UVaelGardenSubsystem::SowAt(AVaelCharacter* Player, FName PlantId, const FVector& Ground, bool bShadowForm)
{
	UVaelMaterialBag* Bag = Player != nullptr ? Player->GetMaterialBag() : nullptr;
	const FVaelSeedPlant* Picked = FindPlant(PlantId);
	const UVaelMaterial* Seed = Picked != nullptr ? Picked->Seed.LoadSynchronous() : nullptr;
	if (Bag == nullptr || Seed == nullptr || !IsResearched(PlantId) || !Bag->RemoveMaterial(Seed, 1))
	{
		return nullptr;
	}

	UWorld* World = Player->GetWorld();
	// Die Waage: the form is the sower's choice, not chance
	const bool bShadow = Picked->TakesShadow(bShadowForm);
	const float Yaw = FMath::FRandRange(0.0f, 360.0f);
	AVaelSownPlant* Plant = AVaelSownPlant::Plant(World, PlantId, Ground, Yaw, false, bShadow);
	if (Plant == nullptr)
	{
		Bag->AddMaterial(Seed, 1);
		return nullptr;
	}

	FVaelSavedPlant& Saved = Sown.AddDefaulted_GetRef();
	Saved.Level = GardenLevelName(World);
	Saved.Plant = PlantId;
	Saved.Location = Ground;
	Saved.Yaw = Yaw;
	Saved.SownAt = Clock;
	Saved.bShadow = bShadow;

	const UVaelGardenSettings* Settings = UVaelGardenSettings::Get();
	UVaelCombatTextSubsystem::PostPickup(Player, FText::Format(LOCTEXT("SownInBed", "{0} ins Beet gesät"), Plant->GetFormName()), bShadow ? Settings->ShadowGlowColor : Picked->GlowColor);
	if (bShadow)
	{
		UVaelBalanceSubsystem::ChangePlayer(Player, 3.0f, LOCTEXT("ShadowSownReason", "Schattenform gesät"));
	}
	UVaelSaveSubsystem::RequestSave(Player);
	UE_LOG(LogVael, Log, TEXT("Garden: %s sown in a bed"), *PlantId.ToString());
	return Plant;
}

void UVaelGardenSubsystem::CountSown(FName Level, int32& OutLight, int32& OutShadow) const
{
	OutLight = 0;
	OutShadow = 0;
	for (const FVaelSavedPlant& Plant : Sown)
	{
		if (Plant.Level == Level)
		{
			(Plant.bShadow ? OutShadow : OutLight) += 1;
		}
	}
}

void UVaelGardenSubsystem::CountSownIn(FName Level, const FBox& Area, int32& OutLight, int32& OutShadow) const
{
	OutLight = 0;
	OutShadow = 0;
	for (const FVaelSavedPlant& Plant : Sown)
	{
		if (Plant.Level == Level && Area.IsInsideOrOn(Plant.Location))
		{
			(Plant.bShadow ? OutShadow : OutLight) += 1;
		}
	}
}

bool UVaelGardenSubsystem::HasPlantNear(const UWorld* World, const FVector& Location, float Radius) const
{
	const FName Level = GardenLevelName(World);
	for (const FVaelSavedPlant& Other : Sown)
	{
		if (Other.Level == Level && FVector::Dist2D(Other.Location, Location) < Radius)
		{
			return true;
		}
	}
	return false;
}

bool UVaelGardenSubsystem::RollShadowForm(float SowerCorruption)
{
	const UVaelGardenSettings* Settings = UVaelGardenSettings::Get();
	if (SowerCorruption < Settings->LightBelowCorruption)
	{
		return false;
	}
	if (SowerCorruption > Settings->ShadowAboveCorruption)
	{
		return true;
	}

	// In between the seed doesn't know whom it belongs to
	return FMath::RandBool();
}

bool UVaelGardenSubsystem::Harvest(AVaelSownPlant* Plant, AVaelCharacter* Player)
{
	if (Plant == nullptr || Player == nullptr || !Plant->IsGrown() || Plant->IsHarvested())
	{
		return false;
	}

	const FVaelSeedPlant* Kind = FindPlant(Plant->GetPlantId());
	FVaelSavedPlant* Saved = FindSown(Plant->GetWorld(), Plant->GetActorLocation());
	if (Kind == nullptr || Saved == nullptr)
	{
		return false;
	}

	const UVaelGardenSettings* Settings = UVaelGardenSettings::Get();
	const bool bShadow = Plant->IsShadowForm();

	// The light way is lucky now and then: a fairy-kissed harvest glitters and gives twice
	const bool bFairyKissed = !bShadow && FMath::FRand() < Settings->FairyKissChance;
	const int32 Count = bFairyKissed ? 2 : 1;

	TArray<FVaelLootEntry> Loot;
	for (const TSoftObjectPtr<UVaelMaterial>& Harvest : bShadow ? Kind->ShadowHarvest : Kind->LightHarvest)
	{
		Loot.Add(GardenSeeds(Harvest, Count));
	}

	if (Loot.IsEmpty())
	{
		Loot.Add(GardenSeeds(Kind->Seed, Settings->SeedsWithoutIngredients * Count));
	}

	// Common plants often give a seed back, special ones sometimes, rarer ones never
	const float SeedChance = Kind->Rarity == EVaelPlantRarity::Common ? Settings->SeedReturnCommon
		: Kind->Rarity == EVaelPlantRarity::Special ? Settings->SeedReturnSpecial : 0.0f;
	if (FMath::FRand() < SeedChance)
	{
		Loot.Add(GardenSeeds(Kind->Seed, 1));
	}

	UVaelMaterialBag::GiveToGroup(Plant, Loot);

	if (bFairyKissed)
	{
		UVaelCombatTextSubsystem::PostReaction(Player, LOCTEXT("FairyKissed", "Feengeküsst: doppelte Ernte"));
	}

	// The shadow way has its price: the Mark stings the hand that picks it
	if (bShadow && FMath::FRand() < Settings->MarkStingChance)
	{
		UVaelBalanceSubsystem::ChangePlayer(Player, Settings->MarkStingCorruption, LOCTEXT("StingReason", "Nidstich"));
		UVaelCombatTextSubsystem::PostReaction(Player, LOCTEXT("MarkSting", "Nidstich"));
	}

	Saved->bHarvested = true;
	Plant->MarkHarvested();

	UE_LOG(LogVael, Log, TEXT("Garden: %s harvested (%s%s)"), *Plant->GetFormName().ToString(), bShadow ? TEXT("shadow") : TEXT("light"), bFairyKissed ? TEXT(", fairy-kissed") : TEXT(""));
	UVaelSaveSubsystem::RequestSave(Player);
	return true;
}

int32 UVaelGardenSubsystem::GetNumShadow() const
{
	return Sown.FilterByPredicate([](const FVaelSavedPlant& Plant) { return Plant.bShadow; }).Num();
}

int32 UVaelGardenSubsystem::GetNumHarvested() const
{
	return Sown.FilterByPredicate([](const FVaelSavedPlant& Plant) { return Plant.bHarvested; }).Num();
}

namespace
{
	bool InAschenmark(const FVector& Location)
	{
		return Location.X > 0.0 && Location.X < 201700.0 && Location.Y > 0.0 && Location.Y < 252100.0;
	}
}

int32 UVaelGardenSubsystem::ClearSownInAschenmark(UWorld* World)
{
	const int32 Before = Sown.Num();
	Sown.RemoveAll([](const FVaelSavedPlant& Plant)
	{
		const FString Level = Plant.Level.ToString();
		return (Level.Contains(TEXT("L_Vael")) || Level.Contains(TEXT("Aschenmark"))) && InAschenmark(Plant.Location);
	});
	if (World != nullptr)
	{
		for (TActorIterator<AVaelSownPlant> It(World); It; ++It)
		{
			const AVaelRegion* Region = AVaelRegion::GetRegionAt(World, It->GetActorLocation());
			if (InAschenmark(It->GetActorLocation()) && (Region == nullptr || Region->GetRegionName().ToString() == TEXT("Aschenmark")))
			{
				It->Destroy();
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("Garden: %d sown plants taken out of the Aschenmark"), Before - Sown.Num());
	return Before - Sown.Num();
}

FVaelSavedPlant* UVaelGardenSubsystem::FindSown(const UWorld* World, const FVector& Location)
{
	if (World == nullptr)
	{
		return nullptr;
	}

	const FName Level = GardenLevelName(World);
	return Sown.FindByPredicate([&Level, &Location](const FVaelSavedPlant& Plant) { return Plant.Level == Level && FVector::Dist2D(Plant.Location, Location) < 1.0f; });
}

void UVaelGardenSubsystem::OnLevelStarted(UWorld* World)
{
	if (World == nullptr)
	{
		return;
	}

	const UVaelGardenSettings* Settings = UVaelGardenSettings::Get();

	// The green lies on the land, not on what comes and goes on it: creatures, spells, loot
	World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UVaelGardenSubsystem::OnActorSpawned));

	// The pot stands beside its keeper
	for (TActorIterator<AVaelNpc> It(World); It; ++It)
	{
		if (It->GetDisplayName().ToString() != Settings->PotKeeper)
		{
			continue;
		}

		FVector Ground = It->GetActorLocation() + It->GetActorRotation().RotateVector(Settings->PotOffset);
		if (AVaelCreature::FindGround(World, Ground, Ground))
		{
			World->SpawnActor<AVaelSeedPot>(AVaelSeedPot::StaticClass(), Ground, FRotator::ZeroRotator);
		}
		break;
	}

	// What was sown here stands again
	const FName Level = GardenLevelName(World);
	for (const FVaelSavedPlant& Saved : Sown)
	{
		if (Saved.Level == Level)
		{
			AVaelSownPlant::Plant(World, Saved.Plant, Saved.Location, Saved.Yaw, true, Saved.bShadow, Saved.bHarvested);
		}
	}
}

void UVaelGardenSubsystem::OnActorSpawned(AActor* Actor)
{
	UWorld* World = Actor != nullptr ? Actor->GetWorld() : nullptr;
	if (World == nullptr)
	{
		return;
	}

	// A moment later, once it has built everything it is made of
	const TWeakObjectPtr<AActor> WeakActor(Actor);
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakActor]()
	{
		VaelGround::RefuseDecals(WeakActor.Get());
	}), 0.05f, false);
}

float UVaelGardenSubsystem::GetGreenRadius(const UWorld* World, const FVector& PlantLocation) const
{
	if (World == nullptr)
	{
		return 0.0f;
	}

	const UVaelGardenSettings* Settings = UVaelGardenSettings::Get();
	const FName Level = GardenLevelName(World);

	// The plant itself tells how long the green has grown, the others near it how far it is carried
	float Age = 0.0f;
	int32 NumNeighbours = 0;
	for (const FVaelSavedPlant& Plant : Sown)
	{
		if (Plant.Level != Level)
		{
			continue;
		}

		const float Distance = FVector::Dist2D(Plant.Location, PlantLocation);
		if (Distance < 1.0f)
		{
			Age = FMath::Max(Clock - Plant.SownAt, 0.0f);
		}
		else if (Distance < Settings->GreenLinkDistance)
		{
			++NumNeighbours;
		}
	}

	// Quick at first, so sowing shows at once; then slowly, so coming back later is worth it
	const float Radius = Age < Settings->GreenQuickSeconds
		? FMath::InterpEaseOut(Settings->GreenStartRadius, Settings->GreenQuickRadius, Age / Settings->GreenQuickSeconds, 2.0f)
		: FMath::Lerp(Settings->GreenQuickRadius, Settings->GreenFullRadius, FMath::Clamp((Age - Settings->GreenQuickSeconds) / Settings->GreenSlowSeconds, 0.0f, 1.0f));

	return Radius * (1.0f + Settings->GreenNeighbourBonus * FMath::Min(NumNeighbours, Settings->GreenMaxNeighbours));
}

float UVaelGardenSubsystem::GetMaxGreenRadius()
{
	const UVaelGardenSettings* Settings = UVaelGardenSettings::Get();
	return FMath::Max(Settings->GreenFullRadius, Settings->GreenQuickRadius) * (1.0f + Settings->GreenNeighbourBonus * Settings->GreenMaxNeighbours);
}

void UVaelGardenSubsystem::Tick(float DeltaTime)
{
	const UWorld* World = GetTickableGameObjectWorld();
	if (World != nullptr && World->IsGameWorld() && World->HasBegunPlay())
	{
		Clock += DeltaTime;
	}
}

UWorld* UVaelGardenSubsystem::GetTickableGameObjectWorld() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance != nullptr ? GameInstance->GetWorld() : nullptr;
}

void UVaelGardenSubsystem::WriteSave(UVaelSaveGame& Save) const
{
	Save.GardenClock = Clock;
	Save.ResearchedPlants = Researched;
	Save.BloomedLight = BloomedLight;
	Save.BloomedShadow = BloomedShadow;
	Save.bBloomsKept = true;
	Save.FoundCups = FoundCups;
	Save.SownPlants = Sown;
	Save.bAschenmarkSaatBereinigt = true;
	Save.PotPlant = PotPlant;
	Save.PotSecondsLeft = PotSecondsLeft;
}

void UVaelGardenSubsystem::ReadSave(const UVaelSaveGame& Save)
{
	Researched = Save.ResearchedPlants;
	BloomedLight = Save.bBloomsKept ? Save.BloomedLight : Save.ResearchedPlants;
	BloomedShadow = Save.BloomedShadow;
	FoundCups = Save.FoundCups;
	Sown = Save.SownPlants;
	if (!Save.bAschenmarkSaatBereinigt)
	{
		// Once: the test plants of the Aschenmark spread their green over the ash land (Boris 09.12.2026)
		ClearSownInAschenmark(nullptr);
	}
	PotPlant = Save.PotPlant;
	PotSecondsLeft = Save.PotSecondsLeft;
	Clock = Save.GardenClock;
}

AVaelSeedPot::AVaelSeedPot()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));

	// A clay pot of engine shapes until it has a model of its own
	Pot = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pot"));
	Pot->SetStaticMesh(CylinderMesh.Object);
	Pot->SetRelativeScale3D(FVector(55.0f, 55.0f, GardenPotHeight) / GardenShapeSize);
	RootComponent = Pot;

	Sprout = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sprout"));
	Sprout->SetStaticMesh(ConeMesh.Object);
	Sprout->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sprout->SetupAttachment(Pot);
	Sprout->SetUsingAbsoluteScale(true);
	Sprout->SetVisibility(false);

	Plant = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plant"));
	Plant->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Plant->SetupAttachment(Pot);
	Plant->SetUsingAbsoluteScale(true);
	Plant->SetVisibility(false);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Pot);
	Glow->SetUsingAbsoluteScale(true);
	Glow->SetIntensity(0.0f);
	Glow->SetAttenuationRadius(350.0f);
	Glow->SetCastShadows(false);
}

void AVaelSeedPot::BeginPlay()
{
	Super::BeginPlay();

	// The pot stands on the ground: the cylinder has its middle at its origin
	AddActorWorldOffset(FVector(0.0f, 0.0f, GardenPotHeight * 0.5f));

	if (UMaterialInstanceDynamic* PotMaterial = Pot->CreateAndSetMaterialInstanceDynamic(0))
	{
		PotMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.42f, 0.2f, 0.12f));
	}
	if (UMaterialInstanceDynamic* SproutMaterial = Sprout->CreateAndSetMaterialInstanceDynamic(0))
	{
		SproutMaterial->SetVectorParameterValue(TEXT("Color"), GardenSproutColor);
	}

	UVaelInteractionSubsystem::Register(this);
}

void AVaelSeedPot::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UVaelInteractionSubsystem::Unregister(this);

	Super::EndPlay(EndPlayReason);
}

EVaelPotState AVaelSeedPot::GetPotState() const
{
	const UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(this);
	if (Garden == nullptr || Garden->PotPlant.IsNone())
	{
		return EVaelPotState::Empty;
	}

	return Garden->PotSecondsLeft > 0.0f ? EVaelPotState::Growing : EVaelPotState::Ready;
}

void AVaelSeedPot::FinishGrowing()
{
	if (UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(this))
	{
		Garden->PotSecondsLeft = 0.0f;
	}
}

bool AVaelSeedPot::CanInteract(const AVaelCharacter* Player) const
{
	return GetPotState() != EVaelPotState::Growing;
}

FText AVaelSeedPot::GetInteractPrompt() const
{
	return GetPotState() == EVaelPotState::Ready ? LOCTEXT("PotLook", "Pflanze im Topf ansehen") : LOCTEXT("PotPlant", "Keimsaat einpflanzen");
}

void AVaelSeedPot::Interact(AVaelCharacter* Player)
{
	UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(this);
	if (Garden == nullptr || Player == nullptr)
	{
		return;
	}

	const UVaelGardenSettings* Settings = UVaelGardenSettings::Get();

	switch (GetPotState())
	{
	case EVaelPotState::Empty:
	{
		// A seed of a wild plant nobody knows yet goes first: Albrun raises exactly that one
		if (const FVaelSeedPlant* Unknown = Garden->FindUnknownSeed(Player))
		{
			Player->GetMaterialBag()->RemoveMaterial(Unknown->Seed.LoadSynchronous(), 1);
			Garden->PotPlant = Unknown->Id;
			Garden->PotSecondsLeft = Settings->PotSeconds;
			UVaelNoticeSubsystem::Post(this, LOCTEXT("PotPlanted", "Eingepflanzt"), LOCTEXT("PotPlantedWild", "Albrun zieht den wilden Samen im Topf und erforscht ihn."), GardenNoticeColor, 5.0f);
			UVaelSaveSubsystem::RequestSave(this);
			return;
		}

		const UVaelMaterial* Seed = Settings->SurpriseSeed.LoadSynchronous();
		if (Seed == nullptr || Player->GetMaterialBag() == nullptr || !Player->GetMaterialBag()->RemoveMaterial(Seed, 1))
		{
			UVaelNoticeSubsystem::Post(this, LOCTEXT("PotNoSeed", "Keine Keimsaat dabei"),
				LOCTEXT("PotNoSeedDetail", "Sie steckt nur im Keimpelz mit hellen Samenkapseln. Er sprießt mit dem Regen, etwa jeder zweite trägt Kapseln."), GardenNoticeColor, 5.0f);
			return;
		}

		Garden->PotPlant = Garden->PickSurprise(Player);
		Garden->PotSecondsLeft = Settings->PotSeconds;
		UVaelNoticeSubsystem::Post(this, LOCTEXT("PotPlanted", "Eingepflanzt"), LOCTEXT("PotPlantedDetail", "Albrun sieht nach der Saat. In ein paar Minuten zeigt sich, was daraus wird."), GardenNoticeColor, 5.0f);
		UVaelSaveSubsystem::RequestSave(this);
		break;
	}

	case EVaelPotState::Ready:
	{
		const FName Grown = Garden->PotPlant;
		Garden->PotPlant = NAME_None;
		Garden->PotSecondsLeft = 0.0f;
		Garden->Research(Grown, this);
		break;
	}

	default:
		break;
	}
}

void AVaelSeedPot::RefreshPlant()
{
	const UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(this);
	const FName Wanted = Garden != nullptr && GetPotState() == EVaelPotState::Ready ? Garden->PotPlant : FName(NAME_None);
	if (Wanted == ShownPlant)
	{
		return;
	}

	ShownPlant = Wanted;

	const FVaelSeedPlant* Kind = UVaelGardenSubsystem::FindPlant(Wanted);
	Plant->SetStaticMesh(Kind != nullptr ? Kind->Mesh.LoadSynchronous() : nullptr);
	Plant->SetVisibility(Kind != nullptr);
	Glow->SetLightColor(Kind != nullptr ? Kind->GlowColor : GardenSproutColor);
}

void AVaelSeedPot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(this);
	if (Garden == nullptr)
	{
		return;
	}

	const UVaelGardenSettings* Settings = UVaelGardenSettings::Get();
	const float Time = GetWorld()->GetTimeSeconds();

	if (!Garden->PotPlant.IsNone() && Garden->PotSecondsLeft > 0.0f)
	{
		Garden->PotSecondsLeft = FMath::Max(Garden->PotSecondsLeft - DeltaSeconds, 0.0f);
	}

	RefreshPlant();

	const EVaelPotState State = GetPotState();
	const FVector Top = GetActorLocation() + FVector(0.0f, 0.0f, GardenPotHeight * 0.5f);

	// A green shoot grows out of the earth; nobody can tell yet what it is
	const float Grown = State == EVaelPotState::Growing ? 1.0f - Garden->PotSecondsLeft / FMath::Max(Settings->PotSeconds, 1.0f) : 0.0f;
	const float SproutHeight = 6.0f + Grown * 34.0f;
	Sprout->SetVisibility(State == EVaelPotState::Growing);
	Sprout->SetWorldScale3D(FVector(6.0f + Grown * 8.0f, 6.0f + Grown * 8.0f, SproutHeight) / GardenShapeSize);
	Sprout->SetWorldLocation(Top + FVector(0.0f, 0.0f, SproutHeight * 0.5f));
	Sprout->SetWorldRotation(FRotator(FMath::Sin(Time * 1.6f) * 4.0f, 0.0f, FMath::Sin(Time * 1.1f) * 4.0f));

	// Grown, the plant shows itself and shines until someone looks at it
	Plant->SetWorldScale3D(FVector(GardenPotPlantScale));
	Plant->SetWorldLocation(Top);
	Plant->SetWorldRotation(FRotator(0.0f, Time * 12.0f, 0.0f));

	Glow->SetWorldLocation(Top + FVector(0.0f, 0.0f, 40.0f));
	Glow->SetIntensity(State == EVaelPotState::Ready ? 2600.0f + FMath::Sin(Time * 3.0f) * 700.0f : State == EVaelPotState::Growing ? 300.0f + Grown * 500.0f : 0.0f);
}

AVaelSownPlant::AVaelSownPlant()
{
	PrimaryActorTick.bCanEverTick = true;

	Model = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Model"));
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = Model;

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Model);
	Glow->SetUsingAbsoluteScale(true);
	Glow->SetRelativeLocation(FVector(0.0f, 0.0f, 60.0f));
	Glow->SetIntensity(0.0f);
	Glow->SetAttenuationRadius(450.0f);
	Glow->SetCastShadows(false);

	// Looks down at the ground; its size is its scale, so the model growing and swaying doesn't move it
	Green = CreateDefaultSubobject<UDecalComponent>(TEXT("Green"));
	Green->SetupAttachment(Model);
	Green->SetUsingAbsoluteRotation(true);
	Green->SetUsingAbsoluteScale(true);
	Green->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
	Green->DecalSize = FVector(GreenDepth, GardenShapeSize, GardenShapeSize);
	Green->SetVisibility(false);
}

AVaelSownPlant* AVaelSownPlant::Plant(UWorld* World, FName InPlantId, const FVector& GroundLocation, float Yaw, bool bGrown, bool bShadow, bool bHarvested)
{
	if (World == nullptr || UVaelGardenSubsystem::FindPlant(InPlantId) == nullptr)
	{
		return nullptr;
	}

	const FTransform SpawnTransform(FRotator(0.0f, Yaw, 0.0f), GroundLocation);
	AVaelSownPlant* Sown = World->SpawnActorDeferred<AVaelSownPlant>(AVaelSownPlant::StaticClass(), SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Sown != nullptr)
	{
		Sown->PlantId = InPlantId;
		Sown->bShadow = bShadow;
		Sown->bHarvested = bHarvested;
		Sown->SpentShare = bHarvested ? 1.0f : 0.0f;
		Sown->BaseYaw = Yaw;
		Sown->Age = bGrown ? UVaelGardenSettings::Get()->GrowSeconds : 0.0f;
		Sown->bInstantGreen = bGrown;
		Sown->bOldPlant = bGrown;

		// The same plant looks the same every time: its size hangs on its place
		FRandomStream Random(GetTypeHash(GroundLocation.GridSnap(10.0f)));
		Sown->SizeScale = Random.FRandRange(0.85f, 1.15f);
		Sown->FinishSpawning(SpawnTransform);
	}

	return Sown;
}

void AVaelSownPlant::BeginPlay()
{
	Super::BeginPlay();
	VaelWatering::Register(this);

	if (const FVaelSeedPlant* Kind = UVaelGardenSubsystem::FindPlant(PlantId))
	{
		UStaticMesh* ShadowMesh = bShadow ? VaelAssets::LoadOptional(Kind->ShadowMesh) : nullptr;
		bOwnShadowModel = ShadowMesh != nullptr;
		Model->SetStaticMesh(bOwnShadowModel ? ShadowMesh : Kind->Mesh.LoadSynchronous());
		if (const UStaticMesh* Shown = Model->GetStaticMesh())
		{
			SizeScale *= FMath::Min(1.0f, UVaelGardenSettings::Get()->MaxSownHeight / FMath::Max(2.0f * Shown->GetBounds().BoxExtent.Z, 1.0f));
		}
		Glow->SetLightColor(Kind->GlowColor);
		GlowStrength = Kind->GlowStrength * (bOwnShadowModel ? UVaelGardenSettings::Get()->ShadowModelGlowShare : 1.0f);
	}

	Model->SetRelativeScale3D(FVector(0.01f));
	Model->SetReceivesDecals(false);

	const UVaelGardenSettings* Settings = UVaelGardenSettings::Get();

	// The shadow form: its own model, or the light one under a violet overlay; a violet light, and marked land instead of green
	UMaterialInterface* ShadowOverlay = bShadow ? VaelAssets::LoadOptional(Settings->ShadowOverlay) : nullptr;
	if (bShadow)
	{
		Model->SetOverlayMaterial(bOwnShadowModel ? nullptr : ShadowOverlay);
		Glow->SetLightColor(Settings->ShadowGlowColor);
	}

	if (UMaterialInterface* GreenMaterial = VaelAssets::LoadOptional(Settings->GreenMaterial))
	{
		if (bShadow)
		{
			UMaterialInstanceDynamic* Marked = UMaterialInstanceDynamic::Create(GreenMaterial, this);
			Marked->SetVectorParameterValue(TEXT("Color"), Settings->ShadowGreenColor);
			Marked->SetVectorParameterValue(TEXT("ColorLight"), Settings->ShadowGreenColorLight);
			Green->SetDecalMaterial(Marked);
		}
		else
		{
			Green->SetDecalMaterial(GreenMaterial);
		}
		Green->SetWorldRotation(FRotator(-90.0f, BaseYaw, 0.0f));
		Green->SetVisibility(true);
	}

	UVaelInteractionSubsystem::Register(this);

	// Grass and moss, one component per model that exists
	for (const TSoftObjectPtr<UStaticMesh>& GreenMesh : Settings->GreenMeshes)
	{
		UStaticMesh* Mesh = VaelAssets::LoadOptional(GreenMesh);
		if (Mesh == nullptr)
		{
			continue;
		}

		UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(this);
		Component->SetStaticMesh(Mesh);
		Component->SetMobility(EComponentMobility::Movable);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCanEverAffectNavigation(false);
		Component->SetCastShadow(false);
		Component->SetUsingAbsoluteLocation(true);
		Component->SetUsingAbsoluteRotation(true);
		Component->SetUsingAbsoluteScale(true);
		Component->SetupAttachment(RootComponent);
		Component->SetOverlayMaterial(ShadowOverlay);
		Component->RegisterComponent();
		Tufts.Add(Component);

		const FVector Extent = Mesh->GetBounds().BoxExtent;
		TuftModelWidths.Add(FMath::Max(2.0f * FMath::Max(Extent.X, Extent.Y), 1.0f));
	}

	// Where tufts can sprout, the same every time for the same place, sorted from the plant outwards
	if (!Tufts.IsEmpty())
	{
		const float MaxRadius = UVaelGardenSubsystem::GetMaxGreenRadius();
		const int32 NumSpots = FMath::Min(FMath::RoundToInt(UE_PI * FMath::Square(MaxRadius / 100.0f) * Settings->GreenTuftsPerSquareMeter), Settings->GreenMaxTufts);

		FRandomStream Random(GetTypeHash(GetActorLocation().GridSnap(10.0f)) + 17);
		TuftSpots.Reserve(NumSpots);
		for (int32 Index = 0; Index < NumSpots; ++Index)
		{
			const float Angle = Random.FRandRange(0.0f, UE_TWO_PI);

			FVaelTuftSpot& Spot = TuftSpots.AddDefaulted_GetRef();
			Spot.Distance = FMath::Max(FMath::Sqrt(Random.FRand()) * MaxRadius, TuftMinDistance);
			Spot.Offset = FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Spot.Distance;
			Spot.Yaw = Random.FRandRange(0.0f, 360.0f);
			Spot.Mesh = Random.RandRange(0, Tufts.Num() - 1);
			Spot.Scale = Random.FRandRange(Settings->GreenTuftWidth.X, Settings->GreenTuftWidth.Y) / TuftModelWidths[Spot.Mesh];
		}

		TuftSpots.Sort([](const FVaelTuftSpot& A, const FVaelTuftSpot& B) { return A.Distance < B.Distance; });
	}
}

void AVaelSownPlant::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UVaelInteractionSubsystem::Unregister(this);
	VaelWatering::Unregister(this);
	Super::EndPlay(EndPlayReason);
}

void AVaelSownPlant::ReceiveWater(float Amount, AActor* Giver)
{
	const UVaelGardenSettings* Settings = UVaelGardenSettings::Get();
	if (!IsGrown())
	{
		Age = FMath::Min(Age + Amount * Settings->WaterGrowSeconds, Settings->GrowSeconds);
	}
	Watered = FMath::Min(1.0f, Watered + Amount);
}

bool AVaelSownPlant::IsGrown() const
{
	return Age >= UVaelGardenSettings::Get()->GrowSeconds;
}

FText AVaelSownPlant::GetFormName() const
{
	const FVaelSeedPlant* Kind = UVaelGardenSubsystem::FindPlant(PlantId);
	if (Kind == nullptr)
	{
		return FText::GetEmpty();
	}
	return bShadow && Kind->HasShadowForm() ? Kind->ShadowName : Kind->DisplayName;
}

void AVaelSownPlant::MarkHarvested()
{
	bHarvested = true;
}

bool AVaelSownPlant::CanInteract(const AVaelCharacter* Player) const
{
	return IsGrown() && !bHarvested;
}

void AVaelSownPlant::Interact(AVaelCharacter* Player)
{
	if (UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(this))
	{
		Garden->Harvest(this, Player);
	}
}

FText AVaelSownPlant::GetInteractPrompt() const
{
	return FText::Format(LOCTEXT("HarvestPrompt", "{0} ernten"), GetFormName());
}

void AVaelSownPlant::ClearTuftsNear(const FVector& Location, float Radius)
{
	for (int32 MeshIndex = 0; MeshIndex < Tufts.Num(); ++MeshIndex)
	{
		UInstancedStaticMeshComponent* Component = Tufts[MeshIndex];
		bool bChanged = false;

		for (int32 Instance = 0; Instance < Component->GetInstanceCount(); ++Instance)
		{
			// Shrunk to nothing instead of removed, so the others keep their numbers
			FTransform Shown;
			if (!Component->GetInstanceTransform(Instance, Shown, true) || FVector::Dist2D(Shown.GetLocation(), Location) >= Radius)
			{
				continue;
			}

			Shown.SetScale3D(FVector(0.001f));
			Component->UpdateInstanceTransform(Instance, Shown, true, false);
			bChanged = true;

			GrowingTufts.RemoveAllSwap([MeshIndex, Instance](const FVaelGrowingTuft& Tuft) { return Tuft.Mesh == MeshIndex && Tuft.Instance == Instance; });
		}

		if (bChanged)
		{
			Component->MarkRenderStateDirty();
		}
	}
}

void AVaelSownPlant::UpdateGreen(float DeltaSeconds)
{
	// The garden knows how far the green should reach; the shown green follows it, so a new neighbour doesn't make it jump
	GreenAskCountdown -= DeltaSeconds;
	if (GreenAskCountdown <= 0.0f)
	{
		GreenAskCountdown = GreenAskInterval;

		const UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(this);
		GreenTarget = Garden != nullptr ? Garden->GetGreenRadius(GetWorld(), GetActorLocation()) : 0.0f;

		// A plant that stood here before the session shows its green at once
		if (bInstantGreen)
		{
			GreenRadius = GreenTarget;
		}
	}

	GreenRadius = FMath::FInterpConstantTo(GreenRadius, GreenTarget, DeltaSeconds, FMath::Max(GreenFollowSpeed, FMath::Abs(GreenTarget - GreenRadius) * 0.5f));
	Green->SetWorldScale3D(FVector(1.0f, GreenRadius / GardenShapeSize, GreenRadius / GardenShapeSize));

	// Tufts sprout where the green has arrived, a few at a time
	const FVector Origin = GetActorLocation();
	const int32 MaxNew = bInstantGreen ? TuftSpots.Num() : 2;
	for (int32 NumNew = 0; NumNew < MaxNew && TuftSpots.IsValidIndex(NextTuft) && TuftSpots[NextTuft].Distance <= GreenRadius * TuftBehindEdge; ++NumNew, ++NextTuft)
	{
		const FVaelTuftSpot& Spot = TuftSpots[NextTuft];
		const FVector Place = Origin + FVector(Spot.Offset.X, Spot.Offset.Y, 0.0f);

		FHitResult GroundHit;
		if (!VaelGround::TraceGround(GetWorld(), Place + FVector(0.0f, 0.0f, 300.0f), Place - FVector(0.0f, 0.0f, 600.0f), GroundHit)
			|| FMath::Abs(GroundHit.Location.Z - Origin.Z) > TuftMaxHeightDifference || GroundHit.ImpactNormal.Z < 0.8f)
		{
			continue;
		}

		// The green grows around what is sown or can be gathered, never over it
		bool bTaken = false;
		for (TActorIterator<AVaelSownPlant> It(GetWorld()); It && !bTaken; ++It)
		{
			bTaken = FVector::Dist2D(It->GetActorLocation(), GroundHit.Location) < TuftClearance;
		}
		for (TActorIterator<AVaelHarvestable> It(GetWorld()); It && !bTaken; ++It)
		{
			bTaken = FVector::Dist2D(It->GetActorLocation(), GroundHit.Location) < TuftClearance;
		}
		for (TActorIterator<AVaelRainBloom> It(GetWorld()); It && !bTaken; ++It)
		{
			bTaken = FVector::Dist2D(It->GetActorLocation(), GroundHit.Location) < TuftClearance;
		}
		if (bTaken)
		{
			continue;
		}

		FVaelGrowingTuft& Tuft = GrowingTufts.AddDefaulted_GetRef();
		Tuft.Mesh = Spot.Mesh;
		Tuft.Grown = FTransform(FRotator(0.0f, Spot.Yaw, 0.0f), GroundHit.Location, FVector(Spot.Scale));
		Tuft.Age = bInstantGreen ? TuftGrowSeconds : 0.0f;

		FTransform Start = Tuft.Grown;
		Start.SetScale3D(FVector(0.01f));
		Tuft.Instance = Tufts[Tuft.Mesh]->AddInstance(Start, true);
	}

	bInstantGreen = false;

	for (int32 Index = GrowingTufts.Num() - 1; Index >= 0; --Index)
	{
		FVaelGrowingTuft& Tuft = GrowingTufts[Index];
		Tuft.Age += DeltaSeconds;

		const float Grown = FMath::Clamp(Tuft.Age / TuftGrowSeconds, 0.0f, 1.0f);
		FTransform Shown = Tuft.Grown;
		Shown.SetScale3D(Tuft.Grown.GetScale3D() * FMath::InterpEaseOut(0.01f, 1.0f, Grown, 2.0f));
		Tufts[Tuft.Mesh]->UpdateInstanceTransform(Tuft.Instance, Shown, true, false);

		if (Grown >= 1.0f)
		{
			GrowingTufts.RemoveAtSwap(Index);
		}
	}
}

void AVaelSownPlant::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// The ring of the Adernbaum lets the garden grow faster (+10 % per knot)
	Age += DeltaSeconds * (IsGrown() ? 1.0f : 1.0f + UVaelAdernbaumComponent::GetWorldGrowth(this));

	// Pushes out of the ground, overshoots a little and settles; then it sways and its light breathes
	const float Grown = FMath::Clamp(Age / FMath::Max(UVaelGardenSettings::Get()->GrowSeconds, 0.1f), 0.0f, 1.0f);
	const float Size = FMath::InterpEaseOut(0.02f, 1.0f, Grown, 2.5f) * (1.0f + FMath::Sin(Grown * UE_PI) * 0.12f);
	const float Phase = Age * 1.4f + GetActorLocation().X * 0.013f;

	// Once harvested it shrinks a little and its light settles low, over a second
	const UVaelGardenSettings* Settings = UVaelGardenSettings::Get();
	SpentShare = FMath::FInterpConstantTo(SpentShare, bHarvested ? 1.0f : 0.0f, DeltaSeconds, 1.0f);
	const float SpentSize = FMath::Lerp(1.0f, Settings->HarvestedScale, SpentShare);
	const float SpentGlow = FMath::Lerp(1.0f, Settings->HarvestedGlow, SpentShare);

	// Freshly watered it swells a little and glows brighter, then dries over a few seconds
	Watered = FMath::Max(0.0f, Watered - DeltaSeconds / Settings->WateredSeconds);
	const float WateredSwell = 1.0f + 0.06f * Watered;

	Model->SetRelativeScale3D(FVector(Size * SizeScale * SpentSize * WateredSwell));
	Model->SetRelativeRotation(FRotator(FMath::Sin(Phase) * 2.5f, BaseYaw, FMath::Sin(Phase * 0.7f) * 2.0f));
	if (!bBloomTold && Grown >= 1.0f)
	{
		bBloomTold = true;
		if (UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(this))
		{
			Garden->Bloom(PlantId, bShadow, this, bOldPlant);
		}
	}

	Glow->SetIntensity(GlowStrength * Grown * SpentGlow * (0.8f + 0.2f * FMath::Sin(Age * 2.1f)) * (1.0f + Settings->WateredGlow * Watered));

	UpdateGreen(DeltaSeconds);
}

#undef LOCTEXT_NAMESPACE
