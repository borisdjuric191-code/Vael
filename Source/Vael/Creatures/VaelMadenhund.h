// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/VaelCreature.h"
#include "Creatures/VaelCreatureData.h"
#include "VaelMadenhund.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

/** The Madenhund: values of the snapping head made only of maggots */
UCLASS(BlueprintType)
class UVaelMadenhundData : public UVaelCreatureData
{
	GENERATED_BODY()

public:

	UVaelMadenhundData();

	/** How far off it opens its maw and snaps, how long it holds its prey in the mesh, and how long it needs before the next */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Madenhund", meta = (ClampMin = 0))
	float MawRange = 480.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Madenhund", meta = (ClampMin = 0))
	float HoldSeconds = 1.4f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Madenhund", meta = (ClampMin = 0))
	float MawCooldown = 6.0f;

	/** Damage when the maw closes and when it shoves the prey away, and how hard it shoves */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Madenhund", meta = (ClampMin = 0))
	float GrabDamage = 8.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Madenhund", meta = (ClampMin = 0))
	float ShoveDamage = 14.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Madenhund", meta = (ClampMin = 0))
	float ShoveSpeed = 950.0f;

	/** Maggots it leaves on the prey with the shove */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Madenhund", meta = (ClampMin = 0))
	int32 ShoveMaggots = 4;
};

/**
 *  The Madenhund (Boris 02.12.2026): of the dog only the head, made only of single maggots. It creeps as a low closed head
 *  over the ground. To bite, its lower jaw slides along the ground under the prey while the upper jaw rises like a wave,
 *  curls over and breaks in on it: the maw snaps shut, holds the prey in a mesh of worms, and then the maggots fall
 *  together into a heap that flows back into the head. Water is its weakness. When it dies it falls apart into heaps.
 */
UCLASS()
class AVaelMadenhund : public AVaelCreature
{
	GENERATED_BODY()

public:

	AVaelMadenhund();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float GetIncomingDamageMultiplier(const FGameplayTagContainer& DamageTags) const override;

protected:

	virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override;
	virtual void TickBehavior(float DeltaSeconds) override;
	virtual void Die() override;
	virtual bool WantsDeathMotion() const override { return false; }
	virtual float GetStatusTextHeight() const override { return 150.0f; }

private:

	enum class EMaw : uint8 { Prowl, Open, Leap, Hold, Collapse };

	void BuildBody();
	void Pose(float DeltaSeconds);
	void Release(bool bShove);
	FVector GetMawPoint() const;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> BodyRoot;

	/** The upper jaw, the wave: a hood of maggots several deep that towers up and curls over */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> UpperJaw;

	/** The lower jaw: a flat tongue of maggots sliding along the ground */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> LowerJaw;

	/** The mesh of worms that binds it and its prey together */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Net;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Throat;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Eyes;

	/** Each maggot of a jaw: along it (0 hinge .. 1 tip), across (-1..1), through it (upper -1..1, lower 0..1) */
	TArray<FVector> UpperSeeds;
	TArray<FVector> LowerSeeds;

	/** It forms out of a heap when it appears (0-1); how far the wave stands up (0-1); how far the lower jaw reaches (0-1);
	 *  how far the maggots have fallen together (0-1); the crawl of the maggots over the jaws */
	float Formed = 0.0f;
	float Gape = 0.0f;
	float Reach = 0.0f;
	float Slump = 0.0f;
	float Crawl = 0.0f;

	TWeakObjectPtr<AActor> Prey;
	EMaw Maw = EMaw::Prowl;
	float MawTime = 0.0f;
	float MawReady = 0.0f;
	FVector LeapDirection = FVector::ForwardVector;
	FVector LastLocation = FVector::ZeroVector;
};
