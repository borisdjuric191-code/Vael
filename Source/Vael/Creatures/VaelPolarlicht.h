// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelPolarlicht.generated.h"

class UProceduralMeshComponent;
class UMaterialInstanceDynamic;

/**
 *  The aurora curtain of the Scherbenuhu (Boris 2026-12-03): a ring of tall shimmering light falls out of the sky
 *  round its prey, hangs there for a few seconds and thins away. Only the look: the owl burns those inside itself.
 *  Two rings of panels (ProceduralMeshComponent) that ripple slowly, material M_Sturm_Polarlicht (additive).
 */
UCLASS()
class AVaelPolarlicht : public AActor
{
	GENERATED_BODY()

public:
	AVaelPolarlicht();

	static AVaelPolarlicht* Spawn(UWorld* World, const FVector& Ground, float Radius, float Seconds, const FLinearColor& Foot, const FLinearColor& Top);

	virtual void Tick(float DeltaSeconds) override;

private:
	void Build();

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UProceduralMeshComponent> Curtain;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;

	float Radius = 320.0f;
	float Seconds = 3.2f;
	float Age = 0.0f;
	bool bBuilt = false;
};
