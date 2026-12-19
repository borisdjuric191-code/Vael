// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Floromant/VaelSymbiosis.h"
#include "Nature/VaelWaterable.h"
#include "VaelPlantTower.generated.h"

class AVaelCharacter;
class UMaterialInstanceDynamic;
class USplineMeshComponent;
class UStaticMeshComponent;
class UVaelPlantArmData;
class UVaelSymbiosisKnotComponent;

/**
 *  A tower of the Floromant (L2 / R2, Boris 2026-10-26): she sticks the plant of a hand into the ground and it grows into a
 *  column of its twisted vines with the plant's crown on top (finger stalks, heads or the open rose), which fires the shot of
 *  its plant at the closest enemy, slower and a little bigger than the hand.
 *  Two towers whose feet stand closer than the symbiosis radius grow together: they lean in and twist into one trunk with a mixed
 *  blossom of both crowns on top, and from then on the pair acts as one (VaelSymbiosis), standing a while longer.
 */
UCLASS()
class AVaelPlantTower : public AActor, public IVaelWaterable
{
	GENERATED_BODY()

public:

	AVaelPlantTower();

	/** Plants a tower of the plant on the ground at the location for the Floromant; fuses it with a tower close by */
	static AVaelPlantTower* PlantTower(AVaelCharacter* Gardener, UVaelPlantArmData* InPlant, const FVector& GroundLocation, bool bInShadow);

	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

	/** Watered by her Taublatt with the choice "gegossene Türme feuern schneller": fires faster for a few seconds */
	virtual void ReceiveWater(float Amount, AActor* Giver) override;

	/** True until it starts to wither */
	bool IsStanding() const { return !bWithering; }

	/** Vielköpfig: whether the plant can grow as one more neck on this tower, and grow it (option A, Boris 2026-12-18) */
	bool CanGraftNeck(const UVaelPlantArmData* NeckPlant) const;
	void GraftNeck(UVaelPlantArmData* NeckPlant, bool bNeckShadow);

	/** Lets it wither and vanish */
	void Wither();

	/** Turmruf: grows into its giant form for the seconds, taller and firing faster */
	void CallUp(float Seconds);

	/** Fires at once, stronger, like when the wave of the root net reaches it */
	void FireNow(float Power);

	/** The plant of the tower */
	UVaelPlantArmData* GetPlant() const { return Plant; }

	/** Top of the column, where the crown sits */
	FVector GetCrown() const;

	/** The Floromant who planted it */
	AVaelCharacter* GetGardener() const;

private:

	/** Builds the column and the crown */
	void Build();

	/** Moves column and crown as far as the tower has grown, the crown turned a little towards its target */
	void UpdateLook(float DeltaSeconds);

	/** Joins the tower with another into a symbiosis; this one leads and acts for both */
	void FuseWith(AVaelPlantTower* Other);

	/** Fires its own shot, or the pair's, at the target */
	void Fire(AActor* Target, float Power);

	USplineMeshComponent* MakeStalk(UStaticMesh* Mesh);

	UPROPERTY(Transient)
	TObjectPtr<UVaelPlantArmData> Plant;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> Column;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> CrownStalks;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> CrownPieces;

	/** The core in the crown (Harzkolben): the shots leave from its tip */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> CrownCore;

	/** The fairies of a Feenragwurz tower */
	UPROPERTY(Transient)
	TObjectPtr<class AVaelFairyEscort> Escort;

	/** Knot of the symbiosis, only on the tower that leads it */
	UPROPERTY(Transient)
	TObjectPtr<UVaelSymbiosisKnotComponent> Knot;

	/** The other tower of a symbiosis, and whether this one leads it */
	TWeakObjectPtr<AVaelPlantTower> Partner;
	bool bLeads = false;
	EVaelSymbiosis Symbiosis = EVaelSymbiosis::None;
	float FuseGrow = 0.0f;

	bool bShadow = false;
	bool bWithering = false;
	float Grow = 0.0f;
	float LifeLeft = 0.0f;
	float FireCountdown = 0.5f;

	/** Game time until which it fires faster because it was watered */
	double WateredUntil = -1.0;
	float RoseBeatCountdown = 1.0f;

	/** Glass dome of a Glimmklee tower, or of a pair with a Glimmklee */
	TWeakObjectPtr<class AVaelGlimmDome> Dome;

	/** Direction of the crown on top of the bent column */
	FVector GetCrownAxis() const;

	/** Lets the column bend like a spring towards where it should lean (aim, sway), kicked by its shots */
	void UpdateBend(float DeltaSeconds);

	/** True for the plants that bend their column towards the target and shoot where the crown looks (like a Hydra) */
	bool AimsLikeHydra() const;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/**
	 *  The shared trunk of a symbiosis (Boris 2026-10-26): both towers lean in, their columns meet in the middle and twist round
	 *  each other into one trunk twice as thick, which carries both crowns up as one mixed blossom. False while not fused.
	 *  Center is the foot of the trunk, Bend the leader's, Fuse how far it has grown together (0 to 1).
	 */
	bool GetTrunk(FVector& OutCenter, FVector& OutBend, float& OutLength, float& OutFuse) const;

	/** Crown and its direction of the tower standing alone */
	FVector GetOwnCrown() const;
	FVector GetOwnCrownAxis() const;

	/**
	 *  The crown stalks fire in turn like the fingers of the hand (Boris 2026-10-26): aiming they draw together into a bundle, the
	 *  stalk whose turn it is glows up in a ball and draws back, its head flies off as the shot and grows again
	 */
	TArray<float> StalkCharges;
	TArray<float> StalkRegrow;
	TArray<float> StalkKicks;
	TArray<FVector> StalkTips;
	TArray<FVector> StalkDirections;
	int32 NextStalk = 0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> ChargeOrbs;

	/** Charging, regrowing and the glow balls of the crown stalks */
	void UpdateStalkShots(float DeltaSeconds);

	/**
	 *  The mixed blossom charges before the pair acts (only on the leader): the parts of both plants light up, sparks of light
	 *  run from them into the heart, the heart swells and fires
	 */
	float PairCharge = 0.0f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> StreamOrbs;

	void UpdatePairCharge(float DeltaSeconds);

	/** Twisted pieces of each column vine up the shared trunk, made when the tower fuses */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> Braid;

	// --- Question-mark towers (Boris 2026-11-06): the plants that shoot single straight shots (Glutdistel, Taublatt, Windhalm)
	// rise, curl over at the top like a "?" and hang their crown down in front, looking ahead; they shoot flat and straight like
	// her arms

	/** True for a plant listed in UVaelFloromantSettings::HookTowerPlants */
	bool IsHookTower() const;

	/** Top of the curl, where the column turns over into the hanging neck */
	FVector GetHookApex() const;

	/** The hanging neck of each column vine, from the top of the curl down into the crown */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> HookNeck;

	/** Cached once in Build */
	bool bHook = false;

	/** Middle line of the snake (foot, curl, dip, head) and its tangents, kept from the last look update */
	FVector HookPoints[4];
	FVector HookTangents[4];

	/** A point on the middle line, T from 0 (foot) to 3 (head) */
	FVector GetHookCurve(float T) const;

	// --- Plant dragon (Boris 2026-11-06): a second Glutdistel planted at a Glutdistel snake does not stand beside it; it sinks
	// into the ground, its glow runs through the snake up to the head, and the head grows into a dragon head woven of vines,
	// horned and bushy with thistles. When it fires it opens its jaws and the ring of Glutdisteln in its throat fires round
	// and round as a drumfire

	/** The snake that carries the dragon head, and the tower that sank into it */
	bool bDragon = false;
	bool bAbsorbed = false;

	/** Growth of the dragon head (0 to 1), its jaw (0 shut to 1 wide open) and the turn of the thistle ring in the throat */
	float DragonGrow = 0.0f;
	float Jaw = 0.0f;
	float DrumAngle = 0.0f;

	/** Where the sunk tower stood: the glow runs from there into the foot of the snake */
	FVector FeedFrom = FVector::ZeroVector;

	/** Shots of the drumfire still to come, the time to the next one, which head of the ring fires next */
	int32 BurstLeft = 0;
	float BurstTimer = 0.0f;
	float BurstPower = 1.0f;
	int32 NextDrum = 0;
	TWeakObjectPtr<AActor> BurstTarget;
	TArray<float> DrumRegrow;

	/** Frame of the head on the crown of the snake (scaled with the tower), and of the lower jaw at its hinge; the vines, teeth
	 *  and root fibres of the head are laid into these once and move with them */
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> HeadFrame;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> JawFrame;

	/** The shared root wood of every dragon: its material (the plants colour its veins), the skull and the lower jaw */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WoodMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> WoodSkull;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> WoodJaw;

	/** The neck tufts are thin roots of the root wood (laid thicker than plant stalks) */
	bool bWoodTufts = false;

	/** Turm-Baukasten (Boris 2026-12-17): in a wood pair the carrying tower turns into root wood; the partner's vines only wind
	 *  round it as a thin net of veins in its own colour */
	bool bVeinStrands = false;

	/** Dornenfaust (FistTowerPlants): the crown heads are pressed into one fist with wooden claws and a glowing core */
	bool bFist = false;

	/** A fist tower that has grown its fist; a young one is a thin arm with a single head */
	bool bFistGrown = false;

	/** Height scale of the tower: a young fist tower stands smaller */
	float SizeScale() const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> FistClawPieces;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> FistCores;

	/** Vielköpfig: how many necks, each with its own fist, and how many the Adernbaum lets it carry */
	int32 FistNecks = 1;
	int32 FistNeckCapacity = 1;

	/** The plant of each neck (the first is the tower's own), its form, and where its heads and claws start in the arrays */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UVaelPlantArmData>> NeckPlants;
	TArray<bool> NeckShadows;
	TArray<int32> NeckFirstHead;
	TArray<int32> NeckFirstClaw;

	/** Drachenweg "Schuppen und Kiefer": its shots hit harder, a wooden jaw grows under the fist; "Holzschädel": the skull over it */
	bool bDragonScales = false;
	bool bDragonSkull = false;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> KieferFrame;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> KieferJawFrame;

	/** The upper jaw of the Kiefer-Knospe, closing over the fist from above */
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> KieferUpperFrame;

	/** Plates of scale wood along the dragon's back, a crest from the shoulders to the skull */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> DragonCrest;
	// The water dragon's side fins, in pairs along the flanks of its neck (Boris 2026-12-18)
	UPROPERTY()
	TArray<TObjectPtr<USplineMeshComponent>> SideFins;

	/** Feuerdrache: glowing Glutdistel balls between the spines, left and right along the neck */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> DragonEmbers;

	/** Erddrache: stones grown into the neck between the spines (placed each frame) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> DragonStones;

	/** Wasserdrache: the frill as a fan of flat lamellae of root wood (Boris 2026-12-18: the element in the dragon's own wood) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> WoodFrill;

	/** A strand of the dragon's root wood hung on a part of its head, laid once or each frame in that part's space */
	USplineMeshComponent* AddWoodStrand(USceneComponent* Parent);
	static void LayStrand(USplineMeshComponent* Strand, const FVector& A, const FVector& TangentA, const FVector& B, const FVector& TangentB, const FVector2D& ScaleA, const FVector2D& ScaleB, const FVector& UpDir = FVector::ZeroVector);

	/** Builds the wood, heads, claws and core of one more neck of the given plant */
	void AddNeck(UVaelPlantArmData* NeckPlant, bool bNeckShadow);

	/** The plant whose head this is */
	const UVaelPlantArmData* PlantOfHead(int32 Head, bool& bOutShadow) const;

	/** Vielköpfig: every neck keeps its own rhythm, so the tower fires that much faster */
	float FistIntervalScale() const;

	bool IsMultiNeck() const;
	FVector NeckForward(int32 Neck) const;
	FVector NeckFootOffset(int32 Neck) const;
	float NeckScale(int32 Neck) const;
	FVector GetNeckApex(int32 Neck) const;
	FVector GetNeckCrown(int32 Neck) const;
	FVector GetNeckAxis(int32 Neck) const;

	/** Dornenfaust body (Boris 2026-12-18): a standing question mark like the dragon's body, first swinging forward, then back, the
	 *  head on top looking where it fires; further necks fork off the trunk to the sides. Four points from foot (or fork) to head */
	bool HasFistBody() const;
	void GetFistNeckPose(int32 Neck, FVector OutPoints[4], FVector& OutAxis) const;

	/** Lays the fist: heads on a ball round the crown, claws round it (open in a fight), core glowing with the charge */
	void UpdateFist(const FVector& Crown, const FVector& Axis, const FVector& U, const FVector& V, float Bloom, float Time);

	/** Turns this tower's column into root wood (the material and strands of the dragons) */
	void MakeWoodBody(const UVaelPlantArmData* PartnerPlant);

	/** The vines, thorn teeth and root fibres of skull and jaw (laid once) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> DragonVines;

	/** Shaggy root tufts along the lifted neck (follow the snake every frame) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> DragonManeStalks;

	/** Earth sprays once per drumfire, when the jaws tear open */
	bool bSprayed = false;

	/** Thistle heads: first the ring in the throat, then the ones in the tangle of the skull, then those of the neck */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> DragonHeads;

	/** Glow balls: two eyes, the throat, then the sparks that run up the snake while it grows */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> DragonGlows;

	void BuildDragon();
	void UpdateDragon(float DeltaSeconds);

	// --- Mouth organ (Boris 2026-11-19): the plant that sank into the snake builds an organ in the dragon's jaws and decides its
	// breath. Dampfdrache (Glutdistel + Taublatt): four Taublatt petals clamp a glowing Glutdistel in the throat like the rose
	// pistol; they squeeze, and a jet of steam streams out that leaves clouds of scalding, blinding steam

	/** The plant that sank in (the Glutdistel of a Glutbusch, the Taublatt of a Dampfdrache) */
	UPROPERTY(Transient)
	TObjectPtr<UVaelPlantArmData> DragonPartner;

	/** The material of the sunk tower, for the partner's pieces in the head */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> PartnerMaterial;

	/** True for the steam dragon */
	bool bSteamDragon = false;

	/** Donnerdrache (Windhalm + Glutdistel, Boris 2026-11-19): like the mage's wind and fire make the Kettenblitz, the dragon
	 *  breathes lightning that leaps from enemy to enemy; wet ones and those in steam carry it further. Windhalm blades stand
	 *  out of its cheeks like gills and sweep back from its skull like horns, crackling with arcs while it charges, and a ring
	 *  of blades round the glowing core in its throat */
	bool bThunderDragon = false;

	/** Erddrache (Boris 2026-12-18): a thicker neck with stones grown into the wood */
	bool bEarthDragon = false;
	/** Frostdrache: the flood dragon of water and air, ice crystals instead of the frill, its jet freezes */
	bool bFrostDragon = false;
	/** Sumpfdrache (Boris 2026-12-19): the earth dragon of water and earth, dripping mud, lying in a wide swamp that slows */
	bool bSwampDragon = false;
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> SwampCurtains;
	float SwampBubbleTick = 0.0f;
	float SwampDragTick = 0.0f;

	/** Pechdrache (fire and earth, Boris 2026-12-19): the fire dragon of tarred wood with glowing resin boils on it. It spits
	 *  lumps of pitch that leave pools where enemies stick and smoulder, rains burning pitch that sets the pools alight, and
	 *  its boils burst over whoever comes close */
	bool bPitchDragon = false;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PitchBoils;
	/** Per boil: where it sits (0..3 along the neck, or below 0 for the skull, then its place there), how it regrows */
	TArray<FVector> PitchBoilPlaces;
	TArray<float> PitchBoilRegrow;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PitchLumps;
	TArray<FVector> PitchLumpVelocity;
	TArray<float> PitchLumpAge;
	TArray<bool> PitchLumpBurning;
	/** Per lump: the stub of a Harzkolben cob it is (the lump above is then only the glow of a burning one) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PitchLumpCobs;
	/** The tips of the cobs this frame, where the resin drips */
	TArray<FVector> PitchBoilTips;
	/** Where the crest's spines would stand this frame: the pitch dragon has cobs of the Harzkolben there instead */
	TArray<FVector> PitchCrestRoot;
	TArray<FVector> PitchCrestWay;
	TArray<float> PitchCrestLength;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PitchCrestCobs;
	/** The cobs stuck in the scarf of neck wood the pitch dragon wears instead of horns */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PitchScarfCobs;
	/** Runnels of resin running down the neck, two pieces each, in the flowing pitch */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> PitchRunnels;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PitchRunnelMaterial;
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UVaelSurfacePoolComponent>> PitchPools;
	TArray<FVector> PitchPoolAt;
	TArray<float> PitchPoolAge;
	TArray<float> PitchPoolRadius;
	TArray<bool> PitchPoolLit;
	float PitchPoolTick = 0.0f;
	float PitchBoilTick = 0.0f;
	float PitchDripTick = 0.0f;
	float PitchRainCooldown = 5.0f;
	void UpdatePitch(float DeltaSeconds, float Height);

	/** Bluetenstaubdrache (air and earth, Boris 2026-12-19): the storm dragon of bleached wood with gold dust in its grooves and
	 *  the open lilies of the Glasurbluete on its neck and behind its head, breathing open and shut and dusting pollen. It
	 *  breathes pollen clouds that confuse; a cloud it breathes into again and again turns to fever pollen, and the enemies in it
	 *  go for each other. Now and then it drops chalices among the enemies, which root and dust a field of pollen */
	bool bPollenDragon = false;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PollenCups;
	/** Per chalice: when it next dusts, how far it has grown back after being thrown */
	TArray<float> PollenCupPuff;
	TArray<float> PollenCupRegrow;
	TArray<FVector> PollenCupMouth;
	TArray<FVector> PollenCloudAt;
	TArray<float> PollenCloudAge;
	TArray<float> PollenCloudRadius;
	TArray<int32> PollenCloudDensity;
	TArray<float> PollenCloudPuff;
	/** The chalices thrown into the field: flying (not landed), then rooted; age below 0 is free */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PollenFieldCups;
	TArray<FVector> PollenFieldVelocity;
	TArray<float> PollenFieldAge;
	TArray<bool> PollenFieldLanded;
	TArray<float> PollenFieldPuff;
	float PollenFieldCooldown = 6.0f;
	/** Its rose look (Boris 2026-12-19, after a rose dragon): a big collar of petals round the neck behind the head, petals
	 *  instead of the Windhalm blades on its wings, and long braids of petals hanging back from its skull */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PollenCollar;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PollenWingPetals;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PollenBraids;
	float PollenStatusTick = 0.0f;
	void UpdatePollen(float DeltaSeconds, float Height);
	/** Breathes a stream of pollen from the jaws at Goal: a new cloud there, or the one there grows denser */
	void BreathePollen(const FVector& Goal);
	/** Throws a lump of pitch in an arc to land at To after the given seconds */
	void SpitPitch(const FVector& From, const FVector& To, float FlightSeconds, bool bBurning);
	/** A lump came down: a pool of pitch there, or the one already there grows; a burning lump sets it alight */
	void LayPitch(const FVector& At, bool bBurning);
	/** How much longer the swamp dragon holds its prey under than the earth dragon bites */
	float GetDiveHold() const { return bSwampDragon ? 2.4f : 0.0f; }
	/** Strings of mud drawn out of the head down into the swamp, two pieces each */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> SwampStrings;
	UPROPERTY(Transient)
	TObjectPtr<class UVaelSurfacePoolComponent> SwampPool;
	float SwampSlowTick = 0.0f;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> FrostCrystals;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> FrostSpikes;
	FVector FrostBloomAt = FVector::ZeroVector;
	float FrostBloomAge = -1.0f;
	TMap<TWeakObjectPtr<AActor>, float> FrostExposure;
	/** Frostdrache: patches of hoarfrost along where its breath touched the ground, each with a few ice stones in it */
	struct FFrostPatch
	{
		FVector At = FVector::ZeroVector;
		float Age = -1.0f;
		float Radius = 100.0f;
		int32 Seed = 0;
	};
	TArray<FFrostPatch> FrostPatches;
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UDecalComponent>> FrostFilms;
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UMaterialInstanceDynamic>> FrostFilmLooks;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> FrostPatchStones;
	void PlaceIceStone(UStaticMeshComponent* Stone, const FVector& Foot, const FVector& Way, float Length, int32 Index, float Slim = 1.0f) const;

	/** Seconds of the breath left, to the next strike, strikes left, its power, seconds to the next crackle between the blades */
	float ThunderLeft = 0.0f;
	float ThunderTimer = 0.0f;
	int32 ThunderStrikes = 0;
	float ThunderPower = 1.0f;
	float CrackleTimer = 0.0f;

	/** Tips of the gill and horn blades in the frame of the head (arcs leap between them) */
	TArray<FVector> BladeTips;

	/** One lightning strike out of the jaws: to the target, then from enemy to enemy */
	void StrikeThunder(const FVector& Mouth, float Power, float Height);

	/** Glutglasdrache (Glimmklee + Glutdistel, 2026-11-19): leaves of the sunk Glimmklee frame a burning glass in its jaws; light
	 *  gathers in it, and a thin focused sun beam of its own (Boris: not the mage's beam) sweeps out of it and leaves a trail of
	 *  burning ground */
	bool bSunDragon = false;

	/** Seconds of the beam left, whether it has been lit in this breath, its power; seconds to its next burn and next fire */
	float SunLeft = 0.0f;
	bool bSunLit = false;
	float SunPower = 1.0f;
	float SunBurnTimer = 0.0f;
	float SunFireTimer = 0.0f;

	/** Where the last fire of the beam was laid (it only burns where it strikes) */
	FVector SunFirePlace = FVector(1.0e7f);

	/** The look of the beam: a thin white-hot core, a golden halo round it, a glow where it ends, motes of light running along */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> SunCore;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> SunHalo;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> SunEnd;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> SunMotes;

	/** How far the beam is lit (0 to 1, it shoots out and fades) */
	float SunShown = 0.0f;

	/** Burns along the beam, lays the trail of fire and moves its look */
	void UpdateSunBeam(float DeltaSeconds, float Height);

	/** Sturmdrache (Windhalm + Windhalm, Boris 2026-11-19): a slim dragon of grass with wings of Windhalm blades growing out of
	 *  its neck behind the curl. The wings fire the fan of darts: they rise and draw back, sweep forward and their blades fly
	 *  off as darts and grow again; the head aims, roars and bites */
	bool bWingDragon = false;

	/** Root strands of both wings (left first): per wing two arm pieces, then the ribs */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> WingBones;

	/** Blades spanned between the ribs of both wings (left first), how far each has grown again (0 to 1), and their tips */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> WingBlades;

	/** The inner wing like a bird's (Boris 2026-12-18): long blades hanging back from the arm down to the body, and a shorter
	 *  row over them, so the wing stands in two tiers; they stay on the wing (only the outer blades fly off) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> WingCoverts;

	/** Wooden ribs of the inner wing, hanging from the arm back to the body like the fingers of the outer wing */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> WingInnerRibs;

	TArray<float> FeatherGrow;
	TArray<FVector> FeatherTips;

	/** Seconds into the wing strike (negative: none), whether it has fired, its power; the pose: spread, lift, forward sweep */
	float WingStrike = -1.0f;
	bool bWingFired = false;

	/** The storm dragon's beats take turns (Boris 2026-12-18): one raises the two whirlwinds, the next a blast of air with the blades */
	bool bWhirlBeat = false;
	float WingPower = 1.0f;
	float WingSpread = 0.0f;
	float WingLift = 0.0f;
	float WingSweep = 0.0f;

	/** Moves the wings and fires their darts */
	void UpdateWings(float DeltaSeconds, float Height);

	/** Erddrache (Boris 2026-12-18): its root field, the enemies it holds, its dive and the jaws that snap from below */
	void UpdateEarth(float DeltaSeconds, float Height);
	void UpdateSwamp(float DeltaSeconds, float Height);
	void UpdateFrost(float DeltaSeconds, float Height);
	// Dampfdrache (Boris 2026-12-18): holes all over its back, spines and horns out of which steam wells up softly
	void UpdateSteamVents(float DeltaSeconds, float Height);
	// Dampfdrache: little surges of water running up its turquoise partner roots before the steam boils out (Boris 2026-12-19)
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PartnerPulses;
	TArray<float> PulseAlong;
	TArray<int32> PulseRoot;
	TArray<float> PulseRootTimers;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> VentMouths;
	UPROPERTY(Transient)
	TObjectPtr<class UVaelCloudCardsComponent> VentCards;
	TArray<FVector> VentPlaces;
	TArray<FVector> VentNormals;
	TArray<float> VentTimers;
	// Seconds a vent still hisses its narrow jet for
	TArray<float> VentBursts;
	// Steam owed to each jet since its last card, so the thread stays closed at any frame rate
	TArray<float> VentEmits;
	TArray<FVector> VentCardPlaces;
	TArray<FVector> VentCardVelocities;
	TArray<float> VentCardAges;
	TArray<float> VentCardGrowth;

	/** Flutdrache (Taublatt + Taublatt, 2026-11-19): a Taublatt dragon with a frill of Taublatt petals behind its head that
	 *  folds flat at rest and fans wide open when it charges; it breathes a water jet out of its jaws that soaks and pushes back */
	bool bFloodDragon = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> FrillPetals;

	/** How far the frill is open (0 to 1); the water jet itself runs on the beam of the sun dragon (SunLeft, UpdateSunBeam) */
	float FrillOpen = 0.0f;

	/** Where the beam leaves the glass this frame */
	FVector SunMouth = FVector::ZeroVector;

	/** The burning glass and the clover leaves round its rim */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> LensGlass;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LensMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> LensLeaves;

	/** The four petals of the steam gland, and the partner's leaves grown into the skull */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> GlandPetals;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> HeadLeaves;

	/** Roots of the sunk partner in its own colour, winding up round the neck from the foot to the head (pieces per root in turn) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> PartnerVines;

	/** The steam jet in the look of the mage's steam (Boris 2026-11-19): soft cloud cards born at the gland, flying out along
	 *  the jet, swelling and fading; per card where it is, how fast it flies, its age in seconds (negative: free) */
	UPROPERTY(Transient)
	TObjectPtr<class UVaelCloudCardsComponent> JetCards;
	/** Frostdrache: small light-blue glints of cold flying in its breath */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> FrostGlints;

	TArray<FVector> JetCardPlaces;
	TArray<FVector> JetCardVelocities;
	TArray<float> JetCardAges;
	float JetSpawnDebt = 0.0f;

	/** Births, moves and fades the cards of the steam jet */
	void UpdateJetCards(float DeltaSeconds, const FVector& Mouth, const FVector& Way, float Height);

	/** Seconds of the steam jet left, to its next puff, its power, puffs so far; how tight the petals press (0 open to 1 shut) */
	float JetLeft = 0.0f;
	float JetTimer = 0.0f;
	float JetPower = 1.0f;
	int32 JetPuffs = 0;
	float Squeeze = 0.0f;

	/** True while the dragon breathes: drumfire or steam jet */
	bool IsBreathing() const { return BurstLeft > 0 || JetLeft > 0.0f || ThunderLeft > 0.0f || SunLeft > 0.0f || WingStrike >= 0.0f; }

	/** Seconds the breath lasts (the sweep of the head runs over it) */
	float GetBreathSeconds() const;

	/** One puff of the steam jet: scalds along the jet and leaves a cloud where it ends */
	void PuffSteam(const FVector& Mouth, const FVector& Way, float Height);

	// --- Living dragon neck (Boris 2026-11-19): the long neck from the ground to the head is a chain of springy joints rooted
	// at the foot; the head leads and the curl and the dip follow late, so it sways, sniffs, follows its target, draws back like
	// a cobra before the drumfire, kicks back with every shot, sweeps the fire over a fan and lunges out to bite close enemies

	/** Joints of the neck in world space and their speeds: the top of the curl, the dip and the head; the head's facing */
	FVector NeckApex = FVector::ZeroVector;
	FVector NeckDip = FVector::ZeroVector;
	FVector NeckHead = FVector::ZeroVector;
	FVector NeckApexVelocity = FVector::ZeroVector;
	FVector NeckDipVelocity = FVector::ZeroVector;
	FVector NeckHeadVelocity = FVector::ZeroVector;
	FVector HeadFacing = FVector::ForwardVector;
	bool bNeckPlaced = false;

	/** The free spine (Boris 2026-11-19): rooted fast in the ground, the whole body from the roots to the nape is a chain of joints
	 *  of fixed length that snakes after the head, and the head roams freely round its roots; the last joint is NeckHead */
	TArray<FVector> Spine;
	TArray<FVector> SpineVelocity;

	/** Time of the roaming head; it stands still while the dragon breathes */
	float RoamTime = 0.0f;

	/** Seconds since the dragon began to burst out of the earth (negative: done or never), and the next rumble of the ground */
	float EmergeTime = -1.0f;
	float EmergeRumble = 0.0f;

	/** The braided strands laid along the spine (per vine one piece per segment, then a thick core that fills the gaps), and the
	 *  roots anchoring the foot in the ground */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> SpinePieces;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> GroundRoots;

	/** A point on the spine, U from 0 at the roots to 1 at the head */
	FVector GetSpinePoint(float U) const;

	/** Lays the strands of the spine and the ground roots */
	void LaySpine(float Height, float NeckSlim);

	/** Drawn back before the drumfire (0 to 1), turn of the fan sweep in radians, seconds into the drumfire */
	float Coil = 0.0f;
	float Sweep = 0.0f;
	float BurstAge = 0.0f;

	/** The bite: seconds into it (negative: none), seconds until the next one, whom it bites, where it strikes, whether it hit */
	float BiteTime = -1.0f;
	float BiteCooldown = 0.0f;

	/** Erddrache: roots over the ground round its foot, in waves (laid each frame) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> EarthRoots;

	/** Erddrache: jaws of root wood that break out of the ground under the held enemy */
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> EarthJawFrame;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> EarthJawLower;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> EarthJawUpper;

	/** Enemies its roots hold, until when, and which root holds them */
	TMap<TWeakObjectPtr<AActor>, float> EarthHeld;
	TMap<TWeakObjectPtr<AActor>, int32> EarthHeldBy;

	/** The dive: seconds in (-1 for none), where it snaps, at whom, whether it has bitten, and the pause after it */
	float DiveTime = -1.0f;
	FVector DivePoint = FVector::ZeroVector;
	TWeakObjectPtr<AActor> DiveTarget;
	bool bDiveSnapped = false;
	float DiveCooldown = 0.0f;
	float EarthTear = 0.0f;
	float EarthHoldTick = 0.0f;
	float EarthRootTear = 0.0f;
	TArray<float> EarthRootSurface;
	TWeakObjectPtr<AActor> BiteTarget;
	FVector BitePoint = FVector::ZeroVector;
	bool bBitten = false;

	/** Moves the joints of the dragon neck towards their pose of the moment */
	void UpdateDragonNeck(float DeltaSeconds, float Height);

	/** Where the crown looks, eased towards the target */
	FVector LookDirection = FVector::ForwardVector;
	TWeakObjectPtr<AActor> Target;

	/** Bend of the column: flat direction times the angle in radians, and its speed (Boris 2026-10-26) */
	FVector Bend = FVector::ZeroVector;
	FVector BendVelocity = FVector::ZeroVector;

	/** 0 to 1 while the tower aims at a target; the bud of a Mohnmörser opening at a throw */
	float AimBlend = 0.0f;

	/** Seconds of the Turmruf left, and how far it has grown into its giant form (0 to 1) */
	float CallLeft = 0.0f;
	float Giant = 0.0f;

	/** Turmrufe in a row while it stands giant: each grows the veil of a Mondtraufe pair a little more (Boris 2026-11-04) */
	int32 CallStacks = 0;

	/** Size of the veil of a Mondtraufe pair against the hands: +20 % fused, +12 % per Turmruf, at most +50 % */
	float GetVeilScale() const;
	float BudOpen = 0.0f;

	// --- Schlotwinde tower (Boris 2026-11-06): no crown; the vines rise and their tips stop short of each other, and each vine
	// acts alone: an enemy close by is lashed, one further out is caught, held and pulled to the foot of the tower

	bool IsBindweedTower() const;
	void BuildBindweedTower();
	void UpdateBindweedTower(float DeltaSeconds, bool bActs);

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> WindTendrils;

	/** Leaves at the tips and golden trumpets along the vines */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> WindTips;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> WindTrumpets;

	/** Per vine: seconds into its lash (negative: none), seconds until it may act again, the way it lashes, what it lashes, the
	 *  lasso it threw, whether the lash has hit */
	TArray<float> WindWhipTime;
	TArray<float> WindCooldown;
	TArray<FVector> WindWhipDir;
	TArray<float> WindWhipReach;
	TArray<TWeakObjectPtr<AActor>> WindWhipTarget;
	TArray<TWeakObjectPtr<class AVaelBindweedLasso>> WindLassos;
	TArray<bool> WindHit;
	/** Whether the enemy a vine pulled in has been tied to the Rankenbrücke yet */
	TArray<bool> WindBound;

	/** Rankenbrücke (two Schlotwinde towers, Boris 2026-11-06): the living fence spanned between them */
	TWeakObjectPtr<class AVaelVineWall> Bridge;
};
