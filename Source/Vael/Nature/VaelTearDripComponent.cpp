// Copyright Epic Games, Inc. All Rights Reserved.

#include "Nature/VaelTearDripComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "World/VaelGround.h"

namespace
{
	/** The Moderglocke's drop (shared with UVaelPlantLifeComponent): stands on its foot, 32 cm wide, 100 cm long; its
	 *  material takes Farbe and Glut */
	const TCHAR* TearDropMeshPath = TEXT("/Game/Vael/Kreaturen/Wurzelforst/Moderglocke/Effekte/SM_Moderglocke_Gifttropfen.SM_Moderglocke_Gifttropfen");
	constexpr float TearDropMeshWidth = 32.0f;
	constexpr float TearDropMeshLength = 100.0f;

	/** A 100 cm plane carrying the ring material (Tools/Kreaturenfabrik/unreal/traenenkelch_material.py); per instance
	 *  custom data 0 = how bright the ring still is */
	const TCHAR* TearRingMeshPath = TEXT("/Engine/BasicShapes/Plane.Plane");
	const TCHAR* TearRingMaterialPath = TEXT("/Game/Vael/Requisiten/Aschenmark/Traenenkelch/M_Traenenkelch_Ring.M_Traenenkelch_Ring");
	constexpr float TearRingMeshSize = 100.0f;

	constexpr int32 TearMaxDrops = 12;
	constexpr int32 TearMaxRings = 12;

	/** Seconds a drop swells at the tip before it lets go */
	constexpr float TearHang = 0.7f;
	constexpr float TearRingLife = 1.3f;
	constexpr float TearHealRingLife = 2.0f;

	/** The heartbeat of the materials (M_Traenenkelch_Hauch/_Herz, PulsTempo): 0.75..1 */
	float HeartBeat(float Time)
	{
		return 0.75f + 0.25f * FMath::Sin(Time * 1.6f);
	}
}

UVaelTearDripComponent::UVaelTearDripComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

FVector UVaelTearDripComponent::DanceOffset(float Time, float InPhase, float Reach)
{
	// Must match tanz() in traenenkelch_material.py
	const float T = Time + InPhase;
	return FVector(Reach * FMath::Sin(T * 1.3f), Reach * FMath::Sin(T * 0.9f + 1.0f), 1.3f * Reach * FMath::Sin(T * 1.7f + 0.5f));
}

UInstancedStaticMeshComponent* UVaelTearDripComponent::AddPieces(const TCHAR* MeshPath, const TCHAR* MaterialPath, int32 Count)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPath);
	if (Mesh == nullptr)
	{
		return nullptr;
	}

	UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(GetOwner());
	Component->SetupAttachment(this);
	Component->SetStaticMesh(Mesh);
	if (MaterialPath != nullptr)
	{
		UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, MaterialPath);
		if (Material == nullptr)
		{
			Component->DestroyComponent();
			return nullptr;
		}
		Component->SetMaterial(0, Material);
		Component->SetNumCustomDataFloats(1);
	}
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetCastShadow(false);
	Component->bReceivesDecals = false;
	Component->SetCanEverAffectNavigation(false);
	Component->SetUsingAbsoluteLocation(true);
	Component->SetUsingAbsoluteRotation(true);
	Component->SetUsingAbsoluteScale(true);
	Component->RegisterComponent();
	Component->SetWorldTransform(FTransform::Identity);
	const FTransform Hidden(FQuat::Identity, GetComponentLocation(), FVector::ZeroVector);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Component->AddInstance(Hidden, true);
	}
	return Component;
}

void UVaelTearDripComponent::Show(UStaticMeshComponent* InModel, const FVaelTearDrip& InDrip, const FLinearColor& InColor, float HealInterval, float HealRadius)
{
	Model = InModel;
	Drip = InDrip;
	Color = InColor;
	Interval = FMath::Max(HealInterval, 0.5f);
	Radius = FMath::Max(HealRadius, 10.0f);
	if (Model == nullptr || !Drip.bEnabled)
	{
		Stop();
		return;
	}

	Phase = FMath::FRandRange(0.0f, 100.0f);
	Falling.Init(FFalling(), TearMaxDrops);
	Lying.Init(FRing(), TearMaxRings);
	SinceHeal = FMath::FRandRange(0.0f, Interval);
	Credit = 0.0f;

	const FVector Tip = Model->GetComponentTransform().TransformPosition(Drip.DripPoint);
	FHitResult GroundHit;
	GroundZ = VaelGround::TraceGround(GetWorld(), Tip, Tip - FVector(0.0f, 0.0f, 600.0f), GroundHit) ? GroundHit.Location.Z : Model->GetComponentLocation().Z;

	if (HeartLight == nullptr)
	{
		HeartLight = NewObject<UPointLightComponent>(GetOwner());
		HeartLight->SetupAttachment(this);
		HeartLight->SetUsingAbsoluteLocation(true);
		HeartLight->SetCastShadows(false);
		HeartLight->RegisterComponent();
	}
	HeartLight->SetLightColor(Color);
	HeartLight->SetAttenuationRadius(Drip.LightRadius);
	HeartLight->SetVisibility(Drip.Light > 0.0f);

	if (Drops == nullptr)
	{
		Drops = AddPieces(TearDropMeshPath, nullptr, TearMaxDrops);
		if (Drops != nullptr)
		{
			if (UMaterialInstanceDynamic* Material = Drops->CreateDynamicMaterialInstance(0))
			{
				Material->SetVectorParameterValue(TEXT("Farbe"), Color);
				Material->SetScalarParameterValue(TEXT("Glut"), Drip.DropGlow);
				Material->SetScalarParameterValue(TEXT("Rauheit"), 0.05f);
			}
		}
		Rings = AddPieces(TearRingMeshPath, TearRingMaterialPath, TearMaxRings);
		if (Rings != nullptr)
		{
			if (UMaterialInstanceDynamic* Material = Rings->CreateDynamicMaterialInstance(0))
			{
				Material->SetVectorParameterValue(TEXT("Farbe"), Color);
			}
		}
	}
	if (Drops != nullptr)
	{
		Drops->SetVisibility(true);
	}
	if (Rings != nullptr)
	{
		Rings->SetVisibility(true);
	}

	// Heart and petals dance in the material; each plant in its own phase
	DanceMaterials.Reset();
	const TArray<FName> Slots = Model->GetMaterialSlotNames();
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		const FString Slot = Slots[Index].ToString();
		if (Slot.EndsWith(TEXT("Herz")) || Slot.EndsWith(TEXT("Bluete")) || Slot.EndsWith(TEXT("Schleier")))
		{
			if (UMaterialInstanceDynamic* Material = Model->CreateDynamicMaterialInstance(Index))
			{
				Material->SetScalarParameterValue(TEXT("TanzPhase"), Phase);
				Material->SetScalarParameterValue(TEXT("TanzWeite"), Drip.Dance);
				DanceMaterials.Add(Material);
			}
		}
	}
	SetComponentTickEnabled(true);
}

void UVaelTearDripComponent::Stop()
{
	Model = nullptr;
	if (HeartLight != nullptr)
	{
		HeartLight->SetVisibility(false);
	}
	if (Drops != nullptr)
	{
		Drops->SetVisibility(false);
	}
	if (Rings != nullptr)
	{
		Rings->SetVisibility(false);
	}
	SetComponentTickEnabled(false);
}

void UVaelTearDripComponent::SetBrightness(float Factor)
{
	Brightness = FMath::Max(Factor, 0.0f);
}

void UVaelTearDripComponent::Release(bool bHeals)
{
	for (FFalling& Drop : Falling)
	{
		if (Drop.Age < 0.0f)
		{
			Drop.Age = 0.0f;
			Drop.Speed = Drip.FallSpeed;
			Drop.bHeals = bHeals;
			return;
		}
	}
	// All busy: a healing drop still has to come, it takes the oldest small one's place
	if (bHeals)
	{
		FFalling* Oldest = nullptr;
		for (FFalling& Drop : Falling)
		{
			if (!Drop.bHeals && (Oldest == nullptr || Drop.Age > Oldest->Age))
			{
				Oldest = &Drop;
			}
		}
		if (Oldest != nullptr)
		{
			*Oldest = FFalling();
			Oldest->Age = 0.0f;
			Oldest->Speed = Drip.FallSpeed;
			Oldest->bHeals = true;
		}
	}
}

void UVaelTearDripComponent::Land(FFalling& Drop)
{
	FRing& Ring = Lying[NextRing];
	NextRing = (NextRing + 1) % Lying.Num();
	Ring.Where = FVector(Drop.Where.X, Drop.Where.Y, GroundZ + 1.0f);
	Ring.Age = 0.0f;
	Ring.Size = Drop.bHeals ? Radius * 2.0f : Drip.RingSize;
	Ring.Life = Drop.bHeals ? TearHealRingLife : TearRingLife;
	if (Drop.bHeals)
	{
		OnHealLanded.ExecuteIfBound(Ring.Where);
	}
	Drop.Age = -1.0f;
}

void UVaelTearDripComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (Model == nullptr)
	{
		return;
	}

	const float Time = GetWorld()->GetTimeSeconds();
	const FTransform ModelTransform = Model->GetComponentTransform();
	const FVector Tip = ModelTransform.TransformPosition(Drip.DripPoint);

	SinceHeal += DeltaTime;
	const bool bHealDue = SinceHeal >= Interval;
	if (bHealDue)
	{
		SinceHeal = 0.0f;
	}

	// Out of the picture only the healing goes on, straight under the tip
	if (!Model->WasRecentlyRendered(0.5f))
	{
		if (bHealDue)
		{
			OnHealLanded.ExecuteIfBound(FVector(Tip.X, Tip.Y, GroundZ));
		}
		return;
	}

	// The light sits in the heart and wanders with it, beating like the material
	if (HeartLight != nullptr)
	{
		HeartLight->SetWorldLocation(ModelTransform.TransformPosition(Drip.HeartPoint + DanceOffset(Time, Phase, Drip.Dance)));
		HeartLight->SetIntensity(Drip.Light * Brightness * HeartBeat(Time));
	}

	if (Drops == nullptr || Rings == nullptr)
	{
		if (bHealDue)
		{
			OnHealLanded.ExecuteIfBound(FVector(Tip.X, Tip.Y, GroundZ));
		}
		return;
	}

	Credit = FMath::Min(Credit + Drip.DropsPerSecond * DeltaTime, 1.5f);
	if (bHealDue)
	{
		Release(true);
	}
	else if (Credit >= 1.0f)
	{
		Credit -= 1.0f;
		Release(false);
	}

	const FTransform Hidden(FQuat::Identity, Tip, FVector::ZeroVector);
	TArray<FTransform> DropTransforms;
	DropTransforms.Init(Hidden, TearMaxDrops);
	for (int32 Index = 0; Index < Falling.Num(); ++Index)
	{
		FFalling& Drop = Falling[Index];
		if (Drop.Age < 0.0f)
		{
			continue;
		}
		Drop.Age += DeltaTime;
		const float Thick = Drip.DropSize * (Drop.bHeals ? 2.0f : 1.0f);
		if (Drop.Age < TearHang)
		{
			// Swells at the tip and goes with the flower
			const float Grown = Drop.Age / TearHang;
			Drop.Where = Tip;
			const float Now = Thick * Grown;
			DropTransforms[Index] = FTransform(FQuat::Identity, Tip - FVector(0.0f, 0.0f, Now * 2.0f),
				FVector(Now / TearDropMeshWidth, Now / TearDropMeshWidth, Now * 2.0f / TearDropMeshLength));
			continue;
		}
		Drop.Speed += Drip.FallSpeedGain * DeltaTime;
		Drop.Where.Z -= Drop.Speed * DeltaTime;
		if (Drop.Where.Z <= GroundZ)
		{
			Land(Drop);
			continue;
		}
		DropTransforms[Index] = FTransform(FQuat::Identity, Drop.Where - FVector(0.0f, 0.0f, Thick * 2.0f),
			FVector(Thick / TearDropMeshWidth, Thick / TearDropMeshWidth, Thick * 2.0f / TearDropMeshLength));
	}

	TArray<FTransform> RingTransforms;
	RingTransforms.Init(Hidden, TearMaxRings);
	TArray<float> RingLight;
	RingLight.Init(0.0f, TearMaxRings);
	for (int32 Index = 0; Index < Lying.Num(); ++Index)
	{
		FRing& Ring = Lying[Index];
		if (Ring.Age < 0.0f)
		{
			continue;
		}
		Ring.Age += DeltaTime;
		const float Share = Ring.Age / Ring.Life;
		if (Share >= 1.0f)
		{
			Ring.Age = -1.0f;
			continue;
		}
		// Opens fast, slows, fades
		const float Open = FMath::InterpEaseOut(0.08f, 1.0f, Share, 2.5f);
		const float Size = Ring.Size * Open / TearRingMeshSize;
		RingTransforms[Index] = FTransform(FQuat::Identity, Ring.Where, FVector(Size, Size, 1.0f));
		RingLight[Index] = Drip.RingGlow * Brightness * FMath::Pow(1.0f - Share, 1.5f) * (Ring.Life > TearRingLife ? 1.6f : 1.0f);
	}

	Drops->BatchUpdateInstancesTransforms(0, DropTransforms, true, false, true);
	Rings->BatchUpdateInstancesTransforms(0, RingTransforms, true, false, true);
	for (int32 Index = 0; Index < TearMaxRings; ++Index)
	{
		Rings->SetCustomDataValue(Index, 0, RingLight[Index], Index == TearMaxRings - 1);
	}
}
