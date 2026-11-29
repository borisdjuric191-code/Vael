// Copyright Epic Games, Inc. All Rights Reserved.

#include "Engineer/VaelThiefNest.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engineer/VaelEngineerComponent.h"
#include "Engineer/VaelEngineerGear.h"
#include "Items/VaelMaterial.h"
#include "Items/VaelMaterialBag.h"
#include "Player/VaelCharacter.h"
#include "Story/VaelQuestSubsystem.h"
#include "UI/VaelNoticeSubsystem.h"
#include "Vael.h"

#define LOCTEXT_NAMESPACE "VaelThiefNest"

namespace
{
	const FName NestFlag(TEXT("Ingenieur.Diebesnest"));

	/** The hoard: enough monkey parts for the whole Langfinger-Kluft, and what the monkeys took from the village */
	struct FHoard { const TCHAR* Material; int32 Count; };
	const FHoard Hoard[] =
	{
		{ TEXT("Schleierpelz"), 7 }, { TEXT("Klammerfinger"), 3 }, { TEXT("Glimmauge"), 2 }, { TEXT("Russglas"), 1 },
		{ TEXT("Schlackeneisen"), 2 }, { TEXT("Kriechersehne"), 2 }, { TEXT("Harpyientand"), 2 }, { TEXT("Messingblech"), 1 },
	};
}

AVaelThiefNest::AVaelThiefNest()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Glint = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glint"));
	Glint->SetupAttachment(RootComponent);
	Glint->SetRelativeLocation(FVector(0.0f, 0.0f, 50.0f));
	Glint->SetIntensityUnits(ELightUnits::Candelas);
	Glint->SetIntensity(2.0f);
	Glint->SetLightColor(FLinearColor(1.0f, 0.78f, 0.45f));
	Glint->SetAttenuationRadius(180.0f);
	Glint->SetCastShadows(false);
}

void AVaelThiefNest::BeginPlay()
{
	Super::BeginPlay();
	if (Mesh->GetStaticMesh() == nullptr)
	{
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Megascans/3D_Assets/BrokenPineStump/SM_BrokenPineStump.SM_BrokenPineStump"), nullptr, LOAD_NoWarn | LOAD_Quiet));
	}
	Glint->SetVisibility(!IsEmptied());
	UVaelInteractionSubsystem::Register(this);
}

void AVaelThiefNest::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UVaelInteractionSubsystem::Unregister(this);
	Super::EndPlay(EndPlayReason);
}

bool AVaelThiefNest::IsEmptied() const
{
	const UVaelQuestSubsystem* Quests = UVaelQuestSubsystem::Get(this);
	return Quests != nullptr && Quests->HasFlag(NestFlag);
}

bool AVaelThiefNest::LacksPlans(const AVaelCharacter* Player)
{
	const UVaelEngineerComponent* Engineer = Player != nullptr && Player->IsEngineer() ? Player->GetEngineer() : nullptr;
	if (Engineer == nullptr)
	{
		return false;
	}
	for (int32 Place = 0; Place < 4; ++Place)
	{
		if (!Engineer->HasPlan(FName(*FString::Printf(TEXT("Langfinger_%d"), Place))))
		{
			return true;
		}
	}
	return false;
}

bool AVaelThiefNest::CanInteract(const AVaelCharacter* Player) const
{
	return Player != nullptr && (!IsEmptied() || LacksPlans(Player));
}

void AVaelThiefNest::Interact(AVaelCharacter* Player)
{
	if (!CanInteract(Player))
	{
		return;
	}
	FText Found;
	UVaelQuestSubsystem* Quests = UVaelQuestSubsystem::Get(this);
	if (Quests != nullptr && !Quests->HasFlag(NestFlag) && Player->GetMaterialBag() != nullptr)
	{
		Quests->SetFlag(NestFlag);
		Glint->SetVisibility(false);
		int32 Kinds = 0;
		for (const FHoard& Each : Hoard)
		{
			if (const UVaelMaterial* Material = VaelEngineerGear::LoadMaterial(Each.Material))
			{
				Player->GetMaterialBag()->AddMaterial(Material, Each.Count);
				++Kinds;
			}
			else
			{
				UE_LOG(LogVael, Warning, TEXT("Thief nest: the material %s is missing"), Each.Material);
			}
		}
		Found = FText::Format(LOCTEXT("Hoard", "Zusammengetragenes Diebesgut: {0} Sorten, darunter Schleierpelz und Klammerfinger."), Kinds);
	}
	if (LacksPlans(Player))
	{
		for (int32 Place = 0; Place < 4; ++Place)
		{
			Player->GetEngineer()->AddPlan(FName(*FString::Printf(TEXT("Langfinger_%d"), Place)));
		}
		Found = Found.IsEmpty()
			? LOCTEXT("PlansOnly", "Ins Holz geritzt: die Baupläne der Langfinger-Kluft.")
			: FText::Format(LOCTEXT("HoardAndPlans", "{0} Ins Holz geritzt: die Baupläne der Langfinger-Kluft."), Found);
	}
	UVaelNoticeSubsystem::Post(this, LOCTEXT("Title", "Diebesnest"), Found, FLinearColor(FColor(196, 160, 104)), 6.0f);
	UE_LOG(LogVael, Log, TEXT("Thief nest searched by %s: %s"), *Player->GetName(), *Found.ToString());
}

FText AVaelThiefNest::GetInteractPrompt() const
{
	return LOCTEXT("Search", "Diebesnest durchsuchen");
}

#undef LOCTEXT_NAMESPACE
