// Copyright Epic Games, Inc. All Rights Reserved.

#include "Debug/VaelShowcase.h"
#include "Combat/VaelCombatStatics.h"
#include "Camera/CameraActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/CameraComponent.h"
#include "Creatures/VaelCreatureData.h"
#include "Creatures/VaelHornBeetle.h"
#include "Magic/VaelWaterBolt.h"
#include "Magic/VaelWaterGeyser.h"
#include "Magic/VaelWaterWave.h"
#include "Magic/VaelWaterPuddle.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Player/VaelCharacter.h"
#include "UnrealClient.h"
#include "Vael.h"
#include "World/VaelWildlife.h"
#include "Components/StaticMeshComponent.h"

namespace
{
	/** Seconds before the first picture, so the level and the creatures have settled */
	constexpr float ShowcaseWarmUp = 4.0f;
}

AVaelShowcase::AVaelShowcase()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

bool AVaelShowcase::IsRequested()
{
	FString Value;
	return FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcase="), Value);
}

void AVaelShowcase::BeginPlay()
{
	Super::BeginPlay();

	FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcase="), NumShots);
	FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcaseInterval="), Interval);
	NumShots = FMath::Max(NumShots, 1);
	Interval = FMath::Max(Interval, 0.2f);

	FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcaseFire="), FireTime);
	Countdown = ShowcaseWarmUp;

	// Pictures of the menus are taken while the game is paused
	SetTickableWhenPaused(true);

	UE_LOG(LogVael, Display, TEXT("Showcase: %d pictures every %.1f s"), NumShots, Interval);
}

void AVaelShowcase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Age += DeltaSeconds;

	// Optional console command once the player is there, underscores for spaces: -VaelShowcaseCmd=VaelSpawn_Glutkriecher_2;
	// -VaelShowcaseCmdEvery=<seconds> repeats it, like a spell cast again and again
	FString Command;
	float CommandTime = 1.0f;
	float CommandEvery = 0.0f;
	FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcaseCmdAt="), CommandTime);
	FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcaseCmdEvery="), CommandEvery);
	const bool bCommandDue = !bCommandDone ? Age > CommandTime : CommandEvery > 0.0f && Age > NextCommandAge;
	if (bCommandDue && FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcaseCmd="), Command, false))
	{
		bCommandDone = true;
		NextCommandAge = Age + CommandEvery;
		if (APlayerController* PlayerController = GetWorld()->GetFirstPlayerController())
		{
			// Steps joined by ~ run one per repeat, the last one again and again, like VaelCast_W_-15~VaelCast_W_-15~VaelCast_WWW_-15
			TArray<FString> Steps;
			Command.TrimQuotes().ParseIntoArray(Steps, TEXT("~"));
			const FString Step = Steps.IsEmpty() ? FString() : Steps[FMath::Min(NumCommandsRun++, Steps.Num() - 1)];

			// Several commands of one step joined by +, like VaelLearnAll+VaelCast_WWW_-15
			TArray<FString> Commands;
			Step.ParseIntoArray(Commands, TEXT("+"));
			for (const FString& Single : Commands)
			{
				PlayerController->ConsoleCommand(Single.Replace(TEXT("_"), TEXT(" ")), true);
			}
		}
	}

	// -VaelShowcaseFly=<yaw>: the first player flies (or walks) that way for 2.5 s and stops for 1.5 s, again and again, to see lean and braking
	float FlyYaw = 0.0f;
	if (FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcaseFly="), FlyYaw) && FMath::Fmod(Age, 4.0f) < 2.5f)
	{
		const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
		if (APawn* PlayerPawn = PlayerController != nullptr ? PlayerController->GetPawn() : nullptr)
		{
			PlayerPawn->AddMovementInput(FRotator(0.0f, FlyYaw, 0.0f).Vector());
		}
	}

	// -VaelShowcaseCircle=<radius cm>: after the first command step the first player walks round and round a circle about
	// where it stands (a new circle after a teleport); a long walk without paths to get stuck on (footprint protocol)
	float CircleRadius = 0.0f;
	if (NumCommandsRun > 0 && FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcaseCircle="), CircleRadius) && CircleRadius > 100.0f)
	{
		const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
		if (APawn* PlayerPawn = PlayerController != nullptr ? PlayerController->GetPawn() : nullptr)
		{
			const FVector Here = PlayerPawn->GetActorLocation();
			if (!bCircleCentre || FVector::Dist2D(Here, CircleCentre) > CircleRadius * 2.0f)
			{
				CircleCentre = Here + FVector(CircleRadius, 0.0f, 0.0f);
				bCircleCentre = true;
			}
			const FVector Out = (Here - CircleCentre).GetSafeNormal2D();
			// along the circle, leaning back in when it drifts out or in
			const float Off = (FVector::Dist2D(Here, CircleCentre) - CircleRadius) / CircleRadius;
			PlayerPawn->AddMovementInput((FVector(-Out.Y, Out.X, 0.0f) - Out * FMath::Clamp(Off * 2.0f, -0.6f, 0.6f)).GetSafeNormal2D());
		}
	}

	// -VaelShowcaseWalkTo=X,Y (world metres): the first player walks there with real movement input after the first command
	// step; logs every second where it is and whether it got there or got stuck (a wall in the way)
	FString WalkText;
	// a finished walk test ends the game at once (the check with the pictures below was not always reached)
	if (bWalkDone && FParse::Param(FCommandLine::Get(), TEXT("VaelShowcaseWalkQuit")))
	{
		UE_LOG(LogVael, Display, TEXT("Showcase: walk done"));
		FPlatformMisc::RequestExit(false);
		return;
	}
	if (NumCommandsRun > 0 && FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcaseWalkTo="), WalkText, false))
	{
		// Several points separated by ; are walked one after the other; a stuck point is skipped after logging it
		TArray<FString> Points;
		WalkText.ParseIntoArray(Points, TEXT(";"));
		TArray<FString> Parts;
		if (Points.IsValidIndex(WalkIndex))
		{
			Points[WalkIndex].ParseIntoArray(Parts, TEXT(","));
		}
		const APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
		APawn* PlayerPawn = PlayerController != nullptr ? PlayerController->GetPawn() : nullptr;
		// While a travel holds the pawn still (waiting for its ground to stream in) the walk waits too
		const UCharacterMovementComponent* WalkMovement = PlayerPawn != nullptr ? PlayerPawn->FindComponentByClass<UCharacterMovementComponent>() : nullptr;
		if (PlayerPawn != nullptr && Parts.Num() >= 2 && !bWalkDone && (WalkMovement == nullptr || WalkMovement->MovementMode != MOVE_None))
		{
			const FVector Target(FCString::Atof(*Parts[0]) * 100.0, FCString::Atof(*Parts[1]) * 100.0, PlayerPawn->GetActorLocation().Z);
			const FVector Here = PlayerPawn->GetActorLocation();
			const float Left = FVector::Dist2D(Here, Target);
			if (Left < 80.0f)
			{
				UE_LOG(LogVael, Display, TEXT("[WalkTest] reached %d %s after %.1f s"), WalkIndex, *Target.ToCompactString(), Age - WalkStart);
				WalkStart = -1.0f;
				WalkDetours = 0;
				WalkDetourUntil = -1.0f;
				bWalkDone = ++WalkIndex >= Points.Num();
			}
			else
			{
				if (WalkStart < 0.0f)
				{
					WalkStart = Age;
					WalkCheckTime = Age;
					WalkCheckLocation = Here;
				}
				const FVector Toward = (Target - Here).GetSafeNormal2D();
				if (Age < WalkDetourUntil)
				{
					// Round the obstacle: mostly sideways, a little forward
					PlayerPawn->AddMovementInput((FVector(-Toward.Y, Toward.X, 0.0f) * WalkDetourSide + Toward * 0.3f).GetSafeNormal2D());
				}
				else
				{
					PlayerPawn->AddMovementInput(Toward);
				}
				if (Age - WalkCheckTime > 1.0f)
				{
					const float Moved = FVector::Dist2D(Here, WalkCheckLocation);
					UE_LOG(LogVael, Display, TEXT("[WalkTest] at %s, %.0f cm left, moved %.0f cm"), *Here.ToCompactString(), Left, Moved);
					// Something in the way: first try to walk round it (alternating sides, a little longer each time), like a player
					// steering past a post or a stone; only a wall that can't be got round counts as stuck
					if (Moved < 20.0f && Age - WalkStart > 2.0f && WalkDetours < 10)
					{
						++WalkDetours;
						WalkDetourSide = (((WalkDetours - 1) / 2) % 2 == 0) ? 1.0f : -1.0f;
						WalkDetourUntil = Age + 0.6f + 0.35f * WalkDetours;
						UE_LOG(LogVael, Display, TEXT("[WalkTest] around %d (try %d) at %s"), WalkIndex, WalkDetours, *Here.ToCompactString());
					}
					else if (Moved < 20.0f && Age - WalkStart > 2.0f)
					{
						WalkDetours = 0;
						WalkDetourUntil = -1.0f;
						UE_LOG(LogVael, Display, TEXT("[WalkTest] STUCK %d at %s, %.0f cm before the target"), WalkIndex, *Here.ToCompactString(), Left);
						WalkStart = -1.0f;
						bWalkDone = ++WalkIndex >= Points.Num();
						// What is in the way: a capsule sweep towards the target
						TArray<FHitResult> Hits;
						FCollisionQueryParams Query(TEXT("WalkTest"), false, PlayerPawn);
						const FVector Ahead = (Target - Here).GetSafeNormal2D();
						GetWorld()->SweepMultiByChannel(Hits, Here, Here + Ahead * 150.0f, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(40.0f, 80.0f), Query);
						for (const FHitResult& Hit : Hits)
						{
							UE_LOG(LogVael, Display, TEXT("[WalkTest] blocked by %s (%s) component %s at %s, component at %s"), *GetNameSafe(Hit.GetActor()),
								Hit.GetActor() != nullptr ? *Hit.GetActor()->GetActorNameOrLabel() : TEXT("-"), *GetNameSafe(Hit.GetComponent()), *Hit.ImpactPoint.ToCompactString(),
								Hit.GetComponent() != nullptr ? *Hit.GetComponent()->GetComponentLocation().ToCompactString() : TEXT("-"));
							if (const FBodyInstance* Body = Hit.GetComponent() != nullptr ? Hit.GetComponent()->GetBodyInstance() : nullptr)
							{
								const FBox BodyBox = Body->GetBodyBounds();
								UE_LOG(LogVael, Display, TEXT("[WalkTest]   body bounds %s .. %s, render bounds %s"), *BodyBox.Min.ToCompactString(), *BodyBox.Max.ToCompactString(),
									*Hit.GetComponent()->Bounds.GetBox().ToString());
							}
						}
					}
					WalkCheckTime = Age;
					WalkCheckLocation = Here;
				}
			}
		}
	}

	// -VaelShowcaseTier: close camera from the side on the NPC animal (AVaelWildlife) nearest the player, to check its look and
	// which way it faces while it walks or flies
	if (FParse::Param(FCommandLine::Get(), TEXT("VaelShowcaseTier")))
	{
		APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
		const APawn* PlayerPawn = PlayerController != nullptr ? PlayerController->GetPawn() : nullptr;
		const UStaticMeshComponent* Nearest = nullptr;
		float Closest = UE_BIG_NUMBER;
		for (TActorIterator<AVaelWildlife> It(GetWorld()); It && PlayerPawn != nullptr; ++It)
		{
			TArray<UStaticMeshComponent*> Bodies;
			It->GetComponents<UStaticMeshComponent>(Bodies);
			for (const UStaticMeshComponent* Body : Bodies)
			{
				const float Distance = FVector::Dist(Body->GetComponentLocation(), PlayerPawn->GetActorLocation());
				if (Body->IsVisible() && Distance < Closest)
				{
					Nearest = Body;
					Closest = Distance;
				}
			}
		}
		if (Nearest != nullptr)
		{
			if (Closeup == nullptr)
			{
				Closeup = GetWorld()->SpawnActor<ACameraActor>();
				Closeup->GetCameraComponent()->SetFieldOfView(50.0f);
				Closeup->GetCameraComponent()->bConstrainAspectRatio = false;
				Closeup->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount = true;
				Closeup->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = 0.0f;
			}
			const FVector Focus = Nearest->Bounds.Origin;
			const float Reach = FMath::Max(Nearest->Bounds.SphereRadius, 15.0f) * 3.2f;
			// from its right side and a little above and ahead, so the face shows
			const FVector Ahead = Nearest->GetComponentRotation().Vector().GetSafeNormal2D();
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Ahead);
			const FVector Eye = Focus + (Side * 0.85f + Ahead * 0.5f + FVector(0.0f, 0.0f, 0.45f)).GetSafeNormal() * Reach;
			Closeup->SetActorLocationAndRotation(Eye, (Focus - Eye).Rotation());
			if (PlayerController->GetViewTarget() != Closeup)
			{
				PlayerController->SetViewTarget(Closeup);
			}
		}
	}

	// -VaelShowcasePlayerView=X,Y,Z: close camera on the player from a place in its own frame (cm, X ahead, Y right), like 220,-140,60
	FString PlayerViewText;
	if (FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcasePlayerView="), PlayerViewText, false))
	{
		APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
		const APawn* PlayerPawn = PlayerController != nullptr ? PlayerController->GetPawn() : nullptr;
		TArray<FString> Parts;
		PlayerViewText.ParseIntoArray(Parts, TEXT(","));
		if (PlayerPawn != nullptr && (Parts.Num() == 3 || Parts.Num() == 6))
		{
			if (Closeup == nullptr)
			{
				Closeup = GetWorld()->SpawnActor<ACameraActor>();
				Closeup->GetCameraComponent()->SetFieldOfView(50.0f);
				Closeup->GetCameraComponent()->bConstrainAspectRatio = false;
				Closeup->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount = true;
				Closeup->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = 0.0f;
			}
			// Three more numbers move the point it looks at, in the same frame: 300,0,40 looks at a fire 3 m ahead
			const FRotator Frame(0.0f, PlayerPawn->GetActorRotation().Yaw, 0.0f);
			const FVector FocusOffset = Parts.Num() == 6 ? FVector(FCString::Atof(*Parts[3]), FCString::Atof(*Parts[4]), FCString::Atof(*Parts[5])) : FVector(0.0f, 0.0f, 40.0f);
			const FVector Focus = PlayerPawn->GetActorLocation() + Frame.RotateVector(FocusOffset);
			const FVector Offset(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]));
			const FVector Eye = Focus + Frame.RotateVector(Offset);
			Closeup->SetActorLocationAndRotation(Eye, (Focus - Eye).Rotation());
			if (PlayerController->GetViewTarget() != Closeup)
			{
				PlayerController->SetViewTarget(Closeup);
			}
		}
	}

	// Close camera on the living creature closest to the player, slightly from the front and above
	if (FParse::Param(FCommandLine::Get(), TEXT("VaelShowcaseCloseup")))
	{
		APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
		const APawn* PlayerPawn = PlayerController != nullptr ? PlayerController->GetPawn() : nullptr;
		const AVaelCreature* Subject = nullptr;
		float Closest = UE_BIG_NUMBER;

		// -VaelShowcaseKind=Glutkriecher looks only at creatures of that kind
		FString OnlyKind;
		FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcaseKind="), OnlyKind);
		for (TActorIterator<AVaelCreature> It(GetWorld()); It && PlayerPawn != nullptr; ++It)
		{
			const float Distance = FVector::Dist(It->GetActorLocation(), PlayerPawn->GetActorLocation());
			if (!It->IsDead() && !It->IsHidden() && Distance < Closest && (OnlyKind.IsEmpty() || It->GetCreatureData()->KindId.ToString().Contains(OnlyKind)))
			{
				Subject = *It;
				Closest = Distance;
			}
		}

		if (Subject != nullptr && PlayerController != nullptr)
		{
			if (Closeup == nullptr)
			{
				Closeup = GetWorld()->SpawnActor<ACameraActor>();
				Closeup->GetCameraComponent()->SetFieldOfView(50.0f);
				Closeup->GetCameraComponent()->bConstrainAspectRatio = false;
				Closeup->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount = true;
				Closeup->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = 0.0f;
			}

			// -VaelShowcaseCloseupView=X,Y,Z[,FX,FY,FZ]: the camera's place from the point it looks at, and that point from
			// the creature's middle, both in the creature's frame (cm), like 520,-260,60,250,0,120 for a big creature's mouth
			FVector EyeOffset(260.0f, -200.0f, 170.0f);
			FVector FocusOffset = FVector::ZeroVector;
			FString ViewText;
			TArray<FString> Parts;
			if (FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcaseCloseupView="), ViewText, false) && ViewText.ParseIntoArray(Parts, TEXT(",")) >= 3)
			{
				EyeOffset = FVector(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]));
				if (Parts.Num() >= 6)
				{
					FocusOffset = FVector(FCString::Atof(*Parts[3]), FCString::Atof(*Parts[4]), FCString::Atof(*Parts[5]));
				}
			}
			const FVector Focus = Subject->GetActorLocation() + Subject->GetActorRotation().RotateVector(FocusOffset);
			const FVector Eye = Focus + Subject->GetActorRotation().RotateVector(EyeOffset);
			Closeup->SetActorLocationAndRotation(Eye, (Focus - Eye).Rotation());
			if (PlayerController->GetViewTarget() != Closeup)
			{
				PlayerController->SetViewTarget(Closeup);
			}
		}
	}

	// -VaelShowcaseWater: close camera on a jet of water in flight, from its side; without one on the biggest puddle, from above
	// -VaelShowcaseWater=Puddle looks only at the puddle
	FString WaterView;
	const bool bWaterView = FParse::Param(FCommandLine::Get(), TEXT("VaelShowcaseWater")) || FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcaseWater="), WaterView);
	if (bWaterView)
	{
		APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();

		FVector Eye = FVector::ZeroVector;
		FVector Focus = FVector::ZeroVector;
		bool bFound = false;

		// -VaelShowcaseWater=Wave follows a breaking wave from the side and a little ahead
		for (TActorIterator<AVaelWaterWave> It(GetWorld()); It && WaterView == TEXT("Wave"); ++It)
		{
			Focus = It->GetActorLocation() + FVector(0.0f, 0.0f, 90.0f);
			Eye = Focus + It->GetActorRightVector() * 650.0f + It->GetActorForwardVector() * 420.0f + FVector(0.0f, 0.0f, 330.0f);
			bFound = true;
		}

		// -VaelShowcaseWater=Geyser looks at a geyser from the side, a little above its foot
		for (TActorIterator<AVaelWaterGeyser> It(GetWorld()); It && WaterView == TEXT("Geyser"); ++It)
		{
			Focus = It->GetActorLocation() + FVector(0.0f, 0.0f, 230.0f);
			Eye = Focus + FVector(-900.0f, -520.0f, 380.0f);
			bFound = true;
		}

		for (TActorIterator<AVaelWaterBolt> It(GetWorld()); It && WaterView != TEXT("Puddle") && WaterView != TEXT("Wave") && WaterView != TEXT("Geyser"); ++It)
		{
			Focus = It->GetActorLocation();
			const FVector Side = FVector::CrossProduct(It->GetActorForwardVector(), FVector::UpVector).GetSafeNormal();
			Eye = Focus + Side * 220.0f + FVector(0.0f, 0.0f, 140.0f) - It->GetActorForwardVector() * 60.0f;
			bFound = true;
		}

		if (!bFound && WaterView != TEXT("Wave") && WaterView != TEXT("Geyser"))
		{
			float Most = 0.0f;
			for (TActorIterator<AVaelWaterPuddle> It(GetWorld()); It; ++It)
			{
				if (It->GetWater() > Most)
				{
					Most = It->GetWater();
					Focus = It->GetActorLocation();
					Eye = Focus + FVector(-330.0f, -150.0f, 420.0f);
					bFound = true;
				}
			}
		}

		if (bFound && PlayerController != nullptr)
		{
			if (Closeup == nullptr)
			{
				Closeup = GetWorld()->SpawnActor<ACameraActor>();
				Closeup->GetCameraComponent()->SetFieldOfView(50.0f);
				Closeup->GetCameraComponent()->bConstrainAspectRatio = false;
				Closeup->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount = true;
				Closeup->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = 0.0f;
			}

			Closeup->SetActorLocationAndRotation(Eye, (Focus - Eye).Rotation());
			if (PlayerController->GetViewTarget() != Closeup)
			{
				PlayerController->SetViewTarget(Closeup);
			}
		}
	}

	// -VaelShowcaseEye=X,Y,Z -VaelShowcaseFocus=X,Y,Z: fixed camera at a world place in cm, for things the game camera can't see well.
	// Several places separated by | (Eye=A|B|C, Focus=a|b|c): picture n is taken from place n, the last one stays.
	FString EyeText;
	FString FocusText;
	if (FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcaseEye="), EyeText, false) && FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcaseFocus="), FocusText, false))
	{
		TArray<FString> EyeList;
		TArray<FString> FocusList;
		EyeText.ParseIntoArray(EyeList, TEXT("|"));
		FocusText.ParseIntoArray(FocusList, TEXT("|"));
		if (EyeList.Num() > 0 && EyeList.Num() == FocusList.Num())
		{
			const int32 Place = FMath::Min(ShotsTaken, EyeList.Num() - 1);
			EyeText = EyeList[Place];
			FocusText = FocusList[Place];
		}
		APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
		TArray<FString> EyeParts;
		TArray<FString> FocusParts;
		EyeText.ParseIntoArray(EyeParts, TEXT(","));
		FocusText.ParseIntoArray(FocusParts, TEXT(","));

		if (PlayerController != nullptr && EyeParts.Num() == 3 && FocusParts.Num() == 3)
		{
			if (Closeup == nullptr)
			{
				Closeup = GetWorld()->SpawnActor<ACameraActor>();
				Closeup->GetCameraComponent()->SetFieldOfView(50.0f);
				Closeup->GetCameraComponent()->bConstrainAspectRatio = false;
				Closeup->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount = true;
				Closeup->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = 0.0f;
			}

			const FVector Eye(FCString::Atof(*EyeParts[0]), FCString::Atof(*EyeParts[1]), FCString::Atof(*EyeParts[2]));
			const FVector Focus(FCString::Atof(*FocusParts[0]), FCString::Atof(*FocusParts[1]), FCString::Atof(*FocusParts[2]));
			// The world streams around the player, not around this camera: with several places the figure is carried along
			// (to the camera place, out of the picture; it falls onto the ground there), so the far places are loaded in time
			if (EyeList.Num() > 1 && ShowcasePlace != FMath::Min(ShotsTaken, EyeList.Num() - 1))
			{
				ShowcasePlace = FMath::Min(ShotsTaken, EyeList.Num() - 1);
				if (APawn* Pawn = PlayerController->GetPawn())
				{
					Pawn->TeleportTo(Eye, Pawn->GetActorRotation(), false, true);
				}
			}
			Closeup->SetActorLocationAndRotation(Eye, (Focus - Eye).Rotation());
			if (PlayerController->GetViewTarget() != Closeup)
			{
				PlayerController->SetViewTarget(Closeup);
			}
		}
	}

	// -VaelShowcaseBehind: camera low behind the player, looking where they aim, for spells that roll over the ground
	if (FParse::Param(FCommandLine::Get(), TEXT("VaelShowcaseBehind")))
	{
		APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
		const APawn* PlayerPawn = PlayerController != nullptr ? PlayerController->GetPawn() : nullptr;
		if (PlayerPawn != nullptr)
		{
			if (Closeup == nullptr)
			{
				Closeup = GetWorld()->SpawnActor<ACameraActor>();
				Closeup->GetCameraComponent()->SetFieldOfView(70.0f);
				Closeup->GetCameraComponent()->bConstrainAspectRatio = false;
				Closeup->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount = true;
				Closeup->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = 0.0f;
			}

			const FVector Aim = FRotator(0.0f, PlayerController->GetControlRotation().Yaw, 0.0f).Vector();
			const FVector Eye = PlayerPawn->GetActorLocation() - Aim * 380.0f + FVector(0.0f, 0.0f, 260.0f);
			const FVector Focus = PlayerPawn->GetActorLocation() + Aim * 350.0f;
			Closeup->SetActorLocationAndRotation(Eye, (Focus - Eye).Rotation());
			if (PlayerController->GetViewTarget() != Closeup)
			{
				PlayerController->SetViewTarget(Closeup);
			}
		}
	}

	// -VaelShowcaseHero: close camera on the first player from the front, for body and wings; =Back from behind, =Far a step back for the plants around them
	FString HeroView;
	if (FParse::Param(FCommandLine::Get(), TEXT("VaelShowcaseHero")) || FParse::Value(FCommandLine::Get(), TEXT("-VaelShowcaseHero="), HeroView))
	{
		APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
		const APawn* PlayerPawn = PlayerController != nullptr ? PlayerController->GetPawn() : nullptr;
		if (PlayerPawn != nullptr)
		{
			if (Closeup == nullptr)
			{
				Closeup = GetWorld()->SpawnActor<ACameraActor>();
				Closeup->GetCameraComponent()->SetFieldOfView(50.0f);
				Closeup->GetCameraComponent()->bConstrainAspectRatio = false;
				Closeup->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount = true;
				Closeup->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = 0.0f;
			}

			// =Legs: low and close on the legs and roots of a rooted Floromant
			const FVector Offset = HeroView == TEXT("Kopf") ? FVector(62.0f, -38.0f, 92.0f) : HeroView == TEXT("KopfSeite") ? FVector(8.0f, -78.0f, 96.0f) : HeroView == TEXT("KopfHinten") ? FVector(-60.0f, -30.0f, 100.0f)
				: HeroView == TEXT("Back") ? FVector(-300.0f, 140.0f, 120.0f) : HeroView == TEXT("Far") ? FVector(700.0f, -520.0f, 520.0f)
				: HeroView == TEXT("Legs") ? FVector(230.0f, -150.0f, -10.0f) : FVector(300.0f, -140.0f, 90.0f);
			FVector Focus = PlayerPawn->GetActorLocation() + (HeroView.StartsWith(TEXT("Kopf")) ? FVector(0.0f, 0.0f, 84.0f) : HeroView == TEXT("Far") ? PlayerPawn->GetActorForwardVector() * 250.0f : HeroView == TEXT("Legs") ? FVector(0.0f, 0.0f, -55.0f) : FVector(0.0f, 0.0f, 20.0f));
			FVector Eye = PlayerPawn->GetActorLocation() + FRotator(0.0f, PlayerPawn->GetActorRotation().Yaw, 0.0f).RotateVector(Offset);
			// =Kopf, =KopfSeite, =KopfHinten: on his head, by the way his face looks (+Y of his body), for what
			// it wears on the head
			const AVaelCharacter* Hero = Cast<AVaelCharacter>(PlayerPawn);
			if (const USkeletalMeshComponent* Human = HeroView.StartsWith(TEXT("Kopf")) && Hero != nullptr ? Hero->GetMesh() : nullptr)
			{
				const FVector Ahead = Human->GetRightVector().GetSafeNormal2D();
				const FVector Side = FVector::CrossProduct(FVector::UpVector, Ahead);
				Focus = Human->GetSocketLocation(TEXT("head")) + FVector(0.0f, 0.0f, 6.0f) + Ahead * 6.0f;
				Eye = Focus + Ahead * Offset.X + Side * Offset.Y + FVector(0.0f, 0.0f, Offset.Z - 90.0f);
			}
			Closeup->SetActorLocationAndRotation(Eye, (Focus - Eye).Rotation());
			if (PlayerController->GetViewTarget() != Closeup)
			{
				PlayerController->SetViewTarget(Closeup);
			}
		}
	}

	// Fire on every tensed thread at the given time
	if (FireTime >= 0.0f && Age >= FireTime)
	{
		for (TActorIterator<AVaelHornBeetle> It(GetWorld()); It; ++It)
		{
			if (It->GetBeetleState() == EVaelBeetleState::Tension || It->GetBeetleState() == EVaelBeetleState::Locked)
			{
				UVaelCombatStatics::DealDamage(nullptr, *It, 1.0f, EVaelElement::Fire);
				FireTime = -1.0f;
			}
		}
	}

	Countdown -= DeltaSeconds;
	if (Countdown > 0.0f)
	{
		return;
	}

	// A walk test ends with its last point, not with the last picture
	if (ShotsTaken >= NumShots || (bWalkDone && FParse::Param(FCommandLine::Get(), TEXT("VaelShowcaseWalkQuit"))))
	{
		UE_LOG(LogVael, Display, TEXT("Showcase: done"));
		FPlatformMisc::RequestExit(false);
		return;
	}

	// The panels of the players are widgets on top of the game picture: they only show in the picture with the UI
	FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Showcase_%02d"), ShotsTaken + 1), true, false);
	++ShotsTaken;
	Countdown = Interval;
}
