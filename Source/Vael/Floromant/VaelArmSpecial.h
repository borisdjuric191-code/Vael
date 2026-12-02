// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelArmSpecial.generated.h"

class APawn;
class UStaticMeshComponent;
class UVaelPlantArmData;

/**
 *  The ten plants of the Sturmzinnen as arms of the Floromant (night goal 02.12.2026). Each fights in its own way, unlike
 *  the twelve arms before them (see EVaelArmSpecial): VaelSymbiosis::FireShot hands every shot of such a plant to Fire, from
 *  her hand and from her towers alike.
 */
namespace VaelArmSpecial
{
	/** One shot of the plant: from the muzzle along the flat direction; Reach overrides the plant's own reach (towers). True if it did something */
	bool Fire(APawn* Instigator, const UVaelPlantArmData* Plant, const FVector& Muzzle, const FVector& Direction, float Power, bool bShadow, float Reach = 0.0f);
}

/** What a lasting thing of a Sturmzinnen arm does */
UENUM()
enum class EVaelArmZoneKind : uint8
{
	/** Only a look: a flat glowing wave that widens and fades */
	Pulse,
	/** Buecherschwamm: a cloud that marks (shadow: rots) everyone in it */
	Spores,
	/** Firnglut: allies thaw, enemies burn, frozen ones crack */
	Ember,
	/** Sturmauge: calm core, wind ring, lightning */
	StormEye,
	/** Firnlilie: pillars of ice (a wall that blocks, or shadow spikes under enemies) */
	IceWall,
	/** Glasurbluete: a glaze around one actor that bursts into shards */
	Glaze,
	/** Kliffsegel: she glides on the updraft (light gravity until she lands) */
	Glide
};

/** A lasting thing made by a Sturmzinnen arm: a cloud, an ember, a storm eye, a wall, a glaze, a glide */
UCLASS(NotPlaceable)
class AVaelArmZone : public AActor
{
	GENERATED_BODY()

public:

	AVaelArmZone();

	/** Makes one; Points are the pillars of an ice wall, Target the one under a glaze or the glider */
	static AVaelArmZone* Make(EVaelArmZoneKind Kind, APawn* Instigator, const FVector& Location, const FLinearColor& Color, float Radius, float Seconds,
		float Damage, bool bShadow, AActor* Target = nullptr, const TArray<FVector>& Points = TArray<FVector>(), bool bBlocking = true);

	/** The glaze on this actor, if there is one */
	static AVaelArmZone* FindGlaze(const AActor* Target);

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	void Build();
	void TickEffect(float DeltaSeconds);
	void Shatter();
	UStaticMeshComponent* AddSphere(float Glow, float Rim);

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Shapes;

	EVaelArmZoneKind Kind = EVaelArmZoneKind::Pulse;
	TWeakObjectPtr<APawn> Caster;
	TWeakObjectPtr<AActor> Target;
	TArray<FVector> Points;
	FLinearColor Color = FLinearColor::White;
	float Radius = 300.0f;
	float Seconds = 5.0f;
	float Damage = 8.0f;
	bool bShadow = false;
	bool bBlocking = true;
	bool bShattered = false;
	float Age = 0.0f;
	float Beat = 0.0f;
	float Strike = 0.0f;
	float GravityBefore = 1.0f;
};
