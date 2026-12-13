// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Floromant/VaelPlantArmData.h"
#include "VaelPlantArmComponent.generated.h"

class AVaelCharacter;
class UMaterialInstanceDynamic;
class UTexture;
class USkeletalMeshComponent;
class USplineMeshComponent;
class UStaticMeshComponent;
class UVaelPlantArmData;

/**
 *  One hand of a Floromant turned into a plant (one component per hand).
 *  Stalks grow out of the fingers (bent along splines from the forearm past the fingertips), wind around the forearm in
 *  a half turn and grow wild from the upper arm. They follow the bones of the body every frame.
 *  While the button of the hand is held the fingers fire in turn: the firing fingertip flashes, every shot takes Saft and
 *  one shot of the plant bar, the finger stalks fan out and the winding stalks spin faster the longer it fires.
 *  A new plant makes the old one wither back into the hand first (material parameter Wuchs 1 -> 0 -> 1).
 */
UCLASS()
class UVaelPlantArmComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	/** Constructor */
	UVaelPlantArmComponent();

	/** Which hand this is; set once right after creation */
	void SetHand(bool bInLeft) { bLeft = bInLeft; }
	bool IsLeft() const { return bLeft; }

	/** Turns the hand into the plant, or back into a hand with null */
	void SetPlant(UVaelPlantArmData* InPlant);

	/** The plant the hand is or is turning into; null for a bare hand */
	UVaelPlantArmData* GetPlant() const;

	/** Holds or lets go of the button of the hand */
	void SetFiring(bool bInFiring);

	/** True while the button is held and the hand is a plant */
	bool IsFiring() const;

	/** While the hands are crossed for the Kreuzschuss they hold still and aim instead of firing */
	void SetCrossing(bool bInCrossing) { bCrossing = bInCrossing; }

	/** The arm has grown into the Wurzelrohr (Boris 2026-11-19): nothing of the hand's own plant is left to see while the
	 *  barrel stands (stalks, heads, leaves, petals, pads, vines, its wood); the barrel and its crown carry both plants */
	void SetMergedIntoBarrel(bool bMerged);

	/** How far the arm is stretched out to fire, 0 to 1, smoothed; drives the pose */
	float GetStance() const { return Stance; }

	/** How far a shield hand (Glimmklee) is raised before the face, 0 to 1 */
	float GetShieldStance() const { return ShieldStance; }

	/** How far the plant has grown on the arm (0 to 1), and whether the arm itself is hidden (the vine arm of the Rußrose) */
	float GetGrowth() const { return Grow; }
	bool IsArmHidden() const { return bArmHidden; }

	/** The whip stroke of a lasso hand (Schlotwinde): seconds since it began (negative when none is under way or fading),
	 *  its length, and on which side it starts high (+1 her right, -1 her left) */
	float GetWhipStroke(float& OutDuration, float& OutStartSide) const;

	/** True for a mortar hand (Funkenmohn); how far it is drawn back to the shoulder while charging, 0 to 1, smoothed */
	bool IsMortar() const;
	float GetMortarDraw() const { return MortarDraw; }

	/** Shots left in the plant bar, and the share of the bar */
	int32 GetBarShots() const;
	float GetBarFraction() const;

	/** Fills the plant bar, for reloading */
	void RefillBar(int32 Shots);

	/** Shots the bar lacks to be full */
	int32 GetMissingShots() const;

	/** Draws the moss pad of the forearm into the stalks: the bar gains the shots once the reload is over; no firing meanwhile */
	void StartReload(int32 Shots, float Duration);
	bool IsReloading() const { return ReloadTimeLeft > 0.0f; }

	/** Share of the reload still to go, 1 right after it started, 0 when it is done */
	float GetReloadLeft() const { return ReloadDuration > 0.0f ? ReloadTimeLeft / ReloadDuration : 0.0f; }

	/** Removes all stalks at once, for example when the player becomes a mage */
	void Clear();

	/** The plant goes into the ground as a tower: the hand is bare until the plant has grown back after the seconds */
	void PlantAway(float Seconds);

	/** True while the plant grows back after a tower; share of the wait left (1 just planted, 0 grown back) */
	bool IsRegrowing() const { return RegrowTimeLeft > 0.0f; }
	float GetRegrowLeft() const { return RegrowDuration > 0.0f ? RegrowTimeLeft / RegrowDuration : 0.0f; }

	/** The plant that grows back after a tower, changed when another one is laid on the regrowing hand */
	void SetRegrowPlant(UVaelPlantArmData* InPlant) { RegrowPlant = InPlant; }

	/** Light or shadow form of the plant on this hand (Boris 2026-11-04): from the path, or before the vow from the medallion side
	 *  it was laid on with; a light-only plant never turns */
	void SetShadowForm(bool bInShadow) { bShadowForm = bInShadow; }
	bool IsShadowForm() const;

	/** Where the hand is in world space, for the knot of crossed hands */
	FVector GetHandLocation() const;

	/** Where the elbow of the arm is in the world */
	FVector GetElbowLocation() const;

	// --- Vine arm (Rußrose)

	/** True while the rose sits grown on the shoulder, ready to wander forward for the heart shot */
	bool IsRoseReady() const;

	/** The rose leaves the shoulder and wanders to the place (world space), where it vanishes into the big rose; it grows back */
	void SendRoseTo(const FVector& WorldPoint);

	/** Where the rose sits on the shoulder, in world space */
	FVector GetRoseLocation() const;

	/** Who the vines hold right now: an ally they heal, an enemy they drain, or null */
	AActor* GetTetherTarget() const { return TetherTarget.Get(); }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	AVaelCharacter* GetCharacter() const;
	USkeletalMeshComponent* GetBody() const;

	/** Makes the stalk components for the plant now in Plant */
	void BuildStalks();

	/** Moves every stalk to the bones of the body as they are posed now */
	void UpdateStalks();

	/** Sets the material parameters every stalk shares */
	void UpdateMaterials(float DeltaTime);

	/** Fires the next finger if it is time */
	void UpdateFiring(float DeltaTime);

	/** One shot from the finger; -1 shoots out of the barrel */
	void Shoot(int32 Finger);

	USplineMeshComponent* MakeStalk(UStaticMesh* Mesh, UMaterialInstanceDynamic* Material);

	/** Name of a bone of this side, like "lowerarm" -> "lowerarm_l" */
	FName Bone(const TCHAR* Name) const;

	/** Location of a bone in the space of the body mesh */
	FVector BoneLocation(const TCHAR* Name) const;

	bool bLeft = false;

	bool bShadowForm = false;

	/** The plant the stalks show now, and the one that grows next once the old ones have withered */
	UPROPERTY(Transient)
	TObjectPtr<UVaelPlantArmData> Plant;

	/** Her Erbanlagen of this plant for one effect (1 = unchanged), and the Saft a shot costs with them */
	float GeneScale(EVaelGeneEffect Effect) const;
	float ShotSaft() const;

	/** The aim turned back within the twist of her upper body while she stands rooted */
	FVector RootedAim(const FVector& Aim) const;

	UPROPERTY(Transient)
	TObjectPtr<UVaelPlantArmData> NextPlant;

	bool bChanging = false;

	/** The plant that grows back after a tower, and seconds until it does */
	UPROPERTY(Transient)
	TObjectPtr<UVaelPlantArmData> RegrowPlant;

	float RegrowTimeLeft = 0.0f;
	float RegrowDuration = 0.0f;

	/** 0 = bare hand, 1 = grown plant */
	float Grow = 0.0f;

	/** Stalks of the fingers (thumb to little finger), the arm and their heads */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> FingerStalks;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> FingerTips;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> WrapStalks;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> WildStalks;

	/** The wood arm (WoodArmPlants): the root wood material in the colour of the plant and its pieces: two trunk strands up the
	 *  forearm, two branches over the back of the hand, five twigs (one per finger stalk), two roots up the upper arm */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WoodMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> WoodPieces;

	bool bWoodArm = false;

	/** The fingers are hidden in the Wurzelrohr */
	bool bMergedIntoBarrel = false;

	/** Lays one piece of the wood arm in body space */
	static void UpdateWoodPiece(USplineMeshComponent* Piece, const FVector& A, const FVector& TA, const FVector& B, const FVector& TB, float S0, float S1, float Roll);

	/** Lays the wood arm and gives where each finger twig leaves its fork (body space) */
	void UpdateWoodArm(const FVector& Shoulder, const FVector& Elbow, const FVector& Wrist, const FVector& Axis, const FVector& U, const FVector& V, FVector OutFingerStarts[5]);

	/** One material per finger, so each can flash on its own, and one for the stalks of the arm */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> FingerMaterials;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ArmMaterial;

	/** A shadow form with its own texture (Blutrose): the pictures of light and shadow form to swap, the glow of the light form,
	 *  and the material of the rose on the shoulder */
	UPROPERTY(Transient)
	TObjectPtr<UTexture> LightTexture;

	UPROPERTY(Transient)
	TObjectPtr<UTexture> ShadowFormTexture;

	/** What the arm was grown from (UVaelPlantArmData::GetLook) */
	UPROPERTY(Transient)
	TObjectPtr<const UVaelPlantArmData> ShownLook;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ShoulderMaterial;

	float LightGlut = 0.0f;
	bool bFormLooked = false;

	/** Shows the light or the shadow form on a material: the shadow texture where the plant has one, else the violet tint */
	void ApplyForm(UMaterialInstanceDynamic* Material, bool bShadow);

	/** Overgrowth while aiming: vines over forearm and upper arm, more wild stalks, more Keimpelz pads; first the forearm
	 *  grows (material A), then the upper arm (material B) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> ForearmVines;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> UpperArmVines;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> OvergrowthWild;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> OvergrowthPads;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> OvergrowthMaterialA;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> OvergrowthMaterialB;

	/** 0 = only the plant of the hand, 1 = the whole arm overrun */
	float Overgrowth = 0.0f;

	/** Moves the vines, wild stalks and pads of the overgrowth to the bones */
	void UpdateOvergrowth(const FVector& Shoulder, const FVector& Elbow, const FVector& Wrist);

	/** Random shape of each overgrowth stalk: where on the arm, angle, length */
	TArray<FVector> OvergrowthShapes;

	/** The Keimpelz pad on the back of the forearm; its size shows how much the pelt holds */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> KeimpelzPad;

	/** The Keimpelz pelt (Boris 2026-11-19): small flat patches growing from her shoulder over the top of the shoulder and down
	 *  her back, as many as the pelt is full; their place along the way, sideways, turn and size */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PeltPatches;

	TArray<FVector4> PeltShapes;

	/** Lays the patches of the pelt on the shoulder and back */
	void UpdatePelt();

	/** Places the pad and sizes it by the pelt; it shrinks while the stalks draw it in */
	void UpdatePad(const FVector& Elbow, const FVector& Wrist, const FVector& Out);

	// --- Funnel leaves, pump and water (Taublatt)

	/** Funnel leaves along the arm, and where each sits: share of the way from shoulder to hand, angle around the arm, size */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Leaves;

	TArray<FVector> LeafShapes;

	/** Opens the leaves at rest and lays them against the arm while aiming; the pump wave swells them in turn */
	void UpdateLeaves(const FVector& Shoulder, const FVector& Elbow, const FVector& Wrist);

	// --- Veil (Mondtraufe): a fringe of Mondtropfen on threads hangs from the cuff, the charges glow as Mondtropfen along the forearm

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> FringeThreads;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> FringeDrops;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> ChargeDrops;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> VeilDropLooks;

	TArray<float> FringeLengths;

	/** How wide the cuff stands open after a cast, fading back (0-1) */
	float VeilFlare = 0.0f;

	void BuildVeilParts(FRandomStream& Random);
	void UpdateVeilParts(const FVector& Elbow, const FVector& Wrist);

	/** Raises the veil before her where she aims */
	void CastVeil();

	/** Where a thrown eye berry lands: under the enemy nearest the aim within reach, or far ahead */
	FVector GetEyeBerryTarget(const FVector& Direction) const;

	/** Where the pump wave is now on the way from shoulder (0) to hand (1); far outside while there is none */
	float GetPumpPosition() const;

	/** How much the wave swells something at the share of the way */
	float GetPumpSwell(float Share) const;

	/** Starts a pump wave at the shoulder; a looping one keeps coming while the jet runs */
	void StartPump(bool bLoop);

	float PumpStartTime = -100.0f;
	bool bPumpLoop = false;

	/** Taps and holds of a water hand: a tap pumps one Tauperle, holding turns into the jet */
	void UpdateWaterFiring(float DeltaTime);

	/** Ends the jet, letting it tear off the barrel */
	void StopJet();

	UPROPERTY(Transient)
	TObjectPtr<class AVaelSapJet> Jet;

	/** Seconds the button has been held, whether this press has pumped its shot, and when the pumped shot leaves the barrel */
	float HoldTime = 0.0f;
	bool bPumpedThisPress = false;
	float PendingShotTime = -1.0f;

	/** 0 = funnels on their stalks, 1 = nested into the barrel in front of the hand; for a rose: 0 open, 1 folded shut */
	float Barrel = 0.0f;

	// --- Rose (Taublatt): petals at the hand, open at rest, folded shut around a hole while aiming

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Petals;

	/** Every petal: ring (0 inner, 1 outer), angle around the rose, own size share */
	TArray<FVector> PetalShapes;

	/** True for a plant whose hand carries a rose */
	bool HasRose() const;

	/** The asset whose meshes and measures the arm shows now: the plant, or the own model of its shadow form */
	const UVaelPlantArmData* Look() const;

	// --- Vine arm (Rußrose): the arm is hidden, thorn vines whip from the shoulder, a big rose sits on it

	/** Builds the vines, the shoulder rose, its light and the pulses, and hides the arm of the body */
	void BuildVineArm();

	/** Moves the vines and the rose, holds an ally or an enemy while the button is held and heals or drains */
	void UpdateVineArm(float DeltaTime);

	/** Two pieces of spline per vine: shoulder to middle, middle to tip */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> ArmVines;

	/** Every vine: angle round the arm, phase of its whipping, share of the length */
	TArray<FVector> ArmVineShapes;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> ShoulderRose;

	UPROPERTY(Transient)
	TObjectPtr<class UPointLightComponent> HeartLight;

	/** Glowing beats running along a holding vine */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> TetherPulses;

	/** True while the bone of the arm is hidden */
	bool bArmHidden = false;

	/** Who the vines hold, how far they have reached out (0 to 1), seconds until they look for someone again */
	TWeakObjectPtr<AActor> TetherTarget;
	float Tether = 0.0f;
	float RetargetCountdown = 0.0f;

	/** Healing or draining gathered over the frames, given out a few times a second */
	float CareGathered = 0.0f;
	float CareCountdown = 0.0f;

	/** The rose: grown on the shoulder (0 to 1), and while it wanders off: where to and how far it has come (negative while home) */
	float RoseGrow = 1.0f;
	FVector RoseAwayPoint = FVector::ZeroVector;
	float RoseAway = -1.0f;
	FVector RoseLocation = FVector::ZeroVector;

	// --- Mortar (Funkenmohn): the hand is a shut bud; held it charges and draws back, let go it throws a capsule

	/** Charges while the button is held, throws when it is let go, shows where the capsule will land */
	void UpdateMortarFiring(float DeltaTime);

	/** Throws the capsule out of the bud with the charge; false when there is no Saft, no shot in the bar, or it is the camp */
	bool ThrowNow(float WithCharge);

	/** Where a throw with the charge lands, on the ground */
	FVector GetThrowTarget(float WithCharge) const;

	/** The capsule sitting in the bud, its material, and the dots of the ring on the ground where it will land */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> BudCapsule;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BudCapsuleMaterial;

	/** The core in the rose (Harzkolben spadix) and its material; a puff of smoke is due in SmokeCountdown seconds */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> SapCore;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CoreMaterial;

	float SmokeCountdown = 0.0f;

	/** The fairies of this hand, and how long its button is held */
	UPROPERTY(Transient)
	TObjectPtr<class AVaelFairyEscort> Escort;

	float FairyHoldTime = -1.0f;
	bool bFairiesLuring = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> TargetDots;

	/** True while the bone of the hand is hidden inside the bud */
	bool bHandHidden = false;

	/** Charge of this press (0 to 1), whether the press is being held, a throw waiting for the arm to come up, and its charge */
	float Charge = 0.0f;
	bool bCharging = false;
	bool bThrowQueued = false;
	float QueuedCharge = 0.0f;

	/** Seconds until the bud can throw again, seconds the arm stays up after a throw, how far the bud has burst open */
	float ThrowCountdown = 0.0f;
	float ThrowHold = 0.0f;
	float BudOpen = 0.0f;
	float MortarDraw = 0.0f;

	// --- Jaw (Schnappwurz, 2026-11-19): the hand is a snapping maw; tapped it snaps close by, held it shoots out on a vine, bites
	// and drags the enemy to her

	/** Snaps on a tap, lunges on a hold */
	void UpdateJawFiring(float DeltaTime);

	/** Places the maw and its vine where the hand is or where the lunge has carried it */
	void UpdateJawLook(float DeltaTime);

	/** Starts a snap (bLunge: shot out on the vine) at the best enemy ahead, or at the air */
	void StartBite(bool bLunge);

	/** The bite lands on the enemy (hurts, holds, drains as Würgmaul; a lunge starts the drag) */
	void LandBite();

	/** The two halves of the maw (with their thorn teeth as children) and the pieces of the lunge vine */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> JawUpper;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> JawLower;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> JawParts;

	/** The maw's own instance of the stalk material (still, glowing red from inside when it opens) */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> JawMaterialInstance;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> JawVine;

	/** The press is held, for how long, whether this press has acted; the bite in progress: seconds into it (negative: none),
	 *  lunge or snap, bites still to come (rooted: two), whom it bites, where the maw strikes, whether it landed; how far the
	 *  maw is open (0 to 1) and how far out on its vine (0 to 1) */
	bool bJawHeld = false;
	float JawHoldTime = 0.0f;
	bool bJawActed = false;
	float BiteTime = -1.0f;
	bool bBiteLunge = false;
	int32 BitesLeft = 0;
	TWeakObjectPtr<AActor> BiteTarget;
	FVector BitePoint = FVector::ZeroVector;
	bool bBiteLanded = false;
	float JawOpen = 0.0f;
	float JawOut = 0.0f;
	FVector JawAim = FVector::ForwardVector;

	/** The one the lunge drags to her and for how long still */
	TWeakObjectPtr<AActor> Dragged;
	float DragLeft = 0.0f;

	// --- Lasso (Schlotwinde): long tendrils hang from the fingers; tapped they lash a fan, held one shoots out as a lasso

	/** Whips on a tap, throws the lasso on a hold, yanks (or slams) when let go */
	void UpdateLassoFiring(float DeltaTime);

	/** The fairy hand: tapped one fairy goes to the enemy ahead, held all of them lure */
	void UpdateFairyCalling(float DeltaTime);

	/** The fan of lashing tendrils in front of her */
	void Whip();

	/** Moves the hanging, aiming or lashing tendrils (world space) */
	void UpdateTendrils(float DeltaTime);

	/** Lets every lasso go, with its end or simply */
	void ReleaseLassos(bool bWithEnd);

	/** Pieces of the tendrils (TendrilCount chains of pieces) and the leaves at their ends */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> Tendrils;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> TendrilTips;

	/** The lassos out now */
	TArray<TWeakObjectPtr<class AVaelBindweedLasso>> Lassos;

	/** The press is held, for how long, and whether this press has thrown its lasso already */
	bool bLassoHeld = false;
	float LassoHoldTime = 0.0f;
	bool bLassoThrown = false;

	/** How far the lash has swung (0 to 1, negative while none), and to which side it swings this time */
	float WhipTime = -1.0f;
	float WhipSide = 1.0f;

	/** Which of the two strokes this arm strikes now (0 the first, 1 the stroke back), when it struck last, the aim it strikes
	 *  along, and whether this stroke has hit yet (it hits when the tendrils pass the middle of the swing) */
	int32 WhipCombo = 0;
	float WhipStartSeconds = -10.0f;
	float LastWhipTime = -10.0f;
	FVector WhipAim = FVector::ForwardVector;
	bool bWhipHit = true;

	/** Hurts, pushes and interrupts everything in the fan the stroke sweeps through */
	void WhipHit();

	/** Golden trumpets along the tendrils */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> TendrilTrumpets;

	/** The swish of a whip stroke: a glowing band along the way the tip went, fading fast (Boris 2026-11-06: the bow must show) */
	UPROPERTY(Transient)
	TObjectPtr<class UProceduralMeshComponent> WhipTrail;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WhipTrailLook;

	/** Where the tip was and when (W) */
	TArray<FVector4> WhipTrailPoints;

	void UpdateWhipTrail(const FVector& Tip, bool bStriking, bool bShadow);

	/** Places the petals around the rose's foot and axis (space of the body mesh); returns where the shots leave */
	FVector UpdateRose(const FVector& Base, const FVector& Axis);

	/** The front of the barrel and the aim, in world space */
	FVector BarrelMuzzle = FVector::ZeroVector;
	FVector BarrelDirection = FVector::ForwardVector;

	/** Shots that come with the reload under way, its seconds left and its whole length */
	int32 ReloadShots = 0;
	float ReloadTimeLeft = 0.0f;
	float ReloadDuration = 0.0f;

	/** Ammunition stalks overgrowing the arm (Windhalm): their shape (along the arm from 0 wrist to 1 shoulder, angle round it,
	 *  length, lean back) and how far each is grown now; the frame time for their growing */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> AmmoStalks;

	TArray<FVector4> AmmoShapes;
	TArray<float> AmmoShown;
	float StalkDelta = 0.0f;

	/** One stalk per share of the bar: fired ones wither from the wrist up, reloaded ones grow back */
	void UpdateAmmoStalks(const FVector& Shoulder, const FVector& Elbow, const FVector& Wrist);

	/** Random roll, angle and length of every arm stalk, fixed when they grow */
	TArray<FVector> WildShapes;

	/** Where the fingertips fired from last, in world space */
	TArray<FVector> Muzzles;
	TArray<FVector> MuzzleDirections;

	/** Flash of every fingertip, 1 right after its shot */
	TArray<float> Flashes;

	/**
	 *  Where a shot leaves, clear for everyone (Boris 2026-10-26): the finger whose turn it is next glows up in a ball of its
	 *  plant's colour and pulls back (Charge), its head flies off as the shot and grows again (TipRegrow 0 gone to 1 there), the
	 *  stalk snaps forward (Kick)
	 */
	TArray<float> TipCharges;
	TArray<float> TipRegrow;
	TArray<float> TipKicks;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> ChargeOrbs;

	/** True for the hands that shoot from their fingertips one after the other (Glutdistel, Windhalm) */
	bool ShootsFromFingers() const;

	/** Glow balls of the charging fingers */
	void UpdateCharge(float DeltaTime);

	bool bFiring = false;
	bool bCrossing = false;
	float FireTime = 0.0f;
	float FireCountdown = 0.0f;
	int32 NextFinger = 0;

	/** Shots in the bar, kept as a float so it can refill slowly; and when the hand fired last */
	float BarShots = 0.0f;
	float LastShotTime = -100.0f;

	float Stance = 0.0f;
	float ShieldStance = 0.0f;
	float Fan = 0.0f;
	float SpinTurns = 0.0f;
	float SpinRate = 0.0f;
};
