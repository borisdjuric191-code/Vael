// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Magic/VaelElementTypes.h"
#include "VaelPlantArmData.generated.h"

class UMaterialInterface;
class UNiagaraSystem;
class UStaticMesh;
class UTexture;
class UTexture2D;
class UVaelElementSource;
class UVaelPlantData;

/** What an Erbanlage (gene) of a plant changes on the arm of the Floromant */
UENUM(BlueprintType)
enum class EVaelGeneEffect : uint8
{
	/** Damage of every shot, whip, burst and capsule: + Amount (0.15 = +15 %) */
	Damage,
	/** Shots come faster: the time between shots is divided by 1 + Amount */
	FireSpeed,
	/** Each shot costs less Saft: - Amount */
	SaftCost,
	/** The shadow form drinks less Nid: its price - Amount */
	NidPrice
};

/** The own way of a plant of the Sturmzinnen to fight (night goal 02.12.2026, Floromant arms of the ten Tripo plants); each
 *  is unlike every arm she had before (Floromant/VaelArmSpecial.cpp says how they work) */
UENUM(BlueprintType)
enum class EVaelArmSpecial : uint8
{
	None,
	/** Raureifdorn: ice needles in a line; the third hit within a few seconds freezes (shadow Frostbiss: the second) */
	FrostNeedles,
	/** Blitzbart: a bolt to the enemy ahead that leaps on, and to every wet one near (shadow Aschbart: further, burning) */
	ChainLightning,
	/** Kliffsegel: a gust throws enemies back and lifts her on an updraft to glide (shadow Sturzsegel: throws them up) */
	Gust,
	/** Glasurbluete: porcelain glaze on an ally that swallows hits and bursts into shards (shadow Scherbenbluete: on an enemy) */
	Glaze,
	/** Orgelrohr: a deep tone in a long cone that breaks off every attack, the harder the more it hits (shadow Klagerohr: fear) */
	Resonance,
	/** Buecherschwamm: a cloud of spores that marks everyone in it, they take more damage (shadow Tintenfaeule: it rots them) */
	Spores,
	/** Firnlilie: a wall of ice across the way that holds back whoever walks (shadow Firngrab: ice bursts up under enemies) */
	IceWall,
	/** Firnglut: an ember in the snow; allies in its warmth thaw and walk freely, enemies burn, frozen ones crack (light only) */
	Ember,
	/** Schweigedorn: a thorn that silences an enemy, its blows go dull and its attack breaks off (light only) */
	Silence,
	/** Sturmauge: a storm eye: wind keeps enemies out of the calm core and pulls them onto the ring, where lightning strikes (shadow Nidauge) */
	StormEye,
	/** Milchstern: a drop of starlight falls on an ally, whose blows grow stronger for a while (shadow Gallstern: a curse on an enemy,
	 *  it takes more damage, and when it dies the curse leaps on) */
	StarDrop,
	/** Hainschoessling: cleanses the land around her: conditions, poison and enemy ground areas go, a little corruption too (shadow
	 *  Wundtrieb: wounds that don't close, enemies bleed and can't heal) */
	Cleanse,
	/** Blasenfarn: three bubbles round an ally, each swallows a blow and throws back (shadow Faulgasfarn: gas bubbles that fire
	 *  makes explode). This one and the three after it live in VaelWildGrowth */
	Bubbles,
	/** Honigkanne: a pitcher lures enemies, they stick in its honey (shadow Schlundkanne: acid) */
	Honey,
	/** Aschblase: a bladder bursts into smoke that blinds (shadow: the smoke burns) */
	Smoke,
	/** Wetterkerze: shows enemies to all, lightning strikes whoever hurts a friend near it (shadow Irrkerze: it calls them) */
	WeatherCandle
};

/** One Erbanlage: its name on the plate, what it does in words, and its effect */
USTRUCT(BlueprintType)
struct FVaelGene
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gene")
	FText Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gene")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gene")
	EVaelGeneEffect Effect = EVaelGeneEffect::Damage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gene", meta = (ClampMin = 0, ClampMax = 1))
	float Amount = 0.15f;
};

/** A tier of Erbanlagen: the Floromant takes one of its options into her (Keimgeflecht) */
USTRUCT(BlueprintType)
struct FVaelGeneTier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gene")
	TArray<FVaelGene> Options;
};

/** A labelled figure on the plate of a plant, like on an old naturalist's plate ("Fig. 1 Herzblüte") */
USTRUCT(BlueprintType)
struct FVaelPlateFigure
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plate")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plate")
	FText Note;
};

/**
 *  A plant the hands of a Floromant turn into (DA_Pflanzenarm_<Id>): the stalks that grow out of fingers, forearm and
 *  upper arm, and the shots the fingertips fire while the button of the hand is held.
 *  Every stalk mesh stands on +Z with its pivot at the base and carries a vertex colour ramp from 0 at the base to 1 at
 *  the tip; the arm bends it along a spline, the material M_Halm sways, spins and grows it.
 */
UCLASS(BlueprintType)
class UVaelPlantArmData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	/** The plant itself: name, shadow name and colours on the seed belt */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plant")
	TSoftObjectPtr<UVaelPlantData> Plant;

	// --- Look

	/** Stalks that grow out of the fingers, long, ending in the head of the plant; picked in turn per finger */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TArray<TSoftObjectPtr<UStaticMesh>> FingerMeshes;

	/** Stalks that wind around the forearm and grow wild from the upper arm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TArray<TSoftObjectPtr<UStaticMesh>> ArmMeshes;

	/** Optional head on the end of every finger stalk (like the ball of the Glutdistel); none for plants whose stalk ends in it already */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UStaticMesh> TipMesh;

	/** Size of the head in cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0))
	float TipSize = 10.0f;

	/** Material of all stalks, made from M_Halm (Wind, Spin, Wuchs, Schatten, Aufleuchten) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UMaterialInterface> Material;

	/** How far a finger stalk reaches beyond the fingertip, in cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0))
	float FingerLength = 55.0f;

	/** Where the finger stalks come out of the arm: 0 at the wrist, 1 at the elbow */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0, ClampMax = 1))
	float FingerRootReach = 0.85f;

	/** Thickness of a finger stalk, compared with the mesh */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0))
	float FingerThickness = 0.45f;

	/** Thickness of the stalks of the arm (winding and wild), compared with their usual size */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0))
	float ArmThickness = 1.0f;

	/** Stalks that wind around the forearm in half a turn */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0, ClampMax = 8))
	int32 WrapCount = 4;

	/** Distance of the winding stalks from the bone of the forearm, in cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0))
	float WrapRadius = 6.0f;

	/** Turns of a winding stalk from elbow to wrist */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0))
	float WrapTurns = 0.5f;

	/** Stalks that grow from the upper arm over the elbow and end in nothing, so the arm looks overgrown */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0, ClampMax = 8))
	int32 WildCount = 3;

	/** How far up the upper arm the plant grows: 0 at the elbow, 1 at the shoulder */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0, ClampMax = 1))
	float UpperArmReach = 0.45f;

	/** Length of the wild stalks in cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0))
	float WildLength = 30.0f;

	/** Sway of the stalks at rest (material parameter Wind) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0))
	float RestWind = 0.35f;

	/** Angle in degrees by which the finger stalks fan out while firing */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0, ClampMax = 60))
	float FanAngle = 22.0f;

	/** Turns per second of the winding stalks after firing for SpinRampTime seconds; they start slowly */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0))
	float SpinSpeed = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0.01))
	float SpinRampTime = 2.0f;

	/** Seconds the hand needs to turn into the plant, and back */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0.01))
	float GrowTime = 0.4f;

	// --- Overgrowth: while the hand aims, the plant overruns the whole arm like heavy armament

	/** Thick twisted vines (SM_<Id>_Ranke) that climb from the wrist over the elbow up to the shoulder */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Overgrowth")
	TArray<TSoftObjectPtr<UStaticMesh>> VineMeshes;

	/** Vines around the arm, and their thickness compared with the mesh */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Overgrowth", meta = (ClampMin = 0, ClampMax = 6))
	int32 VineCount = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Overgrowth", meta = (ClampMin = 0))
	float VineThickness = 1.0f;

	/** More wild stalks out of upper arm and shoulder, and their length in cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Overgrowth", meta = (ClampMin = 0, ClampMax = 10))
	int32 OvergrowthWildCount = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Overgrowth", meta = (ClampMin = 0))
	float OvergrowthWildLength = 45.0f;

	/** Seconds the overgrowth needs to cover the arm when the hand starts to aim, and to fall back when it stops */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Overgrowth", meta = (ClampMin = 0.05))
	float OvergrowthTime = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Overgrowth", meta = (ClampMin = 0.05))
	float OvergrowthFadeTime = 0.8f;

	/** Burst while the hand turns; empty uses the burst of the element of the shots */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UNiagaraSystem> GrowEffect;

	// --- Funnel leaves (Taublatt, Boris 2026-10-24): loose and open along the arm at rest, the cup facing the hand; while aiming
	// they lie against the arm and a pump wave runs through them from the shoulder to the hand; the heads of the fingers nest
	// into each other in front of the hand and form the barrel

	// --- Fairies (Feenragwurz, Boris 2026-11-02): the hand shoots nothing, its blossom calls real fairies

	/** The hand calls fairies; tapped one goes to the enemy ahead, held all lure what stands around the place ahead */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fairies")
	bool bFairies = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fairies", meta = (EditCondition = "bFairies"))
	TSoftObjectPtr<UStaticMesh> FairyMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fairies", meta = (EditCondition = "bFairies"))
	TSoftObjectPtr<UMaterialInterface> FairyMaterial;

	/** Fairies per hand (later from the Feengunst), their size against the mesh and top speed in cm/s */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fairies", meta = (ClampMin = 0, ClampMax = 6, EditCondition = "bFairies"))
	int32 FairyCount = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fairies", meta = (ClampMin = 0.1, EditCondition = "bFairies"))
	float FairyScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fairies", meta = (ClampMin = 1, EditCondition = "bFairies"))
	float FairySpeed = 560.0f;

	/** Seconds a fairy distracts or lures, half on bosses, and rests after it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fairies", meta = (ClampMin = 0, EditCondition = "bFairies"))
	float FairyLureSeconds = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fairies", meta = (ClampMin = 0, EditCondition = "bFairies"))
	float FairyRest = 6.0f;

	/** How far around her place held fairies lure, and how far ahead of the hand that place lies, in cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fairies", meta = (ClampMin = 0, EditCondition = "bFairies"))
	float FairyLureRadius = 600.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fairies", meta = (ClampMin = 0, EditCondition = "bFairies"))
	float FairyReach = 700.0f;

	/** Seconds the button is held before all fairies go */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fairies", meta = (ClampMin = 0, EditCondition = "bFairies"))
	float FairyHoldDelay = 0.4f;

	/** Shadow: seconds a forced fairy stings one enemy, and the damage of a sting */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fairies", meta = (ClampMin = 0, EditCondition = "bFairies"))
	float FairyStingSeconds = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fairies", meta = (ClampMin = 0, EditCondition = "bFairies"))
	float FairyStingDamage = 3.0f;

	/** Feenstaub (Boris 2026-11-03): light fairies that distract or lure strew glowing dust: damage per second, and the dusted
	 *  take this share more damage from everything */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fairies", meta = (ClampMin = 0, EditCondition = "bFairies"))
	float FairyDustDamagePerSecond = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fairies", meta = (ClampMin = 0, EditCondition = "bFairies"))
	float FairyDustVulnerability = 0.1f;

	/** Own material of the leaves and petals, cut from the real plant (Harzkolben); empty uses the material of the stalks */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UMaterialInterface> PartMaterial;

	/** Core in the middle of the rose, pointing along the aim, 10 cm high (Harzkolben, Boris 2026-11-02): the shots leave from
	 *  its tip, it swells when the pump wave arrives, and it dims and smokes while the bar is empty. None for plants without */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UStaticMesh> CoreMesh;

	/** Length of the core in cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look", meta = (ClampMin = 1))
	float CoreLength = 30.0f;

	/** Leaf along the arm, a funnel with its foot at the pivot and its opening up (+Z); none for plants without */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Funnels")
	TSoftObjectPtr<UStaticMesh> LeafMesh;

	/** Leaves along forearm and upper arm, their height in cm, and how far they stand off the arm at rest in degrees */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Funnels", meta = (ClampMin = 0, ClampMax = 24))
	int32 LeafCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Funnels", meta = (ClampMin = 1))
	float LeafSize = 14.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Funnels", meta = (ClampMin = 0, ClampMax = 90))
	float LeafOpenAngle = 55.0f;

	/** While aiming the finger heads gather in front of the hand into a barrel, each one nested into the one before it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Funnels")
	bool bFingersFormBarrel = false;

	/** Distance between two funnels of the barrel, in cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Funnels", meta = (ClampMin = 0))
	float BarrelSpacing = 7.0f;

	/** Seconds the pump wave takes from the shoulder to the hand; a tapped shot leaves the barrel when the wave arrives */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Funnels", meta = (ClampMin = 0.05))
	float PumpWaveTime = 0.22f;

	/** How much a leaf swells while the wave passes it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Funnels", meta = (ClampMin = 0))
	float PumpSwell = 0.35f;

	// --- Shield (Glimmklee, Boris 2026-10-26): no shots; held, the forearm is raised before the face with the back of the hand
	// forward, clover overgrows the arm and a large, barely visible glass dome rises around her. She keeps hovering.
	// Enemy fire inside is weaker, own fire and the mage's stronger, and the dome is a fire source and a light

	/** The hand is a shield instead of a weapon */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shield")
	bool bShield = false;

	/** Radius of the dome in cm, and around a tower */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shield", meta = (ClampMin = 50, EditCondition = "bShield"))
	float ShieldRadius = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shield", meta = (ClampMin = 50, EditCondition = "bShield"))
	float TowerShieldRadius = 150.0f;

	/** Saft per second while the dome stands, and Saft for every point of enemy fire it swallows */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shield", meta = (ClampMin = 0, EditCondition = "bShield"))
	float ShieldSaftPerSecond = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shield", meta = (ClampMin = 0, EditCondition = "bShield"))
	float AbsorbSaftShare = 0.5f;

	/** Damage of enemy fire inside, and of own and allied fire cast from inside */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shield", meta = (ClampMin = 0, ClampMax = 1, EditCondition = "bShield"))
	float EnemyFireScale = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shield", meta = (ClampMin = 1, EditCondition = "bShield"))
	float AlliedFireScale = 1.25f;

	/** Anchored (the other hand fires, or she is rooted): the dome grows by this much and holds and burns better (Boris 2026-10-26) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shield", meta = (ClampMin = 1, EditCondition = "bShield"))
	float AnchoredRadiusScale = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shield", meta = (ClampMin = 0, ClampMax = 1, EditCondition = "bShield"))
	float AnchoredEnemyFireScale = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shield", meta = (ClampMin = 1, EditCondition = "bShield"))
	float AnchoredAlliedFireScale = 1.4f;

	/** Warm colour of the glass and its light */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shield", meta = (EditCondition = "bShield"))
	FLinearColor ShieldColor = FLinearColor(1.0f, 0.78f, 0.4f);

	// --- Vine arm (Rußrose, Boris 2026-10-26, inspired by Hanami): a big rose sits on the shoulder, and the whole arm from the
	// shoulder down becomes freely whipping thorn vines. Held, vines shoot out, take hold of the most hurt ally and heal them
	// (herself at half without one); as Blutrose they take hold of an enemy and drain its life into her. She keeps hovering.
	// Both arms crossed: the two roses wander forward, grow into one and shoot their green heart at an ally (revives the fallen)

	/** The arm becomes thorn vines from the shoulder, with the rose on the shoulder */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm")
	bool bVineArm = false;

	/** The rose on the shoulder, growing up (+Z) from its foot, 10 cm across; and its size there in cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (EditCondition = "bVineArm"))
	TSoftObjectPtr<UStaticMesh> ShoulderMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (ClampMin = 1, EditCondition = "bVineArm"))
	float ShoulderRoseSize = 40.0f;

	/** Vines the arm is made of, their length in cm and thickness compared with the vine mesh */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (ClampMin = 1, ClampMax = 12, EditCondition = "bVineArm"))
	int32 ArmVineCount = 7;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (ClampMin = 10, EditCondition = "bVineArm"))
	float ArmVineLength = 75.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (ClampMin = 0, EditCondition = "bVineArm"))
	float ArmVineThickness = 0.7f;

	/** How far the vines reach for an ally, and how many take hold */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (ClampMin = 100, EditCondition = "bVineArm"))
	float TetherRange = 900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (ClampMin = 1, ClampMax = 6, EditCondition = "bVineArm"))
	int32 TetherVines = 3;

	/** Health healed per second while the vines hold an ally, the share for herself without one, and Saft per second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (ClampMin = 0, EditCondition = "bVineArm"))
	float HealPerSecond = 9.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (ClampMin = 0, ClampMax = 1, EditCondition = "bVineArm"))
	float SelfHealShare = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (ClampMin = 0, EditCondition = "bVineArm"))
	float VineSaftPerSecond = 4.0f;

	/** Blutrose: damage per second to the held enemy, and the share of it that flows back as her health */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (ClampMin = 0, EditCondition = "bVineArm"))
	float DrainPerSecond = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (ClampMin = 0, ClampMax = 1, EditCondition = "bVineArm"))
	float DrainHealShare = 0.7f;

	/** Heart shot: share of the ally's health it heals, the health a fallen ally gets back, Saft, flight speed in cm/s, and the
	 *  seconds the roses need to grow back on the shoulders */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (ClampMin = 0, ClampMax = 1, EditCondition = "bVineArm"))
	float HeartHealShare = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (ClampMin = 0, ClampMax = 1, EditCondition = "bVineArm"))
	float HeartReviveShare = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (ClampMin = 0, EditCondition = "bVineArm"))
	float HeartSaftCost = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (ClampMin = 100, EditCondition = "bVineArm"))
	float HeartSpeed = 1300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (ClampMin = 0, EditCondition = "bVineArm"))
	float RoseRegrowTime = 8.0f;

	/** Green of the heart and its glow, red of the Blutrose */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (EditCondition = "bVineArm"))
	FLinearColor HeartColor = FLinearColor(0.25f, 1.0f, 0.55f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Vine Arm", meta = (EditCondition = "bVineArm"))
	FLinearColor BloodColor = FLinearColor(0.85f, 0.05f, 0.08f);

	// --- Mortar (Funkenmohn, Boris 2026-10-26): the whole hand is a closed poppy bud (the petals of the Rose section, shut). Held,
	// the arm is a mortar: stretched out and aiming up, and the longer the button is held the further it draws back to the
	// shoulder, the further the capsule flies and the bigger it is. Let go, the bud bursts open and throws a seed capsule in an
	// arc; where it lands it bursts in a cluster of sparks and leaves a small burning patch (a fire source for the mage).
	// Schwarzmohn: black capsules of sleep pollen, enemies in the cloud grow drowsy and then fall asleep until they are hurt

	/** The hand is a mortar that throws capsules */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar")
	bool bMortar = false;

	/** The seed capsule in the bud and in flight, standing on +Z from its foot, 10 cm high */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (EditCondition = "bMortar"))
	TSoftObjectPtr<UStaticMesh> CapsuleMesh;

	/** Seconds the button has to be held for the farthest, biggest throw */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 0.1, EditCondition = "bMortar"))
	float ChargeTime = 1.2f;

	/** How far a tapped and a fully charged capsule flies, in cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 100, EditCondition = "bMortar"))
	float MinThrow = 450.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 100, EditCondition = "bMortar"))
	float MaxThrow = 1300.0f;

	/** Size of the capsule in cm, tapped and fully charged */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 1, EditCondition = "bMortar"))
	float CapsuleSize = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 1, EditCondition = "bMortar"))
	float MaxCapsuleSize = 32.0f;

	/** Radius and damage of the burst, tapped and fully charged */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 10, EditCondition = "bMortar"))
	float CapsuleBurstRadius = 130.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 10, EditCondition = "bMortar"))
	float MaxCapsuleBurstRadius = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 0, EditCondition = "bMortar"))
	float CapsuleDamage = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 0, EditCondition = "bMortar"))
	float MaxCapsuleDamage = 28.0f;

	/** Seconds a landed capsule glows before it bursts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 0, EditCondition = "bMortar"))
	float FuseTime = 0.5f;

	/** The burning patch left behind: seconds and damage per second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 0, EditCondition = "bMortar"))
	float PatchSeconds = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 0, EditCondition = "bMortar"))
	float PatchDamagePerSecond = 4.0f;

	/** Saft of a fully charged throw on top of the Saft per shot, and seconds before the bud can throw again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 0, EditCondition = "bMortar"))
	float ChargeSaftCost = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 0, EditCondition = "bMortar"))
	float ThrowInterval = 0.4f;

	/** Rooted in the earth the capsule splits in flight into this many */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 1, ClampMax = 6, EditCondition = "bMortar"))
	int32 RootedSplit = 3;

	/** Schwarzmohn: seconds the sleep cloud hangs, seconds in it until an enemy falls asleep, and how long it sleeps */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 0, EditCondition = "bMortar"))
	float SleepCloudSeconds = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 0, EditCondition = "bMortar"))
	float DrowsySeconds = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (ClampMin = 0, EditCondition = "bMortar"))
	float SleepSeconds = 4.0f;

	/** Ember glow of the capsule and the sparks, violet of the sleep pollen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (EditCondition = "bMortar"))
	FLinearColor EmberColor = FLinearColor(1.0f, 0.42f, 0.08f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mortar", meta = (EditCondition = "bMortar"))
	FLinearColor SleepColor = FLinearColor(0.45f, 0.2f, 0.75f);

	// --- Jaw (Schnappwurz, Boris 2026-11-19): the hand becomes a snapping maw of two flytrap lobes with thorny lashes (built in
	// Blender, no Tripo). Tapped it snaps close by (high damage, holds a moment); held, the maw shoots out on a vine, bites and drags the enemy
	// to her. Rooted it bites twice. Würgmaul (shadow): the bite drains life for her. The tower is a trap that bites who comes near

	/** The hand is a snapping maw */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jaw")
	bool bJaw = false;

	/** The two halves of the maw, hinged at their pivot, growing along +Z, bulging to +X (the lower one is turned over) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jaw", meta = (EditCondition = "bJaw"))
	TSoftObjectPtr<UStaticMesh> JawUpperMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jaw", meta = (EditCondition = "bJaw"))
	TSoftObjectPtr<UStaticMesh> JawLowerMesh;

	/** Length of the maw in cm, and how wide it opens in degrees */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jaw", meta = (ClampMin = 5, EditCondition = "bJaw"))
	float JawSize = 32.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jaw", meta = (ClampMin = 5, ClampMax = 80, EditCondition = "bJaw"))
	float JawOpenDegrees = 50.0f;

	/** The snap: reach in cm, half angle in degrees, damage, seconds it holds the bitten one */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jaw", meta = (ClampMin = 50, EditCondition = "bJaw"))
	float BiteReach = 260.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jaw", meta = (ClampMin = 5, ClampMax = 90, EditCondition = "bJaw"))
	float BiteHalfAngle = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jaw", meta = (ClampMin = 0, EditCondition = "bJaw"))
	float BiteDamage = 22.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jaw", meta = (ClampMin = 0, EditCondition = "bJaw"))
	float BiteHold = 0.6f;

	/** Held this long the maw shoots out on its vine instead; how far, how fast it drags the bitten one to her (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jaw", meta = (ClampMin = 0.05, EditCondition = "bJaw"))
	float LungeHoldDelay = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jaw", meta = (ClampMin = 100, EditCondition = "bJaw"))
	float LungeReach = 420.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jaw", meta = (ClampMin = 0, EditCondition = "bJaw"))
	float LungePullSpeed = 900.0f;

	/** Würgmaul: share of the bite's damage she gets as health */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jaw", meta = (ClampMin = 0, ClampMax = 1, EditCondition = "bJaw"))
	float BiteDrainShare = 0.5f;

	// --- Lasso (Schlotwinde, Boris 2026-10-27): the hand stays, bindweed winds from the wrist to the shoulder with golden trumpets
	// that turn forward like horns while aiming, and three long tendrils hang from the fingers. Tapped, the tendrils lash a fan in
	// front of her (knock back, interrupt, a puff of golden pollen). Held, a tendril shoots out as a lasso, wraps the enemy and holds
	// it (costs Saft every second); let go, small enemies are yanked to her and stunned, while big ones and bosses pull HER to them.
	// Rooted she catches three. Würgwinde (shadow): the lasso strangles, harder the longer it holds, and let go slams the enemy down

	/** The hand whips and lassos with tendrils */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso")
	bool bLasso = false;

	/** The long tendrils hanging from the fingers, their length at rest and thickness */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 1, ClampMax = 5, EditCondition = "bLasso"))
	int32 TendrilCount = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 10, EditCondition = "bLasso"))
	float TendrilLength = 65.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 0.1, EditCondition = "bLasso"))
	float TendrilThickness = 1.6f;

	/** Boris 2026-11-06: thick vines like the Rußrose instead of thin threads. How much thicker the tendrils of the hand and the
	 *  lasso are than TendrilThickness, how much longer the tendrils hang, and golden trumpets on each tendril */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 1, EditCondition = "bLasso"))
	float TendrilBulk = 3.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 1, EditCondition = "bLasso"))
	float TendrilLengthScale = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 0, ClampMax = 4, EditCondition = "bLasso"))
	int32 TrumpetsPerTendril = 2;

	/** The whip: a diagonal stroke, seconds it takes, how far it swings to each side (degrees), and the time a second tap
	 *  strikes back the other way instead of starting over */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 0.1, EditCondition = "bLasso"))
	float WhipSeconds = 0.46f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 10, ClampMax = 160, EditCondition = "bLasso"))
	float WhipArcDegrees = 110.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 0.1, EditCondition = "bLasso"))
	float WhipComboWindow = 1.1f;

	/** Seconds the button must be held before the lasso shoots instead of the whip */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 0.05, EditCondition = "bLasso"))
	float LassoHoldDelay = 0.22f;

	/** The whip: reach, half the angle of its fan, damage, push, and the moment it interrupts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 50, EditCondition = "bLasso"))
	float WhipReach = 380.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 5, ClampMax = 90, EditCondition = "bLasso"))
	float WhipHalfAngle = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 0, EditCondition = "bLasso"))
	float WhipDamage = 9.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 0, EditCondition = "bLasso"))
	float WhipKnockback = 320.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 0, EditCondition = "bLasso"))
	float WhipStun = 0.35f;

	/** The lasso: how far it reaches and how wide it looks for a target ahead, Saft every second it holds */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 100, EditCondition = "bLasso"))
	float LassoRange = 900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 5, ClampMax = 90, EditCondition = "bLasso"))
	float LassoHalfAngle = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 0, EditCondition = "bLasso"))
	float LassoSaftPerSecond = 3.0f;

	/** Let go: speed a small enemy is yanked in and how long it is stunned; speed she flies to a big one */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 100, EditCondition = "bLasso"))
	float YankSpeed = 2200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 0, EditCondition = "bLasso"))
	float YankStun = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 100, EditCondition = "bLasso"))
	float FlyToSpeed = 1800.0f;

	/** Enemies a rooted hand catches at once */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 1, ClampMax = 6, EditCondition = "bLasso"))
	int32 RootedLassos = 3;

	/** Würgwinde: strangling damage per second at the start and how much it grows every second held; the slam's damage and stun */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 0, EditCondition = "bLasso"))
	float StrangleDamagePerSecond = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 0, EditCondition = "bLasso"))
	float StrangleGrowth = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 0, EditCondition = "bLasso"))
	float SlamDamage = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 0, EditCondition = "bLasso"))
	float SlamStun = 1.5f;

	/** Tower "Windenfalle": tendrils crawl over the ground to this many enemies within the range and hold them, again and again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 1, ClampMax = 6, EditCondition = "bLasso"))
	int32 SnareTargets = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 100, EditCondition = "bLasso"))
	float SnareRange = 600.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 0.1, EditCondition = "bLasso"))
	float SnareHold = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (ClampMin = 0.5, EditCondition = "bLasso"))
	float SnareInterval = 4.0f;

	/** Gold of the pollen and of the glow; the dark green of the Würgwinde */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (EditCondition = "bLasso"))
	FLinearColor PollenColor = FLinearColor(1.0f, 0.78f, 0.2f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lasso", meta = (EditCondition = "bLasso"))
	FLinearColor StrangleColor = FLinearColor(0.15f, 0.45f, 0.1f);

	// --- Rose (Taublatt, Boris 2026-10-26): instead of heads on the fingertips large petals sit at the hand like an open
	// blossom; while aiming they fold shut like the petals of a rose and leave a hole in the middle that the shots leave through

	/** Petal of the rose, growing up (+Z) from its foot at the pivot, its inner side -X; set, it replaces the heads and the barrel */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rose")
	TSoftObjectPtr<UStaticMesh> PetalMesh;

	/** Petals of the inner and of the outer ring, height of the outer petals in cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rose", meta = (ClampMin = 0, ClampMax = 12))
	int32 InnerPetals = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rose", meta = (ClampMin = 0, ClampMax = 12))
	int32 OuterPetals = 7;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rose", meta = (ClampMin = 1))
	float PetalSize = 15.0f;

	/** Degrees the petals lean outwards while open, and inwards when folded shut */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rose", meta = (ClampMin = 0, ClampMax = 90))
	float RoseOpenAngle = 65.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rose", meta = (ClampMin = 0, ClampMax = 60))
	float RoseClosedAngle = 14.0f;

	/** Radius of the hole the shots leave through, in cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rose", meta = (ClampMin = 0))
	float RoseHoleRadius = 3.0f;

	// --- Water: the shots are Tauperlen of the source's water; holding the button turns them into a jet that pushes enemies back.
	// The water heals no one; it waters plants (Boris 2026-10-24)

	/** Water of the shots; set, the shots fly as balls of real water of this source and burst into its puddles */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Water")
	TSoftObjectPtr<UVaelElementSource> WaterSource;

	/** Condition the shots and the jet leave, and its seconds (Wet: lightning of the mage hits twice as hard) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Water")
	EVaelStatus ShotStatus = EVaelStatus::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Water", meta = (ClampMin = 0))
	float ShotStatusDuration = 4.0f;

	/** Radius in cm in which a burst shot waters plants, and how much (1 = a full Tauperle); 0 for plants whose shots don't water */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Water", meta = (ClampMin = 0))
	float WaterRadius = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Water", meta = (ClampMin = 0))
	float WaterPerShot = 1.0f;

	/** Seconds the button has to be held before the shots turn into the jet; 0 = no jet */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jet", meta = (ClampMin = 0))
	float JetHoldTime = 0.0f;

	/** Damage per second, reach and half width of the jet in cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jet", meta = (ClampMin = 0))
	float JetDamagePerSecond = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jet", meta = (ClampMin = 50))
	float JetRange = 850.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jet", meta = (ClampMin = 5))
	float JetHalfWidth = 45.0f;

	// --- Veil (Mondtraufe, Boris 2026-11-03): firing raises a veil of rose-pearl light with Mondtropfen in it where she aims. It
	// stands where it was cast: enemy shots through it are swallowed, shots of her side through it hit harder, and whoever of
	// her side walks through it is cleansed. Each cast uses one shot of the bar (the charges, shown as glowing Mondtropfen in
	// buds along the forearm). The collar of the rose (PetalMesh) is the cuff at the wrist, a fringe of Mondtropfen hangs from it

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil")
	bool bVeil = false;

	/** Width and height of the veil in cm, and how far before her it stands */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil", meta = (EditCondition = "bVeil", ClampMin = 50))
	float VeilWidth = 450.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil", meta = (EditCondition = "bVeil", ClampMin = 50))
	float VeilHeight = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil", meta = (EditCondition = "bVeil", ClampMin = 0))
	float VeilDistance = 220.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil", meta = (EditCondition = "bVeil", ClampMin = 0.5))
	float VeilSeconds = 8.0f;

	/** How far the top edge falls at the sides as a round arch, share of the height (0 = straight) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil", meta = (EditCondition = "bVeil", ClampMin = 0, ClampMax = 0.9))
	float VeilArch = 0.4f;

	/** Share of enemy damage that still gets through it (0 = it swallows everything), and how much harder her side's shots hit */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil", meta = (EditCondition = "bVeil", ClampMin = 0, ClampMax = 1))
	float VeilEnemyScale = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil", meta = (EditCondition = "bVeil", ClampMin = 1))
	float VeilAlliedScale = 1.3f;

	/** Mondtropfen hanging in the veil, and the look of the veil and its threads */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil", meta = (EditCondition = "bVeil", ClampMin = 0, ClampMax = 24))
	int32 VeilDrops = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil", meta = (EditCondition = "bVeil"))
	TSoftObjectPtr<UStaticMesh> DropMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil", meta = (EditCondition = "bVeil"))
	TSoftObjectPtr<UMaterialInterface> DropMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil", meta = (EditCondition = "bVeil"))
	TSoftObjectPtr<UMaterialInterface> VeilMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil", meta = (EditCondition = "bVeil"))
	TSoftObjectPtr<UMaterialInterface> ThreadMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil", meta = (EditCondition = "bVeil"))
	FLinearColor VeilColor = FLinearColor(1.0f, 0.6f, 0.82f);

	/** Threads with a Mondtropfen hanging from the cuff, and their shortest and longest length in cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil", meta = (EditCondition = "bVeil", ClampMin = 0, ClampMax = 12))
	int32 FringeCount = 6;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil", meta = (EditCondition = "bVeil"))
	FVector2D FringeLength = FVector2D(6.0f, 14.0f);

	/** Size of a Mondtropfen at the arm relative to its model (6 cm long) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Veil", meta = (EditCondition = "bVeil", ClampMin = 0.05))
	float ArmDropScale = 0.45f;

	// --- Eye berries (Wachbeere, Boris 2026-11-03: Beerenwurf): each fingertip carries an eye berry; a shot throws it in an arc,
	// on the ground it opens as a blinking eye (AVaelEyeBerry) that confuses a random share of the enemies around it, again and
	// again while it is open. On the shadow path (Lauerbeere) its stare paralyses them instead, and now and then a player.

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Eye Berry")
	bool bEyeBerry = false;

	/** Radius of the eye's gaze in cm, how long it stays open and how often it looks around */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Eye Berry", meta = (EditCondition = "bEyeBerry", ClampMin = 50))
	float EyeRadius = 450.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Eye Berry", meta = (EditCondition = "bEyeBerry", ClampMin = 0.5))
	float EyeSeconds = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Eye Berry", meta = (EditCondition = "bEyeBerry", ClampMin = 0.2))
	float EyePulse = 1.5f;

	/** Share of the enemies in the gaze it catches, picked anew in this range for every look (never all, like the shrub) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Eye Berry", meta = (EditCondition = "bEyeBerry"))
	FVector2D EyeShare = FVector2D(0.3f, 0.7f);

	/** Seconds the caught stay confused, or (shadow) paralysed; how often the shadow stare falls on a player, and how long */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Eye Berry", meta = (EditCondition = "bEyeBerry", ClampMin = 0))
	float EyeConfuseSeconds = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Eye Berry", meta = (EditCondition = "bEyeBerry", ClampMin = 0))
	float EyeStareSeconds = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Eye Berry", meta = (EditCondition = "bEyeBerry", ClampMin = 0, ClampMax = 1))
	float EyePlayerStareChance = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Eye Berry", meta = (EditCondition = "bEyeBerry", ClampMin = 0))
	float EyePlayerStareSeconds = 0.6f;

	/** How far it is thrown at most (cm), how long it flies, and its size on the ground against the berry on the finger */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Eye Berry", meta = (EditCondition = "bEyeBerry", ClampMin = 100))
	float EyeThrowRange = 900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Eye Berry", meta = (EditCondition = "bEyeBerry", ClampMin = 0.1))
	float EyeFlightSeconds = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Eye Berry", meta = (EditCondition = "bEyeBerry", ClampMin = 0.1))
	float EyeGroundScale = 4.5f;

	/** Material of the berries (M_Wachbeere_Beere: Offen, Schatten, Leuchten) and of the ring of its gaze on the ground */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Eye Berry", meta = (EditCondition = "bEyeBerry"))
	TSoftObjectPtr<UMaterialInterface> EyeRingMaterial;

	/** Speed in cm/s at which the jet pushes enemies away, again and again while they stand in it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jet", meta = (ClampMin = 0))
	float JetPush = 450.0f;

	/** Shots of the plant bar and Saft the jet uses per second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jet", meta = (ClampMin = 0))
	float JetShotsPerSecond = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jet", meta = (ClampMin = 0))
	float JetSaftPerSecond = 3.0f;

	/** Water the jet gives the plants it touches per second (1 = a Tauperle) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jet", meta = (ClampMin = 0))
	float JetWaterPerSecond = 2.0f;

	/** Radius of the jet at the barrel and where it ends, in cm, and turns of its spiral per metre */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jet", meta = (ClampMin = 1))
	float JetStartRadius = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jet", meta = (ClampMin = 1))
	float JetEndRadius = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Jet", meta = (ClampMin = 0))
	float JetSpiralTurns = 0.8f;

	// --- Special (the plants of the Sturmzinnen)

	/** Her own way to fight instead of plain shots; None for the older plants */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special")
	EVaelArmSpecial Special = EVaelArmSpecial::None;

	/** Reach in cm, radius of what it makes in cm, seconds it lasts, how many it catches or makes, and its damage */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special", meta = (ClampMin = 0))
	float SpecialRange = 900.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special", meta = (ClampMin = 0))
	float SpecialRadius = 300.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special", meta = (ClampMin = 0))
	float SpecialSeconds = 5.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special", meta = (ClampMin = 0))
	int32 SpecialCount = 3;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special", meta = (ClampMin = 0))
	float SpecialDamage = 8.0f;
	/** How much stronger or weaker it makes someone (0.25 = a quarter) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Special", meta = (ClampMin = 0))
	float SpecialShare = 0.25f;

	// --- Shots

	/** Element of the shots; it picks the look of the projectile from the effects of the mage */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shots")
	EVaelElement ShotElement = EVaelElement::Air;

	/** Seconds between two shots of one hand; the fingers fire in turn */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shots", meta = (ClampMin = 0.02))
	float FireInterval = 0.12f;

	/** Damage of a shot */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shots", meta = (ClampMin = 0))
	float ShotDamage = 4.0f;

	/** Speed (cm/s), size (cm) and reach (cm) of a shot */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shots", meta = (ClampMin = 1))
	float ShotSpeed = 2200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shots", meta = (ClampMin = 1))
	float ShotRadius = 7.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shots", meta = (ClampMin = 1))
	float ShotRange = 1100.0f;

	/** Random spread of the shots in degrees */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shots", meta = (ClampMin = 0))
	float ShotSpread = 3.0f;

	/** Shots that burst where they land, like the seeds of the Glutdistel in the garden: radius in cm (0 = no burst) and damage */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shots", meta = (ClampMin = 0))
	float BurstRadius = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shots", meta = (ClampMin = 0))
	float BurstDamage = 0.0f;

	/** Saft every shot takes */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shots", meta = (ClampMin = 0))
	float SaftPerShot = 0.8f;

	/** Shots in the plant bar of a hand; Keimpelz fills it again */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shots", meta = (ClampMin = 1))
	int32 BarSize = 40;

	/** Shots per second the bar regains by itself while the hand doesn't fire, after a short pause; 0 (Boris: the bar only fills with Keimpelz) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shots", meta = (ClampMin = 0))
	float BarRefillPerSecond = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shots", meta = (ClampMin = 0))
	float BarRefillDelay = 1.0f;

	/** Name and colours, taken from the plant; the shadow forms on the way of shadow */
	FText GetDisplayName(bool bShadow) const;
	FLinearColor GetColor(bool bShadow) const;

	/** Ink pictures of the plant for the plant wheel (Tools/HUD/vael_pflanzen_tusche.py), light and shadow form */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="HUD")
	TSoftObjectPtr<UTexture2D> WheelPicture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="HUD")
	TSoftObjectPtr<UTexture2D> WheelShadowPicture;

	/** The coloured texture of the shadow form (Tools/Pflanzenarm/schattenform.py, Boris 2026-11-05: Blutrose first). Set: in the
	 *  shadow form the plant shows this picture instead of the violet tint, and what is red in it glows (Glut). Empty: looked up
	 *  as T_<Id>_Schatten next to the plant arm assets; none there: the violet tint as before. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shadow")
	TSoftObjectPtr<UTexture> ShadowTexture;

	/** How strongly the red of the shadow texture glows */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shadow", meta = (ClampMin = 0))
	float ShadowGlut = 0.8f;

	/** The own model of the shadow form (Boris 2026-12-13): a second plant arm asset DA_Schattenarm_<Id> of which only the look is
	 *  used, the meshes, materials and measures; all rules stay here. Empty: the light form is recoloured as above */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shadow")
	TObjectPtr<UVaelPlantArmData> ShadowLook;

	/** On a shadow look: how bright the light in its heart is against the light form's; black plants drown in too much red */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shadow", meta = (ClampMin = 0))
	float HeartLightScale = 1.0f;

	/** Flüsterhalm: so many arrows of the shadow form in one enemy and the whisper turns it on its own people for these seconds;
	 *  0 for plants that don't whisper */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shadow", meta = (ClampMin = 0))
	int32 WhisperHits = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shadow", meta = (ClampMin = 0))
	float WhisperSeconds = 5.0f;

	/** The asset whose meshes, materials and measures are shown: the shadow look in the shadow form if there is one, else this */
	const UVaelPlantArmData* GetLook(bool bShadow) const { return bShadow && ShadowLook != nullptr ? ShadowLook.Get() : this; }

	/** Value of the material parameter Schatten (violet tint): none on a look of its own */
	float GetShadowTint(bool bShadow) const { return bShadow && ShadowLook == nullptr ? 1.0f : 0.0f; }

	/** The shadow texture: the set one, or T_<Id>_Schatten by name, or null */
	UTexture* LoadShadowTexture() const;

	/** True if the plant has only its light form (Mondtraufe), so the shadow form changes nothing */
	bool IsLightOnly() const;

	// --- Nid price of the shadow form (Lore-Bibel "Die drei Wege": the shadow forms are the Floromant's way to the Nid, every
	// use raises her corruption). Boris 2026-11-04: each plant needs its own price, a fast plant must not fill the corruption
	// in seconds; the numbers are placeholders until the shadow forms are designed. All in corruption points (0 to 100).

	/** Points per second while this hand fires in its shadow form, whatever the rate of fire (fast plants are not dearer) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Nid", meta = (ClampMin = 0))
	float NidPerSecond = 0.12f;

	/** Points for each tower planted in the shadow form, and this plant's share of a cross when this hand is in shadow */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Nid", meta = (ClampMin = 0))
	float NidPerTower = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Nid", meta = (ClampMin = 0))
	float NidPerCross = 0.6f;

	// --- Keimgeflecht (Boris 2026-11-04): her menu shows each plant as a naturalist's plate; per tier she takes one of two
	// Erbanlagen into her, like the evolution of the Zerg or the Book of the Dead in Diablo IV

	/** A made-up Latin name under the plant's name on its plate */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Keimgeflecht")
	FText LatinName;

	/** Up to three labelled figures pointing into the picture */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Keimgeflecht")
	TArray<FVaelPlateFigure> Figures;

	/** Three tiers of Erbanlagen with two options each; empty takes the shared placeholder tiers (UVaelPlantArmData::GetDefaultGeneTiers) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Keimgeflecht")
	TArray<FVaelGeneTier> GeneTiers;

	/** The tiers of this plant: its own, or the placeholders while it has none */
	const TArray<FVaelGeneTier>& GetGeneTiers() const;

	/** Placeholder Erbanlagen for every plant until each gets its own (names and numbers are Claude's proposal) */
	static const TArray<FVaelGeneTier>& GetDefaultGeneTiers();
};
