// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Combat/VaelCharacterBase.h"
#include "Combat/VaelCombatStatics.h"
#include "Floromant/VaelFlightPose.h"
#include "Floromant/VaelFloromantSettings.h"
#include "Magic/VaelElementTypes.h"
#include "VaelCharacter.generated.h"

class UAnimInstance;
class UAnimMontage;
class UNiagaraComponent;
class UPointLightComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UVaelElementComponent;
class UVaelElementOrbitComponent;
class UVaelFairyWingsComponent;
class UVaelFloatingGrimoireComponent;
class UVaelFloromantComponent;
class UVaelEngineerComponent;
class UVaelInventory;
class UVaelMaterialBag;
class UVaelPositionGuard;
class UDecalComponent;

/**
 *  A directly controlled player character seen from the shared isometric camera.
 *  Turns towards the aim direction of its controller, can dodge roll and combines elements into formulas.
 */
UCLASS()
class AVaelCharacter : public AVaelCharacterBase
{
	GENERATED_BODY()

private:

	/** Placeholder disc at the character's feet showing the player color */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> PlayerMarker;

	/** Head of the base look: its own mesh that follows the bones of the body */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkeletalMeshComponent> HeadMesh;

	/** Hands of the base look with real fingers (the mannequin's, vael_mensch_haende.py), following the bones of the body */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkeletalMeshComponent> HandMesh;

	/** Element queue and formula casting */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UVaelElementComponent> ElementComponent;

	/** Equipment and backpack of this player */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UVaelInventory> Inventory;

	/** Ores, plants and parts of creatures of this player */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UVaelMaterialBag> MaterialBag;

	/** Remembers the last safe spot, logs unexplained jumps and catches falls through the floor */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UVaelPositionGuard> PositionGuard;

	/** The queued elements, circling above the head */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UVaelElementOrbitComponent> ElementOrbit;

	/** The grimoire that floats before a mage in fights and when the menu opens */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UVaelFloatingGrimoireComponent> FloatingGrimoire;

	/** Seeds and plants while the player plays a Floromant */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UVaelFloromantComponent> Floromant;

	/** What the player builds and fires as engineer; rests while he plays another class */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UVaelEngineerComponent> Engineer;

	/** The craving of a worn shadow set (Todsünden, 25.11.); idle while none is worn */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<class UVaelCravingComponent> Craving;

	/** Moth wings of the Floromant, hidden while the player plays a mage */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UVaelFairyWingsComponent> Wings;

	/** Light at the casting hand in the color of the newest queued element */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPointLightComponent> HandLight;

protected:

	/** Height of the circle of element orbs above the centre of the character */
	UPROPERTY(EditAnywhere, Category="Appearance")
	float QueueOrbHeight = 135.0f;

	/** Brightness of the light at the hand for one queued element, in candela; more elements and elements from the environment shine stronger */
	UPROPERTY(EditAnywhere, Category="Appearance", meta = (ClampMin = 0))
	float HandLightIntensity = 12.0f;


	/** Debug help: shows health and mana as text above the character */
	UPROPERTY(EditAnywhere, Category="Appearance")
	bool bShowStatusText = false;

	/** Speed during a dodge roll */
	UPROPERTY(EditAnywhere, Category="Dodge", meta = (ClampMin = 0))
	float DodgeSpeed = 1400.0f;

	/** Length of a dodge roll in seconds */
	UPROPERTY(EditAnywhere, Category="Dodge", meta = (ClampMin = 0))
	float DodgeDuration = 0.4f;

	/** Time from the start of a dodge roll until the next one is allowed, in seconds */
	UPROPERTY(EditAnywhere, Category="Dodge", meta = (ClampMin = 0))
	float DodgeCooldown = 0.9f;

	/** Placeholder for the roll animation while no dodge montage exists: height scale of the mesh while dodging */
	UPROPERTY(EditAnywhere, Category="Dodge", meta = (ClampMin = 0.1, ClampMax = 1))
	float DodgeMeshSquash = 0.6f;

	/** Montage of the dodge roll, stretched to the length of the roll. Used once the asset exists; until then the mesh is squashed. */
	UPROPERTY(EditAnywhere, Category="Dodge")
	TSoftObjectPtr<UAnimMontage> DodgeMontage = TSoftObjectPtr<UAnimMontage>(FSoftObjectPath(TEXT("/Game/Vael/Characters/Mage/AM_Mage_Ausweichen.AM_Mage_Ausweichen")));

	/** The roll plays this much longer than the body moves: the landing settles after the dodge has carried it (Boris 2026-11-13: too sharp) */
	UPROPERTY(EditAnywhere, Category="Dodge", meta = (ClampMin = 1, ClampMax = 2.5))
	float DodgeLookStretch = 1.45f;

	/** Montage of spell dashes like the Boee, stretched to their length. Without it the dodge montage is used. */
	UPROPERTY(EditAnywhere, Category="Dodge")
	TSoftObjectPtr<UAnimMontage> SpellDashMontage = TSoftObjectPtr<UAnimMontage>(FSoftObjectPath(TEXT("/Game/Vael/Characters/Mage/AM_Mage_SpellDash.AM_Mage_SpellDash")));

	/** Animation blueprint of the mage, based on UVaelAnimInstance. Used once the asset exists; until then the template animations play. */
	UPROPERTY(EditAnywhere, Category="Appearance")
	TSoftClassPtr<UAnimInstance> MageAnimClass = TSoftClassPtr<UAnimInstance>(FSoftObjectPath(TEXT("/Game/Vael/Characters/Mage/ABP_Mage.ABP_Mage_C")));

	/** The assembled MetaHuman of the mage (vael_metahuman_build.py) */
	UPROPERTY(EditAnywhere, Category="Appearance")
	TSoftClassPtr<AActor> MetaHumanClass = TSoftClassPtr<AActor>(FSoftObjectPath(TEXT("/Game/Vael/Characters/Menschen/MH_Magier_Build/MH_Magier/BP_MH_Magier.BP_MH_Magier_C")));

	/** The MetaHumans of the other classes (Boris 2026-11-08): the engineer, stocky, and the Floromantin, slender; used once
	 *  built (Tools/Kreaturenfabrik/unreal/vael_metahuman_klassen.py), the base look until then */
	UPROPERTY(EditAnywhere, Category="Appearance")
	TSoftClassPtr<AActor> EngineerMetaHumanClass = TSoftClassPtr<AActor>(FSoftObjectPath(TEXT("/Game/Vael/Characters/Menschen/MH_Ingenieur_Build/MH_Ingenieur/BP_MH_Ingenieur.BP_MH_Ingenieur_C")));

	/** Empty for now (2026-11-08): a female face needs a female preset of the MetaHuman Creator as its start, which can't be made
	 *  by script; copied from the mage the Floromantin stays male. She keeps her own model until Boris makes the start in the Creator */
	UPROPERTY(EditAnywhere, Category="Appearance")
	TSoftClassPtr<AActor> FloromantMetaHumanClass;

	/** The MetaHuman of the class and body played now, null if there is none (yet) */
	TSoftClassPtr<AActor> GetClassMetaHuman() const;

	float FigureHeight = 0.0f;
	float FigureBuild = 0.0f;
	FVector OriginalMeshScale = FVector::OneVector;
	bool bOriginalMeshScaleSet = false;
	FVector GetFigureScale() const;

	/** Shows the MetaHuman of the class by default (VaelGestalt switches by hand); off with -VaelNoMetaHuman */
	bool bMetaHumanByDefault = true;

	/** What the MetaHuman wears, on its skeleton: the starting robe (vael_kleidung_anpassen.py) and the boots (vael_stiefel_bauen.py) */
	UPROPERTY(EditAnywhere, Category="Appearance")
	TArray<TSoftObjectPtr<USkeletalMesh>> MetaHumanClothes = {
		TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Characters/Menschen/MH_Kleidung/SK_MagierMann_Robe_MH.SK_MagierMann_Robe_MH"))),
		TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Characters/Menschen/MH_Kleidung/SK_MagierMann_Stiefel_MH.SK_MagierMann_Stiefel_MH")))
	};

	/** The MetaHuman's body without what its clothes cover, so no skin pokes through (vael_koerper_verdecken.py) */
	UPROPERTY(EditAnywhere, Category="Appearance")
	TSoftObjectPtr<USkeletalMesh> MetaHumanBodyUnderRobe = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Characters/Menschen/MH_Kleidung/SK_MH_Magier_Koerper_Robe_Stiefel.SK_MH_Magier_Koerper_Robe_Stiefel")));

	/** Body of the two base looks of the mage in the starting robe (creature factory, humans), male and female. Empty or missing: the template mannequin stays. */
	UPROPERTY(EditAnywhere, Category="Appearance")
	TSoftObjectPtr<USkeletalMesh> BodyMeshes[2] = {
		TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Characters/Menschen/MagierMann/SK_MagierMann_Koerper.SK_MagierMann_Koerper"))),
		TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Characters/Menschen/MagierFrau/SK_MagierFrau_Koerper.SK_MagierFrau_Koerper"))) };

	/** Head of each base look: its own part on the same skeleton, so faces can be swapped later */
	UPROPERTY(EditAnywhere, Category="Appearance")
	TSoftObjectPtr<USkeletalMesh> HeadMeshes[2] = {
		TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Characters/Menschen/MagierMann/SK_MagierMann_Kopf.SK_MagierMann_Kopf"))),
		TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Characters/Menschen/MagierFrau/SK_MagierFrau_Kopf.SK_MagierFrau_Kopf"))) };

	/** Hands of each base look, a part of its own; missing: the body keeps whatever hands it has */
	UPROPERTY(EditAnywhere, Category="Appearance")
	TSoftObjectPtr<USkeletalMesh> HandMeshes[2] = {
		TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Characters/Menschen/MagierMann/SK_MagierMann_Haende.SK_MagierMann_Haende"))),
		TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Characters/Menschen/MagierFrau/SK_MagierFrau_Haende.SK_MagierFrau_Haende"))) };

	/** Seconds nothing can hurt the player after a hit */
	UPROPERTY(EditAnywhere, Category="Combat", meta = (ClampMin = 0))
	float HitInvulnerability = 0.35f;

	/** A teammate this close helps a downed player up, in cm */
	UPROPERTY(EditAnywhere, Category="Combat", meta = (ClampMin = 0))
	float ReviveDistance = 224.0f;

	/** Seconds a teammate has to stay close to help a downed player up */
	UPROPERTY(EditAnywhere, Category="Combat", meta = (ClampMin = 0))
	float ReviveDuration = 2.4f;

	/** Health after being helped up */
	UPROPERTY(EditAnywhere, Category="Combat", meta = (ClampMin = 1))
	float ReviveHealth = 45.0f;

	/** Seconds nothing can hurt the player after being helped up */
	UPROPERTY(EditAnywhere, Category="Combat", meta = (ClampMin = 0))
	float ReviveInvulnerability = 1.5f;

	/** Vector parameter that tints the character materials in the player color */
	UPROPERTY(EditAnywhere, Category="Appearance")
	FName BodyTintParameter = TEXT("Paint Tint");

	/** Vector parameter that colors the marker disc */
	UPROPERTY(EditAnywhere, Category="Appearance")
	FName MarkerColorParameter = TEXT("Color");

public:

	/** The body of the MetaHuman shown (its part "Body"), null while the base look is shown: armour that must sit on the visible
	 *  body hangs on its bones (the Glutpanzer, goal 16.11.) */
	USkeletalMeshComponent* GetMetaHumanBody() const;

	/** Constructor */
	AVaelCharacter();

	/** Initialization */
	virtual void BeginPlay() override;

	/** Update */
	virtual void Tick(float DeltaSeconds) override;

	/** Every teleport tells the position guard, so it is not taken for a fault */
	virtual bool TeleportTo(const FVector& DestLocation, const FRotator& DestRotation, bool bIsATest = false, bool bNoCheck = false) override;

	/** Applies the color of the possessing player */
	virtual void PossessedBy(AController* NewController) override;

	/** Starts a dodge roll in the given world direction, or in the facing direction if it is zero. Returns false while on cooldown. */
	UFUNCTION(BlueprintCallable, Category="Dodge")
	bool StartDodge(const FVector& WorldDirection);

	/** True while a dodge roll is in progress */
	UFUNCTION(BlueprintPure, Category="Dodge")
	bool IsDodging() const { return bIsDodging; }

	/** Keeps the dodge roll going this way and at this speed until the time given (the engineer's Panzerkugel while the dodge
	 *  is held). Only the first DodgeDuration is safe from harm; the next dodge waits until a little after the roll. */
	void HoldDodge(const FVector& WorldDirection, float Speed, float Until);

	/** Ends the dodge roll at once (the Panzerkugel ran into a wall) */
	void StopDodge() { if (bIsDodging) { EndDodge(); } }

	/** Normalized direction of the current dodge roll */
	const FVector& GetDodgeDirection() const { return DodgeDirection; }

	/** Length of a plain dodge roll in seconds */
	float GetDodgeDuration() const { return DodgeDuration; }

	/** Gives the character one of the base looks of its class: 0 the man, 1 the woman. Body and head are separate parts. */
	void SetBaseLook(int32 LookIndex);

	/** Shows the MetaHuman body instead of the base look. The base look stays hidden underneath and keeps animating: the body follows it. */
	void SetMetaHumanShown(bool bShown);

	/** Lets the base look talk: its head moves jaw and lips (morph targets Kiefer, Mund_O, Mund_Breit) in a speaking rhythm until stopped. Heads without these morph targets stay still. */
	void SetTalking(bool bTalk, bool bHoldOpen = false);
	bool IsTalking() const { return bTalking; }

	/** Whether the MetaHuman of the class is shown whenever class or body change (VaelGestalt turns it off and on) */
	void SetMetaHumanByDefault(bool bOn) { bMetaHumanByDefault = bOn; }

	/** The figure of the page "Gestalt": height -1..1 (5 % either way), build -1..1 within the range of the class */
	void ApplyFigure(float InHeight, float InBuild);
	float GetFigureHeight() const { return FigureHeight; }
	float GetFigureBuild() const { return FigureBuild; }

	/** Performance test: more MetaHumans standing around the player and moving with it, the cost of a co-op group */
	void SpawnMetaHumanCopies(int32 Count);

	/** Turns the character into a mage or a Floromant, man or woman: body, wings, Saft or mana and what the buttons do */
	void SetHero(EVaelHeroClass InClass, bool bFemale);

	/** Level of the player and the share of the way to the next one (placeholder progression: experience from defeated creatures) */
	int32 GetLevel() const { return Level; }
	float GetExperienceFraction() const;

	/** Gives experience; enough of it raises the level */
	void AddExperience(float Amount);

	/** The way the player has sworn to, none before the oath */
	EVaelPath GetPath() const { return Path; }
	void SetPath(EVaelPath InPath) { Path = InPath; }

	/** Share of the dodge cooldown still to wait, 0 when a roll is possible */
	float GetDodgeCooldownFraction() const;

	/** Class the player plays */
	EVaelHeroClass GetHeroClass() const { return HeroClass; }
	bool IsFloromant() const { return HeroClass == EVaelHeroClass::Floromant; }
	bool IsEngineer() const { return HeroClass == EVaelHeroClass::Engineer; }

	/** The base look it wears, -1 while it still shows the template mannequin */
	int32 GetBaseLook() const { return BaseLook; }

	/** Weighs the player down, like a creature clinging to the back: walks at the share of the speed for the seconds. Call again to keep it up. */
	void SetBurden(float SpeedMultiplier, float Duration);

	/** Cold from snow and blizzard, 0 to 100 (Sturmzinnen, Boris 2026-11-13): slows from the middle on, hurts when full */
	float GetCold() const { return Cold; }

	/** Sets the cold, for tests */
	void SetCold(float InCold) { Cold = FMath::Clamp(InCold, 0.0f, 100.0f); }

	/**
	 *  Rushes on the wind like a dodge roll, just faster and regardless of the dodge cooldown.
	 *  When the dash ends the burst hits everyone around within the radius. Returns false while down.
	 */
	bool StartSpellDash(const FVector& WorldDirection, float Speed, float Duration, const FVaelSpellHit& InDashBurst, float BurstRadius);

	/** Number of the player for messages, starting at 1 */
	int32 GetPlayerNumber() const;

	/** Share of the help a downed player has received, 1 means back on their feet */
	float GetReviveFraction() const { return ReviveDuration > 0.0f ? FMath::Clamp(ReviveProgress / ReviveDuration, 0.0f, 1.0f) : 0.0f; }

	/** True while the player is down and waits for help */
	UFUNCTION(BlueprintPure, Category="Combat")
	bool IsDowned() const { return bDowned; }

	/** Drinks a healing potion from the bag if health is not full and the last one has worn off. Returns true if one was drunk. */
	bool DrinkPotion();

	/** Healing potions in the bag */
	int32 GetPotionCount() const;

	/** Gets a downed player back on their feet with the given health and some seconds of invulnerability */
	UFUNCTION(BlueprintCallable, Category="Combat")
	void Revive(float Health, float InvulnerableSeconds);

	/** Helps a fallen player up by the seconds, like a teammate standing next to them (the heartbeat of a Rosenherz) */
	void AddReviveProgress(float Seconds);

	/** A heart shield of the Rußrose: swallows this much damage within the seconds (Glashaus) */
	void AddHeartShield(float Amount, float Seconds);

	/** What the heart shield still swallows, 0 once it is used up or over */
	float GetHeartShieldLeft() const;

	/** Takes damage off the heart shield first; returns what is left for the health */
	float AbsorbIncoming(float Damage, AActor* From = nullptr, bool bFire = false);

	/** Nothing can hurt the player for the given seconds */
	UFUNCTION(BlueprintCallable, Category="Combat")
	void SetInvulnerableFor(float Seconds);

	/** Raises or lowers the spyglass: while raised the player stands still, watches what is inside the focus circle and goes unnoticed by creatures */
	void SetObserving(bool bInObserving);

	/** True while the spyglass is raised */
	bool IsObserving() const { return bObserving; }

	/** Middle of the circle the spyglass is aimed at, on the ground */
	FVector GetFocusLocation() const { return FocusLocation; }

	//~Begin AVaelCharacterBase
	virtual bool IsInvulnerable() const override;
	virtual bool IsDefeated() const override { return bDowned; }
	virtual float GetIncomingDamageMultiplier(const FGameplayTagContainer& DamageTags) const override;
	virtual bool IsAboveGround() const override;
	virtual void ApplyKnockback(const FVector& Direction, float Speed) override;
	virtual void ApplyPull(const FVector& Location, float Speed, float DeltaSeconds) override;
	//~End AVaelCharacterBase

	/** Tints the character and its marker */
	UFUNCTION(BlueprintCallable, Category="Appearance")
	void SetPlayerColor(const FLinearColor& Color);

	/** Returns the marker component **/
	UStaticMeshComponent* GetPlayerMarker() const { return PlayerMarker.Get(); }

	/** Returns the seeds and plants of the Floromant **/
	UVaelFloromantComponent* GetFloromant() const { return Floromant.Get(); }
	UVaelEngineerComponent* GetEngineer() const { return Engineer.Get(); }
	class UVaelCravingComponent* GetCraving() const { return Craving.Get(); }

	/** Returns how the body of a flying Floromant hangs in the air; weight 0 for a mage */
	const FVaelFlightPose& GetFlightPose() const { return FlightPose; }

	/** Starts a cast gesture posed in code (VaelAnimInstance) */
	void PlayCastGesture(EVaelCastGesture Gesture);

	/** The cast gesture playing and the seconds since it began; none once it is over */
	EVaelCastGesture GetCastGesture(float& OutSeconds) const;

	/** Where a spell leaves the hand during a gesture: just before the tips of index and middle finger. False without those bones. */
	bool GetGestureFingertips(FVector& OutLocation) const;

	/** Middle of the open right palm, where a beam from the palm leaves. False without those bones. */
	bool GetGesturePalm(FVector& OutLocation) const;

	/** Spent after a beam or a big wave: for the seconds nothing can be moved, dodged, chosen or cast, the body hangs forward; after fire the hand steams */
	void BeginCastExhaustion(float Seconds, bool bSteam = true);

	/** The water (or grit) clinging to the hands during a gesture flies off with the throw or the blow, this way (zero: bursts up) */
	void FlingHandWater(const FVector& Direction);

	/** A weather spell is called: threads of light rise from mouth and hands to this place in the sky until the release */
	void CallToSky(const FVector& SkyPoint, const FLinearColor& Color);

	/** A skating stride of the Böe pushes off: a puff of wind blows from that foot outwards and back */
	void PushOffWithWind();

	/** Leg that pushes off in the current skating stride: 0 left, 1 right; it changes with every stride */
	int32 GetSkateSide() const { return SkateSide; }

	/** True during that pause */
	bool IsExhausted() const { return ExhaustionEndTime > 0.0f; }

	/** How far the pause has come, 0 to 1; 0 without one */
	float GetCastExhaustion() const;

	/** True while the mage stands in a gesture that needs both arms before the body */
	bool IsCastStance() const;

	/** Where breath leaves the face (the mouth of the base looks, from the head bone); the top of the capsule without a head bone */
	FVector GetMouthLocation() const;

	/** Returns the element queue **/
	UVaelElementComponent* GetElementComponent() const { return ElementComponent.Get(); }

	/** Returns the floating grimoire **/
	UVaelFloatingGrimoireComponent* GetFloatingGrimoire() const { return FloatingGrimoire.Get(); }

	/** Returns the material bag **/
	UVaelMaterialBag* GetMaterialBag() const { return MaterialBag.Get(); }

	/** Returns the equipment and backpack **/
	UVaelInventory* GetInventory() const { return Inventory.Get(); }

protected:

	/** Brings the player down at zero health and starts the short invulnerability after a hit */
	virtual void OnHealthChanged(float OldValue, float NewValue) override;

private:

	int32 BaseLook = -1;

	/** The base look is a trial body from the creature factory (-VaelLook): with the MetaHuman shown, only its face is worn on that body */
	bool bTrialBody = false;

	bool bTalking = false;
	float TalkTime = 0.0f;
	bool bTalkHoldOpen = false;
	void UpdateTalking(float DeltaSeconds);

	/** Lets the body of an assembled MetaHuman follow the mesh of this character */
	void FollowMesh(AActor* Human);

	/** The MetaHuman while it is shown, attached to the mesh */
	UPROPERTY(Transient)
	TObjectPtr<AActor> MetaHuman;

	/** Class the player plays, and whether it was set yet */
	EVaelHeroClass HeroClass = EVaelHeroClass::Mage;
	bool bHeroSet = false;

	/** Level, experience gathered towards the next one and the sworn way */
	int32 Level = 1;
	float Experience = 0.0f;
	EVaelPath Path = EVaelPath::None;

	/** Experience the next level needs */
	float GetExperienceForNextLevel() const { return 100.0f + 60.0f * (Level - 1); }

	/** Mana regained per second as a mage; the Floromant has its own Saft */
	float MageManaRegen = 0.0f;

	/** Colour of the player, applied again when the body changes */
	FLinearColor PlayerColor = FLinearColor::White;
	bool bHasPlayerColor = false;

	/** Gives the character what the save game holds for its player slot, once */
	void RestoreFromSave();

	bool bRestoredFromSave = false;

	/** Lets the element orbs show the queued elements */
	void RefreshQueueOrbs();

	/** Shows the new queue and plays the hand gesture for a chosen element */
	void OnElementQueueChanged();

	/** Lets the hand glow in the color of the newest queued element, or switches the glow off for an empty queue */
	void RefreshHandEffect();

	/** Lets the light at the hand flicker */
	void FlickerHandLight();

	/** Brightness of the light at the hand before its flicker, 0 while no element is queued */
	float CurrentHandLightIntensity = 0.0f;

	/** Glow at the hand while elements are queued, null while the effect doesn't exist */
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> HandEffect;

	/** Number of elements in the queue at the last change */
	int32 NumQueuedElements = 0;

	/** Hand gesture for a chosen element, null while the asset doesn't exist */
	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> LoadedElementSelectMontage;

	/** Puts the player down until a teammate helps them up */
	void GoDown();

	/** Advances the help of a teammate standing close to a downed player */
	void TickRevive(float DeltaSeconds);

	/** True while the player is down */
	bool bDowned = false;

	/** World time from which the next potion can be drunk */
	float NextPotionTime = 0.0f;

	/** Health the regeneration after a potion gives back per second, and the world time it lasts until */
	float PotionRegenPerSecond = 0.0f;
	float PotionRegenEndTime = 0.0f;
	FTimerHandle PotionRegenTimer;

	/** Gives back a second's worth of the potion's regeneration */
	void TickPotionRegen();

	/** Seconds a teammate has helped so far */
	float ReviveProgress = 0.0f;

	/** World time until which nothing can hurt the player */
	float InvulnerableEndTime = 0.0f;

	/** Ends the dodge roll and returns to normal movement */
	void EndDodge();

	/** Turns the body into the roll direction and plays the montage stretched over the roll, or squashes the mesh without one */
	void BeginRollLook(UAnimMontage* Montage, float Duration);

	/** Montages loaded at the start, null while their assets don't exist */
	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> LoadedDodgeMontage;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> LoadedSpellDashMontage;

	/** Montage playing for the current roll or dash */
	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> ActiveRollMontage;

	/** Mesh scale outside of a dodge roll */
	FVector DefaultMeshScale = FVector::OneVector;

	/** Place of the mesh on the ground; the Floromant hovers above it */
	FVector DefaultMeshLocation = FVector::ZeroVector;

	/** Lets a Floromant hover with a gentle bob and fly with lean, dangling legs and a shadow; a mage stands on the ground */
	void UpdateHover(float DeltaSeconds);

	/** Places the soft shadow under a flying Floromant, made the first time it is needed */
	void UpdateFlightShadow(float Height, float Landed);

	/** Soft shadow under a flying Floromant */
	UPROPERTY(Transient)
	TObjectPtr<UDecalComponent> FlightShadow;

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> FlightShadowMaterial;

	/** Damage the heart shield still swallows, and until when */
	float HeartShieldLeft = 0.0f;
	float HeartShieldEndTime = 0.0f;

	/** Fire gathering in the open hand before a beam */
	void UpdatePalmCharge();

	UPROPERTY(Transient)
	TObjectPtr<class UVaelFireComponent> PalmCharge;

	/** Water winding round the hands and dripping off them during a wave gesture */
	UPROPERTY(Transient)
	TObjectPtr<class UVaelHandWaterComponent> HandWater;

	/** Ends the pause after a beam */
	void EndCastExhaustion();

	/** When the pause after a beam began and ends, 0 outside of it */
	float ExhaustionStartTime = 0.0f;
	float ExhaustionEndTime = 0.0f;
	FTimerHandle ExhaustionTimer;

	/** Leg pushing off in the skating stride of the Böe, 0 left, 1 right */
	int32 SkateSide = 0;

	/** Cast gesture playing, and when it began in game seconds */
	EVaelCastGesture CastGesture = EVaelCastGesture::None;
	float CastGestureStartTime = 0.0f;

	/** Flight state of the Floromant, smoothed over the frames; vectors in the world */
	FVaelFlightPose FlightPose;
	FVector FlightLastVelocity = FVector::ZeroVector;
	FVector FlightAccel = FVector::ZeroVector;
	FVector FlightLean = FVector::ZeroVector;
	FVector FlightLegLag = FVector::ZeroVector;
	FVector FlightLegLagSpeed = FVector::ZeroVector;
	float FlightSpeedShare = 0.0f;

	/** Walking speed while not channeling a spell */
	float DefaultWalkSpeed = 0.0f;

	/** Normalized direction of the current dodge roll */
	FVector DodgeDirection = FVector::ZeroVector;

	/** World time at which the current dodge roll ends */
	float DodgeEndTime = 0.0f;

	/** World time until which the current roll keeps the player safe: a held Panzerkugel rolls on beyond it */
	float DodgeSafeEndTime = 0.0f;

	/** World time from which the next dodge roll is allowed */
	float NextDodgeTime = 0.0f;

	/** True while a dodge roll is in progress */
	bool bIsDodging = false;

	/** Share of the walk speed while something weighs the player down, and the world time it lasts until */
	float BurdenMultiplier = 1.0f;
	float BurdenEndTime = 0.0f;

	/** Cold, its update timer and the last warning shown (0 none, 1 cold, 2 freezing) */
	float Cold = 0.0f;
	float ColdTimer = 0.0f;
	int32 ColdWarning = 0;

	/** Cold rises in snow and blizzard, sinks elsewhere and fast by a fire or in a camp; full cold hurts */
	void TickCold(float DeltaSeconds);

	/** True near a campfire, a burning patch or in the safe zone of a camp */
	bool IsWarmed() const;

	/** Speed of the current roll or dash in cm/s */
	float CurrentDodgeSpeed = 0.0f;

	/** What the end of the current spell dash does, only used while the burst radius is above 0 */
	FVaelSpellHit DashBurst;

	/** Radius of the burst at the end of the current spell dash, 0 for a plain dodge roll */
	float DashBurstRadius = 0.0f;

	/** Where the current spell dash began, for the look of its burst */
	FVector DashStartLocation = FVector::ZeroVector;

	/** Shows the burst at the end of a spell dash: lightning or a ring of wind, the outline as placeholder for everything else */
	void ShowDashBurst();

	/** True while the spyglass is raised, and where it is aimed */
	bool bObserving = false;
	FVector FocusLocation = FVector::ZeroVector;

	/** Moves the focus circle of the spyglass with the aim */
	void UpdateFocus();
};
