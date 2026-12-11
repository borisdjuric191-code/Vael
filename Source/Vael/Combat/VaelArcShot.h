// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelArcShot.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 *  A shot lobbed in an arc, like the one of the Spannhornkaefer. Only the look: it flies from start to end
 *  in a fixed time and vanishes; the damage comes from the ground strike that marks the impact.
 *  Default look: a stretched sphere of the engine shapes that points along its flight. A shooter can give its own
 *  missile (LobMissile): it tumbles round its flight line and bursts into splinters where it lands (the Spannhornkaefer
 *  throws a silk-wrapped thorn nut, Boris 2026-12-11: "sieht aus wie ein Zylinder").
 */
UCLASS()
class AVaelArcShot : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> Shell;

public:

	/** Constructor */
	AVaelArcShot();

	/** Flies along the arc */
	virtual void Tick(float DeltaSeconds) override;

	/** Lobs a shot from start to end, arriving after the flight time, the arc this high above the higher end */
	static AVaelArcShot* Lob(UWorld* World, const FVector& Start, const FVector& End, float FlightTime, float Apex, const FLinearColor& Color, float Size = 22.0f);

	/** Lobs a missile of its own (real size, front +X): spins this many turns a second round its flight line and on
	 *  landing bursts into a few splinters that fly off and fall (no splinter mesh: it just vanishes) */
	static AVaelArcShot* LobMissile(UWorld* World, const FVector& Start, const FVector& End, float FlightTime, float Apex, UStaticMesh* Mesh,
		float SpinTurns = 2.5f, UStaticMesh* SplinterMesh = nullptr, int32 SplinterCount = 0, float Scale = 1.0f);

private:

	struct FSplinter
	{
		TObjectPtr<UStaticMeshComponent> Mesh;
		FVector Velocity = FVector::ZeroVector;
		FVector Spin = FVector::ZeroVector;
		float Scale = 1.0f;
	};

	/** Throws the splinters where it landed; true if there are any to watch fall */
	bool Burst();

	float SpinTurns = 0.0f;
	float Wobble = 0.0f;
	TObjectPtr<UStaticMesh> SplinterMesh;
	int32 SplinterCount = 0;
	float SplinterScale = 1.0f;
	TArray<FSplinter> Splinters;
	float BurstAge = -1.0f;


	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;
	float FlightTime = 1.0f;
	float Apex = 300.0f;
	float Age = 0.0f;
};
