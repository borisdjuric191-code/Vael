// Copyright Epic Games, Inc. All Rights Reserved.

#include "Player/VaelPoseFollowerAnimInstance.h"
#include "Animation/AnimNodeBase.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "ReferenceSkeleton.h"
#include "AnimNode_KawaiiPhysics.h"
#include "KawaiiPhysicsCollisionLimits.h"

namespace
{
	const FName PelvisBoneName(TEXT("pelvis"));

	/** Reference pose of a mesh in component space */
	TArray<FTransform> GetReferencePose(const USkeletalMesh* Mesh)
	{
		const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
		const TArray<FTransform>& Local = Skeleton.GetRefBonePose();

		TArray<FTransform> Pose;
		Pose.SetNum(Local.Num());
		for (int32 Bone = 0; Bone < Local.Num(); ++Bone)
		{
			const int32 Parent = Skeleton.GetParentIndex(Bone);
			Pose[Bone] = Parent != INDEX_NONE ? Local[Bone] * Pose[Parent] : Local[Bone];
		}
		return Pose;
	}
}

void FVaelPoseFollowerProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

	const UVaelPoseFollowerAnimInstance* Instance = CastChecked<UVaelPoseFollowerAnimInstance>(InAnimInstance);
	const USkeletalMeshComponent* Source = Instance->GetSource();
	const USkeletalMesh* SourceMesh = Source != nullptr ? Cast<USkeletalMesh>(Source->GetSkinnedAsset()) : nullptr;
	const USkeletalMesh* TargetMesh = Cast<USkeletalMesh>(InAnimInstance->GetSkelMeshComponent()->GetSkinnedAsset());
	if (SourceMesh == nullptr || TargetMesh == nullptr)
	{
		SourceTransforms.Reset();
		return;
	}

	if (MappedSource != SourceMesh || MappedTarget != TargetMesh)
	{
		BuildBoneMap(SourceMesh, TargetMesh);
	}

	SourceTransforms = Source->GetComponentSpaceTransforms();
	Life = Instance->GetLife();
	if (Physics.IsValid())
	{
		if (!bPhysicsReady)
		{
			Physics->OnInitializeAnimInstance(this, InAnimInstance);
			FAnimationInitializeContext Init(this);
			Physics->Initialize_AnyThread(Init);
			bPhysicsReady = true;
		}
		Physics->PreUpdate(InAnimInstance);
	}
}

FVaelPoseFollowerProxy::~FVaelPoseFollowerProxy() = default;

void FVaelPoseFollowerProxy::Update(float DeltaSeconds)
{
	LifeClock += DeltaSeconds;
	if (Physics.IsValid() && bPhysicsReady)
	{
		FAnimationUpdateContext Context(this, DeltaSeconds);
		Physics->Update_AnyThread(Context);
	}
}

void FVaelPoseFollowerProxy::BuildPhysics(const FReferenceSkeleton& TargetSkeleton, const TArray<FTransform>& TargetPose)
{
	Physics.Reset();
	bPhysicsReady = false;
	TArray<FName> Roots;
	for (int32 Bone = 0; Bone < TargetSkeleton.GetNum(); ++Bone)
	{
		const FString Name = TargetSkeleton.GetBoneName(Bone).ToString();
		if (Name.StartsWith(TEXT("mantel_")) && Name.EndsWith(TEXT("_0")))
		{
			Roots.Add(TargetSkeleton.GetBoneName(Bone));
		}
	}
	if (Roots.IsEmpty())
	{
		return;
	}
	Physics = MakeShared<FAnimNode_KawaiiPhysics>();
	FAnimNode_KawaiiPhysics& Node = *Physics;
	Node.RootBone.BoneName = Roots[0];
	for (int32 Index = 1; Index < Roots.Num(); ++Index)
	{
		FKawaiiPhysicsRootBoneSetting Extra;
		Extra.RootBone.BoneName = Roots[Index];
		Node.AdditionalRootBones.Add(Extra);
	}
	// a heavy feather mantle: it hangs, lags behind turns and steps, swings out a little and settles
	Node.PhysicsSettings.Damping = 0.2f;
	Node.PhysicsSettings.Stiffness = 0.12f;
	Node.PhysicsSettings.WorldDampingLocation = 0.8f;
	Node.PhysicsSettings.WorldDampingRotation = 0.8f;
	Node.PhysicsSettings.Radius = 5.0f;
	Node.PhysicsSettings.LimitAngle = 35.0f;
	Node.DummyBoneLength = 18.0f;
	Node.Gravity = FVector(0.0f, 0.0f, -980.0f);
	Node.TeleportDistanceThreshold = 200.0f;
	// capsules along thighs, shins and the hips: from each bone to its child, in the bone's own space
	struct FLimb { const TCHAR* Bone; const TCHAR* Child; float Radius; };
	const FLimb Limbs[] = {
		{ TEXT("thigh_l"), TEXT("calf_l"), 11.0f }, { TEXT("calf_l"), TEXT("foot_l"), 8.0f },
		{ TEXT("thigh_r"), TEXT("calf_r"), 11.0f }, { TEXT("calf_r"), TEXT("foot_r"), 8.0f },
		{ TEXT("pelvis"), TEXT("spine_02"), 16.0f }, { TEXT("spine_02"), TEXT("spine_04"), 15.0f },
	};
	for (const FLimb& Limb : Limbs)
	{
		const int32 Bone = TargetSkeleton.FindBoneIndex(Limb.Bone);
		const int32 Child = TargetSkeleton.FindBoneIndex(Limb.Child);
		if (Bone == INDEX_NONE || Child == INDEX_NONE)
		{
			continue;
		}
		const FVector Along = TargetPose[Bone].InverseTransformPosition(TargetPose[Child].GetTranslation());
		FCapsuleLimit Capsule;
		Capsule.DrivingBone.BoneName = TargetSkeleton.GetBoneName(Bone);
		Capsule.OffsetLocation = Along * 0.5f;
		Capsule.OffsetRotation = FQuat::FindBetweenNormals(FVector::UpVector, Along.GetSafeNormal()).Rotator();
		Capsule.Radius = Limb.Radius;
		Capsule.Length = FMath::Max(Along.Size() - Limb.Radius, 1.0f);
		Node.CapsuleLimits.Add(Capsule);
	}
}

void FVaelPoseFollowerProxy::BuildBoneMap(const USkeletalMesh* SourceMesh, const USkeletalMesh* TargetMesh)
{
	MappedSource = SourceMesh;
	MappedTarget = TargetMesh;

	const FReferenceSkeleton& SourceSkeleton = SourceMesh->GetRefSkeleton();
	const FReferenceSkeleton& TargetSkeleton = TargetMesh->GetRefSkeleton();
	const TArray<FTransform> SourcePose = GetReferencePose(SourceMesh);
	const TArray<FTransform> TargetPose = GetReferencePose(TargetMesh);

	SourceBones.Init(INDEX_NONE, TargetPose.Num());
	BuildPhysics(TargetSkeleton, TargetPose);
	// life: the chest bones that rise with a breath, the finger joints that twitch (base and middle joint), the head
	BreathBones.Reset();
	FingerBones.Reset();
	for (const TCHAR* Name : { TEXT("spine_03"), TEXT("spine_04"), TEXT("spine_05"), TEXT("clavicle_l"), TEXT("clavicle_r") })
	{
		BreathBones.Add(TargetSkeleton.FindBoneIndex(Name));
	}
	int32 Seed = 0;
	for (const TCHAR* Finger : { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") })
	{
		for (const TCHAR* Side : { TEXT("l"), TEXT("r") })
		{
			for (int32 Joint = 1; Joint <= 2; ++Joint)
			{
				const int32 Bone = TargetSkeleton.FindBoneIndex(*FString::Printf(TEXT("%s_0%d_%s"), Finger, Joint, Side));
				if (Bone != INDEX_NONE)
				{
					FingerBones.Add({ Bone, Seed });
				}
			}
			++Seed;
		}
	}
	HeadBone = TargetSkeleton.FindBoneIndex(TEXT("head"));
	RotationOffsets.Init(FQuat::Identity, TargetPose.Num());
	PelvisBone = INDEX_NONE;

	for (int32 Bone = 0; Bone < TargetPose.Num(); ++Bone)
	{
		const FName Name = TargetSkeleton.GetBoneName(Bone);
		const int32 SourceBone = SourceSkeleton.FindBoneIndex(Name);
		if (SourceBone == INDEX_NONE)
		{
			continue;
		}

		SourceBones[Bone] = SourceBone;
		RotationOffsets[Bone] = SourcePose[SourceBone].GetRotation().Inverse() * TargetPose[Bone].GetRotation();

		if (Name == PelvisBoneName)
		{
			PelvisBone = Bone;
			SourcePelvisRest = SourcePose[SourceBone].GetTranslation();
			TargetPelvisRest = TargetPose[Bone].GetTranslation();
			PelvisScale = SourcePelvisRest.Z > UE_KINDA_SMALL_NUMBER ? TargetPelvisRest.Z / SourcePelvisRest.Z : 1.0f;
		}
	}
}

bool FVaelPoseFollowerProxy::Evaluate(FPoseContext& Output)
{
	FCompactPose& Pose = Output.Pose;
	Pose.ResetToRefPose();
	if (SourceTransforms.IsEmpty())
	{
		return true;
	}

	const FBoneContainer& Bones = Pose.GetBoneContainer();
	ComponentSpace.SetNumUninitialized(Pose.GetNumBones(), EAllowShrinking::No);

	// the life layer: an extra turn in the bone's own space (Mannequin bones bend about their Z axis and twist about X),
	// the same in every piece of the set
	const float T = LifeClock;
	const float Breath = Life.X * (0.5f - 0.5f * FMath::Cos(T * 2.0f * PI / 4.2f));
	auto LifeTurn = [&](int32 MeshBone) -> FQuat
	{
		if (Breath > 0.0f && BreathBones.Contains(MeshBone))
		{
			// the chest lifts and the shoulders rise a little
			const bool bShoulder = MeshBone == BreathBones[3] || MeshBone == BreathBones[4];
			return FQuat(FVector::UpVector, FMath::DegreesToRadians(bShoulder ? -1.2f : -0.9f) * Breath);
		}
		if (Life.Y > 0.0f)
		{
			for (const TPair<int32, int32>& Finger : FingerBones)
			{
				if (Finger.Key == MeshBone)
				{
					// now and then a finger curls in a little and lets go: a short pulse every few seconds, per finger its own rhythm
					const float Phase = FMath::Fmod(T * (0.23f + 0.031f * Finger.Value) + 0.37f * Finger.Value, 1.0f);
					const float Pulse = Phase < 0.06f ? FMath::Sin(Phase / 0.06f * PI) : 0.0f;
					return FQuat(FVector::UpVector, FMath::DegreesToRadians(14.0f) * Pulse * Life.Y);
				}
			}
		}
		if (Life.Z > 0.0f && MeshBone == HeadBone)
		{
			const float Look = FMath::Sin(T * 0.37f) * FMath::Sin(T * 0.11f + 1.3f);
			return FQuat(FVector::ForwardVector, FMath::DegreesToRadians(6.0f) * Look * Life.Z);
		}
		return FQuat::Identity;
	};

	for (const FCompactPoseBoneIndex Index : Pose.ForEachBoneIndex())
	{
		const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Index);
		const FTransform ParentSpace = Parent.IsValid() ? ComponentSpace[Parent.GetInt()] : FTransform::Identity;
		FTransform& Bone = ComponentSpace[Index.GetInt()];
		Bone = Pose[Index] * ParentSpace;

		const int32 MeshBone = Bones.MakeMeshPoseIndex(Index).GetInt();
		const int32 SourceBone = SourceBones.IsValidIndex(MeshBone) ? SourceBones[MeshBone] : INDEX_NONE;
		if (!SourceTransforms.IsValidIndex(SourceBone))
		{
			continue;
		}

		const FTransform& Followed = SourceTransforms[SourceBone];
		Bone.SetRotation((Followed.GetRotation() * RotationOffsets[MeshBone] * LifeTurn(MeshBone)).GetNormalized());
		if (MeshBone == PelvisBone)
		{
			Bone.SetTranslation(TargetPelvisRest + (Followed.GetTranslation() - SourcePelvisRest) * PelvisScale);
		}
		Pose[Index] = Bone.GetRelativeTransform(ParentSpace);
	}

	// the swinging chains on top, in component space
	if (Physics.IsValid() && bPhysicsReady)
	{
		if (PhysicsBoneSerial != Bones.GetSerialNumber())
		{
			FAnimationCacheBonesContext Cache(this);
			Physics->CacheBones_AnyThread(Cache);
			PhysicsBoneSerial = Bones.GetSerialNumber();
		}
		if (Physics->IsValidToEvaluate(Bones.GetSkeletonAsset(), Bones))
		{
			FComponentSpacePoseContext Space(this);
			Space.Pose.InitPose(Pose);
			PhysicsOut.Reset();
			Physics->EvaluateSkeletalControl_AnyThread(Space, PhysicsOut);
			if (!PhysicsOut.IsEmpty())
			{
				PhysicsOut.Sort(FCompareBoneTransformIndex());
				Space.Pose.LocalBlendCSBoneTransforms(PhysicsOut, 1.0f);
				FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(Space.Pose), Pose);
			}
		}
	}
	return true;
}
