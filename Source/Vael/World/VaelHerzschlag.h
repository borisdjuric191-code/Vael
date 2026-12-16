// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelHerzschlag.generated.h"

class ULightComponent;
class UMaterialParameterCollection;

/**
 *  The beat of the Urdrachin's heart (Region 5, Herz, Boris 16.12.2026): slow and heavy, a double beat (lub - dub) and a long
 *  silence. Writes it to MPC_Herzschlag.Schlag (0..1), which the veins in the walls, the threads, the skin of hands and the Nid
 *  read, and lets every light tagged VaelHerzPuls swell with it. One stands in the heart chamber; it only beats while a player
 *  is within Radius, otherwise it rests at a dull glow.
 */
UCLASS()
class AVaelHerzschlag : public AActor
{
	GENERATED_BODY()

public:

	AVaelHerzschlag();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Beats per minute: a dying heart, slow */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Herz")
	float BeatsPerMinute = 34.0f;

	/** How strongly the tagged lights swell (0 = steady) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Herz")
	float LightSwing = 0.8f;

	/** Players within this distance (cm) hear and see it beat */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Herz")
	float Radius = 60000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Herz")
	TSoftObjectPtr<UMaterialParameterCollection> Collection;

	/** The beat right now, 0..1 */
	UFUNCTION(BlueprintPure, Category="Herz")
	float GetBeat() const { return Beat; }

	/** Beat shape over one cycle (seconds since the cycle began) */
	static float Shape(float Seconds);

private:

	bool AnyPlayerNear() const;

	/** Picks up tagged lights that streamed in since, drops those that streamed out (World Partition loads the room in cells) */
	void GatherLights();

	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollection> LoadedCollection;

	TMap<TWeakObjectPtr<ULightComponent>, float> Lights;
	float Phase = 0.0f;
	float Beat = 0.3f;
	float NearCheck = 0.0f;
	bool bNear = false;
};
