// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelAngst.h"

#include "Combat/VaelCharacterBase.h"
#include "Combat/VaelCombatStatics.h"
#include "Creatures/VaelCreature.h"
#include "Components/LocalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Floromant/VaelGlimmDome.h"
#include "Items/VaelPotionEffects.h"
#include "Magic/VaelGroundArea.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/VaelCombatTextSubsystem.h"

#define LOCTEXT_NAMESPACE "VaelAngst"

namespace
{
	const FLinearColor FearColor(0.62f, 0.25f, 0.95f);
	const FLinearColor RotColor(0.85f, 0.1f, 0.55f);
}

UVaelAngst::UVaelAngst()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.0f;
}

UVaelAngst* UVaelAngst::Find(const AActor* Player)
{
	return Player != nullptr ? Player->FindComponentByClass<UVaelAngst>() : nullptr;
}

UVaelAngst* UVaelAngst::Get(AActor* Player)
{
	if (Player == nullptr)
	{
		return nullptr;
	}
	UVaelAngst* Angst = Find(Player);
	if (Angst == nullptr)
	{
		Angst = NewObject<UVaelAngst>(Player, TEXT("Angst"));
		Angst->RegisterComponent();
	}
	return Angst;
}

float UVaelAngst::GetSusceptibility(const AActor* Player)
{
	const AVaelCharacterBase* Character = Cast<AVaelCharacterBase>(Player);
	const float Corruption = Character != nullptr ? FMath::Clamp(Character->GetCorruption() / 100.0f, 0.0f, 1.0f) : 0.3f;
	return FMath::Lerp(0.6f, 1.5f, Corruption);
}

bool UVaelAngst::IsLit(const UWorld* World, const FVector& Location, float Radius)
{
	if (World == nullptr)
	{
		return false;
	}
	if (AVaelGroundArea::IsFireNear(World, Location, Radius * 0.5f) || AVaelGlimmDome::IsFireSourceAt(World, Location))
	{
		return true;
	}
	// a lamp, a torch, a glowing plant or a player's own light close by (not the Nid glow of the boss or its pillars)
	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	World->OverlapMultiByObjectType(Overlaps, Location, FQuat::Identity, Objects, FCollisionShape::MakeSphere(Radius));
	TSet<const AActor*> Seen;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		const AActor* Actor = Overlap.GetActor();
		if (Actor == nullptr || Seen.Contains(Actor) || Actor->IsA<AVaelCreature>())
		{
			continue;
		}
		Seen.Add(Actor);
		TArray<ULocalLightComponent*> Lights;
		Actor->GetComponents<ULocalLightComponent>(Lights);
		for (const ULocalLightComponent* Light : Lights)
		{
			if (Light != nullptr && Light->IsVisible() && Light->Intensity > 1.0f
				&& FVector::DistSquared(Light->GetComponentLocation(), Location) < FMath::Square(FMath::Max(Radius, Light->AttenuationRadius * 0.6f)))
			{
				return true;
			}
		}
	}
	return false;
}

void UVaelAngst::Say(const FText& Text, const FLinearColor& Color) const
{
	UE_LOG(LogTemp, Display, TEXT("[Angst] %s: %s"), *GetNameSafe(GetOwner()), *Text.ToString());
	UVaelCombatTextSubsystem::PostPickup(GetOwner(), Text, Color);
}

void UVaelAngst::AddFear(AActor* Player, int32 InStacks)
{
	UVaelAngst* Angst = Get(Player);
	if (Angst == nullptr || InStacks <= 0)
	{
		return;
	}
	Angst->Stacks += InStacks;
	Angst->StackTimer = StackSeconds;
	if (Angst->Stacks >= PanicStacks)
	{
		Angst->Stacks = 0;
		Angst->Panic = PanicSeconds * GetSusceptibility(Player);
		Angst->Say(LOCTEXT("Panik", "Panik!"), FearColor);
	}
	else
	{
		Angst->Say(FText::Format(LOCTEXT("AngstStufe", "Angst {0}"), FText::AsNumber(Angst->Stacks)), FearColor);
	}
}

void UVaelAngst::Terrify(AActor* Player, float Seconds)
{
	UVaelAngst* Angst = Get(Player);
	if (Angst == nullptr || Seconds <= 0.0f)
	{
		return;
	}
	Angst->Frozen = FMath::Max(Angst->Frozen, Seconds * GetSusceptibility(Player));
	Angst->Say(LOCTEXT("Starr", "Starr vor Angst"), FearColor);
}

void UVaelAngst::Bind(AActor* Player, float Seconds, const FVector& Anchor)
{
	UVaelAngst* Angst = Get(Player);
	if (Angst == nullptr || Seconds <= 0.0f)
	{
		return;
	}
	Angst->Bound = FMath::Max(Angst->Bound, Seconds * GetSusceptibility(Player));
	Angst->ChainAnchor = Anchor;
	Angst->Say(LOCTEXT("Gefesselt", "Gefesselt"), FearColor);
}

void UVaelAngst::Rot(AActor* Player, float Seconds, float DamagePerSecond, AActor* Source)
{
	UVaelAngst* Angst = Get(Player);
	if (Angst == nullptr || Seconds <= 0.0f)
	{
		return;
	}
	if (Angst->RotLeft <= 0.0f)
	{
		Angst->Say(LOCTEXT("Faeule", "Nid-Fäule"), RotColor);
		Angst->RotTick = 1.0f;
	}
	Angst->RotLeft = FMath::Max(Angst->RotLeft, Seconds);
	Angst->RotDps = FMath::Max(Angst->RotDps, DamagePerSecond * GetSusceptibility(Player));
	Angst->RotSource = Source;
}

void UVaelAngst::SetHeld(AActor* Player, bool bInHeld)
{
	if (UVaelAngst* Angst = bInHeld ? Get(Player) : Find(Player))
	{
		Angst->bHeld = bInHeld;
	}
}

int32 UVaelAngst::Dispel(AActor* Player)
{
	int32 Count = 0;
	if (UVaelPotionEffects* Potions = UVaelPotionEffects::Find(Player))
	{
		Count += Potions->Dispel();
	}
	if (Player != nullptr && Player->GetWorld() != nullptr)
	{
		for (TActorIterator<AVaelGlimmDome> It(Player->GetWorld()); It; ++It)
		{
			if (It->GetOwner() == Player && It->IsUp())
			{
				It->Lower();
				++Count;
			}
		}
	}
	if (Count > 0)
	{
		UVaelCombatTextSubsystem::PostPickup(Player, LOCTEXT("Bann", "Gebannt"), FearColor);
	}
	return Count;
}

bool UVaelAngst::IsFrozen(const AActor* Player)
{
	const UVaelAngst* Angst = Find(Player);
	return Angst != nullptr && (Angst->Frozen > 0.0f || Angst->bHeld);
}

bool UVaelAngst::IsBound(const AActor* Player)
{
	const UVaelAngst* Angst = Find(Player);
	return Angst != nullptr && Angst->Bound > 0.0f;
}

bool UVaelAngst::IsHeld(const AActor* Player)
{
	const UVaelAngst* Angst = Find(Player);
	return Angst != nullptr && Angst->bHeld;
}

float UVaelAngst::GetMoveScale(const AActor* Player)
{
	const UVaelAngst* Angst = Find(Player);
	return Angst != nullptr && Angst->Panic > 0.0f ? PanicMoveScale : 1.0f;
}

float UVaelAngst::GetDamageScale(const AActor* Player)
{
	const UVaelAngst* Angst = Find(Player);
	return Angst != nullptr && Angst->Panic > 0.0f ? PanicDamageScale : 1.0f;
}

float UVaelAngst::GetHealShare(const AActor* Player)
{
	const UVaelAngst* Angst = Find(Player);
	return Angst != nullptr && Angst->RotLeft > 0.0f ? 0.5f : 1.0f;
}

int32 UVaelAngst::GetStacks(const AActor* Player)
{
	const UVaelAngst* Angst = Find(Player);
	return Angst != nullptr ? Angst->Stacks : 0;
}

void UVaelAngst::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const bool bAnything = Stacks > 0 || Panic > 0.0f || Frozen > 0.0f || Bound > 0.0f || RotLeft > 0.0f;
	if (bAnything)
	{
		LightCheck -= DeltaTime;
		if (LightCheck <= 0.0f)
		{
			LightCheck = 0.5f;
			const bool bWasLit = bLit;
			bLit = IsLit(GetWorld(), GetOwner()->GetActorLocation());
			if (bLit && !bWasLit)
			{
				Say(LOCTEXT("Licht", "Licht vertreibt die Angst"), FLinearColor(1.0f, 0.85f, 0.45f));
			}
		}
	}
	else
	{
		bLit = false;
	}

	// light makes every fear pass twice as fast (the rot is Nid in the blood, light does not help it)
	const float FearTime = DeltaTime * (bLit ? 2.0f : 1.0f);
	Frozen = FMath::Max(0.0f, Frozen - FearTime);
	Panic = FMath::Max(0.0f, Panic - FearTime);
	Bound = FMath::Max(0.0f, Bound - FearTime);
	if (Stacks > 0)
	{
		StackTimer -= FearTime;
		if (StackTimer <= 0.0f)
		{
			--Stacks;
			StackTimer = StackSeconds;
		}
	}
	if (RotLeft > 0.0f)
	{
		RotLeft -= DeltaTime;
		RotTick -= DeltaTime;
		if (RotTick <= 0.0f)
		{
			RotTick += 1.0f;
			UVaelCombatStatics::DealDamage(RotSource.Get(), GetOwner(), RotDps, EVaelElement::Mark);
		}
		if (RotLeft <= 0.0f)
		{
			RotDps = 0.0f;
		}
	}
	UpdateChain(DeltaTime);
}

void UVaelAngst::UpdateChain(float DeltaTime)
{
	if (Bound <= 0.0f)
	{
		if (Chain != nullptr)
		{
			Chain->SetVisibility(false);
		}
		return;
	}
	if (Chain == nullptr)
	{
		Chain = NewObject<UStaticMeshComponent>(GetOwner(), TEXT("Schattenfessel"));
		Chain->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
		Chain->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Chain->SetCastShadow(false);
		Chain->SetUsingAbsoluteLocation(true);
		Chain->SetUsingAbsoluteRotation(true);
		Chain->SetUsingAbsoluteScale(true);
		Chain->RegisterComponent();
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* Dark = UMaterialInstanceDynamic::Create(Base, Chain);
			Dark->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.03f, 0.0f, 0.05f));
			Chain->SetMaterial(0, Dark);
		}
	}
	// a taut dark chain from the anchor to the ankles
	const FVector Feet = GetOwner()->GetActorLocation() - FVector(0.0f, 0.0f, 70.0f);
	const FVector Span = Feet - ChainAnchor;
	Chain->SetVisibility(true);
	Chain->SetWorldLocation((Feet + ChainAnchor) * 0.5f);
	Chain->SetWorldRotation(FRotationMatrix::MakeFromZ(Span.GetSafeNormal()).Rotator());
	Chain->SetWorldScale3D(FVector(0.09f, 0.09f, Span.Size() / 100.0f));
}

#undef LOCTEXT_NAMESPACE
