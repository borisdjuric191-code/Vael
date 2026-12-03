// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "VaelWolkenwolle.generated.h"

class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
class UVaelCloudCardsComponent;

/**
 *  Wool of living cloud (Grollhetzer, Boris 2026-12-03): small dense puffs of dark cloud sit on the bones of its body,
 *  made of the same cloud cards as the mage's steam (UVaelCloudCardsComponent) but near-black and small. They are not
 *  part of the skinned mesh, so nothing can tear when it moves.
 *  Shed() tears puffs off: they shoot up into the sky and gather high above it into a thundercloud that grows with
 *  every puff (like little thunderclouds summoned upwards). The wool grows back slowly; less wool means more of the
 *  glowing bones show, and GetWool() lets the owner make its leaps lower.
 */
UCLASS()
class UVaelWolkenwolleComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UVaelWolkenwolleComponent();

	/**
	 *  Lays the wool on the bones of the mesh: per bone the number of puffs, the radius of the body around it (cm,
	 *  at the mesh's own size) and the size of a puff (cm)
	 */
	struct FWollKnochen
	{
		FName Bone;
		int32 Puffs = 6;
		float Radius = 20.0f;
		float PuffSize = 34.0f;
	};
	void Init(USkeletalMeshComponent* InMesh, const TArray<FWollKnochen>& Bones, const FLinearColor& Color);

	/** Tears off this many puffs (the outermost first); they shoot upwards with the owner's speed added */
	void Shed(int32 Count, const FVector& Push = FVector::ZeroVector);

	/** Share of the wool still on the body, 0..1 */
	float GetWool() const;

	/** Puffs gathered in the thundercloud above it (each adds to it) */
	int32 GetStormPuffs() const { return Storm.Num(); }

	/** Where the thundercloud hangs (world) */
	FVector GetStormCenter() const { return StormCenter; }

	/** The body has died: all the wool lifts off at once */
	void ReleaseAll();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Seconds until one shed puff has grown back */
	float RegrowSeconds = 6.0f;
	/** How high above it the thundercloud gathers (cm) */
	float StormHeight = 380.0f;
	/** Seconds a puff of the thundercloud lasts before it thins away */
	float StormLife = 22.0f;
	/** Seconds between two small wisps the wind plucks off the wool (at random up to twice as long) */
	float FetzenTakt = 0.9f;

private:
	struct FPuff
	{
		FName Bone;
		FVector Local = FVector::ZeroVector;   // offset in the bone's frame (cm, mesh scale 1)
		float Size = 30.0f;
		float Phase = 0.0f;
		bool bOn = true;
		float Back = 0.0f;                     // regrowing: 0 bare .. 1 grown
		int32 Card = INDEX_NONE;
		FVector Place = FVector::ZeroVector;   // where it hangs now (world): it trails its bone on a soft spring
		FVector Velocity = FVector::ZeroVector;
		float Spring = 60.0f;
		bool bPlaced = false;
	};
	/** A small wisp plucked off the wool by the wind: drifts away and thins out */
	struct FFetzen
	{
		FVector Place = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		float Size = 10.0f;
		float Age = 0.0f;
		float Life = 1.6f;
		int32 Card = INDEX_NONE;
	};
	struct FFree
	{
		FVector Place = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		float Size = 30.0f;
		float Age = 0.0f;
		int32 Card = INDEX_NONE;
		bool bInStorm = false;
		FVector StormOffset = FVector::ZeroVector;
	};

	static int32 TakeCard(UVaelCloudCardsComponent* Into, TArray<int32>& Spare, const FVector& World, float Size, float Solid);
	FVector PuffWorld(const FPuff& Puff) const;

	TArray<FPuff> Puffs;
	TArray<FFree> Flying;
	TArray<FFree> Storm;
	TArray<FFetzen> Fetzen;
	float FetzenClock = 1.0f;
	FVector OwnerVelocity = FVector::ZeroVector;
	FVector LastOwnerPlace = FVector::ZeroVector;
	TArray<int32> SpareCards;
	TArray<int32> SpareStormCards;
	FVector StormCenter = FVector::ZeroVector;
	float RegrowClock = 0.0f;
	float Time = 0.0f;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<UVaelCloudCardsComponent> Cards;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> StormMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UVaelCloudCardsComponent> StormCards;
};
