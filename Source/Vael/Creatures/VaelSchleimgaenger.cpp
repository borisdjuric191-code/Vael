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
	// The maggot mass engulfs the whole body (night goal 02.12.2026, after Boris' reference picture): a humanoid fighter of worms
	Huelle = NewObject<UVaelMadenHuelle>(this);
	Huelle->RegisterComponent();
	Huelle->Engulf(GetMesh(), 1.0f, GetMaxHealth() * Maden->HostArmourShare);
	// Under the mass the slime of the body barely shows: the maggots rule the look, not the strain colour
	for (UMaterialInstanceDynamic* Look : { Slime.Get(), Heart.Get() })
	{
		if (Look != nullptr)
		{
			Look->SetScalarParameterValue(TEXT("Sichtbar"), 0.12f);
			// and its glow stays buried: only the pale maggots show
			Look->SetScalarParameterValue(TEXT("Staerke"), 0.0f);
		}
	}
	if (HeartLight != nullptr)
	{
		// buried under the mass the heart gives no light: it would paint the pale maggots orange
		HeartLight->SetVisibility(false);
	}

	// The shield: the mass pours out of the chest into a thick churning dome of maggots
	Shield = UVaelMadenHuelle::MakeWorms(this, GetRootComponent(), NAME_None, 0, false);
	if (Shield != nullptr)
	{
		Shield->SetRelativeLocation(FVector(60.0f, 0.0f, 30.0f));
		// dense, several maggots deep, so it reads as one churning mass and not as single worms
		for (int32 Index = 0; Index < 480; ++Index)
		{
			const float Ring = FMath::Sqrt(FMath::FRand()) * 54.0f;
			const float Angle = FMath::FRandRange(0.0f, UE_TWO_PI);
			const FVector Place(18.0f * (1.0f - FMath::Square(Ring / 54.0f)) + FMath::FRandRange(-9.0f, 6.0f), Ring * FMath::Cos(Angle), Ring * FMath::Sin(Angle) * 1.25f);
			const FVector Around = FVector(0.0f, -FMath::Sin(Angle), FMath::Cos(Angle));
			ShieldFull.Add(FTransform(FRotationMatrix::MakeFromXZ(Around.RotateAngleAxis(FMath::FRandRange(-50.0f, 50.0f), FVector::ForwardVector), FVector::ForwardVector).Rotator(),
				Place, FVector(FMath::FRandRange(0.9f, 1.35f))));
		}
		Shield->AddInstances(ShieldFull, false);
		// a solid core fills the dome, so no shot and no eye finds a gap between the maggots
		ShieldCore = UVaelMadenHuelle::MakeCore(this, Shield, false);
		if (ShieldCore != nullptr)
		{
			ShieldCore->SetRelativeLocation(FVector(-2.0f, 0.0f, 0.0f));
			ShieldCore->SetVisibility(false);
		}
		Shield->SetVisibility(false);
		// The shield stops the players' shots (like the tower shield of the Orden): a block shots run into
		ShieldBlock = NewObject<UBoxComponent>(this);
		ShieldBlock->SetupAttachment(Shield);
		ShieldBlock->SetBoxExtent(FVector(16.0f, 60.0f, 72.0f));
		ShieldBlock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ShieldBlock->SetCollisionObjectType(ECC_PhysicsBody);
		ShieldBlock->SetCollisionResponseToAllChannels(ECR_Ignore);
		ShieldBlock->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
		ShieldBlock->SetCanEverAffectNavigation(false);
		ShieldBlock->RegisterComponent();
	}

	// The club: before a blow the maggots well up from below through the body into the arm and ball at the hand; with the
	// blow the mass streams out into a long, heavy club or a stretched fist, filled by a solid shaft and knot
	Strand = UVaelMadenHuelle::MakeWorms(this, GetRootComponent(), NAME_None, 320, true);
	if (Strand != nullptr)
	{
		Strand->SetVisibility(false);
	}
	ClubShaft = UVaelMadenHuelle::MakeCore(this, GetRootComponent(), true);
	ClubKnot = UVaelMadenHuelle::MakeCore(this, GetRootComponent(), true);
	for (UStaticMeshComponent* Core : { ClubShaft.Get(), ClubKnot.Get() })
	{
		if (Core != nullptr)
		{
			Core->SetVisibility(false);
		}
	}
}

float AVaelSchleimgaenger::GetIncomingDamageMultiplier(const FGameplayTagContainer& DamageTags) const
{
	// The mass takes part of every hit while it holds
	const float Base = Super::GetIncomingDamageMultiplier(DamageTags);
	return Huelle != nullptr ? Base * (1.0f - Huelle->GetAbsorbedShare()) : Base;
}

void AVaelSchleimgaenger::OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags)
{
	Super::OnDamageTaken(Damage, DamageTags);
	if (Huelle == nullptr || IsDead())
	{
		return;
	}
	const UVaelMadenSettings* Maden = UVaelMadenSettings::Get();
	const float Now = GetWorld()->GetTimeSeconds();
	// Attacked, the mass bulges into a shield: the maggots protect their food
	if (Huelle->HasArmour() && Now >= ShieldReady)
	{
		ShieldUntil = Now + Maden->ShieldSeconds;
		ShieldReady = ShieldUntil + Maden->ShieldCooldown;
	}
	Huelle->TakeHit(Damage);
}

void AVaelSchleimgaenger::ShedMaden(int32 Count, bool bWashedOff)
{
	if (Huelle != nullptr && bWashedOff)
	{
		Huelle->WashOff();
	}
}

float AVaelSchleimgaenger::GetReachBonus() const
{
	return Huelle != nullptr && Huelle->HasArmour() ? UVaelMadenSettings::Get()->HostReachBonus : 0.0f;
}

void AVaelSchleimgaenger::OnAttackLanded(const FVaelNightAttack& Attack)
{
	Super::OnAttackLanded(Attack);
	if (GetReachBonus() > 0.0f && Attack.Reach > 0.0f)
	{
		StrandUntil = GetWorld()->GetTimeSeconds() + 0.55f;
	}
}

void AVaelSchleimgaenger::TickMaden(float DeltaSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bArmour = Huelle != nullptr && Huelle->HasArmour();
	// Water is their weakness: wet, the mass is washed off and the armour is gone
	if (bArmour && (UVaelCombatStatics::HasStatus(this, EVaelStatus::Wet) || UVaelTropfseuche::IsWaterAt(GetWorld(), GetActorLocation())))
	{
		ShedMaden(0, true);
	}
	const bool bShield = !IsDead() && bArmour && Now < ShieldUntil;
	if (Shield != nullptr && Shield->IsVisible() != bShield)
	{
		Shield->SetVisibility(bShield);
		ShieldBlock->SetCollisionEnabled(bShield ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
		if (ShieldCore != nullptr)
		{
			ShieldCore->SetVisibility(bShield);
		}
	}
	if (bShield)
	{
		// The maggots pour out of the chest into the dome in a quarter second, churn, and flow back in at the end
		const float Swell = FMath::Clamp((Now - (ShieldUntil - UVaelMadenSettings::Get()->ShieldSeconds)) / 0.25f, 0.0f, 1.0f)
			* FMath::Clamp((ShieldUntil - Now) / 0.3f, 0.0f, 1.0f);
		Shield->SetRelativeRotation(FRotator(0.0f, 0.0f, Now * 35.0f));
		const FVector Chest = Huelle->GetHeartLocation() + GetActorForwardVector() * 10.0f;
		UVaelMadenHuelle::Flow(Shield, ShieldFull, Chest, Swell, 18.0f);
		if (ShieldCore != nullptr)
		{
			const float Fill = FMath::Clamp(Swell * 1.3f - 0.2f, 0.02f, 1.0f);
			ShieldCore->SetRelativeScale3D(FVector(0.22f, 0.92f, 1.15f) * Fill);
		}
	}

	// The attack it winds up: until its moment the maggots gather, then the blow streams out
	const FName Clip = IsDead() ? NAME_None : GetCurrentAttackClip();
	float HitTime = 0.0f;
	if (Clip != NAME_None)
	{
		for (const FVaelNightAttack& Attack : GetData<UVaelNightCreatureData>()->Attacks)
		{
			if (Attack.Clip == Clip && Attack.Reach > 0.0f)
			{
				HitTime = Attack.HitTime;
			}
		}
		if (Clip != WindClip || GetAttackTime() < WindTime)
		{
			// a heavy swung club or a straight stretched fist
			bThrust = FMath::RandBool();
		}
	}
	WindClip = Clip;
	WindTime = GetAttackTime();
	const float Wind = bArmour && HitTime > 0.0f && GetAttackTime() < HitTime ? FMath::Clamp(GetAttackTime() / HitTime, 0.0f, 1.0f) : 0.0f;
	if (Huelle != nullptr)
	{
		Huelle->SetGather(Wind);
	}

	if (Strand != nullptr)
	{
		const bool bClub = Now < StrandUntil && !IsDead();
		const bool bShown = (bClub || Wind > 0.0f) && !IsDead();
		Strand->SetVisibility(bShown);
		const FVector Hand = GetMesh()->GetBoneIndex(TEXT("hand_r")) != INDEX_NONE ? GetMesh()->GetBoneLocation(TEXT("hand_r")) : GetActorLocation();
		const int32 Count = Strand->GetInstanceCount();
		TArray<FTransform> Links;
		Links.Reserve(Count);
		FVector ShaftFrom = Hand;
		FVector ShaftTo = Hand;
		float ShaftThick = 0.0f;
		float KnotSize = 0.0f;
		if (bShown && !bClub)
		{
			// Gathering: the maggots well up from below, inside the body, through the heart into the arm and pile up in a
			// growing ball at the hand, one after another
			const FVector Ground = Huelle != nullptr ? Huelle->GetGroundLocation() : GetActorLocation();
			const FVector Core = Huelle != nullptr ? Huelle->GetHeartLocation() : GetActorLocation();
			const float Knot = 8.0f + 20.0f * Wind;
			FRandomStream Random(11);
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const float Moment = Random.FRand();
				const FVector Unit = Random.GetUnitVector();
				const FVector2D Disc = FVector2D(Random.FRandRange(-1.0f, 1.0f), Random.FRandRange(-1.0f, 1.0f)) * 30.0f;
				const float P = FMath::Clamp(Wind * 1.6f - Moment * 0.6f, 0.0f, 1.0f);
				const FVector Feet = Ground + FVector(Disc.X, Disc.Y, 5.0f);
				const FVector Ball = Hand + Unit * Knot * Random.FRandRange(0.45f, 1.0f);
				// along a curve from the feet through the heart to the ball
				const FVector Place = FMath::Lerp(FMath::Lerp(Feet, Core, P), FMath::Lerp(Core, Ball, P), P);
				const FVector Toward = FMath::Lerp(FMath::Lerp(Feet, Core, P + 0.02f), FMath::Lerp(Core, Ball, P + 0.02f), P + 0.02f) - Place;
				Links.Add(FTransform(Toward.IsNearlyZero() ? FRotator::ZeroRotator : Toward.Rotation(), Place + FVector(0.0f, 0.0f, 3.0f * FMath::Sin(Now * 14.0f + Index)),
					FVector(P > 0.0f ? FMath::Lerp(0.5f, 1.0f, P) : 0.0f)));
			}
			KnotSize = Knot * 1.5f * Wind;
			ShaftTo = Hand;
		}
		else if (bClub)
		{
			// The club comes over from the side and smashes down; the fist shoots straight ahead
			const float Share = FMath::Clamp(1.0f - (StrandUntil - Now) / 0.55f, 0.0f, 1.0f);
			const float Out = FMath::Sin(UE_PI * FMath::Min(Share * 1.25f, 1.0f));
			const float Yaw = bThrust ? 0.0f : FMath::Lerp(-80.0f, 35.0f, FMath::InterpEaseInOut(0.0f, 1.0f, Share, 2.0f));
			const float Pitch = bThrust ? -5.0f : FMath::Lerp(35.0f, -25.0f, Share);
			const FVector Along = GetActorRotation().RotateVector(FRotator(Pitch, Yaw, 0.0f).Vector());
			const float Length = (UVaelMadenSettings::Get()->HostReachBonus + 70.0f) * Out;
			const FVector Side = FVector::CrossProduct(Along, FVector::UpVector).GetSafeNormal();
			FRandomStream Random(7);
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const float T = Random.FRand();
				// thin at the wrist, a heavy knot at the end (the fist is a ball, the club a long swelling)
				const float Radius = bThrust ? FMath::Lerp(7.0f, 34.0f, FMath::Pow(T, 4.0f)) : FMath::Lerp(8.0f, 30.0f, FMath::Pow(T, 1.6f));
				const FVector Ring = Side.RotateAngleAxis(Random.FRandRange(0.0f, 360.0f), Along) * Radius * Random.FRandRange(0.75f, 1.0f);
				const FVector Place = Hand + Along * Length * T + Ring + FVector(0.0f, 0.0f, 4.0f * FMath::Sin(Now * 18.0f + Index));
				const FVector Heading = Along.RotateAngleAxis(Random.FRandRange(-35.0f, 35.0f), Side.RotateAngleAxis(Random.FRandRange(0.0f, 360.0f), Along));
				Links.Add(FTransform(Heading.Rotation(), Place, FVector(FMath::Lerp(0.9f, 1.4f, T) * FMath::Max(Out, 0.1f))));
			}
			ShaftFrom = Hand;
			ShaftTo = Hand + Along * Length * (bThrust ? 0.9f : 0.95f);
			ShaftThick = (bThrust ? 10.0f : 16.0f) * Out;
			KnotSize = (bThrust ? 62.0f : 50.0f) * Out;
		}
		if (bShown && Links.Num() == Count)
		{
			Strand->BatchUpdateInstancesTransforms(0, Links, true, true, true);
		}
		// the cores close it: a shaft along the club and the knot at its end (while gathering: the ball at the hand)
		if (ClubShaft != nullptr)
		{
			const float Length = FVector::Dist(ShaftFrom, ShaftTo);
			ClubShaft->SetVisibility(bShown && Length > 5.0f);
			if (Length > 5.0f)
			{
				ClubShaft->SetWorldLocationAndRotation((ShaftFrom + ShaftTo) * 0.5f, (ShaftTo - ShaftFrom).Rotation());
				ClubShaft->SetWorldScale3D(FVector(Length / 100.0f, ShaftThick / 50.0f, ShaftThick / 50.0f));
			}
		}
		if (ClubKnot != nullptr)
		{
			ClubKnot->SetVisibility(bShown && KnotSize > 2.0f);
			ClubKnot->SetWorldLocation(ShaftTo);
			ClubKnot->SetWorldScale3D(FVector(KnotSize / 100.0f));
		}
	}

	if (!IsDead())
	{
		TickSway(DeltaSeconds);
	}
}

void AVaelSchleimgaenger::TickSway(float DeltaSeconds)
{
	// Heavy with the mass it rocks from foot to foot and leans into its steps; every step jolts the mass, which sloshes on
	const FVector Location = GetActorLocation();
	const float Speed = DeltaSeconds > 0.0f ? FVector::Dist2D(Location, SwayLast) / DeltaSeconds : 0.0f;
	SwayLast = Location;
	Walk = FMath::FInterpTo(Walk, FMath::Clamp(Speed / 160.0f, 0.0f, 1.0f), DeltaSeconds, 5.0f);
	const float Before = FMath::Sin(StepPhase);
	StepPhase += DeltaSeconds * FMath::Max(Speed, 0.0f) / 75.0f * UE_PI;
	const float After = FMath::Sin(StepPhase);
	const float Now = GetWorld()->GetTimeSeconds();
	const float Roll = 7.5f * After * Walk + 1.8f * FMath::Sin(Now * 1.1f);
	const float Lean = 5.0f * Walk * (0.6f + 0.4f * FMath::Cos(2.0f * StepPhase)) + 1.2f * FMath::Sin(Now * 0.8f + 1.0f);
	GetMesh()->SetRelativeRotation(FRotator(-Lean, 0.0f, Roll));
	if (Huelle != nullptr && Walk > 0.1f && FMath::Sign(Before) != FMath::Sign(After))
	{
		// the foot comes down: the mass is thrown to the other side and down
		Huelle->Jolt(GetActorRightVector() * (After > 0.0f ? 110.0f : -110.0f) * Walk + FVector(0.0f, 0.0f, -140.0f * Walk));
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
	if (Huelle != nullptr && Huelle->HasArmour())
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
	if (Huelle != nullptr)
	{
		if (bWet)
		{
			Huelle->WashOff();
		}
		Huelle->ReleaseOnDeath();
	}
	// it stops rocking when it falls
	if (bMaden)
	{
		GetMesh()->SetRelativeRotation(FRotator::ZeroRotator);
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
		HeartLight->SetIntensity((Huelle != nullptr ? 1.2f : 6.0f) * (0.45f + 0.9f * Beat) * (bWashed ? FilmShown : 1.0f));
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
