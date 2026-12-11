// Copyright Epic Games, Inc. All Rights Reserved.

#include "Combat/VaelGroundStrike.h"
#include "UObject/ConstructorHelpers.h"
#include "Combat/VaelCharacterBase.h"
#include "Combat/VaelHitFeedbackSubsystem.h"
#include "Components/PointLightComponent.h"
#include "Player/VaelCharacter.h"
#include "World/VaelFireComponent.h"
#include "Magic/VaelDebrisBurst.h"
#include "Magic/VaelIceShards.h"
#include "Magic/VaelGroundArea.h"
#include "Magic/VaelSnowDrift.h"
#include "Magic/VaelLightningBolt.h"
#include "Magic/VaelMagicSettings.h"
#include "Magic/VaelSpellEffects.h"
#include "Magic/VaelWaterGeyser.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "VaelAssets.h"

namespace
{
	/** Lightning comes down from this high above the ground, in cm */
	constexpr float StrikeLightningHeight = 900.0f;

	/** Small arcs that run together on the ground where lightning of a mage will fall */
	constexpr int32 StrikeChargeArcs = 3;

	/** Where a meteor comes from, against where it lands, and the black bolts every pulse of a wound throws out */
	const FVector StrikeMeteorPath(-500.0f, 350.0f, 1500.0f);
	constexpr int32 StrikeWoundArcs = 5;

	/** Later pulses of a wound fall on the same spot and need no circle of their own */
	constexpr float StrikeFirstPulse = 1.0f;

	/** Size of the engine basic shapes used as placeholders */
	constexpr float StrikeShapeSize = 100.0f;

	/** Height of the warning disc in cm */
	constexpr float WarningDiscHeight = 2.0f;

	/** Seconds the spike needs to shoot out of the ground, and the share of its time it spends sinking back at the end */
	constexpr float SpikeRiseTime = 0.07f;
	constexpr float SpikeSinkShare = 0.45f;

	/** Spikes in a cluster of bone or rock, glow of the ground at their foot and its light in candela */
	constexpr int32 ClusterSpikeCount = 4;
	constexpr float ClusterBoneGlow = 0.7f;      // the bones are the show, the ground only shimmers under them
	constexpr float ClusterMagmaGlow = 4.0f;
	constexpr float ClusterLightIntensity = 15.0f;

	/** The wave of the Knochendornen (Boris 16.11.: "eine flüssigere Welle aus mehr und spitzen Knochen"): broken, pointed bones per
	 *  strike, each shooting out of the ground a little after the one behind it; seconds a bone needs to come out, how long
	 *  they stand, and how far the bones of one strike spread so they reach into the next one */
	constexpr int32 WaveBoneCount = 9;
	constexpr float WaveBoneRise = 0.13f;
	constexpr float WaveBoneStagger = 0.07f;
	constexpr float WaveDuration = 0.85f;
	constexpr float WaveSpread = 1.15f;
}

AVaelGroundStrike::AVaelGroundStrike()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	WarningDisc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WarningDisc"));
	WarningDisc->SetupAttachment(RootComponent);
	WarningDisc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WarningDisc->SetCastShadow(false);

	WarningFill = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WarningFill"));
	WarningFill->SetupAttachment(RootComponent);
	WarningFill->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WarningFill->SetCastShadow(false);

	Spike = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Spike"));
	Spike->SetupAttachment(RootComponent);
	Spike->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Spike->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> DiscMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (DiscMesh.Succeeded())
	{
		WarningDisc->SetStaticMesh(DiscMesh.Object);
		WarningFill->SetStaticMesh(DiscMesh.Object);
	}

	// a jagged rock spike and a crystal (Tools/Kreaturenfabrik/blender/vael_effekt_dorne.py), the engine cone only if they are missing
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RockSpikeMesh(TEXT("/Game/Vael/Effekte/Dorne/SM_Vael_Felsdorn.SM_Vael_Felsdorn"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CrystalSpikeMesh(TEXT("/Game/Vael/Effekte/Dorne/SM_Vael_Kristalldorn.SM_Vael_Kristalldorn"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SpikeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	if (RockSpikeMesh.Succeeded())
	{
		Spike->SetStaticMesh(RockSpikeMesh.Object);
	}
	else if (SpikeMesh.Succeeded())
	{
		Spike->SetStaticMesh(SpikeMesh.Object);
	}
	CrystalMesh = CrystalSpikeMesh.Succeeded() ? CrystalSpikeMesh.Object : Spike->GetStaticMesh();

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (ShapeMaterial.Succeeded())
	{
		WarningDisc->SetMaterial(0, ShapeMaterial.Object);
		WarningFill->SetMaterial(0, ShapeMaterial.Object);
		Spike->SetMaterial(0, ShapeMaterial.Object);
	}

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

AVaelGroundStrike* AVaelGroundStrike::SpawnStrike(AActor* Attacker, const FVector& GroundLocation, const FVaelSpellHit& InHit, float InRadius, float InDelay, const FLinearColor& Color)
{
	UWorld* World = Attacker != nullptr ? Attacker->GetWorld() : nullptr;
	if (World == nullptr)
	{
		return nullptr;
	}

	const FTransform SpawnTransform(GroundLocation);

	AVaelGroundStrike* GroundStrike = World->SpawnActorDeferred<AVaelGroundStrike>(AVaelGroundStrike::StaticClass(), SpawnTransform, Attacker, Cast<APawn>(Attacker), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (GroundStrike == nullptr)
	{
		return nullptr;
	}

	GroundStrike->Hit = InHit;
	GroundStrike->StrikeColor = Color;
	GroundStrike->Radius = InRadius;
	GroundStrike->Delay = InDelay;

	// The warning is a dark version of the color, the spike the color itself
	const float Diameter = InRadius * 2.0f / StrikeShapeSize;
	GroundStrike->WarningDisc->SetRelativeLocation(FVector(0.0f, 0.0f, WarningDiscHeight * 0.5f));
	GroundStrike->WarningDisc->SetRelativeScale3D(FVector(Diameter, Diameter, WarningDiscHeight / StrikeShapeSize));
	GroundStrike->Spike->SetRelativeLocation(FVector(0.0f, 0.0f, GroundStrike->SpikeHeight * 0.5f));
	GroundStrike->Spike->SetRelativeScale3D(FVector(Diameter * 0.5f, Diameter * 0.5f, GroundStrike->SpikeHeight / StrikeShapeSize));

	if (UMaterialInstanceDynamic* WarningMaterial = GroundStrike->WarningDisc->CreateAndSetMaterialInstanceDynamic(0))
	{
		WarningMaterial->SetVectorParameterValue(TEXT("Color"), Color * 0.2f);
	}

	// The fill starts as a point and lies just above the warning
	GroundStrike->WarningScale = FVector(Diameter, Diameter, WarningDiscHeight / StrikeShapeSize);
	GroundStrike->SpikeScale = GroundStrike->Spike->GetRelativeScale3D();
	GroundStrike->WarningFill->SetRelativeLocation(FVector(0.0f, 0.0f, WarningDiscHeight * 1.5f));
	GroundStrike->WarningFill->SetRelativeScale3D(FVector(0.0f, 0.0f, GroundStrike->WarningScale.Z));

	if (UMaterialInstanceDynamic* FillMaterial = GroundStrike->WarningFill->CreateAndSetMaterialInstanceDynamic(0))
	{
		FillMaterial->SetVectorParameterValue(TEXT("Color"), Color * 0.55f);
	}

	if (UMaterialInstanceDynamic* SpikeMaterial = GroundStrike->Spike->CreateAndSetMaterialInstanceDynamic(0))
	{
		SpikeMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}

	// The drawn circle takes over from the plain discs as soon as it exists: a rim with turning teeth, the front of the strike running out from the middle
	if (UMaterialInterface* Circle = VaelAssets::LoadOptional(UVaelMagicSettings::Get()->WarningCircleMaterial))
	{
		GroundStrike->WarningCircle = UMaterialInstanceDynamic::Create(Circle, GroundStrike);
		GroundStrike->WarningCircle->SetVectorParameterValue(TEXT("Farbe"), Color);
		GroundStrike->WarningCircle->SetScalarParameterValue(TEXT("Radius"), InRadius);
		GroundStrike->WarningDisc->SetMaterial(0, GroundStrike->WarningCircle);
		GroundStrike->WarningFill->SetVisibility(false);
	}

	GroundStrike->FinishSpawning(SpawnTransform);

	// Lightning of a mage needs no disc: the ground crackles where it will fall. Creatures keep the warning, players must be able to step away.
	if (InHit.bLightning && Attacker != nullptr && Attacker->IsA<AVaelCharacter>())
	{
		GroundStrike->WarningDisc->SetVisibility(false);
		GroundStrike->WarningFill->SetVisibility(false);

		const FLinearColor BoltColor = UVaelMagicSettings::Get()->GetElementColor(InHit.Element);
		const float FirstAngle = FMath::FRandRange(0.0f, UE_TWO_PI);
		for (int32 ArcIndex = 0; ArcIndex < StrikeChargeArcs; ++ArcIndex)
		{
			const float Angle = FirstAngle + ArcIndex * UE_TWO_PI / StrikeChargeArcs;
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
			AVaelLightningBolt::Spawn(Attacker, GroundLocation + Out * InRadius + FVector(0.0f, 0.0f, 8.0f), GroundLocation + FVector(0.0f, 0.0f, 12.0f), BoltColor, InDelay, 0.3f, false);
		}
	}

	return GroundStrike;
}

void AVaelGroundStrike::SetLook(EVaelStrikeLook InLook)
{
	Look = InLook;

	// The bone wave stands longer; a mage casting it needs no circle on the ground, creatures keep theirs so players can step away
	if (Look == EVaelStrikeLook::BoneSpikes)
	{
		SpikeDuration = FMath::Max(SpikeDuration, WaveDuration);
		if (GetInstigator() != nullptr && GetInstigator()->IsA<AVaelCharacter>())
		{
			WarningDisc->SetVisibility(false);
			WarningFill->SetVisibility(false);
		}
	}
	if (Look == EVaelStrikeLook::Hail || (Look == EVaelStrikeLook::OpenWound && Delay > StrikeFirstPulse))
	{
		WarningDisc->SetVisibility(false);
		WarningFill->SetVisibility(false);
	}

	// The rock of a meteor comes down along a slanted path, faster and faster, and lands with the strike
	if (Look == EVaelStrikeLook::Meteor)
	{
		UStaticMesh* Rock = VaelAssets::LoadOptional(UVaelMagicSettings::Get()->ElementOrbRockMesh);
		FallingRock = NewObject<UStaticMeshComponent>(this);
		FallingRock->SetupAttachment(RootComponent);
		FallingRock->SetStaticMesh(Rock != nullptr ? Rock : Spike->GetStaticMesh().Get());
		FallingRock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		FallingRock->SetUsingAbsoluteScale(true);
		FallingRock->SetWorldScale3D(FVector(Rock != nullptr ? Radius * 0.55f / 240.0f : 1.0f));
		FallingRock->RegisterComponent();

		FallingFlames = NewObject<UVaelFireComponent>(this);
		FallingFlames->SetupAttachment(FallingRock);
		FallingFlames->SetUsingAbsoluteScale(true);
		FallingFlames->RegisterComponent();
		FVaelFireShape Coat;
		Coat.Radius = Radius * 0.42f;
		Coat.Height = Radius * 1.5f;
		Coat.Heat = 1.4f;
		Coat.Smoke = 1.0f;
		Coat.Speed = 2.4f;
		Coat.Tongues = 18;
		Coat.bBall = true;
		Coat.BallSpread = 0.5f;
		Coat.bFloating = true;
		FallingFlames->Ignite(Coat, 0.05f);
	}
}

void AVaelGroundStrike::SetAftermath(const FVaelStrikeAftermath& InAftermath, float InShake)
{
	Aftermath = InAftermath;
	Shake = InShake;
}

void AVaelGroundStrike::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Elapsed += DeltaSeconds;

	if (!bStruck && Elapsed >= Delay)
	{
		Strike();
	}
	else if (bStruck && Elapsed >= Delay + SpikeDuration)
	{
		Destroy();
		return;
	}

	if (!bStruck)
	{
		// The fill closes in on the edge of the warning, faster towards the end, so the moment of the strike can be read
		const float Progress = Delay > 0.0f ? FMath::Clamp(Elapsed / Delay, 0.0f, 1.0f) : 1.0f;
		const float Fill = FMath::Square(Progress);
		if (FallingRock != nullptr)
		{
			const FVector Ground = GetActorLocation();
			FallingRock->SetWorldLocationAndRotation(FMath::Lerp(Ground + StrikeMeteorPath, Ground, Progress * Progress), FRotator(Elapsed * 120.0f, Elapsed * 90.0f, 0.0f));
		}
		WarningFill->SetRelativeScale3D(FVector(WarningScale.X * Fill, WarningScale.Y * Fill, WarningScale.Z));
		if (WarningCircle != nullptr)
		{
			WarningCircle->SetScalarParameterValue(TEXT("Fuellung"), Fill);
		}
	}
	else
	{
		// The spike shoots out of the ground, stands and sinks back
		const float SinceStrike = Elapsed - Delay;
		const float Rise = SpikeRiseTime > 0.0f ? FMath::Clamp(SinceStrike / SpikeRiseTime, 0.0f, 1.0f) : 1.0f;
		const float SinkStart = SpikeDuration * (1.0f - SpikeSinkShare);
		const float Sink = SinceStrike > SinkStart ? 1.0f - FMath::Clamp((SinceStrike - SinkStart) / FMath::Max(SpikeDuration - SinkStart, KINDA_SMALL_NUMBER), 0.0f, 1.0f) : 1.0f;
		const float Height = FMath::Max(Rise * Sink, 0.01f);

		Spike->SetRelativeScale3D(FVector(SpikeScale.X, SpikeScale.Y, SpikeScale.Z * Height));
		Spike->SetRelativeLocation(FVector(0.0f, 0.0f, SpikeHeight * 0.5f * Height));

		// The spikes of a cluster grow along their lean, the glow at their foot dies as they sink
		for (int32 SpikeIndex = 0; SpikeIndex < ClusterSpikes.Num(); ++SpikeIndex)
		{
			const float SpikeLength = FMath::Max(ClusterHeights[SpikeIndex] * Height, 1.0f);

			ClusterSpikes[SpikeIndex]->SetRelativeLocation(ClusterBases[SpikeIndex] + ClusterLeans[SpikeIndex].RotateVector(FVector(0.0f, 0.0f, SpikeLength * 0.5f)));
			if (bRealBones)
			{
				// A whole bone shoots out of the ground along its lean, point first, a little after the one behind it, overshoots,
				// settles and slides back down; nothing is stretched
				const UStaticMesh* BoneMesh = ClusterSpikes[SpikeIndex]->GetStaticMesh();
				const FVector BoneSize = BoneMesh != nullptr ? BoneMesh->GetBoundingBox().GetSize() : FVector(StrikeShapeSize);
				const float Length = ClusterHeights[SpikeIndex] * 1.15f;
				const float Stretch = Length / FMath::Max(BoneSize.Z, 1.0f);
				const float Thick = FMath::Max(Stretch * 0.75f, FMath::Min(Stretch, ClusterWidths[SpikeIndex] * 1.6f / FMath::Max(FMath::Max(BoneSize.X, BoneSize.Y), 1.0f)));
				const float Out = FMath::Clamp((SinceStrike - ClusterDelays[SpikeIndex]) / WaveBoneRise, 0.0f, 1.0f);
				const float Shot = Out < 1.0f ? FMath::InterpEaseOut(0.0f, 1.08f, Out, 2.5f) : 1.0f + 0.08f * FMath::Max(0.0f, 1.0f - (SinceStrike - ClusterDelays[SpikeIndex] - WaveBoneRise) * 8.0f);
				const float Shown = Shot * Sink;
				ClusterSpikes[SpikeIndex]->SetVisibility(Shown > 0.02f);
				ClusterSpikes[SpikeIndex]->SetRelativeLocation(ClusterBases[SpikeIndex] + ClusterLeans[SpikeIndex].RotateVector(FVector(0.0f, 0.0f, Length * (0.35f - (1.0f - Shown)))));
				ClusterSpikes[SpikeIndex]->SetRelativeScale3D(FVector(Thick, Thick, Stretch));
				continue;
			}
			ClusterSpikes[SpikeIndex]->SetRelativeScale3D(FVector(ClusterWidths[SpikeIndex], ClusterWidths[SpikeIndex], SpikeLength) / StrikeShapeSize);
		}

		if (ClusterGlow != nullptr)
		{
			VaelEffects::SetLookGlow(ClusterGlow, (Look == EVaelStrikeLook::BoneSpikes ? ClusterBoneGlow : ClusterMagmaGlow) * Sink);
			ClusterLight->SetIntensity(ClusterLightIntensity * Sink * FMath::FRandRange(0.8f, 1.0f));
		}
	}
}

void AVaelGroundStrike::BuildSpikeCluster()
{
	UMaterialInterface* CoreMaterial = nullptr;
	UMaterialInterface* GlowMaterial = nullptr;
	VaelEffects::LoadLookMaterials(CoreMaterial, GlowMaterial);

	const UVaelMagicSettings* MagicSettings = UVaelMagicSettings::Get();
	const bool bBone = Look == EVaelStrikeLook::BoneSpikes;
	const bool bCrystal = Look == EVaelStrikeLook::Crystal;
	const FLinearColor GlowColor = bCrystal ? StrikeColor : MagicSettings->GetElementColor(bBone ? EVaelElement::Mark : EVaelElement::Fire);
	const FLinearColor Bone(0.85f, 0.8f, 0.68f);
	// crystals: a dark core of their own colour, the glow shell a little larger shows the facets' edges
	const FLinearColor Rock = bCrystal ? StrikeColor * 0.22f + FLinearColor(0.02f, 0.02f, 0.025f) : FLinearColor(0.1f, 0.07f, 0.06f);

	// A big spike in the middle, smaller ones leaning out around it; bones are slender, rock is thick and its edges glow
	const float FirstAngle = FMath::FRandRange(0.0f, 360.0f);
	const TArray<UStaticMesh*> Bones = bBone ? VaelEffects::LoadBoneMeshes(MagicSettings->SpikeBoneMeshes) : TArray<UStaticMesh*>();
	bRealBones = !Bones.IsEmpty();
	const int32 FirstBone = FMath::RandRange(0, 7);
	if (bRealBones)
	{
		BuildBoneWave(Bones, FirstBone, GlowColor);
	}
	for (int32 SpikeIndex = 0; SpikeIndex < (bRealBones ? 0 : ClusterSpikeCount); ++SpikeIndex)
	{
		const bool bMain = SpikeIndex == 0;
		const float Angle = FMath::DegreesToRadians(FirstAngle + SpikeIndex * 360.0f / (ClusterSpikeCount - 1) + FMath::FRandRange(-20.0f, 20.0f));
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);

		const float Height = SpikeHeight * (bMain ? 1.0f : FMath::FRandRange(0.45f, 0.75f)) * (bBone ? 1.1f : 0.9f);
		const float Width = Radius * (bMain ? 0.55f : FMath::FRandRange(0.25f, 0.4f)) * (bBone ? 0.45f : bCrystal ? 0.7f : 1.0f);
		const float Lean = bMain ? 5.0f : FMath::FRandRange(bBone ? 15.0f : 10.0f, bBone ? 30.0f : 20.0f);
		const FVector Base = bMain ? FVector::ZeroVector : Out * Radius * FMath::FRandRange(0.25f, 0.55f);
		const FRotator Leaning = FRotationMatrix::MakeFromZ(Out * FMath::Tan(FMath::DegreesToRadians(Lean)) + FVector::UpVector).Rotator();

		const auto AddSpike = [&](UMaterialInterface* Material, const FLinearColor& Color, float Glow, float Rim, float Grow)
		{
			// Bones: a real one, glowing faintly in the violet of the Mark, turned about its length so they differ
			UStaticMeshComponent* Shape = bRealBones ? VaelEffects::AddBoneShape(this, Bones, FirstBone + SpikeIndex, 0.2f, GlowColor) : nullptr;
			if (Shape == nullptr)
			{
				bRealBones = false;
				Shape = VaelEffects::AddLookShape(this, Material, Color, Glow, Rim);
				Shape->SetStaticMesh(bCrystal && CrystalMesh != nullptr ? CrystalMesh.Get() : Spike->GetStaticMesh().Get());
			}
			Shape->SetRelativeRotation((Leaning.Quaternion() * FQuat(FVector::UpVector, FMath::FRandRange(0.0f, UE_TWO_PI))).Rotator());
			Shape->SetVisibility(true);

			ClusterSpikes.Add(Shape);
			ClusterBases.Add(Base);
			ClusterLeans.Add(Leaning);
			ClusterHeights.Add(Height * Grow);
			ClusterWidths.Add(Width * Grow);
		};

		AddSpike(CoreMaterial, bBone ? Bone : Rock, bBone ? 0.15f : 0.0f, 0.0f, 1.0f);

		if (!bBone)
		{
			AddSpike(GlowMaterial, GlowColor, bCrystal ? 1.2f : 2.0f, 1.0f, bCrystal ? 1.06f : 1.1f);
		}
	}

	// The ground at the foot glows: violet for bone, molten for rock
	ClusterGlow = VaelEffects::AddLookShape(this, GlowMaterial, GlowColor, bBone ? ClusterBoneGlow : ClusterMagmaGlow, bBone ? 1.0f : 0.4f);
	ClusterGlow->SetRelativeLocation(FVector(0.0f, 0.0f, 3.0f));
	ClusterGlow->SetRelativeScale3D(FVector(Radius * (bRealBones ? 1.3f : 1.6f), Radius * (bRealBones ? 1.3f : 1.6f), bRealBones ? 2.0f : 8.0f) / StrikeShapeSize);
	ClusterGlow->SetVisibility(true);

	ClusterLight = NewObject<UPointLightComponent>(this);
	ClusterLight->SetupAttachment(RootComponent);
	ClusterLight->SetRelativeLocation(FVector(0.0f, 0.0f, 40.0f));
	ClusterLight->SetMobility(EComponentMobility::Movable);
	ClusterLight->SetIntensityUnits(ELightUnits::Candelas);
	ClusterLight->SetLightColor(GlowColor);
	ClusterLight->SetAttenuationRadius(Radius * 4.0f);
	ClusterLight->SetCastShadows(false);
	ClusterLight->RegisterComponent();

	// Bone splinters fly and violet motes rise; or lava splashes up among chunks of rock
	FVaelDebris Pieces;
	Pieces.Count = bBone ? 6 : 5;
	Pieces.Spread = Radius * 0.4f;
	Pieces.Speed = 220.0f;
	Pieces.Lift = 300.0f;
	Pieces.MinSize = 4.0f;
	Pieces.MaxSize = 9.0f;
	Pieces.Color = bBone ? Bone : Rock;
	Pieces.RockShare = bBone || bCrystal ? 0.0f : 0.4f;
	if (!bRealBones)
	{
		AVaelDebrisBurst::Spawn(this, GetActorLocation(), Pieces);
	}

	FVaelDebris Glowing;
	Glowing.Count = bBone ? 6 : 9;
	Glowing.Spread = Radius * 0.4f;
	Glowing.Speed = bBone ? 120.0f : 260.0f;
	Glowing.Lift = bBone ? 150.0f : 480.0f;
	Glowing.Gravity = bBone ? -200.0f : 1100.0f;
	Glowing.Lifetime = 0.75f;
	Glowing.MinSize = bBone ? 3.0f : 5.0f;
	Glowing.MaxSize = bBone ? 6.0f : 10.0f;
	Glowing.Color = bBone || bCrystal ? GlowColor : FMath::Lerp(GlowColor, FLinearColor(1.0f, 0.85f, 0.4f), 0.4f);
	Glowing.Glow = bBone ? 5.0f : 6.0f;
	Glowing.bLandOnGround = !bBone;
	AVaelDebrisBurst::Spawn(this, GetActorLocation() + FVector(0.0f, 0.0f, 10.0f), Glowing);
}

void AVaelGroundStrike::BuildBoneWave(const TArray<UStaticMesh*>& Bones, int32 FirstBone, const FLinearColor& GlowColor)
{
	// The wave runs away from the caster: bones behind come first, those in front last, all leaning forward with it
	const AActor* Caster = GetInstigator() != nullptr ? GetInstigator() : GetOwner();
	FVector Ahead = Caster != nullptr ? (GetActorLocation() - Caster->GetActorLocation()).GetSafeNormal2D() : FVector::ForwardVector;
	Ahead = Ahead.IsNearlyZero() ? FVector::ForwardVector : Ahead;
	const FVector Side(-Ahead.Y, Ahead.X, 0.0f);

	for (int32 BoneIndex = 0; BoneIndex < WaveBoneCount; ++BoneIndex)
	{
		UStaticMeshComponent* Shape = VaelEffects::AddBoneShape(this, Bones, FirstBone + BoneIndex * 3, 0.04f, GlowColor);
		if (Shape == nullptr)
		{
			continue;
		}
		const bool bMain = BoneIndex == 0;
		const FVector2D Spot = bMain ? FVector2D::ZeroVector : FMath::RandPointInCircle(1.0f);
		const FVector Base = (Ahead * Spot.X * WaveSpread + Side * Spot.Y * 0.8f) * Radius;
		const FVector Out = (Base.GetSafeNormal2D().IsNearlyZero() ? Ahead : Base.GetSafeNormal2D());
		const float Lean = FMath::DegreesToRadians(bMain ? 8.0f : FMath::FRandRange(14.0f, 34.0f));
		const FVector Up = FVector::UpVector + (Ahead * 0.6f + Out * 0.4f).GetSafeNormal() * FMath::Tan(Lean);
		const FRotator Leaning = FRotationMatrix::MakeFromZ(Up).Rotator();

		Shape->SetRelativeRotation((Leaning.Quaternion() * FQuat(FVector::UpVector, FMath::FRandRange(0.0f, UE_TWO_PI))).Rotator());
		ClusterSpikes.Add(Shape);
		ClusterBases.Add(Base);
		ClusterLeans.Add(Leaning);
		ClusterHeights.Add(SpikeHeight * (bMain ? 1.15f : FMath::FRandRange(0.55f, 1.0f)));
		ClusterWidths.Add(Radius * (bMain ? 0.3f : FMath::FRandRange(0.14f, 0.24f)));
		ClusterDelays.Add(FMath::Clamp((FVector::DotProduct(Base, Ahead) / Radius + 1.0f) * 0.5f, 0.0f, 1.0f) * WaveBoneStagger + FMath::FRandRange(0.0f, 0.03f));
	}
}

void AVaelGroundStrike::Strike()
{
	bStruck = true;

	WarningDisc->SetVisibility(false);
	WarningFill->SetVisibility(false);

	// Lightning comes down from the sky instead of the spike rising
	if (Hit.bLightning)
	{
		const FVector Ground = GetActorLocation();
		const FVector Sky = Ground + FVector(FMath::FRandRange(-150.0f, 150.0f), FMath::FRandRange(-150.0f, 150.0f), StrikeLightningHeight);

		AVaelLightningBolt::Spawn(GetOwner(), Sky, Ground, UVaelMagicSettings::Get()->GetElementColor(Hit.Element), 0.3f, 1.6f, true);
	}
	else if (Look == EVaelStrikeLook::Meteor)
	{
		// The rock is gone in the blast: the aftermath of the spell burns on, here only what it throws up
		FVaelDebris Thrown;
		Thrown.Count = 16;
		Thrown.Spread = Radius * 0.5f;
		Thrown.Speed = 520.0f;
		Thrown.Lift = 520.0f;
		Thrown.Lifetime = 0.9f;
		Thrown.MinSize = 8.0f;
		Thrown.MaxSize = 26.0f;
		Thrown.Color = FLinearColor(0.12f, 0.08f, 0.06f);
		Thrown.RockShare = 1.0f;
		AVaelDebrisBurst::Spawn(this, GetActorLocation() + FVector(0.0f, 0.0f, 12.0f), Thrown);
		if (FallingRock != nullptr)
		{
			FallingRock->SetVisibility(false);
		}
		if (FallingFlames != nullptr)
		{
			FallingFlames->DestroyComponent();
			FallingFlames = nullptr;
		}
	}
	else if (Look == EVaelStrikeLook::OpenWound)
	{
		// Each pulse throws black lightning out of the wound and spits Mark into the air
		const FVector Wound = GetActorLocation();
		const FLinearColor MarkColor = UVaelMagicSettings::Get()->GetElementColor(EVaelElement::Mark);
		const float FirstAngle = FMath::FRandRange(0.0f, UE_TWO_PI);
		for (int32 ArcIndex = 0; ArcIndex < StrikeWoundArcs; ++ArcIndex)
		{
			const float Angle = FirstAngle + ArcIndex * UE_TWO_PI / StrikeWoundArcs;
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
			AVaelLightningBolt::Spawn(GetOwner(), Wound + FVector(0.0f, 0.0f, 20.0f), Wound + Out * Radius * FMath::FRandRange(0.8f, 1.2f) + FVector(0.0f, 0.0f, 12.0f), MarkColor, 0.28f, 1.1f, true, true);
		}
		FVaelDebris Spat;
		Spat.Count = 18;
		Spat.Spread = Radius * 0.2f;
		Spat.Speed = 240.0f;
		Spat.Lift = 620.0f;
		Spat.Lifetime = 0.8f;
		Spat.MinSize = 5.0f;
		Spat.MaxSize = 12.0f;
		Spat.Color = MarkColor;
		Spat.Glow = 6.0f;
		AVaelDebrisBurst::Spawn(this, Wound + FVector(0.0f, 0.0f, 10.0f), Spat);
	}
	else if (Look == EVaelStrikeLook::Geyser)
	{
		// A column of water that looks after itself; the plain spike only while the water kit is missing
		if (AVaelWaterGeyser::Spawn(GetWorld(), GetActorLocation(), Radius, GetInstigator()) == nullptr)
		{
			Spike->SetVisibility(true);
		}
	}
	else if (Look == EVaelStrikeLook::Hail)
	{
		// The hail storm (AVaelHailStorm) brings the lances down; here the ice they bring shatters over the ground
		FVaelDebris Shards;
		Shards.Count = 14;
		Shards.Spread = Radius * 0.5f;
		Shards.Speed = 320.0f;
		Shards.Lift = 260.0f;
		Shards.Lifetime = 0.7f;
		Shards.MinSize = 3.0f;
		Shards.MaxSize = 8.0f;
		Shards.Color = UVaelMagicSettings::Get()->HailColor;
		Shards.Glow = 0.6f;
		AVaelDebrisBurst::Spawn(this, GetActorLocation() + FVector(0.0f, 0.0f, 8.0f), Shards);

		// and lies on as broken ice that fire can melt into water
		AVaelIceShards::Spawn(GetWorld(), GetActorLocation(), Radius * 0.55f, GetInstigator());
	}
	else if (Look == EVaelStrikeLook::Burst)
	{
		// The thrown thing breaks on its own (AVaelArcShot splinters); the ground throws up clods and dust
		FVaelDebris Clods;
		Clods.Count = 12;
		Clods.Spread = Radius * 0.35f;
		Clods.Speed = 300.0f;
		Clods.Lift = 380.0f;
		Clods.Lifetime = 0.75f;
		Clods.MinSize = 3.0f;
		Clods.MaxSize = 9.0f;
		Clods.Color = FLinearColor(0.11f, 0.085f, 0.05f);
		Clods.RockShare = 0.6f;
		AVaelDebrisBurst::Spawn(this, GetActorLocation() + FVector(0.0f, 0.0f, 6.0f), Clods);
		FVaelDebris Dust;
		Dust.Count = 10;
		Dust.Spread = Radius * 0.5f;
		Dust.Speed = 160.0f;
		Dust.Lift = 120.0f;
		Dust.Lifetime = 0.6f;
		Dust.MinSize = 10.0f;
		Dust.MaxSize = 22.0f;
		Dust.Color = FLinearColor(0.32f, 0.27f, 0.18f);
		AVaelDebrisBurst::Spawn(this, GetActorLocation() + FVector(0.0f, 0.0f, 4.0f), Dust);
	}
	else if (Look != EVaelStrikeLook::Spike)
	{
		BuildSpikeCluster();
	}
	else
	{
		// the rock spike of vael_effekt_dorne.py, turned a little so no two look the same
		Spike->SetRelativeRotation(FRotator(FMath::FRandRange(-6.0f, 6.0f), FMath::FRandRange(0.0f, 360.0f), FMath::FRandRange(-6.0f, 6.0f)));
		Spike->SetVisibility(true);
	}

	for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
	{
		if (FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) <= Radius)
		{
			// Pawns hurt their enemies; anything else, like a Mark source, only hurts players
			UVaelCombatStatics::ApplySpellHit(GetOwner(), *It, Hit, It->GetActorLocation() - GetActorLocation());
		}
	}

	// Water puts out the fires it lands on, fire melts the snow
	if (Hit.Element == EVaelElement::Water)
	{
		AVaelGroundArea::ExtinguishFires(GetWorld(), GetActorLocation(), Radius);
	}
	else if (Hit.Element == EVaelElement::Fire)
	{
		AVaelSnowDrift::MeltAround(GetWorld(), GetActorLocation(), Radius);
	}

	if (Aftermath.Radius > 0.0f)
	{
		AVaelGroundArea::SpawnArea(GetWorld(), GetActorLocation() + FVector(0.0f, 0.0f, 2.0f), Aftermath.Element, Aftermath.Radius, Aftermath.Lifetime,
			Aftermath.DamagePerSecond, GetInstigator(), true, Aftermath.Effect);
	}

	if (Shake > 0.0f)
	{
		UVaelHitFeedbackSubsystem::Shake(this, Shake);
	}
}
