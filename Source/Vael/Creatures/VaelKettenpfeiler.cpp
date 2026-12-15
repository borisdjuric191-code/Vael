// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelKettenpfeiler.h"

#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Creatures/VaelAngst.h"
#include "Creatures/VaelEndgegner.h"
#include "Creatures/VaelPollenBurst.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

#define LOCTEXT_NAMESPACE "VaelKettenpfeiler"

namespace
{
	const TCHAR* CylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* ShapeMaterialPath = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");

	UStaticMeshComponent* MakeShape(AActor* Owner, const TCHAR* Name, const FLinearColor& Color)
	{
		UStaticMeshComponent* Shape = NewObject<UStaticMeshComponent>(Owner, Name);
		Shape->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, CylinderPath));
		Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, ShapeMaterialPath))
		{
			UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Base, Shape);
			Paint->SetVectorParameterValue(TEXT("Color"), Color);
			Shape->SetMaterial(0, Paint);
		}
		return Shape;
	}
}

UVaelKettenpfeilerData::UVaelKettenpfeilerData()
{
	DisplayName = LOCTEXT("Kettenpfeiler", "Kettenpfeiler");
	KindId = TEXT("Kettenpfeiler");
	CreatureClass = AVaelKettenpfeiler::StaticClass();
	MaxHealth = 520.0f;
	MoveSpeed = 0.0f;
	CollisionRadius = 75.0f;
	CollisionHalfHeight = 200.0f;
	AggroRange = 0.0f;
	KnockbackMultiplier = 0.0f;
	StaggerMultiplier = 0.0f;
	StunMultiplier = 0.0f;
	PullMultiplier = 0.0f;
	bCanBeFrozen = false;
	HealthOrbChance = 0.5f;
}

AVaelKettenpfeiler::AVaelKettenpfeiler()
{
	PrimaryActorTick.bCanEverTick = true;
}

TSubclassOf<UVaelCreatureData> AVaelKettenpfeiler::GetDefaultDataClass() const
{
	return UVaelKettenpfeilerData::StaticClass();
}

float AVaelKettenpfeiler::GetStatusTextHeight() const
{
	return GetData<UVaelKettenpfeilerData>()->Height * 0.55f;
}

AVaelKettenpfeiler* AVaelKettenpfeiler::Raise(UWorld* World, const FVector& Ground, AVaelEndgegner* InBoss)
{
	FVector Floor = Ground;
	FindGround(World, Ground, Floor);
	AVaelKettenpfeiler* Pillar = Cast<AVaelKettenpfeiler>(SpawnCreature(World, GetMutableDefault<UVaelKettenpfeilerData>(), Floor));
	if (Pillar != nullptr)
	{
		Pillar->Boss = InBoss;
		AVaelPollenBurst::Spawn(World, Floor + FVector(0.0f, 0.0f, 60.0f), 260.0f, FLinearColor(0.02f, 0.0f, 0.03f), FLinearColor(0.45f, 0.05f, 0.4f), 2.2f);
	}
	return Pillar;
}

void AVaelKettenpfeiler::BeginPlay()
{
	Super::BeginPlay();
	Build();
}

void AVaelKettenpfeiler::Build()
{
	// only the stone and the chain show
	TArray<UStaticMeshComponent*> Shapes;
	GetComponents<UStaticMeshComponent>(Shapes);
	for (UStaticMeshComponent* Shape : Shapes)
	{
		Shape->SetHiddenInGame(true);
	}
	const UVaelKettenpfeilerData* Data = GetData<UVaelKettenpfeilerData>();
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	Stone = MakeShape(this, TEXT("Stein"), FLinearColor(0.045f, 0.04f, 0.05f));
	Stone->SetupAttachment(GetRootComponent());
	Stone->RegisterComponent();
	// the basic cylinder is 100 cm wide and tall, its pivot in the middle
	Stone->SetRelativeLocation(FVector(0.0f, 0.0f, -Half + Data->Height * 0.5f));
	Stone->SetRelativeScale3D(FVector(1.5f, 1.5f, Data->Height / 100.0f));

	Chain = MakeShape(this, TEXT("Kette"), FLinearColor(0.08f, 0.045f, 0.03f));
	Chain->SetUsingAbsoluteLocation(true);
	Chain->SetUsingAbsoluteRotation(true);
	Chain->SetUsingAbsoluteScale(true);
	Chain->SetCastShadow(false);
	Chain->SetupAttachment(GetRootComponent());
	Chain->RegisterComponent();

	Glow = NewObject<UPointLightComponent>(this, TEXT("NidSchimmer"));
	Glow->SetupAttachment(GetRootComponent());
	Glow->SetRelativeLocation(FVector(0.0f, 0.0f, -Half + Data->Height + 30.0f));
	Glow->SetLightColor(FLinearColor(0.85f, 0.1f, 0.6f));
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(18.0f);
	Glow->SetAttenuationRadius(520.0f);
	Glow->SetCastShadows(false);
	Glow->RegisterComponent();
}

FVector AVaelKettenpfeiler::GetChainAnchor() const
{
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	return GetActorLocation() + FVector(0.0f, 0.0f, -Half + GetData<UVaelKettenpfeilerData>()->Height * 0.55f);
}

void AVaelKettenpfeiler::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Chain == nullptr)
	{
		return;
	}
	Pulse += DeltaSeconds;
	if (Glow != nullptr)
	{
		Glow->SetIntensity(14.0f + 6.0f * FMath::Sin(Pulse * 2.1f));
	}
	// the chain from the stone to the boss's hips, a little slack
	AVaelEndgegner* Chained = Boss.Get();
	if (IsDead() || bTorn || Chained == nullptr || Chained->IsDead() || !Chained->IsChainedPhase())
	{
		Chain->SetVisibility(false);
		return;
	}
	const FVector From = GetChainAnchor();
	const FVector To = Chained->GetActorLocation() + FVector(0.0f, 0.0f, 10.0f);
	const FVector Span = To - From;
	Chain->SetVisibility(true);
	Chain->SetWorldLocation((From + To) * 0.5f - FVector(0.0f, 0.0f, 25.0f));
	Chain->SetWorldRotation(FRotationMatrix::MakeFromZ(Span.GetSafeNormal()).Rotator());
	Chain->SetWorldScale3D(FVector(0.12f, 0.12f, Span.Size() / 100.0f));
}

void AVaelKettenpfeiler::Fessel(AActor* Player)
{
	if (Player == nullptr || IsDead())
	{
		return;
	}
	UVaelAngst::Bind(Player, GetData<UVaelKettenpfeilerData>()->BindSeconds, GetChainAnchor());
	AVaelPollenBurst::Spawn(GetWorld(), Player->GetActorLocation() - FVector(0.0f, 0.0f, 60.0f), 120.0f,
		FLinearColor(0.02f, 0.0f, 0.03f), FLinearColor(0.5f, 0.05f, 0.45f), 1.2f);
}

void AVaelKettenpfeiler::TearLoose()
{
	if (IsDead())
	{
		return;
	}
	bTorn = true;
	Die();
}

void AVaelKettenpfeiler::Die()
{
	if (IsDead())
	{
		return;
	}
	const FVector Top = GetChainAnchor();
	Super::Die();
	if (Stone != nullptr)
	{
		Stone->SetVisibility(false);
	}
	if (Chain != nullptr)
	{
		Chain->SetVisibility(false);
	}
	if (Glow != nullptr)
	{
		Glow->SetVisibility(false);
	}
	AVaelPollenBurst::Spawn(GetWorld(), Top, 320.0f, FLinearColor(0.05f, 0.045f, 0.05f), FLinearColor(0.55f, 0.05f, 0.45f), 2.4f);
	if (AVaelEndgegner* Chained = Boss.Get())
	{
		Chained->OnPillarBroken(this, !bTorn);
	}
}

#undef LOCTEXT_NAMESPACE
