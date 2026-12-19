// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "VaelFloromantSettings.generated.h"

class UMaterialInterface;
class USkeletalMesh;
class UStaticMesh;
class UVaelPlantData;
class UVaelPlantArmData;

/** The classes a player can play: the mage of the elements, the Floromant, a fairy who sows plants and calls them to act,
 *  and the engineer, who fires vials from sling and bow. The engineer is a stand-in for now (Boris 2026-11-07): he wears
 *  the body and the spells of the mage until his own model and skills come; only the vials are his already. */
UENUM(BlueprintType)
enum class EVaelHeroClass : uint8
{
	Mage,
	Floromant,
	Engineer
};

/** The way a hero has sworn to at the end of Act II; none before the oath */
UENUM(BlueprintType)
enum class EVaelPath : uint8
{
	None,
	Light,
	Shadow,
	Twilight
};

/**
 *  Values of the Floromant, the fifth class: body, Saft, seed belt, the Ruf des Gartens and the other abilities.
 *  Shown in the project settings under Vael Floromant. The plants themselves are data assets DA_Pflanze_<Id>.
 */
UCLASS(config=Game, defaultconfig, meta = (DisplayName = "Vael Floromant"))
class UVaelFloromantSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	/** Constructor */
	UVaelFloromantSettings();

	/** Returns the settings */
	static const UVaelFloromantSettings* Get() { return GetDefault<UVaelFloromantSettings>(); }

	// --- Body

	/** Body and head of the Floromant, male and female, on the skeleton of the mage */
	UPROPERTY(config, EditAnywhere, Category="Body")
	TSoftObjectPtr<USkeletalMesh> BodyMeshes[2];

	UPROPERTY(config, EditAnywhere, Category="Body")
	TSoftObjectPtr<USkeletalMesh> HeadMeshes[2];

	/** Material of the wings, an instance of M_Floromant_Fluegel with the picture of one wing */
	UPROPERTY(config, EditAnywhere, Category="Body")
	TSoftObjectPtr<UMaterialInterface> WingMaterial;

	/** Size of one wing in cm: width and height */
	UPROPERTY(config, EditAnywhere, Category="Body")
	FVector2D WingSize = FVector2D(62.0f, 94.0f);

	/** Where the wings sit on the back, relative to the middle of the character: back, side, up */
	UPROPERTY(config, EditAnywhere, Category="Body")
	FVector WingRoot = FVector(-14.0f, 5.0f, 48.0f);

	/** Wing beats per second while standing and while moving */
	UPROPERTY(config, EditAnywhere, Category="Body", meta = (ClampMin = 0))
	float WingBeatIdle = 1.1f;

	UPROPERTY(config, EditAnywhere, Category="Body", meta = (ClampMin = 0))
	float WingBeatMoving = 2.4f;

	// --- Hovering

	/** The Floromant doesn't walk, it hovers: height above the ground in cm, how far it bobs and how fast */
	UPROPERTY(config, EditAnywhere, Category="Hovering", meta = (ClampMin = 0))
	float HoverHeight = 25.0f;

	UPROPERTY(config, EditAnywhere, Category="Hovering", meta = (ClampMin = 0))
	float HoverBob = 5.0f;

	UPROPERTY(config, EditAnywhere, Category="Hovering", meta = (ClampMin = 0))
	float HoverBobSpeed = 1.4f;

	// --- Flight

	/** Degrees the body tips into the way it flies at full speed, and how far more while it speeds up, brakes or turns */
	UPROPERTY(config, EditAnywhere, Category="Flight", meta = (ClampMin = 0, ClampMax = 45))
	float FlightLean = 14.0f;

	UPROPERTY(config, EditAnywhere, Category="Flight", meta = (ClampMin = 0, ClampMax = 45))
	float FlightAccelLean = 10.0f;

	/** Change of speed in cm/s per second that counts as hard speeding up or braking */
	UPROPERTY(config, EditAnywhere, Category="Flight", meta = (ClampMin = 1))
	float FlightAccelReference = 1800.0f;

	/** Most degrees the body ever tips, and how quickly it follows (higher = quicker) */
	UPROPERTY(config, EditAnywhere, Category="Flight", meta = (ClampMin = 0, ClampMax = 60))
	float FlightMaxLean = 26.0f;

	UPROPERTY(config, EditAnywhere, Category="Flight", meta = (ClampMin = 0.1))
	float FlightLeanSpeed = 6.0f;

	/** Extra height in cm at full speed: she rises a little when she flies fast and sinks back when she stops */
	UPROPERTY(config, EditAnywhere, Category="Flight", meta = (ClampMin = 0))
	float FlightRise = 18.0f;

	/** Degrees the dangling legs trail behind at full speed */
	UPROPERTY(config, EditAnywhere, Category="Flight", meta = (ClampMin = 0, ClampMax = 60))
	float FlightLegTrail = 14.0f;

	/** How the legs swing after when the body tips: spring stiffness and damping (low damping = more swinging) */
	UPROPERTY(config, EditAnywhere, Category="Flight", meta = (ClampMin = 1))
	float FlightLegStiffness = 40.0f;

	UPROPERTY(config, EditAnywhere, Category="Flight", meta = (ClampMin = 0))
	float FlightLegDamping = 5.0f;

	/** Slow paddling of the hanging legs in degrees, the bend of the knees and how far the toes point down */
	UPROPERTY(config, EditAnywhere, Category="Flight", meta = (ClampMin = 0, ClampMax = 45))
	float FlightLegKick = 6.0f;

	UPROPERTY(config, EditAnywhere, Category="Flight", meta = (ClampMin = 0, ClampMax = 90))
	float FlightKneeBend = 18.0f;

	UPROPERTY(config, EditAnywhere, Category="Flight", meta = (ClampMin = 0, ClampMax = 90))
	float FlightFootPoint = 28.0f;

	/** Seconds of steady fast flight before the wings stop beating and she glides, and seconds between the beats that keep her up */
	UPROPERTY(config, EditAnywhere, Category="Flight", meta = (ClampMin = 0))
	float GlideDelay = 0.8f;

	UPROPERTY(config, EditAnywhere, Category="Flight")
	FVector2D GlidePumpInterval = FVector2D(1.6f, 3.2f);

	// --- Rising, rooting, wind and rain

	/** R3 (Left Ctrl): she rises high above the ground, out of reach of everything on it (fire, water, fields); true = a press switches, false = only while held */
	UPROPERTY(config, EditAnywhere, Category="Flight|Rise")
	bool bRiseToggles = true;

	/** Extra height in cm up high, seconds to get there, Saft per second it costs and share of the speed she flies with up there */
	UPROPERTY(config, EditAnywhere, Category="Flight|Rise", meta = (ClampMin = 0))
	float RiseHeight = 130.0f;

	UPROPERTY(config, EditAnywhere, Category="Flight|Rise", meta = (ClampMin = 0.05))
	float RiseTime = 0.5f;

	UPROPERTY(config, EditAnywhere, Category="Flight|Rise", meta = (ClampMin = 0))
	float RiseSaftPerSecond = 3.0f;

	UPROPERTY(config, EditAnywhere, Category="Flight|Rise", meta = (ClampMin = 0))
	float RiseMoveSpeedScale = 1.15f;

	/** Seconds she must stand firing on the spot before her feet take root, and how long the roots take to grow and to let go.
	 *  Boris 2026-10-27: rooting is a choice on Square now; RootDelay only matters with bAutoRoot */
	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 0))
	float RootDelay = 1.2f;

	/** Rooting by itself while she fires on the spot (the old way) instead of only on Square */
	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting")
	bool bAutoRoot = false;

	/** Rooted in rain or by water (Boris 2026-10-27): the Keimpelz grows this many times faster, and the plant bars fill by
	 *  themselves with this many shots per second */
	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 1))
	float RootedWetKeimpelzScale = 4.0f;

	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 0))
	float RootedWetShotsPerSecond = 1.5f;

	/** Dodging while rooted with no tower to dive to tears the roots out: she is this much slower for the seconds after */
	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 0))
	float TearOutSeconds = 0.8f;

	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 0, ClampMax = 1))
	float TearOutMoveSpeedScale = 0.5f;

	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 0.05))
	float RootGrowTime = 2.0f;

	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 0))
	float UprootTime = 0.3f;

	/** Rooted: her hands hit this much harder, the earth gives Saft per second, and nothing pushes her away */
	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 1))
	float RootedHandPower = 1.25f;

	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 0))
	float RootedSaftPerSecond = 5.0f;

	/** Boris 2026-11-04: stronger roots like the stilts of the mangrove. Arching stilt roots from each shin, how far out they
	 *  reach into the ground in cm, and how thick they are at the leg */
	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 1, ClampMax = 8))
	int32 RootsPerFoot = 4;

	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 5))
	float RootLength = 85.0f;

	/** Boris 2026-11-05: rooted her feet and legs stay where they took root; only the upper body turns towards the aim, at most
	 *  this many degrees to each side, and her shots go no further round than that */
	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 0, ClampMax = 120))
	float MaxRootTwist = 75.0f;

	/** Roots that climb each leg from the toes to the knee, wound round the shin */
	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 0, ClampMax = 6))
	int32 LegRootsPerLeg = 3;

	/** Moss tufts grown over the roots, and a pulse of earth power running up the roots into the legs while she fires rooted (seconds between pulses) */
	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 0, ClampMax = 60))
	int32 RootMossTufts = 22;

	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 0.05))
	float RootPulseInterval = 0.4f;

	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 0.05))
	float RootPulseTime = 0.5f;

	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting")
	FLinearColor RootPulseColor = FLinearColor(0.25f, 0.9f, 0.2f);

	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 0.5))
	float RootThickness = 5.0f;

	/** Thinner roots creeping over the ground from each foot before they dive in */
	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 0, ClampMax = 8))
	int32 CreepingRootsPerFoot = 3;

	/** Bark of the roots: a tiling bark picture laid over the root material, and its colour (dark wet mangrove wood) */
	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting")
	TSoftObjectPtr<class UTexture> RootBarkTexture;

	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting")
	TSoftObjectPtr<class UTexture> RootBarkNormal;

	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting")
	FLinearColor RootBarkTint = FLinearColor(0.62f, 0.5f, 0.4f);

	/** cm of root per repeat of the bark picture along it */
	UPROPERTY(config, EditAnywhere, Category="Flight|Rooting", meta = (ClampMin = 1))
	float RootBarkTile = 35.0f;

	/** Seconds in rain (or wet from a spell) until her wings are soaked, and until they are dry again */
	UPROPERTY(config, EditAnywhere, Category="Flight|Weather", meta = (ClampMin = 0.1))
	float WingSoakTime = 5.0f;

	UPROPERTY(config, EditAnywhere, Category="Flight|Weather", meta = (ClampMin = 0.1))
	float WingDryTime = 12.0f;

	/** Soaked wings carry her this much lower (share of the height), and she cannot glide with them */
	UPROPERTY(config, EditAnywhere, Category="Flight|Weather", meta = (ClampMin = 0, ClampMax = 1))
	float SoakedHeightLoss = 0.5f;

	/** Share of the wind that pushes her while she hovers (twice that up high, none while she stands), and degrees she leans into a full wind */
	UPROPERTY(config, EditAnywhere, Category="Flight|Weather", meta = (ClampMin = 0, ClampMax = 1))
	float WindDrift = 0.18f;

	UPROPERTY(config, EditAnywhere, Category="Flight|Weather", meta = (ClampMin = 0, ClampMax = 30))
	float WindLean = 8.0f;

	/** Wind in cm/s that counts as full wind for leaning and the flutter of the wings */
	UPROPERTY(config, EditAnywhere, Category="Flight|Weather", meta = (ClampMin = 1))
	float WindReference = 500.0f;

	/** Soft shadow under her that tells how high she flies: decal M_Floromant_Schatten, radius in cm on the ground and darkness */
	UPROPERTY(config, EditAnywhere, Category="Flight")
	TSoftObjectPtr<UMaterialInterface> ShadowMaterial;

	UPROPERTY(config, EditAnywhere, Category="Flight", meta = (ClampMin = 0))
	float ShadowRadius = 34.0f;

	UPROPERTY(config, EditAnywhere, Category="Flight", meta = (ClampMin = 0, ClampMax = 1))
	float ShadowStrength = 0.55f;

	// --- Saft

	/** Most Saft the Floromant can hold */
	UPROPERTY(config, EditAnywhere, Category="Saft", meta = (ClampMin = 1))
	float MaxSaft = 100.0f;

	/** Saft that flows back per second; slower than the mana of the mage */
	UPROPERTY(config, EditAnywhere, Category="Saft", meta = (ClampMin = 0))
	float SaftPerSecond = 6.0f;

	// --- Seeds

	/** The four seeds of the seed belt, picked with the d-pad and sown with Square */
	UPROPERTY(config, EditAnywhere, Category="Seeds")
	TArray<TSoftObjectPtr<UVaelPlantData>> SeedBelt;

	/** Folder of the plant data DA_Pflanze_<Id>; plants in the world answer the call by their id */
	UPROPERTY(config, EditAnywhere, Category="Seeds")
	FString PlantDataFolder = TEXT("/Game/Vael/Characters/Floromant/Pflanzen");

	/** Most plants one Floromant can have at once; a new one makes the oldest wither */
	UPROPERTY(config, EditAnywhere, Category="Seeds", meta = (ClampMin = 1))
	int32 MaxPlants = 4;

	/** How far a seed is thrown at most, how long it flies, the seconds between two throws, and how long a plant grows, in cm and seconds */
	UPROPERTY(config, EditAnywhere, Category="Seeds", meta = (ClampMin = 100))
	float ThrowRange = 700.0f;

	UPROPERTY(config, EditAnywhere, Category="Seeds", meta = (ClampMin = 0.1))
	float SeedFlightTime = 0.45f;

	UPROPERTY(config, EditAnywhere, Category="Seeds", meta = (ClampMin = 0))
	float ThrowCooldown = 0.5f;

	UPROPERTY(config, EditAnywhere, Category="Seeds", meta = (ClampMin = 0.1))
	float GrowTime = 1.4f;

	// --- Ruf des Gartens (Circle)

	/** Own and wild plants within this many cm act */
	UPROPERTY(config, EditAnywhere, Category="Ruf des Gartens", meta = (ClampMin = 0))
	float CallRadius = 800.0f;

	/** Seconds they act, and seconds until the next call */
	UPROPERTY(config, EditAnywhere, Category="Ruf des Gartens", meta = (ClampMin = 0.1))
	float CallDuration = 4.0f;

	UPROPERTY(config, EditAnywhere, Category="Ruf des Gartens", meta = (ClampMin = 0))
	float CallCooldown = 3.0f;

	/** Corruption of the region for each light form a Floromant of shadow spoils with the call */
	UPROPERTY(config, EditAnywhere, Category="Ruf des Gartens", meta = (ClampMin = 0))
	float SpoilCorruption = 0.5f;

	// --- Nid price of the shadow forms (the price of each plant is in its DA_Pflanzenarm, category Nid)

	/** All prices of the plants are scaled by this, to tune the whole class at once */
	UPROPERTY(config, EditAnywhere, Category="Nid", meta = (ClampMin = 0))
	float NidPriceScale = 1.0f;

	/** Share of the price that also goes into the corruption of the region she fights in */
	UPROPERTY(config, EditAnywhere, Category="Nid", meta = (ClampMin = 0))
	float NidRegionShare = 0.25f;

	// --- Wurzelgriff (Cross)

	/** Saft, cooldown, radius at the aim point, seconds it holds, damage per second while it chokes */
	UPROPERTY(config, EditAnywhere, Category="Wurzelgriff", meta = (ClampMin = 0))
	float GripCost = 25.0f;

	UPROPERTY(config, EditAnywhere, Category="Wurzelgriff", meta = (ClampMin = 0))
	float GripCooldown = 6.0f;

	UPROPERTY(config, EditAnywhere, Category="Wurzelgriff", meta = (ClampMin = 0))
	float GripRadius = 230.0f;

	UPROPERTY(config, EditAnywhere, Category="Wurzelgriff", meta = (ClampMin = 0))
	float GripDuration = 2.5f;

	UPROPERTY(config, EditAnywhere, Category="Wurzelgriff", meta = (ClampMin = 0))
	float GripDamagePerSecond = 7.0f;

	// --- Wurzelsprung (Triangle)

	/** Saft, cooldown and how far the Floromant can leap to one of its plants */
	UPROPERTY(config, EditAnywhere, Category="Wurzelsprung", meta = (ClampMin = 0))
	float LeapCost = 15.0f;

	UPROPERTY(config, EditAnywhere, Category="Wurzelsprung", meta = (ClampMin = 0))
	float LeapCooldown = 5.0f;

	UPROPERTY(config, EditAnywhere, Category="Wurzelsprung", meta = (ClampMin = 0))
	float LeapRange = 1600.0f;

	// --- Wuchern (L1 + R1)

	/** Saft, cooldown, radius and seconds the plants around grow into their giant form and act */
	UPROPERTY(config, EditAnywhere, Category="Wuchern", meta = (ClampMin = 0))
	float OvergrowthCost = 40.0f;

	UPROPERTY(config, EditAnywhere, Category="Wuchern", meta = (ClampMin = 0))
	float OvergrowthCooldown = 30.0f;

	UPROPERTY(config, EditAnywhere, Category="Wuchern", meta = (ClampMin = 0))
	float OvergrowthRadius = 800.0f;

	UPROPERTY(config, EditAnywhere, Category="Wuchern", meta = (ClampMin = 0))
	float OvergrowthDuration = 10.0f;

	/** Size and strength of the giant form */
	UPROPERTY(config, EditAnywhere, Category="Wuchern", meta = (ClampMin = 1))
	float GiantScale = 1.8f;

	UPROPERTY(config, EditAnywhere, Category="Wuchern", meta = (ClampMin = 1))
	float GiantPower = 1.5f;

	// --- Dornenpeitsche (basic attack, R2)

	/** Reach, damage and seconds between two lashes */
	UPROPERTY(config, EditAnywhere, Category="Dornenpeitsche", meta = (ClampMin = 0))
	float WhipRange = 420.0f;

	UPROPERTY(config, EditAnywhere, Category="Dornenpeitsche", meta = (ClampMin = 0))
	float WhipDamage = 11.0f;

	UPROPERTY(config, EditAnywhere, Category="Dornenpeitsche", meta = (ClampMin = 0))
	float WhipCooldown = 0.55f;

	// --- Vine wall (Schlotwinde)

	/** Length of the wall across, its height and thickness, how many vines make it and how long it stands, in cm and seconds */
	UPROPERTY(config, EditAnywhere, Category="Vine Wall", meta = (ClampMin = 50))
	float WallLength = 420.0f;

	UPROPERTY(config, EditAnywhere, Category="Vine Wall", meta = (ClampMin = 20))
	float WallHeight = 150.0f;

	UPROPERTY(config, EditAnywhere, Category="Vine Wall", meta = (ClampMin = 10))
	float WallThickness = 70.0f;

	UPROPERTY(config, EditAnywhere, Category="Vine Wall", meta = (ClampMin = 2, ClampMax = 24))
	int32 WallRoots = 14;

	UPROPERTY(config, EditAnywhere, Category="Vine Wall", meta = (ClampMin = 1))
	float WallLifetime = 8.0f;

	/** Material of roots and vines (wall, grip, whip), an instance of M_Floromant_Pflanze */
	UPROPERTY(config, EditAnywhere, Category="Vine Wall")
	TSoftObjectPtr<UMaterialInterface> RootMaterial;

	// --- Plant arms

	/** The seed belt of the hands: plants from the repertoire that can be laid on a hand (d-pad up / down picks, left / right lays it on that hand) */
	UPROPERTY(config, EditAnywhere, Category="Plant Arms")
	TArray<TSoftObjectPtr<UVaelPlantArmData>> HandBelt;

	/** Places unlocked on her plant wheel (Boris 2026-11-04): 4 at the start, 5 and 6 towards the end, 7 and 8 at a very high level */
	UPROPERTY(config, EditAnywhere, Category="Plant Arms", meta = (ClampMin = 1, ClampMax = 8))
	int32 HandWheelSlots = 4;

	/** Walking speed while a hand fires: the Floromant lands and braces itself */
	UPROPERTY(config, EditAnywhere, Category="Plant Arms", meta = (ClampMin = 0, ClampMax = 1))
	float FiringMoveSpeedScale = 0.45f;

	/** Degrees the body leans back while firing, and how far the firing arm is stretched towards the aim (0 to 1) */
	UPROPERTY(config, EditAnywhere, Category="Plant Arms", meta = (ClampMin = 0, ClampMax = 40))
	float FiringLean = 14.0f;

	UPROPERTY(config, EditAnywhere, Category="Plant Arms", meta = (ClampMin = 0, ClampMax = 1))
	float FiringArmReach = 1.0f;

	/** Mortar hand (Funkenmohn, Boris 2026-10-26): degrees the stretched arm aims up above the ground, and how far it draws back
	 *  to the shoulder when fully charged (0 = stays stretched, 1 = the hand at the shoulder) */
	UPROPERTY(config, EditAnywhere, Category="Plant Arms|Mortar", meta = (ClampMin = 0, ClampMax = 80))
	float MortarArmPitch = 42.0f;

	UPROPERTY(config, EditAnywhere, Category="Plant Arms|Mortar", meta = (ClampMin = 0, ClampMax = 1))
	float MortarDrawBack = 0.85f;

	/** Dots of the ring that shows where the capsule will land, and their size in cm */
	UPROPERTY(config, EditAnywhere, Category="Plant Arms|Mortar", meta = (ClampMin = 0, ClampMax = 32))
	int32 MortarRingDots = 14;

	UPROPERTY(config, EditAnywhere, Category="Plant Arms|Mortar", meta = (ClampMin = 1))
	float MortarRingDotSize = 6.0f;

	/** Seconds L2 and R2 (Q and E) wait for the other one, so pressing both doesn't set a single tower first */
	UPROPERTY(config, EditAnywhere, Category="Plant Arms", meta = (ClampMin = 0, ClampMax = 0.5))
	float TowerChordDelay = 0.1f;

	/** Seconds the d-pad down is held to drink a healing potion instead of paging the belt */
	UPROPERTY(config, EditAnywhere, Category="Plant Arms", meta = (ClampMin = 0.1, ClampMax = 2))
	float PotionHoldTime = 0.4f;

	// --- Towers (L2 / R2, Boris 2026-10-26): the arm plant is stuck into the ground and grows into a tower that fires on its
	// own; the arm grows back before it is a plant hand again. Two towers close together fuse into a symbiosis

	/** Height of a tower in cm, how far ahead of her it is planted, seconds it stands and Saft it costs */
	UPROPERTY(config, EditAnywhere, Category="Towers", meta = (ClampMin = 50))
	float TowerHeight = 200.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers", meta = (ClampMin = 0))
	float TowerPlantDistance = 110.0f;

	/** Aimed towers (Boris 2026-11-19): L2 / R2 held longer than this (seconds) shows a mark on the ground where the tower goes;
	 *  the mark wanders out to the range (cm) the longer it is held, ahead where she looks. Both held: the seed of the pair */
	UPROPERTY(config, EditAnywhere, Category="Towers", meta = (ClampMin = 0.1, ClampMax = 1))
	float TowerAimHold = 0.3f;

	UPROPERTY(config, EditAnywhere, Category="Towers", meta = (ClampMin = 100))
	float TowerAimRange = 900.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers", meta = (ClampMin = 1))
	float TowerLifetime = 20.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers", meta = (ClampMin = 0))
	float TowerSaftCost = 15.0f;

	/** Seconds the arm needs to grow back after it went into the ground */
	UPROPERTY(config, EditAnywhere, Category="Towers", meta = (ClampMin = 0))
	float TowerRegrowTime = 6.0f;

	/** Towers a player can have standing at once; a new one makes the oldest wither */
	UPROPERTY(config, EditAnywhere, Category="Towers", meta = (ClampMin = 1, ClampMax = 6))
	int32 MaxTowers = 2;

	/** A tower fires the shot of its plant this many times slower than the hand, and a little bigger */
	UPROPERTY(config, EditAnywhere, Category="Towers", meta = (ClampMin = 1))
	float TowerFireIntervalScale = 3.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers", meta = (ClampMin = 0.1))
	float TowerShotScale = 1.25f;

	/** Two towers closer than this (cm, from foot to foot) grow together into a symbiosis; small, so towers can stand apart on purpose */
	UPROPERTY(config, EditAnywhere, Category="Towers|Symbiosis", meta = (ClampMin = 50))
	float SymbiosisRadius = 300.0f;

	/** Seconds the fused tower stands longer, and seconds the vines need to grow together */
	UPROPERTY(config, EditAnywhere, Category="Towers|Symbiosis", meta = (ClampMin = 0))
	float SymbiosisLifetimeBonus = 8.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Symbiosis", meta = (ClampMin = 0.05))
	float SymbiosisGrowTime = 1.8f;

	/** Crossing the hands (L1 + R1 + Cross): Saft it costs, more for a held cross, and shots it takes from each bar */
	UPROPERTY(config, EditAnywhere, Category="Towers|Symbiosis", meta = (ClampMin = 0))
	float CrossSaftCost = 12.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Symbiosis", meta = (ClampMin = 0))
	float CrossChargedSaftCost = 20.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Symbiosis", meta = (ClampMin = 0))
	int32 CrossBarShots = 3;

	/** Seconds the knot of the crossed hands stays at the hands */
	UPROPERTY(config, EditAnywhere, Category="Towers|Symbiosis", meta = (ClampMin = 0.1))
	float CrossShowTime = 0.8f;

	/** Kreuzschuss on its own button (Boris 2026-10-27): the hands stop firing and grow together, the knot swells for this many
	 *  seconds before the pair acts; held longer it charges up to a full cross at the second time. She is slower meanwhile */
	UPROPERTY(config, EditAnywhere, Category="Towers|Symbiosis", meta = (ClampMin = 0.05))
	float CrossChargeTime = 0.5f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Symbiosis", meta = (ClampMin = 0.1))
	float CrossFullChargeTime = 1.4f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Symbiosis", meta = (ClampMin = 0, ClampMax = 1))
	float CrossMoveSpeedScale = 0.5f;

	/** Turmruf (L2 + R2, Boris 2026-10-27): her towers within the call grow into their giant form for the seconds, taller, and
	 *  fire this many times as often */
	UPROPERTY(config, EditAnywhere, Category="Towers", meta = (ClampMin = 1))
	float TowerCallSeconds = 6.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers", meta = (ClampMin = 1))
	float TowerCallFireScale = 2.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers", meta = (ClampMin = 1))
	float TowerCallSizeScale = 1.35f;

	/** Plants whose tower curls over like a question mark, bent like a rearing snake (Boris 2026-11-06): the column rises,
	 *  turns over at the top, the neck hangs down and the head lifts again so the plant looks straight ahead; it shoots flat
	 *  and straight like the arms */
	UPROPERTY(config, EditAnywhere, Category="Towers")
	TArray<FName> HookTowerPlants = { TEXT("Glutdistel"), TEXT("Taublatt"), TEXT("Windhalm") };

	/** Height of the hanging crown of a question-mark tower and how far in front of the foot, as parts of the tower height */
	UPROPERTY(config, EditAnywhere, Category="Towers", meta = (ClampMin = 0.2, ClampMax = 0.9))
	float HookHeadHeight = 0.55f;

	/** Turm-Baukasten (Boris 2026-12-18): towers of root wood whose head is a Dornenfaust, many plant heads of normal size pressed
	 *  together into one fist that keeps the drumfire; wooden claws close round it at rest and spread open in a fight */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist")
	TArray<FName> FistTowerPlants = { TEXT("Glutdistel") };

	/** Heads in the fist of a young tower (the Vielköpfig path grows more later) */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 3, ClampMax = 20))
	int32 FistHeads = 16;

	/** Root wood strands that twist up into the neck of a young tower */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 1, ClampMax = 4))
	int32 FistStrands = 3;

	/** Radius of the ball the heads are pressed into, cm */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 5))
	float FistRadius = 24.0f;

	/** Size of the heads in the fist against a head on a stalk */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 0.5))
	float FistHeadScale = 1.5f;

	/** The root wood neck of a fist tower is laid thinner than a dragon's, so the fist stays the biggest thing */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 0.2))
	float FistNeckSlim = 0.7f;

	/** Wooden claws round the fist */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 0, ClampMax = 10))
	int32 FistClaws = 6;

	/** Young tower (Boris 2026-12-18): before the fist grows the tower is a small thin arm of root wood carrying a single head */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 1, ClampMax = 4))
	int32 FistYoungStrands = 1;

	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 1, ClampMax = 5))
	int32 FistYoungHeads = 1;

	/** Height of the young tower against a grown one */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 0.2, ClampMax = 1))
	float FistYoungSize = 0.6f;

	/** How thin the young arm is laid against the grown neck */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 0.1, ClampMax = 1))
	float FistYoungSlim = 0.55f;

	/** Adernbaum knots that grow the young arm into the Dornenfaust: the first of each tower path (Boris 2026-12-18: the fist is stage 1 of all three) */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist")
	TArray<FName> FistGrownNodes = { TEXT("t_F0"), TEXT("t_E0"), TEXT("t_W0") };

	/** Test switch: every fist tower is grown at once */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist")
	bool bFistAlwaysGrown = false;

	/** Vielköpfig (Boris 2026-12-18): these knots let a tower carry as many necks as FistNeckCaps says ("Zweiter Kopf" 2, "Drei Köpfe" 3,
	 *  "Nachwachsen" 5). Each further neck grows from the plant in her other hand, rooted at a tower that stands (option A) */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist")
	TArray<FName> FistNeckNodes = { TEXT("t_F2"), TEXT("t_F4"), TEXT("t_F4b") };

	UPROPERTY(config, EditAnywhere, Category="Towers|Fist")
	TArray<int32> FistNeckCaps = { 2, 3, 5 };

	/** From the first of FistNeckNodes on only one tower stands, the two are united in it (Boris 2026-12-18); it stands this much longer */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 1))
	float FistOneTowerLifeScale = 2.0f;

	/** How close to a standing tower she must root the plant of her hand for it to grow as a new neck there, cm */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 50))
	float FistGraftRange = 600.0f;

	/** Drachenweg stage 2 ("Schuppen und Kiefer"): the single head hits this much harder, against the two necks of Vielköpfig */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist")
	FName FistDragonNode = TEXT("t_E2");

	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 1))
	float FistDragonDamage = 2.0f;

	/** Drachenweg stage 3 ("Holzschädel"): the dragon skull of root wood closes over the fist */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist")
	FName FistSkullNode = TEXT("t_E4");

	/** Size of the wooden jaw and skull round the fist (1 = as big as a dragon head on a 2 m tower) */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 0.1))
	float FistJawScale = 1.1f;

	/** The grown dragon stands this much bigger than the tower it broke out of (Boris 2026-12-18: the last stage must feel like a big upgrade) */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 1))
	float DragonSizeScale = 1.8f;

	/** Test switch: with bFistAlwaysGrown the tower grows this many necks of its own plant at once */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 1, ClampMax = 5))
	int32 FistTestNecks = 1;

	/** Degrees between the necks of a many-necked tower, fanned out round the look */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 5, ClampMax = 80))
	float FistNeckSpread = 34.0f;

	/** Heads in each fist once there are several necks */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 3, ClampMax = 20))
	int32 FistHeadsPerNeck = 10;

	/** Wooden claws round each fist once there are several necks */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 0, ClampMax = 10))
	int32 FistClawsPerNeck = 4;

	/** Size of each fist once there are several necks */
	UPROPERTY(config, EditAnywhere, Category="Towers|Fist", meta = (ClampMin = 0.3, ClampMax = 1))
	float FistMultiScale = 0.85f;

	UPROPERTY(config, EditAnywhere, Category="Towers", meta = (ClampMin = 0, ClampMax = 1))
	float HookHeadReach = 0.72f;

	/** Plant dragon neck (Boris 2026-11-19): how stiff the head follows its pose (the curl and the dip follow slower), how far the
	 *  drumfire sweeps to each side in degrees, and how far the neck reaches out to bite as parts of the tower height */
	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 5))
	float DragonNeckStiffness = 40.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0, ClampMax = 60))
	float DragonSweepDegrees = 22.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0.5, ClampMax = 3))
	float DragonBiteReach = 1.5f;

	/** The bite: fire damage, seconds the bitten one burns, push away in cm/s, seconds between two bites */
	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonBiteDamage = 18.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonBiteBurnSeconds = 3.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonBiteKnockback = 420.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0.5))
	float DragonBiteInterval = 2.2f;

	/** Dampfdrache: seconds the steam jet lasts, how far it reaches and how wide it scalds (cm, against a 2 m tower), its fire
	 *  damage per second on whoever stands in the jet, and the clouds it leaves: seconds they hang, their radius, their damage
	 *  per second */
	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0.2))
	float DragonSteamSeconds = 1.3f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 100))
	float DragonSteamReach = 700.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 20))
	float DragonSteamWidth = 110.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonSteamDamagePerSecond = 30.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0.5))
	float DragonSteamCloudSeconds = 5.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 50))
	float DragonSteamCloudRadius = 170.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonSteamCloudDamage = 4.0f;

	/** Donnerdrache: seconds the breath lasts (two strikes in it), lightning damage of the first strike on the first enemy,
	 *  enemies it leaps on to after that, how far one leap reaches (cm), the damage kept at each leap; wet enemies or those in
	 *  steam carry it this many leaps further and this many times as far */
	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0.3))
	float DragonThunderSeconds = 0.8f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonThunderDamage = 40.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	int32 DragonThunderJumps = 4;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 100))
	float DragonThunderJumpRange = 550.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0, ClampMax = 1))
	float DragonThunderJumpKeep = 0.8f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	int32 DragonThunderWetJumps = 1;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 1))
	float DragonThunderWetRange = 1.6f;

	/** Glutglasdrache: seconds the sun beam lasts, its fire damage per second, reach and half width (cm, against a 2 m tower; a thin beam),
	 *  and the trail of burning ground it leaves: seconds between two fires, their radius, seconds they burn, damage per second */
	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0.3))
	float DragonSunSeconds = 1.6f;

	/** Sturmgrasdrache (Boris 2026-12-18): each wing beat sends two whirlwinds out from both sides, which wander inwards and
	 *  drag the enemies together; over fire they turn into fire whirls. Damage per second, radius and wandering speed (cm),
	 *  seconds they last, pull speed (cm/s), and how far apart they start */
	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonWhirlDamagePerSecond = 10.0f;

	/** Erddrache (Boris 2026-12-18): this much bigger than the other dragons, but sunk into the earth by this share of its height;
	 *  roots, their reach (cm), how long a touch holds, the bite from below (damage, seconds held after it) and the pause between bites */
	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 1))
	float DragonEarthSize = 1.7f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0, ClampMax = 0.9))
	float DragonEarthSink = 0.55f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 3, ClampMax = 16))
	int32 DragonEarthRoots = 12;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 200))
	float DragonEarthRootReach = 1100.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0.1))
	float DragonEarthHoldSeconds = 1.2f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonEarthBiteDamage = 45.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonEarthBiteStun = 1.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonEarthBitePause = 2.5f;

	/** Frostdrache: seconds in its frost breath until an enemy freezes (a wet one at once) */
	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonFrostFreezeAfter = 0.6f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonFrostFreezeSeconds = 2.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonFrostSlowSeconds = 2.5f;

	/** Frostdrache: the decal of hoarfrost on the ground along where its breath touches it (parameter Deckung fades it) */
	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon")
	TSoftObjectPtr<UMaterialInterface> DragonFrostFilmMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Vael/Effects/Eis/M_Vael_Frostfilm.M_Vael_Frostfilm")));

	/** Frostdrache: seconds a frost film lies on the ground */
	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 1))
	float DragonFrostFilmSeconds = 6.0f;

	/** Frostdrache: the dense, frosted ice the stones of its frost turn to where the breath comes down */
	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon")
	TSoftObjectPtr<UMaterialInterface> DragonIceMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Vael/Effects/Eis/M_Vael_Eiskristall.M_Vael_Eiskristall")));

	/** Erddrache: the stone grown into its neck and skull */
	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon")
	TSoftObjectPtr<UStaticMesh> DragonStoneMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Megascans/3D_Assets/HovsBeachRock/SM_HovsBeachRock.SM_HovsBeachRock")));

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 50))
	float DragonWhirlRadius = 190.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonWhirlSpeed = 240.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0.5))
	float DragonWhirlSeconds = 3.5f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonWhirlPull = 520.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonWhirlSpread = 260.0f;

	/** The other beat: a blast of air ahead that throws enemies back, with the cutting blades in it. Reach (cm), half angle (degrees), damage, knockback (cm/s) */
	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 100))
	float DragonBlastReach = 750.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 5, ClampMax = 90))
	float DragonBlastAngle = 35.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonBlastDamage = 8.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonBlastKnockback = 650.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonSunDamagePerSecond = 45.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 100))
	float DragonSunReach = 900.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 10))
	float DragonSunHalfWidth = 35.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0.05))
	float DragonSunFireInterval = 0.12f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 10))
	float DragonSunFireRadius = 80.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0.5))
	float DragonSunFireSeconds = 4.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonSunFireDamage = 6.0f;

	/** Flutdrache: seconds the water jet lasts, its reach and half width (cm, against a 2 m tower), its water damage per second
	 *  on the one it strikes, and how hard it pushes them away (cm/s, every 0.15 s) */
	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0.3))
	float DragonFloodSeconds = 1.2f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 100))
	float DragonFloodReach = 800.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 10))
	float DragonFloodHalfWidth = 50.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonFloodDamagePerSecond = 25.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon", meta = (ClampMin = 0))
	float DragonFloodPush = 350.0f;

	/** The root wood every plant dragon shares (Boris 2026-11-19, the wood dragon of his reference pictures): skull with the
	 *  hooked beak, lower jaw (origin at its hinge), braided strands for neck and wings, a thin root for fibres; the plants only
	 *  colour M_Wurzelholz (veins, accent) and adorn it. Made by Tools/Drache/wurzelholz.py and Scripts/CreateWurzelholzKit.py */
	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon")
	TSoftObjectPtr<UMaterialInterface> DragonWoodMaterial;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon")
	TSoftObjectPtr<UStaticMesh> DragonSkullMesh;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon")
	TSoftObjectPtr<UStaticMesh> DragonJawMesh;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon")
	TArray<TSoftObjectPtr<UStaticMesh>> DragonStrandMeshes;

	UPROPERTY(config, EditAnywhere, Category="Towers|Dragon")
	TSoftObjectPtr<UStaticMesh> DragonFibreMesh;

	/** Glass of the Glimmklee dome, M_Floromant_Glaskugel (made by Scripts/CreateFloromantKit.py) */
	UPROPERTY(config, EditAnywhere, Category="Towers|Symbiosis")
	TSoftObjectPtr<UMaterialInterface> GlassMaterial;

	/** Root net: rooted, the Ruf des Gartens runs as a wave through roots under the ground from her feet; its speed in cm/s
	 *  and how much farther it reaches than the call */
	UPROPERTY(config, EditAnywhere, Category="Towers|Root Net", meta = (ClampMin = 100))
	float RootWaveSpeed = 1400.0f;

	UPROPERTY(config, EditAnywhere, Category="Towers|Root Net", meta = (ClampMin = 1))
	float RootNetReach = 1.5f;

	/** A tower the wave reaches fires at once, this much stronger */
	UPROPERTY(config, EditAnywhere, Category="Towers|Root Net", meta = (ClampMin = 1))
	float RootWaveTowerPower = 1.5f;

	// --- Keimpelz: a moss pelt the Floromant carries; it grows back slowly, harvested Keimpelz fills it at once, reloading the hands takes from it

	/** Most Keimpelz the pelt holds, and how much it has at the start */
	UPROPERTY(config, EditAnywhere, Category="Keimpelz", meta = (ClampMin = 1))
	float KeimpelzMax = 100.0f;

	/** Keimpelz the pelt grows back per second */
	UPROPERTY(config, EditAnywhere, Category="Keimpelz", meta = (ClampMin = 0))
	float KeimpelzGrowPerSecond = 1.0f;

	/** Keimpelz one shot of a plant bar costs when reloading */
	UPROPERTY(config, EditAnywhere, Category="Keimpelz", meta = (ClampMin = 0))
	float KeimpelzPerShot = 1.0f;

	/** Keimpelz a Floromant gets from picking a Keimpelz in the world (after rain) */
	UPROPERTY(config, EditAnywhere, Category="Keimpelz", meta = (ClampMin = 0))
	float KeimpelzPerHarvest = 40.0f;

	/** Compendium id of the Keimpelz in the world (the former Rußmoos keeps its old id) */
	UPROPERTY(config, EditAnywhere, Category="Keimpelz")
	FName KeimpelzHarvestId = TEXT("Russmoos");

	/** Seconds a reload takes; the hands can't fire meanwhile */
	UPROPERTY(config, EditAnywhere, Category="Keimpelz", meta = (ClampMin = 0.05))
	float ReloadTime = 0.6f;

	/** The moss pad on the forearm that shows the pelt, and its size in cm when the pelt is full */
	UPROPERTY(config, EditAnywhere, Category="Keimpelz")
	TSoftObjectPtr<UStaticMesh> KeimpelzPadMesh;

	UPROPERTY(config, EditAnywhere, Category="Keimpelz", meta = (ClampMin = 1))
	float KeimpelzPadSize = 16.0f;

	/** Plants whose arms are overgrown with their own stalks as ammunition (Boris 2026-11-06, Windhalm first): one stalk for
	 *  each share of the plant bar; firing takes them one by one from the wrist up the arm, until only the Keimpelz is left,
	 *  and the reload grows them back */
	UPROPERTY(config, EditAnywhere, Category="Ammo stalks")
	TArray<FName> AmmoStalkPlants = { TEXT("Windhalm") };

	/** Plants whose arm grows out of the root wood of the dragons (Boris 2026-11-19, Glutdistel first): a braided trunk winds up
	 *  the forearm, forks at the wrist like the plant into branches and twigs, and the stalks of the plant with their heads grow
	 *  out of the twigs; the winding and wild stalks of the plant are left away */
	UPROPERTY(config, EditAnywhere, Category="Plant Arms")
	TArray<FName> WoodArmPlants = { TEXT("Glutdistel") };

	/** How many stalks a full bar is, and their length in cm */
	UPROPERTY(config, EditAnywhere, Category="Ammo stalks", meta = (ClampMin = 1, ClampMax = 120))
	int32 AmmoStalkCount = 44;

	UPROPERTY(config, EditAnywhere, Category="Ammo stalks", meta = (ClampMin = 1))
	float AmmoStalkLength = 17.0f;

	// --- The fire limb of the Adernbaum (Boris 2026-12-13, Floromant/VaelFireLimb)

	/** The plants of the fire limb, and how many must have bloomed in the garden for its two arts, for their two boons each, and
	 *  for the masters of her way */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb")
	TArray<FName> FireLimbPlants = { TEXT("Glutdistel"), TEXT("Glimmklee"), TEXT("Harzkolben"), TEXT("Funkenmohn"), TEXT("Firnglut") };

	UPROPERTY(config, EditAnywhere, Category="Fire Limb", meta = (ClampMin = 1))
	int32 LimbPlantsForArt = 3;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb", meta = (ClampMin = 1))
	int32 LimbPlantsForBoons = 4;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb", meta = (ClampMin = 1))
	int32 LimbPlantsForMaster = 5;

	/** Flammenwerfer: both heads together; reach and how fast the flame widens (cm aside per cm ahead) */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames", meta = (ClampMin = 0))
	float FlameDamagePerSecond = 34.0f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames", meta = (ClampMin = 0))
	float FlameSaftPerSecond = 16.0f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames", meta = (ClampMin = 100))
	float FlameReach = 620.0f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames", meta = (ClampMin = 0))
	float FlameWiden = 0.16f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames", meta = (ClampMin = 0))
	float FlameLight = 24.0f;

	/** How far the necks of wood shoot out beyond her hands, in cm */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames", meta = (ClampMin = 0))
	float FlameNeckLength = 85.0f;

	/** The jet out of the nozzle in the mouth: a cone 1 m long, and its looks (Scripts/CreateAdernbaumKit.py) */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames")
	TSoftObjectPtr<UStaticMesh> FlameJetMesh;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames")
	TSoftObjectPtr<UMaterialInterface> FlameJetMaterial;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames")
	TSoftObjectPtr<UMaterialInterface> BlackJetMaterial;

	/** Cards of the red and golden fire from the dragon heads (Scripts/CreateAdernbaumKit.py) */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames")
	TSoftObjectPtr<UMaterialInterface> DragonFireCardMaterial;

	/** Cards of the black fire of Schwarzbrand and Zwei Flammen (Scripts/CreateAdernbaumKit.py) */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames")
	TSoftObjectPtr<UMaterialInterface> BlackFireCardMaterial;

	/** Weissglut: seconds until the flame is hottest, and how much stronger it is then */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames", meta = (ClampMin = 0.1))
	float FlameWhiteHeatSeconds = 3.5f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames", meta = (ClampMin = 1))
	float FlameWhiteHeatPower = 1.8f;

	/** Brandspur: the fires left on the ground */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames", meta = (ClampMin = 10))
	float FlameTrailRadius = 90.0f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames", meta = (ClampMin = 0.1))
	float FlameTrailSeconds = 3.0f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames", meta = (ClampMin = 0))
	float FlameTrailDamage = 6.0f;

	/** Drachenodem: what the golden fire heals a teammate; Schwarzbrand: how much stronger it is and what it costs her;
	 *  Zwei Flammen: seconds each arm burns before the other takes over */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames", meta = (ClampMin = 0))
	float GoldenFireHealPerSecond = 8.0f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames", meta = (ClampMin = 1))
	float BlackFirePower = 1.5f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames", meta = (ClampMin = 0))
	float BlackFireLifePerSecond = 4.0f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Flames", meta = (ClampMin = 0.1))
	float FlameTurnSeconds = 0.9f;

	/** The improvements of the fire plants. Glutdistel: seconds until it fires fastest and its interval then; seeds that stick:
	 *  seconds they wait for more, how many at most, and how much harder each further one makes the burst */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Plants", meta = (ClampMin = 0.1))
	float ThistleHeatSeconds = 3.5f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Plants", meta = (ClampMin = 0.1, ClampMax = 1))
	float ThistleFastestInterval = 0.5f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Plants", meta = (ClampMin = 0.1))
	float StuckSeedSeconds = 1.1f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Plants", meta = (ClampMin = 1))
	int32 MaxStuckSeeds = 10;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Plants", meta = (ClampMin = 0))
	float StuckSeedBonus = 0.05f;

	/** Glimmklee: how much larger the dome is; swallowed fire that makes a beam, and the share of it the beam deals */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Plants", meta = (ClampMin = 1))
	float LargeDomeScale = 1.4f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Plants", meta = (ClampMin = 1))
	float DomeBeamFire = 18.0f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Plants", meta = (ClampMin = 0))
	float DomeBeamShare = 2.0f;

	/** Harzkolben: how far pitch reaches from one to the next, how fast it draws them together, what the running fire deals */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Plants", meta = (ClampMin = 10))
	float PitchFireRange = 450.0f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Plants", meta = (ClampMin = 0))
	float PitchPullSpeed = 260.0f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Plants", meta = (ClampMin = 0))
	float PitchFireDamage = 12.0f;

	/** Funkenmohn: share of the first burst the second one has; the giant capsule: size and radius, damage, and the longer pause */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Plants", meta = (ClampMin = 0))
	float SecondBurstShare = 0.7f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Plants", meta = (ClampMin = 1))
	float GiantCapsuleScale = 1.55f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Plants", meta = (ClampMin = 1))
	float GiantCapsuleDamage = 1.9f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Plants", meta = (ClampMin = 1))
	float GiantCapsulePause = 1.8f;

	/** Firnglut: Saft (or mana) everyone in its warmth gets per second */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Plants", meta = (ClampMin = 0))
	float EmberSaftPerSecond = 5.0f;

	/** Glutrinde: the armour for the two bodies (man, woman) and the loose pieces that fly off (Scripts/CreateGlutrinde.py) */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Bark")
	TSoftObjectPtr<USkeletalMesh> BarkMeshes[2];

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Bark")
	TArray<TSoftObjectPtr<UStaticMesh>> BarkPieceMeshes;

	/** Damage it takes before it is all broken, what it costs, seconds until it can grow again, seconds it takes to close */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Bark", meta = (ClampMin = 1))
	float BarkStrength = 80.0f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Bark", meta = (ClampMin = 0))
	float BarkSaftCost = 40.0f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Bark", meta = (ClampMin = 0))
	float BarkCooldown = 20.0f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Bark", meta = (ClampMin = 0.1))
	float BarkGrowSeconds = 1.5f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Bark", meta = (ClampMin = 0))
	float BarkLight = 1.1f;

	/** Who strikes her from this close burns and takes this much */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Bark", meta = (ClampMin = 0))
	float BarkThornReach = 320.0f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Bark", meta = (ClampMin = 0))
	float BarkThornDamage = 8.0f;

	/** Hitze trinken: Saft per damage of enemy fire */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Bark", meta = (ClampMin = 0))
	float BarkFireToSaft = 0.6f;

	/** Aufplatzen: the sparks of every patch that breaks off */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Bark", meta = (ClampMin = 0))
	float BarkSparkDamage = 5.0f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Bark", meta = (ClampMin = 10))
	float BarkSparkRadius = 190.0f;

	/** Brandopfer: share of the swallowed blows the explosion deals; Glutwechsel: swallowed fire that makes it go back;
	 *  Aus der Asche: seconds until she can rise again */
	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Bark", meta = (ClampMin = 0))
	float BarkSacrificeShare = 0.8f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Bark", meta = (ClampMin = 1))
	float BarkFireTurn = 25.0f;

	UPROPERTY(config, EditAnywhere, Category="Fire Limb|Bark", meta = (ClampMin = 0))
	float AshRiseCooldown = 120.0f;

	/** Health a plant of the Floromant gets back from one Tauperle of water (a jet gives it bit by bit); the water heals no one else */
	UPROPERTY(config, EditAnywhere, Category="Watering", meta = (ClampMin = 0))
	float PlantWaterHealth = 6.0f;
};
