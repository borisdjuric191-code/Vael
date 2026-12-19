// Copyright Epic Games, Inc. All Rights Reserved.

#include "Magic/VaelSpellProjectile.h"
#include "Creatures/VaelMaden.h"
#include "Creatures/VaelCreature.h"
#include "Player/VaelCharacter.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Creatures/VaelPoisonPuddle.h"
#include "Combat/VaelHitFeedbackSubsystem.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "World/VaelAtmosphere.h"
#include "World/VaelRegion.h"
#include "World/VaelWorldSettings.h"
#include "Magic/VaelGroundArea.h"
#include "Magic/VaelSnowDrift.h"
#include "Magic/VaelFireRoller.h"
#include "Magic/VaelElementSource.h"
#include "Magic/VaelMagicSettings.h"
#include "Engine/PointLight.h"
#include "Magic/VaelDebrisBurst.h"
#include "Magic/VaelWaterBolt.h"
#include "Magic/VaelWaterWave.h"
#include "Magic/VaelWaterOrb.h"
#include "Magic/VaelWaterPuddle.h"
#include "Nature/VaelWaterable.h"
#include "Nature/VaelHarvestable.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Vael.h"
#include "VaelAssets.h"
#include "World/VaelGround.h"
#include "World/VaelFireComponent.h"
#include "World/VaelFireSpot.h"
#include "World/VaelFireMushroom.h"
#include "Magic/VaelAirBlast.h"
#include "Magic/VaelCloudCards.h"
#include "Magic/VaelWindStreaks.h"

namespace
{
	/** Radius of the engine sphere mesh used as placeholder */
	constexpr float PlaceholderSphereRadius = 50.0f;

	/** Camera shake of a spell explosion, as in the prototype */
	constexpr float ExplosionShake = 0.2f;

	/** Size of the sparks a Funke sheds, compared with the collision radius of its projectile */
	constexpr float SparkThicknessShare = 0.42f;

	/** Embers a spark can have in the air at once, seconds between two and seconds each one glows */
	constexpr int32 SparkEmberCount = 12;
	constexpr float SparkEmberInterval = 0.055f;
	constexpr float SparkEmberLifetime = 0.55f;

	/** Embers start this fast sideways, keep a share of the flight speed and fall, in cm/s and cm/s² */
	constexpr float SparkEmberSpread = 110.0f;
	constexpr float SparkEmberForwardShare = 0.12f;
	constexpr float SparkEmberGravity = 520.0f;

	/** Embers a hit throws out on top of those already in the air */
	constexpr int32 SparkImpactEmbers = 7;

	/** The ball of water is this much smaller than the collision radius of its projectile, and swells and shrinks by this share */
	constexpr float WaterOrbSizeShare = 0.92f;
	constexpr float WaterOrbWobble = 0.06f;

	/** Drops a ball of water bursts into, how fast they shoot out in cm/s, how they fall in cm/s² and how long they last */
	constexpr int32 WaterBurstDropCount = 18;
	constexpr float WaterBurstSpeed = 1050.0f;
	constexpr float WaterBurstGravity = 950.0f;
	constexpr float WaterBurstDropLifetime = 0.5f;

	/** The ring of spray grows to this many times the ball within this time; its glow, the flash of the light and the shake of the camera */
	constexpr float WaterBurstRingGrowth = 4.2f;
	constexpr float WaterBurstRingTime = 0.2f;
	constexpr float WaterBurstGlow = 3.0f;
	constexpr float WaterBurstFlash = 5.0f;
	constexpr float WaterBurstShake = 0.12f;

	/** Tidal wave: pieces of the crest side by side, drops of spray and seconds each one flies, seconds between two drops and two splashes at its foot */
	constexpr int32 TidalSegments = 7;
	constexpr int32 TidalDropCount = 30;
	constexpr float TidalDropLifetime = 0.6f;
	constexpr float TidalDropGravity = 900.0f;
	constexpr float TidalShedInterval = 0.025f;
	constexpr float TidalSplashInterval = 0.12f;

	/** Its height and thickness as share of its half width, and how far its ends hang back */
	constexpr float TidalHeightShare = 0.85f;
	constexpr float TidalThicknessShare = 0.55f;
	constexpr float TidalSweepShare = 0.3f;

	/** The pointed stone: number of rocks it is made of, its length and thickness as shares of the collision radius, its spin in degrees per second */
	constexpr int32 RockShardParts = 3;
	constexpr float RockShardLengthShare = 2.6f;
	constexpr float RockShardThicknessShare = 0.85f;
	constexpr float RockShardSpin = 540.0f;

	/** Largest side of the rock mesh in cm */
	constexpr float RockShardMeshSize = 230.0f;

	/** Sand and pebbles the stone can have in the air at once, seconds between two, seconds each one lasts, how they fall in cm/s² */
	constexpr int32 RockShardLooseCount = 24;
	constexpr float RockShardShedInterval = 0.035f;
	constexpr float RockShardLooseLifetime = 0.6f;
	constexpr float RockShardGravity = 980.0f;

	/** How fast the pieces fly off when the stone shatters, in cm/s, and the shake of the camera */
	constexpr float RockShardShatterSpeed = 620.0f;
	constexpr float RockShardShake = 0.1f;

	/** Height and base diameter of the engine cone mesh, which points up its Z axis */
	constexpr float PlaceholderConeSize = 100.0f;

	/** The lance of ice: length and thickness as shares of the collision radius, side spikes along it */
	constexpr float IceLanceLengthShare = 4.2f;
	constexpr float IceLanceThicknessShare = 0.7f;
	constexpr int32 IceLanceSpikes = 3;

	/** Frost the lance can have in the air at once, seconds between two, seconds each one lasts, how it falls in cm/s² */
	constexpr int32 IceLanceLooseCount = 18;
	constexpr float IceLanceShedInterval = 0.04f;
	constexpr float IceLanceLooseLifetime = 0.5f;
	constexpr float IceLanceGravity = 450.0f;

	/** How fast the splinters fly off where the lance shatters or pierces, in cm/s */
	constexpr float IceLanceShatterSpeed = 650.0f;
	constexpr int32 IceLancePierceSplinters = 5;
	constexpr float IceLanceShake = 0.08f;

	/** The ball of lava: size of the core and the plates of crust as shares of the collision radius, its roll in radians per second */
	constexpr float LavaCoreShare = 0.8f;
	constexpr float LavaCrustShare = 1.0f;
	constexpr int32 LavaCrustPlates = 4;
	constexpr float LavaRoll = 5.0f;

	/** Drops and chunks the ball can have in the air at once, seconds between two drops, seconds each one lasts, how they fall in cm/s² */
	constexpr int32 LavaLooseCount = 24;
	constexpr float LavaShedInterval = 0.06f;
	constexpr float LavaLooseLifetime = 0.7f;
	constexpr float LavaGravity = 1100.0f;

	/** Where it bursts: speed of the splashes in cm/s, time the ring of heat needs to reach the edge of the explosion, flash of the light */
	constexpr float LavaBurstSpeed = 900.0f;
	constexpr float LavaBurstRingTime = 0.22f;
	constexpr float LavaBurstGlow = 4.0f;
	constexpr float LavaBurstFlash = 6.0f;

	/** The splinter of Mark: length and thickness as shares of the collision radius, veins of light trailing behind it */
	constexpr float MarkShardLengthShare = 4.0f;
	constexpr float MarkShardThicknessShare = 0.55f;
	constexpr int32 MarkShardVeins = 2;

	/** Thorns, drops or flames of the blobs of the Mark */
	constexpr int32 BlobThorns = 11;

	/** Motes the splinter can have in the air at once, seconds between two, seconds each one lasts; they rise, in cm/s² */
	constexpr int32 MarkShardLooseCount = 18;
	constexpr float MarkShardShedInterval = 0.04f;
	constexpr float MarkShardLooseLifetime = 0.65f;
	constexpr float MarkShardRise = -180.0f;
	constexpr float MarkShardShatterSpeed = 520.0f;

	/** Walls and the ground stop a projectile on a sphere no larger than this, in cm, however wide the spell is */
	constexpr float ProjectileWallProbeRadius = 40.0f;

	/** Material parameters of the glow materials */
	const FName LookColorParameter(TEXT("Color"));
	const FName LookGlowParameter(TEXT("Glow"));
	const FName LookRimParameter(TEXT("Rim"));
}

AVaelSpellProjectile::AVaelSpellProjectile()
{
	// Walls stop the projectile; characters are passed through and found by the hit area below
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(30.0f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Collision->SetGenerateOverlapEvents(true);
	Collision->CanCharacterStepUpOn = ECB_No;
	RootComponent = Collision;


	// Characters are found by a sphere of their own, as large as the spell; the collision above stays small,
	// so a wide spell like a rolling wall of fire doesn't stick in the ground it rolls over
	HitArea = CreateDefaultSubobject<USphereComponent>(TEXT("HitArea"));
	HitArea->SetupAttachment(RootComponent);
	HitArea->InitSphereRadius(30.0f);
	HitArea->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitArea->SetCollisionObjectType(ECC_WorldDynamic);
	HitArea->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitArea->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	HitArea->SetGenerateOverlapEvents(true);
	HitArea->CanCharacterStepUpOn = ECB_No;

	HitArea->OnComponentBeginOverlap.AddDynamic(this, &AVaelSpellProjectile::OnOverlap);

	// Placeholder look from engine assets
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->bReceivesDecals = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		Mesh->SetStaticMesh(SphereMesh.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	if (Cone.Succeeded())
	{
		ConeMesh = Cone.Object;
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SphereMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (SphereMaterial.Succeeded())
	{
		Mesh->SetMaterial(0, SphereMaterial.Object);
	}

	// Flies straight, no gravity
	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->ProjectileGravityScale = 0.0f;
	Movement->bRotationFollowsVelocity = true;
	Movement->InitialSpeed = 1500.0f;
	Movement->MaxSpeed = 1500.0f;

	Movement->OnProjectileStop.AddDynamic(this, &AVaelSpellProjectile::OnStopped);

	InitialLifeSpan = 1.1f;

	// Only water projectiles tick, see InitSpell
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
}

void AVaelSpellProjectile::InitSpell(const FVaelSpellHit& InHit, float Speed, float Radius, float Lifetime, int32 Pierce, const FLinearColor& Color)
{
	Hit = InHit;
	RemainingPierce = Pierce;
	SpellColor = Color;

	// Water puts out the fires it flies over, which has to be checked every frame
	// as is the wind of the weather that blows it aside
	const AActor* Shooter = GetInstigator();
	PrimaryActorTick.bStartWithTickEnabled = Hit.Element == EVaelElement::Water
		|| (Shooter != nullptr && !AVaelRegion::GetWindAt(GetWorld(), Shooter->GetActorLocation()).IsNearlyZero());

	SpellRadius = Radius;
	Collision->SetSphereRadius(FMath::Min(Radius, ProjectileWallProbeRadius));
	HitArea->SetSphereRadius(Radius);
	Mesh->SetRelativeScale3D(FVector(Radius / PlaceholderSphereRadius));

	if (UMaterialInstanceDynamic* Material = Mesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
	}

	Movement->InitialSpeed = Speed;
	Movement->MaxSpeed = Speed;

	InitialLifeSpan = Lifetime;

	// The caster never blocks or triggers their own spell
	if (AActor* Caster = GetInstigator())
	{
		Collision->IgnoreActorWhenMoving(Caster, true);
	}
}

void AVaelSpellProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (PlantFeelStrength > 0.0f && !bFlightEnded)
	{
		TickPlantFeel(DeltaSeconds);
	}

	if (Hit.Element == EVaelElement::Water && !bFlightEnded)
	{
		AVaelGroundArea::ExtinguishFires(GetWorld(), GetActorLocation(), SpellRadius);
	}

	// The wind of the weather blows it aside a little; it keeps its speed
	if (!bFlightEnded && Movement != nullptr && Movement->IsActive())
	{
		const float Speed = Movement->Velocity.Size();
		const FVector Wind = AVaelRegion::GetWindAt(GetWorld(), GetActorLocation());
		if (Speed > 1.0f && !Wind.IsNearlyZero())
		{
			Movement->Velocity = (Movement->Velocity + Wind * UVaelWorldSettings::Get()->WindMissileDrift * DeltaSeconds).GetSafeNormal() * Speed;
		}
	}

	if (!bFlightEnded && Movement != nullptr && Movement->IsActive() && !Movement->bIsHomingProjectile && Look != EVaelProjectileLook::FireRoller)
	{
		TickAimAssist(DeltaSeconds);
	}

	if (bMistSplit && !bFlightEnded && AVaelGroundArea::FindEffectAt(GetWorld(), GetActorLocation(), EVaelGroundEffect::Veil) != nullptr)
	{
		SplitInMist();
	}

	if (!LookShapes.IsEmpty())
	{
		AnimateLook(DeltaSeconds);
	}
}

UStaticMeshComponent* AVaelSpellProjectile::AddLookShape(UMaterialInterface* Material, const FLinearColor& ShapeColor, float Glow, float Rim, bool bLoose, UStaticMesh* OwnMesh)
{
	UStaticMeshComponent* Shape = NewObject<UStaticMeshComponent>(this);
	Shape->SetupAttachment(RootComponent);
	Shape->SetStaticMesh(OwnMesh != nullptr ? OwnMesh : Mesh->GetStaticMesh().Get());
	Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shape->SetCastShadow(false);
	Shape->bReceivesDecals = false;

	if (bLoose)
	{
		// Loose pieces keep their place in the world instead of flying along, and wait hidden until they are shed
		Shape->SetUsingAbsoluteLocation(true);
		Shape->SetUsingAbsoluteRotation(true);
		Shape->SetVisibility(false);
	}

	Shape->RegisterComponent();

	// A mesh of its own, like the rock, keeps its own material
	if (OwnMesh != nullptr)
	{
		return Shape;
	}

	Shape->SetMaterial(0, Material);

	if (UMaterialInstanceDynamic* Dynamic = Shape->CreateAndSetMaterialInstanceDynamic(0))
	{
		Dynamic->SetVectorParameterValue(LookColorParameter, ShapeColor);
		Dynamic->SetScalarParameterValue(LookGlowParameter, Glow);
		Dynamic->SetScalarParameterValue(LookRimParameter, Rim);
	}

	return Shape;
}

void AVaelSpellProjectile::AddLookLight(const FLinearColor& LightColor, float Intensity)
{
	LookLight = NewObject<UPointLightComponent>(this);
	LookLight->SetupAttachment(RootComponent);
	LookLight->SetMobility(EComponentMobility::Movable);
	LookLight->SetIntensityUnits(ELightUnits::Candelas);
	LookLight->SetIntensity(Intensity);
	LookLight->SetLightColor(LightColor);
	LookLight->SetAttenuationRadius(320.0f);
	LookLight->SetSourceRadius(4.0f);
	LookLight->SetCastShadows(false);
	LookLight->RegisterComponent();

	LookLightIntensity = Intensity;
}

UStaticMeshComponent* AVaelSpellProjectile::AddLookCone(UMaterialInterface* Material, const FLinearColor& ShapeColor, float Glow, float Rim, bool bLoose)
{
	// The material set on the sphere stays on the cone's only slot
	UStaticMeshComponent* Cone = AddLookShape(Material, ShapeColor, Glow, Rim, bLoose);
	if (ConeMesh != nullptr)
	{
		Cone->SetStaticMesh(ConeMesh);
	}

	return Cone;
}

void AVaelSpellProjectile::PlaceCone(UStaticMeshComponent* Cone, const FVector& Base, const FVector& Direction, float Length, float Width)
{
	Cone->SetRelativeLocation(Base + Direction * Length * 0.5f);
	Cone->SetRelativeRotation(FRotationMatrix::MakeFromZ(Direction).Rotator());
	Cone->SetRelativeScale3D(FVector(Width, Width, Length) / PlaceholderConeSize);
}

void AVaelSpellProjectile::BuildLook()
{
	// The glowing materials of the element orbs; the plain engine material while they don't exist
	const UVaelMagicSettings* MagicSettings = UVaelMagicSettings::Get();
	UMaterialInterface* Plain = Mesh->GetMaterial(0);
	UMaterialInterface* CoreMaterial = VaelAssets::LoadOptional(MagicSettings->ElementOrbCoreMaterial);
	UMaterialInterface* GlowMaterial = VaelAssets::LoadOptional(MagicSettings->ElementOrbGlowMaterial);
	CoreMaterial = CoreMaterial != nullptr ? CoreMaterial : Plain;
	GlowMaterial = GlowMaterial != nullptr ? GlowMaterial : Plain;

	const float Radius = SpellRadius;

	if (Look == EVaelProjectileLook::Spark)
	{
		const FLinearColor Hot = FMath::Lerp(SpellColor, FLinearColor::White, 0.45f);
		const FLinearColor Dying = SpellColor * FLinearColor(1.0f, 0.45f, 0.3f);

		// A burning arrowhead: a white-hot point inside a dark red-glowing head, both pointing along the flight
		UStaticMeshComponent* Point = AddLookShape(CoreMaterial, Hot, 18.0f);
		UStaticMeshComponent* Head = AddLookShape(GlowMaterial, FLinearColor(0.75f, 0.12f, 0.02f), 4.0f);
		for (UStaticMeshComponent* Piece : { Point, Head })
		{
			if (ConeMesh != nullptr)
			{
				Piece->SetStaticMesh(ConeMesh);
			}
			Piece->SetRelativeRotation(FRotator(-90.0f, 0.0f, 0.0f));
			LookShapes.Add(Piece);
		}
		// The stub of shaft behind the head, charred and glowing
		LookShapes.Add(AddLookShape(GlowMaterial, FLinearColor(0.35f, 0.07f, 0.02f), 1.5f));

		// Flames of the fire kit lick backwards from it, short: it is a shot, not a comet
		TrailFlames = NewObject<UVaelFireComponent>(this);
		TrailFlames->SetupAttachment(RootComponent);
		TrailFlames->RegisterComponent();
		FVaelFireShape Flames;
		Flames.Radius = Radius * 0.3f;
		Flames.Height = Radius * 2.0f;
		Flames.Heat = 1.25f;
		Flames.Smoke = 0.25f;
		Flames.Speed = 2.6f;
		Flames.Tongues = 6;
		Flames.bFloating = true;
		Flames.bLight = false;
		TrailFlames->Ignite(Flames, 0.05f);

		// A dense burning head around the point, so the spark has the body of a shot and not only a streak
		BallFlames = NewObject<UVaelFireComponent>(this);
		BallFlames->SetupAttachment(RootComponent);
		BallFlames->RegisterComponent();
		FVaelFireShape HeadFlames;
		HeadFlames.Radius = Radius * 0.55f;
		HeadFlames.Height = Radius * 1.1f;
		HeadFlames.Heat = 1.35f;
		HeadFlames.Smoke = 0.1f;
		HeadFlames.Tongues = 14;
		HeadFlames.bBall = true;
		HeadFlames.BallSpread = 0.35f;
		HeadFlames.bFloating = true;
		HeadFlames.bLight = false;
		BallFlames->Ignite(HeadFlames, 0.05f);

		// Embers the spark sheds in flight
		for (int32 EmberIndex = 0; EmberIndex < SparkEmberCount; ++EmberIndex)
		{
			LoosePieces.Add(AddLookShape(GlowMaterial, FMath::Lerp(SpellColor, Dying, 0.5f), 5.0f, 0.0f, true));
		}

		LooseSize = Radius * SparkThicknessShare * 0.9f / (PlaceholderSphereRadius * 2.0f);
		LooseLifetime = SparkEmberLifetime;
		LooseGravity = SparkEmberGravity;
		LooseDrag = 2.2f;
		bLooseFlicker = true;

		AddLookLight(SpellColor, 9.0f);
	}
	else if (Look == EVaelProjectileLook::Fireball)
	{
		// A white-yellow core in a dark red shell of embers
		LookShapes.Add(AddLookShape(CoreMaterial, FLinearColor(1.0f, 0.45f, 0.08f), 3.0f));
		LookShapes.Add(AddLookShape(GlowMaterial, FLinearColor(0.75f, 0.12f, 0.015f), 2.2f));

		// A coat of flames of the fire kit that lick backwards and up, with dark smoke at their tips
		TrailFlames = NewObject<UVaelFireComponent>(this);
		TrailFlames->SetupAttachment(RootComponent);
		TrailFlames->RegisterComponent();
		FVaelFireShape Flames;
		Flames.Radius = Radius * 0.55f;
		Flames.Height = Radius * 3.4f;
		Flames.Heat = 1.3f;
		Flames.Smoke = 0.8f;
		Flames.Speed = 2.2f;
		Flames.Tongues = 12;
		Flames.bFloating = true;
		Flames.bLight = false;
		TrailFlames->Ignite(Flames, 0.05f);

		// The ball itself: flames lick out all around it
		BallFlames = NewObject<UVaelFireComponent>(this);
		BallFlames->SetupAttachment(RootComponent);
		BallFlames->RegisterComponent();
		FVaelFireShape Ball;
		Ball.Radius = Radius * 0.75f;
		Ball.Height = Radius * 1.35f;
		Ball.Heat = 1.3f;
		Ball.Smoke = 0.2f;
		Ball.Speed = 2.0f;
		Ball.Tongues = 26;
		Ball.bBall = true;
		Ball.BallSpread = 0.45f;
		Ball.bFloating = true;
		Ball.bLight = false;
		BallFlames->Ignite(Ball, 0.05f);

		// Sparks it throws off in flight
		for (int32 EmberIndex = 0; EmberIndex < SparkEmberCount; ++EmberIndex)
		{
			LoosePieces.Add(AddLookShape(GlowMaterial, FLinearColor(1.0f, 0.4f, 0.06f), 5.0f, 0.0f, true));
		}
		LooseSize = Radius * 0.3f / (PlaceholderSphereRadius * 2.0f);
		LooseLifetime = SparkEmberLifetime;
		LooseGravity = SparkEmberGravity;
		LooseDrag = 2.2f;
		bLooseFlicker = true;

		AddLookLight(FLinearColor(1.0f, 0.45f, 0.12f), 16.0f);
	}
	else if (Look == EVaelProjectileLook::WaterOrb)
	{
		const FLinearColor Deep = SpellColor * FLinearColor(0.25f, 0.45f, 0.8f);
		const FLinearColor Bright = FMath::Lerp(SpellColor, FLinearColor::White, 0.35f);

		// A round ball of water with a pale sheen, two drops trailing behind, and the ring of its burst waiting inside
		LookShapes.Add(AddLookShape(CoreMaterial, Deep, 0.7f));
		LookShapes.Add(AddLookShape(GlowMaterial, Bright, 1.8f, 1.0f));
		LookShapes.Add(AddLookShape(CoreMaterial, Bright, 0.8f));
		LookShapes.Add(AddLookShape(CoreMaterial, Bright, 0.8f));

		UStaticMeshComponent* Ring = AddLookShape(GlowMaterial, Bright, WaterBurstGlow, 1.0f);
		Ring->SetVisibility(false);
		BurstMaterial = Cast<UMaterialInstanceDynamic>(Ring->GetMaterial(0));
		LookShapes.Add(Ring);

		// Drops the ball bursts into
		for (int32 DropIndex = 0; DropIndex < WaterBurstDropCount; ++DropIndex)
		{
			LoosePieces.Add(AddLookShape(CoreMaterial, Bright, 0.9f, 0.0f, true));
		}

		LooseSize = Radius * 0.3f / (PlaceholderSphereRadius * 2.0f);
		LooseLifetime = WaterBurstDropLifetime;
		LooseGravity = WaterBurstGravity;
		LooseDrag = 2.6f;
		bLooseFlicker = false;

		AddLookLight(Bright, 3.0f);
	}
	else if (Look == EVaelProjectileLook::TidalWave)
	{
		const FLinearColor Deep = SpellColor * FLinearColor(0.2f, 0.45f, 0.85f);
		const FLinearColor Bright = FMath::Lerp(SpellColor, FLinearColor::White, 0.35f);
		const FLinearColor Foam = FMath::Lerp(SpellColor, FLinearColor::White, 0.85f);

		// A wall of dark water side by side, a foaming crest on top of every piece, one pale sheen over all of it
		for (int32 SegmentIndex = 0; SegmentIndex < TidalSegments; ++SegmentIndex)
		{
			LookShapes.Add(AddLookShape(CoreMaterial, Deep, 0.6f));
		}
		for (int32 SegmentIndex = 0; SegmentIndex < TidalSegments; ++SegmentIndex)
		{
			LookShapes.Add(AddLookShape(CoreMaterial, Foam, 1.6f));
		}
		LookShapes.Add(AddLookShape(GlowMaterial, Bright, 1.2f, 1.0f));

		// Spray thrown off the crest
		for (int32 DropIndex = 0; DropIndex < TidalDropCount; ++DropIndex)
		{
			LoosePieces.Add(AddLookShape(CoreMaterial, Foam, 1.2f, 0.0f, true));
		}

		// The water of the water kit as the bolt shows it: a dark wall, white spray on the crest, no pale sheen over it
		const UVaelElementSource* TidalSource = WaterSource != nullptr ? WaterSource.Get() : VaelAssets::LoadOptional(MagicSettings->MageWaterSource);
		UMaterialInstanceDynamic* Jet = TidalSource != nullptr ? AVaelWaterBolt::CreateJetMaterial(TidalSource->Material, this) : nullptr;
		UMaterialInstanceDynamic* Spray = TidalSource != nullptr ? AVaelWaterBolt::CreateJetMaterial(TidalSource->Material, this, true) : nullptr;
		if (Jet != nullptr && Spray != nullptr)
		{
			// One wall of water in place of the pieces: the first one wears it, the others and the sheen stay hidden
			static TWeakObjectPtr<UStaticMesh> TidalMesh;
			if (!TidalMesh.IsValid())
			{
				TidalMesh = AVaelWaterBolt::BuildWaveMesh(90.0f, TidalSweepShare * 100.0f, TidalThicknessShare * 100.0f);
			}

			bKitWaterWave = true;
			LookShapes[0]->SetStaticMesh(TidalMesh.Get());
			LookShapes[0]->SetMaterial(0, Jet);
			for (int32 ShapeIndex = 1; ShapeIndex < LookShapes.Num(); ++ShapeIndex)
			{
				LookShapes[ShapeIndex]->SetHiddenInGame(true);
			}

			// The spray thrown off the crest is white
			for (UStaticMeshComponent* Drop : LoosePieces)
			{
				Drop->SetMaterial(0, Spray);
			}
		}

		LooseSize = Radius * 0.09f / (PlaceholderSphereRadius * 2.0f);
		LooseLifetime = TidalDropLifetime;
		LooseGravity = TidalDropGravity;
		LooseDrag = 1.6f;
		bLooseFlicker = false;

		AddLookLight(Bright, 5.0f);

		// A real breaking wave rides with the spell in place of all of it
		RealWave = AVaelWaterWave::SpawnCarried(this, Radius * 1.3f, Radius * MagicSettings->TidalHeightShare, GetFootHeight(), MagicSettings->TidalViolence);
		if (RealWave.IsValid())
		{
			for (UStaticMeshComponent* Shape : LookShapes)
			{
				Shape->SetHiddenInGame(true);
			}
			LookLight->SetVisibility(false);
		}
	}
	else if (Look == EVaelProjectileLook::RockShard)
	{
		// The rock of the earth orb; brown spheres stand in for it while the pack isn't installed
		UStaticMesh* RockMesh = VaelAssets::LoadOptional(MagicSettings->ElementOrbRockMesh);
		bRealRock = RockMesh != nullptr;

		const FLinearColor Stone = SpellColor * 0.55f;
		const FLinearColor Sand = FMath::Lerp(SpellColor, FLinearColor(0.75f, 0.65f, 0.5f), 0.6f);

		// Three rocks in a row, each smaller than the one behind it, taper into a point
		for (int32 PartIndex = 0; PartIndex < RockShardParts; ++PartIndex)
		{
			LookShapes.Add(AddLookShape(CoreMaterial, Stone, 0.0f, 0.0f, false, RockMesh));
		}

		// What the stone loses in flight: mostly grains of sand, every third piece a pebble
		const float PieceScale = Radius / (bRealRock ? RockShardMeshSize : PlaceholderSphereRadius * 2.0f);
		for (int32 PieceIndex = 0; PieceIndex < RockShardLooseCount; ++PieceIndex)
		{
			const bool bPebble = PieceIndex % 3 == 0;
			LoosePieces.Add(bPebble ? AddLookShape(CoreMaterial, Stone, 0.0f, 0.0f, true, RockMesh) : AddLookShape(CoreMaterial, Sand, 0.0f, 0.0f, true));
			LoosePieceSizes.Add(bPebble ? PieceScale * FMath::FRandRange(0.16f, 0.3f) : Radius * FMath::FRandRange(0.05f, 0.1f) / (PlaceholderSphereRadius * 2.0f));
		}

		LooseLifetime = RockShardLooseLifetime;
		LooseGravity = RockShardGravity;
		LooseDrag = 1.5f;
		bLooseTumble = true;
	}
	else if (Look == EVaelProjectileLook::IceLance)
	{
		const FLinearColor Ice = FMath::Lerp(SpellColor, FLinearColor::White, 0.55f);
		const FLinearColor Frost = FMath::Lerp(SpellColor, FLinearColor::White, 0.85f);

		// Two points of clear ice meeting in the middle, side spikes pointing back, all in a cold sheen
		LookShapes.Add(AddLookCone(CoreMaterial, Ice, 1.2f));
		LookShapes.Add(AddLookCone(CoreMaterial, Ice, 1.2f));

		for (int32 SpikeIndex = 0; SpikeIndex < IceLanceSpikes; ++SpikeIndex)
		{
			LookShapes.Add(AddLookCone(CoreMaterial, Ice, 1.0f));
		}

		LookShapes.Add(AddLookShape(GlowMaterial, Frost, 1.3f, 1.0f));

		// Frost in flight and splinters where it breaks: glints and little points of ice by turns
		for (int32 PieceIndex = 0; PieceIndex < IceLanceLooseCount; ++PieceIndex)
		{
			const bool bGlint = PieceIndex % 2 == 0;
			LoosePieces.Add(bGlint ? AddLookShape(GlowMaterial, Frost, 6.0f, 0.0f, true) : AddLookCone(CoreMaterial, Ice, 1.0f, 0.0f, true));
			LoosePieceSizes.Add(Radius * (bGlint ? FMath::FRandRange(0.1f, 0.18f) : FMath::FRandRange(0.3f, 0.5f)) / PlaceholderConeSize);
		}

		LooseLifetime = IceLanceLooseLifetime;
		LooseGravity = IceLanceGravity;
		LooseDrag = 2.5f;
		bLooseFlicker = true;
		bLooseTumble = true;

		AddLookLight(Ice, 4.0f);
	}
	else if (Look == EVaelProjectileLook::LavaBall)
	{
		// The rock of the earth orb makes the crust; dark spheres stand in for it while the pack isn't installed
		UStaticMesh* RockMesh = VaelAssets::LoadOptional(MagicSettings->ElementOrbRockMesh);
		bRealRock = RockMesh != nullptr;

		const FLinearColor Molten = FMath::Lerp(SpellColor, FLinearColor(1.0f, 0.85f, 0.4f), 0.4f);
		const FLinearColor Crust(0.08f, 0.05f, 0.04f);

		// A white-hot core in a halo of heat, the crust tumbling around it
		LookShapes.Add(AddLookShape(CoreMaterial, Molten, 10.0f));
		LookShapes.Add(AddLookShape(GlowMaterial, SpellColor, 2.0f));

		for (int32 PlateIndex = 0; PlateIndex < LavaCrustPlates; ++PlateIndex)
		{
			LookShapes.Add(AddLookShape(CoreMaterial, Crust, 0.0f, 0.0f, false, RockMesh));
		}

		// The ring of heat waits inside until the ball bursts
		UStaticMeshComponent* Ring = AddLookShape(GlowMaterial, Molten, LavaBurstGlow, 1.0f);
		Ring->SetVisibility(false);
		BurstMaterial = Cast<UMaterialInstanceDynamic>(Ring->GetMaterial(0));
		LookShapes.Add(Ring);

		// Drops of lava, every fourth piece a chunk of crust
		const float ChunkMeshSize = bRealRock ? RockShardMeshSize : PlaceholderSphereRadius * 2.0f;
		for (int32 PieceIndex = 0; PieceIndex < LavaLooseCount; ++PieceIndex)
		{
			const bool bChunk = PieceIndex % 4 == 0;
			LoosePieces.Add(bChunk ? AddLookShape(CoreMaterial, Crust, 0.0f, 0.0f, true, RockMesh) : AddLookShape(CoreMaterial, Molten, 6.0f, 0.0f, true));
			LoosePieceSizes.Add(bChunk ? Radius * FMath::FRandRange(0.25f, 0.4f) / ChunkMeshSize : Radius * FMath::FRandRange(0.12f, 0.25f) / (PlaceholderSphereRadius * 2.0f));
		}

		LooseLifetime = LavaLooseLifetime;
		LooseGravity = LavaGravity;
		LooseDrag = 1.0f;
		bLooseTumble = true;

		AddLookLight(SpellColor, 10.0f);
	}
	else if (Look == EVaelProjectileLook::MarkShard)
	{
		const FLinearColor Void(0.03f, 0.0f, 0.05f);
		const FLinearColor Edge = FMath::Lerp(SpellColor, FLinearColor::White, 0.15f);

		// A crooked black splinter with a spur, a violet edge and veins of light trailing behind
		LookShapes.Add(AddLookCone(CoreMaterial, Void, 0.0f));
		LookShapes.Add(AddLookCone(CoreMaterial, Void, 0.0f));
		LookShapes.Add(AddLookCone(CoreMaterial, Void, 0.0f));
		LookShapes.Add(AddLookShape(GlowMaterial, Edge, 2.5f, 1.0f));

		for (int32 VeinIndex = 0; VeinIndex < MarkShardVeins; ++VeinIndex)
		{
			LookShapes.Add(AddLookShape(GlowMaterial, SpellColor, 3.0f));
		}

		// Violet motes and black splinters by turns
		for (int32 PieceIndex = 0; PieceIndex < MarkShardLooseCount; ++PieceIndex)
		{
			const bool bMote = PieceIndex % 2 == 0;
			LoosePieces.Add(bMote ? AddLookShape(GlowMaterial, SpellColor, 5.0f, 0.0f, true) : AddLookCone(CoreMaterial, Void, 0.0f, 0.0f, true));
			LoosePieceSizes.Add(Radius * (bMote ? FMath::FRandRange(0.1f, 0.2f) : FMath::FRandRange(0.3f, 0.45f)) / PlaceholderConeSize);
		}

		LooseLifetime = MarkShardLooseLifetime;
		LooseGravity = MarkShardRise;
		LooseDrag = 2.0f;
		bLooseFlicker = true;
		bLooseTumble = true;

		AddLookLight(SpellColor, 6.0f);
	}
	else if (Look == EVaelProjectileLook::FireRoller)
	{
		// A drum of flame rolling over the ground, driven by the wind, leaving a burning trail (AVaelFireRoller, Boris 2026-11-02)
		AVaelFireRoller::Spawn(this, Radius * 2.1f, GetInstigator());
		AddLookLight(FLinearColor(1.0f, 0.45f, 0.12f), 26.0f);
	}
	else if (Look == EVaelProjectileLook::Spore || Look == EVaelProjectileLook::BloodGlob || Look == EVaelProjectileLook::BlackFire)
	{
		// A dark heart and a halo with thorns, drops or tongues of flame all round it
		const bool bBlood = Look == EVaelProjectileLook::BloodGlob;
		const FLinearColor Heart = bBlood ? FLinearColor(0.09f, 0.0f, 0.005f) : FLinearColor(0.012f, 0.0f, 0.02f);
		const FLinearColor Glow = bBlood ? FLinearColor(0.6f, 0.02f, 0.03f) : SpellColor;

		LookShapes.Add(AddLookShape(CoreMaterial, Heart, bBlood ? 0.6f : 0.0f));
		LookShapes.Add(AddLookShape(GlowMaterial, Glow, 2.4f, 1.0f));
		for (int32 ThornIndex = 0; ThornIndex < BlobThorns; ++ThornIndex)
		{
			LookShapes.Add(Look == EVaelProjectileLook::BlackFire ? AddLookCone(GlowMaterial, Glow, 3.5f) : AddLookCone(CoreMaterial, Heart, 0.0f));
		}

		for (int32 PieceIndex = 0; PieceIndex < MarkShardLooseCount; ++PieceIndex)
		{
			LoosePieces.Add(AddLookShape(GlowMaterial, Glow, 5.0f, 0.0f, true));
			LoosePieceSizes.Add(Radius * FMath::FRandRange(0.08f, 0.18f) / (PlaceholderSphereRadius * 2.0f));
		}
		LooseLifetime = MarkShardLooseLifetime;
		LooseGravity = bBlood ? 700.0f : MarkShardRise;
		LooseDrag = 2.0f;
		bLooseFlicker = true;

		AddLookLight(Glow, 2.5f);
	}
	else if (Look == EVaelProjectileLook::ThistleSeed)
	{
		// The seed head itself, tumbling in a small ball of flames that lick back; a glowing core stands in without the mesh
		LookShapes.Add(LookMesh != nullptr ? AddLookShape(CoreMaterial, SpellColor, 0.0f, 0.0f, false, LookMesh) : AddLookShape(CoreMaterial, SpellColor, 4.0f));

		BallFlames = NewObject<UVaelFireComponent>(this);
		BallFlames->SetupAttachment(RootComponent);
		BallFlames->RegisterComponent();
		FVaelFireShape HeadFlames;
		HeadFlames.Radius = Radius * 0.7f;
		HeadFlames.Height = Radius * 1.3f;
		HeadFlames.Heat = 1.2f;
		HeadFlames.Smoke = 0.15f;
		HeadFlames.Tongues = 10;
		HeadFlames.bBall = true;
		HeadFlames.BallSpread = 0.3f;
		HeadFlames.bFloating = true;
		HeadFlames.bLight = false;
		BallFlames->Ignite(HeadFlames, 0.05f);

		TrailFlames = NewObject<UVaelFireComponent>(this);
		TrailFlames->SetupAttachment(RootComponent);
		TrailFlames->RegisterComponent();
		FVaelFireShape Flames;
		Flames.Radius = Radius * 0.3f;
		Flames.Height = Radius * 1.6f;
		Flames.Heat = 1.15f;
		Flames.Smoke = 0.3f;
		Flames.Speed = 2.4f;
		Flames.Tongues = 5;
		Flames.bFloating = true;
		Flames.bLight = false;
		TrailFlames->Ignite(Flames, 0.05f);

		// Glowing thistledown that drifts up behind it; on a hit the same motes fly out as sparks
		for (int32 MoteIndex = 0; MoteIndex < 16; ++MoteIndex)
		{
			LoosePieces.Add(AddLookShape(GlowMaterial, FLinearColor(1.0f, 0.62f, 0.25f), 6.0f, 0.0f, true));
		}
		LooseSize = Radius * 0.18f / (PlaceholderSphereRadius * 2.0f);
		LooseLifetime = 0.9f;
		LooseGravity = -60.0f;
		LooseDrag = 2.5f;
		bLooseFlicker = true;

		AddLookLight(FLinearColor(1.0f, 0.45f, 0.12f), 7.0f);
	}
	else if (Look == EVaelProjectileLook::GrassDart)
	{
		// A blade of the Windhalm; a cone stands in without the mesh
		UStaticMeshComponent* Blade = LookMesh != nullptr ? AddLookShape(CoreMaterial, SpellColor, 0.0f, 0.0f, false, LookMesh) : AddLookCone(CoreMaterial, SpellColor, 1.5f);
		LookShapes.Add(Blade);
		const bool bBurning = Hit.Element == EVaelElement::Fire;

		// The streak of ash behind it, of embers when it burns
		if (UMaterialInterface* StreakMaterial = VaelAssets::LoadOptional(MagicSettings->StreakMaterial))
		{
			UMaterialInstanceDynamic* StreakLook = UMaterialInstanceDynamic::Create(StreakMaterial, this);
			if (bBurning)
			{
				StreakLook->SetVectorParameterValue(TEXT("Farbe"), FLinearColor(1.0f, 0.35f, 0.06f));
				StreakLook->SetScalarParameterValue(TEXT("Leuchten"), 6.0f);
			}
			ShotStreak = NewObject<UVaelWindStreaksComponent>(this);
			ShotStreak->SetupAttachment(RootComponent);
			ShotStreak->RegisterComponent();
			ShotStreak->Init(StreakLook);
			ShotStreakIndex = ShotStreak->AddStreak(GetActorLocation(), Radius * 1.4f, Radius * 30.0f);
		}

		// The air shimmers at its point
		if (UMaterialInterface* AirMaterial = VaelAssets::LoadOptional(MagicSettings->AirCardMaterial))
		{
			ShotShimmer = NewObject<UVaelCloudCardsComponent>(this);
			ShotShimmer->SetupAttachment(RootComponent);
			ShotShimmer->SetUsingAbsoluteLocation(true);
			ShotShimmer->SetUsingAbsoluteRotation(true);
			ShotShimmer->RegisterComponent();
			ShotShimmer->SetWorldTransform(FTransform::Identity);
			ShotShimmer->Init(AirMaterial);
			ShotShimmer->AddCard(GetActorLocation(), Radius * 5.0f, 0.45f);
		}

		if (bBurning)
		{
			TrailFlames = NewObject<UVaelFireComponent>(this);
			TrailFlames->SetupAttachment(RootComponent);
			TrailFlames->RegisterComponent();
			FVaelFireShape Flames;
			Flames.Radius = Radius * 0.25f;
			Flames.Height = Radius * 1.4f;
			Flames.Heat = 1.2f;
			Flames.Smoke = 0.1f;
			Flames.Speed = 2.6f;
			Flames.Tongues = 4;
			Flames.bFloating = true;
			Flames.bLight = false;
			TrailFlames->Ignite(Flames, 0.05f);
		}

		// Pollen glittering off it, or sparks when it burns
		for (int32 MoteIndex = 0; MoteIndex < 12; ++MoteIndex)
		{
			LoosePieces.Add(AddLookShape(GlowMaterial, bBurning ? FLinearColor(1.0f, 0.5f, 0.15f) : FLinearColor(0.95f, 0.9f, 0.55f), bBurning ? 6.0f : 3.0f, 0.0f, true));
		}
		LooseSize = Radius * 0.12f / (PlaceholderSphereRadius * 2.0f);
		LooseLifetime = 0.8f;
		LooseGravity = 120.0f;
		LooseDrag = 1.5f;
		bLooseFlicker = true;
	}
	else
	{
		return;
	}

	LooseVelocities.Init(FVector::ZeroVector, LoosePieces.Num());
	LooseAges.Init(-1.0f, LoosePieces.Num());

	Mesh->SetVisibility(false);
	SetActorTickEnabled(true);
	AnimateLook(0.0f);
}

void AVaelSpellProjectile::ShedPiece(const FVector& Location, const FVector& Velocity)
{
	if (LoosePieces.IsEmpty())
	{
		return;
	}

	LooseAges[NextLoosePiece] = 0.0f;
	LooseVelocities[NextLoosePiece] = Velocity;
	LoosePieces[NextLoosePiece]->SetWorldLocation(Location);
	LoosePieces[NextLoosePiece]->SetRelativeScale3D(FVector(LoosePieceSizes.IsValidIndex(NextLoosePiece) ? LoosePieceSizes[NextLoosePiece] : LooseSize));
	LoosePieces[NextLoosePiece]->SetVisibility(true);

	NextLoosePiece = (NextLoosePiece + 1) % LoosePieces.Num();
}

void AVaelSpellProjectile::AnimateLook(float DeltaSeconds)
{
	const float Time = GetWorld()->GetTimeSeconds();

	if (bFlightEnded)
	{
		// What is left of the spell plays out, then the projectile goes
		AfterglowTime += DeltaSeconds;
		if (AfterglowTime >= LooseLifetime)
		{
			Destroy();
			return;
		}

		if (Look == EVaelProjectileLook::WaterOrb)
		{
			AnimateWaterBurst();
		}
		else if (Look == EVaelProjectileLook::LavaBall)
		{
			AnimateLavaBurst();
		}
	}
	else
	{
		switch (Look)
		{
		case EVaelProjectileLook::Spark:
			AnimateSpark(Time, DeltaSeconds);
			break;

		case EVaelProjectileLook::WaterOrb:
			AnimateWaterOrb(Time);
			break;

		case EVaelProjectileLook::RockShard:
			AnimateRock(Time, DeltaSeconds);
			break;

		case EVaelProjectileLook::IceLance:
			AnimateIceLance(Time, DeltaSeconds);
			break;

		case EVaelProjectileLook::LavaBall:
			AnimateLavaBall(Time, DeltaSeconds);
			break;

		case EVaelProjectileLook::FireRoller:
			AnimateFireRoller(Time, DeltaSeconds);
			break;

		case EVaelProjectileLook::Spore:
		case EVaelProjectileLook::BloodGlob:
		case EVaelProjectileLook::BlackFire:
			AnimateNidBlob(Time, DeltaSeconds);
			break;

		case EVaelProjectileLook::MarkShard:
			AnimateMarkShard(Time, DeltaSeconds);
			break;

		case EVaelProjectileLook::TidalWave:
			AnimateTidalWave(Time, DeltaSeconds);
			break;

		case EVaelProjectileLook::Fireball:
			AnimateFireball(Time, DeltaSeconds);
			break;

		case EVaelProjectileLook::ThistleSeed:
			AnimateThistleSeed(Time, DeltaSeconds);
			break;

		case EVaelProjectileLook::GrassDart:
			AnimateGrassDart(Time, DeltaSeconds);
			break;

		default:
			break;
		}
	}

	// Loose pieces fall, slow down in the air and shrink as they die
	for (int32 PieceIndex = 0; PieceIndex < LoosePieces.Num(); ++PieceIndex)
	{
		if (LooseAges[PieceIndex] < 0.0f)
		{
			continue;
		}

		LooseAges[PieceIndex] += DeltaSeconds;
		if (LooseAges[PieceIndex] >= LooseLifetime)
		{
			LooseAges[PieceIndex] = -1.0f;
			LoosePieces[PieceIndex]->SetVisibility(false);
			continue;
		}

		LooseVelocities[PieceIndex].Z -= LooseGravity * DeltaSeconds;
		LooseVelocities[PieceIndex] *= FMath::Max(0.0f, 1.0f - LooseDrag * DeltaSeconds);

		const float Dying = 1.0f - LooseAges[PieceIndex] / LooseLifetime;
		const float Flicker = bLooseFlicker ? 0.8f + 0.4f * FMath::Sin(Time * 40.0f + PieceIndex * 2.7f) : 1.0f;

		// Sand and pebbles keep their size until they are nearly gone, embers and drops shrink all the way
		const float Size = LoosePieceSizes.IsValidIndex(PieceIndex) ? LoosePieceSizes[PieceIndex] : LooseSize;
		const float Shrink = bLooseTumble ? FMath::Min(1.0f, Dying * 4.0f) : Dying;

		LoosePieces[PieceIndex]->SetWorldLocation(LoosePieces[PieceIndex]->GetComponentLocation() + LooseVelocities[PieceIndex] * DeltaSeconds);
		LoosePieces[PieceIndex]->SetRelativeScale3D(FVector(Size * Shrink * Flicker));

		if (bLooseTumble)
		{
			LoosePieces[PieceIndex]->SetWorldRotation(FRotator(LooseAges[PieceIndex] * 620.0f + PieceIndex * 50.0f, LooseAges[PieceIndex] * 440.0f, 0.0f));
		}
	}
}

void AVaelSpellProjectile::AnimateRock(float Time, float DeltaSeconds)
{
	const float Radius = SpellRadius;
	const float MeshSize = bRealRock ? RockShardMeshSize : PlaceholderSphereRadius * 2.0f;
	const float Length = Radius * RockShardLengthShare;
	const float Thickness = Radius * RockShardThicknessShare;

	// The stone spins around its flight like a thrown spearhead; the rocks sit one before the other and get smaller towards the tip
	for (int32 PartIndex = 0; PartIndex < LookShapes.Num(); ++PartIndex)
	{
		const float Along = PartIndex / FMath::Max(LookShapes.Num() - 1.0f, 1.0f);
		const float Taper = FMath::Lerp(1.0f, 0.38f, Along);

		UStaticMeshComponent* Part = LookShapes[PartIndex];
		Part->SetRelativeLocation(FVector(Length * FMath::Lerp(-0.2f, 0.42f, Along), 0.0f, 0.0f));
		Part->SetRelativeRotation(FRotator(0.0f, 0.0f, Time * RockShardSpin + PartIndex * 47.0f));
		Part->SetRelativeScale3D(FVector(Length * FMath::Lerp(0.6f, 0.34f, Along), Thickness * Taper, Thickness * Taper) / MeshSize);
	}

	// Sand and pebbles come off the back and are left behind
	NextShedCountdown -= DeltaSeconds;
	if (NextShedCountdown <= 0.0f)
	{
		NextShedCountdown = RockShardShedInterval * FMath::FRandRange(0.6f, 1.5f);

		const FVector Forward = GetActorForwardVector();
		ShedPiece(GetActorLocation() - Forward * Radius * FMath::FRandRange(0.3f, 1.0f) + FMath::VRand() * Radius * 0.25f,
			Forward * Movement->Velocity.Size() * 0.06f + FMath::VRand() * FMath::FRandRange(40.0f, 130.0f));
	}
}

void AVaelSpellProjectile::AnimateIceLance(float Time, float DeltaSeconds)
{
	const float Radius = SpellRadius;
	const float Length = Radius * IceLanceLengthShare;
	const float Thickness = Radius * IceLanceThicknessShare;
	const float Middle = -0.1f * Length;

	// The long point leads, the short one trails
	PlaceCone(LookShapes[0], FVector(Middle, 0.0f, 0.0f), FVector::ForwardVector, Length * 0.6f, Thickness);
	PlaceCone(LookShapes[1], FVector(Middle, 0.0f, 0.0f), FVector::BackwardVector, Length * 0.4f, Thickness);

	// The side spikes turn around the lance as it spins on its flight
	for (int32 SpikeIndex = 0; SpikeIndex < IceLanceSpikes; ++SpikeIndex)
	{
		const float Around = Time * 2.0f + SpikeIndex * UE_TWO_PI / IceLanceSpikes;
		const FVector Out = FVector(-0.55f, FMath::Cos(Around) * 0.85f, FMath::Sin(Around) * 0.85f).GetSafeNormal();
		const FVector Base(Middle - Length * (0.05f + 0.08f * SpikeIndex), Out.Y * Thickness * 0.25f, Out.Z * Thickness * 0.25f);

		PlaceCone(LookShapes[2 + SpikeIndex], Base, Out, Length * (0.3f - 0.04f * SpikeIndex), Thickness * 0.45f);
	}

	UStaticMeshComponent* Sheen = LookShapes[2 + IceLanceSpikes];
	Sheen->SetRelativeLocation(FVector(Length * 0.02f, 0.0f, 0.0f));
	Sheen->SetRelativeScale3D(FVector(Length * 1.05f, Thickness * 1.5f, Thickness * 1.5f) / (PlaceholderSphereRadius * 2.0f));

	// Frost crumbles off the back and glitters as it sinks
	NextShedCountdown -= DeltaSeconds;
	if (NextShedCountdown <= 0.0f)
	{
		NextShedCountdown = IceLanceShedInterval * FMath::FRandRange(0.6f, 1.5f);

		const FVector Forward = GetActorForwardVector();
		ShedPiece(GetActorLocation() - Forward * Radius * FMath::FRandRange(0.5f, 2.0f) + FMath::VRand() * Thickness * 0.4f,
			Forward * Movement->Velocity.Size() * 0.05f + FMath::VRand() * FMath::FRandRange(30.0f, 110.0f));
	}
}

void AVaelSpellProjectile::AnimateLavaBall(float Time, float DeltaSeconds)
{
	const float Radius = SpellRadius;
	const float CoreSize = Radius * 2.0f * LavaCoreShare / (PlaceholderSphereRadius * 2.0f);
	const float Pulse = FMath::PerlinNoise1D(Time * 6.0f);

	LookShapes[0]->SetRelativeScale3D(FVector(CoreSize * (1.0f + 0.05f * Pulse)));
	LookShapes[1]->SetRelativeScale3D(FVector(CoreSize * 1.45f * (1.0f + 0.1f * Pulse)));

	// The plates of crust roll forward over the core like a boulder, the glow shows between them
	static const FVector PlateDirections[] = { FVector(1.0f, 1.0f, 1.0f), FVector(1.0f, -1.0f, -1.0f), FVector(-1.0f, 1.0f, -1.0f), FVector(-1.0f, -1.0f, 1.0f) };

	const FQuat Roll(FVector::RightVector, Time * LavaRoll);
	const float PlateScale = Radius * LavaCrustShare / (bRealRock ? RockShardMeshSize : PlaceholderSphereRadius * 2.0f);

	for (int32 PlateIndex = 0; PlateIndex < LavaCrustPlates; ++PlateIndex)
	{
		UStaticMeshComponent* Plate = LookShapes[2 + PlateIndex];
		Plate->SetRelativeLocation(Roll.RotateVector(PlateDirections[PlateIndex % UE_ARRAY_COUNT(PlateDirections)].GetSafeNormal()) * Radius * 0.5f);
		Plate->SetRelativeRotation((Roll * FQuat(FRotator(PlateIndex * 70.0f, PlateIndex * 110.0f, 0.0f))).Rotator());
		Plate->SetRelativeScale3D(FVector(1.0f, 0.9f, 0.6f) * PlateScale);
	}

	LookLight->SetIntensity(LookLightIntensity * (1.0f + 0.25f * Pulse));

	// Lava drips from the underside, now and then a bit of crust breaks off
	NextShedCountdown -= DeltaSeconds;
	if (NextShedCountdown <= 0.0f)
	{
		NextShedCountdown = LavaShedInterval * FMath::FRandRange(0.6f, 1.5f);

		ShedPiece(GetActorLocation() + FVector(0.0f, 0.0f, -Radius * 0.6f) + FMath::VRand() * Radius * 0.3f,
			GetActorForwardVector() * Movement->Velocity.Size() * 0.1f + FMath::VRand() * 60.0f - FVector(0.0f, 0.0f, 50.0f));
	}
}

void AVaelSpellProjectile::AnimateLavaBurst()
{
	if (!bBurst)
	{
		return;
	}

	// The flat ring of heat races out to the edge of the explosion and fades, the flash dies a little later
	const float Progress = FMath::Clamp(AfterglowTime / LavaBurstRingTime, 0.0f, 1.0f);
	const float Reach = 1.0f - FMath::Square(1.0f - Progress);
	const float StartSize = SpellRadius * 2.0f * LavaCoreShare;
	const float EndSize = FMath::Max(ExplosionRadius * 2.0f, StartSize);

	UStaticMeshComponent* Ring = LookShapes.Last();
	Ring->SetRelativeScale3D(FVector(1.0f, 1.0f, 0.18f) * FMath::Lerp(StartSize, EndSize, Reach) / (PlaceholderSphereRadius * 2.0f));
	Ring->SetVisibility(Progress < 1.0f);

	if (BurstMaterial != nullptr)
	{
		BurstMaterial->SetScalarParameterValue(LookGlowParameter, LavaBurstGlow * (1.0f - Progress));
	}

	LookLight->SetIntensity(LookLightIntensity * LavaBurstFlash * FMath::Max(0.0f, 1.0f - AfterglowTime / 0.35f));
}

void AVaelSpellProjectile::AnimateFireRoller(float Time, float DeltaSeconds)
{
	// The drum of flame (AVaelFireRoller) follows the flight on its own; the light flickers with it
	LookLight->SetIntensity(LookLightIntensity * (0.8f + 0.3f * FMath::PerlinNoise1D(Time * 11.0f)));
}

void AVaelSpellProjectile::AnimateNidBlob(float Time, float DeltaSeconds)
{
	const float Radius = SpellRadius;
	const bool bBlood = Look == EVaelProjectileLook::BloodGlob;
	const bool bFlame = Look == EVaelProjectileLook::BlackFire;

	// Blood wobbles like a drop, the others breathe
	const FVector Wobble(1.0f + 0.14f * FMath::Sin(Time * 15.0f), 1.0f + 0.14f * FMath::Sin(Time * 15.0f + 2.1f), 1.0f + 0.14f * FMath::Sin(Time * 15.0f + 4.2f));
	const float Throb = 1.0f + 0.1f * FMath::PerlinNoise1D(Time * 13.0f);
	const FVector Shape = (bBlood ? Wobble : FVector(Throb)) * Radius * 2.0f / (PlaceholderSphereRadius * 2.0f);
	LookShapes[0]->SetRelativeScale3D(Shape * 0.8f);
	LookShapes[1]->SetRelativeScale3D(Shape * 1.05f);

	// Thorns evenly over the ball, turning; flames lick outward and away from the flight
	const FQuat Spin(FVector(0.3f, 0.5f, 0.8f).GetSafeNormal(), Time * (bFlame ? 1.0f : 4.0f));
	for (int32 ThornIndex = 0; ThornIndex < BlobThorns; ++ThornIndex)
	{
		const float Height = 1.0f - 2.0f * (ThornIndex + 0.5f) / BlobThorns;
		const float Around = ThornIndex * 2.39996f;
		const float Across = FMath::Sqrt(1.0f - Height * Height);
		FVector Direction = Spin.RotateVector(FVector(FMath::Cos(Around) * Across, FMath::Sin(Around) * Across, Height));
		const float Flicker = FMath::PerlinNoise1D(Time * 9.0f + ThornIndex * 3.3f);
		if (bFlame)
		{
			Direction = (Direction - FVector::ForwardVector * 0.9f).GetSafeNormal();
		}
		const float Length = Radius * (bFlame ? 1.8f + 1.4f * Flicker : bBlood ? 0.4f + 0.5f * Flicker : 1.2f);
		PlaceCone(LookShapes[2 + ThornIndex], Direction * Radius * 0.6f, Direction, FMath::Max(Length, 1.0f), Radius * (bFlame ? 0.55f : 0.3f));
	}

	NextShedCountdown -= DeltaSeconds;
	if (NextShedCountdown <= 0.0f)
	{
		NextShedCountdown = MarkShardShedInterval * FMath::FRandRange(0.8f, 1.8f);
		ShedPiece(GetActorLocation() + FMath::VRand() * Radius * 0.6f, Movement->Velocity * 0.05f + FMath::VRand() * FMath::FRandRange(40.0f, 140.0f));
	}

	LookLight->SetIntensity(LookLightIntensity * Throb);
}

void AVaelSpellProjectile::AnimateMarkShard(float Time, float DeltaSeconds)
{
	const float Radius = SpellRadius;
	const float Length = Radius * MarkShardLengthShare;
	const float Thickness = Radius * MarkShardThicknessShare;

	// Restless: a fast twitch and now and then a jolt that flares the edge
	const float Twitch = FMath::PerlinNoise1D(Time * 23.0f);
	const float Jolt = FMath::Min(1.0f, FMath::Square(FMath::PerlinNoise1D(Time * 9.0f + 3.7f)) * 4.0f);

	// The points sit askew, the spur sticks out to the side
	const FVector Middle(-0.05f * Length, 0.0f, 0.0f);
	PlaceCone(LookShapes[0], Middle, FVector(1.0f, 0.07f + 0.05f * Twitch, 0.04f).GetSafeNormal(), Length * 0.65f, Thickness);
	PlaceCone(LookShapes[1], Middle, FVector(-1.0f, -0.12f, 0.06f).GetSafeNormal(), Length * 0.35f, Thickness * 0.9f);
	PlaceCone(LookShapes[2], FVector(0.1f * Length, Thickness * 0.2f, 0.0f), FVector(0.6f, 0.8f, -0.1f).GetSafeNormal(), Length * 0.22f, Thickness * 0.5f);

	UStaticMeshComponent* EdgeShape = LookShapes[3];
	EdgeShape->SetRelativeScale3D(FVector(Length * 1.1f, Thickness * 1.9f, Thickness * 1.9f) / (PlaceholderSphereRadius * 2.0f) * (1.0f + 0.12f * Twitch));
	if (UMaterialInstanceDynamic* EdgeMaterial = Cast<UMaterialInstanceDynamic>(EdgeShape->GetMaterial(0)))
	{
		EdgeMaterial->SetScalarParameterValue(LookGlowParameter, 2.5f * (0.6f + 0.8f * Jolt));
	}

	// The veins of light jerk from side to side behind the splinter
	for (int32 VeinIndex = 0; VeinIndex < MarkShardVeins; ++VeinIndex)
	{
		UStaticMeshComponent* Vein = LookShapes[4 + VeinIndex];
		Vein->SetRelativeLocation(FVector(-Length * (0.55f + 0.35f * VeinIndex),
			FMath::PerlinNoise1D(Time * 30.0f + VeinIndex * 5.0f) * Thickness * 0.8f,
			FMath::PerlinNoise1D(Time * 27.0f + VeinIndex * 9.0f) * Thickness * 0.8f));
		Vein->SetRelativeScale3D(FVector(Length * 0.5f, Thickness * 0.18f, Thickness * 0.18f) / (PlaceholderSphereRadius * 2.0f));
	}

	LookLight->SetIntensity(LookLightIntensity * (0.5f + Jolt));

	// Motes and splinters drift off the back and rise
	NextShedCountdown -= DeltaSeconds;
	if (NextShedCountdown <= 0.0f)
	{
		NextShedCountdown = MarkShardShedInterval * FMath::FRandRange(0.6f, 1.5f);

		const FVector Forward = GetActorForwardVector();
		ShedPiece(GetActorLocation() - Forward * Radius * FMath::FRandRange(0.5f, 2.0f) + FMath::VRand() * Thickness * 0.5f,
			Forward * Movement->Velocity.Size() * 0.04f + FMath::VRand() * FMath::FRandRange(40.0f, 120.0f));
	}
}

void AVaelSpellProjectile::ShedOnPierce(const FVector& Location)
{
	if (Look != EVaelProjectileLook::IceLance && Look != EVaelProjectileLook::MarkShard)
	{
		return;
	}

	// Splinters burst off where the point goes through
	for (int32 SplinterIndex = 0; SplinterIndex < IceLancePierceSplinters; ++SplinterIndex)
	{
		ShedPiece(Location, FMath::VRand() * FMath::FRandRange(0.4f, 1.0f) * IceLanceShatterSpeed * 0.6f + FVector(0.0f, 0.0f, 100.0f));
	}
}

void AVaelSpellProjectile::AnimateSpark(float Time, float DeltaSeconds)
{
	const float Radius = SpellRadius;
	const float Flicker = FMath::PerlinNoise1D(Time * 14.0f);

	// It leaves the hand slower and speeds up over its first moments; the flames behind it grow with the speed
	const float SpeedShare = FMath::Lerp(0.6f, 1.0f, FMath::SmoothStep(0.0f, 0.28f, GetGameTimeSinceCreation()));
	const FVector Forward = GetActorForwardVector();
	if (!bFlightEnded && Movement->MaxSpeed > 0.0f)
	{
		Movement->Velocity = Forward * Movement->MaxSpeed * SpeedShare;
	}

	// The arrowhead of a bow's arrow: a broad, flat, short blade (a cone of 100 cm with a base of 100 cm, pressed flat),
	// its point along the flight, the hot core flickering inside, a burning stub of shaft behind it
	const float Length = Radius * 1.25f / 100.0f;
	const float Width = Radius * 0.95f / 100.0f;
	const float Flat = 0.32f;
	// (turned to point forward, the cone's own X stands upright: thin there, so the iso camera sees the broad blade from above)
	LookShapes[0]->SetRelativeScale3D(FVector(Width * 0.5f * Flat, Width * 0.5f, Length * 0.7f) * (1.0f + 0.12f * Flicker));
	LookShapes[0]->SetRelativeLocation(FVector(Radius * 0.2f, 0.0f, 0.0f));
	LookShapes[1]->SetRelativeScale3D(FVector(Width * Flat, Width, Length) * (1.0f - 0.06f * Flicker));
	if (LookShapes.IsValidIndex(2))
	{
		LookShapes[2]->SetRelativeScale3D(FVector(Radius * 1.6f, Radius * 0.16f, Radius * 0.16f) / (PlaceholderSphereRadius * 2.0f));
		LookShapes[2]->SetRelativeLocation(FVector(-Radius * 0.85f, 0.0f, 0.0f));
	}

	// Flames lick backwards (and a little up), longer and wilder the faster it flies
	if (TrailFlames != nullptr)
	{
		TrailFlames->SetFlowDirection(-Forward + FVector(0.0f, 0.0f, 0.25f));
		TrailFlames->SetSizeScale(0.55f + 0.65f * SpeedShare + 0.08f * Flicker);
	}

	LookLight->SetIntensity(LookLightIntensity * (1.0f + 0.3f * Flicker));

	// Small sparks fly out of it: they leave it sideways, keep a little of the flight speed and fall
	NextShedCountdown -= DeltaSeconds;
	if (NextShedCountdown <= 0.0f)
	{
		NextShedCountdown = SparkEmberInterval * FMath::FRandRange(0.6f, 1.5f);
		ShedPiece(GetActorLocation() - Forward * Radius * FMath::FRandRange(0.2f, 1.6f),
			Forward * Movement->Velocity.Size() * SparkEmberForwardShare + FMath::VRand() * SparkEmberSpread * FMath::FRandRange(0.4f, 1.0f) + FVector(0.0f, 0.0f, 60.0f));
	}
}

void AVaelSpellProjectile::AnimateThistleSeed(float Time, float DeltaSeconds)
{
	const float Radius = SpellRadius;
	const FVector Forward = GetActorForwardVector();
	const float Flicker = FMath::PerlinNoise1D(Time * 12.0f);

	// The seed head tumbles; the head of the Glutdistel is 10 cm across
	UStaticMeshComponent* Head = LookShapes[0];
	const float Size = Radius * 1.8f / (LookMesh != nullptr ? 10.0f : PlaceholderSphereRadius * 2.0f);
	Head->SetRelativeScale3D(FVector(Size * (1.0f + 0.06f * Flicker)));
	Head->SetRelativeRotation(FRotator(Time * 380.0f, Time * 240.0f, Time * 150.0f));

	if (TrailFlames != nullptr)
	{
		TrailFlames->SetFlowDirection(-Forward + FVector(0.0f, 0.0f, 0.3f));
	}
	LookLight->SetIntensity(LookLightIntensity * (1.0f + 0.3f * Flicker));

	// Thistledown comes off it and drifts up, glowing out
	NextShedCountdown -= DeltaSeconds;
	if (NextShedCountdown <= 0.0f)
	{
		NextShedCountdown = 0.06f * FMath::FRandRange(0.6f, 1.5f);
		ShedPiece(GetActorLocation() - Forward * Radius * FMath::FRandRange(0.3f, 1.2f), FMath::VRand() * 50.0f + FVector(0.0f, 0.0f, 30.0f));
	}
}

void AVaelSpellProjectile::AnimateGrassDart(float Time, float DeltaSeconds)
{
	const float Radius = SpellRadius;
	const FVector Forward = GetActorForwardVector();
	const float Length = Radius * 5.5f;

	// The blade points along the flight (the stalk stands on its own +Z, 100 cm long) and turns round it like a dart
	UStaticMeshComponent* Blade = LookShapes[0];
	const FQuat Spin(FVector::XAxisVector, FMath::DegreesToRadians(Time * 720.0f));
	if (LookMesh != nullptr)
	{
		Blade->SetRelativeRotation(Spin * FRotator(-90.0f, 0.0f, 0.0f).Quaternion());
		Blade->SetRelativeScale3D(FVector(0.7f, 0.7f, Length / 100.0f));
		Blade->SetRelativeLocation(FVector(-Length * 0.6f, 0.0f, 0.0f));
	}
	else
	{
		PlaceCone(Blade, FVector(-Length * 0.6f, 0.0f, 0.0f), FVector::XAxisVector, Length, Radius * 0.4f);
	}

	// The streak follows its tail, the shimmer sits at its point
	const FVector Here = GetActorLocation();
	if (ShotStreak != nullptr && ShotStreakIndex != INDEX_NONE)
	{
		ShotStreak->MoveHead(ShotStreakIndex, Here - Forward * Length * 0.5f, 1.0f);
		ShotStreak->Commit();
	}
	if (ShotShimmer != nullptr)
	{
		ShotShimmer->SetCard(0, Here + Forward * Length * 0.3f, Radius * 5.0f, 0.45f);
		ShotShimmer->Commit();
	}
	if (TrailFlames != nullptr)
	{
		TrailFlames->SetFlowDirection(-Forward);
	}

	// Pollen glitters off it
	NextShedCountdown -= DeltaSeconds;
	if (NextShedCountdown <= 0.0f)
	{
		NextShedCountdown = 0.07f * FMath::FRandRange(0.6f, 1.5f);
		ShedPiece(Here - Forward * Length * FMath::FRandRange(0.1f, 0.6f), FMath::VRand() * 40.0f + Forward * Movement->Velocity.Size() * 0.05f);
	}
}

void AVaelSpellProjectile::AnimateWaterOrb(float Time)
{
	const float Radius = SpellRadius;
	const float Size = Radius * WaterOrbSizeShare / PlaceholderSphereRadius;

	// Round, with a slow wobble: the ball swells a little along one axis while it shrinks along the others
	const float Wave = Time * 7.0f;
	const FVector Wobble(1.0f + WaterOrbWobble * FMath::Sin(Wave), 1.0f + WaterOrbWobble * FMath::Sin(Wave + 2.1f), 1.0f + WaterOrbWobble * FMath::Sin(Wave + 4.2f));

	LookShapes[0]->SetRelativeScale3D(Wobble * Size);
	LookShapes[1]->SetRelativeScale3D(Wobble * Size * 1.12f);

	// Two drops are dragged along behind and swing below the path of the ball
	for (int32 DropIndex = 0; DropIndex < 2; ++DropIndex)
	{
		const float Swing = FMath::Sin(Time * 9.0f + DropIndex * 2.4f);

		UStaticMeshComponent* Drop = LookShapes[2 + DropIndex];
		Drop->SetRelativeLocation(FVector(-Radius * (1.05f + 0.55f * DropIndex), Swing * Radius * 0.12f, -Radius * (0.15f + 0.2f * DropIndex)));
		Drop->SetRelativeScale3D(FVector(1.25f, 0.85f, 0.85f) * Size * (0.26f - 0.08f * DropIndex) * (1.0f + 0.15f * Swing));
	}

	LookLight->SetIntensity(LookLightIntensity * (1.0f + 0.1f * FMath::Sin(Wave)));
}

float AVaelSpellProjectile::GetFootHeight() const
{
	const FVector Center = GetActorLocation();

	FHitResult GroundHit;
	return VaelGround::TraceGround(GetWorld(), Center, Center - FVector(0.0f, 0.0f, 400.0f), GroundHit, this) ? GroundHit.Location.Z - Center.Z : -90.0f;
}

void AVaelSpellProjectile::AnimateTidalWave(float Time, float DeltaSeconds)
{
	// The real wave moves and sprays on its own
	if (RealWave.IsValid())
	{
		return;
	}

	const float Radius = SpellRadius;
	const float Unit = PlaceholderSphereRadius * 2.0f;
	const float Foot = GetFootHeight();
	const float SegmentWidth = 2.0f * Radius / TidalSegments;

	// The crest stands on the ground across the flight, highest and furthest ahead in the middle, and rolls along its length
	for (int32 SegmentIndex = 0; SegmentIndex < TidalSegments; ++SegmentIndex)
	{
		const float Across = SegmentIndex / (TidalSegments - 1.0f) * 2.0f - 1.0f;
		const float Roll = FMath::Sin(Time * 9.0f + SegmentIndex * 0.9f);
		const float Height = Radius * TidalHeightShare * (1.0f - 0.4f * Across * Across) * (1.0f + 0.07f * Roll);
		const float Ahead = -Radius * TidalSweepShare * Across * Across;
		const float Side = Across * Radius * 0.9f;

		UStaticMeshComponent* Body = LookShapes[SegmentIndex];
		Body->SetRelativeLocation(FVector(Ahead, Side, Foot + Height * 0.5f));
		Body->SetRelativeScale3D(FVector(Radius * TidalThicknessShare, SegmentWidth * 1.7f, Height) / Unit);

		// The foam leans over the front of the wall, about to break
		UStaticMeshComponent* Crest = LookShapes[TidalSegments + SegmentIndex];
		Crest->SetRelativeLocation(FVector(Ahead + Radius * 0.2f, Side, Foot + Height * 0.95f));
		Crest->SetRelativeScale3D(FVector(Radius * 0.42f, SegmentWidth * 1.5f, Height * 0.3f * (1.0f + 0.2f * Roll)) / Unit);
	}

	// The wall of the water kit rolls as one piece
	if (bKitWaterWave)
	{
		const float Roll = FMath::Sin(Time * 9.0f);
		const float Height = Radius * TidalHeightShare * (1.0f + 0.07f * Roll);
		LookShapes[0]->SetRelativeLocation(FVector(0.0f, 0.0f, Foot));
		LookShapes[0]->SetRelativeRotation(FRotator::ZeroRotator);
		LookShapes[0]->SetRelativeScale3D(FVector(Radius * (1.0f + 0.05f * Roll), Radius, Height) / 100.0f);
	}

	UStaticMeshComponent* Sheen = LookShapes[TidalSegments * 2];
	Sheen->SetRelativeLocation(FVector(Radius * 0.1f, 0.0f, Foot + Radius * TidalHeightShare * 0.45f));
	Sheen->SetRelativeScale3D(FVector(Radius * 0.75f, Radius * 2.1f, Radius * TidalHeightShare) / Unit);

	LookLight->SetRelativeLocation(FVector(Radius * 0.3f, 0.0f, Foot + Radius * 0.5f));
	LookLight->SetIntensity(LookLightIntensity * (1.0f + 0.15f * FMath::Sin(Time * 9.0f)));

	const FVector Center = GetActorLocation();
	const FVector Forward = GetActorForwardVector();
	const FVector Right = GetActorRightVector();
	const float Speed = Movement->Velocity.Size();

	// Spray flies off the crest: up and back, a little to the sides
	NextShedCountdown -= DeltaSeconds;
	if (NextShedCountdown <= 0.0f)
	{
		NextShedCountdown = TidalShedInterval * FMath::FRandRange(0.6f, 1.5f);

		const float Across = FMath::FRandRange(-1.0f, 1.0f);
		const float Height = Radius * TidalHeightShare * (1.0f - 0.4f * Across * Across);

		ShedPiece(Center + Right * Across * Radius * 0.9f + FVector(0.0f, 0.0f, Foot + Height),
			Forward * Speed * FMath::FRandRange(0.35f, 0.7f) + Right * FMath::FRandRange(-120.0f, 120.0f) + FVector(0.0f, 0.0f, FMath::FRandRange(180.0f, 420.0f)));
	}

	// And it splashes along its foot where it has just passed
	NextSplashCountdown -= DeltaSeconds;
	if (NextSplashCountdown <= 0.0f)
	{
		NextSplashCountdown = TidalSplashInterval;

		if (UNiagaraSystem* Splash = VaelAssets::LoadOptional(UVaelMagicSettings::Get()->SplashEffect))
		{
			VaelEffects::SpawnAt(this, Splash, Center + Right * FMath::FRandRange(-0.85f, 0.85f) * Radius - Forward * Radius * 0.3f + FVector(0.0f, 0.0f, Foot + 15.0f), FRotator::ZeroRotator, SpellColor, Radius);
		}
	}
}

void AVaelSpellProjectile::AnimateWaterBurst()
{
	if (!bBurst)
	{
		return;
	}

	// The ring of spray shoots outwards and fades, the flash of light dies with it
	const float Progress = FMath::Clamp(AfterglowTime / WaterBurstRingTime, 0.0f, 1.0f);
	const float Reach = 1.0f - FMath::Square(1.0f - Progress);
	const float Size = SpellRadius * WaterOrbSizeShare / PlaceholderSphereRadius;

	UStaticMeshComponent* Ring = LookShapes.Last();
	Ring->SetRelativeScale3D(FVector(Size * (1.0f + WaterBurstRingGrowth * Reach)));
	Ring->SetVisibility(Progress < 1.0f);

	if (BurstMaterial != nullptr)
	{
		BurstMaterial->SetScalarParameterValue(LookGlowParameter, WaterBurstGlow * (1.0f - Progress));
	}

	LookLight->SetIntensity(LookLightIntensity * WaterBurstFlash * (1.0f - Progress));
}

void AVaelSpellProjectile::BeginAfterglow(bool bHitSomething)
{
	bFlightEnded = true;
	AfterglowTime = 0.0f;

	// The projectile stays where it ended and can't hit anything any more
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitArea->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Movement->StopMovementImmediately();
	Movement->Deactivate();
	SetLifeSpan(0.0f);

	const FVector Center = GetActorLocation();
	const float Radius = SpellRadius;

	for (UStaticMeshComponent* Shape : LookShapes)
	{
		Shape->SetVisibility(false);
	}

	if (Look == EVaelProjectileLook::Spark || Look == EVaelProjectileLook::Fireball)
	{
		// The embers already in the air glow out; a hit throws a last handful in all directions
		LookLight->SetVisibility(false);

		for (int32 EmberIndex = 0; bHitSomething && EmberIndex < SparkImpactEmbers; ++EmberIndex)
		{
			ShedPiece(Center, FMath::VRand() * SparkEmberSpread * FMath::FRandRange(1.2f, 2.6f) + FVector(0.0f, 0.0f, 140.0f));
		}
	}
	else if (Look == EVaelProjectileLook::ThistleSeed)
	{
		// The seed bursts: its thorns and glowing down fly out as sparks
		LookLight->SetVisibility(false);
		for (int32 MoteIndex = 0; bHitSomething && MoteIndex < 10; ++MoteIndex)
		{
			ShedPiece(Center, FMath::VRand() * FMath::FRandRange(200.0f, 420.0f) + FVector(0.0f, 0.0f, 150.0f));
		}
	}
	else if (Look == EVaelProjectileLook::GrassDart)
	{
		// The streak and the shimmer fade where it ends; on a hit a small ring of wind and a puff of pollen
		if (ShotStreak != nullptr && ShotStreakIndex != INDEX_NONE)
		{
			ShotStreak->MoveHead(ShotStreakIndex, Center, 0.0f);
			ShotStreak->Commit();
		}
		if (ShotShimmer != nullptr)
		{
			ShotShimmer->SetCard(0, Center, Radius * 5.0f, 0.0f);
			ShotShimmer->Commit();
		}
		if (bHitSomething)
		{
			AVaelAirBlast::SpawnBlast(GetInstigator(), Center, GetActorForwardVector(), Radius * 16.0f, 180.0f);
			for (int32 MoteIndex = 0; MoteIndex < 8; ++MoteIndex)
			{
				ShedPiece(Center, FMath::VRand() * FMath::FRandRange(80.0f, 200.0f) + FVector(0.0f, 0.0f, 60.0f));
			}
		}
	}
	else if (Look == EVaelProjectileLook::TidalWave)
	{
		// The wave breaks and falls apart: its water is thrown on ahead and up along its whole width
		LookLight->SetVisibility(false);

		if (AVaelWaterWave* Wave = RealWave.Get())
		{
			Wave->Crash();
			RealWave.Reset();
			return;
		}

		const FVector Forward = GetActorForwardVector();
		const FVector Right = GetActorRightVector();
		const float Foot = GetFootHeight();
		UNiagaraSystem* Splash = VaelAssets::LoadOptional(UVaelMagicSettings::Get()->SplashEffect);

		for (int32 DropIndex = 0; DropIndex < LoosePieces.Num(); ++DropIndex)
		{
			const float Across = FMath::FRandRange(-1.0f, 1.0f);
			const FVector Place = Center + Right * Across * Radius * 0.9f + FVector(0.0f, 0.0f, Foot + Radius * FMath::FRandRange(0.1f, TidalHeightShare));

			ShedPiece(Place, Forward * FMath::FRandRange(200.0f, 520.0f) + Right * FMath::FRandRange(-160.0f, 160.0f) + FVector(0.0f, 0.0f, FMath::FRandRange(120.0f, 380.0f)));

			if (Splash != nullptr && DropIndex % 6 == 0)
			{
				VaelEffects::SpawnAt(this, Splash, Center + Right * Across * Radius * 0.9f + FVector(0.0f, 0.0f, Foot + 15.0f), FRotator::ZeroRotator, SpellColor, Radius);
			}
		}
	}
	else if (Look == EVaelProjectileLook::WaterOrb)
	{
		// The ball bursts under pressure: drops shoot out all around and upwards, a ring of spray races after them.
		// A ball that just runs out in the air only falls apart.
		const int32 NumDrops = bHitSomething ? LoosePieces.Num() : LoosePieces.Num() / 4;
		const float Pressure = bHitSomething ? 1.0f : 0.2f;

		for (int32 DropIndex = 0; DropIndex < NumDrops; ++DropIndex)
		{
			FVector Direction = FMath::VRand();
			Direction.Z = FMath::Abs(Direction.Z) * 0.7f;
			Direction.Normalize();

			ShedPiece(Center + Direction * Radius * 0.4f, Direction * FMath::FRandRange(WaterBurstSpeed * 0.55f, WaterBurstSpeed) * Pressure + FVector(0.0f, 0.0f, 160.0f * Pressure));
		}

		bBurst = bHitSomething;

		if (bHitSomething)
		{
			LookShapes.Last()->SetVisibility(true);
			UVaelHitFeedbackSubsystem::Shake(this, WaterBurstShake);
		}
		else
		{
			LookLight->SetVisibility(false);
		}
	}
	else if (Look == EVaelProjectileLook::RockShard)
	{
		// The stone shatters on what it hits: splinters and sand fly off all around and drop heavily
		const int32 NumPieces = bHitSomething ? LoosePieces.Num() : LoosePieces.Num() / 4;

		for (int32 PieceIndex = 0; PieceIndex < NumPieces; ++PieceIndex)
		{
			FVector Direction = FMath::VRand();
			Direction.Z = FMath::Abs(Direction.Z) * 0.6f;
			Direction.Normalize();

			ShedPiece(Center + Direction * Radius * 0.3f, Direction * FMath::FRandRange(RockShardShatterSpeed * 0.4f, RockShardShatterSpeed) * (bHitSomething ? 1.0f : 0.3f) + FVector(0.0f, 0.0f, 120.0f));
		}

		if (bHitSomething)
		{
			UVaelHitFeedbackSubsystem::Shake(this, RockShardShake);
		}
	}
	else if (Look == EVaelProjectileLook::IceLance || Look == EVaelProjectileLook::MarkShard)
	{
		// The crystal breaks into splinters; ice sinks glittering, the Mark rises
		const bool bIce = Look == EVaelProjectileLook::IceLance;
		const int32 NumPieces = bHitSomething ? LoosePieces.Num() : LoosePieces.Num() / 4;
		const float Speed = bIce ? IceLanceShatterSpeed : MarkShardShatterSpeed;

		LookLight->SetVisibility(false);

		for (int32 PieceIndex = 0; PieceIndex < NumPieces; ++PieceIndex)
		{
			FVector Direction = FMath::VRand();
			Direction.Z = FMath::Abs(Direction.Z) * 0.6f;
			Direction.Normalize();

			ShedPiece(Center + Direction * Radius * 0.3f, Direction * FMath::FRandRange(Speed * 0.4f, Speed) * (bHitSomething ? 1.0f : 0.3f) + FVector(0.0f, 0.0f, bIce ? 120.0f : 0.0f));
		}

		if (bHitSomething && bIce)
		{
			UVaelHitFeedbackSubsystem::Shake(this, IceLanceShake);
		}
	}
	else if (Look == EVaelProjectileLook::LavaBall)
	{
		// The ball bursts: lava and crust splash out all around, the ring of heat races along the ground. One that just runs out only crumbles.
		const bool bSplash = bHitSomething || ExplosionRadius > 0.0f;
		const int32 NumPieces = bSplash ? LoosePieces.Num() : LoosePieces.Num() / 4;

		for (int32 PieceIndex = 0; PieceIndex < NumPieces; ++PieceIndex)
		{
			FVector Direction = FMath::VRand();
			Direction.Z = FMath::Abs(Direction.Z) * 0.8f;
			Direction.Normalize();

			ShedPiece(Center + Direction * Radius * 0.4f, Direction * FMath::FRandRange(LavaBurstSpeed * 0.4f, LavaBurstSpeed) * (bSplash ? 1.0f : 0.25f) + FVector(0.0f, 0.0f, bSplash ? 250.0f : 0.0f));
		}

		bBurst = bSplash;

		if (bSplash)
		{
			LookShapes.Last()->SetVisibility(true);
		}
		else
		{
			LookLight->SetVisibility(false);
		}
	}
}

void AVaelSpellProjectile::OnOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (OtherActor == nullptr || OtherActor == GetInstigator() || HitActors.Contains(OtherActor))
	{
		return;
	}

	// Allies are passed through
	FVaelSpellHit FarHit = Hit;
	if (DistanceBonus > 0.0f)
	{
		FarHit.Damage *= FMath::Min(1.0f + DistanceBonus * FVector::Dist2D(StartLocation, GetActorLocation()) / 100.0f, 2.0f);
	}
	if (UVaelCombatStatics::ApplySpellHit(GetInstigator(), OtherActor, FarHit, GetVelocity()))
	{
		HitActors.Add(OtherActor);

		if (RemainingPierce > 0)
		{
			// Flying on: each pierced target gets its own impact, the last one comes with the end of the flight
			VaelEffects::PlayImpact(this, Effects, OtherActor->GetActorLocation(), Look == EVaelProjectileLook::FireRoller ? SpellRadius * 0.3f : SpellRadius);
			ShedOnPierce(GetActorLocation());
		}

		if (RemainingPierce-- <= 0)
		{
			// Later overlaps of the same move must not hit anything else
			Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HitArea->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			EndFlight(true);
		}
	}
}

void AVaelSpellProjectile::OnStopped(const FHitResult& ImpactResult)
{
	UE_LOG(LogVael, Verbose, TEXT("'%s' stopped by '%s' (%s) after %.0f cm"), *GetNameSafe(this), *GetNameSafe(ImpactResult.GetActor()), *GetNameSafe(ImpactResult.GetComponent()),
		FVector::Dist(ImpactResult.TraceStart, ImpactResult.Location));
	StopHit = ImpactResult;
	bHasStopHit = true;
	EndFlight(true);
}

void AVaelSpellProjectile::LifeSpanExpired()
{
	EndFlight(false);
}

void AVaelSpellProjectile::SetMistSplit()
{
	bMistSplit = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	if (HasActorBegunPlay())
	{
		SetActorTickEnabled(true);
	}
}

void AVaelSpellProjectile::SplitInMist()
{
	bMistSplit = false;
	UE_LOG(LogVael, Log, TEXT("'%s' splits in mist"), *GetNameSafe(this));
	UWorld* World = GetWorld();
	const UVaelMagicSettings* MagicSettings = UVaelMagicSettings::Get();
	const int32 Count = FMath::Max(MagicSettings->MistSplitCount, 1);

	// Every shard carries a share of the damage, this one too
	Hit.Damage *= MagicSettings->MistSplitShare;
	if (Count < 2 || World == nullptr)
	{
		return;
	}

	const FVector Velocity = GetVelocity();
	const float Speed = Velocity.Size();
	const FVector Forward = Speed > 1.0f ? Velocity / Speed : GetActorForwardVector();
	const float Life = GetLifeSpan() > 0.0f ? GetLifeSpan() : 1.0f;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// Fanned evenly around the flight; this projectile is the one in the middle
		const float Yaw = (Index - (Count - 1) * 0.5f) * MagicSettings->MistSplitFan;
		if (FMath::IsNearlyZero(Yaw))
		{
			continue;
		}
		const FVector Direction = Forward.RotateAngleAxis(Yaw, FVector::UpVector);
		const FTransform Start(Direction.Rotation(), GetActorLocation());
		AVaelSpellProjectile* Shard = World->SpawnActorDeferred<AVaelSpellProjectile>(GetClass(), Start, GetOwner(), GetInstigator(), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Shard != nullptr)
		{
			Shard->InitSpell(Hit, Speed, SpellRadius, Life, RemainingPierce, SpellColor);
			Shard->SetEffects(Effects, ImpactAreaVisual);
			Shard->SetLook(Look);
			Shard->FinishSpawning(Start);
		}
	}
}

void AVaelSpellProjectile::SetEffects(const FVaelLoadedEffects& InEffects, UNiagaraSystem* InImpactAreaVisual)
{
	Effects = InEffects;
	ImpactAreaVisual = InImpactAreaVisual;
}

void AVaelSpellProjectile::BeginPlay()
{
	Super::BeginPlay();
	StartLocation = GetActorLocation();

	if (PlantFeelStrength > 0.0f)
	{
		StartPlantFeel();
	}

	// The ball of water of the water kit brings its own bubbles and drops instead of the trail and the glowing spheres
	if (Look == EVaelProjectileLook::WaterOrb && SpawnWaterOrb())
	{
		Mesh->SetVisibility(false);
		return;
	}

	// The trail replaces the plain placeholder sphere, but plays together with a look of its own
	// The trail of the fire pack is made for a ball: on a wall of this width it would be one black cloud
	if (Look != EVaelProjectileLook::FireRoller && VaelEffects::Attach(Effects.Trail, Collision, NAME_None, Effects.Color, SpellRadius) != nullptr)
	{
		Mesh->SetVisibility(false);
	}

	BuildLook();
}

void AVaelSpellProjectile::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (WaterOrb != nullptr)
	{
		WaterOrb->Destroy();
		WaterOrb = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

bool AVaelSpellProjectile::SpawnWaterOrb()
{
	const UVaelMagicSettings* MagicSettings = UVaelMagicSettings::Get();

	// Shots fly as a jet of water if there is one, else as the ball
	UClass* OrbClass = VaelAssets::LoadOptionalClass(MagicSettings->WaterBoltClass);
	if (OrbClass == nullptr)
	{
		OrbClass = VaelAssets::LoadOptionalClass(MagicSettings->WaterOrbClass);
	}

	if (OrbClass == nullptr)
	{
		UE_LOG(LogVael, Warning, TEXT("Water orb %s is missing, the ball of water keeps its old look"), *MagicSettings->WaterOrbClass.ToString());
		return false;
	}

	if (WaterSource == nullptr)
	{
		WaterSource = VaelAssets::LoadOptional(MagicSettings->MageWaterSource);
	}

	// The ball is 1 m across and as large as the old look
	const float Scale = SpellRadius * WaterOrbSizeShare / PlaceholderSphereRadius;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = GetInstigator();
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	WaterOrb = GetWorld()->SpawnActor<AVaelWaterOrb>(OrbClass, FTransform(GetActorRotation(), GetActorLocation(), FVector(Scale)), SpawnParams);
	if (WaterOrb == nullptr)
	{
		return false;
	}

	WaterOrb->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
	if (WaterSource != nullptr)
	{
		WaterOrb->SetSource(WaterSource);
	}

	// Its own burst replaces the impact effect of the element, the sound stays
	Effects.Trail = nullptr;
	Effects.Impact = nullptr;

	UE_LOG(LogVael, Verbose, TEXT("%s flies as %s of %s"), *GetName(), *WaterOrb->GetName(), *GetNameSafe(WaterSource));
	return true;
}

void AVaelSpellProjectile::BurstWaterOrb(bool bHitSomething)
{
	const FVector Location = WaterOrb->GetActorLocation();
	const float Scale = WaterOrb->GetActorScale3D().X;

	WaterOrb->Destroy();
	WaterOrb = nullptr;

	const UVaelMagicSettings* MagicSettings = UVaelMagicSettings::Get();

	// How much water splashes goes with the cross section of the ball (the engine sphere is 1 m across), not with the burst size
	const float Diameter = Scale * 100.0f;
	const float WaterAmount = FMath::Min(FMath::Square(Diameter / FMath::Max(MagicSettings->WaterAmountReferenceDiameter, 1.0f)) * (bHitSomething ? 1.0f : 0.6f), MagicSettings->MaxWaterAmount);

	// The water comes down with the drops and stays on the ground; enough of it in one place becomes water of the environment.
	// Poison (the Pfuhlnatter's spit) leaves a poison puddle instead
	if (WaterSource != nullptr && WaterSource->bPoison)
	{
		AVaelPoisonPuddle::Spit(GetWorld(), Location, 0.1f, GetInstigator());
	}
	else if (WaterSource != nullptr && WaterSource->bFoul)
	{
		// The Faulperle leaves its pool in one piece, not as scattered drops
		AVaelWaterPuddle::AddSplash(GetWorld(), Location, WaterSource->FoulPoolWater, WaterSource, GetInstigator());
	}
	else
	{
		AVaelWaterPuddle::PourSplash(GetWorld(), Location, WaterAmount, WaterSource, GetInstigator());
	}
	if (WaterPlantsRadius > 0.0f)
	{
		VaelWatering::WaterAround(GetWorld(), Location, WaterPlantsRadius, WaterPlantsAmount, GetInstigator());
	}

	UNiagaraSystem* Burst = VaelAssets::LoadOptional(MagicSettings->WaterOrbImpactEffect);
	if (Burst == nullptr)
	{
		UE_LOG(LogVael, Warning, TEXT("Burst %s of the water orb is missing"), *MagicSettings->WaterOrbImpactEffect.ToString());
		return;
	}

	// A ball that just runs out in the air falls apart more quietly; the color is set before the first particle is born
	const float BurstScale = Scale * MagicSettings->WaterOrbImpactScale * (bHitSomething ? 1.0f : 0.6f);
	UNiagaraComponent* BurstComponent = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Burst, Location, GetActorRotation(), FVector(BurstScale), true, false);
	if (BurstComponent == nullptr)
	{
		UE_LOG(LogVael, Verbose, TEXT("%s: no burst spawned, effects are off"), *GetName());
		return;
	}

	if (WaterSource != nullptr)
	{
		BurstComponent->SetVariableLinearColor(AVaelWaterOrb::WaterColorParameter, WaterSource->ParticleColor);
	}

	BurstComponent->SetVariableFloat(AVaelWaterOrb::WaterAmountParameter, WaterAmount);

	BurstComponent->Activate(true);

	UE_LOG(LogVael, Verbose, TEXT("%s bursts with %s, water amount %.2f"), *GetName(), *Burst->GetName(), WaterAmount);
}

void AVaelSpellProjectile::SetImpactArea(EVaelElement Element, float Radius, float Lifetime, float DamagePerSecond, EVaelGroundEffect Effect)
{
	ImpactEffect = Effect;
	ImpactElement = Element;
	ImpactRadius = Radius;
	ImpactLifetime = Lifetime;
	ImpactDamagePerSecond = DamagePerSecond;
}

void AVaelSpellProjectile::SetPassesWalls()
{
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
}

void AVaelSpellProjectile::SetExplosion(const FVaelSpellHit& InExplosionHit, float Radius)
{
	ExplosionHit = InExplosionHit;
	ExplosionRadius = Radius;
}

AVaelSpellProjectile* AVaelSpellProjectile::Launch(APawn* Attacker, const FVector& Location, const FVector& Direction, const FVaelSpellHit& InHit, float Speed, float Radius, float Lifetime, const FLinearColor& Color, float FireRadius, float FireLifetime, float FireDamagePerSecond, UVaelElementSource* InWaterSource, EVaelProjectileLook InLook)
{
	UWorld* World = Attacker != nullptr ? Attacker->GetWorld() : nullptr;
	const FVector FlightDirection = Direction.GetSafeNormal2D();
	if (World == nullptr || FlightDirection.IsNearlyZero())
	{
		return nullptr;
	}

	const FTransform SpawnTransform(FlightDirection.Rotation(), Location);

	AVaelSpellProjectile* Projectile = World->SpawnActorDeferred<AVaelSpellProjectile>(AVaelSpellProjectile::StaticClass(), SpawnTransform, Attacker, Attacker, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Projectile != nullptr)
	{
		Projectile->InitSpell(InHit, Speed, Radius, Lifetime, 0, Color);
		Projectile->SetImpactArea(EVaelElement::Fire, FireRadius, FireLifetime, FireDamagePerSecond);
		Projectile->SetEffects(VaelEffects::Load(InHit.Element));

		if (InWaterSource != nullptr)
		{
			Projectile->SetLook(EVaelProjectileLook::WaterOrb);
			Projectile->SetWaterSource(InWaterSource);
		}
		else if (InLook != EVaelProjectileLook::Sphere)
		{
			Projectile->SetLook(InLook);
		}
		else
		{
			// 11.12.2026: no creature shot flies as the plain placeholder ball any more; a look of its element instead
			switch (InHit.Element)
			{
			case EVaelElement::Fire:
				Projectile->SetLook(Radius >= 25.0f ? EVaelProjectileLook::LavaBall : EVaelProjectileLook::Spark);
				break;
			case EVaelElement::Earth:
				Projectile->SetLook(EVaelProjectileLook::RockShard);
				break;
			case EVaelElement::Mark:
				Projectile->SetLook(EVaelProjectileLook::MarkShard);
				break;
			case EVaelElement::Water:
				Projectile->SetLook(EVaelProjectileLook::WaterOrb);
				break;
			default:
				break;
			}
		}

		Projectile->FinishSpawning(SpawnTransform);
	}

	return Projectile;
}

void AVaelSpellProjectile::EndFlight(bool bHitSomething)
{
	if (IsActorBeingDestroyed() || bFlightEnded)
	{
		return;
	}

	if (ExplosionRadius > 0.0f)
	{
		Explode();
	}

	// The flames behind a burning projectile die down; where it hit, a little fire burns on
	if (TrailFlames != nullptr)
	{
		TrailFlames->Extinguish(0.2f, true);
	}
	if (BallFlames != nullptr)
	{
		BallFlames->Extinguish(0.15f, true);
	}
	if (bHitSomething)
	{
		LightImpactFire();

		// A spark bursts in a small puff of flames where it hits
		if (Look == EVaelProjectileLook::Spark || Look == EVaelProjectileLook::ThistleSeed)
		{
			VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(UVaelFireSettings::Get()->SparkHitNiagara), GetActorLocation(), FRotator::ZeroRotator, SpellColor, SpellRadius);
		}
	}

	// A projectile that just runs out in the air fizzles without an impact
	if ((bHitSomething || ExplosionRadius > 0.0f) && PlantFeelStrength > 0.0f)
	{
		BurstPlantFeel();
	}
	if (bHitSomething || ExplosionRadius > 0.0f)
	{
		VaelEffects::PlayImpact(this, Effects, GetActorLocation(), PlantFeelStrength > 0.0f ? FMath::Max(SpellRadius * 3.0f, 45.0f * PlantFeelStrength) : ExplosionRadius > 0.0f ? ExplosionRadius : Look == EVaelProjectileLook::FireRoller ? SpellRadius * 0.3f : SpellRadius);

		// Plants that burst on a hit, like the Aschblase, feel it
		AVaelHarvestable::NotifySpellImpact(GetWorld(), GetActorLocation(), ExplosionRadius > 0.0f ? ExplosionRadius : SpellRadius, ExplosionRadius > 0.0f ? ExplosionHit.Element : Hit.Element);
		AVaelMadenSchwarm::NotifySpellImpact(GetWorld(), GetActorLocation(), ExplosionRadius > 0.0f ? ExplosionRadius : SpellRadius, ExplosionRadius > 0.0f ? ExplosionHit.Element : Hit.Element);

		// and the air: fire heats it, water wets it
		UVaelAtmosphere::NotifySpellImpact(this, GetActorLocation(), ExplosionRadius > 0.0f ? ExplosionRadius : SpellRadius, ExplosionRadius > 0.0f ? ExplosionHit.Element : Hit.Element);

		// and the poison puddles of the Pfuhlnatter: water washes them away, ice freezes them, fire boils them off (its own
		// balls of poison water don't wash them)
		if (WaterSource == nullptr || !WaterSource->bPoison)
		{
			AVaelPoisonPuddle::NotifySpellImpact(GetWorld(), GetActorLocation(), ExplosionRadius > 0.0f ? ExplosionRadius : SpellRadius, ExplosionRadius > 0.0f ? ExplosionHit : Hit);
		}
	}

	if (ImpactRadius > 0.0f)
	{
		FVector Location = GetActorLocation();

		// The patch lies on the ground below the projectile
		FHitResult GroundHit;
		if (VaelGround::TraceGround(GetWorld(), Location, Location - FVector(0.0f, 0.0f, 500.0f), GroundHit, this))
		{
			AVaelGroundArea::SpawnArea(GetWorld(), GroundHit.Location + FVector(0.0f, 0.0f, 2.0f), ImpactElement, ImpactRadius, ImpactLifetime, ImpactDamagePerSecond, GetInstigator(), true, ImpactEffect, ImpactAreaVisual);
		}
	}

	if (WaterOrb != nullptr)
	{
		BurstWaterOrb(bHitSomething);
	}

	// A projectile with a look of its own stays for a moment, so its embers can glow out or its water can burst
	if (!LookShapes.IsEmpty())
	{
		BeginAfterglow(bHitSomething);
		return;
	}

	Destroy();
}

void AVaelSpellProjectile::Explode()
{
	UWorld* World = GetWorld();
	const FVector Center = GetActorLocation();

	UVaelCombatStatics::ApplySpellHitInRadius(GetInstigator(), Center, ExplosionRadius, ExplosionHit);

	UVaelHitFeedbackSubsystem::Shake(this, ExplosionShake);

	// Fire bursts in a blast of flames of the fire kit, melting the snow it reaches
	if (ExplosionHit.Element == EVaelElement::Fire)
	{
		AVaelSnowDrift::MeltAround(World, Center, ExplosionRadius);

		// A Feuerball leaves a burning patch with a cloud of fire and smoke rearing up, other fire just blasts
		if (Look == EVaelProjectileLook::Fireball)
		{
			AVaelFireMushroom::Spawn(World, Center, ExplosionRadius);
		}
		else
		{
			AVaelFireSpot::SpawnBurst(World, Center, ExplosionRadius);
		}
		UE_LOG(LogVael, Verbose, TEXT("'%s' bursts in flames at %s"), *GetNameSafe(this), *Center.ToCompactString());
	}

#if ENABLE_DRAW_DEBUG
	// Placeholder look while neither an impact effect nor a look of its own exists
	if (Effects.Impact == nullptr && LookShapes.IsEmpty())
	{
		DrawDebugSphere(World, Center, ExplosionRadius, 24, UVaelMagicSettings::Get()->GetElementColor(ExplosionHit.Element).ToFColor(true), false, 0.3f);
	}
#endif
}

void AVaelSpellProjectile::SetHomingTarget(AActor* Target, float Acceleration)
{
	if (Target == nullptr || Acceleration <= 0.0f)
	{
		return;
	}

	Movement->bIsHomingProjectile = true;
	Movement->HomingAccelerationMagnitude = Acceleration;
	Movement->HomingTargetComponent = Target->GetRootComponent();
}

void AVaelSpellProjectile::LightImpactFire()
{
	// Only fire burns on, and only where it hit the world (a creature burns by its status instead)
	const bool bBurning = Hit.Element == EVaelElement::Fire || (ExplosionRadius > 0.0f && ExplosionHit.Element == EVaelElement::Fire);
	if (!bBurning || !bHasStopHit || Cast<APawn>(StopHit.GetActor()) != nullptr)
	{
		return;
	}

	// Snow where it struck melts
	AVaelSnowDrift::MeltAround(GetWorld(), StopHit.ImpactPoint, FMath::Max(SpellRadius, 40.0f));

	FVaelFireShape Shape;
	Shape.bScorch = true;
	const bool bWall = FMath::Abs(StopHit.ImpactNormal.Z) < 0.6f;

	// A patch that burns on the ground already comes with its own flames; a wall burns where it was hit
	if (!bWall && ImpactRadius > 0.0f && ImpactElement == EVaelElement::Fire)
	{
		return;
	}
	Shape.Radius = ImpactRadius > 0.0f ? ImpactRadius * 0.7f : FMath::Max(SpellRadius * (ExplosionRadius > 0.0f ? 2.2f : 1.3f), 20.0f);
	Shape.Height = Shape.Radius * 2.4f;
	if (bWall)
	{
		Shape.WallNormal = StopHit.ImpactNormal;
	}
	const float BurnTime = ImpactRadius > 0.0f ? ImpactLifetime : ExplosionRadius > 0.0f ? 4.0f : 2.5f;
	AVaelFireSpot::SpawnOrJoin(GetWorld(), StopHit.ImpactPoint, Shape, BurnTime, false);
}

void AVaelSpellProjectile::AnimateFireball(float Time, float DeltaSeconds)
{
	const float Radius = SpellRadius;
	const float Flicker = FMath::PerlinNoise1D(Time * 9.0f);
	const float Swirl = FMath::PerlinNoise1D(Time * 5.0f + 3.1f);

	// Core and shell breathe against each other
	const float Unit = 1.0f / (PlaceholderSphereRadius * 2.0f);
	LookShapes[0]->SetRelativeScale3D(FVector(Radius * 0.6f * Unit) * (1.0f + 0.12f * Flicker));
	LookShapes[1]->SetRelativeScale3D(FVector(Radius * 1.5f * Unit) * (1.0f - 0.08f * Flicker + 0.05f * Swirl));

	// The coat of flames lags behind the flight and rises
	const FVector Forward = GetActorForwardVector();
	if (TrailFlames != nullptr)
	{
		TrailFlames->SetFlowDirection(-Forward + FVector(0.0f, 0.0f, 0.45f + 0.1f * Swirl));
		TrailFlames->SetSizeScale(1.0f + 0.12f * Flicker);
	}
	if (BallFlames != nullptr)
	{
		BallFlames->SetFlowDirection(-Forward + FVector(0.0f, 0.0f, 0.6f));
		BallFlames->SetSizeScale(1.0f + 0.1f * Swirl);
	}

	LookLight->SetIntensity(LookLightIntensity * (1.0f + 0.35f * Flicker));

	NextShedCountdown -= DeltaSeconds;
	if (NextShedCountdown <= 0.0f)
	{
		NextShedCountdown = SparkEmberInterval * FMath::FRandRange(0.5f, 1.2f);
		ShedPiece(GetActorLocation() - Forward * Radius * FMath::FRandRange(0.3f, 1.4f),
			Forward * Movement->Velocity.Size() * SparkEmberForwardShare + FMath::VRand() * SparkEmberSpread * FMath::FRandRange(0.5f, 1.2f) + FVector(0.0f, 0.0f, 90.0f));
	}
}

// ---------------------------------------------------------------- Plant feel (Floromant shots)

void AVaelSpellProjectile::StartPlantFeel()
{
	// A light in the plant colour travels with the shot, so it reads from the camera (a glowing halo shape was tried: the
	// looks of the shots scale their shapes, it grew into a milky ball)
	if (LookLight == nullptr)
	{
		AddLookLight(PlantFeelColor, 10.0f * PlantFeelStrength);
	}
}

static TAutoConsoleVariable<int32> CVarVaelAimAssist(TEXT("vael.AimAssist"), 1,
	TEXT("Aim help for the shots of the players (spells and engineer): 1 on, 0 off (for comparing hit rates)"));

void AVaelSpellProjectile::TickAimAssist(float DeltaSeconds)
{
	if (CVarVaelAimAssist.GetValueOnGameThread() == 0)
	{
		return;
	}
	AssistAge += DeltaSeconds;
	const float Speed = Movement->Velocity.Size();
	if (Speed < 200.0f)
	{
		return;
	}
	const FVector Here = GetActorLocation();
	const FVector Heading = Movement->Velocity / Speed;
	const AVaelCharacter* Shooter = Cast<AVaelCharacter>(GetInstigator());
	if (!bAssistChecked)
	{
		bAssistChecked = true;
		if (Shooter == nullptr)
		{
			return;
		}
		// The enemy closest to the line of fire: a narrow cone, a little wider for near ones (their body fills more of it)
		const float Range = FMath::Min(Speed * FMath::Max(InitialLifeSpan, 1.5f), 2800.0f);
		float Best = UE_BIG_NUMBER;
		for (TActorIterator<AVaelCreature> It(GetWorld()); It; ++It)
		{
			AVaelCreature* Enemy = *It;
			if (Enemy->IsDead() || !UVaelCombatStatics::CanDamage(Shooter, Enemy))
			{
				continue;
			}
			const FVector To = Enemy->GetActorLocation() - Here;
			const float Distance = To.Size2D();
			if (Distance > Range || Distance < 1.0f)
			{
				continue;
			}
			const float Cone = 13.0f + FMath::RadiansToDegrees(FMath::Atan((Enemy->GetSimpleCollisionRadius() + 50.0f) / Distance));
			const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(To.GetSafeNormal2D(), Heading.GetSafeNormal2D()), -1.0f, 1.0f)));
			if (Angle > Cone)
			{
				continue;
			}
			const float Score = Angle + Distance * 0.004f;
			if (Score < Best)
			{
				Best = Score;
				AssistTarget = Enemy;
			}
		}
	}
	AVaelCreature* Target = Cast<AVaelCreature>(AssistTarget.Get());
	if (Target == nullptr || Target->IsDead())
	{
		AssistTarget = nullptr;
		return;
	}

	// Leads the target: where it will be when the shot gets there
	const FVector Centre = Target->GetActorLocation();
	const FVector TargetVelocity = Target->GetVelocity();
	FVector Aim = Centre;
	for (int32 Step = 0; Step < 2; ++Step)
	{
		const float Time = FVector::Dist(Here, Aim) / Speed;
		Aim = Centre + TargetVelocity * FMath::Min(Time, 1.2f);
	}
	FVector Wanted = Aim - Here;
	const float Distance = Wanted.Size();
	if (Distance < Target->GetSimpleCollisionRadius())
	{
		return;
	}
	// Height only towards fliers and where it is far off; on the ground the shot keeps its height (no dive into the floor); a wave
	// rolls on the ground and never rises
	const float Rise = Wanted.Z;
	if ((Rise < 50.0f && Rise > -70.0f) || Look == EVaelProjectileLook::TidalWave)
	{
		Wanted.Z = Heading.Z * Wanted.Size2D();
	}
	else if (Movement->ProjectileGravityScale > 0.0f)
	{
		// a shot that falls (water ball, rock) is aimed above a flier by what it drops on the way
		const float Time = Wanted.Size() / Speed;
		Wanted.Z += 0.5f * FMath::Abs(Movement->GetGravityZ()) * Time * Time;
	}
	Wanted = Wanted.GetSafeNormal();
	const float Off = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Wanted, Heading), -1.0f, 1.0f)));
	// Out of the line of fire (stepped aside, behind the shot): it is let go and flies on as it was
	if (Off > 40.0f || FVector::DotProduct(Centre - Here, Heading) < 0.0f)
	{
		AssistTarget = nullptr;
		return;
	}
	// Turns fast at first (the cast corrects itself), then as a gentle curve
	const float Rate = AssistAge < 0.06f ? 900.0f : 260.0f;
	const float Step = FMath::Min(Off, Rate * DeltaSeconds);
	if (Step <= 0.01f)
	{
		return;
	}
	const FVector NewHeading = FMath::Lerp(Heading, Wanted, Step / FMath::Max(Off, 0.01f)).GetSafeNormal();
	Movement->Velocity = NewHeading * Speed;
	SetActorRotation(NewHeading.Rotation());
}

void AVaelSpellProjectile::TickPlantFeel(float DeltaSeconds)
{
	// A trail of small sparks in the plant colour, left behind in the air
	PlantTrailCountdown -= DeltaSeconds;
	if (PlantTrailCountdown > 0.0f)
	{
		return;
	}
	PlantTrailCountdown = 0.05f;
	FVaelDebris Trail;
	Trail.Count = 2;
	Trail.Spread = FMath::Max(SpellRadius, 8.0f) * 0.5f;
	Trail.Speed = 25.0f;
	Trail.Lift = 15.0f;
	Trail.Gravity = 40.0f;
	Trail.Drag = 2.0f;
	Trail.Lifetime = 0.4f;
	Trail.MinSize = 1.5f;
	Trail.MaxSize = 3.0f * PlantFeelStrength;
	Trail.Color = PlantFeelColor;
	Trail.Glow = 6.0f;
	Trail.bLandOnGround = false;
	AVaelDebrisBurst::Spawn(this, GetActorLocation(), Trail);
}

void AVaelSpellProjectile::BurstPlantFeel()
{
	// Where it hits: a burst of glowing pieces in the plant colour and a short flash of light
	FVaelDebris Burst;
	Burst.Count = FMath::RoundToInt(14.0f * PlantFeelStrength);
	Burst.Spread = FMath::Max(SpellRadius, 10.0f);
	Burst.Speed = 320.0f * FMath::Sqrt(PlantFeelStrength);
	Burst.Lift = 220.0f;
	Burst.Gravity = 700.0f;
	Burst.Drag = 2.0f;
	Burst.Lifetime = 0.55f;
	Burst.MinSize = 2.5f;
	Burst.MaxSize = 6.5f * PlantFeelStrength;
	Burst.Color = PlantFeelColor;
	Burst.Glow = 7.0f;
	Burst.bLandOnGround = false;
	AVaelDebrisBurst::Spawn(this, GetActorLocation(), Burst);

	if (UWorld* World = GetWorld())
	{
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (APointLight* Flash = World->SpawnActor<APointLight>(APointLight::StaticClass(), FTransform(GetActorLocation() + FVector(0.0f, 0.0f, 30.0f)), Parameters))
		{
			Flash->SetMobility(EComponentMobility::Movable);
			Flash->PointLightComponent->SetIntensityUnits(ELightUnits::Candelas);
			Flash->PointLightComponent->SetIntensity(30.0f * PlantFeelStrength);
			Flash->PointLightComponent->SetLightColor(PlantFeelColor);
			Flash->PointLightComponent->SetAttenuationRadius(380.0f);
			Flash->PointLightComponent->SetCastShadows(false);
			Flash->SetLifeSpan(0.12f);
		}
	}
}
