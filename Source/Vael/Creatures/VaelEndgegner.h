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

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	TSoftObjectPtr<UAnimSequence> TailStrikeAnimation;


	/** Speed (cm/s) at which the walk clip's feet glide; the clip runs faster or slower to match MoveSpeed */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Behavior")
	float WalkClipSpeed = 58.0f;

	/** Reach of the tail strike from the body's centre (cm) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float TailStrikeRange = 480.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float TailStrikeDamage = 30.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float TailStrikeCooldown = 4.0f;

	/** Share of the strike clip at which the tail lands */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	float TailStrikeHitAt = 0.48f;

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

	/** Plays one clip in a loop for a while to look at it: Lauern, Gang, Flug, Qual, Verhuellen or Schwanzhieb */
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
