// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelSturmTier.h"
#include "Components/SkeletalMeshComponent.h"
#include "Creatures/VaelWolkenwolle.h"

#define LOCTEXT_NAMESPACE "VaelSturmTier"

namespace
{
	FVaelNightAttack MakeSturmAttack(FName Clip, FVector2D Range, float HitTime, float Reach, float HitRadius, float Damage, float Cooldown,
		float Lunge, EVaelElement Element, float Stun = 0.0f)
	{
		FVaelNightAttack Attack;
		Attack.Clip = Clip;
		Attack.Range = Range;
		Attack.HitTime = HitTime;
		Attack.Reach = Reach;
		Attack.HitRadius = HitRadius;
		Attack.Damage = Damage;
		Attack.Cooldown = Cooldown;
		Attack.Lunge = Lunge;
		Attack.Element = Element;
		Attack.StunSeconds = Stun;
		return Attack;
	}

	// The two base attacks of tier_clips.py: Angriff (crouch and lunge, hits at 0.72 of 1.3 s) and Stampfen (rears up,
	// the front hooves come down at 0.86 of 1.5 s: a ring around it)
	FVaelNightAttack Lunge(float Damage, float Reach, float Radius, float LungeCm, EVaelElement Element, float Cooldown = 3.0f)
	{
		return MakeSturmAttack(TEXT("Angriff"), FVector2D(0.0f, Reach + LungeCm), 0.94f, Reach, Radius, Damage, Cooldown, LungeCm, Element);
	}

	FVaelNightAttack Stomp(float Damage, float Radius, EVaelElement Element, float Cooldown = 7.0f, float Stun = 0.0f)
	{
		return MakeSturmAttack(TEXT("Stampfen"), FVector2D(0.0f, Radius * 0.8f), 1.29f, 0.0f, Radius, Damage, Cooldown, 0.0f, Element, Stun);
	}
}

UVaelSturmTierData::UVaelSturmTierData()
{
	CreatureClass = AVaelSturmTier::StaticClass();
	AssetRegion = TEXT("Sturmzinnen");
	DayAwareness = 1.0f;
	NightAwareness = 1.1f;
	AggroRange = 1600.0f;
	TurnRate = 200.0f;
	AttackPause = 1.0f;
	SizeRange = FVector2D(0.92f, 1.06f);
	IdleClip = TEXT("Stehen_Idle");
	MoveClip = TEXT("Rennen");
	// From afar and on its way home it walks, near its prey it runs
	WalkClip = TEXT("Gehen");
	WalkDistance = 900.0f;
	WalkSpeed = 110.0f;
	HitClip = TEXT("Treffer");
	DeathClip = TEXT("Tod");
	LookBone = TEXT("kopf");
	LookMaxYaw = 45.0f;
	BreathBone = TEXT("ruecken_2");
	BreathSwell = 0.02f;
	SwayBones = { TEXT("schwanz_3"), TEXT("schwanz_4") };
	SwayAngle = 4.0f;
}

UVaelDonnerbockData::UVaelDonnerbockData()
{
	DisplayName = LOCTEXT("Donnerbock", "Donnerbock");
	KindId = TEXT("Donnerbock");
	CompendiumId = KindId;
	AssetName = TEXT("Donnerbock");
	// The blacksmith ram: heavy, charges hard, the stomp rings out around it (metal melting comes later)
	MaxHealth = 170.0f;
	MoveSpeed = 520.0f;
	MoveClipSpeed = 420.0f;
	WalkClipSpeed = 110.0f;
	CollisionRadius = 60.0f;
	CollisionHalfHeight = 95.0f;
	KeepDistance = 380.0f;
	KnockbackMultiplier = 0.4f;
	Attacks.Add(Lunge(20.0f, 120.0f, 140.0f, 320.0f, EVaelElement::Earth));
	Attacks.Add(Stomp(14.0f, 380.0f, EVaelElement::Air));
	ElementMultipliers.Add(EVaelElement::Water, 1.3f);
}

UVaelGrollhetzerData::UVaelGrollhetzerData()
{
	DisplayName = LOCTEXT("Grollhetzer", "Grollhetzer");
	KindId = TEXT("Grollhetzer");
	CompendiumId = KindId;
	AssetName = TEXT("Grollhetzer");
	// Pack runner of cloud wool: fast, light, leaps in. Its wool is living cloud on the bones (Boris 2026-12-03): every
	// leap and every hit tears puffs off, they shoot into the sky and gather above it into a thundercloud
	Wolle = { { TEXT("becken"), 26.0f }, { TEXT("ruecken_1"), 28.0f }, { TEXT("ruecken_2"), 30.0f }, { TEXT("ruecken_3"), 30.0f },
		{ TEXT("hals_1"), 20.0f }, { TEXT("hals_2"), 16.0f }, { TEXT("oberschenkel_l"), 16.0f }, { TEXT("oberschenkel_r"), 16.0f },
		{ TEXT("schulterblatt_l"), 14.0f }, { TEXT("schulterblatt_r"), 14.0f }, { TEXT("schwanz_1"), 10.0f } };
	WollPuff = 24.0f;
	MaxHealth = 55.0f;
	MoveSpeed = 620.0f;
	MoveClipSpeed = 480.0f;
	WalkClipSpeed = 80.0f;
	CollisionRadius = 40.0f;
	CollisionHalfHeight = 65.0f;
	KeepDistance = 300.0f;
	KnockbackMultiplier = 1.4f;
	Attacks.Add(Lunge(9.0f, 90.0f, 110.0f, 380.0f, EVaelElement::Air, 2.4f));
	ElementMultipliers.Add(EVaelElement::Fire, 1.3f);
}

UVaelDonnerwieselData::UVaelDonnerwieselData()
{
	DisplayName = LOCTEXT("Donnerwiesel", "Donnerwiesel");
	KindId = TEXT("Donnerwiesel");
	CompendiumId = KindId;
	AssetName = TEXT("Donnerwiesel");
	// Hunts in threes, quick bites; earth grounds it
	MaxHealth = 45.0f;
	MoveSpeed = 650.0f;
	MoveClipSpeed = 420.0f;
	WalkClipSpeed = 70.0f;
	CollisionRadius = 34.0f;
	CollisionHalfHeight = 50.0f;
	KeepDistance = 320.0f;
	KnockbackMultiplier = 1.5f;
	Attacks.Add(Lunge(8.0f, 80.0f, 100.0f, 300.0f, EVaelElement::Air, 2.2f));
	ElementMultipliers.Add(EVaelElement::Earth, 1.5f);
}

UVaelGrabhirschData::UVaelGrabhirschData()
{
	DisplayName = LOCTEXT("Grabhirsch", "Grabhirsch");
	KindId = TEXT("Grabhirsch");
	CompendiumId = KindId;
	AssetName = TEXT("Grabhirsch");
	// Blind, hunts by sound: lowers its blood antler and charges; the stamp breaks into a whiteout
	MaxHealth = 190.0f;
	MoveSpeed = 470.0f;
	MoveClipSpeed = 520.0f;
	WalkClipSpeed = 140.0f;
	CollisionRadius = 70.0f;
	CollisionHalfHeight = 140.0f;
	KeepDistance = 420.0f;
	KnockbackMultiplier = 0.5f;
	Attacks.Add(Lunge(20.0f, 160.0f, 160.0f, 360.0f, EVaelElement::Water));
	Attacks.Add(Stomp(8.0f, 420.0f, EVaelElement::Water, 8.0f, 0.6f));
	ElementMultipliers.Add(EVaelElement::Fire, 1.5f);
}

UVaelMnemothData::UVaelMnemothData()
{
	DisplayName = LOCTEXT("Mnemoth", "Mnemoth");
	KindId = TEXT("Mnemoth");
	CompendiumId = KindId;
	AssetName = TEXT("Mnemoth");
	// Elite: a living grimoire of a mammoth. Tusk swing and a stomp that throws the ground up (spell mirroring later)
	MaxHealth = 900.0f;
	MoveSpeed = 280.0f;
	MoveClipSpeed = 520.0f;
	WalkClipSpeed = 160.0f;
	CollisionRadius = 160.0f;
	CollisionHalfHeight = 250.0f;
	KeepDistance = 380.0f;
	KnockbackMultiplier = 0.05f;
	AggroRange = 2000.0f;
	TurnRate = 70.0f;
	Attacks.Add(Lunge(35.0f, 260.0f, 240.0f, 200.0f, EVaelElement::Earth, 4.0f));
	Attacks.Add(Stomp(25.0f, 560.0f, EVaelElement::Earth, 9.0f, 0.8f));
	ElementMultipliers.Add(EVaelElement::Fire, 1.25f);
}

UVaelSchleiermahrData::UVaelSchleiermahrData()
{
	DisplayName = LOCTEXT("Schleiermahr", "Schleiermahr");
	KindId = TEXT("Schleiermahr");
	CompendiumId = KindId;
	AssetName = TEXT("Schleiermahr");
	// Elite: the nightmare horse under its veil. Rears and comes down, the veil smothers (the veil throw comes later)
	MaxHealth = 520.0f;
	MoveSpeed = 540.0f;
	MoveClipSpeed = 640.0f;
	WalkClipSpeed = 150.0f;
	CollisionRadius = 80.0f;
	CollisionHalfHeight = 150.0f;
	KeepDistance = 380.0f;
	KnockbackMultiplier = 0.3f;
	AggroRange = 1900.0f;
	Attacks.Add(Lunge(22.0f, 170.0f, 160.0f, 340.0f, EVaelElement::Water));
	Attacks.Add(Stomp(15.0f, 420.0f, EVaelElement::Water, 7.0f, 1.2f));
	ElementMultipliers.Add(EVaelElement::Fire, 1.4f);
}

UVaelSturmTesttierData::UVaelSturmTesttierData()
{
	DisplayName = LOCTEXT("Testtier", "Testtier (Sturmzinnen-Werkzeug)");
	KindId = TEXT("Sturm_Testtier");
	CompendiumId = NAME_None;
	AssetName = TEXT("Testtier");
	MaxHealth = 80.0f;
	MoveSpeed = 420.0f;
	MoveClipSpeed = 380.0f;
	WalkClipSpeed = 70.0f;
	CollisionRadius = 40.0f;
	CollisionHalfHeight = 65.0f;
	Attacks.Add(Lunge(10.0f, 90.0f, 110.0f, 280.0f, EVaelElement::Earth));
	Attacks.Add(Stomp(8.0f, 300.0f, EVaelElement::Earth));
	// the test animal wears the Grollhetzer's wool, so the wool can be seen before the Grollhetzer model is in
	Wolle = GetDefault<UVaelGrollhetzerData>()->Wolle;
	WollPuff = 24.0f;
}

AVaelSturmTier::AVaelSturmTier()
{
}

TSubclassOf<UVaelCreatureData> AVaelSturmTier::GetDefaultDataClass() const
{
	return UVaelSturmTierData::StaticClass();
}

const UVaelSturmTierData* AVaelSturmTier::GetSturmData() const
{
	return Cast<UVaelSturmTierData>(GetCreatureData());
}

float AVaelSturmTier::GetWool() const
{
	return Wool != nullptr ? Wool->GetWool() : 1.0f;
}

void AVaelSturmTier::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TickWool();
}

void AVaelSturmTier::TickWool()
{
	const UVaelSturmTierData* Data = GetSturmData();
	if (Data == nullptr || Data->Wolle.Num() == 0)
	{
		return;
	}
	// The wool is laid once the model is there (it loads after the actor)
	if (Wool == nullptr && !bWoolTried && GetMesh()->GetSkeletalMeshAsset() != nullptr && GetMesh()->GetNumBones() > 0)
	{
		bWoolTried = true;
		Wool = NewObject<UVaelWolkenwolleComponent>(this);
		Wool->SetupAttachment(RootComponent);
		Wool->RegisterComponent();
		TArray<UVaelWolkenwolleComponent::FWollKnochen> Knochen;
		for (const TPair<FName, float>& Pair : Data->Wolle)
		{
			UVaelWolkenwolleComponent::FWollKnochen& K = Knochen.AddDefaulted_GetRef();
			K.Bone = Pair.Key;
			K.Radius = Pair.Value;
			K.PuffSize = Data->WollPuff;
			// about one puff per hand's width of body around the bone
			K.Puffs = FMath::Clamp(FMath::RoundToInt(Pair.Value / 2.5f), 3, 14);
		}
		Wool->Init(GetMesh(), Knochen, Data->WollFarbe);
	}
	if (Wool == nullptr)
	{
		return;
	}
	// A leap tears wool off: the moment an attack begins
	const FName Clip = GetCurrentAttackClip();
	if (Clip != LastAttackClip && !Clip.IsNone())
	{
		Wool->Shed(Data->WollSprung, GetVelocity());
	}
	LastAttackClip = Clip;
}

void AVaelSturmTier::OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags)
{
	Super::OnDamageTaken(Damage, DamageTags);
	const UVaelSturmTierData* Data = GetSturmData();
	if (Wool != nullptr && Data != nullptr)
	{
		Wool->Shed(Data->WollTreffer);
	}
}

void AVaelSturmTier::Die()
{
	if (Wool != nullptr)
	{
		Wool->ReleaseAll();
	}
	Super::Die();
}

namespace VaelSturmTier
{
	TArray<UVaelSturmTierData*> AllData()
	{
		return {
			GetMutableDefault<UVaelDonnerbockData>(), GetMutableDefault<UVaelGrollhetzerData>(), GetMutableDefault<UVaelDonnerwieselData>(),
			GetMutableDefault<UVaelGrabhirschData>(), GetMutableDefault<UVaelMnemothData>(), GetMutableDefault<UVaelSchleiermahrData>() };
	}

	UVaelSturmTierData* DataFromName(const FString& Name)
	{
		const FString Lower = Name.ToLower();
		if (Lower.StartsWith(TEXT("test")))
		{
			return GetMutableDefault<UVaelSturmTesttierData>();
		}
		for (UVaelSturmTierData* Data : AllData())
		{
			if (!Lower.IsEmpty() && Data->AssetName.ToLower().StartsWith(Lower))
			{
				return Data;
			}
		}
		return nullptr;
	}
}

#undef LOCTEXT_NAMESPACE
