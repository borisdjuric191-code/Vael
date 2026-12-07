// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "VaelTearDripComponent.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/** The light in a weeping flower and the drops it lets fall (Tränenkelch, Boris 2026-12-07) */
USTRUCT(BlueprintType)
struct FVaelTearDrip
{
	GENERATED_BODY()

	/** On: the model has a heart that glows and dances, and drips from its tip; the trait HealingDrip heals where they land */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tear Drip")
	bool bEnabled = false;

	/** Middle of the glowing heart, in the model's own space (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tear Drip", meta = (EditCondition = "bEnabled"))
	FVector HeartPoint = FVector::ZeroVector;

	/** Where the drops leave the flower, in the model's own space (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tear Drip", meta = (EditCondition = "bEnabled"))
	FVector DripPoint = FVector::ZeroVector;

	/** How far the heart wanders about its middle (cm); the material of the heart and petals dances the same way */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tear Drip", meta = (EditCondition = "bEnabled", ClampMin = 0))
	float Dance = 2.5f;

	/** Light of the heart on its surroundings, and how far it reaches (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tear Drip", meta = (EditCondition = "bEnabled", ClampMin = 0))
	float Light = 900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tear Drip", meta = (EditCondition = "bEnabled", ClampMin = 0))
	float LightRadius = 420.0f;

	/** Small drops a second between the healing ones: the chain of the concept */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tear Drip", meta = (EditCondition = "bEnabled", ClampMin = 0))
	float DropsPerSecond = 0.9f;

	/** They sink, they do not plunge: speed at the start and how much it grows a second (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tear Drip", meta = (EditCondition = "bEnabled", ClampMin = 1))
	float FallSpeed = 55.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tear Drip", meta = (EditCondition = "bEnabled", ClampMin = 0))
	float FallSpeedGain = 35.0f;

	/** Thickness of a small drop (cm); the healing drop is twice as thick */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tear Drip", meta = (EditCondition = "bEnabled", ClampMin = 0.5))
	float DropSize = 2.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tear Drip", meta = (EditCondition = "bEnabled", ClampMin = 0))
	float DropGlow = 6.0f;

	/** Ring a small drop leaves on the ground (cm across); the healing drop's ring opens to the trait radius */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tear Drip", meta = (EditCondition = "bEnabled", ClampMin = 0))
	float RingSize = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tear Drip", meta = (EditCondition = "bEnabled", ClampMin = 0))
	float RingGlow = 2.5f;
};

DECLARE_DELEGATE_OneParam(FVaelTearLanded, const FVector& /*Where*/);

/**
 *  The heart of a weeping flower: a light inside the model that wanders slowly about (the heart and petal materials
 *  dance with it, same formula, parameters TanzPhase and TanzWeite), a chain of glowing drops sinking from the
 *  flower's tip, a ring of light opening where each lands. Every heal interval one drop is a healing drop: thicker,
 *  brighter, its ring opens to the heal radius, and OnHealLanded tells the plant where it fell.
 */
UCLASS()
class VAEL_API UVaelTearDripComponent : public USceneComponent
{
	GENERATED_BODY()

public:

	UVaelTearDripComponent();

	/** Starts on the model; HealInterval seconds between healing drops, HealRadius their ring */
	void Show(UStaticMeshComponent* InModel, const FVaelTearDrip& InDrip, const FLinearColor& InColor, float HealInterval, float HealRadius);

	/** Light off, drops and rings gone, until the next Show */
	void Stop();

	/** Night and burning make the light stronger: a factor on the light and the drops' glow */
	void SetBrightness(float Factor);

	bool IsShown() const { return Model != nullptr; }

	/** Offset of the dancing heart at a time, in the model's space; the same as the materials compute */
	static FVector DanceOffset(float Time, float Phase, float Reach);

	FVaelTearLanded OnHealLanded;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	struct FFalling
	{
		FVector Where = FVector::ZeroVector;   // world
		float Speed = 0.0f;
		float Age = -1.0f;                     // < 0: free
		bool bHeals = false;
	};

	struct FRing
	{
		FVector Where = FVector::ZeroVector;
		float Age = -1.0f;
		float Size = 0.0f;
		float Life = 1.0f;
	};

	UInstancedStaticMeshComponent* AddPieces(const TCHAR* MeshPath, const TCHAR* MaterialPath, int32 Count);
	void Release(bool bHeals);
	void Land(FFalling& Drop);

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Model;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> HeartLight;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Drops;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Rings;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> DanceMaterials;

	FVaelTearDrip Drip;
	FLinearColor Color = FLinearColor::White;
	TArray<FFalling> Falling;
	TArray<FRing> Lying;
	float Interval = 3.0f;
	float Radius = 100.0f;
	float SinceHeal = 0.0f;
	float Credit = 0.0f;
	float Phase = 0.0f;
	float Brightness = 1.0f;
	float GroundZ = 0.0f;
	int32 NextRing = 0;
};
