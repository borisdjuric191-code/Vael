// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelRefugeView.generated.h"

/** One floor of a refugium built up a tree: a ring piece around the trunk at one height */
USTRUCT(BlueprintType)
struct FVaelRefugeTerrace
{
	GENERATED_BODY()

	/** Every actor of this floor carries this tag (planks, railings, houses on it) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Refuge View")
	FName Tag;

	/** Height of its floor above the actor, in cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Refuge View")
	float Height = 0.0f;

	/** From which angle to which it reaches around the trunk, in degrees (world yaw, counter-clockwise) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Refuge View")
	FVector2D Angles = FVector2D(0.0f, 90.0f);

	/** Inner and outer radius around the trunk axis, in cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Refuge View")
	FVector2D Radii = FVector2D(400.0f, 1000.0f);
};

/** A house whose roof (actors with RoofTag) is lifted away while a player is inside, so the camera sees in. Actors tagged
 *  "<RoofTag>_Innen" do the opposite: they are only shown while a player is inside (the low inner walls of a Tripo hut). */
USTRUCT(BlueprintType)
struct FVaelRefugeHouse
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Refuge View")
	FName RoofTag;

	/** Middle of the room in world space and its half size (cm), turned by Yaw */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Refuge View")
	FVector Center = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Refuge View")
	FVector Extent = FVector(200.0f, 200.0f, 150.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Refuge View")
	float Yaw = 0.0f;
};

/**
 *  Keeps the players visible in a refugium built up a tree (the Urbaum): the camera looks down from the south-west at
 *  45 degrees, so a floor above a player and between them and the camera hides them. Such a floor is faded out (hidden in
 *  the game, its collision stays) while it covers a player, and a house roof while a player is inside. Like a roof
 *  lifting away in an isometric game. Placed by Scripts/BuildUrbaumRefugium.py at the trunk axis.
 */
UCLASS()
class VAEL_API AVaelRefugeView : public AActor
{
	GENERATED_BODY()

public:

	AVaelRefugeView();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Refuge View")
	TArray<FVaelRefugeTerrace> Terraces;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Refuge View")
	TArray<FVaelRefugeHouse> Houses;

	/** World yaw the camera looks along and how steeply down, in degrees (as AVaelSharedCamera) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Refuge View")
	float CameraYaw = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Refuge View")
	float CameraPitch = 45.0f;

	/** How far around a floor still counts as covering, in cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Refuge View")
	float Margin = 300.0f;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** True if the floor hides this place from the camera */
	bool Covers(const FVaelRefugeTerrace& Terrace, const FVector& Place) const;

private:

	void SetShown(FName Tag, bool bShown);

	/** Finds the tagged actors near the view again and gives them the state of their tag. In the open world L_Vael the pieces
	 *  stream in with their cells after BeginPlay (since 08.12.2026 the refuge stands at the real Urbaum there) */
	void Collect();

	/** Seconds until the next Collect while a player is near */
	float CollectWait = 0.0f;

	/** Actors by tag */
	TMap<FName, TArray<TWeakObjectPtr<AActor>>> Tagged;
	TMap<FName, bool> Shown;
};
