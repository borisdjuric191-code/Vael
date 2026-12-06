// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelSturmTier.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Creatures/VaelWolkenwolle.h"
#include "Combat/VaelCombatStatics.h"
#include "Components/CapsuleComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"
#include "Magic/VaelDebrisBurst.h"
#include "Magic/VaelGroundArea.h"
#include "Magic/VaelIceShards.h"
#include "Magic/VaelLightningBolt.h"
#include "Player/VaelCharacter.h"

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
	CreatureClass = AVaelDonnerbock::StaticClass();
	DisplayName = LOCTEXT("Donnerbock", "Donnerbock");
	KindId = TEXT("Donnerbock");
	CompendiumId = KindId;
	AssetName = TEXT("Donnerbock");
	// The blacksmith ram: heavy, charges hard, the stomp rings out around it (metal melting comes later)
	MaxHealth = 170.0f;
	MoveSpeed = 520.0f;
	// ground speed of the baked clips (stride / stance time, leg height 0.84 m): run 3.76 m/s, walk 0.62 m/s
	MoveClipSpeed = 376.0f;
	WalkClipSpeed = 62.0f;
	CollisionRadius = 60.0f;
	CollisionHalfHeight = 95.0f;
	// a goat's short tail: two bones
	SwayBones = { TEXT("schwanz_1"), TEXT("schwanz_2") };
	KeepDistance = 380.0f;
	KnockbackMultiplier = 0.4f;
	Attacks.Add(Lunge(20.0f, 120.0f, 140.0f, 320.0f, EVaelElement::Earth));
	Attacks.Add(Stomp(14.0f, 380.0f, EVaelElement::Air));
	ElementMultipliers.Add(EVaelElement::Water, 1.3f);
	// The blacksmith: the stomp's ring melts metal into glowing puddles, the red seams of its armour flare as it rears
	Kraft = EVaelSturmKraft::Schmiedstampfen;
	GlowRest = 0.15f;
	GlowPulse = 0.1f;
	GlowAttack = 1.2f;
	// Its own ways (Boris 2026-12-03): the forge in it steams and shimmers, the seams go red, the back spikes ring;
	// now and then it shudders all over (Beben) and the spikes rattle hard
	bSchmiede = true;
	Eigenheiten = { TEXT("Beben") };
	EigenheitPause = FVector2D(7.0f, 14.0f);
}

UVaelGrollhetzerData::UVaelGrollhetzerData()
{
	CreatureClass = AVaelGrollhetzer::StaticClass();
	DisplayName = LOCTEXT("Grollhetzer", "Grollhetzer");
	KindId = TEXT("Grollhetzer");
	CompendiumId = KindId;
	AssetName = TEXT("Grollhetzer");
	// its bare bones glow turquoise (material Key1), brighter as it leaps
	GlowPulse = 0.2f;
	GlowPeriod = 2.2f;
	GlowAttack = 0.8f;
	// Pack runner of cloud wool: fast, light, leaps in. Its wool is living cloud on the bones (Boris 2026-12-03): every
	// leap and every hit tears puffs off, they shoot into the sky and gather above it into a thundercloud
	Wolle = { { TEXT("becken"), 26.0f }, { TEXT("ruecken_1"), 28.0f }, { TEXT("ruecken_2"), 30.0f }, { TEXT("ruecken_3"), 30.0f },
		{ TEXT("hals_1"), 20.0f }, { TEXT("hals_2"), 16.0f }, { TEXT("oberschenkel_l"), 16.0f }, { TEXT("oberschenkel_r"), 16.0f },
		{ TEXT("schulterblatt_l"), 14.0f }, { TEXT("schulterblatt_r"), 14.0f }, { TEXT("schwanz_1"), 10.0f } };
	WollPuff = 24.0f;
	// Its leaps fling wool up into the thundercloud, which strikes down once it is thick
	Kraft = EVaelSturmKraft::Wolkensprung;
	MaxHealth = 55.0f;
	MoveSpeed = 620.0f;
	// ground speed of the baked clips (leg height 0.69 m): kangaroo bounds 3.13 m/s, hopping 0.64 m/s
	MoveClipSpeed = 313.0f;
	WalkClipSpeed = 64.0f;
	// Its own ways (Boris 2026-12-03): hops like a hare and bounds like a kangaroo (tier_clips.py), flicks its ears,
	// wags its tail, sits up on its hind legs to look round and scratches itself; the wool trails its bones
	TwitchBones = { TEXT("ohren") };
	SwayBones = { TEXT("schwanz_1"), TEXT("schwanz_2"), TEXT("schwanz_3") };
	SwayAngle = 7.0f;
	Eigenheiten = { TEXT("Aufrichten"), TEXT("Kratzen") };
	EigenheitPause = FVector2D(5.0f, 11.0f);
	Schwapp = 0.5f;
	Wind = 0.6f;
	WindLauf = 1.5f;
	CollisionRadius = 40.0f;
	CollisionHalfHeight = 65.0f;
	KeepDistance = 300.0f;
	KnockbackMultiplier = 1.4f;
	Attacks.Add(Lunge(9.0f, 90.0f, 110.0f, 380.0f, EVaelElement::Air, 2.4f));
	ElementMultipliers.Add(EVaelElement::Fire, 1.3f);
}

UVaelDonnerwieselData::UVaelDonnerwieselData()
{
	CreatureClass = AVaelDonnerwiesel::StaticClass();
	DisplayName = LOCTEXT("Donnerwiesel", "Donnerwiesel");
	KindId = TEXT("Donnerwiesel");
	CompendiumId = KindId;
	AssetName = TEXT("Donnerwiesel");
	// Hunts in threes, quick bites; earth grounds it
	MaxHealth = 45.0f;
	MoveSpeed = 650.0f;
	// ground speed of the baked clips (leg height 0.31 m): gallop 1.39 m/s, walk 0.22 m/s; it runs its clip fast
	MoveClipSpeed = 139.0f;
	WalkClipSpeed = 22.0f;
	CollisionRadius = 34.0f;
	CollisionHalfHeight = 50.0f;
	KeepDistance = 320.0f;
	KnockbackMultiplier = 1.5f;
	Attacks.Add(Lunge(8.0f, 80.0f, 100.0f, 300.0f, EVaelElement::Air, 2.2f));
	ElementMultipliers.Add(EVaelElement::Earth, 1.5f);
	// Three of them close a lightning triangle round their prey
	Kraft = EVaelSturmKraft::Blitzdreieck;
	GlowRest = 0.1f;
	GlowPulse = 0.25f;
	GlowPeriod = 1.4f;
	GlowAttack = 1.5f;
	// Its own ways (Boris 2026-12-03): its long tail swishes to and fro; now and then it leaps up, rolls itself into a
	// ball in the air (sparks jumping between its fur and the spikes of its back) and opens again as it lands
	SwayBones = { TEXT("schwanz_2"), TEXT("schwanz_3"), TEXT("schwanz_4") };
	SwayAngle = 9.0f;
	// at rest it is never still (tier_clips.py idle_lebhaft): the tail swishes, it sniffs, looks left and right; and
	// often it puts its nose to the ground or stands up on its hind legs to keep watch
	Eigenheiten = { TEXT("Rolle"), TEXT("Schnuppern"), TEXT("Schnuppern"), TEXT("Maennchen"), TEXT("Maennchen") };
	EigenheitPause = FVector2D(2.5f, 6.0f);
	FunkenClip = TEXT("Rolle");
	// restless: short pauses
	StreifRadius = 900.0f;
	StreifPause = FVector2D(3.0f, 8.0f);
}

UVaelGrabhirschData::UVaelGrabhirschData()
{
	CreatureClass = AVaelGrabhirsch::StaticClass();
	DisplayName = LOCTEXT("Grabhirsch", "Grabhirsch");
	KindId = TEXT("Grabhirsch");
	CompendiumId = KindId;
	AssetName = TEXT("Grabhirsch");
	// the blood antler darkly flares red as it lowers it to charge
	GlowAttack = 2.0f;
	// Blind, hunts by sound: lowers its blood antler and charges; the stamp breaks into a whiteout
	MaxHealth = 190.0f;
	MoveSpeed = 470.0f;
	// ground speed of the baked clips (leg height 1.25 m): gallop 5.6 m/s, walk 0.77 m/s
	MoveClipSpeed = 560.0f;
	WalkClipSpeed = 77.0f;
	SwayBones = { TEXT("schwanz_1"), TEXT("schwanz_2") };
	CollisionRadius = 70.0f;
	CollisionHalfHeight = 140.0f;
	KeepDistance = 420.0f;
	KnockbackMultiplier = 0.5f;
	Attacks.Add(Lunge(20.0f, 160.0f, 160.0f, 360.0f, EVaelElement::Water));
	Attacks.Add(Stomp(8.0f, 420.0f, EVaelElement::Water, 8.0f, 0.6f));
	ElementMultipliers.Add(EVaelElement::Fire, 1.5f);
	// It shakes its whole body: fine ice needles fly out all round and cut
	Kraft = EVaelSturmKraft::Nadelschauer;
}

UVaelMnemothData::UVaelMnemothData()
{
	CreatureClass = AVaelMnemoth::StaticClass();
	DisplayName = LOCTEXT("Mnemoth", "Mnemoth");
	KindId = TEXT("Mnemoth");
	CompendiumId = KindId;
	AssetName = TEXT("Mnemoth");
	// the tusk bands glow like runes, slowly breathing, bright when it swings
	GlowPulse = 0.3f;
	GlowPeriod = 4.0f;
	GlowAttack = 1.0f;
	// Elite: a living grimoire of a mammoth. Tusk swing and a stomp that throws the ground up (spell mirroring later)
	MaxHealth = 900.0f;
	MoveSpeed = 280.0f;
	// ground speed of the baked clips (leg height 2.3 m): trot 3.45 m/s, walk 1.04 m/s
	MoveClipSpeed = 345.0f;
	WalkClipSpeed = 104.0f;
	SwayBones = { TEXT("schwanz_2"), TEXT("schwanz_3"), TEXT("ruessel_4"), TEXT("ruessel_5") };
	CollisionRadius = 160.0f;
	CollisionHalfHeight = 250.0f;
	KeepDistance = 380.0f;
	KnockbackMultiplier = 0.05f;
	AggroRange = 2000.0f;
	TurnRate = 70.0f;
	Attacks.Add(Lunge(35.0f, 260.0f, 240.0f, 200.0f, EVaelElement::Earth, 4.0f));
	Attacks.Add(Stomp(25.0f, 560.0f, EVaelElement::Earth, 9.0f, 0.8f));
	ElementMultipliers.Add(EVaelElement::Fire, 1.25f);
	// Its own ways (Boris 2026-12-03): it walks massively, the ground shakes under every step; its braids and hair
	// swing (vertex colour R of tier_bewegung.py), the trunk sways; it raises its trunk and trumpets. It remembers
	// the spells it sees and cuts their signs into its tusks in their element's colour
	Eigenheiten = { TEXT("Trompeten") };
	EigenheitPause = FVector2D(9.0f, 18.0f);
	Schwapp = 1.6f;
	SchwappFeder = 22.0f;
	SchwappDaempfung = 3.2f;
	Wind = 1.0f;
	WindLauf = 2.0f;
	TrittBeben = 0.3f;
	// the old one wanders wide and slow
	StreifRadius = 1800.0f;
	StreifPause = FVector2D(10.0f, 20.0f);
	TrittWeite = 1800.0f;
	bZeichenGedaechtnis = true;
}

UVaelSchleiermahrData::UVaelSchleiermahrData()
{
	CreatureClass = AVaelSchleiermahr::StaticClass();
	DisplayName = LOCTEXT("Schleiermahr", "Schleiermahr");
	KindId = TEXT("Schleiermahr");
	CompendiumId = KindId;
	AssetName = TEXT("Schleiermahr");
	// the pink eyes under the veil pulse, and blaze when it rears
	GlowPulse = 0.4f;
	GlowPeriod = 2.5f;
	GlowAttack = 1.0f;
	// Elite: the nightmare horse under its veil. Rears and comes down, the veil smothers (the veil throw comes later)
	MaxHealth = 520.0f;
	MoveSpeed = 540.0f;
	// ground speed of the baked clips (leg height 1.52 m): gallop 6.8 m/s, elegant walk 0.9 m/s
	MoveClipSpeed = 683.0f;
	WalkClipSpeed = 90.0f;
	// Its own ways (Boris 2026-12-03): an elegant horse's walk with its wings folded; it rears up on its hind legs
	// pawing the air (Steigen), spreads its wings wide and folds them again; the veil flows in the wind
	Eigenheiten = { TEXT("Steigen"), TEXT("Fluegel_Strecken") };
	EigenheitPause = FVector2D(7.0f, 14.0f);
	Schwapp = 0.8f;
	SchwappFeder = 30.0f;
	SchwappDaempfung = 3.5f;
	Wind = 2.5f;
	WindLauf = 5.0f;
	CollisionRadius = 80.0f;
	CollisionHalfHeight = 150.0f;
	KeepDistance = 380.0f;
	KnockbackMultiplier = 0.3f;
	AggroRange = 1900.0f;
	Attacks.Add(Lunge(22.0f, 170.0f, 160.0f, 340.0f, EVaelElement::Water));
	Attacks.Add(Stomp(15.0f, 420.0f, EVaelElement::Water, 7.0f, 1.2f));
	ElementMultipliers.Add(EVaelElement::Fire, 1.4f);
}

UVaelScherbenuhuData::UVaelScherbenuhuData()
{
	CreatureClass = AVaelScherbenuhu::StaticClass();
	DisplayName = LOCTEXT("Scherbenuhu", "Scherbenuhu");
	KindId = TEXT("Scherbenuhu");
	CompendiumId = KindId;
	AssetName = TEXT("Scherbenuhu");
	// The prism owl flies the Kahlschwinge way: sits still until prey comes near, then hangs in the air on beating
	// wings, swoops with the talons and calls (the call later becomes the sound blade, prisms flying into the aurora)
	MaxHealth = 70.0f;
	MoveSpeed = 560.0f;
	// Flug_Vor flies in place: no stride to match, the speed at which it looks right
	MoveClipSpeed = 520.0f;
	CollisionRadius = 40.0f;
	CollisionHalfHeight = 45.0f;
	// the clips lift the body 0.45 m; the flight adds this on top
	FlightHeight = 60.0f;
	IdleClip = TEXT("Fliegen");
	MoveClip = TEXT("Flug_Vor");
	WalkClip = NAME_None;
	LurkClip = TEXT("Stehen_Idle");
	WakeRange = 900.0f;
	KeepDistance = 360.0f;
	KnockbackMultiplier = 1.2f;
	LookMaxYaw = 70.0f;
	BreathBone = TEXT("ruecken_1");
	SwayBones = { TEXT("schwanz_2"), TEXT("schwanz_3") };
	// swoop with the talons: down out of the air at 0.62 s
	Attacks.Add(MakeSturmAttack(TEXT("Angriff"), FVector2D(0.0f, 450.0f), 0.62f, 60.0f, 120.0f, 10.0f, 3.0f, 300.0f, EVaelElement::Water));
	// the call: a ring of cold sound round it, stuns briefly; it stays up there
	FVaelNightAttack Ruf = MakeSturmAttack(TEXT("Rufen"), FVector2D(150.0f, 650.0f), 0.6f, 0.0f, 550.0f, 6.0f, 9.0f, 0.0f, EVaelElement::Water, 0.6f);
	Ruf.bStayHigh = true;
	Attacks.Add(Ruf);
	// Polarlicht (Boris 2026-12-03): it sweeps from where it is over its prey and on, calling; behind it an aurora
	// curtain falls along its way, a wall gently bent; cold burns and slows whoever touches it
	FVaelNightAttack Licht = MakeSturmAttack(TEXT("Polarlicht"), FVector2D(0.0f, 1100.0f), 1.35f, 0.0f, -1000.0f, 0.0f, 12.0f, 0.0f, EVaelElement::Water);
	// (the blow itself hits nobody: HitRadius below zero; the curtain burns, OnAttackLanded)
	Licht.bStayHigh = true;
	// whenever it is ready it sweeps, even from close by: else its swoop always won and the curtain never came
	Licht.bFirstWhenReady = true;
	Attacks.Add(Licht);
	Kraft = EVaelSturmKraft::Polarlicht;
	// Its own ways while it sits waiting: turns its head far round and to the side the way owls do, lifts a wing and
	// preens inside it with its beak
	Eigenheiten = { TEXT("Kopfdrehen"), TEXT("Putzen_L"), TEXT("Putzen_R") };
	EigenheitPause = FVector2D(4.0f, 9.0f);
	// it waits on its perch for prey to come near
	StreifRadius = 0.0f;
	ElementMultipliers.Add(EVaelElement::Fire, 1.3f);
	ElementMultipliers.Add(EVaelElement::Air, 1.2f);
	// its prisms carry an aurora (material M_Sturm_Kreatur): A green and blue, every third one B pink, gold and white
	VarianteBChance = 0.35f;
	VarianteBLeucht = FLinearColor(1.8f, 0.45f, 0.9f);
	VarianteBLeuchtB = FLinearColor(1.9f, 1.4f, 0.5f);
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

namespace
{
	// Lets the Testtier try a power before the real models are in: 1 Schmiedstampfen, 2 Blitzdreieck, 3 Nadelschauer
	TAutoConsoleVariable<int32> CVarSturmTestKraft(TEXT("vael.SturmTestKraft"), 0, TEXT("Power of the Sturmzinnen Testtier: 0 none, 1 Schmiedstampfen, 2 Blitzdreieck, 3 Nadelschauer, 4 Wolkensprung"));
}

AVaelSturmTier::AVaelSturmTier()
{
}

EVaelSturmKraft AVaelSturmTier::GetKraft() const
{
	const UVaelSturmTierData* Data = GetSturmData();
	if (Data == nullptr)
	{
		return EVaelSturmKraft::None;
	}
	if (Data->IsA<UVaelSturmTesttierData>())
	{
		return static_cast<EVaelSturmKraft>(FMath::Clamp(CVarSturmTestKraft.GetValueOnGameThread(), 0, 4));
	}
	return Data->Kraft;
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
	TickVariante();
	TickDreieck(DeltaSeconds);
	TickWolke(DeltaSeconds);
	TickEigenart(DeltaSeconds);
}

void AVaelSturmTier::TickVariante()
{
	if (bVarianteGewaehlt)
	{
		return;
	}
	const UVaelSturmTierData* Data = GetSturmData();
	if (Data == nullptr || Data->VarianteBChance <= 0.0f)
	{
		bVarianteGewaehlt = true;
		return;
	}
	// the materials become dynamic once the model is on: wait for that, then choose once
	if (GetMesh()->GetNumMaterials() == 0 || Cast<UMaterialInstanceDynamic>(GetMesh()->GetMaterial(0)) == nullptr)
	{
		return;
	}
	bVarianteGewaehlt = true;
	if (FMath::FRand() >= Data->VarianteBChance)
	{
		return;
	}
	bAuroraB = true;
	for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
	{
		if (UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(GetMesh()->GetMaterial(Slot)))
		{
			if (!Data->VarianteBLeucht.Equals(FLinearColor::Black) || !Data->VarianteBLeuchtB.Equals(FLinearColor::Black))
			{
				Material->SetVectorParameterValue(TEXT("Key2Leucht"), Data->VarianteBLeucht);
				Material->SetVectorParameterValue(TEXT("Key2LeuchtB"), Data->VarianteBLeuchtB);
			}
			if (Data->VarianteBEntsaettigen >= 0.0f)
			{
				Material->SetScalarParameterValue(TEXT("Entsaettigen"), Data->VarianteBEntsaettigen);
				Material->SetVectorParameterValue(TEXT("Tint"), Data->VarianteBTint);
			}
		}
	}
}

void AVaelSturmTier::TickWolke(float DeltaSeconds)
{
	WolkeUhr = FMath::Max(WolkeUhr - DeltaSeconds, 0.0f);
	const UVaelSturmTierData* Data = GetSturmData();
	if (Data == nullptr || GetKraft() != EVaelSturmKraft::Wolkensprung || Wool == nullptr || IsDead() || WolkeUhr > 0.0f
		|| Wool->GetStormPuffs() < Data->WolkeBlitzPuffs)
	{
		return;
	}
	// The thundercloud its wool built strikes whoever stands below it (a wide circle round where it hangs)
	const FVector Cloud = Wool->GetStormCenter();
	bool bStruck = false;
	ForEachActivePlayer([&](AVaelCharacter* Player)
	{
		if (FVector::Dist2D(Player->GetActorLocation(), Cloud) < 900.0f)
		{
			bStruck = true;
			AVaelLightningBolt::Spawn(this, Cloud, Player->GetActorLocation(), FLinearColor(0.55f, 0.95f, 0.9f), 0.35f, 1.5f, true, false);
			if (!Player->IsDodging())
			{
				HitPlayer(Player, Data->WolkeBlitzSchaden * GetOutgoingDamageMultiplier(), EVaelElement::Air);
			}
		}
	});
	if (bStruck)
	{
		WolkeUhr = Data->WolkeBlitzTakt;
	}
}

void AVaelSturmTier::OnAttackLanded(const FVaelNightAttack& Attack)
{
	Super::OnAttackLanded(Attack);
	const UVaelSturmTierData* Data = GetSturmData();
	if (Data != nullptr && Attack.Clip == TEXT("Polarlicht"))
	{
		// the curtain is laid during the sweep (TickPolarlicht)
		return;
	}
	if (Data == nullptr || Attack.Clip != TEXT("Stampfen"))
	{
		return;
	}
	if (GetKraft() == EVaelSturmKraft::Schmiedstampfen)
	{
		Schmiedstampfen();
	}
	else if (GetKraft() == EVaelSturmKraft::Nadelschauer)
	{
		Nadelschauer();
	}
}

void AVaelSturmTier::Schmiedstampfen()
{
	const FVector Center = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	// The ring of the stomp: rock and dust thrown out
	FVaelDebris Ring;
	Ring.Count = 26;
	Ring.Spread = 160.0f * Size;
	Ring.Speed = 520.0f;
	Ring.Lift = 260.0f;
	Ring.Lifetime = 0.9f;
	Ring.MinSize = 8.0f;
	Ring.MaxSize = 20.0f;
	Ring.Color = FLinearColor(0.28f, 0.27f, 0.27f);
	Ring.RockShare = 0.3f;
	Ring.bDust = true;
	AVaelDebrisBurst::Spawn(this, Center, Ring);
	// The vibration melts metal: glowing drops fly and a few puddles of molten iron stay on the ground for a while
	FVaelDebris Drops;
	Drops.Count = 14;
	Drops.Spread = 60.0f;
	Drops.Speed = 420.0f;
	Drops.Lift = 420.0f;
	Drops.Lifetime = 1.1f;
	Drops.MinSize = 4.0f;
	Drops.MaxSize = 9.0f;
	Drops.Color = FLinearColor(1.0f, 0.38f, 0.08f);
	Drops.Glow = 6.0f;
	AVaelDebrisBurst::Spawn(this, Center + FVector(0.0f, 0.0f, 60.0f), Drops);
	const int32 Puddles = FMath::RandRange(3, 5);
	for (int32 Index = 0; Index < Puddles; ++Index)
	{
		const float Angle = UE_TWO_PI * (Index + FMath::FRandRange(0.0f, 0.6f)) / Puddles;
		const FVector Spot = Center + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * FMath::FRandRange(160.0f, 340.0f) * Size;
		FVector Ground;
		if (FindGround(GetWorld(), Spot + FVector(0.0f, 0.0f, 200.0f), Ground))
		{
			AVaelGroundArea::SpawnArea(GetWorld(), Ground, EVaelElement::Fire, 75.0f * Size, 6.0f, 6.0f, this);
		}
	}
}

void AVaelSturmTier::Nadelschauer()
{
	const FVector Center = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	// Fine pale needles flung out all round from the height of its back, fast and flat
	FVaelDebris Needles;
	Needles.Count = 48;
	Needles.Spread = 90.0f * Size;
	Needles.Speed = 1100.0f;
	Needles.Lift = 160.0f;
	Needles.Gravity = 400.0f;
	Needles.Drag = 0.6f;
	Needles.Lifetime = 0.7f;
	Needles.MinSize = 3.0f;
	Needles.MaxSize = 7.0f;
	Needles.Color = FLinearColor(0.82f, 0.9f, 1.0f);
	Needles.Glow = 1.5f;
	AVaelDebrisBurst::Spawn(this, Center + FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 1.3f), Needles);
	// where they land, the ground is set with ice shards for a while
	FVector Ground;
	if (FindGround(GetWorld(), Center + FVector(0.0f, 0.0f, 200.0f), Ground))
	{
		AVaelIceShards::Spawn(GetWorld(), Ground, 360.0f * Size, this);
	}
	// they cut whoever stands close and is not rolling
	ForEachActivePlayer([this](AVaelCharacter* Player)
	{
		if (GetDistanceTo2D(Player) < 450.0f * Size && !Player->IsDodging())
		{
			UVaelCombatStatics::ApplyStatus(this, Player, EVaelStatus::Slowed, 2.0f);
		}
	});
}

void AVaelSturmTier::TickDreieck(float DeltaSeconds)
{
	const UVaelSturmTierData* Data = GetSturmData();
	if (Data == nullptr || GetKraft() != EVaelSturmKraft::Blitzdreieck || IsDead())
	{
		return;
	}
	// The two others nearest to it of its kind; the one with the lowest name of the three leads the strike
	TArray<AVaelSturmTier*> Rudel;
	for (TActorIterator<AVaelSturmTier> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->IsDead() && It->GetCreatureData() == GetCreatureData() && GetDistanceTo2D(*It) < Data->DreieckWeite)
		{
			Rudel.Add(*It);
		}
	}
	if (Rudel.Num() < 2)
	{
		DreieckUhr = 0.0f;
		return;
	}
	Rudel.Sort([this](const AVaelSturmTier& A, const AVaelSturmTier& B) { return GetDistanceTo2D(&A) < GetDistanceTo2D(&B); });
	AVaelSturmTier* Drei[3] = { this, Rudel[0], Rudel[1] };
	for (AVaelSturmTier* Other : { Rudel[0], Rudel[1] })
	{
		if (Other->GetFName().LexicalLess(GetFName()))
		{
			return;
		}
	}
	FVector Ecken[3];
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Ecken[Index] = Drei[Index]->GetActorLocation();
	}
	auto Innen = [&Ecken](const FVector& P)
	{
		auto Kreuz = [](const FVector& A, const FVector& B, const FVector& C) { return (B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X); };
		const float D1 = Kreuz(Ecken[0], Ecken[1], P), D2 = Kreuz(Ecken[1], Ecken[2], P), D3 = Kreuz(Ecken[2], Ecken[0], P);
		return !((D1 < 0 || D2 < 0 || D3 < 0) && (D1 > 0 || D2 > 0 || D3 > 0));
	};
	bool bJemandInnen = false;
	ForEachActivePlayer([&](AVaelCharacter* Player) { bJemandInnen |= Innen(Player->GetActorLocation()); });
	if (!bJemandInnen)
	{
		DreieckUhr = FMath::Max(DreieckUhr - DeltaSeconds, 0.0f);
		bDreieckAngekuendigt = false;
		return;
	}
	DreieckUhr += DeltaSeconds;
	const float Takt = Data->DreieckTakt;
	// a dark crackle along the edges first: the warning to roll out
	if (!bDreieckAngekuendigt && DreieckUhr > Takt - 0.7f)
	{
		bDreieckAngekuendigt = true;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			AVaelLightningBolt::Spawn(this, Ecken[Index] + FVector(0, 0, 40), Ecken[(Index + 1) % 3] + FVector(0, 0, 40), FLinearColor(0.45f, 0.6f, 1.0f), 0.6f, 0.35f, false, true);
		}
	}
	if (DreieckUhr >= Takt)
	{
		DreieckUhr = 0.0f;
		bDreieckAngekuendigt = false;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			AVaelLightningBolt::Spawn(this, Ecken[Index] + FVector(0, 0, 45), Ecken[(Index + 1) % 3] + FVector(0, 0, 45), FLinearColor(0.75f, 0.85f, 1.0f), 0.3f, 1.2f, true, false);
		}
		ForEachActivePlayer([&](AVaelCharacter* Player)
		{
			if (Innen(Player->GetActorLocation()) && !Player->IsDodging())
			{
				// struck from the edges into the middle; wet players take double from the lightning itself
				AVaelLightningBolt::Spawn(this, Ecken[FMath::RandRange(0, 2)] + FVector(0, 0, 45), Player->GetActorLocation(), FLinearColor(0.75f, 0.85f, 1.0f), 0.25f, 0.8f);
				HitPlayer(Player, Data->DreieckSchaden * GetOutgoingDamageMultiplier(), EVaelElement::Air);
			}
		});
	}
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
	// hurt from afar, it goes for whoever did it
	if (Data != nullptr && Damage > 0.0f)
	{
		RacheBis = GetWorld()->GetTimeSeconds() + Data->RacheDauer;
	}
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

// The three of 2026-12-04 (Nachtziel E2): built like the seven above; their signature powers (ban a spell, avalanche
// roar, storm hunt) come later, for now they walk, charge, stomp, die and move their own way
UVaelBannkatzeData::UVaelBannkatzeData()
{
	CreatureClass = AVaelBannkatze::StaticClass();
	DisplayName = LOCTEXT("Bannkatze", "Bannkatze");
	KindId = TEXT("Bannkatze");
	CompendiumId = KindId;
	AssetName = TEXT("Bannkatze");
	// Schneefamilie, normal enemy: the abandoned Akademie familiar, a six-legged serpent cat. Quick, bites and pounces
	MaxHealth = 120.0f;
	MoveSpeed = 560.0f;
	// ground speed of the baked clips: gallop 2.53 m/s, walk 0.40 m/s
	MoveClipSpeed = 253.0f;
	WalkClipSpeed = 40.0f;
	CollisionRadius = 45.0f;
	CollisionHalfHeight = 62.0f;
	SwayBones = { TEXT("schwanz_5"), TEXT("schwanz_6") };
	KeepDistance = 300.0f;
	KnockbackMultiplier = 0.6f;
	Attacks.Add(Lunge(14.0f, 100.0f, 110.0f, 360.0f, EVaelElement::Water, 2.5f));
	Attacks.Add(Stomp(10.0f, 260.0f, EVaelElement::Water, 8.0f));
	ElementMultipliers.Add(EVaelElement::Fire, 1.3f);
	GlowRest = 0.2f;
	GlowPulse = 0.15f;
	GlowAttack = 0.9f;
	Eigenheiten = { TEXT("Schnuppern") };
	EigenheitPause = FVector2D(6.0f, 12.0f);
	Wind = 0.6f;
}

UVaelLawinenschratData::UVaelLawinenschratData()
{
	CreatureClass = AVaelLawinenschrat::StaticClass();
	DisplayName = LOCTEXT("Lawinenschrat", "Lawinenschrat");
	KindId = TEXT("Lawinenschrat");
	CompendiumId = KindId;
	AssetName = TEXT("Lawinenschrat");
	// Elite of the Schneefamilie: a 4 m knuckle walker (ape, yak, ground sloth) whose roar sets the slope going.
	// For now: a heavy charge and a ground punch that stuns; the roar wave and the avalanche come later
	MaxHealth = 800.0f;
	MoveSpeed = 300.0f;
	// ground speed of the baked clips: trot 2.70 m/s, walk 0.86 m/s
	MoveClipSpeed = 270.0f;
	WalkClipSpeed = 86.0f;
	CollisionRadius = 130.0f;
	CollisionHalfHeight = 170.0f;
	SwayBones = { TEXT("schwanz_2"), TEXT("schwanz_3") };
	KeepDistance = 380.0f;
	KnockbackMultiplier = 0.08f;
	AggroRange = 1800.0f;
	TurnRate = 80.0f;
	Attacks.Add(Lunge(30.0f, 220.0f, 220.0f, 260.0f, EVaelElement::Earth, 4.0f));
	Attacks.Add(Stomp(22.0f, 520.0f, EVaelElement::Water, 9.0f, 0.8f));
	ElementMultipliers.Add(EVaelElement::Fire, 1.3f);
	GlowRest = 0.1f;
	GlowPulse = 0.2f;
	GlowAttack = 1.2f;
	Eigenheiten = { TEXT("Bruellen"), TEXT("Beben") };
	EigenheitPause = FVector2D(8.0f, 16.0f);
	Schwapp = 1.2f;
	Wind = 1.0f;
	WindLauf = 1.8f;
	TrittBeben = 0.25f;
	StreifRadius = 1500.0f;
	StreifPause = FVector2D(10.0f, 20.0f);
}

UVaelSturmhuldaData::UVaelSturmhuldaData()
{
	CreatureClass = AVaelSturmhulda::StaticClass();
	DisplayName = LOCTEXT("Sturmhulda", "Sturmhulda");
	KindId = TEXT("Sturmhulda");
	CompendiumId = KindId;
	AssetName = TEXT("Sturmhulda");
	// Elite of the thunder family: leads the wild hunt, a gaunt hag-wolf with gliding membranes and lightning burns.
	// For now: long lunges and a shaking stomp; gliding, hail and the hunt's howl come later
	MaxHealth = 520.0f;
	MoveSpeed = 640.0f;
	// ground speed of the baked clips: gallop 4.13 m/s, walk 0.69 m/s
	MoveClipSpeed = 413.0f;
	WalkClipSpeed = 69.0f;
	CollisionRadius = 70.0f;
	CollisionHalfHeight = 95.0f;
	SwayBones = { TEXT("schwanz_2"), TEXT("schwanz_3"), TEXT("schwanz_4") };
	KeepDistance = 420.0f;
	KnockbackMultiplier = 0.25f;
	AggroRange = 2000.0f;
	Attacks.Add(Lunge(24.0f, 150.0f, 160.0f, 520.0f, EVaelElement::Air, 3.0f));
	Attacks.Add(Stomp(16.0f, 420.0f, EVaelElement::Air, 8.0f, 0.4f));
	ElementMultipliers.Add(EVaelElement::Earth, 1.3f);
	GlowRest = 0.3f;
	GlowPulse = 0.3f;
	GlowPeriod = 2.5f;
	GlowAttack = 1.5f;
	Eigenheiten = { TEXT("Heulen") };
	EigenheitPause = FVector2D(9.0f, 16.0f);
	Wind = 1.4f;
	WindLauf = 2.4f;
}

// 2026-12-06 night (Boris' night goal: the new creatures of the last days into the game). Built with Tools/Sturmzinnen
// like the Sturmzinnen ten; assets in /Game/Vael/Kreaturen/Aschenmark/<Name> and .../Eisenschlund/Grottenulm_<Stufe>.
// Signature powers (spine volley, sinkholes, acid, three-headed laugh, tongue lash) come later: for now they walk,
// charge, stomp, die and move their own way
UVaelDornmolochData::UVaelDornmolochData()
{
	CreatureClass = AVaelDornmoloch::StaticClass();
	DisplayName = LOCTEXT("Dornmoloch", "Dornmoloch");
	KindId = TEXT("Dornmoloch");
	CompendiumId = KindId;
	AssetName = TEXT("Dornmoloch");
	AssetRegion = TEXT("Aschenmark");
	// a thorny devil the size of a small rhinoceros: slow, armoured, earth magic; the lure on its tail twitches
	MaxHealth = 700.0f;
	MoveSpeed = 220.0f;
	// ground speed of the baked clips: run 1.16 m/s, walk 0.44 m/s
	MoveClipSpeed = 116.0f;
	WalkClipSpeed = 44.0f;
	WalkSpeed = 70.0f;
	CollisionRadius = 130.0f;
	CollisionHalfHeight = 90.0f;
	SwayBones = { TEXT("schwanz_3"), TEXT("schwanz_4"), TEXT("schwanz_5") };
	KeepDistance = 360.0f;
	KnockbackMultiplier = 0.08f;
	AggroRange = 1400.0f;
	TurnRate = 90.0f;
	Attacks.Add(Lunge(26.0f, 200.0f, 200.0f, 220.0f, EVaelElement::Earth, 4.0f));
	Attacks.Add(Stomp(20.0f, 480.0f, EVaelElement::Earth, 9.0f, 0.6f));
	ElementMultipliers.Add(EVaelElement::Water, 1.3f);
	ElementMultipliers.Add(EVaelElement::Fire, 0.7f);
	DayAwareness = 1.0f;
	NightAwareness = 0.9f;
	GlowRest = 0.0f;
	GlowAttack = 0.6f;
	TrittBeben = 0.2f;
	StreifRadius = 900.0f;
	StreifPause = FVector2D(12.0f, 24.0f);
}

UVaelMalachitstierData::UVaelMalachitstierData()
{
	CreatureClass = AVaelMalachitstier::StaticClass();
	DisplayName = LOCTEXT("Malachitstier", "Malachitstier");
	KindId = TEXT("Malachitstier");
	CompendiumId = KindId;
	AssetName = TEXT("Malachitstier");
	AssetRegion = TEXT("Aschenmark");
	// six-legged bull under malachite plates, jagged mandibles: charges with its jaws
	MaxHealth = 420.0f;
	MoveSpeed = 320.0f;
	// ground speed of the baked clips: run 1.43 m/s, walk 0.54 m/s
	MoveClipSpeed = 143.0f;
	WalkClipSpeed = 54.0f;
	WalkSpeed = 90.0f;
	CollisionRadius = 110.0f;
	CollisionHalfHeight = 85.0f;
	KeepDistance = 320.0f;
	KnockbackMultiplier = 0.15f;
	TurnRate = 120.0f;
	Attacks.Add(Lunge(22.0f, 170.0f, 170.0f, 420.0f, EVaelElement::Earth, 3.5f));
	Attacks.Add(Stomp(14.0f, 340.0f, EVaelElement::Earth, 8.0f));
	ElementMultipliers.Add(EVaelElement::Air, 1.3f);
	GlowRest = 0.0f;
	GlowAttack = 0.5f;
	TrittBeben = 0.12f;
}

UVaelDreirachenData::UVaelDreirachenData()
{
	CreatureClass = AVaelDreirachen::StaticClass();
	DisplayName = LOCTEXT("Dreirachen", "Dreirachen");
	KindId = TEXT("Dreirachen");
	CompendiumId = KindId;
	AssetName = TEXT("Dreirachen");
	AssetRegion = TEXT("Aschenmark");
	// elite: the three-headed hyena chimera; lurks, bites with acid
	MaxHealth = 560.0f;
	MoveSpeed = 520.0f;
	// ground speed of the baked clips: run 4.18 m/s, walk 0.67 m/s
	MoveClipSpeed = 418.0f;
	WalkClipSpeed = 67.0f;
	CollisionRadius = 100.0f;
	CollisionHalfHeight = 95.0f;
	SwayBones = { TEXT("schwanz_2"), TEXT("schwanz_3") };
	KeepDistance = 360.0f;
	KnockbackMultiplier = 0.2f;
	AggroRange = 1800.0f;
	Attacks.Add(Lunge(24.0f, 160.0f, 170.0f, 460.0f, EVaelElement::Fire, 3.0f));
	Attacks.Add(Stomp(14.0f, 380.0f, EVaelElement::Fire, 8.0f, 0.3f));
	ElementMultipliers.Add(EVaelElement::Water, 1.3f);
	GlowRest = 0.1f;
	GlowAttack = 0.8f;
}

UVaelZunderfuchsData::UVaelZunderfuchsData()
{
	CreatureClass = AVaelZunderfuchs::StaticClass();
	DisplayName = LOCTEXT("Zunderfuchs", "Zunderfuchs");
	KindId = TEXT("Zunderfuchs");
	CompendiumId = KindId;
	AssetName = TEXT("Zunderfuchs");
	AssetRegion = TEXT("Aschenmark");
	// small ember fox with feathered wing-fans: quick, snaps and darts away
	MaxHealth = 90.0f;
	MoveSpeed = 420.0f;
	// ground speed of the baked clips: run 1.58 m/s, walk 0.25 m/s
	MoveClipSpeed = 158.0f;
	WalkClipSpeed = 25.0f;
	WalkSpeed = 70.0f;
	CollisionRadius = 40.0f;
	CollisionHalfHeight = 40.0f;
	SwayBones = { TEXT("schwanz_2"), TEXT("schwanz_3") };
	KeepDistance = 260.0f;
	KnockbackMultiplier = 0.8f;
	Attacks.Add(Lunge(9.0f, 80.0f, 90.0f, 320.0f, EVaelElement::Fire, 2.2f));
	ElementMultipliers.Add(EVaelElement::Water, 1.4f);
	GlowRest = 0.2f;
	GlowPulse = 0.2f;
	GlowAttack = 1.0f;
	Wind = 0.4f;
}

namespace
{
	// The Grottenulm brood (Eisenschlund): pale cave-olm dragons. The young come in two colourings, half pink like the
	// Schatten adult, half white-blue like the Licht adult (Boris 2026-12-06): variant B recolours the skin
	void GrottenulmJung(UVaelSturmTierData* Data)
	{
		Data->AssetRegion = TEXT("Eisenschlund");
		Data->VarianteBChance = 0.5f;
		Data->VarianteBEntsaettigen = 0.9f;
		Data->VarianteBTint = FLinearColor(0.80f, 0.90f, 1.10f);
		Data->ElementMultipliers.Add(EVaelElement::Fire, 1.3f);
		Data->DayAwareness = 0.7f;
		Data->NightAwareness = 1.2f;
	}
}

UVaelGrottenulmBabyData::UVaelGrottenulmBabyData()
{
	CreatureClass = AVaelGrottenulmBaby::StaticClass();
	DisplayName = LOCTEXT("GrottenulmBaby", "Grottenulm (Jungdrache)");
	KindId = TEXT("Grottenulm_Baby");
	CompendiumId = TEXT("Grottenulm");
	AssetName = TEXT("Grottenulm_Baby");
	GrottenulmJung(this);
	MaxHealth = 50.0f;
	MoveSpeed = 150.0f;
	// ground speed of the baked clips: run 0.36 m/s, walk 0.06 m/s
	MoveClipSpeed = 36.0f;
	WalkClipSpeed = 6.0f;
	WalkSpeed = 30.0f;
	CollisionRadius = 30.0f;
	CollisionHalfHeight = 18.0f;
	SwayBones = { TEXT("schwanz_3"), TEXT("schwanz_4"), TEXT("schwanz_5") };
	KeepDistance = 200.0f;
	KnockbackMultiplier = 1.0f;
	Attacks.Add(Lunge(5.0f, 50.0f, 60.0f, 200.0f, EVaelElement::Water, 2.0f));
}

UVaelGrottenulmJugendData::UVaelGrottenulmJugendData()
{
	CreatureClass = AVaelGrottenulmJugend::StaticClass();
	DisplayName = LOCTEXT("GrottenulmJugend", "Grottenulm (Jugend)");
	KindId = TEXT("Grottenulm_Jugend");
	CompendiumId = TEXT("Grottenulm");
	AssetName = TEXT("Grottenulm_Jugend");
	GrottenulmJung(this);
	MaxHealth = 200.0f;
	MoveSpeed = 280.0f;
	// ground speed of the baked clips: run 1.23 m/s, walk 0.20 m/s
	MoveClipSpeed = 123.0f;
	WalkClipSpeed = 20.0f;
	WalkSpeed = 60.0f;
	CollisionRadius = 55.0f;
	CollisionHalfHeight = 40.0f;
	SwayBones = { TEXT("schwanz_3"), TEXT("schwanz_4"), TEXT("schwanz_5") };
	KeepDistance = 280.0f;
	KnockbackMultiplier = 0.5f;
	Attacks.Add(Lunge(12.0f, 100.0f, 110.0f, 320.0f, EVaelElement::Water, 2.5f));
	Attacks.Add(Stomp(8.0f, 260.0f, EVaelElement::Water, 8.0f));
}

UVaelGrottenulmSchattenData::UVaelGrottenulmSchattenData()
{
	CreatureClass = AVaelGrottenulmSchatten::StaticClass();
	DisplayName = LOCTEXT("GrottenulmSchatten", "Grottenulm (Schatten)");
	KindId = TEXT("Grottenulm_Schatten");
	CompendiumId = TEXT("Grottenulm");
	AssetName = TEXT("Grottenulm_Schatten");
	AssetRegion = TEXT("Eisenschlund");
	// the grown cave dragon, shadow form: elite
	MaxHealth = 1100.0f;
	MoveSpeed = 380.0f;
	// ground speed of the baked clips: run 2.78 m/s, walk 0.44 m/s
	MoveClipSpeed = 278.0f;
	WalkClipSpeed = 44.0f;
	CollisionRadius = 150.0f;
	CollisionHalfHeight = 90.0f;
	SwayBones = { TEXT("schwanz_3"), TEXT("schwanz_4"), TEXT("schwanz_5") };
	KeepDistance = 420.0f;
	KnockbackMultiplier = 0.05f;
	AggroRange = 2000.0f;
	TurnRate = 90.0f;
	Attacks.Add(Lunge(32.0f, 240.0f, 230.0f, 300.0f, EVaelElement::Mark, 4.0f));
	Attacks.Add(Stomp(22.0f, 520.0f, EVaelElement::Earth, 9.0f, 0.6f));
	ElementMultipliers.Add(EVaelElement::Fire, 1.2f);
	GlowRest = 0.2f;
	GlowAttack = 1.2f;
	TrittBeben = 0.25f;
}

UVaelGrottenulmLichtData::UVaelGrottenulmLichtData()
{
	CreatureClass = AVaelGrottenulmLicht::StaticClass();
	DisplayName = LOCTEXT("GrottenulmLicht", "Grottenulm (Licht)");
	KindId = TEXT("Grottenulm_Licht");
	CompendiumId = TEXT("Grottenulm");
	AssetName = TEXT("Grottenulm_Licht");
	AssetRegion = TEXT("Eisenschlund");
	// the grown cave dragon, light form: pale, glowing plankton; elite
	MaxHealth = 1100.0f;
	MoveSpeed = 400.0f;
	// ground speed of the baked clips: run 4.26 m/s, walk 0.68 m/s
	MoveClipSpeed = 426.0f;
	WalkClipSpeed = 68.0f;
	CollisionRadius = 150.0f;
	CollisionHalfHeight = 90.0f;
	SwayBones = { TEXT("schwanz_3"), TEXT("schwanz_4"), TEXT("schwanz_5") };
	KeepDistance = 420.0f;
	KnockbackMultiplier = 0.05f;
	AggroRange = 2000.0f;
	TurnRate = 90.0f;
	Attacks.Add(Lunge(30.0f, 240.0f, 230.0f, 300.0f, EVaelElement::Water, 4.0f));
	Attacks.Add(Stomp(20.0f, 520.0f, EVaelElement::Water, 9.0f, 0.6f));
	ElementMultipliers.Add(EVaelElement::Earth, 1.2f);
	GlowRest = 0.4f;
	GlowPulse = 0.3f;
	GlowPeriod = 3.0f;
	GlowAttack = 1.4f;
}

TSubclassOf<UVaelCreatureData> AVaelDonnerbock::GetDefaultDataClass() const { return UVaelDonnerbockData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelGrollhetzer::GetDefaultDataClass() const { return UVaelGrollhetzerData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelDonnerwiesel::GetDefaultDataClass() const { return UVaelDonnerwieselData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelGrabhirsch::GetDefaultDataClass() const { return UVaelGrabhirschData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelMnemoth::GetDefaultDataClass() const { return UVaelMnemothData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelSchleiermahr::GetDefaultDataClass() const { return UVaelSchleiermahrData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelScherbenuhu::GetDefaultDataClass() const { return UVaelScherbenuhuData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelBannkatze::GetDefaultDataClass() const { return UVaelBannkatzeData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelLawinenschrat::GetDefaultDataClass() const { return UVaelLawinenschratData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelSturmhulda::GetDefaultDataClass() const { return UVaelSturmhuldaData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelDornmoloch::GetDefaultDataClass() const { return UVaelDornmolochData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelMalachitstier::GetDefaultDataClass() const { return UVaelMalachitstierData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelDreirachen::GetDefaultDataClass() const { return UVaelDreirachenData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelZunderfuchs::GetDefaultDataClass() const { return UVaelZunderfuchsData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelGrottenulmBaby::GetDefaultDataClass() const { return UVaelGrottenulmBabyData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelGrottenulmJugend::GetDefaultDataClass() const { return UVaelGrottenulmJugendData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelGrottenulmSchatten::GetDefaultDataClass() const { return UVaelGrottenulmSchattenData::StaticClass(); }
TSubclassOf<UVaelCreatureData> AVaelGrottenulmLicht::GetDefaultDataClass() const { return UVaelGrottenulmLichtData::StaticClass(); }

void AVaelSturmTier::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// Placed in the editor: shows its model right away (the game loads it again at BeginPlay)
	const UWorld* World = GetWorld();
	const TSubclassOf<UVaelCreatureData> DataClass = GetDefaultDataClass();
	if (World == nullptr || World->IsGameWorld() || DataClass == nullptr)
	{
		return;
	}
	const UVaelSturmTierData* Data = Cast<UVaelSturmTierData>(CreatureData != nullptr ? CreatureData.Get() : DataClass->GetDefaultObject());
	if (Data == nullptr || Data->AssetName.IsEmpty())
	{
		return;
	}
	USkeletalMesh* Model = Cast<USkeletalMesh>(Data->GetAssetPath(TEXT("SK_") + Data->AssetName).TryLoad());
	if (Model == nullptr)
	{
		return;
	}
	GetCapsuleComponent()->SetCapsuleSize(Data->CollisionRadius, Data->CollisionHalfHeight);
	GetMesh()->SetSkeletalMesh(Model);
	GetMesh()->SetRelativeScale3D(FVector(Data->BodyScale));
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -Data->CollisionHalfHeight), FRotator::ZeroRotator);
	if (GetBody() != nullptr)
	{
		GetBody()->SetVisibility(false);
	}
}

namespace VaelSturmTier
{
	TArray<UVaelSturmTierData*> AllData()
	{
		return {
			GetMutableDefault<UVaelDonnerbockData>(), GetMutableDefault<UVaelGrollhetzerData>(), GetMutableDefault<UVaelDonnerwieselData>(),
			GetMutableDefault<UVaelGrabhirschData>(), GetMutableDefault<UVaelMnemothData>(), GetMutableDefault<UVaelSchleiermahrData>(),
			GetMutableDefault<UVaelScherbenuhuData>(), GetMutableDefault<UVaelBannkatzeData>(), GetMutableDefault<UVaelLawinenschratData>(),
			GetMutableDefault<UVaelSturmhuldaData>(),
			GetMutableDefault<UVaelDornmolochData>(), GetMutableDefault<UVaelMalachitstierData>(), GetMutableDefault<UVaelDreirachenData>(),
			GetMutableDefault<UVaelZunderfuchsData>(), GetMutableDefault<UVaelGrottenulmBabyData>(), GetMutableDefault<UVaelGrottenulmJugendData>(),
			GetMutableDefault<UVaelGrottenulmSchattenData>(), GetMutableDefault<UVaelGrottenulmLichtData>() };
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
