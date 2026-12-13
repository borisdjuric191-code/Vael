// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelCreature.h"
#include "HAL/IConsoleManager.h"
#include "World/VaelLocalWeather.h"
#include "Engineer/VaelEngineerComponent.h"
#include "Items/VaelPotionEffects.h"
#include "UObject/ConstructorHelpers.h"
#include "AbilitySystemComponent.h"
#include "AIController.h"
#include "Combat/VaelAttributeSet.h"
#include "Combat/VaelCombatStatics.h"
#include "Components/CapsuleComponent.h"
#include "Magic/VaelDebrisBurst.h"
#include "Components/StaticMeshComponent.h"
#include "Compendium/VaelCompendiumSettings.h"
#include "Compendium/VaelCompendiumSubsystem.h"
#include "Story/VaelQuestSubsystem.h"
#include "Creatures/VaelCreatureData.h"
#include "Creatures/VaelLegIKComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "DrawDebugHelpers.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Items/VaelItemDrop.h"
#include "Items/VaelItemSettings.h"
#include "Items/VaelMaterial.h"
#include "Items/VaelMaterialBag.h"
#include "Items/VaelPickupOrb.h"
#include "Nature/VaelGarden.h"
#include "Magic/VaelFloatingGrimoireComponent.h"
#include "Magic/VaelClayGolem.h"
#include "Magic/VaelFormula.h"
#include "Magic/VaelGameplayTags.h"
#include "Magic/VaelGrimoireSubsystem.h"
#include "Magic/VaelGroundArea.h"
#include "Magic/VaelMagicSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Player/VaelCharacter.h"
#include "UI/VaelCombatTextSubsystem.h"
#include "UI/VaelUISettings.h"
#include "Vael.h"
#include "VaelAssets.h"
#include "World/VaelRegion.h"
#include "Save/VaelSaveSubsystem.h"
#include "World/VaelSafeZone.h"
#include "World/VaelWalkNet.h"
#include "World/VaelWorldSettings.h"
#include "World/VaelGround.h"
#include "World/VaelFireComponent.h"
#include "World/VaelTimeOfDay.h"
#include "Components/SkeletalMeshComponent.h"

#define LOCTEXT_NAMESPACE "VaelCreatures"

namespace
{
	/** The Mark raises creatures that fell at most this many seconds ago, this far from the aimed point in cm */
	constexpr float RaiseMaxAge = 10.0f;
	constexpr float RaiseSearchRadius = 420.0f;

	/** Seconds between two looks of the compendium at a creature */
	constexpr float CreatureResearchInterval = 0.5f;

	/** Size of the engine basic shapes used as placeholders */
	constexpr float CreatureShapeSize = 100.0f;

	/** Height above the ground at which creatures shoot, about the chest of a player */
	constexpr float ProjectileHeight = 90.0f;
}

AVaelCreature::AVaelCreature()
{
	// Simple AI controller: the behavior lives in the creature, the controller only feeds its movement input
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	StartingMana = 0.0f;

	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.0f, 720.0f, 0.0f);
	Movement->MaxAcceleration = 4000.0f;
	Movement->BrakingDecelerationWalking = 2000.0f;
	Movement->BrakingDecelerationFlying = 2000.0f;

	// Placeholder look from engine assets, subclasses pick the shape
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (BodyMesh.Succeeded())
	{
		Body->SetStaticMesh(BodyMesh.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BodyMaterialAsset(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (BodyMaterialAsset.Succeeded())
	{
		Body->SetMaterial(0, BodyMaterialAsset.Object);
	}

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

void AVaelCreature::PostInitializeComponents()
{
	// Without a fitting data asset the creature falls back to the defaults of its data class
	// Kept apart from CreatureData so the defaults never end up saved in a level
	const TSubclassOf<UVaelCreatureData> DefaultDataClass = GetDefaultDataClass();
	ActiveData = CreatureData;

	if (ActiveData != nullptr && DefaultDataClass != nullptr && !ActiveData->IsA(DefaultDataClass))
	{
		UE_LOG(LogVael, Warning, TEXT("'%s' has creature data '%s' of the wrong kind, using the defaults instead"), *GetNameSafe(this), *GetNameSafe(ActiveData));
		ActiveData = nullptr;
	}

	if (ActiveData == nullptr)
	{
		const TSubclassOf<UVaelCreatureData> FallbackClass = DefaultDataClass != nullptr ? DefaultDataClass : TSubclassOf<UVaelCreatureData>(UVaelEmberCrawlerData::StaticClass());
		ActiveData = FallbackClass->GetDefaultObject<UVaelCreatureData>();
	}

	StartingHealth = ActiveData->MaxHealth;

	GetCapsuleComponent()->SetCapsuleSize(ActiveData->CollisionRadius, ActiveData->CollisionHalfHeight);

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->MaxWalkSpeed = ActiveData->MoveSpeed;
	Movement->MaxFlySpeed = ActiveData->MoveSpeed;

	Body->SetRelativeScale3D(FVector(ActiveData->CollisionRadius * 2.0f, ActiveData->CollisionRadius * 2.0f, ActiveData->CollisionHalfHeight * 2.0f) / CreatureShapeSize);

	Super::PostInitializeComponents();
}

void AVaelCreature::BeginPlay()
{
	Super::BeginPlay();

	HomeLocation = GetActorLocation();

	SetupFactoryMesh();

	BodyMaterial = Body->CreateAndSetMaterialInstanceDynamic(0);
	SetBodyColor(ActiveData->BodyColor);

	// A corrupted region sends stronger creatures
	const UVaelWorldSettings* WorldSettings = UVaelWorldSettings::Get();
	const AVaelRegion* Region = AVaelRegion::GetRegionAt(GetWorld(), GetActorLocation());
	const float Corruption = Region != nullptr ? Region->GetCorruption() : 0.0f;

	if (ActiveData->bCanBeMarked && Corruption > WorldSettings->MarkedCreatureThreshold && FMath::FRand() < Corruption / WorldSettings->MarkedCreatureChanceDivisor)
	{
		SetMarked();
	}

	if (ActiveData->Rank == EVaelCreatureRank::Elite)
	{
		SetElite();
	}
}

void AVaelCreature::UpdateTickRate(float DeltaSeconds)
{
	TickRateCountdown -= DeltaSeconds;
	if (TickRateCountdown > 0.0f)
	{
		return;
	}
	TickRateCountdown = 0.3f;

	const UVaelWorldSettings* WorldSettings = UVaelWorldSettings::Get();

	// Servants, staggering bodies and creatures that were hurt lately stay smooth
	bool bFar = WorldSettings->FarCreatureTickInterval > 0.0f && !bServant && StaggerLength <= 0.0f
		&& GetWorld()->GetTimeSeconds() - LastHurtTime > WorldSettings->FarCreatureHurtGrace;

	if (bFar)
	{
		// Without any active player nothing counts as far
		const float FarDistanceSquared = FMath::Square(WorldSettings->FarCreatureDistance);
		bool bAnyPlayer = false;
		ForEachActivePlayer([this, &bFar, &bAnyPlayer, FarDistanceSquared](AVaelCharacter* Player)
		{
			bAnyPlayer = true;
			if (FVector::DistSquared2D(GetActorLocation(), Player->GetActorLocation()) < FarDistanceSquared)
			{
				bFar = false;
			}
		});
		bFar = bFar && bAnyPlayer;
	}

	// Far beyond every player (their ground may be streamed out): held still where they are until someone comes near
	{
		constexpr float HoldDistance = 15000.0f;
		bool bHold = !bServant && !bDead;
		bool bAnyone = false;
		ForEachActivePlayer([this, &bHold, &bAnyone, HoldDistance](AVaelCharacter* Player)
		{
			bAnyone = true;
			if (FVector::DistSquared2D(GetActorLocation(), Player->GetActorLocation()) < FMath::Square(HoldDistance))
			{
				bHold = false;
			}
		});
		bHold = bHold && bAnyone;
		if (bHold != bHeldFar)
		{
			bHeldFar = bHold;
			if (UCharacterMovementComponent* Movement = GetCharacterMovement())
			{
				Movement->StopMovementImmediately();
				if (bHold)
				{
					HeldMode = Movement->MovementMode;
					Movement->DisableMovement();
				}
				else
				{
					Movement->SetMovementMode(HeldMode == MOVE_None ? MOVE_Falling : HeldMode.GetValue());
				}
			}
		}
	}

	if (bFar == bTickingFar)
	{
		return;
	}
	bTickingFar = bFar;

	// The actor, its movement, animation and legs all follow the same rate
	const float Interval = bFar ? WorldSettings->FarCreatureTickInterval : 0.0f;
	SetActorTickInterval(Interval);

	TInlineComponentArray<UActorComponent*> Components(this);
	for (UActorComponent* Component : Components)
	{
		if (Component->PrimaryComponentTick.bCanEverTick)
		{
			Component->SetComponentTickInterval(Interval);
		}
	}
}

void AVaelCreature::SetMarked()
{
	if (bMarked || bDead)
	{
		return;
	}

	bMarked = true;

	const float MarkedMaxHealth = GetMaxHealth() * UVaelWorldSettings::Get()->MarkedHealthMultiplier;
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetMaxHealthAttribute(), MarkedMaxHealth);
	AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetHealthAttribute(), MarkedMaxHealth);

	RefreshBodyColor();

	UE_LOG(LogVael, Verbose, TEXT("'%s' is marked by the corruption"), *GetNameSafe(this));
}

void AVaelCreature::SetElite()
{
	if (bElite || bDead)
	{
		return;
	}

	bElite = true;

	const float Share = GetMaxHealth() > 0.0f ? GetHealth() / GetMaxHealth() : 1.0f;
	const float EliteMaxHealth = GetMaxHealth() * UVaelWorldSettings::Get()->EliteHealthMultiplier;
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetMaxHealthAttribute(), EliteMaxHealth);
	AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetHealthAttribute(), EliteMaxHealth * Share);

	UE_LOG(LogVael, Log, TEXT("'%s' is an elite (%.0f health)"), *GetNameSafe(this), EliteMaxHealth);
}

void AVaelCreature::SetStrength(float InStrength)
{
	if (bDead || InStrength <= 0.0f || FMath::IsNearlyEqual(InStrength, Strength))
	{
		return;
	}
	const float Share = GetMaxHealth() > 0.0f ? GetHealth() / GetMaxHealth() : 1.0f;
	const float NewMaxHealth = GetMaxHealth() / Strength * InStrength;
	Strength = InStrength;
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetMaxHealthAttribute(), NewMaxHealth);
	AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetHealthAttribute(), NewMaxHealth * Share);
}

float AVaelCreature::GetOutgoingDamageMultiplier() const
{
	return Strength * (bMarked ? UVaelWorldSettings::Get()->MarkedDamageMultiplier : 1.0f) * (bElite ? UVaelWorldSettings::Get()->EliteDamageMultiplier : 1.0f) * BrokenAttackScale
		* (IsSilenced() ? SilenceScale : 1.0f);
}

void AVaelCreature::Silence(float Seconds, float Scale)
{
	SilenceEndTime = FMath::Max(SilenceEndTime, GetWorld()->GetTimeSeconds() + Seconds);
	SilenceScale = FMath::Clamp(Scale, 0.0f, 1.0f);
}

bool AVaelCreature::IsSilenced() const
{
	const UWorld* World = GetWorld();
	return World != nullptr && World->GetTimeSeconds() < SilenceEndTime;
}

void AVaelCreature::TickActor(float DeltaTime, ELevelTick TickType, FActorTickFunction& ThisTickFunction)
{
	RawTickDelta = DeltaTime;
	Super::TickActor(FMath::Min(DeltaTime, 0.1f), TickType, ThisTickFunction);
}

void AVaelCreature::KeepSane(float DeltaSeconds)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	const FVector Here = GetActorLocation();
	// a broken step (a huge time step after a long pause, a push out of a mesh): back to the last good place, standing still
	const bool bBroken = Here.ContainsNaN() || Here.GetAbsMax() > 5.0e6 || (Movement != nullptr && Movement->Velocity.ContainsNaN())
		|| (bHasGoodLocation && !bDead && DeltaSeconds > 0.3f && FVector::DistSquared(Here, LastGoodLocation) > FMath::Square(3000.0f));
	if (bBroken && bHasGoodLocation)
	{
		UE_LOG(LogVael, Warning, TEXT("'%s' jumped from %s to %s (step %.2f s): set back"), *GetName(), *LastGoodLocation.ToCompactString(), *Here.ToCompactString(), DeltaSeconds);
		SetActorLocation(LastGoodLocation, false, nullptr, ETeleportType::ResetPhysics);
		if (Movement != nullptr)
		{
			Movement->StopMovementImmediately();
		}
	}
	else if (!bBroken && !bDead)
	{
		LastGoodLocation = Here;
		bHasGoodLocation = true;
	}
	if (Movement != nullptr && !bDead && DeltaSeconds > 0.5f)
	{
		// after a long pause the movement would take one giant step: no speed into it
		Movement->StopMovementImmediately();
	}
}

void AVaelCreature::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	KeepSane(RawTickDelta);
	UpdateTickRate(DeltaSeconds);

	UpdateFactoryBreath(DeltaSeconds);

	// Dead factory creatures curl their legs up
	if (FactoryDeathTime >= 0.0f && FactoryLegs != nullptr)
	{
		FactoryDeathTime += DeltaSeconds;
		FactoryLegs->SetCurl(FactoryDeathTime / 0.45f);
	}

	if (bShowingHitFlash && GetWorld()->GetTimeSeconds() >= HitFlashEndTime)
	{
		bShowingHitFlash = false;
		RefreshBodyColor();
	}

	UpdateBurning();
	UpdateStatusDrips(DeltaSeconds);

	// A staggering body tips over and rights itself again
	if (StaggerLength > 0.0f)
	{
		const float Remaining = StaggerEndTime - GetWorld()->GetTimeSeconds();
		const float Tip = bDead ? 0.0f : FMath::Clamp(Remaining / StaggerLength, 0.0f, 1.0f);

		Body->SetRelativeRotation(FRotator(StaggerTipDirection.X * Tip, 0.0f, StaggerTipDirection.Y * Tip));

		if (Tip <= 0.0f)
		{
			StaggerLength = 0.0f;
		}
	}

#if ENABLE_DRAW_DEBUG
	if (bShowStatusText && !bDead && (AlwaysShowStatusText() || GetHealth() < GetMaxHealth()))
	{
		const FString Status = FString::Printf(TEXT("%s  %.0f / %.0f  %s"), *GetCreatureName().ToString(), GetHealth(), GetMaxHealth(), *GetStatusText().ToString());
		DrawDebugString(GetWorld(), FVector(0.f, 0.f, GetStatusTextHeight()), Status, this, FColor(255, 214, 160), 0.f, true);
	}
#endif

	if (!bDead)
	{
		UpdateGroundEffects();
	}

	// What the players see of it goes into the compendium
	if (!bDead && !bServant)
	{
		UpdateResearch(DeltaSeconds);
	}

	// A raised creature falls again when its time is up
	if (bServant && !bDead && GetWorld()->GetTimeSeconds() >= ServantEndTime)
	{
		Die();
	}

	if (bDead || GetWorld()->GetTimeSeconds() < StunEndTime || UVaelCombatStatics::HasStatus(this, EVaelStatus::Frozen))
	{
		return;
	}

	// Fear drives it away from the nearest player instead of fighting
	if (UVaelCombatStatics::HasStatus(this, EVaelStatus::Feared))
	{
		const AVaelCharacter* Nearest = nullptr;
		float NearestDistance = UE_BIG_NUMBER;

		ForEachActivePlayer([this, &Nearest, &NearestDistance](AVaelCharacter* Player)
		{
			const float Distance = GetDistanceTo2D(Player);
			if (Distance < NearestDistance)
			{
				Nearest = Player;
				NearestDistance = Distance;
			}
		});

		if (Nearest != nullptr)
		{
			MoveInDirection((GetActorLocation() - Nearest->GetActorLocation()).GetSafeNormal2D(), ActiveData->MoveSpeed);
		}

		return;
	}

	// A fairy has its whole attention: it goes after her and forgets the players
	if (UVaelCombatStatics::HasStatus(this, EVaelStatus::Lured))
	{
		const FVector ToPlace = (LurePlace - GetActorLocation()).GetSafeNormal2D();
		if (FVector::DistSquared2D(LurePlace, GetActorLocation()) > FMath::Square(120.0f))
		{
			MoveInDirection(ToPlace, ActiveData->MoveSpeed * LureSpeed);
		}
		return;
	}

	// Confusion makes it stagger about, now this way, now that, and forget to attack
	if (UVaelCombatStatics::HasStatus(this, EVaelStatus::Confused))
	{
		const float Now = GetWorld()->GetTimeSeconds();
		if (Now >= ConfusedTurnTime)
		{
			ConfusedDirection = FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f).Vector();
			ConfusedTurnTime = Now + FMath::FRandRange(0.6f, 1.6f);
		}
		MoveInDirection(ConfusedDirection, ActiveData->MoveSpeed * 0.4f);
		return;
	}

	TickBehavior(DeltaSeconds);
}

TArray<AVaelCreature::FVaelFallenCreature> AVaelCreature::RecentlyFallen;

AVaelCreature* AVaelCreature::SpawnCreature(UWorld* World, UVaelCreatureData* Data, const FVector& GroundLocation, const FRotator& Rotation, ULevel* Level,
	TFunction<void(AVaelCreature*)> BeforeBeginPlay)
{
	if (World == nullptr || Data == nullptr || Data->CreatureClass == nullptr)
	{
		return nullptr;
	}

	const FTransform SpawnTransform(FRotator(0.0f, Rotation.Yaw, 0.0f), GroundLocation + FVector(0.0f, 0.0f, Data->CollisionHalfHeight + 2.0f));

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	SpawnParams.bDeferConstruction = true;
	SpawnParams.OverrideLevel = Level;

	AVaelCreature* Creature = World->SpawnActor<AVaelCreature>(Data->CreatureClass, SpawnTransform, SpawnParams);
	if (Creature != nullptr)
	{
		Creature->CreatureData = Data;
		if (BeforeBeginPlay)
		{
			BeforeBeginPlay(Creature);
		}
		Creature->FinishSpawning(SpawnTransform);
	}

	return Creature;
}

bool AVaelCreature::FindGround(const UWorld* World, const FVector& Location, FVector& OutGroundLocation)
{
	FHitResult GroundHit;
	if (World != nullptr && VaelGround::TraceGround(World, Location + FVector(0.0f, 0.0f, 500.0f), Location - FVector(0.0f, 0.0f, 2000.0f), GroundHit))
	{
		OutGroundLocation = GroundHit.Location;
		return true;
	}

	return false;
}

FText AVaelCreature::GetCreatureName() const
{
	return ActiveData != nullptr ? ActiveData->DisplayName : FText::GetEmpty();
}

float AVaelCreature::GetIncomingDamageMultiplier(const FGameplayTagContainer& DamageTags) const
{
	float Multiplier = 1.0f;

	for (const TPair<EVaelElement, float>& ElementMultiplier : ActiveData->ElementMultipliers)
	{
		if (DamageTags.HasTagExact(VaelTags::GetElementTag(ElementMultiplier.Key)))
		{
			Multiplier *= ElementMultiplier.Value;
		}
	}

	return Multiplier;
}

bool AVaelCreature::CanReceiveStatus(EVaelStatus Status) const
{
	return !bDead && (Status != EVaelStatus::Frozen || ActiveData->bCanBeFrozen);
}

void AVaelCreature::ApplyKnockback(const FVector& Direction, float Speed)
{
	if (!bDead)
	{
		Super::ApplyKnockback(Direction, Speed * ActiveData->KnockbackMultiplier);
	}
	// The knockback of the killing hit comes after its damage: it throws the corpse
	else if (UVaelDeathMotion* Motion = FindComponentByClass<UVaelDeathMotion>())
	{
		Motion->AddBlow(Direction, Speed * ActiveData->KnockbackMultiplier);
	}
}

void AVaelCreature::ApplyStun(float Duration)
{
	if (!bDead)
	{
		Stun(Duration * ActiveData->StunMultiplier);
	}
}

void AVaelCreature::ApplyPull(const FVector& Location, float Speed, float DeltaSeconds)
{
	if (!bDead && ActiveData->PullMultiplier > 0.0f)
	{
		Super::ApplyPull(Location, Speed * ActiveData->PullMultiplier, DeltaSeconds);
	}
}

void AVaelCreature::ApplySleep(float Duration)
{
	if (!bDead && Duration > 0.0f)
	{
		// Sleep holds it like a stun, as long as nothing hurts it
		const float Seconds = Duration * ActiveData->StunMultiplier;
		SleepEndTime = FMath::Max(SleepEndTime, GetWorld()->GetTimeSeconds() + Seconds);
		Stun(Seconds);
	}
}

bool AVaelCreature::IsAsleep() const
{
	return !bDead && GetWorld()->GetTimeSeconds() < SleepEndTime;
}

void AVaelCreature::ApplyBlind(float Duration)
{
	if (!bDead)
	{
		BlindEndTime = FMath::Max(BlindEndTime, GetWorld()->GetTimeSeconds() + Duration);
	}
}

TSubclassOf<UVaelCreatureData> AVaelCreature::GetDefaultDataClass() const
{
	return nullptr;
}

float AVaelCreature::GetStatusTextHeight() const
{
	return GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 40.0f;
}

void AVaelCreature::OnHealthChanged(float OldValue, float NewValue)
{
	Super::OnHealthChanged(OldValue, NewValue);

	if (bDead || NewValue >= OldValue)
	{
		return;
	}

	LastHurtTime = GetWorld()->GetTimeSeconds();
	// Damage that ticks all the time, like the fire of the dragon heads, flashes now and then instead of keeping the creature white
	if (LastHurtTime >= HitFlashEndTime + 0.45f || NewValue <= 0.0f)
	{
		HitFlashEndTime = LastHurtTime + HitFlashDuration;
		bShowingHitFlash = true;
	}
	RefreshBodyColor();

	if (NewValue <= 0.0f)
	{
		Die();
	}
}

static TAutoConsoleVariable<int32> CVarDeathMotion(TEXT("vael.DeathMotion"), 1, TEXT("Deaths of creatures (UVaelDeathMotion): 1 on, 0 the old slump"));

void AVaelCreature::Die()
{
	if (bDead)
	{
		return;
	}

	bDead = true;
	FactoryDeathTime = 0.0f;

	UE_LOG(LogVael, Log, TEXT("'%s' (%s) dies"), *GetNameSafe(this), *GetCreatureName().ToString());

	// A raised creature just falls again: no fragment, no cleansing, no loot
	if (!bServant)
	{
		TeachFormula(ActiveData->FormulaOnDeath, FText::Format(LOCTEXT("FormulaFromCorpse", "Im Leib von {0} liegt ein Fragment."), GetCreatureName()));

		OnDied.Broadcast(this);

		// Every player earns experience from it (placeholder progression until the Adernbaum exists)
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			if (AVaelCharacter* Player = It->Get() != nullptr ? It->Get()->GetPawn<AVaelCharacter>() : nullptr)
			{
				Player->AddExperience(GetMaxHealth() * 0.4f);
			}
		}

		// A creature that exists once stays dead in later sessions
		UVaelSaveSubsystem* Save = UVaelSaveSubsystem::Get(this);
		if (bOfTheLevel && ActiveData->bUnique && Save != nullptr)
		{
			Save->MarkUniqueDefeated(ActiveData->KindId);
		}

		// Every marked creature that falls cleanses its region a little
		if (bMarked)
		{
			if (AVaelRegion* Region = AVaelRegion::GetRegionAt(GetWorld(), GetActorLocation()))
			{
				Region->AddCorruption(-UVaelWorldSettings::Get()->CleansingPerMarkedKill);
			}
		}

		DropLoot();

		// Every fallen creature is a sample for the compendium
		if (UVaelCompendiumSubsystem* Compendium = UVaelCompendiumSubsystem::Get(this))
		{
			Compendium->AddSample(ActiveData->CompendiumId);
		}

		if (UVaelQuestSubsystem* Quests = UVaelQuestSubsystem::Get(this))
		{
			Quests->NotifyKill(ActiveData->KindId);
		}

		// Remembered for a while, so the Mark can raise it
		const float Now = GetWorld()->GetTimeSeconds();
		RecentlyFallen.RemoveAll([Now](const FVaelFallenCreature& Fallen)
		{
			return !Fallen.World.IsValid() || Now - Fallen.Time > RaiseMaxAge;
		});

		RecentlyFallen.Add({ GetWorld(), ActiveData.Get(), GetActorLocation(), Now });
	}

	// Nothing may bump into or target the corpse
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	DetachFromControllerPendingDestroy();

	bShowingHitFlash = false;
	SetBodyColor(ActiveData->BodyColor * 0.25f);

	// The death of it (Boris 2026-11-27): flung by a heavy blow, charred by fire, shattered when frozen, toppled otherwise
	float CorpseTime = CorpseDuration;
	if (WantsDeathMotion() && CVarDeathMotion.GetValueOnGameThread() != 0)
	{
		LastBlow.bBurning = UVaelCombatStatics::HasStatus(this, EVaelStatus::Burning);
		LastBlow.bFrozen = UVaelCombatStatics::HasStatus(this, EVaelStatus::Frozen);
		CorpseTime = FMath::Max(CorpseTime, UVaelDeathMotion::Start(this, LastBlow, HasOwnDeathClip()));
	}
	else
	{
		// the old slump: the body flattens and darkens
		Body->SetRelativeScale3D(Body->GetRelativeScale3D() * FVector(1.2f, 1.2f, 0.25f));
	}

	SetLifeSpan(FMath::Max(CorpseTime, 0.01f));
}

TArray<FVaelLootEntry> AVaelCreature::GetLoot() const
{
	return ActiveData->Loot;
}

void AVaelCreature::DropLoot()
{
	// Materials: rolled once, every player gets their own copy straight into the bag
	TArray<FVaelLootEntry> Entries = GetLoot();
	if (bElite)
	{
		// More of everything it is made of
		const TArray<FVaelLootEntry> Once = Entries;
		for (int32 Roll = 1; Roll < UVaelWorldSettings::Get()->EliteLootRolls; ++Roll)
		{
			Entries.Append(Once);
		}
	}
	if (bMarked)
	{
		Entries.Add(UVaelWorldSettings::Get()->MarkedLoot);
	}

	UVaelMaterialBag::GiveToGroup(this, Entries, true);

	// Gear is personal: rolled for every player, lying in their color
	int32 PlayerIndex = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It, ++PlayerIndex)
	{
		AVaelCharacter* Player = It->Get() != nullptr ? It->Get()->GetPawn<AVaelCharacter>() : nullptr;
		if (Player == nullptr)
		{
			continue;
		}

		// The engineer finds blueprints instead of gear: a fifth of the creatures, elites more often, bosses always
		if (Player->IsEngineer())
		{
			Player->GetEngineer()->FindPlan(ActiveData->GuaranteedItems > 0 ? 1.0f : bElite ? 0.6f : 0.2f);
		}

		// The Floromant wears no gear and finds seeds instead, of plants that have bloomed in the garden before
		if (Player->IsFloromant())
		{
			if (const UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(this))
			{
				const UVaelGardenSettings* GardenSettings = UVaelGardenSettings::Get();
				const bool bBoss = ActiveData->Rank == EVaelCreatureRank::Boss || ActiveData->GuaranteedItems > 0;
				const float SeedChance = (bElite ? GardenSettings->EliteSeedChance : GardenSettings->EnemySeedChance) * (bMarked ? 2.0f : 1.0f);

				// What it resists most is what it is made of
				TOptional<EVaelElement> Element;
				float Least = 1.0f;
				for (const TPair<EVaelElement, float>& Multiplier : ActiveData->ElementMultipliers)
				{
					if (Multiplier.Value < Least)
					{
						Least = Multiplier.Value;
						Element = Multiplier.Key;
					}
				}
				Garden->GiveEnemySeeds(Player, this, bBoss ? 0.0f : SeedChance, bBoss ? GardenSettings->BossSeeds : 0, Element);
			}
			continue;
		}

		const float ItemChance = bElite ? FMath::Max(ActiveData->ItemDropChance, UVaelWorldSettings::Get()->EliteItemDropChance) : ActiveData->ItemDropChance;
		const int32 NumItems = ActiveData->GuaranteedItems + (FMath::FRand() < ItemChance ? 1 : 0);
		for (int32 ItemIndex = 0; ItemIndex < NumItems; ++ItemIndex)
		{
			const float Angle = 2.0f * PI * (PlayerIndex * 3 + ItemIndex) / 12.0f;
			const FVector Offset(FMath::Cos(Angle) * 90.0f, FMath::Sin(Angle) * 90.0f, 0.0f);
			AVaelItemDrop::DropItem(GetWorld(), GetActorLocation() + Offset, UVaelItemSettings::Get()->RollItem(ActiveData->MinItemRarity), Player);
		}
	}

	// Orbs lie on the ground for whoever needs them first
	const auto DropOrbNearby = [this](EVaelOrbKind Kind)
	{
		const FVector Scatter(FMath::FRandRange(-56.0f, 56.0f), FMath::FRandRange(-56.0f, 56.0f), 0.0f);
		AVaelPickupOrb::DropOrb(GetWorld(), GetActorLocation() + Scatter, Kind);
	};

	if (FMath::FRand() < ActiveData->HealthOrbChance)
	{
		DropOrbNearby(EVaelOrbKind::Health);
	}

	if (FMath::FRand() < ActiveData->ManaOrbChance)
	{
		DropOrbNearby(EVaelOrbKind::Mana);
	}

	for (int32 OrbIndex = 0; OrbIndex < ActiveData->GuaranteedHealthOrbs + (bElite ? UVaelWorldSettings::Get()->EliteHealthOrbs : 0); ++OrbIndex)
	{
		DropOrbNearby(EVaelOrbKind::Health);
	}
}

AActor* AVaelCreature::FindTarget(float MaxDistance, float* OutDistance) const
{
	AActor* Nearest = nullptr;
	float NearestDistance = MaxDistance;

	// In fever it goes for its own kind instead, and so does a creature raised by the Mark
	if (bServant || UVaelCombatStatics::HasStatus(this, EVaelStatus::Fevered))
	{
		for (TActorIterator<AVaelCreature> It(GetWorld()); It; ++It)
		{
			const float Distance = GetDistanceTo2D(*It);
			if (*It != this && !It->IsDead() && (!bServant || !It->bServant) && Distance < NearestDistance)
			{
				Nearest = *It;
				NearestDistance = Distance;
			}
		}

		if (OutDistance != nullptr)
		{
			*OutDistance = NearestDistance;
		}

		return Nearest;
	}

	// A golem of a mage draws every enemy near it onto itself
	for (TActorIterator<AVaelClayGolem> It(GetWorld()); It; ++It)
	{
		const float Distance = GetDistanceTo2D(*It);
		if (!It->IsDefeated() && Distance < FMath::Min(NearestDistance, It->GetLureRadius()))
		{
			Nearest = *It;
			NearestDistance = Distance;
		}
	}

	// Creatures raised by the Mark are fought like players
	if (Nearest == nullptr)
	{
		for (TActorIterator<AVaelCreature> It(GetWorld()); It; ++It)
		{
			const float Distance = GetDistanceTo2D(*It);
			if (It->bServant && !It->IsDead() && Distance < NearestDistance)
			{
				Nearest = *It;
				NearestDistance = Distance;
			}
		}
	}

	// After a decision of the group some kinds leave the players alone unless they come close or strike first
	const UVaelQuestSubsystem* Quests = UVaelQuestSubsystem::Get(this);
	const bool bUnhurt = GetHealth() >= GetMaxHealth();
	// By day or by night some kinds notice far more or far less: the Glutkriecher hunts warm bodies in the cold night, the Harpyie sleeps on her roost
	const float TimeScale = GetTimeOfDayAwareness();
	if (Nearest == nullptr)
	{
		NearestDistance = MaxDistance * TimeScale;
	}
	const float NoticeDistance = (Quests != nullptr && ActiveData != nullptr && bUnhurt ? MaxDistance * Quests->GetAggroFactor(ActiveData->KindId) : MaxDistance) * TimeScale;

	ForEachActivePlayer([this, &Nearest, &NearestDistance, NoticeDistance](AVaelCharacter* Player)
	{
		if (Cast<AVaelClayGolem>(Nearest) != nullptr)
		{
			return;
		}

		// Behind a spyglass a player goes unnoticed unless they are right next to it
		if (Player->IsObserving() && GetDistanceTo2D(Player) > UVaelCompendiumSettings::Get()->SpyglassUnnoticedDistance)
		{
			return;
		}

		// Nobody attacks in a safe zone like the camp
		if (AVaelSafeZone::IsSafe(GetWorld(), Player->GetActorLocation()))
		{
			return;
		}

		// Players in the mist of a mage can't be made out from afar
		if (AVaelGroundArea::IsHiddenInMist(Player, this))
		{
			return;
		}

		// the ash veil of the witch's kitchen: creatures notice the player later
		const UVaelPotionEffects* Potions = UVaelPotionEffects::Find(Player);
		const float Distance = GetDistanceTo2D(Player);
		if (Distance < NearestDistance && Distance < NoticeDistance * (Potions != nullptr ? Potions->GetNoticeMultiplier() : 1.0f))
		{
			Nearest = Player;
			NearestDistance = Distance;
		}
	});

	// Being noticed brings the grimoire out; what still lies hidden in ambush gives nothing away
	if (const AVaelCharacter* Player = Cast<AVaelCharacter>(Nearest); Player != nullptr && !IsHiddenFromAim())
	{
		Player->GetFloatingGrimoire()->NoteDanger(NearestDistance);
	}

	if (OutDistance != nullptr)
	{
		*OutDistance = NearestDistance;
	}

	return Nearest;
}

float AVaelCreature::GetTimeOfDayAwareness() const
{
	if (ActiveData == nullptr)
	{
		return 1.0f;
	}
	return FMath::Lerp(ActiveData->DayAwareness, ActiveData->NightAwareness, UVaelTimeOfDay::NightFactorOf(this));
}

void AVaelCreature::ForEachActivePlayer(TFunctionRef<void(AVaelCharacter*)> Function) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		AVaelCharacter* Player = PlayerController != nullptr ? PlayerController->GetPawn<AVaelCharacter>() : nullptr;

		if (Player != nullptr && !Player->IsDefeated())
		{
			Function(Player);
		}
	}
}

float AVaelCreature::GetDistanceTo2D(const AActor* Other) const
{
	if (Other == nullptr)
	{
		return UE_BIG_NUMBER;
	}
	// On another level (on a wall walk above, at the foot of it below) the height counts too, so nothing bites up the wall
	const FVector Here = GetActorLocation();
	const FVector There = Other->GetActorLocation();
	return FMath::Abs(Here.Z - There.Z) > 250.0f ? FVector::Dist(Here, There) : FVector::Dist2D(Here, There);
}

void AVaelCreature::MoveInDirection(const FVector& Direction, float Speed)
{
	const FVector GroundDirection = AVaelSafeZone::KeepOut(GetWorld(), GetActorLocation(), Direction.GetSafeNormal2D(), GetCapsuleComponent()->GetScaledCapsuleRadius()).GetSafeNormal2D();
	if (Speed <= 0.0f || GroundDirection.IsNearlyZero())
	{
		return;
	}

	// Slowing spells hold back walking and flying creatures alike, mud only walking ones
	const float SlowMultiplier = (UVaelCombatStatics::HasStatus(this, EVaelStatus::Slowed) ? UVaelMagicSettings::Get()->SlowedSpeedMultiplier : 1.0f)
		* (UVaelCombatStatics::HasStatus(this, EVaelStatus::Pitched) ? UVaelMagicSettings::Get()->PitchedSpeedMultiplier : 1.0f);

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->MaxWalkSpeed = Speed * GroundSpeedMultiplier * SlowMultiplier;
	Movement->MaxFlySpeed = Speed * SlowMultiplier;

	AddMovementInput(GroundDirection, 1.0f);
}

void AVaelCreature::MoveTowards(const FVector& Location, float Speed)
{
	// Walking creatures take the stairs to goals on another level (wall walks of the Akademie); flying ones go straight
	const bool bFlying = GetCharacterMovement() != nullptr && GetCharacterMovement()->IsFlying();
	const FVector Goal = bFlying ? Location : AVaelWalkNet::Route(GetWorld(), GetActorLocation(), Location);
	MoveInDirection(Goal - GetActorLocation(), Speed);
}

void AVaelCreature::FaceTowards(const FVector& Location)
{
	const FVector Direction = (Location - GetActorLocation()).GetSafeNormal2D();
	if (!Direction.IsNearlyZero())
	{
		SetActorRotation(FRotator(0.0f, Direction.Rotation().Yaw, 0.0f));
	}
}

FVector AVaelCreature::GetAttackLocation(const FVector& Direction, float DistanceBeyondCapsule) const
{
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const FVector Feet = GetActorLocation() - FVector(0.0f, 0.0f, Capsule->GetScaledCapsuleHalfHeight());

	return Feet + FVector(0.0f, 0.0f, ProjectileHeight) + Direction.GetSafeNormal2D() * (Capsule->GetScaledCapsuleRadius() + DistanceBeyondCapsule);
}

bool AVaelCreature::HitPlayer(AActor* Target, float Damage, EVaelElement Element)
{
	FVaelSpellHit Hit;
	Hit.Damage = Damage;
	Hit.Element = Element;

	return UVaelCombatStatics::ApplySpellHit(this, Target, Hit, FVector::ZeroVector);
}

bool AVaelCreature::TeachFormula(TConstArrayView<EVaelElement> Elements, const FText& Reason) const
{
	if (Elements.IsEmpty())
	{
		return false;
	}

	const UGameInstance* GameInstance = GetGameInstance();
	UVaelGrimoireSubsystem* Grimoire = GameInstance != nullptr ? GameInstance->GetSubsystem<UVaelGrimoireSubsystem>() : nullptr;
	UVaelFormula* Formula = Grimoire != nullptr ? Grimoire->FindFormula(Elements) : nullptr;

	if (Formula == nullptr)
	{
		UE_LOG(LogVael, Verbose, TEXT("'%s' would teach a formula of %d elements, but it isn't in the game yet"), *GetNameSafe(this), Elements.Num());
		return false;
	}

	return Grimoire->LearnFormula(Formula, Reason);
}

void AVaelCreature::Stun(float Duration)
{
	StunEndTime = FMath::Max(StunEndTime, GetWorld()->GetTimeSeconds() + Duration);
}

void AVaelCreature::Stagger(float Duration)
{
	const float Multiplier = ActiveData->StaggerMultiplier;
	const float StaggerTime = Duration * Multiplier;
	if (bDead || StaggerTime <= 0.0f)
	{
		return;
	}

	Stun(StaggerTime);

	// Tips the body in a random direction, bosses less
	const float Tilt = UVaelUISettings::Get()->StaggerTilt * FMath::Min(Multiplier, 1.0f);
	const FVector2D Direction = FVector2D(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f)).GetSafeNormal();

	StaggerTipDirection = Direction * Tilt;
	StaggerLength = StaggerTime;
	StaggerEndTime = GetWorld()->GetTimeSeconds() + StaggerTime;
}

void AVaelCreature::SetBodyColor(const FLinearColor& Color)
{
	BodyColor = Color;
	RefreshBodyColor();
}

void AVaelCreature::RefreshBodyColor()
{
	// Marked creatures carry the violet of the Mark
	const FLinearColor RestColor = bServant ? FMath::Lerp(BodyColor, FLinearColor(0.38f, 0.06f, 1.0f), 0.7f)
		: bMarked ? FMath::Lerp(BodyColor, FLinearColor(0.38f, 0.06f, 1.0f), 0.45f)
		: BodyColor;

	// A burning body glows red in pulses
	const FLinearColor ShownColor = FMath::Lerp(RestColor, FLinearColor(1.0f, 0.18f, 0.03f), FMath::Clamp(BurnGlow * 0.45f, 0.0f, 0.6f));

	if (BodyMaterial != nullptr)
	{
		BodyMaterial->SetVectorParameterValue(BodyColorParameter, bShowingHitFlash ? FLinearColor(1.0f, 0.9f, 0.75f) : ShownColor);
	}

	// The factory mesh shows the Mark, hits and burning with the glow of the master material
	if (FactoryMaterial != nullptr)
	{
		const bool bMarkedLook = bMarked || bServant;
		const bool bBurnLook = !bShowingHitFlash && BurnGlow > 0.0f;
		FactoryMaterial->SetScalarParameterValue(TEXT("MarkStaerke"), bShowingHitFlash ? 2.5f : bBurnLook ? BurnGlow : bMarkedLook ? 1.2f : 0.0f);
		FactoryMaterial->SetVectorParameterValue(TEXT("MarkFarbe"), bShowingHitFlash ? FLinearColor(1.0f, 0.92f, 0.8f) : bBurnLook ? FLinearColor(1.0f, 0.22f, 0.04f) : FLinearColor(0.55f, 0.12f, 1.0f));
	}

	OnBodyColorShown(ShownColor, bShowingHitFlash);
}

#undef LOCTEXT_NAMESPACE

bool AVaelCreature::IsBlinded() const
{
	return GetWorld()->GetTimeSeconds() < BlindEndTime;
}

void AVaelCreature::UpdateGroundEffects()
{
	bool bInSteam = false;
	AVaelGroundArea::GetEffectsOn(this, bInSteam, GroundSpeedMultiplier);

	// Mud only holds back creatures that walk
	if (GetCharacterMovement()->IsFlying())
	{
		GroundSpeedMultiplier = 1.0f;
	}

	if (bInSteam)
	{
		ApplyBlind(UVaelMagicSettings::Get()->SteamBlindLinger);
	}
}

AVaelCreature* AVaelCreature::RaiseFallen(APawn* Caster, const FVector& Location, float Lifetime)
{
	UWorld* World = Caster != nullptr ? Caster->GetWorld() : nullptr;
	if (World == nullptr)
	{
		return nullptr;
	}

	// The one that fell last near the place, not too long ago
	const float Now = World->GetTimeSeconds();
	int32 BestIndex = INDEX_NONE;

	for (int32 FallenIndex = 0; FallenIndex < RecentlyFallen.Num(); ++FallenIndex)
	{
		const FVaelFallenCreature& Fallen = RecentlyFallen[FallenIndex];
		if (Fallen.World.Get() != World || !Fallen.Data.IsValid() || Now - Fallen.Time > RaiseMaxAge || FVector::Dist2D(Fallen.Location, Location) > RaiseSearchRadius)
		{
			continue;
		}

		if (BestIndex == INDEX_NONE || Fallen.Time > RecentlyFallen[BestIndex].Time)
		{
			BestIndex = FallenIndex;
		}
	}

	if (BestIndex == INDEX_NONE)
	{
		return nullptr;
	}

	const FVaelFallenCreature Fallen = RecentlyFallen[BestIndex];
	RecentlyFallen.RemoveAt(BestIndex);

	FVector Ground = Fallen.Location;
	FindGround(World, Fallen.Location, Ground);

	// It rises in its own form, marked violet, and fights for the caster until its time is up
	AVaelCreature* Risen = SpawnCreature(World, Fallen.Data.Get(), Ground, Caster->GetActorRotation());
	if (Risen != nullptr)
	{
		Risen->bServant = true;
		Risen->ServantEndTime = Now + Lifetime;
		Risen->SetInstigator(Caster);
		Risen->RefreshBodyColor();
	}

	return Risen;
}

void AVaelCreature::UpdateResearch(float DeltaSeconds)
{
	ResearchCountdown -= DeltaSeconds;
	if (ResearchCountdown > 0.0f)
	{
		return;
	}

	ResearchCountdown = CreatureResearchInterval;

	UVaelCompendiumSubsystem* Compendium = UVaelCompendiumSubsystem::Get(this);
	const FName SubjectId = ActiveData->CompendiumId;
	if (Compendium == nullptr || SubjectId.IsNone())
	{
		return;
	}

	// Seen from afar; watched while calm from close by, or from further through the spyglass, every watcher counting
	const UVaelCompendiumSettings* Settings = UVaelCompendiumSettings::Get();
	const bool bCalm = GetWorld()->GetTimeSeconds() - LastHurtTime >= Settings->CalmSeconds;
	const float Reach = Settings->SpyglassFocusRadius + GetSimpleCollisionRadius();

	bool bSeen = false;
	float Watched = 0.0f;

	ForEachActivePlayer([this, Settings, bCalm, Reach, &bSeen, &Watched](AVaelCharacter* Player)
	{
		const float Distance = GetDistanceTo2D(Player);
		bSeen |= Distance <= Settings->SightRange;

		if (Player->IsObserving() && FVector::Dist2D(Player->GetFocusLocation(), GetActorLocation()) <= Reach)
		{
			Watched += CreatureResearchInterval * Settings->SpyglassObserveRate;
		}
		else if (bCalm && Distance <= Settings->ObserveRange)
		{
			Watched += CreatureResearchInterval;
		}
	});

	if (bSeen)
	{
		Compendium->Sight(SubjectId);
	}

	if (Watched > 0.0f)
	{
		Compendium->Observe(SubjectId, Watched);
	}
}

FName AVaelCreature::GetCompendiumId() const
{
	return ActiveData != nullptr ? ActiveData->CompendiumId : NAME_None;
}

void AVaelCreature::SetupFactoryMesh()
{
	USkeletalMesh* SkeletalMesh = ActiveData->Mesh.IsNull() ? nullptr : ActiveData->Mesh.LoadSynchronous();
	if (SkeletalMesh == nullptr)
	{
		if (!ActiveData->Mesh.IsNull())
		{
			UE_LOG(LogVael, Warning, TEXT("'%s': mesh '%s' is missing, the creature keeps its placeholder look"), *GetNameSafe(this), *ActiveData->Mesh.ToString());
		}
		return;
	}

	// The mesh stands on the bottom of the capsule and replaces the placeholder body
	FactoryMesh = NewObject<UPoseableMeshComponent>(this, TEXT("FactoryMesh"));
	FactoryMesh->SetupAttachment(RootComponent);
	FactoryMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FactoryMesh->SetCastShadow(true);
	FactoryMesh->RegisterComponent();
	FactoryMesh->SetSkinnedAssetAndUpdate(SkeletalMesh);

	FactoryMeshBase = FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	FactoryMesh->SetRelativeLocationAndRotation(FactoryMeshBase, FRotator(0.0f, ActiveData->MeshYaw, 0.0f));
	FactoryMaterial = FactoryMesh->CreateAndSetMaterialInstanceDynamic(0);
	Body->SetVisibility(false);
	BreathPhase = FMath::FRandRange(0.0f, UE_TWO_PI);

	// Legs of the family Vielbeiner: found by their bone names; other meshes stay as they are
	FactoryLegs = NewObject<UVaelLegIKComponent>(this, TEXT("FactoryLegs"));

	// Bigger creatures take longer and higher steps; the values of the component fit a beetle of about 1 m
	const float Size = FMath::Clamp(ActiveData->CollisionRadius / 55.0f, 0.5f, 5.0f);
	FactoryLegs->StepDistance *= Size;
	FactoryLegs->StepHeight *= Size;
	FactoryLegs->StepDuration *= FMath::Sqrt(Size);
	FactoryLegs->MinStepDuration *= FMath::Sqrt(Size);
	FactoryLegs->TraceUp *= Size;
	FactoryLegs->TraceDown *= Size;
	FactoryLegs->BodyBob *= Size;
	FactoryLegs->RegisterComponent();
	FactoryLegs->Setup(FactoryMesh);

	SetFactoryGlow(ActiveData->MeshGlow);
}

void AVaelCreature::SetFactoryGlow(float Glow)
{
	if (FactoryMaterial != nullptr)
	{
		FactoryMaterial->SetScalarParameterValue(TEXT("GlutStaerke"), Glow);
	}
}

void AVaelCreature::SetFactoryMeshOffset(const FVector& Offset, float Scale, float Pitch)
{
	FactoryOffset = Offset;
	FactoryScale = Scale;
	FactoryPitch = Pitch;
	if (FactoryMesh != nullptr)
	{
		FactoryMesh->SetRelativeLocationAndRotation(FactoryMeshBase + Offset, FRotator(Pitch, 0.0f, 0.0f).Quaternion() * FRotator(0.0f, ActiveData->MeshYaw, 0.0f).Quaternion());
		FactoryMesh->SetRelativeScale3D(FVector(Scale));
	}
}

void AVaelCreature::UpdateFactoryBreath(float DeltaSeconds)
{
	if (FactoryMesh == nullptr || bDead || ActiveData == nullptr)
	{
		return;
	}
	// big creatures breathe slower; moving or hurt quickens it
	const float Size = FMath::Clamp(ActiveData->CollisionRadius / 55.0f, 0.4f, 5.0f);
	const float Speed = GetVelocity().Size2D();
	const float Hurt = 1.0f - GetHealth() / FMath::Max(GetMaxHealth(), 1.0f);
	const float WantRate = (1.0f + FMath::Min(Speed / 400.0f, 1.0f) * 0.9f + Hurt * 0.6f) / FMath::Sqrt(Size);
	BreathRate = FMath::FInterpTo(BreathRate, WantRate, DeltaSeconds, 1.5f);
	BreathPhase = FMath::Fmod(BreathPhase + DeltaSeconds * BreathRate * (UE_TWO_PI / 3.2f), UE_TWO_PI);
	// breathing in is quicker than breathing out
	const float Wave = FMath::Sin(BreathPhase + 0.35f * FMath::Sin(BreathPhase));
	// the chest swells: a little higher and slimmer, and the front lifts a hair; at rest a slow shift of the weight
	const float Deep = 1.0f + Hurt * 0.5f;
	const float Swell = 0.011f * Deep * Wave;
	const float Shift = Speed < 30.0f ? FMath::Sin(BreathPhase * 0.37f + 1.3f) * 0.8f : 0.0f;
	FactoryMesh->SetRelativeScale3D(FVector(FactoryScale) * FVector(1.0f - Swell * 0.35f, 1.0f - Swell * 0.35f, 1.0f + Swell));
	FactoryMesh->SetRelativeLocationAndRotation(FactoryMeshBase + FactoryOffset,
		FRotator(FactoryPitch + Wave * 0.5f * Deep, 0.0f, Shift).Quaternion() * FRotator(0.0f, ActiveData->MeshYaw, 0.0f).Quaternion());
}

void AVaelCreature::NoteDamageSource(const AActor* Source)
{
	if (Source != nullptr && Source != this)
	{
		LastBlow.From = Source->GetActorLocation();
	}
}

void AVaelCreature::OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags)
{
	Super::OnDamageTaken(Damage, DamageTags);

	// What the blow was, for the way it dies if this one kills it
	if (!bDead && Damage > 0.0f)
	{
		LastBlow.Damage = Damage;
		LastBlow.HealthBefore = GetHealth();
		LastBlow.bHasElement = false;
		for (const EVaelElement Element : { EVaelElement::Fire, EVaelElement::Water, EVaelElement::Earth, EVaelElement::Air, EVaelElement::Mark })
		{
			if (DamageTags.HasTag(VaelTags::GetElementTag(Element)))
			{
				LastBlow.Element = Element;
				LastBlow.bHasElement = true;
				break;
			}
		}
		if (GetWorld()->GetTimeSeconds() - LastBlowTime > 0.05f)
		{
			LastBlow.Knockback = 0.0f;
			LastBlow.KnockbackDirection = FVector::ZeroVector;
		}
		LastBlowTime = GetWorld()->GetTimeSeconds();
	}

	// Being hurt wakes a sleeping creature at once
	if (Damage > 0.0f && IsAsleep())
	{
		SleepEndTime = 0.0f;
		StunEndTime = FMath::Min(StunEndTime, GetWorld()->GetTimeSeconds());
	}

	if (FactoryLegs != nullptr && Damage > 0.0f)
	{
		FactoryLegs->AddBodyJolt(FVector(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f), -0.6f).GetSafeNormal() * 5.0f);
	}
}

void AVaelCreature::UpdateBurning()
{
	const bool bBurning = !bDead && UVaelCombatStatics::HasStatus(this, EVaelStatus::Burning);
	if (!bBurning)
	{
		if (!BurnFlames.IsEmpty() || BurnGlow > 0.0f)
		{
			for (UVaelFireComponent* Flame : BurnFlames)
			{
				if (Flame != nullptr)
				{
					Flame->Extinguish(0.5f, true);
				}
			}
			BurnFlames.Reset();
			BurnGlow = 0.0f;
			RefreshBodyColor();
		}
		return;
	}

	// One body of flame on the middle of the body (a simulated volume each, so not more than one per creature)
	if (BurnFlames.IsEmpty())
	{
		USkinnedMeshComponent* Skinned = FactoryMesh != nullptr ? static_cast<USkinnedMeshComponent*>(FactoryMesh) : FindComponentByClass<USkeletalMeshComponent>();
		const float Size = FMath::Max(GetCapsuleComponent()->GetScaledCapsuleRadius() * 0.7f, 10.0f);
		const int32 NumBones = Skinned != nullptr ? Skinned->GetNumBones() : 0;
		UVaelFireComponent* Flame = NewObject<UVaelFireComponent>(this);
		if (NumBones > 2)
		{
			const int32 Bone = FMath::Clamp(NumBones / 2, 1, NumBones - 1);
			Flame->SetupAttachment(Skinned, Skinned->GetBoneName(Bone));
		}
		else
		{
			const FVector Extent = Body->Bounds.BoxExtent;
			Flame->SetupAttachment(Body);
			Flame->SetRelativeLocation(FVector(0.0f, 0.0f, 0.2f * Extent.Z));
		}
		Flame->RegisterComponent();

		FVaelFireShape Shape;
		Shape.Radius = Size * FMath::FRandRange(0.7f, 1.1f);
		Shape.Height = Shape.Radius * 2.8f;
		Shape.Smoke = 0.4f;
		Shape.bLight = true;
		Flame->Ignite(Shape, 0.25f);
		BurnFlames.Add(Flame);
	}

	// The red glow breathes quickly, like embers under the skin
	BurnGlow = 0.35f + 0.2f * FMath::Sin(GetWorld()->GetTimeSeconds() * 7.0f + GetUniqueID());
	RefreshBodyColor();
}

void AVaelCreature::LureTo(AActor* Attacker, const FVector& Place, float Seconds, float SpeedScale)
{
	LurePlace = Place;
	LureSpeed = SpeedScale;
	UVaelCombatStatics::ApplyStatus(Attacker, this, EVaelStatus::Lured, Seconds);
}

bool AVaelCreature::IsHeavy() const
{
	return ActiveData == nullptr || ActiveData->PullMultiplier < 0.5f || ActiveData->CollisionRadius > 90.0f || IsBossFightActive();
}

void AVaelCreature::UpdateStatusDrips(float DeltaSeconds)
{
	DripCountdown -= DeltaSeconds;
	if (bDead || DripCountdown > 0.0f)
	{
		return;
	}
	// Uneven, so a wet crowd never drips in the same frame
	DripCountdown = FMath::FRandRange(0.1f, 0.14f);
	const bool bWet = UVaelCombatStatics::HasStatus(this, EVaelStatus::Wet);
	const bool bPitched = UVaelCombatStatics::HasStatus(this, EVaelStatus::Pitched);
	if (!bWet && !bPitched)
	{
		DripCountdown = FMath::FRandRange(0.25f, 0.35f);
		return;
	}

	// Nobody sees the drops of a creature that is not in the picture; and in the rain the whole region is wet, so
	// every creature of it would throw drops all the time (that made the game stall as soon as it rained): there the
	// rain itself shows the wetness, and only water from a spell or pitch still drips
	const AVaelRegion* DripRegion = AVaelRegion::GetRegionAt(GetWorld(), GetActorLocation());
	const bool bRaining = (DripRegion != nullptr && DripRegion->GetRainStrength() > 0.05f) || AVaelLocalWeather::IsRainingAt(GetWorld(), GetActorLocation());
	if (!WasRecentlyRendered(0.25f) || (bRaining && !bPitched))
	{
		DripCountdown = FMath::FRandRange(0.25f, 0.35f);
		return;
	}

	// Drops fall from the body: water quick and bright, pitch slow, dark amber and glowing a little
	const float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector DripFrom = GetActorLocation() + FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 0.3f);
	FVaelDebris Drops;
	Drops.Count = bPitched ? 2 : 3;
	Drops.Spread = Radius * 0.8f;
	Drops.Speed = 20.0f;
	Drops.Lift = 0.0f;
	Drops.Gravity = bPitched ? 260.0f : 900.0f;
	Drops.Drag = 1.0f;
	Drops.Lifetime = bPitched ? 0.9f : 0.5f;
	Drops.MinSize = 2.0f;
	Drops.MaxSize = bPitched ? 5.0f : 3.5f;
	Drops.Color = bPitched ? FLinearColor(0.85f, 0.35f, 0.03f) : FLinearColor(0.45f, 0.8f, 1.0f);
	Drops.Glow = bPitched ? 2.5f : 3.0f;
	Drops.bLandOnGround = true;
	AVaelDebrisBurst::Spawn(this, DripFrom, Drops);
}
