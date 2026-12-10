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
	/** Runs to its place in a shape */
	Approach,
	/** In the air, on its way to its place */
	Jumping,
	/** Tower: clicked in, its ball feet sit on the sockets of the crab below */
	Seated,
	/** Whip, wall or ring: hooked to its neighbours */
	Linked,
	/** Whip: the crab on the ground that holds the chain in its big claw and walks freely */
	Anchor
};

/** Shapes a swarm builds */
UENUM(BlueprintType)
enum class EVaelCrabForm : uint8
{
	None,
	/** Stacked on each other's back, the top one draws lightning */
	Tower,
	/** Hanging claw in claw from the big claw of a crab on the ground, swung at the players */
	Whip,
	/** Standing on their claws side by side, spiked backs to the players, legs hooked into each other */
	Wall,
	/** Legs hooked into a wheel, spiked backs outward, rolling at the players */
	Roller,
	/** Ring around a player, spiked backs inward, legs hooked */
	Cage
};

/** The shapes the swarms of one region build (Boris 2026-12-10: each region has its own, the shield wall comes everywhere) */
USTRUCT(BlueprintType)
struct FVaelCrabRegionForms
{
	GENERATED_BODY()

	FVaelCrabRegionForms() {}
	FVaelCrabRegionForms(const FString& InRegion, const TArray<EVaelCrabForm>& InForms) : Region(InRegion), Forms(InForms) {}

	/** Name of the region as the players see it (AVaelRegion::RegionName), or a part of it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Swarm")
	FString Region;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Swarm")
	TArray<EVaelCrabForm> Forms;
};

/** Values of the Kettenkrabbe and of its shapes */
UCLASS(BlueprintType)
class UVaelChainCrabData : public UVaelCreatureData
{
	GENERATED_BODY()

public:

	UVaelChainCrabData();

	/** Crabs this close to each other (cm) form one swarm */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm", meta = (ClampMin = 100))
	float SwarmRadius = 900.0f;

	/** The swarm builds a shape once a player is this close (cm) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm", meta = (ClampMin = 0))
	float FormRange = 1500.0f;

	/** Fewest crabs that hook into a shape (Boris 2026-12-10: ten, so the shapes are big and easy to read) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm", meta = (ClampMin = 2))
	int32 MinFormCrabs = 10;

	/** Most crabs in a tower and in a whip */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm", meta = (ClampMin = 2))
	int32 MaxFormCrabs = 10;

	/** Shield wall: crabs side by side and stacked (4 x 4 = 16; 5 x 5 stays for the heart crab) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm", meta = (ClampMin = 1))
	int32 WallColumns = 4;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm", meta = (ClampMin = 1))
	int32 WallRows = 4;

	/** Most crabs in a rolling wheel and in a ring around a player */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm", meta = (ClampMin = 2))
	int32 MaxWheelCrabs = 16;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm", meta = (ClampMin = 2))
	int32 MaxCageCrabs = 16;

	/** Shapes of each region (Docs/Welt_Luecken_2026-12-10.md: thorn whip in the Aschenmark, cage ring in the Wurzelforst, tower
	 *  as a lightning rod in the Sturmzinnen; the wheel rolls on the wide ash beaches). A region not listed gets all shapes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm")
	TArray<FVaelCrabRegionForms> RegionForms = {
		FVaelCrabRegionForms(TEXT("Aschenmark"), { EVaelCrabForm::Whip, EVaelCrabForm::Roller }),
		FVaelCrabRegionForms(TEXT("Wurzelforst"), { EVaelCrabForm::Cage }),
		FVaelCrabRegionForms(TEXT("Sturmzinnen"), { EVaelCrabForm::Tower }) };

	/** Shapes of every region besides its own: the shield wall, so each swarm can attack and cover */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm")
	TArray<EVaelCrabForm> FormsEverywhere = { EVaelCrabForm::Wall };

	/** A swarm builds one shape for this many of its crabs, up to MaxShapes at once (24 crabs: two) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm", meta = (ClampMin = 2))
	int32 CrabsPerShape = 12;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm", meta = (ClampMin = 1))
	int32 MaxShapes = 3;

	/** Seconds between two shapes of one swarm starting */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm", meta = (ClampMin = 0))
	float ShapeStagger = 2.5f;

	/** Seconds after a shape fell apart before the swarm builds the next one, and the crabs lie dazed meanwhile */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm", meta = (ClampMin = 0))
	float FormCooldown = 6.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm", meta = (ClampMin = 0))
	float FallDaze = 1.3f;

	/** Damage to the crabs of a wall, wheel or ring (or to the bottom of a tower) that breaks it */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Swarm", meta = (ClampMin = 0))
	float BreakDamage = 22.0f;

	/** A crab jumps to its place from this far (cm) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Joining", meta = (ClampMin = 50))
	float JumpReach = 380.0f;

	/** Seconds of one jump to a place: short, so the shapes snap together */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Joining", meta = (ClampMin = 0.1))
	float JumpTime = 0.32f;

	/** The next crab jumps when the one before it is this far through its jump (0..1) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Joining", meta = (ClampMin = 0, ClampMax = 1))
	float JumpOverlap = 0.6f;

	/** Height of the arc of a jump above the higher of its two ends, in cm */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Joining", meta = (ClampMin = 0))
	float JumpArc = 55.0f;

	/** Tower: the actor of a crab stands this far (cm) above the middle of the sockets below plus its half height */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower")
	float StackLift = -0.2f;

	/** Radius of the ball feet and how deep (cm) they sit in the turquoise sockets */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0))
	float BallRadius = 1.6f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0))
	float SocketSink = 2.2f;

	/** Legs the model has no ball foot on (the big claw sits where the second left leg would be); they take no socket */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower")
	TArray<FName> LegsWithoutBall = { TEXT("leg_L2") };

	/** Socket bones with no turquoise socket under them (socket_R4 only mirrors socket_L4); no ball goes there */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower")
	TArray<FName> SocketsWithoutHole = { TEXT("socket_R4") };

	/** Every crab of a tower sits turned half round on the one below: the back has four sockets on the left and three
	 *  on the right, the legs three balls on the left and four on the right, so only turned does each ball find one */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower")
	bool bTowerTurnsHalf = true;

	/** Sway of a seated crab on its legs in degrees per level (most at level 6); the balls stay in the sockets */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0))
	float SwayPerLevel = 0.6f;

	/** How hard a click jolts the crabs below (cm) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0))
	float ClickJolt = 2.5f;

	/** A full tower stands this long before it falls apart by itself, in seconds */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 1))
	float TowerDuration = 14.0f;

	/** The top crab draws lightning down on the players: seconds between strikes, warning time, radius and damage */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0.3))
	float StrikeInterval = 2.4f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0.1))
	float StrikeWarning = 0.8f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 10))
	float StrikeRadius = 170.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Tower", meta = (ClampMin = 0))
	float StrikeDamage = 14.0f;

	/** Whip: damage per swing, seconds of a swing and between swings, sideways and upward pull on the end of the chain
	 *  (cm/s²), how long the chain holds */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Whip", meta = (ClampMin = 0))
	float WhipDamage = 9.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Whip", meta = (ClampMin = 0.1))
	float SwingTime = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Whip", meta = (ClampMin = 0.1))
	float SwingInterval = 1.4f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Whip", meta = (ClampMin = 0))
	float SwingPull = 9000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Whip", meta = (ClampMin = 0))
	float SwingLift = 2600.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Whip", meta = (ClampMin = 1))
	float WhipDuration = 16.0f;

	/** Wall, wheel and ring: distance of hooked crabs (cm), and how much wider they land before they pull together */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 10))
	float HookSpacing = 48.0f;

	/** Shield wall: height of one row of crabs standing on their claws (cm) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 10))
	float WallRowSpacing = 36.0f;

	/** Rolling wheel with all crabs in: outer diameter over the spiked backs (cm); fewer crabs make it smaller */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 50))
	float WheelDiameter = 280.0f;

	/** Ring around a player: distance of the hooked crabs (cm), tighter than in the wall so the legs reach across */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 10))
	float CageSpacing = 42.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 1))
	float LooseSpacingScale = 1.5f;

	/** Seconds the hooked crabs take to pull together */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 0.05))
	float PullTime = 0.3f;

	/** Thorns of the spiked backs: damage on touch and seconds between two */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 0))
	float ThornDamage = 6.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 0.1))
	float ThornInterval = 0.8f;

	/** Wall: speed it walks at the players (cm/s) and how long it stands */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 0))
	float WallSpeed = 110.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 1))
	float WallDuration = 11.0f;

	/** Wheel: top speed (cm/s), its gain per second, turn rate in degrees per second, damage on a hit, how long it rolls */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 0))
	float RollSpeed = 700.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 0))
	float RollAcceleration = 900.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 0))
	float RollTurnRate = 70.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 0))
	float RollDamage = 12.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 1))
	float RollDuration = 10.0f;

	/** Ring around a player: it closes when a player is this close (cm) and holds this long */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 0))
	float CageRange = 380.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Hooked", meta = (ClampMin = 1))
	float CageDuration = 6.0f;

	/** Pinch of a loose crab: reach beyond its body, damage and seconds between pinches */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Pinch", meta = (ClampMin = 0))
	float PinchReach = 45.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Pinch", meta = (ClampMin = 0))
	float PinchDamage = 4.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Pinch", meta = (ClampMin = 0.1))
	float PinchInterval = 1.2f;

	/** Arms stretched out to the sides (whip): how far forward of straight sideways (degrees) and how much longer (cm) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Claws", meta = (ClampMin = -60, ClampMax = 60))
	float ArmSpreadForward = 12.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Claws", meta = (ClampMin = 0, ClampMax = 6))
	float ArmStretch = 3.0f;

	/** Opening of the movable finger of a claw (degrees) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Claws", meta = (ClampMin = 0, ClampMax = 60))
	float ClawOpenAngle = 30.0f;

	/** Whip: room between two hooked claws (cm), the claws cross each other there like two pairs of scissors */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Claws", meta = (ClampMin = 0))
	float WhipGap = 2.0f;
};

/**
 *  Kettenkrabbe (coasts): a flat basalt crab with eight ball feet, eight turquoise sockets in its back, a big claw (left)
 *  and a small one (right), eyes on stalks. Alone it is weak; a swarm of 5-10 builds itself into shapes (Boris 2026-12-10):
 *  - Tower: the crabs jump one right after another onto each other; the balls of the feet snap onto the turquoise sockets
 *    of the one below ("Klack", sparks, a jolt down the tower). Seated, only the legs sway a little. The top one rears up
 *    and draws lightning on the players.
 *  - Whip: the big claw grips the small claw of the next crab, up to ten in a chain. The crab on the ground walks freely
 *    and swings the chain; the crabs in the air make themselves small (legs and eyes pulled in).
 *  - Wall: side by side on their claws, spiked backs to the players, legs hooked into the neighbours, pulled together into
 *    a wall of thorns that walks at the players.
 *  - Wheel: hooked like the wall into a ring standing upright, spiked backs out, rolling at the players.
 *  - Cage: hooked into a ring around a player, spiked backs inward.
 *  Values in UVaelChainCrabData.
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

	/** Builds this shape with its swarm now, also without a player near (console VaelKrabbenForm) */
	void ForceForm(EVaelCrabForm InForm);

	/** World spot of the socket in its back named like socket_L1, false if the mesh has none */
	bool GetSocketSpot(FName Socket, FVector& OutSpot) const;

	/** World spot of the socket on the crab below that this leg of its own clicks into, false if it takes none */
	bool GetSeatSocket(int32 Leg, FVector& OutSpot) const;

	/** Shape by name for the console: Turm, Peitsche, Schild, Rad, Falle */
	static EVaelCrabForm ParseForm(const FString& Name);

protected:

	virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override;

	virtual void TickBehavior(float DeltaSeconds) override;

	virtual void OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags) override;

	virtual void Die() override;

private:

	// ---- swarm, run by its leader
	AVaelChainCrab* GetLeader() const;
	void GatherSwarm(TArray<AVaelChainCrab*>& OutMembers) const;
	/** Swarm leader: starts new shapes while the swarm has free crabs and room for one more */
	void UpdateSwarm(float DeltaSeconds);

	/** Owner of a shape: holds it, moves it, breaks it */
	void UpdateShape(float DeltaSeconds);

	/** Picks the next shape: those of the region and the shield wall, fitting the distance; covering when the swarm is hurt or
	 *  another shape already attacks, attacking when one already covers; never twice the same if it can help it */
	EVaelCrabForm ChooseForm(float Distance, int32 Free, const TArray<EVaelCrabForm>& Standing, float Hurt) const;

	/** Shapes this swarm may build in the region it stands in */
	void GetRegionForms(TArray<EVaelCrabForm>& OutForms) const;

	/** MaxCount above 0 keeps the shape smaller, so free crabs are left for another one */
	void StartForm(EVaelCrabForm InForm, const AActor* Target, int32 MaxCount = 0);
	void BreakForm();
	AVaelChainCrab* GetMember(int32 Index) const;
	bool IsMemberReady(int32 Index) const;

	void UpdateWhip(float DeltaSeconds);
	void UpdateWall(float DeltaSeconds);
	void UpdateRoller(float DeltaSeconds);
	void UpdateCage(float DeltaSeconds);
	void UpdatePull(float DeltaSeconds);

	/** Place of a member of a whip, wall, wheel or ring, as the leader sees it now */
	bool GetSlot(int32 Index, FVector& OutLocation, FQuat& OutRotation) const;

	/** Neighbours of a member of a wall, wheel or ring on its right and left side */
	void GetNeighbours(int32 Index, const AVaelChainCrab*& OutRight, const AVaelChainCrab*& OutLeft) const;

	/** Distance of hooked crabs right now (wider while they still pull together) */
	float GetHookSpacing() const;

	// ---- its own place
	/** Where it goes in its shape now */
	bool ComputeTarget(FVector& OutLocation, FQuat& OutRotation) const;
	bool ComputeSeat(FVector& OutLocation, FQuat& OutRotation) const;

	void UpdateApproach(float DeltaSeconds);
	void UpdateJump(float DeltaSeconds);
	void UpdateSeat(float DeltaSeconds);
	void UpdateLinked(float DeltaSeconds);
	void Land();

	/** Targets of the ball feet on the sockets of the crab below, by leg */
	bool GetBelowTargets(TArray<FVector>& OutTargets) const;

	/** Feet onto the sockets of the crab below, firmly at 1 */
	void LockFeetToBelow(float Alpha);

	/** Feet held where they rest on the body (and folded in by the curl), for crabs in the air */
	void TuckLegs(float Curl);

	/** Feet hooked into the legs of the neighbours to its right and left (nullptr: none on that side) */
	void HookLegs(const AVaelChainCrab* RightNeighbour, const AVaelChainCrab* LeftNeighbour, float Alpha);

	/** Middle of the lower leg of one of its legs in the world, for a neighbour to hook into */
	FVector GetHookSpot(const FString& LegName) const;

	/** Eyes out (1) or pulled in to the body (0), eased */
	void UpdateEyes(float DeltaSeconds);

	/** Arms: reach out to the sides (0 folded, 1 stretched) and claws open (1) or shut (0), eased, put on the bones */
	void UpdateArms(float DeltaSeconds);

	/** Grip spot between the fingers of the big or small claw in the frame of the actor, with the arms reaching that far */
	FVector GetGrip(bool bBig, float Reach) const;

	/** Turn of an arm about its shoulder (frame of the actor) and its stretch, for that reach */
	FQuat GetArmTurn(bool bBig, float Reach, FVector& OutShift) const;

	/** Claws snap: open at once, then shut hard */
	void SnapClaws(bool bBig, bool bSmall);

	/** Rim radius of the wheel (cm, to the middle of the crabs), widened while the crabs pull together */
	float GetWheelRadius() const;

	/** Number of crabs a shape takes */
	int32 GetFormSize(EVaelCrabForm InForm) const;

	/** Reference pose spot of a bone in the frame of the actor */
	FVector RestLocal(FName Bone) const;

	/** Clicks in: sound, sparks at the given spots, a jolt down the tower */
	void ClickIn(const TArray<FVector>& SparkSpots, float Pitch);

	/** Lets it go of its shape: tumbles off outwards and lies dazed a moment */
	void FallOff(const FVector& Away);

	/** In a shape: moved by the shape, no walking; blocks players only if asked (the ring around a player) */
	void SetShapeMode(bool bInShape);

	void ToppleTowerFrom(int32 Level);

	void UpdateLightning(float DeltaSeconds);

	void PlayKlack(float Pitch, float Volume = 1.0f);

	// ---- leader state
	EVaelCrabForm Form = EVaelCrabForm::None;
	EVaelCrabForm LastForm = EVaelCrabForm::None;
	TArray<TWeakObjectPtr<AVaelChainCrab>> Members;
	bool bFormUp = false;
	float FormClock = 0.0f;
	float FormDamage = 0.0f;
	float GroupCooldown = 0.4f;
	float ThornClock = 0.0f;
	float Pull = 0.0f;
	bool bPulledKlack = false;
	FVector FormCenter = FVector::ZeroVector;
	FVector FormDirection = FVector::ForwardVector;
	float FormRadius = 0.0f;
	TWeakObjectPtr<AActor> FormTarget;

	// whip
	TArray<FVector> ChainPoints;
	TArray<FVector> ChainPrevious;
	float ChainLink = 12.0f;
	float SwingClock = -1.0f;
	float SwingCooldown = 0.5f;
	float SwingSign = 1.0f;
	bool bSwingHit = false;

	// wheel
	float RollAngle = 0.0f;
	float RollVelocity = 0.0f;
	float RollLean = 0.0f;
	float RollBlocked = 0.0f;
	float RollHitCooldown = 0.0f;

	bool bPrecisionLogged = false;

	// ---- own state
	EVaelChainCrabState ChainState = EVaelChainCrabState::Loose;
	uint32 SwarmId = 0;

	/** Most crabs the swarm had while this one led it: lost crabs count as hurt */
	int32 SwarmPeak = 0;
	bool bSwarmScanned = false;
	int32 FormIndex = -1;
	TWeakObjectPtr<AVaelChainCrab> LeaderOfShape;
	TWeakObjectPtr<AVaelChainCrab> Below;
	float ApproachClock = 0.0f;
	float JumpClock = 0.0f;
	FVector JumpStart = FVector::ZeroVector;
	FQuat JumpStartRotation = FQuat::Identity;
	float SwayPhase = 0.0f;
	float YawJitter = 0.0f;
	/** Socket on the crab below for each leg (NAME_None: none), picked by nearness once the turn is known */
	mutable TArray<FName> SeatSockets;
	mutable float SeatSocketsYaw = -1.0f;
	FString WorstSeatLeg;
	float SeatSag = 0.0f;
	/** Corners of the model around each turquoise socket: the socket is where they are skinned now, not where its bone
	 *  is (the shell around the sockets bends a little with the legs) */
	mutable TMap<FName, TArray<int32>> SocketCorners;
	mutable bool bSocketCornersBuilt = false;
	mutable TArray<FMatrix44f> SocketRefToLocals;
	float Bump = 0.0f;
	float BumpVelocity = 0.0f;
	float SocketGlow = 0.0f;
	float EyesOut = 1.0f;
	float EyesTarget = 1.0f;
	float StrikeCountdown = 1.2f;
	float WarningClock = -1.0f;
	FVector StrikeSpot = FVector::ZeroVector;
	float SparkCountdown = 0.0f;
	float PinchCooldown = 0.0f;
	float ArmReach = 0.0f;
	float ArmReachTarget = 0.0f;
	float ClawOpen[2] = { 0.0f, 0.0f };
	float ClawOpenTarget[2] = { 0.0f, 0.0f };

	/** Actor it ticks after while in a shape */
	TWeakObjectPtr<AActor> TickAfter;

	/** Precision log of the tower: targets and ball spots of the last frame, worst distance so far */
	float WorstSeat = 0.0f;

	mutable TMap<FName, FVector> RestCache;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> KlackAttenuation;
};
