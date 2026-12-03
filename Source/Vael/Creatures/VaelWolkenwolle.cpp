// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelWolkenwolle.h"
#include "Components/SkeletalMeshComponent.h"
#include "Magic/VaelCloudCards.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// The storm-grey cloud card of the mist kit, darkened to near-black wool
	const TCHAR* WollKarte = TEXT("/Game/Vael/Effects/Nebel/MI_Vael_Wolke_Sturm.MI_Vael_Wolke_Sturm");

	UVaelCloudCardsComponent* MakeCards(UVaelWolkenwolleComponent* Owner, UMaterialInterface* Material)
	{
		UVaelCloudCardsComponent* Cards = NewObject<UVaelCloudCardsComponent>(Owner->GetOwner());
		Cards->SetupAttachment(Owner);
		// Card places are world places: the component sits at the world's origin, unturned
		Cards->SetUsingAbsoluteLocation(true);
		Cards->SetUsingAbsoluteRotation(true);
		Cards->SetUsingAbsoluteScale(true);
		Cards->RegisterComponent();
		Cards->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		Cards->SetWorldScale3D(FVector::OneVector);
		Cards->Init(Material);
		return Cards;
	}
}

UVaelWolkenwolleComponent::UVaelWolkenwolleComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UVaelWolkenwolleComponent::Init(USkeletalMeshComponent* InMesh, const TArray<FWollKnochen>& Bones, const FLinearColor& Color)
{
	Mesh = InMesh;
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, WollKarte);
	if (Mesh == nullptr || Base == nullptr)
	{
		return;
	}
	Material = UMaterialInstanceDynamic::Create(Base, this);
	Material->SetVectorParameterValue(TEXT("Farbe"), Color);
	Material->SetScalarParameterValue(TEXT("Eigenlicht"), 0.04f);
	Material->SetScalarParameterValue(TEXT("Schatten"), 0.45f);
	// The thundercloud: the same dark, a faint cold light inside as if lightning slept in it
	StormMaterial = UMaterialInstanceDynamic::Create(Base, this);
	StormMaterial->SetVectorParameterValue(TEXT("Farbe"), Color * 1.6f + FLinearColor(0.02f, 0.03f, 0.05f));
	StormMaterial->SetScalarParameterValue(TEXT("Eigenlicht"), 0.08f);
	StormMaterial->SetScalarParameterValue(TEXT("Schatten"), 0.3f);
	Cards = MakeCards(this, Material);
	StormCards = MakeCards(this, StormMaterial);

	// Puffs spread round every bone, more on the back and the top than on the belly
	const float Scale = Mesh->GetComponentScale().X;
	for (const FWollKnochen& Knochen : Bones)
	{
		const int32 BoneIndex = Mesh->GetBoneIndex(Knochen.Bone);
		if (BoneIndex == INDEX_NONE)
		{
			continue;
		}
		// The bone's length: towards its first child, else a guess
		FVector Along(Knochen.Radius * 2.0f * Scale, 0.0f, 0.0f);
		// the bone's frame without the mesh's scale: puff offsets are world centimetres
		FTransform BoneWorld = Mesh->GetBoneTransform(BoneIndex);
		BoneWorld.SetScale3D(FVector::OneVector);
		for (int32 Child = 0; Child < Mesh->GetNumBones(); ++Child)
		{
			if (Mesh->GetBoneName(Child) != NAME_None && Mesh->GetParentBone(Mesh->GetBoneName(Child)) == Knochen.Bone)
			{
				Along = BoneWorld.InverseTransformPosition(Mesh->GetBoneTransform(Child).GetLocation());
				break;
			}
		}
		const FVector Up = BoneWorld.InverseTransformVectorNoScale(FVector::UpVector);
		for (int32 Index = 0; Index < Knochen.Puffs; ++Index)
		{
			FPuff& Puff = Puffs.AddDefaulted_GetRef();
			Puff.Bone = Knochen.Bone;
			FVector Out = FMath::VRand();
			// mostly upwards and to the sides
			Out = (Out + Up * 0.5f).GetSafeNormal();
			const FVector OnBone = Along * FMath::FRandRange(0.05f, 0.95f);
			const FVector Side = (Out - Along.GetSafeNormal() * FVector::DotProduct(Out, Along.GetSafeNormal())).GetSafeNormal();
			// sits on the body, its outer half standing out of the skin
			Puff.Local = OnBone + Side * Knochen.Radius * Scale * FMath::FRandRange(0.55f, 0.9f);
			// loose puffs further out trail more softly
			Puff.Spring = FMath::FRandRange(38.0f, 75.0f);
			Puff.Size = Knochen.PuffSize * FMath::FRandRange(0.75f, 1.2f) * Scale;
			Puff.Phase = FMath::FRandRange(0.0f, UE_TWO_PI);
			Puff.Back = 1.0f;
			Puff.Card = TakeCard(Cards, SpareCards, PuffWorld(Puff), Puff.Size, 0.95f);
		}
	}
	StormCenter = GetOwner()->GetActorLocation() + FVector(0.0f, 0.0f, StormHeight);
}

int32 UVaelWolkenwolleComponent::TakeCard(UVaelCloudCardsComponent* Into, TArray<int32>& Spare, const FVector& World, float Size, float Solid)
{
	if (Into == nullptr)
	{
		return INDEX_NONE;
	}
	if (Spare.Num() > 0)
	{
		const int32 Card = Spare.Pop(EAllowShrinking::No);
		Into->SetCard(Card, World, Size, Solid);
		return Card;
	}
	return Into->AddCard(World, Size, Solid);
}

FVector UVaelWolkenwolleComponent::PuffWorld(const FPuff& Puff) const
{
	const int32 BoneIndex = Mesh != nullptr ? Mesh->GetBoneIndex(Puff.Bone) : INDEX_NONE;
	if (BoneIndex == INDEX_NONE)
	{
		return GetComponentLocation();
	}
	const FTransform BoneWorld = Mesh->GetBoneTransform(BoneIndex);
	return BoneWorld.GetLocation() + BoneWorld.GetRotation().RotateVector(Puff.Local);
}

float UVaelWolkenwolleComponent::GetWool() const
{
	if (Puffs.Num() == 0)
	{
		return 0.0f;
	}
	float Sum = 0.0f;
	for (const FPuff& Puff : Puffs)
	{
		Sum += Puff.bOn ? Puff.Back : 0.0f;
	}
	return Sum / Puffs.Num();
}

void UVaelWolkenwolleComponent::Shed(int32 Count, const FVector& Push)
{
	// the puffs highest on the body go first (they are the lightest)
	TArray<int32> On;
	for (int32 Index = 0; Index < Puffs.Num(); ++Index)
	{
		if (Puffs[Index].bOn && Puffs[Index].Back > 0.9f)
		{
			On.Add(Index);
		}
	}
	On.Sort([this](int32 A, int32 B) { return PuffWorld(Puffs[A]).Z > PuffWorld(Puffs[B]).Z; });
	for (int32 Index = 0; Index < FMath::Min(Count, On.Num()); ++Index)
	{
		// not always the very top: a little choice among the high ones
		const int32 Pick = On[FMath::Min(Index + FMath::RandRange(0, 2), On.Num() - 1)];
		FPuff& Puff = Puffs[Pick];
		if (!Puff.bOn)
		{
			continue;
		}
		Puff.bOn = false;
		Puff.Back = 0.0f;
		FFree& Free = Flying.AddDefaulted_GetRef();
		Free.Place = Puff.bPlaced ? Puff.Place : PuffWorld(Puff);
		Free.Velocity = Push * 0.5f + FVector(FMath::FRandRange(-90.0f, 90.0f), FMath::FRandRange(-90.0f, 90.0f), FMath::FRandRange(520.0f, 780.0f));
		Free.Size = Puff.Size;
		// the puff's card flies on; the body gets a fresh one when it grows back
		Free.Card = Puff.Card;
		Puff.Card = INDEX_NONE;
	}
}

void UVaelWolkenwolleComponent::ReleaseAll()
{
	for (FPuff& Puff : Puffs)
	{
		Puff.Back = 1.0f;
	}
	Shed(Puffs.Num());
	RegrowSeconds = 1e9f;
}

void UVaelWolkenwolleComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Cards == nullptr || Mesh == nullptr)
	{
		return;
	}
	Time += DeltaTime;
	const FVector Home = GetOwner()->GetActorLocation();
	// unseen and nothing in the air: the wool waits (it snaps back to its bones when seen again)
	if (!GetOwner()->WasRecentlyRendered(0.5f) && Flying.Num() == 0 && Storm.Num() == 0 && Fetzen.Num() == 0)
	{
		LastOwnerPlace = Home;
		return;
	}
	// The thundercloud drifts after its creature, slowly, high above it
	StormCenter = FMath::VInterpTo(StormCenter, Home + FVector(0.0f, 0.0f, StormHeight), DeltaTime, 0.35f);

	// Regrowth: one bare place after the other fills again
	RegrowClock += DeltaTime;
	if (RegrowClock >= RegrowSeconds)
	{
		RegrowClock = 0.0f;
		for (FPuff& Puff : Puffs)
		{
			if (!Puff.bOn)
			{
				Puff.bOn = true;
				Puff.Back = 0.0f;
				Puff.Card = TakeCard(Cards, SpareCards, PuffWorld(Puff), 1.0f, 0.0f);
				break;
			}
		}
	}

	// how fast the body goes: the wind of its running plucks at the wool
	if (DeltaTime > 0.0f)
	{
		OwnerVelocity = LastOwnerPlace.IsZero() ? FVector::ZeroVector : (Home - LastOwnerPlace) / DeltaTime;
	}
	LastOwnerPlace = Home;

	// The wool on the body (Boris 2026-12-03): it sits on the skeleton, it is not part of it. Every puff hangs on a
	// soft spring after its place on the bone, a little late, so the fluff wobbles and swings after every hop and
	// landing. Breathes a little, grown back ones swell in
	const float Step = FMath::Min(DeltaTime, 1.0f / 30.0f);
	for (FPuff& Puff : Puffs)
	{
		if (!Puff.bOn || Puff.Card == INDEX_NONE)
		{
			Puff.bPlaced = false;
			continue;
		}
		const FVector Target = PuffWorld(Puff);
		if (!Puff.bPlaced || FVector::DistSquared(Puff.Place, Target) > FMath::Square(150.0f))
		{
			Puff.Place = Target;
			Puff.Velocity = FVector::ZeroVector;
			Puff.bPlaced = true;
		}
		for (float Left = DeltaTime; Left > 0.0f; Left -= Step)
		{
			const float Dt = FMath::Min(Step, Left);
			// critically damped a little under: one soft overshoot, then still
			const float K = Puff.Spring;
			Puff.Velocity += ((Target - Puff.Place) * K - Puff.Velocity * (1.3f * FMath::Sqrt(K))) * Dt;
			Puff.Place += Puff.Velocity * Dt;
		}
		Puff.Back = FMath::Min(1.0f, Puff.Back + DeltaTime / 1.5f);
		const float Breath = 1.0f + 0.06f * FMath::Sin(Time * 1.7f + Puff.Phase);
		Cards->SetCard(Puff.Card, Puff.Place, Puff.Size * Breath * (0.3f + 0.7f * Puff.Back), 0.95f * Puff.Back);
	}

	// Now and then the wind plucks a small wisp off the top of the wool; faster running, more wisps
	FetzenClock -= DeltaTime * (1.0f + OwnerVelocity.Size2D() / 300.0f);
	if (FetzenClock <= 0.0f && RegrowSeconds < 1e8f)
	{
		FetzenClock = FetzenTakt * FMath::FRandRange(0.6f, 2.0f);
		const int32 From = FMath::RandRange(0, Puffs.Num() - 1);
		if (Puffs.IsValidIndex(From) && Puffs[From].bOn && Puffs[From].bPlaced && Puffs[From].Back > 0.9f)
		{
			FFetzen& Wisp = Fetzen.AddDefaulted_GetRef();
			Wisp.Place = Puffs[From].Place + FVector(0.0f, 0.0f, Puffs[From].Size * 0.3f);
			Wisp.Velocity = -OwnerVelocity * 0.25f + FVector(FMath::FRandRange(-25.0f, 25.0f), FMath::FRandRange(-25.0f, 25.0f), FMath::FRandRange(25.0f, 60.0f));
			Wisp.Size = Puffs[From].Size * FMath::FRandRange(0.3f, 0.45f);
			Wisp.Life = FMath::FRandRange(1.2f, 2.2f);
			Wisp.Card = TakeCard(Cards, SpareCards, Wisp.Place, Wisp.Size, 0.0f);
		}
	}
	for (int32 Index = Fetzen.Num() - 1; Index >= 0; --Index)
	{
		FFetzen& Wisp = Fetzen[Index];
		Wisp.Age += DeltaTime;
		Wisp.Velocity *= FMath::Exp(-0.8f * DeltaTime);
		Wisp.Place += Wisp.Velocity * DeltaTime;
		const float Life = Wisp.Age / Wisp.Life;
		if (Life >= 1.0f)
		{
			Cards->SetCard(Wisp.Card, Wisp.Place, 1.0f, 0.0f);
			SpareCards.Add(Wisp.Card);
			Fetzen.RemoveAtSwap(Index, EAllowShrinking::No);
			continue;
		}
		Cards->SetCard(Wisp.Card, Wisp.Place, Wisp.Size * (1.0f + Life * 0.8f), 0.8f * FMath::Min(Life * 8.0f, 1.0f) * (1.0f - Life));
	}

	// Torn-off puffs shoot up, slow down, swell and join the thundercloud
	for (int32 Index = Flying.Num() - 1; Index >= 0; --Index)
	{
		FFree& Free = Flying[Index];
		Free.Age += DeltaTime;
		const FVector Target = StormCenter + Free.StormOffset;
		if (Free.StormOffset.IsZero())
		{
			Free.StormOffset = FVector(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-0.3f, 0.3f))
				* FVector(230.0f, 230.0f, 70.0f);
		}
		// the pull towards the cloud grows as the first shot fades
		Free.Velocity = Free.Velocity * FMath::Exp(-1.4f * DeltaTime) + (Target - Free.Place) * FMath::Min(1.0f, Free.Age) * 2.2f * DeltaTime;
		Free.Place += Free.Velocity * DeltaTime;
		const float Grow = 1.0f + FMath::Min(Free.Age, 1.5f) * 0.8f;
		Cards->SetCard(Free.Card, Free.Place, Free.Size * Grow, 0.9f);
		if (Free.Age > 1.2f && FVector::Dist(Free.Place, Target) < 120.0f)
		{
			Cards->SetCard(Free.Card, Free.Place, 1.0f, 0.0f);
			SpareCards.Add(Free.Card);
			FFree Joined = Free;
			Joined.Age = 0.0f;
			Joined.bInStorm = true;
			Joined.Size = Free.Size * 2.6f;
			Joined.Card = TakeCard(StormCards, SpareStormCards, Free.Place, Joined.Size, 0.0f);
			Storm.Add(Joined);
			Flying.RemoveAtSwap(Index, EAllowShrinking::No);
		}
	}

	// The thundercloud: its puffs roll slowly round its middle; each fades after StormLife
	for (int32 Index = Storm.Num() - 1; Index >= 0; --Index)
	{
		FFree& Puff = Storm[Index];
		Puff.Age += DeltaTime;
		const float Angle = Time * 0.25f + Index * 0.9f;
		const FVector Roll = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * 25.0f;
		Puff.Place = FMath::VInterpTo(Puff.Place, StormCenter + Puff.StormOffset + Roll, DeltaTime, 1.2f);
		const float In = FMath::Min(Puff.Age / 0.8f, 1.0f);
		const float Out = FMath::Clamp((StormLife - Puff.Age) / 3.0f, 0.0f, 1.0f);
		StormCards->SetCard(Puff.Card, Puff.Place, Puff.Size * (0.8f + 0.2f * In), 0.85f * In * Out);
		if (Puff.Age > StormLife)
		{
			StormCards->SetCard(Puff.Card, Puff.Place, 1.0f, 0.0f);
			SpareStormCards.Add(Puff.Card);
			Storm.RemoveAtSwap(Index, EAllowShrinking::No);
		}
	}
	Cards->Commit();
	StormCards->Commit();
}
