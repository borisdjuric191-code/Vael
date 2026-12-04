// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/VaelWalkNet.h"
#include "EngineUtils.h"

AVaelWalkNet::AVaelWalkNet()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetHidden(true);
}

FVector AVaelWalkNet::Route(const UWorld* World, const FVector& From, const FVector& To)
{
	if (World == nullptr)
	{
		return To;
	}

	for (TActorIterator<AVaelWalkNet> It(World); It; ++It)
	{
		const FVector Center = It->GetActorLocation();
		if (FVector::Dist2D(From, Center) > It->Radius || FVector::Dist2D(To, Center) > It->Radius)
		{
			continue;
		}

		FVector Next;
		return It->FindNext(From, To, Next) ? Next : To;
	}

	return To;
}

bool AVaelWalkNet::FindNext(const FVector& From, const FVector& To, FVector& OutNext) const
{
	const bool bFromUpper = IsUpper(From);
	const bool bToUpper = IsUpper(To);
	const int32 Num = Points.Num();
	if ((!bFromUpper && !bToUpper) || Num == 0 || Ground.Num() != Num)
	{
		return false;
	}

	if (Adjacent.Num() != Num)
	{
		Adjacent.SetNum(Num);
		for (const FIntPoint& Link : Links)
		{
			if (Points.IsValidIndex(Link.X) && Points.IsValidIndex(Link.Y))
			{
				const float Length = FVector::Dist(Points[Link.X], Points[Link.Y]);
				Adjacent[Link.X].Emplace(Link.Y, Length);
				Adjacent[Link.Y].Emplace(Link.X, Length);
			}
		}
	}

	// Cost from every waypoint to the goal (Dijkstra from the goal side); Next leads one step closer, none means "go to To"
	TArray<float> ToGoal;
	TArray<int32> Next;
	TArray<bool> Done;
	ToGoal.Init(UE_BIG_NUMBER, Num);
	Next.Init(INDEX_NONE, Num);
	Done.Init(false, Num);
	for (int32 Index = 0; Index < Num; ++Index)
	{
		if (bToUpper && !Ground[Index])
		{
			const float Distance = FVector::Dist(Points[Index], To);
			if (Distance <= Reach)
			{
				ToGoal[Index] = Distance;
			}
		}
		else if (!bToUpper && Ground[Index])
		{
			ToGoal[Index] = FVector::Dist2D(Points[Index], To);
		}
	}

	for (;;)
	{
		int32 Best = INDEX_NONE;
		for (int32 Index = 0; Index < Num; ++Index)
		{
			if (!Done[Index] && ToGoal[Index] < UE_BIG_NUMBER && (Best == INDEX_NONE || ToGoal[Index] < ToGoal[Best]))
			{
				Best = Index;
			}
		}
		if (Best == INDEX_NONE)
		{
			break;
		}
		Done[Best] = true;
		for (const TPair<int32, float>& Neighbour : Adjacent[Best])
		{
			const float Cost = ToGoal[Best] + Neighbour.Value;
			if (Cost < ToGoal[Neighbour.Key])
			{
				ToGoal[Neighbour.Key] = Cost;
				Next[Neighbour.Key] = Best;
			}
		}
	}

	// The waypoint to join the net at: the cheapest way from here over it to the goal. From the ground any ground point, and
	// from anywhere a point right beside at about the same height (the points lie close along stairs and walks), so a creature
	// on the steps goes on up instead of back down, and nobody cuts a corner past a railing. Only someone up somewhere off the
	// net (on a heap, a tower top) may head for a farther point.
	int32 Start = INDEX_NONE;
	float StartCost = UE_BIG_NUMBER;
	for (int32 Pass = 0; Pass < 2 && Start == INDEX_NONE; ++Pass)
	{
		if (Pass == 1 && !bFromUpper)
		{
			break;
		}
		for (int32 Index = 0; Index < Num; ++Index)
		{
			if (ToGoal[Index] >= UE_BIG_NUMBER)
			{
				continue;
			}
			float Distance = 0.0f;
			if (Pass == 0 && !bFromUpper && Ground[Index])
			{
				Distance = FVector::Dist2D(From, Points[Index]);
			}
			else if (Pass == 0 && FVector::Dist2D(From, Points[Index]) < 180.0f && FMath::Abs(From.Z - Points[Index].Z) < 300.0f)
			{
				Distance = FVector::Dist(From, Points[Index]);
			}
			else if (Pass == 1 && !Ground[Index] && FVector::Dist(From, Points[Index]) <= Reach)
			{
				Distance = FVector::Dist(From, Points[Index]);
			}
			else
			{
				continue;
			}
			if (Distance + ToGoal[Index] < StartCost)
			{
				StartCost = Distance + ToGoal[Index];
				Start = Index;
			}
		}
	}
	if (Start == INDEX_NONE)
	{
		return false;
	}

	// Already standing on it: on to the next one
	int32 Index = Start;
	while (FVector::Dist2D(From, Points[Index]) < 120.0f && FMath::Abs(From.Z - Points[Index].Z) < 250.0f)
	{
		if (Next[Index] == INDEX_NONE)
		{
			OutNext = To;
			return true;
		}
		Index = Next[Index];
	}

	OutNext = Points[Index];
	return true;
}
