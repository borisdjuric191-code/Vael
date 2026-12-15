// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelSchattensturm.generated.h"

/**
 *  Schattensturm (Boris 16.12.2026): a whirlwind of black smoke that the Endgegner raises round its arena from the second
 *  phase on. It turns slowly round the middle and draws in to a target radius; whoever stands out in it takes Nid damage
 *  and gathers fear. Made of the soft cloud puffs of the mist kit, black with violet Nid in it. Removes itself with the boss.
 */
UCLASS()
class AVaelSchattensturm : public AActor
{
	GENERATED_BODY()

public:

	AVaelSchattensturm();

	static AVaelSchattensturm* Raise(UWorld* World, const FVector& Center, float Radius, AActor* Source);

	virtual void Tick(float DeltaSeconds) override;

	/** Draws in (or out) to this radius over some seconds */
	void SetTargetRadius(float InRadius) { TargetRadius = InRadius; }

	float GetRadius() const { return Radius; }

	/** Nid damage per second to someone out in the storm, and every how many seconds it adds a stack of fear */
	static constexpr float DamagePerSecond = 9.0f;
	static constexpr float FearEvery = 3.0f;

private:

	FVector Center = FVector::ZeroVector;
	float Radius = 2000.0f;
	float TargetRadius = 2000.0f;
	float Spin = 0.0f;
	float PuffClock = 0.0f;
	float HurtClock = 0.0f;
	TMap<TWeakObjectPtr<AActor>, float> FearClocks;
	TWeakObjectPtr<AActor> Source;
};
