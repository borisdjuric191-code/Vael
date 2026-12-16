// Copyright Epic Games, Inc. All Rights Reserved.

#include "World/VaelSeelenplatz.h"

#include "Animation/AnimSequence.h"
#include "Components/BillboardComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

AVaelSeelenplatz::AVaelSeelenplatz()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Figure = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Seele"));
	Figure->SetupAttachment(GetRootComponent());
	Figure->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Shaft = CreateDefaultSubobject<USpotLightComponent>(TEXT("Lichtstrahl"));
	Shaft->SetupAttachment(GetRootComponent());
	Shaft->SetRelativeLocation(FVector(0.0f, 0.0f, 3800.0f));
	Shaft->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
	Shaft->SetIntensityUnits(ELightUnits::Candelas);
	Shaft->SetIntensity(9000.0f);
	Shaft->SetLightColor(FLinearColor(1.0f, 0.72f, 0.7f));
	Shaft->SetAttenuationRadius(5200.0f);
	Shaft->SetInnerConeAngle(4.0f);
	Shaft->SetOuterConeAngle(9.0f);
	Shaft->SetVolumetricScatteringIntensity(4.0f);
	Shaft->SetCastShadows(true);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("NidGlut"));
	Glow->SetupAttachment(GetRootComponent());
	Glow->SetRelativeLocation(FVector(0.0f, 0.0f, 60.0f));
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(600.0f);
	Glow->SetLightColor(FLinearColor(0.85f, 0.06f, 0.45f));
	Glow->SetAttenuationRadius(1400.0f);
	Glow->SetCastShadows(false);

#if WITH_EDITORONLY_DATA
	Marker = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Marker"));
	if (Marker != nullptr)
	{
		Marker->SetupAttachment(GetRootComponent());
		Marker->SetRelativeLocation(FVector(0.0f, 0.0f, 150.0f));
	}
#endif
}

void AVaelSeelenplatz::BeginPlay()
{
	Super::BeginPlay();
	USkeletalMesh* Mesh = FigureMesh.LoadSynchronous();
	if (Mesh == nullptr)
	{
		Figure->SetVisibility(false);
		return;
	}
	Figure->SetSkeletalMesh(Mesh);
	Figure->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -SinkDepth), FRotator(0.0f, FigureYaw, 0.0f));
	Figure->SetRelativeScale3D(FVector(FigureScale));
	Figure->SetVisibility(true);
	if (UAnimSequence* Loop = FigureAnimation.LoadSynchronous())
	{
		Figure->PlayAnimation(Loop, true);
	}
}

bool AVaelSeelenplatz::HasFigure() const
{
	return Figure != nullptr && Figure->GetSkeletalMeshAsset() != nullptr && Figure->IsVisible();
}

void AVaelSeelenplatz::SetPortal(float Open)
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (!It->ActorHasTag(PortalTag))
		{
			continue;
		}
		TArray<UStaticMeshComponent*> Meshes;
		It->GetComponents<UStaticMeshComponent>(Meshes);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				UMaterialInterface* Current = Mesh->GetMaterial(Slot);
				if (Current != nullptr && Current->GetName().Contains(TEXT("Spiegel")))
				{
					UMaterialInstanceDynamic* Dynamic = Mesh->CreateDynamicMaterialInstance(Slot, Current);
					Dynamic->SetScalarParameterValue(TEXT("Portal"), FMath::Clamp(Open, 0.0f, 1.0f));
				}
			}
		}
	}
}
