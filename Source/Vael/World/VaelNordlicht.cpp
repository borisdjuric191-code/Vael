// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/VaelNordlicht.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "World/VaelRegion.h"
#include "World/VaelTimeOfDay.h"

namespace
{
	const TCHAR* NordlichtMaterial = TEXT("/Game/Vael/Kreaturen/Sturmzinnen/M_Sturm_Polarlicht.M_Sturm_Polarlicht");

	/** Ein Vorhang: Richtung vom Anker (Grad), Abstand, Länge, Fußhöhe, Höhe (cm), Farben unten und oben */
	struct FVorhang
	{
		float Richtung;
		float Abstand;
		float Laenge;
		float Fuss;
		float Hoehe;
		FLinearColor Unten;
		FLinearColor Oben;
	};

	const FVorhang Vorhaenge[] = {
		{ 20.0f, 4200.0f, 16000.0f, 1600.0f, 5200.0f, FLinearColor(0.05f, 1.0f, 0.45f), FLinearColor(0.1f, 0.55f, 1.0f) },
		{ 150.0f, 5600.0f, 14000.0f, 2200.0f, 4600.0f, FLinearColor(0.15f, 0.9f, 0.7f), FLinearColor(1.0f, 0.25f, 0.65f) },
		{ 265.0f, 3600.0f, 12000.0f, 1900.0f, 4000.0f, FLinearColor(0.2f, 0.5f, 1.0f), FLinearColor(0.15f, 1.0f, 0.5f) },
	};
	constexpr int32 Punkte = 48;
	/** So schnell zieht der Anker den Spielern nach (cm/s), damit man unter den Vorhängen hindurchgehen kann */
	constexpr float AnkerFolgen = 250.0f;
}

AVaelNordlicht::AVaelNordlicht()
{
	PrimaryActorTick.bCanEverTick = true;
	Curtains = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Curtains"));
	Curtains->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Curtains->SetCastShadow(false);
	Curtains->SetUsingAbsoluteLocation(true);
	Curtains->SetUsingAbsoluteRotation(true);
	RootComponent = Curtains;

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetUsingAbsoluteLocation(true);
	Glow->SetCastShadows(false);
	Glow->SetAttenuationRadius(9000.0f);
	Glow->SetSourceRadius(2000.0f);
	Glow->SetIntensity(0.0f);
}

AVaelNordlicht* AVaelNordlicht::Spawn(AVaelRegion* InRegion)
{
	UWorld* World = InRegion != nullptr ? InRegion->GetWorld() : nullptr;
	if (World == nullptr)
	{
		return nullptr;
	}
	FActorSpawnParameters Parameters;
	Parameters.Owner = InRegion;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVaelNordlicht* Light = World->SpawnActor<AVaelNordlicht>(AVaelNordlicht::StaticClass(), FTransform::Identity, Parameters);
	if (Light == nullptr)
	{
		return nullptr;
	}
	Light->Region = InRegion;
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, NordlichtMaterial))
	{
		for (const FVorhang& Vorhang : Vorhaenge)
		{
			UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, Light);
			Material->SetVectorParameterValue(TEXT("FarbeA"), Vorhang.Unten);
			Material->SetVectorParameterValue(TEXT("FarbeB"), Vorhang.Oben);
			Material->SetScalarParameterValue(TEXT("Staerke"), 0.0f);
			Light->Materials.Add(Material);
		}
	}
	return Light;
}

void AVaelNordlicht::Build(const FVector& Middle)
{
	for (int32 Section = 0; Section < UE_ARRAY_COUNT(Vorhaenge); ++Section)
	{
		const FVorhang& Vorhang = Vorhaenge[Section];
		const float Rad = FMath::DegreesToRadians(Vorhang.Richtung + 8.0f * FMath::Sin(Age * 0.03f + Section));
		const FVector Out(FMath::Cos(Rad), FMath::Sin(Rad), 0.0f);
		const FVector Along(-Out.Y, Out.X, 0.0f);
		const FVector Center = Middle + Out * Vorhang.Abstand;

		TArray<FVector> Vertices;
		TArray<int32> Triangles;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<FLinearColor> Colors;
		for (int32 Index = 0; Index < Punkte; ++Index)
		{
			const float T = Index / float(Punkte - 1);
			const float S = (T - 0.5f) * Vorhang.Laenge;
			// Der Vorhang biegt sich weit und faltet sich langsam, oben mehr als unten
			const float Bogen = FMath::Square(T - 0.5f) * Vorhang.Laenge * 0.35f;
			const float Falte = FMath::Sin(S * 0.0009f + Age * 0.35f + Section * 1.7f) * 700.0f
				+ FMath::Sin(S * 0.0023f - Age * 0.6f) * 260.0f;
			const FVector Foot = Center + Along * S - Out * Bogen + Out * Falte + FVector(0.0f, 0.0f, Vorhang.Fuss);
			const float Welle = 0.75f + 0.25f * FMath::Sin(S * 0.0015f + Age * 0.5f + Section);
			const FVector Head = Foot + Out * (Falte * 0.6f + 900.0f) + FVector(0.0f, 0.0f, Vorhang.Hoehe * Welle);
			Vertices.Add(Foot);
			Vertices.Add(Head);
			Normals.Add(-Out);
			Normals.Add(-Out);
			UVs.Add(FVector2D(S / 1000.0f, 0.0f));
			UVs.Add(FVector2D(S / 1000.0f, 1.0f));
			// die Enden laufen weich aus, und die Helligkeit wandert in Bändern über den Vorhang
			const float Rand = FMath::Clamp(FMath::Min(T, 1.0f - T) * 6.0f, 0.0f, 1.0f);
			const float Band = 0.55f + 0.45f * FMath::Sin(S * 0.0007f - Age * 0.8f + Section * 2.0f);
			const FLinearColor Alpha(1.0f, 1.0f, 1.0f, Rand * Band);
			Colors.Add(Alpha);
			Colors.Add(Alpha);
			if (Index > 0)
			{
				const int32 A = (Index - 1) * 2, B = A + 1, C = A + 2, D = A + 3;
				Triangles.Append({ A, C, B, B, C, D, A, B, C, B, D, C });
			}
		}
		if (!bBuilt)
		{
			Curtains->CreateMeshSection_LinearColor(Section, Vertices, Triangles, Normals, UVs, Colors, TArray<FProcMeshTangent>(), false);
			if (Materials.IsValidIndex(Section))
			{
				Curtains->SetMaterial(Section, Materials[Section]);
			}
		}
		else
		{
			Curtains->UpdateMeshSection_LinearColor(Section, Vertices, Normals, UVs, Colors, TArray<FProcMeshTangent>());
		}
	}
	bBuilt = true;
}

void AVaelNordlicht::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Region == nullptr)
	{
		return;
	}

	FVector Middle = FVector::ZeroVector;
	int32 Count = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Pawn = It->Get() != nullptr ? It->Get()->GetPawn() : nullptr;
		if (Pawn != nullptr && Region->Governs(Pawn->GetActorLocation()))
		{
			Middle += Pawn->GetActorLocation();
			++Count;
		}
	}
	if (Count > 0)
	{
		Middle /= Count;
		Anchor = Anchor.IsZero() ? Middle : FMath::VInterpConstantTo(Anchor, Middle, DeltaSeconds, AnkerFolgen);
	}
	if (Anchor.IsZero())
	{
		return;
	}

	// nur nachts, in der Dämmerung schwach; blendet weich ein und aus
	const float Night = UVaelTimeOfDay::NightFactorOf(this);
	const float Target = Wanted * FMath::Clamp(Night * 1.3f - 0.15f, 0.0f, 1.0f);
	Shown = FMath::FInterpConstantTo(Shown, Target, DeltaSeconds, 0.12f);

	Build(Anchor);
	const float Atem = 0.85f + 0.15f * FMath::Sin(Age * 0.7f);
	for (UMaterialInstanceDynamic* Material : Materials)
	{
		Material->SetScalarParameterValue(TEXT("Staerke"), Shown * Atem * 1.6f);
	}
	Curtains->SetVisibility(Shown > 0.001f);

	// farbiger Schein auf Schnee und Fels, wandert zwischen Grün, Türkis und Rosa
	const float Farbe = 0.5f + 0.5f * FMath::Sin(Age * 0.15f);
	const FLinearColor Licht = FMath::Lerp(FLinearColor(0.2f, 1.0f, 0.55f), FLinearColor(0.85f, 0.35f, 0.9f), Farbe * 0.6f);
	Glow->SetWorldLocation(Anchor + FVector(0.0f, 0.0f, 3500.0f));
	Glow->SetLightColor(Licht);
	Glow->SetIntensity(Shown * 9000.0f * Atem);
}
