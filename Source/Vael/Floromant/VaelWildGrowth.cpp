// Copyright Epic Games, Inc. All Rights Reserved.

#include "Floromant/VaelWildGrowth.h"
#include "Combat/VaelCharacterBase.h"
#include "Combat/VaelCombatStatics.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Creatures/VaelCreature.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Floromant/VaelPlantArmData.h"
#include "Magic/VaelCloudCards.h"
#include "Magic/VaelDebrisBurst.h"
#include "Magic/VaelLightningBolt.h"
#include "Magic/VaelMagicSettings.h"
#include "Magic/VaelSpellEffects.h"
#include "Magic/VaelSurfacePool.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/VaelCharacter.h"
#include "UI/VaelCombatTextSubsystem.h"
#include "VaelAssets.h"
#include "Vael.h"
#include "World/VaelGround.h"

namespace
{
	/** Seconds the plants take to grow and to wither, and the bladder to fly */
	constexpr float WildGrow = 0.6f;
	constexpr float WildWither = 0.8f;
	constexpr float WildFlight = 0.4f;

	/** A blow weaker than this slips past the bubbles, so a scratch doesn't cost one */
	constexpr float WildScratch = 1.0f;

	/** Enemies this near to the pitcher stand in its honey */
	constexpr float WildHoneyPool = 230.0f;

	/** Rest of the candle between two bolts */
	constexpr float WildBoltRest = 0.35f;

	/** How long the gas hangs on after the last bubble */
	constexpr float WildGasRest = 2.0f;

	const FLinearColor WildHoney(0.75f, 0.32f, 0.04f);
	const FLinearColor WildAcid(0.45f, 0.02f, 0.06f);

	UStaticMesh* WildSphere()
	{
		return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	}

	UMaterialInterface* WildLook(const TCHAR* Path)
	{
		return LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_Quiet | LOAD_NoWarn);
	}

	/** Where it lands: at the nearest enemy ahead, or this far ahead, on the ground */
	FVector WildAim(APawn* Gardener, const FVector& Muzzle, const FVector& Flat, float Reach, float Otherwise)
	{
		FVector Place = Muzzle + Flat * FMath::Min(Otherwise, Reach);
		float Best = Reach;
		for (TActorIterator<AVaelCharacterBase> It(Gardener->GetWorld()); It; ++It)
		{
			const FVector To = It->GetActorLocation() - Muzzle;
			const AVaelCreature* Creature = Cast<AVaelCreature>(*It);
			if (It->IsDefeated() || To.Size2D() >= Best || FMath::Abs(To.Z) > 400.0f || FVector::DotProduct(To.GetSafeNormal2D(), Flat) < 0.85f
				|| !UVaelCombatStatics::CanDamage(Gardener, *It) || (Creature != nullptr && Creature->IsHiddenFromAim()))
			{
				continue;
			}
			Best = To.Size2D();
			Place = It->GetActorLocation();
		}
		FHitResult Ground;
		if (VaelGround::TraceGround(Gardener->GetWorld(), Place + FVector(0.0f, 0.0f, 250.0f), Place - FVector(0.0f, 0.0f, 1500.0f), Ground, Gardener))
		{
			Place = Ground.ImpactPoint;
		}
		return Place;
	}
}

AVaelWildGrowth::AVaelWildGrowth()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

AVaelWildGrowth* AVaelWildGrowth::Make(EVaelWildKind InKind, APawn* InGardener, const UVaelPlantArmData* InPlant, const FVector& Place, float InPower, bool bInShadow, AActor* InFriend)
{
	FActorSpawnParameters Parameters;
	Parameters.Owner = InGardener;
	Parameters.Instigator = InGardener;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVaelWildGrowth* Grown = InGardener->GetWorld()->SpawnActor<AVaelWildGrowth>(AVaelWildGrowth::StaticClass(), FTransform(Place), Parameters);
	if (Grown != nullptr)
	{
		Grown->Kind = InKind;
		Grown->Gardener = InGardener;
		Grown->Plant = InPlant;
		Grown->Friend = InFriend;
		Grown->Power = InPower;
		Grown->bShadow = bInShadow;
		Grown->Start = Place;
		Grown->Radius = InPlant->SpecialRadius;
		Grown->Seconds = InPlant->SpecialSeconds;
		Grown->Damage = InPlant->SpecialDamage * InPower;
	}
	return Grown;
}

bool AVaelWildGrowth::Grow(APawn* InGardener, const UVaelPlantArmData* InPlant, const FVector& Muzzle, const FVector& Direction, float InPower, bool bInShadow, float Reach)
{
	if (InGardener == nullptr || InPlant == nullptr || InGardener->GetWorld() == nullptr)
	{
		return false;
	}
	UWorld* World = InGardener->GetWorld();
	const FVector Flat = Direction.GetSafeNormal2D();

	if (InPlant->Special == EVaelArmSpecial::Bubbles && !bInShadow)
	{
		// The friend she points at, else whoever near has the fewest bubbles, herself too
		AVaelCharacter* Best = nullptr;
		AVaelWildGrowth* BestRing = nullptr;
		float BestScore = TNumericLimits<float>::Max();
		for (TActorIterator<AVaelCharacter> It(World); It; ++It)
		{
			const FVector To = It->GetActorLocation() - InGardener->GetActorLocation();
			if (It->IsDowned() || To.Size2D() > Reach)
			{
				continue;
			}
			AVaelWildGrowth* Ring = nullptr;
			int32 Whole = 0;
			for (TActorIterator<AVaelWildGrowth> Other(World); Other; ++Other)
			{
				if (Other->Kind == EVaelWildKind::Bubbles && Other->Friend.Get() == *It && Other->Seconds - Other->Age > 0.3f)
				{
					Ring = *Other;
					for (const FBubble& Each : Ring->Bubbles)
					{
						Whole += Each.bWhole ? 1 : 0;
					}
				}
			}
			const bool bAhead = *It != InGardener && FVector::DotProduct(To.GetSafeNormal2D(), Flat) > 0.9f;
			const float Score = Whole * 10000.0f + To.Size2D() - (bAhead ? 5000.0f : 0.0f);
			if (Score < BestScore)
			{
				BestScore = Score;
				Best = *It;
				BestRing = Ring;
			}
		}
		if (Best == nullptr)
		{
			return false;
		}
		if (BestRing != nullptr)
		{
			// the same ring fills up again
			for (int32 Index = 0; Index < BestRing->Bubbles.Num(); ++Index)
			{
				BestRing->Bubbles[Index].bWhole = true;
				BestRing->Skins[Index]->SetVisibility(true);
			}
			BestRing->Age = FMath::Min(BestRing->Age, 0.4f);
			return true;
		}
		AVaelWildGrowth* Ring = Make(EVaelWildKind::Bubbles, InGardener, InPlant, Best->GetActorLocation(), InPower, false, Best);
		if (Ring != nullptr)
		{
			Ring->Build();
		}
		return Ring != nullptr;
	}

	EVaelWildKind NewKind = EVaelWildKind::GasBubbles;
	FVector Place = Muzzle;
	switch (InPlant->Special)
	{
	case EVaelArmSpecial::Bubbles:	break;
	case EVaelArmSpecial::Honey:	NewKind = EVaelWildKind::Pitcher; Place = WildAim(InGardener, Muzzle, Flat, Reach, 600.0f); break;
	case EVaelArmSpecial::Smoke:	NewKind = EVaelWildKind::Smoke; Place = WildAim(InGardener, Muzzle, Flat, Reach, 700.0f); break;
	case EVaelArmSpecial::WeatherCandle:
	{
		// it stands by her side, where the blows fall
		NewKind = EVaelWildKind::Candle;
		const FVector Beside = Muzzle + Flat * 260.0f;
		FHitResult Ground;
		Place = VaelGround::TraceGround(World, Beside + FVector(0.0f, 0.0f, 250.0f), Beside - FVector(0.0f, 0.0f, 1500.0f), Ground, InGardener) ? Ground.ImpactPoint : Beside;
		break;
	}
	default: return false;
	}

	// one pitcher and one candle at a time: the old one withers
	if (NewKind == EVaelWildKind::Pitcher || NewKind == EVaelWildKind::Candle)
	{
		for (TActorIterator<AVaelWildGrowth> It(World); It; ++It)
		{
			if (It->Kind == NewKind && It->Gardener == InGardener)
			{
				It->Age = FMath::Max(It->Age, It->Seconds - WildWither);
			}
		}
	}
	AVaelWildGrowth* Grown = Make(NewKind, InGardener, InPlant, Place, InPower, bInShadow);
	if (Grown == nullptr)
	{
		return false;
	}
	Grown->Start = Muzzle;
	Grown->SetActorRotation(Flat.Rotation());
	Grown->Build();
	return true;
}

float AVaelWildGrowth::OnBlow(AVaelCharacterBase* Struck, AActor* Striker, float Damage, bool bOverTime)
{
	if (Struck == nullptr || Damage <= 0.0f || bOverTime || Striker == nullptr || Striker == Struck || Struck->GetWorld() == nullptr)
	{
		return Damage;
	}
	for (TActorIterator<AVaelWildGrowth> It(Struck->GetWorld()); It; ++It)
	{
		if (It->Kind == EVaelWildKind::Candle && It->Age < It->Seconds - WildWither && FVector::Dist2D(It->GetActorLocation(), Struck->GetActorLocation()) <= It->Radius)
		{
			It->Strikers.AddUnique(Striker);
		}
		else if (It->Kind == EVaelWildKind::Bubbles && It->Friend.Get() == Struck && Damage >= WildScratch)
		{
			int32 Whole = 0;
			for (const FBubble& Each : It->Bubbles)
			{
				Whole += Each.bWhole ? 1 : 0;
			}
			if (Whole > It->Popping)
			{
				++It->Popping;
				Damage = 0.0f;
			}
		}
	}
	return Damage;
}

// ---------------------------------------------------------------- Building

void AVaelWildGrowth::AddBubbles(int32 Count, float Size)
{
	UMaterialInterface* Look = WildLook(Kind == EVaelWildKind::Smoke ? TEXT("/Game/Vael/Characters/Floromant/Wildwuchs/MI_WW_Rauchblase.MI_WW_Rauchblase")
		: Kind == EVaelWildKind::GasBubbles ? TEXT("/Game/Vael/Characters/Floromant/Wildwuchs/MI_WW_Gasblase.MI_WW_Gasblase")
		: TEXT("/Game/Vael/Characters/Floromant/Wildwuchs/MI_WW_Blase.MI_WW_Blase"));
	for (int32 Index = 0; Index < Count; ++Index)
	{
		UStaticMeshComponent* Skin = NewObject<UStaticMeshComponent>(this);
		Skin->SetMobility(EComponentMobility::Movable);
		Skin->SetStaticMesh(WildSphere());
		if (Look != nullptr)
		{
			Skin->SetMaterial(0, Look);
		}
		Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Skin->SetCanEverAffectNavigation(false);
		Skin->SetCastShadow(false);
		Skin->SetUsingAbsoluteLocation(true);
		Skin->SetUsingAbsoluteRotation(true);
		Skin->SetUsingAbsoluteScale(true);
		Skin->SetupAttachment(RootComponent);
		Skin->RegisterComponent();
		Skin->SetWorldScale3D(FVector(0.01f));
		Skins.Add(Skin);

		FBubble& Bubble = Bubbles.AddDefaulted_GetRef();
		Bubble.Size = Size * FMath::FRandRange(0.82f, 1.18f);
		Bubble.Phase = UE_TWO_PI * Index / FMath::Max(Count, 1) + FMath::FRandRange(-0.25f, 0.25f);
		Bubble.Place = GetActorLocation();
	}
}

void AVaelWildGrowth::AddBody(float Height)
{
	UStaticMesh* Mesh = VaelAssets::LoadOptional(Plant->TipMesh);
	if (Mesh == nullptr)
	{
		return;
	}
	Body = NewObject<UStaticMeshComponent>(this);
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetStaticMesh(Mesh);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);
	Body->SetupAttachment(RootComponent);
	Body->RegisterComponent();
	BodySize = Height / FMath::Max(Mesh->GetBounds().BoxExtent.Z * 2.0f, 1.0f);
	Body->SetRelativeScale3D(FVector(0.001f));
	Body->SetRelativeRotation(FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f));

	FVaelDebris Clods;
	Clods.Count = 14;
	Clods.Spread = 30.0f;
	Clods.Speed = 170.0f;
	Clods.Lift = 220.0f;
	Clods.Lifetime = 0.8f;
	Clods.MinSize = 2.0f;
	Clods.MaxSize = 6.0f;
	Clods.Color = FLinearColor(0.14f, 0.1f, 0.07f);
	AVaelDebrisBurst::Spawn(this, GetActorLocation() + FVector(0.0f, 0.0f, 8.0f), Clods);
}

void AVaelWildGrowth::AddPuffs(int32 Count)
{
	UMaterialInterface* CloudMaterial = VaelAssets::LoadOptional(UVaelMagicSettings::Get()->CloudCardMaterial);
	if (CloudMaterial == nullptr)
	{
		return;
	}
	UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(CloudMaterial, this);
	FLinearColor Tint(0.16f, 0.15f, 0.15f);
	if (Kind == EVaelWildKind::GasBubbles)
	{
		Tint = FLinearColor(0.42f, 0.33f, 0.14f);
	}
	else if (bShadow)
	{
		Tint = FLinearColor(0.2f, 0.1f, 0.26f);
	}
	Look->SetVectorParameterValue(TEXT("Farbe"), Tint);
	Cards = NewObject<UVaelCloudCardsComponent>(this);
	Cards->SetupAttachment(RootComponent);
	Cards->SetUsingAbsoluteLocation(true);
	Cards->SetUsingAbsoluteRotation(true);
	Cards->SetUsingAbsoluteScale(true);
	Cards->RegisterComponent();
	Cards->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	Cards->Init(Look);
	Puffs.SetNum(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Cards->AddCard(GetActorLocation(), 1.0f, 0.0f);
	}
}

void AVaelWildGrowth::Build()
{
	switch (Kind)
	{
	case EVaelWildKind::Bubbles:
		AddBubbles(FMath::Max(Plant->SpecialCount, 1), 46.0f);
		break;
	case EVaelWildKind::GasBubbles:
	{
		AddBubbles(FMath::Max(Plant->SpecialCount, 1), 52.0f);
		AddPuffs(48);
		Seconds = 6.0f;
		const FVector Ahead = GetActorForwardVector();
		for (int32 Index = 0; Index < Bubbles.Num(); ++Index)
		{
			const float Side = Bubbles.Num() > 1 ? Index / (Bubbles.Num() - 1.0f) - 0.5f : 0.0f;
			Bubbles[Index].Place = Start + Ahead * 30.0f;
			Bubbles[Index].Way = Ahead.RotateAngleAxis(Side * 44.0f, FVector::UpVector) * 420.0f;
		}
		break;
	}
	case EVaelWildKind::Pitcher:
	{
		AddBody(165.0f);
		// the honey: a pool of its own, and drops that fall from the lid
		if (UMaterialInterface* Liquid = WildLook(bShadow ? TEXT("/Game/Vael/Characters/Floromant/Wildwuchs/MI_WW_Schlundsaft.MI_WW_Schlundsaft")
			: TEXT("/Game/Vael/Characters/Floromant/Wildwuchs/MI_WW_Honig.MI_WW_Honig")))
		{
			UVaelSurfacePoolComponent* Pool = NewObject<UVaelSurfacePoolComponent>(this);
			Pool->SetupAttachment(RootComponent);
			Pool->SetUsingAbsoluteScale(true);
			Pool->RegisterComponent();
			Pool->SetWorldScale3D(FVector::OneVector);
			Pool->Spread(Liquid, WildHoneyPool, Seconds);
		}
		UMaterialInterface* Core = nullptr;
		UMaterialInterface* Glow = nullptr;
		VaelEffects::LoadLookMaterials(Core, Glow);
		for (int32 Index = 0; Index < 5; ++Index)
		{
			if (UStaticMeshComponent* Drop = VaelEffects::AddLookShape(this, Core, bShadow ? WildAcid : WildHoney, 0.15f))
			{
				Drop->SetHiddenInGame(false);
				Drops.Add(Drop);
			}
		}
		VaelEffects::PlaySound(this, VaelEffects::Load(EVaelElement::Water).CastSound, GetActorLocation());
		break;
	}
	case EVaelWildKind::Smoke:
		AddBubbles(1, 44.0f);
		AddPuffs(90);
		Seconds += WildFlight;
		break;
	case EVaelWildKind::Candle:
		AddBody(205.0f);
		Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->SetRelativeLocation(FVector(0.0f, 0.0f, 190.0f));
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetCastShadows(false);
		Light->SetIntensity(0.0f);
		Light->SetAttenuationRadius(Radius * 1.2f);
		Light->SetLightColor(Plant->GetColor(bShadow));
		Light->RegisterComponent();
		break;
	}
}

// ---------------------------------------------------------------- Puffs

void AVaelWildGrowth::Puff(const FVector& Place, const FVector& Velocity, float Life, float Size, float Solid)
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
	New.Size = Size;
	New.Solid = Solid;
}

void AVaelWildGrowth::TickPuffs(float DeltaSeconds)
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
		Each.Velocity *= FMath::Exp(-2.4f * DeltaSeconds);
		Each.Place += (Each.Velocity + FVector(0.0f, 0.0f, 12.0f)) * DeltaSeconds;
		Cards->SetCard(Index, Each.Place, Each.Size * (0.35f + 0.65f * FMath::Sqrt(Share)),
			Each.Solid * FMath::Min(Share * 7.0f, 1.0f) * FMath::Min((1.0f - Share) * 2.2f, 1.0f));
	}
	Cards->Commit();
}

TArray<AVaelCharacterBase*> AVaelWildGrowth::FindNear(const FVector& Center, float Within, bool bSeeks) const
{
	TArray<AVaelCharacterBase*> Found;
	for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
	{
		const AVaelCreature* Creature = Cast<AVaelCreature>(*It);
		const FVector To = It->GetActorLocation() - Center;
		if (!It->IsDefeated() && To.Size2D() <= Within && FMath::Abs(To.Z) <= 500.0f && UVaelCombatStatics::CanDamage(Gardener.Get(), *It)
			&& (!bSeeks || Creature == nullptr || !Creature->IsHiddenFromAim()))
		{
			Found.Add(*It);
		}
	}
	Found.Sort([&Center](const AVaelCharacterBase& A, const AVaelCharacterBase& B)
	{
		return FVector::DistSquared2D(A.GetActorLocation(), Center) < FVector::DistSquared2D(B.GetActorLocation(), Center);
	});
	return Found;
}

// ---------------------------------------------------------------- What they do

void AVaelWildGrowth::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (!Gardener.IsValid() || Plant == nullptr)
	{
		Destroy();
		return;
	}

	if (Body != nullptr)
	{
		// It shoots up thin, overshoots a little and fills out; withering it sinks back
		const float Up = FMath::Clamp(Age / WildGrow, 0.0f, 1.0f);
		const float Down = FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp((Seconds - Age) / WildWither, 0.0f, 1.0f));
		const float Tall = FMath::Max((1.0f - FMath::Pow(1.0f - Up, 3.0f) * FMath::Cos(Up * 5.0f)) * Down, 0.001f) * BodySize;
		const float Thick = FMath::Max(Up * Up * Down, 0.001f) * BodySize;
		Body->SetRelativeScale3D(FVector(Thick, Thick, Tall));
	}

	Beat -= DeltaSeconds;
	Rest -= DeltaSeconds;
	switch (Kind)
	{
	case EVaelWildKind::Bubbles:	TickBubbles(DeltaSeconds); break;
	case EVaelWildKind::GasBubbles:	TickGas(DeltaSeconds); break;
	case EVaelWildKind::Pitcher:	TickPitcher(DeltaSeconds); break;
	case EVaelWildKind::Smoke:		TickSmoke(DeltaSeconds); break;
	case EVaelWildKind::Candle:		TickCandle(DeltaSeconds); break;
	}
	TickPuffs(DeltaSeconds);

	if (Age >= Seconds && !IsActorBeingDestroyed())
	{
		Destroy();
	}
}

void AVaelWildGrowth::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UE_LOG(LogVael, Log, TEXT("%s (%s) is gone after %.1f s, it touched %d"), *UEnum::GetValueAsString(Kind), bShadow ? TEXT("shadow") : TEXT("light"), Age, Touched);
	Super::EndPlay(EndPlayReason);
}

void AVaelWildGrowth::PopBubble(int32 Index)
{
	FBubble& Bubble = Bubbles[Index];
	Bubble.bWhole = false;
	Skins[Index]->SetVisibility(false);
	++Touched;

	// the skin tears into fine drops, and the air in it throws back whoever stands near
	FVaelDebris Drizzle;
	Drizzle.Count = 18;
	Drizzle.Spread = Bubble.Size * 0.5f;
	Drizzle.Speed = 260.0f;
	Drizzle.Lift = 90.0f;
	Drizzle.Lifetime = 0.45f;
	Drizzle.MinSize = 1.0f;
	Drizzle.MaxSize = 3.0f;
	Drizzle.Color = FLinearColor(0.75f, 0.72f, 0.6f);
	AVaelDebrisBurst::Spawn(this, Bubble.Place, Drizzle);
	const FVector Center = GetActorLocation();
	for (AVaelCharacterBase* Enemy : FindNear(Center, Radius))
	{
		FVaelSpellHit Blast;
		Blast.Damage = Damage;
		Blast.Element = EVaelElement::Air;
		Blast.Knockback = 750.0f;
		UVaelCombatStatics::ApplySpellHit(Gardener.Get(), Enemy, Blast, (Enemy->GetActorLocation() - Center).GetSafeNormal2D());
	}
	UVaelCombatTextSubsystem::PostPickup(Friend.Get(), NSLOCTEXT("VaelWild", "Caught", "Aufgefangen"), Plant->GetColor(false));
	VaelEffects::PlaySound(this, VaelEffects::Load(EVaelElement::Air).CastSound, Bubble.Place);
}

void AVaelWildGrowth::TickBubbles(float DeltaSeconds)
{
	const AVaelCharacter* Her = Cast<AVaelCharacter>(Friend.Get());
	if (Her == nullptr || Her->IsDowned())
	{
		Destroy();
		return;
	}
	SetActorLocation(Her->GetActorLocation());
	int32 Whole = 0;
	for (int32 Index = 0; Index < Bubbles.Num(); ++Index)
	{
		FBubble& Bubble = Bubbles[Index];
		// they lag a little behind her steps, each at its own height
		const float Angle = Bubble.Phase + Age * 0.9f;
		const FVector Goal = Her->GetActorLocation() + FVector(FMath::Cos(Angle) * 82.0f, FMath::Sin(Angle) * 82.0f, 18.0f + 26.0f * FMath::Sin(Age * 1.3f + Index * 2.1f));
		Bubble.Place = FMath::VInterpTo(Bubble.Place, Goal, DeltaSeconds, 9.0f);
		const float Grown = FMath::Clamp(Age / 0.35f, 0.0f, 1.0f) * FMath::Clamp((Seconds - Age) / 0.3f, 0.0f, 1.0f);
		const float Wobble = 0.05f * FMath::Sin(Age * 5.0f + Index * 1.7f);
		Skins[Index]->SetWorldLocation(Bubble.Place);
		Skins[Index]->SetWorldScale3D(FVector(1.0f + Wobble, 1.0f + Wobble, 1.0f - Wobble) * FMath::Max(Bubble.Size * Grown / 100.0f, 0.001f));
		Whole += Bubble.bWhole ? 1 : 0;
	}
	for (int32 Index = 0; Index < Bubbles.Num() && Popping > 0; ++Index)
	{
		if (Bubbles[Index].bWhole)
		{
			--Popping;
			--Whole;
			PopBubble(Index);
		}
	}
	Popping = 0;
	if (Whole <= 0)
	{
		Destroy();
	}
}

void AVaelWildGrowth::BurstGas(int32 Index)
{
	FBubble& Bubble = Bubbles[Index];
	Bubble.bWhole = false;
	Skins[Index]->SetVisibility(false);
	const TArray<AVaelCharacterBase*> Around = FindNear(Bubble.Place, Radius);
	const bool bFire = Around.ContainsByPredicate([](const AVaelCharacterBase* Enemy) { return UVaelCombatStatics::HasStatus(Enemy, EVaelStatus::Burning); });
	for (AVaelCharacterBase* Enemy : Around)
	{
		++Touched;
		FVaelSpellHit Gas;
		Gas.Damage = Damage * (bFire ? 2.5f : 1.0f);
		Gas.Element = bFire ? EVaelElement::Fire : EVaelElement::Air;
		Gas.Knockback = bFire ? 600.0f : 60.0f;
		Gas.Status = bFire ? EVaelStatus::Burning : EVaelStatus::Slowed;
		Gas.StatusDuration = 2.5f;
		Gas.StatusDamagePerSecond = bFire ? 2.0f * Power : 0.0f;
		UVaelCombatStatics::ApplySpellHit(Gardener.Get(), Enemy, Gas, (Enemy->GetActorLocation() - Bubble.Place).GetSafeNormal2D());
	}
	for (int32 Number = 0; Number < 14; ++Number)
	{
		const FVector Out = FMath::VRand();
		Puff(Bubble.Place + Out * 20.0f, Out * FMath::FRandRange(120.0f, 520.0f), FMath::FRandRange(1.0f, 1.9f), FMath::FRandRange(130.0f, 220.0f), 0.75f);
	}
	if (bFire)
	{
		FVaelDebris Sparks;
		Sparks.Count = 26;
		Sparks.Speed = 700.0f;
		Sparks.Lift = 380.0f;
		Sparks.Lifetime = 0.5f;
		Sparks.MinSize = 2.0f;
		Sparks.MaxSize = 5.0f;
		Sparks.Color = FLinearColor(1.0f, 0.42f, 0.1f);
		Sparks.Glow = 14.0f;
		AVaelDebrisBurst::Spawn(this, Bubble.Place, Sparks);
		UVaelCombatTextSubsystem::PostPickup(this, NSLOCTEXT("VaelWild", "Firedamp", "Schlagwetter"), FLinearColor(1.0f, 0.55f, 0.2f));
	}
	VaelEffects::PlaySound(this, VaelEffects::Load(bFire ? EVaelElement::Fire : EVaelElement::Air).CastSound, Bubble.Place);
}

void AVaelWildGrowth::TickGas(float DeltaSeconds)
{
	bool bAnyWhole = false;
	for (int32 Index = 0; Index < Bubbles.Num(); ++Index)
	{
		FBubble& Bubble = Bubbles[Index];
		if (!Bubble.bWhole)
		{
			continue;
		}
		bAnyWhole = true;
		// they drift ever slower and bend towards whoever is near, each to another one if there are several
		const TArray<AVaelCharacterBase*> Near = FindNear(Bubble.Place, 550.0f, true);
		Bubble.Way *= FMath::Exp(-0.45f * DeltaSeconds);
		if (!Near.IsEmpty())
		{
			const FVector To = Near[FMath::Min(Index, Near.Num() - 1)]->GetActorLocation() - Bubble.Place;
			Bubble.Way = FMath::VInterpTo(Bubble.Way, To.GetSafeNormal() * 330.0f, DeltaSeconds, 2.4f);
		}
		Bubble.Place += (Bubble.Way + FVector(0.0f, 0.0f, 22.0f * FMath::Sin(Age * 2.3f + Index * 2.0f))) * DeltaSeconds;
		const float Wobble = 0.07f * FMath::Sin(Age * 6.0f + Index * 1.7f);
		Skins[Index]->SetWorldLocation(Bubble.Place);
		Skins[Index]->SetWorldScale3D(FVector(1.0f + Wobble, 1.0f + Wobble, 1.0f - Wobble) * (Bubble.Size * FMath::Clamp(Age / 0.35f, 0.02f, 1.0f) / 100.0f));
		const bool bMet = !Near.IsEmpty() && FVector::Dist2D(Near[0]->GetActorLocation(), Bubble.Place) < Near[0]->GetSimpleCollisionRadius() + 45.0f;
		if (bMet || Age > Seconds - WildGasRest - 0.5f + Index * 0.15f)
		{
			BurstGas(Index);
		}
	}
	if (!bAnyWhole)
	{
		Age = FMath::Max(Age, Seconds - WildGasRest);	// only the gas hangs on for a moment
	}
}

void AVaelWildGrowth::TickPitcher(float DeltaSeconds)
{
	const FVector Center = GetActorLocation();
	const bool bStands = Age > WildGrow * 0.6f && Age < Seconds - WildWither;
	for (int32 Index = 0; Index < Drops.Num(); ++Index)
	{
		// honey gathers at the lid, lets go and falls
		const float Share = FMath::Frac(Age * 0.55f + Index * 0.23f);
		const float Angle = Index * 2.4f;
		const float Fall = FMath::Square(FMath::Max(Share - 0.45f, 0.0f) / 0.55f);
		const float Size = 0.05f * FMath::Min(Share / 0.4f, 1.0f) + 0.001f;
		Drops[Index]->SetVisibility(bStands);
		Drops[Index]->SetRelativeLocation(FVector(FMath::Cos(Angle) * 26.0f, FMath::Sin(Angle) * 26.0f, FMath::Lerp(118.0f, 2.0f, Fall)));
		Drops[Index]->SetRelativeScale3D(FVector(Size * 0.8f, Size * 0.8f, Size * (Share > 0.45f ? 2.2f : 1.2f)));
	}
	if (!bStands || Beat > 0.0f)
	{
		return;
	}
	Beat = 0.4f;
	int32 Guests = 0;
	for (AVaelCharacterBase* Enemy : FindNear(Center, Radius))
	{
		AVaelCreature* Creature = Cast<AVaelCreature>(Enemy);
		if (Creature != nullptr && !Creature->IsHeavy() && Guests < Plant->SpecialCount)
		{
			// the smell pulls them along; once inside they stand and lick, and forget to fight
			Creature->LureTo(Gardener.Get(), Center, 0.9f, 1.1f);
			++Guests;
		}
		if (FVector::Dist2D(Enemy->GetActorLocation(), Center) > WildHoneyPool + Enemy->GetSimpleCollisionRadius())
		{
			continue;
		}
		UVaelCombatStatics::ApplyStatus(Gardener.Get(), Enemy, EVaelStatus::Pitched, 3.0f);
		if (bShadow)
		{
			UVaelCombatStatics::ApplyStatus(Gardener.Get(), Enemy, EVaelStatus::Marked, 1.5f);
			UVaelCombatStatics::DealDamage(Gardener.Get(), Enemy, Damage * 0.4f, EVaelElement::Water);
		}
		if (!Met.Contains(Enemy))
		{
			Met.Add(Enemy);
			++Touched;
			UVaelCombatTextSubsystem::PostPickup(Enemy, bShadow ? NSLOCTEXT("VaelWild", "Etched", "Verätzt") : NSLOCTEXT("VaelWild", "Stuck", "Klebt fest"), Plant->GetColor(bShadow));
		}
	}
}

void AVaelWildGrowth::TickSmoke(float DeltaSeconds)
{
	const FVector Center = GetActorLocation();
	if (!bBurst)
	{
		const float Share = FMath::Clamp(Age / WildFlight, 0.0f, 1.0f);
		const FVector Place = FMath::Lerp(Start, Center + FVector(0.0f, 0.0f, 60.0f), Share) + FVector(0.0f, 0.0f, 130.0f * FMath::Sin(Share * UE_PI));
		Skins[0]->SetWorldLocation(Place);
		Skins[0]->SetWorldScale3D(FVector(Bubbles[0].Size / 100.0f * (0.5f + 0.5f * Share)));
		if (Share < 1.0f)
		{
			return;
		}
		bBurst = true;
		Skins[0]->SetVisibility(false);
		// shards of the dark skin, then the smoke rolls out
		FVaelDebris Shards;
		Shards.Count = 16;
		Shards.Speed = 320.0f;
		Shards.Lift = 200.0f;
		Shards.Lifetime = 0.6f;
		Shards.MinSize = 2.0f;
		Shards.MaxSize = 5.0f;
		Shards.Color = FLinearColor(0.2f, 0.21f, 0.23f);
		AVaelDebrisBurst::Spawn(this, Place, Shards);
		for (int32 Index = 0; Index < 34; ++Index)
		{
			const float Angle = FMath::FRandRange(0.0f, UE_TWO_PI);
			const FVector Out = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * FMath::Sqrt(FMath::FRand());
			Puff(Place + Out * 30.0f, Out * Radius * 2.3f + FVector(0.0f, 0.0f, FMath::FRandRange(-25.0f, 60.0f)), FMath::FRandRange(2.2f, 3.6f), FMath::FRandRange(190.0f, 280.0f), 0.9f);
		}
		VaelEffects::PlaySound(this, VaelEffects::Load(EVaelElement::Air).CastSound, Place);
	}
	if (Age > Seconds - 1.4f)
	{
		return;	// it thins out
	}
	PuffDebt += DeltaSeconds * 22.0f;
	while (PuffDebt >= 1.0f)
	{
		PuffDebt -= 1.0f;
		const float Angle = FMath::FRandRange(0.0f, UE_TWO_PI);
		const float Out = Radius * 0.85f * FMath::Sqrt(FMath::FRand());
		Puff(Center + FVector(FMath::Cos(Angle) * Out, FMath::Sin(Angle) * Out, FMath::FRandRange(5.0f, 80.0f)), FVector(-FMath::Sin(Angle), FMath::Cos(Angle), 0.0f) * 35.0f,
			FMath::FRandRange(2.0f, 3.4f), FMath::FRandRange(190.0f, 290.0f), 0.8f);
	}
	if (Beat > 0.0f)
	{
		return;
	}
	Beat = 0.4f;
	for (AVaelCharacterBase* Enemy : FindNear(Center, Radius))
	{
		// in the smoke they grope about and find nobody; what is too big for it at least strikes wide
		AVaelCreature* Creature = Cast<AVaelCreature>(Enemy);
		if (Creature != nullptr && Creature->IsHeavy())
		{
			Creature->Silence(1.0f, 0.5f);
		}
		else
		{
			UVaelCombatStatics::ApplyStatus(Gardener.Get(), Enemy, EVaelStatus::Confused, 1.1f);
			Enemy->ApplyBlind(1.1f);
		}
		if (bShadow)
		{
			UVaelCombatStatics::DealDamage(Gardener.Get(), Enemy, Damage * 0.4f, EVaelElement::Air);
		}
		if (!Met.Contains(Enemy))
		{
			Met.Add(Enemy);
			++Touched;
			UVaelCombatTextSubsystem::PostPickup(Enemy, NSLOCTEXT("VaelWild", "Blind", "Blind"), FLinearColor(0.75f, 0.75f, 0.78f));
		}
	}
}

void AVaelWildGrowth::TickCandle(float DeltaSeconds)
{
	const FVector Center = GetActorLocation();
	const FVector Wick = Center + FVector(0.0f, 0.0f, 195.0f);
	Flash = FMath::Max(Flash - DeltaSeconds * 5.0f, 0.0f);
	if (Light != nullptr)
	{
		const float Life = FMath::Min(FMath::Clamp(Age / WildGrow, 0.0f, 1.0f), FMath::Clamp((Seconds - Age) / WildWither, 0.0f, 1.0f));
		Light->SetIntensity(Life * (22.0f + 5.0f * FMath::Sin(Age * 11.0f) * FMath::Sin(Age * 4.3f) + 260.0f * Flash));
	}
	if (Age < WildGrow || Age > Seconds - WildWither)
	{
		Strikers.Reset();
		return;
	}

	const FLinearColor Color = Plant->GetColor(bShadow);
	const auto Strike = [&](AVaelCharacterBase* Enemy, float Amount, float Pause)
	{
		// out of the sky into the candle, and from its tip into the guilty one
		AVaelLightningBolt::Spawn(Gardener.Get(), Wick + FVector(FMath::FRandRange(-120.0f, 120.0f), FMath::FRandRange(-120.0f, 120.0f), 1300.0f), Wick, Color, 0.2f, 0.9f, false, bShadow);
		AVaelLightningBolt::Spawn(Gardener.Get(), Wick, Enemy->GetActorLocation(), Color, 0.28f, 1.1f, true, bShadow);
		Flash = 1.0f;
		Rest = Pause;
		++Touched;
		Enemy->ApplyStun(0.4f);
		FVaelSpellHit Bolt;
		Bolt.Damage = Amount;
		Bolt.Element = EVaelElement::Fire;
		Bolt.bLightning = true;
		Bolt.Knockback = 180.0f;
		UVaelCombatStatics::ApplySpellHit(Gardener.Get(), Enemy, Bolt, (Enemy->GetActorLocation() - Center).GetSafeNormal2D());
	};

	while (Rest <= 0.0f && !Strikers.IsEmpty())
	{
		AVaelCharacterBase* Guilty = Cast<AVaelCharacterBase>(Strikers[0].Get());
		Strikers.RemoveAt(0);
		if (Guilty != nullptr && !Guilty->IsDefeated() && UVaelCombatStatics::CanDamage(Gardener.Get(), Guilty))
		{
			Strike(Guilty, Damage, WildBoltRest);
		}
	}
	if (Beat > 0.0f)
	{
		return;
	}
	Beat = 0.5f;
	int32 Guests = 0;
	for (AVaelCharacterBase* Enemy : FindNear(Center, Radius))
	{
		// its light shows them to the whole group
		UVaelCombatStatics::ApplyStatus(Gardener.Get(), Enemy, EVaelStatus::Marked, 1.2f);
		if (!bShadow)
		{
			continue;
		}
		AVaelCreature* Creature = Cast<AVaelCreature>(Enemy);
		if (Creature != nullptr && !Creature->IsHeavy() && Guests < Plant->SpecialCount)
		{
			Creature->LureTo(Gardener.Get(), Center, 1.0f, 1.0f);
			++Guests;
		}
		if (Rest <= 0.0f && FVector::Dist2D(Enemy->GetActorLocation(), Center) < 280.0f)
		{
			Strike(Enemy, Damage * 0.7f, 1.1f);
		}
	}
}
