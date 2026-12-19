// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VaelFireLimb.generated.h"

class AVaelCharacter;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USkeletalMeshComponent;
class USplineMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UVaelCloudCardsComponent;

/** The two arts of the fire limb in the Adernbaum */
UENUM()
enum class EVaelFireArt : uint8
{
	/** Attack: both arms become dragon heads of root wood that breathe fire */
	Flames,
	/** Defence: the Glutrinde, a sealed armour of glowing bark that breaks off piece by piece */
	Bark
};

/** The button an art lies on; it takes the place of what the button does otherwise */
UENUM()
enum class EVaelArtKey : uint8
{
	None,
	Cross,
	Square,
	Triangle
};

/**
 *  The fire limb of the Adernbaum (Boris 2026-12-13): opens once enough fire plants have bloomed in the garden.
 *
 *  Flammenwerfer: held, two dragon heads of root wood grow over her hands and breathe one long flame each.
 *    + Weissglut (hotter the longer), + Brandspur (the ground burns on); masters by her way: Drachenodem (golden, warms allies),
 *    Schwarzbrand (black, eats her own life), Zwei Flammen (the arms take turns and grow stronger).
 *  Glutrinde: bark grows over the whole body, the face too, until only two glowing slits are left for the eyes. It takes the
 *    blows and burns who strikes; with its strength whole patches break off (SK_Glutrinde_*, Tools/Glutrinde/glutrinde_bauen.py).
 *    + Hitze trinken (enemy fire becomes Saft), + Aufplatzen (breaking throws sparks); masters: Aus der Asche (she rises once),
 *    Brandopfer (swallowed blows explode at the end), Glutwechsel (swallowed fire goes back black).
 */
UCLASS()
class UVaelFireLimbComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVaelFireLimbComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// --- The tree

	/** Fire plants that have bloomed, and which steps of the limb are open with them */
	int32 GetBloomedPlants() const;
	/** True if one of the two arts is taken in the Adernbaum (Flammenwerfer F_A3, Glutrinde F_S3) */
	bool IsOpen() const;
	bool IsArtOpen(EVaelFireArt Art) const;

	/** A knot of the fire limb is taken in her Adernbaum (F_A7 Weissglut, F_A9 Brandspur, F_A11 and F_S11 masters …) */
	bool HasKnot(const TCHAR* Id) const;

	/** Opens everything for a look (cheat VaelFeuerast) */
	void SetForced(bool bInForced) { bForced = bInForced; }

	/** The button an art lies on; the buttons are kept by the Adernbaum (its knots F_A3, F_S3) */
	EVaelArtKey GetArtKey(EVaelFireArt Art) const;

	/** Lays an art on a button; the other art leaves it */
	void SetArtKey(EVaelFireArt Art, EVaelArtKey Key);

	/** The art on a button she can use now; unset if the button keeps its own work */
	TOptional<EVaelFireArt> GetArtOn(EVaelArtKey Key) const;

	/** A button goes down or up. True if an art lies on it, then nothing else may happen */
	bool PressKey(EVaelArtKey Key);
	bool ReleaseKey(EVaelArtKey Key);

	// --- The plants of the limb: each takes one of two improvements once it has bloomed

	bool IsPlantOpen(FName Plant) const;

	/** 0 while none is taken, 1 or 2 */
	int32 GetChoice(FName Plant) const;

	/** Takes an improvement, or lets it go if it is the one she has */
	void SetChoice(FName Plant, int32 Choice);

	const TMap<FName, uint8>& GetChoices() const { return Choices; }
	void SetChoices(const TMap<FName, uint8>& InChoices) { Choices = InChoices; }

	static FText GetChoiceText(FName Plant, int32 Option);

	/** The improvement the Floromant (or the gardener of a tower) has for a plant, 0 for none or anyone else */
	static int32 ChoiceOf(const AActor* Gardener, FName Plant);
	static int32 ChoiceOf(const AActor* Gardener, const class UVaelPlantArmData* Plant);

	/** Glutdistel "feuert immer schneller": what its interval is multiplied with now */
	float GetThistleInterval() const;

	/** Glutdistel "Samen haften": a seed sticks to the enemy and waits for the others */
	static void StickSeed(AActor* Gardener, AActor* Target, float Damage);

	/** Glimmklee "geschlucktes Feuer wird zum Strahl": fire the dome has swallowed */
	void SwallowInDome(float Damage, const FVector& Centre);

	/** Harzkolben "Feuer laeuft am Pech entlang": fire lit the pitch on this one */
	static void NotifyPitchLit(AActor* Target);

	// --- Flammenwerfer

	bool StartFlames();
	void StopFlames();
	bool IsBreathing() const { return bBreathing; }

	/** How far the arms are raised for the flames, 0 to 1 */
	float GetStance() const { return FMath::Min(HeadGrow * 2.2f, 1.0f); }

	// --- Glutrinde

	bool GrowBark();
	bool HasBark() const { return Strength > 0.0f; }
	float GetBarkFraction() const;
	float GetBarkCooldown() const;

	/** The bark takes a blow first; returns what is left of the damage */
	float Absorb(float Damage, AActor* From, bool bFire);

	/** Aus der Asche: true if she rises again instead of going down */
	bool RiseFromAshes();

	/** Takes everything off at once, like on a change of class */
	void Clear();

protected:

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	AVaelCharacter* GetCharacter() const;

	/** Enough Saft and no safe zone; tells her what is missing */
	bool CanUse(float Cost) const;
	void AddSaft(float Amount) const;

	bool bForced = false;
	TMap<FName, uint8> Choices;

	void UpdatePlants(float DeltaTime);

	/** Enemies with seeds stuck to them: their glowing heads, the damage in them and the time until they burst */
	struct FStuckSeeds
	{
		TWeakObjectPtr<AActor> Target;
		TArray<TWeakObjectPtr<UStaticMeshComponent>> Heads;
		float Damage = 0.0f;
		float Left = 0.0f;
	};
	TArray<FStuckSeeds> StuckSeeds;
	void BurstSeeds(const FStuckSeeds& Seeds);

	/** Fire on its way along the pitch to the next one */
	struct FPitchFire
	{
		FVector From = FVector::ZeroVector;
		TWeakObjectPtr<AActor> Target;
		float Left = 0.0f;
	};
	TArray<FPitchFire> PitchFires;

	float ThistleHeat = 0.0f;
	float DomeFire = 0.0f;
	FVector DomeCentre = FVector::ZeroVector;

	// --- Flammenwerfer

	/** Makes the heads, the strands of her arms and the cards of fire */
	void BuildHeads();
	void UpdateHeads(float DeltaTime);
	void UpdateFire(float DeltaTime);
	void Burn(float DeltaTime);

	struct FFireCard
	{
		FVector Place = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		float Age = -1.0f;
		float Life = 0.6f;
	};

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Skulls[2];

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Jaws[2];

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Eyes[4];

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> Strands;

	/** The knot of roots over her heart, and the nozzle of splinters in each throat (three each) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> HeartRoots;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> Nozzles;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> HeartGlow;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Jets[2];

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> JetLooks[2];

	/** How far each jet is out, 0 to 1 */
	float JetGrow[2] = { 0.0f, 0.0f };

	UPROPERTY(Transient)
	TObjectPtr<UVaelCloudCardsComponent> FireCards[2];

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FireLooks[2];

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> FireLight;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> HeadMaterial;

	TArray<FFireCard> Flames[2];
	FVector Mouths[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FVector Ways[2] = { FVector::ForwardVector, FVector::ForwardVector };
	float Reach[2] = { 0.0f, 0.0f };
	float CardDebt[2] = { 0.0f, 0.0f };

	bool bBreathing = false;
	bool bArmsMerged = false;
	float HeadGrow = 0.0f;
	float JawOpen = 0.0f;

	/** Seconds of this breath, for the white heat and the turns of the two flames */
	float BreathTime = 0.0f;
	float BurnTimer = 0.0f;
	float TrailTimer = 0.0f;

	/** Which of the arms breathes now: both, or in turn with the master of the twilight */
	bool IsArmLit(int32 Arm) const;

	// --- Glutrinde

	void UpdateBark(float DeltaTime);
	void BreakPatch(int32 Index);
	void EndBark(bool bBroken);
	void Nova(float Damage, float Radius, const FLinearColor& Color) const;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Bark;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> BarkPlates;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BarkEmbers;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> BarkGlow;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> BarkPieces;

	float Strength = 0.0f;
	float BarkGrow = 0.0f;
	float HitGlow = 0.0f;
	int32 BrokenPatches = 0;

	/** The embers below a broken patch die away a little later */
	float EmberHold = 1.0f;
	float BarkReadyTime = 0.0f;
	float SwallowedBlows = 0.0f;
	float SwallowedFire = 0.0f;
	float AshReadyTime = 0.0f;
	bool bHeadHidden = false;
};
