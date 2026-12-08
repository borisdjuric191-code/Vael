// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/VaelRefugeGate.h"
#include "World/VaelRefugiumClutch.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

AVaelRefugeGate::AVaelRefugeGate()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.0f;  // the stage only changes with the story
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Barrier = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Barrier"));
	Barrier->SetupAttachment(RootComponent);
	Barrier->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("Blocker"));
	Blocker->SetupAttachment(RootComponent);
	Blocker->SetBoxExtent(FVector(60.0f, 150.0f, 150.0f));
	Blocker->SetRelativeLocation(FVector(0.0f, 0.0f, 150.0f));
	Blocker->SetCollisionProfileName(TEXT("BlockAll"));
}

void AVaelRefugeGate::SetupGate(UStaticMesh* Mesh, UMaterialInterface* Material, FVector MeshScale, FVector BlockExtent)
{
	Barrier->SetStaticMesh(Mesh);
	if (Material != nullptr)
	{
		Barrier->SetMaterial(0, Material);
	}
	Barrier->SetRelativeScale3D(MeshScale);
	Blocker->SetBoxExtent(BlockExtent);
	Blocker->SetRelativeLocation(FVector(0.0f, 0.0f, BlockExtent.Z));
}

void AVaelRefugeGate::BeginPlay()
{
	Super::BeginPlay();
	Refresh();
}

void AVaelRefugeGate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bOpen)
	{
		Refresh();
	}
}

void AVaelRefugeGate::Refresh()
{
	bOpen = AVaelRefugiumClutch::GetReachedStage(this, Refugium) >= OpenAtStage;
	Barrier->SetVisibility(!bOpen);
	Blocker->SetCollisionEnabled(bOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	SetActorTickEnabled(!bOpen);
}
