// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelSchattensturm.h"

#include "Combat/VaelCombatStatics.h"
#include "Creatures/VaelAngst.h"
#include "Creatures/VaelCreature.h"
#include "Creatures/VaelPollenBurst.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Player/VaelCharacter.h"

AVaelSchattensturm::AVaelSchattensturm()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

AVaelSchattensturm* AVaelSchattensturm::Raise(UWorld* World, const FVector& InCenter, float InRadius, AActor* InSource)
{
	if (World == nullptr)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVaelSchattensturm* Storm = World->SpawnActor<AVaelSchattensturm>(InCenter, FRotator::ZeroRotator, Params);
	if (Storm != nullptr)
	{
		Storm->Center = InCenter;
		Storm->Radius = InRadius + 600.0f;  // it rolls in from further out
		Storm->TargetRadius = InRadius;
		Storm->Source = InSource;
	}
	return Storm;
}

void AVaelSchattensturm::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const AVaelCreature* Boss = Cast<AVaelCreature>(Source.Get());
	if (Boss == nullptr || Boss->IsDead())
	{
		Destroy();
		return;
	}

	Radius = FMath::FInterpConstantTo(Radius, TargetRadius, DeltaSeconds, 120.0f);
	Spin += DeltaSeconds * 0.35f;

	// the wall: puffs of black smoke and violet Nid rising along the ring, drifting with the turn
	PuffClock -= DeltaSeconds;
	while (PuffClock <= 0.0f)
	{
		PuffClock += 0.12f;
		const float Angle = Spin + FMath::FRandRange(0.0f, 2.0f * PI);
		const float Reach = Radius + FMath::FRandRange(-60.0f, 220.0f);
		FVector Place = Center + FVector(FMath::Cos(Angle) * Reach, FMath::Sin(Angle) * Reach, 0.0f);
		AVaelCreature::FindGround(GetWorld(), Place + FVector(0.0f, 0.0f, 400.0f), Place);
		Place.Z += FMath::FRandRange(40.0f, 260.0f);
		const bool bNid = FMath::FRand() < 0.18f;
		AVaelPollenBurst::Spawn(GetWorld(), Place, FMath::FRandRange(160.0f, 280.0f),
			bNid ? FLinearColor(0.35f, 0.03f, 0.3f) : FLinearColor(0.012f, 0.008f, 0.018f),
			FLinearColor(0.03f, 0.0f, 0.05f), FMath::FRandRange(2.2f, 3.2f));
	}

	// whoever stands out in the storm burns with Nid and gathers fear
	HurtClock -= DeltaSeconds;
	const bool bHurt = HurtClock <= 0.0f;
	if (bHurt)
	{
		HurtClock += 1.0f;
	}
	for (TActorIterator<AVaelCharacter> It(GetWorld()); It; ++It)
	{
		AVaelCharacter* Player = *It;
		if (Player->IsDowned() || FVector::Dist2D(Player->GetActorLocation(), Center) < Radius)
		{
			FearClocks.Remove(Player);
			continue;
		}
		if (bHurt)
		{
			UVaelCombatStatics::DealDamage(Source.Get(), Player, DamagePerSecond * UVaelAngst::GetSusceptibility(Player), EVaelElement::Mark);
		}
		float& Clock = FearClocks.FindOrAdd(Player, FearEvery);
		Clock -= DeltaSeconds;
		if (Clock <= 0.0f)
		{
			Clock += FearEvery;
			UVaelAngst::AddFear(Player, 1);
		}
	}
}
