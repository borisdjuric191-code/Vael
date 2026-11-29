// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/VaelSchuerfameise.h"
#include "VaelErzmutter.generated.h"

class ATargetPoint;
class AVaelCreature;
class UMaterialInstanceDynamic;
class UPointLightComponent;

/**
 *  Erzmutter, boss of the Ameisenbau (night goal 29.11., look Boris 28.11.): the ancient queen of the colony, yellowed
 *  ivory, overgrown everywhere by Kernerz (a ridge of great columns on the abdomen), a Kernerz heart that pulses in her
 *  abdomen and pumps light into her crystals, four living eyes on each side.
 *
 *  Fight (my proposal, switchable by data, Boris decides after his test):
 *  - Phase 1 "verankert": her abdomen is grown into the ground by crystal fetters; she does not walk, only turns. She
 *    sows Kernerz under the players (columns burst out of the ground), bites what comes close and calls her colony.
 *  - Phase 2 "losgerissen" (below LooseAtHealth): she tears the fetters apart and walks slow and heavy, stamps a
 *    shock ring and throws fans of Kernerz shards; her heart beats faster.
 *  - Weak point: the heart opens now and then (bright, fast beat) and takes much more damage; otherwise the crystal
 *    shell softens every hit, less with every crystal that breaks off (earth and frost break them more often).
 *  - Her own death: the heart flickers out, the crystals burst from the heart outwards, Kernerz falls for every player.
 */
UCLASS(BlueprintType)
class UVaelErzmutterData : public UVaelSchuerfameiseData
{
	GENERATED_BODY()

public:

	UVaelErzmutterData();

	// ---- Look ----

	/** Bent Kernerz pieces (tip curls to local -X), same order as the straight ones */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter")
	TArray<FVaelAmeisenKristall> BentKristalle;

	/** Eyes: middle on the surface, outward axis (Blender model space, metres) and radius */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Augen")
	TArray<FVector> EyeLocations;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Augen")
	TArray<FVector> EyeNormals;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Augen")
	TArray<float> EyeRadii;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Augen")
	FLinearColor EyeColor = FLinearColor(0.55f, 0.92f, 1.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Augen", meta = (ClampMin = 0))
	float EyeGlow = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Augen", meta = (ClampMin = 0))
	float AngryEyeGlow = 3.5f;

	/** Heart in the abdomen and its windows on both sides (Blender model space, metres) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Herz")
	FVector HeartLocation = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Herz")
	TArray<FVector> HeartWindows;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Herz")
	FLinearColor HeartColor = FLinearColor(0.3f, 1.0f, 0.92f);

	/** Seconds per beat (lub-dub), anchored and torn loose */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Herz", meta = (ClampMin = 0.3))
	float BeatInterval = 1.4f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Herz", meta = (ClampMin = 0.3))
	float LooseBeatInterval = 0.95f;

	/** How fast the light wave runs from the heart through the crystals, cm per second */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Herz", meta = (ClampMin = 50))
	float PulseSpeed = 450.0f;

	/** Strength of the light of the heart windows (the point lights) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Herz", meta = (ClampMin = 0))
	float HeartLight = 60.0f;

	/** The heart opens every so many seconds for so long; damage times HeartDamage while open */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Herz", meta = (ClampMin = 1))
	float HeartOpenEvery = 11.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Herz", meta = (ClampMin = 0.5))
	float HeartOpenTime = 3.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Herz", meta = (ClampMin = 1))
	float HeartDamage = 2.5f;

	/** Damage through the whole crystal shell; rises to 1 as the crystals break off */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Herz", meta = (ClampMin = 0.1, ClampMax = 1))
	float ShellDamage = 0.55f;

	// ---- Phases ----

	/** Share of her health where she tears herself loose (0 = never, she stays anchored) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Phasen", meta = (ClampMin = 0, ClampMax = 1))
	float LooseAtHealth = 0.6f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Phasen", meta = (ClampMin = 0.5))
	float LooseDuration = 3.2f;

	/** Walking speed once loose (slow and heavy) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Phasen", meta = (ClampMin = 0))
	float LooseSpeed = 150.0f;

	/** Turning while anchored, degrees per second */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Phasen", meta = (ClampMin = 1))
	float TurnSpeed = 28.0f;

	// ---- Attacks ----

	/** Kristallsaat: columns of Kernerz burst out of the ground under every player */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 1))
	float SeedCooldown = 7.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 0.3))
	float SeedDelay = 1.4f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 0))
	float SeedDamage = 18.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 10))
	float SeedRadius = 180.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 1))
	int32 SeedPerPlayer = 2;

	/** Ruf: workers of Kernerz and a daughter come out of the rock */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 1))
	float CallCooldown = 26.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 0))
	int32 CallWorkers = 3;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 0))
	int32 CallDaughters = 1;

	/** No new call while this many of her colony fight around her */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 0))
	int32 CallColony = 6;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 0))
	int32 MaxDaughters = 2;

	/** Stampfen (loose): a shock ring around her */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 1))
	float StompCooldown = 9.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 10))
	float StompRadius = 620.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 0))
	float StompDamage = 18.0f;

	/** Splitterfächer (loose): Kernerz shards torn from her ridge */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 1))
	float ShardCooldown = 11.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 1))
	int32 ShardCount = 9;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 0))
	float ShardRange = 1400.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Erzmutter|Kampf", meta = (ClampMin = 0))
	float ShardDamage = 12.0f;
};

UCLASS()
class AVaelErzmutter : public AVaelSchuerfameise
{
	GENERATED_BODY()

public:

	AVaelErzmutter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool IsBossFightActive() const override { return bAwake && !IsDead(); }
	virtual float GetIncomingDamageMultiplier(const FGameplayTagContainer& DamageTags) const override;

	bool IsLoose() const { return Phase == EPhase::Loose; }
	bool IsHeartOpen() const { return HeartOpen > 0.0f; }

	/** Test: wake her, tear her loose at once, open the heart */
	void WakeUp();
	void StartTearLoose();
	void OpenHeart();

protected:

	virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override;
	virtual void BuildCrystals() override;
	virtual float GetStatusTextHeight() const override { return 430.0f * GetActorScale3D().Z; }
	virtual void OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags) override;
	virtual void TickBehavior(float DeltaSeconds) override;
	virtual void Die() override;
	virtual bool WantsDeathMotion() const override { return false; }
	virtual TArray<FVaelLootEntry> GetLoot() const override;

private:

	enum class EPhase : uint8 { Anchored, TearingLoose, Loose };
	enum class EAction : uint8 { None, Seed, Call, Stomp, Shards };

	/** lub-dub of the heart, 0..1.6, at a distance from it (cm) */
	float HeartBeat(float Distance) const;

	void BuildEyes();
	void BuildHeart();
	void BuildFetters();
	void BurstFetters();
	void UpdateEyes(float DeltaSeconds);
	void UpdateHeart(float DeltaSeconds);
	void TickTearLoose(float DeltaSeconds);
	void TickDeath(float DeltaSeconds);
	void TurnTowards(const FVector& Location, float DeltaSeconds);
	bool CanSee(const AActor* Other) const;

	void CastSeed();
	void CastCall();
	void CastStomp(const AActor* Target);
	void CastShards(const AActor* Target);
	int32 CountColony(int32* OutDaughters = nullptr) const;
	TArray<UStaticMesh*> KernerzMeshes() const;

	/** Share of her crystals that broke off */
	float BrokenShare() const;

	EPhase Phase = EPhase::Anchored;
	EAction Action = EAction::None;
	float ActionTime = 0.0f;
	bool bAwake = false;
	float PhaseTime = 0.0f;
	float SeedTimer = 3.0f;
	float CallTimer = 6.0f;
	float StompTimer = 4.0f;
	float ShardTimer = 6.0f;
	float BiteTimer = 0.0f;
	float HeartTimer = 8.0f;
	float HeartOpen = 0.0f;
	float BeatTime = 0.0f;
	float Flare = 0.0f;
	float DeathTime = -1.0f;
	float LastLookTime = -1.0f;
	bool bLooseNoticed = false;
	bool bHeartNoticed = false;
	int32 TotalCrystals = 0;

	/** Crystals in bands by their distance from the heart: one material per band, so the light wave runs outwards */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> BandMaterials;

	TArray<float> BandDistance;
	TArray<TPair<UStaticMeshComponent*, float>> CrystalsByHeart;
	int32 NextBurst = 0;
	float BurstTimer = 0.0f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> HeartLights;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> HeartGlows;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Fetters;

	struct FEye
	{
		UStaticMeshComponent* Ball = nullptr;
		UStaticMeshComponent* Core = nullptr;
		FVector Centre = FVector::ZeroVector;
		FVector Normal = FVector::UpVector;
		float Radius = 5.0f;
		FTransform Bone;
		FVector Gaze = FVector::ZeroVector;
	};

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> EyeParts;

	TArray<FEye> Eyes;
	float EyeTime = 0.0f;
	float EyeAnger = 0.0f;
	float EyeLife = 1.0f;
};

/**
 *  The colony of the Ameisenbau (night goal 29.11.): who lives at the places for enemies (VaelHoehleGegner) of L_Ameisenbau.
 *  - The place furthest north (largest X: the top row of Scripts/Data/Hoehlen/Ameisenbau.json, the great chamber) is the
 *    chamber of the Erzmutter: she, two daughters on guard and Kernerz workers around her.
 *  - Every other place: a group of workers at work (one ore of the Ameisenbau each), now and then an Ahnenpanzer among
 *    them; every third place an Erztochter of that ore guards the group.
 *  Kobolde may live at the same places (Treiber with their ants), so the colony keeps its own list of used places.
 */
struct FVaelAmeisenKolonie
{
	static void SpawnInCaves(UWorld* World, TFunctionRef<bool(const ATargetPoint*)> Take = [](const ATargetPoint*) { return true; },
		TArray<TWeakObjectPtr<AVaelCreature>>* Born = nullptr);
};
