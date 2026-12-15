// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/VaelCreature.h"
#include "Creatures/VaelCreatureData.h"
#include "VaelEndgegner.generated.h"

class UAnimSequence;
class USkeletalMesh;
class UVaelSequenceAnimInstance;
class UStaticMeshComponent;

/**
 *  The final boss of the region Herz (name still open, Boris 15.12.2026): the Urdrachin's own fear made flesh, a gaunt
 *  blue-black dragon-demon with bat wings, a very long tail and iron weights chained to its hips.
 *  Model and clips come from the Kreaturenfabrik (Vael_Quellen/Endgegner, Tools/Kreaturenfabrik/blender/vael_endgegner_*.py).
 */
UCLASS()
class UVaelEndgegnerData : public UVaelCreatureData
{
	GENERATED_BODY()

public:

	UVaelEndgegnerData();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<USkeletalMesh> BossMesh;

	/** Hunched rest: arms swinging, wings half folded, the tail coiling round the feet */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UAnimSequence> LurkAnimation;

	/** The heavy prisoner's gait with the hump */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UAnimSequence> WalkAnimation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UAnimSequence> FlyAnimation;

	/** Embracing itself, wings wrapped round, tail trembling: agony */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UAnimSequence> AgonyAnimation;

	/** Wings before the face like a cloak, tail lying in a ring round it */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UAnimSequence> CoverAnimation;

	/** Crouch, the tail rises over the back and stabs forward between the horns like a spear */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UAnimSequence> TailStrikeAnimation;
	/** Claws its own face and screams (fear: freezes the players for a moment) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UAnimSequence> ScreamAnimation;
	/** Wrenches its own horns down twice, then flings the arms out (Nid burst at ~0.78) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UAnimSequence> HornTearAnimation;
	/** Strangles itself with its tail to gather Nid from its own agony */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UAnimSequence> StrangleAnimation;
	/** The tail coils round a victim (socket tail_22), lifts it overhead and flings it aside (release at 0.75) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UAnimSequence> GrabAnimation;
	/** Idle: stretches one wing to full span, folds it, then the other */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UAnimSequence> WingStretchAnimation;
	/** Kneads a ball of Nid between the palms and fires it with both arms (release at ~0.58) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UAnimSequence> NidBoltAnimation;


	/** Speed (cm/s) at which the walk clip's feet glide; the clip runs faster or slower to match MoveSpeed */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Behavior")
	float WalkClipSpeed = 42.0f;
	/** Flight speed (cm/s): it mostly flies to its target and walks only now and then (Boris 16.12.) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Behavior")
	float FlySpeed = 230.0f;
	/** Chance (0..1) that an approach is made on foot instead of in flight */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Behavior")
	float WalkChance = 0.25f;
	/** Beyond this distance (cm) it always flies */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Behavior")
	float AlwaysFlyBeyond = 1300.0f;
	/** A walk lasts at most this long (s), then it takes to the air */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Behavior")
	float MaxWalkTime = 9.0f;

	/** Reach of the tail strike from the body's centre (cm) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float TailStrikeRange = 450.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float TailStrikeDamage = 30.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float TailStrikeCooldown = 4.0f;

	/** Share of the strike clip at which the tail lands */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float TailStrikeHitAt = 0.5f;

	/** Health shares at which the next phase begins: 2 "Der Himmel stürzt", 3 "Was sie nicht sehen will" */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Phases")
	TArray<float> AgonyAtHealth;

	/** Seconds of agony (Qual) at a phase change; it takes no damage meanwhile */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Phases")
	float AgonyDuration = 3.5f;

	/** Extra health per player beyond the first (co-op) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Phases")
	float HealthPerExtraPlayer = 0.6f;

	/** Raise its arena (four chain pillars round where it stands) when the fight starts */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena")
	bool bRaiseArena = true;

	/** Distance of the pillars from the middle, and its leash while chained (plus LeashPerBrokenPillar for each broken one) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena")
	float PillarDistance = 900.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena")
	float Leash = 320.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena")
	float LeashPerBrokenPillar = 230.0f;

	/** Share of its maximum health a broken pillar costs it */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena")
	float PillarBreakDamage = 0.06f;

	/** Radius of the shadow storm in phase 2 and 3 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena")
	float StormRadiusPhase2 = 1700.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arena")
	float StormRadiusPhase3 = 1200.0f;

	// ---- the attacks (damage before the Nid charge)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float GrabRange = 400.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float GrabDamage = 25.0f;

	/** Damage on it that tears a held player free (share of its maximum health) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float GrabBreakShare = 0.025f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float BoltDamage = 18.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float BoltSpeed = 1300.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float ScreamRange = 1800.0f;

	/** Seconds frozen for a player who looks at it while it screams (times their susceptibility) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float ScreamFreeze = 1.3f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float BurstRadius = 550.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float BurstDamage = 22.0f;

	/** Damage on it during the strangling that breaks it off (share of its maximum health) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float StrangleBreakShare = 0.03f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float ChainSwingRadius = 420.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float ChainSwingDamage = 24.0f;
};

UENUM()
enum class EVaelEndgegnerState : uint8
{
	Lurk,
	Walk,
	Fly,
	TailStrike,
	Grab,
	NidBolt,
	Scream,
	HornTear,
	Strangle,
	ChainSwing,
	/** Curls into its wings and vanishes */
	CocoonVanish,
	/** Gone; reappears where the smoke gathered */
	Hidden,
	/** Back for a moment, curled up, before the next jump or the strike */
	CocoonAppear,
	Agony,
	/** A clip shown by the cheat VaelEndgegnerClip */
	Show,
};

UENUM()
enum class EVaelEndgegnerAttack : uint8
{
	TailStrike,
	Grab,
	NidBolt,
	Scream,
	HornTear,
	Strangle,
	Cocoon,
	ChainSwing,
	Fessel,
	Count UMETA(Hidden)
};

/**
 *  The fight (Boris 16.12.2026), in the Urdrachin's memory world:
 *  Phase 1 "Die Gefangene" (100..66 %): chained to four Kettenpfeiler on a short leash, on foot. Tail spear, grab and fling,
 *    single Nid bolts, the scream, the horn tearing (Nid burst + Bann), shadow chains from the pillars. Broken pillars hurt
 *    it and lengthen the leash; their loose chains it swings round itself.
 *  Phase 2 "Der Himmel stürzt" (66..33 %): it tears the last chains loose and takes to the air; the shadow storm rises
 *    round the arena. Cocoon teleports (2 jumps, then a strike), volleys of three bolts, the strangling (Nid shield and a
 *    charged next attack unless the players break it).
 *  Phase 3 "Was sie nicht sehen will" (33..0 %): the storm draws in; it is unseen unless it attacks, is struck or stands
 *    in light; three jumps per cocoon, screams more often.
 *  It always goes for the player who fears it least - the one who hurt it most lately.
 */
UCLASS()
class AVaelEndgegner : public AVaelCreature
{
	GENERATED_BODY()

public:

	AVaelEndgegner();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Plays one clip in a loop for a while to look at it: any A_Endgegner_<Name> (Lauern, Gang, Flug, Qual, Verhuellen, Schweifspeer, Schrei, Hoernerreissen, Wuergen, Packen, Fluegelstrecken, Nidgeschoss) */
	bool ShowClip(const FString& Name, float Seconds = 10.0f);

	/** Test: jumps to a phase (1..3) by setting its health just below the threshold */
	void JumpToPhase(int32 NewPhase);

	int32 GetPhase() const { return Phase; }
	bool IsChainedPhase() const { return Phase == 1 && bFightStarted; }

	/** A pillar broke (bByPlayers) or was torn out by itself */
	void OnPillarBroken(class AVaelKettenpfeiler* Pillar, bool bByPlayers);

	virtual bool IsBossFightActive() const override { return bFightStarted && !IsDead(); }
	virtual bool IsHiddenFromAim() const override;
	virtual float GetIncomingDamageMultiplier(const FGameplayTagContainer& DamageTags) const override;

protected:

	virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override;
	virtual void TickBehavior(float DeltaSeconds) override;
	virtual void OnHealthChanged(float OldValue, float NewValue) override;
	virtual void OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags) override;
	virtual void NoteDamageSource(const AActor* Source) override;
	virtual void Die() override;

private:

	void Enter(EVaelEndgegnerState NewState);
	void Play(UAnimSequence* Sequence, bool bLoop, float BlendTime = 0.3f, float Rate = 1.0f);
	void FaceTowards(const FVector& Point, float DeltaSeconds, float DegreesPerSecond);
	float Now() const;
	float ClipLength(const UAnimSequence* Sequence, float Fallback) const;

	void StartFight();
	void EnterPhase(int32 NewPhase);
	AActor* ChooseTarget(float& OutDistance) const;
	bool ChooseAttack(AActor* Target, float Distance);
	bool Ready(EVaelEndgegnerAttack Attack) const;
	void Cooldown(EVaelEndgegnerAttack Attack, float Seconds);
	void Approach(AActor* Target, float Distance, float DeltaSeconds);
	float Charged(float Damage) const;

	/** Every living player, with a function */
	TArray<AActor*> Players() const;

	// the moments of each attack
	void LandTailStrike();
	void TryGrab();
	void ReleaseGrab(bool bFling);
	void FireBolts(AActor* Target);
	void Scream();
	void Burst();
	void FinishStrangle(bool bBroken);
	void SwingChains();
	void ThrowFessel();
	void Vanish();
	void Reappear();
	void SetShown(bool bShown);
	void Smoke(const FVector& Location, float Radius, float Seconds) const;

	UPROPERTY(Transient)
	TObjectPtr<UVaelSequenceAnimInstance> Animator;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> LurkSequence;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> WalkSequence;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> FlySequence;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> AgonySequence;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> CoverSequence;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> TailStrikeSequence;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> ScreamSequence;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> HornTearSequence;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> StrangleSequence;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> GrabSequence;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> WingStretchSequence;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> NidBoltSequence;

	/** Its Nid shimmer: the only thing to see of it when it is unseen */
	UPROPERTY(Transient)
	TObjectPtr<class UPointLightComponent> Shimmer;

	UPROPERTY(Transient)
	TObjectPtr<class AVaelSchattensturm> Storm;

	TArray<TWeakObjectPtr<class AVaelKettenpfeiler>> Pillars;

	EVaelEndgegnerState State = EVaelEndgegnerState::Lurk;
	float StateTime = 0.0f;
	float StateDuration = 0.0f;
	bool bMomentDone = false;
	bool bSecondMomentDone = false;

	bool bFightStarted = false;
	int32 Phase = 1;
	int32 PendingPhase = 0;
	FVector ArenaCenter = FVector::ZeroVector;
	int32 BrokenPillars = 0;

	float ReadyAt[(int32)EVaelEndgegnerAttack::Count] = {};
	float NextThought = 0.0f;
	float LurkSince = 0.0f;

	/** Who hurt it how much lately; the most hurt is the least afraid */
	TMap<TWeakObjectPtr<AActor>, float> Threat;
	TWeakObjectPtr<const AActor> LastHurtBy;
	TWeakObjectPtr<AActor> CurrentTarget;

	/** The next attack hits harder (gathered by strangling itself) */
	bool bNidCharge = false;
	float ShieldUntil = -1.0f;
	float VulnerableUntil = -1.0f;
	float DamageInMove = 0.0f;

	TWeakObjectPtr<AActor> Held;
	int32 JumpsLeft = 0;
	FVector NextAppear = FVector::ZeroVector;
	bool bShown = true;
	float LastStruck = -100.0f;
	float SpinYaw = 0.0f;
	float LightCheck = 0.0f;
	bool bInLight = false;
	TArray<bool> AgonyDone;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> LooseChains;
};
