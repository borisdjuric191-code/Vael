// Copyright Epic Games, Inc. All Rights Reserved.

#include "Engineer/VaelEngineerStage2Actors.h"
#include "Combat/VaelCharacterBase.h"
#include "Combat/VaelCombatStatics.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engineer/VaelEngineerComponent.h"
#include "Engineer/VaelEngineerGear.h"
#include "EngineUtils.h"
#include "Magic/VaelDebrisBurst.h"
#include "Magic/VaelGroundArea.h"
#include "Magic/VaelMagicSettings.h"
#include "Magic/VaelSpellEffects.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraSystem.h"
#include "Player/VaelCharacter.h"
#include "UObject/ConstructorHelpers.h"
#include "VaelAssets.h"

namespace
{
	/** The Glutei: how far it feels warmth, how fast it crawls, how close it bursts, its fire round, how long it waits (s) */
	// 11.12. (Boris): it feels enemies up to 30 m away and digs to them, seen only as a furrow with its glowing back in it
	constexpr float EggSense = 3000.0f;
	constexpr float EggCrawl = 520.0f;
	constexpr float EggWake = 0.25f;
	constexpr float EggDiveTime = 0.3f;
	constexpr float EggSinkTime = 0.3f;
	/** How deep its middle lies (cm; the egg is 52 high): half out while it waits, its back out while it digs, out on breaking out */
	constexpr float EggRestDepth = 3.0f;
	constexpr float EggDigDepth = 17.0f;
	constexpr float EggBreakHeight = 22.0f;
	constexpr float EggDustEvery = 0.1f;
	constexpr int32 EggClods = 9;
	constexpr float EggRimRadius = 30.0f;
	constexpr float EggRockMeshSize = 230.0f;
	const FLinearColor EggEarthColor(0.16f, 0.12f, 0.09f);
	const FLinearColor EggDustColor(0.5f, 0.4f, 0.3f);
	constexpr float EggBurstReach = 80.0f;
	/** Seconds it swells and flares before it bursts (above ground) */
	constexpr float EggSwell = 0.35f;
	constexpr float EggBurstRadius = 230.0f;
	/** The fire a burst egg leaves: radius, seconds, damage a second */
	constexpr float EggFireRadius = 160.0f;
	constexpr float EggFireSeconds = 8.0f;
	constexpr float EggFireDamage = 8.0f;
	constexpr float EggLife = 30.0f;
	/** The wind devils: small and big radius, life (s), speed, how often they cut, how hard they pull light enemies */
	constexpr float DevilRadius = 150.0f;
	constexpr float BigDevilRadius = 300.0f;
	constexpr float DevilLife = 3.0f;
	constexpr float BigDevilLife = 5.0f;
	constexpr float DevilSpeed = 550.0f;
	constexpr float BigDevilSpeed = 320.0f;
	constexpr float DevilCutEvery = 0.3f;
	constexpr float DevilPull = 260.0f;
	/** Enemies up to this collision radius are light enough to be pulled in */
	constexpr float LightRadius = 70.0f;
	const TCHAR* const SickleMesh = TEXT("/Game/Vael/Characters/Ingenieur/Werkstuecke/SM_Ing_Doppelsichel_Tripo.SM_Ing_Doppelsichel_Tripo");

	bool IsFoe(const AActor* Thrower, const AVaelCharacterBase* Each)
	{
		return Each != nullptr && !Each->IsA<AVaelCharacter>() && Each->GetHealth() > 0.0f && UVaelCombatStatics::CanDamage(Thrower, Each);
	}
}

// ---------------------------------------------------------------- Glutei

AVaelGlutEgg::AVaelGlutEgg()
{
	PrimaryActorTick.bCanEverTick = true;
	// The actor stands on the ground; the egg sits in it as deep as it is dug in (half out while it waits, only its back while it digs)
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetupAttachment(Root);
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Body);
	Glow->SetLightColor(FLinearColor(1.0f, 0.42f, 0.1f));
	Glow->SetIntensity(1800.0f);
	Glow->SetAttenuationRadius(220.0f);
	Glow->SetCastShadows(false);
}

AVaelGlutEgg* AVaelGlutEgg::Lay(UVaelEngineerComponent* Engineer, const FVector& Location, float InDamage)
{
	UWorld* World = Engineer != nullptr ? Engineer->GetWorld() : nullptr;
	if (World == nullptr)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVaelGlutEgg* Egg = World->SpawnActor<AVaelGlutEgg>(AVaelGlutEgg::StaticClass(), Location, FRotator::ZeroRotator, Params);
	if (Egg == nullptr)
	{
		return nullptr;
	}
	Egg->Engineer = Engineer;
	Egg->Damage = InDamage;
	// Its own egg (2026-12-11, Blender: leathery slag plates, the brood glowing in the seams); the old glass ball stays as fallback
	if (UStaticMesh* Own = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vael/Characters/Ingenieur/Glutkrone/Glutei/SM_Ing_Glutei.SM_Ing_Glutei"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Egg->Body->SetStaticMesh(Own);
		Egg->Shell = UMaterialInstanceDynamic::Create(Own->GetMaterial(0), Egg);
		Egg->Body->SetMaterial(0, Egg->Shell);
		Egg->SetGlow(1.0f, 0.0f);
	}
	else if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Egg->Body->SetStaticMesh(Mesh);
		Egg->bSphere = true;
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Vael/Refugium/Glutkammer/Probe/M_GK_Glas.M_GK_Glas"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Base, Egg);
			Dynamic->SetVectorParameterValue(TEXT("Farbe"), FLinearColor(0.35f, 0.08f, 0.01f));
			Dynamic->SetVectorParameterValue(TEXT("Rand"), FLinearColor(2.4f, 0.8f, 0.12f));
			Egg->Body->SetMaterial(0, Dynamic);
		}
		Egg->SetGlow(1.0f, 0.0f);
	}
	Egg->BuildMound();
	return Egg;
}

void AVaelGlutEgg::BuildMound()
{
	// Clods of earth thrown up round it, like the mound of the Glutkriecher: the rock of the earth orb if the project has it
	UMaterialInterface* Core = nullptr;
	UMaterialInterface* Glowing = nullptr;
	VaelEffects::LoadLookMaterials(Core, Glowing);
	UStaticMesh* Rock = VaelAssets::LoadOptional(UVaelMagicSettings::Get()->ElementOrbRockMesh);
	ClodMeshSize = Rock != nullptr ? EggRockMeshSize : 100.0f;
	for (int32 Index = 0; Index < EggClods; ++Index)
	{
		UStaticMeshComponent* Clod = VaelEffects::AddLookShape(this, Core, EggEarthColor * FMath::FRandRange(0.5f, 0.85f), 0.0f);
		if (Rock != nullptr)
		{
			Clod->SetStaticMesh(Rock);
		}
		Clod->SetCastShadow(true);
		const float Angle = UE_TWO_PI * (Index + FMath::FRandRange(-0.3f, 0.3f)) / EggClods;
		ClodPlaces.Add(FVector(FMath::Cos(Angle), FMath::Sin(Angle), FMath::FRandRange(0.0f, UE_TWO_PI)));
		ClodSizes.Add(FVector(FMath::FRandRange(13.0f, 24.0f), FMath::FRandRange(11.0f, 21.0f), FMath::FRandRange(6.0f, 11.0f)));
		ClodTurns.Add(FRotator(FMath::FRandRange(-25.0f, 25.0f), FMath::FRandRange(0.0f, 360.0f), FMath::FRandRange(-25.0f, 25.0f)));
		Clods.Add(Clod);
	}
	ShowMound(0.0f, 0.0f);
}

void AVaelGlutEgg::ShowMound(float Rim, float Plough)
{
	// Rim: the ring of clods round the crater it struck (0 none); Plough: the bow wave while it digs, clods heaved and rolled ahead
	for (int32 Index = 0; Index < Clods.Num(); ++Index)
	{
		const FVector& Place = ClodPlaces[Index];
		const float Ahead = FMath::Max(0.0f, Place.X);
		const float Radius = FMath::Lerp(EggRimRadius, EggRimRadius * 1.3f, Plough) * (1.0f + 0.15f * FMath::Sin(Churn * 4.3f + Place.Z * 1.7f) * Plough);
		const float Size = Rim * (1.0f + Plough * (0.6f * Ahead - 0.35f)) * (1.0f + 0.1f * Plough * FMath::Sin(Churn * 9.0f + Place.Z));
		const float Heave = FMath::Abs(FMath::Sin(Churn * 5.5f + Place.Z)) * 7.0f * Plough;
		const float Roll = Churn * (Index % 2 == 0 ? 160.0f : -120.0f) * Plough;
		UStaticMeshComponent* Clod = Clods[Index];
		Clod->SetVisibility(Size > 0.05f);
		Clod->SetRelativeLocation(FVector(Place.X * Radius, Place.Y * Radius, ClodSizes[Index].Z * 0.2f * Size + Heave - 3.0f));
		Clod->SetRelativeRotation(ClodTurns[Index] + FRotator(Roll, Roll * 0.4f, 0.0f));
		Clod->SetRelativeScale3D(ClodSizes[Index] * FMath::Max(Size, 0.01f) / ClodMeshSize);
	}
}

bool AVaelGlutEgg::FindGround(const FVector& Near, FVector& OutGround) const
{
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(GlutEggGround), false, this);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Near + FVector(0.0f, 0.0f, 150.0f), Near - FVector(0.0f, 0.0f, 400.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		OutGround = Hit.ImpactPoint;
		return true;
	}
	OutGround = Near;
	return false;
}

void AVaelGlutEgg::PushInto(const FVector& Ground)
{
	bCarried = false;
	SinkAge = 0.0f;
	SinkFrom = GetActorLocation();
	FindGround(Ground, SinkTo);
	// it strikes in a little askew, as a thrown stone would
	RestTilt = FRotator(FMath::FRandRange(12.0f, 22.0f) * (FMath::RandBool() ? 1.0f : -1.0f), FMath::FRandRange(0.0f, 360.0f), FMath::FRandRange(-10.0f, 10.0f));
}

void AVaelGlutEgg::SetUnderground(bool bUnder)
{
	bUnderground = bUnder;
}

void AVaelGlutEgg::SetGlow(float Glut, float Swell)
{
	if (Shell != nullptr)
	{
		Shell->SetScalarParameterValue(TEXT("Glut"), Glut);
	}
	// it breathes: wider as it fills, a little taller as it empties
	const FVector Base = bSphere ? FVector(0.42f, 0.42f, 0.55f) : FVector::OneVector;
	Body->SetRelativeScale3D(Base * FVector(1.0f + Swell, 1.0f + Swell, 1.0f + Swell * 0.6f));
	Glow->SetIntensity(1200.0f * Glut);
}

void AVaelGlutEgg::PlaceBody(float Depth, const FRotator& Tilt)
{
	// Depth: how far its middle lies under the ground (+) or above it (-)
	Body->SetRelativeLocation(FVector(0.0f, 0.0f, -Depth));
	Body->SetRelativeRotation(Tilt);
}

AVaelCharacterBase* AVaelGlutEgg::GetPrey() const
{
	return Prey.Get();
}

AVaelCharacterBase* AVaelGlutEgg::FindPrey() const
{
	const UVaelEngineerComponent* Eng = Engineer.Get();
	const AActor* Thrower = Eng != nullptr ? Eng->GetOwner() : nullptr;
	AVaelCharacterBase* Best = nullptr;
	float BestScore = 1.0e9f;
	for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
	{
		AVaelCharacterBase* Each = *It;
		if (!IsFoe(Thrower, Each) || UVaelCombatStatics::HasStatus(Each, EVaelStatus::Wet) || UVaelCombatStatics::HasStatus(Each, EVaelStatus::Frozen))
		{
			continue;
		}
		const float Distance = FVector::Dist2D(Each->GetActorLocation(), GetActorLocation());
		if (Distance > EggSense)
		{
			continue;
		}
		// the warmest first: burning enemies count as half as far
		const float Score = Distance * (UVaelCombatStatics::HasStatus(Each, EVaelStatus::Burning) ? 0.5f : 1.0f);
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Each;
		}
	}
	return Best;
}

void AVaelGlutEgg::ThrowEarth(const FVector& At, int32 Count, float Lift, float Glowing)
{
	FVaelDebris Earth;
	Earth.Count = Count;
	Earth.Spread = 30.0f;
	Earth.Speed = 200.0f;
	Earth.Lift = Lift;
	Earth.MinSize = 3.0f;
	Earth.MaxSize = 8.0f;
	Earth.Lifetime = 0.9f;
	Earth.RockShare = 0.5f;
	Earth.Color = EggEarthColor;
	Earth.Glow = Glowing;
	AVaelDebrisBurst::Spawn(this, At, Earth);
}

void AVaelGlutEgg::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (!Engineer.IsValid() || Age > EggLife)
	{
		Destroy();
		return;
	}
	// on the tip of the sting it only glows
	if (bCarried)
	{
		PlaceBody(0.0f, FRotator::ZeroRotator);
		SetGlow(3.0f + 0.6f * FMath::Sin(Age * 20.0f), 0.0f);
		return;
	}
	// laid on the ground without the sting: it strikes in where it lies
	if (!bSettled && SinkAge < 0.0f)
	{
		PushInto(GetActorLocation());
	}
	// pushed into the ground it drives in, turning, until half of it is in the earth; clods fly up round it
	if (SinkAge >= 0.0f)
	{
		SinkAge += DeltaSeconds;
		const float T = FMath::Clamp(SinkAge / EggSinkTime, 0.0f, 1.0f);
		const float Ease = FMath::InterpEaseIn(0.0f, 1.0f, T, 2.0f);
		SetActorLocation(FMath::Lerp(SinkFrom, SinkTo, Ease));
		PlaceBody(Ease * EggRestDepth, FRotator(RestTilt.Pitch * Ease, SinkAge * 900.0f + RestTilt.Yaw, RestTilt.Roll * Ease));
		SetGlow(2.5f, 0.0f);
		if (T >= 1.0f)
		{
			SinkAge = -1.0f;
			bSettled = true;
			SetActorLocation(SinkTo);
			PlaceBody(EggRestDepth, RestTilt);
			RimGrow = 0.0f;
			const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();
			VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->DustBurstEffect), SinkTo, FRotator::ZeroRotator, EggDustColor, 38.0f);
			VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->DustPuffEffect), SinkTo, FRotator::ZeroRotator, EggDustColor, 35.0f);
			ThrowEarth(SinkTo + FVector(0.0f, 0.0f, 8.0f), 7, 300.0f, 0.0f);
		}
		return;
	}
	// the clods of the crater are thrown up quickly, then lie
	RimGrow = FMath::Min(1.0f, RimGrow + DeltaSeconds * 6.0f);

	// the swell before the burst: out of the earth under its prey the plates part, the brood flares white-hot
	if (SwellAge >= 0.0f)
	{
		SwellAge += DeltaSeconds;
		const float T = FMath::Clamp(SwellAge / EggSwell, 0.0f, 1.0f);
		const float Rise = FMath::InterpEaseOut(0.0f, 1.0f, FMath::Clamp(SwellAge / 0.15f, 0.0f, 1.0f), 2.0f);
		PlaceBody(FMath::Lerp(EggDigDepth, -EggBreakHeight, Rise), FRotator(0.0f, Age * 200.0f * T, FMath::Sin(Age * 60.0f) * 6.0f * T));
		SetGlow(1.5f + 6.0f * T * T, 0.28f * FMath::InterpEaseIn(0.0f, 1.0f, T, 2.0f) + 0.03f * FMath::Sin(Age * 60.0f) * T);
		ShowMound(1.0f - Rise, 0.0f);
		if (T >= 1.0f)
		{
			Burst();
		}
		return;
	}

	if (Age >= NextLook)
	{
		NextLook = Age + 0.25f;
		AVaelCharacterBase* Warmest = FindPrey();
		if (Warmest != nullptr && !Prey.IsValid())
		{
			WokeAt = Age;
		}
		Prey = Warmest != nullptr ? Warmest : Prey.Get();
		if (Prey.IsValid() && (Prey->GetHealth() <= 0.0f || UVaelCombatStatics::HasStatus(Prey.Get(), EVaelStatus::Wet)))
		{
			Prey.Reset();
		}
	}
	AVaelCharacterBase* Target = Prey.Get();
	if (Age >= NextLog && FParse::Param(FCommandLine::Get(), TEXT("VaelSchwanzLog")))
	{
		NextLog = Age + 0.2f;
		UE_LOG(LogTemp, Display, TEXT("[Ei] age %.2f at %s dig %.2f body z %.1f prey %.0f cm"), Age, *GetActorLocation().ToCompactString(), Dig,
			Body->GetComponentLocation().Z - GetActorLocation().Z, Target != nullptr ? FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) : -1.0f);
	}

	// how deep it is dug in: half out while it waits, only its glowing back while it digs
	const float WantDig = Target != nullptr && Age - WokeAt >= EggWake ? 1.0f : 0.0f;
	Dig = FMath::FInterpConstantTo(Dig, WantDig, DeltaSeconds, 1.0f / EggDiveTime);
	SetUnderground(Dig > 0.5f);
	Churn += DeltaSeconds * Dig;

	// it breathes like the eggs in the queen's chambers, slow while it waits, quick and bright while it hunts; when it wakes
	// to a prey it jerks once, hard, before it dives
	const bool bHunting = Target != nullptr;
	const float Breath = FMath::Sin(Age * (bHunting ? 9.0f : 2.6f));
	const float Twitch = FMath::Max(0.0f, 1.0f - (Age - WokeAt) / EggWake);
	SetGlow((bHunting ? 2.2f : 0.8f) + (bHunting ? 0.6f : 0.3f) * Breath + 2.0f * Twitch, 0.025f * Breath + 0.1f * Twitch * FMath::Sin(Age * 70.0f));
	const float Heave = FMath::Sin(Age * 13.0f) * 2.5f * Dig;
	PlaceBody(FMath::Lerp(EggRestDepth, EggDigDepth, Dig) + Heave, FRotator(FMath::Lerp(RestTilt.Pitch, -8.0f, Dig), FMath::Lerp(RestTilt.Yaw, 0.0f, Dig), FMath::Lerp(RestTilt.Roll, FMath::Sin(Age * 18.0f) * 8.0f, Dig)));
	ShowMound(RimGrow, Dig);

	if (Target == nullptr)
	{
		// lost its prey under the earth: it stays where it is, its back out of the ground, and waits again
		return;
	}
	FVector Way = Target->GetActorLocation() - GetActorLocation();
	Way.Z = 0.0f;
	if (Way.Size() <= EggBurstReach + Target->GetSimpleCollisionRadius() * 0.5f && Dig >= 1.0f)
	{
		// it breaks out of the earth under the prey, swells and flares for a breath, and bursts
		SwellAge = 0.0f;
		const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();
		VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->DustBurstEffect), GetActorLocation(), FRotator::ZeroRotator, EggDustColor, 60.0f);
		ThrowEarth(GetActorLocation() + FVector(0.0f, 0.0f, 10.0f), 9, 420.0f, 0.3f);
		return;
	}
	// waking and diving: it holds still
	if (Dig < 1.0f)
	{
		return;
	}
	// under the earth it ploughs towards its prey, its back and the light of the brood above it, a furrow of dust behind it
	const FVector Step = Way.GetSafeNormal() * FMath::Min(EggCrawl * DeltaSeconds, Way.Size());
	FVector Ground;
	FindGround(GetActorLocation() + Step, Ground);
	SetActorLocationAndRotation(Ground, FRotator(0.0f, Way.Rotation().Yaw, 0.0f));
	if (Age >= NextDust)
	{
		NextDust = Age + EggDustEvery;
		const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();
		const FVector Ahead = Ground + Way.GetSafeNormal() * 25.0f;
		VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->DustPuffEffect), Ground, FRotator::ZeroRotator, EggDustColor, 30.0f);
		ThrowEarth(Ahead + FVector(0.0f, 0.0f, 4.0f), 3, 260.0f, 0.0f);
	}
}

void AVaelGlutEgg::Burst()
{
	bBurst = true;
	UVaelEngineerComponent* Eng = Engineer.Get();
	const AActor* Thrower = Eng != nullptr ? Eng->GetOwner() : nullptr;
	const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();
	const FVector At = Body->GetComponentLocation();
	// a blast of flame, the dust and the glowing shards of the shell
	VaelEffects::SpawnAt(this, VaelEffects::Load(EVaelElement::Fire).Impact, At, FRotator::ZeroRotator, FLinearColor(1.0f, 0.42f, 0.08f), EggBurstRadius * 0.7f);
	VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->DustBurstEffect), GetActorLocation(), FRotator::ZeroRotator, FLinearColor(1.0f, 0.4f, 0.08f), EggBurstRadius * 0.6f);
	ThrowEarth(At, 10, 520.0f, 2.5f);
	// it leaves a fire where it burst, which the Glutkrone can draw back into his plates (Boris 11.12.: the round goes on)
	AVaelGroundArea::SpawnArea(GetWorld(), GetActorLocation(), EVaelElement::Fire, EggFireRadius, EggFireSeconds, EggFireDamage, Cast<APawn>(const_cast<AActor*>(Thrower)));
	for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
	{
		if (Eng != nullptr && IsFoe(Thrower, *It) && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < EggBurstRadius + It->GetSimpleCollisionRadius())
		{
			// as a Glutladung: fire and burning; no weapon, so it feeds no chamber
			Eng->ApplyHit(*It, It->GetActorLocation(), Damage, TEXT("Brand"), GetActorLocation(), NAME_None);
		}
	}
	Destroy();
}

// ---------------------------------------------------------------- wind devils

AVaelWindDevil::AVaelWindDevil()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	BladeA = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BladeA"));
	BladeB = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BladeB"));
	for (UStaticMeshComponent* Blade : { BladeA.Get(), BladeB.Get() })
	{
		Blade->SetupAttachment(Root);
		Blade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Funnel(TEXT("/Game/Vael/Characters/Ingenieur/Aschenjaeger/Federsturm/SM_AJ2_Wirbel.SM_AJ2_Wirbel"));
	FunnelOuter = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FunnelOuter"));
	FunnelInner = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FunnelInner"));
	for (UStaticMeshComponent* Part : { FunnelOuter.Get(), FunnelInner.Get() })
	{
		Part->SetupAttachment(Root);
		Part->SetStaticMesh(Funnel.Object);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);
		Part->SetRelativeLocation(FVector(0.0f, 0.0f, -30.0f));
	}
}

AVaelWindDevil* AVaelWindDevil::Release(UVaelEngineerComponent* Engineer, const FVector& From, const FVector& InDirection, float InDamage, bool bInBig)
{
	UWorld* World = Engineer != nullptr ? Engineer->GetWorld() : nullptr;
	if (World == nullptr)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVaelWindDevil* Devil = World->SpawnActor<AVaelWindDevil>(AVaelWindDevil::StaticClass(), From, FRotator::ZeroRotator, Params);
	if (Devil == nullptr)
	{
		return nullptr;
	}
	Devil->Engineer = Engineer;
	Devil->Direction = InDirection.GetSafeNormal2D().IsNearlyZero() ? FVector::ForwardVector : InDirection.GetSafeNormal2D();
	Devil->Damage = InDamage;
	Devil->bBig = bInBig;
	Devil->Radius = bInBig ? BigDevilRadius : DevilRadius;
	Devil->Life = bInBig ? BigDevilLife : DevilLife;
	Devil->Speed = bInBig ? BigDevilSpeed : DevilSpeed;
	if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, SickleMesh, nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		const float Scale = bInBig ? 1.3f : 0.8f;
		Devil->BladeA->SetStaticMesh(Mesh);
		Devil->BladeB->SetStaticMesh(Mesh);
		Devil->BladeA->SetRelativeScale3D(FVector(Scale));
		Devil->BladeB->SetRelativeScale3D(FVector(Scale));
	}
	return Devil;
}

void AVaelWindDevil::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	UVaelEngineerComponent* Eng = Engineer.Get();
	if (Eng == nullptr || Age > Life)
	{
		Destroy();
		return;
	}
	const AActor* Thrower = Eng->GetOwner();
	// it wanders on, swaying a little, and its blades whirl round it, two rings at different heights
	const FVector Sway = FVector::CrossProduct(FVector::UpVector, Direction) * FMath::Sin(Age * 3.0f) * 40.0f * DeltaSeconds * 3.0f;
	SetActorLocation(GetActorLocation() + Direction * Speed * DeltaSeconds + Sway);
	const float Spin = Age * (bBig ? 620.0f : 900.0f);
	const float Ring = Radius * 0.55f;
	BladeA->SetRelativeLocation(FRotator(0.0f, Spin, 0.0f).RotateVector(FVector(Ring, 0.0f, 40.0f)));
	BladeB->SetRelativeLocation(FRotator(0.0f, Spin + 180.0f, 0.0f).RotateVector(FVector(Ring * 0.7f, 0.0f, 120.0f)));
	BladeA->SetRelativeRotation(FRotator(0.0f, Spin * 2.0f, 0.0f));
	BladeB->SetRelativeRotation(FRotator(0.0f, -Spin * 2.0f, 0.0f));

	// the funnel grows out of the ground, turns and thins away at the end
	if (WindMaterials.IsEmpty())
	{
		for (UStaticMeshComponent* Part : { FunnelOuter.Get(), FunnelInner.Get() })
		{
			for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
			{
				WindMaterials.Add(Part->CreateDynamicMaterialInstance(Slot));
			}
		}
	}
	const float Grown = FMath::SmoothStep(0.0f, 1.0f, FMath::Min(Age / 0.35f + 0.15f, (Life - Age) / 0.6f));
	const float Wide = Radius * 0.8f / 50.0f * FMath::Lerp(0.6f, 1.0f, Grown);
	const float High = (bBig ? 3.4f : 2.1f) * FMath::Lerp(0.4f, 1.0f, Grown);
	FunnelOuter->SetRelativeScale3D(FVector(Wide, Wide, High));
	FunnelInner->SetRelativeScale3D(FVector(Wide * 0.7f, Wide * 0.7f, High * 1.1f));
	FunnelOuter->SetRelativeRotation(FRotator(4.0f * FMath::Sin(Age * 2.6f), 0.0f, 4.0f * FMath::Cos(Age * 2.1f)).Quaternion() * FRotator(0.0f, Spin * 0.7f, 0.0f).Quaternion());
	FunnelInner->SetRelativeRotation(FRotator(0.0f, Spin, 0.0f));
	const FLinearColor WindColor = bBurning ? FLinearColor(0.75f, 0.26f, 0.07f) : bSmoking ? FLinearColor(0.13f, 0.12f, 0.12f) : FLinearColor(0.34f, 0.31f, 0.29f);
	for (int32 Index = 0; Index < WindMaterials.Num(); ++Index)
	{
		if (WindMaterials[Index] != nullptr)
		{
			WindMaterials[Index]->SetScalarParameterValue(TEXT("Dichte"), Grown * (Index % 2 == 0 ? 1.5f : 0.55f));
			WindMaterials[Index]->SetVectorParameterValue(TEXT("Farbe"), Index < 2 || bBurning ? WindColor : FLinearColor(0.055f, 0.045f, 0.045f));
		}
	}

	// what it crosses it takes along: fire makes it burn, smoke makes it blind (Umwelt)
	bBurning |= AVaelGroundArea::IsFireNear(GetWorld(), GetActorLocation(), Radius * 0.3f);
	bSmoking |= Eng->IsSmokeAt(GetActorLocation());
	if (Age >= NextPuff)
	{
		NextPuff = Age + 0.12f;
		const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();
		const FLinearColor Tint = bBurning ? FLinearColor(0.9f, 0.35f, 0.08f) : bSmoking ? FLinearColor(0.2f, 0.19f, 0.18f) : FLinearColor(0.42f, 0.4f, 0.38f);
		const FVector Puff = GetActorLocation() + FRotator(0.0f, Spin, 0.0f).RotateVector(FVector(Radius * 0.4f, 0.0f, FMath::FRandRange(0.0f, 160.0f)));
		VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->SteamEffect), Puff, FRotator::ZeroRotator, Tint, Radius * 0.35f);
	}
	// light enemies are drawn into its middle; every so often all inside are cut
	const bool bCut = Age >= NextCut;
	if (bCut)
	{
		NextCut = Age + DevilCutEvery;
	}
	for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
	{
		AVaelCharacterBase* Each = *It;
		if (!IsFoe(Thrower, Each))
		{
			continue;
		}
		FVector ToMiddle = GetActorLocation() - Each->GetActorLocation();
		ToMiddle.Z = 0.0f;
		if (ToMiddle.Size() > Radius + Each->GetSimpleCollisionRadius())
		{
			continue;
		}
		if (Each->GetSimpleCollisionRadius() <= LightRadius && ToMiddle.Size() > 30.0f)
		{
			Each->SetActorLocation(Each->GetActorLocation() + ToMiddle.GetSafeNormal() * DevilPull * DeltaSeconds, true);
		}
		if (bCut)
		{
			++Cuts;
			Eng->ApplyHit(Each, Each->GetActorLocation(), Damage, bBurning ? FName(TEXT("Brand")) : bSmoking ? FName(TEXT("Rauch")) : VaelEngineerGear::Standard, GetActorLocation(), NAME_None);
		}
	}
}
