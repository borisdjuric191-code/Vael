// Copyright Epic Games, Inc. All Rights Reserved.

#include "Floromant/VaelArmSpecial.h"
#include "AbilitySystemComponent.h"
#include "Combat/VaelAttributeSet.h"
#include "Floromant/VaelFloromantSettings.h"
#include "Floromant/VaelFireLimb.h"
#include "Combat/VaelCharacterBase.h"
#include "Combat/VaelCombatStatics.h"
#include "Components/StaticMeshComponent.h"
#include "Creatures/VaelCreature.h"
#include "Creatures/VaelPoisonPuddle.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Floromant/VaelPlantArmData.h"
#include "Floromant/VaelSymbiosis.h"
#include "Floromant/VaelWildGrowth.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Magic/VaelGroundArea.h"
#include "Magic/VaelLightningBolt.h"
#include "Magic/VaelMagicSettings.h"
#include "Magic/VaelSpellEffects.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/VaelCharacter.h"
#include "UI/VaelCombatTextSubsystem.h"
#include "VaelAssets.h"
#include "World/VaelRegion.h"

namespace
{
	/** A frost hit is remembered this long; the third (shadow: second) within it freezes */
	constexpr float FrostMemory = 4.0f;
	constexpr float FrozenSeconds = 1.6f;

	struct FFrost
	{
		int32 Count = 0;
		double Time = 0.0;
	};
	TMap<TWeakObjectPtr<AActor>, FFrost> FrostHits;

	/** Everyone the instigator may hurt, alive and not hidden */
	TArray<AVaelCharacterBase*> FindEnemies(APawn* Instigator)
	{
		TArray<AVaelCharacterBase*> Enemies;
		UWorld* World = Instigator != nullptr ? Instigator->GetWorld() : nullptr;
		if (World == nullptr)
		{
			return Enemies;
		}
		for (TActorIterator<AVaelCharacterBase> It(World); It; ++It)
		{
			const AVaelCreature* Creature = Cast<AVaelCreature>(*It);
			if (It->IsDefeated() || !UVaelCombatStatics::CanDamage(Instigator, *It) || (Creature != nullptr && Creature->IsHiddenFromAim()))
			{
				continue;
			}
			Enemies.Add(*It);
		}
		return Enemies;
	}

	/** The enemies within the reach of a point, or in a cone from it along the flat direction (HalfAngle 180 = all around) */
	TArray<AVaelCharacterBase*> FindInCone(APawn* Instigator, const FVector& From, const FVector& Direction, float Reach, float HalfAngle)
	{
		TArray<AVaelCharacterBase*> Found;
		const FVector Flat = Direction.GetSafeNormal2D();
		const float MinDot = FMath::Cos(FMath::DegreesToRadians(HalfAngle));
		for (AVaelCharacterBase* Enemy : FindEnemies(Instigator))
		{
			const FVector To = Enemy->GetActorLocation() - From;
			if (To.Size2D() > Reach || FMath::Abs(To.Z) > 400.0f)
			{
				continue;
			}
			if (HalfAngle < 180.0f && To.Size2D() > 60.0f && FVector::DotProduct(To.GetSafeNormal2D(), Flat) < MinDot)
			{
				continue;
			}
			Found.Add(Enemy);
		}
		Found.Sort([&From](const AVaelCharacterBase& A, const AVaelCharacterBase& B)
		{
			return FVector::DistSquared2D(A.GetActorLocation(), From) < FVector::DistSquared2D(B.GetActorLocation(), From);
		});
		return Found;
	}

	/** The first enemy on a line, within its width */
	AVaelCharacterBase* FindOnLine(APawn* Instigator, const FVector& From, const FVector& Direction, float Reach, float Width)
	{
		AVaelCharacterBase* Best = nullptr;
		float BestAlong = Reach;
		const FVector Flat = Direction.GetSafeNormal2D();
		for (AVaelCharacterBase* Enemy : FindEnemies(Instigator))
		{
			const FVector To = Enemy->GetActorLocation() - From;
			const float Along = FVector::DotProduct(FVector(To.X, To.Y, 0.0f), Flat);
			if (Along < 0.0f || Along > BestAlong || FMath::Abs(To.Z) > 300.0f)
			{
				continue;
			}
			const float Side = (FVector(To.X, To.Y, 0.0f) - Flat * Along).Size();
			if (Side <= Width + Enemy->GetSimpleCollisionRadius())
			{
				BestAlong = Along;
				Best = Enemy;
			}
		}
		return Best;
	}

	/** The ground under a point (or the point itself) */
	FVector GroundAt(const UWorld* World, const FVector& Point)
	{
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(VaelArmGround), false);
		if (World != nullptr && World->LineTraceSingleByChannel(Hit, Point + FVector(0.0f, 0.0f, 250.0f), Point - FVector(0.0f, 0.0f, 1500.0f), ECC_WorldStatic, Params))
		{
			return Hit.ImpactPoint;
		}
		return Point;
	}

	/** Where a thrown thing lands: on the nearest enemy ahead, or this far ahead */
	FVector AimPoint(APawn* Instigator, const FVector& Muzzle, const FVector& Direction, float Reach, float Share)
	{
		const TArray<AVaelCharacterBase*> Ahead = FindInCone(Instigator, Muzzle, Direction, Reach, 30.0f);
		const FVector Point = Ahead.IsEmpty() ? Muzzle + Direction.GetSafeNormal2D() * Reach * Share : Ahead[0]->GetActorLocation();
		return GroundAt(Instigator->GetWorld(), Point);
	}

	FVaelSpellHit MakeHit(float Damage, EVaelElement Element)
	{
		FVaelSpellHit Hit;
		Hit.Damage = Damage;
		Hit.Element = Element;
		Hit.Knockback = 40.0f;
		return Hit;
	}

	void Say(const AActor* Target, const FText& Text, const FLinearColor& Color)
	{
		UVaelCombatTextSubsystem::PostPickup(Target, Text, Color);
	}

	/** Shots fired by a tower, not by her hand: the muzzle stands far from her (no updraft for her then) */
	bool IsFromHand(const APawn* Instigator, const FVector& Muzzle)
	{
		return Instigator != nullptr && FVector::Dist(Instigator->GetActorLocation(), Muzzle) < 250.0f;
	}

	// ------------------------------------------------------------ the ten

	bool FrostNeedles(APawn* Instigator, const UVaelPlantArmData* Plant, const FVector& Muzzle, const FVector& Direction, float Power, bool bShadow, float Reach)
	{
		const FLinearColor Color = Plant->GetColor(bShadow);
		AVaelCharacterBase* Hit = FindOnLine(Instigator, Muzzle, Direction, Reach, 40.0f);
		const FVector End = Hit != nullptr ? Hit->GetActorLocation() : Muzzle + Direction.GetSafeNormal2D() * Reach;
		AVaelLightningBolt::Spawn(Instigator, Muzzle, End, Color, 0.12f, 0.3f, false);
		if (Hit == nullptr)
		{
			return true;
		}
		FVaelSpellHit Needle = MakeHit(Plant->SpecialDamage * Power, EVaelElement::Water);
		Needle.Status = EVaelStatus::Slowed;
		Needle.StatusDuration = 2.0f;
		UVaelCombatStatics::ApplySpellHit(Instigator, Hit, Needle, Direction.GetSafeNormal2D());

		// Rime grows on what it hits: the third needle in a short while freezes it solid
		const double Now = Instigator->GetWorld()->GetTimeSeconds();
		FFrost& Frost = FrostHits.FindOrAdd(Hit);
		if (Now - Frost.Time > FrostMemory)
		{
			Frost.Count = 0;
		}
		Frost.Time = Now;
		if (++Frost.Count >= (bShadow ? 2 : 3))
		{
			Frost.Count = 0;
			UVaelCombatStatics::ApplyStatus(Instigator, Hit, EVaelStatus::Frozen, FrozenSeconds);
			Say(Hit, NSLOCTEXT("VaelArmSpecial", "Frozen", "Bereift"), Color);
		}
		// forget the dead now and then
		if (FrostHits.Num() > 64)
		{
			for (auto It = FrostHits.CreateIterator(); It; ++It)
			{
				if (!It->Key.IsValid() || Now - It->Value.Time > FrostMemory)
				{
					It.RemoveCurrent();
				}
			}
		}
		return true;
	}

	bool ChainLightning(APawn* Instigator, const UVaelPlantArmData* Plant, const FVector& Muzzle, const FVector& Direction, float Power, bool bShadow, float Reach)
	{
		const FLinearColor Color = Plant->GetColor(bShadow);
		const TArray<AVaelCharacterBase*> Ahead = FindInCone(Instigator, Muzzle, Direction, Reach, 30.0f);
		if (Ahead.IsEmpty())
		{
			// it crackles into the air
			AVaelLightningBolt::Spawn(Instigator, Muzzle, Muzzle + Direction.GetSafeNormal2D() * Reach * 0.4f, Color, 0.15f, 0.5f, false, bShadow);
			return true;
		}
		TSet<AActor*> Struck;
		FVector From = Muzzle;
		float Damage = Plant->SpecialDamage * Power;
		AVaelCharacterBase* Current = Ahead[0];
		const float Leap = bShadow ? 650.0f : 500.0f;
		auto Strike = [&](AVaelCharacterBase* Target, const FVector& Start, float Amount)
		{
			AVaelLightningBolt::Spawn(Instigator, Start, Target->GetActorLocation(), Color, 0.22f, 0.7f, true, bShadow);
			FVaelSpellHit Bolt = MakeHit(Amount, EVaelElement::Air);
			Bolt.bLightning = true;
			if (bShadow)
			{
				Bolt.Status = EVaelStatus::Burning;
				Bolt.StatusDuration = 2.0f;
				Bolt.StatusDamagePerSecond = 2.0f * Power;
			}
			UVaelCombatStatics::ApplySpellHit(Instigator, Target, Bolt, (Target->GetActorLocation() - Start).GetSafeNormal2D());
			Struck.Add(Target);
		};
		for (int32 Jump = 0; Current != nullptr && Jump <= Plant->SpecialCount + (bShadow ? 2 : 0); ++Jump)
		{
			Strike(Current, From, Damage);
			From = Current->GetActorLocation();
			Damage *= 0.8f;
			AVaelCharacterBase* Next = nullptr;
			for (AVaelCharacterBase* Other : FindInCone(Instigator, From, FVector::ForwardVector, Leap, 180.0f))
			{
				if (!Struck.Contains(Other))
				{
					Next = Other;
					break;
				}
			}
			Current = Next;
		}
		// The beard grounds itself in water: every wet enemy near the first one gets a bolt of its own
		const AActor* First = Ahead[0];
		for (AVaelCharacterBase* Wet : FindInCone(Instigator, First->GetActorLocation(), FVector::ForwardVector, 700.0f, 180.0f))
		{
			if (!Struck.Contains(Wet) && UVaelCombatStatics::HasStatus(Wet, EVaelStatus::Wet))
			{
				Strike(Wet, First->GetActorLocation(), Plant->SpecialDamage * Power * 0.6f);
			}
		}
		return true;
	}

	bool Gust(APawn* Instigator, const UVaelPlantArmData* Plant, const FVector& Muzzle, const FVector& Direction, float Power, bool bShadow, float Reach)
	{
		const FLinearColor Color = Plant->GetColor(bShadow);
		const FVector Flat = Direction.GetSafeNormal2D();
		for (AVaelCharacterBase* Enemy : FindInCone(Instigator, Muzzle, Flat, Reach, 35.0f))
		{
			FVaelSpellHit Blow = MakeHit(Plant->SpecialDamage * Power, EVaelElement::Air);
			Blow.Knockback = bShadow ? 250.0f : 1100.0f;
			UVaelCombatStatics::ApplySpellHit(Instigator, Enemy, Blow, (Enemy->GetActorLocation() - Muzzle).GetSafeNormal2D());
			if (bShadow)
			{
				// the falling sail throws them up, and they come down hard
				if (ACharacter* Thrown = Cast<ACharacter>(Enemy))
				{
					Thrown->LaunchCharacter(FVector(0.0f, 0.0f, 950.0f), false, true);
				}
				Enemy->ApplyStun(1.2f);
			}
		}
		AVaelArmZone::Make(EVaelArmZoneKind::Pulse, Instigator, GroundAt(Instigator->GetWorld(), Muzzle + Flat * Reach * 0.5f) + FVector(0.0f, 0.0f, 60.0f), Color, Reach * 0.5f, 0.35f, 0.0f, bShadow);
		VaelSymbiosis::MuzzlePuff(Instigator, Plant, Muzzle, bShadow, 3.0f);

		// The updraft lifts her (only from her own hand): a hop back and a slow glide down
		if (!bShadow && IsFromHand(Instigator, Muzzle))
		{
			if (ACharacter* Her = Cast<ACharacter>(Instigator))
			{
				Her->LaunchCharacter(-Flat * 300.0f + FVector(0.0f, 0.0f, 780.0f), true, true);
				AVaelArmZone::Make(EVaelArmZoneKind::Glide, Instigator, Her->GetActorLocation(), Color, 0.0f, Plant->SpecialSeconds, 0.0f, false, Her);
			}
		}
		return true;
	}

	bool Glaze(APawn* Instigator, const UVaelPlantArmData* Plant, const FVector& Muzzle, const FVector& Direction, float Power, bool bShadow, float Reach)
	{
		const FLinearColor Color = Plant->GetColor(bShadow);
		if (bShadow)
		{
			// Scherbenbluete: the glaze goes over an enemy, holds it stiff, and bursts
			const TArray<AVaelCharacterBase*> Ahead = FindInCone(Instigator, Muzzle, Direction, Reach, 30.0f);
			if (Ahead.IsEmpty() || AVaelArmZone::FindGlaze(Ahead[0]) != nullptr)
			{
				return false;
			}
			UVaelCombatStatics::ApplyStatus(Instigator, Ahead[0], EVaelStatus::Slowed, Plant->SpecialSeconds);
			AVaelArmZone::Make(EVaelArmZoneKind::Glaze, Instigator, Ahead[0]->GetActorLocation(), Color, Plant->SpecialRadius, Plant->SpecialSeconds,
				Plant->SpecialDamage * Power * 2.5f, true, Ahead[0]);
			return true;
		}
		// The ally in most need (herself too) gets a coat of porcelain
		AVaelCharacter* Best = nullptr;
		float BestShare = 2.0f;
		for (TActorIterator<AVaelCharacter> It(Instigator->GetWorld()); It; ++It)
		{
			if (It->IsDowned() || FVector::Dist2D(It->GetActorLocation(), Instigator->GetActorLocation()) > Reach || AVaelArmZone::FindGlaze(*It) != nullptr)
			{
				continue;
			}
			const float Share = It->GetHealth() / FMath::Max(It->GetMaxHealth(), 1.0f) + (*It == Instigator ? 0.15f : 0.0f);
			if (Share < BestShare)
			{
				BestShare = Share;
				Best = *It;
			}
		}
		if (Best == nullptr)
		{
			return false;
		}
		Best->AddHeartShield(Plant->SpecialDamage * Power * 3.0f, Plant->SpecialSeconds);
		AVaelArmZone::Make(EVaelArmZoneKind::Glaze, Instigator, Best->GetActorLocation(), Color, Plant->SpecialRadius, Plant->SpecialSeconds, Plant->SpecialDamage * Power, false, Best);
		Say(Best, NSLOCTEXT("VaelArmSpecial", "Glazed", "Glasiert"), Color);
		return true;
	}

	bool Resonance(APawn* Instigator, const UVaelPlantArmData* Plant, const FVector& Muzzle, const FVector& Direction, float Power, bool bShadow, float Reach)
	{
		const FLinearColor Color = Plant->GetColor(bShadow);
		const TArray<AVaelCharacterBase*> Caught = FindInCone(Instigator, Muzzle, Direction, Reach, 22.0f);
		// the tone swells in every body it passes: the more it catches, the harder it hits each
		const float Damage = Plant->SpecialDamage * Power * (1.0f + 0.25f * FMath::Max(Caught.Num() - 1, 0));
		for (AVaelCharacterBase* Enemy : Caught)
		{
			UVaelCombatStatics::ApplySpellHit(Instigator, Enemy, MakeHit(Damage, EVaelElement::Air), (Enemy->GetActorLocation() - Muzzle).GetSafeNormal2D());
			if (bShadow)
			{
				UVaelCombatStatics::ApplyStatus(Instigator, Enemy, EVaelStatus::Feared, 2.5f);
			}
			else
			{
				Enemy->ApplyStun(0.9f);
			}
		}
		const FVector Flat = Direction.GetSafeNormal2D();
		for (int32 Ring = 1; Ring <= 3; ++Ring)
		{
			AVaelArmZone::Make(EVaelArmZoneKind::Pulse, Instigator, Muzzle + Flat * Reach * Ring / 3.5f, Color, 60.0f + 70.0f * Ring, 0.25f + 0.1f * Ring, 0.0f, bShadow);
		}
		if (Caught.Num() >= 3)
		{
			Say(Caught[0], NSLOCTEXT("VaelArmSpecial", "Resonance", "Resonanz"), Color);
		}
		return true;
	}

	bool Spores(APawn* Instigator, const UVaelPlantArmData* Plant, const FVector& Muzzle, const FVector& Direction, float Power, bool bShadow, float Reach)
	{
		const FVector Where = AimPoint(Instigator, Muzzle, Direction, Reach, 0.6f);
		AVaelArmZone::Make(EVaelArmZoneKind::Spores, Instigator, Where + FVector(0.0f, 0.0f, 40.0f), Plant->GetColor(bShadow), Plant->SpecialRadius, Plant->SpecialSeconds,
			Plant->SpecialDamage * Power, bShadow);
		return true;
	}

	bool IceWall(APawn* Instigator, const UVaelPlantArmData* Plant, const FVector& Muzzle, const FVector& Direction, float Power, bool bShadow, float Reach)
	{
		const FLinearColor Color = Plant->GetColor(bShadow);
		const FVector Flat = Direction.GetSafeNormal2D();
		const UWorld* World = Instigator->GetWorld();
		TArray<FVector> Pillars;
		if (bShadow)
		{
			// Firngrab: ice bursts up under the enemies where she points
			const FVector Where = AimPoint(Instigator, Muzzle, Flat, Reach, 0.6f);
			for (AVaelCharacterBase* Enemy : FindInCone(Instigator, Where, Flat, Plant->SpecialRadius, 180.0f))
			{
				if (Pillars.Num() >= Plant->SpecialCount)
				{
					break;
				}
				UVaelCombatStatics::ApplySpellHit(Instigator, Enemy, MakeHit(Plant->SpecialDamage * Power, EVaelElement::Water), FVector::UpVector);
				UVaelCombatStatics::ApplyStatus(Instigator, Enemy, EVaelStatus::Frozen, FrozenSeconds);
				Pillars.Add(GroundAt(World, Enemy->GetActorLocation()));
			}
			if (Pillars.IsEmpty())
			{
				Pillars.Add(Where);
			}
			AVaelArmZone::Make(EVaelArmZoneKind::IceWall, Instigator, Pillars[0], Color, 0.0f, FrozenSeconds, 0.0f, true, nullptr, Pillars, false);
			return true;
		}
		// A wall across the way, as long as she has pillars
		const FVector Centre = GroundAt(World, Muzzle + Flat * FMath::Min(350.0f, Reach));
		const FVector Side(-Flat.Y, Flat.X, 0.0f);
		const int32 Count = FMath::Max(Plant->SpecialCount, 1);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Pillars.Add(GroundAt(World, Centre + Side * (Index - (Count - 1) * 0.5f) * 95.0f));
		}
		AVaelArmZone::Make(EVaelArmZoneKind::IceWall, Instigator, Centre, Color, 0.0f, Plant->SpecialSeconds, 0.0f, false, nullptr, Pillars, true);
		return true;
	}

	bool Ember(APawn* Instigator, const UVaelPlantArmData* Plant, const FVector& Muzzle, const FVector& Direction, float Power, bool bShadow, float Reach)
	{
		const FVector Where = AimPoint(Instigator, Muzzle, Direction, Reach, 0.5f);
		AVaelArmZone::Make(EVaelArmZoneKind::Ember, Instigator, Where + FVector(0.0f, 0.0f, 25.0f), Plant->GetColor(bShadow), Plant->SpecialRadius, Plant->SpecialSeconds,
			Plant->SpecialDamage * Power, bShadow);
		return true;
	}

	bool Silence(APawn* Instigator, const UVaelPlantArmData* Plant, const FVector& Muzzle, const FVector& Direction, float Power, bool bShadow, float Reach)
	{
		const FLinearColor Color = Plant->GetColor(bShadow);
		const TArray<AVaelCharacterBase*> Ahead = FindInCone(Instigator, Muzzle, Direction, Reach, 25.0f);
		if (Ahead.IsEmpty())
		{
			return false;
		}
		AVaelCharacterBase* Target = Ahead[0];
		AVaelLightningBolt::Spawn(Instigator, Muzzle, Target->GetActorLocation(), Color, 0.14f, 0.25f, false, true);
		UVaelCombatStatics::ApplySpellHit(Instigator, Target, MakeHit(Plant->SpecialDamage * Power, EVaelElement::Earth), Direction.GetSafeNormal2D());
		// the thorn takes its voice: the blow it is winding up breaks off, and its next ones go dull
		Target->ApplyStun(0.5f);
		if (AVaelCreature* Creature = Cast<AVaelCreature>(Target))
		{
			Creature->Silence(Plant->SpecialSeconds, 0.3f);
		}
		Say(Target, NSLOCTEXT("VaelArmSpecial", "Silenced", "Verstummt"), Color);
		return true;
	}

	bool StormEye(APawn* Instigator, const UVaelPlantArmData* Plant, const FVector& Muzzle, const FVector& Direction, float Power, bool bShadow, float Reach)
	{
		const FVector Where = AimPoint(Instigator, Muzzle, Direction, Reach, 0.6f);
		AVaelArmZone::Make(EVaelArmZoneKind::StormEye, Instigator, Where + FVector(0.0f, 0.0f, 30.0f), Plant->GetColor(bShadow), Plant->SpecialRadius, Plant->SpecialSeconds,
			Plant->SpecialDamage * Power, bShadow);
		return true;
	}

	// ------------------------------------------------------------ star and grove (Boris 2026-12-13)

	bool StarDrop(APawn* Instigator, const UVaelPlantArmData* Plant, const FVector& Muzzle, const FVector& Direction, float Power, bool bShadow, float Reach)
	{
		const FLinearColor Color = Plant->GetColor(bShadow);
		if (bShadow)
		{
			// Gallstern: the curse goes to the first enemy ahead that doesn't carry one yet, else it renews the nearest
			const TArray<AVaelCharacterBase*> Ahead = FindInCone(Instigator, Muzzle, Direction, Reach, 30.0f);
			if (Ahead.IsEmpty())
			{
				return false;
			}
			AVaelCharacterBase* Victim = Ahead[0];
			for (AVaelCharacterBase* Enemy : Ahead)
			{
				if (AVaelArmZone::FindOn(Enemy, EVaelArmZoneKind::Gall) == nullptr)
				{
					Victim = Enemy;
					break;
				}
			}
			AVaelLightningBolt::Spawn(Instigator, Muzzle, Victim->GetActorLocation(), Color, 0.16f, 0.3f, false, true);
			UVaelCombatStatics::ApplySpellHit(Instigator, Victim, MakeHit(Plant->SpecialDamage * Power, EVaelElement::Earth), Direction.GetSafeNormal2D());
			if (AVaelArmZone* Curse = AVaelArmZone::FindOn(Victim, EVaelArmZoneKind::Gall))
			{
				Curse->Renew();
			}
			else if (AVaelArmZone* Made = AVaelArmZone::Make(EVaelArmZoneKind::Gall, Instigator, Victim->GetActorLocation(), Color, Plant->SpecialRadius, Plant->SpecialSeconds,
				Plant->SpecialShare, true, Victim))
			{
				Made->Leaps = Plant->SpecialCount;
				Made->LeapReach = Plant->SpecialRadius;
				Say(Victim, NSLOCTEXT("VaelArmSpecial", "Cursed", "Verflucht"), Color);
			}
			return true;
		}
		// Milchstern: the teammate she points at, else the nearest one, else herself; whoever has no starlight yet goes first
		AVaelCharacter* Best = nullptr;
		float BestScore = TNumericLimits<float>::Max();
		for (TActorIterator<AVaelCharacter> It(Instigator->GetWorld()); It; ++It)
		{
			const FVector To = It->GetActorLocation() - Instigator->GetActorLocation();
			if (It->IsDowned() || To.Size2D() > Reach)
			{
				continue;
			}
			const bool bAhead = FVector::DotProduct(To.GetSafeNormal2D(), Direction.GetSafeNormal2D()) > 0.85f;
			const float Score = To.Size2D() + (bAhead ? 0.0f : 2000.0f) + (*It == Instigator ? 10000.0f : 0.0f)
				+ (AVaelArmZone::FindOn(*It, EVaelArmZoneKind::Star) != nullptr ? 20000.0f : 0.0f);
			if (Score < BestScore)
			{
				BestScore = Score;
				Best = *It;
			}
		}
		if (Best == nullptr)
		{
			return false;
		}
		if (AVaelArmZone* Star = AVaelArmZone::FindOn(Best, EVaelArmZoneKind::Star))
		{
			Star->Renew();
			return true;
		}
		AVaelArmZone::Make(EVaelArmZoneKind::Star, Instigator, Best->GetActorLocation(), Color, 60.0f, Plant->SpecialSeconds, Plant->SpecialShare, false, Best);
		Say(Best, NSLOCTEXT("VaelArmSpecial", "Starlit", "Sternenstark"), Color);
		return true;
	}

	bool Cleanse(APawn* Instigator, const UVaelPlantArmData* Plant, const FVector& Muzzle, const FVector& Direction, float Power, bool bShadow, float Reach)
	{
		const FLinearColor Color = Plant->GetColor(bShadow);
		UWorld* World = Instigator->GetWorld();
		if (bShadow)
		{
			// Wundtrieb: thorns tear open whoever stands ahead
			const TArray<AVaelCharacterBase*> Ahead = FindInCone(Instigator, Muzzle, Direction, Reach, 28.0f);
			for (int32 Index = 0; Index < Ahead.Num() && Index < Plant->SpecialCount; ++Index)
			{
				AVaelCharacterBase* Torn = Ahead[Index];
				AVaelLightningBolt::Spawn(Instigator, Muzzle, Torn->GetActorLocation(), Color, 0.12f, 0.3f, false, true);
				UVaelCombatStatics::ApplySpellHit(Instigator, Torn, MakeHit(Plant->SpecialDamage * Power, EVaelElement::Earth), Direction.GetSafeNormal2D());
				if (AVaelArmZone* Wound = AVaelArmZone::FindOn(Torn, EVaelArmZoneKind::Wound))
				{
					Wound->Renew();
				}
				else if (!Torn->IsDefeated())
				{
					AVaelArmZone::Make(EVaelArmZoneKind::Wound, Instigator, Torn->GetActorLocation(), Color, 60.0f, Plant->SpecialSeconds, Plant->SpecialDamage * Power * 0.5f, true, Torn);
					Say(Torn, NSLOCTEXT("VaelArmSpecial", "Wounded", "Blutet"), Color);
				}
			}
			return !Ahead.IsEmpty();
		}
		// Hainschoessling: the circle opens round her feet (or round the tower), and a little corruption goes with it
		const FVector Centre = GroundAt(World, IsFromHand(Instigator, Muzzle) ? Instigator->GetActorLocation() : Muzzle);
		// a circle she still stands in goes on and grows no second one over it
		AVaelArmZone* Grove = nullptr;
		for (TActorIterator<AVaelArmZone> It(World); It && Grove == nullptr; ++It)
		{
			if (It->IsFrom(EVaelArmZoneKind::Grove, Instigator) && FVector::Dist2D(It->GetActorLocation(), Centre) < Plant->SpecialRadius * 0.5f)
			{
				Grove = *It;
			}
		}
		if (Grove != nullptr)
		{
			Grove->Renew();
		}
		else
		{
			AVaelArmZone::Make(EVaelArmZoneKind::Grove, Instigator, Centre + FVector(0.0f, 0.0f, 12.0f), Color, Plant->SpecialRadius, Plant->SpecialSeconds, Plant->SpecialDamage * Power, false);
		}
		if (AVaelRegion* Region = AVaelRegion::GetRegionAt(World, Centre))
		{
			Region->AddCorruption(-Plant->SpecialShare);
		}
		return true;
	}
}

bool VaelArmSpecial::Fire(APawn* Instigator, const UVaelPlantArmData* Plant, const FVector& Muzzle, const FVector& Direction, float Power, bool bShadow, float Reach)
{
	if (Instigator == nullptr || Plant == nullptr || Instigator->GetWorld() == nullptr)
	{
		return false;
	}
	const FVector Flat = Direction.GetSafeNormal2D().IsNearlyZero() ? Instigator->GetActorForwardVector() : Direction.GetSafeNormal2D();
	const float Range = Reach > 0.0f ? Reach : Plant->SpecialRange;
	switch (Plant->Special)
	{
	case EVaelArmSpecial::FrostNeedles: return FrostNeedles(Instigator, Plant, Muzzle, Flat, Power, bShadow, Range);
	case EVaelArmSpecial::ChainLightning: return ChainLightning(Instigator, Plant, Muzzle, Flat, Power, bShadow, Range);
	case EVaelArmSpecial::Gust: return Gust(Instigator, Plant, Muzzle, Flat, Power, bShadow, Range);
	case EVaelArmSpecial::Glaze: return Glaze(Instigator, Plant, Muzzle, Flat, Power, bShadow, Range);
	case EVaelArmSpecial::Resonance: return Resonance(Instigator, Plant, Muzzle, Flat, Power, bShadow, Range);
	case EVaelArmSpecial::Spores: return Spores(Instigator, Plant, Muzzle, Flat, Power, bShadow, Range);
	case EVaelArmSpecial::IceWall: return IceWall(Instigator, Plant, Muzzle, Flat, Power, bShadow, Range);
	case EVaelArmSpecial::Ember: return Ember(Instigator, Plant, Muzzle, Flat, Power, bShadow, Range);
	case EVaelArmSpecial::Silence: return Silence(Instigator, Plant, Muzzle, Flat, Power, bShadow, Range);
	case EVaelArmSpecial::StormEye: return StormEye(Instigator, Plant, Muzzle, Flat, Power, bShadow, Range);
	case EVaelArmSpecial::StarDrop: return StarDrop(Instigator, Plant, Muzzle, Flat, Power, bShadow, Range);
	case EVaelArmSpecial::Cleanse: return Cleanse(Instigator, Plant, Muzzle, Flat, Power, bShadow, Range);
	case EVaelArmSpecial::Bubbles:
	case EVaelArmSpecial::Honey:
	case EVaelArmSpecial::Smoke:
	case EVaelArmSpecial::WeatherCandle: return AVaelWildGrowth::Grow(Instigator, Plant, Muzzle, Flat, Power, bShadow, Range);
	default: return false;
	}
}

// ---------------------------------------------------------------- the lasting things

AVaelArmZone::AVaelArmZone()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

AVaelArmZone* AVaelArmZone::Make(EVaelArmZoneKind InKind, APawn* Instigator, const FVector& Location, const FLinearColor& InColor, float InRadius, float InSeconds,
	float InDamage, bool bInShadow, AActor* InTarget, const TArray<FVector>& InPoints, bool bInBlocking)
{
	UWorld* World = Instigator != nullptr ? Instigator->GetWorld() : nullptr;
	if (World == nullptr)
	{
		return nullptr;
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Parameters.bDeferConstruction = true;
	AVaelArmZone* Zone = World->SpawnActor<AVaelArmZone>(AVaelArmZone::StaticClass(), FTransform(Location), Parameters);
	if (Zone == nullptr)
	{
		return nullptr;
	}
	Zone->Kind = InKind;
	Zone->Caster = Instigator;
	Zone->Target = InTarget;
	Zone->Points = InPoints;
	Zone->Color = InColor;
	Zone->Radius = InRadius;
	Zone->Seconds = FMath::Max(InSeconds, 0.1f);
	Zone->Damage = InDamage;
	Zone->bShadow = bInShadow;
	Zone->bBlocking = bInBlocking;
	Zone->FinishSpawning(FTransform(Location));
	Zone->Build();
	return Zone;
}

AVaelArmZone* AVaelArmZone::FindGlaze(const AActor* InTarget)
{
	if (InTarget == nullptr || InTarget->GetWorld() == nullptr)
	{
		return nullptr;
	}
	for (TActorIterator<AVaelArmZone> It(InTarget->GetWorld()); It; ++It)
	{
		if (It->Kind == EVaelArmZoneKind::Glaze && !It->bShattered && It->Target.Get() == InTarget)
		{
			return *It;
		}
	}
	return nullptr;
}

AVaelArmZone* AVaelArmZone::FindOn(const AActor* InTarget, EVaelArmZoneKind InKind)
{
	if (InTarget == nullptr || InTarget->GetWorld() == nullptr)
	{
		return nullptr;
	}
	for (TActorIterator<AVaelArmZone> It(InTarget->GetWorld()); It; ++It)
	{
		if (It->Kind == InKind && It->Target.Get() == InTarget && It->Age < It->Seconds)
		{
			return *It;
		}
	}
	return nullptr;
}

float AVaelArmZone::GetDamageScale(const AActor* InTarget, const AActor* Attacker)
{
	float Scale = 1.0f;
	if (const AVaelArmZone* Curse = FindOn(InTarget, EVaelArmZoneKind::Gall))
	{
		Scale += Curse->Damage;
	}
	if (const AVaelArmZone* Star = Attacker != InTarget ? FindOn(Attacker, EVaelArmZoneKind::Star) : nullptr)
	{
		Scale *= 1.0f + Star->Damage;
	}
	return Scale;
}

void AVaelArmZone::LeapOn()
{
	APawn* Source = Caster.Get();
	if (Source != nullptr && Leaps > 0)
	{
		for (AVaelCharacterBase* Enemy : FindInCone(Source, GetActorLocation(), FVector::ForwardVector, LeapReach, 180.0f))
		{
			if (Enemy == Target.Get() || FindOn(Enemy, EVaelArmZoneKind::Gall) != nullptr)
			{
				continue;
			}
			AVaelLightningBolt::Spawn(Source, GetActorLocation(), Enemy->GetActorLocation(), Color, 0.25f, 0.4f, false, true);
			if (AVaelArmZone* Next = Make(EVaelArmZoneKind::Gall, Source, Enemy->GetActorLocation(), Color, Radius, Seconds, Damage, true, Enemy))
			{
				Next->Leaps = Leaps - 1;
				Next->LeapReach = LeapReach;
			}
			Say(Enemy, NSLOCTEXT("VaelArmSpecial", "CurseLeaps", "Fluch springt über"), Color);
			break;
		}
	}
	Destroy();
}

void AVaelArmZone::TickOnBody(float Fade)
{
	const AActor* Body = Target.Get();
	if (Body == nullptr)
	{
		return;
	}
	const float Wide = FMath::Max(Body->GetSimpleCollisionRadius(), 35.0f);
	const float Tall = FMath::Max(Body->GetSimpleCollisionHalfHeight(), 45.0f);
	const int32 Num = FMath::Max(Shapes.Num(), 1);
	for (int32 Index = 0; Index < Shapes.Num(); ++Index)
	{
		const float Turn = UE_TWO_PI * Index / Num;
		FVector Place;
		float Glow = 1.0f;
		if (Kind == EVaelArmZoneKind::Star)
		{
			// the drop falls from above, then its lights circle the shoulders, each at its own pace
			const float Angle = Turn + Age * (1.7f + 0.3f * (Index % 3));
			const float Fall = FMath::Square(FMath::Clamp(1.0f - Age / 0.45f, 0.0f, 1.0f)) * 420.0f;
			Place = FVector(FMath::Cos(Angle) * Wide * 1.35f, FMath::Sin(Angle) * Wide * 1.35f, Tall * (0.55f + 0.3f * FMath::Sin(Age * 2.1f + Index * 2.0f)) + Fall);
			Glow = 1.4f + 0.7f * FMath::Sin(Age * 5.0f + Index * 1.9f);
		}
		else if (Kind == EVaelArmZoneKind::Gall)
		{
			// gall hangs heavy round the head and sinks, again and again
			const float Share = FMath::Frac(Age * 0.45f + Index * 0.37f);
			const float Angle = Turn - Age * 0.8f;
			Place = FVector(FMath::Cos(Angle) * Wide * 1.1f, FMath::Sin(Angle) * Wide * 1.1f, Tall * (1.15f - 1.1f * Share * Share));
			Glow = 1.6f * (1.0f - Share);
		}
		else
		{
			// blood runs off it in drops
			const float Share = FMath::Frac(Age * 1.3f + Index * 0.31f);
			Place = FVector(FMath::Cos(Turn) * Wide * 0.9f, FMath::Sin(Turn) * Wide * 0.9f, Tall * 0.4f - Tall * 1.4f * Share * Share);
			Glow = 0.35f * (1.0f - 0.5f * Share);
		}
		Shapes[Index]->SetRelativeLocation(Place);
		VaelEffects::SetLookGlow(Shapes[Index], FMath::Max(Glow, 0.0f) * Fade);
	}
}

UStaticMeshComponent* AVaelArmZone::AddSphere(float Glow, float Rim)
{
	UMaterialInterface* Core = nullptr;
	UMaterialInterface* GlowMaterial = nullptr;
	VaelEffects::LoadLookMaterials(Core, GlowMaterial);
	UStaticMeshComponent* Shape = VaelEffects::AddLookShape(this, GlowMaterial != nullptr ? GlowMaterial : Core, Color, Glow, Rim);
	if (Shape != nullptr)
	{
		Shape->SetVisibility(true);
		Shape->SetHiddenInGame(false);
		Shapes.Add(Shape);
	}
	return Shape;
}

void AVaelArmZone::Build()
{
	switch (Kind)
	{
	case EVaelArmZoneKind::Pulse:
	case EVaelArmZoneKind::Spores:
	{
		// one flat glowing disc (a cloud of spores is a low dome)
		if (UStaticMeshComponent* Disc = AddSphere(Kind == EVaelArmZoneKind::Spores ? 0.08f : 0.4f, 0.5f))
		{
			const float Across = Radius * 2.0f / 100.0f;
			Disc->SetRelativeScale3D(FVector(Across, Across, Kind == EVaelArmZoneKind::Spores ? Across * 0.25f : 0.04f));
		}
		break;
	}
	case EVaelArmZoneKind::Ember:
	{
		if (UStaticMeshComponent* Heart = AddSphere(6.0f, 0.2f))
		{
			Heart->SetRelativeScale3D(FVector(0.32f));
		}
		if (UStaticMeshComponent* Warmth = AddSphere(0.05f, 0.6f))
		{
			const float Across = Radius * 2.0f / 100.0f;
			Warmth->SetRelativeScale3D(FVector(Across, Across, 0.05f));
			Warmth->SetRelativeLocation(FVector(0.0f, 0.0f, -20.0f));
		}
		break;
	}
	case EVaelArmZoneKind::StormEye:
	{
		// the still core is only a faint shimmer; streaks of storm run round the ring
		if (UStaticMeshComponent* Core = AddSphere(0.04f, 0.8f))
		{
			const float Across = Radius * 0.45f * 2.0f / 100.0f;
			Core->SetRelativeScale3D(FVector(Across, Across, 0.02f));
		}
		for (int32 Index = 0; Index < 16; ++Index)
		{
			if (UStaticMeshComponent* Streak = AddSphere(1.2f, 0.3f))
			{
				Streak->SetRelativeScale3D(FVector(0.55f, 0.08f, 0.08f));
			}
		}
		break;
	}
	case EVaelArmZoneKind::IceWall:
	{
		UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UMaterialInterface* Ice = VaelAssets::LoadOptional(UVaelMagicSettings::Get()->HailIceMaterial);
		UMaterialInstanceDynamic* IceLook = Ice != nullptr ? UMaterialInstanceDynamic::Create(Ice, this) : nullptr;
		if (IceLook != nullptr)
		{
			// ice is pale whatever the flower: only a breath of its colour
			IceLook->SetVectorParameterValue(TEXT("Farbe"), FMath::Lerp(FLinearColor(0.75f, 0.9f, 1.0f), Color, 0.2f));
			IceLook->SetScalarParameterValue(TEXT("Leuchten"), 0.12f);
		}
		for (int32 Index = 0; Index < Points.Num() && Cylinder != nullptr; ++Index)
		{
			UStaticMeshComponent* Pillar = NewObject<UStaticMeshComponent>(this);
			Pillar->SetStaticMesh(Cylinder);
			Pillar->SetupAttachment(RootComponent);
			Pillar->SetUsingAbsoluteLocation(true);
			Pillar->SetUsingAbsoluteRotation(true);
			Pillar->SetUsingAbsoluteScale(true);
			if (IceLook != nullptr)
			{
				Pillar->SetMaterial(0, IceLook);
			}
			Pillar->SetCastShadow(true);
			if (bBlocking)
			{
				Pillar->SetCollisionProfileName(TEXT("BlockAllDynamic"));
			}
			else
			{
				Pillar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
			Pillar->SetWorldRotation(FRotator(FMath::FRandRange(-6.0f, 6.0f), FMath::FRandRange(0.0f, 360.0f), FMath::FRandRange(-6.0f, 6.0f)));
			Pillar->SetWorldLocation(Points[Index]);
			Pillar->SetWorldScale3D(FVector(0.05f));
			Pillar->RegisterComponent();
			Shapes.Add(Pillar);
		}
		break;
	}
	case EVaelArmZoneKind::Glaze:
	{
		if (UStaticMeshComponent* Shell = AddSphere(0.2f, 1.0f))
		{
			const AActor* Under = Target.Get();
			const float Size = Under != nullptr ? FMath::Max(Under->GetSimpleCollisionRadius(), 40.0f) * 2.6f / 100.0f : 1.0f;
			const float Tall = Under != nullptr ? FMath::Max(Under->GetSimpleCollisionHalfHeight(), 60.0f) * 2.3f / 100.0f : 2.0f;
			Shell->SetRelativeScale3D(FVector(Size, Size, Tall));
		}
		break;
	}
	case EVaelArmZoneKind::Star:
	case EVaelArmZoneKind::Gall:
	case EVaelArmZoneKind::Wound:
	{
		const int32 Count = Kind == EVaelArmZoneKind::Star ? 5 : Kind == EVaelArmZoneKind::Gall ? 7 : 6;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			if (UStaticMeshComponent* Drop = AddSphere(1.0f, 0.2f))
			{
				const float Size = (Kind == EVaelArmZoneKind::Star ? 0.026f : 0.045f) * (1.0f + 0.5f * ((Index * 7) % 5) / 5.0f);
				Drop->SetRelativeScale3D(Kind == EVaelArmZoneKind::Star ? FVector(Size) : FVector(Size * 0.8f, Size * 0.8f, Size * 1.5f));
			}
		}
		TickOnBody(0.0f);
		break;
	}
	case EVaelArmZoneKind::Grove:
	{
		if (UStaticMeshComponent* Land = AddSphere(0.015f, 0.6f))
		{
			const float Across = Radius * 2.0f / 100.0f;
			Land->SetRelativeScale3D(FVector(Across, Across, 0.03f));
		}
		// motes of clean light rise all over the circle
		for (int32 Index = 0; Index < 18; ++Index)
		{
			if (UStaticMeshComponent* Mote = AddSphere(2.0f, 0.2f))
			{
				Mote->SetRelativeScale3D(FVector(0.03f + 0.03f * ((Index * 13) % 7) / 7.0f));
			}
		}
		break;
	}
	case EVaelArmZoneKind::Glide:
	{
		if (const ACharacter* Her = Cast<ACharacter>(Target.Get()))
		{
			GravityBefore = Her->GetCharacterMovement()->GravityScale;
		}
		break;
	}
	}
}

void AVaelArmZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float Left = Seconds - Age;
	const float Fade = FMath::Clamp(Left / 0.4f, 0.0f, 1.0f) * FMath::Clamp(Age / 0.2f, 0.0f, 1.0f);
	TickEffect(DeltaSeconds);
	if (IsActorBeingDestroyed())
	{
		return;
	}

	switch (Kind)
	{
	case EVaelArmZoneKind::Pulse:
	{
		const float Grow = FMath::Clamp(Age / Seconds, 0.0f, 1.0f);
		if (Shapes.IsValidIndex(0))
		{
			const float Across = Radius * 2.0f / 100.0f * (0.2f + 0.8f * Grow);
			Shapes[0]->SetRelativeScale3D(FVector(Across, Across, 0.04f));
			VaelEffects::SetLookGlow(Shapes[0], 0.4f * (1.0f - Grow));
		}
		break;
	}
	case EVaelArmZoneKind::Spores:
		if (Shapes.IsValidIndex(0))
		{
			VaelEffects::SetLookGlow(Shapes[0], (0.07f + 0.03f * FMath::Sin(Age * 3.0f)) * Fade);
		}
		break;
	case EVaelArmZoneKind::Ember:
		if (Shapes.IsValidIndex(0))
		{
			VaelEffects::SetLookGlow(Shapes[0], (5.0f + 2.0f * FMath::Sin(Age * 9.0f) * FMath::Sin(Age * 3.7f)) * Fade);
		}
		if (Shapes.IsValidIndex(1))
		{
			VaelEffects::SetLookGlow(Shapes[1], 0.05f * Fade);
		}
		break;
	case EVaelArmZoneKind::StormEye:
		for (int32 Index = 1; Index < Shapes.Num(); ++Index)
		{
			// each streak flies round on the ring, tangent to it, at its own height
			const float Angle = Age * 3.0f + UE_TWO_PI * (Index - 1) / 16.0f;
			const float Wobble = Radius * (1.0f + 0.08f * FMath::Sin(Age * 4.0f + Index * 1.7f));
			Shapes[Index]->SetRelativeLocation(FVector(FMath::Cos(Angle) * Wobble, FMath::Sin(Angle) * Wobble, 30.0f + 60.0f * ((Index * 37) % 10) / 10.0f));
			Shapes[Index]->SetRelativeRotation(FRotator(0.0f, FMath::RadiansToDegrees(Angle) + 90.0f, 0.0f));
			VaelEffects::SetLookGlow(Shapes[Index], 1.2f * Fade);
		}
		break;
	case EVaelArmZoneKind::IceWall:
	{
		// the pillars shoot up, stand, and sink away at the end
		const float Rise = FMath::Clamp(Age / 0.18f, 0.0f, 1.0f) * FMath::Clamp(Left / 0.35f, 0.0f, 1.0f);
		for (UStaticMeshComponent* Pillar : Shapes)
		{
			Pillar->SetWorldScale3D(FVector(0.55f, 0.55f, FMath::Max(2.4f * Rise, 0.05f)));
		}
		break;
	}
	case EVaelArmZoneKind::Glaze:
	{
		AActor* Under = Target.Get();
		if (Under == nullptr)
		{
			Shatter();
			return;
		}
		SetActorLocation(Under->GetActorLocation());
		if (Shapes.IsValidIndex(0))
		{
			VaelEffects::SetLookGlow(Shapes[0], (0.15f + 0.08f * FMath::Sin(Age * 4.0f)) * Fade);
		}
		const AVaelCharacter* Player = Cast<AVaelCharacter>(Under);
		const AVaelCharacterBase* Body = Cast<AVaelCharacterBase>(Under);
		if ((Player != nullptr && !bShadow && Age > 0.1f && Player->GetHeartShieldLeft() <= 0.0f) || (Body != nullptr && Body->IsDefeated()) || Left <= 0.0f)
		{
			Shatter();
			return;
		}
		break;
	}
	case EVaelArmZoneKind::Star:
	case EVaelArmZoneKind::Gall:
	case EVaelArmZoneKind::Wound:
	{
		const AVaelCharacterBase* Body = Cast<AVaelCharacterBase>(Target.Get());
		if (Body == nullptr || Body->IsDefeated())
		{
			if (Kind == EVaelArmZoneKind::Gall)
			{
				LeapOn();
			}
			else
			{
				Destroy();
			}
			return;
		}
		SetActorLocation(Body->GetActorLocation());
		TickOnBody(Fade);
		break;
	}
	case EVaelArmZoneKind::Grove:
		for (int32 Index = 0; Index < Shapes.Num(); ++Index)
		{
			if (Index == 0)
			{
				VaelEffects::SetLookGlow(Shapes[0], 0.015f * Fade);
				continue;
			}
			const float Share = FMath::Frac(Age * 0.5f + Index * 0.618f);
			const float Angle = Index * 2.4f;
			const float Out = Radius * FMath::Sqrt((Index - 0.5f) / 18.0f) * 0.95f;
			Shapes[Index]->SetRelativeLocation(FVector(FMath::Cos(Angle) * Out, FMath::Sin(Angle) * Out, 8.0f + 130.0f * Share));
			VaelEffects::SetLookGlow(Shapes[Index], 2.5f * FMath::Sin(Share * UE_PI) * Fade);
		}
		break;
	case EVaelArmZoneKind::Glide:
	{
		ACharacter* Her = Cast<ACharacter>(Target.Get());
		if (Her == nullptr)
		{
			Destroy();
			return;
		}
		UCharacterMovementComponent* Movement = Her->GetCharacterMovement();
		if (Age > 0.35f && Movement->IsMovingOnGround())
		{
			Destroy();
			return;
		}
		// the sail catches the wind once she starts to fall
		Movement->GravityScale = Movement->Velocity.Z < 0.0f ? 0.22f : GravityBefore;
		if (Movement->Velocity.Z < -220.0f)
		{
			Movement->Velocity.Z = -220.0f;
		}
		break;
	}
	}

	if (Left <= 0.0f && !IsActorBeingDestroyed())
	{
		Destroy();
	}
}

void AVaelArmZone::TickEffect(float DeltaSeconds)
{
	APawn* Source = Caster.Get();
	if (Source == nullptr)
	{
		if (Kind != EVaelArmZoneKind::Glide && Kind != EVaelArmZoneKind::Pulse)
		{
			Destroy();
		}
		return;
	}
	// Her improvement of the Firnglut: the ember follows her
	const int32 EmberChoice = Kind == EVaelArmZoneKind::Ember ? UVaelFireLimbComponent::ChoiceOf(Source, FName(TEXT("Firnglut"))) : 0;
	if (EmberChoice == 2)
	{
		const FVector Feet = Source->GetActorLocation() - FVector(0.0f, 0.0f, Source->GetSimpleCollisionHalfHeight());
		SetActorLocation(FMath::VInterpTo(GetActorLocation(), Feet, DeltaSeconds, 3.0f));
	}
	const FVector Centre = GetActorLocation();
	Beat -= DeltaSeconds;
	const bool bBeat = Beat <= 0.0f;
	if (bBeat)
	{
		Beat = 0.5f;
	}

	switch (Kind)
	{
	case EVaelArmZoneKind::Spores:
		if (bBeat)
		{
			for (AVaelCharacterBase* Enemy : FindInCone(Source, Centre, FVector::ForwardVector, Radius, 180.0f))
			{
				UVaelCombatStatics::ApplyStatus(Source, Enemy, EVaelStatus::Marked, 1.2f);
				if (bShadow)
				{
					// Tintenfaeule: the ink rots them
					UVaelCombatStatics::DealDamage(Source, Enemy, Damage * 0.5f, EVaelElement::Earth);
				}
			}
		}
		break;
	case EVaelArmZoneKind::Ember:
		if (bBeat)
		{
			// her friends thaw in the warmth and walk freely
			for (TActorIterator<AVaelCharacter> It(GetWorld()); It; ++It)
			{
				if (FVector::Dist2D(It->GetActorLocation(), Centre) <= Radius)
				{
					UVaelCombatStatics::RemoveStatus(*It, EVaelStatus::Frozen);
					UVaelCombatStatics::RemoveStatus(*It, EVaelStatus::Slowed);
					if (EmberChoice == 1)
					{
						It->GetAbilitySystemComponent()->ApplyModToAttribute(UVaelAttributeSet::GetManaAttribute(), EGameplayModOp::Additive, UVaelFloromantSettings::Get()->EmberSaftPerSecond * 0.5f);
					}
				}
			}
			for (AVaelCharacterBase* Enemy : FindInCone(Source, Centre, FVector::ForwardVector, Radius, 180.0f))
			{
				if (UVaelCombatStatics::RemoveStatus(Enemy, EVaelStatus::Frozen))
				{
					// ice in the glow cracks
					UVaelCombatStatics::DealDamage(Source, Enemy, Damage * 3.0f, EVaelElement::Fire);
					Say(Enemy, NSLOCTEXT("VaelArmSpecial", "Cracked", "Zersprungen"), Color);
				}
				else
				{
					UVaelCombatStatics::ApplyStatus(Source, Enemy, EVaelStatus::Burning, 2.0f, Damage * 0.5f);
				}
			}
		}
		break;
	case EVaelArmZoneKind::StormEye:
	{
		// the wind holds everyone near on the ring: out of the calm core, in from outside
		for (AVaelCharacterBase* Enemy : FindInCone(Source, Centre, FVector::ForwardVector, Radius * 1.7f, 180.0f))
		{
			FVector Out = Enemy->GetActorLocation() - Centre;
			Out.Z = 0.0f;
			const FVector Ring = Centre + (Out.IsNearlyZero() ? FVector::ForwardVector : Out.GetSafeNormal()) * Radius;
			if (FMath::Abs(Out.Size() - Radius) > 40.0f)
			{
				Enemy->ApplyPull(FVector(Ring.X, Ring.Y, Enemy->GetActorLocation().Z), 380.0f, DeltaSeconds);
			}
		}
		Strike -= DeltaSeconds;
		if (Strike <= 0.0f)
		{
			Strike = bShadow ? 0.4f : 0.7f;
			TArray<AVaelCharacterBase*> OnRing;
			for (AVaelCharacterBase* Enemy : FindInCone(Source, Centre, FVector::ForwardVector, Radius * 1.2f, 180.0f))
			{
				if (FVector::Dist2D(Enemy->GetActorLocation(), Centre) > Radius * 0.45f)
				{
					OnRing.Add(Enemy);
				}
			}
			if (!OnRing.IsEmpty())
			{
				AVaelCharacterBase* Struck = OnRing[FMath::RandRange(0, OnRing.Num() - 1)];
				AVaelLightningBolt::Spawn(Source, Struck->GetActorLocation() + FVector(0.0f, 0.0f, 900.0f), Struck->GetActorLocation(), Color, 0.25f, 1.0f, true, bShadow);
				FVaelSpellHit Bolt = MakeHit(Damage, EVaelElement::Air);
				Bolt.bLightning = true;
				UVaelCombatStatics::ApplySpellHit(Source, Struck, Bolt, FVector::UpVector);
			}
		}
		break;
	}
	case EVaelArmZoneKind::Wound:
		if (bBeat && Target.IsValid())
		{
			UVaelCombatStatics::DealDamage(Source, Target.Get(), Damage * 0.5f, EVaelElement::Earth);
		}
		break;
	case EVaelArmZoneKind::Grove:
		if (bBeat)
		{
			static const EVaelStatus Washed[] = { EVaelStatus::Burning, EVaelStatus::Pitched, EVaelStatus::Marked, EVaelStatus::Confused, EVaelStatus::Slowed, EVaelStatus::Feared };
			for (TActorIterator<AVaelCharacter> It(GetWorld()); It; ++It)
			{
				if (FVector::Dist2D(It->GetActorLocation(), Centre) <= Radius)
				{
					for (const EVaelStatus Status : Washed)
					{
						UVaelCombatStatics::RemoveStatus(*It, Status);
					}
				}
			}
			// what enemies have poured over the ground goes, like under water
			AVaelPoisonPuddle::NotifySpellImpact(GetWorld(), Centre, Radius, MakeHit(0.0f, EVaelElement::Water));
			TArray<AVaelGroundArea*> Foul;
			for (TActorIterator<AVaelGroundArea> It(GetWorld()); It; ++It)
			{
				if (It->GetInstigator() != nullptr && FVector::Dist2D(It->GetActorLocation(), Centre) <= Radius && UVaelCombatStatics::CanDamage(Source, It->GetInstigator()))
				{
					Foul.Add(*It);
				}
			}
			for (AVaelGroundArea* Area : Foul)
			{
				Area->Destroy();
			}
			for (AVaelCharacterBase* Enemy : FindInCone(Source, Centre, FVector::ForwardVector, Radius, 180.0f))
			{
				UVaelCombatStatics::DealDamage(Source, Enemy, Damage * 0.5f, EVaelElement::Earth);
			}
		}
		break;
	case EVaelArmZoneKind::IceWall:
		if (bBeat && bBlocking)
		{
			// who presses against the ice stiffens
			for (AVaelCharacterBase* Enemy : FindEnemies(Source))
			{
				for (const FVector& Pillar : Points)
				{
					if (FVector::Dist2D(Enemy->GetActorLocation(), Pillar) < 130.0f)
					{
						UVaelCombatStatics::ApplyStatus(Source, Enemy, EVaelStatus::Slowed, 1.5f);
						break;
					}
				}
			}
		}
		break;
	default:
		break;
	}
}

void AVaelArmZone::Shatter()
{
	if (bShattered)
	{
		return;
	}
	bShattered = true;
	APawn* Source = Caster.Get();
	const FVector Centre = GetActorLocation();
	if (Source != nullptr)
	{
		// the porcelain bursts into shards that cut everyone around (on an enemy: it and those around)
		for (AVaelCharacterBase* Enemy : FindInCone(Source, Centre, FVector::ForwardVector, Radius, 180.0f))
		{
			FVaelSpellHit Shards = MakeHit(Damage, EVaelElement::Earth);
			Shards.Knockback = 300.0f;
			UVaelCombatStatics::ApplySpellHit(Source, Enemy, Shards, (Enemy->GetActorLocation() - Centre).GetSafeNormal2D());
			Enemy->ApplyStun(0.6f);
		}
		Make(EVaelArmZoneKind::Pulse, Source, Centre, Color, Radius, 0.3f, 0.0f, bShadow);
		Say(this, NSLOCTEXT("VaelArmSpecial", "Shattered", "Zersplittert"), Color);
	}
	Destroy();
}

void AVaelArmZone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Kind == EVaelArmZoneKind::Glide)
	{
		if (ACharacter* Her = Cast<ACharacter>(Target.Get()))
		{
			Her->GetCharacterMovement()->GravityScale = GravityBefore;
		}
	}
	Super::EndPlay(EndPlayReason);
}
