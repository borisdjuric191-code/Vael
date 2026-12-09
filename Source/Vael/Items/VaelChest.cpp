// Copyright Epic Games, Inc. All Rights Reserved.

#include "Items/VaelChest.h"
#include "Save/VaelSaveSubsystem.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Items/VaelItemData.h"
#include "Items/VaelItemDrop.h"
#include "Items/VaelItemSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Player/VaelCharacter.h"
#include "Vael.h"

namespace
{
	/** Size of the placeholder box in cm */
	const FVector ChestSize(90.0f, 60.0f, 55.0f);

	/** Items fall in a ring around the chest at this distance */
	constexpr float ChestDropDistance = 110.0f;

	const FLinearColor ClosedChestColor(0.28f, 0.16f, 0.07f);
	const FLinearColor OpenChestColor(0.08f, 0.05f, 0.03f);
}

AVaelChest::AVaelChest()
{
	// The actor stands on the ground, the box sits on top of that point
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Box = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Box"));
	Box->SetupAttachment(RootComponent);
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	Box->SetRelativeScale3D(ChestSize / 100.0f);
	Box->SetRelativeLocation(FVector(0.0f, 0.0f, ChestSize.Z * 0.5f));

	// An old wooden chest from the Megascans pack (10.12.2026), fitted into the size of the old box and standing on the ground;
	// the grey engine box only if the pack is missing
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ChestMesh(TEXT("/Game/Megascans/3D_Assets/OldWoodenChest/SM_OldWoodenChest.SM_OldWoodenChest"));
	if (ChestMesh.Succeeded())
	{
		Box->SetStaticMesh(ChestMesh.Object);
		const FBox Bounds = ChestMesh.Object->GetBoundingBox();
		const FVector Size = Bounds.GetSize();
		// the long side of the chest along X like the box
		const bool bTurn = Size.Y > Size.X;
		const float Long = FMath::Max(Size.X, Size.Y);
		const float Fit = Long > 1.0f ? ChestSize.X / Long : 1.0f;
		Box->SetRelativeScale3D(FVector(Fit));
		Box->SetRelativeRotation(FRotator(0.0f, bTurn ? 90.0f : 0.0f, 0.0f));
		Box->SetRelativeLocation(FVector(0.0f, 0.0f, -Bounds.Min.Z * Fit));
		bModelLook = true;
	}
	else
	{
		static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (CubeMesh.Succeeded())
		{
			Box->SetStaticMesh(CubeMesh.Object);
		}

		static ConstructorHelpers::FObjectFinder<UMaterialInterface> CubeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (CubeMaterial.Succeeded())
		{
			Box->SetMaterial(0, CubeMaterial.Object);
		}
	}
}

void AVaelChest::BeginPlay()
{
	Super::BeginPlay();

	// Opened in an earlier session
	bOpened = UVaelSaveSubsystem::IsMarked(this);

	RefreshLook();
	UVaelInteractionSubsystem::Register(this);
}

void AVaelChest::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UVaelInteractionSubsystem::Unregister(this);

	Super::EndPlay(EndPlayReason);
}

void AVaelChest::Interact(AVaelCharacter* Player)
{
	if (bOpened)
	{
		return;
	}

	bOpened = true;
	RefreshLook();
	UVaelSaveSubsystem::Mark(this);

	// Loot is personal: every player gets their own items, spread around the chest
	TArray<AVaelCharacter*> Players;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AVaelCharacter* Each = It->Get() != nullptr ? It->Get()->GetPawn<AVaelCharacter>() : nullptr)
		{
			Players.Add(Each);
		}
	}

	int32 DropIndex = 0;
	const int32 NumDrops = Players.Num() * (FixedItems.Num() + RolledItems);

	const auto Drop = [&](const FVaelItem& Item, AVaelCharacter* ItemOwner)
	{
		const float Angle = 2.0f * PI * DropIndex++ / FMath::Max(NumDrops, 1);
		const FVector Offset(FMath::Cos(Angle) * ChestDropDistance, FMath::Sin(Angle) * ChestDropDistance, 0.0f);
		AVaelItemDrop::DropItem(GetWorld(), GetActorLocation() + Offset, Item, ItemOwner);
	};

	for (AVaelCharacter* ItemOwner : Players)
	{
		for (const UVaelItemData* ItemData : FixedItems)
		{
			if (ItemData != nullptr)
			{
				Drop(ItemData->MakeItem(), ItemOwner);
			}
		}

		for (int32 RollIndex = 0; RollIndex < RolledItems; ++RollIndex)
		{
			Drop(UVaelItemSettings::Get()->RollItem(MinRarity), ItemOwner);
		}
	}

	UE_LOG(LogVael, Log, TEXT("Chest '%s' opened by player %d: %d items"), *GetNameSafe(this), Player != nullptr ? Player->GetPlayerNumber() : 0, NumDrops);
}

FText AVaelChest::GetInteractPrompt() const
{
	return NSLOCTEXT("VaelItems", "OpenChest", "Truhe öffnen");
}

void AVaelChest::RefreshLook()
{
	if (bModelLook)
	{
		// the real chest keeps its own look, only the grey box is tinted
		return;
	}
	if (UMaterialInstanceDynamic* Material = Box->CreateAndSetMaterialInstanceDynamic(0))
	{
		Material->SetVectorParameterValue(TEXT("Color"), bOpened ? OpenChestColor : ClosedChestColor);
	}
}
