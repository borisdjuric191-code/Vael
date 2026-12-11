// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelEncounterDirector.generated.h"

class AVaelCreature;
class UVaelEncounterTable;
struct FVaelEncounterPack;

/**
 *  Place one in a region level: while the group walks, packs from the encounter table keep appearing ahead of it,
 *  out of sight, Diablo-like (Boris 2026-10-28). Every few dozen metres walked (sooner at night) one pack is picked by
 *  weight, the time of day and the ground height, and put on dry, not too steep ground in front of the group, never
 *  in a safe zone; lurkers right on the way. More players bring bigger packs. Sent creatures close in on the group
 *  (AVaelCreature::ProwlTowards), and those left behind go away, so the limit frees up for new packs ahead.
 *  Standing still brings nothing: only walking does.
 */
UCLASS()
class VAEL_API AVaelEncounterDirector : public AActor
{
	GENERATED_BODY()

protected:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounters")
	TObjectPtr<UVaelEncounterTable> Table;

	/** Switches it off without removing it, e.g. for tests */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounters")
	bool bEnabled = true;

	/** Lands it works in (region names, parts count as their land: AVaelRegion::GetLandAt). Outside them it sends
	 *  nothing and its packs never stand there; empty = everywhere (the coast crabs). Since all regions share L_Vael
	 *  the Wurzelforst director sent Rankenluchse into the Aschenmark and the Sturmzinnen (Boris 2026-12-11) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Encounters")
	TArray<FString> OnlyInLands;

	/** True if packs of this director may stand at the location */
	bool WorksAt(const FVector& Location) const;

public:

	AVaelEncounterDirector();

	virtual void BeginPlay() override;

	/** Follows the group, counts the walked distance and sends packs */
	virtual void Tick(float DeltaSeconds) override;

	/** Sends a pack right now, ahead of the group (console: VaelBegegnung); returns how many came */
	UFUNCTION(BlueprintCallable, Category="Vael|Encounters")
	int32 SpawnPackNow();

	/** The director of the world, or null */
	static AVaelEncounterDirector* Get(const UWorld* World);

private:

	/** Middle of all living players and how many there are */
	bool GetGroup(FVector& OutCentre, int32& OutPlayers) const;

	/** Picks a pack that fits the time of day and the ground at a spot; null if none fits */
	const FVaelEncounterPack* PickPack(const FVector& Spot, float Night) const;

	/** Height of the landscape below a spot (through the sea surface), false if there is none */
	bool TraceLand(const FVector& Spot, float& OutZ) const;

	/** True if the ground found is a water surface above sunk landscape */
	bool IsOnWater(const FVector& Ground) const;

	/** True if deep sea lies within this distance of a spot */
	bool IsNearSea(const FVector& Spot, float Distance) const;

	/** Drops dead and far creatures from the list, despawning the far ones and those left behind; the others close in on the group */
	void CleanUp(const FVector& Centre);

	/** Distance walked since the last pack, and the distance the next one needs */
	float Walked = 0.0f;
	float NextPackAt = 0.0f;

	/** Where the group was a moment ago, and its smoothed walking direction */
	FVector LastCentre = FVector::ZeroVector;
	FVector Heading = FVector::ZeroVector;
	bool bHasLastCentre = false;

	float Age = 0.0f;

	TArray<TWeakObjectPtr<AVaelCreature>> Spawned;
};
