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
	/** The ground, the hinge of the jaws at the back of the head, and how long the lower jaw is creeping and reaching out
	 *  (cm, before the actor's scale) */
	constexpr float HoundGround = -HoundHalfHeight;
	constexpr float HingeX = -55.0f;
	constexpr float LowerShort = 112.0f;
	constexpr float LowerLong = 215.0f;
	/** Maggots in the upper and the lower jaw: overlapping several deep, so there is no gap and no lump */
	constexpr int32 UpperCount = 1800;
	constexpr int32 LowerCount = 900;
	/** Leaps at its prey, how fast and for how long */
	constexpr float LeapSpeed = 1500.0f;
	constexpr float LeapSeconds = 0.38f;
	constexpr float OpenSeconds = 0.45f;
	constexpr float CollapseSeconds = 1.2f;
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

	// Boris 02.12.2026: only the head, and no lumps: two jaws of single maggots, overlapping several deep so no gap shows.
	// Most of them lie in the outer skins of a jaw, fewer fill it inside.
	FRandomStream Random(GetTypeHash(GetName()));
	for (int32 Index = 0; Index < UpperCount; ++Index)
	{
		const float Through = Index % 3 == 2 ? Random.FRandRange(-0.6f, 0.6f) : (Index % 3 == 0 ? 1.0f : -1.0f) * Random.FRandRange(0.7f, 1.0f);
		UpperSeeds.Add(FVector(FMath::Pow(Random.FRand(), 0.85f), Random.FRandRange(-1.0f, 1.0f), Through));
	}
	for (int32 Index = 0; Index < LowerCount; ++Index)
	{
		LowerSeeds.Add(FVector(Random.FRand(), Random.FRandRange(-1.0f, 1.0f), Index % 3 == 2 ? Random.FRandRange(0.0f, 0.6f) : Random.FRandRange(0.65f, 1.0f)));
	}
	const auto Fill = [this](int32 Count)
	{
		UInstancedStaticMeshComponent* Jaw = UVaelMadenHuelle::MakeWorms(this, BodyRoot, NAME_None, 0, false);
		if (Jaw != nullptr)
		{
			TArray<FTransform> Zero;
			Zero.Init(FTransform(FQuat::Identity, FVector(0.0f, 0.0f, HoundGround), FVector::ZeroVector), Count);
			Jaw->AddInstances(Zero, false);
		}
		return Jaw;
	};
	UpperJaw = Fill(UpperSeeds.Num());
	LowerJaw = Fill(LowerSeeds.Num());

	UMaterialInterface* Core = nullptr;
	UMaterialInterface* Glow = nullptr;
	VaelEffects::LoadLookMaterials(Core, Glow);
	// A red glowing throat deep in the maw, seen only when it opens
	Throat = VaelEffects::AddLookShape(this, Glow, FLinearColor(1.0f, 0.06f, 0.02f), 5.0f);
	Throat->AttachToComponent(BodyRoot, FAttachmentTransformRules::KeepRelativeTransform);
	Throat->SetRelativeLocation(FVector(HingeX + 28.0f, 0.0f, HoundGround + 24.0f));
	Throat->SetRelativeScale3D(FVector(0.3f, 0.4f, 0.22f));
	for (int32 Index = 0; Index < 2; ++Index)
	{
		UStaticMeshComponent* Eye = VaelEffects::AddLookShape(this, Glow, FLinearColor(1.0f, 0.05f, 0.02f), 1.2f);
		Eye->AttachToComponent(BodyRoot, FAttachmentTransformRules::KeepRelativeTransform);
		Eye->SetRelativeScale3D(FVector(0.06f));
		Eye->SetVisibility(true);
		Eyes.Add(Eye);
	}

	// The mesh that binds it to its prey, hidden until then
	Net = UVaelMadenHuelle::MakeWorms(this, GetRootComponent(), NAME_None, 260, true);
	if (Net != nullptr)
	{
		Net->SetVisibility(false);
	}
	Formed = 0.0f;
}

FVector AVaelMadenhund::GetMawPoint() const
{
	// between the jaws, a little behind the tip of the lower jaw
	const float Length = FMath::Lerp(LowerShort, LowerLong, Reach);
	return BodyRoot != nullptr ? BodyRoot->GetComponentTransform().TransformPosition(FVector(HingeX + Length * 0.62f, 0.0f, HoundGround + 40.0f)) : GetActorLocation();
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
			// It stops, the lower jaw slides out and the wave of the upper jaw rises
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
			// The wave breaks in and the maw snaps shut on the prey: the two are bound in a mesh of worms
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
	case EMaw::Collapse:
		if (MawTime >= CollapseSeconds)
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
		// The maggots fall apart off the prey and throw it away, covered in maggots
		HitPlayer(Player, Data->ShoveDamage, EVaelElement::Earth);
		Player->ApplyKnockback((Player->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(), Data->ShoveSpeed);
		UVaelMaden::Infest(this, Player, Data->ShoveMaggots);
	}
	// Snapped shut, on its prey or on nothing, the head falls together into a heap and flows back into shape
	Maw = EMaw::Collapse;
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

namespace
{
	/** A cubic curve through four points in the side plane (X forward, Y up) */
	FVector2D Bezier(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FVector2D& D, float T)
	{
		const float S = 1.0f - T;
		return A * (S * S * S) + B * (3.0f * S * S * T) + C * (3.0f * S * T * T) + D * (T * T * T);
	}

	/** Seen in at the ends of a jaw, so maggots that crawl off one end and on at the other never pop */
	float EndFade(float U)
	{
		return FMath::SmoothStep(0.0f, 0.07f, U) * (1.0f - FMath::SmoothStep(0.93f, 1.0f, U));
	}

	/** A fixed number 0-1 per maggot */
	float Moment(int32 Index, int32 Salt)
	{
		return static_cast<float>(::GetTypeHash(Index * 7919 + Salt) % 1000) / 1000.0f;
	}
}

void AVaelMadenhund::Pose(float DeltaSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const float Speed = (GetActorLocation() - LastLocation).Size2D() / FMath::Max(DeltaSeconds, 0.001f);
	LastLocation = GetActorLocation();
	Formed = FMath::Min(1.0f, Formed + DeltaSeconds * 1.6f);

	// Creeping it is a low closed head. Opening, the upper jaw rises like a wave while the lower jaw slides forward along
	// the ground under the prey; in the leap the wave breaks in and the maw snaps shut; then the maggots fall together
	const float LeapShare = Maw == EMaw::Leap ? MawTime / LeapSeconds : 0.0f;
	const float WantGape = Maw == EMaw::Open ? 1.0f : Maw == EMaw::Leap ? (LeapShare < 0.5f ? 1.0f : 0.0f) : Maw == EMaw::Hold ? 0.16f : 0.0f;
	const float WantReach = Maw == EMaw::Open ? 0.45f : Maw == EMaw::Leap ? 1.0f : Maw == EMaw::Hold ? 0.85f : Maw == EMaw::Collapse ? 0.6f : 0.0f;
	Gape = FMath::FInterpTo(Gape, WantGape, DeltaSeconds, WantGape > Gape ? 6.5f : 22.0f);
	Reach = FMath::FInterpTo(Reach, WantReach, DeltaSeconds, WantReach > Reach ? 11.0f : 3.0f);
	if (Maw == EMaw::Collapse)
	{
		// falls in a third of a second, lies a moment, flows back together
		const float T = MawTime;
		Slump = T < 0.3f ? FMath::InterpEaseIn(0.0f, 1.0f, T / 0.3f, 2.0f) : T < 0.55f ? 1.0f : FMath::Clamp(1.0f - (T - 0.55f) / (CollapseSeconds - 0.55f), 0.0f, 1.0f);
	}
	else
	{
		Slump = FMath::FInterpTo(Slump, 0.0f, DeltaSeconds, 4.0f);
	}
	const float Fallen = FMath::Max(Slump, 1.0f - Formed);
	// the maggots crawl over the jaws: up the wave, back along the tongue, faster when it runs or opens
	Crawl += DeltaSeconds * (0.2f + Speed / 2000.0f + 0.45f * Gape);
	const float Breath = FMath::Sin(Now * 2.3f);

	// The upper jaw, side view: from the hinge at the back a low hood over the tongue; open, a towering wave whose crest
	// curls forward and down over the prey
	const float Length = FMath::Lerp(LowerShort, LowerLong, Reach);
	const float G = FMath::InterpEaseInOut(0.0f, 1.0f, Gape, 2.0f);
	const FVector2D P0(HingeX, HoundGround + 10.0f);
	const FVector2D P1 = FMath::Lerp(FVector2D(HingeX + 20.0f, HoundGround + 82.0f + 4.0f * Breath), FVector2D(HingeX - 18.0f, HoundGround + 170.0f), G);
	// Boris 02.12.2026: the wave keeps no fixed form: its crest surges up and rolls forward and back all the time
	const float Surge = FMath::Sin(Now * 2.6f);
	const float Roll = FMath::Sin(Now * 2.6f + 0.9f);
	const FVector2D P2 = FMath::Lerp(FVector2D(HingeX + Length * 0.72f, HoundGround + 70.0f + 3.0f * Breath), FVector2D(HingeX + 175.0f + 14.0f * Roll, HoundGround + 232.0f + 22.0f * Surge), G);
	const FVector2D P3 = FMath::Lerp(FVector2D(HingeX + Length * 0.98f, HoundGround + 12.0f), FVector2D(HingeX + 178.0f + 22.0f * Roll, HoundGround + 100.0f + 16.0f * Surge), G);
	const auto UpperAt = [&](float U, float Across, float Through, FVector& OutNormal, FVector& OutTangent)
	{
		const FVector2D Here = Bezier(P0, P1, P2, P3, U);
		const FVector2D Next = Bezier(P0, P1, P2, P3, FMath::Min(U + 0.01f, 1.0f)) - Bezier(P0, P1, P2, P3, FMath::Max(U - 0.01f, 0.0f));
		const FVector Tangent = FVector(Next.X, 0.0f, Next.Y).GetSafeNormal();
		const FVector Normal(-Tangent.Z, 0.0f, Tangent.X);
		// the sheet swells and narrows as surges run up through it
		const float Swell = FMath::Sin(UE_TWO_PI * (U * 2.0f - Now * 1.1f));
		const float Width = FMath::Lerp(60.0f, 32.0f, FMath::Pow(U, 1.2f)) * (1.0f + 0.08f * Swell);
		const float Thick = FMath::Lerp(20.0f, 9.0f, U) * (1.0f + 0.25f * Swell);
		// ripples run over it from the hinge to the crest, stronger the higher the wave stands
		const float Ripple = FMath::Sin(UE_TWO_PI * (U * 2.5f - Now * 1.4f) + Across * 1.5f) * (3.0f + 6.0f * G);
		// the sides fold down to the ground (a hood) or, as a wave, forward around the prey (a scoop)
		const float Fold = Across * Across * FMath::Lerp(50.0f, 22.0f, U) * (1.0f - 0.5f * G);
		FVector Place = FVector(Here.X, Across * Width, Here.Y) + Normal * (Through * Thick - Fold + Ripple);
		Place.Z = FMath::Max(Place.Z, HoundGround + 2.0f);
		OutNormal = Normal;
		OutTangent = Tangent;
		return Place;
	};

	// Fallen, every maggot drops to the ground where it is and spreads a little, the high ones a moment later
	const auto Fall = [&](FTransform& Maggot, int32 Index, int32 Salt)
	{
		if (Fallen <= 0.001f)
		{
			return;
		}
		const float Mine = Moment(Index, Salt);
		const FVector Place = Maggot.GetLocation();
		const float Height = FMath::Clamp((Place.Z - HoundGround) / 200.0f, 0.0f, 1.0f);
		const float P = FMath::Clamp(Fallen * 1.5f - (Mine * 0.3f + Height * 0.2f), 0.0f, 1.0f);
		const FVector Heap(Place.X * 1.1f + 10.0f, Place.Y * 1.3f, HoundGround + 2.0f + Mine * 18.0f * (1.0f - FMath::Abs(Place.Y) / 90.0f));
		Maggot.SetLocation(FMath::Lerp(Place, Heap, FMath::InterpEaseIn(0.0f, 1.0f, P, 2.0f)));
		if (P > 0.5f)
		{
			Maggot.SetRotation(FRotator(0.0f, Mine * 360.0f, 90.0f * Moment(Index, Salt + 1)).Quaternion());
		}
	};

	if (UpperJaw != nullptr)
	{
		TArray<FTransform> Maggots;
		Maggots.Reserve(UpperSeeds.Num());
		for (int32 Index = 0; Index < UpperSeeds.Num(); ++Index)
		{
			const FVector& Seed = UpperSeeds[Index];
			// all of it streams up through the wave and over the crest, the skin fastest: the flow makes the form
			const bool bSkin = Seed.Z > 0.6f;
			const float U = FMath::Frac(Seed.X + Crawl * (bSkin ? 1.0f : Seed.Z < -0.6f ? 0.75f : 0.55f));
			FVector Normal;
			FVector Tangent;
			FVector Place = UpperAt(U, Seed.Y, Seed.Z, Normal, Tangent);
			const float Mine = Moment(Index, 3);
			FVector Heading = Tangent.RotateAngleAxis((Mine - 0.5f) * 80.0f, Normal);
			FVector Up = Normal;
			// the front edge: maggots stand from it into the maw like teeth
			if (U > 0.9f && Seed.Z < 0.0f && G > 0.05f)
			{
				Heading = (-Normal * 1.5f + Tangent * 0.4f).GetSafeNormal();
				Up = Tangent;
				Place -= Normal * 6.0f * G;
			}
			const float Size = FMath::Lerp(1.0f, 1.35f, Moment(Index, 5)) * EndFade(U) * FMath::Max(Formed, 0.3f);
			FTransform Maggot(FRotationMatrix::MakeFromXZ(Heading, Up).Rotator(), Place, FVector(Size, Size * 1.15f, Size * 1.15f));
			Fall(Maggot, Index, 17);
			if (Maggot.ContainsNaN())
			{
				// never hand the renderer a broken maggot
				Maggot = FTransform(FQuat::Identity, FVector(0.0f, 0.0f, HoundGround), FVector::ZeroVector);
			}
			Maggots.Add(Maggot);
		}
		UpperJaw->BatchUpdateInstancesTransforms(0, Maggots, false, true, true);
	}

	if (LowerJaw != nullptr)
	{
		TArray<FTransform> Maggots;
		Maggots.Reserve(LowerSeeds.Num());
		for (int32 Index = 0; Index < LowerSeeds.Num(); ++Index)
		{
			const FVector& Seed = LowerSeeds[Index];
			// the top of the tongue crawls back to the hinge, so the jaw seems to glide on the ground
			const bool bSkin = Seed.Z > 0.65f;
			// Frac, not Fractional: it runs backwards, and Fractional keeps the sign
			const float U = FMath::Frac(Seed.X - Crawl * (bSkin ? 0.8f : 0.5f));
			const float Width = FMath::Lerp(58.0f, 26.0f, FMath::Pow(U, 1.3f));
			const float Thick = FMath::Lerp(24.0f, 7.0f, U) * (1.0f - 0.5f * Seed.Y * Seed.Y);
			// it heaves as it slides: low swells run back along the tongue
			const float Heave = 1.0f + 0.3f * FMath::Sin(UE_TWO_PI * (U * 3.0f + Now * 1.2f) + Seed.Y * 2.0f);
			FVector Place(HingeX + U * Length, Seed.Y * Width, HoundGround + 2.0f + Seed.Z * Thick * Heave);
			const float Mine = Moment(Index, 7);
			FVector Heading = FVector(-1.0f, (Mine - 0.5f) * 1.4f, 0.0f).GetSafeNormal();
			FVector Up = FVector::UpVector;
			// the front edge stands up like teeth when the maw is open
			if (U > 0.86f && bSkin && FMath::Abs(Seed.Y) < 0.9f && Gape > 0.05f)
			{
				Heading = FVector(0.35f, 0.0f, 1.0f).GetSafeNormal();
				Up = FVector(-1.0f, 0.0f, 0.0f);
				Place.Z += 10.0f * Gape * (U - 0.86f) / 0.14f;
			}
			const float Size = FMath::Lerp(0.95f, 1.3f, Moment(Index, 9)) * EndFade(U) * FMath::Max(Formed, 0.3f);
			FTransform Maggot(FRotationMatrix::MakeFromXZ(Heading, Up).Rotator(), Place, FVector(Size, Size * 1.15f, Size * 1.15f));
			Fall(Maggot, Index, 29);
			if (Maggot.ContainsNaN())
			{
				// never hand the renderer a broken maggot
				Maggot = FTransform(FQuat::Identity, FVector(0.0f, 0.0f, HoundGround), FVector::ZeroVector);
			}
			Maggots.Add(Maggot);
		}
		LowerJaw->BatchUpdateInstancesTransforms(0, Maggots, false, true, true);
	}

	// Eyes on the hood behind the crest, the throat deep in the maw
	for (int32 Index = 0; Index < Eyes.Num(); ++Index)
	{
		if (Eyes[Index] != nullptr)
		{
			FVector Normal;
			FVector Tangent;
			const FVector Place = UpperAt(0.3f, Index == 0 ? -0.3f : 0.3f, 1.0f, Normal, Tangent) + Normal * 4.0f;
			Eyes[Index]->SetRelativeLocation(Place);
			Eyes[Index]->SetVisibility(Fallen < 0.3f);
			VaelEffects::SetLookGlow(Eyes[Index], 0.9f + 0.3f * FMath::Sin(Now * 2.3f + Index));
		}
	}
	if (Throat != nullptr)
	{
		Throat->SetVisibility(Gape > 0.15f && Fallen < 0.3f);
		VaelEffects::SetLookGlow(Throat, 2.0f + 3.0f * Gape);
	}

	// The head heaves as it creeps
	if (BodyRoot != nullptr)
	{
		BodyRoot->SetRelativeLocation(FVector(0.0f, 0.0f, 2.0f * Breath * (1.0f - Fallen)));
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
