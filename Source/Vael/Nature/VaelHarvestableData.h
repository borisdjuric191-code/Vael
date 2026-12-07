// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/StaticMesh.h"
#include "Nature/VaelSparkleComponent.h"
#include "Nature/VaelPlantLifeComponent.h"
#include "Nature/VaelPlantAmbienceComponent.h"
#include "Nature/VaelTearDripComponent.h"
#include "Items/VaelMaterial.h"
#include "Magic/VaelElementTypes.h"
#include "VaelHarvestableData.generated.h"

/** What a harvestable is, which decides how it is gathered and how its placeholder looks */
UENUM(BlueprintType)
enum class EVaelHarvestKind : uint8
{
	/** Picked by hand: a stem with a crown */
	Plant,
	/** Gathered by hand: a stem with a flat cap */
	Fungus,
	/** Mined: a boulder with glowing crystals */
	Stone
};

/** The signature trait of a kind: what it does on its own, besides being gathered */
UENUM(BlueprintType)
enum class EVaelHarvestTrait : uint8
{
	/** Only stands there */
	None,
	/** Catches fire when someone comes within the trait radius: sets them burning and lays a short fire patch (Glutdistel) */
	IgniteOnTouch,
	/** Every interval a glowing drop falls and heals players under it by the trait amount (Traenenkelch) */
	HealingDrip,
	/** Bursts when a spell hits it, into a cloud that blinds everyone inside (Aschblase) */
	BurstOnHit,
	/** Glows brighter the purer its region, cold in the trait color once the region is badly corrupted (Laternenglocke) */
	PurityGlow,
	/** Soaks up rain: swells and turns the trait color while it rains (Russmoos) */
	RainSoak,
	/** Breathes: its crown slowly swells and sinks (Fleischkelch) */
	Breathing,
	/** Whistles in a storm, and already within the trait duration before one comes, every trait interval (Pfeifenmorchel) */
	StormWhistle,
	/** Puffs when someone comes within the trait radius: puts out burning people and fires there, then lies empty (Aschenstaeubling) */
	PuffOnStep,
	/** Turns the trait color the closer an open Mark source is within the trait radius, stretched towards it; all twitch at once now and then (Adernflechte) */
	MarkVeins,
	/** A water spell hitting it lets out a steam burst of the trait radius; then it is cool for the trait interval, unless fire hits it (Glutstein) */
	SteamOnWater,
	/** Clouded in its glow color in a sick region, clear in the trait color in a pure one (Russquarz) */
	PurityClarity,
	/** Only there while an open Mark source lies within the trait radius (Markdruse) */
	NeedsOpenSource,
	/** Sprouts with every rain and withers the trait duration after it; with the trait amount as chance (0 to 1) a rain lets it carry seeds:
	 *  then it shows its seed model and gives its seed loot as well (Keimpelz) */
	RainSprout
};

/** One of several models a kind can grow as, with the points its hanging parts hang from */
USTRUCT(BlueprintType)
struct FVaelHarvestVariant
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** Points in the model's own space (cm) where a hanging part hangs from, like the tips of fern fronds; found by Scripts/BuildLaternenglocke.py */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TArray<FVector> HangPoints;
};

/**
 *  One kind of plant, fungus or stone that players can pick or mine, like the Glutdistel or the Glutstein.
 *  Gathering puts its loot into the bag of every player and gives a sample to the compendium; then it grows back.
 */
UCLASS(BlueprintType)
class UVaelHarvestableData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	/** Name shown in the interact prompt */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Harvest")
	FText DisplayName;

	/** Id of its entry in the compendium */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Harvest")
	FName CompendiumId;

	/** Plant, fungus or stone */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Harvest")
	EVaelHarvestKind Kind = EVaelHarvestKind::Plant;

	/** What gathering it gives every player */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Harvest")
	TArray<FVaelLootEntry> Loot;

	/** Seconds until it has grown back after gathering, 0 for never */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Harvest", meta = (ClampMin = 0))
	float RegrowSeconds = 90.0f;

	/** Grows only where the region is at least this corrupted; below, it isn't there at all */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Harvest", meta = (ClampMin = 0, ClampMax = 100))
	float MinCorruption = 0.0f;

	/** Wilts where the region is more corrupted than this: bare and grey, it can't be gathered */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Harvest", meta = (ClampMin = 0, ClampMax = 100))
	float MaxCorruption = 100.0f;

	/** True if mages near it can draw an element from it, which makes that element cheaper and stronger */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Element Source")
	bool bElementSource = false;

	/** The element it gives */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Element Source", meta = (EditCondition = "bElementSource"))
	EVaelElement SourceElement = EVaelElement::Fire;

	/** How close a mage has to stand, in cm */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Element Source", meta = (EditCondition = "bElementSource", ClampMin = 0))
	float SourceRadius = 250.0f;

	/** Its signature trait */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trait")
	EVaelHarvestTrait Trait = EVaelHarvestTrait::None;

	/** Reach of the trait in cm: touch distance, drop area, cloud radius */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trait", meta = (ClampMin = 0))
	float TraitRadius = 120.0f;

	/** Seconds between drops or whistles, or until it can catch fire or steam again */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trait", meta = (ClampMin = 0.1))
	float TraitInterval = 3.0f;

	/** Strength of the trait: health a drop heals, burning damage per second */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trait", meta = (ClampMin = 0))
	float TraitAmount = 5.0f;

	/** Seconds the trait lasts: burning, fire patch, smoke cloud, steam, warning before a storm */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trait", meta = (ClampMin = 0))
	float TraitDuration = 4.0f;

	/** Second color of the trait: soaked moss, a corrupted glow, a burning crown */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trait")
	FLinearColor TraitColor = FLinearColor(0.6f, 0.2f, 1.0f);

	/** A plant that sprouts with the rain grows this many more of its kind close around it with every rain, within this many cm: its patch */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trait", meta = (ClampMin = 0))
	int32 PatchCount = 3;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trait", meta = (ClampMin = 0))
	float PatchRadius = 280.0f;

	/** And this many more scattered far around it, within this many cm; they stand somewhere else with every rain */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trait", meta = (ClampMin = 0))
	int32 StrayCount = 4;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trait", meta = (ClampMin = 0))
	float StrayRadius = 3000.0f;

	/** Height of the placeholder in cm */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look", meta = (ClampMin = 5))
	float Height = 70.0f;

	/** Color of the stem, the boulder or the stalk: the region's material */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	FLinearColor BaseColor = FLinearColor(0.12f, 0.1f, 0.09f);

	/** Color of the crown, the cap or the crystals: the element's glow */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	FLinearColor GlowColor = FLinearColor(1.0f, 0.4f, 0.1f);

	/** Model of the creature factory (Tools/Kreaturenfabrik, mode "requisite"), standing on its origin. Set: it replaces the placeholder shapes,
	 *  every placed one turned, sized and tilted a little differently. Empty: the placeholder of engine shapes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** Model shown instead while it carries seeds (trait RainSprout) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UStaticMesh> SeedMesh;

	/** What gathering it gives every player on top of its loot while it carries seeds */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Harvest")
	TArray<FVaelLootEntry> SeedLoot;

	/** Glow of the ember parts of the model (orange in its colors) while it grows untouched, through the master material */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0))
	float MeshGlow = 1.5f;

	/** Stars that flare up on the model so it is seen from afar (ores, crystals), and a pulse of its glow */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	FVaelSparkle Sparkle;

	/** The purer the region, the more it glints (the Russquarz clears as the corruption sinks); a third of it stays at the worst */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	bool bSparkleWithPurity = false;

	/** The model lives while there is something to pick: it rocks in the wind and drips (Saftperle, Eiterperle) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	bool bLivingModel = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look", meta = (EditCondition = "bLivingModel"))
	FVaelPlantLife PlantLife;

	/** A weeping flower (Tränenkelch): a dancing light in its heart and drops sinking from its tip; with the trait HealingDrip
	 *  every trait interval one of them heals where it lands, instead of the placeholder drop under the crown */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	FVaelTearDrip TearDrip;

	/** Its parts sway in the wind and tremble (the material must be M_Pflanze_Lebend or a child of it) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	FVaelPlantMotion Motion;

	/** Models to grow as instead of Mesh, picked by the place; each with its hang points */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TArray<FVaelHarvestVariant> Variants;

	/** Part hanging from the hang points, like the Lichterbluete under the fronds of the Laternenglocke: it is what gathering takes,
	 *  the model itself stays. Its material gets the glow color as "Glut" */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UStaticMesh> HangingMesh;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UMaterialInterface> HangingMaterial;

	/** Length of one hanging part in cm */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look", meta = (ClampMin = 1))
	float HangingSize = 16.0f;

	/** How bright the hanging parts glow ("Leuchten" of their material) in a pure region; dimmer in a sick one */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0))
	float HangingGlow = 6.0f;

	/** What the model gives off by itself (sparks, spores, seeds, small bolts), its own sound, and whether it turns to players */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	FVaelPlantAmbience Ambience;

	/** A seed plant with a shadow form (Herbarium): between these corruptions (0-100) of its region it turns into it, through
	 *  the parameter "Schatten" of its material (black-violet, red glow) and its motes; then it is called by ShadowName */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Shadow Form")
	bool bHasShadowForm = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Shadow Form", meta = (EditCondition = "bHasShadowForm"))
	FText ShadowName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Shadow Form", meta = (EditCondition = "bHasShadowForm", ClampMin = 0, ClampMax = 100))
	float ShadowStart = 55.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Shadow Form", meta = (EditCondition = "bHasShadowForm", ClampMin = 0, ClampMax = 100))
	float ShadowEnd = 75.0f;

	/** Trait PurityGlow: between these corruptions (0-100) the glow fades from the glow color to the trait color */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trait", meta = (ClampMin = 0, ClampMax = 100))
	float GlowTurnStart = 40.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trait", meta = (ClampMin = 0, ClampMax = 100))
	float GlowTurnEnd = 70.0f;
};
