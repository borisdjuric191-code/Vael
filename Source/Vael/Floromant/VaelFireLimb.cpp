// Copyright Epic Games, Inc. All Rights Reserved.

#include "Floromant/VaelFireLimb.h"
#include "Floromant/VaelAdernbaum.h"
#include "AbilitySystemComponent.h"
#include "Combat/VaelAttributeSet.h"
#include "Combat/VaelCombatStatics.h"
#include "Combat/VaelHitFeedbackSubsystem.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Floromant/VaelFloromantComponent.h"
#include "Floromant/VaelFloromantSettings.h"
#include "Floromant/VaelPlantArmComponent.h"
#include "Floromant/VaelPlantArmData.h"
#include "Floromant/VaelRoseHeart.h"
#include "Floromant/VaelSymbiosis.h"
#include "Magic/VaelCloudCards.h"
#include "Magic/VaelDebrisBurst.h"
#include "Magic/VaelFormulaAbility.h"
#include "Magic/VaelGroundArea.h"
#include "Magic/VaelLightningBolt.h"
#include "Magic/VaelMagicSettings.h"
#include "Magic/VaelSpellEffects.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Nature/VaelGarden.h"
#include "Player/VaelCharacter.h"
#include "UI/VaelCombatTextSubsystem.h"
#include "Vael.h"
#include "VaelAssets.h"
#include "World/VaelGround.h"
#include "World/VaelSafeZone.h"

namespace
{
	/** A patch of the armour: its bone, the next one (the middle of the two is where it breaks), and when it goes (1 first).
	 *  Keep in step with FLECKEN in Tools/Glutrinde/glutrinde_bauen.py */
	struct FBarkPatch
	{
		const TCHAR* Bone;
		const TCHAR* Next;
		float Hold;
	};

	const FBarkPatch BarkPatches[] =
	{
		{ TEXT("upperarm_l"), TEXT("lowerarm_l"), 0.97f }, { TEXT("thigh_r"), TEXT("calf_r"), 0.93f }, { TEXT("spine_02"), TEXT("spine_03"), 0.89f },
		{ TEXT("lowerarm_r"), TEXT("hand_r"), 0.85f }, { TEXT("calf_l"), TEXT("foot_l"), 0.81f }, { TEXT("clavicle_r"), TEXT("upperarm_r"), 0.77f },
		{ TEXT("hand_l"), TEXT("hand_l"), 0.73f }, { TEXT("spine_04"), TEXT("spine_05"), 0.69f }, { TEXT("foot_r"), TEXT("ball_r"), 0.65f },
		{ TEXT("thigh_l"), TEXT("calf_l"), 0.61f }, { TEXT("lowerarm_l"), TEXT("hand_l"), 0.57f }, { TEXT("spine_01"), TEXT("spine_02"), 0.53f },
		{ TEXT("calf_r"), TEXT("foot_r"), 0.49f }, { TEXT("upperarm_r"), TEXT("lowerarm_r"), 0.45f }, { TEXT("clavicle_l"), TEXT("upperarm_l"), 0.41f },
		{ TEXT("hand_r"), TEXT("hand_r"), 0.37f }, { TEXT("spine_03"), TEXT("spine_04"), 0.33f }, { TEXT("pelvis"), TEXT("spine_01"), 0.29f },
		{ TEXT("foot_l"), TEXT("ball_l"), 0.25f }, { TEXT("spine_05"), TEXT("neck_01"), 0.21f }, { TEXT("neck_01"), TEXT("head"), 0.17f },
		{ TEXT("head"), TEXT("head"), 0.08f },
	};
	constexpr int32 NumBarkPatches = UE_ARRAY_COUNT(BarkPatches);

	/** The value of Halt with this many patches gone */
	float BarkHoldFor(int32 Broken)
	{
		if (Broken <= 0)
		{
			return 1.0f;
		}
		return Broken >= NumBarkPatches ? 0.0f : 0.5f * (BarkPatches[Broken - 1].Hold + BarkPatches[Broken].Hold);
	}

	constexpr int32 FlameCards = 64;
	constexpr int32 HeadStrands = 4;
	constexpr int32 HeadStrandPieces = 8;
	constexpr int32 HeartRootCount = 8;

	/** Where the knot of the wood sits: share of the way from the chest to the throat, cm before the spine; and how far the veins
	 *  lie before the line from there to the shoulder */
	constexpr float HeartHeight = 0.74f;
	constexpr float HeartDepth = 18.5f;
	constexpr float ChestDepth = 10.0f;

	/** The skull of the plant dragons is made for a head of about 70 cm; on her arm it is this much of it */
	constexpr float ArmSkullScale = 0.43f;

	/** Where the fire leaves the skull, the hinge of the jaw and the eyes, in the frame of the skull (full size) */
	const FVector MouthInSkull(42.0f, 0.0f, -8.0f);
	const FVector SkullJawHinge(-6.0f, 0.0f, -6.0f);
	const FVector EyeInSkull(38.0f, 13.0f, 13.0f);

	const FLinearColor LimbEmber(1.0f, 0.3f, 0.05f);
	const FLinearColor LimbGold(1.0f, 0.68f, 0.2f);
	const FLinearColor LimbBlackFire(0.4f, 0.2f, 0.75f);
}

UVaelFireLimbComponent::UVaelFireLimbComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

AVaelCharacter* UVaelFireLimbComponent::GetCharacter() const
{
	return Cast<AVaelCharacter>(GetOwner());
}

void UVaelFireLimbComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bBreathing = false;
	Strength = 0.0f;
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------- The tree

int32 UVaelFireLimbComponent::GetBloomedPlants() const
{
	const UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(this);
	int32 Count = 0;
	for (const FName& Plant : UVaelFloromantSettings::Get()->FireLimbPlants)
	{
		Count += bForced || (Garden != nullptr && Garden->HasBloomed(Plant)) ? 1 : 0;
	}
	return Count;
}

bool UVaelFireLimbComponent::HasKnot(const TCHAR* Id) const
{
	if (bForced)
	{
		return true;
	}
	const AVaelCharacter* Character = GetCharacter();
	return Character != nullptr && Character->IsFloromant() && Character->GetFloromant()->GetAdernbaum()->IsTaken(FName(Id));
}

bool UVaelFireLimbComponent::IsArtOpen(EVaelFireArt Art) const
{
	return HasKnot(Art == EVaelFireArt::Flames ? TEXT("F_A3") : TEXT("F_S3"));
}

bool UVaelFireLimbComponent::IsOpen() const
{
	return IsArtOpen(EVaelFireArt::Flames) || IsArtOpen(EVaelFireArt::Bark);
}

namespace
{
	const TCHAR* ArtKnot(EVaelFireArt Art)
	{
		return Art == EVaelFireArt::Flames ? TEXT("F_A3") : TEXT("F_S3");
	}
}

EVaelArtKey UVaelFireLimbComponent::GetArtKey(EVaelFireArt Art) const
{
	const AVaelCharacter* Character = GetCharacter();
	return Character != nullptr && Character->IsFloromant() ? Character->GetFloromant()->GetAdernbaum()->GetKeyOf(ArtKnot(Art)) : EVaelArtKey::None;
}

void UVaelFireLimbComponent::SetArtKey(EVaelFireArt Art, EVaelArtKey Key)
{
	const AVaelCharacter* Character = GetCharacter();
	if (Character == nullptr || !Character->IsFloromant())
	{
		return;
	}
	UVaelAdernbaumComponent* Tree = Character->GetFloromant()->GetAdernbaum();
	if (Key == EVaelArtKey::None)
	{
		Tree->SetSlot(Tree->GetKeyOf(ArtKnot(Art)), NAME_None);
	}
	else
	{
		Tree->SetSlot(Key, ArtKnot(Art));
	}
	StopFlames();
}

TOptional<EVaelFireArt> UVaelFireLimbComponent::GetArtOn(EVaelArtKey Key) const
{
	for (const EVaelFireArt Art : { EVaelFireArt::Flames, EVaelFireArt::Bark })
	{
		if (Key != EVaelArtKey::None && GetArtKey(Art) == Key && IsArtOpen(Art))
		{
			return Art;
		}
	}
	return TOptional<EVaelFireArt>();
}

bool UVaelFireLimbComponent::PressKey(EVaelArtKey Key)
{
	const TOptional<EVaelFireArt> Art = GetArtOn(Key);
	if (!Art.IsSet())
	{
		return false;
	}
	if (Art.GetValue() == EVaelFireArt::Flames)
	{
		StartFlames();
	}
	else
	{
		GrowBark();
	}
	return true;
}

bool UVaelFireLimbComponent::ReleaseKey(EVaelArtKey Key)
{
	const TOptional<EVaelFireArt> Art = GetArtOn(Key);
	if (Art.IsSet() && Art.GetValue() == EVaelFireArt::Flames)
	{
		StopFlames();
	}
	return Art.IsSet();
}

bool UVaelFireLimbComponent::CanUse(float Cost) const
{
	const AVaelCharacter* Character = GetCharacter();
	if (Character == nullptr || !Character->IsFloromant() || Character->IsDowned() || AVaelSafeZone::IsSafe(GetWorld(), Character->GetActorLocation()))
	{
		return false;
	}
	if (Character->GetMana() < Cost)
	{
		UVaelCombatTextSubsystem::PostPickup(Character, NSLOCTEXT("VaelFloromant", "NoSaft", "Zu wenig Saft"), FLinearColor(FColor(158, 143, 125)));
		return false;
	}
	return true;
}

void UVaelFireLimbComponent::AddSaft(float Amount) const
{
	if (const AVaelCharacter* Character = GetCharacter())
	{
		Character->GetAbilitySystemComponent()->ApplyModToAttribute(UVaelAttributeSet::GetManaAttribute(), EGameplayModOp::Additive, Amount);
	}
}

void UVaelFireLimbComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UpdateHeads(DeltaTime);
	UpdateFire(DeltaTime);
	UpdateBark(DeltaTime);
	UpdatePlants(DeltaTime);
}

void UVaelFireLimbComponent::Clear()
{
	StopFlames();
	EndBark(false);
}

// ---------------------------------------------------------------- The plants of the limb

bool UVaelFireLimbComponent::IsPlantOpen(FName Plant) const
{
	const UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(this);
	return bForced || (Garden != nullptr && Garden->HasBloomed(Plant));
}

int32 UVaelFireLimbComponent::GetChoice(FName Plant) const
{
	const uint8* Choice = Choices.Find(Plant);
	return Choice != nullptr ? *Choice : 0;
}

void UVaelFireLimbComponent::SetChoice(FName Plant, int32 Choice)
{
	// The choice belongs to the plant's knot in the Adernbaum
	const AVaelCharacter* Character = GetCharacter();
	if (!bForced && (Character == nullptr || !Character->IsFloromant() || !Character->GetFloromant()->GetAdernbaum()->IsPlantTaken(Plant)))
	{
		return;
	}
	if (GetChoice(Plant) == Choice)
	{
		Choices.Remove(Plant);
	}
	else
	{
		Choices.Add(Plant, static_cast<uint8>(Choice));
	}
}

FText UVaelFireLimbComponent::GetChoiceText(FName Plant, int32 Option)
{
	static const TMap<FName, TPair<FText, FText>> Texts =
	{
		{ TEXT("Glutdistel"), { NSLOCTEXT("VaelFireLimb", "Thistle1", "feuert immer schneller"), NSLOCTEXT("VaelFireLimb", "Thistle2", "Samen haften und platzen gemeinsam") } },
		{ TEXT("Glimmklee"), { NSLOCTEXT("VaelFireLimb", "Clover1", "größere Schutzkuppel"), NSLOCTEXT("VaelFireLimb", "Clover2", "geschlucktes Feuer wird zum Strahl") } },
		{ TEXT("Harzkolben"), { NSLOCTEXT("VaelFireLimb", "Resin1", "Gegner kleben aneinander"), NSLOCTEXT("VaelFireLimb", "Resin2", "Feuer läuft am Pech entlang") } },
		{ TEXT("Funkenmohn"), { NSLOCTEXT("VaelFireLimb", "Poppy1", "Kapsel platzt zweimal"), NSLOCTEXT("VaelFireLimb", "Poppy2", "eine einzige riesige Kapsel") } },
		{ TEXT("Firnglut"), { NSLOCTEXT("VaelFireLimb", "Ember1", "Mitspieler bekommen Saft"), NSLOCTEXT("VaelFireLimb", "Ember2", "die Glut folgt ihr") } },
		// Block 2 of the Aschenmark (2026-12-17): the first plants of water, earth and air
		{ TEXT("Taublatt"), { NSLOCTEXT("VaelFireLimb", "Dew1", "Strahl geht durch alle"), NSLOCTEXT("VaelFireLimb", "Dew2", "gegossene Türme feuern schneller") } },
		{ TEXT("Schlotwinde"), { NSLOCTEXT("VaelFireLimb", "Bind1", "fängt drei Gegner"), NSLOCTEXT("VaelFireLimb", "Bind2", "Dornen reißen offene Wunden") } },
		{ TEXT("Windhalm"), { NSLOCTEXT("VaelFireLimb", "Grass1", "drei Pfeile auf einmal"), NSLOCTEXT("VaelFireLimb", "Grass2", "stärker, je weiter der Schuss") } },
	};
	const TPair<FText, FText>* Pair = Texts.Find(Plant);
	return Pair == nullptr ? FText::GetEmpty() : Option == 0 ? Pair->Key : Pair->Value;
}

int32 UVaelFireLimbComponent::ChoiceOf(const AActor* Gardener, FName Plant)
{
	const AVaelCharacter* Character = Cast<AVaelCharacter>(Gardener);
	const UVaelFireLimbComponent* Limb = Character != nullptr && Character->IsFloromant() ? Character->GetFloromant()->FindFireLimb() : nullptr;
	return Limb != nullptr && (Limb->bForced || Character->GetFloromant()->GetAdernbaum()->IsPlantTaken(Plant)) ? Limb->GetChoice(Plant) : 0;
}

int32 UVaelFireLimbComponent::ChoiceOf(const AActor* Gardener, const UVaelPlantArmData* Plant)
{
	if (Plant == nullptr)
	{
		return 0;
	}
	FString Name = Plant->GetName();
	Name.RemoveFromStart(TEXT("DA_Pflanzenarm_"));
	return ChoiceOf(Gardener, FName(*Name));
}

float UVaelFireLimbComponent::GetThistleInterval() const
{
	return GetChoice(TEXT("Glutdistel")) == 1 ? FMath::Lerp(1.0f, UVaelFloromantSettings::Get()->ThistleFastestInterval, ThistleHeat) : 1.0f;
}

void UVaelFireLimbComponent::StickSeed(AActor* Gardener, AActor* Target, float Damage)
{
	const AVaelCharacter* Character = Cast<AVaelCharacter>(Gardener);
	UVaelFireLimbComponent* Limb = Character != nullptr && Character->IsFloromant() ? Character->GetFloromant()->GetFireLimb() : nullptr;
	if (Limb == nullptr || Target == nullptr)
	{
		return;
	}
	FStuckSeeds* Seeds = Limb->StuckSeeds.FindByPredicate([Target](const FStuckSeeds& Each) { return Each.Target.Get() == Target; });
	if (Seeds == nullptr)
	{
		Seeds = &Limb->StuckSeeds.AddDefaulted_GetRef();
		Seeds->Target = Target;
	}
	Seeds->Damage += Damage;
	Seeds->Left = UVaelFloromantSettings::Get()->StuckSeedSeconds;

	// The glowing head stays on the body
	UMaterialInterface* Core = nullptr;
	UMaterialInterface* GlowMaterial = nullptr;
	VaelEffects::LoadLookMaterials(Core, GlowMaterial);
	if (GlowMaterial != nullptr)
	{
		UStaticMeshComponent* Head = VaelEffects::AddLookShape(Target, GlowMaterial, LimbEmber, 5.0f);
		const FVector Out = FMath::VRand();
		Head->SetUsingAbsoluteScale(true);
		Head->SetWorldLocation(Target->GetActorLocation() + FVector(Out.X, Out.Y, Out.Z * 0.8f) * Target->GetSimpleCollisionRadius() * 0.75f);
		Head->SetWorldScale3D(FVector(FMath::FRandRange(0.07f, 0.11f)));
		Head->SetVisibility(true);
		Seeds->Heads.Add(Head);
	}
}

void UVaelFireLimbComponent::BurstSeeds(const FStuckSeeds& Seeds)
{
	for (const TWeakObjectPtr<UStaticMeshComponent>& Head : Seeds.Heads)
	{
		if (Head.IsValid())
		{
			Head->DestroyComponent();
		}
	}
	const AActor* Target = Seeds.Target.Get();
	if (Target == nullptr)
	{
		return;
	}
	// The more seeds, the wider and the harder all of them go off together
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const int32 Count = FMath::Max(Seeds.Heads.Num(), 1);
	const float Radius = FMath::Min(110.0f + 18.0f * Count, 260.0f);
	FVaelSpellHit Hit;
	Hit.Damage = Seeds.Damage * (1.0f + Settings->StuckSeedBonus * (Count - 1));
	Hit.Element = EVaelElement::Fire;
	Hit.Knockback = 140.0f;
	Hit.Status = EVaelStatus::Burning;
	Hit.StatusDuration = 2.0f;
	UVaelCombatStatics::ApplySpellHitInRadius(GetCharacter(), Target->GetActorLocation(), Radius, Hit);

	FVaelDebris Sparks;
	Sparks.Count = 12 + 5 * Count;
	Sparks.Spread = 30.0f;
	Sparks.Speed = Radius * 2.8f;
	Sparks.Lift = 240.0f;
	Sparks.Lifetime = 0.7f;
	Sparks.MinSize = 0.5f;
	Sparks.MaxSize = 1.6f;
	Sparks.Color = LimbEmber;
	Sparks.Glow = 10.0f;
	AVaelDebrisBurst::Spawn(this, Target->GetActorLocation(), Sparks);
}

void UVaelFireLimbComponent::SwallowInDome(float Damage, const FVector& Centre)
{
	if (GetChoice(TEXT("Glimmklee")) == 2)
	{
		DomeFire += Damage;
		DomeCentre = Centre;
	}
}

void UVaelFireLimbComponent::NotifyPitchLit(AActor* Target)
{
	if (Target == nullptr || Target->GetWorld() == nullptr)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = Target->GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const AVaelCharacter* Character = It->Get() != nullptr ? It->Get()->GetPawn<AVaelCharacter>() : nullptr;
		if (Character == nullptr || ChoiceOf(Character, FName(TEXT("Harzkolben"))) != 2)
		{
			continue;
		}
		// To the nearest ones that stand in pitch; from there it runs on by itself
		UVaelFireLimbComponent* Limb = Character->GetFloromant()->FindFireLimb();
		const float Range = UVaelFloromantSettings::Get()->PitchFireRange;
		for (TActorIterator<AVaelCharacterBase> Enemy(Target->GetWorld()); Enemy; ++Enemy)
		{
			const bool bOnItsWay = Limb->PitchFires.ContainsByPredicate([&Enemy](const FPitchFire& Each) { return Each.Target.Get() == *Enemy; });
			if (*Enemy != Target && !bOnItsWay && FVector::Dist2D(Enemy->GetActorLocation(), Target->GetActorLocation()) < Range
				&& UVaelCombatStatics::HasStatus(*Enemy, EVaelStatus::Pitched) && UVaelCombatStatics::CanDamage(Character, *Enemy))
			{
				FPitchFire& Fire = Limb->PitchFires.AddDefaulted_GetRef();
				Fire.From = Target->GetActorLocation() - FVector(0.0f, 0.0f, Target->GetSimpleCollisionHalfHeight());
				Fire.Target = *Enemy;
				Fire.Left = 0.25f;
			}
		}
		return;
	}
}

void UVaelFireLimbComponent::UpdatePlants(float DeltaTime)
{
	AVaelCharacter* Character = GetCharacter();
	if (Character == nullptr || (Choices.IsEmpty() && StuckSeeds.IsEmpty() && PitchFires.IsEmpty()))
	{
		return;
	}
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();

	// Glutdistel: held, it fires faster and faster; let go, it cools again
	bool bThistleFires = false;
	for (const bool bLeft : { true, false })
	{
		const UVaelPlantArmComponent* Hand = Character->GetFloromant()->FindHand(bLeft);
		bThistleFires = bThistleFires || (Hand != nullptr && Hand->IsFiring() && Hand->GetPlant() != nullptr && Hand->GetPlant()->GetName().EndsWith(TEXT("_Glutdistel")));
	}
	ThistleHeat = FMath::FInterpConstantTo(ThistleHeat, bThistleFires ? 1.0f : 0.0f, DeltaTime, bThistleFires ? 1.0f / Settings->ThistleHeatSeconds : 1.2f);

	for (int32 Index = StuckSeeds.Num() - 1; Index >= 0; --Index)
	{
		StuckSeeds[Index].Left -= DeltaTime;
		const AVaelCharacterBase* Body = Cast<AVaelCharacterBase>(StuckSeeds[Index].Target.Get());
		if (StuckSeeds[Index].Left <= 0.0f || StuckSeeds[Index].Heads.Num() >= Settings->MaxStuckSeeds || Body == nullptr || Body->IsDefeated())
		{
			const FStuckSeeds Seeds = MoveTemp(StuckSeeds[Index]);
			StuckSeeds.RemoveAt(Index);
			BurstSeeds(Seeds);
		}
	}

	// Glimmklee: enough swallowed fire leaves the dome as a beam
	if (DomeFire >= Settings->DomeBeamFire)
	{
		if (const AActor* Target = VaelSymbiosis::FindTarget(Character, DomeCentre, 1200.0f))
		{
			const FVector From = DomeCentre + FVector(0.0f, 0.0f, 60.0f);
			const FVector Way = (Target->GetActorLocation() - From).GetSafeNormal2D();
			const float Length = FVector::Dist2D(Target->GetActorLocation(), From) + 250.0f;
			FVaelSpellHit Beam;
			Beam.Damage = DomeFire * Settings->DomeBeamShare;
			Beam.Element = EVaelElement::Fire;
			Beam.Status = EVaelStatus::Burning;
			Beam.StatusDuration = 3.0f;
			DomeFire = 0.0f;
			for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
			{
				const FVector To = (It->GetActorLocation() - From) * FVector(1.0f, 1.0f, 0.0f);
				const float Along = FVector::DotProduct(To, Way);
				if (Along > 0.0f && Along < Length && (To - Way * Along).Size() < 60.0f + It->GetSimpleCollisionRadius() && UVaelCombatStatics::CanDamage(Character, *It))
				{
					UVaelCombatStatics::ApplySpellHit(Character, *It, Beam, Way);
				}
			}
			AVaelLightningBolt::Spawn(Character, From, From + Way * Length, LimbGold, 0.4f, 3.0f, false);
		}
	}

	// Harzkolben: those in the pitch are drawn to one another and hang together
	if (GetChoice(TEXT("Harzkolben")) == 1)
	{
		TArray<AVaelCharacterBase*> Stuck;
		for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
		{
			if (UVaelCombatStatics::HasStatus(*It, EVaelStatus::Pitched) && UVaelCombatStatics::CanDamage(Character, *It))
			{
				Stuck.Add(*It);
			}
		}
		for (AVaelCharacterBase* One : Stuck)
		{
			FVector Sum = FVector::ZeroVector;
			int32 Near = 0;
			for (const AVaelCharacterBase* Other : Stuck)
			{
				if (Other != One && FVector::Dist2D(Other->GetActorLocation(), One->GetActorLocation()) < Settings->PitchFireRange)
				{
					Sum += Other->GetActorLocation();
					++Near;
				}
			}
			const FVector Middle = Near > 0 ? Sum / Near : One->GetActorLocation();
			if (Near > 0 && FVector::Dist2D(Middle, One->GetActorLocation()) > One->GetSimpleCollisionRadius() * 2.2f)
			{
				One->ApplyPull(FVector(Middle.X, Middle.Y, One->GetActorLocation().Z), Settings->PitchPullSpeed, DeltaTime);
			}
		}
	}

	// ... or the fire runs on from one to the next
	for (int32 Index = PitchFires.Num() - 1; Index >= 0; --Index)
	{
		PitchFires[Index].Left -= DeltaTime;
		if (PitchFires[Index].Left > 0.0f)
		{
			continue;
		}
		const FPitchFire Fire = PitchFires[Index];
		PitchFires.RemoveAt(Index);
		AActor* Target = Fire.Target.Get();
		if (Target == nullptr)
		{
			continue;
		}
		const FVector Foot = Target->GetActorLocation() - FVector(0.0f, 0.0f, Target->GetSimpleCollisionHalfHeight());
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(FVector::Dist2D(Fire.From, Foot) / 90.0f), 1, 5);
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			AVaelGroundArea::SpawnArea(GetWorld(), FMath::Lerp(Fire.From, Foot, (Step + 0.5f) / Steps) + FVector(0.0f, 0.0f, 3.0f), EVaelElement::Fire, 45.0f, 2.0f, 4.0f, Character);
		}
		FVaelSpellHit Hit;
		Hit.Damage = Settings->PitchFireDamage;
		Hit.Element = EVaelElement::Fire;
		Hit.Status = EVaelStatus::Burning;
		Hit.StatusDuration = 3.0f;
		UVaelCombatStatics::ApplySpellHit(Character, Target, Hit, FVector::ZeroVector);
	}
}

// ---------------------------------------------------------------- Flammenwerfer

bool UVaelFireLimbComponent::StartFlames()
{
	if (bBreathing || !CanUse(UVaelFloromantSettings::Get()->FlameSaftPerSecond * 0.5f))
	{
		return false;
	}
	BuildHeads();
	if (Skulls[0] == nullptr)
	{
		return false;
	}
	bBreathing = true;
	BreathTime = 0.0f;
	BurnTimer = 0.0f;
	TrailTimer = 0.0f;

	// The colour of her way, once she is a master
	const EVaelPath Path = HasKnot(TEXT("F_A11")) ? GetCharacter()->GetPath() : EVaelPath::None;
	for (int32 Arm = 0; Arm < 2; ++Arm)
	{
		const bool bBlack = Path == EVaelPath::Shadow || (Path == EVaelPath::Twilight && Arm == 1);
		const bool bGold = Path == EVaelPath::Light || (Path == EVaelPath::Twilight && Arm == 0);
		UMaterialInterface* Cards = bBlack ? VaelAssets::LoadOptional(UVaelFloromantSettings::Get()->BlackFireCardMaterial) : nullptr;
		Cards = Cards != nullptr ? Cards : VaelAssets::LoadOptional(UVaelFloromantSettings::Get()->DragonFireCardMaterial);
		if (FireCards[Arm] != nullptr && (FireLooks[Arm] == nullptr || FireLooks[Arm]->Parent != Cards))
		{
			FireLooks[Arm] = UMaterialInstanceDynamic::Create(Cards, this);
			FireCards[Arm]->SetLook(FireLooks[Arm]);
		}
		if (FireLooks[Arm] != nullptr && !bBlack)
		{
			FireLooks[Arm]->SetVectorParameterValue(TEXT("Farbe"), bGold ? FLinearColor(1.0f, 0.92f, 0.5f) : FLinearColor(1.0f, 0.62f, 0.3f));
		}
	}
	for (int32 Arm = 0; Arm < 2; ++Arm)
	{
		const bool bBlack = Path == EVaelPath::Shadow || (Path == EVaelPath::Twilight && Arm == 1);
		const bool bGold = Path == EVaelPath::Light || (Path == EVaelPath::Twilight && Arm == 0);
		UMaterialInterface* Look = VaelAssets::LoadOptional(bBlack ? UVaelFloromantSettings::Get()->BlackJetMaterial : UVaelFloromantSettings::Get()->FlameJetMaterial);
		if (Jets[Arm] != nullptr && Look != nullptr)
		{
			if (JetLooks[Arm] == nullptr || JetLooks[Arm]->Parent != Look)
			{
				JetLooks[Arm] = UMaterialInstanceDynamic::Create(Look, this);
				Jets[Arm]->SetMaterial(0, JetLooks[Arm]);
			}
			if (!bBlack)
			{
				JetLooks[Arm]->SetVectorParameterValue(TEXT("Farbe"), bGold ? FLinearColor(1.0f, 1.0f, 0.65f) : FLinearColor::White);
			}
		}
	}
	const FLinearColor Glow = Path == EVaelPath::Shadow ? LimbBlackFire : Path == EVaelPath::Light ? LimbGold : LimbEmber;
	HeadMaterial->SetVectorParameterValue(TEXT("Leuchtfarbe"), Glow);
	FireLight->SetLightColor(Glow);
	return true;
}

void UVaelFireLimbComponent::StopFlames()
{
	bBreathing = false;
}

bool UVaelFireLimbComponent::IsArmLit(int32 Arm) const
{
	if (!bBreathing || JawOpen < 0.5f)
	{
		return false;
	}
	const AVaelCharacter* Character = GetCharacter();
	if (Character != nullptr && Character->GetPath() == EVaelPath::Twilight && HasKnot(TEXT("F_A11")))
	{
		return FMath::FloorToInt(BreathTime / UVaelFloromantSettings::Get()->FlameTurnSeconds) % 2 == Arm;
	}
	return true;
}

void UVaelFireLimbComponent::BuildHeads()
{
	AVaelCharacter* Character = GetCharacter();
	if (Skulls[0] != nullptr || Character == nullptr)
	{
		return;
	}
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	UMaterialInterface* Wood = VaelAssets::LoadOptional(Settings->DragonWoodMaterial);
	UStaticMesh* SkullMesh = VaelAssets::LoadOptional(Settings->DragonSkullMesh);
	UStaticMesh* JawMesh = VaelAssets::LoadOptional(Settings->DragonJawMesh);
	if (Wood == nullptr || SkullMesh == nullptr || JawMesh == nullptr)
	{
		return;
	}
	HeadMaterial = UMaterialInstanceDynamic::Create(Wood, this);
	// Scorched wood: only a little, dry moss
	HeadMaterial->SetScalarParameterValue(TEXT("Moos"), 0.5f);
	HeadMaterial->SetVectorParameterValue(TEXT("Moosfarbe"), FLinearColor(0.15f, 0.15f, 0.055f));
	HeadMaterial->SetVectorParameterValue(TEXT("Rindenton"), FLinearColor(0.55f, 0.45f, 0.37f));

	USkeletalMeshComponent* Body = Character->GetMesh();
	auto MakePart = [this, Body](UStaticMesh* Mesh, UMaterialInterface* Material)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(GetOwner());
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetStaticMesh(Mesh);
		Part->SetMaterial(0, Material);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetupAttachment(Body);
		Part->SetUsingAbsoluteLocation(true);
		Part->SetUsingAbsoluteRotation(true);
		Part->SetUsingAbsoluteScale(true);
		Part->SetVisibility(false);
		Part->RegisterComponent();
		return Part;
	};

	auto MakeStrand = [this, Body, Settings](int32 Kind)
	{
		USplineMeshComponent* Strand = NewObject<USplineMeshComponent>(GetOwner());
		Strand->SetMobility(EComponentMobility::Movable);
		Strand->SetForwardAxis(ESplineMeshAxis::Z, false);
		Strand->SetStaticMesh(VaelAssets::LoadOptional(Settings->DragonStrandMeshes[Kind % Settings->DragonStrandMeshes.Num()]));
		Strand->SetMaterial(0, HeadMaterial);
		Strand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Strand->SetCanEverAffectNavigation(false);
		Strand->SetupAttachment(Body);
		Strand->SetVisibility(false);
		Strand->RegisterComponent();
		return Strand;
	};

	UMaterialInterface* Core = nullptr;
	UMaterialInterface* GlowMaterial = nullptr;
	VaelEffects::LoadLookMaterials(Core, GlowMaterial);
	UMaterialInterface* FireMaterial = VaelAssets::LoadOptional(UVaelFloromantSettings::Get()->DragonFireCardMaterial);
	for (int32 Arm = 0; Arm < 2; ++Arm)
	{
		Skulls[Arm] = MakePart(SkullMesh, HeadMaterial);
		Jaws[Arm] = MakePart(JawMesh, HeadMaterial);
		for (int32 Side = 0; Side < 2 && GlowMaterial != nullptr; ++Side)
		{
			UStaticMeshComponent* Eye = VaelEffects::AddLookShape(GetOwner(), GlowMaterial, LimbEmber, 0.0f);
			Eye->SetUsingAbsoluteLocation(true);
			Eye->SetUsingAbsoluteRotation(true);
			Eye->SetUsingAbsoluteScale(true);
			Eye->SetVisibility(false);
			Eyes[Arm * 2 + Side] = Eye;
		}
		if (FireMaterial != nullptr)
		{
			FireLooks[Arm] = UMaterialInstanceDynamic::Create(FireMaterial, this);
			UVaelCloudCardsComponent* Cards = NewObject<UVaelCloudCardsComponent>(GetOwner());
			Cards->SetupAttachment(GetOwner()->GetRootComponent());
			Cards->SetUsingAbsoluteLocation(true);
			Cards->SetUsingAbsoluteRotation(true);
			Cards->SetUsingAbsoluteScale(true);
			Cards->RegisterComponent();
			Cards->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
			Cards->SetWorldScale3D(FVector::OneVector);
			Cards->Init(FireLooks[Arm]);
			for (int32 Index = 0; Index < FlameCards; ++Index)
			{
				Cards->AddCard(FVector::ZeroVector, 1.0f, 0.0f);
			}
			FireCards[Arm] = Cards;
			Flames[Arm].SetNum(FlameCards);
		}
		for (int32 Index = 0; Index < HeadStrands * HeadStrandPieces && !Settings->DragonStrandMeshes.IsEmpty(); ++Index)
		{
			Strands.Add(MakeStrand(Index / HeadStrandPieces));
		}
		for (int32 Index = 0; Index < 3 && !Settings->DragonStrandMeshes.IsEmpty(); ++Index)
		{
			Nozzles.Add(MakeStrand(Index));
		}
		if (UStaticMesh* JetMesh = VaelAssets::LoadOptional(Settings->FlameJetMesh))
		{
			Jets[Arm] = MakePart(JetMesh, VaelAssets::LoadOptional(Settings->FlameJetMaterial));
			Jets[Arm]->SetCastShadow(false);
		}
	}
	for (int32 Index = 0; Index < HeartRootCount && !Settings->DragonStrandMeshes.IsEmpty(); ++Index)
	{
		HeartRoots.Add(MakeStrand(Index));
	}
	if (GlowMaterial != nullptr)
	{
		HeartGlow = VaelEffects::AddLookShape(GetOwner(), GlowMaterial, LimbEmber, 0.0f);
		HeartGlow->SetUsingAbsoluteLocation(true);
		HeartGlow->SetUsingAbsoluteRotation(true);
		HeartGlow->SetUsingAbsoluteScale(true);
		HeartGlow->SetVisibility(false);
	}

	FireLight = NewObject<UPointLightComponent>(GetOwner());
	FireLight->SetupAttachment(GetOwner()->GetRootComponent());
	FireLight->SetUsingAbsoluteLocation(true);
	FireLight->SetIntensityUnits(ELightUnits::Candelas);
	FireLight->SetCastShadows(false);
	FireLight->SetIntensity(0.0f);
	FireLight->RegisterComponent();
	FireLight->SetAttenuationRadius(700.0f);
}

void UVaelFireLimbComponent::UpdateHeads(float DeltaTime)
{
	AVaelCharacter* Character = GetCharacter();
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	if (Character == nullptr || Skulls[0] == nullptr)
	{
		return;
	}

	if (bBreathing && (!Character->IsFloromant() || Character->IsDowned() || Character->IsDodging() || Character->GetMana() <= Settings->FlameSaftPerSecond * DeltaTime))
	{
		StopFlames();
	}
	HeadGrow = FMath::FInterpConstantTo(HeadGrow, bBreathing ? 1.0f : 0.0f, DeltaTime, bBreathing ? 2.0f : 2.2f);
	// The jaws snap open once the heads have grown, and shut before they wither
	JawOpen = FMath::FInterpTo(JawOpen, bBreathing && HeadGrow > 0.95f ? 1.0f : 0.0f, DeltaTime, bBreathing ? 16.0f : 9.0f);
	const bool bShown = HeadGrow > 0.01f;

	// What grows on her hands goes into the heads
	if (bShown != bArmsMerged)
	{
		bArmsMerged = bShown;
		for (const bool bLeft : { true, false })
		{
			if (UVaelPlantArmComponent* Hand = Character->GetFloromant()->FindHand(bLeft))
			{
				Hand->SetMergedIntoBarrel(bShown);
			}
		}
	}

	const USkeletalMeshComponent* Body = Character->GetMesh();
	const FTransform BodyFrame = Body->GetComponentTransform();
	const FVector Aim = UVaelFormulaAbility::GetAimDirection(Character).GetSafeNormal2D();
	const float Time = GetWorld()->GetTimeSeconds();

	// The wood creeps out of her heart over the arms, then the necks shoot forward and the heads burst from their ends
	const float Crept = HeadGrow < 0.6f ? 0.62f * FMath::SmoothStep(0.0f, 1.0f, HeadGrow / 0.6f) : 0.62f + 0.38f * (1.0f - FMath::Square(1.0f - (HeadGrow - 0.6f) / 0.4f));
	const float Grown = FMath::SmoothStep(0.55f, 0.98f, HeadGrow);
	HeadMaterial->SetScalarParameterValue(TEXT("Leuchten"), 0.7f + 0.9f * JawOpen);

	const FVector Front = Character->GetActorForwardVector();
	const FVector Chest = Body->GetSocketLocation(TEXT("spine_03"));
	const FVector Throat = Body->GetSocketLocation(TEXT("neck_01"));
	const FVector Up = (Throat - Chest).GetSafeNormal();
	const float Skin = HasBark() ? 3.5f : 0.0f;
	const FVector Heart = FMath::Lerp(Chest, Throat, HeartHeight) + Front * (HeartDepth + Skin);

	const auto Lay = [&BodyFrame](USplineMeshComponent* Piece, const FVector& From, const FVector& FromWay, const FVector& To, const FVector& ToWay, float FromScale, float ToScale)
	{
		Piece->SetStartAndEnd(BodyFrame.InverseTransformPosition(From), BodyFrame.InverseTransformVector(FromWay), BodyFrame.InverseTransformPosition(To), BodyFrame.InverseTransformVector(ToWay), false);
		Piece->SetStartScale(FVector2D(FromScale), false);
		Piece->SetEndScale(FVector2D(ToScale), false);
		Piece->UpdateMesh();
	};

	// The knot over her heart: roots that grip the chest all round, an ember in the middle that beats
	const float Knot = FMath::SmoothStep(0.0f, 0.3f, HeadGrow);
	const float Beat = FMath::Pow(0.5f + 0.5f * FMath::Sin(Time * 7.0f), 3.0f);
	const FVector Across = FVector::CrossProduct(Up, Front).GetSafeNormal();
	for (int32 Index = 0; Index < HeartRoots.Num(); ++Index)
	{
		USplineMeshComponent* Root = HeartRoots[Index];
		Root->SetVisibility(bShown);
		if (bShown)
		{
			const float Angle = (Index + 0.35f * FMath::Sin(Index * 5.1f)) * UE_TWO_PI / HeartRoots.Num();
			const FVector Out = Across * FMath::Cos(Angle) + Up * FMath::Sin(Angle);
			const FVector Turn = FVector::CrossProduct(Front, Out);
			const float Long = (8.0f + 5.0f * FMath::Abs(FMath::Sin(Index * 2.3f))) * Knot;
			Lay(Root, Heart + Front * 1.0f - Out * 1.5f, (Out + Turn * 0.9f + Front * 0.5f) * Long, Heart + Out * Long - Front * (1.5f + Long * 0.28f), (Out - Turn * 0.7f - Front * 0.6f) * Long, 0.42f * Knot, 0.07f);
		}
	}
	if (HeartGlow != nullptr)
	{
		HeartGlow->SetVisibility(bShown);
		HeartGlow->SetWorldLocation(Heart - Front * 0.5f);
		HeartGlow->SetWorldScale3D(FVector(FMath::Max(0.06f * Knot, 0.001f)));
		VaelEffects::SetLookGlow(HeartGlow, (2.0f + 5.0f * Beat) * Knot);
	}

	for (int32 Arm = 0; Arm < 2; ++Arm)
	{
		const TCHAR* Suffix = Arm == 0 ? TEXT("_l") : TEXT("_r");
		const FVector Shoulder = Body->GetSocketLocation(FName(FString(TEXT("upperarm")) + Suffix));
		const FVector Elbow = Body->GetSocketLocation(FName(FString(TEXT("lowerarm")) + Suffix));
		const FVector Wrist = Body->GetSocketLocation(FName(FString(TEXT("hand")) + Suffix));
		const FVector Forearm = (Wrist - Elbow).GetSafeNormal();
		const FVector Outward = ((Shoulder - Throat) * FVector(1.0f, 1.0f, 0.0f)).GetSafeNormal();

		// The head looks where she aims; it shivers with the pressure of the fire
		const bool bLit = IsArmLit(Arm);
		FVector Way = Aim.IsNearlyZero() ? Forearm : FMath::Lerp(Forearm, Aim, 0.95f).GetSafeNormal();
		if (bLit)
		{
			Way = (Way + FVector(0.0f, 0.0f, 0.012f * FMath::Sin(Time * 37.0f + Arm)) + FVector::CrossProduct(FVector::UpVector, Way) * 0.012f * FMath::Sin(Time * 29.0f + Arm * 2.0f)).GetSafeNormal();
		}
		Ways[Arm] = Way;

		// The neck: out of the hand, bowed up and outwards like a snake, the fire pushes it back a little. Walls make it shorter
		float Neck = Settings->FlameNeckLength;
		FHitResult Wall;
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(VaelFlameNeck), false, Character);
		if (GetWorld()->LineTraceSingleByObjectType(Wall, Wrist, Wrist + Way * (Neck + 60.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
		{
			Neck = FMath::Max(Wall.Distance - 60.0f, 8.0f);
		}
		const float Sway = FMath::Sin(Time * 2.1f + Arm * 2.4f);
		const FVector NeckEnd = Wrist + Way * (Neck - JawOpen * 5.0f) + Outward * (9.0f + 2.5f * Sway) + FVector(0.0f, 0.0f, 10.0f + 2.5f * FMath::Cos(Time * 1.7f + Arm));
		const FVector Path[] = {
			Heart,
			FMath::Lerp(Heart, Shoulder, 0.5f) + Front * (ChestDepth + Skin) + Up * 3.0f,
			Shoulder + Front * (3.0f + Skin) + Up * 2.0f,
			FMath::Lerp(Shoulder, Elbow, 0.55f),
			Elbow,
			FMath::Lerp(Elbow, Wrist, 0.95f),
			Wrist + Forearm * Neck * 0.14f + Way * Neck * 0.2f + Outward * 5.0f + FVector(0.0f, 0.0f, Neck * 0.12f),
			Wrist + Way * Neck * 0.68f + Outward * 13.0f + FVector(0.0f, 0.0f, Neck * 0.17f + 3.0f * Sway),
			NeckEnd
		};
		// How far from the middle the strands lie and how thick they are, at each of the points
		constexpr float Wides[] = { 1.2f, 3.4f, 6.0f, 6.0f, 5.8f, 6.0f, 7.0f, 6.8f, 6.6f };
		constexpr float Thicks[] = { 0.18f, 0.32f, 0.48f, 0.56f, 0.58f, 0.62f, 0.72f, 0.68f, 0.62f };
		constexpr int32 Last = UE_ARRAY_COUNT(Path) - 1;
		static_assert(UE_ARRAY_COUNT(Path) - 1 == HeadStrandPieces && UE_ARRAY_COUNT(Wides) == UE_ARRAY_COUNT(Path) && UE_ARRAY_COUNT(Thicks) == UE_ARRAY_COUNT(Path));
		const auto Middle = [&Path](float Share)
		{
			const float At = FMath::Clamp(Share, 0.0f, 1.0f) * Last;
			const int32 K = FMath::Min(FMath::FloorToInt(At), Last - 1);
			const FVector P0 = K > 0 ? Path[K - 1] : 2.0f * Path[0] - Path[1];
			const FVector P3 = K + 2 <= Last ? Path[K + 2] : 2.0f * Path[Last] - Path[Last - 1];
			return FMath::CubicInterp(Path[K], (Path[K + 1] - P0) * 0.5f, Path[K + 1], (P3 - Path[K]) * 0.5f, At - K);
		};
		const auto Read = [](const float (&Values)[Last + 1], float Share)
		{
			const float At = FMath::Clamp(Share, 0.0f, 1.0f) * Last;
			const int32 K = FMath::Min(FMath::FloorToInt(At), Last - 1);
			return FMath::Lerp(Values[K], Values[K + 1], At - K);
		};
		const FVector Lean = (Front * 0.6f + FVector::UpVector * 0.8f).GetSafeNormal();
		const auto On = [&](float Share, int32 Strand)
		{
			const FVector Along = (Middle(Share + 0.02f) - Middle(Share - 0.02f)).GetSafeNormal();
			const FVector U = FVector::CrossProduct(Along, Lean).GetSafeNormal();
			const FVector V = FVector::CrossProduct(Along, U);
			const float Angle = Strand * UE_TWO_PI / HeadStrands + Share * 8.5f * (Strand % 2 == 0 ? 1.0f : 0.8f) * (Arm == 0 ? 1.0f : -1.0f);
			return Middle(Share) + (U * FMath::Cos(Angle) + V * FMath::Sin(Angle)) * Read(Wides, Share) * (Strand == 0 ? 0.7f : 1.0f);
		};

		const FQuat Turn = FRotationMatrix::MakeFromXZ(Way, FVector::UpVector).ToQuat();
		const float Scale = ArmSkullScale * FMath::Max(Grown, 0.02f);
		const FTransform Skull(Turn, Middle(Crept) + Way * 2.0f, FVector(Scale));
		const bool bHead = bShown && Grown > 0.01f;
		Skulls[Arm]->SetVisibility(bHead);
		Skulls[Arm]->SetWorldTransform(Skull);
		const float Open = JawOpen * (bLit ? 1.0f : 0.45f) * (27.0f + 2.0f * FMath::Sin(Time * 23.0f + Arm));
		Jaws[Arm]->SetVisibility(bHead);
		Jaws[Arm]->SetWorldTransform(FTransform(Turn * FRotator(-Open, 0.0f, 0.0f).Quaternion(), Skull.TransformPosition(SkullJawHinge), FVector(Scale)));
		Mouths[Arm] = Skull.TransformPosition(MouthInSkull);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (UStaticMeshComponent* Eye = Eyes[Arm * 2 + Side])
			{
				Eye->SetVisibility(bHead);
				Eye->SetWorldLocation(Skull.TransformPosition(EyeInSkull * FVector(1.0f, Side == 0 ? 1.0f : -1.0f, 1.0f)));
				Eye->SetWorldScale3D(FVector(FMath::Max(0.028f * Grown, 0.001f)));
				VaelEffects::SetLookGlow(Eye, (2.0f + 5.0f * JawOpen) * Grown);
			}
		}

		// The nozzle: three splinters wound together to a point in the throat, the fire leaves between them
		for (int32 Index = 0; Index < 3 && Nozzles.IsValidIndex(Arm * 3 + Index); ++Index)
		{
			USplineMeshComponent* Splinter = Nozzles[Arm * 3 + Index];
			Splinter->SetVisibility(bHead && JawOpen > 0.05f);
			const float Angle = Index * UE_TWO_PI / 3.0f;
			const FVector Foot = Skull.TransformPosition(FVector(MouthInSkull.X - 34.0f, FMath::Cos(Angle) * 7.0f, MouthInSkull.Z + FMath::Sin(Angle) * 6.0f));
			const FVector Tip = Skull.TransformPosition(MouthInSkull + FVector(-1.0f, FMath::Cos(Angle + 1.6f) * 1.6f, FMath::Sin(Angle + 1.6f) * 1.6f));
			const FVector Span = Tip - Foot;
			Lay(Splinter, Foot, Span * 1.1f + Skull.TransformVectorNoScale(FVector(0.0f, -FMath::Sin(Angle), FMath::Cos(Angle))) * 5.0f, Tip, Span * 0.8f, 0.34f * Grown, 0.07f * Grown);
		}

		for (int32 Index = 0; Index < HeadStrands * HeadStrandPieces; ++Index)
		{
			const int32 At = Arm * HeadStrands * HeadStrandPieces + Index;
			if (!Strands.IsValidIndex(At))
			{
				break;
			}
			USplineMeshComponent* Strand = Strands[At];
			const int32 Number = Index / HeadStrandPieces;
			constexpr float Step = 1.0f / HeadStrandPieces;
			const float From = (Index % HeadStrandPieces) * Step;
			// A little into the next piece, so no seam shows
			const float To = FMath::Min(From + Step + 0.004f, Crept);
			const bool bThere = bShown && To > From + 0.004f;
			Strand->SetVisibility(bThere);
			if (!bThere)
			{
				continue;
			}
			const float Part = To - From;
			const FVector StartWay = (On(From + 0.01f, Number) - On(From - 0.01f, Number)) * Part * 50.0f;
			const FVector EndWay = (On(To + 0.01f, Number) - On(To - 0.01f, Number)) * Part * 50.0f;
			// Pointed where it still creeps on
			const auto Thick = [&](float Share)
			{
				return Read(Thicks, Share) * FMath::Clamp((Crept * 1.12f - Share) / 0.12f, 0.08f, 1.0f) * (Number == 0 ? 1.15f : 1.0f) * FMath::Min(HeadGrow * 5.0f, 1.0f);
			};
			Lay(Strand, On(From, Number), StartWay, On(To, Number), EndWay, Thick(From), Thick(To));
		}
	}
}

void UVaelFireLimbComponent::UpdateFire(float DeltaTime)
{
	AVaelCharacter* Character = GetCharacter();
	if (Character == nullptr || FireLight == nullptr)
	{
		return;
	}
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const bool bBurning = bBreathing && JawOpen > 0.5f;
	if (bBurning)
	{
		BreathTime += DeltaTime;
		AddSaft(-Settings->FlameSaftPerSecond * DeltaTime);
	}
	const float WhiteHeat = HasKnot(TEXT("F_A7")) ? FMath::Clamp(BreathTime / Settings->FlameWhiteHeatSeconds, 0.0f, 1.0f) : 0.0f;

	for (int32 Arm = 0; Arm < 2; ++Arm)
	{
		const bool bLit = IsArmLit(Arm);
		if (bLit)
		{
			// Walls stop the flame
			FHitResult Wall;
			const FCollisionQueryParams Query(SCENE_QUERY_STAT(VaelFlames), false, Character);
			Reach[Arm] = Settings->FlameReach;
			if (GetWorld()->LineTraceSingleByObjectType(Wall, Mouths[Arm], Mouths[Arm] + Ways[Arm] * Reach[Arm], FCollisionObjectQueryParams(ECC_WorldStatic), Query))
			{
				Reach[Arm] = Wall.Distance;
			}
			CardDebt[Arm] = FMath::Min(CardDebt[Arm] + DeltaTime * FlameCards / 0.62f, 16.0f);
		}
		else
		{
			CardDebt[Arm] = 0.0f;
		}

		// The jet: a hard thin cone out of the nozzle, out in a blink, gone as fast when the pressure falls
		JetGrow[Arm] = FMath::FInterpConstantTo(JetGrow[Arm], bLit ? 1.0f : 0.0f, DeltaTime, bLit ? 7.0f : 9.0f);
		if (Jets[Arm] != nullptr)
		{
			Jets[Arm]->SetVisibility(JetGrow[Arm] > 0.01f);
			const float Long = FMath::Max(Reach[Arm] * 0.9f * JetGrow[Arm], 1.0f) / 100.0f;
			const float Wide = Long * Settings->FlameWiden / 0.16f * (1.0f + 0.05f * FMath::Sin(GetWorld()->GetTimeSeconds() * 43.0f + Arm));
			Jets[Arm]->SetWorldTransform(FTransform(FRotationMatrix::MakeFromXZ(Ways[Arm], FVector::UpVector).ToQuat(), Mouths[Arm], FVector(Long, Wide, Wide)));
			if (JetLooks[Arm] != nullptr)
			{
				JetLooks[Arm]->SetScalarParameterValue(TEXT("Staerke"), JetGrow[Arm] * (1.0f + 0.5f * WhiteHeat));
			}
		}

		UVaelCloudCardsComponent* Cards = FireCards[Arm];
		if (Cards == nullptr)
		{
			continue;
		}
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Ways[Arm]);
		for (int32 Index = 0; Index < Flames[Arm].Num(); ++Index)
		{
			FFireCard& Card = Flames[Arm][Index];
			float Step = FMath::Min(DeltaTime, 0.05f);
			if (Card.Age < 0.0f && CardDebt[Arm] >= 1.0f)
			{
				CardDebt[Arm] -= 1.0f;
				Card.Age = 0.0f;
				Card.Life = FMath::FRandRange(0.42f, 0.62f);
				const FVector Scatter = (Side * FMath::FRandRange(-0.5f, 0.5f) + FVector::UpVector * FMath::FRandRange(-0.5f, 0.5f)) * Settings->FlameWiden;
				Card.Velocity = (Ways[Arm] + Scatter).GetSafeNormal() * Settings->FlameReach / 0.36f * FMath::FRandRange(0.8f, 1.05f);
				// Born somewhere on the way of this frame, out of the throat: otherwise the fire begins a step before the jaws
				Card.Place = Mouths[Arm];
				Step *= FMath::FRand();
			}
			if (Card.Age >= 0.0f)
			{
				Card.Age += Step;
			}
			const float Life = Card.Age / Card.Life;
			if (Card.Age < 0.0f || Life >= 1.0f)
			{
				Card.Age = -1.0f;
				Cards->SetCard(Index, Card.Place, 1.0f, 0.0f);
				continue;
			}
			// High pressure: it leaves the nozzle as a thin hard jet that widens with the way, only far out it slows and rolls upwards
			Card.Velocity *= FMath::Exp(-2.6f * Step);
			Card.Velocity.Z += 620.0f * Step * FMath::Square(Life);
			const FVector Next = Card.Place + Card.Velocity * Step;
			if (FVector::DotProduct(Next - Mouths[Arm], Ways[Arm]) < Reach[Arm] - 15.0f)
			{
				Card.Place = Next;
			}
			else
			{
				// Against a wall, or at the end of its reach, it spreads upwards
				Card.Place += Ways[Arm] * FMath::Max(Reach[Arm] - 15.0f - FVector::DotProduct(Card.Place - Mouths[Arm], Ways[Arm]), 0.0f);
				Card.Place.Z += 140.0f * Step;
			}
			const float Way = FMath::Max(FVector::DotProduct(Card.Place - Mouths[Arm], Ways[Arm]), 0.0f);
			const float Size = 5.0f + Way * Settings->FlameWiden * 2.0f + 45.0f * FMath::Square(Life);
			const float Solid = FMath::Clamp(Way / 160.0f, 0.0f, 1.0f) * FMath::Pow(1.0f - Life, 0.8f);
			Cards->SetCard(Index, Card.Place, Size, Solid);
			Cards->SetBrightness(Index, FMath::Lerp(0.95f, 0.5f, Life) * (1.0f + 0.7f * WhiteHeat));
		}
		Cards->Commit();
	}

	// The light of the fire on everything around
	const float Time = GetWorld()->GetTimeSeconds();
	const float Flicker = 0.85f + 0.15f * FMath::Sin(Time * 31.0f) * FMath::Sin(Time * 19.0f);
	FireLight->SetWorldLocation((Mouths[0] + Mouths[1]) * 0.5f + Ways[0] * 210.0f + FVector(0.0f, 0.0f, 35.0f));
	FireLight->SetIntensity(FMath::FInterpTo(FireLight->Intensity, bBurning ? Settings->FlameLight * (1.0f + WhiteHeat) * Flicker : 0.0f, DeltaTime, 12.0f));

	if (bBurning)
	{
		Burn(DeltaTime);
	}
}

void UVaelFireLimbComponent::Burn(float DeltaTime)
{
	constexpr float Step = 0.12f;
	BurnTimer -= DeltaTime;
	if (BurnTimer > 0.0f)
	{
		return;
	}
	BurnTimer = Step;

	AVaelCharacter* Character = GetCharacter();
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const EVaelPath Path = HasKnot(TEXT("F_A11")) ? Character->GetPath() : EVaelPath::None;
	float Power = Character->GetFloromant()->GetHandPower();
	if (HasKnot(TEXT("F_A7")))
	{
		// Weissglut: the longer it burns, the hotter
		Power *= FMath::Lerp(1.0f, Settings->FlameWhiteHeatPower, FMath::Clamp(BreathTime / Settings->FlameWhiteHeatSeconds, 0.0f, 1.0f));
	}
	if (Path == EVaelPath::Shadow)
	{
		// The black fire eats her own life too, but never the last of it
		Power *= Settings->BlackFirePower;
		const float Bite = Settings->BlackFireLifePerSecond * Step;
		if (Character->GetHealth() > Bite + 1.0f)
		{
			Character->PayLife(Bite);
		}
	}
	else if (Path == EVaelPath::Twilight)
	{
		// Each turn of the two flames makes both stronger; one arm alone carries what two do otherwise
		Power *= 2.0f * (1.0f + FMath::Min(FMath::FloorToInt(BreathTime / Settings->FlameTurnSeconds) * 0.1f, 0.5f));
	}

	for (int32 Arm = 0; Arm < 2; ++Arm)
	{
		if (!IsArmLit(Arm))
		{
			continue;
		}
		const FVector Way = Ways[Arm].GetSafeNormal2D();
		const bool bWarming = Path == EVaelPath::Light || (Path == EVaelPath::Twilight && Arm == 0);
		for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
		{
			// The flame starts thin and widens
			// Who stands closer than the heads reach is in it too
			const FVector To = It->GetActorLocation() - Mouths[Arm];
			const float Ahead = To.X * Way.X + To.Y * Way.Y;
			const float Body = It->GetSimpleCollisionRadius();
			const float Aside = FMath::Abs(Way.X * To.Y - Way.Y * To.X) - Body;
			if (*It == Character || Ahead < -(Settings->FlameNeckLength + 40.0f) || Ahead > Reach[Arm] + Body || Aside > 18.0f + FMath::Max(Ahead, 0.0f) * Settings->FlameWiden || FMath::Abs(To.Z) > 220.0f)
			{
				continue;
			}
			if (UVaelCombatStatics::CanDamage(Character, *It))
			{
				UVaelCombatStatics::DealDamage(Character, *It, Settings->FlameDamagePerSecond * 0.5f * Step * Power, EVaelElement::Fire);
				UVaelCombatStatics::ApplyStatus(Character, *It, EVaelStatus::Burning, Path == EVaelPath::Shadow ? 8.0f : 3.0f);
			}
			else if (bWarming && It->IsA<AVaelCharacter>() && !It->IsDefeated())
			{
				VaelRoseCare::HealFromPlant(Character, *It, Settings->GoldenFireHealPerSecond * 0.5f * Step);
			}
		}
	}

	// Brandspur: where the flames go the ground burns on
	TrailTimer -= Step;
	if (HasKnot(TEXT("F_A9")) && TrailTimer <= 0.0f)
	{
		TrailTimer = 0.45f;
		const int32 Arm = IsArmLit(0) ? 0 : 1;
		const FVector Place = Mouths[Arm] + Ways[Arm] * Reach[Arm] * FMath::FRandRange(0.5f, 0.9f);
		FHitResult Ground;
		if (VaelGround::TraceGround(GetWorld(), Place + FVector(0.0f, 0.0f, 200.0f), Place - FVector(0.0f, 0.0f, 600.0f), Ground, Character))
		{
			AVaelGroundArea::SpawnArea(GetWorld(), Ground.ImpactPoint + FVector(0.0f, 0.0f, 2.0f), EVaelElement::Fire, Settings->FlameTrailRadius, Settings->FlameTrailSeconds, Settings->FlameTrailDamage, Character);
		}
	}
}

// ---------------------------------------------------------------- Glutrinde

float UVaelFireLimbComponent::GetBarkFraction() const
{
	return FMath::Clamp(Strength / FMath::Max(UVaelFloromantSettings::Get()->BarkStrength, 1.0f), 0.0f, 1.0f);
}

float UVaelFireLimbComponent::GetBarkCooldown() const
{
	return GetWorld() != nullptr ? FMath::Max(0.0f, BarkReadyTime - GetWorld()->GetTimeSeconds()) : 0.0f;
}

bool UVaelFireLimbComponent::GrowBark()
{
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	AVaelCharacter* Character = GetCharacter();
	if (HasBark() || GetBarkCooldown() > 0.0f || !CanUse(Settings->BarkSaftCost))
	{
		return false;
	}
	USkeletalMesh* Mesh = VaelAssets::LoadOptional(Settings->BarkMeshes[FMath::Clamp(Character->GetBaseLook(), 0, 1)]);
	if (Mesh == nullptr)
	{
		return false;
	}
	if (Bark == nullptr)
	{
		Bark = NewObject<USkeletalMeshComponent>(GetOwner(), TEXT("Glutrinde"));
		Bark->SetupAttachment(Character->GetMesh());
		Bark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Bark->SetCanEverAffectNavigation(false);
		Bark->RegisterComponent();
		BarkGlow = NewObject<UPointLightComponent>(GetOwner());
		BarkGlow->SetupAttachment(GetOwner()->GetRootComponent());
		BarkGlow->SetIntensityUnits(ELightUnits::Candelas);
		BarkGlow->SetCastShadows(false);
		BarkGlow->SetLightColor(LimbEmber);
		BarkGlow->SetIntensity(0.0f);
		BarkGlow->RegisterComponent();
		BarkGlow->SetAttenuationRadius(320.0f);
		for (const TSoftObjectPtr<UStaticMesh>& Piece : Settings->BarkPieceMeshes)
		{
			if (UStaticMesh* Loaded = VaelAssets::LoadOptional(Piece))
			{
				BarkPieces.Add(Loaded);
			}
		}
	}
	if (Bark->GetSkeletalMeshAsset() != Mesh)
	{
		Bark->EmptyOverrideMaterials();
		Bark->SetSkeletalMesh(Mesh);
		BarkPlates.Reset();
		// The last material is the layer of embers below the plates
		const int32 Slots = Bark->GetNumMaterials();
		for (int32 Slot = 0; Slot < Slots - 1; ++Slot)
		{
			BarkPlates.Add(Bark->CreateDynamicMaterialInstance(Slot));
		}
		BarkEmbers = Bark->CreateDynamicMaterialInstance(Slots - 1);
	}
	Bark->SetLeaderPoseComponent(Character->GetMesh(), true);
	Bark->SetVisibility(true);

	AddSaft(-Settings->BarkSaftCost);
	Strength = Settings->BarkStrength;
	BarkGrow = 0.0f;
	BrokenPatches = 0;
	EmberHold = 1.0f;
	HitGlow = 0.0f;
	SwallowedBlows = 0.0f;
	SwallowedFire = 0.0f;

	// Sparks rise round her feet while it grows
	FVaelDebris Sparks;
	Sparks.Count = 26;
	Sparks.Spread = 45.0f;
	Sparks.Speed = 60.0f;
	Sparks.Lift = 320.0f;
	Sparks.Gravity = -60.0f;
	Sparks.Lifetime = 1.2f;
	Sparks.MinSize = 0.3f;
	Sparks.MaxSize = 0.9f;
	Sparks.Color = LimbEmber;
	Sparks.Glow = 9.0f;
	Sparks.bLandOnGround = false;
	AVaelDebrisBurst::Spawn(this, Character->GetActorLocation() - FVector(0.0f, 0.0f, Character->GetSimpleCollisionHalfHeight() - 10.0f), Sparks);
	UE_LOG(LogVael, Log, TEXT("Glutrinde: '%s' is sealed, strength %.0f"), *GetNameSafe(Character), Strength);
	return true;
}

float UVaelFireLimbComponent::Absorb(float Damage, AActor* From, bool bFire)
{
	if (!HasBark() || Damage <= 0.0f)
	{
		return Damage;
	}
	AVaelCharacter* Character = GetCharacter();
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const EVaelPath Path = HasKnot(TEXT("F_S11")) ? Character->GetPath() : EVaelPath::None;

	// Hitze trinken: fire hardly wears the bark, it becomes Saft
	float Worn = Damage;
	if (bFire && HasKnot(TEXT("F_S7")))
	{
		AddSaft(Damage * Settings->BarkFireToSaft);
		Worn *= 0.4f;
		if (Path == EVaelPath::Twilight)
		{
			SwallowedFire += Damage;
		}
	}
	const float Taken = FMath::Min(Worn, Strength);
	const float Left = Damage * (1.0f - Taken / Worn);
	Strength -= Taken;
	SwallowedBlows += Damage - Left;
	HitGlow = 1.0f;

	// Who strikes her burns
	if (From != nullptr && From != Character && UVaelCombatStatics::CanDamage(Character, From) && FVector::Dist(From->GetActorLocation(), Character->GetActorLocation()) < Settings->BarkThornReach)
	{
		UVaelCombatStatics::ApplyStatus(Character, From, EVaelStatus::Burning, 3.0f);
		if (!bFire)
		{
			UVaelCombatStatics::DealDamage(Character, From, Settings->BarkThornDamage, EVaelElement::Fire);
		}
	}

	// Glutwechsel: the swallowed fire goes back black
	if (SwallowedFire >= Settings->BarkFireTurn)
	{
		const float Fire = SwallowedFire;
		SwallowedFire = 0.0f;
		Nova(Fire, 350.0f, LimbBlackFire);
	}

	// Patches break off as it weakens, the face last of all
	const int32 Gone = Strength <= 0.0f ? NumBarkPatches : FMath::Min(FMath::FloorToInt((1.0f - GetBarkFraction()) * NumBarkPatches), NumBarkPatches - 1);
	while (BrokenPatches < Gone)
	{
		BreakPatch(BrokenPatches++);
	}
	if (Strength <= 0.0f)
	{
		EndBark(true);
	}
	return Left;
}

void UVaelFireLimbComponent::BreakPatch(int32 Index)
{
	AVaelCharacter* Character = GetCharacter();
	const FBarkPatch& Patch = BarkPatches[Index];
	const USkeletalMeshComponent* Body = Character->GetMesh();
	const FVector Place = (Body->GetSocketLocation(Patch.Bone) + Body->GetSocketLocation(Patch.Next)) * 0.5f;

	FVaelDebris Pieces;
	Pieces.Count = 6;
	Pieces.Spread = 10.0f;
	Pieces.Speed = 260.0f;
	Pieces.Lift = 240.0f;
	Pieces.Lifetime = 2.2f;
	Pieces.MinSize = 6.0f;
	Pieces.MaxSize = 15.0f;
	for (UStaticMesh* Piece : BarkPieces)
	{
		Pieces.Meshes.Add(Piece);
	}
	AVaelDebrisBurst::Spawn(this, Place, Pieces);

	const bool bSparks = HasKnot(TEXT("F_S9"));
	FVaelDebris Sparks;
	Sparks.Count = bSparks ? 22 : 10;
	Sparks.Spread = 8.0f;
	Sparks.Speed = bSparks ? 420.0f : 240.0f;
	Sparks.Lift = 260.0f;
	Sparks.Lifetime = 0.7f;
	Sparks.MinSize = 0.3f;
	Sparks.MaxSize = 1.0f;
	Sparks.Color = LimbEmber;
	Sparks.Glow = 10.0f;
	AVaelDebrisBurst::Spawn(this, Place, Sparks);

	// Aufplatzen: the sparks hurt who stands close
	if (bSparks)
	{
		const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
		FVaelSpellHit Hit;
		Hit.Damage = Settings->BarkSparkDamage;
		Hit.Element = EVaelElement::Fire;
		Hit.Status = EVaelStatus::Burning;
		Hit.StatusDuration = 2.0f;
		UVaelCombatStatics::ApplySpellHitInRadius(Character, Place, Settings->BarkSparkRadius, Hit);
	}
}

void UVaelFireLimbComponent::Nova(float Damage, float Radius, const FLinearColor& Color) const
{
	AVaelCharacter* Character = GetCharacter();
	FVaelSpellHit Hit;
	Hit.Damage = Damage;
	Hit.Element = EVaelElement::Fire;
	Hit.Knockback = 500.0f;
	Hit.Status = EVaelStatus::Burning;
	Hit.StatusDuration = 4.0f;
	UVaelCombatStatics::ApplySpellHitInRadius(Character, Character->GetActorLocation(), Radius, Hit);

	FVaelDebris Fire;
	Fire.Count = 46;
	Fire.Spread = 40.0f;
	Fire.Speed = Radius * 2.6f;
	Fire.Lift = 260.0f;
	Fire.Gravity = 200.0f;
	Fire.Drag = 3.0f;
	Fire.Lifetime = 0.7f;
	Fire.MinSize = 3.0f;
	Fire.MaxSize = 9.0f;
	Fire.Color = Color;
	Fire.Glow = 9.0f;
	Fire.bLandOnGround = false;
	AVaelDebrisBurst::Spawn(this, Character->GetActorLocation(), Fire);
	UVaelHitFeedbackSubsystem::Shake(Character, 0.4f);
}

void UVaelFireLimbComponent::EndBark(bool bBroken)
{
	Strength = 0.0f;
	if (Bark == nullptr || !Bark->IsVisible())
	{
		return;
	}
	BrokenPatches = NumBarkPatches;
	if (!bBroken)
	{
		// Taken off without a fight: UpdateBark hides it at once
		EmberHold = 0.0f;
		return;
	}
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	AVaelCharacter* Character = GetCharacter();
	BarkReadyTime = GetWorld()->GetTimeSeconds() + Settings->BarkCooldown;
	UE_LOG(LogVael, Log, TEXT("Glutrinde: broken after %.0f damage"), SwallowedBlows);
	// Brandopfer: all the blows it has swallowed go off at once
	if (Character->GetPath() == EVaelPath::Shadow && HasKnot(TEXT("F_S11")))
	{
		Nova(SwallowedBlows * Settings->BarkSacrificeShare, 450.0f, LimbBlackFire);
	}
	UVaelHitFeedbackSubsystem::Shake(Character, 0.2f);
}

bool UVaelFireLimbComponent::RiseFromAshes()
{
	AVaelCharacter* Character = GetCharacter();
	const float Now = GetWorld()->GetTimeSeconds();
	if (Character == nullptr || !Character->IsFloromant() || Character->GetPath() != EVaelPath::Light || GetArtKey(EVaelFireArt::Bark) == EVaelArtKey::None
		|| Now < AshReadyTime || !HasKnot(TEXT("F_S11")))
	{
		return false;
	}
	AshReadyTime = Now + UVaelFloromantSettings::Get()->AshRiseCooldown;
	Nova(20.0f, 350.0f, LimbGold);
	UE_LOG(LogVael, Log, TEXT("Glutrinde: '%s' rises from the ashes"), *GetNameSafe(Character));
	return true;
}

void UVaelFireLimbComponent::UpdateBark(float DeltaTime)
{
	AVaelCharacter* Character = GetCharacter();
	if (Character == nullptr || Bark == nullptr || !Bark->IsVisible())
	{
		return;
	}
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	if (HasBark() && (!Character->IsFloromant() || Character->IsDowned()))
	{
		EndBark(false);
	}

	BarkGrow = FMath::Min(1.0f, BarkGrow + DeltaTime / Settings->BarkGrowSeconds);
	HitGlow = FMath::FInterpTo(HitGlow, 0.0f, DeltaTime, 4.0f);
	const float Hold = BarkHoldFor(BrokenPatches);
	EmberHold = FMath::FInterpConstantTo(EmberHold, Hold, DeltaTime, HasBark() ? 0.09f : 0.6f);
	const float Pulse = 0.85f + 0.15f * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.1f);
	// The weaker the bark, the hotter it glows through
	const float Heat = Pulse * FMath::Lerp(1.8f, 1.0f, GetBarkFraction());
	const auto Show = [&](UMaterialInstanceDynamic* Look, float Holds)
	{
		if (Look != nullptr)
		{
			Look->SetScalarParameterValue(TEXT("Halt"), Holds);
			Look->SetScalarParameterValue(TEXT("Wuchs"), BarkGrow);
			Look->SetScalarParameterValue(TEXT("Hitze"), Heat);
			Look->SetScalarParameterValue(TEXT("Treffer"), HitGlow);
		}
	};
	for (UMaterialInstanceDynamic* Plates : BarkPlates)
	{
		Show(Plates, Hold);
	}
	Show(BarkEmbers, EmberHold);
	BarkGlow->SetIntensity(Settings->BarkLight * EmberHold * BarkGrow * (Heat + 2.0f * HitGlow));

	// Sealed: hair and ears stay inside until the face breaks off
	const bool bHide = BarkGrow >= 1.0f && BrokenPatches < NumBarkPatches - 1;
	if (bHide != bHeadHidden && Character->GetHeadMesh() != nullptr)
	{
		bHeadHidden = bHide;
		Character->GetHeadMesh()->SetHiddenInGame(bHide);
	}
	if (!HasBark() && EmberHold <= 0.001f)
	{
		Bark->SetVisibility(false);
		BarkGlow->SetIntensity(0.0f);
	}
}
