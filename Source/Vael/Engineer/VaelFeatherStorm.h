// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelFeatherStorm.generated.h"

class AVaelCharacter;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class USceneComponent;
class UStaticMeshComponent;
class UVaelEngineerComponent;

/**
 *  The look of the Drehtanz (Aschenjaeger II, Boris 12.12.2026): his black and red feather mantle wraps round him like the
 *  cocoon of a caterpillar, only the head stays free; the cocoon spins and three storms dance: one round him, one round each of
 *  the two sickles that circle him. Feathers whirl along in the wind. From the tornado on a wide wall of ash closes round all
 *  three. When he stops, the cocoon bursts open and sheds feathers.
 *  Parts: Tools/Ingenieur/vael_federsturm.py and unreal_federsturm_import.py. Only the look: UVaelEngineerComponent::TickWhirl
 *  decides about turns, speed and cuts.
 */
UCLASS()
class AVaelFeatherStorm : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	/** The feathers laid round him, and the dark core under them */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UInstancedStaticMeshComponent> Mantle;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Core;

	/** Loose feathers in the wind, and those shed at the end */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UInstancedStaticMeshComponent> Loose;

	/** Two funnels each, one inside the other: round him, round both sickles, and the wide wall of the tornado */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> Funnels;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> Blades;

public:

	AVaelFeatherStorm();

	static AVaelFeatherStorm* Begin(UVaelEngineerComponent* Engineer);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Every frame of the dance: turns so far, the stacks (0..10), how far the sickles circle (cm), the tornado stands */
	void Drive(float InTurns, int32 InStacks, float InRing, bool bInTornado);

	/** The dance is over: the cocoon opens and sheds its feathers, then this goes */
	void Finish();

	/** How far the mantle is closed round him, 0..1 */
	float GetWrap() const { return Wrap; }

private:

	struct FMantleFeather
	{
		float Angle = 0.0f;
		float Height = 0.0f;
		float Length = 0.0f;
		float Tilt = 0.0f;
		float Seed = 0.0f;
		bool bCollar = false;
	};

	struct FLooseFeather
	{
		int32 Storm = 0;
		float Seed = 0.0f;
		float Phase = 0.0f;
		float Size = 0.0f;
	};

	struct FShedFeather
	{
		FVector Location = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		FRotator Turn = FRotator::ZeroRotator;
		FRotator Spin = FRotator::ZeroRotator;
		float Size = 0.0f;
		float Life = 0.0f;
	};

	void LayMantle();
	void UpdateBody(float DeltaSeconds);
	void UpdateMantle();
	void UpdateStorms(float DeltaSeconds);
	void UpdateLoose(float DeltaSeconds);
	void Shed();

	TWeakObjectPtr<UVaelEngineerComponent> Engineer;
	TWeakObjectPtr<AVaelCharacter> Player;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> WindMaterials;

	TArray<FMantleFeather> MantleFeathers;
	TArray<FLooseFeather> LooseFeathers;
	TArray<FShedFeather> ShedFeathers;
	TArray<FTransform> Scratch;

	/** Foot, top radius and height of the storms: round him, round the two sickles */
	FVector StormFoot[3] = { FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector };
	float StormRadius[3] = { 0.0f, 0.0f, 0.0f };
	float StormHeight[3] = { 0.0f, 0.0f, 0.0f };

	/** How his body stood before, how far it leans, where his neck is (from his feet, in the turning cocoon) */
	FRotator BodyBase = FRotator::ZeroRotator;
	FVector BodyPlace = FVector::ZeroVector;
	/** How far his bent head stands off the axis: the body is moved by it, so the head turns in the middle of the cocoon */
	FVector HeadOff = FVector::ZeroVector;
	FVector Lean = FVector::ZeroVector;
	FVector Neck = FVector(0.0f, 0.0f, 150.0f);
	float Turns = 0.0f;
	float Pace = 0.0f;
	float Ring = 130.0f;
	float Wrap = 0.0f;
	float Gale = 0.0f;
	float Age = 0.0f;
	float SpinYaw = 0.0f;
	float FinishFrom = 0.0f;
	float FinishTo = 0.0f;
	float FinishAge = 0.0f;
	bool bTornado = false;
	bool bFinishing = false;
	bool bBodyTaken = false;
};
