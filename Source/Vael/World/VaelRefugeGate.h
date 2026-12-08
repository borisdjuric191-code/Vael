// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelRefugeGate.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;

/**
 *  A sleeping barrier of a refugium (Refugium_Hain: Schlafknospe, Dornenwall): it closes a part of the refugium until the
 *  story reaches its stage ("Refugium.<Name>.Stufe<N>", see AVaelRefugiumClutch). Then the barrier is gone, mesh and
 *  blocking box both. Placed by Scripts/BuildUrbaumRefugium.py; the mesh comes from the Tripo Sperre models.
 */
UCLASS(meta = (DisplayName = "Vael Refuge Gate"))
class AVaelRefugeGate : public AActor
{
	GENERATED_BODY()

public:

	AVaelRefugeGate();

	/** Refugium of the stage flags ("Urbaum") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Refugium")
	FName Refugium = TEXT("Urbaum");

	/** From this stage on the way is open */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Refugium", meta = (ClampMin = "2", ClampMax = "5"))
	int32 OpenAtStage = 2;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Barrier;

	/** What blocks the way while closed (half size in cm, set by the build script) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> Blocker;

	/** Set mesh, look and blocking size in one go (build script) */
	UFUNCTION(BlueprintCallable, Category = "Refugium")
	void SetupGate(UStaticMesh* Mesh, UMaterialInterface* Material, FVector MeshScale, FVector BlockExtent);

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;

private:

	void Refresh();

	bool bOpen = false;
};
