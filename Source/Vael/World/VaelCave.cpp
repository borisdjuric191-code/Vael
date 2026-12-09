// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/VaelCave.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "HAL/PlatformTime.h"
#include "Story/VaelQuestSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Player/VaelCharacter.h"
#include "Player/VaelPlayerController.h"
#include "Save/VaelSaveSubsystem.h"
#include "UI/VaelNoticeSubsystem.h"
#include "Vael.h"
#include "World/VaelTravel.h"

namespace
{
	/** Seconds after a level starts in which no mouth takes anyone (while the group is still being put down); whoever stands in
	 *  the mouth when it is over is taken then */
	constexpr float MouthRest = 1.0f;

	/** Root tunnel: seconds it takes to cover the screen before the level opens, and to clear after the group arrived */
	constexpr double TunnelIn = 0.9;
	constexpr double TunnelOut = 1.8;
}

AVaelCaveEntrance::AVaelCaveEntrance()
{
	Mouth = CreateDefaultSubobject<USphereComponent>(TEXT("Mouth"));
	Mouth->SetSphereRadius(220.0f);
	Mouth->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	Mouth->SetGenerateOverlapEvents(true);
	RootComponent = Mouth;
}

void AVaelCaveEntrance::BeginPlay()
{
	Super::BeginPlay();
	Mouth->SetSphereRadius(MouthRadius);
	Mouth->OnComponentBeginOverlap.AddDynamic(this, &AVaelCaveEntrance::OnEnter);
	if (HintRadius > MouthRadius && !Hint.IsEmpty())
	{
		HintArea = NewObject<USphereComponent>(this);
		HintArea->SetupAttachment(RootComponent);
		HintArea->SetSphereRadius(HintRadius);
		HintArea->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
		HintArea->SetGenerateOverlapEvents(true);
		HintArea->RegisterComponent();
		HintArea->OnComponentBeginOverlap.AddDynamic(this, &AVaelCaveEntrance::OnNear);
	}
	if (bRootTunnel)
	{
		Glow = NewObject<UPointLightComponent>(this);
		Glow->SetupAttachment(RootComponent);
		Glow->SetRelativeLocation(FVector(0.0f, 0.0f, 120.0f));
		Glow->SetIntensityUnits(ELightUnits::Candelas);
		Glow->SetAttenuationRadius(700.0f);
		Glow->SetCastShadows(false);
		Glow->RegisterComponent();
		RefreshGlow();
	}
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		TArray<AActor*> Inside;
		Mouth->GetOverlappingActors(Inside, AVaelCharacter::StaticClass());
		for (AActor* Each : Inside)
		{
			TryTake(Cast<AVaelCharacter>(Each));
		}
	}), MouthRest + 0.1f, false);
}

void AVaelCaveEntrance::OnEnter(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
	bool bFromSweep, const FHitResult& SweepResult)
{
	TryTake(Cast<AVaelCharacter>(OtherActor));
}

void AVaelCaveEntrance::OnNear(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
	bool bFromSweep, const FHitResult& SweepResult)
{
	const AVaelCharacter* Player = Cast<AVaelCharacter>(OtherActor);
	const float Now = GetWorld()->GetTimeSeconds();
	if (Player == nullptr || !Player->IsPlayerControlled() || Now - LastHint < 8.0f)
	{
		return;
	}
	LastHint = Now;
	UVaelNoticeSubsystem::Post(this, Hint, Message, FLinearColor(FColor(232, 214, 186)), 3.0f);
}

bool AVaelCaveEntrance::IsOpen() const
{
	const UVaelQuestSubsystem* Quests = UVaelQuestSubsystem::Get(this);
	return RequiredFlag.IsNone() || (Quests != nullptr && Quests->HasFlag(RequiredFlag));
}

void AVaelCaveEntrance::RefreshGlow()
{
	if (Glow != nullptr)
	{
		// a sleeping knot only glimmers, an open one shines warm
		const bool bOpen = IsOpen();
		Glow->SetIntensity(bOpen ? 40.0f : 4.0f);
		Glow->SetLightColor(bOpen ? FLinearColor(1.0f, 0.72f, 0.38f) : FLinearColor(0.45f, 0.75f, 0.55f));
	}
}

void AVaelCaveEntrance::TryTake(AVaelCharacter* Player)
{
	UVaelCaveTravel* Travel = UVaelCaveTravel::Get(this);
	if (Player == nullptr || Player->IsDowned() || !Player->IsPlayerControlled() || Travel == nullptr || Travel->IsTravelling()
		|| (TargetLevel.IsNone() && !bInLevel) || GetWorld()->GetTimeSeconds() < MouthRest)
	{
		return;
	}
	if (!IsOpen())
	{
		const float Now = GetWorld()->GetTimeSeconds();
		UVaelQuestSubsystem* Quests = UVaelQuestSubsystem::Get(this);
		if (bWakesOnTouch && Quests != nullptr)
		{
			// the first touch wakes the knot; the group goes on the next step in
			Quests->SetFlag(RequiredFlag);
			LastLocked = Now;
			RefreshGlow();
			UE_LOG(LogVael, Log, TEXT("Wurzelpfad %s woke up"), *RequiredFlag.ToString());
			UVaelNoticeSubsystem::Post(this, WakeMessage, Message, FLinearColor(FColor(255, 196, 120)), 5.0f);
		}
		else if (Now - LastLocked > 6.0f)
		{
			LastLocked = Now;
			UVaelNoticeSubsystem::Post(this, LockedHint, Message, FLinearColor(FColor(170, 190, 170)), 3.5f);
		}
		return;
	}
	// right after waking, a moment before it takes anyone, so the message can be read
	if (GetWorld()->GetTimeSeconds() - LastLocked < 2.5f)
	{
		return;
	}
	if (bInLevel)
	{
		Travel->Hop(this, Destination, Message, bRootTunnel);
		return;
	}
	Travel->Travel(this, TargetLevel, ReturnPlace, Message, bRootTunnel);
}

// ---------------------------------------------------------------- travel

UVaelCaveTravel* UVaelCaveTravel::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext != nullptr ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World != nullptr ? World->GetGameInstance() : nullptr;
	return GameInstance != nullptr ? GameInstance->GetSubsystem<UVaelCaveTravel>() : nullptr;
}

float UVaelCaveTravel::GetTunnelAlpha(float& OutSeconds) const
{
	if (!bTunnel)
	{
		OutSeconds = 0.0f;
		return 0.0f;
	}
	const double Now = FPlatformTime::Seconds();
	OutSeconds = static_cast<float>(Now - TunnelStart);
	if (TunnelArrived <= 0.0)
	{
		return FMath::SmoothStep(0.0f, 1.0f, static_cast<float>((Now - TunnelStart) / TunnelIn));
	}
	return 1.0f - FMath::SmoothStep(0.0f, 1.0f, static_cast<float>((Now - TunnelArrived) / TunnelOut));
}

void UVaelCaveTravel::Travel(const UObject* WorldContext, FName Level, const FVector2D& Place, const FText& Message, bool bRootTunnel)
{
	UWorld* World = WorldContext != nullptr ? WorldContext->GetWorld() : nullptr;
	if (World == nullptr || bTravelling)
	{
		return;
	}
	// What everyone carries goes along: the next level reads it back when its players are set up
	if (UVaelSaveSubsystem* Save = UVaelSaveSubsystem::Get(WorldContext))
	{
		Save->CaptureForTravel();
	}
	PendingLevel = Level;
	PendingPlace = Place;
	PendingMessage = Message;
	Landed.Reset();
	bTravelling = true;
	UE_LOG(LogVael, Log, TEXT("Cave travel: %s -> %s, landing at %s%s"), *UWorld::RemovePIEPrefix(World->GetMapName()), *Level.ToString(),
		Place.IsZero() ? TEXT("the PlayerStart") : *Place.ToString(), bRootTunnel ? TEXT(" (Wurzelpfad)") : TEXT(""));
	bTunnel = bRootTunnel;
	TunnelStart = FPlatformTime::Seconds();
	TunnelArrived = 0.0;
	if (!bRootTunnel)
	{
		UGameplayStatics::OpenLevel(World, Level);
		return;
	}
	// The tunnel covers the screen first; while the level loads the frozen picture is the tunnel
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(World, [World, Level]()
	{
		UGameplayStatics::OpenLevel(World, Level);
	}), static_cast<float>(TunnelIn) + 0.05f, false);
}

void UVaelCaveTravel::Hop(const UObject* WorldContext, const FVector& Place, const FText& Message, bool bRootTunnel)
{
	UWorld* World = WorldContext != nullptr ? WorldContext->GetWorld() : nullptr;
	if (World == nullptr || bHopping)
	{
		return;
	}
	bHopping = true;
	UE_LOG(LogVael, Log, TEXT("Cave hop in %s to %s%s"), *UWorld::RemovePIEPrefix(World->GetMapName()), *Place.ToCompactString(),
		bRootTunnel ? TEXT(" (Wurzelpfad)") : TEXT(""));
	TWeakObjectPtr<UWorld> WeakWorld(World);
	auto Arrive = [this, WeakWorld, Place, Message]()
	{
		UWorld* ArriveWorld = WeakWorld.Get();
		if (ArriveWorld == nullptr)
		{
			bHopping = false;
			bTunnel = false;
			return;
		}
		// A short rest so the mouth at the other end doesn't take the group straight back
		FTimerHandle Rest;
		ArriveWorld->GetTimerManager().SetTimer(Rest, FTimerDelegate::CreateWeakLambda(this, [this]() { bHopping = false; }), 2.5f, false);
		int32 Slot = 0;
		for (TActorIterator<AVaelCharacter> It(ArriveWorld); It; ++It)
		{
			if (!It->IsPlayerControlled())
			{
				continue;
			}
			const float Angle = Slot++ * HALF_PI + 0.4f;
			VaelTravel::Land(*It, FVector2D(Place) + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * 180.0f, Place.Z + 220.0f, Place.Z - 150.0f);
		}
		if (!Message.IsEmpty())
		{
			UVaelNoticeSubsystem::Post(ArriveWorld, Message, FText::GetEmpty(), FLinearColor(FColor(232, 214, 186)), 3.5f);
		}
		if (bTunnel)
		{
			// the tunnel stays a moment longer while the ground there streams in, then clears
			FTimerHandle Clear;
			ArriveWorld->GetTimerManager().SetTimer(Clear, FTimerDelegate::CreateWeakLambda(this, [this, WeakWorld]()
			{
				TunnelArrived = FPlatformTime::Seconds();
				if (UWorld* ClearWorld = WeakWorld.Get())
				{
					FTimerHandle Done;
					ClearWorld->GetTimerManager().SetTimer(Done, FTimerDelegate::CreateWeakLambda(this, [this]() { bTunnel = false; }),
						static_cast<float>(TunnelOut) + 0.2f, false);
				}
			}), 0.8f, false);
		}
	};
	if (!bRootTunnel)
	{
		Arrive();
		return;
	}
	// Through the root tunnel: it covers the screen first, then the group is carried
	bTunnel = true;
	TunnelStart = FPlatformTime::Seconds();
	TunnelArrived = 0.0;
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, Arrive), static_cast<float>(TunnelIn) + 0.05f, false);
}

void UVaelCaveTravel::OnPlayerReady(AVaelCharacter* Player)
{
	if (Player == nullptr || PendingLevel.IsNone() || UWorld::RemovePIEPrefix(Player->GetWorld()->GetMapName()) != PendingLevel.ToString())
	{
		return;
	}
	bTravelling = false;
	if (bTunnel && TunnelArrived <= 0.0)
	{
		TunnelArrived = FPlatformTime::Seconds();
		// the tunnel clears, then it is over
		FTimerHandle Handle;
		Player->GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]() { bTunnel = false; }),
			static_cast<float>(TunnelOut) + 0.2f, false);
	}
	const AVaelPlayerController* Controller = Player->GetController<AVaelPlayerController>();
	const int32 Slot = Controller != nullptr ? Controller->GetPlayerSlot() : 0;
	if (Landed.Contains(Slot))
	{
		return;
	}
	Landed.Add(Slot);
	if (!PendingPlace.IsZero())
	{
		// side by side in front of the mouth
		const float Angle = Slot * HALF_PI + 0.4f;
		VaelTravel::Land(Player, PendingPlace + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * 180.0f);
	}
	if (!PendingMessage.IsEmpty() && Slot == 0)
	{
		UVaelNoticeSubsystem::Post(Player, PendingMessage, FText::GetEmpty(), FLinearColor(FColor(232, 214, 186)), 3.5f);
	}
}
