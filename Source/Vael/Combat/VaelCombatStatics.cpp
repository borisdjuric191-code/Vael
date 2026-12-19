// Copyright Epic Games, Inc. All Rights Reserved.

#include "Combat/VaelCombatStatics.h"
#include "Creatures/VaelMaden.h"
#include "Creatures/VaelAngst.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Combat/VaelAttributeSet.h"
#include "Combat/VaelCharacterBase.h"
#include "Combat/VaelGameplayEffects.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Magic/VaelBoneCage.h"
#include "Magic/VaelGameplayTags.h"
#include "Magic/VaelMarkCharge.h"
#include "Magic/VaelMagicSettings.h"
#include "Floromant/VaelArmSpecial.h"
#include "Floromant/VaelFireLimb.h"
#include "Nature/VaelHarvestable.h"
#include "UI/VaelCombatTextSubsystem.h"
#include "Floromant/VaelAdernbaum.h"
#include "Player/VaelCharacter.h"
#include "Vael.h"
#include "Creatures/VaelPoisonPuddle.h"
#include "World/VaelAtmosphere.h"
#include "World/VaelWorldSettings.h"

namespace
{
	UAbilitySystemComponent* GetAbilitySystem(const AActor* Actor)
	{
		return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor);
	}

	/** The attacker may be gone by the time an effect lands; the target then applies the effect to itself */
	UAbilitySystemComponent* GetSourceAbilitySystem(const AActor* Attacker, UAbilitySystemComponent* TargetAbilitySystem)
	{
		UAbilitySystemComponent* SourceAbilitySystem = GetAbilitySystem(Attacker);
		return SourceAbilitySystem != nullptr ? SourceAbilitySystem : TargetAbilitySystem;
	}
}

namespace
{
	/** Whispers each enemy has heard, and when the last one was; they are forgotten after a while */
	constexpr double WhisperMemory = 6.0;
	struct FWhisper
	{
		int32 Count = 0;
		double Time = 0.0;
	};
	TMap<TWeakObjectPtr<AActor>, FWhisper> Whispers;

	void NoteWhisper(AActor* Attacker, AActor* Target, int32 HitsNeeded, float Seconds)
	{
		if (Target->GetWorld() == nullptr || UVaelCombatStatics::HasStatus(Target, EVaelStatus::Fevered))
		{
			return;
		}
		const double Now = Target->GetWorld()->GetTimeSeconds();
		for (auto It = Whispers.CreateIterator(); It; ++It)
		{
			// also those of a game that has ended: its clock ran further than this one
			if (!It->Key.IsValid() || Now - It->Value.Time > WhisperMemory || It->Value.Time > Now)
			{
				It.RemoveCurrent();
			}
		}
		FWhisper& Whisper = Whispers.FindOrAdd(Target);
		Whisper.Time = Now;
		if (++Whisper.Count < HitsNeeded)
		{
			return;
		}
		Whispers.Remove(Target);
		UVaelCombatStatics::ApplyStatus(Attacker, Target, EVaelStatus::Fevered, Seconds);
		if (UVaelCombatStatics::HasStatus(Target, EVaelStatus::Fevered))
		{
			UVaelCombatTextSubsystem::PostPickup(Target, NSLOCTEXT("VaelCombat", "Whispered", "Hört Stimmen"), FLinearColor(FColor(200, 40, 70)));
		}
	}
}

bool UVaelCombatStatics::CanDamage(const AActor* Attacker, const AActor* Target)
{
	if (Attacker == nullptr || Target == nullptr || Attacker == Target)
	{
		return false;
	}

	// Nothing hurts a dodging player or a creature that is already dead
	const AVaelCharacterBase* TargetCharacter = Cast<AVaelCharacterBase>(Target);
	if (TargetCharacter != nullptr && (TargetCharacter->IsInvulnerable() || TargetCharacter->IsDefeated()))
	{
		return false;
	}

	// Players and their servants on one side, everything else on the other
	const auto IsOnPlayerSide = [](const AActor* Actor)
	{
		if (const AVaelCharacterBase* Character = Cast<AVaelCharacterBase>(Actor))
		{
			return Character->IsOnPlayerSide();
		}

		const APawn* Pawn = Cast<APawn>(Actor);
		return Pawn != nullptr && Pawn->IsPlayerControlled();
	};

	// Creatures in fever turn on their own kind
	if (!IsOnPlayerSide(Attacker) && !IsOnPlayerSide(Target) && HasStatus(Attacker, EVaelStatus::Fevered))
	{
		return true;
	}

	return IsOnPlayerSide(Attacker) != IsOnPlayerSide(Target);
}

bool UVaelCombatStatics::ApplySpellHit(AActor* Attacker, AActor* Target, const FVaelSpellHit& Hit, const FVector& KnockbackDirection)
{
	if (GetAbilitySystem(Target) == nullptr || !CanDamage(Attacker, Target))
	{
		return false;
	}

	return ApplyHit(Attacker, Target, Hit, KnockbackDirection);
}

bool UVaelCombatStatics::ApplyNatureHit(AActor* Target, const FVaelSpellHit& Hit, const FVector& KnockbackDirection)
{
	const AVaelCharacterBase* TargetCharacter = Cast<AVaelCharacterBase>(Target);
	if (GetAbilitySystem(Target) == nullptr || (TargetCharacter != nullptr && (TargetCharacter->IsInvulnerable() || TargetCharacter->IsDefeated())))
	{
		return false;
	}

	return ApplyHit(nullptr, Target, Hit, KnockbackDirection);
}

int32 UVaelCombatStatics::ApplySpellHitInRadius(AActor* Attacker, const FVector& Center, float Radius, const FVaelSpellHit& Hit)
{
	UWorld* World = Attacker != nullptr ? Attacker->GetWorld() : nullptr;
	if (World == nullptr || Radius <= 0.0f)
	{
		return 0;
	}

	// Plants that burst on a hit, like the Aschblase, are caught by blasts as well
	AVaelHarvestable::NotifySpellImpact(World, Center, Radius, Hit.Element);
	AVaelMadenSchwarm::NotifySpellImpact(World, Center, Radius, Hit.Element);
	UVaelAtmosphere::NotifySpellImpact(World, Center, Radius, Hit.Element);
	// Poison puddles of the Pfuhlnatter: water washes them away, ice freezes them, fire boils them off
	AVaelPoisonPuddle::NotifySpellImpact(World, Center, Radius, Hit);

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(VaelSpellRadius), false, Attacker);
	World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius), QueryParams);

	// A pawn can overlap with several components, it is hit only once
	TSet<AActor*> HitActors;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		if (Target != nullptr && !HitActors.Contains(Target) && ApplySpellHit(Attacker, Target, Hit, Target->GetActorLocation() - Center))
		{
			HitActors.Add(Target);
		}
	}

	return HitActors.Num();
}

bool UVaelCombatStatics::ApplyHit(AActor* Attacker, AActor* Target, const FVaelSpellHit& Hit, const FVector& KnockbackDirection)
{
	const UVaelMagicSettings* MagicSettings = UVaelMagicSettings::Get();

	// Reactions between the hit and the conditions of the target
	float DamageMultiplier = 1.0f;
	const TCHAR* Reaction = TEXT("");

	if (Hit.bLightning && HasStatus(Target, EVaelStatus::Wet))
	{
		DamageMultiplier *= MagicSettings->LightningOnWetMultiplier;
		Reaction = TEXT(", overloaded");
		UVaelCombatTextSubsystem::PostReaction(Target, NSLOCTEXT("VaelHUD", "Overloaded", "\u00DCberladen!"));
	}

	if (Hit.Element == EVaelElement::Earth && RemoveStatus(Target, EVaelStatus::Frozen))
	{
		DamageMultiplier *= MagicSettings->EarthOnFrozenMultiplier;
		Reaction = TEXT(", shattered");
		UVaelCombatTextSubsystem::PostReaction(Target, NSLOCTEXT("VaelHUD", "Shattered", "Zerschmettert!"));
	}

	if (Hit.Element == EVaelElement::Fire && RemoveStatus(Target, EVaelStatus::Wet))
	{
		DamageMultiplier *= MagicSettings->FireOnWetMultiplier;
		Reaction = TEXT(", dried");
	}

	if (Hit.Element == EVaelElement::Fire && RemoveStatus(Target, EVaelStatus::Pitched))
	{
		DamageMultiplier *= MagicSettings->FireOnPitchedMultiplier;
		Reaction = TEXT(", pitch ignited");
		UVaelCombatTextSubsystem::PostReaction(Target, NSLOCTEXT("VaelHUD", "PitchIgnited", "Pech entflammt!"));
		UVaelFireLimbComponent::NotifyPitchLit(Target);
	}

	if (Hit.Element == EVaelElement::Water)
	{
		if (RemoveStatus(Target, EVaelStatus::Burning))
		{
			Reaction = TEXT(", extinguished");
			UVaelCombatTextSubsystem::PostReaction(Target, NSLOCTEXT("VaelHUD", "Extinguished", "Gel\u00F6scht!"));
		}

		// Water leaves its target wet even if the formula names no condition, unless it comes as ice
		if (Hit.Status == EVaelStatus::None)
		{
			ApplyStatus(Attacker, Target, EVaelStatus::Wet, MagicSettings->DefaultWetDuration);
		}
	}

	DealDamage(Attacker, Target, Hit.Damage * DamageMultiplier, Hit.Element, DamageMultiplier);

	// Some Mark drinks the life of its victims for the caster
	if (Hit.LifeSteal > 0.0f)
	{
		Heal(Attacker, Hit.Damage * DamageMultiplier * Hit.LifeSteal);
	}

	if (Hit.StickySeed > 0.0f)
	{
		UVaelFireLimbComponent::StickSeed(Attacker, Target, Hit.StickySeed * DamageMultiplier);
	}

	// Some Mark leaves a charge in its victims that bursts later
	if (Hit.Charge != EVaelChargeMode::None)
	{
		AVaelMarkCharge::Attach(Attacker, Target, Hit);
	}

	ApplyStatus(Attacker, Target, Hit.Status, Hit.StatusDuration, Hit.StatusDamagePerSecond);
	if (Hit.WhisperHits > 0)
	{
		NoteWhisper(Attacker, Target, Hit.WhisperHits, Hit.WhisperSeconds);
	}

	if (AVaelCharacterBase* TargetCharacter = Cast<AVaelCharacterBase>(Target))
	{
		TargetCharacter->ApplyKnockback(KnockbackDirection, Hit.Knockback);

		if (Hit.StunDuration > 0.0f)
		{
			TargetCharacter->ApplyStun(Hit.StunDuration);
			if (Hit.bBoneCage)
			{
				AVaelBoneCage::Spawn(Attacker, Target, Hit.StunDuration);
			}
		}

		UE_LOG(LogVael, Verbose, TEXT("'%s' hits '%s': %.1f %s damage%s, health now %.1f, conditions: %s"), *GetNameSafe(Attacker), *GetNameSafe(Target),
			Hit.Damage * DamageMultiplier, *VaelTags::GetElementTag(Hit.Element).ToString(), Reaction, TargetCharacter->GetHealth(), *TargetCharacter->GetStatusText().ToString());
	}

	return true;
}

void UVaelCombatStatics::DealDamage(AActor* Attacker, AActor* Target, float InDamage, EVaelElement Element, float ReactionMultiplier)
{
	UAbilitySystemComponent* TargetAbilitySystem = GetAbilitySystem(Target);
	float Damage = InDamage;
	if (TargetAbilitySystem == nullptr || Damage <= 0.0f)
	{
		return;
	}

	// The Adernbaum of a Floromant hit by an enemy: now and then the hit misses her (Luft), fire and earth hurt less
	const AVaelCharacter* Floromant = Cast<AVaelCharacter>(Target);
	const UVaelAdernbaumComponent* Tree = Floromant != nullptr && Floromant->IsFloromant() ? UVaelAdernbaumComponent::Of(Floromant) : nullptr;
	const AVaelCharacterBase* Hitter = Cast<AVaelCharacterBase>(Attacker);
	if (Tree != nullptr && Attacker != Target && (Hitter == nullptr || !Hitter->IsOnPlayerSide()))
	{
		if (FMath::FRand() < Tree->GetStat(EVaelAderStat::Dodge))
		{
			UVaelCombatTextSubsystem::PostReaction(Target, NSLOCTEXT("VaelCombat", "Dodged", "Ausgewichen"));
			return;
		}
		Damage *= 1.0f - FMath::Clamp(Element == EVaelElement::Fire ? Tree->GetStat(EVaelAderStat::FireResist) : Element == EVaelElement::Earth ? Tree->GetStat(EVaelAderStat::EarthResist) : 0.0f, 0.0f, 0.75f);
	}

	UAbilitySystemComponent* SourceAbilitySystem = GetSourceAbilitySystem(Attacker, TargetAbilitySystem);

	FGameplayEffectContextHandle Context = SourceAbilitySystem->MakeEffectContext();
	Context.AddInstigator(Attacker, Attacker);

	const FGameplayEffectSpecHandle DamageSpec = SourceAbilitySystem->MakeOutgoingSpec(UVaelGE_Damage::StaticClass(), 1.0f, Context);
	if (DamageSpec.IsValid())
	{
		DamageSpec.Data->SetSetByCallerMagnitude(VaelTags::SetByCaller_Damage, Damage);
		DamageSpec.Data->SetSetByCallerMagnitude(VaelTags::SetByCaller_Multiplier, ReactionMultiplier);
		DamageSpec.Data->AddDynamicAssetTag(VaelTags::GetElementTag(Element));

		SourceAbilitySystem->ApplyGameplayEffectSpecToTarget(*DamageSpec.Data, TargetAbilitySystem);
	}
}

bool UVaelCombatStatics::HasStatus(const AActor* Target, EVaelStatus Status)
{
	const UAbilitySystemComponent* TargetAbilitySystem = GetAbilitySystem(Target);
	const FGameplayTag StatusTag = VaelTags::GetStatusTag(Status);

	return TargetAbilitySystem != nullptr && StatusTag.IsValid() && TargetAbilitySystem->HasMatchingGameplayTag(StatusTag);
}

void UVaelCombatStatics::ApplyStatus(AActor* Attacker, AActor* Target, EVaelStatus Status, float Duration, float DamagePerSecond)
{
	UAbilitySystemComponent* TargetAbilitySystem = GetAbilitySystem(Target);
	const FGameplayTag StatusTag = VaelTags::GetStatusTag(Status);

	if (TargetAbilitySystem == nullptr || !StatusTag.IsValid() || Duration <= 0.0f)
	{
		return;
	}

	// Water washes the maggots off (also a friend's water)
	if (Status == EVaelStatus::Wet)
	{
		UVaelMaden::WashOff(Target);
	}

	// Something freezing cools the air around it
	if (Status == EVaelStatus::Frozen && !TargetAbilitySystem->HasMatchingGameplayTag(StatusTag))
	{
		UVaelAtmosphere::Add(Target, Target->GetActorLocation(), EVaelAir::Cold, UVaelWorldSettings::Get()->FreezeCold);
	}

	const AVaelCharacterBase* TargetCharacter = Cast<AVaelCharacterBase>(Target);
	if (TargetCharacter != nullptr && !TargetCharacter->CanReceiveStatus(Status))
	{
		return;
	}

	// One effect per condition: renew it and keep the longer of the two durations
	const FGameplayEffectQuery StatusQuery = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(StatusTag));
	for (const float TimeRemaining : TargetAbilitySystem->GetActiveEffectsTimeRemaining(StatusQuery))
	{
		Duration = FMath::Max(Duration, TimeRemaining);
	}
	TargetAbilitySystem->RemoveActiveEffects(StatusQuery);

	UAbilitySystemComponent* SourceAbilitySystem = GetSourceAbilitySystem(Attacker, TargetAbilitySystem);

	FGameplayEffectContextHandle Context = SourceAbilitySystem->MakeEffectContext();
	Context.AddInstigator(Attacker, Attacker);

	const bool bBurning = Status == EVaelStatus::Burning;
	const TSubclassOf<UGameplayEffect> EffectClass = bBurning ? TSubclassOf<UGameplayEffect>(UVaelGE_Burning::StaticClass()) : TSubclassOf<UGameplayEffect>(UVaelGE_Status::StaticClass());

	const FGameplayEffectSpecHandle StatusSpec = SourceAbilitySystem->MakeOutgoingSpec(EffectClass, 1.0f, Context);
	if (StatusSpec.IsValid())
	{
		StatusSpec.Data->SetSetByCallerMagnitude(VaelTags::SetByCaller_Duration, Duration);
		StatusSpec.Data->DynamicGrantedTags.AddTag(StatusTag);

		if (bBurning)
		{
			StatusSpec.Data->SetSetByCallerMagnitude(VaelTags::SetByCaller_Damage, DamagePerSecond * UVaelGE_Burning::StepInterval);
			StatusSpec.Data->AddDynamicAssetTag(VaelTags::Element_Fire);
		}

		SourceAbilitySystem->ApplyGameplayEffectSpecToTarget(*StatusSpec.Data, TargetAbilitySystem);
	}
}

bool UVaelCombatStatics::RemoveStatus(AActor* Target, EVaelStatus Status)
{
	UAbilitySystemComponent* TargetAbilitySystem = GetAbilitySystem(Target);
	const FGameplayTag StatusTag = VaelTags::GetStatusTag(Status);

	if (TargetAbilitySystem == nullptr || !StatusTag.IsValid())
	{
		return false;
	}

	return TargetAbilitySystem->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(StatusTag)) > 0;
}


void UVaelCombatStatics::Heal(AActor* Target, float Amount)
{
	UAbilitySystemComponent* AbilitySystem = GetAbilitySystem(Target);
	const AVaelCharacterBase* Character = Cast<AVaelCharacterBase>(Target);
	if (AbilitySystem == nullptr || Character == nullptr || Character->IsDefeated() || Amount <= 0.0f)
	{
		return;
	}

	// Wounds of a Wundtrieb don't close
	if (AVaelArmZone::FindOn(Target, EVaelArmZoneKind::Wound) != nullptr)
	{
		return;
	}

	// Maggots on the body make healing work worse
	Amount *= UVaelMaden::GetHealShare(Target);
	// the Nid rot of the Endgegner as well
	Amount *= UVaelAngst::GetHealShare(Target);
	AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetHealthAttribute(), FMath::Min(Character->GetHealth() + Amount, Character->GetMaxHealth()));
}
