// Copyright Epic Games, Inc. All Rights Reserved.

#include "Magic/VaelDebrisBurst.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Magic/VaelMagicSettings.h"
#include "Magic/VaelSpellEffects.h"
#include "NiagaraSystem.h"
#include "VaelAssets.h"
#include "World/VaelGround.h"

namespace
{
	/** Diameter of the engine sphere and largest side of the rock mesh in cm */
	constexpr float DebrisSphereSize = 100.0f;
	constexpr float DebrisRockMeshSize = 230.0f;

	/** Latest start of a piece after the burst, so they don't all leave in the same frame */
	constexpr float DebrisLatestStart = 0.05f;
}

AVaelDebrisBurst::AVaelDebrisBurst()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	PrimaryActorTick.bCanEverTick = true;
}

AVaelDebrisBurst* AVaelDebrisBurst::Spawn(const UObject* WorldContext, const FVector& Location, const FVaelDebris& Debris)
{
	UWorld* World = WorldContext != nullptr ? WorldContext->GetWorld() : nullptr;
	if (World == nullptr || Debris.Count <= 0)
	{
		return nullptr;
	}

	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// Dust of a pack: bursts of five pieces and more throw up a cloud, soft puffs become the pack's puff instead of glowing spheres
	const UVaelMagicSettings* MagicSettings = UVaelMagicSettings::Get();
	const FLinearColor DustColor = Debris.Glow > 0.0f ? Debris.Color * 0.5f : Debris.Color;
	if (Debris.bDust && Debris.bSoft)
	{
		if (VaelEffects::SpawnAt(World, VaelAssets::LoadOptional(MagicSettings->DustPuffEffect), Location, FRotator::ZeroRotator, DustColor, FMath::Max(Debris.Spread, Debris.MaxSize)) != nullptr)
		{
			return nullptr;
		}
	}
	else if (Debris.bDust && Debris.Count >= 5)
	{
		VaelEffects::SpawnAt(World, VaelAssets::LoadOptional(MagicSettings->DustBurstEffect), Location, FRotator::ZeroRotator, DustColor, FMath::Max(Debris.Spread, 30.0f));
	}

	AVaelDebrisBurst* Burst = World->SpawnActor<AVaelDebrisBurst>(AVaelDebrisBurst::StaticClass(), FTransform(Location), Parameters);
	if (Burst != nullptr)
	{
		Burst->Build(Debris);
	}

	return Burst;
}

void AVaelDebrisBurst::Build(const FVaelDebris& InDebris)
{
	Debris = InDebris;

	UMaterialInterface* CoreMaterial = nullptr;
	UMaterialInterface* GlowMaterial = nullptr;
	VaelEffects::LoadLookMaterials(CoreMaterial, GlowMaterial);

	UStaticMesh* RockMesh = Debris.RockShare > 0.0f || Debris.bStones ? VaelAssets::LoadOptional(UVaelMagicSettings::Get()->ElementOrbRockMesh) : nullptr;

	const FVector Center = GetActorLocation();

	FHitResult GroundHit;
	if (Debris.bLandOnGround && VaelGround::TraceGround(GetWorld(), Center + FVector(0.0f, 0.0f, 50.0f), Center - FVector(0.0f, 0.0f, 600.0f), GroundHit))
	{
		GroundZ = GroundHit.Location.Z;
	}

	for (int32 PieceIndex = 0; PieceIndex < Debris.Count; ++PieceIndex)
	{
		// Rocks are spread evenly among the other pieces
		const bool bStone = Debris.bStones && FMath::FRand() < 0.65f;
		const bool bRock = bStone || (Debris.RockShare > 0.0f && FMath::Fmod(PieceIndex * Debris.RockShare, 1.0f) + Debris.RockShare >= 1.0f);
		const float Size = FMath::FRandRange(Debris.MinSize, Debris.MaxSize) * (bRock && !bStone ? 3.0f : (bStone ? 1.6f : 1.0f));

		UStaticMeshComponent* Piece = VaelEffects::AddLookShape(this, Debris.bSoft ? GlowMaterial : CoreMaterial, Debris.Color, Debris.Glow, Debris.bSoft ? 0.3f : 0.0f);
		Piece->SetUsingAbsoluteLocation(true);
		Piece->SetUsingAbsoluteRotation(true);
		Piece->SetUsingAbsoluteScale(true);

		// A rock keeps the material of its pack; without the pack it stays a dark sphere
		if (bRock && RockMesh != nullptr)
		{
			Piece->SetStaticMesh(RockMesh);
			Piece->EmptyOverrideMaterials();
		}

		// A real piece (a crystal of an ore) keeps its own material and is sized by its whole length
		UStaticMesh* RealMesh = Debris.Meshes.IsEmpty() ? nullptr : Debris.Meshes[FMath::RandRange(0, Debris.Meshes.Num() - 1)];
		if (RealMesh != nullptr)
		{
			Piece->SetStaticMesh(RealMesh);
			Piece->EmptyOverrideMaterials();
			Piece->SetCastShadow(true);
		}

		const float Angle = FMath::FRandRange(0.0f, UE_TWO_PI);
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
		const float Share = FMath::FRandRange(0.5f, 1.0f);

		Pieces.Add(Piece);
		Origins.Add(Center + Out * Debris.Spread * FMath::Sqrt(FMath::FRand()));
		Velocities.Add(Out * Debris.Speed * Share + FVector(0.0f, 0.0f, Debris.Lift * FMath::FRandRange(0.5f, 1.0f)));
		Tumbles.Add(FRotator(FMath::FRandRange(-720.0f, 720.0f), FMath::FRandRange(-540.0f, 540.0f), 0.0f));
		Sizes.Add(RealMesh != nullptr ? Size / FMath::Max(1.0f, 2.0f * RealMesh->GetBounds().SphereRadius)
			: Size / (bRock && RockMesh != nullptr ? DebrisRockMeshSize : DebrisSphereSize));
		// Clods and mud are uneven lumps, never round balls
		const bool bUneven = Debris.bStones || Debris.bMud;
		Squashes.Add(bUneven ? FVector(FMath::FRandRange(0.7f, 1.3f), FMath::FRandRange(0.55f, 1.1f), FMath::FRandRange(0.4f, 0.85f)) : FVector::OneVector);
		Delays.Add(FMath::FRandRange(0.0f, DebrisLatestStart));
	}

	Tick(0.0f);
}

void AVaelDebrisBurst::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Elapsed += DeltaSeconds;

	if (Elapsed >= Debris.Lifetime + DebrisLatestStart)
	{
		Destroy();
		return;
	}

	for (int32 PieceIndex = 0; PieceIndex < Pieces.Num(); ++PieceIndex)
	{
		UStaticMeshComponent* Piece = Pieces[PieceIndex];
		const float Age = Elapsed - Delays[PieceIndex];

		Piece->SetVisibility(Age > 0.0f && Age < Debris.Lifetime);
		if (Age <= 0.0f || Age >= Debris.Lifetime)
		{
			continue;
		}

		// Flung off, slowed by the air, pulled down until they lie on the ground
		const float Carried = Debris.Drag > 0.0f ? (1.0f - FMath::Exp(-Debris.Drag * Age)) / Debris.Drag : Age;
		FVector Location = Origins[PieceIndex] + Velocities[PieceIndex] * Carried - FVector(0.0f, 0.0f, 0.5f * Debris.Gravity * Age * Age);

		const float Life = Age / Debris.Lifetime;
		const bool bLanded = Location.Z <= GroundZ;
		Location.Z = FMath::Max(Location.Z, GroundZ);

		// Soft and glowing pieces fade and puffs swell, solid ones keep their size until they are nearly gone
		if (Debris.bSoft || Debris.Glow > 0.0f)
		{
			VaelEffects::SetLookGlow(Piece, Debris.Glow * (1.0f - Life));
		}

		// place, turn and size in one move: three separate sets cost three transform updates per piece (Boris 2026-12-03, stutter)
		const float Scale = Debris.bSoft ? 0.5f + Life : FMath::Min(1.0f, (1.0f - Life) * 4.0f);
		const FQuat Turn = bLanded ? Piece->GetComponentQuat() : (Tumbles[PieceIndex] * Age).Quaternion();
		FVector Shape = Squashes.IsValidIndex(PieceIndex) ? Squashes[PieceIndex] : FVector::OneVector;
		FQuat Lie = Turn;
		// Mud splats flat where it lands
		if (Debris.bMud && bLanded)
		{
			Lie = FQuat(FVector::UpVector, Tumbles[PieceIndex].Yaw * 0.01f);
			Shape = FVector(Shape.X * 1.7f, Shape.Y * 1.7f, 0.25f);
		}
		Piece->SetWorldTransform(FTransform(Lie, Location, Shape * Sizes[PieceIndex] * Scale));
	}
}
