// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/VaelWurzelpfad.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Player/VaelCharacter.h"
#include "Player/VaelPlayerController.h"
#include "Story/VaelQuestSubsystem.h"
#include "UI/VaelNoticeSubsystem.h"
#include "Vael.h"
#include "World/VaelCave.h"

#define LOCTEXT_NAMESPACE "VaelWurzelpfad"

namespace
{
	const TCHAR* ArchMaterialPath = TEXT("/Game/Vael/Welt/Wurzelpfad/M_Wurzelpfad_Bogen.M_Wurzelpfad_Bogen");
	const TCHAR* VeilMaterialPath = TEXT("/Game/Vael/Welt/Wurzelpfad/M_Wurzelpfad_Schleier.M_Wurzelpfad_Schleier");
	const TCHAR* PlanePath = TEXT("/Engine/BasicShapes/Plane.Plane");

	/** How fast the arch wakes (share per second) */
	constexpr float WakeSpeed = 0.35f;

	/** Whoever walks this far away (cm) from the arch has the list closed */
	constexpr float ChoiceRange = 700.0f;

	/** Light of the opening, asleep and awake (candela) */
	constexpr float SleepLight = 1.5f;
	constexpr float AwakeLight = 12.0f;
}

AVaelWurzelpfad::AVaelWurzelpfad()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.0f;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Arch = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Arch"));
	Arch->SetupAttachment(RootComponent);
	Arch->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Veil = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Veil"));
	Veil->SetupAttachment(RootComponent);
	Veil->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Veil->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(PlanePath);
	if (PlaneMesh.Succeeded())
	{
		Veil->SetStaticMesh(PlaneMesh.Object);
	}
	// standing across the opening, facing the actor's forward
	Veil->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	Veil->SetRelativeLocation(FVector(0.0f, 0.0f, 150.0f));
	Veil->SetRelativeScale3D(FVector(3.0f, 2.0f, 1.0f));

	auto MakeColumn = [this](const TCHAR* Name, float Side)
	{
		UCapsuleComponent* Column = CreateDefaultSubobject<UCapsuleComponent>(Name);
		Column->SetupAttachment(RootComponent);
		Column->InitCapsuleSize(55.0f, 200.0f);
		Column->SetRelativeLocation(FVector(0.0f, Side * 140.0f, 200.0f));
		Column->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Column->SetHiddenInGame(true);
		return Column;
	};
	LeftColumn = MakeColumn(TEXT("LeftColumn"), -1.0f);
	RightColumn = MakeColumn(TEXT("RightColumn"), 1.0f);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetRelativeLocation(FVector(60.0f, 0.0f, 160.0f));
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(SleepLight);
	Glow->SetAttenuationRadius(480.0f);
	Glow->SetLightColor(FLinearColor(1.0f, 0.66f, 0.32f));
	Glow->SetCastShadows(false);
}

void AVaelWurzelpfad::SetupArch(UStaticMesh* Mesh, float Height, FVector2D Opening, float OpeningBottom, float ColumnGap)
{
	if (Mesh == nullptr)
	{
		return;
	}
	Arch->SetStaticMesh(Mesh);
	const FBox Box = Mesh->GetBoundingBox();
	const FVector Size = Box.GetSize();
	// the opening looks along the thin side of the model: that side becomes the actor's forward
	const bool bTurn = Size.X > Size.Y;
	const float Scale = Size.Z > 1.0f ? Height / Size.Z : 1.0f;
	const FVector Center = Box.GetCenter();
	const FRotator Turn(0.0f, bTurn ? 90.0f : 0.0f, 0.0f);
	const FVector Offset = Turn.RotateVector(FVector(-Center.X, -Center.Y, -Box.Min.Z) * Scale);
	Arch->SetRelativeScale3D(FVector(Scale));
	Arch->SetRelativeRotation(Turn);
	Arch->SetRelativeLocation(Offset);

	// The plane is 100 x 100 cm; turned upright its own X runs up the opening, its Y across
	Veil->SetRelativeLocation(FVector(0.0f, 0.0f, OpeningBottom + Opening.Y * 0.5f));
	Veil->SetRelativeScale3D(FVector(Opening.Y / 100.0f, Opening.X / 100.0f, 1.0f));

	const float ColumnHalfHeight = Height * 0.42f;
	LeftColumn->SetCapsuleSize(55.0f, ColumnHalfHeight);
	RightColumn->SetCapsuleSize(55.0f, ColumnHalfHeight);
	LeftColumn->SetRelativeLocation(FVector(0.0f, -ColumnGap * 0.5f, ColumnHalfHeight));
	RightColumn->SetRelativeLocation(FVector(0.0f, ColumnGap * 0.5f, ColumnHalfHeight));
	Glow->SetRelativeLocation(FVector(110.0f, 0.0f, OpeningBottom + Opening.Y * 0.3f));
}

void AVaelWurzelpfad::BeginPlay()
{
	Super::BeginPlay();
	UVaelInteractionSubsystem::Register(this);

	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, ArchMaterialPath))
	{
		ArchMaterial = UMaterialInstanceDynamic::Create(Material, this);
		for (int32 Slot = 0; Slot < FMath::Max(Arch->GetNumMaterials(), 1); ++Slot)
		{
			Arch->SetMaterial(Slot, ArchMaterial);
		}
	}
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, VeilMaterialPath))
	{
		VeilMaterial = UMaterialInstanceDynamic::Create(Material, this);
		Veil->SetMaterial(0, VeilMaterial);
	}
	if (bStartsAwake && !IsAwake())
	{
		if (UVaelQuestSubsystem* Quests = UVaelQuestSubsystem::Get(this))
		{
			Quests->SetFlag(WakeFlag(PathName));
		}
	}
	Wakefulness = IsAwake() ? 1.0f : 0.0f;
	ApplyWakefulness();
}

void AVaelWurzelpfad::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UVaelInteractionSubsystem::Unregister(this);
	Super::EndPlay(EndPlayReason);
}

FName AVaelWurzelpfad::WakeFlag(FName Name)
{
	return FName(*(TEXT("Wurzelpfad.Bogen.") + Name.ToString()));
}

bool AVaelWurzelpfad::IsAwake() const
{
	const UVaelQuestSubsystem* Quests = UVaelQuestSubsystem::Get(this);
	return Quests != nullptr && Quests->HasFlag(WakeFlag(PathName));
}

void AVaelWurzelpfad::Wake()
{
	UVaelQuestSubsystem* Quests = UVaelQuestSubsystem::Get(this);
	if (Quests == nullptr || IsAwake())
	{
		return;
	}
	Quests->SetFlag(WakeFlag(PathName));
	WokeAt = GetWorld()->GetTimeSeconds();
	UE_LOG(LogVael, Log, TEXT("Wurzelpfad arch %s woke up"), *PathName.ToString());
	UVaelNoticeSubsystem::Post(this, LOCTEXT("Woke", "Der Wurzelpfad erwacht. Albruns Wurzeln tragen dich nun hierher und von hier fort."),
		DisplayName, FLinearColor(FColor(255, 196, 120)), 5.0f);
}

FVector AVaelWurzelpfad::GetArrivalPoint() const
{
	return GetActorLocation() + GetActorRotation().RotateVector(ArrivalOffset);
}

TArray<AVaelWurzelpfad*> AVaelWurzelpfad::GetDestinations() const
{
	TArray<AVaelWurzelpfad*> Found;
	for (TActorIterator<AVaelWurzelpfad> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->IsAwake() && It->PathName != PathName)
		{
			Found.Add(*It);
		}
	}
	Found.Sort([](const AVaelWurzelpfad& A, const AVaelWurzelpfad& B) { return A.DisplayName.CompareTo(B.DisplayName) < 0; });
	return Found;
}

void AVaelWurzelpfad::TravelTo(AVaelWurzelpfad* Destination)
{
	UVaelCaveTravel* Travel = UVaelCaveTravel::Get(this);
	if (Destination == nullptr || Travel == nullptr || Travel->IsTravelling())
	{
		return;
	}
	UE_LOG(LogVael, Log, TEXT("Wurzelpfad: %s -> %s"), *PathName.ToString(), *Destination->PathName.ToString());
	Travel->Hop(this, Destination->GetArrivalPoint(), Destination->DisplayName, true);
}

bool AVaelWurzelpfad::CanInteract(const AVaelCharacter* Player) const
{
	const UVaelCaveTravel* Travel = UVaelCaveTravel::Get(this);
	return Player != nullptr && !Player->IsDowned() && (Travel == nullptr || !Travel->IsTravelling());
}

void AVaelWurzelpfad::Interact(AVaelCharacter* Player)
{
	if (!CanInteract(Player))
	{
		return;
	}
	if (!IsAwake())
	{
		Wake();
		return;
	}
	if (GetDestinations().IsEmpty())
	{
		UVaelNoticeSubsystem::Post(this, LOCTEXT("Alone", "Jeder andere Wurzelpfad schläft noch. Wecke einen zweiten, dann trägt dich dieser dorthin."),
			DisplayName, FLinearColor(FColor(170, 190, 170)), 4.0f);
		return;
	}
	if (AVaelPlayerController* Controller = Player->GetController<AVaelPlayerController>())
	{
		Controller->OpenRootChoice(this);
	}
}

FText AVaelWurzelpfad::GetInteractPrompt() const
{
	return IsAwake() ? LOCTEXT("Travel", "Wurzelpfad betreten") : LOCTEXT("Wake", "Wurzelpfad wecken");
}

void AVaelWurzelpfad::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Target = IsAwake() ? 1.0f : 0.0f;
	if (!FMath::IsNearlyEqual(Wakefulness, Target) || GetWorld()->GetTimeSeconds() - WokeAt < 8.0f)
	{
		Wakefulness = FMath::FInterpConstantTo(Wakefulness, Target, DeltaSeconds, WakeSpeed);
		ApplyWakefulness();
	}

	// Whoever walked off has the list closed
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AVaelPlayerController* Controller = Cast<AVaelPlayerController>(It->Get());
		const APawn* Pawn = Controller != nullptr ? Controller->GetPawn() : nullptr;
		if (Controller != nullptr && Controller->GetRootChoiceFrom() == this
			&& (Pawn == nullptr || FVector::Dist2D(Pawn->GetActorLocation(), GetActorLocation()) > ChoiceRange))
		{
			Controller->CloseRootChoice();
		}
	}
}

void AVaelWurzelpfad::ApplyWakefulness()
{
	const float Eased = FMath::SmoothStep(0.0f, 1.0f, Wakefulness);
	// a short flare right after waking
	const float Since = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() - WokeAt : 100.0f;
	const float Flare = Since >= 0.0f && Since < 8.0f ? FMath::Sin(FMath::Min(Since / 1.2f, 1.0f) * HALF_PI) * FMath::Exp(-Since * 0.55f) * 2.5f : 0.0f;
	if (ArchMaterial != nullptr)
	{
		ArchMaterial->SetScalarParameterValue(TEXT("Wach"), Eased);
		ArchMaterial->SetScalarParameterValue(TEXT("Aufflammen"), Flare);
	}
	if (VeilMaterial != nullptr)
	{
		VeilMaterial->SetScalarParameterValue(TEXT("Wach"), Eased);
		VeilMaterial->SetScalarParameterValue(TEXT("Aufflammen"), Flare);
	}
	Glow->SetIntensity(FMath::Lerp(SleepLight, AwakeLight, Eased) * (1.0f + Flare * 0.4f));
	Glow->SetLightColor(FMath::Lerp(FLinearColor(0.45f, 0.75f, 0.55f), FLinearColor(1.0f, 0.66f, 0.32f), Eased));
}

#undef LOCTEXT_NAMESPACE
