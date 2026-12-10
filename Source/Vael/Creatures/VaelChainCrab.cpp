// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelChainCrab.h"
#include "AnimationRuntime.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Creatures/VaelLegIKComponent.h"
#include "Engine/SkinnedAsset.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Magic/VaelDebrisBurst.h"
#include "Magic/VaelLightningBolt.h"
#include "Player/VaelCharacter.h"
#include "World/VaelRegion.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"
#include "Vael.h"

#define LOCTEXT_NAMESPACE "VaelChainCrab"

namespace
{
	/** Turquoise of the mother-of-pearl in the sockets */
	const FLinearColor CrabSocketColor(0.35f, 1.0f, 0.9f);

	/** Pale violet-white of its lightning */
	const FLinearColor CrabLightningColor(0.75f, 0.85f, 1.0f);

	/** Bones of the rig (Tools/Kreaturenfabrik/blender/vael_mulden_knochen.py) */
	const FName CrabClawBig(TEXT("claw_big"));
	const FName CrabClawSmall(TEXT("claw_small"));
	const FName CrabEyeL(TEXT("eye_L"));
	const FName CrabEyeR(TEXT("eye_R"));

	/** Arm bones (Tools/Kreaturenfabrik/blender/vael_scheren_knochen.py): hand turns about the shoulder, finger about its joint */
	const FName CrabHead(TEXT("head"));
	const FName CrabHand[2] = { FName(TEXT("hand_big")), FName(TEXT("hand_small")) };
	const FName CrabFinger[2] = { FName(TEXT("finger_big")), FName(TEXT("finger_small")) };
	const FName CrabClaw[2] = { FName(TEXT("claw_big")), FName(TEXT("claw_small")) };

	/** Back of the shell above the middle of the actor (cm): the spiked back of a wheel rolls on it */
	constexpr float CrabBackHeight = 12.0f;

	/** Pulled in, the eye stalks keep this share of their size */
	constexpr float CrabEyeIn = 0.2f;

	/** The "Klack": a short, hard knock of stone on stone, made in code until the sound bible gets real recordings */
	constexpr int32 CrabSampleRate = 22050;

	const TArray<uint8>& GetCrabKlackSamples()
	{
		static const TArray<uint8> Bytes = []()
		{
			const int32 NumSamples = FMath::RoundToInt(CrabSampleRate * 0.075f);
			TArray<uint8> Out;
			Out.SetNumZeroed(NumSamples * sizeof(int16));
			int16* Samples = reinterpret_cast<int16*>(Out.GetData());
			FRandomStream Random(11);
			for (int32 Index = 0; Index < NumSamples; ++Index)
			{
				const float Time = static_cast<float>(Index) / CrabSampleRate;
				// A sharp hard click on top of a short hollow knock
				const float Click = FMath::Exp(-Time * 260.0f) * Random.FRandRange(-1.0f, 1.0f);
				const float Knock = FMath::Exp(-Time * 70.0f) * (FMath::Sin(UE_TWO_PI * 880.0f * Time) * 0.6f + FMath::Sin(UE_TWO_PI * 1460.0f * Time) * 0.4f);
				const float Value = (Click * 0.55f + Knock * 0.75f) * FMath::Min(Time * 6000.0f, 1.0f);
				Samples[Index] = static_cast<int16>(FMath::Clamp(Value, -1.0f, 1.0f) * 30000.0f);
			}
			return Out;
		}();
		return Bytes;
	}

	/** Ground below a spot, or the spot itself */
	FVector GroundBelow(const UWorld* World, const FVector& Spot)
	{
		FVector Ground;
		return AVaelCreature::FindGround(World, Spot + FVector(0.0f, 0.0f, 120.0f), Ground) ? Ground : Spot;
	}

	/** Rotation that turns the local axes (X along LocalX, Y towards LocalY) onto the world axes */
	FQuat TurnAxes(const FVector& LocalX, const FVector& LocalY, const FVector& WorldX, const FVector& WorldY)
	{
		return FRotationMatrix::MakeFromXY(WorldX, WorldY).ToQuat() * FRotationMatrix::MakeFromXY(LocalX, LocalY).ToQuat().Inverse();
	}
}

UVaelChainCrabData::UVaelChainCrabData()
{
	DisplayName = LOCTEXT("ChainCrab", "Kettenkrabbe");
	KindId = TEXT("Kettenkrabbe");
	CreatureClass = AVaelChainCrab::StaticClass();
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Kueste/Kettenkrabbe/SK_Kettenkrabbe.SK_Kettenkrabbe")));
	MaxHealth = 16.0f;
	MoveSpeed = 430.0f;
	CollisionRadius = 24.0f;
	CollisionHalfHeight = 14.0f;
	ElementMultipliers.Add(EVaelElement::Water, 1.5f);
	ElementMultipliers.Add(EVaelElement::Air, 0.5f);
	AggroRange = 1800.0f;
	KnockbackMultiplier = 1.4f;
	BodyColor = FLinearColor(0.12f, 0.13f, 0.14f);
	HealthOrbChance = 0.06f;
	ManaOrbChance = 0.08f;
}

AVaelChainCrab::AVaelChainCrab()
{
	CorpseDuration = 0.8f;
}

TSubclassOf<UVaelCreatureData> AVaelChainCrab::GetDefaultDataClass() const
{
	return UVaelChainCrabData::StaticClass();
}

void AVaelChainCrab::BeginPlay()
{
	Super::BeginPlay();

	SwayPhase = FMath::FRandRange(0.0f, UE_TWO_PI);
	PinchCooldown = FMath::FRandRange(0.3f, 1.0f);

	KlackAttenuation = NewObject<USoundAttenuation>(this);
	KlackAttenuation->Attenuation.bAttenuate = true;
	KlackAttenuation->Attenuation.AttenuationShapeExtents = FVector(500.0f);
	KlackAttenuation->Attenuation.FalloffDistance = 3500.0f;
}

EVaelCrabForm AVaelChainCrab::ParseForm(const FString& Name)
{
	const FString Lower = Name.ToLower();
	if (Lower.StartsWith(TEXT("tu")) || Lower.StartsWith(TEXT("tow"))) return EVaelCrabForm::Tower;
	if (Lower.StartsWith(TEXT("pe")) || Lower.StartsWith(TEXT("wh"))) return EVaelCrabForm::Whip;
	if (Lower.StartsWith(TEXT("sc")) || Lower.StartsWith(TEXT("wa"))) return EVaelCrabForm::Wall;
	if (Lower.StartsWith(TEXT("ra")) || Lower.StartsWith(TEXT("ro"))) return EVaelCrabForm::Roller;
	if (Lower.StartsWith(TEXT("fa")) || Lower.StartsWith(TEXT("ca")) || Lower.StartsWith(TEXT("ri"))) return EVaelCrabForm::Cage;
	return EVaelCrabForm::None;
}

FVector AVaelChainCrab::RestLocal(FName Bone) const
{
	if (const FVector* Found = RestCache.Find(Bone))
	{
		return *Found;
	}
	const UPoseableMeshComponent* FactoryPose = GetFactoryMesh();
	const USkinnedAsset* Asset = FactoryPose != nullptr ? FactoryPose->GetSkinnedAsset() : nullptr;
	if (Asset == nullptr)
	{
		return FVector::ZeroVector;
	}
	const FReferenceSkeleton& Skeleton = Asset->GetRefSkeleton();
	const int32 Index = Skeleton.FindBoneIndex(Bone);
	const FVector Local = Index == INDEX_NONE ? FVector::ZeroVector
		: FactoryPose->GetRelativeTransform().TransformPosition(FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Index).GetLocation());
	RestCache.Add(Bone, Local);
	return Local;
}

// ---------------------------------------------------------------- swarm

AVaelChainCrab* AVaelChainCrab::GetLeader() const
{
	// The leader of a swarm is its living crab with the lowest id; every crab finds the same one
	AVaelChainCrab* Leader = nullptr;
	for (TActorIterator<AVaelChainCrab> It(GetWorld()); It; ++It)
	{
		if (It->SwarmId == SwarmId && !It->IsDead() && (Leader == nullptr || It->GetUniqueID() < Leader->GetUniqueID()))
		{
			Leader = *It;
		}
	}
	return Leader;
}

void AVaelChainCrab::GatherSwarm(TArray<AVaelChainCrab*>& OutMembers) const
{
	OutMembers.Reset();
	for (TActorIterator<AVaelChainCrab> It(GetWorld()); It; ++It)
	{
		if (It->SwarmId == SwarmId && !It->IsDead())
		{
			OutMembers.Add(*It);
		}
	}
}

AVaelChainCrab* AVaelChainCrab::GetMember(int32 Index) const
{
	if (!Members.IsValidIndex(Index))
	{
		return nullptr;
	}
	AVaelChainCrab* Crab = Members[Index].Get();
	return Crab != nullptr && !Crab->IsDead() && Crab->LeaderOfShape.Get() == this ? Crab : nullptr;
}

bool AVaelChainCrab::IsMemberReady(int32 Index) const
{
	const AVaelChainCrab* Crab = GetMember(Index);
	if (Crab == nullptr)
	{
		return true;
	}
	switch (Crab->ChainState)
	{
	case EVaelChainCrabState::Base:
	case EVaelChainCrabState::Anchor:
	case EVaelChainCrabState::Seated:
	case EVaelChainCrabState::Linked:
		return true;
	case EVaelChainCrabState::Jumping:
		return Crab->JumpClock / GetData<UVaelChainCrabData>()->JumpTime >= GetData<UVaelChainCrabData>()->JumpOverlap;
	default:
		return false;
	}
}

void AVaelChainCrab::ForceForm(EVaelCrabForm InForm)
{
	AVaelChainCrab* Leader = GetLeader();
	if (Leader == nullptr || InForm == EVaelCrabForm::None)
	{
		return;
	}
	TArray<AVaelChainCrab*> Swarm;
	GatherSwarm(Swarm);
	for (AVaelChainCrab* Crab : Swarm)
	{
		if (Crab->Form != EVaelCrabForm::None)
		{
			Crab->BreakForm();
		}
	}
	Leader->GroupCooldown = Leader->GetData<UVaelChainCrabData>()->ShapeStagger;
	Leader->StartForm(InForm, Leader->FindTarget(5000.0f));
}

void AVaelChainCrab::GetRegionForms(TArray<EVaelCrabForm>& OutForms) const
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	OutForms.Reset();
	const AVaelRegion* Region = AVaelRegion::GetRegionAt(GetWorld(), GetActorLocation());
	const FString Name = Region != nullptr ? Region->GetRegionName().ToString() : FString();
	for (const FVaelCrabRegionForms& Entry : Data->RegionForms)
	{
		if (!Entry.Region.IsEmpty() && Name.Contains(Entry.Region))
		{
			OutForms = Entry.Forms;
			break;
		}
	}
	if (OutForms.IsEmpty())
	{
		OutForms = { EVaelCrabForm::Tower, EVaelCrabForm::Whip, EVaelCrabForm::Roller, EVaelCrabForm::Cage };
	}
	for (const EVaelCrabForm Extra : Data->FormsEverywhere)
	{
		OutForms.AddUnique(Extra);
	}
}

EVaelCrabForm AVaelChainCrab::ChooseForm(float Distance, int32 Free, const TArray<EVaelCrabForm>& Standing, float Hurt) const
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	TArray<EVaelCrabForm> Pool;
	GetRegionForms(Pool);
	bool bAttackUp = false;
	for (const EVaelCrabForm Up : Standing)
	{
		bAttackUp |= Up != EVaelCrabForm::Wall;
	}
	const bool bCoverUp = Standing.Contains(EVaelCrabForm::Wall);

	TArray<TPair<EVaelCrabForm, float>, TInlineAllocator<6>> Options;
	float Total = 0.0f;
	for (const EVaelCrabForm Option : Pool)
	{
		// What the distance allows: the ring closes round a player right by it, the whip swings near, the wheel needs a run-up
		bool bFits = true;
		float Weight = 1.0f;
		switch (Option)
		{
		case EVaelCrabForm::Cage: bFits = Distance < Data->CageRange * 2.0f && Free >= Data->MinFormCrabs; Weight = 1.6f; break;
		case EVaelCrabForm::Whip: bFits = Distance < 900.0f; Weight = 1.4f; break;
		case EVaelCrabForm::Roller: bFits = Distance > 450.0f; break;
		case EVaelCrabForm::Tower: Weight = Distance > 900.0f ? 1.6f : 1.0f; break;   // its lightning reaches the far ones
		default: break;
		}
		if (!bFits)
		{
			continue;
		}
		if (Option == EVaelCrabForm::Wall)
		{
			// Covering: when the swarm bleeds, and beside a shape that attacks
			Weight *= 0.5f + 2.5f * Hurt + (bAttackUp ? 1.5f : 0.0f);
		}
		else if (bCoverUp)
		{
			Weight *= 2.0f;
		}
		if (Standing.Contains(Option))
		{
			Weight *= 0.15f;
		}
		if (Option == LastForm)
		{
			Weight *= 0.5f;
		}
		Options.Emplace(Option, Weight);
		Total += Weight;
	}
	if (Options.IsEmpty())
	{
		return Pool.Contains(EVaelCrabForm::Wall) ? EVaelCrabForm::Wall : Pool[0];
	}
	float Roll = FMath::FRand() * Total;
	for (const TPair<EVaelCrabForm, float>& Option : Options)
	{
		Roll -= Option.Value;
		if (Roll <= 0.0f)
		{
			return Option.Key;
		}
	}
	return Options.Last().Key;
}

void AVaelChainCrab::StartForm(EVaelCrabForm InForm, const AActor* Target, int32 MaxCount)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	TArray<AVaelChainCrab*> Free;
	GatherSwarm(Free);
	Free.RemoveAll([](const AVaelChainCrab* Crab) { return Crab->ChainState != EVaelChainCrabState::Loose; });
	if (Free.Num() < Data->MinFormCrabs)
	{
		return;
	}

	FVector Middle = FVector::ZeroVector;
	for (const AVaelChainCrab* Crab : Free)
	{
		Middle += Crab->GetActorLocation();
	}
	Middle /= Free.Num();
	const FVector Goal = Target != nullptr ? Target->GetActorLocation() : Middle + GetActorForwardVector() * 600.0f;
	FVector Toward = (Goal - Middle).GetSafeNormal2D();
	if (Toward.IsNearlyZero())
	{
		Toward = GetActorForwardVector().GetSafeNormal2D();
	}

	// The first crab of the shape: the tower's bottom in the middle of the swarm, the whip's holder nearest the players
	AVaelChainCrab* First = Free[0];
	for (AVaelChainCrab* Crab : Free)
	{
		const FVector Pivot = InForm == EVaelCrabForm::Whip ? Goal : Middle;
		if (FVector::DistSquared2D(Crab->GetActorLocation(), Pivot) < FVector::DistSquared2D(First->GetActorLocation(), Pivot))
		{
			First = Crab;
		}
	}

	const int32 Count = FMath::Min3(Free.Num(), GetFormSize(InForm), MaxCount > 0 ? FMath::Max(MaxCount, Data->MinFormCrabs) : MAX_int32);
	Form = InForm;
	FormTarget = const_cast<AActor*>(Target);
	FormDirection = Toward;
	FormCenter = GroundBelow(GetWorld(), InForm == EVaelCrabForm::Cage ? Goal : Middle + (InForm == EVaelCrabForm::Wall ? Toward * 120.0f : FVector::ZeroVector));
	FormClock = 0.0f;
	FormDamage = 0.0f;
	bFormUp = false;
	Pull = 0.0f;
	bPulledKlack = false;
	ChainPoints.Reset();
	ChainPrevious.Reset();
	// Whip: one link is a crab with both arms stretched out, from the small claw to the big one, plus the room where two claws cross
	ChainLink = FMath::Max(FVector::Dist(GetGrip(true, 1.0f), GetGrip(false, 1.0f)) + Data->WhipGap, 4.0f);
	SwingClock = -1.0f;
	SwingCooldown = 0.6f;
	RollAngle = 0.0f;
	RollVelocity = 0.0f;
	RollLean = 0.0f;
	RollHitCooldown = 0.0f;
	ThornClock = 0.0f;

	// Order: tower, whip and wheel by the way from the first crab; wall along the wall, ring around its middle
	const FVector Tangent = FVector::CrossProduct(FVector::UpVector, Toward);
	if (InForm == EVaelCrabForm::Wall || InForm == EVaelCrabForm::Cage)
	{
		const FVector Pivot = FormCenter;
		Free.Sort([&](const AVaelChainCrab& A, const AVaelChainCrab& B)
		{
			const FVector OffA = A.GetActorLocation() - Pivot, OffB = B.GetActorLocation() - Pivot;
			if (InForm == EVaelCrabForm::Wall)
			{
				return FVector::DotProduct(OffA, Tangent) < FVector::DotProduct(OffB, Tangent);
			}
			return FMath::Atan2(OffA.Y, OffA.X) < FMath::Atan2(OffB.Y, OffB.X);
		});
	}
	else
	{
		Free.Remove(First);
		Free.Sort([First](const AVaelChainCrab& A, const AVaelChainCrab& B)
		{
			return FVector::DistSquared2D(A.GetActorLocation(), First->GetActorLocation()) < FVector::DistSquared2D(B.GetActorLocation(), First->GetActorLocation());
		});
		Free.Insert(First, 0);
	}
	Free.SetNum(Count);

	Members.Reset();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		AVaelChainCrab* Crab = Free[Index];
		Crab->FormIndex = Index;
		Crab->LeaderOfShape = this;
		Crab->Below = InForm == EVaelCrabForm::Tower && Index > 0 ? Free[Index - 1] : nullptr;
		// Placed after what it stands on: the crab below, or the leader that moves the shape
		AActor* Before = Crab->Below.IsValid() ? Crab->Below.Get() : (InForm != EVaelCrabForm::Tower && Crab != this ? this : nullptr);
		if (Before != nullptr)
		{
			Crab->AddTickPrerequisiteActor(Before);
			Crab->TickAfter = Before;
		}
		Crab->ApproachClock = 0.0f;
		Crab->JumpClock = 0.0f;
		Crab->Bump = 0.0f;
		Crab->SeatSag = 0.0f;
		Crab->BumpVelocity = 0.0f;
		Crab->bPrecisionLogged = false;
		Crab->WorstSeat = 0.0f;
		Crab->YawJitter = InForm == EVaelCrabForm::Tower && Index > 0 ? FMath::FRandRange(-6.0f, 6.0f) + (Data->bTowerTurnsHalf ? 180.0f : 0.0f) : 0.0f;
		Crab->ChainState = EVaelChainCrabState::Approach;
		if (Index == 0 && InForm == EVaelCrabForm::Tower)
		{
			Crab->ChainState = EVaelChainCrabState::Base;
			Crab->GetCharacterMovement()->StopMovementImmediately();
			Crab->FaceTowards(Goal);
		}
		if (Index == 0 && InForm == EVaelCrabForm::Whip)
		{
			// The holder stays on the ground and free, it only stretches out the big claw that holds the chain
			Crab->ChainState = EVaelChainCrabState::Anchor;
			Crab->ArmReachTarget = 1.0f;
			Crab->SnapClaws(true, false);
		}
		Members.Add(Crab);
	}

	// Ring around a player: as wide as the crabs reach around, never so tight that it squeezes the player
	FormRadius = FMath::Max(Count * (InForm == EVaelCrabForm::Cage ? Data->CageSpacing : Data->HookSpacing) / UE_TWO_PI, 54.0f);

	static const TCHAR* Names[] = { TEXT("-"), TEXT("Turm"), TEXT("Peitsche"), TEXT("Schildwall"), TEXT("Rollring"), TEXT("Ring um den Spieler") };
	UE_LOG(LogVael, Log, TEXT("Kettenkrabben: %s aus %d beginnt bei %s, Ziel %s bei %s"), Names[static_cast<int32>(InForm)], Count, *FormCenter.ToCompactString(), *GetNameSafe(Target), Target != nullptr ? *Target->GetActorLocation().ToCompactString() : TEXT("-"));
}

void AVaelChainCrab::BreakForm()
{
	const FVector Middle = FormCenter;
	for (const TWeakObjectPtr<AVaelChainCrab>& Weak : Members)
	{
		AVaelChainCrab* Crab = Weak.Get();
		if (Crab != nullptr && Crab->LeaderOfShape.Get() == this && !Crab->IsDead())
		{
			Crab->FallOff(Crab->GetActorLocation() - Middle);
		}
	}
	static const TCHAR* Names[] = { TEXT("-"), TEXT("Turm"), TEXT("Peitsche"), TEXT("Schildwall"), TEXT("Rollring"), TEXT("Ring um den Spieler") };
	const AActor* Target = FormTarget.Get();
	UE_LOG(LogVael, Log, TEXT("Kettenkrabben: %s zerfällt (Ziel %.0f cm von der Mitte)"), Names[static_cast<int32>(Form)], Target != nullptr ? FVector::Dist2D(Target->GetActorLocation(), FormCenter) : -1.0f);
	LastForm = Form;
	Form = EVaelCrabForm::None;
	Members.Reset();
	ChainPoints.Reset();
	ChainPrevious.Reset();
	bFormUp = false;
	// The next new shape of the swarm waits while these lie dazed
	if (AVaelChainCrab* Leader = GetLeader())
	{
		Leader->GroupCooldown = FMath::Max(Leader->GroupCooldown, GetData<UVaelChainCrabData>()->FormCooldown);
		Leader->LastForm = LastForm;
	}
}

void AVaelChainCrab::UpdateSwarm(float DeltaSeconds)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	GroupCooldown -= DeltaSeconds;
	if (GroupCooldown > 0.0f)
	{
		return;
	}
	float Distance = 0.0f;
	const AActor* Target = FindTarget(Data->FormRange * GetTimeOfDayAwareness(), &Distance);
	if (Target == nullptr)
	{
		return;
	}

	// More crabs, more shapes at once: one for every CrabsPerShape of the swarm
	TArray<AVaelChainCrab*> Swarm;
	GatherSwarm(Swarm);
	SwarmPeak = FMath::Max(SwarmPeak, Swarm.Num());
	TArray<EVaelCrabForm> Standing;
	int32 Free = 0;
	float Health = 0.0f;
	float MaxHealth = 0.0f;
	AVaelChainCrab* Builder = nullptr;
	for (AVaelChainCrab* Crab : Swarm)
	{
		if (Crab->Form != EVaelCrabForm::None)
		{
			Standing.Add(Crab->Form);
		}
		Health += Crab->GetHealth();
		MaxHealth += Crab->GetMaxHealth();
		if (Crab->ChainState == EVaelChainCrabState::Loose)
		{
			++Free;
			// The new shape belongs to a free crab that holds none yet, the nearest to the players
			if (Crab->Form == EVaelCrabForm::None && (Builder == nullptr
				|| FVector::DistSquared2D(Crab->GetActorLocation(), Target->GetActorLocation()) < FVector::DistSquared2D(Builder->GetActorLocation(), Target->GetActorLocation())))
			{
				Builder = Crab;
			}
		}
	}
	const int32 Allowed = FMath::Clamp(Swarm.Num() / FMath::Max(Data->CrabsPerShape, 2), 1, Data->MaxShapes);
	if (Standing.Num() >= Allowed || Free < Data->MinFormCrabs || Builder == nullptr)
	{
		return;
	}
	// Hurt: lost crabs and wounds of the living ones
	const float Average = Swarm.Num() > 0 ? MaxHealth / Swarm.Num() : 1.0f;
	const float Hurt = FMath::Clamp(1.0f - Health / FMath::Max(SwarmPeak * Average, 1.0f), 0.0f, 1.0f);
	const EVaelCrabForm Next = ChooseForm(Distance, Free, Standing, Hurt);
	// Leaves enough free crabs for the shapes still to come
	const int32 StillToCome = Allowed - Standing.Num() - 1;
	Builder->StartForm(Next, Target, StillToCome > 0 ? Free - StillToCome * Data->MinFormCrabs : 0);
	LastForm = Next;
	GroupCooldown = Data->ShapeStagger;
}

void AVaelChainCrab::UpdateShape(float DeltaSeconds)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();

	// The shape holds while its crabs live; the whip needs its holder, the others at least two
	int32 Alive = 0;
	bool bAllIn = true;
	for (int32 Index = 0; Index < Members.Num(); ++Index)
	{
		const AVaelChainCrab* Crab = GetMember(Index);
		if (Crab == nullptr)
		{
			continue;
		}
		++Alive;
		if (Crab->ChainState == EVaelChainCrabState::Approach || Crab->ChainState == EVaelChainCrabState::Jumping || Crab->ChainState == EVaelChainCrabState::Loose)
		{
			bAllIn = false;
		}
	}
	if (Alive < 2 || (Form == EVaelCrabForm::Whip && GetMember(0) == nullptr) || (Form == EVaelCrabForm::Tower && GetMember(0) == nullptr))
	{
		BreakForm();
		return;
	}

	FormClock += DeltaSeconds;
	if (bAllIn && !bFormUp)
	{
		bFormUp = true;
		FormClock = 0.0f;
		UE_LOG(LogVael, Log, TEXT("Kettenkrabben: Form steht (%d Krabben)"), Alive);
	}

	float Duration = 12.0f;
	switch (Form)
	{
	case EVaelCrabForm::Tower: Duration = Data->TowerDuration; break;
	case EVaelCrabForm::Whip: UpdateWhip(DeltaSeconds); Duration = Data->WhipDuration; break;
	case EVaelCrabForm::Wall: UpdatePull(DeltaSeconds); UpdateWall(DeltaSeconds); Duration = Data->WallDuration; break;
	case EVaelCrabForm::Roller: UpdatePull(DeltaSeconds); UpdateRoller(DeltaSeconds); Duration = Data->RollDuration; break;
	case EVaelCrabForm::Cage: UpdatePull(DeltaSeconds); UpdateCage(DeltaSeconds); Duration = Data->CageDuration; break;
	default: break;
	}
	if (Form != EVaelCrabForm::None && ((bFormUp && FormClock > Duration) || (!bFormUp && FormClock > 12.0f)))
	{
		BreakForm();
	}
}

float AVaelChainCrab::GetHookSpacing() const
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	return Data->HookSpacing * FMath::Lerp(Data->LooseSpacingScale, 1.0f, FMath::InterpEaseInOut(0.0f, 1.0f, Pull, 2.0f));
}

float AVaelChainCrab::GetWheelRadius() const
{
	// Spacing of the crabs on the rim so that a full wheel has the set diameter over the backs
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	const float FullRadius = FMath::Max(Data->WheelDiameter * 0.5f - CrabBackHeight, 20.0f);
	const float Spacing = UE_TWO_PI * FullRadius / FMath::Max(Data->MaxWheelCrabs, 2);
	return Members.Num() * Spacing / UE_TWO_PI * GetHookSpacing() / FMath::Max(Data->HookSpacing, 1.0f);
}

int32 AVaelChainCrab::GetFormSize(EVaelCrabForm InForm) const
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	switch (InForm)
	{
	case EVaelCrabForm::Wall: return Data->WallColumns * Data->WallRows;
	case EVaelCrabForm::Roller: return Data->MaxWheelCrabs;
	case EVaelCrabForm::Cage: return Data->MaxCageCrabs;
	default: return Data->MaxFormCrabs;
	}
}

void AVaelChainCrab::UpdatePull(float DeltaSeconds)
{
	if (!bFormUp)
	{
		return;
	}
	// All hooked in: they pull together into one piece, with one hard klack at the end
	Pull = FMath::Min(Pull + DeltaSeconds / GetData<UVaelChainCrabData>()->PullTime, 1.0f);
	if (Pull >= 1.0f && !bPulledKlack)
	{
		bPulledKlack = true;
		for (int32 Index = 0; Index < Members.Num(); ++Index)
		{
			if (AVaelChainCrab* Crab = GetMember(Index))
			{
				Crab->BumpVelocity += 40.0f;
				Crab->SocketGlow = 0.5f;
				if (Index % 2 == 0)
				{
					TArray<FVector> Spots;
					Spots.Add(Crab->GetActorLocation());
					Crab->ClickIn(Spots, 0.8f);
				}
			}
		}
		UE_LOG(LogVael, Log, TEXT("Kettenkrabben: zusammengezogen"));
	}
}

bool AVaelChainCrab::GetSlot(int32 Index, FVector& OutLocation, FQuat& OutRotation) const
{
	const int32 Count = Members.Num();
	const FVector Up = FVector::UpVector;
	const FVector ClawSmall = RestLocal(CrabClawSmall);
	const FVector ClawBig = RestLocal(CrabClawBig);
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	// Standing on its claws: the claws reach this far below the middle of the actor
	const float ClawDepth = FMath::Max(FMath::Max(ClawSmall.X, ClawBig.X), 10.0f) - 2.0f;

	switch (Form)
	{
	case EVaelCrabForm::Whip:
	{
		// Crab k holds the point k-1 in its small claw and the point k in its big claw, arms stretched out to the sides like
		// a chain of people holding hands; the big claw of one and the small claw of the next cross like two pairs of scissors
		if (Index < 1 || !ChainPoints.IsValidIndex(Index))
		{
			return false;
		}
		const FVector From = ChainPoints[Index - 1];
		FVector Along = (ChainPoints[Index] - From).GetSafeNormal();
		const AVaelChainCrab* Holder = GetMember(0);
		if (Along.IsNearlyZero())
		{
			Along = Holder != nullptr ? -Holder->GetActorForwardVector() : FVector::ForwardVector;
		}
		FVector Side = (Up - Along * FVector::DotProduct(Up, Along)).GetSafeNormal();
		if (Side.IsNearlyZero())
		{
			Side = Holder != nullptr ? Holder->GetActorRightVector() : FVector::RightVector;
		}
		// Every second crab hangs a little turned, so the chain doesn't look like a row of the same piece
		Side = FQuat(Along, FMath::DegreesToRadians(Index % 2 == 0 ? 14.0f : -14.0f)).RotateVector(Side);
		// Grips of that crab itself, as its legs hold its body right now
		const AVaelChainCrab* Crab = GetMember(Index);
		const FVector GripSmall = Crab != nullptr ? Crab->GetGrip(false, 1.0f) : GetGrip(false, 1.0f);
		const FVector GripBig = Crab != nullptr ? Crab->GetGrip(true, 1.0f) : GetGrip(true, 1.0f);
		const FVector LocalAlong = (GripBig - GripSmall).GetSafeNormal();
		const FVector LocalUp = (FVector::UpVector - LocalAlong * LocalAlong.Z).GetSafeNormal();
		OutRotation = TurnAxes(LocalAlong, LocalUp, Along, Side);
		OutLocation = From + Along * Data->WhipGap - OutRotation.RotateVector(GripSmall);
		return true;
	}
	case EVaelCrabForm::Wall:
	{
		// Rows side by side on their claws, backs to the players, stacked: each row stands on the one below; the right side
		// of each points to the next in its row
		const int32 Columns = FMath::Max(Data->WallColumns, 1);
		const int32 Column = Index % Columns;
		const int32 Row = Index / Columns;
		const int32 InRow = FMath::Min(Count - Row * Columns, Columns);
		const FVector Tangent = FVector::CrossProduct(Up, FormDirection).GetSafeNormal();
		const FVector Spot = FormCenter + Tangent * ((Column - (InRow - 1) * 0.5f) * GetHookSpacing());
		OutLocation = GroundBelow(GetWorld(), Spot) + Up * (ClawDepth + Row * Data->WallRowSpacing * GetHookSpacing() / FMath::Max(Data->HookSpacing, 1.0f));
		OutRotation = FRotationMatrix::MakeFromXZ(-Up, FormDirection).ToQuat();
		return true;
	}
	case EVaelCrabForm::Cage:
	{
		// Around the player, backs inward; the right side points to the one before
		const float Angle = UE_TWO_PI * Index / Count;
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
		const float Radius = FMath::Max(FormRadius * GetHookSpacing() / Data->HookSpacing, 54.0f);
		OutLocation = GroundBelow(GetWorld(), FormCenter + Out * Radius) + Up * ClawDepth;
		OutRotation = FRotationMatrix::MakeFromXZ(-Up, -Out).ToQuat();
		return true;
	}
	case EVaelCrabForm::Roller:
	{
		// Upright wheel, backs outward, claws along the axle; leans into its turns
		const float Radius = GetWheelRadius();
		const FVector Center = FormCenter + Up * (Radius + CrabBackHeight);
		const FQuat Lean(FormDirection, FMath::DegreesToRadians(RollLean));
		const FVector Axle = Lean.RotateVector(FVector::CrossProduct(Up, FormDirection).GetSafeNormal());
		const float Angle = RollAngle + UE_TWO_PI * Index / Count;
		const FVector Out = Lean.RotateVector(Up * FMath::Cos(Angle) + FormDirection * FMath::Sin(Angle));
		OutLocation = Center + Out * Radius;
		OutRotation = FRotationMatrix::MakeFromXZ(Axle, Out).ToQuat();
		return true;
	}
	default:
		return false;
	}
}

void AVaelChainCrab::GetNeighbours(int32 Index, const AVaelChainCrab*& OutRight, const AVaelChainCrab*& OutLeft) const
{
	const int32 Count = Members.Num();
	switch (Form)
	{
	case EVaelCrabForm::Wall:
	{
		// Hooked to the neighbours in its row
		const int32 Columns = FMath::Max(GetData<UVaelChainCrabData>()->WallColumns, 1);
		OutRight = (Index + 1) % Columns != 0 ? GetMember(Index + 1) : nullptr;
		OutLeft = Index % Columns != 0 ? GetMember(Index - 1) : nullptr;
		break;
	}
	case EVaelCrabForm::Cage:
	case EVaelCrabForm::Roller:
		OutRight = GetMember((Index + Count - 1) % Count);
		OutLeft = GetMember((Index + 1) % Count);
		break;
	default:
		OutRight = nullptr;
		OutLeft = nullptr;
		break;
	}
}

// ---------------------------------------------------------------- shapes, run by the leader

void AVaelChainCrab::UpdateWhip(float DeltaSeconds)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	AVaelChainCrab* Holder = GetMember(0);
	if (Holder == nullptr)
	{
		return;
	}

	// The chain hangs from the big claw of the holder
	const FVector Hand = Holder->GetActorTransform().TransformPosition(Holder->GetGrip(true, 1.0f));
	if (ChainPoints.IsEmpty())
	{
		ChainPoints.Add(Hand);
		ChainPrevious.Add(Hand);
	}
	ChainPoints[0] = Hand;
	ChainPrevious[0] = Hand;
	const int32 Last = ChainPoints.Num() - 1;
	const float Ground = Holder->GetActorLocation().Z - Holder->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	// Swing: when a player is in reach, the holder flings the chain sideways and up, one way and then the other
	AActor* Target = FormTarget.Get();
	SwingCooldown -= DeltaSeconds;
	const float Reach = Last * ChainLink + 140.0f;
	if (bFormUp && SwingClock < 0.0f && SwingCooldown <= 0.0f && Target != nullptr && FVector::Dist2D(Target->GetActorLocation(), Holder->GetActorLocation()) < Reach)
	{
		SwingClock = 0.0f;
		SwingSign = -SwingSign;
		bSwingHit = false;
		SwingCooldown = Data->SwingInterval;
		Holder->PlayKlack(0.7f, 0.5f);
	}

	// Between swings the holder keeps the chain stretched out towards the players, a little sagging arc in the air
	FVector Aim = Target != nullptr ? (Target->GetActorLocation() - Hand).GetSafeNormal2D() : FormDirection;
	if (Aim.IsNearlyZero())
	{
		Aim = FormDirection;
	}
	const float Damping = FMath::Exp(-1.6f * DeltaSeconds);
	for (int32 Point = 1; Point <= Last; ++Point)
	{
		const float Share = static_cast<float>(Point) / FMath::Max(Last, 1);
		FVector Accel(0.0f, 0.0f, -980.0f);
		const FVector Held = Hand + Aim * (ChainLink * Point) + FVector::UpVector * (40.0f * FMath::Sin(UE_PI * Share * 0.8f) + 24.0f);
		Accel += (Held - ChainPoints[Point]) * (SwingClock >= 0.0f ? 8.0f : 45.0f);
		if (SwingClock >= 0.0f)
		{
			const FVector Radial = (ChainPoints[Point] - Hand).GetSafeNormal2D();
			Accel += FVector::CrossProduct(FVector::UpVector, Radial) * SwingSign * Data->SwingPull * Share + FVector::UpVector * Data->SwingLift * Share;
		}
		const FVector Velocity = (ChainPoints[Point] - ChainPrevious[Point]) * Damping;
		ChainPrevious[Point] = ChainPoints[Point];
		ChainPoints[Point] += Velocity + Accel * DeltaSeconds * DeltaSeconds;
	}
	for (int32 Pass = 0; Pass < 6; ++Pass)
	{
		for (int32 Point = 1; Point <= Last; ++Point)
		{
			const FVector Span = ChainPoints[Point] - ChainPoints[Point - 1];
			const float Length = Span.Size();
			if (Length < KINDA_SMALL_NUMBER)
			{
				continue;
			}
			const FVector Fix = Span * ((Length - ChainLink) / Length);
			if (Point == 1)
			{
				ChainPoints[Point] -= Fix;
			}
			else
			{
				ChainPoints[Point] -= Fix * 0.5f;
				ChainPoints[Point - 1] += Fix * 0.5f;
			}
		}
		for (int32 Point = 1; Point <= Last; ++Point)
		{
			ChainPoints[Point].Z = FMath::Max(ChainPoints[Point].Z, Ground + 18.0f);
		}
	}
	// The claws hold fast: every link ends up exactly its length from the one before, out from the holder
	for (int32 Point = 1; Point <= Last; ++Point)
	{
		const FVector Span = ChainPoints[Point] - ChainPoints[Point - 1];
		ChainPoints[Point] = ChainPoints[Point - 1] + (Span.IsNearlyZero() ? Aim : Span.GetSafeNormal()) * ChainLink;
	}

	if (SwingClock >= 0.0f)
	{
		SwingClock += DeltaSeconds;
		if (!bSwingHit && Target != nullptr)
		{
			for (int32 Index = 1; Index < Members.Num(); ++Index)
			{
				const AVaelChainCrab* Crab = GetMember(Index);
				if (Crab != nullptr && Crab->ChainState == EVaelChainCrabState::Linked && FVector::Dist(Crab->GetActorLocation(), Target->GetActorLocation()) < 70.0f)
				{
					bSwingHit = HitPlayer(Target, Data->WhipDamage, EVaelElement::Earth);
					break;
				}
			}
		}
		if (SwingClock > Data->SwingTime)
		{
			SwingClock = -1.0f;
		}
	}
}

void AVaelChainCrab::UpdateWall(float DeltaSeconds)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	AActor* Target = FormTarget.Get();
	if (!bFormUp || Pull < 1.0f || Target == nullptr)
	{
		return;
	}
	// Walks at the players, thorns first
	const FVector Offset = Target->GetActorLocation() - FormCenter;
	const float Ahead = FVector::DotProduct(Offset, FormDirection);
	const FVector Tangent = FVector::CrossProduct(FVector::UpVector, FormDirection);
	const float Aside = FMath::Abs(FVector::DotProduct(Offset, Tangent));
	if (Ahead > 70.0f)
	{
		FormCenter += FormDirection * Data->WallSpeed * DeltaSeconds;
	}
	ThornClock -= DeltaSeconds;
	if (Ahead > -30.0f && Ahead < 85.0f && Aside < FMath::Min(Members.Num(), Data->WallColumns) * GetHookSpacing() * 0.5f + 30.0f && ThornClock <= 0.0f)
	{
		ThornClock = Data->ThornInterval;
		HitPlayer(Target, Data->ThornDamage, EVaelElement::Earth);
	}
}

void AVaelChainCrab::UpdateCage(float DeltaSeconds)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	AActor* Target = FormTarget.Get();
	if (!bFormUp || Target == nullptr)
	{
		return;
	}
	// Whoever is inside stays inside: the ring is too tight to step over, only breaking it frees them
	const float Inside = FVector::Dist2D(Target->GetActorLocation(), FormCenter);
	const float Room = FMath::Max(FormRadius * GetHookSpacing() / FMath::Max(Data->HookSpacing, 1.0f) - 40.0f, 4.0f);
	if (Inside < FormRadius + 30.0f && Inside > Room)
	{
		const FVector Back = (Target->GetActorLocation() - FormCenter).GetSafeNormal2D() * (Inside - Room);
		Target->SetActorLocation(Target->GetActorLocation() - Back, true);
	}

	// The spiked backs prick whoever is inside
	ThornClock -= DeltaSeconds;
	if (FVector::Dist2D(Target->GetActorLocation(), FormCenter) < FormRadius + 10.0f && ThornClock <= 0.0f)
	{
		ThornClock = Data->ThornInterval;
		HitPlayer(Target, Data->ThornDamage, EVaelElement::Earth);
	}
}

void AVaelChainCrab::UpdateRoller(float DeltaSeconds)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	AActor* Target = FormTarget.Get();
	if (!bFormUp || Pull < 1.0f)
	{
		return;
	}
	const float Radius = GetWheelRadius();

	// Steers at the players: turns limited, leans into the turn
	float YawRate = 0.0f;
	if (Target != nullptr)
	{
		const FVector Want = (Target->GetActorLocation() - FormCenter).GetSafeNormal2D();
		if (!Want.IsNearlyZero())
		{
			const float Turn = FMath::RadiansToDegrees(FMath::Atan2(FVector::CrossProduct(FormDirection, Want).Z, FVector::DotProduct(FormDirection, Want)));
			const float Step = FMath::Clamp(Turn, -Data->RollTurnRate * DeltaSeconds, Data->RollTurnRate * DeltaSeconds);
			FormDirection = FQuat(FVector::UpVector, FMath::DegreesToRadians(Step)).RotateVector(FormDirection).GetSafeNormal2D();
			YawRate = Step / FMath::Max(DeltaSeconds, 0.001f);
		}
	}
	RollLean = FMath::FInterpTo(RollLean, FMath::Clamp(-YawRate * 0.3f * RollVelocity / FMath::Max(Data->RollSpeed, 1.0f), -18.0f, 18.0f), DeltaSeconds, 6.0f);
	RollVelocity = FMath::Min(RollVelocity + Data->RollAcceleration * DeltaSeconds, Data->RollSpeed);

	// Bounces off walls
	const FVector Center = FormCenter + FVector::UpVector * (Radius + CrabBackHeight);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VaelCrabRoll), false);
	for (int32 Index = 0; Index < Members.Num(); ++Index)
	{
		Params.AddIgnoredActor(GetMember(Index));
	}
	const float Step = RollVelocity * DeltaSeconds;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Center, Center + FormDirection * (Radius + CrabBackHeight + Step), ECC_WorldStatic, Params))
	{
		const FVector Normal = Hit.ImpactNormal.GetSafeNormal2D();
		FormDirection = (FormDirection - 2.0f * FVector::DotProduct(FormDirection, Normal) * Normal).GetSafeNormal2D();
		RollVelocity *= 0.35f;
		PlayKlack(0.6f, 0.8f);
	}
	else
	{
		FormCenter = GroundBelow(GetWorld(), FormCenter + FormDirection * Step);
		RollAngle += Step / (Radius + CrabBackHeight);
	}

	// Runs players over
	RollHitCooldown -= DeltaSeconds;
	if (Target != nullptr && RollHitCooldown <= 0.0f && FVector::Dist2D(Target->GetActorLocation(), FormCenter) < Radius + CrabBackHeight + 35.0f)
	{
		RollHitCooldown = 0.8f;
		HitPlayer(Target, Data->RollDamage, EVaelElement::Earth);
		RollVelocity *= 0.4f;
	}
}

// ---------------------------------------------------------------- tick

void AVaelChainCrab::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Its swarm: the crabs around it when it first looks
	if (!bSwarmScanned)
	{
		bSwarmScanned = true;
		const float Radius = GetData<UVaelChainCrabData>()->SwarmRadius;
		uint32 Lowest = GetUniqueID();
		for (TActorIterator<AVaelChainCrab> It(GetWorld()); It; ++It)
		{
			if (FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < Radius)
			{
				Lowest = FMath::Min(Lowest, It->SwarmId != 0 ? It->SwarmId : It->GetUniqueID());
			}
		}
		SwarmId = Lowest;
	}

	if (IsDead())
	{
		// A shape whose owner died falls apart, else its crabs would hang in it for ever
		if (Form != EVaelCrabForm::None)
		{
			BreakForm();
		}
		return;
	}

	if (GetLeader() == this)
	{
		UpdateSwarm(DeltaSeconds);
	}
	if (Form != EVaelCrabForm::None)
	{
		UpdateShape(DeltaSeconds);
	}

	// Places in a shape are kept even while stunned or frozen
	switch (ChainState)
	{
	case EVaelChainCrabState::Jumping:
		UpdateJump(DeltaSeconds);
		break;
	case EVaelChainCrabState::Seated:
		UpdateSeat(DeltaSeconds);
		UpdateLightning(DeltaSeconds);
		break;
	case EVaelChainCrabState::Linked:
		UpdateLinked(DeltaSeconds);
		break;
	default:
		break;
	}

	UpdateEyes(DeltaSeconds);
	UpdateArms(DeltaSeconds);
	SocketGlow = FMath::Max(SocketGlow - DeltaSeconds * 3.0f, 0.0f);
	SetFactoryGlow(SocketGlow * 0.6f);
}

void AVaelChainCrab::TickBehavior(float DeltaSeconds)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	switch (ChainState)
	{
	case EVaelChainCrabState::Base:
		GetCharacterMovement()->StopMovementImmediately();
		return;
	case EVaelChainCrabState::Approach:
		UpdateApproach(DeltaSeconds);
		return;
	case EVaelChainCrabState::Jumping:
	case EVaelChainCrabState::Seated:
	case EVaelChainCrabState::Linked:
		return;
	case EVaelChainCrabState::Anchor:
	{
		// Walks freely with the chain in its big claw, to swinging distance of the players
		const AVaelChainCrab* Leader = LeaderOfShape.Get();
		AActor* Target = Leader != nullptr ? Leader->FormTarget.Get() : nullptr;
		if (Target == nullptr)
		{
			Target = FindTarget(Data->AggroRange);
		}
		if (Target != nullptr)
		{
			const float Reach = Leader != nullptr ? (Leader->ChainPoints.Num() - 1) * Leader->ChainLink + 90.0f : 150.0f;
			if (FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) > Reach)
			{
				MoveTowards(Target->GetActorLocation(), Data->MoveSpeed * 0.8f);
			}
			else
			{
				FaceTowards(Target->GetActorLocation());
			}
		}
		return;
	}
	default:
		break;
	}

	// Loose: scuttles at the nearest player and pinches
	PinchCooldown -= DeltaSeconds;
	float Distance = 0.0f;
	AActor* Target = FindTarget(Data->AggroRange * GetTimeOfDayAwareness(), &Distance);
	if (Target == nullptr)
	{
		// Nobody near: back to the nest, or after the group an encounter director sent it to (ProwlTowards sets the home)
		if (FVector::Dist2D(HomeLocation, GetActorLocation()) > 450.0f + 6.0f * (GetUniqueID() % 50))
		{
			MoveTowards(HomeLocation, Data->MoveSpeed * 0.7f);
		}
		return;
	}
	const float Reach = GetCapsuleComponent()->GetScaledCapsuleRadius() + Data->PinchReach + 34.0f;
	if (Distance > Reach)
	{
		MoveTowards(Target->GetActorLocation(), Data->MoveSpeed);
		return;
	}
	FaceTowards(Target->GetActorLocation());
	if (PinchCooldown <= 0.0f && !IsBlinded())
	{
		PinchCooldown = Data->PinchInterval * FMath::FRandRange(0.85f, 1.15f);
		HitPlayer(Target, Data->PinchDamage, EVaelElement::Earth);
		SnapClaws(true, true);
		if (UVaelLegIKComponent* Legs = GetFactoryLegs())
		{
			Legs->AddBodyJolt((Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() * 6.0f);
		}
	}
}

// ---------------------------------------------------------------- own place

bool AVaelChainCrab::GetSocketSpot(FName Socket, FVector& OutSpot) const
{
	UPoseableMeshComponent* FactoryPose = GetFactoryMesh();
	if (FactoryPose == nullptr || Socket.IsNone() || FactoryPose->GetBoneIndex(Socket) == INDEX_NONE)
	{
		return false;
	}
	OutSpot = FactoryPose->GetBoneLocationByName(Socket, EBoneSpaces::WorldSpace);

	// The shell around a socket is skinned partly to the legs and moves a little with them, the bone does not: take
	// the middle of the corners around it as they are skinned now (the balls then sit in the socket you see)
	FSkeletalMeshRenderData* RenderData = FactoryPose->GetSkinnedAsset() != nullptr ? FactoryPose->GetSkinnedAsset()->GetResourceForRendering() : nullptr;
	FSkinWeightVertexBuffer* Weights = FactoryPose->GetSkinWeightBuffer(0);
	if (RenderData == nullptr || RenderData->LODRenderData.Num() == 0 || Weights == nullptr)
	{
		return true;
	}
	const FSkeletalMeshLODRenderData& Lod = RenderData->LODRenderData[0];
	const FPositionVertexBuffer& Positions = Lod.StaticVertexBuffers.PositionVertexBuffer;
	if (Positions.GetNumVertices() == 0 || Positions.GetVertexData() == nullptr)
	{
		return true;
	}
	if (!bSocketCornersBuilt)
	{
		bSocketCornersBuilt = true;
		const FReferenceSkeleton& Skeleton = FactoryPose->GetSkinnedAsset()->GetRefSkeleton();
		for (int32 Bone = 0; Bone < Skeleton.GetNum(); ++Bone)
		{
			if (!Skeleton.GetBoneName(Bone).ToString().StartsWith(TEXT("socket_")))
			{
				continue;
			}
			const FVector3f Rest = FVector3f(FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Bone).GetLocation());
			TArray<int32>& Corners = SocketCorners.Add(Skeleton.GetBoneName(Bone));
			for (uint32 Vertex = 0; Vertex < Positions.GetNumVertices(); ++Vertex)
			{
				if (FVector3f::Dist(Positions.VertexPosition(Vertex), Rest) < 1.2f)
				{
					Corners.Add(Vertex);
				}
			}
		}
	}
	const TArray<int32>* Corners = SocketCorners.Find(Socket);
	if (Corners == nullptr || Corners->Num() == 0)
	{
		return true;
	}
	// From the pose as it is set right now (the component space of a poseable mesh is only refreshed later in the frame)
	const TArray<FMatrix44f>& RefBasesInv = FactoryPose->GetSkinnedAsset()->GetRefBasesInvMatrix();
	SocketRefToLocals.SetNum(RefBasesInv.Num());
	const FReferenceSkeleton& PoseSkeleton = FactoryPose->GetSkinnedAsset()->GetRefSkeleton();
	for (int32 Bone = 0; Bone < RefBasesInv.Num(); ++Bone)
	{
		const FTransform Now = FactoryPose->GetBoneTransformByName(PoseSkeleton.GetBoneName(Bone), EBoneSpaces::ComponentSpace);
		SocketRefToLocals[Bone] = RefBasesInv[Bone] * FMatrix44f(Now.ToMatrixWithScale());
	}
	// The offset of the bone from the corners at rest stays (the bone marks the floor of the socket)
	const FReferenceSkeleton& Skeleton = FactoryPose->GetSkinnedAsset()->GetRefSkeleton();
	const FVector3f Rest = FVector3f(FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Skeleton.FindBoneIndex(Socket)).GetLocation());
	FVector3f RestMiddle = FVector3f::ZeroVector;
	FVector3f Middle = FVector3f::ZeroVector;
	for (const int32 Vertex : *Corners)
	{
		RestMiddle += Positions.VertexPosition(Vertex);
		Middle += USkinnedMeshComponent::GetSkinnedVertexPosition(FactoryPose, Vertex, Lod, *Weights, SocketRefToLocals);
	}
	RestMiddle /= Corners->Num();
	Middle /= Corners->Num();
	OutSpot = FactoryPose->GetComponentTransform().TransformPosition(FVector(Middle + (Rest - RestMiddle)));
	return true;
}

bool AVaelChainCrab::GetSeatSocket(int32 Leg, FVector& OutSpot) const
{
	const AVaelChainCrab* Under = Below.Get();
	const UVaelLegIKComponent* Legs = GetFactoryLegs();
	const UPoseableMeshComponent* FactoryPose = GetFactoryMesh();
	if (Under == nullptr || Legs == nullptr || FactoryPose == nullptr || FactoryPose->GetSkinnedAsset() == nullptr)
	{
		return false;
	}
	// Once per turn: each ball foot takes the nearest free socket of the crab below as it sits turned on it (both are
	// the same model, so the sockets are read from its own skeleton). Nearest pairs first.
	if (SeatSockets.Num() != Legs->GetNumLegs() || !FMath::IsNearlyEqual(SeatSocketsYaw, YawJitter))
	{
		SeatSocketsYaw = YawJitter;
		SeatSockets.Init(NAME_None, Legs->GetNumLegs());
		const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
		const FReferenceSkeleton& Skeleton = FactoryPose->GetSkinnedAsset()->GetRefSkeleton();
		// Turned half round or not; the little jitter on top does not change which ball goes where
		const FQuat Turn(FVector::UpVector, FMath::Abs(FMath::FindDeltaAngleDegrees(0.0f, YawJitter)) > 90.0f ? UE_PI : 0.0f);
		TArray<FName> Sockets;
		TArray<FVector> SocketSpots;
		for (int32 Bone = 0; Bone < Skeleton.GetNum(); ++Bone)
		{
			if (Skeleton.GetBoneName(Bone).ToString().StartsWith(TEXT("socket_")))
			{
				Sockets.Add(Skeleton.GetBoneName(Bone));
				SocketSpots.Add(FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Bone).GetLocation());
			}
		}
		// Each leg with a ball takes one socket so that all hips together stand closest above their sockets: a leg
		// reaches about as far from its hip in every direction, and the front legs are the shortest
		TArray<int32> Hips;
		TArray<FVector> HipSpots;
		for (int32 L = 0; L < Legs->GetNumLegs(); ++L)
		{
			const FString LegName = Legs->GetLegName(L);
			const int32 Coxa = Skeleton.FindBoneIndex(*(LegName + TEXT("_coxa")));
			if (Coxa == INDEX_NONE || (Data != nullptr && Data->LegsWithoutBall.Contains(FName(*LegName))))
			{
				continue;
			}
			Hips.Add(L);
			HipSpots.Add(Turn.RotateVector(FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, Coxa).GetLocation()));
		}
		for (int32 S = Sockets.Num() - 1; S >= 0; --S)
		{
			if (Data != nullptr && Data->SocketsWithoutHole.Contains(Sockets[S]) && Sockets.Num() > Hips.Num())
			{
				Sockets.RemoveAt(S);
				SocketSpots.RemoveAt(S);
			}
		}
		// Few legs and sockets (seven): try every way
		TArray<int32> Best, Current;
		TArray<bool> Taken;
		Taken.Init(false, Sockets.Num());
		float BestCost = TNumericLimits<float>::Max();
		TFunction<void(int32, float)> Try = [&](int32 Index, float Cost)
		{
			if (Cost >= BestCost)
			{
				return;
			}
			if (Index == Hips.Num())
			{
				BestCost = Cost;
				Best = Current;
				return;
			}
			for (int32 S = 0; S < Sockets.Num(); ++S)
			{
				if (!Taken[S])
				{
					Taken[S] = true;
					Current.Add(S);
					Try(Index + 1, Cost + static_cast<float>(FVector::DistSquared2D(HipSpots[Index], SocketSpots[S])));
					Current.Pop();
					Taken[S] = false;
				}
			}
		};
		Try(0, 0.0f);
		for (int32 I = 0; I < Best.Num(); ++I)
		{
			SeatSockets[Hips[I]] = Sockets[Best[I]];
		}
	}
	return SeatSockets.IsValidIndex(Leg) && Under->GetSocketSpot(SeatSockets[Leg], OutSpot);
}

FVector AVaelChainCrab::GetHookSpot(const FString& LegName) const
{
	UPoseableMeshComponent* FactoryPose = GetFactoryMesh();
	if (FactoryPose == nullptr)
	{
		return GetActorLocation();
	}
	// The ankle: the feet of two neighbours each reach over the ankle of the other, so the legs cross like fingers
	// laced together; a little above it, so the foot hooks over the leg and not into it
	const FVector Ankle = FactoryPose->GetBoneLocationByName(*(LegName + TEXT("_foot")), EBoneSpaces::WorldSpace);
	return Ankle + GetActorUpVector() * 1.5f;
}

bool AVaelChainCrab::ComputeTarget(FVector& OutLocation, FQuat& OutRotation) const
{
	const AVaelChainCrab* Leader = LeaderOfShape.Get();
	if (Leader == nullptr || Leader->Form == EVaelCrabForm::None)
	{
		return false;
	}
	if (Leader->Form == EVaelCrabForm::Tower)
	{
		return ComputeSeat(OutLocation, OutRotation);
	}
	if (!Leader->GetSlot(FormIndex, OutLocation, OutRotation))
	{
		return false;
	}
	OutLocation -= OutRotation.GetUpVector() * Bump;
	return true;
}

bool AVaelChainCrab::ComputeSeat(FVector& OutLocation, FQuat& OutRotation) const
{
	const AVaelChainCrab* Under = Below.Get();
	UPoseableMeshComponent* UnderMesh = Under != nullptr ? Under->GetFactoryMesh() : nullptr;
	if (UnderMesh == nullptr || Under->IsDead())
	{
		return false;
	}

	// Middle of the sockets of the crab below; it carries their up and their turn
	FVector Middle = FVector::ZeroVector;
	int32 Num = 0;
	const FReferenceSkeleton& Skeleton = UnderMesh->GetSkinnedAsset()->GetRefSkeleton();
	for (int32 Bone = 0; Bone < Skeleton.GetNum(); ++Bone)
	{
		const FName Name = Skeleton.GetBoneName(Bone);
		if (Name.ToString().StartsWith(TEXT("socket_")))
		{
			Middle += UnderMesh->GetBoneLocationByName(Name, EBoneSpaces::WorldSpace);
			++Num;
		}
	}
	if (Num == 0)
	{
		return false;
	}
	Middle /= Num;

	// It stands as the crab below stands, a little turned; the body sways on its legs, more the higher it is
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	const float Time = GetWorld()->GetTimeSeconds();
	const float Sway = Data->SwayPerLevel * FMath::Min(FormIndex, 6);
	const FQuat SwayQuat = FRotator(FMath::Sin(Time * 2.1f + SwayPhase) * Sway, YawJitter, FMath::Cos(Time * 1.7f + SwayPhase * 1.3f) * Sway).Quaternion();
	OutRotation = Under->GetActorQuat() * SwayQuat;
	const FVector Up = Under->GetActorUpVector();
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	OutLocation = Middle + Up * (Data->StackLift + HalfHeight - Bump - SeatSag);
	return true;
}

bool AVaelChainCrab::GetBelowTargets(TArray<FVector>& OutTargets) const
{
	const UVaelLegIKComponent* Legs = GetFactoryLegs();
	const AVaelChainCrab* Under = Below.Get();
	if (Legs == nullptr || Under == nullptr)
	{
		return false;
	}
	// The middle of each ball sits a ball radius above its turquoise socket, sunk in a little
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	const FVector Up = Under->GetActorUpVector();
	OutTargets.SetNum(Legs->GetNumLegs());
	for (int32 Leg = 0; Leg < Legs->GetNumLegs(); ++Leg)
	{
		FVector Spot;
		if (!GetSeatSocket(Leg, Spot))
		{
			// A leg without a ball (no socket) stays as modelled, it must not wander off and pull the skin with it
			const UPoseableMeshComponent* FactoryPose = GetFactoryMesh();
			OutTargets[Leg] = FactoryPose != nullptr ? FactoryPose->GetComponentTransform().TransformPosition(Legs->GetRestFoot(Leg)) : Legs->GetFootLocation(Leg);
			continue;
		}
		OutTargets[Leg] = Spot + Up * (Data->BallRadius - Data->SocketSink);
	}
	return true;
}

void AVaelChainCrab::LockFeetToBelow(float Alpha)
{
	TArray<FVector> Targets;
	if (UVaelLegIKComponent* Legs = GetFactoryLegs(); Legs != nullptr && GetBelowTargets(Targets))
	{
		Legs->SetFootLocks(Targets, Alpha, 0.0f);
		// Seated: the spots are taken again when the legs are posed, after the crab below has posed its own body
		if (Alpha >= 1.0f)
		{
			Legs->SetFootLockSource([this](TArray<FVector>& Out) { GetBelowTargets(Out); });
			if (const AVaelChainCrab* Under = Below.Get(); Under != nullptr && Under->GetFactoryLegs() != nullptr)
			{
				Legs->AddTickPrerequisiteComponent(Under->GetFactoryLegs());
				// The seat is taken from the posed crab below too, not from its pose of the frame before
				AddTickPrerequisiteComponent(Under->GetFactoryLegs());
			}
		}
		else
		{
			Legs->SetFootLockSource(nullptr);
		}
	}
}

void AVaelChainCrab::TuckLegs(float Curl)
{
	UVaelLegIKComponent* Legs = GetFactoryLegs();
	const UPoseableMeshComponent* FactoryPose = GetFactoryMesh();
	if (Legs == nullptr || FactoryPose == nullptr)
	{
		return;
	}
	TArray<FVector> Spots;
	Spots.SetNum(Legs->GetNumLegs());
	for (int32 Leg = 0; Leg < Legs->GetNumLegs(); ++Leg)
	{
		Spots[Leg] = FactoryPose->GetComponentTransform().TransformPosition(Legs->GetRestFoot(Leg));
	}
	Legs->SetFootLocks(Spots, 1.0f, 0.0f);
	Legs->SetFootLockSource(nullptr);
	Legs->SetCurl(Curl);
}

void AVaelChainCrab::HookLegs(const AVaelChainCrab* RightNeighbour, const AVaelChainCrab* LeftNeighbour, float Alpha)
{
	UVaelLegIKComponent* Legs = GetFactoryLegs();
	const UPoseableMeshComponent* FactoryPose = GetFactoryMesh();
	if (Legs == nullptr || FactoryPose == nullptr)
	{
		return;
	}
	// Right legs grip the lower left legs of the neighbour on the right, and the other way round; the outer legs of the
	// end crabs of a wall fold in
	TArray<FVector> Spots;
	Spots.SetNum(Legs->GetNumLegs());
	for (int32 Leg = 0; Leg < Legs->GetNumLegs(); ++Leg)
	{
		const FString Name = Legs->GetLegName(Leg);
		const bool bRight = Name.Len() > 4 && Name[4] == TEXT('R');
		const AVaelChainCrab* Neighbour = bRight ? RightNeighbour : LeftNeighbour;
		const FVector Rest = FactoryPose->GetComponentTransform().TransformPosition(Legs->GetRestFoot(Leg));
		if (Neighbour != nullptr)
		{
			const FString Partner = FString(TEXT("leg_")) + (bRight ? TEXT("L") : TEXT("R")) + Name.Mid(5);
			Spots[Leg] = FMath::Lerp(Rest, Neighbour->GetHookSpot(Partner), Alpha);
		}
		else
		{
			Spots[Leg] = FMath::Lerp(Rest, GetActorLocation(), 0.35f);
		}
	}
	Legs->SetFootLocks(Spots, 1.0f, 0.0f);
	Legs->SetFootLockSource(nullptr);
	Legs->SetCurl(0.0f);
}

void AVaelChainCrab::UpdateEyes(float DeltaSeconds)
{
	UPoseableMeshComponent* FactoryPose = GetFactoryMesh();
	if (FactoryPose == nullptr || FactoryPose->GetBoneIndex(CrabEyeL) == INDEX_NONE)
	{
		return;
	}
	EyesOut = FMath::FInterpTo(EyesOut, EyesTarget, DeltaSeconds, 12.0f);
	const FVector Scale(FMath::Lerp(CrabEyeIn, 1.0f, EyesOut));
	FactoryPose->SetBoneScaleByName(CrabEyeL, Scale, EBoneSpaces::ComponentSpace);
	FactoryPose->SetBoneScaleByName(CrabEyeR, Scale, EBoneSpaces::ComponentSpace);
}

FQuat AVaelChainCrab::GetArmTurn(bool bBig, float Reach, FVector& OutShift) const
{
	// Stretched: the arm swings about its shoulder until the claw points out to its side, a little forward, and gets
	// a little longer. Folded (0): as modelled.
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	const int32 Side = bBig ? 0 : 1;
	const FVector Shoulder = RestLocal(CrabHand[Side]);
	const FVector Grip = RestLocal(CrabClaw[Side]);
	const float Outward = FMath::Sign(RestLocal(CrabClaw[0]).Y - RestLocal(CrabClaw[1]).Y) * (bBig ? 1.0f : -1.0f);
	const float Forward = FMath::DegreesToRadians(Data->ArmSpreadForward);
	const FVector Want = FVector(FMath::Sin(Forward), Outward * FMath::Cos(Forward), 0.0f);
	const FVector Now = FVector(Grip.X - Shoulder.X, Grip.Y - Shoulder.Y, 0.0f).GetSafeNormal();
	const float Angle = FMath::Atan2(FVector::CrossProduct(Now, Want).Z, FVector::DotProduct(Now, Want));
	const float Amount = FMath::Clamp(Reach, 0.0f, 1.0f);
	OutShift = Want * Data->ArmStretch * Amount;
	return FQuat(FVector::UpVector, Angle * Amount);
}

FVector AVaelChainCrab::GetGrip(bool bBig, float Reach) const
{
	const int32 Side = bBig ? 0 : 1;
	const FVector Shoulder = RestLocal(CrabHand[Side]);
	FVector Shift;
	const FQuat Turn = GetArmTurn(bBig, Reach, Shift);
	const FVector Grip = Shoulder + Turn.RotateVector(RestLocal(CrabClaw[Side]) - Shoulder) + Shift;

	// The legs tilt and lift the body (and the head with the arms on it): carried over, so the claws meet where they are
	UPoseableMeshComponent* FactoryPose = const_cast<UPoseableMeshComponent*>(GetFactoryMesh());
	const USkinnedAsset* Asset = FactoryPose != nullptr ? FactoryPose->GetSkinnedAsset() : nullptr;
	const int32 HeadIndex = Asset != nullptr ? Asset->GetRefSkeleton().FindBoneIndex(CrabHead) : INDEX_NONE;
	if (HeadIndex == INDEX_NONE)
	{
		return Grip;
	}
	const FTransform HeadRest = FAnimationRuntime::GetComponentSpaceTransformRefPose(Asset->GetRefSkeleton(), HeadIndex);
	const FTransform HeadNow = FactoryPose->GetBoneTransformByName(CrabHead, EBoneSpaces::ComponentSpace);
	const FTransform& Relative = FactoryPose->GetRelativeTransform();
	const FTransform Moved = HeadRest.Inverse() * HeadNow;
	return Relative.TransformPosition(Moved.TransformPosition(Relative.InverseTransformPosition(Grip)));
}

void AVaelChainCrab::SnapClaws(bool bBig, bool bSmall)
{
	// Wide open at once, then shut hard
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if ((Side == 0 && bBig) || (Side == 1 && bSmall))
		{
			ClawOpen[Side] = 1.0f;
			ClawOpenTarget[Side] = 0.0f;
		}
	}
}

void AVaelChainCrab::UpdateArms(float DeltaSeconds)
{
	UPoseableMeshComponent* FactoryPose = GetFactoryMesh();
	const USkinnedAsset* Asset = FactoryPose != nullptr ? FactoryPose->GetSkinnedAsset() : nullptr;
	if (Asset == nullptr || FactoryPose->GetBoneIndex(CrabHand[0]) == INDEX_NONE)
	{
		return;
	}
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	ArmReach = FMath::FInterpTo(ArmReach, ArmReachTarget, DeltaSeconds, 9.0f);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// Shutting is fast, opening a little slower
		const float Speed = ClawOpenTarget[Side] < ClawOpen[Side] ? 28.0f : 14.0f;
		ClawOpen[Side] = FMath::FInterpTo(ClawOpen[Side], ClawOpenTarget[Side], DeltaSeconds, Speed);
	}

	// Turns in the frame of the actor are carried into the frame of the mesh (it is turned and scaled in the actor)
	const FReferenceSkeleton& Skeleton = Asset->GetRefSkeleton();
	const FTransform& Relative = FactoryPose->GetRelativeTransform();
	const FQuat ToMesh = Relative.GetRotation().Inverse();
	const int32 HeadIndex = Skeleton.FindBoneIndex(CrabHead);
	if (HeadIndex == INDEX_NONE)
	{
		return;
	}
	const FTransform HeadRest = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, HeadIndex);
	const FTransform HeadNow = FactoryPose->GetBoneTransformByName(CrabHead, EBoneSpaces::ComponentSpace);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 HandIndex = Skeleton.FindBoneIndex(CrabHand[Side]);
		const int32 FingerIndex = Skeleton.FindBoneIndex(CrabFinger[Side]);
		if (HandIndex == INDEX_NONE || FingerIndex == INDEX_NONE)
		{
			continue;
		}
		FVector Shift;
		const FQuat Turn = ToMesh * GetArmTurn(Side == 0, ArmReach, Shift) * Relative.GetRotation();
		const FTransform HandRest = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, HandIndex);
		const FTransform HandPosed(Turn * HandRest.GetRotation(), HandRest.GetLocation() + Relative.InverseTransformVector(Shift), HandRest.GetScale3D());
		const FTransform HandNow = HandPosed.GetRelativeTransform(HeadRest) * HeadNow;
		FactoryPose->SetBoneTransformByName(CrabHand[Side], HandNow, EBoneSpaces::ComponentSpace);

		// The finger opens about its joint, across the claw, so its tip rises away from the fixed finger
		const FVector Joint = RestLocal(CrabFinger[Side]);
		const FVector Along = (RestLocal(CrabClaw[Side]) - Joint).GetSafeNormal();
		FVector Axis = FVector::CrossProduct(Along, FVector::UpVector).GetSafeNormal();
		if (FQuat(Axis, 0.3f).RotateVector(Along).Z < Along.Z)
		{
			Axis = -Axis;
		}
		const FQuat Open = ToMesh * FQuat(Axis, FMath::DegreesToRadians(Data->ClawOpenAngle * ClawOpen[Side])) * Relative.GetRotation();
		const FTransform FingerRest = FAnimationRuntime::GetComponentSpaceTransformRefPose(Skeleton, FingerIndex);
		const FTransform FingerPosed(Open * FingerRest.GetRotation(), FingerRest.GetLocation(), FingerRest.GetScale3D());
		FactoryPose->SetBoneTransformByName(CrabFinger[Side], FingerPosed.GetRelativeTransform(HandRest) * HandNow, EBoneSpaces::ComponentSpace);
	}
}

void AVaelChainCrab::UpdateApproach(float DeltaSeconds)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	AVaelChainCrab* Leader = LeaderOfShape.Get();
	if (Leader == nullptr || Leader->Form == EVaelCrabForm::None || (Leader->Form == EVaelCrabForm::Tower && (!Below.IsValid() || Below->IsDead())))
	{
		FallOff(FVector::ZeroVector);
		return;
	}
	ApproachClock += DeltaSeconds;

	// A whip gets its next link when a crab sets off for it
	FVector Slot;
	FQuat SlotRotation;
	const bool bReady = FormIndex <= 0 || Leader->IsMemberReady(FormIndex - 1);
	if (Leader->Form == EVaelCrabForm::Whip && bReady && !Leader->ChainPoints.IsValidIndex(FormIndex) && Leader->ChainPoints.Num() == FormIndex)
	{
		const FVector LastPoint = Leader->ChainPoints.Last();
		const FVector Before = Leader->ChainPoints.Num() > 1 ? Leader->ChainPoints[Leader->ChainPoints.Num() - 2] : LastPoint + GetActorForwardVector();
		const FVector Out = (LastPoint - Before).GetSafeNormal();
		Leader->ChainPoints.Add(LastPoint + (Out.IsNearlyZero() ? FVector::ForwardVector : Out) * Leader->ChainLink);
		Leader->ChainPrevious.Add(Leader->ChainPoints.Last());
	}
	const bool bHasSlot = ComputeTarget(Slot, SlotRotation);
	const FVector Goal = bHasSlot ? Slot : (Below.IsValid() ? Below->GetActorLocation() : Leader->FormCenter);
	const float Distance = FVector::Dist2D(GetActorLocation(), Goal);

	if (bReady && bHasSlot && (Distance < Data->JumpReach || ApproachClock > 3.5f))
	{
		JumpStart = GetActorLocation();
		JumpStartRotation = GetActorQuat();
		JumpClock = 0.0f;
		ChainState = EVaelChainCrabState::Jumping;
		SetShapeMode(true);
		if (UVaelLegIKComponent* Legs = GetFactoryLegs())
		{
			Legs->SetCurl(0.7f);
		}
		return;
	}
	if (Distance > Data->JumpReach * 0.7f)
	{
		MoveTowards(Goal, Data->MoveSpeed);
	}
	else
	{
		FaceTowards(Goal);
	}
}

void AVaelChainCrab::UpdateJump(float DeltaSeconds)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	const AVaelChainCrab* Leader = LeaderOfShape.Get();
	FVector Target;
	FQuat TargetRotation;
	if (Leader == nullptr || !ComputeTarget(Target, TargetRotation))
	{
		FallOff(FVector::ZeroVector);
		return;
	}

	JumpClock += DeltaSeconds;
	const float Alpha = FMath::Clamp(JumpClock / Data->JumpTime, 0.0f, 1.0f);

	// Quick out, a short float at the top, quick down onto the place; the arc rises above the higher end
	const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 1.6f);
	FVector Location = FMath::Lerp(JumpStart, Target, Eased);
	Location.Z += FMath::Sin(Alpha * UE_PI) * (FMath::Max(Target.Z - JumpStart.Z, 0.0f) * 0.25f + Data->JumpArc);
	const FQuat Rotation = FQuat::Slerp(JumpStartRotation, TargetRotation, FMath::Min(Alpha * 1.5f, 1.0f));
	SetActorLocationAndRotation(Location, Rotation);

	// Legs tucked in the air; in the last third they reach out for their hold and snap onto it
	const float Reach = FMath::Clamp((Alpha - 0.65f) / 0.35f, 0.0f, 1.0f);
	UVaelLegIKComponent* Legs = GetFactoryLegs();
	if (Legs != nullptr)
	{
		Legs->SetExtraBodyTilt(FRotator::ZeroRotator);
		switch (Leader->Form)
		{
		case EVaelCrabForm::Tower:
			Legs->SetCurl(0.7f * (1.0f - Reach));
			LockFeetToBelow(Reach > 0.0f ? Reach * Reach : 0.0f);
			if (Reach <= 0.0f)
			{
				TuckLegs(0.7f);
			}
			break;
		case EVaelCrabForm::Whip:
			TuckLegs(0.8f + 0.2f * Alpha);
			EyesTarget = 0.0f;
			// Arms out and claws open in the jump, ready to catch the claw of the one before
			ArmReachTarget = 1.0f;
			ClawOpenTarget[0] = 1.0f;
			ClawOpenTarget[1] = 1.0f;
			break;
		default:
		{
			const AVaelChainCrab* Right = nullptr;
			const AVaelChainCrab* Left = nullptr;
			Leader->GetNeighbours(FormIndex, Right, Left);
			if (Reach > 0.0f)
			{
				HookLegs(Right, Left, Reach * 0.5f);
			}
			else
			{
				TuckLegs(0.7f);
			}
			EyesTarget = 0.0f;
			break;
		}
		}
	}

	if (Alpha >= 1.0f)
	{
		Land();
	}
}

void AVaelChainCrab::Land()
{
	const AVaelChainCrab* Leader = LeaderOfShape.Get();
	if (Leader == nullptr)
	{
		return;
	}
	TArray<FVector> Spots;
	if (Leader->Form == EVaelCrabForm::Tower)
	{
		// Every ball onto its socket in the same frame: one hard klack, a spark on each socket
		ChainState = EVaelChainCrabState::Seated;
		JumpClock = 0.0f;
		LockFeetToBelow(1.0f);
		if (UVaelLegIKComponent* Legs = GetFactoryLegs())
		{
			Legs->SetCurl(0.0f);
		}
		const UVaelLegIKComponent* Legs = GetFactoryLegs();
		const AVaelChainCrab* Under = Below.Get();
		for (int32 Leg = 0; Legs != nullptr && Under != nullptr && Leg < Legs->GetNumLegs(); ++Leg)
		{
			FVector Spot;
			if (GetSeatSocket(Leg, Spot))
			{
				Spots.Add(Spot);
			}
		}
		ClickIn(Spots, 1.0f + 0.035f * FormIndex);
		return;
	}

	ChainState = EVaelChainCrabState::Linked;
	if (Leader->Form == EVaelCrabForm::Whip)
	{
		// The big claw of the one before snaps shut on its small claw, and its own small claw bites back
		Spots.Add(GetActorTransform().TransformPosition(GetGrip(false, 1.0f)));
		SnapClaws(false, false);
		ClawOpen[1] = 1.0f;
		ClawOpenTarget[1] = 0.12f;
		if (AVaelChainCrab* Before = Leader->GetMember(FormIndex - 1))
		{
			Before->ClawOpen[0] = 1.0f;
			Before->ClawOpenTarget[0] = 0.12f;
		}
		ClickIn(Spots, 0.9f + 0.03f * FormIndex);
	}
	else
	{
		Spots.Add(GetActorLocation());
		ClickIn(Spots, 0.85f);
	}
}

void AVaelChainCrab::UpdateSeat(float DeltaSeconds)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	const AVaelChainCrab* Under = Below.Get();
	if (Under == nullptr || Under->IsDead() || (Under->ChainState != EVaelChainCrabState::Seated && Under->ChainState != EVaelChainCrabState::Base))
	{
		FallOff(Under != nullptr ? GetActorLocation() - Under->GetActorLocation() : FVector(1.0f, 0.0f, 0.0f));
		return;
	}

	// The click jolt springs back
	for (float Left = DeltaSeconds; Left > 0.0f; Left -= 0.016f)
	{
		const float Step = FMath::Min(Left, 0.016f);
		const float Frequency = 22.0f;
		BumpVelocity += (-Bump * Frequency * Frequency - BumpVelocity * 2.0f * 0.35f * Frequency) * Step;
		Bump += BumpVelocity * Step;
	}

	// A leg that does not reach its socket (the tower sways, turns or strikes) lets the crab sink deeper into its seat
	// until it does; when all reach again it rises slowly back
	if (const UVaelLegIKComponent* SeatLegs = GetFactoryLegs())
	{
		const float Miss = SeatLegs->GetLockError();
		const float Want = Miss > 0.3f ? FMath::Min(SeatSag + Miss, 6.0f) : 0.0f;
		SeatSag = FMath::FInterpTo(SeatSag, Want, DeltaSeconds, Want > SeatSag ? 10.0f : 0.6f);
	}

	FVector Seat;
	FQuat SeatRotation;
	if (ComputeSeat(Seat, SeatRotation))
	{
		SetActorLocationAndRotation(Seat, SeatRotation);
		LockFeetToBelow(1.0f);
	}

	// The top crab of a standing tower rears up with its claws to the sky; the others pull their eyes in, out of the way
	const AVaelChainCrab* Leader = LeaderOfShape.Get();
	const bool bTop = Leader != nullptr && Leader->bFormUp && Leader->GetMember(Leader->Members.Num() - 1) == this;
	EyesTarget = bTop ? 1.0f : 0.0f;
	if (UVaelLegIKComponent* Legs = GetFactoryLegs())
	{
		Legs->SetExtraBodyTilt(FRotator(bTop ? -14.0f - (WarningClock >= 0.0f ? 5.0f : 0.0f) : 0.0f, 0.0f, 0.0f));
	}

	// How exactly the balls sit on the sockets after posing, worst over a second, once for the log
	JumpClock += DeltaSeconds;
	if (const UVaelLegIKComponent* Legs = GetFactoryLegs(); Legs != nullptr && !bPrecisionLogged && JumpClock > 2.5f)
	{
		// Only the legs with a ball: the one without (leg_L2) has no socket and just follows its foot
		for (int32 L = 0; L < Legs->GetNumLegs(); ++L)
		{
			FVector Sock;
			if (GetSeatSocket(L, Sock))
			{
				const FVector Tip = GetFactoryMesh()->GetBoneLocationByName(*(Legs->GetLegName(L) + TEXT("_tip")), EBoneSpaces::WorldSpace);
				const float Miss = static_cast<float>(FVector::Dist(Tip, Sock + Below->GetActorUpVector() * (Data->BallRadius - Data->SocketSink)));
				if (Miss > WorstSeat)
				{
					WorstSeat = Miss;
					WorstSeatLeg = Legs->GetLegName(L);
				}
			}
		}
		if (JumpClock > 3.5f)
		{
			bPrecisionLogged = true;
			UE_LOG(LogVael, Log, TEXT("Kettenkrabben: Ebene %d, Kugeln höchstens %.2f cm neben den Mulden (%s, Hüfte %.0f°, Turm %s)"), FormIndex, WorstSeat, *WorstSeatLeg, GetActorUpVector().Rotation().Pitch, LeaderOfShape.IsValid() && LeaderOfShape->bFormUp ? TEXT("steht") : TEXT("baut"));
		}
	}
	(void)Data;
}

void AVaelChainCrab::UpdateLinked(float DeltaSeconds)
{
	const AVaelChainCrab* Leader = LeaderOfShape.Get();
	FVector Target;
	FQuat TargetRotation;
	if (Leader == nullptr || !ComputeTarget(Target, TargetRotation))
	{
		FallOff(FVector::ZeroVector);
		return;
	}

	// The klack springs back
	for (float Left = DeltaSeconds; Left > 0.0f; Left -= 0.016f)
	{
		const float Step = FMath::Min(Left, 0.016f);
		const float Frequency = 20.0f;
		BumpVelocity += (-Bump * Frequency * Frequency - BumpVelocity * 2.0f * 0.35f * Frequency) * Step;
		Bump += BumpVelocity * Step;
	}

	SetActorLocationAndRotation(Target, TargetRotation);
	EyesTarget = 0.0f;
	if (Leader->Form == EVaelCrabForm::Whip)
	{
		// In the air: small, legs folded to the body
		TuckLegs(1.0f);
	}
	else
	{
		const AVaelChainCrab* Right = nullptr;
		const AVaelChainCrab* Left = nullptr;
		Leader->GetNeighbours(FormIndex, Right, Left);
		HookLegs(Right, Left, 0.5f + 0.5f * Leader->Pull);
	}
}

void AVaelChainCrab::ClickIn(const TArray<FVector>& SparkSpots, float Pitch)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	if (UVaelLegIKComponent* Legs = GetFactoryLegs())
	{
		Legs->SetExtraBodyTilt(FRotator::ZeroRotator);
	}

	// Lands a little deep and springs into place
	Bump = Data->ClickJolt * 0.8f;
	BumpVelocity = 0.0f;
	SocketGlow = 0.6f;

	// The jolt runs down the tower, weaker the farther down
	AVaelChainCrab* Under = Below.Get();
	float Jolt = Data->ClickJolt;
	while (Under != nullptr)
	{
		Under->BumpVelocity += Jolt * 22.0f * 0.9f;
		Under->SocketGlow = FMath::Max(Under->SocketGlow, Under == Below.Get() ? 1.0f : 0.25f);
		if (Under->ChainState == EVaelChainCrabState::Base)
		{
			if (UVaelLegIKComponent* Legs = Under->GetFactoryLegs())
			{
				Legs->AddBodyJolt(FVector(0.0f, 0.0f, -Jolt));
			}
		}
		Jolt *= 0.6f;
		Under = Under->Below.Get();
	}

	// A few turquoise sparks out of each socket
	for (const FVector& Spot : SparkSpots)
	{
		FVaelDebris Sparks;
		Sparks.Count = 3;
		Sparks.Spread = 2.0f;
		Sparks.Speed = 140.0f;
		Sparks.Lift = 120.0f;
		Sparks.Gravity = 900.0f;
		Sparks.Drag = 3.0f;
		Sparks.Lifetime = 0.25f;
		Sparks.MinSize = 0.8f;
		Sparks.MaxSize = 1.8f;
		Sparks.Color = CrabSocketColor;
		Sparks.Glow = 8.0f;
		Sparks.bSoft = true;
		Sparks.bLandOnGround = false;
		AVaelDebrisBurst::Spawn(this, Spot, Sparks);
	}

	PlayKlack(Pitch);
}

void AVaelChainCrab::PlayKlack(float Pitch, float Volume)
{
	if (GetNetMode() == NM_DedicatedServer || !FApp::CanEverRenderAudio())
	{
		return;
	}
	const TArray<uint8>& Samples = GetCrabKlackSamples();
	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
	Wave->SetSampleRate(CrabSampleRate);
	Wave->NumChannels = 1;
	Wave->Duration = static_cast<float>(Samples.Num() / sizeof(int16)) / CrabSampleRate;
	Wave->SoundGroup = SOUNDGROUP_Default;
	Wave->bLooping = false;
	Wave->QueueAudio(Samples.GetData(), Samples.Num());
	UGameplayStatics::SpawnSoundAtLocation(this, Wave, GetActorLocation(), FRotator::ZeroRotator, Volume, Pitch * FMath::FRandRange(0.96f, 1.04f), 0.0f, KlackAttenuation);
}

void AVaelChainCrab::SetShapeMode(bool bInShape)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	if (bInShape)
	{
		Movement->StopMovementImmediately();
		Movement->SetMovementMode(MOVE_None);
		Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
	else
	{
		Capsule->SetCapsuleRadius(GetData<UVaelChainCrabData>()->CollisionRadius);
		Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Movement->SetMovementMode(MOVE_Falling);
		EyesTarget = 1.0f;
		ArmReachTarget = 0.0f;
		ClawOpenTarget[0] = 0.0f;
		ClawOpenTarget[1] = 0.0f;
		if (UVaelLegIKComponent* Legs = GetFactoryLegs())
		{
			Legs->ClearFootLocks();
			Legs->SetCurl(0.0f);
			Legs->SetExtraBodyTilt(FRotator::ZeroRotator);
		}
	}
}

void AVaelChainCrab::FallOff(const FVector& Away)
{
	const bool bWasUp = ChainState == EVaelChainCrabState::Seated || ChainState == EVaelChainCrabState::Jumping || ChainState == EVaelChainCrabState::Linked;
	ChainState = EVaelChainCrabState::Loose;
	FormIndex = -1;
	LeaderOfShape.Reset();
	if (AActor* Before = TickAfter.Get())
	{
		RemoveTickPrerequisiteActor(Before);
	}
	TickAfter.Reset();
	Below.Reset();
	Bump = 0.0f;
	BumpVelocity = 0.0f;
	WarningClock = -1.0f;
	SetShapeMode(false);

	// Off the shape outwards, upright again, and lies dazed a moment
	SetActorRotation(FRotator(0.0f, GetActorRotation().Yaw, 0.0f));
	if (bWasUp)
	{
		const FVector Out = Away.GetSafeNormal2D().IsNearlyZero() ? FVector(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f), 0.0f).GetSafeNormal() : Away.GetSafeNormal2D();
		LaunchCharacter(Out * FMath::FRandRange(180.0f, 320.0f) + FVector(0.0f, 0.0f, FMath::FRandRange(120.0f, 260.0f)), true, true);
		if (UVaelLegIKComponent* Legs = GetFactoryLegs())
		{
			Legs->SetCurl(0.6f);
		}
		Stun(GetData<UVaelChainCrabData>()->FallDaze);
	}
}

void AVaelChainCrab::ToppleTowerFrom(int32 Level)
{
	AVaelChainCrab* Leader = LeaderOfShape.Get();
	if (Leader != nullptr)
	{
		Leader->BreakForm();
	}
	(void)Level;
}

// ---------------------------------------------------------------- lightning

void AVaelChainCrab::UpdateLightning(float DeltaSeconds)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	const AVaelChainCrab* Leader = LeaderOfShape.Get();
	if (Leader == nullptr || !Leader->bFormUp || Leader->GetMember(Leader->Members.Num() - 1) != this)
	{
		WarningClock = -1.0f;
		return;
	}

	const FVector Claws = GetActorLocation() + GetActorUpVector() * 30.0f + GetActorForwardVector() * 10.0f;

	if (WarningClock >= 0.0f)
	{
		// Warning: sparks crawl between the raised claws and crackle on the spot it will hit
		WarningClock += DeltaSeconds;
		SparkCountdown -= DeltaSeconds;
		if (SparkCountdown <= 0.0f)
		{
			SparkCountdown = 0.09f;
			AVaelLightningBolt::Spawn(this, Claws, Claws + FVector(FMath::FRandRange(-30.0f, 30.0f), FMath::FRandRange(-30.0f, 30.0f), FMath::FRandRange(50.0f, 110.0f)), CrabLightningColor, 0.08f, 0.4f, false);
			FVaelDebris Crackle;
			Crackle.Count = 4;
			Crackle.Spread = Data->StrikeRadius * 0.8f;
			Crackle.Speed = 60.0f;
			Crackle.Lift = 140.0f;
			Crackle.Lifetime = 0.2f;
			Crackle.MinSize = 2.0f;
			Crackle.MaxSize = 4.0f;
			Crackle.Color = CrabLightningColor;
			Crackle.Glow = 10.0f;
			Crackle.bSoft = true;
			AVaelDebrisBurst::Spawn(this, StrikeSpot, Crackle);
		}
		if (WarningClock >= Data->StrikeWarning)
		{
			WarningClock = -1.0f;
			AVaelLightningBolt::Spawn(this, Claws + FVector(0.0f, 0.0f, 40.0f), StrikeSpot, CrabLightningColor, 0.3f, 1.6f, true);
			ForEachActivePlayer([this, Data](AVaelCharacter* Player)
			{
				if (FVector::Dist2D(Player->GetActorLocation(), StrikeSpot) <= Data->StrikeRadius)
				{
					HitPlayer(Player, Data->StrikeDamage, EVaelElement::Air);
				}
			});
		}
		return;
	}

	StrikeCountdown -= DeltaSeconds;
	if (StrikeCountdown > 0.0f)
	{
		return;
	}
	float Distance = 0.0f;
	const AActor* Target = FindTarget(Data->FormRange * 1.3f, &Distance);
	if (Target == nullptr)
	{
		StrikeCountdown = 0.5f;
		return;
	}
	StrikeCountdown = Data->StrikeInterval * FMath::FRandRange(0.85f, 1.15f);
	WarningClock = 0.0f;
	SparkCountdown = 0.0f;
	StrikeSpot = GroundBelow(GetWorld(), Target->GetActorLocation());
}

// ---------------------------------------------------------------- damage

void AVaelChainCrab::OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags)
{
	Super::OnDamageTaken(Damage, DamageTags);

	// Hitting the bottom of a tower, or any crab of a wall, wheel or ring, hard enough breaks the shape
	AVaelChainCrab* Leader = LeaderOfShape.Get();
	if (Leader == nullptr || Leader->Form == EVaelCrabForm::None || Leader->Form == EVaelCrabForm::Whip)
	{
		return;
	}
	if (Leader->Form == EVaelCrabForm::Tower && ChainState != EVaelChainCrabState::Base)
	{
		return;
	}
	if (ChainState == EVaelChainCrabState::Base || ChainState == EVaelChainCrabState::Linked)
	{
		Leader->FormDamage += Damage;
		if (Leader->FormDamage >= GetData<UVaelChainCrabData>()->BreakDamage)
		{
			Leader->BreakForm();
		}
	}
}

void AVaelChainCrab::Die()
{
	// A dead crab breaks its shape; the others tumble off
	AVaelChainCrab* Leader = LeaderOfShape.Get();
	if (Leader != nullptr && Leader->Form != EVaelCrabForm::None && ChainState != EVaelChainCrabState::Loose)
	{
		Leader->BreakForm();
	}
	if (ChainState != EVaelChainCrabState::Loose)
	{
		ChainState = EVaelChainCrabState::Loose;
		SetShapeMode(false);
	}
	Super::Die();
}

#undef LOCTEXT_NAMESPACE
