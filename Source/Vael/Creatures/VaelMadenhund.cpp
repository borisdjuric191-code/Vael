// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelMadenhund.h"
#include "Combat/VaelCombatStatics.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Creatures/VaelMaden.h"
#include "Magic/VaelSpellEffects.h"
#include "Player/VaelCharacter.h"
#include "Vael.h"

#define LOCTEXT_NAMESPACE "VaelMadenhund"

namespace
{
	/** Ground below the actor (the capsule centre) */
	constexpr float HoundHalfHeight = 60.0f;
	/** Hips of the four legs: front left/right, back left/right (cm from the centre) */
	const FVector HoundHips[] = { FVector(48.0f, -30.0f, -5.0f), FVector(48.0f, 30.0f, -5.0f), FVector(-48.0f, -30.0f, -5.0f), FVector(-48.0f, 30.0f, -5.0f) };
	/** Leaps at its prey, how fast and for how long */
	constexpr float LeapSpeed = 1500.0f;
	constexpr float LeapSeconds = 0.38f;
	constexpr float OpenSeconds = 0.45f;
	constexpr float ShoveSeconds = 0.6f;
}

UVaelMadenhundData::UVaelMadenhundData()
{
	DisplayName = LOCTEXT("Madenhund", "Madenhund");
	KindId = TEXT("Madenhund");
	CompendiumId = TEXT("Madenhund");
	CreatureClass = AVaelMadenhund::StaticClass();
	Rank = EVaelCreatureRank::Elite;
	DayAwareness = 1.0f;
	NightAwareness = 1.0f;
	MaxHealth = 150.0f;
	MoveSpeed = 470.0f;
	CollisionRadius = 62.0f;
	CollisionHalfHeight = HoundHalfHeight;
	AggroRange = 1900.0f;
	KnockbackMultiplier = 0.4f;
	bCanBeFrozen = true;
	HealthOrbChance = 0.5f;
}

AVaelMadenhund::AVaelMadenhund()
{
	PrimaryActorTick.bCanEverTick = true;
}

TSubclassOf<UVaelCreatureData> AVaelMadenhund::GetDefaultDataClass() const
{
	return UVaelMadenhundData::StaticClass();
}

void AVaelMadenhund::BeginPlay()
{
	Super::BeginPlay();
	// big enough to read from the game camera next to a player
	SetActorScale3D(FVector(1.35f));
	BuildBody();
	LastLocation = GetActorLocation();
	UE_LOG(LogVael, Log, TEXT("Madenhund '%s' forms at %s"), *GetName(), *GetActorLocation().ToString());
}

void AVaelMadenhund::FillEllipsoid(UInstancedStaticMeshComponent* Worms, const FVector& Centre, const FVector& Radii, int32 Count, float Hang, float Size)
{
	if (Worms == nullptr)
	{
		return;
	}
	FRandomStream Random(GetTypeHash(GetName()) + Count);
	TArray<FTransform> Strands;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector Direction = Random.GetUnitVector();
		const FVector Place = Centre + Direction * Radii * Random.FRandRange(0.82f, 1.02f);
		// Lying flat on the surface and flowing back along the body like a liquid skin (Boris 02.12.2026: one even mass, not
		// fur); a few drip from the underside
		const FVector Flow = (FVector(-1.0f, 0.0f, 0.0f) + Random.GetUnitVector() * 0.9f).GetSafeNormal();
		FVector Heading = (Flow - Direction * FVector::DotProduct(Flow, Direction)).GetSafeNormal();
		if (Heading.IsNearlyZero())
		{
			Heading = FVector::CrossProduct(Direction, FVector::UpVector).GetSafeNormal();
		}
		if (Direction.Z < -0.2f && Random.FRand() < Hang * 0.35f)
		{
			Heading = (FVector::DownVector * 2.0f + Random.GetUnitVector() * 0.5f).GetSafeNormal();
		}
		const float Scale = Size * Random.FRandRange(0.7f, 1.3f);
		Strands.Add(FTransform(FRotationMatrix::MakeFromXZ(Heading, Direction).Rotator(), Place, FVector(Scale, Scale * 1.2f, Scale * 1.2f)));
	}
	Worms->AddInstances(Strands, false);
}

void AVaelMadenhund::BuildBody()
{
	// The placeholder sphere of a creature without a model stays hidden: the whole beast is worms
	TArray<UStaticMeshComponent*> Shapes;
	GetComponents<UStaticMeshComponent>(Shapes);
	for (UStaticMeshComponent* Shape : Shapes)
	{
		if (Shape != nullptr && !Shape->IsA<UInstancedStaticMeshComponent>())
		{
			Shape->SetHiddenInGame(true);
		}
	}
	BodyRoot = NewObject<USceneComponent>(this, TEXT("Leib"));
	BodyRoot->SetupAttachment(GetRootComponent());
	BodyRoot->RegisterComponent();

	Torso = UVaelMadenHuelle::MakeWorms(this, BodyRoot, NAME_None, 0, false);
	FillEllipsoid(Torso, FVector(-5.0f, 0.0f, 18.0f), FVector(82.0f, 44.0f, 40.0f), 620, 0.6f, 1.0f);
	// a second layer underneath, so the body is one closed mass and not a basket of maggots
	FillEllipsoid(Torso, FVector(-5.0f, 0.0f, 18.0f), FVector(64.0f, 33.0f, 30.0f), 360, 0.0f, 0.9f);
	// the tail: strands trailing off the back
	FillEllipsoid(Torso, FVector(-95.0f, 0.0f, 12.0f), FVector(25.0f, 12.0f, 12.0f), 70, 0.0f, 0.85f);

	HeadRoot = NewObject<USceneComponent>(this, TEXT("Kopf"));
	HeadRoot->SetupAttachment(BodyRoot);
	HeadRoot->SetRelativeLocation(FVector(78.0f, 0.0f, 28.0f));
	HeadRoot->RegisterComponent();
	Head = UVaelMadenHuelle::MakeWorms(this, HeadRoot, NAME_None, 0, false);
	FillEllipsoid(Head, FVector(-5.0f, 0.0f, 0.0f), FVector(30.0f, 28.0f, 26.0f), 200, 0.3f, 0.8f);
	FillEllipsoid(Head, FVector(-5.0f, 0.0f, 0.0f), FVector(21.0f, 19.0f, 18.0f), 90, 0.0f, 0.75f);

	// The jaws: two cones of strands hinged at the back of the head that open wide
	const auto MakeJaw = [this](float Side)
	{
		UInstancedStaticMeshComponent* Jaw = UVaelMadenHuelle::MakeWorms(this, HeadRoot, NAME_None, 0, false);
		if (Jaw == nullptr)
		{
			return Jaw;
		}
		Jaw->SetRelativeLocation(FVector(5.0f, 0.0f, 0.0f));
		FRandomStream Random(Side > 0.0f ? 11 : 12);
		TArray<FTransform> Strands;
		for (int32 Index = 0; Index < 170; ++Index)
		{
			const float Along = Random.FRandRange(0.0f, 1.0f);
			const float Angle = Random.FRandRange(-80.0f, 80.0f);
			const float Width = FMath::Lerp(26.0f, 10.0f, Along);
			const FVector Place(Along * 62.0f, Width * FMath::Sin(FMath::DegreesToRadians(Angle)), Side * Width * FMath::Cos(FMath::DegreesToRadians(Angle)) * 0.7f + Side * 4.0f);
			// along the jaw, the front edge curls in like teeth
			FVector Heading = FVector(1.0f, 0.0f, Along > 0.8f ? -Side * 1.2f : 0.0f).GetSafeNormal().RotateAngleAxis(Random.FRandRange(-25.0f, 25.0f), FVector::UpVector);
			Strands.Add(FTransform(Heading.Rotation(), Place, FVector(Random.FRandRange(0.65f, 0.95f))));
		}
		Jaw->AddInstances(Strands, false);
		return Jaw;
	};
	UpperJaw = MakeJaw(1.0f);
	LowerJaw = MakeJaw(-1.0f);

	UMaterialInterface* Core = nullptr;
	UMaterialInterface* Glow = nullptr;
	VaelEffects::LoadLookMaterials(Core, Glow);
	// A red glowing throat deep in the maw, seen only when it opens
	Throat = VaelEffects::AddLookShape(this, Glow, FLinearColor(1.0f, 0.06f, 0.02f), 5.0f);
	Throat->AttachToComponent(HeadRoot, FAttachmentTransformRules::KeepRelativeTransform);
	Throat->SetRelativeLocation(FVector(18.0f, 0.0f, 0.0f));
	Throat->SetRelativeScale3D(FVector(0.28f, 0.34f, 0.22f));
	for (const float Sign : { -1.0f, 1.0f })
	{
		UStaticMeshComponent* Eye = VaelEffects::AddLookShape(this, Glow, FLinearColor(1.0f, 0.05f, 0.02f), 4.0f);
		Eye->AttachToComponent(HeadRoot, FAttachmentTransformRules::KeepRelativeTransform);
		Eye->SetRelativeLocation(FVector(22.0f, Sign * 15.0f, 16.0f));
		Eye->SetRelativeScale3D(FVector(0.075f));
		Eye->SetVisibility(true);
		Eyes.Add(Eye);
	}

	// Four legs: columns of strands from the hip to the ground
	for (const FVector& Hip : HoundHips)
	{
		UInstancedStaticMeshComponent* Leg = UVaelMadenHuelle::MakeWorms(this, BodyRoot, NAME_None, 0, false);
		if (Leg == nullptr)
		{
			continue;
		}
		Leg->SetRelativeLocation(Hip);
		FRandomStream Random(GetTypeHash(Hip));
		TArray<FTransform> Strands;
		for (int32 Index = 0; Index < 70; ++Index)
		{
			const float Down = Random.FRandRange(0.0f, HoundHalfHeight + Hip.Z * -1.0f + 2.0f);
			const float Thick = FMath::Lerp(15.0f, 7.0f, Down / 60.0f);
			const FVector Out = FVector(0.0f, 1.0f, 0.0f).RotateAngleAxis(Random.FRandRange(0.0f, 360.0f), FVector::UpVector);
			const FVector Heading = FVector(Random.FRandRange(-0.3f, 0.3f), Random.FRandRange(-0.3f, 0.3f), -1.0f).GetSafeNormal();
			Strands.Add(FTransform(FRotationMatrix::MakeFromXZ(Heading, Out).Rotator(), FVector(0.0f, 0.0f, -Down) + Out * Thick, FVector(Random.FRandRange(0.65f, 0.9f))));
		}
		Leg->AddInstances(Strands, false);
		Legs.Add(Leg);
	}

	// The mesh that binds it to its prey, hidden until then
	Net = UVaelMadenHuelle::MakeWorms(this, GetRootComponent(), NAME_None, 220, true);
	if (Net != nullptr)
	{
		Net->SetVisibility(false);
	}

	// Every part remembers where its maggots belong; it forms out of a heap on the ground
	for (UInstancedStaticMeshComponent* Part : { Torso.Get(), Head.Get(), UpperJaw.Get(), LowerJaw.Get() })
	{
		if (Part != nullptr)
		{
			FlowParts.Add(Part);
		}
	}
	for (UInstancedStaticMeshComponent* Leg : Legs)
	{
		if (Leg != nullptr)
		{
			FlowParts.Add(Leg);
		}
	}
	for (UInstancedStaticMeshComponent* Part : FlowParts)
	{
		TArray<FTransform>& Full = FlowFull.AddDefaulted_GetRef();
		for (int32 Index = 0; Index < Part->GetInstanceCount(); ++Index)
		{
			FTransform Place;
			Part->GetInstanceTransform(Index, Place, false);
			Full.Add(Place);
		}
	}
	Formed = 0.0f;
	FlowSource = GetActorLocation() - FVector(0.0f, 0.0f, HoundHalfHeight * GetActorScale3D().Z - 10.0f);
}

FVector AVaelMadenhund::GetMawPoint() const
{
	return HeadRoot != nullptr ? HeadRoot->GetComponentTransform().TransformPosition(FVector(55.0f, 0.0f, -5.0f)) : GetActorLocation();
}

float AVaelMadenhund::GetIncomingDamageMultiplier(const FGameplayTagContainer& DamageTags) const
{
	// Water washes the worms apart
	const float Base = Super::GetIncomingDamageMultiplier(DamageTags);
	return UVaelCombatStatics::HasStatus(this, EVaelStatus::Wet) ? Base * 2.0f : Base;
}

void AVaelMadenhund::TickBehavior(float DeltaSeconds)
{
	const UVaelMadenhundData* Data = GetData<UVaelMadenhundData>();
	const float Now = GetWorld()->GetTimeSeconds();
	MawTime += DeltaSeconds;

	switch (Maw)
	{
	case EMaw::Prowl:
	{
		float Distance = 0.0f;
		AActor* Target = FindTarget(Data->AggroRange, &Distance);
		if (Target == nullptr)
		{
			return;
		}
		Prey = Target;
		if (Distance <= Data->MawRange && Now >= MawReady)
		{
			// It stops, crouches and tears its maw open
			Maw = EMaw::Open;
			MawTime = 0.0f;
			FaceTowards(Target->GetActorLocation());
			return;
		}
		if (Distance > Data->CollisionRadius + 60.0f)
		{
			MoveTowards(Target->GetActorLocation(), Data->MoveSpeed);
		}
		return;
	}
	case EMaw::Open:
		if (Prey.IsValid())
		{
			FaceTowards(Prey->GetActorLocation());
			LeapDirection = (Prey->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		}
		if (MawTime >= OpenSeconds)
		{
			Maw = EMaw::Leap;
			MawTime = 0.0f;
		}
		return;
	case EMaw::Leap:
	{
		MoveInDirection(LeapDirection, LeapSpeed);
		AVaelCharacter* Player = Cast<AVaelCharacter>(Prey.Get());
		if (Player != nullptr && FVector::Dist2D(Player->GetActorLocation(), GetMawPoint()) <= 90.0f + Player->GetSimpleCollisionRadius() && !Player->IsDodging())
		{
			// The maw closes on the prey: the two are bound in a mesh of worms
			Maw = EMaw::Hold;
			MawTime = 0.0f;
			HitPlayer(Player, Data->GrabDamage, EVaelElement::Earth);
			Player->ApplyStun(Data->HoldSeconds + 0.1f);
			UE_LOG(LogVael, Log, TEXT("Madenhund '%s' seizes '%s'"), *GetName(), *Player->GetName());
		}
		else if (MawTime >= LeapSeconds)
		{
			Release(false);
		}
		return;
	}
	case EMaw::Hold:
	{
		AVaelCharacter* Player = Cast<AVaelCharacter>(Prey.Get());
		if (Player == nullptr || Player->IsDowned())
		{
			Release(false);
			return;
		}
		Player->ApplyPull(GetMawPoint() + GetActorForwardVector() * 30.0f, 500.0f, DeltaSeconds);
		if (MawTime >= Data->HoldSeconds)
		{
			Release(true);
		}
		return;
	}
	case EMaw::Shove:
		if (MawTime >= ShoveSeconds)
		{
			Maw = EMaw::Prowl;
		}
		return;
	}
}

void AVaelMadenhund::Release(bool bShove)
{
	const UVaelMadenhundData* Data = GetData<UVaelMadenhundData>();
	AVaelCharacter* Player = Cast<AVaelCharacter>(Prey.Get());
	if (bShove && Player != nullptr)
	{
		// It thrusts the prey away, covered in maggots, and flows back into its four legs
		HitPlayer(Player, Data->ShoveDamage, EVaelElement::Earth);
		Player->ApplyKnockback((Player->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(), Data->ShoveSpeed);
		UVaelMaden::Infest(this, Player, Data->ShoveMaggots);
	}
	Maw = bShove ? EMaw::Shove : EMaw::Prowl;
	MawTime = 0.0f;
	MawReady = GetWorld()->GetTimeSeconds() + (bShove ? Data->MawCooldown : Data->MawCooldown * 0.5f);
	if (Net != nullptr)
	{
		Net->SetVisibility(false);
	}
}

void AVaelMadenhund::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsDead())
	{
		Pose(DeltaSeconds);
	}
}

void AVaelMadenhund::Pose(float DeltaSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const float Speed = (GetActorLocation() - LastLocation).Size2D() / FMath::Max(DeltaSeconds, 0.001f);
	LastLocation = GetActorLocation();

	// The maw: wide open before and during the leap, half shut on the prey, shut otherwise
	const float WantOpen = Maw == EMaw::Open || Maw == EMaw::Leap ? 1.0f : Maw == EMaw::Hold ? 0.35f : 0.0f;
	Open = FMath::FInterpTo(Open, WantOpen, DeltaSeconds, Maw == EMaw::Hold ? 14.0f : 7.0f);
	const float WantCrouch = Maw == EMaw::Open ? 1.0f : Maw == EMaw::Shove ? 0.5f : 0.0f;
	Crouch = FMath::FInterpTo(Crouch, WantCrouch, DeltaSeconds, 6.0f);
	if (UpperJaw != nullptr && LowerJaw != nullptr)
	{
		UpperJaw->SetRelativeRotation(FRotator(42.0f * Open, 0.0f, 0.0f));
		LowerJaw->SetRelativeRotation(FRotator(-30.0f * Open, 0.0f, 0.0f));
		// the jaws swell: the dog of maggots grows big as it bites
		const float Grow = 1.0f + 0.9f * Open;
		UpperJaw->SetRelativeScale3D(FVector(Grow));
		LowerJaw->SetRelativeScale3D(FVector(Grow));
	}
	if (Throat != nullptr)
	{
		Throat->SetVisibility(Open > 0.15f);
		VaelEffects::SetLookGlow(Throat, 3.0f + 4.0f * Open);
	}
	if (HeadRoot != nullptr)
	{
		HeadRoot->SetRelativeScale3D(FVector(1.0f + 0.35f * Open));
		HeadRoot->SetRelativeLocation(FVector(78.0f + 20.0f * Open, 0.0f, 28.0f - 10.0f * Crouch));
	}

	// The body heaves and writhes, lower when it crouches; the shove thrusts it forward
	if (BodyRoot != nullptr)
	{
		const float Heave = 4.0f * FMath::Sin(Now * 2.3f) + 3.0f * FMath::Sin(Gait * 2.0f);
		const float Thrust = Maw == EMaw::Shove ? 35.0f * FMath::Sin(UE_PI * FMath::Clamp(MawTime / ShoveSeconds, 0.0f, 1.0f)) : 0.0f;
		BodyRoot->SetRelativeLocation(FVector(Thrust, 0.0f, Heave - 14.0f * Crouch));
		BodyRoot->SetRelativeRotation(FRotator(-6.0f * Crouch + 2.0f * FMath::Sin(Now * 1.7f), 0.0f, 3.0f * FMath::Sin(Now * 1.3f)));
	}

	// Four legs swing in a trot, the faster it goes the wider
	Gait += DeltaSeconds * FMath::Clamp(Speed / 55.0f, 0.0f, 22.0f);
	const float Stride = FMath::Clamp(Speed / 450.0f, 0.0f, 1.0f) * 32.0f;
	for (int32 Index = 0; Index < Legs.Num(); ++Index)
	{
		if (Legs[Index] != nullptr)
		{
			const float Phase = Gait + ((Index == 0 || Index == 3) ? 0.0f : UE_PI);
			Legs[Index]->SetRelativeRotation(FRotator(Stride * FMath::Sin(Phase), 0.0f, 0.0f));
		}
	}

	// The mass pours: out of the heap it formed from, half over the prey while it holds it, quickly back into its shape after
	const AActor* Holding = Maw == EMaw::Hold ? Prey.Get() : nullptr;
	const float WantFormed = Holding != nullptr ? 0.45f : 1.0f;
	const FVector Ground = GetActorLocation() - FVector(0.0f, 0.0f, HoundHalfHeight * GetActorScale3D().Z - 10.0f);
	FlowSource = Holding != nullptr ? Holding->GetActorLocation() : (Formed >= 0.999f ? Ground : FMath::VInterpTo(FlowSource, Ground, DeltaSeconds, 6.0f));
	if (Formed < 0.999f || WantFormed < 0.999f)
	{
		Formed = FMath::FInterpConstantTo(Formed, WantFormed, DeltaSeconds, Holding != nullptr ? 3.0f : 2.2f);
		for (int32 Index = 0; Index < FlowParts.Num() && Index < FlowFull.Num(); ++Index)
		{
			UVaelMadenHuelle::Flow(FlowParts[Index], FlowFull[Index], FlowSource, Formed, Holding != nullptr ? 35.0f : 45.0f);
		}
	}

	// The mesh: maggots stream between the maw and the prey and wrap around it
	if (Net != nullptr)
	{
		const AActor* Held = Maw == EMaw::Hold ? Prey.Get() : nullptr;
		Net->SetVisibility(Held != nullptr);
		if (Held != nullptr)
		{
			const FVector From = GetMawPoint();
			const FVector To = Held->GetActorLocation();
			const float Grow = FMath::Clamp(MawTime / 0.3f, 0.0f, 1.0f);
			FRandomStream Random(3);
			TArray<FTransform> Strands;
			const int32 Count = Net->GetInstanceCount();
			for (int32 Index = 0; Index < Count; ++Index)
			{
				FVector Place;
				FVector Heading;
				if (Index < Count / 2)
				{
					// bridges from the maw to the body of the prey
					const float T = Random.FRand();
					Place = FMath::Lerp(From, To, T) + Random.GetUnitVector() * 28.0f;
					Heading = (To - From).GetSafeNormal().RotateAngleAxis(Random.FRandRange(-30.0f, 30.0f), FVector::UpVector);
				}
				else
				{
					// wrapped around the prey from the knees to the shoulders
					const FVector Out = FVector(1.0f, 0.0f, 0.0f).RotateAngleAxis(Random.FRandRange(0.0f, 360.0f), FVector::UpVector);
					Place = To + Out * 42.0f + FVector(0.0f, 0.0f, Random.FRandRange(-55.0f, 55.0f));
					Heading = FVector::CrossProduct(Out, FVector::UpVector).RotateAngleAxis(Random.FRandRange(-40.0f, 40.0f), Out);
				}
				Place += FVector(0.0f, 0.0f, 4.0f * FMath::Sin(Now * 9.0f + Index));
				Strands.Add(FTransform(Heading.Rotation(), Place, FVector(1.0f * Grow)));
			}
			Net->BatchUpdateInstancesTransforms(0, Strands, true, true, true);
		}
	}
}

void AVaelMadenhund::Die()
{
	Release(false);
	// It falls apart into heaps that crawl on
	const FVector Foot = GetActorLocation() - FVector(0.0f, 0.0f, HoundHalfHeight);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FVector Out = FVector(1.0f, 0.0f, 0.0f).RotateAngleAxis(120.0f * Index + FMath::FRandRange(-30.0f, 30.0f), FVector::UpVector) * 180.0f;
		UVaelMaden::SpawnSwarm(GetWorld(), Foot + Out * 0.3f, 4, Out);
	}
	for (UActorComponent* Part : GetComponents())
	{
		if (UInstancedStaticMeshComponent* Worms = Cast<UInstancedStaticMeshComponent>(Part))
		{
			Worms->SetVisibility(false);
		}
	}
	for (UStaticMeshComponent* Eye : Eyes)
	{
		if (Eye != nullptr)
		{
			Eye->SetVisibility(false);
		}
	}
	if (Throat != nullptr)
	{
		Throat->SetVisibility(false);
	}
	Super::Die();
	SetLifeSpan(1.0f);
}

#undef LOCTEXT_NAMESPACE
