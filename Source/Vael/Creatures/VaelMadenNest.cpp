// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelMadenNest.h"
#include "Combat/VaelCombatStatics.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Creatures/VaelMaden.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Player/VaelCharacter.h"
#include "Vael.h"

#define LOCTEXT_NAMESPACE "VaelMadenNest"

namespace
{
	const TCHAR* NestHeadPath = TEXT("/Game/Vael/Kreaturen/Eisenschlund/Maden/SM_Ameisenkopf.SM_Ameisenkopf");
	/** The head model is 40 cm long (neck at 0, mandibles at +X); in the wall it is this much bigger */
	constexpr float NestHeadScale = 2.2f;
	constexpr float NestHeadLength = 40.0f;
	/** Height of the head above the floor */
	constexpr float NestHeight = 150.0f;
}

UVaelMadenNestData::UVaelMadenNestData()
{
	DisplayName = LOCTEXT("Madennest", "Madennest");
	KindId = TEXT("Madennest");
	CompendiumId = TEXT("Madennest");
	CreatureClass = AVaelMadenNest::StaticClass();
	DayAwareness = 1.0f;
	NightAwareness = 1.0f;
	MaxHealth = 160.0f;
	MoveSpeed = 0.0f;
	CollisionRadius = 55.0f;
	CollisionHalfHeight = 55.0f;
	AggroRange = 1400.0f;
	KnockbackMultiplier = 0.0f;
	StaggerMultiplier = 0.0f;
	PullMultiplier = 0.0f;
	bCanBeFrozen = false;
	HealthOrbChance = 0.6f;
}

AVaelMadenNest::AVaelMadenNest()
{
	PrimaryActorTick.bCanEverTick = true;
}

TSubclassOf<UVaelCreatureData> AVaelMadenNest::GetDefaultDataClass() const
{
	return UVaelMadenNestData::StaticClass();
}

AVaelMadenNest* AVaelMadenNest::SpawnOnWall(UWorld* World, const FVector& Ground)
{
	if (World == nullptr)
	{
		return nullptr;
	}
	// The closest wall around the place, looked for at head height in 12 directions
	FHitResult Best;
	float BestDistance = 900.0f;
	FCollisionQueryParams Params(TEXT("MadenNestWand"), false);
	const FVector From = Ground + FVector(0.0f, 0.0f, NestHeight);
	for (int32 Index = 0; Index < 12; ++Index)
	{
		const FVector Direction = FVector(1.0f, 0.0f, 0.0f).RotateAngleAxis(30.0f * Index + 7.0f, FVector::UpVector);
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, From, From + Direction * 900.0f, ECC_Visibility, Params) && FMath::Abs(Hit.ImpactNormal.Z) < 0.5f
			&& Hit.Distance < BestDistance)
		{
			Best = Hit;
			BestDistance = Hit.Distance;
		}
	}
	if (BestDistance >= 900.0f)
	{
		return nullptr;
	}
	const FVector Normal = FVector(Best.ImpactNormal.X, Best.ImpactNormal.Y, 0.0f).GetSafeNormal();
	// The actor stands out from the wall by the head's length; the head points into the rock and bites it
	const FVector Place = Best.ImpactPoint + Normal * (NestHeadLength * NestHeadScale * 0.8f);
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVaelMadenNest* Nest = Cast<AVaelMadenNest>(AVaelCreature::SpawnCreature(World, GetMutableDefault<UVaelMadenNestData>(), Place, (-Normal).Rotation()));
	if (Nest != nullptr)
	{
		Nest->Floor = Ground.Z;
		UE_LOG(LogVael, Log, TEXT("Madennest on the wall at %s"), *Place.ToString());
	}
	return Nest;
}

void AVaelMadenNest::BeginPlay()
{
	Super::BeginPlay();
	// Fixed in the wall: no falling, no moving
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->GravityScale = 0.0f;
		Movement->DisableMovement();
	}
	if (Floor == 0.0f)
	{
		Floor = GetActorLocation().Z - NestHeight;
	}
	Build();
	NextBrood = GetWorld()->GetTimeSeconds() + 2.0f;
}

void AVaelMadenNest::Build()
{
	// Only the head and the worms show
	TArray<UStaticMeshComponent*> Shapes;
	GetComponents<UStaticMeshComponent>(Shapes);
	for (UStaticMeshComponent* Shape : Shapes)
	{
		if (Shape != nullptr && !Shape->IsA<UInstancedStaticMeshComponent>())
		{
			Shape->SetHiddenInGame(true);
		}
	}

	Head = NewObject<UStaticMeshComponent>(this, TEXT("Ameisenkopf"));
	Head->SetupAttachment(GetRootComponent());
	Head->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, NestHeadPath));
	Head->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Head->RegisterComponent();
	// a little askew, the mandibles sunk into the rock
	Head->SetRelativeLocation(FVector(-10.0f, 0.0f, 0.0f));
	Head->SetRelativeRotation(FRotator(-12.0f, 8.0f, 14.0f));
	Head->SetRelativeScale3D(FVector(NestHeadScale));

	Mass = UVaelMadenHuelle::MakeWorms(this, GetRootComponent(), NAME_None, 0, false);
	if (Mass != nullptr)
	{
		FRandomStream Random(GetTypeHash(GetActorLocation()));
		TArray<FTransform> Strands;
		const FVector Neck(-14.0f, 0.0f, -4.0f);
		// a swelling clump spilling out of the torn neck
		for (int32 Index = 0; Index < 240; ++Index)
		{
			const FVector Out = Random.GetUnitVector() * FVector(1.0f, 1.0f, 0.8f);
			const FVector Place = Neck + FVector(-28.0f, 0.0f, -6.0f) * FMath::Max(0.0f, -Out.X) + Out * Random.FRandRange(18.0f, 42.0f);
			const FVector Heading = (Out + FVector(-0.6f, 0.0f, -0.4f)).GetSafeNormal().RotateAngleAxis(Random.FRandRange(-40.0f, 40.0f), Out);
			Strands.Add(FTransform(FRotationMatrix::MakeFromXZ(Heading, Out).Rotator(), Place, FVector(Random.FRandRange(1.0f, 1.4f))));
		}
		// strands hanging from it down to the floor like a slow waterfall of maggots
		const float Drop = FMath::Max(GetActorLocation().Z - Floor, 60.0f);
		for (int32 Index = 0; Index < 150; ++Index)
		{
			const float Down = Random.FRandRange(10.0f, Drop);
			const FVector Place = Neck + FVector(-35.0f + Random.FRandRange(-18.0f, 18.0f), Random.FRandRange(-26.0f, 26.0f), -Down);
			const FVector Heading = FVector(Random.FRandRange(-0.25f, 0.25f), Random.FRandRange(-0.25f, 0.25f), -1.0f).GetSafeNormal();
			Strands.Add(FTransform(FRotationMatrix::MakeFromXZ(Heading, FVector(-1.0f, 0.0f, 0.0f)).Rotator(), Place, FVector(Random.FRandRange(0.9f, 1.3f))));
		}
		// and a heap of them on the floor below
		for (int32 Index = 0; Index < 130; ++Index)
		{
			const FVector2D Disc = FMath::RandPointInCircle(85.0f);
			const FVector Place = FVector(-45.0f + Disc.X, Disc.Y, -Drop + Random.FRandRange(2.0f, 12.0f));
			Strands.Add(FTransform(FRotator(Random.FRandRange(-15.0f, 15.0f), Random.FRandRange(0.0f, 360.0f), 0.0f), Place, FVector(Random.FRandRange(0.9f, 1.35f))));
		}
		Mass->AddInstances(Strands, false);
	}

	// A red glow pulsing deep in the mass
	Glow = NewObject<UPointLightComponent>(this);
	Glow->SetupAttachment(GetRootComponent());
	Glow->SetRelativeLocation(FVector(-30.0f, 0.0f, -10.0f));
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(4.0f);
	Glow->SetAttenuationRadius(320.0f);
	Glow->SetLightColor(FLinearColor(1.0f, 0.08f, 0.03f));
	Glow->SetCastShadows(false);
	Glow->RegisterComponent();
}

float AVaelMadenNest::GetIncomingDamageMultiplier(const FGameplayTagContainer& DamageTags) const
{
	const float Base = Super::GetIncomingDamageMultiplier(DamageTags);
	return UVaelCombatStatics::HasStatus(this, EVaelStatus::Wet) ? Base * 2.0f : Base;
}

void AVaelMadenNest::TickBehavior(float DeltaSeconds)
{
	const UVaelMadenNestData* Data = GetData<UVaelMadenNestData>();
	const float Now = GetWorld()->GetTimeSeconds();
	Heaps.RemoveAll([](const TWeakObjectPtr<AActor>& Heap) { return !Heap.IsValid(); });
	float Distance = 0.0f;
	AActor* Target = FindTarget(Data->AggroRange, &Distance);
	if (Target == nullptr || Now < NextBrood || Heaps.Num() >= Data->MaxHeaps)
	{
		return;
	}
	// It heaves and sends a heap of its brood off the floor towards the player
	NextBrood = Now + Data->BroodInterval * FMath::FRandRange(0.8f, 1.2f);
	Beat = 1.0f;
	const FVector Foot(GetActorLocation().X, GetActorLocation().Y, Floor + 3.0f);
	const FVector Toward = (Target->GetActorLocation() - Foot).GetSafeNormal2D() * 260.0f;
	if (AVaelMadenSchwarm* Heap = UVaelMaden::SpawnSwarm(GetWorld(), Foot - GetActorForwardVector() * 40.0f, Data->BroodMaggots, Toward))
	{
		Heaps.Add(Heap);
	}
}

void AVaelMadenNest::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsDead())
	{
		return;
	}
	// The mass breathes; it swells hard when it gives birth
	Beat = FMath::Max(0.0f, Beat - DeltaSeconds * 1.5f);
	const float Time = GetWorld()->GetTimeSeconds();
	const float Swell = 1.0f + 0.05f * FMath::Sin(Time * 1.8f) + 0.15f * Beat;
	if (Mass != nullptr)
	{
		Mass->SetRelativeScale3D(FVector(Swell, Swell, 1.0f + 0.03f * FMath::Sin(Time * 1.8f)));
	}
	if (Glow != nullptr)
	{
		Glow->SetIntensity(3.0f + 2.0f * FMath::Sin(Time * 2.6f) + 10.0f * Beat);
	}
	if (Head != nullptr)
	{
		// the head jerks now and then as if it still bit
		Head->SetRelativeRotation(FRotator(-12.0f + 3.0f * Beat * FMath::Sin(Time * 30.0f), 8.0f, 14.0f));
	}
}

void AVaelMadenNest::Die()
{
	// The mass bursts into heaps; the dead head stays in the wall, dark
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const FVector Out = FVector(-1.0f, Index == 0 ? -0.6f : 0.6f, 0.0f).GetSafeNormal() * 200.0f;
		UVaelMaden::SpawnSwarm(GetWorld(), FVector(GetActorLocation().X, GetActorLocation().Y, Floor + 3.0f), 3, GetActorRotation().RotateVector(Out));
	}
	if (Mass != nullptr)
	{
		Mass->SetVisibility(false);
	}
	if (Glow != nullptr)
	{
		Glow->SetVisibility(false);
	}
	Super::Die();
	SetLifeSpan(30.0f);
}

#undef LOCTEXT_NAMESPACE
