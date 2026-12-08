// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/VaelRefugeView.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

namespace
{
	FName InnerTag(FName RoofTag)
	{
		return FName(*(RoofTag.ToString() + TEXT("_Innen")));
	}
}

AVaelRefugeView::AVaelRefugeView()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

namespace
{
	/** Only pieces this close to the view belong to it, and it only works while a player is this close (cm, 2D) */
	constexpr float NearRadius = 9000.0f;
}

void AVaelRefugeView::BeginPlay()
{
	Super::BeginPlay();
	// the inner walls start hidden: nobody is inside yet
	for (const FVaelRefugeHouse& House : Houses)
	{
		Shown.Add(InnerTag(House.RoofTag), false);
	}
	Collect();
}

void AVaelRefugeView::Collect()
{
	TSet<FName> Wanted;
	for (const FVaelRefugeTerrace& Terrace : Terraces)
	{
		Wanted.Add(Terrace.Tag);
	}
	for (const FVaelRefugeHouse& House : Houses)
	{
		Wanted.Add(House.RoofTag);
		Wanted.Add(InnerTag(House.RoofTag));
	}
	Tagged.Reset();
	const FVector Axis = GetActorLocation();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->Tags.IsEmpty() || FVector::DistSquared2D(It->GetActorLocation(), Axis) > FMath::Square(NearRadius))
		{
			continue;
		}
		for (const FName& Tag : It->Tags)
		{
			if (Wanted.Contains(Tag))
			{
				Tagged.FindOrAdd(Tag).Add(*It);
			}
		}
	}
	// pieces that came in late take the state their tag already has
	for (const TPair<FName, bool>& Each : Shown)
	{
		if (const TArray<TWeakObjectPtr<AActor>>* List = Tagged.Find(Each.Key))
		{
			for (const TWeakObjectPtr<AActor>& Actor : *List)
			{
				if (Actor.IsValid() && Actor->IsHidden() == Each.Value)
				{
					Actor->SetActorHiddenInGame(!Each.Value);
				}
			}
		}
	}
}

bool AVaelRefugeView::Covers(const FVaelRefugeTerrace& Terrace, const FVector& Place) const
{
	const FVector Axis = GetActorLocation();
	const float Above = Axis.Z + Terrace.Height - Place.Z;
	if (Above < 120.0f)
	{
		return false;
	}
	// the point of the floor on the line from the player up to the camera
	const FVector Forward = FRotator(0.0f, CameraYaw, 0.0f).Vector();
	const FVector Seen = Place - Forward * (Above / FMath::Tan(FMath::DegreesToRadians(CameraPitch)));
	const FVector2D Offset(Seen.X - Axis.X, Seen.Y - Axis.Y);
	const float Radius = Offset.Size();
	if (Radius < Terrace.Radii.X - Margin || Radius > Terrace.Radii.Y + Margin)
	{
		return false;
	}
	const float Angle = FMath::RadiansToDegrees(FMath::Atan2(Offset.Y, Offset.X));
	const float Spread = FMath::RadiansToDegrees(Margin / FMath::Max(Radius, 1.0f));
	const float Middle = (Terrace.Angles.X + Terrace.Angles.Y) * 0.5f;
	const float Half = FMath::Abs(Terrace.Angles.Y - Terrace.Angles.X) * 0.5f + Spread;
	return FMath::Abs(FMath::FindDeltaAngleDegrees(Middle, Angle)) <= Half;
}

void AVaelRefugeView::SetShown(FName Tag, bool bShown)
{
	bool& Was = Shown.FindOrAdd(Tag, true);
	if (Was == bShown)
	{
		return;
	}
	Was = bShown;
	if (TArray<TWeakObjectPtr<AActor>>* List = Tagged.Find(Tag))
	{
		for (const TWeakObjectPtr<AActor>& Each : *List)
		{
			if (AActor* Actor = Each.Get())
			{
				Actor->SetActorHiddenInGame(!bShown);
			}
		}
	}
}

void AVaelRefugeView::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TArray<FVector> Players;
	bool bNear = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr)
		{
			Players.Add(Pawn->GetActorLocation());
			bNear |= FVector::DistSquared2D(Pawn->GetActorLocation(), GetActorLocation()) <= FMath::Square(NearRadius);
		}
	}
	if (!bNear)
	{
		CollectWait = 0.0f;
		return;
	}
	CollectWait -= DeltaSeconds;
	if (CollectWait <= 0.0f)
	{
		CollectWait = 3.0f;
		Collect();
	}
	// several entries may share a tag (a hanging bridge is a row of small pieces): it fades if any of them covers a player
	TMap<FName, bool> Covering;
	for (const FVaelRefugeTerrace& Terrace : Terraces)
	{
		bool& bCovering = Covering.FindOrAdd(Terrace.Tag, false);
		bCovering |= Players.ContainsByPredicate([this, &Terrace](const FVector& Place) { return Covers(Terrace, Place); });
	}
	for (const TPair<FName, bool>& Each : Covering)
	{
		SetShown(Each.Key, !Each.Value);
	}
	for (const FVaelRefugeHouse& House : Houses)
	{
		const FTransform Room(FRotator(0.0f, House.Yaw, 0.0f), House.Center);
		const bool bInside = Players.ContainsByPredicate([&Room, &House](const FVector& Place)
		{
			const FVector Local = Room.InverseTransformPosition(Place);
			return FMath::Abs(Local.X) <= House.Extent.X && FMath::Abs(Local.Y) <= House.Extent.Y && FMath::Abs(Local.Z) <= House.Extent.Z;
		});
		SetShown(House.RoofTag, !bInside);
		SetShown(InnerTag(House.RoofTag), bInside);
	}
}
