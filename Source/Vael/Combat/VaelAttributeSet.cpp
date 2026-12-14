// Copyright Epic Games, Inc. All Rights Reserved.

#include "Combat/VaelAttributeSet.h"
#include "Engineer/VaelEngineerComponent.h"
#include "Items/VaelPotionEffects.h"
#include "Combat/VaelCharacterBase.h"
#include "Floromant/VaelArmSpecial.h"
#include "Floromant/VaelWildGrowth.h"
#include "Floromant/VaelGlimmDome.h"
#include "Floromant/VaelMoonVeil.h"
#include "Floromant/VaelFairyEscort.h"
#include "GameplayEffectExtension.h"
#include "Magic/VaelGameplayTags.h"
#include "Magic/VaelMagicSettings.h"
#include "AbilitySystemComponent.h"
#include "Player/VaelCharacter.h"
#include "UI/VaelCombatTextSubsystem.h"
#include "Combat/VaelHitFeedbackSubsystem.h"
#include "Vael.h"

void UVaelAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
	}
	else if (Attribute == GetManaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxMana());
	}
	else if (Attribute == GetCorruptionAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, 100.0f);
	}
}

void UVaelAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	const FGameplayAttribute& Attribute = Data.EvaluatedData.Attribute;

	if (Attribute == GetIncomingDamageAttribute())
	{
		float Damage = GetIncomingDamage();
		SetIncomingDamage(0.0f);

		// Weaknesses and resistances of the target, for hits and damage over time alike
		AVaelCharacterBase* Target = Cast<AVaelCharacterBase>(GetOwningActor());
		FGameplayTagContainer DamageTags;

		if (Target != nullptr)
		{
			Data.EffectSpec.GetAllAssetTags(DamageTags);
			Damage *= Target->GetIncomingDamageMultiplier(DamageTags);

			// The Mark marks its victims for everyone's blows
			if (Target->GetAbilitySystemComponent()->HasMatchingGameplayTag(VaelTags::Status_Marked))
			{
				Damage *= UVaelMagicSettings::Get()->MarkedDamageMultiplier;
			}
		}

		// Stronger attackers, like creatures marked by the corruption
		if (const AVaelCharacterBase* Attacker = Cast<AVaelCharacterBase>(Data.EffectSpec.GetContext().GetInstigator()))
		{
			Damage *= Attacker->GetOutgoingDamageMultiplier();
		}

		// The glass dome of a Glimmklee swallows enemy fire and makes the fire of her side burn hotter
		Damage = AVaelGlimmDome::ScaleFireDamage(Target, Data.EffectSpec.GetContext().GetInstigator(), Damage, DamageTags);

		// The veil of a Mondtraufe swallows what enemies strike through it, what her side casts through it hits harder
		Damage = AVaelMoonVeil::ScaleDamage(Target, Data.EffectSpec.GetContext().GetInstigator(), Damage, DamageTags);

		// Feenstaub: what the light fairies dust takes more from everything
		Damage *= AVaelFairyEscort::GetDustScale(Target);

		// Starlight of a Milchstern on the striker, the curse of a Gallstern on the struck
		Damage *= AVaelArmZone::GetDamageScale(Target, Data.EffectSpec.GetContext().GetInstigator());

		// The bubbles of a Blasenfarn swallow a whole blow, a Wetterkerze near notes who struck
		if (Target != nullptr && Target->IsA<AVaelCharacter>())
		{
			Damage = AVaelWildGrowth::OnBlow(Target, Data.EffectSpec.GetContext().GetInstigator(), Damage, Data.EffectSpec.GetPeriod() > 0.0f);
		}

		// The heart shield of a Rußrose swallows it first
		if (AVaelCharacter* Player = Cast<AVaelCharacter>(Target))
		{
			Damage = Player->AbsorbIncoming(Damage, Data.EffectSpec.GetContext().GetInstigator(), DamageTags.HasTag(VaelTags::Element_Fire));
		}

		if (Damage > 0.0f)
		{
			if (Target != nullptr)
			{
				Target->NoteDamageSource(Data.EffectSpec.GetContext().GetInstigator());
				if (Target->IsA<AVaelCharacter>() && Data.EffectSpec.GetPeriod() <= 0.0f)
				{
					// a blow of a tenth of the health is a strong edge
					UVaelHitFeedbackSubsystem::NotePlayerHurt(Target, Data.EffectSpec.GetContext().GetInstigator(), 0.35f + 6.5f * Damage / FMath::Max(GetMaxHealth(), 1.0f));
				}
				Target->OnDamageTaken(Damage, DamageTags);

				// The number on screen: how well the hit worked, from weaknesses and the reaction it caused
				const float BaseDamage = Data.EffectSpec.GetSetByCallerMagnitude(VaelTags::SetByCaller_Damage, false, Damage);
				const float ReactionMultiplier = Data.EffectSpec.GetSetByCallerMagnitude(VaelTags::SetByCaller_Multiplier, false, 1.0f);
				const float EffectMultiplier = ReactionMultiplier * (BaseDamage > 0.0f ? Damage / BaseDamage : 1.0f);

				UVaelCombatTextSubsystem::PostDamage(Target, Damage, EffectMultiplier, Target->IsA<AVaelCharacter>());
				// burning and other effects over time get no flash and sparks on every step
				const bool bOverTime = Data.EffectSpec.GetPeriod() > 0.0f;
				UVaelHitFeedbackSubsystem::OnDamageTaken(Target, Damage, EffectMultiplier, Target->IsA<AVaelCharacter>(), &DamageTags, bOverTime, GetHealth());
			}

			SetHealth(FMath::Clamp(GetHealth() - Damage, 0.0f, GetMaxHealth()));

			// potions of the witch's kitchen: blood oil and frenzy heal the striker, the twilight brew throws damage back
			AActor* Striker = Data.EffectSpec.GetContext().GetInstigator();
			if (const AVaelCharacter* StrikerPlayer = Cast<AVaelCharacter>(Striker); StrikerPlayer != nullptr && StrikerPlayer->IsEngineer())
			{
				StrikerPlayer->GetEngineer()->OnDamageDealt(Damage);
			}
			if (UVaelPotionEffects* StrikerPotions = UVaelPotionEffects::Find(Cast<AVaelCharacter>(Striker)))
			{
				StrikerPotions->OnDamageDealt(Target, Damage);
			}
			if (UVaelPotionEffects* TargetPotions = UVaelPotionEffects::Find(Cast<AVaelCharacter>(Target)))
			{
				TargetPotions->OnDamageTaken(Striker, Damage);
			}

			UE_LOG(LogVael, VeryVerbose, TEXT("'%s' takes %.1f damage, health now %.1f"), *GetNameSafe(GetOwningActor()), Damage, GetHealth());
		}
	}
	else if (Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.0f, GetMaxHealth()));
	}
	else if (Attribute == GetManaAttribute())
	{
		SetMana(FMath::Clamp(GetMana(), 0.0f, GetMaxMana()));
	}
}
