// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelShowcase.generated.h"

/**
 *  Debug help: takes screenshots from the game camera at fixed times and quits, so a creature or a place can be
 *  looked at without anybody at the PC. Started by the game mode with the command line switch
 *  -VaelShowcase=<number of shots> and -VaelShowcaseInterval=<seconds between them>, like -VaelShowcase=8 -VaelShowcaseInterval=1.5. Pictures land in Saved/Screenshots.
 *  -VaelShowcaseFire=<second> burns the thread of every horn beetle that tenses at that time, to see the burned state.
 *  -VaelShowcaseCloseup follows the creature closest to the player with a close camera instead of the game camera.
 *  -VaelShowcaseWater looks closely at a jet of water in flight, or else at the biggest puddle. -VaelShowcaseCmdEvery=<seconds> repeats the command.
 */
UCLASS()
class AVaelShowcase : public AActor
{
	GENERATED_BODY()

public:

	/** Constructor */
	AVaelShowcase();

	/** True if the command line asks for a showcase */
	static bool IsRequested();

	/** Counts down and takes the pictures */
	virtual void Tick(float DeltaSeconds) override;

protected:

	/** Reads the command line */
	virtual void BeginPlay() override;

private:

	float Interval = 1.5f;
	int32 NumShots = 6;
	int32 ShotsTaken = 0;

	/** Which of several -VaelShowcaseEye places the figure was last carried to, -1 before the first */
	int32 ShowcasePlace = -1;
	float Countdown = 3.0f;
	float FireTime = -1.0f;
	float Age = 0.0f;
	bool bCommandDone = false;

	/** Age at which the command runs again, if it repeats */
	float NextCommandAge = 0.0f;

	/** Steps of the command run so far */
	int32 NumCommandsRun = 0;

	/** Close camera that follows a creature, if asked for */
	UPROPERTY(Transient)
	TObjectPtr<class ACameraActor> Closeup;
	/** Walk test (-VaelShowcaseWalkTo) */
	bool bWalkDone = false;
	int32 WalkIndex = 0;
	float WalkStart = -1.0f;
	float WalkCheckTime = 0.0f;
	FVector WalkCheckLocation = FVector::ZeroVector;

	/** Steering round something in the way like a player would: sideways until this time, to this side (+1/-1), tries so far */
	float WalkDetourUntil = -1.0f;
	float WalkDetourSide = 1.0f;
	int32 WalkDetours = 0;
	FVector CircleCentre = FVector::ZeroVector;
	bool bCircleCentre = false;
};
