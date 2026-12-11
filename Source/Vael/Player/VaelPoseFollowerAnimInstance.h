// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "BoneIndices.h"
#include "BonePose.h"
#include "VaelPoseFollowerAnimInstance.generated.h"

class USkeletalMeshComponent;

/** Worker side of UVaelPoseFollowerAnimInstance: turns the pose of the source into a pose of this mesh */
struct FVaelPoseFollowerProxy : public FAnimInstanceProxy
{
	FVaelPoseFollowerProxy() = default;
	explicit FVaelPoseFollowerProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:

	/** Matches the bones of both meshes by name and stores what lies between their reference poses */
	void BuildBoneMap(const USkeletalMesh* SourceMesh, const USkeletalMesh* TargetMesh);

	/** The meshes the bone map was made for */
	TWeakObjectPtr<const USkeletalMesh> MappedSource;
	TWeakObjectPtr<const USkeletalMesh> MappedTarget;

	/** Per bone of this mesh: its bone on the source (INDEX_NONE: it keeps its place, like the corrective bones of a MetaHuman) */
	TArray<int32> SourceBones;

	/** Per bone of this mesh: turns a component space rotation of the source bone into one of this bone */
	TArray<FQuat> RotationOffsets;

	/** Pelvis of this mesh, the only bone that takes over movement; its rest place on both meshes and how they scale */
	int32 PelvisBone = INDEX_NONE;
	FVector SourcePelvisRest = FVector::ZeroVector;
	FVector TargetPelvisRest = FVector::ZeroVector;
	float PelvisScale = 1.0f;

	/** Component space pose of the source this frame */
	TArray<FTransform> SourceTransforms;

	/** Scratch space of Evaluate */
	TArray<FTransform> ComponentSpace;

	/** The swinging chains of this mesh (bones mantel_<column>_<n>, which the source does not have): simulated by a KawaiiPhysics
	 *  node, with gravity, inertia of the movement and capsules round the legs and hips so the mantle cannot pass through them
	 *  (Kreaturenfabrik 2, 11.12.2026) */
	TSharedPtr<struct FAnimNode_KawaiiPhysics> Physics;
	bool bPhysicsReady = false;
	uint16 PhysicsBoneSerial = 0;
	TArray<FBoneTransform> PhysicsOut;
	/** Sets the node up for this mesh: chain roots and leg capsules from its reference pose */
	void BuildPhysics(const FReferenceSkeleton& TargetSkeleton, const TArray<FTransform>& TargetPose);

	/** Life on top of the followed pose (breathing, finger twitches, small head turns): same clock and seeds in every piece of
	 *  a set, so the pieces stay together */
	float LifeClock = 0.0f;
	TArray<int32> BreathBones;
	TArray<TPair<int32, int32>> FingerBones;
	int32 HeadBone = INDEX_NONE;
public:
	virtual void Update(float DeltaSeconds) override;
	virtual ~FVaelPoseFollowerProxy() override;
	/** How strongly the life layer works (0 = off): breathing, finger twitches, head */
	FVector Life = FVector(1.0f, 1.0f, 1.0f);
};

/**
 * Lets a mesh on another skeleton follow a hidden source mesh bone by bone, by name and without an animation blueprint.
 * The new human bodies (MetaHuman) follow the mage's mesh this way, so its animations, cast gestures and sockets stay as they are.
 * Rotations are carried over in component space, bone lengths stay those of the body.
 */
UCLASS(Transient, NotBlueprintable)
class UVaelPoseFollowerAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:

	/** How strongly breathing, finger twitches and small head turns play over the followed pose (0 = none) */
	void SetLife(const FVector& InLife) { Life = InLife; }
	FVector GetLife() const { return Life; }

	/** Sets the mesh to follow */
	void SetSource(USkeletalMeshComponent* InSource) { Source = InSource; }

	const USkeletalMeshComponent* GetSource() const { return Source.Get(); }

protected:

	//~Begin UAnimInstance
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FVaelPoseFollowerProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override { delete static_cast<FVaelPoseFollowerProxy*>(InProxy); }
	//~End UAnimInstance

private:

	UPROPERTY(Transient)
	TWeakObjectPtr<USkeletalMeshComponent> Source;

	FVector Life = FVector(1.0f, 1.0f, 1.0f);
};
