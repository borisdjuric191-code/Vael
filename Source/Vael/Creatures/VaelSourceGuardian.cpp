// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelSourceGuardian.h"
#include "AbilitySystemComponent.h"
#include "Combat/VaelAttributeSet.h"
#include "Combat/VaelCombatStatics.h"
#include "Combat/VaelGroundStrike.h"
#include "Combat/VaelHitFeedbackSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Magic/VaelSpellEffects.h"
#include "Creatures/VaelCreatureData.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Magic/VaelMagicSettings.h"
#include "Player/VaelCharacter.h"
#include "UI/VaelCombatTextSubsystem.h"
#include "UI/VaelNoticeSubsystem.h"
#include "Vael.h"
#include "World/VaelMarkSource.h"

#define LOCTEXT_NAMESPACE "VaelCreatures"

namespace
{
	/** It follows its target across the whole area of the source */
	constexpr float GuardianPursuitRange = 100000.0f;

	/** Extra reach of a dive beyond the touching capsules, in cm */
	constexpr float GuardianDiveReach = 20.0f;

	/** Swarm creatures appear this far from the middle of the source, in cm */
	constexpr float SwarmSpawnDistance = 200.0f;

	/** Color of the warning of the ember burst */
	const FLinearColor BurstColor(1.0f, 0.42f, 0.1f);
}

AVaelSourceGuardian* AVaelSourceGuardian::RiseFromSource(AVaelMarkSource* InSource, UVaelCreatureData* Data)
{
	UWorld* World = InSource != nullptr ? InSource->GetWorld() : nullptr;
	if (World == nullptr)
	{
		return nullptr;
	}

	if (Data == nullptr)
	{
		Data = GetMutableDefault<UVaelSourceGuardianData>();
	}

	FVector Ground = InSource->GetActorLocation();
	FindGround(World, Ground, Ground);

	AVaelSourceGuardian* Guardian = Cast<AVaelSourceGuardian>(SpawnCreature(World, Data, Ground));
	if (Guardian != nullptr)
	{
		Guardian->Source = InSource;
		Guardian->Rise();
	}

	return Guardian;
}

TSubclassOf<UVaelCreatureData> AVaelSourceGuardian::GetDefaultDataClass() const
{
	return UVaelSourceGuardianData::StaticClass();
}

void AVaelSourceGuardian::BeginPlay()
{
	Super::BeginPlay();
	if (GetFactoryMesh() == nullptr)
	{
		BuildNidBody();
	}
}

void AVaelSourceGuardian::BuildNidBody()
{
	UStaticMesh* Rock = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vael/Effekte/Dorne/SM_Vael_Felsdorn.SM_Vael_Felsdorn"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	UStaticMesh* Crystal = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vael/Effekte/Dorne/SM_Vael_Kristalldorn.SM_Vael_Kristalldorn"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Rock == nullptr || Crystal == nullptr || GetBody() == nullptr)
	{
		return;
	}
	UMaterialInterface* CoreMaterial = nullptr;
	UMaterialInterface* GlowMaterial = nullptr;
	VaelEffects::LoadLookMaterials(CoreMaterial, GlowMaterial);
	const FLinearColor Mark = UVaelMagicSettings::Get()->GetElementColor(EVaelElement::Mark);
	const float R = GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float H = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FRandomStream Random(GetUniqueID());

	GetBody()->SetVisibility(false);

	// the heart: a violet glow deep inside, seen between the plates
	NidHeart = VaelEffects::AddLookShape(this, GlowMaterial, Mark, 6.0f, 1.0f);
	NidHeart->SetRelativeLocation(FVector(0.0f, 0.0f, -H * 0.35f));
	NidHeart->SetRelativeScale3D(FVector(R * 0.55f / 100.0f, R * 0.55f / 100.0f, H * 0.5f / 100.0f));
	NidHeart->SetVisibility(true);

	// plates of dark rock leaning together into a hunched mass, the tallest at the back like a crest
	constexpr int32 Plates = 14;
	for (int32 Index = 0; Index < Plates; ++Index)
	{
		const float Angle = 360.0f * Index / Plates + Random.FRandRange(-12.0f, 12.0f);
		const float Ring = Index % 2 == 0 ? 0.55f : 0.85f;
		const FVector Out = FRotator(0.0f, Angle, 0.0f).Vector();
		const float Back = 0.5f - 0.5f * FVector::DotProduct(Out, FVector::ForwardVector);
		UStaticMeshComponent* Plate = VaelEffects::AddLookShape(this, CoreMaterial, FLinearColor(0.035f, 0.03f, 0.04f), 0.0f);
		Plate->SetStaticMesh(Rock);
		const float Tall = H * (1.1f + 0.9f * Back) * Random.FRandRange(0.8f, 1.1f);
		Plate->SetRelativeLocation(Out * R * Ring * 0.7f + FVector(0.0f, 0.0f, -H + Tall * 0.45f));
		Plate->SetRelativeRotation(FRotationMatrix::MakeFromZX(FVector::UpVector * 2.2f + Out * (1.0f + Ring), Out).Rotator() + FRotator(0.0f, Random.FRandRange(-30.0f, 30.0f), 0.0f));
		Plate->SetRelativeScale3D(FVector(R * Random.FRandRange(0.75f, 1.05f) / 100.0f, R * Random.FRandRange(0.6f, 0.9f) / 100.0f, Tall / 100.0f));
		Plate->SetCastShadow(true);
		Plate->SetVisibility(true);
		NidPlates.Add(Plate);
	}

	// crystals of the Mark breaking out between the plates, glowing from within
	constexpr int32 Crystals = 9;
	for (int32 Index = 0; Index < Crystals; ++Index)
	{
		const float Angle = 360.0f * Index / Crystals + Random.FRandRange(-20.0f, 20.0f);
		const FVector Out = FRotator(0.0f, Angle, 0.0f).Vector();
		UStaticMeshComponent* Shard = VaelEffects::AddLookShape(this, GlowMaterial, Mark * 0.8f, 2.2f, 1.0f);
		Shard->SetStaticMesh(Crystal);
		const float Long = H * Random.FRandRange(0.45f, 0.85f);
		const FTransform Rest(FRotationMatrix::MakeFromZX(Out * Random.FRandRange(0.6f, 1.3f) + FVector::UpVector, Out).Rotator(),
			Out * R * 0.6f + FVector(0.0f, 0.0f, Random.FRandRange(-0.3f, 0.6f) * H), FVector(Long * 0.35f / 100.0f, Long * 0.35f / 100.0f, Long / 100.0f));
		Shard->SetRelativeTransform(Rest);
		Shard->SetVisibility(true);
		NidCrystals.Add(Shard);
		NidCrystalRest.Add(Rest);
	}

	NidLight = NewObject<UPointLightComponent>(this);
	NidLight->SetupAttachment(GetRootComponent());
	NidLight->SetLightColor(Mark);
	NidLight->SetIntensity(9000.0f);
	NidLight->SetAttenuationRadius(R * 6.0f);
	NidLight->SetCastShadows(false);
	NidLight->SetRelativeLocation(FVector(0.0f, 0.0f, H * 0.3f));
	NidLight->RegisterComponent();
}

void AVaelSourceGuardian::AnimateNidBody(float DeltaSeconds)
{
	if (NidHeart == nullptr)
	{
		return;
	}
	NidTime += DeltaSeconds;
	// a slow, heavy heartbeat; harder the more it is hurt
	const float Hurt = 1.0f - GetHealth() / FMath::Max(GetMaxHealth(), 1.0f);
	const float Rate = 0.8f + 1.2f * Hurt;
	const float Beat = FMath::Pow(FMath::Max(FMath::Sin(NidTime * Rate * UE_TWO_PI), 0.0f), 6.0f);
	VaelEffects::SetLookGlow(NidHeart, IsDead() ? 0.0f : 2.5f + 6.0f * Beat);
	if (NidLight != nullptr)
	{
		NidLight->SetIntensity(IsDead() ? 0.0f : 6000.0f + 14000.0f * Beat);
	}
	for (int32 Index = 0; Index < NidCrystals.Num(); ++Index)
	{
		// the crystals twitch with the beat, each a little after the other
		FTransform Pose = NidCrystalRest[Index];
		const float Twitch = FMath::Sin(NidTime * 3.1f + Index * 1.3f) * (2.0f + 6.0f * Beat);
		Pose.SetRotation(Pose.GetRotation() * FRotator(Twitch, 0.0f, Twitch * 0.5f).Quaternion());
		Pose.SetScale3D(Pose.GetScale3D() * (1.0f + 0.05f * Beat));
		NidCrystals[Index]->SetRelativeTransform(Pose);
		VaelEffects::SetLookGlow(NidCrystals[Index], IsDead() ? 0.2f : 1.6f + 3.0f * Beat);
	}
}

void AVaelSourceGuardian::Rise()
{
	const UVaelSourceGuardianData* Data = GetData<UVaelSourceGuardianData>();

	bRising = true;
	RiseTime = 0.0f;

	// Tougher with every player in the game, like the other bosses
	const int32 NumPlayers = FMath::Max(1, GetWorld()->GetNumPlayerControllers());
	const float ScaledMaxHealth = Data->MaxHealth * (Data->HealthScaleBase + Data->HealthScalePerPlayer * NumPlayers);

	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetMaxHealthAttribute(), ScaledMaxHealth);
	AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetHealthAttribute(), ScaledMaxHealth);

	UVaelHitFeedbackSubsystem::Shake(this, 0.8f);

	UE_LOG(LogVael, Log, TEXT("'%s' rises with %.0f health for %d players"), *GetNameSafe(this), ScaledMaxHealth, NumPlayers);

	UVaelNoticeSubsystem::Post(this, FText::Format(LOCTEXT("GuardianRises", "{0} erhebt sich"), GetCreatureName()),
		LOCTEXT("GuardianRisesDetail", "Die Wesen der Quelle, vom Nid zu einem verschmolzen. Fällt es, schließt sich die Wunde."), UVaelMagicSettings::Get()->GetElementColor(EVaelElement::Mark), 6.0f);
}

void AVaelSourceGuardian::OnHealthChanged(float OldValue, float NewValue)
{
	Super::OnHealthChanged(OldValue, NewValue);

	// Each share of health it loses lets it scream
	const UVaelSourceGuardianData* Data = GetData<UVaelSourceGuardianData>();
	if (IsDead() || NewValue >= OldValue || !Data->ScreamHealthShares.IsValidIndex(NumScreams))
	{
		return;
	}

	if (NewValue < GetMaxHealth() * Data->ScreamHealthShares[NumScreams])
	{
		Scream();
	}
}

void AVaelSourceGuardian::Die()
{
	Super::Die();

	UVaelHitFeedbackSubsystem::Shake(this, 1.0f);

	// Its fall closes the wound
	if (AVaelMarkSource* SealedSource = Source.Get())
	{
		SealedSource->Seal();
	}
}

void AVaelSourceGuardian::TickBehavior(float DeltaSeconds)
{
	AnimateNidBody(DeltaSeconds);

	const UVaelSourceGuardianData* Data = GetData<UVaelSourceGuardianData>();

	if (bRising)
	{
		RiseTime += DeltaSeconds;
		if (RiseTime >= Data->RiseDuration)
		{
			bRising = false;
			BurstCooldown = Data->BurstInterval * 0.5f;
			DiveCooldown = RandomInRange(Data->DiveInterval);
			SwarmCooldown = 2.0f;
		}
		return;
	}

	if (bDiving)
	{
		TickDive(DeltaSeconds);
		return;
	}

	float TargetDistance = 0.0f;
	AActor* Target = FindTarget(GuardianPursuitRange, &TargetDistance);
	if (Target == nullptr)
	{
		return;
	}

	// Walks up and strikes
	StrikeCooldown -= DeltaSeconds;
	if (TargetDistance > Data->StrikeRange)
	{
		MoveTowards(Target->GetActorLocation(), Data->MoveSpeed);
	}
	else
	{
		FaceTowards(Target->GetActorLocation());

		if (StrikeCooldown <= 0.0f && !IsBlinded())
		{
			StrikeCooldown = Data->StrikeInterval;
			HitPlayer(Target, Data->StrikeDamage, EVaelElement::Mark);
		}
	}

	BurstCooldown -= DeltaSeconds;
	if (BurstCooldown <= 0.0f && !IsBlinded())
	{
		BurstCooldown = Data->BurstInterval;
		StartBurst();
	}

	SwarmCooldown -= DeltaSeconds;
	if (SwarmCooldown <= 0.0f)
	{
		SwarmCooldown = FMath::Max(Data->SwarmInterval - NumScreams * Data->SwarmIntervalReductionPerScream, 2.0f);
		CallSwarm();
	}

	DiveCooldown -= DeltaSeconds;
	if (DiveCooldown <= 0.0f && TargetDistance < Data->DiveRange && !IsBlinded())
	{
		DiveCooldown = RandomInRange(Data->DiveInterval);

		bDiving = true;
		DiveTime = 0.0f;
		DiveDirection = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		DiveHits.Reset();
		FaceTowards(Target->GetActorLocation());
	}
}

void AVaelSourceGuardian::TickDive(float DeltaSeconds)
{
	const UVaelSourceGuardianData* Data = GetData<UVaelSourceGuardianData>();

	DiveTime += DeltaSeconds;

	// Warning: stands still and shows where it will rush
	if (DiveTime < Data->DiveWarning)
	{
#if ENABLE_DRAW_DEBUG
		const FVector Start = GetActorLocation();
		DrawDebugLine(GetWorld(), Start, Start + DiveDirection * Data->DiveSpeed * Data->DiveDuration, FColor(214, 200, 175), false, -1.0f, 0, 8.0f);
#endif
		return;
	}

	if (DiveTime >= Data->DiveWarning + Data->DiveDuration)
	{
		bDiving = false;
		return;
	}

	// Full speed from the first moment of the rush
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (Movement->Velocity.Size2D() < Data->DiveSpeed * 0.5f)
	{
		Movement->Velocity = DiveDirection * Data->DiveSpeed;
	}

	MoveInDirection(DiveDirection, Data->DiveSpeed);

	const float GuardianRadius = GetCapsuleComponent()->GetScaledCapsuleRadius();
	ForEachActivePlayer([this, Data, GuardianRadius](AVaelCharacter* Player)
	{
		if (!DiveHits.Contains(Player) && GetDistanceTo2D(Player) < GuardianRadius + Player->GetCapsuleComponent()->GetScaledCapsuleRadius() + GuardianDiveReach)
		{
			DiveHits.Add(Player);
			HitPlayer(Player, Data->DiveDamage, EVaelElement::Air);
		}
	});
}

void AVaelSourceGuardian::StartBurst()
{
	const UVaelSourceGuardianData* Data = GetData<UVaelSourceGuardianData>();

	FVaelSpellHit Hit;
	Hit.Damage = Data->BurstDamage * GetOutgoingDamageMultiplier();
	Hit.Element = EVaelElement::Fire;

	const FVector Feet = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	AVaelGroundStrike::SpawnStrike(this, Feet, Hit, Data->BurstRadius, Data->BurstWarning, BurstColor);
}

void AVaelSourceGuardian::CallSwarm()
{
	const UVaelSourceGuardianData* Data = GetData<UVaelSourceGuardianData>();

	// The swarm only grows back once players have thinned it out
	Swarm.RemoveAll([](const TWeakObjectPtr<AVaelCreature>& Member) { return !Member.IsValid() || Member->IsDead(); });
	const int32 NumToCall = FMath::Min(Data->SwarmCount + NumScreams * Data->SwarmCountPerScream, Data->SwarmMaxAlive - Swarm.Num());
	if (NumToCall <= 0)
	{
		return;
	}

	// Ember crawlers and ash harpies, the creatures it is made of, unless the data names others
	TArray<UVaelCreatureData*> Kinds;
	for (UVaelCreatureData* Kind : Data->SwarmData)
	{
		if (Kind != nullptr)
		{
			Kinds.Add(Kind);
		}
	}
	if (Kinds.IsEmpty())
	{
		Kinds = { GetMutableDefault<UVaelEmberCrawlerData>(), GetMutableDefault<UVaelAshHarpyData>() };
	}

	const FVector Center = Source.IsValid() ? Source->GetActorLocation() : GetActorLocation();

	for (int32 Index = 0; Index < NumToCall; ++Index)
	{
		const float Angle = FMath::FRandRange(0.0f, UE_TWO_PI);
		const FVector Location = Center + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * SwarmSpawnDistance;

		FVector Ground;
		if (!FindGround(GetWorld(), Location, Ground))
		{
			continue;
		}

		UVaelCreatureData* Kind = Kinds[NextSwarmKind++ % Kinds.Num()];
		if (AVaelCreature* Member = SpawnCreature(GetWorld(), Kind, Ground, FRotator(0.0f, FMath::RadiansToDegrees(Angle), 0.0f)))
		{
			Swarm.Add(Member);
		}
	}

	UE_LOG(LogVael, Verbose, TEXT("'%s' calls %d creatures of its swarm"), *GetNameSafe(this), NumToCall);
}

void AVaelSourceGuardian::Scream()
{
	const UVaelSourceGuardianData* Data = GetData<UVaelSourceGuardianData>();

	++NumScreams;

	// The scream throws everyone close back
	ForEachActivePlayer([this, Data](AVaelCharacter* Player)
	{
		if (GetDistanceTo2D(Player) < Data->ScreamRadius)
		{
			Player->ApplyKnockback(Player->GetActorLocation() - GetActorLocation(), Data->ScreamKnockback);
		}
	});

	UVaelHitFeedbackSubsystem::Shake(this, 0.9f);
	UVaelCombatTextSubsystem::PostReaction(this, LOCTEXT("GuardianScreamShort", "Schrei!"));

	UVaelNoticeSubsystem::Post(this, FText::Format(LOCTEXT("GuardianScreams", "{0} schreit"), GetCreatureName()),
		LOCTEXT("GuardianScreamsDetail", "Schmerz, ein Ruf nach Hilfe und Wut aus der Tiefe. Der Schwarm wird dichter."), UVaelMagicSettings::Get()->GetElementColor(EVaelElement::Mark), 4.0f);

	// The swarm answers at once
	SwarmCooldown = 0.0f;
}

#undef LOCTEXT_NAMESPACE
