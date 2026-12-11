// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Combat/VaelCharacterBase.h"
#include "Items/VaelMaterial.h"
#include "Magic/VaelElementTypes.h"
#include "Creatures/VaelDeathMotion.h"
#include "VaelCreature.generated.h"

class AVaelCharacter;
class UMaterialInstanceDynamic;
class UPoseableMeshComponent;
class UStaticMeshComponent;
class UVaelLegIKComponent;
class UVaelCreatureData;
class AVaelCreature;

DECLARE_MULTICAST_DELEGATE_OneParam(FVaelOnCreatureDied, AVaelCreature* /*Creature*/);

/**
 *  Base of every hostile creature. Reads its values from a creature data asset,
 *  moves with simple steering towards its targets (no navigation mesh needed yet) and dies at zero health.
 *  Subclasses implement their behavior in TickBehavior, which only runs while the creature is free to act.
 */
UCLASS(Abstract)
class AVaelCreature : public AVaelCharacterBase
{
	GENERATED_BODY()

private:

	/** Placeholder look, sized to the collision capsule */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> Body;

protected:

	/** Values of this kind of creature. Empty: the defaults of the data class of the creature, which are the prototype values. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Creature")
	TObjectPtr<UVaelCreatureData> CreatureData;

	float BrokenAttackScale = 1.0f;

	/** Until when it is silenced (world seconds), and the share of its damage meanwhile */
	float SilenceEndTime = -1.0f;
	float SilenceScale = 1.0f;

	/** Debug help: shows name, health and conditions as text above the creature once it is hurt */
	UPROPERTY(EditAnywhere, Category="Appearance")
	bool bShowStatusText = false;

	/** Seconds the body lights up after a hit */
	UPROPERTY(EditAnywhere, Category="Appearance", meta = (ClampMin = 0))
	float HitFlashDuration = 0.12f;

	/** Seconds a dead creature stays visible */
	UPROPERTY(EditAnywhere, Category="Appearance", meta = (ClampMin = 0))
	float CorpseDuration = 0.6f;

	/** Vector parameter that colors the placeholder body */
	UPROPERTY(EditAnywhere, Category="Appearance")
	FName BodyColorParameter = TEXT("Color");

public:

	/** Heat it gives off into the air every second while alive (UVaelAtmosphere): enough of it lets a weather break out, like a thermal over a nest of Glutkriecher */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Creature", meta = (ClampMin = 0))
	float AirHeatPerSecond = 0.0f;

	/** Its heat is this many times as strong in the deep night (the Glutkönigin grows restless) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Creature", meta = (ClampMin = 0))
	float NightAirHeatScale = 1.0f;

	/** Constructor */
	AVaelCreature();

	/** Applies the creature data to collision, attributes and movement */
	virtual void PostInitializeComponents() override;

	/** Initialization */
	virtual void BeginPlay() override;

	/** Update */
	virtual void Tick(float DeltaSeconds) override;

	/** Spawns the creature described by the data on the ground at the given location. Returns null if it can't be spawned. A level makes it belong there, so it goes away when that part of an open world unloads. */
	static AVaelCreature* SpawnCreature(UWorld* World, UVaelCreatureData* Data, const FVector& GroundLocation, const FRotator& Rotation = FRotator::ZeroRotator, ULevel* Level = nullptr,
		TFunction<void(AVaelCreature*)> BeforeBeginPlay = nullptr);

	/** True for creatures the level itself brought, by a spawner; only their death is remembered by the save game */
	bool bOfTheLevel = false;

	/** Raises the creature that fell last near the location, at most a few seconds ago, to fight for the caster for some seconds, like the Markgeburt. Returns null if nobody fell there. */
	static AVaelCreature* RaiseFallen(APawn* Caster, const FVector& Location, float Lifetime);

	/** True while it fights for the players after being raised */
	virtual bool IsOnPlayerSide() const override { return bServant; }

	/** Finds the ground below a location. Returns false if there is none within a few meters. */
	static bool FindGround(const UWorld* World, const FVector& Location, FVector& OutGroundLocation);

	/** Returns the values of this creature */
	const UVaelCreatureData* GetCreatureData() const { return ActiveData.Get(); }

	/** Name shown to the players */
	UFUNCTION(BlueprintPure, Category="Creature")
	FText GetCreatureName() const;

	/** True once the creature has died */
	UFUNCTION(BlueprintPure, Category="Creature")
	bool IsDead() const { return bDead; }

	/** The last blow it took (where from, element, damage) */
	const FVaelKillingBlow& GetLastBlow() const { return LastBlow; }

	/** False for creatures that lie down their own way (no UVaelDeathMotion) */
	bool UsesDeathMotion() const { return WantsDeathMotion(); }

	/** Entry of the compendium this creature is researched under, none for people */
	FName GetCompendiumId() const;

	//~Begin AVaelCharacterBase
	virtual bool IsDefeated() const override { return bDead; }
	virtual float GetIncomingDamageMultiplier(const FGameplayTagContainer& DamageTags) const override;
	virtual bool CanReceiveStatus(EVaelStatus Status) const override;
	virtual void ApplyKnockback(const FVector& Direction, float Speed) override;
	virtual void ApplyStun(float Duration) override;
	virtual void ApplyPull(const FVector& Location, float Speed, float DeltaSeconds) override;
	virtual void ApplyBlind(float Duration) override;
	virtual void ApplySleep(float Duration) override;
	virtual bool IsAsleep() const override;
	//~End AVaelCharacterBase

	/** True while the auto aim must pass it by, like a lynx lying hidden in ambush */
	virtual bool IsHiddenFromAim() const { return false; }

	/** True for creatures too big or heavy to be yanked by a lasso (bosses, whatever stands firm against pulls): she flies to them instead */
	bool IsHeavy() const;

	/** Lets it follow a fairy (or the whistle of the engineer) to a place for some seconds instead of fighting, at this share of its speed */
	void LureTo(AActor* Attacker, const FVector& Place, float Seconds, float SpeedScale = 0.7f);

	/** True while the creature is a boss in a running fight; the HUD then shows its health at the top */
	virtual bool IsBossFightActive() const { return false; }

	/** True for creatures that lie in wait instead of walking up: the encounter director puts them right on the group's way */
	virtual bool IsAmbusher() const { return false; }

	/**
	 *  Called by the encounter director a few times a second for the creatures it sent, so packs come for the players
	 *  instead of idling beside their way (Boris 2026-10-28). By default home moves to the group: whoever has no target
	 *  walks there and notices the players on the way. Ambushers wake when the group comes near enough instead.
	 */
	virtual void ProwlTowards(const FVector& GroupCentre, float GroupDistance) { HomeLocation = GroupCentre; }

	/** True for a stronger version sent by a corrupted region */
	UFUNCTION(BlueprintPure, Category="Creature")
	bool IsMarked() const { return bMarked; }

	/** Elite: tougher, hits harder, drops more, marked on screen */
	bool IsElite() const { return bElite; }

	/** Makes it an elite (once): health grows by the elite multiplier, kept as a share of the new maximum */
	void SetElite();

	/** Makes the creature stronger than its kind, farther from the start of the world: health and damage times the strength (1 = as made) */
	void SetStrength(float InStrength);

	float GetStrength() const { return Strength; }

	/** Lets the creature stumble after a hit: it stops acting for a moment and its body tips over. Bosses barely stagger. */
	void Stagger(float Duration);

	/** Makes the creature a marked one: more health, more damage, tinted by the Mark */
	void SetMarked();

	virtual float GetOutgoingDamageMultiplier() const override;

	/** A broken head (the engineer's part breaking): the creature hits weaker from then on */
	void BreakAttack(float Scale) { BrokenAttackScale = FMath::Min(BrokenAttackScale, Scale); }

	/** Silenced by a Schweigedorn: its blows deal only the share for the seconds */
	void Silence(float Seconds, float Scale);
	bool IsSilenced() const;

	/** Height above the actor at which the HUD shows the health bar */
	float GetHealthBarHeight() const { return GetStatusTextHeight(); }

	/** Called when the creature dies */
	FVaelOnCreatureDied OnDied;

protected:

	/** Data class used when no data asset is set */
	virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const;

	/** Behavior of the creature. Only called while it is alive, not frozen and not stunned. */
	virtual void TickBehavior(float DeltaSeconds) {}

	/** Height of the status text above the actor */
	virtual float GetStatusTextHeight() const;

	/** True if the status text is shown even at full health */
	virtual bool AlwaysShowStatusText() const { return false; }

	/** Reacts to damage and dies at zero health */
	virtual void OnHealthChanged(float OldValue, float NewValue) override;

	/** Kills the creature: stops it, teaches its formula and removes it after a moment */
	virtual void Die();

	/** Every creature tick gets at most a tenth of a second: after a long pause (held far away, a hitch) the procedural bodies,
	 *  springs and legs exploded with one giant step (2026-11-28: crystals of an ant 20 000 km away) */
	virtual void TickActor(float DeltaTime, ELevelTick TickType, FActorTickFunction& ThisTickFunction) override;

	/** True if the creature plays a death clip of its own: the death motion then leaves its pose alone */
	virtual bool HasOwnDeathClip() const { return false; }

	/** False for creatures that get up again or vanish their own way: no death motion (UVaelDeathMotion) for them */
	virtual bool WantsDeathMotion() const { return true; }

	/** Gives every player their copy of the dropped materials and leaves health and mana orbs on the ground */
	void DropLoot();

	/** Materials it drops: those of its data; a creature with more than one form may drop others */
	virtual TArray<FVaelLootEntry> GetLoot() const;

	/** Returns the creature data as its subclass. Never null after PostInitializeComponents. */
	template <typename DataType>
	const DataType* GetData() const { return CastChecked<DataType>(ActiveData.Get()); }

	/** Returns what the creature goes for: a golem of a mage drawing it in, else the closest player who isn't down and can be seen; null if none is within the distance */
	virtual AActor* FindTarget(float MaxDistance, float* OutDistance = nullptr) const;

	/** How far it notices players right now against its usual range, from its data: by day and by night */
	float GetTimeOfDayAwareness() const;

	/** Calls the function for every player in the level who isn't down */
	void ForEachActivePlayer(TFunctionRef<void(AVaelCharacter*)> Function) const;

	/** Horizontal distance to another actor; on another level (height difference over 2.5 m) the straight distance */
	float GetDistanceTo2D(const AActor* Other) const;

	/** Walks or flies in a horizontal direction at the given speed in cm/s */
	virtual void MoveInDirection(const FVector& Direction, float Speed);

	/** Walks or flies towards a location at the given speed in cm/s */
	void MoveTowards(const FVector& Location, float Speed);

	/** Turns the creature towards a location right away */
	void FaceTowards(const FVector& Location);

	/** Start of a projectile: at chest height of a player, the distance in front of the edge of the capsule */
	FVector GetAttackLocation(const FVector& Direction, float DistanceBeyondCapsule = 20.0f) const;

	/** Hurts a player with an attack of the creature. Returns false if the player can't be hurt right now, for example while dodging. */
	bool HitPlayer(AActor* Target, float Damage, EVaelElement Element);

	/** Teaches the players the formula made of the elements, if it exists and isn't known yet. Returns true if it was learned. */
	bool TeachFormula(TConstArrayView<EVaelElement> Elements, const FText& Reason) const;

	/** Keeps the creature from acting for some seconds */
	void Stun(float Duration);

	/** True while the creature is blinded by steam or a sandstorm, or has just left it: it can't see and doesn't start attacks */
	bool IsBlinded() const;

	/** Sets the color the body shows outside of hit flashes */
	void SetBodyColor(const FLinearColor& Color);

	/** Returns a random number between X and Y of the range */
	static float RandomInRange(const FVector2D& Range) { return FMath::FRandRange(Range.X, Range.Y); }

	/** Placeholder body */
	UStaticMeshComponent* GetBody() const { return Body.Get(); }

	/** Where the creature started */
	FVector HomeLocation = FVector::ZeroVector;

	/** Applies the body color, or the flash color while a hit flash lasts */
	void RefreshBodyColor();

	/** Called whenever the color of the body changes, for creatures whose look is made of more than the body: the color with the Mark mixed in, and whether a hit flashes it */
	virtual void OnBodyColorShown(const FLinearColor& Color, bool bHitFlash) {}

	/** Jolts the legs of a factory mesh after a hit */
	virtual void OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags) override;

	/** Remembers where the blow came from */
	virtual void NoteDamageSource(const AActor* Source) override;

	/** Mesh of the creature factory if the data names one, posed bone by bone; null for placeholder and code looks */
	UPoseableMeshComponent* GetFactoryMesh() const { return FactoryMesh.Get(); }

	/** Procedural legs of the factory mesh; null without one */
	UVaelLegIKComponent* GetFactoryLegs() const { return FactoryLegs.Get(); }

	/** Glow of the ember parts of the factory mesh, like a burning fuse; the rest glow is MeshGlow of the data */
	void SetFactoryGlow(float Glow);

	/** Moves, scales and pitches (nose up, in degrees) the factory mesh from its place on the bottom of the capsule, like sinking into the ground or swelling up */
	void SetFactoryMeshOffset(const FVector& Offset, float Scale = 1.0f, float Pitch = 0.0f);

private:

	/** Values in use: the data asset, or the defaults of the data class without one */
	UPROPERTY(Transient)
	TObjectPtr<UVaelCreatureData> ActiveData;

	/** Tells the compendium when players see or watch this creature, a few times per second */
	void UpdateResearch(float DeltaSeconds);

	/** Lets creatures far from every player update less often, checked a few times per second */
	void UpdateTickRate(float DeltaSeconds);

	/** Seconds until the next check of the tick rate, and whether the creature is updating slowly */
	float TickRateCountdown = 0.0f;
	bool bTickingFar = false;

	/** Sanity of the body (2026-11-28: an ant flung 20 000 km away after the players left its cave): the last good place,
	 *  and whether it is held still because no player is near (its ground may not be loaded) */
	FVector LastGoodLocation = FVector::ZeroVector;
	bool bHasGoodLocation = false;
	bool bHeldFar = false;
	TEnumAsByte<EMovementMode> HeldMode = MOVE_Walking;
	void KeepSane(float DeltaSeconds);
	float RawTickDelta = 0.0f;

	/** Seconds until the next look of the compendium, and when the creature was last hurt */
	float ResearchCountdown = 0.0f;
	float LastHurtTime = -1000.0f;

	/** True while it was raised by the Mark and fights for the players, until the time it falls again */
	bool bServant = false;
	float ServantEndTime = 0.0f;

	/** Creatures that fell lately, so the Mark can raise them again */
	struct FVaelFallenCreature
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<UVaelCreatureData> Data;
		FVector Location = FVector::ZeroVector;
		float Time = 0.0f;
	};

	static TArray<FVaelFallenCreature> RecentlyFallen;

	/** Material of the placeholder body */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;

	/** Look of the creature factory: mesh, legs and the instance of the master material */
	UPROPERTY(Transient)
	TObjectPtr<UPoseableMeshComponent> FactoryMesh;

	UPROPERTY(Transient)
	TObjectPtr<UVaelLegIKComponent> FactoryLegs;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FactoryMaterial;

	/** Place of the factory mesh on the bottom of the capsule */
	FVector FactoryMeshBase = FVector::ZeroVector;

	/** Seconds since death, for the legs curling up; negative while alive */
	float FactoryDeathTime = -1.0f;

	/** What SetFactoryMeshOffset asked for; the breathing (UpdateFactoryBreath) lies on top of it */
	FVector FactoryOffset = FVector::ZeroVector;
	float FactoryScale = 1.0f;
	float FactoryPitch = 0.0f;

	/** Lebenszeichen (11.12.2026): the factory creatures breathe, slow and deep at rest, quick when they move or fight */
	float BreathPhase = 0.0f;
	float BreathRate = 1.0f;
	void UpdateFactoryBreath(float DeltaSeconds);

	/** Swaps the placeholder body for the mesh of the creature factory if the data names one */
	void SetupFactoryMesh();

	/** Color of the body outside of hit flashes */
	FLinearColor BodyColor = FLinearColor::Gray;

	/** World time until which the body flashes */
	float HitFlashEndTime = 0.0f;

	/** True while the body shows the flash color */
	bool bShowingHitFlash = false;

	/** While it burns: little flames on its bones or body and a red glow that pulses (fire kit) */
	void UpdateBurning();

	/** Wet and pitched creatures drip (Boris 2026-11-04: the conditions must be seen): water drops, slow drops of pitch */
	void UpdateStatusDrips(float DeltaSeconds);
	float DripCountdown = 0.0f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<class UVaelFireComponent>> BurnFlames;

	/** Strength of the red glow of burning, 0 when it doesn't burn */
	float BurnGlow = 0.0f;

	/** World time until which the creature can't act */
	float StunEndTime = 0.0f;

	/** While confused: the way it staggers and the world time it picks a new one */
	FVector ConfusedDirection = FVector::ForwardVector;
	float ConfusedTurnTime = 0.0f;
	FVector LurePlace = FVector::ZeroVector;
	float LureSpeed = 0.7f;

	/** World time until which it sleeps (Schwarzmohn); being hurt wakes it */
	float SleepEndTime = 0.0f;

	/** True once the creature has died */
	bool bDead = false;

	/** The last blow it took, for the way it dies */
	FVaelKillingBlow LastBlow;
	float LastBlowTime = -100.0f;

	/** True for a stronger version sent by a corrupted region */
	bool bMarked = false;

	/** True once the creature is an elite */
	bool bElite = false;

	/** Health and damage factor from where it lives (SetStrength) */
	float Strength = 1.0f;

	/** World time at which the current stagger ends */
	float StaggerEndTime = 0.0f;

	/** Seconds the current stagger lasts */
	float StaggerLength = 0.0f;

	/** Tip of the body during a stagger: roll and pitch in degrees */
	FVector2D StaggerTipDirection = FVector2D::ZeroVector;

	/** Share of its speed at which the creature walks, lowered by mud */
	float GroundSpeedMultiplier = 1.0f;

	/** World time until which the creature is blind */
	float BlindEndTime = 0.0f;

	/** Reads what the patches on the ground the creature stands in do to it */
	void UpdateGroundEffects();
};
