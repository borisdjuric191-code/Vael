// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/VaelWildlife.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

AVaelWildlife::AVaelWildlife()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AVaelWildlife::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorLocation();
	Random.Initialize(GetTypeHash(GetName()) ^ GetTypeHash(Home.X));
	if (AnimalMesh == nullptr)
	{
		SetActorTickEnabled(false);
		return;
	}
	const FBox Box = AnimalMesh->GetBoundingBox();
	MeshExtent = FMath::Max(Box.GetSize().GetMax(), 1.0f);
	MeshBottom = Box.Min.Z;
	if (CompanionMesh != nullptr)
	{
		const FBox C = CompanionMesh->GetBoundingBox();
		CompanionExtent = FMath::Max(C.GetSize().GetMax(), 1.0f);
		CompanionCenter = C.GetCenter();
	}
	for (int32 i = 0; i < Count; ++i)
	{
		FAnimal A;
		A.Body = NewObject<UStaticMeshComponent>(this);
		A.Body->SetStaticMesh(AnimalMesh);
		A.Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		A.Body->SetMobility(EComponentMobility::Movable);
		A.Body->SetupAttachment(RootComponent);
		A.Body->SetUsingAbsoluteLocation(true);
		A.Body->SetUsingAbsoluteRotation(true);
		A.Body->SetUsingAbsoluteScale(true);
		A.Body->SetCastShadow(Size > 25.0f);
		A.Body->RegisterComponent();
		A.Scale = Size * (1.0f + Random.FRandRange(-SizeVariation, SizeVariation)) / MeshExtent;
		A.Phase = Random.FRandRange(0.0f, 10.0f);
		A.Yaw = Random.FRandRange(0.0f, 360.0f);
		A.Wait = Random.FRandRange(0.0f, GrazeTime.Y);
		const FVector Start = Home + FVector(Random.FRandRange(-1.0f, 1.0f), Random.FRandRange(-1.0f, 1.0f), 0.0f) * Radius * 0.4f;
		A.Location = Start;
		if (Move == EVaelWildlifeMove::Ground || Move == EVaelWildlifeMove::Crawl)
		{
			Ground(Start, A.Location);
			A.Target = A.Location;
		}
		else if (Move == EVaelWildlifeMove::Flight)
		{
			A.Orbit = Random.FRandRange(0.0f, 2.0f * PI);
			A.OrbitRadius = Random.FRandRange(0.45f, 1.0f) * Radius;
			A.OrbitHeight = Random.FRandRange(Heights.X, Heights.Y);
			A.Turn = Random.FRand() < 0.5f ? 1.0f : -1.0f;
			A.Speed = Speed * Random.FRandRange(0.85f, 1.15f);
		}
		else
		{
			A.Location.Z = Home.Z + Random.FRandRange(Heights.X, Heights.Y);
			A.Target = A.Location;
		}
		if (CompanionMesh != nullptr && i == 0)
		{
			A.Companion = NewObject<UStaticMeshComponent>(this);
			A.Companion->SetStaticMesh(CompanionMesh);
			A.Companion->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			A.Companion->SetMobility(EComponentMobility::Movable);
			A.Companion->SetupAttachment(RootComponent);
			A.Companion->SetUsingAbsoluteLocation(true);
			A.Companion->SetUsingAbsoluteRotation(true);
			A.Companion->SetUsingAbsoluteScale(true);
			A.Companion->RegisterComponent();
			A.Companion->SetWorldScale3D(FVector(CompanionSize / CompanionExtent));
		}
		Animals.Add(A);
	}
	for (FAnimal& A : Animals)
	{
		Apply(A, 0.0f, 0.0f, 0.0f);
	}
}

bool AVaelWildlife::Ground(const FVector& At, FVector& Out) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VaelWildlife), false, this);
	const FVector From(At.X, At.Y, At.Z + 3000.0f);
	const FVector To(At.X, At.Y, At.Z - 6000.0f);
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params))
	{
		Out = Hit.ImpactPoint;
		return true;
	}
	Out = At;
	return false;
}

FVector AVaelWildlife::PickTarget(const FVector& From) const
{
	const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
	const float Dist = FMath::FRandRange(0.15f, 1.0f) * Radius;
	FVector Want = Home + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Dist;
	Want.Z = From.Z;
	return Want;
}

void AVaelWildlife::SetAwake(bool bAwake)
{
	if (bAwake == bAwakeNow)
	{
		return;
	}
	bAwakeNow = bAwake;
	for (FAnimal& A : Animals)
	{
		A.Body->SetVisibility(bAwake);
		if (A.Companion)
		{
			A.Companion->SetVisibility(bAwake);
		}
	}
}

void AVaelWildlife::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Player = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
	CheckTimer -= DeltaSeconds;
	if (CheckTimer <= 0.0f)
	{
		CheckTimer = 1.0f;
		const bool bNear = Pawn == nullptr || FVector::DistSquared2D(Player, Home) < FMath::Square(WakeDistance + Radius);
		SetAwake(bNear);
	}
	if (!bAwakeNow)
	{
		return;
	}
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	for (FAnimal& A : Animals)
	{
		switch (Move)
		{
		case EVaelWildlifeMove::Flight:
			TickFlight(A, Dt);
			break;
		case EVaelWildlifeMove::Hover:
			TickHover(A, Dt);
			break;
		default:
			TickGround(A, Dt, Player, Pawn != nullptr);
			break;
		}
	}
}

void AVaelWildlife::TickGround(FAnimal& A, float Dt, const FVector& Player, bool bHasPlayer)
{
	const bool bCrawl = Move == EVaelWildlifeMove::Crawl;
	// the player near: run off, away from them (snails do not care)
	if (!bCrawl && bHasPlayer && FleeDistance > 0.0f && FVector::Dist2D(Player, A.Location) < FleeDistance)
	{
		FVector Away = (A.Location - Player).GetSafeNormal2D();
		if (Away.IsNearlyZero())
		{
			Away = FVector::ForwardVector;
		}
		A.Target = A.Location + Away * FleeDistance * 1.2f;
		// they do not leave their home for good: past the radius they turn along it
		const FVector Off = A.Target - Home;
		if (Off.Size2D() > Radius * 1.6f)
		{
			A.Target = Home + Off.GetSafeNormal2D() * Radius * 1.6f + FVector::CrossProduct(Away, FVector::UpVector) * Radius * 0.5f;
		}
		A.bFleeing = true;
		A.Wait = 0.0f;
	}
	FVector To = A.Target - A.Location;
	To.Z = 0.0f;
	const float Dist = To.Size();
	float Pitch = 0.0f;
	float Lift = 0.0f;
	if (A.Wait > 0.0f && !A.bFleeing)
	{
		// grazing: the head goes down and comes up again now and then
		A.Wait -= Dt;
		A.Phase += Dt;
		Pitch = bCrawl ? 0.0f : -6.0f * FMath::Clamp(FMath::Sin(A.Phase * 0.7f) * 1.6f, 0.0f, 1.0f);
		A.GaitWant = 0.0f;
		if (A.Wait <= 0.0f)
		{
			A.Target = PickTarget(A.Location);
		}
	}
	else if (Dist < 30.0f)
	{
		A.bFleeing = false;
		A.Wait = FMath::FRandRange(GrazeTime.X, GrazeTime.Y);
		A.GaitWant = 0.0f;
	}
	else
	{
		const float V = A.bFleeing ? FleeSpeed : Speed;
		const FVector Dir = To / Dist;
		const float WantYaw = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
		const float DeltaYaw = FMath::FindDeltaAngleDegrees(A.Yaw, WantYaw);
		A.Yaw += FMath::Clamp(DeltaYaw, -240.0f * Dt, 240.0f * Dt);
		// walk where it looks, slower while it still turns
		const float Facing = FMath::Clamp(FMath::Cos(FMath::DegreesToRadians(DeltaYaw)), 0.15f, 1.0f);
		const FVector Fwd(FMath::Cos(FMath::DegreesToRadians(A.Yaw)), FMath::Sin(FMath::DegreesToRadians(A.Yaw)), 0.0f);
		FVector Next = A.Location + Fwd * FMath::Min(V * Facing * Dt, Dist);
		FVector Floor;
		if (Ground(Next, Floor) && FMath::Abs(Floor.Z - A.Location.Z) < 120.0f)
		{
			Next.Z = Floor.Z;
			A.Location = Next;
		}
		else
		{
			A.Target = PickTarget(A.Location);  // a wall or a drop: somewhere else
		}
		const float Rate = (A.bFleeing ? 1.6f : 1.0f) * StepRate;
		A.Phase += Dt * Rate * 2.0f * PI;
		// the legs: one stride cycle per two bobs (the diagonal pairs take turns)
		A.Gait += Dt * Rate * PI;
		A.GaitWant = A.bFleeing ? 1.4f : 1.0f;
		Lift = bCrawl ? 0.0f : FMath::Abs(FMath::Sin(A.Phase)) * Bob * (A.bFleeing ? 1.6f : 1.0f);
		Pitch = bCrawl ? 0.0f : FMath::Sin(A.Phase * 2.0f) * 1.5f;
		if (A.Companion)
		{
			A.Roll += V * Facing * Dt / FMath::Max(CompanionSize * 0.5f, 1.0f);
		}
	}
	Apply(A, Pitch, 0.0f, Lift, bCrawl ? FVector(1.0f + 0.04f * FMath::Sin(A.Phase * 0.8f), 1.0f, 1.0f) : FVector::OneVector);
	A.Phase += bCrawl ? Dt : 0.0f;
}

void AVaelWildlife::TickFlight(FAnimal& A, float Dt)
{
	// a wide loop round home that breathes in and out, the height drifting
	A.Phase += Dt;
	A.Orbit += A.Turn * A.Speed * Dt / FMath::Max(A.OrbitRadius, 100.0f);
	const float R = A.OrbitRadius * (1.0f + 0.25f * FMath::Sin(A.Phase * 0.21f));
	const float H = A.OrbitHeight + 0.15f * (Heights.Y - Heights.X) * FMath::Sin(A.Phase * 0.33f);
	const FVector Was = A.Location;
	A.Location = Home + FVector(FMath::Cos(A.Orbit) * R, FMath::Sin(A.Orbit) * R, H);
	const FVector Vel = (A.Location - Was) / FMath::Max(Dt, 0.001f);
	if (!Vel.IsNearlyZero())
	{
		A.Yaw = FMath::RadiansToDegrees(FMath::Atan2(Vel.Y, Vel.X));
	}
	const float WantBank = -A.Turn * FMath::Clamp(FMath::RadiansToDegrees(A.Speed / FMath::Max(R, 100.0f)) * 0.9f, 8.0f, 32.0f);
	A.Bank = FMath::FInterpTo(A.Bank, WantBank, Dt, 2.0f);
	// beats in bursts, then glides: the body bobs with the beat
	const float Beat = FMath::Max(0.0f, FMath::Sin(A.Phase * 0.5f));
	const float Lift = Beat * FMath::Sin(A.Phase * StepRate * 2.0f * PI) * Bob;
	// the wings beat with the bob (down stroke lifts the body), small fliers never glide long
	A.Gait = A.Phase * StepRate * 2.0f * PI;
	A.GaitWant = Size < 40.0f ? FMath::Max(Beat, 0.55f) : FMath::Max(Beat, 0.08f);
	const float Pitch = FMath::Clamp(Vel.Z * 0.02f, -12.0f, 12.0f);
	Apply(A, Pitch, A.Bank, Lift);
}

void AVaelWildlife::TickHover(FAnimal& A, float Dt)
{
	A.Phase += Dt;
	FVector To = A.Target - A.Location;
	if (To.Size() < 40.0f)
	{
		A.Target = PickTarget(A.Location);
		A.Target.Z = Home.Z + FMath::FRandRange(Heights.X, Heights.Y);
	}
	else
	{
		A.Location += To.GetSafeNormal() * Speed * Dt;
		const float WantYaw = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
		A.Yaw += FMath::Clamp(FMath::FindDeltaAngleDegrees(A.Yaw, WantYaw), -40.0f * Dt, 40.0f * Dt);
	}
	// a slow pulse: squeezes and stretches, rises a little with each push
	const float Pulse = FMath::Sin(A.Phase * StepRate * 2.0f * PI);
	A.Gait = A.Phase * StepRate * 2.0f * PI;
	A.GaitWant = 1.0f;
	Apply(A, 0.0f, 0.0f, Pulse * Bob, FVector(1.0f + 0.06f * Pulse, 1.0f + 0.06f * Pulse, 1.0f - 0.08f * Pulse));
}

void AVaelWildlife::Apply(FAnimal& A, float Pitch, float Roll, float Lift, FVector Squash)
{
	const FRotator Heading(Pitch, A.Yaw, Roll);
	const FQuat Q = Heading.Quaternion() * FRotator(0.0f, FrontYaw, 0.0f).Quaternion();
	const float S = A.Scale;
	// the mesh's bottom on the ground (Ground/Crawl); fliers and floaters hang by their middle
	const bool bOnGround = Move == EVaelWildlifeMove::Ground || Move == EVaelWildlifeMove::Crawl;
	const FVector Foot = bOnGround ? FVector(0.0f, 0.0f, -MeshBottom * S) : FVector::ZeroVector;
	A.Body->SetWorldLocationAndRotation(A.Location + Foot + FVector(0.0f, 0.0f, Lift), Q);
	A.Body->SetWorldScale3D(Squash * S);
	// legs and wings move in the material (custom primitive data 0 beat, 1 strength); eased so a stop is no snap
	A.GaitAmount = FMath::FInterpTo(A.GaitAmount, A.GaitWant, GetWorld()->GetDeltaSeconds(), 5.0f);
	A.Body->SetCustomPrimitiveDataFloat(0, FMath::Fmod(A.Gait, 2.0f * PI * 64.0f));
	A.Body->SetCustomPrimitiveDataFloat(1, A.GaitAmount);
	if (A.Companion)
	{
		const FVector Fwd = Heading.Vector().GetSafeNormal2D();
		const float Reach = A.Scale * MeshExtent * 0.55f + CompanionSize * 0.5f;
		FVector At = A.Location + Fwd * Reach;
		FVector Floor;
		if (Ground(At, Floor))
		{
			At.Z = Floor.Z;
		}
		const float CS = CompanionSize / CompanionExtent;
		const FQuat Rolled = FRotator(0.0f, A.Yaw, 0.0f).Quaternion() * FQuat(FVector::RightVector, A.Roll);
		// it rolls round its own middle, not round the pivot of the model
		A.Companion->SetWorldLocationAndRotation(At + FVector(0.0f, 0.0f, CompanionSize * 0.5f) - Rolled.RotateVector(CompanionCenter * CS), Rolled);
		A.Companion->SetWorldScale3D(FVector(CS));
	}
}
