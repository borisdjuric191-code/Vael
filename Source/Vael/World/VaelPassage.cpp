// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/VaelPassage.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Player/VaelCharacter.h"
#include "UI/VaelNoticeSubsystem.h"
#include "World/VaelTravel.h"

namespace
{
	/** Seconds after going through in which no passage takes the same player again (no ping-pong between the mouths) */
	constexpr float PassageRest = 3.0f;
}

AVaelPassage::AVaelPassage()
{
	Mouth = CreateDefaultSubobject<USphereComponent>(TEXT("Mouth"));
	Mouth->SetSphereRadius(260.0f);
	Mouth->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Mouth->SetGenerateOverlapEvents(true);
	RootComponent = Mouth;
}

void AVaelPassage::BeginPlay()
{
	Super::BeginPlay();
	Mouth->OnComponentBeginOverlap.AddDynamic(this, &AVaelPassage::OnEnter);
}

void AVaelPassage::OnEnter(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
	bool bFromSweep, const FHitResult& SweepResult)
{
	AVaelCharacter* Player = Cast<AVaelCharacter>(OtherActor);
	if (Player == nullptr || Player->IsDowned() || !Player->IsPlayerControlled())
	{
		return;
	}

	// The same player may not bounce straight back through the mouth it came out of
	static TMap<TWeakObjectPtr<AActor>, double> LastPassage;
	const double Now = GetWorld()->GetTimeSeconds();
	if (const double* Last = LastPassage.Find(Player); Last != nullptr && Now - *Last < PassageRest)
	{
		return;
	}
	// Co-op (one shared camera): the whole group goes through together, in a small ring round the far mouth, like at a
	// cave entrance; downed players are carried along
	TArray<AVaelCharacter*> Group;
	for (TActorIterator<AVaelCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsPlayerControlled())
		{
			Group.Add(*It);
		}
	}
	Group.Remove(Player);
	Group.Insert(Player, 0);
	for (int32 Index = 0; Index < Group.Num(); ++Index)
	{
		LastPassage.Add(Group[Index], Now);
		const float Angle = UE_TWO_PI * Index / FMath::Max(1, Group.Num());
		VaelTravel::Land(Group[Index], Index == 0 ? Destination : Destination + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * 180.0f);
	}
	if (!Message.IsEmpty() && Player->IsLocallyControlled())
	{
		UVaelNoticeSubsystem::Post(this, Message, FText::GetEmpty(), FLinearColor(FColor(232, 214, 186)), 3.0f);
	}
}
