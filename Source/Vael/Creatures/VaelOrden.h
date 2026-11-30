// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/VaelNightCreature.h"
#include "VaelOrden.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/** The ranks of the Orden der Narbe, lowest first (Lore-Bibel tab "Leute", decided 2026-11-29) */
UENUM(BlueprintType)
enum class EVaelOrdenRang : uint8
{
	/** Not a fighter: prays, flees when struck */
	Pilger,
	/** Novice without magic: strong, strikes with the Siegelstab and seals (stuns) its prey */
	Wachsmund,
	/** Casts Nid bolts and calls lines of bone spikes */
	Prediger,
	/** Swings the censer: a violet cloud that strengthens the Orden and confuses its foes */
	Rauchtraeger,
	/** Blood magic with her own blood: bloody bolts cost her life; dying, bone spikes break out of her */
	Narbenschwester,
	/** Heavy, no magic: goes for the most corrupted player and seals him */
	Siegelwaechter,
	/** Elite: glides, lays seal circles that drain Nid and mana */
	Beichtvater
};

/** How a weapon sits in the palm: found in Blender (Tools/Nachtwesen/orden_clips.py, waffe_anhaengen) */
USTRUCT(BlueprintType)
struct FVaelOrdenGrip
{
	GENERATED_BODY()

	/** The mesh's turn in actor space (forward X) while the idle clip starts */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Griff")
	FQuat Turn = FQuat::Identity;

	/** The point of the mesh the hand closes round (cm, mesh space) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Griff")
	FVector Point = FVector::ZeroVector;

	/** From the hand's line towards the palm, in hand lengths, actor space */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Griff")
	FVector Palm = FVector::ZeroVector;

	/** Where the fist closes along the hand: 0 wrist, 1 knuckles */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Griff")
	float Along = 0.85f;

	/** Off: the weapon sits at the wrist as before */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Griff")
	bool bSet = false;
};

/**
 *  A member of the Orden der Narbe. The bodies are the Tripo figures of 2026-11-29 (Tools/Nachtwesen, O_<Rang>), rigged
 *  on the mannequin bone names with the Schleimgaenger and living Kobold movements.
 */
UCLASS(BlueprintType)
class UVaelOrdenData : public UVaelNightCreatureData
{
	GENERATED_BODY()

public:
	UVaelOrdenData();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden")
	EVaelOrdenRang Rang = EVaelOrdenRang::Wachsmund;

	/** Nid bolt: damage, speed (cm/s) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Zauber", meta = (ClampMin = 0))
	float BoltDamage = 12.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Zauber", meta = (ClampMin = 100))
	float BoltSpeed = 1300.0f;

	/** Bolts per cast (the sister fans them out) and the share of her own life each cast costs */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Zauber", meta = (ClampMin = 1))
	int32 BoltsPerCast = 1;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Zauber", meta = (ClampMin = 0, ClampMax = 0.5))
	float BloodCost = 0.0f;

	/** Bone spikes (Prediger line, sister's death ring): count, damage, radius (cm), delay before they break out (s) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Knochen", meta = (ClampMin = 0))
	int32 SpikeCount = 6;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Knochen", meta = (ClampMin = 0))
	float SpikeDamage = 16.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Knochen", meta = (ClampMin = 10))
	float SpikeRadius = 70.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Knochen", meta = (ClampMin = 0))
	float SpikeDelay = 0.9f;

	/** Censer cloud: radius (cm), seconds, damage multiplier for the Orden in it, confusion for players (s) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Weihrauch", meta = (ClampMin = 50))
	float CloudRadius = 420.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Weihrauch", meta = (ClampMin = 1))
	float CloudSeconds = 8.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Weihrauch", meta = (ClampMin = 1))
	float CloudDamageBoost = 1.35f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Weihrauch", meta = (ClampMin = 0))
	float CloudConfusion = 1.5f;

	/** Seal circle of the confessor: radius (cm), seconds, mana and corruption-scaled damage drained per second */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Siegelkreis", meta = (ClampMin = 50))
	float SealRadius = 260.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Siegelkreis", meta = (ClampMin = 1))
	float SealSeconds = 7.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Siegelkreis", meta = (ClampMin = 0))
	float SealManaDrain = 12.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Siegelkreis", meta = (ClampMin = 0))
	float SealDamage = 4.0f;

	/** Pilgrim: how long it runs when struck (s) and how fast (cm/s) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Pilger", meta = (ClampMin = 0))
	float FleeSeconds = 5.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Pilger", meta = (ClampMin = 0))
	float FleeSpeed = 260.0f;

	/** Weapon in the right hand, shield in the left, a focus floating beside (static meshes, optional) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Waffe")
	FString WeaponMesh;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Waffe")
	FTransform WeaponOffset;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Waffe")
	FVaelOrdenGrip WeaponGrip;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Waffe")
	FString OffhandMesh;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Waffe")
	FTransform OffhandOffset;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Waffe")
	FVaelOrdenGrip OffhandGrip;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Waffe")
	FString FocusMesh;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Waffe")
	FVector FocusOffset = FVector(25.0f, 65.0f, 35.0f);

	/**
	 *  How the Orden fights together (Boris 2026-11-30). The praying pilgrims strengthen every brother near them, one
	 *  step per pilgrim (less damage taken and more dealt), up to a limit. A pilgrim struck runs to a scar sister or
	 *  the confessor - to be sacrificed. Killed by a player, his broken prayer drives the brothers around into a frenzy.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 0))
	float PrayerRadius = 650.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 0, ClampMax = 0.3))
	float PrayerStep = 0.06f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 0))
	int32 PrayerMaxSteps = 4;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 0))
	float MartyrRadius = 800.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 0))
	float MartyrSeconds = 6.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 1))
	float MartyrBoost = 1.3f;

	/** Scar sister: sacrifices a pilgrim for her blood - heals this share of her life, her next blood cast is doubled */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 0))
	float SacrificeRange = 1500.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 0, ClampMax = 1))
	float SacrificeHeal = 0.3f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 0))
	float SacrificeCooldown = 22.0f;

	/** Confessor: absolution - a pilgrim's life raises a fallen brother; range (cm) and pause between two (s) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 0))
	float AbsolutionRange = 1500.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 0))
	float AbsolutionCooldown = 28.0f;

	/** Wachsmund's brand on a sealed prey: how long the mark lasts (s), longer when the iron glowed in censer smoke */
	/** Preacher: every sermon (a spell landing) brings the attacks of the brothers near this much nearer (s) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 0))
	float SermonHaste = 1.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 0))
	float SermonRadius = 800.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 0))
	float BrandSeconds = 8.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 0))
	float BrandSecondsInSmoke = 14.0f;

	/** Seal warden in formation: how far in front of the ones he guards he stands, and how near the prey must come
	 *  before he steps out to strike (cm) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 0))
	float GuardDistance = 260.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Orden|Gemeinschaft", meta = (ClampMin = 0))
	float GuardStrikeRange = 380.0f;
};

UCLASS(BlueprintType) class UVaelOrdenPilgerData : public UVaelOrdenData { GENERATED_BODY() public: UVaelOrdenPilgerData(); };
UCLASS(BlueprintType) class UVaelOrdenWachsmundData : public UVaelOrdenData { GENERATED_BODY() public: UVaelOrdenWachsmundData(); };
UCLASS(BlueprintType) class UVaelOrdenPredigerData : public UVaelOrdenData { GENERATED_BODY() public: UVaelOrdenPredigerData(); };
UCLASS(BlueprintType) class UVaelOrdenRauchtraegerData : public UVaelOrdenData { GENERATED_BODY() public: UVaelOrdenRauchtraegerData(); };
UCLASS(BlueprintType) class UVaelOrdenNarbenschwesterData : public UVaelOrdenData { GENERATED_BODY() public: UVaelOrdenNarbenschwesterData(); };
UCLASS(BlueprintType) class UVaelOrdenSiegelwaechterData : public UVaelOrdenData { GENERATED_BODY() public: UVaelOrdenSiegelwaechterData(); };
UCLASS(BlueprintType) class UVaelOrdenBeichtvaterData : public UVaelOrdenData { GENERATED_BODY() public: UVaelOrdenBeichtvaterData(); };

/** A seal circle of the Beichtvater: a glowing violet ring on the ground; whoever stands in it loses mana and some life */
UCLASS()
class AVaelSiegelkreis : public AActor
{
	GENERATED_BODY()

public:
	AVaelSiegelkreis();
	virtual void Tick(float DeltaSeconds) override;
	static AVaelSiegelkreis* Place(AActor* Caster, const FVector& GroundLocation, const UVaelOrdenData* Data);

private:
	UPROPERTY(VisibleAnywhere, Category="Siegelkreis")
	TObjectPtr<UStaticMeshComponent> Ring;

	UPROPERTY(VisibleAnywhere, Category="Siegelkreis")
	TObjectPtr<UPointLightComponent> Glow;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Look;

	TWeakObjectPtr<AActor> Caster;
	float Radius = 260.0f;
	float Lifetime = 7.0f;
	float ManaDrain = 12.0f;
	float Damage = 4.0f;
	float Age = 0.0f;
	float NextTick = 0.0f;
};

/** A member of the Orden der Narbe; what it does depends on its rank */
UCLASS()
class AVaelOrdensmann : public AVaelNightCreature
{
	GENERATED_BODY()

public:
	AVaelOrdensmann();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float GetOutgoingDamageMultiplier() const override;
	virtual AActor* FindTarget(float MaxDistance, float* OutDistance = nullptr) const override;
	virtual float GetIncomingDamageMultiplier(const FGameplayTagContainer& DamageTags) const override;

	/** A pilgrim standing and praying (not fleeing, not dead) */
	bool IsPraying() const;

	EVaelOrdenRang GetRang() const;

	/** The data of a rank (class defaults) */
	static UVaelOrdenData* GetRangData(EVaelOrdenRang Rang);

	/** Rank from a word (pilger, wachs, pred, rauch, narb/schwester, siegel, beicht) */
	static EVaelOrdenRang RangFromName(const FString& Name);

	/** Strengthened by a censer cloud until this world time */
	float BoostUntil = 0.0f;
	float BoostFactor = 1.0f;

protected:
	virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override;
	virtual void TickBehavior(float DeltaSeconds) override;
	virtual void OnPreyHit(AVaelCharacter* Player, const FVaelNightAttack& Attack) override;
	virtual void OnAttackLanded(const FVaelNightAttack& Attack) override;
	virtual void OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags) override;
	virtual void Die() override;

private:
	void AttachGear();
	/** Puts gear into the fist: grip point in the palm, turned the way it was checked in Blender */
	void PlaceInPalm(UStaticMeshComponent* Component, FName Hand, FName Finger, const FVaelOrdenGrip& Grip);
	float GripWait = 0.0f;
	void ShootBolts();
	void SpikeLine();
	void SpikeRing();
	void StartCloud();
	void TickCloud(float DeltaSeconds);
	void PlaceCircle();

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Weapon;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Offhand;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Focus;

	/** Turmschild: the two iron eyelids and the Nid eye behind them; Predigtbuch: the front cover */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> LidLeft;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> LidRight;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Eye;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Cover;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> EyeLook;

	/** How open lids/cover are (0..1) and until when they stay open (world time) */
	float OpenAmount = 0.0f;
	float OpenUntil = 0.0f;
	void TickOpening(float DeltaSeconds);

	FVector CloudCenter = FVector::ZeroVector;
	float CloudLeft = 0.0f;
	float NextPuff = 0.0f;
	float FleeLeft = 0.0f;
	float GlideTime = 0.0f;

	// ---- Fighting together (2026-11-30)
	void TickPrayer(float DeltaSeconds);
	void TickAura(float DeltaSeconds);
	bool TickSacrifice(float DeltaSeconds);
	bool TickAbsolution(float DeltaSeconds);
	void Martyr();
	void Rise();
	void PilgrimFlee(float DeltaSeconds);
	bool TickFormation(float DeltaSeconds);
	void Brand(AVaelCharacter* Player);
	static void TickBrands();
	static TArray<TWeakObjectPtr<AActor>>& Gebrandmarkte();

	/** Praying pilgrims near this brother (steps of the prayer) and until when a martyr's frenzy lasts */
	int32 PrayerSteps = 0;
	float NextPrayerCheck = 0.0f;
	float FrenzyUntil = 0.0f;

	/** Busy with a rite (sacrifice, absolution, rising): no fighting until then */
	float BusyUntil = 0.0f;

	/** Sacrificed or absolved: no martyr's frenzy when it dies */
	bool bOffered = false;

	/** Scar sister: the pilgrim she goes for, when her blade falls, when she may again; doubled blood casts left */
	TWeakObjectPtr<AVaelOrdensmann> Victim;
	float SacrificeAt = 0.0f;
	float SacrificeReady = 8.0f;
	int32 BloodFrenzyCasts = 0;

	/** Confessor: the pilgrim offered, the fallen brother raised, when, and when he may again */
	TWeakObjectPtr<AVaelOrdensmann> Penitent;
	int32 FallenIndex = INDEX_NONE;
	float AbsolutionAt = 0.0f;
	float AbsolutionReady = 6.0f;

	/** The aura of a strengthened brother: glowing Nid motes circling at its feet, the stronger the buff the wilder
	 *  they waver (prayer violet, frenzy red, a preacher's zeal brightens it) */
	UPROPERTY(Transient)
	TObjectPtr<class UInstancedStaticMeshComponent> Aura;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> AuraLook;

	float AuraTime = 0.0f;
	float AuraStrength = 0.0f;

	/** A preacher's zeal: until then the aura flares */
	float ZealUntil = 0.0f;

	/** Seal warden: the shield stops the players' shots */
	UPROPERTY(Transient)
	TObjectPtr<class UBoxComponent> ShieldBlock;
};
