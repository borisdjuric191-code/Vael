// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelWildGrowth.generated.h"

class APawn;
class AVaelCharacterBase;
class UPointLightComponent;
class UStaticMeshComponent;
class UVaelCloudCardsComponent;
class UVaelPlantArmData;

/** What a Blasenfarn, a Honigkanne, an Aschblase or a Wetterkerze leaves in the world */
UENUM()
enum class EVaelWildKind : uint8
{
	/** Blasenfarn: bubbles circle an ally, each swallows one blow and throws back whoever stands near */
	Bubbles,
	/** Faulgasfarn: bubbles of swamp gas drift off to the enemies and burst, fire makes them explode */
	GasBubbles,
	/** Honigkanne: the pitcher lures enemies, they stick in its honey (shadow Schlundkanne: acid eats at them) */
	Pitcher,
	/** Aschblase: a bladder flies and bursts into smoke that blinds (shadow: the smoke burns in the throat) */
	Smoke,
	/** Wetterkerze: shows enemies to all, and lightning strikes whoever hurts a friend near it (shadow Irrkerze: it calls them, and strikes) */
	Candle
};

/**
 *  The four arms of 2026-12-14 (Boris: effects approved the night before): each leaves something in the world that works on
 *  its own for a while. VaelArmSpecial::Fire hands their shots to Grow, from her hand and from her towers alike.
 */
UCLASS(NotPlaceable)
class AVaelWildGrowth : public AActor
{
	GENERATED_BODY()

public:

	AVaelWildGrowth();

	/** One shot of such a plant; true if something grew */
	static bool Grow(APawn* Gardener, const UVaelPlantArmData* Plant, const FVector& Muzzle, const FVector& Direction, float Power, bool bShadow, float Reach);

	/** A blow on one of her side: a bubble may swallow it, a candle near may strike back. Returns what is left of the damage */
	static float OnBlow(AVaelCharacterBase* Struck, AActor* Striker, float Damage, bool bOverTime);

	EVaelWildKind GetKind() const { return Kind; }

	/** Blows swallowed, enemies caught, blinded or struck, for the tests */
	int32 GetTouched() const { return Touched; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	struct FPuff
	{
		FVector Place = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		float Age = -1.0f;
		float Life = 1.0f;
		float Size = 100.0f;
		float Solid = 0.8f;
	};

	struct FBubble
	{
		FVector Place = FVector::ZeroVector;
		FVector Way = FVector::ZeroVector;
		float Size = 40.0f;
		float Phase = 0.0f;
		bool bWhole = true;
	};

	static AVaelWildGrowth* Make(EVaelWildKind Kind, APawn* Gardener, const UVaelPlantArmData* Plant, const FVector& Place, float Power, bool bShadow, AActor* Friend = nullptr);

	void Build();
	void AddBubbles(int32 Count, float Size);
	void AddBody(float Height);
	void AddPuffs(int32 Count);
	void Puff(const FVector& Place, const FVector& Velocity, float Life, float Size, float Solid);

	void TickBubbles(float DeltaSeconds);
	void TickGas(float DeltaSeconds);
	void TickPitcher(float DeltaSeconds);
	void TickSmoke(float DeltaSeconds);
	void TickCandle(float DeltaSeconds);
	void TickPuffs(float DeltaSeconds);

	/** A bubble goes: drops, and what stands near is thrown back */
	void PopBubble(int32 Index);
	void BurstGas(int32 Index);

	/** Who is there, the nearest first. What lies in ambush feels it like anyone; only something that seeks its prey passes it by */
	TArray<AVaelCharacterBase*> FindNear(const FVector& Center, float Within, bool bSeeks = false) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Skins;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Drops;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(Transient)
	TObjectPtr<UVaelCloudCardsComponent> Cards;

	UPROPERTY(Transient)
	TObjectPtr<const UVaelPlantArmData> Plant;

	EVaelWildKind Kind = EVaelWildKind::Bubbles;
	TWeakObjectPtr<APawn> Gardener;
	TWeakObjectPtr<AActor> Friend;

	/** Whoever struck a friend since the last tick: bubbles and candle answer then, not in the middle of the blow */
	TArray<TWeakObjectPtr<AActor>> Strikers;
	int32 Popping = 0;

	TArray<FBubble> Bubbles;
	TArray<FPuff> Puffs;
	TSet<TWeakObjectPtr<AActor>> Met;
	FVector Start = FVector::ZeroVector;
	float BodySize = 1.0f;
	float Power = 1.0f;
	float Radius = 300.0f;
	float Seconds = 5.0f;
	float Damage = 8.0f;
	float Age = 0.0f;
	float Beat = 0.0f;
	float Rest = 0.0f;
	float Flash = 0.0f;
	float PuffDebt = 0.0f;
	int32 NextPuff = 0;
	int32 Touched = 0;
	bool bShadow = false;
	bool bBurst = false;
};
