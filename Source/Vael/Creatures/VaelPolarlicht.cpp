// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelPolarlicht.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
	const TCHAR* PolarlichtMaterial = TEXT("/Game/Vael/Kreaturen/Sturmzinnen/M_Sturm_Polarlicht.M_Sturm_Polarlicht");
	constexpr int32 PolarSpalten = 40;
	constexpr float PolarHoehe = 820.0f;
	constexpr float PolarFallZeit = 0.55f;
	constexpr float PolarAusblenden = 0.9f;
}

AVaelPolarlicht::AVaelPolarlicht()
{
	PrimaryActorTick.bCanEverTick = true;
	Curtain = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Curtain"));
	Curtain->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Curtain->SetCastShadow(false);
	Curtain->bUseAsyncCooking = true;
	RootComponent = Curtain;
	InitialLifeSpan = 10.0f;
}

AVaelPolarlicht* AVaelPolarlicht::Spawn(UWorld* World, const FVector& Ground, float InRadius, float InSeconds, const FLinearColor& Foot, const FLinearColor& Top)
{
	if (World == nullptr)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVaelPolarlicht* Light = World->SpawnActor<AVaelPolarlicht>(Ground, FRotator::ZeroRotator, Params);
	if (Light == nullptr)
	{
		return nullptr;
	}
	Light->Radius = InRadius;
	Light->Seconds = InSeconds;
	Light->SetLifeSpan(InSeconds + 1.0f);
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, PolarlichtMaterial))
	{
		Light->Material = UMaterialInstanceDynamic::Create(Base, Light);
		Light->Material->SetVectorParameterValue(TEXT("FarbeA"), Foot);
		Light->Material->SetVectorParameterValue(TEXT("FarbeB"), Top);
		Light->Material->SetScalarParameterValue(TEXT("Staerke"), 0.0f);
	}
	Light->Build();
	return Light;
}

void AVaelPolarlicht::Build()
{
	// Two rings: the curtain itself and a fainter one a little inside, folding against each other
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	const float Fall = FMath::Clamp(Age / PolarFallZeit, 0.0f, 1.0f);
	// it falls out of the sky: the foot comes down from high above, the hem lands last
	const float Drop = (1.0f - FMath::Square(Fall)) * 900.0f;
	for (int32 Ring = 0; Ring < 2; ++Ring)
	{
		const int32 Base = Vertices.Num();
		const float RingRadius = Radius * (Ring == 0 ? 1.0f : 0.82f);
		const float RingHeight = PolarHoehe * (Ring == 0 ? 1.0f : 0.8f);
		for (int32 Column = 0; Column <= PolarSpalten; ++Column)
		{
			const float Angle = UE_TWO_PI * Column / PolarSpalten;
			// the curtain folds in and out, slowly, and leans outwards to the top
			const float Fold = FMath::Sin(Angle * 5.0f + Age * (0.9f + Ring * 0.4f) + Ring * 1.3f) * 0.08f
				+ FMath::Sin(Angle * 2.0f - Age * 0.5f) * 0.05f;
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
			const FVector Foot = Out * RingRadius * (1.0f + Fold) + FVector(0.0f, 0.0f, 10.0f + Drop);
			const FVector Head = Out * RingRadius * (1.12f + Fold * 1.6f) + FVector(0.0f, 0.0f, RingHeight + Drop);
			const float U = Angle * RingRadius / 100.0f;
			Vertices.Add(Foot);
			Vertices.Add(Head);
			Normals.Add(-Out);
			Normals.Add(-Out);
			UVs.Add(FVector2D(U, 0.0f));
			UVs.Add(FVector2D(U, 1.0f));
			Colors.Add(FLinearColor::White);
			Colors.Add(FLinearColor::White);
			if (Column > 0)
			{
				const int32 A = Base + (Column - 1) * 2, B = A + 1, C = A + 2, D = A + 3;
				Triangles.Append({ A, C, B, B, C, D });
			}
		}
	}
	if (!bBuilt)
	{
		Curtain->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false);
		if (Material != nullptr)
		{
			Curtain->SetMaterial(0, Material);
		}
		bBuilt = true;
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
	if (Material != nullptr)
	{
		const float In = FMath::Clamp(Age / PolarFallZeit, 0.0f, 1.0f);
		const float Out = FMath::Clamp((Seconds - Age) / PolarAusblenden, 0.0f, 1.0f);
		// a flare as it lands, then a slow breathing
		const float Flare = 1.0f + 0.8f * FMath::Exp(-FMath::Square((Age - PolarFallZeit) / 0.18f));
		const float Breath = 1.0f + 0.15f * FMath::Sin(Age * 2.3f);
		Material->SetScalarParameterValue(TEXT("Staerke"), In * Out * Flare * Breath);
	}
	if (Age > Seconds)
	{
		Destroy();
	}
}
