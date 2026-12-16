// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/VaelHerzschlag.h"

#include "Components/LightComponent.h"
#include "Engine/Light.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"

namespace
{
	const FName PulseTag(TEXT("VaelHerzPuls"));
	const FName BeatName(TEXT("Schlag"));
}

AVaelHerzschlag::AVaelHerzschlag()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Collection = TSoftObjectPtr<UMaterialParameterCollection>(FSoftObjectPath(TEXT("/Game/Vael/Welt/Herz/MPC_Herzschlag.MPC_Herzschlag")));
}

void AVaelHerzschlag::BeginPlay()
{
	Super::BeginPlay();
	LoadedCollection = Collection.LoadSynchronous();
	GatherLights();
	UE_LOG(LogTemp, Display, TEXT("Herzschlag: %d lights beat along"), Lights.Num());
}

void AVaelHerzschlag::GatherLights()
{
	for (auto It = Lights.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			It.RemoveCurrent();
		}
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (!It->ActorHasTag(PulseTag))
		{
			continue;
		}
		TArray<ULightComponent*> Found;
		It->GetComponents<ULightComponent>(Found);
		for (ULightComponent* Light : Found)
		{
			if (!Lights.Contains(Light))
			{
				Lights.Add(Light, Light->Intensity);
			}
		}
	}
}

float AVaelHerzschlag::Shape(float Seconds)
{
	// lub: a hard swell and slow ebb; dub: weaker, a third of a second later; then silence
	const float Lub = FMath::Exp(-FMath::Square((Seconds - 0.08f) / 0.11f));
	const float Dub = 0.62f * FMath::Exp(-FMath::Square((Seconds - 0.42f) / 0.12f));
	return FMath::Clamp(0.08f + FMath::Max(Lub, Dub), 0.0f, 1.0f);
}

bool AVaelHerzschlag::AnyPlayerNear() const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Pawn = It->Get() != nullptr ? It->Get()->GetPawn() : nullptr;
		if (Pawn != nullptr && FVector::Dist2D(Pawn->GetActorLocation(), GetActorLocation()) < Radius)
		{
			return true;
		}
	}
	return false;
}

void AVaelHerzschlag::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	NearCheck -= DeltaSeconds;
	if (NearCheck <= 0.0f)
	{
		NearCheck = 1.0f;
		bNear = AnyPlayerNear();
		if (bNear)
		{
			GatherLights();
		}
	}
	if (!bNear)
	{
		return;
	}
	const float Period = 60.0f / FMath::Max(BeatsPerMinute, 1.0f);
	Phase = FMath::Fmod(Phase + DeltaSeconds, Period);
	Beat = Shape(Phase);
	if (LoadedCollection != nullptr)
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, LoadedCollection, BeatName, Beat);
	}
	const float Scale = 1.0f - LightSwing * 0.5f + LightSwing * Beat;
	for (const TPair<TWeakObjectPtr<ULightComponent>, float>& Light : Lights)
	{
		if (ULightComponent* Component = Light.Key.Get())
		{
			Component->SetIntensity(Light.Value * Scale);
		}
	}
}
