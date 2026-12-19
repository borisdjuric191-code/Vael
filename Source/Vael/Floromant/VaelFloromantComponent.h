// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UI/VaelHUDClassData.h"
#include "Floromant/VaelSymbiosis.h"
#include "Floromant/VaelPlantArmData.h"
#include "VaelFloromantComponent.generated.h"

class AVaelCharacter;
class AVaelPlant;
class UVaelPlantData;
class UVaelPlantArmComponent;
class UVaelPlantArmData;

/**
 *  What a player does as Floromant, on its own controls (IMC_Floromant, see AVaelPlayerController):
 *  the hands turn into plants of the seed belt and fire while L1 / R1 are held, L2 / R2 plant towers, both together the Turmruf
 *  (towers grow into their giant form). Since Boris 2026-10-27: Square takes root, Cross the Kreuzschuss (charged while held;
 *  outside of fights it uses and sows), Circle while rooted dives through the roots to a tower, Triangle tapped swaps the hands.
 *  Sowing of the own plants, Wurzelgriff, Wurzelsprung to plants and the Dornenpeitsche stay in the code but have no button.
 *  Saft is the mana of the character, shown in its place, and flows back slowly.
 */
UCLASS()
class UVaelFloromantComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	/** Constructor */
	UVaelFloromantComponent();

	// --- Seed belt

	/** Picks one of the seeds of the belt */
	void SelectBelt(int32 Index);

	int32 GetBeltSize() const;
	int32 GetBeltSelection() const { return BeltSelection; }
	UVaelPlantData* GetBeltPlant(int32 Index) const;

	/** Name and colour of a seed of the belt, in the form the Floromant grows */
	FText GetBeltName(int32 Index) const;
	FLinearColor GetBeltColor(int32 Index) const;

	// --- Abilities

	/** Square: sows the picked seed towards the point on the ground, no farther than the throw range */
	bool Sow(const FVector& AimLocation);

	/** Circle: own and wild plants around act for a few seconds, each for its Saft */
	int32 CallGarden();

	/** Cross: roots shoot out of the ground at the aim point, bind and choke */
	bool RootGrip(const FVector& AimLocation);

	/** Triangle: leaps to the own plant nearest to the aim point */
	bool RootLeap(const FVector& AimLocation);

	/** Flügelschlag (knot E_st0 of the Adernbaum): her wings throw her far towards the aim; pollen bursts where she starts
	 *  and where she lands and slows the enemies there */
	bool WingLeap(const FVector& AimLocation);

	/** L2 + R2, Turmruf: her towers around grow into their giant form and fire faster (rooted: through the root net, farther),
	 *  and her own plants around act */
	int32 Overgrow();

	/** R2: a thorny vine lashes ahead */
	bool ThornWhip(const FVector& AimLocation);

	/** Grows the plant of a seed that has landed; the oldest plant withers if there are too many */
	AVaelPlant* PlantSeed(UVaelPlantData* Plant, bool bShadow, const FVector& GroundLocation, float Yaw);

	/** Plants of this Floromant that still stand */
	int32 GetNumPlants() const;

	/** Lets every plant of this Floromant wither, for example when the player turns back into a mage */
	void WitherAll();

	/** Seconds until the ability can be used again, and its whole cooldown; 0 for abilities without one */
	float GetCooldownLeft(EVaelHUDAbility Ability) const;
	float GetCooldownDuration(EVaelHUDAbility Ability) const;

	/** Plant data of a plant of the garden or the world by its id, like "Glimmklee"; null if there is none */
	static UVaelPlantData* FindPlantData(FName PlantId);

	// --- Plant arms: the seed belt picks a plant of the repertoire and lays it on a hand, which turns into it and fires

	/** The plant wheel of the hands (Boris 2026-11-04): a few fixed places she fills with plants of her repertoire, in a fixed
	 *  order, so each is found blind. Places unlocked (HandWheelSlots), the plant in one (null for an empty place) */
	int32 GetHandBeltSize() const;
	UVaelPlantArmData* GetHandBeltPlant(int32 Index) const;

	/** All plants she knows for her hands, and setting one into a place of the wheel */
	int32 GetCatalogSize() const;
	UVaelPlantArmData* GetCatalogPlant(int32 Index) const;
	void SetWheelPlant(int32 Slot, UVaelPlantArmData* Plant);

	/** Picks the plant on the wheel; one not on it goes into the picked place first (cheats, smoke test). False if unknown */
	bool PickPlant(const UVaelPlantArmData* Plant);

	/** The medallion of a place (Boris 2026-11-04): its side (true = shadow) as the path shows it; whether it can be turned now
	 *  (only before the vow, not for light-only plants); turning the picked one (d-pad up held, 3) */
	bool IsWheelShadow(int32 Slot) const;
	bool CanFlipWheel(int32 Slot) const;
	void FlipWheel();
	float GetWheelFlipAge() const { return WheelFlipAge; }

	/** Pairs she has grown at least once (crossed or fused towers), shown by name in the HUD; the others stay "?" (not saved yet) */
	bool IsPairKnown(EVaelSymbiosis Kind) const { return KnownPairs.Contains(static_cast<uint8>(Kind)); }
	void LearnPair(EVaelSymbiosis Kind) { if (Kind != EVaelSymbiosis::None) { KnownPairs.Add(static_cast<uint8>(Kind)); } }

	// --- Drachenerbe (dragon heritage, Boris 2026-11-19; first called Gestalt): a pair she has grown can be awakened in the Keimgeflecht into its stronger form (the plant
	// dragon); she may let it sleep again any time. Opens with the knot Drachenerbe (t_E2) of her Adernbaum

	/** True if the pair's Gestalt is awake: fused towers of the pair grow into it */
	/** Drachenerbe in the Adernbaum wakes every dragon pair (Boris 2026-12-18: the Drachenweg crosses the elements; no single waking any more) */
	bool IsHeritageAwake(EVaelSymbiosis Kind) const { return IsHeritageLevelReached(); }

	/** True once she has taken the knot Drachenerbe (t_E2) in her Adernbaum */
	bool IsHeritageLevelReached() const;

	/** Wakes the Gestalt of a pair or lets it sleep; false if the pair has none, is not grown yet or her level is too low.
	 *  bForce skips the checks (cheat) */
	bool SetHeritageAwake(EVaelSymbiosis Kind, bool bAwake, bool bForce = false);

	/** The crosses shown on the plate of a plant: the pair with itself and with each other plant of her repertoire, the grown
	 *  ones first and among them those with a Gestalt */
	void GetPlateCrosses(const UVaelPlantArmData* Plant, TArray<TPair<EVaelSymbiosis, const UVaelPlantArmData*>>& Out) const;

	/** What her tree does to a plant for one effect: 1 = unchanged. The Erbanlagen of the Keimgeflecht are gone (Boris 2026-12-17:
	 *  the Adernbaum replaces it); so far only the Glutdistel's "feuert immer schneller" acts here */
	float GetGeneScale(const UVaelPlantArmData* Plant, EVaelGeneEffect Effect) const;

	/** Her hand power for this plant */
	float GetPlantPower(const UVaelPlantArmData* Plant) const;

	/** The plants of the wheel, known pairs and her Adernbaum into the save of her player slot and back */
	void WriteSave(struct FVaelSavedPlayer& Saved) const;
	void ReadSave(const struct FVaelSavedPlayer& Saved);

	/** The form a hand gets: light path light, shadow path shadow, twilight the left hand light and the right shadow, before the
	 *  vow the side it was laid on with */
	bool GetHandForm(bool bLeft, bool bChosen) const;
	int32 GetHandBeltSelection() const { return HandBeltSelection; }

	/** Pages through the seed belt of the hands, +1 down, -1 up */
	void PageHandBelt(int32 Step);

	/** Lays the picked plant on a hand */
	void PutOnHand(bool bLeft);

	/** Holds or lets go of the fire button of a hand */
	void SetHandFiring(bool bLeft, bool bFiring);

	/** The hand, made when first asked for */
	UVaelPlantArmComponent* GetHand(bool bLeft);

	/** The hand if it was made already, else null */
	UVaelPlantArmComponent* FindHand(bool bLeft) const { return bLeft ? LeftHand.Get() : RightHand.Get(); }

	/** True while a hand fires; the Floromant has landed and braces itself */
	bool IsFiring() const;

	/** How far each arm is stretched out to fire, 0 to 1 */
	float GetStance(bool bLeft) const;

	/** The fire limb of her tree: Flammenwerfer and Glutrinde (made when first asked for) */
	class UVaelFireLimbComponent* GetFireLimb();
	class UVaelFireLimbComponent* FindFireLimb() const { return FireLimb.Get(); }

	/** Her Adernbaum: the knots she has taken (made when first asked for) */
	class UVaelAdernbaumComponent* GetAdernbaum() const;

	/** How far a shield hand is raised before the face, 0 to 1 */
	float GetShieldStance(bool bLeft) const;

	/** True for a mortar hand (Funkenmohn), and how far it is drawn back to the shoulder while charging, 0 to 1 */
	bool IsMortarHand(bool bLeft) const;
	float GetMortarDraw(bool bLeft) const;

	/** The whip stroke of a lasso hand: seconds since it began (negative when none), its length, the side it starts high on */
	float GetWhipStroke(bool bLeft, float& OutDuration, float& OutStartSide) const;

	/** Share of the walking speed left while firing */
	float GetMoveSpeedScale() const;

	/** Lets both hands turn back into hands at once */
	void ClearHands();

	// --- Keimpelz: the moss pelt that reloads the plant bars

	/** Keimpelz in the pelt now, and its share of the most it holds */
	float GetKeimpelz() const { return Keimpelz; }
	float GetKeimpelzFraction() const;

	/** Adds Keimpelz to the pelt, for example from picking it after rain */
	void AddKeimpelz(float Amount);

	// --- Flight: hovering is quick and safe, landing gives fire power; up high she is out of reach of the ground, rooted she hits hardest

	/** R3: rise high or sink back; with bRiseToggles off it follows the button */
	void ToggleRise();
	void SetRiseHeld(bool bHeld);

	/** How far she has risen up high, 0 to 1 */
	float GetRise() const { return Rise; }

	/** True while she is up high and nothing on the ground reaches her */
	bool IsUpHigh() const { return Rise > 0.5f; }

	/** How far the roots of her feet have grown, 0 to 1; rooted she stands anchored */
	float GetRootGrowth() const { return RootGrowth; }
	bool IsRooted() const { return RootGrowth > 0.0f; }

	/** She wants to stand rooted (the roots grow while true, and shrink while false) */
	bool WantsRoot() const { return bRootWanted; }

	/** Rooted: how far her upper body is turned from where her feet took root, in degrees (left and right within MaxRootTwist) */
	float GetRootTwist() const { return IsRooted() ? RootTwist : 0.0f; }

	/** Rooted: an aim direction turned back to within MaxRootTwist of where her feet face; unchanged when not rooted */
	FVector ClampAimToRoots(const FVector& Aim) const;

	/** How wet her wings are, 0 dry to 1 soaked */
	float GetWingWetness() const { return WingWetness; }

	/** Strength of her hands: stronger while rooted */
	float GetHandPower() const;

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// --- Placeholders of the new controls, not built yet

	/** L2 / R2 (Q / E): the plant of the hand goes into the ground ahead and grows into a tower; the arm grows back meanwhile.
	 *  Two towers close together fuse into a symbiosis */
	void RootTower(bool bLeft, const FVector* At = nullptr, bool bPaid = false);

	/** Aiming towers (L2 / R2 held, Boris 2026-11-19): where the tower of the hands (1 left, 2 right, 3 both) goes after held
	 *  that many seconds of aiming, and the glowing mark there (Hands 0 hides it) */
	FVector GetTowerAimPoint(float AimSeconds) const;

	/** Keeps a mark moved by the right stick within her reach (not nearer than a tower is planted, not farther than the aim
	 *  range) and on the ground */
	FVector KeepTowerAim(const FVector& Point) const;
	void ShowTowerAim(int32 Hands, const FVector& At);

	/** Both held and let go: a glowing seed of the pair flies in an arc, burrows into the ground and the pair bursts out of the
	 *  earth there, a dragon where she has awakened its Drachenerbe */
	void SowSymbiosis(const FVector& At);

	/** Towers of this Floromant standing now */
	int32 GetNumTowers() const;

	/** The arms of both hands grow together and the pair acts at once (symbiosis at the player); Charge 0 to 1 acts bigger */
	void CrossHands(float Charge);

	/** Cross (Space), Kreuzschuss (Boris 2026-10-27): pressed, both hands stop firing and grow together, the knot swells; let go
	 *  (or once the short charge is over if it was let go early) the pair acts, bigger the longer it was held */
	void StartCross();
	void ReleaseCross();

	/** True while the hands are crossed and charging; they don't fire meanwhile */
	bool IsCrossCharging() const { return bCrossCharging; }

	/** Square (F): her feet take root, or let go (Boris 2026-10-27: rooting is a choice now) */
	void ToggleRoot();

	/** Circle while rooted: dives through the roots to her tower nearest the aim and comes up there still rooted. False if no
	 *  tower is in reach; then the dodge tears the roots out (TearOut) */
	bool RootDive(const FVector& AimLocation);
	void TearOut();

	/** Triangle tapped (R tapped): the plants of both hands change sides */
	void SwapHands();

	/** Triangle held (R): fills the plant bars of both hands from the Keimpelz pelt, as far as it reaches. Returns the shots reloaded. */
	int32 ReloadHands();

	/** Touchpad (Tab): Herbarium and repertoire */
	void OpenHerbarium();

private:

	/** The mark of an aimed tower and the seed of a sown pair in flight */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> AimMark;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> SeedShape;

	int32 AimHands = 0;
	FVector SeedFrom = FVector::ZeroVector;
	FVector SeedTo = FVector::ZeroVector;
	float SeedTime = -1.0f;

	/** Flies the seed, lets it burrow and the pair burst out */
	void UpdateSeed(float DeltaSeconds);

	/** Tells the player a control has no ability behind it yet */
	void ShowNotBuilt(const FText& Name) const;

	UPROPERTY(Transient)
	TObjectPtr<class UVaelFireLimbComponent> FireLimb;

	UPROPERTY(Transient)
	mutable TObjectPtr<class UVaelAdernbaumComponent> Adernbaum;

	/** Small lights on her body for the gates of the Adernbaum she has woken (2026-12-17): Funke the hands, Quelle the chest,
	 *  Wurzelgrund the feet, Hauch the shoulders */
	UPROPERTY(Transient)
	TArray<TObjectPtr<class UPointLightComponent>> GateLights;

	void UpdateGateGlow(float DeltaTime);
	float GateGlowAge = 0.0f;

	/** The two hands, made when first needed */
	UPROPERTY(Transient)
	TObjectPtr<UVaelPlantArmComponent> LeftHand;

	UPROPERTY(Transient)
	TObjectPtr<UVaelPlantArmComponent> RightHand;

	int32 HandBeltSelection = 0;

	/** The places of the wheel, filled from the repertoire in its order the first time they are asked for */
	UPROPERTY(Transient)
	mutable TArray<TObjectPtr<UVaelPlantArmData>> WheelSlots;

	/** The side each medallion was turned to before the vow */
	mutable TArray<bool> WheelShadowSides;

	/** Seconds since the last turn of a medallion, for the turn on the wheel */
	float WheelFlipAge = 10.0f;

	TSet<uint8> KnownPairs;

	/** Pairs whose Gestalt she has awakened */
	TSet<uint8> AwakePairs;

	/** Fills the wheel up to the unlocked places */
	void EnsureWheel() const;

	/** Keimpelz in the pelt */
	float Keimpelz = 0.0f;

	/** Towers standing, oldest first */
	TArray<TWeakObjectPtr<class AVaelPlantTower>> Towers;

	/** Knot of the crossed hands, how long it still shows, and the way it faced */
	UPROPERTY(Transient)
	TObjectPtr<class UVaelSymbiosisKnotComponent> CrossKnot;

	float CrossShowLeft = 0.0f;
	FVector CrossAim = FVector::ForwardVector;

	/** The Wurzelrohr of two shooting plants crossed (Boris 2026-11-19), whether this cross grows it, and how far her hands are
	 *  drawn together for it (the pose of the arms) */
	UPROPERTY(Transient)
	TObjectPtr<class UVaelCrossBarrelComponent> CrossBarrel;

	bool bBarrelCross = false;
	float CrossPose = 0.0f;

	/** Hides the fingers of both hands in the barrel, or shows them again */
	void MergeHandsIntoBarrel(bool bMerged);

public:

	/** How far her hands are drawn together before her chest for the Wurzelrohr (0 to 1) */
	float GetCrossPose() const { return CrossPose; }

private:

	/** Her feet on the ground, where the roots start */
	FVector GetFeet() const;

	/** Raises, grows and lowers the glass dome while a shield hand is held; it costs Saft per second */
	void TickShield(float DeltaTime);

	/** Shadow forms drink Nid: her hands firing in shadow form pay their plant's price per second (Lore-Bibel "Die drei Wege") */
	void TickNid(float DeltaTime);

	/** Raises her corruption by Points (scaled by NidPriceScale) and a share of it in the region around her */
	void PayNid(float Points);

	/** The glass dome of her raised Glimmklee hand */
	TWeakObjectPtr<class AVaelGlimmDome> ShieldDome;

	/** Two Rußrose arms crossed: the roses wander forward, grow into one and shoot the green heart */
	void ShootRoseHeart(UVaelPlantArmComponent* Left, UVaelPlantArmComponent* Right);

	/** Keeps the knot of the crossed hands between them while it shows */
	void UpdateCrossKnot(float DeltaTime);

	/** Rising, rooting and wet wings, once per frame */
	void TickFlight(float DeltaTime);

	/** Grows or pulls back the roots of the feet */
	void UpdateFootRoots();

	/** Roots of her feet while she stands rooted, made when first needed */
	UPROPERTY(Transient)
	TObjectPtr<class UVaelFootRootsComponent> FootRoots;

	bool bRiseWanted = false;
	float Rise = 0.0f;

	/** Seconds she has stood firing on the spot, growth of the roots, seconds of letting go left (negative while not letting go) */
	float StillFiringTime = 0.0f;
	float RootGrowth = 0.0f;
	float UprootTimeLeft = -1.0f;

	/** Rooted: the yaw her feet took root with, whether it is held, and the turn of her upper body towards the aim */
	float RootYaw = 0.0f;
	bool bRootYawHeld = false;
	float RootTwist = 0.0f;

	/** Keeps her lower body on the yaw of the roots and turns the upper body towards the aim, or lets go after uprooting */
	void HoldRootYaw(float DeltaTime);

	/** She wants to stand rooted (Square), and seconds she is still slowed after tearing the roots out */
	bool bRootWanted = false;
	float TornTimeLeft = 0.0f;

	/** Rooted in rain or by water: shots the bars have gathered towards the next whole one, and when the next drops show */
	float WetShots = 0.0f;
	float WetPuffCountdown = 0.0f;

	/** Rooted in rain or by water the earth feeds her: faster Keimpelz, bars filling by themselves */
	void TickWetRoots(float DeltaTime);

	/** The Kreuzschuss being charged: since when, whether the button is still held */
	bool bCrossCharging = false;
	bool bCrossHeld = false;
	float CrossChargeAge = 0.0f;

	/** Charging the crossed hands, every frame while it runs */
	void TickCross(float DeltaTime);

	float WingWetness = 0.0f;

	/** Character the component belongs to */
	AVaelCharacter* GetCharacter() const;

	/** True if the ability is ready, the player can act and has the Saft; takes the Saft and starts the cooldown */
	bool Use(EVaelHUDAbility Ability, float Cost);

	/** Where an aim lands on the ground, no farther than the range */
	FVector GroundTarget(const FVector& AimLocation, float Range) const;

	/** Own plants grow in the shadow form on the way of shadow */
	bool GrowsShadowForms() const;

	/** Makes plants within the radius act; with bGiant they also grow into their giant form. Returns how many act. */
	int32 CallPlants(float Radius, float Duration, bool bGiant, bool bPaySaft, bool bRootWave = false);

	int32 BeltSelection = 0;

	/** World time from which each ability can be used again */
	TMap<EVaelHUDAbility, float> ReadyTimes;

	/** Plants grown, oldest first */
	TArray<TWeakObjectPtr<AVaelPlant>> Plants;
};
