// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelSchleimgaenger.h"
#include "AbilitySystemComponent.h"
#include "Combat/VaelAttributeSet.h"
#include "Combat/VaelCombatStatics.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Creatures/VaelMaden.h"
#include "Components/PointLightComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Items/VaelMaterial.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/VaelCharacter.h"
#include "TimerManager.h"
#include "Vael.h"

#define LOCTEXT_NAMESPACE "VaelSchleimgaenger"

UVaelSchleimgaengerData::UVaelSchleimgaengerData()
{
	DisplayName = LOCTEXT("Schleimgaenger", "Schleimgänger");
	KindId = TEXT("Schleimgaenger");
	CompendiumId = TEXT("Schleimgaenger");
	CreatureClass = AVaelSchleimgaenger::StaticClass();
	AssetName = TEXT("Schleimgaenger");
	AssetRegion = TEXT("Eisenschlund");

	// Under the ground day and night are the same to it
	DayAwareness = 1.0f;
	NightAwareness = 1.0f;
	MaxHealth = 90.0f;
	MoveSpeed = 110.0f;
	CollisionRadius = 36.0f;
	CollisionHalfHeight = 90.0f;
	AggroRange = 1400.0f;
	WakeRange = 750.0f;
	KeepDistance = 110.0f;
	TurnRate = 150.0f;
	AttackPause = 0.9f;
	KnockbackMultiplier = 1.1f;
	// Bones held together by slime: water washes it out of the joints (weakness table, Eisenschlund round 4)
	ElementMultipliers.Add(EVaelElement::Water, 1.5f);

	IdleClip = TEXT("Stehen_Idle");
	MoveClip = TEXT("Gehen");
	MoveClipSpeed = 79.0f;
	LurkClip = TEXT("Liegen");
	WakeClip = TEXT("Aufstehen");
	HitClip = TEXT("Treffer");
	DeathClip = TEXT("Tod");

	FVaelNightAttack Blow;
	Blow.Clip = TEXT("Schlag");
	Blow.Range = FVector2D(0.0f, 170.0f);
	Blow.HitTime = 0.6f;
	Blow.Reach = 100.0f;
	Blow.HitRadius = 120.0f;
	Blow.Damage = 12.0f;
	Blow.Cooldown = 2.4f;
	Attacks.Add(Blow);

	// Both arms shoot forward, it lunges, grabs and holds a moment
	FVaelNightAttack Grab;
	Grab.Clip = TEXT("Packen");
	Grab.Range = FVector2D(120.0f, 330.0f);
	Grab.HitTime = 0.65f;
	Grab.Reach = 120.0f;
	Grab.HitRadius = 110.0f;
	Grab.Damage = 9.0f;
	Grab.StunSeconds = 0.7f;
	Grab.Lunge = 170.0f;
	Grab.Cooldown = 6.0f;
	Attacks.Add(Grab);

	// Cordyceps: the head, the neck and the shoulders are yanked now and then as if on a string
	LookBone = TEXT("head");
	LookMaxYaw = 60.0f;
	TwitchBones = { TEXT("head"), TEXT("neck_01"), TEXT("clavicle_l"), TEXT("clavicle_r"), TEXT("spine_03") };
	TwitchAngle = 22.0f;
}

namespace
{
	/** A Kobold body: its own model, size and pace; reach and blows of the skeleton scaled to its size */
	void MakeKobold(UVaelSchleimgaengerData* Data, const TCHAR* AssetName, const FText& Name, float Scale, float Health, float Damage,
		float ClipSpeed, int32 Lumps)
	{
		Data->DisplayName = Name;
		Data->KindId = FName(*(FString(TEXT("Kobold_")) + AssetName));
		Data->CompendiumId = Data->KindId;
		// The rig of 2026-11-23 (clean hands, five looks); the kind keeps its old name
		Data->AssetName = FString::Printf(TEXT("K_%s_0"), AssetName);
		Data->MaxHealth = Health;
		Data->CollisionRadius = FMath::Max(20.0f, 40.0f * Scale);
		Data->CollisionHalfHeight = 92.0f * Scale;
		Data->MoveClipSpeed = ClipSpeed;
		// The skeleton moves 1.39 times faster than its clip plays at its own pace; the same for a Kobold
		Data->MoveSpeed = ClipSpeed * 1.39f;
		// Not every Kobold is grown (Boris: mostly small, some bigger)
		Data->SizeRange = FVector2D(0.85f, 1.0f);
		Data->BodyLumps = Lumps;
		Data->LumpScale = Scale;
		for (FVaelNightAttack& Attack : Data->Attacks)
		{
			Attack.Range *= Scale;
			Attack.Reach *= Scale;
			Attack.HitRadius *= FMath::Max(Scale, 0.75f);
			Attack.Lunge *= Scale;
			Attack.Damage = Damage * (Attack.Clip == TEXT("Packen") ? 0.75f : 1.0f);
		}
		// Flesh, not bare bones: water is no special weakness of theirs
		Data->ElementMultipliers.Remove(EVaelElement::Water);
	}
}

UVaelKoboldSchleimkratzerData::UVaelKoboldSchleimkratzerData()
{
	MakeKobold(this, TEXT("Schleimkratzer"), LOCTEXT("Schleimkratzer", "Befallener Schleimkratzer"), 0.58f, 55.0f, 8.0f, 35.7f, 8);
}

UVaelKoboldHortwaechterData::UVaelKoboldHortwaechterData()
{
	MakeKobold(this, TEXT("Hortwaechter"), LOCTEXT("Hortwaechter", "Befallener Hortwächter"), 0.75f, 150.0f, 17.0f, 45.5f, 12);
	KnockbackMultiplier = 0.6f;
}

UVaelKoboldKontoraeltesterData::UVaelKoboldKontoraeltesterData()
{
	MakeKobold(this, TEXT("Kontoraeltester"), LOCTEXT("Kontoraeltester", "Befallener Kontorältester"), 0.64f, 80.0f, 10.0f, 39.0f, 9);
}

AVaelSchleimgaenger::AVaelSchleimgaenger()
{
}

TSubclassOf<UVaelCreatureData> AVaelSchleimgaenger::GetDefaultDataClass() const
{
	return UVaelSchleimgaengerData::StaticClass();
}

void AVaelSchleimgaenger::BeginPlay()
{
	if (!bStrainSet)
	{
		Strain = UVaelTropfseuche::PickStrain(GetWorld(), GetActorLocation());
	}
	Super::BeginPlay();

	const FVaelSeuchenStamm& Settings = UVaelTropfseucheSettings::Get()->GetStrain(Strain);

	// Tougher, harder or faster by its strain
	if (UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent())
	{
		const float Health = GetMaxHealth() * Settings.HostHealth;
		AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetMaxHealthAttribute(), Health);
		AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetHealthAttribute(), Health);
	}
	CustomTimeDilation = Settings.HostPace;

	Film = UVaelTropfseuche::MakeLook(this, Strain);
	// Debug: -VaelSeucheOhneFilm leaves the film off, to look at heart, web and lumps alone
	if (FParse::Param(FCommandLine::Get(), TEXT("VaelSeucheOhneFilm")))
	{
		Film = nullptr;
	}
	if (Film != nullptr)
	{
		GetMesh()->SetOverlayMaterial(Film);
	}
	// Lumps, web and heart are part of the model, they only take the colour of the strain
	const int32 SlimeSlot = GetMesh()->GetMaterialIndex(TEXT("Seuche"));
	const int32 HeartSlot = GetMesh()->GetMaterialIndex(TEXT("Herz"));
	if (SlimeSlot != INDEX_NONE)
	{
		Slime = UVaelTropfseuche::MakeLumpLook(this, Strain);
		GetMesh()->SetMaterial(SlimeSlot, Slime);
	}
	else if (GetData<UVaelSchleimgaengerData>()->BodyLumps > 0)
	{
		// A body without lumps of its own gets them stuck on, in patches; the film stays thinner, so the face and the
		// clothes of the Kobold still read (the noise of the film is in world units, so on a small body it covers more)
		if (Film != nullptr)
		{
			Film->SetScalarParameterValue(TEXT("Flecken"), UVaelTropfseucheSettings::Get()->GetStrain(Strain).Patches + 0.16f);
		}
		Slime = UVaelTropfseuche::MakeLumpLook(this, Strain);
		UVaelTropfseuche::AttachLumps(GetMesh(), Slime, GetData<UVaelSchleimgaengerData>()->BodyLumps,
			GetData<UVaelSchleimgaengerData>()->LumpScale * GetMesh()->GetComponentScale().X, Lumps);
	}
	if (HeartSlot != INDEX_NONE)
	{
		Heart = UVaelTropfseuche::MakeLumpLook(this, Strain, true);
		GetMesh()->SetMaterial(HeartSlot, Heart);

		// A small light where the heart hangs (schleimgaenger_skelett.py puts it at about 142 cm, in the middle of the
		// rib cage), riding on spine_03 like the heart itself
		const USkeletalMesh* Model = GetMesh()->GetSkeletalMeshAsset();
		const int32 Chest = Model != nullptr ? Model->GetRefSkeleton().FindBoneIndex(TEXT("spine_03")) : INDEX_NONE;
		if (Chest != INDEX_NONE)
		{
			FTransform ChestPose = FTransform::Identity;
			for (int32 Bone = Chest; Bone != INDEX_NONE; Bone = Model->GetRefSkeleton().GetParentIndex(Bone))
			{
				ChestPose = ChestPose * Model->GetRefSkeleton().GetRefBonePose()[Bone];
			}
			HeartLight = NewObject<UPointLightComponent>(this);
			HeartLight->SetupAttachment(GetMesh(), TEXT("spine_03"));
			HeartLight->SetRelativeLocation(ChestPose.InverseTransformPosition(FVector(1.3f, 0.0f, 142.4f)));
			HeartLight->SetIntensityUnits(ELightUnits::Candelas);
			HeartLight->SetIntensity(6.0f);
			HeartLight->SetAttenuationRadius(90.0f);
			HeartLight->SetSourceRadius(4.0f);
			HeartLight->SetCastShadows(false);
			HeartLight->SetLightColor(Settings.Color);
			HeartLight->RegisterComponent();
		}
	}
	if (bMaden)
	{
		BuildMaden();
	}
	UE_LOG(LogVael, Log, TEXT("'%s' rises as a %s of the strain %s (risen %d times)"), *GetName(), bMaden ? TEXT("Madenwirt") : TEXT("Schleimgaenger"),
		*Settings.Name.ToString(), Rises);
}

void AVaelSchleimgaenger::BuildMaden()
{
	const UVaelMadenSettings* Maden = UVaelMadenSettings::Get();
	UStaticMesh* Maggot = Maden->MaggotMesh.LoadSynchronous();
	MaxArmour = GetMaxHealth() * Maden->HostArmourShare;
	Armour = MaxArmour;
	UVaelMaden::AttachMaggots(GetMesh(), Maden->HostCoatMaggots, Maden->HostMaggotLength, Coat);

	const auto MakeSwarm = [this, Maggot](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* Swarm = NewObject<UInstancedStaticMeshComponent>(this, Name);
		Swarm->SetupAttachment(GetRootComponent());
		Swarm->SetStaticMesh(Maggot);
		Swarm->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Swarm->SetCastShadow(false);
		Swarm->SetCanEverAffectNavigation(false);
		Swarm->RegisterComponent();
		Swarm->SetVisibility(false);
		return Swarm;
	};
	// A disc of balled maggots before the chest
	Shield = MakeSwarm(TEXT("MadenSchild"));
	Shield->SetRelativeLocation(FVector(55.0f, 0.0f, 25.0f));
	for (int32 Index = 0; Index < 46; ++Index)
	{
		const float Ring = FMath::Sqrt(FMath::FRand()) * 42.0f;
		const float Angle = FMath::FRandRange(0.0f, UE_TWO_PI);
		const FVector Place(FMath::FRandRange(-5.0f, 5.0f), Ring * FMath::Cos(Angle), Ring * FMath::Sin(Angle) * 1.2f);
		Shield->AddInstance(FTransform(FRotator(FMath::FRandRange(-90.0f, 90.0f), FMath::FRandRange(0.0f, 360.0f), 0.0f), Place, FVector(0.5f)));
	}
	// The shield stops the players' shots (like the tower shield of the Orden): a block shots run into
	ShieldBlock = NewObject<UBoxComponent>(this);
	ShieldBlock->SetupAttachment(Shield);
	ShieldBlock->SetBoxExtent(FVector(12.0f, 46.0f, 55.0f));
	ShieldBlock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShieldBlock->SetCollisionObjectType(ECC_PhysicsBody);
	ShieldBlock->SetCollisionResponseToAllChannels(ECR_Ignore);
	ShieldBlock->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	ShieldBlock->SetCanEverAffectNavigation(false);
	ShieldBlock->RegisterComponent();

	Strand = MakeSwarm(TEXT("MadenStrang"));
	Strand->SetUsingAbsoluteLocation(true);
	Strand->SetUsingAbsoluteRotation(true);
	Strand->SetUsingAbsoluteScale(true);
	for (int32 Index = 0; Index < 18; ++Index)
	{
		Strand->AddInstance(FTransform(FVector::ZeroVector), true);
	}

	// Slime and maggots together: the film thins out in patches so the maggots show
	if (Film != nullptr)
	{
		Film->SetScalarParameterValue(TEXT("Flecken"), 0.7f);
	}
}

float AVaelSchleimgaenger::GetIncomingDamageMultiplier(const FGameplayTagContainer& DamageTags) const
{
	// The maggot armour takes part of every hit while it holds
	const float Base = Super::GetIncomingDamageMultiplier(DamageTags);
	return bMaden && Armour > 0.0f ? Base * (1.0f - UVaelMadenSettings::Get()->HostArmourTakes) : Base;
}

void AVaelSchleimgaenger::OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags)
{
	Super::OnDamageTaken(Damage, DamageTags);
	if (!bMaden || IsDead())
	{
		return;
	}
	const UVaelMadenSettings* Maden = UVaelMadenSettings::Get();
	const float Now = GetWorld()->GetTimeSeconds();
	// Attacked, the maggots ball into a shield: they protect their food
	if (Armour > 0.0f && Now >= ShieldReady)
	{
		ShieldUntil = Now + Maden->ShieldSeconds;
		ShieldReady = ShieldUntil + Maden->ShieldCooldown;
	}
	if (Armour <= 0.0f)
	{
		return;
	}
	// What the armour took off the hit tears maggots away; every share of it lets a heap fall
	const float Takes = Maden->HostArmourTakes;
	const float Taken = Damage * Takes / FMath::Max(1.0f - Takes, 0.05f);
	Armour = FMath::Max(0.0f, Armour - Taken);
	ArmourSinceShed += Taken;
	const float Step = MaxArmour * Maden->ShedEveryShare;
	while (Step > 0.0f && ArmourSinceShed >= Step)
	{
		ArmourSinceShed -= Step;
		ShedMaden(Maden->MaggotsPerShed, false);
	}
}

void AVaelSchleimgaenger::ShedMaden(int32 Count, bool bWashedOff)
{
	// Fewer on the body, the less armour is left
	const int32 Keep = MaxArmour > 0.0f ? FMath::RoundToInt(UVaelMadenSettings::Get()->HostCoatMaggots * Armour / MaxArmour) : 0;
	while (Coat.Num() > Keep)
	{
		if (UStaticMeshComponent* Maggot = Coat.Pop())
		{
			Maggot->DestroyComponent();
		}
	}
	if (!bWashedOff && Count > 0)
	{
		const FVector Out = FVector(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f), 0.0f).GetSafeNormal() * 220.0f;
		const FVector Foot = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		UVaelMaden::SpawnSwarm(GetWorld(), Foot + Out * 0.3f, Count, Out);
	}
	UE_LOG(LogVael, Log, TEXT("Madenwirt '%s': %d maggots %s, armour %.0f of %.0f"), *GetName(), Count, bWashedOff ? TEXT("washed off") : TEXT("fall off"), Armour, MaxArmour);
}

float AVaelSchleimgaenger::GetReachBonus() const
{
	return bMaden && Armour > 0.0f ? UVaelMadenSettings::Get()->HostReachBonus : 0.0f;
}

void AVaelSchleimgaenger::OnAttackLanded(const FVaelNightAttack& Attack)
{
	Super::OnAttackLanded(Attack);
	if (GetReachBonus() > 0.0f && Attack.Reach > 0.0f)
	{
		StrandUntil = GetWorld()->GetTimeSeconds() + 0.45f;
	}
}

void AVaelSchleimgaenger::TickMaden(float DeltaSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();
	// Water is their weakness: wet, the maggots are washed off and the armour is gone
	if (Armour > 0.0f && (UVaelCombatStatics::HasStatus(this, EVaelStatus::Wet) || UVaelTropfseuche::IsWaterAt(GetWorld(), GetActorLocation())))
	{
		Armour = 0.0f;
		ShedMaden(0, true);
	}
	const bool bShield = !IsDead() && Armour > 0.0f && Now < ShieldUntil;
	if (Shield != nullptr && Shield->IsVisible() != bShield)
	{
		Shield->SetVisibility(bShield);
		ShieldBlock->SetCollisionEnabled(bShield ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
	if (bShield)
	{
		// The ball churns
		Shield->SetRelativeRotation(FRotator(0.0f, 0.0f, Now * 40.0f));
	}

	// The strand shoots out of the right hand along the blow and snaps back
	if (Strand != nullptr)
	{
		const bool bStrand = Now < StrandUntil && !IsDead();
		Strand->SetVisibility(bStrand);
		if (bStrand)
		{
			const float Out = FMath::Sin(UE_PI * FMath::Clamp(1.0f - (StrandUntil - Now) / 0.45f, 0.0f, 1.0f));
			const FVector Hand = GetMesh()->GetBoneIndex(TEXT("hand_r")) != INDEX_NONE ? GetMesh()->GetBoneLocation(TEXT("hand_r")) : GetActorLocation();
			const FVector Tip = Hand + GetActorForwardVector() * (UVaelMadenSettings::Get()->HostReachBonus + 60.0f) * Out;
			TArray<FTransform> Links;
			const int32 Count = Strand->GetInstanceCount();
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const float Share = static_cast<float>(Index) / FMath::Max(Count - 1, 1);
				const FVector Place = FMath::Lerp(Hand, Tip, Share) + FVector(0.0f, 0.0f, 6.0f * FMath::Sin(Share * 9.0f + Now * 20.0f));
				Links.Add(FTransform((Tip - Hand).Rotation() + FRotator(0.0f, 40.0f * FMath::Sin(Index * 2.1f), 0.0f), Place, FVector(0.55f)));
			}
			Strand->BatchUpdateInstancesTransforms(0, Links, true, true, true);
		}
	}
}

float AVaelSchleimgaenger::GetOutgoingDamageMultiplier() const
{
	return Super::GetOutgoingDamageMultiplier() * UVaelTropfseucheSettings::Get()->GetStrain(Strain).HostDamage;
}

void AVaelSchleimgaenger::OnPreyHit(AVaelCharacter* Player, const FVaelNightAttack& Attack)
{
	const FVaelSeuchenStamm& Settings = UVaelTropfseucheSettings::Get()->GetStrain(Strain);
	UVaelTropfseuche::Infest(this, Player, Strain);
	// A Madenwirt leaves maggots on whoever it hits
	if (bMaden && Armour > 0.0f)
	{
		UVaelMaden::Infest(this, Player, UVaelMadenSettings::Get()->MaggotsPerBlow);
	}
	if (Settings.HitStatus != EVaelStatus::None && Settings.HitStatusSeconds > 0.0f)
	{
		UVaelCombatStatics::ApplyStatus(this, Player, Settings.HitStatus, Settings.HitStatusSeconds);
	}
}

TArray<FVaelLootEntry> AVaelSchleimgaenger::GetLoot() const
{
	// A body only gives once, not every time the Seuche raises it
	return Rises > 0 ? TArray<FVaelLootEntry>() : Super::GetLoot();
}

void AVaelSchleimgaenger::Die()
{
	const bool bWet = UVaelCombatStatics::HasStatus(this, EVaelStatus::Wet);
	// The maggots don't die with their food: what is left crawls off to the next one
	if (bMaden && Coat.Num() > 0)
	{
		const int32 Left = FMath::Max(1, FMath::RoundToInt(Coat.Num() / 8.0f));
		Armour = 0.0f;
		ShedMaden(bWet ? 0 : Left, bWet);
	}
	Super::Die();

	const UVaelTropfseucheSettings* Settings = UVaelTropfseucheSettings::Get();
	if (Rises >= Settings->MaxRises || bWet || UVaelTropfseuche::IsWaterAt(GetWorld(), GetActorLocation()))
	{
		bWashed = true;
		UE_LOG(LogVael, Log, TEXT("'%s' stays down (%s)"), *GetName(), Rises >= Settings->MaxRises ? TEXT("the Seuche is spent") : TEXT("water"));
		return;
	}
	// The film keeps glowing on the corpse and beats faster until it gets up: a warning to wash it
	bWaitingToRise = true;
	SetLifeSpan(0.0f);
	GetWorldTimerManager().SetTimer(RiseTimer, this, &AVaelSchleimgaenger::Rise, FMath::FRandRange(Settings->RiseDelay.X, Settings->RiseDelay.Y), false);
}

void AVaelSchleimgaenger::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bMaden)
	{
		TickMaden(DeltaSeconds);
	}

	const FVaelSeuchenStamm& Settings = UVaelTropfseucheSettings::Get()->GetStrain(Strain);
	// The light of the heart beats with it, races while the corpse waits to rise and dies out when it is washed
	if (HeartLight != nullptr)
	{
		const float Left = bWaitingToRise ? GetWorldTimerManager().GetTimerRemaining(RiseTimer) : 10.0f;
		const float Period = FMath::Lerp(Settings.Pulse * 0.55f, 0.25f, FMath::Clamp(1.0f - Left / 4.0f, 0.0f, 1.0f));
		HeartBeat += DeltaSeconds / FMath::Max(Period, 0.1f);
		const float Beat = FMath::Pow(0.5f + 0.5f * FMath::Sin(HeartBeat * UE_TWO_PI), 3.0f);
		HeartLight->SetIntensity(6.0f * (0.45f + 0.9f * Beat) * (bWashed ? FilmShown : 1.0f));
	}
	if (Film == nullptr || !IsDead())
	{
		return;
	}
	if (bWaitingToRise)
	{
		// Water reaching the corpse while it waits puts the Seuche out
		if (UVaelTropfseuche::IsWaterAt(GetWorld(), GetActorLocation()))
		{
			bWaitingToRise = false;
			bWashed = true;
			GetWorldTimerManager().ClearTimer(RiseTimer);
			SetLifeSpan(3.0f);
			UE_LOG(LogVael, Log, TEXT("'%s': water washes the Seuche out of the body"), *GetName());
			return;
		}
		const float Left = GetWorldTimerManager().GetTimerRemaining(RiseTimer);
		const float Urge = FMath::Clamp(1.0f - Left / 4.0f, 0.0f, 1.0f);
		Film->SetScalarParameterValue(TEXT("Puls"), FMath::Lerp(Settings.Pulse, 0.35f, Urge));
		Film->SetScalarParameterValue(TEXT("Staerke"), Settings.Glow * 0.1f * (1.0f + 1.5f * Urge));
		// The heart in the ribs races before the body gets up
		if (Heart != nullptr)
		{
			Heart->SetScalarParameterValue(TEXT("Puls"), FMath::Lerp(Settings.Pulse * 0.55f, 0.25f, Urge));
			Heart->SetScalarParameterValue(TEXT("Staerke"), Settings.Glow * (2.0f + 2.0f * Urge));
		}
	}
	else if (bWashed)
	{
		// Washed: the film fades, the slime goes dark, the heart dies out
		FilmShown = FMath::FInterpTo(FilmShown, 0.0f, DeltaSeconds, 1.5f);
		Film->SetScalarParameterValue(TEXT("Sichtbar"), FilmShown);
		for (UMaterialInstanceDynamic* Look : { Slime.Get(), Heart.Get() })
		{
			if (Look != nullptr)
			{
				Look->SetScalarParameterValue(TEXT("Sichtbar"), FilmShown);
			}
		}
	}
}

void AVaelSchleimgaenger::Rise()
{
	bWaitingToRise = false;
	UWorld* World = GetWorld();
	const EVaelSeuchenStamm RiseStrain = Strain;
	const int32 RiseCount = Rises + 1;
	const FVector Ground = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	// The same body as a new host: it lies as it fell and gets up when the living are near
	AVaelCreature* Risen = AVaelCreature::SpawnCreature(World, const_cast<UVaelCreatureData*>(GetData<UVaelCreatureData>()), Ground, GetActorRotation(), nullptr,
		[RiseStrain, RiseCount](AVaelCreature* Creature)
		{
			if (AVaelSchleimgaenger* Host = Cast<AVaelSchleimgaenger>(Creature))
			{
				Host->SetStrain(RiseStrain);
				Host->Rises = RiseCount;
			}
		});
	if (Risen == nullptr)
	{
		bWashed = true;
		SetLifeSpan(3.0f);
		return;
	}
	UE_LOG(LogVael, Log, TEXT("'%s' is raised again by the Seuche (%d)"), *GetName(), RiseCount);
	Destroy();
}

#undef LOCTEXT_NAMESPACE
