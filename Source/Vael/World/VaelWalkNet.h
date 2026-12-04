// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelWalkNet.generated.h"

/**
 *  A small net of waypoints over stairs and wall walks of a place built on several levels (the Akademie am Auge: stairs from
 *  the hill up to the wall walk). Creatures walk straight at their goal; when the goal or the creature itself is on the upper
 *  level, the net tells them where to step next, so they find the stairs instead of running into the wall.
 *  Points on the ground level ("Ground") can be reached straight from anywhere on the ground. Placed by
 *  Scripts/BuildAkademieAussen.py; invisible in the game.
 */
UCLASS()
class AVaelWalkNet : public AActor
{
	GENERATED_BODY()

public:

	/** Waypoints in world space (cm) */
	UPROPERTY(EditAnywhere, Category="Walk Net")
	TArray<FVector> Points;

	/** Walkable connections between two waypoints (indices into Points) */
	UPROPERTY(EditAnywhere, Category="Walk Net")
	TArray<FIntPoint> Links;

	/** Per waypoint: lies on the ground level, reached straight from anywhere on the ground */
	UPROPERTY(EditAnywhere, Category="Walk Net")
	TArray<bool> Ground;

	/** The net only counts for creatures and goals within this horizontal distance of the actor (cm) */
	UPROPERTY(EditAnywhere, Category="Walk Net", meta = (ClampMin = 100))
	float Radius = 9000.0f;

	/** Actor locations this far above the actor (cm) are on the upper level */
	UPROPERTY(EditAnywhere, Category="Walk Net")
	float UpperFrom = 300.0f;

	/** How far an upper location may be from the nearest waypoint to join the net (cm) */
	UPROPERTY(EditAnywhere, Category="Walk Net")
	float Reach = 900.0f;

	AVaelWalkNet();

	/** Where a walking creature at From should head for to get to To: the next waypoint, or To itself if no net is needed */
	static FVector Route(const UWorld* World, const FVector& From, const FVector& To);

private:

	bool FindNext(const FVector& From, const FVector& To, FVector& OutNext) const;
	bool IsUpper(const FVector& Location) const { return Location.Z - GetActorLocation().Z > UpperFrom; }

	/** Neighbours per waypoint with the length of the link, built on first use */
	mutable TArray<TArray<TPair<int32, float>>> Adjacent;
};
