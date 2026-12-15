// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/VaelCreature.h"
#include "Creatures/VaelCreatureData.h"
#include "VaelEndgegner.generated.h"

class UAnimSequence;
class USkeletalMesh;
class UVaelSequenceAnimInstance;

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

	/** Health shares at which it falls into agony once each (only a look for now: the fight is not designed yet) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Behavior")
	TArray<float> AgonyAtHealth;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Behavior")
	float AgonyDuration = 3.5f;
};

UENUM()
enum class EVaelEndgegnerState : uint8
{
	Lurk,
	Walk,
	Fly,
	TailStrike,
	Agony,
	/** A clip shown by the cheat VaelEndgegnerClip */
	Show,
};

UCLASS()
class AVaelEndgegner : public AVaelCreature
{
	GENERATED_BODY()

public:

	AVaelEndgegner();

	virtual void BeginPlay() override;

	/** Plays one clip in a loop for a while to look at it: any A_Endgegner_<Name> (Lauern, Gang, Flug, Qual, Verhuellen, Schweifspeer, Schrei, Hoernerreissen, Wuergen, Packen, Fluegelstrecken, Nidgeschoss) */
	bool ShowClip(const FString& Name, float Seconds = 10.0f);

protected:

	virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override;
	virtual void TickBehavior(float DeltaSeconds) override;
	virtual void OnHealthChanged(float OldValue, float NewValue) override;

private:

	void Enter(EVaelEndgegnerState NewState);
	void Play(UAnimSequence* Sequence, bool bLoop, float BlendTime = 0.3f, float Rate = 1.0f);
	void FaceTowards(const FVector& Point, float DeltaSeconds, float DegreesPerSecond);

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

	EVaelEndgegnerState State = EVaelEndgegnerState::Lurk;
	float StateTime = 0.0f;
	float StateDuration = 0.0f;
	float StrikeReadyTime = 0.0f;
	bool bStrikeLanded = false;
	TArray<bool> AgonyDone;
};
