// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DeveloperSettings.h"
#include "GameFramework/Actor.h"
#include "Magic/VaelElementTypes.h"
#include "VaelMaden.generated.h"

class AVaelCharacter;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USkeletalMeshComponent;
class USkinnedMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 *  The maggots of the Eisenschlund (Docs/Eisenschlund_Erze_Pflanzen_Wesen.md, decided by Boris and team 13.11.2026):
 *  they infest on their own, enemies and players alike; only slime and maggots together make an elite (the Madenwirt).
 *  On a player: the body jerks and actions go wrong, aim drifts, healing works worse, and a small damage grows with
 *  their number. A dodge shakes some off, water washes them all off (also a friend's water), a potion cleans.
 *  Weakness: water.
 */
UCLASS(config = Game, defaultconfig, meta = (DisplayName = "Vael Maden"))
class UVaelMadenSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	UVaelMadenSettings();

	static const UVaelMadenSettings* Get() { return GetDefault<UVaelMadenSettings>(); }

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** One maggot, 10 cm long along +X (Tools/Maden/made_modell.py, Scripts/BuildMaden.py) */
	UPROPERTY(config, EditAnywhere, Category="Look")
	TSoftObjectPtr<UStaticMesh> MaggotMesh;

	/** A maggot of the engulfing mass, 16 cm long along +X (Tools/Maden/wurm_modell.py: the maggot drawn out, white-yellow), and
	 *  the crawling crust over the body */
	UPROPERTY(config, EditAnywhere, Category="Look")
	TSoftObjectPtr<UStaticMesh> StrandMesh;

	UPROPERTY(config, EditAnywhere, Category="Look")
	TSoftObjectPtr<UMaterialInterface> CrustMaterial;

	/** Strands per bone sleeve for each metre of bone and each 10 cm of its radius */
	UPROPERTY(config, EditAnywhere, Category="Look", meta = (ClampMin = 1))
	float StrandDensity = 62.0f;

	/** Most maggots on one player, so it never gets hopeless */
	UPROPERTY(config, EditAnywhere, Category="Player", meta = (ClampMin = 1))
	int32 MaxOnPlayer = 12;

	/** Chance per maggot that an action goes wrong (the body jerks), and the most it can get */
	UPROPERTY(config, EditAnywhere, Category="Player", meta = (ClampMin = 0, ClampMax = 1))
	float MisfirePerMaggot = 0.02f;

	UPROPERTY(config, EditAnywhere, Category="Player", meta = (ClampMin = 0, ClampMax = 1))
	float MaxMisfire = 0.25f;

	/** Degrees the steps and aim drift per maggot */
	UPROPERTY(config, EditAnywhere, Category="Player", meta = (ClampMin = 0))
	float DriftPerMaggot = 2.5f;

	/** Healing lost per maggot, and the least share of healing that still works */
	UPROPERTY(config, EditAnywhere, Category="Player", meta = (ClampMin = 0, ClampMax = 1))
	float HealLossPerMaggot = 0.05f;

	UPROPERTY(config, EditAnywhere, Category="Player", meta = (ClampMin = 0, ClampMax = 1))
	float MinHealShare = 0.4f;

	/** Damage per second each maggot gnaws */
	UPROPERTY(config, EditAnywhere, Category="Player", meta = (ClampMin = 0))
	float DamagePerMaggotPerSecond = 0.25f;

	/** Share of the maggots a dodge shakes off */
	UPROPERTY(config, EditAnywhere, Category="Player", meta = (ClampMin = 0, ClampMax = 1))
	float DodgeShedShare = 0.5f;

	/** Length of a maggot on a player in cm, and how far out from the bare body they sit (1 = on the skin; players wear robes) */
	UPROPERTY(config, EditAnywhere, Category="Player", meta = (ClampMin = 0.5))
	float MaggotLength = 11.0f;

	UPROPERTY(config, EditAnywhere, Category="Player", meta = (ClampMin = 0.5))
	float PlayerSurface = 1.85f;

	/** A crawling heap of maggots: speed, how close it must come to jump on, how far it smells a player, how long it lives */
	UPROPERTY(config, EditAnywhere, Category="Swarm", meta = (ClampMin = 10))
	float SwarmSpeed = 230.0f;

	UPROPERTY(config, EditAnywhere, Category="Swarm", meta = (ClampMin = 10))
	float SwarmReach = 80.0f;

	UPROPERTY(config, EditAnywhere, Category="Swarm", meta = (ClampMin = 100))
	float SwarmSmell = 1800.0f;

	UPROPERTY(config, EditAnywhere, Category="Swarm", meta = (ClampMin = 1))
	float SwarmLife = 45.0f;

	/** Madenwirt: maggot armour as a share of its health, how much of a hit the armour takes, how much of the armour has
	 *  to be torn off before a heap falls, and how many maggots fall then */
	UPROPERTY(config, EditAnywhere, Category="Host", meta = (ClampMin = 0))
	float HostArmourShare = 0.8f;

	UPROPERTY(config, EditAnywhere, Category="Host", meta = (ClampMin = 0, ClampMax = 1))
	float HostArmourTakes = 0.65f;

	UPROPERTY(config, EditAnywhere, Category="Host", meta = (ClampMin = 0.05, ClampMax = 1))
	float ShedEveryShare = 0.25f;

	UPROPERTY(config, EditAnywhere, Category="Host", meta = (ClampMin = 1))
	int32 MaggotsPerShed = 4;

	/** cm a strand of maggots adds to its blows */
	UPROPERTY(config, EditAnywhere, Category="Host", meta = (ClampMin = 0))
	float HostReachBonus = 170.0f;

	/** Maggots on its body while the armour is whole, and their length in cm */
	UPROPERTY(config, EditAnywhere, Category="Host", meta = (ClampMin = 0))
	int32 HostCoatMaggots = 90;

	UPROPERTY(config, EditAnywhere, Category="Host", meta = (ClampMin = 0.5))
	float HostMaggotLength = 9.0f;

	/** Attacked, the maggots ball into a shield before its chest for some seconds (it blocks shots from the front); then
	 *  they need a while */
	UPROPERTY(config, EditAnywhere, Category="Host", meta = (ClampMin = 0))
	float ShieldSeconds = 2.5f;

	UPROPERTY(config, EditAnywhere, Category="Host", meta = (ClampMin = 0))
	float ShieldCooldown = 7.0f;

	/** Chance that a place of the Schleimgaenger in the caves has a maggot nest in a severed ant head on a wall nearby */
	UPROPERTY(config, EditAnywhere, Category="Host", meta = (ClampMin = 0, ClampMax = 1))
	float NestChance = 0.3f;

	/** Chance that a place of the Schleimgaenger in the caves also has a Madenhund (four legs, made only of maggots) */
	UPROPERTY(config, EditAnywhere, Category="Host", meta = (ClampMin = 0, ClampMax = 1))
	float HoundChance = 0.06f;

	/** Chance that a worker ant of a colony is taken over by the mass (Madenameise) */
	UPROPERTY(config, EditAnywhere, Category="Host", meta = (ClampMin = 0, ClampMax = 1))
	float AntChance = 0.1f;

	/** Chance that a Schleimgaenger in the caves is a Madenwirt */
	UPROPERTY(config, EditAnywhere, Category="Host", meta = (ClampMin = 0, ClampMax = 1))
	float HostChance = 0.12f;

	/** Maggots a blow of the Madenwirt leaves on a player */
	UPROPERTY(config, EditAnywhere, Category="Host", meta = (ClampMin = 0))
	int32 MaggotsPerBlow = 2;
};

/** The maggots on one player: they wriggle on the body, gnaw, make it jerk */
UCLASS()
class UVaelMadenBefall : public UActorComponent
{
	GENERATED_BODY()

public:

	UVaelMadenBefall();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void OnUnregister() override;

	int32 GetCount() const { return Shown.Num(); }

	/** More maggots crawl on (up to the most allowed) */
	void Add(int32 Count);

	/** Some come off: shaken off (they fall and crawl away) or washed off (they die) */
	void Remove(int32 Count, bool bWashed);

private:

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Shown;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Trunk;

	float DamageCredit = 0.0f;
};

/** Static helpers of the maggots, used by the player controller, the combat statics and the creatures */
UCLASS()
class UVaelMaden : public UObject
{
	GENERATED_BODY()

public:

	/** Maggots crawl on a player */
	static void Infest(AActor* Attacker, AVaelCharacter* Player, int32 Count);

	static int32 GetCount(const AActor* Target);

	/** Now and then the body jerks and an action is lost: true then */
	static bool Resists(AActor* Player);

	/** Degrees the steps drift */
	static float GetDrift(const AActor* Player, float Time);

	/** Share of a healing that works */
	static float GetHealShare(const AActor* Target);

	/** A dodge shakes some off */
	static void ShakeOff(AActor* Player);

	/** Water or a potion: all off; true if there were any */
	static bool WashOff(AActor* Target);

	/** A crawling heap of maggots at a place */
	static class AVaelMadenSchwarm* SpawnSwarm(UWorld* World, const FVector& Location, int32 Count, const FVector& Fling = FVector::ZeroVector);

	/** Sticks maggots on the trunk and limbs of a mannequin-boned body; they wriggle by their material */
	static void AttachMaggots(USkeletalMeshComponent* Body, int32 Wanted, float Length, TArray<TObjectPtr<UStaticMeshComponent>>& Maggots, float Surface = 0.95f, bool bUpperOnly = false);

	/** The visible body of a character that carries the trunk (the MetaHuman hanging on a player, or its own mesh) */
	static USkeletalMeshComponent* FindTrunk(AActor* Actor);
};

/**
 *  A heap of maggots fallen from a Madenwirt or shaken off: it crawls over the ground to the closest player and climbs on.
 *  They don't die when they fall; spells do kill them (water washes them away, everything else squashes them).
 */
UCLASS()
class AVaelMadenSchwarm : public AActor
{
	GENERATED_BODY()

public:

	AVaelMadenSchwarm();

	virtual void Tick(float DeltaSeconds) override;

	void SetCount(int32 InCount);

	/** Spells that hit the ground near a heap kill it */
	static void NotifySpellImpact(const UWorld* World, const FVector& Location, float Radius, EVaelElement Element);

protected:

	virtual void BeginPlay() override;

private:

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UInstancedStaticMeshComponent> Maggots;

	TArray<FVector> Offsets;
	int32 Count = 4;
	float Age = 0.0f;
	FVector Velocity = FVector::ZeroVector;
};

/**
 *  The maggot mass that engulfs a whole body (night goal 02.12.2026 after Boris' reference for how it moves: it covers the
 *  body completely and flows like a liquid; Boris 02.12.2026: the maggots stay white-yellow, a little drawn out, and the mass
 *  moves fast). Works on any skinned body from its skeleton: every bone gets a sleeve of maggots around it (thicker on the
 *  trunk, some hanging down), an overlay crust of crawling maggots fills the gaps, two red eyes glow at the head. It grows in, thins out as its armour is torn and is washed off by water.
 *  The armour is the maggots' own: it takes part of every hit; every share of it torn off falls as a crawling heap.
 */
UCLASS()
class UVaelMadenHuelle : public UActorComponent
{
	GENERATED_BODY()

public:

	UVaelMadenHuelle();

	/** Covers the body; Thickness scales the strands, ArmourHealth is the armour in health points */
	void Engulf(USkinnedMeshComponent* InBody, float Thickness, float ArmourHealth, float ReachShare = 0.12f, float DensityScale = 1.0f);

	bool HasArmour() const { return Armour > 0.0f; }
	float GetArmourShare() const { return MaxArmour > 0.0f ? Armour / MaxArmour : 0.0f; }

	/** Share of a hit the armour takes while it holds */
	float GetAbsorbedShare() const;

	/** A hit that got through (after the armour took its share): tears the armour, heaps fall */
	void TakeHit(float DamageThrough);

	/** Water: the mass is washed off */
	void WashOff();

	/** The rest crawls away when the body dies */
	void ReleaseOnDeath();

	/** Glowing eyes of the mass, at the head */
	FVector GetHeadLocation() const;

	/** The heart of the mass, in the chest: the maggots spring from it like a fountain, run down the body, drop off, crawl
	 *  back over the ground and climb in at the feet (Boris 02.12.2026) */
	FVector GetHeartLocation() const;

	/** The ground under the body */
	FVector GetGroundLocation() const;

	/** The maggots gather for a blow (0-1): the fountain springs higher and heavier, the cycle runs faster */
	void SetGather(float InGather) { Gather = FMath::Clamp(InGather, 0.0f, 1.0f); }

	/** A step or a blow shakes the mass; it sloshes after it (cm/s) */
	void Jolt(const FVector& Impulse) { SloshVelocity += Impulse; }

	/** How far the mass lags behind the body right now (cm, world) */
	FVector GetSlosh() const { return Slosh; }

	/** A solid core of the mass (a sphere with the crawling crust) that closes the gaps between the maggots of a shape */
	static UStaticMeshComponent* MakeCore(AActor* Owner, USceneComponent* Parent, bool bAbsolute);

	USkinnedMeshComponent* GetBody() const { return Body; }

	/** Adds an instanced swarm of maggots of the mass to the owner (for clubs, shields, maws) */
	static UInstancedStaticMeshComponent* MakeWorms(AActor* Owner, USceneComponent* Parent, FName Socket, int32 Count, bool bAbsolute);

	/** The mass pours like a liquid: every maggot of Worms streams from Source (world, scattered by Spread cm) to its place in
	 *  Full as Share goes from 0 to 1, each a little earlier or later than the others; at 0 they lie heaped at Source */
	static void Flow(UInstancedStaticMeshComponent* Worms, const TArray<FTransform>& Full, const FVector& Source, float Share, float Spread);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void OnUnregister() override;

private:

	void ShowShare(float Share);
	void Shed(int32 Count);
	void TickSlosh(float DeltaTime);
	void TickCycle(float DeltaTime);

	/** The maggots of the cycle from the heart down and back again */
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Cycle;

	/** A solid core inside each sleeve (an ellipsoid along the bone with the crawling crust): the body is one full mass,
	 *  no bones or ribs show through; and its full scale */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> BoneCores;

	TArray<FVector> BoneCoreScales;

	/** The bone each sleeve hangs on (they slosh around it) */
	TArray<FName> SleeveBones;
	FName HeartBone;
	FVector Slosh = FVector::ZeroVector;
	FVector SloshVelocity = FVector::ZeroVector;
	FVector LastLocation = FVector::ZeroVector;
	FVector LastVelocity = FVector::ZeroVector;
	bool bHasLast = false;
	float Gather = 0.0f;
	float CycleTime = 0.0f;
	float BodyRadius = 25.0f;

	UPROPERTY(Transient)
	TObjectPtr<USkinnedMeshComponent> Body;

	/** One sleeve of strands per bone */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Sleeves;

	/** Each sleeve's strands in full, and the scale they show at */
	TArray<TArray<FTransform>> Full;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Crust;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Eyes;

	FName HeadBone;
	float Armour = 0.0f;
	float MaxArmour = 0.0f;
	float ArmourSinceShed = 0.0f;
	float Grown = 0.0f;
	float Shown = -1.0f;
	float Wanted = 1.0f;
};
