// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/VaelCreature.h"
#include "Creatures/VaelCreatureData.h"
#include "VaelMadenNest.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UStaticMeshComponent;

/** Values of the maggot nest in a severed ant head */
UCLASS(BlueprintType)
class UVaelMadenNestData : public UVaelCreatureData
{
	GENERATED_BODY()

public:

	UVaelMadenNestData();

	/** Seconds between two heaps it sends out while a player is near, maggots per heap, and how many heaps at most crawl at once */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Nest", meta = (ClampMin = 1))
	float BroodInterval = 7.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Nest", meta = (ClampMin = 1))
	int32 BroodMaggots = 3;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Nest", meta = (ClampMin = 1))
	int32 MaxHeaps = 4;
};

/**
 *  A severed head of a Schürfameise that has bitten itself fast in a cave wall and become a nest of maggots (night goal
 *  02.12.2026): the mandibles are sunk in the rock, out of the torn neck the writhing mass spills and hangs down to the
 *  floor, a red glow pulses deep inside. While players are near it sends crawling heaps at them. It can be destroyed;
 *  water hurts it twice as much.
 */
UCLASS()
class AVaelMadenNest : public AVaelCreature
{
	GENERATED_BODY()

public:

	AVaelMadenNest();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float GetIncomingDamageMultiplier(const FGameplayTagContainer& DamageTags) const override;

	/** Finds a cave wall near a place and puts a nest on it (the head bites into the wall); nullptr without a wall */
	static AVaelMadenNest* SpawnOnWall(UWorld* World, const FVector& Ground);

protected:

	virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override;
	virtual void TickBehavior(float DeltaSeconds) override;
	virtual void Die() override;
	virtual bool WantsDeathMotion() const override { return false; }
	virtual float GetStatusTextHeight() const override { return 120.0f; }

private:

	void Build();

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Head;

	/** The mass spilling out of the neck, the strands hanging to the floor and the heap below */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Mass;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Glow;

	TArray<TWeakObjectPtr<AActor>> Heaps;
	float NextBrood = 0.0f;
	float Beat = 0.0f;
	float Floor = 0.0f;
};
