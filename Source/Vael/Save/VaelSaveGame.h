// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Compendium/VaelCompendiumSubsystem.h"
#include "Items/VaelItemTypes.h"
#include "Nature/VaelGarden.h"
#include "Story/VaelQuestSubsystem.h"
#include "World/VaelWeatherTypes.h"
#include "UI/VaelWorldMap.h"
#include "VaelSaveGame.generated.h"

/** What one player slot owns */
USTRUCT()
struct FVaelSavedPlayer
{
	GENERATED_BODY()

	/** Worn items by place; invalid items are empty places */
	UPROPERTY()
	TArray<FVaelItem> Equipped;

	UPROPERTY()
	TArray<FVaelItem> Backpack;

	UPROPERTY()
	int32 GuildCoins = 0;

	/** Number of each material in the bag, by the path of the material asset */
	UPROPERTY()
	TMap<FSoftObjectPath, int32> Materials;

	/** Formulas on the quick slots, by the path of the formula asset; an empty path is an empty slot */
	UPROPERTY()
	TArray<FSoftObjectPath> QuickSlots;

	/** Corruption by the Mark, 0 to 100 */
	UPROPERTY()
	float Corruption = 0.0f;

	/** Level and the experience gathered towards the next one (2026-12-14); older saves start at level 1 */
	UPROPERTY()
	int32 Level = 1;

	UPROPERTY()
	float Experience = 0.0f;

	/** Floromant (2026-11-04): the plants on her wheel by asset path, the medallion sides, the pairs she has grown, her Adernbaum */
	UPROPERTY()
	TArray<FSoftObjectPath> WheelPlants;

	UPROPERTY()
	TArray<bool> WheelShadowSides;

	UPROPERTY()
	TArray<uint8> KnownPairs;

	/** Pairs whose Gestalt she has awakened in the Keimgeflecht (2026-11-19) */
	UPROPERTY()
	TArray<uint8> AwakePairs;

	/** Her Adernbaum (2026-12-17): the knots she has taken by id, and the points from deeds */
	UPROPERTY()
	TArray<FName> AderTaken;

	/** The knots on Cross, Square and Triangle (2026-12-17) */
	UPROPERTY()
	TArray<FName> AderSlots;

	UPROPERTY()
	int32 AderDeedPoints = 0;

	/** The buttons the two arts of the fire limb lie on (2026-12-13): Flammenwerfer, Glutrinde, as EVaelArtKey */
	UPROPERTY()
	TArray<uint8> FireArtKeys;

	/** The improvement taken for each plant of the fire limb, 1 or 2 */
	UPROPERTY()
	TMap<FName, uint8> FirePlantChoices;

	/** The four belt places of potions by asset path (an empty path is an empty place) and the one in hand */
	UPROPERTY()
	TArray<FSoftObjectPath> Belt;

	UPROPERTY()
	int32 ActiveBelt = 0;

	/** Engineer (2026-11-08): what he has built for good, shots and devices in his pouches and in his stock, worn armour by place,
	 *  the weapon in hand */
	UPROPERTY()
	TArray<FName> EngineerBuilt;

	UPROPERTY()
	TMap<FName, int32> EngineerCarried;

	UPROPERTY()
	TMap<FName, int32> EngineerStock;

	UPROPERTY()
	TArray<FName> EngineerWorn;

	UPROPERTY()
	FName EngineerWeapon;

	UPROPERTY()
	TMap<FName, int32> EngineerTiers;

	UPROPERTY()
	TMap<FName, FName> EngineerBranches;

	UPROPERTY()
	TArray<FName> EngineerPlans;

	/** Formulas of shots he has found by mixing, and mixes that made nothing (goal 14.11.) */
	UPROPERTY()
	TArray<FName> EngineerFormulas;

	UPROPERTY()
	TArray<FString> EngineerTried;

	/** The kinds of shots with a pocket in his Werkrolle */
	UPROPERTY()
	TArray<FName> EngineerPockets;

	/** Ideas he has had from what the group met (goal 16.11.) */
	UPROPERTY()
	TArray<FName> EngineerIdeas;
};

/** State of a region */
USTRUCT()
struct FVaelSavedRegion
{
	GENERATED_BODY()

	UPROPERTY()
	float Corruption = 0.0f;

	/** Corruption that can't be cleansed any more */
	UPROPERTY()
	float ScarredCorruption = 0.0f;
};

/**
 *  The save game of Vael: what the group has reached together, what every player slot owns, and what changed in the world for good.
 *  Positions, living creatures, things lying on the ground and plants that grow back are not kept: the group wakes up at the camp.
 */
UCLASS()
class UVaelSaveGame : public USaveGame
{
	GENERATED_BODY()

public:

	/** Raised whenever old saves can't be read any more; such a save is ignored */
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY()
	int32 Version = CurrentVersion;

	/** When it was written; with several saves the fresher one is the main save */
	UPROPERTY()
	FDateTime SavedAt;

	// Quests and the decisions of the story

	UPROPERTY()
	TMap<FName, FVaelQuestProgress> QuestProgress;

	UPROPERTY()
	TSet<FName> StoryFlags;

	UPROPERTY()
	float GuildPriceFactor = 1.0f;

	UPROPERTY()
	TMap<FName, float> AggroFactors;

	// Grimoire

	UPROPERTY()
	TArray<FSoftObjectPath> KnownFormulas;

	UPROPERTY()
	TArray<FSoftObjectPath> EchoedFormulas;

	UPROPERTY()
	bool bMarkAwakened = false;

	// Compendium

	UPROPERTY()
	TMap<FName, FVaelResearchProgress> Research;

	// What was explained already

	UPROPERTY()
	TSet<FName> HeardIntros;

	UPROPERTY()
	TSet<EVaelWeather> IntroducedWeathers;

	/** What the group has seen of each map, by the name of the map asset */
	UPROPERTY()
	TMap<FName, FVaelMapFog> MapFog;

	// World

	/** Things of the levels that changed for good, as "Level.Actor": opened chests, picked up scrolls, sealed sources */
	UPROPERTY()
	TSet<FName> WorldMarks;

	/** Kinds of creatures that exist once and were defeated, like the Glutkönigin */
	UPROPERTY()
	TSet<FName> DefeatedUniques;

	/** What the beds of a refugium did to a region while it was not loaded, by region name (UVaelBalanceSubsystem) */
	UPROPERTY()
	TMap<FString, float> PendingRegionCorruption;

	/** Regions by "Level.Actor" */
	UPROPERTY()
	TMap<FName, FVaelSavedRegion> Regions;

	// Seed garden

	/** Plants Albrun has researched, by their id */
	UPROPERTY()
	TSet<FName> ResearchedPlants;

	/** Plants that have bloomed in a garden once, light and shadow form: their buds in the Adernbaum are open */
	UPROPERTY()
	TSet<FName> BloomedLight;

	UPROPERTY()
	TSet<FName> BloomedShadow;

	/** Heilkelch and Erntekelch, once they were found under the rain of a moth */
	UPROPERTY()
	TSet<FName> FoundCups;

	/** False in saves from before blooms were kept: there everything researched counts as bloomed */
	UPROPERTY()
	bool bBloomsKept = false;

	/** What grows in the pot, none while it is empty, and the seconds it still needs */
	UPROPERTY()
	FName PotPlant;

	UPROPERTY()
	float PotSecondsLeft = 0.0f;

	/** Plants the players have sown */
	UPROPERTY()
	TArray<FVaelSavedPlant> SownPlants;

	/** The test plants sown in the Aschenmark were taken out once (10.12.2026); set on every later save */
	UPROPERTY()
	bool bAschenmarkSaatBereinigt = false;

	/** Seconds the garden has been played; the green around a plant grows by it */
	UPROPERTY()
	float GardenClock = 0.0f;

	/** Seconds since the dawn of the current day, -1 for a new game (the start hour); and whether the first night has come */
	UPROPERTY()
	float TimeOfDaySeconds = -1.0f;

	UPROPERTY()
	bool bDayCycleIntroduced = false;

	// Players by slot, 0 to 3

	UPROPERTY()
	TMap<int32, FVaelSavedPlayer> Players;
};
