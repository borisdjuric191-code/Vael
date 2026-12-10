// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/VaelCreature.h"
#include "Creatures/VaelCreatureData.h"
#include "VaelChainCrab.generated.h"

class USoundAttenuation;

/** What one Kettenkrabbe is doing in its swarm */
UENUM(BlueprintType)
enum class EVaelChainCrabState : uint8
{
	/** On its own: scuttles at the players and pinches */
	Loose,
	/** Bottom of a tower: holds still and carries the others */
	Base,
	/** Runs to the tower to climb it */
	Approach,
	/** In the air, on its way onto the crab below */
	Jumping,
	/** Clicked in: its ball feet sit in the sockets of the crab below */
	Seated
};

/** Values of the Kettenkrabbe and of its towers */
UCLASS(BlueprintType)
class UVaelChainCrabData : public UVaelCreatureData
{
	GENERATED_BODY()

public:

	UVaelChainCrabData();

	/** Crabs this close to each other (cm) form one swarm */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm", meta = (ClampMin = 100))
	float SwarmRadius = 900.0f;

	/** The swarm builds a tower once a player is this close (cm) and enough crabs are free */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0))
	float TowerRange = 1500.0f;

	/** Fewest and most crabs in a tower */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 2))
	int32 MinTowerCrabs = 4;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 2))
	int32 MaxTowerCrabs = 10;

	/** A climber jumps onto the tower from this far (cm) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 50))
	float JumpReach = 380.0f;

	/** Seconds of one jump onto the crab below: short, so the tower snaps together */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0.1))
	float JumpTime = 0.34f;

	/** The next crab jumps when the one before it is this far through its jump (0..1), so they come one right after another */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0, ClampMax = 1))
	float JumpOverlap = 0.6f;

	/** Height of the arc of a jump above the higher of its two ends, in cm */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0))
	float JumpArc = 55.0f;

	/** Feet of a seated crab stand this far (cm) above the sockets of the crab below, its legs reach down into them */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0))
	float StackLift = 6.0f;

	/** The balls sink this deep (cm) into the sockets */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0))
	float SocketSink = 1.2f;

	/** Sway of the tower in degrees per crab, and how hard a click jolts the crabs below (cm) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0))
	float SwayPerLevel = 0.7f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0))
	float ClickJolt = 3.0f;

	/** A full tower stands this long before it falls apart by itself, in seconds */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 1))
	float TowerDuration = 14.0f;

	/** Damage to the bottom crab that topples the tower */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0))
	float BaseBreakDamage = 18.0f;

	/** Seconds the crabs lie dazed after the tower fell, and before the swarm builds the next one */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0))
	float FallDaze = 1.3f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0))
	float TowerCooldown = 7.0f;

	/** The top crab draws lightning down on the players: seconds between strikes, warning time, radius and damage */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Lightning", meta = (ClampMin = 0.3))
	float StrikeInterval = 2.4f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Lightning", meta = (ClampMin = 0.1))
	float StrikeWarning = 0.8f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Lightning", meta = (ClampMin = 10))
	float StrikeRadius = 170.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Lightning", meta = (ClampMin = 0))
	float StrikeDamage = 14.0f;

	/** Pinch of a loose crab: reach beyond its body, damage and seconds between pinches */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Pinch", meta = (ClampMin = 0))
	float PinchReach = 45.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Pinch", meta = (ClampMin = 0))
	float PinchDamage = 4.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Pinch", meta = (ClampMin = 0.1))
	float PinchInterval = 1.2f;
};

/**
 *  Kettenkrabbe (coasts): a flat basalt crab with eight ball feet and eight glowing sockets in its back. Alone it is
 *  weak; a swarm of 5-10 builds itself into shapes. First shape, the tower: the crabs jump one right after another
 *  onto each other, each one's ball feet click into the sockets of the one below ("Klack": sound, spark, a jolt down
 *  the tower), until up to ten stand stacked like plates, swaying a little. The top crab rears up with its claws to
 *  the sky and draws lightning down on the players. Hitting the bottom crab hard enough topples the tower; the crabs
 *  tumble off dazed and build it again later. Boris 2026-12-10. Values in UVaelChainCrabData.
 */
UCLASS()
class AVaelChainCrab : public AVaelCreature
{
	GENERATED_BODY()

public:

	AVaelChainCrab();

	virtual void BeginPlay() override;

	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintPure, Category="Creature")
	EVaelChainCrabState GetChainState() const { return ChainState; }

	/** Its level in a tower: 0 at the bottom, -1 when not in one */
	int32 GetTowerLevel() const { return TowerLevel; }

	/** Builds a tower of its swarm now, also without a player near (console VaelKrabbenTurm) */
	void ForceTower();

	/** Clicks so far, for tests */
	int32 GetClickCount() const { return ClickCount; }

	/** World spot of a socket in its back for the leg of a crab above (like leg_L1), false if the mesh has none */
	bool GetSocketFor(const FString& LegName, FVector& OutSpot) const;

protected:

	virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override;

	virtual void TickBehavior(float DeltaSeconds) override;

	virtual void OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags) override;

	virtual void Die() override;

private:

	/** The swarm: the leader runs the tower, all crabs of a swarm share its id */
	AVaelChainCrab* GetLeader() const;
	void GatherSwarm(TArray<AVaelChainCrab*>& OutMembers) const;
	void UpdateLeader(float DeltaSeconds);
	void StartTower(const AActor* Target);

	/** Where it stands on the crab below: actor location and rotation */
	bool ComputeSeat(FVector& OutLocation, FQuat& OutRotation) const;

	/** Feet onto the sockets of the crab below, firmly at 1 */
	void LockFeetToBelow(float Alpha);

	void UpdateApproach(float DeltaSeconds);
	void UpdateJump(float DeltaSeconds);
	void UpdateSeat(float DeltaSeconds);

	/** Clicks in: sound, spark from the sockets, a jolt down the tower */
	void ClickIn();

	/** Lets it go of the tower: tumbles down outwards and lies dazed a moment */
	void FallOff(const FVector& Away);

	/** Takes it out of the tower and its crowd so it walks again */
	void SetTowerMode(bool bInTower);

	/** The whole tower of this swarm falls from the given level up */
	void ToppleFrom(int32 Level);

	/** Top crab of a standing tower: warns, then strikes */
	void UpdateLightning(float DeltaSeconds);

	void PlayKlack(float Pitch);

	EVaelChainCrabState ChainState = EVaelChainCrabState::Loose;

	/** Id of its swarm (unique id of the crab it was formed around), 0 before it looked for one */
	uint32 SwarmId = 0;
	bool bSwarmScanned = false;

	/** Tower state, kept by the leader */
	bool bTowerUp = false;
	float TowerClock = 0.0f;
	float GroupCooldown = 0.4f;
	TArray<TWeakObjectPtr<AVaelChainCrab>> Tower;

	/** Its own place in a tower */
	int32 TowerLevel = -1;
	TWeakObjectPtr<AVaelChainCrab> Below;
	float ApproachClock = 0.0f;
	float JumpClock = 0.0f;
	FVector JumpStart = FVector::ZeroVector;
	FQuat JumpStartRotation = FQuat::Identity;
	float SwayPhase = 0.0f;
	float YawJitter = 0.0f;

	/** Down and back of the seat after a click on or above it, in cm, and its speed */
	float Bump = 0.0f;
	float BumpVelocity = 0.0f;

	/** Glow of the sockets after a click */
	float SocketGlow = 0.0f;

	/** Lightning of the top crab: seconds to the next strike, warning clock (negative when none) and the spot */
	float StrikeCountdown = 1.2f;
	float WarningClock = -1.0f;
	FVector StrikeSpot = FVector::ZeroVector;
	float SparkCountdown = 0.0f;

	float PinchCooldown = 0.0f;
	float BaseDamage = 0.0f;
	int32 ClickCount = 0;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> KlackAttenuation;
};
