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
	Glide,
	/** Milchstern: starlight circles an ally, its blows grow stronger (Damage: by how much) */
	Star,
	/** Gallstern: a curse hangs on an enemy, it takes more damage (Damage: by how much); when it dies the curse leaps on */
	Gall,
	/** Wundtrieb: a wound that doesn't close, it bleeds (Damage per second) and nothing heals it */
	Wound,
	/** Hainschoessling: a circle of clean land */
	Grove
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

	/** The thing of this kind that hangs on the actor, if there is one */
	static AVaelArmZone* FindOn(const AActor* Target, EVaelArmZoneKind Kind);

	/** Starlight on the attacker and the curse on the target: what a blow is multiplied with */
	static float GetDamageScale(const AActor* Target, const AActor* Attacker);

	/** Lets it last its whole time again */
	void Renew() { Age = FMath::Min(Age, 0.2f); }

	/** Is it a thing of this kind, made by this caster? */
	bool IsFrom(EVaelArmZoneKind InKind, const APawn* InCaster) const { return Kind == InKind && Caster.Get() == InCaster; }

	/** How often the curse may still leap on, and how far */
	int32 Leaps = 0;
	float LeapReach = 600.0f;

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	void Build();
	void TickEffect(float DeltaSeconds);
	void Shatter();

	/** Moves the little lights, gall or blood round the body they hang on */
	void TickOnBody(float Fade);

	/** The curse looks for its next victim */
	void LeapOn();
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
