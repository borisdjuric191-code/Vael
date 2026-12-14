// Copyright Epic Games, Inc. All Rights Reserved.

#include "Floromant/VaelSteamCrossing.h"
#include "Combat/VaelCharacterBase.h"
#include "Combat/VaelCombatStatics.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Creatures/VaelCreature.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Floromant/VaelFloromantSettings.h"
#include "Floromant/VaelGlimmDome.h"
#include "Floromant/VaelPlantArmData.h"
#include "Floromant/VaelRoseHeart.h"
#include "Floromant/VaelSymbiosis.h"
#include "Magic/VaelCloudCards.h"
#include "Magic/VaelDebrisBurst.h"
#include "Magic/VaelGroundArea.h"
#include "Magic/VaelLightningBolt.h"
#include "Magic/VaelMagicSettings.h"
#include "Magic/VaelSpellEffects.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/VaelCharacter.h"
#include "Vael.h"
#include "VaelAssets.h"
#include "World/VaelGround.h"
#include "World/VaelWeatherRain.h"

namespace
{
	/** Puffs of steam alive at once */
	constexpr int32 SteamPuffs = 150;

	/** Seconds the scene takes to grow and to wither */
	constexpr float SteamGrowTime = 0.7f;
	constexpr float SteamWitherTime = 0.9f;

	/** The root skull of the dragons, full size (like the fire limb) */
	const FVector SteamMouth(42.0f, 0.0f, -8.0f);
	const FVector SteamHinge(-6.0f, 0.0f, -6.0f);
	const FVector SteamEye(38.0f, 13.0f, 13.0f);

	const FLinearColor SteamGlow(1.0f, 0.42f, 0.12f);
	const FLinearColor SteamBlue(0.35f, 0.85f, 1.0f);
	const FLinearColor SteamShade(0.5f, 0.2f, 0.85f);

	constexpr int32 SteamNeckStrands = 7;
	constexpr int32 SteamNeckPieces = 6;
	constexpr int32 SteamVines = 3;
	constexpr int32 SteamDrops = 90;
	constexpr int32 SteamRibs = 8;
	constexpr int32 SteamVentStrands = 11;

	/** How high the cloud of the bells hangs, how high the Wolkenschlot and its cloud reach, and when it starts to rain */
	constexpr float BellCloud = 430.0f;
	constexpr float VentHeight = 400.0f;
	constexpr float VentCloud = 1350.0f;
	constexpr float VentRainAt = 5.0f;

	/** A plant of the world and its height as it stands there */
	struct FSteamPlant
	{
		const TCHAR* Id;
		const TCHAR* Path;
		float Height;
	};
	const FSteamPlant SteamPlants[] = {
		{ TEXT("Glutdistel"), TEXT("/Game/Vael/Requisiten/Aschenmark/Glutdistel/SM_Glutdistel.SM_Glutdistel"), 80.0f },
		{ TEXT("Funkenmohn"), TEXT("/Game/Vael/Requisiten/Aschenmark/Funkenmohn/SM_Funkenmohn.SM_Funkenmohn"), 90.0f },
		{ TEXT("Taublatt"), TEXT("/Game/Vael/Requisiten/Aschenmark/Taublatt/SM_Taublatt.SM_Taublatt"), 60.0f },
		{ TEXT("Russrose"), TEXT("/Game/Vael/Requisiten/Aschenmark/Russrose/SM_Russrose.SM_Russrose"), 85.0f },
		{ TEXT("Glimmklee"), TEXT("/Game/Vael/Requisiten/Aschenmark/Glimmklee/SM_Glimmklee.SM_Glimmklee"), 45.0f },
		{ TEXT("Mondtraufe"), TEXT("/Game/Vael/Requisiten/Wurzelforst/Mondtraufe/SM_Mondtraufe.SM_Mondtraufe"), 120.0f },
		{ TEXT("Firnglut"), TEXT("/Game/Vael/Requisiten/Sturmzinnen/Firnglut/SM_Firnglut.SM_Firnglut"), 80.0f },
		{ TEXT("Raureifdorn"), TEXT("/Game/Vael/Requisiten/Sturmzinnen/Raureifdorn/SM_Raureifdorn.SM_Raureifdorn"), 140.0f },
	};

	FVector SteamRing(float Degrees, float Radius, float Z = 0.0f)
	{
		return FVector(FMath::Cos(FMath::DegreesToRadians(Degrees)) * Radius, FMath::Sin(FMath::DegreesToRadians(Degrees)) * Radius, Z);
	}
}

AVaelSteamCrossing::AVaelSteamCrossing()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

EVaelSteamScene AVaelSteamCrossing::FindScene(EVaelSymbiosis Kind)
{
	switch (Kind)
	{
	case EVaelSymbiosis::Dampfstoss:	return EVaelSteamScene::Dragon;
	case EVaelSymbiosis::Gewittermohn:	return EVaelSteamScene::StormPoppy;
	case EVaelSymbiosis::Glutvorhang:	return EVaelSteamScene::HotBells;
	case EVaelSymbiosis::Leuchtauge:	return EVaelSteamScene::MistEye;
	case EVaelSymbiosis::Aschenrose:	return EVaelSteamScene::AshRose;
	case EVaelSymbiosis::Glashaus:		return EVaelSteamScene::GlassHouse;
	case EVaelSymbiosis::Wolkenschlot:	return EVaelSteamScene::CloudVent;
	default:							return EVaelSteamScene::None;
	}
}

FText AVaelSteamCrossing::GetSceneName(EVaelSteamScene InScene)
{
	switch (InScene)
	{
	case EVaelSteamScene::Dragon:		return NSLOCTEXT("VaelSteam", "Dragon", "Dampfdrache");
	case EVaelSteamScene::StormPoppy:	return NSLOCTEXT("VaelSteam", "StormPoppy", "Gewittermohn");
	case EVaelSteamScene::HotBells:		return NSLOCTEXT("VaelSteam", "HotBells", "Heiße Glocken");
	case EVaelSteamScene::MistEye:		return NSLOCTEXT("VaelSteam", "MistEye", "Dampfauge");
	case EVaelSteamScene::AshRose:		return NSLOCTEXT("VaelSteam", "AshRose", "Aschenrose");
	case EVaelSteamScene::GlassHouse:	return NSLOCTEXT("VaelSteam", "GlassHouse", "Glashaus");
	case EVaelSteamScene::CloudVent:	return NSLOCTEXT("VaelSteam", "CloudVent", "Wolkenschlot");
	default:							return FText::GetEmpty();
	}
}

AVaelSteamCrossing* AVaelSteamCrossing::Raise(APawn* InGardener, EVaelSteamScene InScene, const UVaelPlantArmData* A, const UVaelPlantArmData* B, const FVector& Origin,
	const FVector& Direction, float InPower, float Charge, bool bInShadow, float Reach)
{
	UWorld* World = InGardener != nullptr ? InGardener->GetWorld() : nullptr;
	if (World == nullptr || InScene == EVaelSteamScene::None)
	{
		return nullptr;
	}
	const FVector Flat = Direction.GetSafeNormal2D().IsNearlyZero() ? InGardener->GetActorForwardVector() : Direction.GetSafeNormal2D();
	const FVector From = Reach > 0.0f ? Origin : InGardener->GetActorLocation();

	// The dragon, the dome and the chimney grow near her; the others where the enemies are
	float Ahead = 620.0f;
	bool bSeeksEnemy = true;
	switch (InScene)
	{
	case EVaelSteamScene::Dragon:		Ahead = 190.0f; bSeeksEnemy = false; break;
	case EVaelSteamScene::GlassHouse:	Ahead = 130.0f; bSeeksEnemy = false; break;
	case EVaelSteamScene::AshRose:		Ahead = 420.0f; break;
	case EVaelSteamScene::MistEye:		Ahead = 300.0f; bSeeksEnemy = false; break;
	case EVaelSteamScene::CloudVent:	Ahead = Reach > 0.0f ? 230.0f : 480.0f; bSeeksEnemy = false; break;
	default: break;
	}
	FVector Place = From + Flat * Ahead;
	if (bSeeksEnemy)
	{
		if (const AActor* Enemy = VaelSymbiosis::FindTarget(InGardener, From + Flat * 700.0f, 550.0f))
		{
			Place = Enemy->GetActorLocation();
		}
	}
	FHitResult Ground;
	if (VaelGround::TraceGround(World, Place + FVector(0.0f, 0.0f, 400.0f), Place - FVector(0.0f, 0.0f, 1500.0f), Ground, InGardener))
	{
		Place = Ground.ImpactPoint;
	}

	// One Wolkenschlot at a time: a new one makes the old one wither
	if (InScene == EVaelSteamScene::CloudVent)
	{
		for (TActorIterator<AVaelSteamCrossing> It(World); It; ++It)
		{
			if (It->Scene == InScene && It->Gardener == InGardener)
			{
				It->Age = FMath::Max(It->Age, It->Seconds - SteamWitherTime);
			}
		}
	}

	FActorSpawnParameters Parameters;
	Parameters.Owner = InGardener;
	Parameters.Instigator = InGardener;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVaelSteamCrossing* Steam = World->SpawnActor<AVaelSteamCrossing>(AVaelSteamCrossing::StaticClass(), FTransform(Flat.Rotation(), Place), Parameters);
	if (Steam != nullptr)
	{
		Steam->Gardener = InGardener;
		Steam->Scene = InScene;
		Steam->PlantA = A;
		Steam->PlantB = B;
		Steam->bShadow = bInShadow;
		Steam->Power = InPower;
		Steam->Grown = 1.0f + Charge;
		Steam->Wide = 1.0f + 0.2f * Charge;
		Steam->Build();
	}
	return Steam;
}

// ---------------------------------------------------------------- Building

void AVaelSteamCrossing::Build()
{
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	if (UMaterialInterface* WoodMaterial = VaelAssets::LoadOptional(Settings->DragonWoodMaterial))
	{
		Wood = UMaterialInstanceDynamic::Create(WoodMaterial, this);
		Wood->SetScalarParameterValue(TEXT("Leuchten"), 0.6f);
	}

	if (UMaterialInterface* CloudMaterial = VaelAssets::LoadOptional(UVaelMagicSettings::Get()->CloudCardMaterial))
	{
		UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(CloudMaterial, this);
		if (bShadow)
		{
			Look->SetVectorParameterValue(TEXT("Farbe"), FLinearColor(0.36f, 0.3f, 0.42f));
		}
		Cards = NewObject<UVaelCloudCardsComponent>(this);
		Cards->SetupAttachment(RootComponent);
		Cards->SetUsingAbsoluteLocation(true);
		Cards->SetUsingAbsoluteRotation(true);
		Cards->SetUsingAbsoluteScale(true);
		Cards->RegisterComponent();
		Cards->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		Cards->Init(Look);
		Puffs.SetNum(SteamPuffs);
		for (int32 Index = 0; Index < SteamPuffs; ++Index)
		{
			Cards->AddCard(GetActorLocation(), 1.0f, 0.0f);
		}
	}

	Light = NewObject<UPointLightComponent>(this);
	Light->SetupAttachment(RootComponent);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetCastShadows(false);
	Light->SetIntensity(0.0f);
	Light->SetAttenuationRadius(900.0f);
	Light->SetLightColor(bShadow ? SteamShade : SteamGlow);
	Light->RegisterComponent();

	switch (Scene)
	{
	case EVaelSteamScene::Dragon:		BuildDragon(); break;
	case EVaelSteamScene::StormPoppy:	BuildPoppy(); break;
	case EVaelSteamScene::HotBells:		BuildBells(); break;
	case EVaelSteamScene::MistEye:		BuildEye(); break;
	case EVaelSteamScene::AshRose:		BuildRose(); break;
	case EVaelSteamScene::GlassHouse:	BuildGlassHouse(); break;
	case EVaelSteamScene::CloudVent:	BuildVent(); break;
	default: break;
	}

	// The ground opens for what grows
	FVaelDebris Clods;
	Clods.Count = 22;
	Clods.Spread = 50.0f;
	Clods.Speed = 240.0f;
	Clods.Lift = 280.0f;
	Clods.Lifetime = 0.9f;
	Clods.MinSize = 2.0f;
	Clods.MaxSize = 7.0f;
	Clods.Color = FLinearColor(0.14f, 0.1f, 0.07f);
	AVaelDebrisBurst::Spawn(this, GetActorLocation() + FVector(0.0f, 0.0f, 10.0f), Clods);
	VaelEffects::PlaySound(this, VaelEffects::Load(EVaelElement::Water).CastSound, GetActorLocation());
	UpdatePlants();
}

UStaticMeshComponent* AVaelSteamCrossing::AddPart(UStaticMesh* Mesh, UMaterialInterface* Material)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetStaticMesh(Mesh);
	if (Material != nullptr)
	{
		Part->SetMaterial(0, Material);
	}
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetupAttachment(RootComponent);
	Part->RegisterComponent();
	return Part;
}

AVaelSteamCrossing::FGrown* AVaelSteamCrossing::AddPlant(const TCHAR* Id, const FVector& Place, float Height, float Start, const FRotator& Turn)
{
	for (const FSteamPlant& Known : SteamPlants)
	{
		if (FCString::Strcmp(Known.Id, Id) != 0)
		{
			continue;
		}
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Known.Path, nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (Mesh == nullptr)
		{
			return nullptr;
		}
		FGrown& Plant = Plants.AddDefaulted_GetRef();
		Plant.Mesh = AddPart(Mesh, nullptr);
		Plant.Place = Place;
		Plant.Turn = Turn;
		Plant.Size = Height / Known.Height;
		Plant.Start = Start;
		Plant.Phase = FMath::FRandRange(0.0f, UE_TWO_PI);
		if (Turn.IsNearlyZero())
		{
			Plant.Turn.Yaw = FMath::FRandRange(0.0f, 360.0f);
		}
		// What stands on the ground follows its slope
		if (Place.Z < 60.0f && Place.Size2D() > 40.0f)
		{
			FHitResult Ground;
			const FVector At = ToWorld(Place);
			if (VaelGround::TraceGround(GetWorld(), At + FVector(0.0f, 0.0f, 250.0f), At - FVector(0.0f, 0.0f, 400.0f), Ground, this))
			{
				Plant.Place.Z = Ground.ImpactPoint.Z - GetActorLocation().Z - 3.0f;
			}
		}
		return &Plant;
	}
	return nullptr;
}

AVaelSteamCrossing::FRope AVaelSteamCrossing::AddRope(int32 Pieces, int32 Kind, UMaterialInterface* Material, UStaticMesh* Mesh)
{
	FRope Rope;
	Rope.Phase = FMath::FRandRange(0.0f, UE_TWO_PI);
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	if (Mesh == nullptr && !Settings->DragonStrandMeshes.IsEmpty())
	{
		Mesh = VaelAssets::LoadOptional(Settings->DragonStrandMeshes[Kind % Settings->DragonStrandMeshes.Num()]);
	}
	if (Mesh == nullptr)
	{
		return Rope;
	}
	for (int32 Index = 0; Index < Pieces; ++Index)
	{
		USplineMeshComponent* Piece = NewObject<USplineMeshComponent>(this);
		Piece->SetMobility(EComponentMobility::Movable);
		Piece->SetForwardAxis(ESplineMeshAxis::Z, false);
		Piece->SetStaticMesh(Mesh);
		if (Material != nullptr)
		{
			Piece->SetMaterial(0, Material);
		}
		else if (Wood != nullptr)
		{
			Piece->SetMaterial(0, Wood);
		}
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetupAttachment(RootComponent);
		Piece->SetVisibility(false);
		Piece->RegisterComponent();
		Rope.Pieces.Add(Piece);
	}
	return Rope;
}

void AVaelSteamCrossing::LayRope(FRope& Rope, TFunctionRef<FVector(float)> Path, TFunctionRef<float(float)> Thick, float InGrown)
{
	const float Step = 1.0f / FMath::Max(Rope.Pieces.Num(), 1);
	for (int32 Index = 0; Index < Rope.Pieces.Num(); ++Index)
	{
		USplineMeshComponent* Piece = Rope.Pieces[Index];
		const float From = Index * Step;
		const float To = FMath::Min(From + Step + 0.004f, InGrown);
		const bool bThere = To > From + 0.01f;
		Piece->SetVisibility(bThere);
		if (!bThere)
		{
			continue;
		}
		const float Part = To - From;
		// Pointed where it still creeps on
		const auto Width = [&](float Share) { return FMath::Max(Thick(Share) * FMath::Clamp((InGrown * 1.12f - Share) / 0.12f, 0.06f, 1.0f), 0.01f); };
		Piece->SetStartAndEnd(Path(From), (Path(From + 0.01f) - Path(From - 0.01f)) * Part * 50.0f, Path(To), (Path(To + 0.01f) - Path(To - 0.01f)) * Part * 50.0f, false);
		Piece->SetStartScale(FVector2D(Width(From)), false);
		Piece->SetEndScale(FVector2D(Width(To)), false);
		Piece->UpdateMesh();
	}
}

float AVaelSteamCrossing::GetLife() const
{
	return FMath::Min(FMath::Clamp(Age / SteamGrowTime, 0.0f, 1.0f), FMath::Clamp((Seconds - Age) / SteamWitherTime, 0.0f, 1.0f));
}

void AVaelSteamCrossing::UpdatePlants()
{
	const float Wither = FMath::Clamp((Seconds - Age) / SteamWitherTime, 0.0f, 1.0f);
	for (FGrown& Plant : Plants)
	{
		if (Plant.Mesh == nullptr)
		{
			continue;
		}
		// It shoots up thin, overshoots a little and fills out; withering it shrinks back into the earth
		const float Up = FMath::Clamp((Age - Plant.Start) / 0.65f, 0.0f, 1.0f);
		const float Spring = Up <= 0.0f ? 0.0f : 1.0f - FMath::Pow(1.0f - Up, 3.0f) * FMath::Cos(Up * 5.0f);
		const float Tall = FMath::Max(Spring * FMath::SmoothStep(0.0f, 1.0f, Wither), 0.001f) * Plant.Size;
		const float Thick = FMath::Max(FMath::Square(Up) * FMath::SmoothStep(0.0f, 1.0f, Wither), 0.001f) * Plant.Size;
		const float Sway = 1.6f * FMath::Sin(Age * 1.7f + Plant.Phase);
		Plant.Mesh->SetVisibility(Up > 0.0f && Wither > 0.02f);
		Plant.Mesh->SetRelativeTransform(FTransform(FRotator(Sway, 0.0f, Sway * 0.6f).Quaternion() * Plant.Turn.Quaternion(), Plant.Place, FVector(Thick, Thick, Tall)));
	}
}

// ---------------------------------------------------------------- Steam

void AVaelSteamCrossing::Puff(const FVector& Place, const FVector& Velocity, float Life, float BirthSize, float EndSize, float Solid, float Rise, float Drag)
{
	if (Puffs.IsEmpty())
	{
		return;
	}
	FPuff& New = Puffs[NextPuff];
	NextPuff = (NextPuff + 1) % Puffs.Num();
	New.Place = Place;
	New.Velocity = Velocity;
	New.Age = 0.0f;
	New.Life = Life;
	New.BirthSize = BirthSize;
	New.EndSize = EndSize;
	New.Solid = Solid;
	New.Rise = Rise;
	New.Drag = Drag;
}

void AVaelSteamCrossing::UpdatePuffs(float DeltaSeconds)
{
	if (Cards == nullptr)
	{
		return;
	}
	for (int32 Index = 0; Index < Puffs.Num(); ++Index)
	{
		FPuff& Each = Puffs[Index];
		if (Each.Age < 0.0f)
		{
			continue;
		}
		Each.Age += DeltaSeconds;
		const float Share = Each.Age / Each.Life;
		if (Share >= 1.0f)
		{
			Each.Age = -1.0f;
			Cards->SetCard(Index, GetActorLocation(), 1.0f, 0.0f);
			continue;
		}
		Each.Velocity = Each.Velocity * FMath::Exp(-Each.Drag * DeltaSeconds) + FVector(0.0f, 0.0f, Each.Rise * DeltaSeconds);
		Each.Place += Each.Velocity * DeltaSeconds;
		const float Swell = 1.0f - FMath::Square(1.0f - Share);
		const float Fade = FMath::Min(Share * 8.0f, 1.0f) * FMath::Pow(1.0f - Share, 0.9f);
		Cards->SetCard(Index, Each.Place, FMath::Lerp(Each.BirthSize, Each.EndSize, Swell), Each.Solid * Fade);
	}
	Cards->Commit();
}

// ---------------------------------------------------------------- What it does

TArray<AVaelCharacterBase*> AVaelSteamCrossing::FindEnemies(const FVector& Center, float Radius) const
{
	TArray<AVaelCharacterBase*> Found;
	if (!Gardener.IsValid())
	{
		return Found;
	}
	for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
	{
		// what lies in ambush feels the steam like anyone
		const FVector To = It->GetActorLocation() - Center;
		if (It->IsDefeated() || To.Size2D() > Radius || FMath::Abs(To.Z) > 600.0f || !UVaelCombatStatics::CanDamage(Gardener.Get(), *It))
		{
			continue;
		}
		Found.Add(*It);
	}
	return Found;
}

void AVaelSteamCrossing::Scald(AVaelCharacterBase* Enemy, float Damage, const FVector& Push, float Knockback)
{
	FVaelSpellHit Hit;
	Hit.Damage = Damage * Power * Grown;
	Hit.Element = EVaelElement::Fire;
	Hit.Knockback = Knockback;
	// Both hands in shadow form: the black steam leaves its mark on the enemy
	if (bShadow)
	{
		Hit.Status = EVaelStatus::Marked;
		Hit.StatusDuration = 4.0f;
	}
	UVaelCombatStatics::ApplySpellHit(Gardener.Get(), Enemy, Hit, Push);
	++Touched;
}

void AVaelSteamCrossing::Nurse(const FVector& Center, float Radius, float Share)
{
	AVaelCharacter* Her = Cast<AVaelCharacter>(Gardener.Get());
	if (Her == nullptr)
	{
		return;
	}
	if (bShadow)
	{
		Touched += VaelRoseCare::DrainAround(Her, Center, Radius, 6.0f * Power * Grown, 0.5f);
		return;
	}
	Touched += VaelRoseCare::HealAround(Her, Center, Radius, Share * Power * Grown);
}

void AVaelSteamCrossing::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Gardener.IsValid())
	{
		Destroy();
		return;
	}
	Age += DeltaSeconds;
	Beat = FMath::FInterpTo(Beat, 0.0f, DeltaSeconds, 3.5f);
	UpdatePlants();
	switch (Scene)
	{
	case EVaelSteamScene::Dragon:		TickDragon(DeltaSeconds); break;
	case EVaelSteamScene::StormPoppy:	TickPoppy(DeltaSeconds); break;
	case EVaelSteamScene::HotBells:		TickBells(DeltaSeconds); break;
	case EVaelSteamScene::MistEye:		TickEye(DeltaSeconds); break;
	case EVaelSteamScene::AshRose:		TickRose(DeltaSeconds); break;
	case EVaelSteamScene::GlassHouse:	TickGlassHouse(DeltaSeconds); break;
	case EVaelSteamScene::CloudVent:	TickVent(DeltaSeconds); break;
	default: break;
	}
	UpdatePuffs(DeltaSeconds);

	// The last steam drifts away before the scene is gone
	if (Age > Seconds + 2.5f)
	{
		Destroy();
	}
}

void AVaelSteamCrossing::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UE_LOG(LogVael, Log, TEXT("%s (%s) is gone after %.1f s, it touched %d"), *UEnum::GetValueAsString(Scene), bShadow ? TEXT("shadow") : TEXT("light"), Age, Touched);
	if (AVaelGlimmDome* Glass = Dome.Get())
	{
		Glass->Lower();
	}
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------- Dampfdrache

void AVaelSteamCrossing::BuildDragon()
{
	Seconds = 5.2f + 0.8f * (Grown - 1.0f);
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	Skull = AddPart(VaelAssets::LoadOptional(Settings->DragonSkullMesh), Wood);
	Jaw = AddPart(VaelAssets::LoadOptional(Settings->DragonJawMesh), Wood);
	for (int32 Index = 0; Index < SteamNeckStrands; ++Index)
	{
		Ropes.Add(AddRope(SteamNeckPieces, Index));
	}
	// The vines of the Taublatt wind up round the neck
	const UVaelPlantArmData* Dew = PlantA != nullptr && PlantA->GetName().Contains(TEXT("Taublatt")) ? PlantA.Get() : PlantB.Get();
	if (Dew != nullptr)
	{
		const UVaelPlantArmData* Look = Dew->GetLook(bShadow);
		UStaticMesh* Vine = !Look->ArmMeshes.IsEmpty() ? VaelAssets::LoadOptional(Look->ArmMeshes[0]) : nullptr;
		UMaterialInterface* VineLook = VaelAssets::LoadOptional(Look->Material);
		for (int32 Index = 0; Index < SteamVines && Vine != nullptr; ++Index)
		{
			Ropes.Add(AddRope(SteamNeckPieces, 0, VineLook, Vine));
		}
	}
	UMaterialInterface* Core = nullptr;
	UMaterialInterface* GlowLook = nullptr;
	VaelEffects::LoadLookMaterials(Core, GlowLook);
	for (int32 Index = 0; Index < 2 && GlowLook != nullptr; ++Index)
	{
		UStaticMeshComponent* Eye = VaelEffects::AddLookShape(this, GlowLook, bShadow ? SteamShade : SteamBlue, 0.0f);
		Eye->SetVisibility(true);
		Glows.Add(Eye);
	}
	AddPlant(TEXT("Glutdistel"), SteamRing(150.0f, 75.0f), 95.0f, 0.15f);
	AddPlant(TEXT("Glutdistel"), SteamRing(-95.0f, 85.0f), 80.0f, 0.3f);
	AddPlant(TEXT("Taublatt"), SteamRing(70.0f, 80.0f), 80.0f, 0.25f);
	AddPlant(TEXT("Taublatt"), SteamRing(-35.0f, 90.0f), 65.0f, 0.4f);
}

void AVaelSteamCrossing::TickDragon(float DeltaSeconds)
{
	const float Life = GetLife();
	const float JetFrom = 1.0f;
	const float JetTo = Seconds - SteamWitherTime - 0.4f;
	const bool bJet = Age > JetFrom && Age < JetTo;
	JawOpen = FMath::FInterpTo(JawOpen, bJet ? 1.0f : 0.0f, DeltaSeconds, bJet ? 14.0f : 8.0f);

	// It turns its head after the nearest enemy before it
	const AVaelCharacterBase* Prey = nullptr;
	float Best = 1100.0f;
	for (const AVaelCharacterBase* Enemy : FindEnemies(GetActorLocation(), 1100.0f))
	{
		const FVector To = Enemy->GetActorLocation() - GetActorLocation();
		if (FVector::DotProduct(To.GetSafeNormal2D(), GetActorForwardVector()) > 0.35f && To.Size2D() < Best)
		{
			Best = To.Size2D();
			Prey = Enemy;
		}
	}
	if (Prey != nullptr)
	{
		FRotator Turn = GetActorRotation();
		Turn.Yaw = FMath::FixedTurn(Turn.Yaw, (Prey->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 55.0f * DeltaSeconds);
		SetActorRotation(Turn);
	}

	// The neck: an S of wound roots out of the ground, rearing back before it breathes
	const float Rear = FMath::SmoothStep(0.45f, 0.95f, Age) * (1.0f - FMath::SmoothStep(JetFrom - 0.05f, JetFrom + 0.15f, Age));
	const float Sway = FMath::Sin(Age * 1.9f);
	const float Shake = bJet ? FMath::Sin(Age * 41.0f) : 0.0f;
	const auto Middle = [&](float Share)
	{
		const float X = -62.0f * FMath::Sin(Share * UE_PI * 0.95f) + FMath::Square(Share) * (62.0f - 55.0f * Rear);
		return FVector(X, 7.0f * Sway * Share * Share, -30.0f + 245.0f * Share + 12.0f * Rear * Share) * Wide;
	};
	const float Crept = FMath::SmoothStep(0.0f, 0.75f, Life);
	const float HeadGrown = FMath::SmoothStep(0.6f, 1.0f, Life);
	for (int32 Index = 0; Index < Ropes.Num(); ++Index)
	{
		const bool bVine = Index >= SteamNeckStrands;
		const auto On = [&](float Share)
		{
			const FVector Along = (Middle(Share + 0.02f) - Middle(Share - 0.02f)).GetSafeNormal();
			const FVector U = FVector::CrossProduct(Along, FVector::ForwardVector).GetSafeNormal();
			const FVector V = FVector::CrossProduct(Along, U);
			const float Angle = bVine ? (Index - SteamNeckStrands) * UE_TWO_PI / SteamVines - Share * 9.0f : Index * UE_TWO_PI / SteamNeckStrands + Share * (Index % 2 == 0 ? 4.6f : 3.4f);
			// Spread roots at the foot, slim under the head
			const float Out = (FMath::Lerp(23.0f, 13.0f, Share) + 34.0f * FMath::Square(FMath::Max(1.0f - Share * 5.0f, 0.0f))) * (bVine ? 1.45f : (Index == 0 ? 0.3f : 0.9f));
			return Middle(Share) + (U * FMath::Cos(Angle) + V * FMath::Sin(Angle)) * Out * Wide;
		};
		const auto Thick = [&](float Share) { return (bVine ? FMath::Lerp(1.6f, 0.7f, Share) : FMath::Lerp(1.6f, 0.95f, Share)) * Wide; };
		LayRope(Ropes[Index], On, Thick, Crept);
	}

	const float Scale = 0.86f * Wide * FMath::Max(HeadGrown, 0.01f);
	const FVector HeadAt = Middle(Crept);
	const FRotator Look(-7.0f + 13.0f * Rear + 0.7f * Shake, 5.0f * Sway, Shake);
	const FTransform Head(Look.Quaternion(), HeadAt + FVector(14.0f, 0.0f, 10.0f) * Scale, FVector(Scale));
	const float Open = JawOpen * 29.0f + 4.0f + 1.2f * Shake;
	if (Skull != nullptr && Jaw != nullptr)
	{
		Skull->SetVisibility(HeadGrown > 0.01f);
		Jaw->SetVisibility(HeadGrown > 0.01f);
		Skull->SetRelativeTransform(Head);
		Jaw->SetRelativeTransform(FTransform(Look.Quaternion() * FRotator(-Open, 0.0f, 0.0f).Quaternion(), Head.TransformPosition(SteamHinge), FVector(Scale)));
	}
	for (int32 Index = 0; Index < Glows.Num(); ++Index)
	{
		Glows[Index]->SetRelativeLocation(Head.TransformPosition(SteamEye * FVector(1.0f, Index == 0 ? 1.0f : -1.0f, 1.0f)));
		Glows[Index]->SetRelativeScale3D(FVector(FMath::Max(0.055f * Scale, 0.001f)));
		VaelEffects::SetLookGlow(Glows[Index], (2.0f + 5.0f * JawOpen) * HeadGrown);
	}
	if (Wood != nullptr)
	{
		Wood->SetScalarParameterValue(TEXT("Leuchten"), 0.6f + 1.2f * JawOpen);
	}

	const FVector Mouth = ToWorld(Head.TransformPosition(SteamMouth));
	const FVector Way = GetActorTransform().TransformVectorNoScale(FRotator(-6.0f, 5.0f * Sway, 0.0f).Vector());
	Light->SetWorldLocation(Mouth);
	Light->SetIntensity(45.0f * JawOpen * Life);
	if (bJet)
	{
		// The jet: thin and fast at the jaws, a wall of cloud at its end
		PuffDebt += DeltaSeconds * 78.0f;
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Way);
		while (PuffDebt >= 1.0f)
		{
			PuffDebt -= 1.0f;
			const FVector Scatter = Side * FMath::FRandRange(-0.1f, 0.1f) + FVector::UpVector * FMath::FRandRange(-0.07f, 0.07f);
			Puff(Mouth + Way * FMath::FRandRange(0.0f, 25.0f), (Way + Scatter).GetSafeNormal() * FMath::FRandRange(1650.0f, 2100.0f), FMath::FRandRange(1.2f, 1.9f), 26.0f, FMath::FRandRange(210.0f, 310.0f), 0.95f, 60.0f, 2.3f);
		}
		NextBeat -= DeltaSeconds;
		if (NextBeat <= 0.0f)
		{
			NextBeat = 0.2f;
			const float Reach = 900.0f * Wide;
			const FVector Flat = Way.GetSafeNormal2D();
			for (AVaelCharacterBase* Enemy : FindEnemies(Mouth, Reach))
			{
				const FVector To = (Enemy->GetActorLocation() - Mouth) * FVector(1.0f, 1.0f, 0.0f);
				const float Along = FVector::DotProduct(To, Flat);
				const float Aside = FMath::Abs(FVector::CrossProduct(Flat, To).Z);
				if (Along > -40.0f && Aside < 60.0f + 130.0f * Along / Reach + Enemy->GetSimpleCollisionRadius())
				{
					Scald(Enemy, 3.2f, Flat, 90.0f);
					Enemy->ApplyBlind(1.5f);
				}
			}
		}
	}
	else if (Age > 0.5f && Life > 0.5f)
	{
		// Steam out of the nostrils while it draws breath
		PuffDebt += DeltaSeconds * 14.0f;
		while (PuffDebt >= 1.0f)
		{
			PuffDebt -= 1.0f;
			Puff(Mouth + FVector(0.0f, 0.0f, 14.0f), Way * 70.0f + FVector(0.0f, 0.0f, 50.0f), 1.0f, 12.0f, 60.0f, 0.5f, 40.0f);
		}
	}
}

// ---------------------------------------------------------------- Gewittermohn

void AVaelSteamCrossing::BuildPoppy()
{
	Seconds = 6.6f + Grown - 1.0f;
	AddPlant(TEXT("Funkenmohn"), FVector::ZeroVector, 215.0f * Wide, 0.0f);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		AddPlant(TEXT("Taublatt"), SteamRing(40.0f + Index * 90.0f + FMath::FRandRange(-18.0f, 18.0f), FMath::FRandRange(80.0f, 125.0f)), FMath::FRandRange(50.0f, 85.0f), 0.2f + Index * 0.08f);
	}
	Light->SetRelativeLocation(FVector(0.0f, 0.0f, 190.0f));
}

void AVaelSteamCrossing::TickPoppy(float DeltaSeconds)
{
	const float Life = GetLife();
	const float Radius = 400.0f * Wide;
	const FVector Heart = GetActorLocation() + FVector(0.0f, 0.0f, 175.0f * Wide);
	const float BurstAt = 1.15f;
	if (!Plants.IsEmpty() && Plants[0].Mesh != nullptr)
	{
		// The blossom swells, trembles and bursts
		const float Swell = FMath::SmoothStep(0.7f, BurstAt, Age) * (1.0f - FMath::SmoothStep(BurstAt, BurstAt + 0.12f, Age));
		FTransform Now = Plants[0].Mesh->GetRelativeTransform();
		Now.SetScale3D(Now.GetScale3D() * (1.0f + Swell * (0.16f + 0.04f * FMath::Sin(Age * 60.0f))));
		Plants[0].Mesh->SetRelativeTransform(Now);
	}
	if (Passed(BurstAt, DeltaSeconds))
	{
		bBurst = true;
		Beat = 1.0f;
		for (int32 Index = 0; Index < 46; ++Index)
		{
			const FVector Out = (FMath::VRand() * FVector(1.0f, 1.0f, 0.5f)).GetSafeNormal();
			Puff(Heart + Out * 30.0f, Out * FMath::FRandRange(300.0f, 900.0f) * Wide, FMath::FRandRange(2.2f, 4.2f), 90.0f, FMath::FRandRange(260.0f, 380.0f), 0.85f, 5.0f, 2.6f);
		}
		FVaelDebris Petals;
		Petals.Count = 26;
		Petals.Spread = 25.0f;
		Petals.Speed = 420.0f;
		Petals.Lift = 380.0f;
		Petals.Gravity = 320.0f;
		Petals.Drag = 2.0f;
		Petals.Lifetime = 2.2f;
		Petals.MinSize = 12.0f;
		Petals.MaxSize = 26.0f;
		Petals.Color = FLinearColor(0.9f, 0.2f, 0.06f);
		if (UStaticMesh* Petal = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm/Funkenmohn/SM_Funkenmohn_Bluetenblatt.SM_Funkenmohn_Bluetenblatt"), nullptr, LOAD_Quiet | LOAD_NoWarn))
		{
			Petals.Meshes.Add(Petal);
		}
		AVaelDebrisBurst::Spawn(this, Heart, Petals);
		VaelEffects::PlaySound(this, VaelEffects::Load(EVaelElement::Fire).ImpactSound, Heart);
		for (AVaelCharacterBase* Enemy : FindEnemies(GetActorLocation(), Radius))
		{
			Scald(Enemy, 12.0f, (Enemy->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(), 220.0f);
			UVaelCombatStatics::ApplyStatus(Gardener.Get(), Enemy, EVaelStatus::Wet, 5.0f);
		}
	}
	if (bBurst && Age < Seconds - SteamWitherTime)
	{
		// The cloud stays and rolls; lightning leaps about in it and into whoever is inside
		PuffDebt += DeltaSeconds * 17.0f;
		while (PuffDebt >= 1.0f)
		{
			PuffDebt -= 1.0f;
			const FVector Out = SteamRing(FMath::FRandRange(0.0f, 360.0f), FMath::Sqrt(FMath::FRand()) * Radius * 0.8f, FMath::FRandRange(30.0f, 300.0f));
			Puff(GetActorLocation() + Out, FVector(Out.Y, -Out.X, 0.0f) * 0.15f, FMath::FRandRange(2.0f, 3.2f), 150.0f, FMath::FRandRange(240.0f, 340.0f), 0.62f, 6.0f, 0.4f);
		}
		NextBeat -= DeltaSeconds;
		if (NextBeat <= 0.0f)
		{
			NextBeat = FMath::FRandRange(0.28f, 0.45f);
			Beat = 1.0f;
			const FLinearColor Bolt = bShadow ? SteamShade : FLinearColor(0.6f, 0.78f, 1.0f);
			const TArray<AVaelCharacterBase*> Inside = FindEnemies(GetActorLocation(), Radius);
			if (!Inside.IsEmpty())
			{
				AVaelCharacterBase* Struck = Inside[FMath::RandRange(0, Inside.Num() - 1)];
				AVaelLightningBolt::Spawn(Gardener.Get(), Heart + FMath::VRand() * 60.0f, Struck->GetActorLocation(), Bolt, 0.28f, 0.9f, true, bShadow);
				FVaelSpellHit Hit;
				Hit.Damage = 7.0f * Power * Grown;
				Hit.Element = EVaelElement::Air;
				Hit.bLightning = true;
				UVaelCombatStatics::ApplySpellHit(Gardener.Get(), Struck, Hit, FVector::ZeroVector);
				Struck->ApplyBlind(1.0f);
				++Touched;
			}
			for (int32 Index = 0; Index < 2; ++Index)
			{
				const FVector End = GetActorLocation() + SteamRing(FMath::FRandRange(0.0f, 360.0f), FMath::FRandRange(0.5f, 0.95f) * Radius, FMath::FRandRange(20.0f, 330.0f));
				AVaelLightningBolt::Spawn(Gardener.Get(), Heart, End, Bolt, 0.25f, 0.6f, false, bShadow);
			}
		}
	}
	Light->SetLightColor(bBurst ? (bShadow ? SteamShade : FLinearColor(0.65f, 0.8f, 1.0f)) : SteamGlow);
	Light->SetIntensity((bBurst ? 7.0f + 42.0f * Beat : 35.0f * FMath::SmoothStep(0.6f, BurstAt, Age)) * Life);
}

// ---------------------------------------------------------------- Heisse Glocken

void AVaelSteamCrossing::BuildBells()
{
	Seconds = 7.5f + Grown - 1.0f;
	// Blossoms of the Mondtraufe bigger than a man hang out of the cloud, each at its own height
	const float Angles[] = { 10.0f, 135.0f, 250.0f };
	const float Heights[] = { 235.0f, 190.0f, 165.0f };
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const float Tall = Heights[Index] * Wide;
		AddPlant(TEXT("Mondtraufe"), SteamRing(Angles[Index], 60.0f + 95.0f * (Index > 0 ? 1.0f : 0.0f), BellCloud - Tall - 5.0f + Index * 18.0f), Tall, 0.5f + 0.18f * Index, FRotator(0.0f, Angles[Index] + 20.0f, 0.0f));
	}
	// The Glutdistel grows where the drops fall
	for (int32 Index = 0; Index < 4; ++Index)
	{
		AddPlant(TEXT("Glutdistel"), SteamRing(55.0f + Index * 88.0f, FMath::FRandRange(170.0f, 250.0f)), FMath::FRandRange(55.0f, 85.0f), 0.1f + Index * 0.1f);
	}
	UMaterialInterface* Core = nullptr;
	UMaterialInterface* GlowLook = nullptr;
	VaelEffects::LoadLookMaterials(Core, GlowLook);
	if (GlowLook != nullptr)
	{
		UMaterialInstanceDynamic* DropLook = UMaterialInstanceDynamic::Create(GlowLook, this);
		DropLook->SetVectorParameterValue(VaelEffects::LookColorParameter, bShadow ? SteamShade : SteamGlow);
		DropLook->SetScalarParameterValue(VaelEffects::LookGlowParameter, 5.0f);
		Drops = NewObject<UInstancedStaticMeshComponent>(this);
		Drops->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		Drops->SetMaterial(0, DropLook);
		Drops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Drops->SetCastShadow(false);
		Drops->SetupAttachment(RootComponent);
		Drops->RegisterComponent();
		for (int32 Index = 0; Index < SteamDrops; ++Index)
		{
			Drops->AddInstance(FTransform(FQuat::Identity, FVector(0.0f, 0.0f, -300.0f), FVector(0.001f)));
			DropPlaces.Add(FVector(0.0f, 0.0f, -300.0f));
			DropSpeeds.Add(0.0f);
		}
	}
	Light->SetRelativeLocation(FVector(0.0f, 0.0f, 200.0f));
}

void AVaelSteamCrossing::UpdateDrops(float DeltaSeconds)
{
	if (Drops == nullptr || Plants.Num() < 3)
	{
		return;
	}
	const bool bPours = Age > 1.3f && Age < Seconds - SteamWitherTime;
	TArray<FTransform> Transforms;
	for (int32 Index = 0; Index < DropPlaces.Num(); ++Index)
	{
		FVector& Place = DropPlaces[Index];
		float& Speed = DropSpeeds[Index];
		if (Place.Z <= 0.0f)
		{
			// Lands: a little steam, then it drips again from a rim
			if (Speed > 0.0f && Index % 4 == 0)
			{
				Puff(ToWorld(FVector(Place.X, Place.Y, 8.0f)), FVector(0.0f, 0.0f, 55.0f), 0.9f, 14.0f, 70.0f, 0.55f, 25.0f);
			}
			Speed = 0.0f;
			Place.Z = -300.0f;
			if (bPours && FMath::FRand() < DeltaSeconds * 3.5f)
			{
				const FGrown& Bell = Plants[Index % 3];
				Place = Bell.Place + SteamRing(FMath::FRandRange(0.0f, 360.0f), FMath::FRandRange(4.0f, 26.0f) * Bell.Size, FMath::FRandRange(0.0f, 25.0f));
				Speed = 60.0f;
			}
		}
		else
		{
			Speed += 900.0f * DeltaSeconds;
			Place.Z -= Speed * DeltaSeconds;
		}
		const bool bFalls = Place.Z > 0.0f;
		Transforms.Add(FTransform(FQuat::Identity, Place, bFalls ? FVector(0.022f, 0.022f, 0.035f + Speed * 0.00022f) : FVector(0.001f)));
	}
	Drops->BatchUpdateInstancesTransforms(0, Transforms, false, true, true);
}

void AVaelSteamCrossing::TickBells(float DeltaSeconds)
{
	const float Life = GetLife();
	const float Radius = 360.0f * Wide;
	if (Age < Seconds - SteamWitherTime)
	{
		// The cloud rolls up above, thick from the start
		PuffDebt += DeltaSeconds * (Age < 0.8f ? 55.0f : 17.0f);
		while (PuffDebt >= 1.0f)
		{
			PuffDebt -= 1.0f;
			const FVector Out = SteamRing(FMath::FRandRange(0.0f, 360.0f), FMath::Sqrt(FMath::FRand()) * Radius * 0.75f, BellCloud + FMath::FRandRange(-25.0f, 70.0f));
			Puff(ToWorld(Out), FVector(FMath::FRandRange(-14.0f, 14.0f), FMath::FRandRange(-14.0f, 14.0f), 0.0f), FMath::FRandRange(2.4f, 3.6f), 110.0f, FMath::FRandRange(200.0f, 290.0f), 0.85f, 2.0f, 0.2f);
		}
	}
	UpdateDrops(DeltaSeconds);
	if (Age > 1.5f && Age < Seconds - SteamWitherTime)
	{
		NextBeat -= DeltaSeconds;
		if (NextBeat <= 0.0f)
		{
			NextBeat = 0.5f;
			++Beats;
			for (AVaelCharacterBase* Enemy : FindEnemies(GetActorLocation(), Radius))
			{
				Scald(Enemy, 4.5f);
			}
			// What the Mondtraufe always does: whoever of her side stands under it is cleansed
			if (Beats % 2 == 0 && !bShadow)
			{
				VaelRoseCare::CleanseAround(Gardener.Get(), GetActorLocation(), Radius, 4.0f * Power);
			}
		}
	}
	Light->SetIntensity(28.0f * Life * (0.8f + 0.2f * FMath::Sin(Age * 6.0f)));
}

// ---------------------------------------------------------------- Dampfauge

void AVaelSteamCrossing::BuildEye()
{
	Seconds = 7.0f + Grown - 1.0f;
	UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Vael/Characters/Floromant/Dampf/M_Dampfauge.M_Dampfauge"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	EyeLook = Look != nullptr ? UMaterialInstanceDynamic::Create(Look, this) : nullptr;
	if (EyeLook != nullptr && bShadow)
	{
		EyeLook->SetVectorParameterValue(TEXT("Innen"), FLinearColor(1.0f, 0.12f, 0.05f));
		EyeLook->SetVectorParameterValue(TEXT("Aussen"), FLinearColor(0.25f, 0.02f, 0.2f));
	}
	EyeBall = AddPart(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")), EyeLook);
	EyeBall->SetCastShadow(false);
	EyeBall->SetVisibility(false);
	// The Glimmklee lights it from below
	for (int32 Index = 0; Index < 5; ++Index)
	{
		AddPlant(TEXT("Glimmklee"), SteamRing(Index * 72.0f + 20.0f, FMath::FRandRange(60.0f, 130.0f)), FMath::FRandRange(55.0f, 85.0f), 0.1f * Index);
	}
	Light->SetRelativeLocation(FVector(0.0f, 0.0f, 60.0f));
	Light->SetLightColor(bShadow ? SteamShade : FLinearColor(1.0f, 0.75f, 0.4f));
	NextBeat = 1.6f;
}

void AVaelSteamCrossing::TickEye(float DeltaSeconds)
{
	const float Life = GetLife();
	const float Size = 78.0f * Wide;
	const FVector At = GetActorLocation() + FVector(0.0f, 0.0f, 235.0f + 8.0f * FMath::Sin(Age * 1.3f));

	// It looks at the nearest enemy; with none about, ahead
	FVector Gaze = GetActorForwardVector();
	float Best = 1200.0f;
	for (const AVaelCharacterBase* Enemy : FindEnemies(At, 1200.0f))
	{
		const FVector To = Enemy->GetActorLocation() - At;
		if (To.Size2D() < Best)
		{
			Best = To.Size2D();
			Gaze = To.GetSafeNormal();
		}
	}
	if (Age < DeltaSeconds * 1.5f)
	{
		EyeBall->SetWorldRotation(Gaze.Rotation());
	}
	EyeBall->SetWorldRotation(FMath::RInterpTo(EyeBall->GetComponentRotation(), Gaze.Rotation() + FRotator(0.0f, 2.5f * FMath::Sin(Age * 2.7f), 0.0f), DeltaSeconds, 5.0f));
	EyeBall->SetWorldLocation(At);
	EyeBall->SetWorldScale3D(FVector(FMath::Max(Size * 2.0f / 100.0f * FMath::SmoothStep(0.1f, 0.6f, Life), 0.001f)));
	EyeBall->SetVisibility(Age > 0.5f && Life > 0.12f);

	// The lids: shut while it grows, a blink now and then, shut at the end
	const bool bShut = Age < 1.0f || Age > Seconds - SteamWitherTime || FMath::Fmod(Age, 2.6f) > 2.42f;
	Lid = FMath::FInterpTo(Lid, bShut ? 0.0f : 1.0f, DeltaSeconds, 14.0f);

	const FVector Front = EyeBall->GetForwardVector();
	const FVector Side = EyeBall->GetRightVector();
	const FVector Up = EyeBall->GetUpVector();
	if (Age < Seconds - SteamWitherTime * 0.5f)
	{
		// Two rows of steam before the ball make the almond of the lids; more of it closes round the back
		PuffDebt += DeltaSeconds * 95.0f;
		while (PuffDebt >= 1.0f)
		{
			PuffDebt -= 1.0f;
			const float Pick = FMath::FRand();
			if (Pick < 0.56f)
			{
				const float Along = FMath::FRandRange(-1.0f, 1.0f);
				const float Arch = (1.0f - Along * Along) * Lid * Size * 0.72f;
				const float Sign = Pick < 0.28f ? 1.0f : -1.0f;
				const float Puffy = FMath::FRandRange(80.0f, 125.0f) * Wide;
				const FVector Place = At + Front * Size * (1.02f - 0.35f * Along * Along) + Side * Along * Size * 1.5f + Up * Sign * (Arch + Puffy * 0.42f);
				Puff(Place, Up * Sign * 10.0f, FMath::FRandRange(0.7f, 1.0f), Puffy * 0.85f, Puffy * 1.1f, 0.9f, 0.0f, 0.5f);
			}
			else
			{
				const FVector Out = Side * FMath::FRandRange(-1.6f, 1.6f) + Up * FMath::FRandRange(-0.95f, 0.95f) - Front * FMath::FRandRange(0.5f, 1.5f);
				Puff(At + Out * Size, Out * 12.0f, FMath::FRandRange(1.2f, 1.8f), 130.0f * Wide, 215.0f * Wide, 0.9f, 4.0f, 0.5f);
			}
		}
	}
	if (EyeLook != nullptr)
	{
		EyeLook->SetScalarParameterValue(TEXT("Pupille"), FMath::Lerp(0.16f, 0.4f, Beat));
		EyeLook->SetScalarParameterValue(TEXT("Leuchten"), 0.55f + 1.6f * Beat);
	}
	Light->SetIntensity((16.0f + 55.0f * Beat) * Life);

	NextBeat -= DeltaSeconds;
	if (NextBeat <= 0.0f && Age < Seconds - SteamWitherTime)
	{
		// Whoever stands in its gaze looks into it and gets lost; the Glimmklee blinds them as well
		NextBeat = 1.3f;
		Beat = 1.0f;
		for (AVaelCharacterBase* Enemy : FindEnemies(At, 850.0f * Wide))
		{
			if (FVector::DotProduct((Enemy->GetActorLocation() - At).GetSafeNormal2D(), Front.GetSafeNormal2D()) > 0.45f)
			{
				UVaelCombatStatics::ApplyStatus(Gardener.Get(), Enemy, EVaelStatus::Confused, 2.6f);
				Enemy->ApplyBlind(1.0f);
				Scald(Enemy, 3.0f);
			}
		}
	}
}

// ---------------------------------------------------------------- Aschenrose

void AVaelSteamCrossing::BuildRose()
{
	Seconds = 7.6f + Grown - 1.0f;
	AddPlant(TEXT("Russrose"), FVector::ZeroVector, 290.0f * Wide, 0.0f);
	for (int32 Index = 0; Index < 5; ++Index)
	{
		AddPlant(TEXT("Glutdistel"), SteamRing(Index * 72.0f + 36.0f, 150.0f), FMath::FRandRange(50.0f, 75.0f), 0.25f + Index * 0.07f);
	}
	Light->SetRelativeLocation(FVector(45.0f, 0.0f, 210.0f));
	NextBeat = 1.1f;
}

void AVaelSteamCrossing::TickRose(float DeltaSeconds)
{
	const float Life = GetLife();
	const float Radius = 440.0f * Wide;
	if (!Plants.IsEmpty() && Plants[0].Mesh != nullptr)
	{
		FTransform Now = Plants[0].Mesh->GetRelativeTransform();
		Now.SetScale3D(Now.GetScale3D() * (1.0f + 0.09f * Beat));
		Plants[0].Mesh->SetRelativeTransform(Now);
	}
	NextBeat -= DeltaSeconds;
	if (NextBeat <= 0.0f && Age < Seconds - SteamWitherTime)
	{
		NextBeat = 1.25f;
		Beat = 1.0f;
		++Beats;
		// The geysers break open all round, on every beat in other places
		constexpr int32 Count = 7;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FVector At = ToWorld(SteamRing(Index * 360.0f / Count + Beats * 27.0f, (Index % 2 == 0 ? 0.52f : 0.86f) * Radius));
			FHitResult Ground;
			if (VaelGround::TraceGround(GetWorld(), At + FVector(0.0f, 0.0f, 250.0f), At - FVector(0.0f, 0.0f, 400.0f), Ground, this))
			{
				At = Ground.ImpactPoint;
			}
			for (int32 Step = 0; Step < 9; ++Step)
			{
				const float High = Step / 8.0f;
				Puff(At + FVector(0.0f, 0.0f, 5.0f), FVector(FMath::FRandRange(-25.0f, 25.0f), FMath::FRandRange(-25.0f, 25.0f), FMath::Lerp(160.0f, 1150.0f, High)), FMath::FRandRange(1.0f, 1.6f),
					24.0f, FMath::Lerp(80.0f, 190.0f, High), 0.85f, 20.0f, 2.4f);
			}
			FVaelDebris Stones;
			Stones.Count = 5;
			Stones.Spread = 14.0f;
			Stones.Speed = 130.0f;
			Stones.Lift = 420.0f;
			Stones.Lifetime = 0.9f;
			Stones.MinSize = 3.0f;
			Stones.MaxSize = 7.0f;
			Stones.Color = Index % 2 == 0 ? FLinearColor(0.12f, 0.09f, 0.07f) : FLinearColor(1.0f, 0.35f, 0.08f);
			Stones.Glow = Index % 2 == 0 ? 0.0f : 3.0f;
			AVaelDebrisBurst::Spawn(this, At, Stones);
		}
		for (AVaelCharacterBase* Enemy : FindEnemies(GetActorLocation(), Radius))
		{
			Scald(Enemy, 7.0f, (Enemy->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(), 160.0f);
		}
		Nurse(GetActorLocation(), Radius + 150.0f, 0.04f);
		if (Beats % 2 == 1)
		{
			VaelRoseCare::Petals(Gardener.Get(), ToWorld(FVector(0.0f, 0.0f, 220.0f)), Gardener->GetActorLocation(), bShadow, 8);
		}
		VaelEffects::PlaySound(this, VaelEffects::Load(EVaelElement::Water).ImpactSound, GetActorLocation());
	}
	Light->SetLightColor(FMath::Lerp(bShadow ? FLinearColor(0.8f, 0.03f, 0.05f) : FLinearColor(1.0f, 0.72f, 0.55f), bShadow ? SteamShade : SteamGlow, 0.65f));
	Light->SetIntensity((18.0f + 110.0f * Beat) * Life);
}

// ---------------------------------------------------------------- Glashaus

void AVaelSteamCrossing::BuildGlassHouse()
{
	Seconds = 8.5f + 1.5f * (Grown - 1.0f);
	const float Radius = 350.0f * Wide;
	for (int32 Index = 0; Index < SteamRibs; ++Index)
	{
		Ropes.Add(AddRope(6, Index));
	}
	AddPlant(TEXT("Russrose"), FVector(120.0f, 0.0f, 0.0f), 130.0f, 0.5f);
	for (int32 Index = 0; Index < SteamRibs; ++Index)
	{
		AddPlant(TEXT("Glimmklee"), SteamRing(Index * 360.0f / SteamRibs, Radius + 12.0f), FMath::FRandRange(55.0f, 85.0f), 0.05f * Index);
	}
	const UVaelPlantArmData* Glimm = PlantA != nullptr && PlantA->bShield ? PlantA.Get() : PlantB.Get();
	Dome = AVaelGlimmDome::Raise(Gardener.Get(), this, Glimm, EVaelSymbiosis::Glashaus, Radius, bShadow);
	// Who stands in it when it closes carries a little of its glass
	for (TActorIterator<AVaelCharacter> It(GetWorld()); It && !bShadow; ++It)
	{
		if (!It->IsDowned() && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < Radius)
		{
			It->AddHeartShield(It->GetMaxHealth() * 0.2f * Power * Grown, Seconds);
		}
	}
	Light->SetRelativeLocation(FVector(0.0f, 0.0f, 190.0f));
	Light->SetLightColor(bShadow ? SteamShade : FLinearColor(1.0f, 0.72f, 0.38f));
	NextBeat = 1.3f;
}

void AVaelSteamCrossing::TickGlassHouse(float DeltaSeconds)
{
	const float Life = GetLife();
	const float Radius = 350.0f * Wide;
	const float Crept = FMath::SmoothStep(0.0f, 1.0f, FMath::Min(Age, (Seconds - Age) / SteamWitherTime));
	for (int32 Index = 0; Index < Ropes.Num(); ++Index)
	{
		const float Around = Index * 360.0f / SteamRibs;
		const float Wave = Ropes[Index].Phase;
		// Each rib bends from its foot to the top, not quite even, and they wind into each other up there
		const auto On = [&](float Share)
		{
			const float Angle = Share * UE_HALF_PI * 1.02f;
			const float Off = 5.0f * FMath::Sin(Share * 9.0f + Wave) * (1.0f - Share);
			return SteamRing(Around + Off + 26.0f * FMath::Square(FMath::Square(Share)), FMath::Cos(Angle) * Radius * 1.01f + 4.0f, FMath::Sin(Angle) * Radius - 12.0f);
		};
		LayRope(Ropes[Index], On, [](float Share) { return FMath::Lerp(1.35f, 0.5f, Share); }, Crept);
	}
	if (Age > Seconds - SteamWitherTime && Dome.IsValid())
	{
		Dome->Lower();
		Dome = nullptr;
	}
	if (Age < Seconds - SteamWitherTime)
	{
		// Warm steam creeps along the glass and over the ground inside
		PuffDebt += DeltaSeconds * 15.0f;
		while (PuffDebt >= 1.0f)
		{
			PuffDebt -= 1.0f;
			const bool bLow = FMath::FRand() < 0.6f;
			const float Around = FMath::FRandRange(0.0f, 360.0f);
			const FVector At = bLow ? SteamRing(Around, FMath::FRandRange(0.35f, 0.95f) * Radius, 15.0f) : SteamRing(Around, Radius * 0.82f, FMath::FRandRange(60.0f, 190.0f));
			Puff(ToWorld(At), FVector(0.0f, 0.0f, 10.0f), FMath::FRandRange(2.0f, 3.4f), 60.0f, FMath::FRandRange(120.0f, 190.0f), 0.28f, 9.0f, 0.2f);
		}
		NextBeat -= DeltaSeconds;
		if (NextBeat <= 0.0f)
		{
			NextBeat = 1.0f;
			Beat = 1.0f;
			Nurse(GetActorLocation(), Radius, 0.035f);
		}
	}
	Light->SetIntensity((24.0f + 12.0f * Beat) * Life);
}

// ---------------------------------------------------------------- Wolkenschlot

void AVaelSteamCrossing::BuildVent()
{
	Seconds = 18.0f + 4.0f * (Grown - 1.0f);
	for (int32 Index = 0; Index < SteamVentStrands; ++Index)
	{
		Ropes.Add(AddRope(6, Index));
	}
	// The Raureifdorn bristles round the foot and up the trunk, the Firnglut burns between the roots and in the mouth
	for (int32 Index = 0; Index < 5; ++Index)
	{
		AddPlant(TEXT("Raureifdorn"), SteamRing(Index * 72.0f + 14.0f, FMath::FRandRange(125.0f, 170.0f)), FMath::FRandRange(95.0f, 150.0f), 0.3f + Index * 0.08f);
		AddPlant(TEXT("Firnglut"), SteamRing(Index * 72.0f + 50.0f, FMath::FRandRange(105.0f, 140.0f)), FMath::FRandRange(60.0f, 90.0f), 0.4f + Index * 0.08f);
	}
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const float Around = Index * 90.0f + 30.0f;
		const FRotator Lean = FRotationMatrix::MakeFromZX((SteamRing(Around, 1.0f) + FVector(0.0f, 0.0f, 0.75f)).GetSafeNormal(), FVector::UpVector).Rotator();
		AddPlant(TEXT("Raureifdorn"), SteamRing(Around, 52.0f, VentHeight * (0.45f + 0.13f * Index)), 85.0f, 0.75f + Index * 0.08f, Lean);
	}
	AddPlant(TEXT("Firnglut"), FVector(0.0f, 0.0f, VentHeight - 62.0f), 75.0f, 0.95f, FRotator(0.0f, 33.0f, 0.0f));
	Light->SetRelativeLocation(FVector(0.0f, 0.0f, VentHeight + 25.0f));
	Light->SetAttenuationRadius(1300.0f);
}

void AVaelSteamCrossing::TickVent(float DeltaSeconds)
{
	const float Life = GetLife();
	const float Crept = FMath::SmoothStep(0.0f, 1.0f, FMath::Min(Age / 1.1f, (Seconds - Age) / SteamWitherTime));
	const bool bBlows = Age > 1.1f && Age < Seconds - SteamWitherTime - 1.0f;
	// It works like a throat: a swelling runs up the trunk and out at the top
	const float Swallow = FMath::Fmod(Age * 1.15f, 1.4f);
	for (int32 Index = 0; Index < Ropes.Num(); ++Index)
	{
		const float Start = Index * 360.0f / SteamVentStrands;
		const float Own = Ropes[Index].Phase;
		const auto On = [&](float Share)
		{
			const float Foot = 95.0f * FMath::Square(FMath::Max(1.0f - Share * 2.4f, 0.0f));
			const float Lip = 30.0f * FMath::Square(FMath::Max((Share - 0.74f) / 0.26f, 0.0f));
			const float Bulge = bBlows ? 12.0f * FMath::Exp(-FMath::Square((Share - Swallow) * 7.0f)) : 0.0f;
			const float Off = 5.0f * FMath::Sin(Share * 11.0f + Own);
			return SteamRing(Start + Share * 115.0f + Off, 44.0f + Foot + Lip + Bulge, -18.0f + (VentHeight + 14.0f * FMath::Sin(Own * 3.0f)) * Share) + FVector(13.0f * FMath::Sin(Share * 2.6f), 9.0f * FMath::Sin(Share * 3.4f), 0.0f);
		};
		LayRope(Ropes[Index], On, [](float Share) { return FMath::Lerp(2.5f, 1.05f, Share); }, Crept);
	}
	if (Wood != nullptr)
	{
		Wood->SetScalarParameterValue(TEXT("Leuchten"), bBlows ? 1.2f + 0.5f * FMath::Sin(Age * 7.0f) : 0.5f);
	}

	const FVector Mouth = ToWorld(FVector(0.0f, 0.0f, VentHeight));
	if (bBlows)
	{
		// Steam into the sky; the higher it gets the slower, and up there it spreads into a cloud
		PuffDebt += DeltaSeconds * 34.0f;
		while (PuffDebt >= 1.0f)
		{
			PuffDebt -= 1.0f;
			if (FMath::FRand() < 0.55f)
			{
				Puff(Mouth + SteamRing(FMath::FRandRange(0.0f, 360.0f), 15.0f), FVector(FMath::FRandRange(-35.0f, 35.0f), FMath::FRandRange(-35.0f, 35.0f), FMath::FRandRange(820.0f, 980.0f)), FMath::FRandRange(1.7f, 2.2f),
					55.0f, FMath::FRandRange(230.0f, 330.0f), 0.9f, 0.0f, 0.75f);
			}
			else if (Age > 2.2f)
			{
				const float Spread = FMath::Min((Age - 2.2f) / 4.0f, 1.0f) * 620.0f;
				const FVector Out = SteamRing(FMath::FRandRange(0.0f, 360.0f), FMath::Sqrt(FMath::FRand()) * Spread, VentCloud + FMath::FRandRange(-60.0f, 60.0f));
				Puff(ToWorld(Out), FVector(Out.X, Out.Y, 0.0f) * 0.1f, FMath::FRandRange(3.8f, 5.2f), 260.0f, FMath::FRandRange(480.0f, 680.0f), 0.8f, 0.0f, 0.1f);
			}
		}
		// The foot of the chimney is no place to stand for an enemy
		NextBeat -= DeltaSeconds;
		if (NextBeat <= 0.0f)
		{
			NextBeat = 1.0f;
			for (AVaelCharacterBase* Enemy : FindEnemies(GetActorLocation(), 260.0f))
			{
				Scald(Enemy, 5.0f, (Enemy->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(), 300.0f);
			}
			if (Age > VentRainAt)
			{
				// Rain: it wets every enemy under the cloud (lightning hits them harder) and puts fires out; for friends it is warm
				++Beats;
				for (AVaelCharacterBase* Enemy : FindEnemies(GetActorLocation(), 1000.0f))
				{
					UVaelCombatStatics::ApplyStatus(Gardener.Get(), Enemy, bShadow ? EVaelStatus::Marked : EVaelStatus::Wet, 3.0f);
					++Touched;
				}
				AVaelGroundArea::ExtinguishFires(GetWorld(), GetActorLocation(), 1000.0f);
				if (Beats % 2 == 0)
				{
					Nurse(GetActorLocation(), 1000.0f, 0.02f);
				}
			}
		}
	}
	if (Passed(VentRainAt, DeltaSeconds))
	{
		AVaelWeatherRain::SpawnPatch(GetWorld(), GetActorLocation(), 1000.0f, Seconds - VentRainAt - 0.5f, true);
	}
	Light->SetIntensity((bBlows ? 60.0f + 15.0f * FMath::Sin(Age * 9.0f) : 15.0f) * Life);
}
