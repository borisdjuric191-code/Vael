// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/VaelCombatStatics.h"
#include "Magic/VaelSpellEffects.h"
#include "VaelSpellProjectile.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UNiagaraSystem;
class UPointLightComponent;
class UProjectileMovementComponent;
class USphereComponent;
class AVaelWaterOrb;
class AVaelWaterWave;
class UVaelElementSource;
class UStaticMesh;
class UStaticMeshComponent;

/**
 *  A spell flying in a straight line. Hits the first enemy it touches and stops at walls; the ground and walls stop it on a small sphere,
 *  enemies are found by one as large as the spell.
 *  Placeholder look: a sphere in the color of its element, or the look its formula picks (EVaelProjectileLook).
 */
UCLASS()
class AVaelSpellProjectile : public AActor
{
	GENERATED_BODY()

private:

	/** Collision of the projectile */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USphereComponent> Collision;

	/** Finds the characters the spell touches, as large as the spell */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USphereComponent> HitArea;

	/** Placeholder look */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Moves the projectile */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UProjectileMovementComponent> Movement;

public:

	/** Constructor */
	AVaelSpellProjectile();

	/** Sets what the projectile does. Has to be called between deferred spawning and FinishSpawning. */
	void InitSpell(const FVaelSpellHit& InHit, float Speed, float Radius, float Lifetime, int32 Pierce, const FLinearColor& Color);

	/** Leaves a patch of the element on the ground where the projectile ends. Has to be called before FinishSpawning. */
	void SetImpactArea(EVaelElement Element, float Radius, float Lifetime, float DamagePerSecond, EVaelGroundEffect Effect = EVaelGroundEffect::None);

	/** Lets the projectile fly through walls, rocks and rock walls. Has to be called before FinishSpawning. */
	void SetPassesWalls();

	/** Gives the projectile its trail, impact effect and sound. Has to be called before FinishSpawning. */
	void SetEffects(const FVaelLoadedEffects& InEffects, UNiagaraSystem* InImpactAreaVisual = nullptr);

	/** Chooses the look of the projectile; it plays together with a trail effect. Has to be called before FinishSpawning. */
	void SetLook(EVaelProjectileLook InLook) { Look = InLook; }

	/** Mesh that flies as the projectile for the looks of the plant shots: the seed head of a Glutdistel, a stalk of the Windhalm.
	 *  Keeps its own material. Has to be called before FinishSpawning. */
	void SetLookMesh(UStaticMesh* InMesh) { LookMesh = InMesh; }

	/** Lets it split into a fan of shards the first time it flies into mist (Frostlanze) */
	void SetMistSplit();

	/** Whose water a projectile with the look of a ball of water is, null for the water of the mages. Has to be called before FinishSpawning. */
	void SetWaterSource(UVaelElementSource* InSource) { WaterSource = InSource; }

	/** Makes a plant shot of the Floromant felt (Boris 2026-11-04): a glowing halo with a light in the plant colour, a trail of
	 *  sparks and a clear burst where it hits. Strength 1 for a hand shot. Has to be called before FinishSpawning. */
	void SetPlantFeel(const FLinearColor& InColor, float InStrength) { PlantFeelColor = InColor; PlantFeelStrength = InStrength; }

	/** Lets the ball of water water the plants within the radius where it bursts (Taublatt), with the amount of water. Before FinishSpawning. */
	void SetWatersPlants(float Radius, float Amount) { WaterPlantsRadius = Radius; WaterPlantsAmount = Amount; }

	/** The farther it has flown, the harder it hits: + share of the damage per metre, at most double (Windhalm, 2026-12-17) */
	void SetDistanceBonus(float PerMetre) { DistanceBonus = PerMetre; }

	/** Makes the projectile burst where its flight ends, hitting everyone around. Has to be called before FinishSpawning. */
	void SetExplosion(const FVaelSpellHit& InExplosionHit, float Radius);

	/** Spawns a projectile of the default class flying in a horizontal direction, for attacks of creatures. A fire radius above 0 leaves a fire where it ends.
	 *  With a water source it flies as a ball of water of that source. */
	static AVaelSpellProjectile* Launch(APawn* Attacker, const FVector& Location, const FVector& Direction, const FVaelSpellHit& InHit, float Speed, float Radius, float Lifetime, const FLinearColor& Color, float FireRadius = 0.0f, float FireLifetime = 0.0f, float FireDamagePerSecond = 0.0f, UVaelElementSource* InWaterSource = nullptr,
		EVaelProjectileLook InLook = EVaelProjectileLook::Sphere);

	/** Update */
	virtual void Tick(float DeltaSeconds) override;

	/** Ends the flight when the lifetime is over */
	virtual void LifeSpanExpired() override;

	/** Lets the projectile steer towards a target with an acceleration in cm/s². Has to be called before FinishSpawning. */
	void SetHomingTarget(AActor* Target, float Acceleration);

	/** Stops the projectile where it is, as if it hit a wall, for example on a stone of a Steinkreis */
	void Block() { EndFlight(true); }

protected:

	/** Starts the trail */
	virtual void BeginPlay() override;

	/** Takes the ball of water along */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Called when the projectile touches something it can pass through, like a character */
	UFUNCTION()
	void OnOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/** Called when the projectile runs into a wall */
	UFUNCTION()
	void OnStopped(const FHitResult& ImpactResult);

	/** What the projectile does to its target */
	FVaelSpellHit Hit;

	float DistanceBonus = 0.0f;
	FVector StartLocation = FVector::ZeroVector;

	/** Enemies the projectile has already hit */
	TSet<TWeakObjectPtr<AActor>> HitActors;

	/** Number of enemies the projectile can still fly through */
	int32 RemainingPierce = 0;

private:

	/** Destroys the projectile, bursts and leaves the impact area, if it has them */
	void EndFlight(bool bHitSomething);

	/** Hits everyone the caster may hurt within the explosion radius */
	void Explode();

	/** What the burst does to each target, only used while the explosion radius is above 0 */
	FVaelSpellHit ExplosionHit;

	/** Radius of the burst, 0 for none */
	float ExplosionRadius = 0.0f;

	/** Element of the patch left on the ground */
	EVaelElement ImpactElement = EVaelElement::Fire;

	/** Radius of the patch left on the ground, 0 for none */
	float ImpactRadius = 0.0f;

	/** Seconds the patch lasts */
	float ImpactLifetime = 0.0f;

	/** Damage per second of the patch to the enemies of the instigator */
	float ImpactDamagePerSecond = 0.0f;

	/** What the patch does to enemies standing in it */
	EVaelGroundEffect ImpactEffect = EVaelGroundEffect::None;

	/** Trail, impact effect and sound */
	UPROPERTY(Transient)
	FVaelLoadedEffects Effects;

	/** True while it may still split in mist */
	bool bMistSplit = false;

	/** Splits into the fan of shards: it flies on as the middle one, the others start beside it */
	void SplitInMist();

	/** Own look of the patch left on the ground, null for the one from the magic settings */
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> ImpactAreaVisual;

	/** Builds the look of the projectile from glowing spheres: the spark or the ball of water */
	void BuildLook();

	/** Lets the projectile fly as the ball of water of the water kit. Returns false if the kit is missing, then the look of glowing spheres stays. */
	bool SpawnWaterOrb();

	/** The ball of water disappears and bursts where the flight ends, in the color of its source */
	void BurstWaterOrb(bool bHitSomething);

	/** Whose water the ball is, null for the water of the mages */
	UPROPERTY(Transient)
	TObjectPtr<UVaelElementSource> WaterSource;

	/** Radius in cm and amount of the watering where the ball bursts, 0 for none */
	float WaterPlantsRadius = 0.0f;
	float WaterPlantsAmount = 0.0f;

	/** Ball of water of the water kit flying along, null while the projectile has another look */
	UPROPERTY(Transient)
	TObjectPtr<AVaelWaterOrb> WaterOrb;

	/** Adds a sphere to the look. Loose pieces are shed later and then move on their own. */
	UStaticMeshComponent* AddLookShape(UMaterialInterface* Material, const FLinearColor& ShapeColor, float Glow, float Rim = 0.0f, bool bLoose = false, UStaticMesh* OwnMesh = nullptr);

	/** Adds the light of the look */
	void AddLookLight(const FLinearColor& LightColor, float Intensity);

	/** Moves the look: the flying shapes, the loose pieces, and what plays out after the flight */
	void AnimateLook(float DeltaSeconds);

	/** Aim help for what the players shoot (Boris 2026-11-27: "wenn wir Gegner beschiessen, soll das auch treffen"): picks the enemy
	 *  in a narrow cone ahead, leads it (fliers included, in height too) and follows it gently while it stays in the line of fire */
	void TickAimAssist(float DeltaSeconds);
	TWeakObjectPtr<AActor> AssistTarget;
	bool bAssistChecked = false;
	float AssistAge = 0.0f;
	void AnimateSpark(float Time, float DeltaSeconds);
	void AnimateFireball(float Time, float DeltaSeconds);
	void AnimateWaterOrb(float Time);
	void AnimateWaterBurst();
	void AnimateRock(float Time, float DeltaSeconds);
	void AnimateIceLance(float Time, float DeltaSeconds);
	void AnimateLavaBall(float Time, float DeltaSeconds);
	void AnimateLavaBurst();
	void AnimateMarkShard(float Time, float DeltaSeconds);
	void AnimateFireRoller(float Time, float DeltaSeconds);
	void AnimateNidBlob(float Time, float DeltaSeconds);
	void AnimateTidalWave(float Time, float DeltaSeconds);
	void AnimateThistleSeed(float Time, float DeltaSeconds);
	void AnimateGrassDart(float Time, float DeltaSeconds);

	/** Mesh of the plant shot, null for the other looks */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LookMesh;

	/** Streak of ash (or embers) behind a grass dart, its index, and the shimmer of the air at its point */
	UPROPERTY(Transient)
	TObjectPtr<class UVaelWindStreaksComponent> ShotStreak;

	int32 ShotStreakIndex = INDEX_NONE;

	UPROPERTY(Transient)
	TObjectPtr<class UVaelCloudCardsComponent> ShotShimmer;

	/** Height of the ground below the projectile, relative to it, in cm */
	float GetFootHeight() const;

	/** Seconds until a tidal wave splashes again at its foot */
	float NextSplashCountdown = 0.0f;

	/** Adds a cone to the look, pointed like a crystal */
	UStaticMeshComponent* AddLookCone(UMaterialInterface* Material, const FLinearColor& ShapeColor, float Glow, float Rim = 0.0f, bool bLoose = false);

	/** Lays a cone of the look from its base towards its point, in the space of the projectile */
	static void PlaceCone(UStaticMeshComponent* Cone, const FVector& Base, const FVector& Direction, float Length, float Width);

	/** Throws a few pieces off where the projectile flies through an enemy */
	void ShedOnPierce(const FVector& Location);
	/** Lets go of the next loose piece at a place with a speed */
	void ShedPiece(const FVector& Location, const FVector& Velocity);

	/** Ends the flight but keeps the projectile for a moment: embers glow out, water bursts */
	void BeginAfterglow(bool bHitSomething);

	/** Own look of the projectile, shown together with the trail effect */
	EVaelProjectileLook Look = EVaelProjectileLook::Sphere;

	/** Color of the element */
	FLinearColor SpellColor = FLinearColor::White;

	/** Radius of the spell in cm: how far it reaches and how large it looks */
	float SpellRadius = 30.0f;

	/** Shapes of the look that fly along, in the order the look builds them */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> LookShapes;

	/** True once the tidal wave rolls as one wall in the water of the water kit instead of its pieces */
	bool bKitWaterWave = false;

	/** The breaking wave the Flutwelle shows instead of its pieces; it crashes on its own when the spell ends */
	TWeakObjectPtr<AVaelWaterWave> RealWave;

	/** Embers or drops; each one moves on its own once it has been shed */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> LoosePieces;

	/** Light of the look */
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> LookLight;

	/** Living flames of the fire kit that lick backwards from a burning projectile, like the Funke */
	UPROPERTY(Transient)
	TObjectPtr<class UVaelFireComponent> TrailFlames;

	/** A body of flames that lick out all around a ball of fire, like the Feuerball */
	UPROPERTY(Transient)
	TObjectPtr<class UVaelFireComponent> BallFlames;

	/** Where it was stopped, to light a fire on the ground or on the wall it hit */
	FHitResult StopHit;
	bool bHasStopHit = false;

	/** A burning projectile leaves a little fire where it hits: on the ground, or on a wall rising up from the scorch mark */
	void LightImpactFire();

	/** Engine cone for the crystals of the look */
	UPROPERTY()
	TObjectPtr<UStaticMesh> ConeMesh;

	/** Material of the ring of spray, to let it fade */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BurstMaterial;

	/** Speed of each loose piece and seconds since it was shed; an age below 0 means it waits */
	TArray<FVector> LooseVelocities;
	TArray<float> LooseAges;

	/** How the loose pieces of this look behave: size as scale of the engine sphere, seconds they last, fall in cm/s², slowing by the air, flicker */
	float LooseSize = 0.05f;
	float LooseLifetime = 0.5f;
	float LooseGravity = 500.0f;
	float LooseDrag = 2.0f;
	bool bLooseFlicker = false;

	/** True if the loose pieces tumble, like pebbles */
	bool bLooseTumble = false;

	/** Size of each loose piece where they differ, like pebbles among sand; empty if all share LooseSize */
	TArray<float> LoosePieceSizes;

	/** True if the stone is made of the rock mesh, false while spheres stand in for it */
	bool bRealRock = false;

	/** Seconds until the next piece is shed in flight, and which one it will be */
	float NextShedCountdown = 0.0f;
	int32 NextLoosePiece = 0;

	/** Brightness of the light before flicker and flash, in candela */
	float LookLightIntensity = 0.0f;

	/** The plant feel (SetPlantFeel): colour, strength (0 = none) and the time to the next spark of the trail */
	FLinearColor PlantFeelColor = FLinearColor::White;
	float PlantFeelStrength = 0.0f;
	float PlantTrailCountdown = 0.0f;

	/** Halo, light, trail and burst of the plant feel */
	void StartPlantFeel();
	void TickPlantFeel(float DeltaSeconds);
	void BurstPlantFeel();

	/** True once the flight is over and only the afterglow plays, and seconds since then */
	bool bFlightEnded = false;
	float AfterglowTime = 0.0f;

	/** True if the ball of water burst on something instead of running out in the air */
	bool bBurst = false;
};
