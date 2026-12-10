// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelChainCrab.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Creatures/VaelLegIKComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Magic/VaelDebrisBurst.h"
#include "Magic/VaelLightningBolt.h"
#include "Player/VaelCharacter.h"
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

void AVaelChainCrab::ForceTower()
{
	if (AVaelChainCrab* Leader = GetLeader())
	{
		Leader->GroupCooldown = 0.0f;
		if (!Leader->bTowerUp)
		{
			Leader->StartTower(nullptr);
		}
	}
}

void AVaelChainCrab::StartTower(const AActor* Target)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	TArray<AVaelChainCrab*> Members;
	GatherSwarm(Members);
	Members.RemoveAll([](const AVaelChainCrab* Crab) { return Crab->ChainState != EVaelChainCrabState::Loose; });
	if (Members.Num() < Data->MinTowerCrabs)
	{
		return;
	}

	// The bottom crab: the one nearest the middle of the swarm, so the others have a short way
	FVector Middle = FVector::ZeroVector;
	for (const AVaelChainCrab* Crab : Members)
	{
		Middle += Crab->GetActorLocation();
	}
	Middle /= Members.Num();
	Members.Sort([&Middle](const AVaelChainCrab& A, const AVaelChainCrab& B)
	{
		return FVector::DistSquared2D(A.GetActorLocation(), Middle) < FVector::DistSquared2D(B.GetActorLocation(), Middle);
	});
	AVaelChainCrab* Base = Members[0];
	Members.Sort([Base](const AVaelChainCrab& A, const AVaelChainCrab& B)
	{
		return FVector::DistSquared2D(A.GetActorLocation(), Base->GetActorLocation()) < FVector::DistSquared2D(B.GetActorLocation(), Base->GetActorLocation());
	});

	Tower.Reset();
	const int32 Count = FMath::Min(Members.Num(), Data->MaxTowerCrabs);
	for (int32 Level = 0; Level < Count; ++Level)
	{
		AVaelChainCrab* Crab = Members[Level];
		Crab->TowerLevel = Level;
		Crab->Below = Level > 0 ? Members[Level - 1] : nullptr;
		Crab->ApproachClock = 0.0f;
		Crab->JumpClock = 0.0f;
		Crab->Bump = 0.0f;
		Crab->BumpVelocity = 0.0f;
		Crab->YawJitter = Level > 0 ? FMath::FRandRange(-7.0f, 7.0f) : 0.0f;
		Crab->ChainState = Level == 0 ? EVaelChainCrabState::Base : EVaelChainCrabState::Approach;
		Tower.Add(Crab);
	}

	// The bottom crab turns to the players and settles
	if (Target != nullptr)
	{
		Base->FaceTowards(Target->GetActorLocation());
	}
	Base->GetCharacterMovement()->StopMovementImmediately();

	bTowerUp = false;
	TowerClock = 0.0f;
	UE_LOG(LogVael, Log, TEXT("Kettenkrabben: tower of %d starts at %s"), Count, *Base->GetActorLocation().ToCompactString());
}

void AVaelChainCrab::UpdateLeader(float DeltaSeconds)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	GroupCooldown -= DeltaSeconds;

	// Forget crabs that died or fell
	int32 Standing = 0;
	for (const TWeakObjectPtr<AVaelChainCrab>& Crab : Tower)
	{
		Standing += Crab.IsValid() && !Crab->IsDead() && Crab->TowerLevel >= 0 ? 1 : 0;
	}

	if (Tower.IsEmpty() || Standing == 0)
	{
		Tower.Reset();
		bTowerUp = false;
		float Distance = 0.0f;
		const AActor* Target = FindTarget(Data->TowerRange * GetTimeOfDayAwareness(), &Distance);
		if (Target != nullptr && GroupCooldown <= 0.0f)
		{
			StartTower(Target);
		}
		return;
	}

	// Up once every crab sits; it stands a while, then falls apart by itself
	bool bAllSeated = true;
	for (const TWeakObjectPtr<AVaelChainCrab>& Crab : Tower)
	{
		if (Crab.IsValid() && Crab->TowerLevel > 0 && Crab->ChainState != EVaelChainCrabState::Seated)
		{
			bAllSeated = false;
		}
	}
	if (bAllSeated && !bTowerUp)
	{
		bTowerUp = true;
		TowerClock = 0.0f;
		UE_LOG(LogVael, Log, TEXT("Kettenkrabben: tower of %d is up"), Standing);
	}
	TowerClock += DeltaSeconds;
	if ((bTowerUp && TowerClock > Data->TowerDuration) || (!bTowerUp && TowerClock > 12.0f))
	{
		ToppleFrom(0);
	}
}

void AVaelChainCrab::ToppleFrom(int32 Level)
{
	AVaelChainCrab* Leader = GetLeader();
	if (Leader == nullptr)
	{
		return;
	}

	FVector Middle = GetActorLocation();
	if (Leader->Tower.IsValidIndex(0) && Leader->Tower[0].IsValid())
	{
		Middle = Leader->Tower[0]->GetActorLocation();
	}

	for (const TWeakObjectPtr<AVaelChainCrab>& Crab : Leader->Tower)
	{
		if (Crab.IsValid() && Crab->TowerLevel >= Level)
		{
			Crab->FallOff(Crab->GetActorLocation() - Middle);
		}
	}
	if (Level == 0)
	{
		Leader->Tower.Reset();
		Leader->bTowerUp = false;
		Leader->GroupCooldown = Leader->GetData<UVaelChainCrabData>()->TowerCooldown;
	}
	else
	{
		Leader->bTowerUp = false;
		Leader->TowerClock = Leader->GetData<UVaelChainCrabData>()->TowerDuration - 2.0f;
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
		return;
	}

	if (GetLeader() == this)
	{
		UpdateLeader(DeltaSeconds);
	}

	// Tower places are kept even while stunned or frozen: a dazed crab still sits where it sits
	switch (ChainState)
	{
	case EVaelChainCrabState::Jumping:
		UpdateJump(DeltaSeconds);
		break;
	case EVaelChainCrabState::Seated:
		UpdateSeat(DeltaSeconds);
		UpdateLightning(DeltaSeconds);
		break;
	default:
		break;
	}

	// Sockets glow after a click and fade
	SocketGlow = FMath::Max(SocketGlow - DeltaSeconds * 3.0f, 0.0f);
	SetFactoryGlow(SocketGlow * 0.6f);
}

void AVaelChainCrab::TickBehavior(float DeltaSeconds)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	switch (ChainState)
	{
	case EVaelChainCrabState::Base:
		// Holds still under the tower
		GetCharacterMovement()->StopMovementImmediately();
		return;
	case EVaelChainCrabState::Approach:
		UpdateApproach(DeltaSeconds);
		return;
	case EVaelChainCrabState::Jumping:
	case EVaelChainCrabState::Seated:
		return;
	default:
		break;
	}

	// Loose: scuttles at the nearest player and pinches
	PinchCooldown -= DeltaSeconds;
	float Distance = 0.0f;
	AActor* Target = FindTarget(Data->AggroRange * GetTimeOfDayAwareness(), &Distance);
	if (Target == nullptr)
	{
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
		if (UVaelLegIKComponent* Legs = GetFactoryLegs())
		{
			Legs->AddBodyJolt((Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() * 6.0f);
		}
	}
}

// ---------------------------------------------------------------- climbing

bool AVaelChainCrab::GetSocketFor(const FString& LegName, FVector& OutSpot) const
{
	UPoseableMeshComponent* FactoryPose = GetFactoryMesh();
	if (FactoryPose == nullptr || !LegName.StartsWith(TEXT("leg_")))
	{
		return false;
	}
	const FName Socket(*(TEXT("socket_") + LegName.Mid(4)));
	if (FactoryPose->GetBoneIndex(Socket) == INDEX_NONE)
	{
		return false;
	}
	OutSpot = FactoryPose->GetBoneLocationByName(Socket, EBoneSpaces::WorldSpace);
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

	// It stands as the crab below stands, a little turned, swaying with the height of the tower
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	const float Time = GetWorld()->GetTimeSeconds();
	const float Sway = Data->SwayPerLevel * FMath::Min(TowerLevel, 6) * 0.5f;
	const FQuat SwayQuat = FRotator(FMath::Sin(Time * 2.3f + SwayPhase) * Sway, YawJitter, FMath::Cos(Time * 1.9f + SwayPhase * 1.3f) * Sway).Quaternion();
	OutRotation = Under->GetActorQuat() * SwayQuat;
	const FVector Up = OutRotation.GetUpVector();
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	OutLocation = Middle + Up * (Data->StackLift + HalfHeight - Bump);
	return true;
}

void AVaelChainCrab::LockFeetToBelow(float Alpha)
{
	UVaelLegIKComponent* Legs = GetFactoryLegs();
	const AVaelChainCrab* Under = Below.Get();
	if (Legs == nullptr || Under == nullptr)
	{
		return;
	}
	const float Sink = GetData<UVaelChainCrabData>()->SocketSink;
	TArray<FVector> Spots;
	Spots.SetNum(Legs->GetNumLegs());
	for (int32 Leg = 0; Leg < Legs->GetNumLegs(); ++Leg)
	{
		FVector Spot;
		if (!Under->GetSocketFor(Legs->GetLegName(Leg), Spot))
		{
			Spot = Legs->GetFootLocation(Leg);
		}
		Spots[Leg] = Spot - Under->GetActorUpVector() * Sink;
	}
	Legs->SetFootLocks(Spots, Alpha, 0.0f);
}

void AVaelChainCrab::UpdateApproach(float DeltaSeconds)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	AVaelChainCrab* Under = Below.Get();
	if (Under == nullptr || Under->IsDead() || Under->TowerLevel < 0)
	{
		SetTowerMode(false);
		ChainState = EVaelChainCrabState::Loose;
		TowerLevel = -1;
		return;
	}
	ApproachClock += DeltaSeconds;

	// Its turn comes when the crab below sits, or is far enough through its own jump
	const bool bUnderReady = Under->ChainState == EVaelChainCrabState::Base || Under->ChainState == EVaelChainCrabState::Seated
		|| (Under->ChainState == EVaelChainCrabState::Jumping && Under->JumpClock / Data->JumpTime >= Data->JumpOverlap);
	const AVaelChainCrab* Base = Under;
	while (Base->Below.IsValid())
	{
		Base = Base->Below.Get();
	}
	const float ToBase = FVector::Dist2D(GetActorLocation(), Base->GetActorLocation());
	if (bUnderReady && (ToBase < Data->JumpReach || ApproachClock > 3.0f))
	{
		JumpStart = GetActorLocation();
		JumpStartRotation = GetActorQuat();
		JumpClock = 0.0f;
		ChainState = EVaelChainCrabState::Jumping;
		SetTowerMode(true);
		if (UVaelLegIKComponent* Legs = GetFactoryLegs())
		{
			Legs->SetCurl(0.7f);
		}
		return;
	}
	// Waits for its turn at the foot of the tower, a little apart from the others
	if (ToBase > Data->JumpReach * 0.7f)
	{
		MoveTowards(Base->GetActorLocation(), Data->MoveSpeed);
	}
	else
	{
		FaceTowards(Base->GetActorLocation());
	}
}

void AVaelChainCrab::UpdateJump(float DeltaSeconds)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	FVector Seat;
	FQuat SeatRotation;
	if (!ComputeSeat(Seat, SeatRotation))
	{
		FallOff(FVector(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f), 0.0f));
		return;
	}

	JumpClock += DeltaSeconds;
	const float Alpha = FMath::Clamp(JumpClock / Data->JumpTime, 0.0f, 1.0f);

	// Quick out, slowing at the top, quick down onto the seat; the arc rises above the higher end
	const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 1.6f);
	const float Top = FMath::Max(Seat.Z, JumpStart.Z) + Data->JumpArc;
	const float StraightZ = FMath::Lerp(JumpStart.Z, Seat.Z, Eased);
	const float ArcZ = FMath::Lerp(JumpStart.Z, Top, FMath::Sin(Alpha * UE_HALF_PI)) * (1.0f - Alpha) + Seat.Z * Alpha;
	FVector Location = FMath::Lerp(JumpStart, Seat, Eased);
	Location.Z = FMath::Max(StraightZ, ArcZ + FMath::Sin(Alpha * UE_PI) * Data->JumpArc * 0.5f);
	const FQuat Rotation = FQuat::Slerp(JumpStartRotation, SeatRotation, FMath::Min(Alpha * 1.4f, 1.0f));
	SetActorLocationAndRotation(Location, Rotation);

	// Legs tucked in the air, spread out over the sockets at the end and reaching into them
	if (UVaelLegIKComponent* Legs = GetFactoryLegs())
	{
		const float Reach = FMath::Clamp((Alpha - 0.55f) / 0.45f, 0.0f, 1.0f);
		Legs->SetCurl(0.7f * (1.0f - Reach));
		if (Reach > 0.0f)
		{
			LockFeetToBelow(Reach * Reach);
		}
		Legs->SetExtraBodyTilt(FRotator(FMath::Sin(Alpha * UE_PI) * -14.0f, 0.0f, 0.0f));
	}

	if (Alpha >= 1.0f)
	{
		ChainState = EVaelChainCrabState::Seated;
		ClickIn();
	}
}

void AVaelChainCrab::UpdateSeat(float DeltaSeconds)
{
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

	FVector Seat;
	FQuat SeatRotation;
	if (ComputeSeat(Seat, SeatRotation))
	{
		SetActorLocationAndRotation(Seat, SeatRotation);
		LockFeetToBelow(1.0f);
	}

	// The top crab of a standing tower rears up with its claws to the sky
	const AVaelChainCrab* Leader = GetLeader();
	const bool bTop = Leader != nullptr && Leader->bTowerUp && Leader->Tower.Num() > 0 && Leader->Tower.Last().Get() == this;
	if (UVaelLegIKComponent* Legs = GetFactoryLegs())
	{
		Legs->SetExtraBodyTilt(FRotator(bTop ? -16.0f - (WarningClock >= 0.0f ? 6.0f : 0.0f) : 0.0f, 0.0f, 0.0f));
	}
}

void AVaelChainCrab::ClickIn()
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	++ClickCount;
	LockFeetToBelow(1.0f);
	if (UVaelLegIKComponent* Legs = GetFactoryLegs())
	{
		Legs->SetCurl(0.0f);
		Legs->SetExtraBodyTilt(FRotator::ZeroRotator);
	}

	// Lands a little deep and springs up into place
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

	// Turquoise sparks out of the sockets
	if (const AVaelChainCrab* Lower = Below.Get())
	{
		FVector Middle = FVector::ZeroVector;
		int32 Num = 0;
		if (const UVaelLegIKComponent* Legs = GetFactoryLegs())
		{
			for (int32 Leg = 0; Leg < Legs->GetNumLegs(); ++Leg)
			{
				FVector Spot;
				if (Lower->GetSocketFor(Legs->GetLegName(Leg), Spot))
				{
					Middle += Spot;
					++Num;
				}
			}
		}
		Middle = Num > 0 ? Middle / Num : Lower->GetActorLocation();

		FVaelDebris Sparks;
		Sparks.Count = 14;
		Sparks.Spread = 22.0f;
		Sparks.Speed = 260.0f;
		Sparks.Lift = 160.0f;
		Sparks.Gravity = 900.0f;
		Sparks.Drag = 3.0f;
		Sparks.Lifetime = 0.32f;
		Sparks.MinSize = 1.2f;
		Sparks.MaxSize = 2.6f;
		Sparks.Color = CrabSocketColor;
		Sparks.Glow = 8.0f;
		Sparks.bSoft = true;
		Sparks.bLandOnGround = false;
		AVaelDebrisBurst::Spawn(this, Middle, Sparks);
	}

	PlayKlack(1.0f + 0.035f * TowerLevel);
}

void AVaelChainCrab::PlayKlack(float Pitch)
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
	UGameplayStatics::SpawnSoundAtLocation(this, Wave, GetActorLocation(), FRotator::ZeroRotator, 1.0f, Pitch * FMath::FRandRange(0.96f, 1.04f), 0.0f, KlackAttenuation);
}

void AVaelChainCrab::SetTowerMode(bool bInTower)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (bInTower)
	{
		Movement->StopMovementImmediately();
		Movement->SetMovementMode(MOVE_None);
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	}
	else
	{
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Movement->SetMovementMode(MOVE_Falling);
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
	const bool bWasUp = ChainState == EVaelChainCrabState::Seated || ChainState == EVaelChainCrabState::Jumping;
	ChainState = EVaelChainCrabState::Loose;
	TowerLevel = -1;
	Below.Reset();
	Bump = 0.0f;
	BumpVelocity = 0.0f;
	WarningClock = -1.0f;
	SetTowerMode(false);

	// Off the tower outwards, turning over a little, and lies dazed
	const FRotator Upright(0.0f, GetActorRotation().Yaw, 0.0f);
	SetActorRotation(Upright);
	if (bWasUp)
	{
		const FVector Out = (Away.GetSafeNormal2D().IsNearlyZero() ? FVector(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f), 0.0f).GetSafeNormal() : Away.GetSafeNormal2D());
		LaunchCharacter(Out * FMath::FRandRange(180.0f, 320.0f) + FVector(0.0f, 0.0f, FMath::FRandRange(120.0f, 260.0f)), true, true);
		if (UVaelLegIKComponent* Legs = GetFactoryLegs())
		{
			Legs->SetCurl(0.6f);
		}
	}
	Stun(GetData<UVaelChainCrabData>()->FallDaze);
}

// ---------------------------------------------------------------- lightning

void AVaelChainCrab::UpdateLightning(float DeltaSeconds)
{
	const UVaelChainCrabData* Data = GetData<UVaelChainCrabData>();
	const AVaelChainCrab* Leader = GetLeader();
	if (Leader == nullptr || !Leader->bTowerUp || Leader->Tower.Num() == 0 || Leader->Tower.Last().Get() != this)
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
	const AActor* Target = FindTarget(Data->TowerRange * 1.3f, &Distance);
	if (Target == nullptr)
	{
		StrikeCountdown = 0.5f;
		return;
	}
	StrikeCountdown = Data->StrikeInterval * FMath::FRandRange(0.85f, 1.15f);
	WarningClock = 0.0f;
	SparkCountdown = 0.0f;
	FVector Ground;
	StrikeSpot = FindGround(GetWorld(), Target->GetActorLocation(), Ground) ? Ground : Target->GetActorLocation();
}

// ---------------------------------------------------------------- damage

void AVaelChainCrab::OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags)
{
	Super::OnDamageTaken(Damage, DamageTags);

	// Hitting the bottom crab of a tower hard enough topples it
	if (ChainState == EVaelChainCrabState::Base)
	{
		BaseDamage += Damage;
		if (BaseDamage >= GetData<UVaelChainCrabData>()->BaseBreakDamage)
		{
			BaseDamage = 0.0f;
			ToppleFrom(0);
		}
	}
}

void AVaelChainCrab::Die()
{
	const int32 Level = TowerLevel;
	const bool bInTower = ChainState == EVaelChainCrabState::Seated || ChainState == EVaelChainCrabState::Base || ChainState == EVaelChainCrabState::Jumping;
	if (bInTower)
	{
		// Everything above falls; the dead one drops out of the tower
		ToppleFrom(Level == 0 ? 0 : Level + 1);
		ChainState = EVaelChainCrabState::Loose;
		TowerLevel = -1;
		SetTowerMode(false);
	}
	Super::Die();
}

#undef LOCTEXT_NAMESPACE
