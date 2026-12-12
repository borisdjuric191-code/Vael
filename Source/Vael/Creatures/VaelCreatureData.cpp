// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelCreatureData.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Creatures/VaelAshHarpy.h"
#include "Creatures/VaelAshRoller.h"
#include "Creatures/VaelBloodMoth.h"
#include "Creatures/VaelDraculaupe.h"
#include "Creatures/VaelEmberCrawler.h"
#include "Creatures/VaelEmberQueen.h"
#include "Creatures/VaelPreacher.h"
#include "Creatures/VaelThistleSpider.h"
#include "Magic/VaelElementSource.h"
#include "Creatures/VaelSickleDoll.h"
#include "Creatures/VaelHornBeetle.h"
#include "Creatures/VaelSourceGuardian.h"
#include "Creatures/VaelVeilMonkey.h"
#include "Creatures/VaelKelchreisser.h"
#include "Creatures/VaelRankenluchs.h"
#include "Creatures/VaelRudelfuehrer.h"
#include "Creatures/VaelLifeLayer.h"
#include "Creatures/VaelPfuhlnatter.h"
#include "Animation/AnimSequence.h"

#define LOCTEXT_NAMESPACE "VaelCreatures"

UVaelEmberCrawlerData::UVaelEmberCrawlerData()
{
	// Dozes under the ash by day; in the cold night every warm body stands out
	DayAwareness = 0.7f;
	NightAwareness = 1.4f;
	DisplayName = LOCTEXT("EmberCrawler", "Glutkriecher");
	KindId = TEXT("Glutkriecher");
	CompendiumId = TEXT("Glutkriecher");
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Aschenmark/Glutkriecher/SK_Glutkriecher.SK_Glutkriecher")));
	MeshGlow = 1.5f;
	CreatureClass = AVaelEmberCrawler::StaticClass();

	MaxHealth = 34.0f;
	MoveSpeed = 238.0f;
	CollisionRadius = 59.0f;
	CollisionHalfHeight = 59.0f;
	ElementMultipliers.Add(EVaelElement::Water, 1.5f);
	ElementMultipliers.Add(EVaelElement::Fire, 0.5f);
	AggroRange = 1540.0f;
	FormulaOnWitnessedExplosion = { EVaelElement::Fire, EVaelElement::Fire, EVaelElement::Fire };
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Glutdruese.DA_Material_Glutdruese"), 0.55f));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Krustenplatte.DA_Material_Krustenplatte"), 0.6f, 1, 2));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Kriechersehne.DA_Material_Kriechersehne"), 0.3f));
	// engineer goal 14.11.: plates for armour, tendons for bindings, the jaw as break piece
	BreakPiece = TSoftObjectPtr<UVaelMaterial>(FSoftObjectPath(TEXT("/Game/Vael/Items/Materials/DA_Material_Glutkiefer.DA_Material_Glutkiefer")));
	BodyColor = FLinearColor(1.0f, 0.25f, 0.05f);
}

UVaelAshHarpyData::UVaelAshHarpyData()
{
	// Hunts by day, sleeps on her roost at night
	DayAwareness = 1.0f;
	NightAwareness = 0.4f;
	DisplayName = LOCTEXT("AshHarpy", "Aschharpyie");
	KindId = TEXT("Aschharpyie");
	CompendiumId = TEXT("Aschharpyie");
	CreatureClass = AVaelAshHarpy::StaticClass();

	MaxHealth = 26.0f;
	MoveSpeed = 616.0f;
	CollisionRadius = 50.0f;
	CollisionHalfHeight = 60.0f;
	ElementMultipliers.Add(EVaelElement::Earth, 1.4f);
	ElementMultipliers.Add(EVaelElement::Air, 1.2f);
	AggroRange = 1400.0f;
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Aschenmark/Aschharpyie/SK_Aschharpyie.SK_Aschharpyie")));
	FormulaOnWitnessedDive = { EVaelElement::Earth, EVaelElement::Air };
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Russfeder.DA_Material_Russfeder"), 0.5f));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Greifklaue.DA_Material_Greifklaue"), 0.15f));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Hohlkiel.DA_Material_Hohlkiel"), 0.15f));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Harpyientand.DA_Material_Harpyientand"), 0.2f));
	BreakPiece = TSoftObjectPtr<UVaelMaterial>(FSoftObjectPath(TEXT("/Game/Vael/Items/Materials/DA_Material_Harpyienschnabel.DA_Material_Harpyienschnabel")));
	BodyColor = FLinearColor(0.15f, 0.13f, 0.12f);
}

UVaelHarpyElderData::UVaelHarpyElderData()
{
	DisplayName = LOCTEXT("HarpyElder", "Harpyien-\u00C4lteste");
	KindId = TEXT("HarpyienAelteste");
	CompendiumId = TEXT("HarpyienAelteste");
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Aschenmark/HarpyienAelteste/SK_HarpyienAelteste.SK_HarpyienAelteste")));

	MaxHealth = 180.0f;
	MoveSpeed = 532.0f;
	CollisionRadius = 81.0f;
	CollisionHalfHeight = 81.0f;
	ElementMultipliers.Reset();
	ElementMultipliers.Add(EVaelElement::Earth, 1.3f);
	KnockbackMultiplier = 0.5f;
	StaggerMultiplier = 0.5f;
	FormulaOnDeath = { EVaelElement::Air, EVaelElement::Air, EVaelElement::Air };
	Loot.Reset();
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Aeltestenschwinge.DA_Material_Aeltestenschwinge"), 1.0f));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Hohlkiel.DA_Material_Hohlkiel"), 1.0f, 2, 3));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Kreischbalg.DA_Material_Kreischbalg"), 0.4f));
	// her crown of stolen trinkets: the only brass of the Aschenmark
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Harpyientand.DA_Material_Harpyientand"), 1.0f, 2, 3));
	BreakPiece = TSoftObjectPtr<UVaelMaterial>(FSoftObjectPath(TEXT("/Game/Vael/Items/Materials/DA_Material_Harpyienschnabel.DA_Material_Harpyienschnabel")));
	BodyColor = FLinearColor(0.3f, 0.26f, 0.2f);

	FlightHeight = 180.0f;
	CombatCircleRadius = 700.0f;
	CombatCircleSpeed = 0.7f;
	DiveWarningDuration = 0.8f;
	DiveSpeed = 1820.0f;
	DiveDuration = 0.75f;
	DiveDamage = 18.0f;

	bCanScreech = true;
}

UVaelPreacherData::UVaelPreacherData()
{
	// the code test of the Prediger, in the body of the Orden's (AVaelPreacher::Dress); the real one is UVaelOrdenPredigerData
	DisplayName = LOCTEXT("Preacher", "Prediger der Narbe (Test)");
	KindId = TEXT("Prediger");
	CreatureClass = AVaelPreacher::StaticClass();

	MaxHealth = 85.0f;
	MoveSpeed = 364.0f;
	CollisionRadius = 50.0f;
	CollisionHalfHeight = 90.0f;
	ElementMultipliers.Add(EVaelElement::Mark, 0.6f);
	ElementMultipliers.Add(EVaelElement::Air, 1.1f);
	AggroRange = 1680.0f;
	FormulaOnDeath = { EVaelElement::Mark, EVaelElement::Fire };
	FormulaOnWitnessedSpikes = { EVaelElement::Mark, EVaelElement::Earth };
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Ordenssiegel.DA_Material_Ordenssiegel"), 1.0f));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Ordenstuch.DA_Material_Ordenstuch"), 0.8f));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Siegelwachs.DA_Material_Siegelwachs"), 0.6f));
	ItemDropChance = 0.4f;
	BodyColor = FLinearColor(0.27f, 0.05f, 0.1f);
}

UVaelMarkWaterPreacherData::UVaelMarkWaterPreacherData()
{
	DisplayName = LOCTEXT("MarkWaterPreacher", "Nidwasser-Prediger (Test)");
	KindId = TEXT("PredigerMarkwasser");
	BodyColor = FLinearColor(0.08f, 0.02f, 0.12f);

	BoltWaterSource = TSoftObjectPtr<UVaelElementSource>(FSoftObjectPath(TEXT("/Game/VFX/Water/Sources/DA_ElementSource_Water_Mark.DA_ElementSource_Water_Mark")));
}

UVaelEmberQueenData::UVaelEmberQueenData()
{
	// Sleeps deeply by day, restless at night
	DayAwareness = 0.6f;
	NightAwareness = 1.2f;
	DisplayName = LOCTEXT("EmberQueen", "Glutk\u00F6nigin");
	KindId = TEXT("Glutkoenigin");
	bUnique = true;
	CompendiumId = TEXT("Glutkoenigin");
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Aschenmark/Glutkoenigin/SK_Glutkoenigin.SK_Glutkoenigin")));
	MeshGlow = 1.2f;
	CreatureClass = AVaelEmberQueen::StaticClass();

	MaxHealth = 1300.0f;
	MoveSpeed = 175.0f;
	CollisionRadius = 203.0f;
	CollisionHalfHeight = 203.0f;
	ElementMultipliers.Add(EVaelElement::Water, 1.5f);
	ElementMultipliers.Add(EVaelElement::Fire, 0.35f);
	KnockbackMultiplier = 0.15f;
	bCanBeFrozen = false;
	bCanBeMarked = false;
	StaggerMultiplier = 0.2f;
	StunMultiplier = 0.2f;
	PullMultiplier = 0.0f;
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_HerzDerGlut.DA_Material_HerzDerGlut"), 1.0f));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Brutkrone.DA_Material_Brutkrone"), 1.0f));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Koeniginnenauge.DA_Material_Koeniginnenauge"), 1.0f));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Legestachel.DA_Material_Legestachel"), 0.5f));
	BreakPiece = TSoftObjectPtr<UVaelMaterial>(FSoftObjectPath(TEXT("/Game/Vael/Items/Materials/DA_Material_Glutkrone.DA_Material_Glutkrone")));
	GuaranteedHealthOrbs = 6;
	GuaranteedItems = 1;
	MinItemRarity = EVaelRarity::Rare;
	AggroRange = 1400.0f;
	BodyColor = FLinearColor(1.0f, 0.15f, 0.01f);
}

UVaelSourceGuardianData::UVaelSourceGuardianData()
{
	DisplayName = LOCTEXT("SourceGuardian", "Quellwächter");
	KindId = TEXT("Quellwaechter");
	CompendiumId = TEXT("Quellwaechter");
	CreatureClass = AVaelSourceGuardian::StaticClass();

	// Between the harpy elder and the ember queen; it shares the weaknesses of the crawlers and harpies it is made of
	MaxHealth = 650.0f;
	MoveSpeed = 260.0f;
	CollisionRadius = 120.0f;
	CollisionHalfHeight = 140.0f;
	ElementMultipliers.Add(EVaelElement::Water, 1.25f);
	ElementMultipliers.Add(EVaelElement::Earth, 1.25f);
	ElementMultipliers.Add(EVaelElement::Mark, 0.5f);
	KnockbackMultiplier = 0.2f;
	StaggerMultiplier = 0.3f;
	StunMultiplier = 0.3f;
	PullMultiplier = 0.0f;
	bCanBeMarked = false;
	bCanBeFrozen = false;
	AggroRange = 100000.0f;
	BodyColor = FLinearColor(0.35f, 0.08f, 0.5f);

	GuaranteedHealthOrbs = 4;
	GuaranteedItems = 1;
	MinItemRarity = EVaelRarity::Rare;

	ScreamHealthShares = { 0.66f, 0.33f };
}

UVaelHornBeetleData::UVaelHornBeetleData()
{
	// Hunts in daylight; at night its thread glints in the moon
	DayAwareness = 1.0f;
	NightAwareness = 0.7f;
	DisplayName = LOCTEXT("HornBeetle", "Spannhornkäfer");
	CompendiumId = TEXT("Spannhornkaefer");
	KindId = TEXT("Spannhornkaefer");
	CreatureClass = AVaelHornBeetle::StaticClass();
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Wurzelforst/Spannhornkaefer/SK_Spannhornkaefer.SK_Spannhornkaefer")));

	MaxHealth = 70.0f;
	MoveSpeed = 260.0f;
	CollisionRadius = 55.0f;
	CollisionHalfHeight = 55.0f;
	ElementMultipliers.Add(EVaelElement::Fire, 1.5f);
	KnockbackMultiplier = 0.6f;
	AggroRange = 1500.0f;
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Spannfaden.DA_Material_Spannfaden"), 0.8f));
	BodyColor = FLinearColor(0.72f, 0.62f, 0.45f);
}

UVaelAshRollerData::UVaelAshRollerData()
{
	// Trots about by day, sleeps curled up at night
	DayAwareness = 1.0f;
	NightAwareness = 0.4f;
	DisplayName = LOCTEXT("AshRoller", "Aschenroller");
	CompendiumId = TEXT("Aschenroller");
	KindId = TEXT("Aschenroller");
	CreatureClass = AVaelAshRoller::StaticClass();
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Aschenmark/Aschenroller/SK_Aschenroller.SK_Aschenroller")));
	BallMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Vael/Requisiten/Aschenmark/AschenrollerKugel/SM_AschenrollerKugel.SM_AschenrollerKugel")));
	MeshGlow = 1.0f;

	// A defender: tougher than the other creatures of the Aschenmark, and at home in the embers
	MaxHealth = 90.0f;
	MoveSpeed = 210.0f;
	CollisionRadius = 60.0f;
	CollisionHalfHeight = 60.0f;
	ElementMultipliers.Add(EVaelElement::Fire, 0.5f);
	KnockbackMultiplier = 0.5f;
	AggroRange = 1540.0f;
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Rollpanzer.DA_Material_Rollpanzer"), 0.6f));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Rollsehne.DA_Material_Rollsehne"), 0.4f));
	BreakPiece = TSoftObjectPtr<UVaelMaterial>(FSoftObjectPath(TEXT("/Game/Vael/Items/Materials/DA_Material_Rollpanzerkern.DA_Material_Rollpanzerkern")));
	BodyColor = FLinearColor(0.17f, 0.14f, 0.12f);
}

UVaelSickleDollData::UVaelSickleDollData()
{
	// Stands still as straw by day; at night it is never where it was
	DayAwareness = 0.5f;
	NightAwareness = 1.4f;
	DisplayName = LOCTEXT("SickleDoll", "Sichelpuppe");
	CompendiumId = TEXT("Sichelpuppe");
	KindId = TEXT("Sichelpuppe");
	CreatureClass = AVaelSickleDoll::StaticClass();
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Aschenmark/Sichelpuppe/SK_Sichelpuppe.SK_Sichelpuppe")));
	MeshGlow = 1.2f;

	// Light and quick; charred straw doesn't burn twice, but it drinks water
	MaxHealth = 55.0f;
	MoveSpeed = 330.0f;
	CollisionRadius = 42.0f;
	CollisionHalfHeight = 80.0f;
	ElementMultipliers.Add(EVaelElement::Fire, 0.1f);
	ElementMultipliers.Add(EVaelElement::Water, 1.5f);
	AggroRange = 1400.0f;
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Glimmstroh.DA_Material_Glimmstroh"), 0.6f));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Sichelklinge.DA_Material_Sichelklinge"), 0.25f));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Puppengarn.DA_Material_Puppengarn"), 0.4f));
	BreakPiece = TSoftObjectPtr<UVaelMaterial>(FSoftObjectPath(TEXT("/Game/Vael/Items/Materials/DA_Material_Sichelherz.DA_Material_Sichelherz")));
	BodyColor = FLinearColor(0.13f, 0.1f, 0.07f);
}

UVaelRankenluchsData::UVaelRankenluchsData()
{
	// A night hunter
	DayAwareness = 0.8f;
	NightAwareness = 1.3f;
	DisplayName = LOCTEXT("Rankenluchs", "Rankenluchs");
	KindId = TEXT("Rankenluchs");
	CreatureClass = AVaelRankenluchs::StaticClass();
	const TCHAR* Folder = TEXT("/Game/Vael/Kreaturen/Rankenluchs/");
	LuchsMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(FString(Folder) + TEXT("SK_Rankenluchs.SK_Rankenluchs")));
	const auto Animation = [Folder](const TCHAR* Name)
	{
		return TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(FString::Printf(TEXT("%sA_Rankenluchs_%s.A_Rankenluchs_%s"), Folder, Name, Name)));
	};
	IdleAnimation = Animation(TEXT("Stehen_Idle"));
	CamouflageAnimation = Animation(TEXT("Tarn_Ruhe"));
	WakeAnimation = Animation(TEXT("Erwachen"));
	PounceAnimation = Animation(TEXT("Sprung_Angriff"));
	WalkAnimation = Animation(TEXT("Laufen"));
	RunAnimation = Animation(TEXT("Rennen"));

	// A big cat: quick, not tough; plant through and through, so fire hurts a little more
	MaxHealth = 90.0f;
	MoveSpeed = 560.0f;
	// For the lynx at BodyScale 1.57 (1.1 m at the shoulder)
	CollisionRadius = 62.0f;
	CollisionHalfHeight = 70.0f;
	BiteRange = 210.0f;
	PounceRange = FVector2D(320.0f, 800.0f);
	ElementMultipliers.Add(EVaelElement::Fire, 1.25f);
	AggroRange = 1800.0f;
	BodyColor = FLinearColor(0.35f, 0.45f, 0.2f);
	// Only the crest leaf, for the Ingenieur (Boris 2026-10-21)
	LightLoot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Rankenkammblatt.DA_Material_Rankenkammblatt"), 0.6f));
	ShadowLoot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Nidblatt.DA_Material_Nidblatt"), 0.6f));
}

void UVaelRankenluchsData::FillLifeSetup(FVaelLifeSetup& Setup) const
{
	Setup.Pelvis = TEXT("becken");
	Setup.Head = TEXT("kopf");
	Setup.Jaw = TEXT("kiefer");
	Setup.Nose = TEXT("nase");
	Setup.Neck = { TEXT("hals") };
	Setup.Spine = { TEXT("wirbel_01"), TEXT("wirbel_02"), TEXT("wirbel_03") };
	Setup.Ears = { TEXT("ohrspitze_l"), TEXT("ohrspitze_r") };
	for (int32 Spine = 1; Spine <= 10; ++Spine)
	{
		Setup.Crest.Add(*FString::Printf(TEXT("kamm_%02d"), Spine));
	}
	// The tail never rests (Boris 2026-12-07: "der Schwanz soll immer schön von links nach rechts schweifen")
	for (int32 Bone = 1; Bone <= 10; ++Bone)
	{
		Setup.Tail.Add(*FString::Printf(TEXT("schweif_%02d"), Bone));
	}
	Setup.TailSweep = 16.0f;
	Setup.Legs.Reset();
	for (const TCHAR* Leg : { TEXT("vl"), TEXT("vr"), TEXT("hl"), TEXT("hr") })
	{
		FVaelGroundLimb Limb;
		Limb.Upper = *FString::Printf(TEXT("bein_%s_oben"), Leg);
		Limb.Lower = *FString::Printf(TEXT("bein_%s_unten"), Leg);
		Limb.End = *FString::Printf(TEXT("bein_%s_mittelfuss"), Leg);
		Setup.Legs.Add(Limb);
	}
}

namespace
{
	/** Mesh and the clips AVaelRankenluchs plays, from a creature built through Tools/Sturmzinnen */
	void SetSturmLynxAssets(UVaelRankenluchsData& Data, const TCHAR* Name)
	{
		const FString Folder = FString::Printf(TEXT("/Game/Vael/Kreaturen/Wurzelforst/%s/"), Name);
		Data.LuchsMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(FString::Printf(TEXT("%sSK_%s.SK_%s"), *Folder, Name, Name)));
		const auto Animation = [&Folder, Name](const TCHAR* Clip)
		{
			return TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(FString::Printf(TEXT("%sA_%s_%s.A_%s_%s"), *Folder, Name, Clip, Name, Clip)));
		};
		Data.IdleAnimation = Animation(TEXT("Stehen_Idle"));
		Data.CamouflageAnimation = Animation(TEXT("Tarn_Ruhe"));
		Data.WakeAnimation = Animation(TEXT("Erwachen"));
		Data.PounceAnimation = Animation(TEXT("Sprung_Angriff"));
		Data.WalkAnimation = Animation(TEXT("Gehen"));
		Data.RunAnimation = Animation(TEXT("Rennen"));
	}
}

UVaelRankenluchsGrossData::UVaelRankenluchsGrossData()
{
	DisplayName = LOCTEXT("RankenluchsGross", "Großer Rankenluchs");
	KindId = TEXT("Rankenluchs_Gross");
	SetSturmLynxAssets(*this, TEXT("Rankenluchs_Gross"));
	// Measured against the basic lynx in Unreal (2026-12-07): at 1.27 it stands about 12 % taller ("ein ganz wenig größer")
	BodyScale = 1.27f;
	// Ground speed of its cat walk and gallop at the model's size (Tools/Sturmzinnen/tier_clips log)
	WalkAnimationSpeed = 89.0f;
	RunAnimationSpeed = 314.0f;
	WalkSpeed = 180.0f;
	MoveSpeed = 580.0f;
	AmbushSink = 18.0f;
	MaxHealth = 130.0f;
	CollisionRadius = 64.0f;
	CollisionHalfHeight = 74.0f;
	BiteRange = 240.0f;
	BiteDamage = 8.0f;
	PounceDamage = 16.0f;
	PounceRange = FVector2D(360.0f, 880.0f);
}

void UVaelRankenluchsGrossData::FillLifeSetup(FVaelLifeSetup& Setup) const
{
	// The Sturmzinnen quadruped skeleton (Tools/Sturmzinnen/tier_skelett.py): no crest
	Setup.Pelvis = TEXT("becken");
	Setup.Head = TEXT("kopf");
	Setup.Jaw = TEXT("kiefer");
	Setup.Nose = TEXT("nase");
	Setup.Neck = { TEXT("hals_1"), TEXT("hals_2") };
	Setup.Spine = { TEXT("ruecken_1"), TEXT("ruecken_2"), TEXT("ruecken_3") };
	// Ear and nose bones added 2026-12-07 (tier_skelett extras); each ear turns on its own
	Setup.Ears = { TEXT("ohr_l"), TEXT("ohr_r") };
	Setup.Tail.Reset();
	for (int32 Bone = 1; Bone <= 8; ++Bone)
	{
		Setup.Tail.Add(*FString::Printf(TEXT("schwanz_%d"), Bone));
	}
	Setup.TailSweep = 16.0f;
	Setup.Crest.Reset();
	Setup.Legs.Reset();
	for (const TCHAR* Side : { TEXT("l"), TEXT("r") })
	{
		FVaelGroundLimb Front;
		Front.Upper = *FString::Printf(TEXT("oberarm_%s"), Side);
		Front.Lower = *FString::Printf(TEXT("unterarm_%s"), Side);
		Front.End = *FString::Printf(TEXT("mittelhand_%s"), Side);
		Setup.Legs.Add(Front);
		FVaelGroundLimb Hind;
		Hind.Upper = *FString::Printf(TEXT("oberschenkel_%s"), Side);
		Hind.Lower = *FString::Printf(TEXT("unterschenkel_%s"), Side);
		Hind.End = *FString::Printf(TEXT("mittelfuss_%s"), Side);
		Setup.Legs.Add(Hind);
	}
}

UVaelRudelfuehrerData::UVaelRudelfuehrerData()
{
	DisplayName = LOCTEXT("Rudelfuehrer", "Blütenmähne");
	KindId = TEXT("Rudelfuehrer");
	CreatureClass = AVaelRudelfuehrer::StaticClass();
	SetSturmLynxAssets(*this, TEXT("Rudelfuehrer"));
	const auto Clip = [](const TCHAR* Name)
	{
		return TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(FString::Printf(
			TEXT("/Game/Vael/Kreaturen/Wurzelforst/Rudelfuehrer/A_Rudelfuehrer_%s.A_Rudelfuehrer_%s"), Name, Name)));
	};
	RoarAnimation = Clip(TEXT("Bruellen"));
	VineAnimation = Clip(TEXT("Rankenschuss"));
	SwipeAnimation = Clip(TEXT("Prankenhieb"));
	// At 1.35 it stands about 60 % taller than the basic lynx, the lion among its pack
	BodyScale = 1.35f;
	WalkAnimationSpeed = 88.0f;
	RunAnimationSpeed = 294.0f;
	WalkSpeed = 180.0f;
	MoveSpeed = 600.0f;
	AmbushSink = 22.0f;
	// A leader: much tougher than its pack, wakes them all when it is hit
	MaxHealth = 340.0f;
	CollisionRadius = 86.0f;
	CollisionHalfHeight = 100.0f;
	BiteRange = 290.0f;
	BiteDamage = 10.0f;
	PounceDamage = 18.0f;
	PounceRange = FVector2D(420.0f, 950.0f);
	AggroRange = 2200.0f;
	BodyColor = FLinearColor(0.5f, 0.3f, 0.15f);
}

UVaelKelchreisserData::UVaelKelchreisserData()
{
	DisplayName = LOCTEXT("Kelchreisser", "Kelchreißer");
	KindId = TEXT("Kelchreisser");
	CreatureClass = AVaelKelchreisser::StaticClass();
	// About a dozen in the forest, each the elite of its territory (Boris 2026-10-29)
	Rank = EVaelCreatureRank::Elite;
	const TCHAR* Folder = TEXT("/Game/Vael/Kreaturen/Kelchreisser/");
	KelchMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(FString(Folder) + TEXT("SK_Kelchreisser.SK_Kelchreisser")));
	const auto Animation = [Folder](const TCHAR* Name)
	{
		return TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(FString::Printf(TEXT("%sA_Kelchreisser_%s.A_Kelchreisser_%s"), Folder, Name, Name)));
	};
	IdleAnimation = Animation(TEXT("Stehen_Idle"));
	GallopAnimation = Animation(TEXT("Galopp"));
	WalkAnimation = Animation(TEXT("Gehen_Aufrecht"));
	SwipeAnimation = Animation(TEXT("Prankenhieb"));
	ClawAnimation = Animation(TEXT("Klaue"));
	BiteAnimation = Animation(TEXT("Biss"));
	LeapAnimation = Animation(TEXT("Sprung"));
	LurkAnimation = Animation(TEXT("Lauern"));
	ScreamAnimation = Animation(TEXT("Schrei"));

	// Almost a boss: three times this as an elite (the Glutkoenigin has 1300); heavy, it hardly staggers or flies
	MaxHealth = 380.0f;
	MoveSpeed = 880.0f;
	CollisionRadius = 180.0f;
	CollisionHalfHeight = 220.0f;
	KnockbackMultiplier = 0.15f;
	StaggerMultiplier = 0.3f;
	StunMultiplier = 0.5f;
	PullMultiplier = 0.2f;
	// Plant and flesh: fire hurts, earth glances off its hide
	ElementMultipliers.Add(EVaelElement::Fire, 1.3f);
	ElementMultipliers.Add(EVaelElement::Earth, 0.8f);
	// It never sees: the night makes the forest quieter, so it hears further
	DayAwareness = 0.9f;
	NightAwareness = 1.25f;
	HealthOrbChance = 1.0f;
	BodyColor = FLinearColor(0.2f, 0.1f, 0.25f);
}

UVaelPfuhlnatterData::UVaelPfuhlnatterData()
{
	DisplayName = LOCTEXT("Pfuhlnatter", "Pfuhlnatter");
	KindId = TEXT("Pfuhlnatter");
	CreatureClass = AVaelPfuhlnatter::StaticClass();
	const TCHAR* Folder = TEXT("/Game/Vael/Kreaturen/Pfuhlnatter/");
	NatterMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(FString(Folder) + TEXT("SK_Pfuhlnatter.SK_Pfuhlnatter")));
	const auto Animation = [Folder](const TCHAR* Name)
	{
		return TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(FString::Printf(TEXT("%sA_Pfuhlnatter_%s.A_Pfuhlnatter_%s"), Folder, Name, Name)));
	};
	CrawlAnimation = Animation(TEXT("Kriechen"));
	RearAnimation = Animation(TEXT("Aufrichten"));
	ThreatenAnimation = Animation(TEXT("Kampf"));
	BiteAnimation = Animation(TEXT("Biss"));
	LowerAnimation = Animation(TEXT("Ablegen"));
	DeathAnimation = Animation(TEXT("Tod"));
	PoisonSource = TSoftObjectPtr<UVaelElementSource>(FSoftObjectPath(FString(Folder) + TEXT("DA_ElementSource_Gift.DA_ElementSource_Gift")));

	// Big and tough, but slow on land; a moor animal, so water hardly hurts it
	MaxHealth = 150.0f;
	CollisionRadius = 60.0f;
	CollisionHalfHeight = 55.0f;
	ElementMultipliers.Add(EVaelElement::Water, 0.5f);
	AggroRange = 1500.0f;
	BodyColor = FLinearColor(0.55f, 0.08f, 0.2f);
	// Materials (gland, fang, throat sac, scales, shed skin) come with their own package
}

UVaelVeilMonkeyData::UVaelVeilMonkeyData()
{
	// Shows itself at dusk and in the night
	DayAwareness = 0.6f;
	NightAwareness = 1.3f;
	DisplayName = LOCTEXT("VeilMonkey", "Schleieraffe");
	CompendiumId = TEXT("Schleieraffe");
	KindId = TEXT("Schleieraffe");
	CreatureClass = AVaelVeilMonkey::StaticClass();
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Aschenmark/Schleieraffe/SK_Schleieraffe.SK_Schleieraffe")));

	// Small, quick and frail; it lives on not being found
	MaxHealth = 30.0f;
	MoveSpeed = 520.0f;
	CollisionRadius = 34.0f;
	CollisionHalfHeight = 45.0f;
	ElementMultipliers.Add(EVaelElement::Fire, 1.3f);
	AggroRange = 1800.0f;
	bCanBeMarked = false;
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Schleierpelz.DA_Material_Schleierpelz"), 0.6f));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Glimmauge.DA_Material_Glimmauge"), 0.3f));
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Klammerfinger.DA_Material_Klammerfinger"), 0.12f));
	HealthOrbChance = 0.0f;
	ManaOrbChance = 0.0f;
	BodyColor = FLinearColor(0.03f, 0.03f, 0.035f);
}

UVaelDraculaupeData::UVaelDraculaupeData()
{
	// Crawls out at night
	DayAwareness = 0.8f;
	NightAwareness = 1.2f;
	DisplayName = LOCTEXT("Draculaupe", "Draculaupe");
	CompendiumId = TEXT("Draculaupe");
	KindId = TEXT("Draculaupe");
	CreatureClass = AVaelDraculaupe::StaticClass();
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Wurzelforst/Draculaupe/SK_Draculaupe.SK_Draculaupe")));
	CocoonMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Vael/Requisiten/Wurzelforst/DraculaupeKokon/SM_DraculaupeKokon.SM_DraculaupeKokon")));
	MothData = UVaelBloodMothData::StaticClass();

	// Slow and frail; its cocoon is what takes the damage
	MaxHealth = 45.0f;
	MoveSpeed = 150.0f;
	CollisionRadius = 42.0f;
	CollisionHalfHeight = 42.0f;
	ElementMultipliers.Add(EVaelElement::Fire, 1.4f);
	AggroRange = 1100.0f;
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Rotnoppe.DA_Material_Rotnoppe"), 0.6f));
	CocoonLoot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Kokonseide.DA_Material_Kokonseide"), 1.0f, 1, 2));
	HealthOrbChance = 0.0f;
	ManaOrbChance = 0.0f;
	BodyColor = FLinearColor(0.35f, 0.6f, 0.5f);
}

UVaelTauraupeData::UVaelTauraupeData()
{
	// Belongs to the dew of the morning
	DayAwareness = 1.0f;
	NightAwareness = 0.8f;
	DisplayName = LOCTEXT("Tauraupe", "Tauraupe");
	CompendiumId = TEXT("Tauraupe");
	KindId = TEXT("Tauraupe");
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Wurzelforst/Tauraupe/SK_Tauraupe.SK_Tauraupe")));
	CocoonMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Vael/Requisiten/Wurzelforst/TauraupeKokon/SM_TauraupeKokon.SM_TauraupeKokon")));
	MothData = UVaelDewMothData::StaticClass();

	// Harmless: it wanders on its hind end, slower still, and calls nobody
	MoveSpeed = 90.0f;
	bSeeksPlayers = false;
	bAlarms = false;
	ThreadColor = FLinearColor(0.95f, 0.97f, 1.0f);
	Loot.Reset();
	bCanBeMarked = false;
}

UVaelBloodMothData::UVaelBloodMothData()
{
	// Flies at night, drawn to light
	DayAwareness = 0.6f;
	NightAwareness = 1.4f;
	DisplayName = LOCTEXT("BloodMoth", "Nosferalter");
	CompendiumId = TEXT("Nosferalter");
	KindId = TEXT("Nosferalter");
	CreatureClass = AVaelBloodMoth::StaticClass();
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Wurzelforst/Nosferalter/SK_Nosferalter.SK_Nosferalter")));

	// Far tougher than the cocoon it came from
	MaxHealth = 320.0f;
	MoveSpeed = 520.0f;
	CollisionRadius = 55.0f;
	CollisionHalfHeight = 60.0f;
	ElementMultipliers.Add(EVaelElement::Air, 1.3f);
	ElementMultipliers.Add(EVaelElement::Fire, 1.2f);
	KnockbackMultiplier = 0.6f;
	Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Blutschuppen.DA_Material_Blutschuppen"), 1.0f, 1, 2));
	HealthOrbChance = 0.0f;
	ManaOrbChance = 0.0f;
	BodyColor = FLinearColor(0.5f, 0.05f, 0.08f);

	const auto AddBloom = [this](EVaelBloomKind Kind, const FText& Name, const TCHAR* MeshPath, float Chance)
	{
		FVaelRainBloomKind& Bloom = Blooms.AddDefaulted_GetRef();
		Bloom.Kind = Kind;
		Bloom.DisplayName = Name;
		Bloom.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(MeshPath));
		Bloom.Chance = Chance;
		return &Bloom;
	};

	// The bad kinds are the common ones
	FVaelRainBloomKind* Thorn = AddBloom(EVaelBloomKind::Thorn, LOCTEXT("ThornBloom", "Dornkelch"), TEXT("/Game/Vael/Requisiten/Wurzelforst/Dornkelch/SM_Dornkelch.SM_Dornkelch"), 0.40f);
	Thorn->Radius = 170.0f;
	Thorn->Amount = 4.0f;
	Thorn->Interval = 1.0f;

	FVaelRainBloomKind* Slumber = AddBloom(EVaelBloomKind::Slumber, LOCTEXT("SlumberBloom", "Schlummerkelch"), TEXT("/Game/Vael/Requisiten/Wurzelforst/Schlummerkelch/SM_Schlummerkelch.SM_Schlummerkelch"), 0.30f);
	Slumber->Radius = 210.0f;
	Slumber->Amount = 0.3f;

	FVaelRainBloomKind* Heal = AddBloom(EVaelBloomKind::Heal, LOCTEXT("HealBloom", "Heilkelch"), TEXT("/Game/Vael/Requisiten/Wurzelforst/Heilkelch/SM_Heilkelch.SM_Heilkelch"), 0.18f);
	Heal->Amount = 25.0f;
	Heal->GlowColor = FLinearColor(1.0f, 0.95f, 0.75f);

	FVaelRainBloomKind* Harvest = AddBloom(EVaelBloomKind::Harvest, LOCTEXT("HarvestBloom", "Erntekelch"), TEXT("/Game/Vael/Requisiten/Wurzelforst/Erntekelch/SM_Erntekelch.SM_Erntekelch"), 0.12f);
	Harvest->Loot.Add(FVaelLootEntry(TEXT("/Game/Vael/Items/Materials/DA_Material_Kelchkapsel.DA_Material_Kelchkapsel"), 1.0f, 1, 2));
}

UVaelDewMothData::UVaelDewMothData()
{
	// Flies in the morning dew, rests at night
	DayAwareness = 1.0f;
	NightAwareness = 0.6f;
	DisplayName = LOCTEXT("DewMoth", "Taufalter");
	CompendiumId = TEXT("Taufalter");
	KindId = TEXT("Taufalter");
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Wurzelforst/Taufalter/SK_Taufalter.SK_Taufalter")));

	// Its rain heals, and only the good flowers grow under it
	bHealingRain = true;
	DropAmount = 4.0f;
	DropColor = FLinearColor(0.55f, 0.85f, 1.0f);
	Loot.Reset();
	bCanBeMarked = false;
	BodyColor = FLinearColor(0.4f, 0.75f, 0.7f);

	Blooms.RemoveAll([](const FVaelRainBloomKind& Bloom) { return Bloom.Kind == EVaelBloomKind::Thorn || Bloom.Kind == EVaelBloomKind::Slumber; });
	for (FVaelRainBloomKind& Bloom : Blooms)
	{
		Bloom.Chance = Bloom.Kind == EVaelBloomKind::Heal ? 0.6f : 0.4f;
	}
}


UVaelThistleSpiderData::UVaelThistleSpiderData()
{
	DisplayName = LOCTEXT("ThistleSpider", "Distelspinne");
	KindId = TEXT("Distelspinne");
	CreatureClass = AVaelThistleSpider::StaticClass();
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Wurzelforst/Distelspinne/SK_Distelspinne.SK_Distelspinne")));
	// A plant: fire hurts more, water little
	MaxHealth = 120.0f;
	MoveSpeed = 360.0f;
	CollisionRadius = 60.0f;
	CollisionHalfHeight = 50.0f;
	ElementMultipliers.Add(EVaelElement::Fire, 1.5f);
	ElementMultipliers.Add(EVaelElement::Water, 0.8f);
	AggroRange = 1600.0f;
	BodyColor = FLinearColor(0.55f, 0.6f, 0.5f);
	HealthOrbChance = 0.2f;
	ManaOrbChance = 0.2f;
}

UVaelThistleSeedlingData::UVaelThistleSeedlingData()
{
	DisplayName = LOCTEXT("ThistleSeedling", "Distelsämling");
	KindId = TEXT("Distelsaemling");
	CreatureClass = AVaelThistleSeedling::StaticClass();
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Wurzelforst/Distelsaemling/SK_Distelsaemling.SK_Distelsaemling")));
	MaxHealth = 9.0f;
	MoveSpeed = 520.0f;
	CollisionRadius = 18.0f;
	CollisionHalfHeight = 16.0f;
	ElementMultipliers.Add(EVaelElement::Fire, 2.0f);
	AggroRange = 2200.0f;
	KnockbackMultiplier = 1.6f;
	BodyColor = FLinearColor(0.55f, 0.6f, 0.5f);
	HealthOrbChance = 0.03f;
	ManaOrbChance = 0.04f;
}

#undef LOCTEXT_NAMESPACE
