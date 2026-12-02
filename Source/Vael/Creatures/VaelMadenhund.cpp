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
	/** The flood it creeps as: centre on the ground and its half axes (cm, before the actor's scale) */
	const FVector MoundCentre(-10.0f, 0.0f, -HoundHalfHeight);
	const FVector MoundRadii(88.0f, 56.0f, 46.0f);
	/** Where the head sits: sunk into the front of the flood, risen high like a wave, broken forward over its prey */
	const FVector HeadLow(58.0f, 0.0f, -26.0f);
	const FVector HeadHigh(30.0f, 0.0f, 130.0f);
	const FVector HeadBroken(125.0f, 0.0f, 40.0f);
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
	// The placeholder sphere of a creature without a model stays hidden: the whole beast is maggots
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

	// Boris 02.12.2026: of the dog only the head is wanted. It creeps as a low flood of maggots that rolls forward over its
	// own top; to bite, the head rises out of it like a wave, breaks in over the prey and snaps shut
	FRandomStream Random(GetTypeHash(GetName()));
	Mound = UVaelMadenHuelle::MakeWorms(this, BodyRoot, NAME_None, 0, false);
	for (int32 Index = 0; Index < 760; ++Index)
	{
		// roll place, across (-1..1), layer (1 outside, 0.78 inside)
		MoundSeeds.Add(FVector(Random.FRand(), Random.FRandRange(-0.97f, 0.97f), Index < 520 ? Random.FRandRange(0.96f, 1.04f) : Random.FRandRange(0.72f, 0.84f)));
	}
	if (Mound != nullptr)
	{
		for (int32 Index = 0; Index < MoundSeeds.Num(); ++Index)
		{
			Mound->AddInstance(FTransform(FQuat::Identity, MoundCentre, FVector::ZeroVector), false);
		}
	}
	MoundCore = UVaelMadenHuelle::MakeCore(this, BodyRoot, false);

	Neck = UVaelMadenHuelle::MakeWorms(this, BodyRoot, NAME_None, 0, false);
	for (int32 Index = 0; Index < 260; ++Index)
	{
		// along the column, around it, how far out
		NeckSeeds.Add(FVector(Random.FRand(), Random.FRandRange(0.0f, 360.0f), Random.FRandRange(0.8f, 1.02f)));
	}
	if (Neck != nullptr)
	{
		for (int32 Index = 0; Index < NeckSeeds.Num(); ++Index)
		{
			Neck->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), false);
		}
	}
	for (int32 Index = 0; Index < 8; ++Index)
	{
		NeckCores.Add(UVaelMadenHuelle::MakeCore(this, BodyRoot, false));
	}

	HeadRoot = NewObject<USceneComponent>(this, TEXT("Kopf"));
	HeadRoot->SetupAttachment(BodyRoot);
	HeadRoot->SetRelativeLocation(HeadLow);
	HeadRoot->RegisterComponent();
	Head = UVaelMadenHuelle::MakeWorms(this, HeadRoot, NAME_None, 0, false);
	FillEllipsoid(Head, FVector(-5.0f, 0.0f, 0.0f), FVector(30.0f, 28.0f, 26.0f), 220, 0.3f, 0.8f);
	FillEllipsoid(Head, FVector(-5.0f, 0.0f, 0.0f), FVector(21.0f, 19.0f, 18.0f), 90, 0.0f, 0.75f);
	if (UStaticMeshComponent* Skull = UVaelMadenHuelle::MakeCore(this, HeadRoot, false))
	{
		Skull->SetRelativeLocation(FVector(-5.0f, 0.0f, 0.0f));
		Skull->SetRelativeScale3D(FVector(0.5f, 0.47f, 0.43f));
		Cores.Add(Skull);
	}

	// The jaws: two cones of maggots hinged at the back of the head that open wide, each filled by a flat core
	const auto MakeJaw = [this](float Side)
	{
		UInstancedStaticMeshComponent* Jaw = UVaelMadenHuelle::MakeWorms(this, HeadRoot, NAME_None, 0, false);
		if (Jaw == nullptr)
		{
			return Jaw;
		}
		Jaw->SetRelativeLocation(FVector(5.0f, 0.0f, 0.0f));
		FRandomStream JawRandom(Side > 0.0f ? 11 : 12);
		TArray<FTransform> Strands;
		for (int32 Index = 0; Index < 190; ++Index)
		{
			const float Along = JawRandom.FRandRange(0.0f, 1.0f);
			const float Angle = JawRandom.FRandRange(-80.0f, 80.0f);
			const float Width = FMath::Lerp(26.0f, 10.0f, Along);
			const FVector Place(Along * 62.0f, Width * FMath::Sin(FMath::DegreesToRadians(Angle)), Side * Width * FMath::Cos(FMath::DegreesToRadians(Angle)) * 0.7f + Side * 4.0f);
			// along the jaw, the front edge curls in like teeth
			FVector Heading = FVector(1.0f, 0.0f, Along > 0.8f ? -Side * 1.2f : 0.0f).GetSafeNormal().RotateAngleAxis(JawRandom.FRandRange(-25.0f, 25.0f), FVector::UpVector);
			Strands.Add(FTransform(Heading.Rotation(), Place, FVector(JawRandom.FRandRange(0.65f, 0.95f))));
		}
		Jaw->AddInstances(Strands, false);
		if (UStaticMeshComponent* Core = UVaelMadenHuelle::MakeCore(this, Jaw, false))
		{
			Core->SetRelativeLocation(FVector(28.0f, 0.0f, Side * 10.0f));
			Core->SetRelativeScale3D(FVector(0.62f, 0.36f, 0.16f));
			Cores.Add(Core);
		}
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
		UStaticMeshComponent* Eye = VaelEffects::AddLookShape(this, Glow, FLinearColor(1.0f, 0.05f, 0.02f), 1.2f);
		Eye->AttachToComponent(HeadRoot, FAttachmentTransformRules::KeepRelativeTransform);
		Eye->SetRelativeLocation(FVector(22.0f, Sign * 15.0f, 16.0f));
		Eye->SetRelativeScale3D(FVector(0.05f));
		Eye->SetVisibility(true);
		Eyes.Add(Eye);
	}

	// The mesh that binds it to its prey, hidden until then
	Net = UVaelMadenHuelle::MakeWorms(this, GetRootComponent(), NAME_None, 220, true);
	if (Net != nullptr)
	{
		Net->SetVisibility(false);
	}
	Formed = 0.0f;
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
	Formed = FMath::Min(1.0f, Formed + DeltaSeconds * 2.2f);

	// The wave: it rises out of the flood while the maw tears open, breaks forward over the prey in the leap, stays bent
	// over it while it holds it and sinks back into the flood after the shove
	const float WantRise = Maw == EMaw::Open || Maw == EMaw::Leap ? 1.0f : Maw == EMaw::Hold ? 0.75f : 0.0f;
	const float WantBreak = Maw == EMaw::Leap ? 1.0f : Maw == EMaw::Hold ? 0.85f : 0.0f;
	Rise = FMath::FInterpTo(Rise, WantRise, DeltaSeconds, WantRise > Rise ? 7.0f : 4.5f);
	Break = FMath::FInterpTo(Break, WantBreak, DeltaSeconds, 9.0f);
	const float WantOpen = Maw == EMaw::Open || Maw == EMaw::Leap ? 1.0f : Maw == EMaw::Hold ? 0.12f : 0.05f;
	Open = FMath::FInterpTo(Open, WantOpen, DeltaSeconds, Maw == EMaw::Hold ? 16.0f : 7.0f);
	const float WantCrouch = Maw == EMaw::Shove ? 1.0f : 0.0f;
	Crouch = FMath::FInterpTo(Crouch, WantCrouch, DeltaSeconds, 6.0f);

	// The head
	const float HeadScale = FMath::Lerp(FMath::Lerp(0.9f, 1.75f, Rise), 1.75f, Break) * Formed;
	const FVector HeadAt = FMath::Lerp(FMath::Lerp(HeadLow, HeadHigh, Rise), HeadBroken, Break)
		+ FVector(35.0f * Crouch, 0.0f, 3.0f * FMath::Sin(Now * 2.3f));
	const float HeadPitch = FMath::Lerp(FMath::Lerp(0.0f, 24.0f, Rise), -52.0f, Break) + 3.0f * FMath::Sin(Now * 1.7f);
	if (HeadRoot != nullptr)
	{
		HeadRoot->SetRelativeLocationAndRotation(HeadAt, FRotator(HeadPitch, 0.0f, 4.0f * FMath::Sin(Now * 1.3f)));
		HeadRoot->SetRelativeScale3D(FVector(FMath::Max(HeadScale, 0.01f)));
	}
	if (UpperJaw != nullptr && LowerJaw != nullptr)
	{
		UpperJaw->SetRelativeRotation(FRotator(55.0f * Open, 0.0f, 0.0f));
		LowerJaw->SetRelativeRotation(FRotator(-35.0f * Open, 0.0f, 0.0f));
		const float Grow = 1.0f + 0.5f * Open;
		UpperJaw->SetRelativeScale3D(FVector(Grow));
		LowerJaw->SetRelativeScale3D(FVector(Grow));
	}
	if (Throat != nullptr)
	{
		Throat->SetVisibility(Open > 0.15f);
		VaelEffects::SetLookGlow(Throat, 2.0f + 3.0f * Open);
	}

	// The flood: low and wide while it creeps, smaller when its mass has gone up into the wave; its maggots roll forward
	// over its top and tumble down its front, faster the faster it goes
	Roll += DeltaSeconds * (0.35f + Speed / 700.0f + 0.6f * Rise);
	const float Size = FMath::Lerp(1.0f, 0.72f, Rise) * FMath::Max(Formed, 0.05f);
	const FVector Radii = MoundRadii * Size;
	if (Mound != nullptr)
	{
		TArray<FTransform> Maggots;
		Maggots.Reserve(MoundSeeds.Num());
		for (const FVector& Seed : MoundSeeds)
		{
			const float Alpha = UE_PI * FMath::Fractional(Seed.X - Roll);
			const float Across = FMath::Sqrt(FMath::Max(1.0f - Seed.Y * Seed.Y, 0.0f));
			// a crest near the front, like a wave about to break
			const float Crest = 1.0f + 0.4f * FMath::Exp(-FMath::Square((Alpha - 0.55f) / 0.35f));
			const FVector Place = MoundCentre + FVector(Radii.X * FMath::Cos(Alpha) * Across, Radii.Y * Seed.Y, Radii.Z * FMath::Sin(Alpha) * Across * Crest) * Seed.Z;
			// moving toward smaller Alpha: forward over the top
			const FVector Heading = FVector(Radii.X * FMath::Sin(Alpha), 0.0f, -Radii.Z * FMath::Cos(Alpha) * Crest);
			const FVector Normal = FVector(FMath::Cos(Alpha) * Across / Radii.X, Seed.Y / Radii.Y, FMath::Sin(Alpha) * Across / Radii.Z).GetSafeNormal();
			Maggots.Add(FTransform(FRotationMatrix::MakeFromXZ(Heading.GetSafeNormal(), Normal).Rotator(), Place, FVector(0.85f * FMath::Max(Formed, 0.05f))));
		}
		Mound->BatchUpdateInstancesTransforms(0, Maggots, false, true, true);
	}
	if (MoundCore != nullptr)
	{
		MoundCore->SetRelativeLocation(MoundCentre);
		MoundCore->SetRelativeScale3D(FVector(Radii.X, Radii.Y, Radii.Z * 1.15f) * (2.0f * 0.9f / 100.0f));
	}

	// The column: maggots streaming up out of the flood into the risen head
	const float Column = FMath::Clamp(Rise * 1.6f - 0.15f, 0.0f, 1.0f);
	Stream += DeltaSeconds * (0.9f + 0.8f * Rise);
	const FVector ColumnFrom = MoundCentre + FVector(0.0f, 0.0f, Radii.Z * 0.85f);
	const FVector HeadForward = FRotator(HeadPitch, 0.0f, 0.0f).Vector();
	const FVector ColumnTo = HeadAt - HeadForward * 22.0f * HeadScale;
	const FVector Bend = FVector(FMath::Min(ColumnFrom.X, ColumnTo.X) - 25.0f, 0.0f, (ColumnFrom.Z + ColumnTo.Z) * 0.5f + 30.0f);
	const auto Curve = [&](float U) { return FMath::Lerp(FMath::Lerp(ColumnFrom, Bend, U), FMath::Lerp(Bend, ColumnTo, U), U); };
	const auto Thick = [&](float U) { return FMath::Lerp(46.0f * Size, 24.0f * HeadScale, U); };
	if (Neck != nullptr)
	{
		Neck->SetVisibility(Column > 0.01f);
		if (Column > 0.01f)
		{
			TArray<FTransform> Maggots;
			Maggots.Reserve(NeckSeeds.Num());
			for (const FVector& Seed : NeckSeeds)
			{
				const float U = FMath::Fractional(Seed.X + Stream);
				const FVector Here = Curve(U);
				const FVector Tangent = (Curve(FMath::Min(U + 0.02f, 1.0f)) - Curve(FMath::Max(U - 0.02f, 0.0f))).GetSafeNormal();
				const FVector Side = FVector::RightVector;
				const FVector Other = FVector::CrossProduct(Tangent, Side).GetSafeNormal();
				const float Angle = FMath::DegreesToRadians(Seed.Y);
				const FVector Out = Side * FMath::Cos(Angle) + Other * FMath::Sin(Angle);
				Maggots.Add(FTransform(FRotationMatrix::MakeFromXZ(Tangent, Out).Rotator(), Here + Out * Thick(U) * Seed.Z, FVector(0.85f * Column)));
			}
			Neck->BatchUpdateInstancesTransforms(0, Maggots, false, true, true);
		}
	}
	for (int32 Index = 0; Index < NeckCores.Num(); ++Index)
	{
		if (UStaticMeshComponent* Core = NeckCores[Index])
		{
			const float U = (Index + 0.5f) / NeckCores.Num();
			Core->SetVisibility(Column > 0.05f);
			Core->SetRelativeLocation(Curve(U));
			Core->SetRelativeScale3D(FVector(Thick(U) * 2.0f * 0.82f / 100.0f * Column));
		}
	}

	// The body heaves; the shove thrusts it forward
	if (BodyRoot != nullptr)
	{
		const float Heave = 3.0f * FMath::Sin(Now * 2.3f);
		const float Thrust = Maw == EMaw::Shove ? 35.0f * FMath::Sin(UE_PI * FMath::Clamp(MawTime / ShoveSeconds, 0.0f, 1.0f)) : 0.0f;
		BodyRoot->SetRelativeLocation(FVector(Thrust, 0.0f, Heave));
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
		if (UStaticMeshComponent* Shape = Cast<UStaticMeshComponent>(Part))
		{
			Shape->SetVisibility(false);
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
