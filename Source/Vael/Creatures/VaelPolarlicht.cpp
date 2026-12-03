// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelPolarlicht.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
	const TCHAR* PolarlichtMaterial = TEXT("/Game/Vael/Kreaturen/Sturmzinnen/M_Sturm_Polarlicht.M_Sturm_Polarlicht");
	constexpr float PolarHoehe = 760.0f;
	constexpr float PolarFallZeit = 0.45f;
	constexpr float PolarAusblenden = 0.9f;
}

AVaelPolarlicht::AVaelPolarlicht()
{
	PrimaryActorTick.bCanEverTick = true;
	Curtain = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Curtain"));
	Curtain->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Curtain->SetCastShadow(false);
	RootComponent = Curtain;
	InitialLifeSpan = 15.0f;
}

AVaelPolarlicht* AVaelPolarlicht::Spawn(UWorld* World, const FVector& Start, float InSeconds, const FLinearColor& Foot, const FLinearColor& Top)
{
	if (World == nullptr)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// the mesh is built in world places: the actor stands at the origin, unturned
	AVaelPolarlicht* Light = World->SpawnActor<AVaelPolarlicht>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (Light == nullptr)
	{
		return nullptr;
	}
	Light->Seconds = InSeconds;
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, PolarlichtMaterial))
	{
		Light->Material = UMaterialInstanceDynamic::Create(Base, Light);
		Light->Material->SetVectorParameterValue(TEXT("FarbeA"), Foot);
		Light->Material->SetVectorParameterValue(TEXT("FarbeB"), Top);
		Light->Material->SetScalarParameterValue(TEXT("Staerke"), 1.0f);
	}
	Light->AddPoint(Start);
	return Light;
}

void AVaelPolarlicht::AddPoint(const FVector& Ground)
{
	if (FinishAge >= 0.0f || (Points.Num() > 0 && FVector::Dist2D(Points.Last(), Ground) < 25.0f))
	{
		return;
	}
	Points.Add(Ground);
	Births.Add(Age);
}

void AVaelPolarlicht::Finish()
{
	if (FinishAge < 0.0f)
	{
		FinishAge = Age;
	}
}

float AVaelPolarlicht::GetDistanceTo(const FVector& Location) const
{
	float Best = UE_BIG_NUMBER;
	const FVector Flat(Location.X, Location.Y, 0.0f);
	for (int32 Index = 1; Index < Points.Num(); ++Index)
	{
		// only what has come down burns
		if (Age - Births[Index] < PolarFallZeit)
		{
			break;
		}
		const FVector A(Points[Index - 1].X, Points[Index - 1].Y, 0.0f);
		const FVector B(Points[Index].X, Points[Index].Y, 0.0f);
		Best = FMath::Min(Best, FMath::PointDistToSegment(Flat, A, B));
	}
	return Best;
}

void AVaelPolarlicht::Build()
{
	if (Points.Num() < 2)
	{
		return;
	}
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	float Along = 0.0f;
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		const FVector Next = Points[FMath::Min(Index + 1, Points.Num() - 1)];
		const FVector Prev = Points[FMath::Max(Index - 1, 0)];
		const FVector Dir = (Next - Prev).GetSafeNormal2D();
		const FVector Side(-Dir.Y, Dir.X, 0.0f);
		if (Index > 0)
		{
			Along += FVector::Dist2D(Points[Index], Points[Index - 1]);
		}
		// each part falls out of the sky by itself, just behind the owl; the ends of the wall are lower
		const float Fall = FMath::Clamp((Age - Births[Index]) / PolarFallZeit, 0.0f, 1.0f);
		const float Drop = (1.0f - FMath::Square(Fall)) * 900.0f;
		const float Ende = FMath::Min(Index, Points.Num() - 1 - Index);
		const float Rand = FMath::Clamp(Ende / 4.0f, 0.25f, 1.0f);
		// the curtain folds slowly and leans to one side at the top
		const float Fold = FMath::Sin(Along * 0.012f + Age * 0.9f) * 35.0f + FMath::Sin(Along * 0.031f - Age * 1.6f) * 14.0f;
		const FVector Foot = Points[Index] + Side * Fold + FVector(0.0f, 0.0f, 10.0f + Drop);
		const FVector Head = Points[Index] + Side * (Fold * 1.8f + 90.0f) + FVector(0.0f, 0.0f, PolarHoehe * Rand + Drop);
		Vertices.Add(Foot);
		Vertices.Add(Head);
		Normals.Add(Side);
		Normals.Add(Side);
		UVs.Add(FVector2D(Along / 100.0f, 0.0f));
		UVs.Add(FVector2D(Along / 100.0f, 1.0f));
		// unfallen parts stay dark
		const FLinearColor Shown(1.0f, 1.0f, 1.0f, Fall);
		Colors.Add(Shown);
		Colors.Add(Shown);
		if (Index > 0)
		{
			const int32 A = (Index - 1) * 2, B = A + 1, C = A + 2, D = A + 3;
			Triangles.Append({ A, C, B, B, C, D });
		}
	}
	if (BuiltPoints != Points.Num())
	{
		Curtain->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false);
		if (Material != nullptr)
		{
			Curtain->SetMaterial(0, Material);
		}
		BuiltPoints = Points.Num();
	}
	else
	{
		Curtain->UpdateMeshSection_LinearColor(0, Vertices, Normals, UVs, Colors, TArray<FProcMeshTangent>());
	}
}

void AVaelPolarlicht::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	Build();
	if (FinishAge >= 0.0f && Material != nullptr)
	{
		const float Out = FMath::Clamp((FinishAge + Seconds - Age) / PolarAusblenden, 0.0f, 1.0f);
		const float Breath = 1.0f + 0.15f * FMath::Sin(Age * 2.3f);
		Material->SetScalarParameterValue(TEXT("Staerke"), Out * Breath);
	}
	if (FinishAge >= 0.0f && Age > FinishAge + Seconds)
	{
		Destroy();
	}
}
