// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/VaelRankenluchs.h"
#include "VaelRudelfuehrer.generated.h"

class USplineMeshComponent;
class UStaticMesh;

/**
 *  Rudelfuehrer "Bluetenmaehne": the leader of a Rankenluchs pack (Boris 2026-12-07). Lies in ambush and hunts with its
 *  pack like any Rankenluchs, and has the attacks of the lore on top (values in UVaelRudelfuehrerData):
 *    Bruellen       on waking and now and then: rallies every lynx within PackRange (wakes them, faster, pouncing again)
 *    Rankenschuss   at prey further off: vines from its mane hold the prey to the ground for a moment
 *    Prankenhieb    at prey close by: a heavy blow of the forepaw that throws it back
 */
UCLASS()
class AVaelRudelfuehrer : public AVaelRankenluchs
{
	GENERATED_BODY()

public:

	AVaelRudelfuehrer();

	virtual void BeginPlay() override;

protected:

	virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override;
	virtual void TickBehavior(float DeltaSeconds) override;
	virtual void Die() override;

private:

	/** Starts one of its own attacks: plays the clip, holds still while it lasts */
	void BeginAttack(EVaelLynxState Attack, UAnimSequence* Sequence, float Rate = 1.0f);

	/** Bruellen: rallies the pack around it */
	void RallyPack();

	/** Rankenschuss: the vines reach the prey, hold it and hurt it */
	void ShootVines(AActor* Target);

	/** Prankenhieb: hits prey still in reach in front of it and throws it back */
	void StrikeWithPaw(AActor* Target);

	/** Lays the vines from its mane to the held prey: three twisting strands that grow out, then coil round its legs */
	void DrawVines(AActor* Held);

	/** Lets go of the vines (end of the hold, or death) */
	void DropVines();

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> RoarSequence;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> VineSequence;
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> SwipeSequence;


	TWeakObjectPtr<AActor> VineTarget;
	float VineEndTime = -1.0f;
	float VineStartTime = 0.0f;

	/** The vines: its own vine mesh (SM_Rudelfuehrer_Ranke from tier_ranke.py: twisted strands, thorns, tendrils and
	 *  leaves in the mane's texture and material) bent along chains of spline meshes */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> VinePieces;
	UPROPERTY()
	TObjectPtr<UStaticMesh> VineMesh;

	float RoarCooldown = 0.0f;
	float VineCooldown = 0.0f;
	float SwipeCooldown = 0.0f;

	/** Whether the current attack has done its deed (rallied, shot, struck) */
	bool bAttackDone = false;

	/** It roars once as soon as it is up and hunting */
	bool bRoaredOnWaking = false;
};
