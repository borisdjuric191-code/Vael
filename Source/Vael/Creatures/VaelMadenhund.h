// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/VaelCreature.h"
#include "Creatures/VaelCreatureData.h"
#include "VaelMadenhund.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

/** The Madenhund: values of the four-legged beast made only of maggots */
UCLASS(BlueprintType)
class UVaelMadenhundData : public UVaelCreatureData
{
	GENERATED_BODY()

public:

	UVaelMadenhundData();

	/** How far it opens its maw and leaps, how long it holds its prey in the mesh, and how long it needs before the next */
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
 *  A beast of four legs made only of maggots (night goal 02.12.2026, Boris' vision after the Tatarigami): a heavy writhing
 *  body on four worm columns, faster than the six-legged Madenameise. It tears open a huge maw like a dog of maggots,
 *  leaps, closes on its prey and binds itself together with it in a mesh of worms, then shoves the prey away covered in
 *  maggots and flows back into its four-legged form. Water is its weakness. When it dies it falls apart into heaps.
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

	enum class EMaw : uint8 { Prowl, Open, Leap, Hold, Shove };

	void BuildBody();
	void Pose(float DeltaSeconds);
	void Release(bool bShove);
	FVector GetMawPoint() const;

	/** Strands scattered on an ellipsoid, flowing along X; Hang adds strands hanging from its underside */
	void FillEllipsoid(UInstancedStaticMeshComponent* Worms, const FVector& Centre, const FVector& Radii, int32 Count, float Hang, float Size);

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> BodyRoot;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> HeadRoot;

	/** The creeping flood it moves as: a low mound whose maggots roll forward over its top like a breaking wave */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Mound;

	/** The column of maggots that streams up out of the flood into the head when it rises */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Neck;

	/** Solid cores of the mass (no gaps): the mound, the skull, the two jaws and the column */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Cores;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> MoundCore;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> NeckCores;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Head;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> UpperJaw;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> LowerJaw;


	/** The mesh of worms that binds it and its prey together */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Net;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Throat;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Eyes;

	/** Each maggot of the flood and of the column: its place along the roll, across, and its layer */
	TArray<FVector> MoundSeeds;
	TArray<FVector> NeckSeeds;

	/** It forms out of nothing when it appears (0-1); the head rises out of the flood (0-1) and breaks over the prey (0-1) */
	float Formed = 0.0f;
	float Rise = 0.0f;
	float Break = 0.0f;
	float Roll = 0.0f;
	float Stream = 0.0f;

	TWeakObjectPtr<AActor> Prey;
	EMaw Maw = EMaw::Prowl;
	float MawTime = 0.0f;
	float MawReady = 0.0f;
	float Open = 0.0f;
	float Crouch = 0.0f;
	FVector LeapDirection = FVector::ForwardVector;
	FVector LastLocation = FVector::ZeroVector;
};
