// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelPolarlicht.generated.h"

class UProceduralMeshComponent;
class UMaterialInstanceDynamic;

/**
 *  The aurora trail of the Scherbenuhu (Boris 2026-12-03): as the owl sweeps from A to B over its prey, a curtain of
 *  shimmering light falls out of the sky behind it along its way, a wall gently bent, not a ring. It hangs a few
 *  seconds and thins away. Only the look and where it stands: the owl burns those who touch it.
 *  One ribbon of panels (ProceduralMeshComponent) that ripples slowly, material M_Sturm_Polarlicht (additive).
 */
UCLASS()
class AVaelPolarlicht : public AActor
{
	GENERATED_BODY()

public:
	AVaelPolarlicht();

	static AVaelPolarlicht* Spawn(UWorld* World, const FVector& Start, float Seconds, const FLinearColor& Foot, const FLinearColor& Top);

	/** The owl has come this far (a point on the ground): the curtain falls there next */
	void AddPoint(const FVector& Ground);

	/** The sweep is over: from now on it hangs its seconds and fades */
	void Finish();

	/** How far a place is from the part of the curtain that has come down (cm, flat); very far if none has */
	float GetDistanceTo(const FVector& Location) const;

	virtual void Tick(float DeltaSeconds) override;

private:
	void Build();

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UProceduralMeshComponent> Curtain;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;

	/** The points of the way and when each was added (age of the actor) */
	TArray<FVector> Points;
	TArray<float> Births;
	float Seconds = 3.2f;
	float Age = 0.0f;
	float FinishAge = -1.0f;
	int32 BuiltPoints = 0;
};
