// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelWildlife.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/** How an ambient animal moves */
UENUM(BlueprintType)
enum class EVaelWildlifeMove : uint8
{
	/** Walks or hops from spot to spot, grazes in between, flees from the player */
	Ground,
	/** Like Ground but slow and without a step (snails) */
	Crawl,
	/** Circles high round its home, banking into the turn, the wings beating now and then */
	Flight,
	/** Drifts slowly in the air, pulsing (jellyfish, glimmer motes) */
	Hover
};

/**
 *  The NPC animals of the regions (Tripo models of 08.12.2026, Vael_Quellen/<Region>_Tiere): a group of one kind
 *  living round this actor. No skeleton yet: each animal is a static mesh moved by code (step bob, grazing nod,
 *  banking flight, pulsing hover). They wake only near the player. Placed by Scripts/PlaceNpcTiere.py.
 *  Since 11.12.2026 legs, wings and tentacles move in the material (Tools/Kreaturenfabrik/unreal/tiere_bewegung.py):
 *  each animal hands it its beat in custom primitive data 0 (phase, radians) and 1 (how strongly, 0..1.5).
 *  The Tripo front is local +Y of the mesh; FrontYaw turns it to the animal's heading.
 */
UCLASS(meta = (DisplayName = "Vael Wildlife"))
class AVaelWildlife : public AActor
{
	GENERATED_BODY()

public:

	AVaelWildlife();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife")
	TObjectPtr<UStaticMesh> AnimalMesh;

	/** Something one of them pushes ahead and rolls (Schlackenkaefer: its slag ball). Optional */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife")
	TObjectPtr<UStaticMesh> CompanionMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife")
	EVaelWildlifeMove Move = EVaelWildlifeMove::Ground;

	/** Largest extent of one animal in cm (length or wingspan); each one varies by +-SizeVariation */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (ClampMin = "1"))
	float Size = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (ClampMin = "0", ClampMax = "0.5"))
	float SizeVariation = 0.12f;

	/** Size of the companion (diameter, cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (ClampMin = "1"))
	float CompanionSize = 40.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (ClampMin = "1", ClampMax = "24"))
	int32 Count = 3;

	/** How far from home they roam (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (ClampMin = "100"))
	float Radius = 1500.0f;

	/** Walking or flying speed (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (ClampMin = "1"))
	float Speed = 120.0f;

	/** Ground: the player this close makes them flee (cm, 0 = never), and how fast */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (ClampMin = "0"))
	float FleeDistance = 900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (ClampMin = "1"))
	float FleeSpeed = 420.0f;

	/** Ground: seconds they stand and graze between walks */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife")
	FVector2D GrazeTime = FVector2D(3.0f, 9.0f);

	/** Ground: step bob height (cm) and steps per second; hoppers (hares) bob high and few */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (ClampMin = "0"))
	float Bob = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (ClampMin = "0"))
	float StepRate = 2.2f;

	/** Flight and Hover: height over home (cm, min/max) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife")
	FVector2D Heights = FVector2D(1500.0f, 3000.0f);

	/** Turns the mesh so its Tripo front looks along the heading (degrees) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife")
	float FrontYaw = -90.0f;

	/** They wake (move, show) only while the player is this near (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wildlife", meta = (ClampMin = "1000"))
	float WakeDistance = 15000.0f;

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;

private:

	struct FAnimal
	{
		TObjectPtr<UStaticMeshComponent> Body;
		FVector Location = FVector::ZeroVector;
		FVector Target = FVector::ZeroVector;
		float Yaw = 0.0f;
		float Scale = 1.0f;
		float Wait = 0.0f;
		float Phase = 0.0f;
		float Speed = 0.0f;
		float Bank = 0.0f;
		float Orbit = 0.0f;    // Flight: angle round home, radius and height
		float OrbitRadius = 0.0f;
		float OrbitHeight = 0.0f;
		float Turn = 1.0f;     // Flight: +1 / -1 direction
		bool bFleeing = false;
		TObjectPtr<UStaticMeshComponent> Companion;
		float Roll = 0.0f;
		float Gait = 0.0f;     // beat handed to the material (radians) and how strongly (smoothed)
		float GaitAmount = 0.0f;
		float GaitWant = 0.0f;
	};

	void TickGround(FAnimal& A, float Dt, const FVector& Player, bool bHasPlayer);
	void TickFlight(FAnimal& A, float Dt);
	void TickHover(FAnimal& A, float Dt);
	void Apply(FAnimal& A, float Pitch, float Roll, float Lift, FVector Squash = FVector::OneVector);
	FVector PickTarget(const FVector& From) const;
	bool Ground(const FVector& At, FVector& Out) const;
	void SetAwake(bool bAwake);

	TArray<FAnimal> Animals;
	FVector Home = FVector::ZeroVector;
	float MeshBottom = 0.0f;
	float MeshExtent = 100.0f;
	float CompanionExtent = 100.0f;
	FVector CompanionCenter = FVector::ZeroVector;
	bool bAwakeNow = true;
	float CheckTimer = 0.0f;
	FRandomStream Random;
};
