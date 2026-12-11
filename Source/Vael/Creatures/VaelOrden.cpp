// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelOrden.h"
#include "AbilitySystemComponent.h"
#include "Combat/VaelAttributeSet.h"
#include "Combat/VaelCombatStatics.h"
#include "Combat/VaelGroundStrike.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Creatures/VaelPollenBurst.h"
#include "Creatures/VaelSequenceAnimInstance.h"
#include "Creatures/VaelTropfseuche.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Magic/VaelMagicSettings.h"
#include "Magic/VaelSpellProjectile.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/VaelCharacter.h"
#include "UI/VaelCombatTextSubsystem.h"
#include "Vael.h"

#define LOCTEXT_NAMESPACE "VaelOrden"

namespace
{
	/** Nid violet of the Orden (bright: their weapons carry the Nid openly) */
	const FLinearColor OrdenNid(0.55f, 0.12f, 0.95f);

	/** Fallen brothers the confessor may raise again (absolution): where, when, which rank */
	struct FOrdenGefallen
	{
		TWeakObjectPtr<UWorld> World;
		EVaelOrdenRang Rang = EVaelOrdenRang::Wachsmund;
		FVector Location = FVector::ZeroVector;
		FRotator Rotation = FRotator::ZeroRotator;
		float Time = 0.0f;
		bool bUsed = false;
	};
	TArray<FOrdenGefallen> GOrdenGefallen;

	/** How long a fallen brother can still be raised (s) */
	constexpr float AbsolutionMaxAge = 45.0f;
	/** Nid blood: dark wine red with a violet sheen */
	const FLinearColor OrdenBlut(0.38f, 0.02f, 0.12f);
	const FLinearColor KnochenFarbe(0.79f, 0.73f, 0.63f);

	/** Turns the gear upright on the hand bones (pitch and roll in degrees; -VaelOrdenGriff=P,R tries others) */
	float GearPitch = 0.0f;
	float GearRoll = 90.0f;

	/** Loads a static mesh by its package path ("/Game/.../SM_X"), adding the object name LoadObject needs */
	UStaticMesh* LoadMesh(const FString& Path)
	{
		if (Path.IsEmpty())
		{
			return nullptr;
		}
		const FString Full = Path.Contains(TEXT(".")) ? Path : Path + TEXT(".") + FPaths::GetBaseFilename(Path);
		return LoadObject<UStaticMesh>(nullptr, *Full, nullptr, LOAD_Quiet | LOAD_NoWarn);
	}

	FVaelOrdenGrip MakeGrip(const FQuat& Turn, const FVector& Point, const FVector& Palm, float Along)
	{
		FVaelOrdenGrip Grip;
		Grip.Along = Along;
		Grip.Turn = Turn;
		Grip.Point = Point;
		Grip.Palm = Palm;
		Grip.bSet = true;
		return Grip;
	}

	FVaelNightAttack MakeOrdenAttack(FName Clip, FVector2D Range, float HitTime, float Reach, float HitRadius, float Damage, float Cooldown,
		float Lunge = 0.0f, EVaelElement Element = EVaelElement::Mark, float Stun = 0.0f)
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

	float CorruptionOf(const AActor* Actor)
	{
		const AVaelCharacter* Player = Cast<AVaelCharacter>(Actor);
		const UAbilitySystemComponent* AbilitySystem = Player != nullptr ? Player->GetAbilitySystemComponent() : nullptr;
		return AbilitySystem != nullptr ? AbilitySystem->GetNumericAttribute(UVaelAttributeSet::GetCorruptionAttribute()) : 0.0f;
	}
}

// ------------------------------------------------------------------ Data

UVaelOrdenData::UVaelOrdenData()
{
	CreatureClass = AVaelOrdensmann::StaticClass();
	AssetRegion = TEXT("Orden");
	DayAwareness = 1.0f;
	NightAwareness = 1.0f;
	AggroRange = 1600.0f;
	TurnRate = 160.0f;
	AttackPause = 1.0f;
	SizeRange = FVector2D(0.95f, 1.05f);
	// Their own movements (orden_clips.py, 2026-11-30): stiff and upright, hands folded, the head tilted and snapping round;
	// a slow solemn stride instead of the undead lurch. The stride covers ~35 cm/s at the model's size and may play
	// at most 1.6 times as fast, so the Orden walks slowly and deliberately
	IdleClip = TEXT("Orden_Idle");
	MoveClip = TEXT("Schreiten");
	HitClip = TEXT("Treffer");
	// Sinks onto its knees and slumps forward, arms close to the body (no tearing of the Tripo bodies)
	DeathClip = TEXT("Orden_Tod");
	LookBone = TEXT("head");
	LookMaxYaw = 60.0f;
	TwitchBones = { TEXT("head") };
	TwitchAngle = 6.0f;
	// The Orden drinks the Nid: it hurts them less, salt and light-born water more is left to later
	ElementMultipliers.Add(EVaelElement::Mark, 0.6f);
}

UVaelOrdenPilgerData::UVaelOrdenPilgerData()
{
	DisplayName = LOCTEXT("Pilger", "Pilger der Narbe");
	KindId = TEXT("Orden_Pilger");
	CompendiumId = KindId;
	AssetName = TEXT("O_Pilger");
	Rang = EVaelOrdenRang::Pilger;
	MaxHealth = 35.0f;
	MoveSpeed = 50.0f;
	MoveClipSpeed = 32.0f;
	CollisionRadius = 28.0f;
	CollisionHalfHeight = 88.0f;
	KeepDistance = 400.0f;
	AggroRange = 900.0f;
	// The pilgrim prays: bowed head, clasped hands
	IdleClip = TEXT("Beten");
}

UVaelOrdenWachsmundData::UVaelOrdenWachsmundData()
{
	DisplayName = LOCTEXT("Wachsmund", "Wachsmund");
	KindId = TEXT("Orden_Wachsmund");
	CompendiumId = KindId;
	AssetName = TEXT("O_Wachsmund");
	Rang = EVaelOrdenRang::Wachsmund;
	MaxHealth = 190.0f;
	MoveSpeed = 58.0f;
	MoveClipSpeed = 46.8f;
	CollisionRadius = 36.0f;
	CollisionHalfHeight = 97.0f;
	KeepDistance = 90.0f;
	KnockbackMultiplier = 0.45f;
	// The seal mace: a hot wax seal on the prey stuns it for a moment
	Attacks.Add(MakeOrdenAttack(TEXT("Wucht_Hieb"), FVector2D(0.0f, 150.0f), 0.6f, 85.0f, 100.0f, 22.0f, 2.8f, 70.0f, EVaelElement::Earth, 0.9f));
	Attacks.Add(MakeOrdenAttack(TEXT("Wucht_Stoss"), FVector2D(0.0f, 120.0f), 0.4f, 70.0f, 85.0f, 11.0f, 1.7f, 0.0f, EVaelElement::Earth));
	// The brand: only on a sealed prey - a burning mark, the Orden strikes the branded harder (Boris 2026-11-30)
	FVaelNightAttack Brand = MakeOrdenAttack(TEXT("Brandmal"), FVector2D(0.0f, 150.0f), 0.45f, 75.0f, 85.0f, 8.0f, 6.0f, 30.0f, EVaelElement::Fire);
	Brand.bOnlyStunnedPrey = true;
	Attacks.Insert(Brand, 0);
	WeaponMesh = TEXT("/Game/Vael/Requisiten/Orden/SM_Orden_Siegelstab");
	OffhandMesh = TEXT("/Game/Vael/Requisiten/Orden/SM_Orden_Brandeisen");
	OffhandGrip = MakeGrip(FQuat(-0.7720f, -0.6357f, 0.0f, 0.0f), FVector(0.0f, 0.0f, 3.0f), FVector(0.058f, -0.846f, -0.109f), 1.97f);
	WeaponGrip = MakeGrip(FQuat(0.0f, 0.0f, 0.0620f, 0.9981f), FVector(0.0f, 0.0f, 8.0f), FVector(-0.139f, -0.310f, -0.095f), 1.48f);
	// Bulky: broad stance, every step lands hard, the shoulders roll
	IdleClip = TEXT("Wucht_Idle");
	MoveClip = TEXT("Wucht_Schreiten");
}

UVaelOrdenPredigerData::UVaelOrdenPredigerData()
{
	DisplayName = LOCTEXT("Prediger", "Prediger der Narbe");
	KindId = TEXT("Orden_Prediger");
	CompendiumId = KindId;
	AssetName = TEXT("O_Prediger");
	Rang = EVaelOrdenRang::Prediger;
	MaxHealth = 90.0f;
	MoveSpeed = 50.0f;
	MoveClipSpeed = 52.4f;
	// Moves like the mage, a human walk and hand-driven casting, only stranger
	IdleClip = TEXT("Prediger_Idle");
	MoveClip = TEXT("Prediger_Gehen");
	CollisionRadius = 30.0f;
	CollisionHalfHeight = 99.0f;
	KeepDistance = 560.0f;
	// Fire = Nid bolt, Earth = a line of bone spikes
	Attacks.Add(MakeOrdenAttack(TEXT("Nidgeschoss"), FVector2D(250.0f, 1300.0f), 0.5f, 0.0f, 0.0f, 0.0f, 2.6f, 0.0f, EVaelElement::Fire));
	Attacks.Add(MakeOrdenAttack(TEXT("Knochenruf"), FVector2D(200.0f, 900.0f), 0.8f, 0.0f, 0.0f, 0.0f, 8.0f, 0.0f, EVaelElement::Earth));
	Attacks.Add(MakeOrdenAttack(TEXT("Krallenhieb"), FVector2D(0.0f, 110.0f), 0.4f, 60.0f, 80.0f, 8.0f, 2.0f));
	FocusMesh = TEXT("/Game/Vael/Requisiten/Orden/SM_Orden_Predigtbuch");
}

UVaelOrdenRauchtraegerData::UVaelOrdenRauchtraegerData()
{
	DisplayName = LOCTEXT("Rauchtraeger", "Rauchträger");
	KindId = TEXT("Orden_Rauchtraeger");
	CompendiumId = KindId;
	AssetName = TEXT("O_Rauchtraeger");
	Rang = EVaelOrdenRang::Rauchtraeger;
	MaxHealth = 110.0f;
	MoveSpeed = 52.0f;
	MoveClipSpeed = 34.4f;
	CollisionRadius = 32.0f;
	CollisionHalfHeight = 97.0f;
	KeepDistance = 380.0f;
	// Swinging the censer: the cloud lands among his brothers in front of him
	Attacks.Add(MakeOrdenAttack(TEXT("Schwenken"), FVector2D(150.0f, 1000.0f), 0.6f, 0.0f, 0.0f, 0.0f, 9.0f, 0.0f, EVaelElement::Air));
	Attacks.Add(MakeOrdenAttack(TEXT("Kratzen"), FVector2D(0.0f, 110.0f), 0.4f, 60.0f, 80.0f, 8.0f, 2.0f));
	WeaponMesh = TEXT("/Game/Vael/Requisiten/Orden/SM_Orden_Weihrauchfass");
	WeaponGrip = MakeGrip(FQuat(0.0f, 0.0f, 0.2883f, 0.9576f), FVector::ZeroVector, FVector(-0.068f, -0.411f, 0.134f), 1.51f);
	IdleClip = TEXT("Halten_Idle");
	MoveClip = TEXT("Halten_Schreiten");
}

UVaelOrdenNarbenschwesterData::UVaelOrdenNarbenschwesterData()
{
	DisplayName = LOCTEXT("Narbenschwester", "Narbenschwester");
	KindId = TEXT("Orden_Narbenschwester");
	CompendiumId = KindId;
	AssetName = TEXT("O_Narbenschwester");
	Rang = EVaelOrdenRang::Narbenschwester;
	MaxHealth = 130.0f;
	MoveSpeed = 55.0f;
	MoveClipSpeed = 36.2f;
	CollisionRadius = 32.0f;
	CollisionHalfHeight = 101.0f;
	KeepDistance = 480.0f;
	BoltDamage = 10.0f;
	BoltsPerCast = 3;
	BloodCost = 0.05f;
	SpikeCount = 8;
	SpikeDamage = 20.0f;
	Attacks.Add(MakeOrdenAttack(TEXT("Blutschnitt"), FVector2D(200.0f, 1100.0f), 0.9f, 0.0f, 0.0f, 0.0f, 3.4f, 0.0f, EVaelElement::Fire));
	Attacks.Add(MakeOrdenAttack(TEXT("Schnitt"), FVector2D(0.0f, 120.0f), 0.4f, 70.0f, 85.0f, 12.0f, 1.8f, 40.0f));
	WeaponMesh = TEXT("/Game/Vael/Requisiten/Orden/SM_Orden_Ritualsichel");
	WeaponGrip = MakeGrip(FQuat(0.0665f, 0.3499f, -0.2376f, 0.9037f), FVector::ZeroVector, FVector(-0.079f, -0.386f, 0.061f), 1.34f);
	IdleClip = TEXT("Halten_Idle");
	MoveClip = TEXT("Halten_Schreiten");
}

UVaelOrdenSiegelwaechterData::UVaelOrdenSiegelwaechterData()
{
	DisplayName = LOCTEXT("Siegelwaechter", "Siegelwächter");
	KindId = TEXT("Orden_Siegelwaechter");
	CompendiumId = KindId;
	AssetName = TEXT("O_Siegelwaechter");
	Rang = EVaelOrdenRang::Siegelwaechter;
	MaxHealth = 320.0f;
	// Ducked behind the shield, heavy and slow
	MoveSpeed = 38.0f;
	MoveClipSpeed = 31.2f;
	CollisionRadius = 40.0f;
	CollisionHalfHeight = 106.0f;
	KeepDistance = 100.0f;
	KnockbackMultiplier = 0.25f;
	AggroRange = 2200.0f;
	// Sealing: a heavy blow that holds its prey; no magic
	Attacks.Add(MakeOrdenAttack(TEXT("Schildstoss"), FVector2D(0.0f, 170.0f), 0.6f, 95.0f, 115.0f, 30.0f, 3.2f, 60.0f, EVaelElement::Earth, 1.6f));
	Attacks.Add(MakeOrdenAttack(TEXT("Packen"), FVector2D(0.0f, 130.0f), 0.7f, 80.0f, 90.0f, 14.0f, 4.0f, 0.0f, EVaelElement::Earth, 0.8f));
	OffhandMesh = TEXT("/Game/Vael/Requisiten/Orden/SM_Orden_Turmschild");
	OffhandGrip = MakeGrip(FQuat(0.0f, 0.0f, -0.6293f, 0.7771f), FVector(0.0f, -12.0f, 22.0f), FVector(0.358f, -0.407f, -0.471f), 1.67f);
	IdleClip = TEXT("Schild_Idle");
	MoveClip = TEXT("Schild_Schreiten");
}

UVaelOrdenBeichtvaterData::UVaelOrdenBeichtvaterData()
{
	DisplayName = LOCTEXT("Beichtvater", "Beichtvater");
	KindId = TEXT("Orden_Beichtvater");
	CompendiumId = KindId;
	AssetName = TEXT("O_Beichtvater");
	Rang = EVaelOrdenRang::Beichtvater;
	MaxHealth = 420.0f;
	// Slow: he glides, the long neck sweeping from side to side
	MoveSpeed = 40.0f;
	MoveClipSpeed = 40.0f;
	CollisionRadius = 40.0f;
	CollisionHalfHeight = 112.0f;
	KeepDistance = 520.0f;
	KnockbackMultiplier = 0.2f;
	AggroRange = 2000.0f;
	// The legs move nothing under the mantle: he glides, and stands still in his idle
	IdleClip = TEXT("Stab_Idle");
	DeathClip = TEXT("Stab_Tod");
	MoveClip = TEXT("Stab_Gleiten");
	BoltDamage = 16.0f;
	Attacks.Add(MakeOrdenAttack(TEXT("Stab_Beschwoeren"), FVector2D(200.0f, 1200.0f), 0.9f, 0.0f, 0.0f, 0.0f, 9.0f, 0.0f, EVaelElement::Earth));
	Attacks.Add(MakeOrdenAttack(TEXT("Stab_Beschwoeren"), FVector2D(250.0f, 1300.0f), 0.9f, 0.0f, 0.0f, 0.0f, 3.0f, 0.0f, EVaelElement::Fire));
	Attacks.Add(MakeOrdenAttack(TEXT("Stabstoss"), FVector2D(0.0f, 140.0f), 0.4f, 90.0f, 100.0f, 16.0f, 2.0f));
	WeaponMesh = TEXT("/Game/Vael/Requisiten/Orden/SM_Orden_Siegelkreisstab");
	WeaponGrip = MakeGrip(FQuat(0.0f, 0.0f, 0.1479f, 0.9890f), FVector::ZeroVector, FVector(-0.185f, -0.421f, -0.232f), 1.13f);
}

// ------------------------------------------------------------------ Seal circle

AVaelSiegelkreis::AVaelSiegelkreis()
{
	PrimaryActorTick.bCanEverTick = true;
	Ring = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ring"));
	Ring->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ring->SetCastShadow(false);
	RootComponent = Ring;
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Ring);
	Glow->SetCastShadows(false);
	Glow->SetLightColor(OrdenNid);
	Glow->SetIntensity(0.0f);
}

AVaelSiegelkreis* AVaelSiegelkreis::Place(AActor* InCaster, const FVector& GroundLocation, const UVaelOrdenData* Data)
{
	UWorld* World = InCaster != nullptr ? InCaster->GetWorld() : nullptr;
	if (World == nullptr || Data == nullptr)
	{
		return nullptr;
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVaelSiegelkreis* Circle = World->SpawnActor<AVaelSiegelkreis>(GroundLocation + FVector(0.0f, 0.0f, 2.0f), FRotator::ZeroRotator, Parameters);
	if (Circle == nullptr)
	{
		return nullptr;
	}
	Circle->Caster = InCaster;
	Circle->Radius = Data->SealRadius;
	Circle->Lifetime = Data->SealSeconds;
	Circle->ManaDrain = Data->SealManaDrain;
	Circle->Damage = Data->SealDamage;
	Circle->Ring->SetWorldScale3D(FVector(Circle->Radius / 50.0f, Circle->Radius / 50.0f, 0.012f));
	Circle->Look = UVaelTropfseuche::MakeLumpLook(Circle, EVaelSeuchenStamm::Nid);
	if (Circle->Look != nullptr)
	{
		Circle->Look->SetVectorParameterValue(TEXT("Farbe"), OrdenNid);
		Circle->Look->SetScalarParameterValue(TEXT("Wabern"), 0.0f);
		Circle->Ring->SetMaterial(0, Circle->Look);
	}
	Circle->Glow->SetAttenuationRadius(Circle->Radius * 2.0f);
	Circle->Glow->SetRelativeLocation(FVector(0.0f, 0.0f, 3000.0f));
	UE_LOG(LogVael, Log, TEXT("'%s' lays a seal circle at %s"), *GetNameSafe(InCaster), *GroundLocation.ToCompactString());
	return Circle;
}

void AVaelSiegelkreis::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float Shown = FMath::Clamp(Age / 0.8f, 0.0f, 1.0f) * FMath::Clamp((Lifetime - Age) / 0.8f, 0.0f, 1.0f);
	const float Beat = 0.65f + 0.35f * FMath::Sin(Age * 4.5f);
	if (Look != nullptr)
	{
		Look->SetScalarParameterValue(TEXT("Staerke"), 2.5f * Shown * Beat);
		Look->SetScalarParameterValue(TEXT("Sichtbar"), Shown);
	}
	Glow->SetIntensity(7.0f * Shown * Beat);
	if (Age >= Lifetime)
	{
		Destroy();
		return;
	}
	// Armed once it glows fully: every half second it sucks mana out of whoever stands in it
	if (Age > 0.8f && Age >= NextTick)
	{
		NextTick = Age + 0.5f;
		for (TActorIterator<AVaelCharacter> It(GetWorld()); It; ++It)
		{
			if (It->IsDowned() || FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) > Radius + It->GetSimpleCollisionRadius())
			{
				continue;
			}
			if (UAbilitySystemComponent* AbilitySystem = It->GetAbilitySystemComponent())
			{
				const float Mana = AbilitySystem->GetNumericAttribute(UVaelAttributeSet::GetManaAttribute());
				AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetManaAttribute(), FMath::Max(0.0f, Mana - ManaDrain * 0.5f));
			}
			// The more Nid in a player, the more the circle draws out of him
			const float Corruption = CorruptionOf(*It);
			UVaelCombatStatics::DealDamage(Caster.Get(), *It, Damage * 0.5f * (1.0f + Corruption / 100.0f), EVaelElement::Mark);
		}
	}
}

// ------------------------------------------------------------------ Orden member

AVaelOrdensmann::AVaelOrdensmann()
{
}

TSubclassOf<UVaelCreatureData> AVaelOrdensmann::GetDefaultDataClass() const
{
	return UVaelOrdenData::StaticClass();
}

UVaelOrdenData* AVaelOrdensmann::GetRangData(EVaelOrdenRang Rang)
{
	switch (Rang)
	{
	case EVaelOrdenRang::Pilger:			return GetMutableDefault<UVaelOrdenPilgerData>();
	case EVaelOrdenRang::Prediger:			return GetMutableDefault<UVaelOrdenPredigerData>();
	case EVaelOrdenRang::Rauchtraeger:		return GetMutableDefault<UVaelOrdenRauchtraegerData>();
	case EVaelOrdenRang::Narbenschwester:	return GetMutableDefault<UVaelOrdenNarbenschwesterData>();
	case EVaelOrdenRang::Siegelwaechter:	return GetMutableDefault<UVaelOrdenSiegelwaechterData>();
	case EVaelOrdenRang::Beichtvater:		return GetMutableDefault<UVaelOrdenBeichtvaterData>();
	default:								return GetMutableDefault<UVaelOrdenWachsmundData>();
	}
}

EVaelOrdenRang AVaelOrdensmann::RangFromName(const FString& InName)
{
	const FString Name = InName.ToLower();
	return Name.StartsWith(TEXT("pi")) ? EVaelOrdenRang::Pilger
		: Name.StartsWith(TEXT("pr")) ? EVaelOrdenRang::Prediger
		: Name.StartsWith(TEXT("r")) ? EVaelOrdenRang::Rauchtraeger
		: Name.StartsWith(TEXT("n")) || Name.StartsWith(TEXT("sc")) ? EVaelOrdenRang::Narbenschwester
		: Name.StartsWith(TEXT("si")) ? EVaelOrdenRang::Siegelwaechter
		: Name.StartsWith(TEXT("b")) ? EVaelOrdenRang::Beichtvater : EVaelOrdenRang::Wachsmund;
}

void AVaelOrdensmann::BeginPlay()
{
	Super::BeginPlay();
	AttachGear();
	GlideTime = FMath::FRandRange(0.0f, 10.0f);
	UE_LOG(LogVael, Log, TEXT("'%s' is of the Orden der Narbe (%s)"), *GetName(), *GetCreatureName().ToString());
}

void AVaelOrdensmann::AttachGear()
{
	FString Griff;
	if (FParse::Value(FCommandLine::Get(), TEXT("-VaelOrdenGriff="), Griff, false))
	{
		FString P, R;
		if (Griff.Split(TEXT(","), &P, &R))
		{
			GearPitch = FCString::Atof(*P);
			GearRoll = FCString::Atof(*R);
		}
	}
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	auto Make = [this](const FString& Path, FName Socket, const FTransform& Offset) -> UStaticMeshComponent*
	{
		UStaticMesh* Mesh = LoadMesh(Path);
		if (Mesh == nullptr)
		{
			UE_CLOG(!Path.IsEmpty(), LogVael, Warning, TEXT("'%s': gear mesh missing: %s"), *GetName(), *Path);
			return nullptr;
		}
		UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this);
		Component->SetStaticMesh(Mesh);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (Socket.IsNone())
		{
			Component->SetupAttachment(GetRootComponent());
		}
		else
		{
			Component->SetupAttachment(GetMesh(), Socket);
		}
		Component->SetRelativeTransform(Offset);
		// The bones carry the rig's export scale: the gear keeps its own real size (times this one's size)
		Component->SetUsingAbsoluteScale(true);
		Component->RegisterComponent();
		Component->SetWorldScale3D(FVector(Size));
		return Component;
	};
	// The meshes stand along +Z with the grip at the origin; on the hand bones their Z points forward and up is the
	// bone's Y, so they are rolled up (found by looking at the test pictures 2026-11-30)
	// The left hand bone is mirrored: there the roll goes the other way (shield face forward)
	Weapon = Make(Data->WeaponMesh, TEXT("hand_r"), FTransform(FRotator(GearPitch, 0.0f, GearRoll)) * Data->WeaponOffset);
	Offhand = Make(Data->OffhandMesh, TEXT("hand_l"), FTransform(FRotator(GearPitch, 0.0f, -GearRoll)) * Data->OffhandOffset);
	GripWait = 0.25f;
	Focus = Make(Data->FocusMesh, NAME_None, FTransform(Data->FocusOffset));

	// Moving parts (Tools/Nachtwesen/orden_waffen.py cut them out; pivots in cm from the Blender log, Y mirrored)
	auto Part = [this](UStaticMeshComponent* Parent, const TCHAR* Path, const FVector& Pivot) -> UStaticMeshComponent*
	{
		UStaticMesh* Mesh = Parent != nullptr ? LoadMesh(Path) : nullptr;
		if (Mesh == nullptr)
		{
			return nullptr;
		}
		UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this);
		Component->SetStaticMesh(Mesh);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetupAttachment(Parent);
		Component->SetRelativeLocation(Pivot);
		Component->RegisterComponent();
		return Component;
	};
	if (Data->OffhandMesh.EndsWith(TEXT("Turmschild")))
	{
		Eye = Part(Offhand, TEXT("/Game/Vael/Requisiten/Orden/SM_Orden_Turmschild_Auge"), FVector(0.0f, -2.2f, 0.0f));
		// The tower shield stops the players' shots: a block the size of the shield that projectiles run into
		ShieldBlock = NewObject<UBoxComponent>(this);
		ShieldBlock->SetupAttachment(Offhand);
		ShieldBlock->SetBoxExtent(FVector(45.0f, 14.0f, 76.0f));
		ShieldBlock->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		ShieldBlock->SetCollisionObjectType(ECC_PhysicsBody);
		ShieldBlock->SetCollisionResponseToAllChannels(ECR_Ignore);
		ShieldBlock->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
		ShieldBlock->SetCanEverAffectNavigation(false);
		ShieldBlock->RegisterComponent();
		LidLeft = Part(Offhand, TEXT("/Game/Vael/Requisiten/Orden/SM_Orden_Turmschild_LidL"), FVector(-35.1f, 3.8f, 0.0f));
		LidRight = Part(Offhand, TEXT("/Game/Vael/Requisiten/Orden/SM_Orden_Turmschild_LidR"), FVector(35.1f, 3.8f, 0.0f));
		if (Eye != nullptr)
		{
			// The dragon eye: Nid violet with a glowing core, hidden behind the lids until they open
			EyeLook = UVaelTropfseuche::MakeLumpLook(this, EVaelSeuchenStamm::Nid, true);
			if (EyeLook != nullptr)
			{
				EyeLook->SetVectorParameterValue(TEXT("Farbe"), OrdenNid);
				Eye->SetMaterial(0, EyeLook);
			}
		}
	}
	if (Data->FocusMesh.EndsWith(TEXT("Predigtbuch")))
	{
		Cover = Part(Focus, TEXT("/Game/Vael/Requisiten/Orden/SM_Orden_Predigtbuch_Deckel"), FVector(-17.2f, 17.5f, 0.0f));
	}
}

void AVaelOrdensmann::PlaceInPalm(UStaticMeshComponent* Component, FName Hand, FName Finger, const FVaelOrdenGrip& Grip)
{
	if (Component == nullptr || !Grip.bSet || GetMesh()->GetBoneIndex(Hand) == INDEX_NONE || GetMesh()->GetBoneIndex(Finger) == INDEX_NONE)
	{
		return;
	}
	// The hand bones are not turned the same way on every rig in Unreal as in Blender, so the weapon is lined up once
	// in the world while the idle clip plays (as checked in Blender), and from then on rides fixed in the hand
	const FVector Wrist = GetMesh()->GetSocketLocation(Hand);
	const FVector Knuckles = GetMesh()->GetSocketLocation(Finger);
	const float HandLength = FVector::Dist(Wrist, Knuckles);
	const FQuat Facing = GetActorQuat();
	const FVector Palm = FMath::Lerp(Wrist, Knuckles, Grip.Along) + Facing.RotateVector(Grip.Palm) * HandLength;
	const FQuat Turn = Facing * Grip.Turn;
	Component->SetWorldLocationAndRotation(Palm - Turn.RotateVector(Grip.Point * Size), Turn);
}

void AVaelOrdensmann::TickOpening(float DeltaSeconds)
{
	const float Target = GetWorld()->GetTimeSeconds() < OpenUntil && !IsDead() ? 1.0f : 0.0f;
	OpenAmount = FMath::FInterpTo(OpenAmount, Target, DeltaSeconds, Target > OpenAmount ? 9.0f : 3.0f);
	// The lids swing outwards like doors, the cover swings open on the spine
	if (LidLeft != nullptr)
	{
		LidLeft->SetRelativeRotation(FRotator(0.0f, -95.0f * OpenAmount, 0.0f));
	}
	if (LidRight != nullptr)
	{
		LidRight->SetRelativeRotation(FRotator(0.0f, 95.0f * OpenAmount, 0.0f));
	}
	if (EyeLook != nullptr)
	{
		EyeLook->SetScalarParameterValue(TEXT("Staerke"), 0.3f + 4.0f * OpenAmount);
		EyeLook->SetScalarParameterValue(TEXT("Sichtbar"), 1.0f);
	}
	if (Cover != nullptr)
	{
		Cover->SetRelativeRotation(FRotator(0.0f, 140.0f * OpenAmount + 6.0f * OpenAmount * FMath::Sin(GlideTime * 9.0f), 0.0f));
	}
}

void AVaelOrdensmann::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TickCloud(DeltaSeconds);
	TickOpening(DeltaSeconds);
	GlideTime += DeltaSeconds;
	TickPrayer(DeltaSeconds);
	if (GetRang() == EVaelOrdenRang::Wachsmund)
	{
		TickBrands();
	}
	if (GetRang() != EVaelOrdenRang::Pilger)
	{
		TickAura(DeltaSeconds);
	}
	// Line the gear up in the palm once the idle clip has run for a moment
	if (GripWait > 0.0f && (GripWait -= DeltaSeconds) <= 0.0f)
	{
		const UVaelOrdenData* GripData = GetData<UVaelOrdenData>();
		PlaceInPalm(Weapon, TEXT("hand_r"), TEXT("middle_01_r"), GripData->WeaponGrip);
		PlaceInPalm(Offhand, TEXT("hand_l"), TEXT("middle_01_l"), GripData->OffhandGrip);
	}
	// The preacher's book floats beside him, bobbing and slowly turning
	if (Focus != nullptr && !IsDead())
	{
		const FVector Base = GetData<UVaelOrdenData>()->FocusOffset;
		Focus->SetRelativeLocation(Base + FVector(0.0f, 0.0f, 8.0f * FMath::Sin(GlideTime * 1.7f)));
		Focus->SetRelativeRotation(FRotator(0.0f, 15.0f * FMath::Sin(GlideTime * 0.6f), 4.0f * FMath::Sin(GlideTime * 1.1f)));
	}
}

float AVaelOrdensmann::GetOutgoingDamageMultiplier() const
{
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	const float Now = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : 0.0f;
	const float Boost = Now < BoostUntil ? BoostFactor : 1.0f;
	// the pilgrims' prayer (one step per praying pilgrim near) and a martyr's frenzy
	const float Prayer = 1.0f + Data->PrayerStep * PrayerSteps;
	const float Frenzy = Now < FrenzyUntil ? Data->MartyrBoost : 1.0f;
	return Super::GetOutgoingDamageMultiplier() * Boost * Prayer * Frenzy;
}

float AVaelOrdensmann::GetIncomingDamageMultiplier(const FGameplayTagContainer& DamageTags) const
{
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	return Super::GetIncomingDamageMultiplier(DamageTags) * FMath::Max(0.4f, 1.0f - Data->PrayerStep * PrayerSteps);
}

EVaelOrdenRang AVaelOrdensmann::GetRang() const
{
	return GetData<UVaelOrdenData>()->Rang;
}

bool AVaelOrdensmann::IsPraying() const
{
	return !IsDead() && GetRang() == EVaelOrdenRang::Pilger && FleeLeft <= 0.0f && GetWorld() != nullptr
		&& GetWorld()->GetTimeSeconds() >= BusyUntil;
}

void AVaelOrdensmann::TickPrayer(float DeltaSeconds)
{
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	const float Now = GetWorld()->GetTimeSeconds();
	if (GetRang() == EVaelOrdenRang::Pilger || IsDead())
	{
		PrayerSteps = 0;
		return;
	}
	if (Now < NextPrayerCheck)
	{
		return;
	}
	NextPrayerCheck = Now + 0.4f;
	int32 Count = 0;
	for (TActorIterator<AVaelOrdensmann> It(GetWorld()); It; ++It)
	{
		if (It->IsPraying() && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < Data->PrayerRadius)
		{
			++Count;
		}
	}
	const int32 Neu = FMath::Min(Count, Data->PrayerMaxSteps);
	UE_CLOG(Neu != PrayerSteps, LogVael, Log, TEXT("'%s': Gebet %d Stufen"), *GetName(), Neu);
	PrayerSteps = Neu;
}

void AVaelOrdensmann::TickAura(float DeltaSeconds)
{
	// Boris 2026-11-30: no lines, an aura on the ground round the one strengthened, wavering the harder the stronger
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bFrenzy = Now < FrenzyUntil;
	const bool bZeal = Now < ZealUntil;
	const float Wanted = IsDead() ? 0.0f : FMath::Min(1.0f, PrayerSteps / float(FMath::Max(1, Data->PrayerMaxSteps)) + (bFrenzy ? 0.6f : 0.0f)
		+ (bZeal ? 0.3f : 0.0f));
	AuraStrength = FMath::FInterpTo(AuraStrength, Wanted, DeltaSeconds, 3.0f);
	if (AuraStrength < 0.02f)
	{
		if (Aura != nullptr)
		{
			Aura->SetVisibility(false);
		}
		return;
	}
	if (Aura == nullptr)
	{
		static UStaticMesh* Kugel = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		if (Kugel == nullptr)
		{
			return;
		}
		Aura = NewObject<UInstancedStaticMeshComponent>(this);
		Aura->SetStaticMesh(Kugel);
		Aura->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Aura->SetCastShadow(false);
		Aura->SetUsingAbsoluteRotation(true);
		Aura->SetUsingAbsoluteScale(true);
		Aura->SetupAttachment(GetRootComponent());
		Aura->RegisterComponent();
		AuraLook = UVaelTropfseuche::MakeLumpLook(this, EVaelSeuchenStamm::Nid, true);
		if (AuraLook != nullptr)
		{
			Aura->SetMaterial(0, AuraLook);
		}
		for (int32 Index = 0; Index < 24; ++Index)
		{
			Aura->AddInstance(FTransform::Identity);
		}
	}
	Aura->SetVisibility(true);
	AuraTime += DeltaSeconds * (0.5f + 1.6f * AuraStrength);
	if (AuraLook != nullptr)
	{
		const FLinearColor Gebet = OrdenNid * (0.6f + 1.4f * AuraStrength) * (bZeal ? 1.6f : 1.0f);
		AuraLook->SetVectorParameterValue(TEXT("Farbe"), bFrenzy ? FLinearColor(1.4f, 0.05f, 0.08f) : Gebet);
	}
	// at the feet: the capsule's bottom, the motes circling, rising and falling, the ring breathing in and out
	const float Fuss = -GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.0f;
	const float Radius = (55.0f + 30.0f * AuraStrength) * Size;
	const int32 Anzahl = Aura->GetInstanceCount();
	for (int32 Index = 0; Index < Anzahl; ++Index)
	{
		const float Winkel = 2.0f * PI * Index / Anzahl + AuraTime * 0.8f;
		const float Atmen = 1.0f + 0.12f * AuraStrength * FMath::Sin(AuraTime * 2.3f + Index * 0.9f);
		const float Hoehe = (2.0f + 16.0f * AuraStrength * (0.5f + 0.5f * FMath::Sin(AuraTime * 3.1f + Index * 1.7f))) * Size;
		const float Groesse = (0.035f + 0.03f * AuraStrength) * (0.7f + 0.3f * FMath::Sin(AuraTime * 4.0f + Index)) * Size;
		const FVector Ort = FVector(FMath::Cos(Winkel), FMath::Sin(Winkel), 0.0f) * Radius * Atmen + FVector(0.0f, 0.0f, Fuss + Hoehe);
		Aura->UpdateInstanceTransform(Index, FTransform(FRotator::ZeroRotator, Ort, FVector(Groesse, Groesse, Groesse * 0.6f)), false,
			Index == Anzahl - 1, true);
	}
}

void AVaelOrdensmann::PilgrimFlee(float DeltaSeconds)
{
	// Struck, the pilgrim runs for shelter - to a scar sister or the confessor, who will sacrifice him
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	FleeLeft -= DeltaSeconds;
	AVaelOrdensmann* Schutz = nullptr;
	float Naechste = 3000.0f;
	for (TActorIterator<AVaelOrdensmann> It(GetWorld()); It; ++It)
	{
		const EVaelOrdenRang Rang = It->GetRang();
		if (!It->IsDead() && (Rang == EVaelOrdenRang::Narbenschwester || Rang == EVaelOrdenRang::Beichtvater))
		{
			const float Abstand = FVector::Dist2D(It->GetActorLocation(), GetActorLocation());
			if (Abstand < Naechste)
			{
				Naechste = Abstand;
				Schutz = *It;
			}
		}
	}
	if (Schutz != nullptr)
	{
		if (Naechste < 170.0f)
		{
			// arrived: kneels into prayer at the feet of the one who will take him
			FleeLeft = 0.0f;
			return;
		}
		TurnTowards(Schutz->GetActorLocation(), DeltaSeconds * 2.0f);
		MoveInDirection(GetActorForwardVector(), Data->FleeSpeed);
		Loop(TEXT("Rennen"), 0.2f);
		return;
	}
	float Distance = 0.0f;
	const AActor* Chaser = Super::FindTarget(4000.0f, &Distance);
	const FVector Away = Chaser != nullptr ? (GetActorLocation() - Chaser->GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector();
	TurnTowards(GetActorLocation() + Away * 400.0f, DeltaSeconds * 1.5f);
	MoveInDirection(GetActorForwardVector(), Data->FleeSpeed);
	Loop(TEXT("Rennen"), 0.2f);
}

bool AVaelOrdensmann::TickSacrifice(float DeltaSeconds)
{
	// Blood sacrifice (Narbenschwester): she cuts a pilgrim's throat to fill her blood again
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	const float Now = GetWorld()->GetTimeSeconds();
	AVaelOrdensmann* Opfer = Victim.Get();
	if (SacrificeAt > 0.0f)
	{
		if (Now < SacrificeAt)
		{
			return true;
		}
		SacrificeAt = 0.0f;
		Victim = nullptr;
		SacrificeReady = Now + Data->SacrificeCooldown;
		if (Opfer != nullptr && !Opfer->IsDead())
		{
			Opfer->bOffered = true;
			Opfer->Die();
			UVaelCombatStatics::Heal(this, GetMaxHealth() * Data->SacrificeHeal);
			BloodFrenzyCasts = 1;
			UE_LOG(LogVael, Log, TEXT("'%s': Blutopfer an '%s'"), *GetName(), *Opfer->GetName());
			UVaelCombatTextSubsystem::PostReaction(this, LOCTEXT("Blutopfer", "Blutopfer!"));
		}
		return false;
	}
	if (Now < SacrificeReady || GetNightState() == EVaelNightState::Attack)
	{
		return false;
	}
	if (Opfer == nullptr || Opfer->IsDead())
	{
		Opfer = nullptr;
		float Naechste = Data->SacrificeRange;
		for (TActorIterator<AVaelOrdensmann> It(GetWorld()); It; ++It)
		{
			if (It->GetRang() == EVaelOrdenRang::Pilger && !It->IsDead())
			{
				const float Abstand = FVector::Dist2D(It->GetActorLocation(), GetActorLocation());
				if (Abstand < Naechste)
				{
					Naechste = Abstand;
					Opfer = *It;
				}
			}
		}
		Victim = Opfer;
		if (Opfer == nullptr)
		{
			SacrificeReady = Now + 2.0f;
			return false;
		}
	}
	const float Abstand = FVector::Dist2D(Opfer->GetActorLocation(), GetActorLocation());
	TurnTowards(Opfer->GetActorLocation(), DeltaSeconds * 2.0f);
	if (Abstand > 140.0f)
	{
		MoveTowards(Opfer->GetActorLocation(), Data->MoveSpeed * 1.2f);
		Loop(Data->MoveClip, 0.3f);
		return true;
	}
	// the blade: she seizes his head and draws the sickle across his throat (own clip, the cut at 0.6 s)
	Play(TEXT("Blutopfer"), false, 0.15f, 1.0f, true);
	SacrificeAt = Now + 0.6f;
	BusyUntil = Now + 1.4f;
	Opfer->BusyUntil = Now + 0.7f;
	return true;
}

bool AVaelOrdensmann::TickAbsolution(float DeltaSeconds)
{
	// Absolution (Beichtvater): a praying pilgrim's life raises a fallen brother
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	const float Now = GetWorld()->GetTimeSeconds();
	if (AbsolutionAt > 0.0f)
	{
		if (Now < AbsolutionAt)
		{
			return true;
		}
		AbsolutionAt = 0.0f;
		AbsolutionReady = Now + Data->AbsolutionCooldown;
		AVaelOrdensmann* Pilger = Penitent.Get();
		Penitent = nullptr;
		if (Pilger == nullptr || Pilger->IsDead() || !GOrdenGefallen.IsValidIndex(FallenIndex))
		{
			return false;
		}
		FOrdenGefallen& Gefallener = GOrdenGefallen[FallenIndex];
		Gefallener.bUsed = true;
		Pilger->bOffered = true;
		Pilger->Die();
		FVector Boden;
		if (AVaelCreature::FindGround(GetWorld(), Gefallener.Location + FVector(0.0f, 0.0f, 300.0f), Boden))
		{
			if (AVaelOrdensmann* Auferstanden = Cast<AVaelOrdensmann>(
				AVaelCreature::SpawnCreature(GetWorld(), GetRangData(Gefallener.Rang), Boden, Gefallener.Rotation)))
			{
				Auferstanden->Rise();
			}
		}
		UVaelCombatTextSubsystem::PostReaction(this, LOCTEXT("Absolution", "Absolution!"));
		UE_LOG(LogVael, Log, TEXT("'%s': Absolution, '%s' gibt sein Leben"), *GetName(), *Pilger->GetName());
		return false;
	}
	if (Now < AbsolutionReady || GetNightState() == EVaelNightState::Attack)
	{
		return false;
	}
	AbsolutionReady = Now + 1.0f;
	// a fallen brother not long dead, and a pilgrim to give his life for him
	int32 Bester = INDEX_NONE;
	float Naechste = Data->AbsolutionRange;
	for (int32 Index = 0; Index < GOrdenGefallen.Num(); ++Index)
	{
		const FOrdenGefallen& Gefallener = GOrdenGefallen[Index];
		if (!Gefallener.bUsed && Gefallener.World.Get() == GetWorld() && Now - Gefallener.Time < AbsolutionMaxAge)
		{
			const float Abstand = FVector::Dist2D(Gefallener.Location, GetActorLocation());
			if (Abstand < Naechste)
			{
				Naechste = Abstand;
				Bester = Index;
			}
		}
	}
	if (Bester == INDEX_NONE)
	{
		return false;
	}
	AVaelOrdensmann* Pilger = nullptr;
	for (TActorIterator<AVaelOrdensmann> It(GetWorld()); It; ++It)
	{
		if (It->IsPraying() && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < Data->AbsolutionRange)
		{
			Pilger = *It;
			break;
		}
	}
	if (Pilger == nullptr)
	{
		return false;
	}
	FallenIndex = Bester;
	Penitent = Pilger;
	TurnTowards(GOrdenGefallen[Bester].Location, 1.0f);
	Play(TEXT("Stab_Beschwoeren"), false, 0.15f, 1.0f, true);
	AbsolutionAt = Now + 0.9f;
	BusyUntil = Now + 1.6f;
	Pilger->BusyUntil = Now + 1.0f;
	return true;
}

void AVaelOrdensmann::Brand(AVaelCharacter* Player)
{
	// The brand burns the Orden's mark into a sealed prey: it takes more damage from everything for a while; held in
	// the censer's smoke the iron glows and the mark lasts longer. Water puts it out (TickBrands)
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	bool bGluehend = false;
	for (TActorIterator<AVaelOrdensmann> It(GetWorld()); It; ++It)
	{
		if (It->CloudLeft > 0.0f && FVector::Dist2D(It->CloudCenter, GetActorLocation()) < It->GetData<UVaelOrdenData>()->CloudRadius)
		{
			bGluehend = true;
		}
	}
	const float Dauer = bGluehend ? Data->BrandSecondsInSmoke : Data->BrandSeconds;
	UVaelCombatStatics::ApplyStatus(this, Player, EVaelStatus::Marked, Dauer);
	Gebrandmarkte().AddUnique(Player);
	UVaelCombatTextSubsystem::PostReaction(Player, bGluehend ? LOCTEXT("BrandGluehend", "Glühendes Brandmal!") : LOCTEXT("Brandmal", "Gebrandmarkt!"));
	UE_LOG(LogVael, Log, TEXT("'%s': Brandmal auf '%s' (%.0f s)"), *GetName(), *Player->GetName(), Dauer);
}

TArray<TWeakObjectPtr<AActor>>& AVaelOrdensmann::Gebrandmarkte()
{
	static TArray<TWeakObjectPtr<AActor>> Liste;
	return Liste;
}

void AVaelOrdensmann::TickBrands()
{
	// Water puts the brand out: a wet branded player loses the mark
	TArray<TWeakObjectPtr<AActor>>& Liste = Gebrandmarkte();
	for (int32 Index = Liste.Num() - 1; Index >= 0; --Index)
	{
		AActor* Spieler = Liste[Index].Get();
		if (Spieler == nullptr || !UVaelCombatStatics::HasStatus(Spieler, EVaelStatus::Marked))
		{
			Liste.RemoveAt(Index);
			continue;
		}
		if (UVaelCombatStatics::HasStatus(Spieler, EVaelStatus::Wet))
		{
			UVaelCombatStatics::RemoveStatus(Spieler, EVaelStatus::Marked);
			UVaelCombatTextSubsystem::PostReaction(Spieler, LOCTEXT("BrandGeloescht", "Brandmal gelöscht"));
			Liste.RemoveAt(Index);
		}
	}
}

bool AVaelOrdensmann::TickFormation(float DeltaSeconds)
{
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	if (Data->Rang == EVaelOrdenRang::Pilger)
	{
		// The pilgrims keep to the middle of their brothers, where the prayer reaches them all
		FVector Mitte = FVector::ZeroVector;
		int32 Anzahl = 0;
		float Naechster = UE_BIG_NUMBER;
		for (TActorIterator<AVaelOrdensmann> It(GetWorld()); It; ++It)
		{
			if (*It != this && !It->IsDead() && It->GetRang() != EVaelOrdenRang::Pilger)
			{
				const float Abstand = FVector::Dist2D(It->GetActorLocation(), GetActorLocation());
				if (Abstand < 1500.0f)
				{
					Mitte += It->GetActorLocation();
					++Anzahl;
					Naechster = FMath::Min(Naechster, Abstand);
				}
			}
		}
		if (Anzahl == 0)
		{
			return false;
		}
		Mitte /= Anzahl;
		if (FVector::Dist2D(Mitte, GetActorLocation()) > 300.0f && Naechster > 220.0f)
		{
			TurnTowards(Mitte, DeltaSeconds * 1.5f);
			MoveTowards(Mitte, Data->MoveSpeed);
			Loop(Data->MoveClip, 0.3f);
			return true;
		}
		return false;
	}
	if (Data->Rang != EVaelOrdenRang::Siegelwaechter)
	{
		return false;
	}
	// The seal warden stands between the prey and the ones he guards (casters and pilgrims), and only steps out to
	// strike when the prey comes close
	const AActor* Beute = Prey.Get();
	if (Beute == nullptr || FVector::Dist2D(Beute->GetActorLocation(), GetActorLocation()) < Data->GuardStrikeRange)
	{
		return false;
	}
	FVector Mitte = FVector::ZeroVector;
	int32 Anzahl = 0;
	for (TActorIterator<AVaelOrdensmann> It(GetWorld()); It; ++It)
	{
		const EVaelOrdenRang Rang = It->GetRang();
		if (!It->IsDead() && Rang != EVaelOrdenRang::Siegelwaechter && Rang != EVaelOrdenRang::Wachsmund
			&& FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < 1800.0f)
		{
			Mitte += It->GetActorLocation();
			++Anzahl;
		}
	}
	if (Anzahl == 0)
	{
		return false;
	}
	Mitte /= Anzahl;
	const FVector Wache = Mitte + (Beute->GetActorLocation() - Mitte).GetSafeNormal2D() * Data->GuardDistance;
	TurnTowards(Beute->GetActorLocation(), DeltaSeconds * 2.0f);
	if (FVector::Dist2D(Wache, GetActorLocation()) > 90.0f)
	{
		MoveTowards(Wache, Data->MoveSpeed);
		Loop(Data->MoveClip, 0.3f);
	}
	else
	{
		Loop(Data->IdleClip, 0.4f);
	}
	return true;
}

void AVaelOrdensmann::Rise()
{
	// Raised by absolution: gets up from the ground before it fights again
	const float Now = GetWorld()->GetTimeSeconds();
	BusyUntil = Now + 2.2f;
	Play(TEXT("Aufstehen"), false, 0.0f, 1.1f, true);
	UVaelCombatTextSubsystem::PostReaction(this, LOCTEXT("Auferstanden", "Erhebt sich!"));
}

void AVaelOrdensmann::Martyr()
{
	// Killed by a player, the pilgrim's prayer breaks: the brothers around fall into a frenzy
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	const float Now = GetWorld()->GetTimeSeconds();
	for (TActorIterator<AVaelOrdensmann> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->IsDead() && It->GetRang() != EVaelOrdenRang::Pilger
			&& FVector::Dist(It->GetActorLocation(), GetActorLocation()) < Data->MartyrRadius)
		{
			It->FrenzyUntil = Now + Data->MartyrSeconds;
			UE_LOG(LogVael, Log, TEXT("'%s': Raserei durch Maertyrer '%s'"), *It->GetName(), *GetName());
			UVaelCombatTextSubsystem::PostReaction(*It, LOCTEXT("Raserei", "Raserei!"));
		}
	}
}

AActor* AVaelOrdensmann::FindTarget(float MaxDistance, float* OutDistance) const
{
	AActor* Nearest = Super::FindTarget(MaxDistance, OutDistance);
	if (Nearest != nullptr && GetCreatureData() != nullptr)
	{
		// The preachers and the confessor punish the branded first
		const EVaelOrdenRang Rang = GetData<UVaelOrdenData>()->Rang;
		if (Rang == EVaelOrdenRang::Prediger || Rang == EVaelOrdenRang::Beichtvater || Rang == EVaelOrdenRang::Narbenschwester)
		{
			for (const TWeakObjectPtr<AActor>& Gebrandmarkt : Gebrandmarkte())
			{
				AActor* Spieler = Gebrandmarkt.Get();
				if (Spieler != nullptr && GetDistanceTo2D(Spieler) < MaxDistance && UVaelCombatStatics::HasStatus(Spieler, EVaelStatus::Marked))
				{
					if (OutDistance != nullptr)
					{
						*OutDistance = GetDistanceTo2D(Spieler);
					}
					return Spieler;
				}
			}
		}
	}
	if (Nearest == nullptr || GetCreatureData() == nullptr || GetData<UVaelOrdenData>()->Rang != EVaelOrdenRang::Siegelwaechter
		|| !Nearest->IsA<AVaelCharacter>())
	{
		return Nearest;
	}
	// The seal warden sees the Nid, not the light: of all players in reach he goes for the most corrupted one
	AActor* Best = Nearest;
	float BestCorruption = CorruptionOf(Nearest);
	ForEachActivePlayer([&](AVaelCharacter* Player)
	{
		const float Corruption = CorruptionOf(Player);
		if (Player != Best && Corruption > BestCorruption + 1.0f && GetDistanceTo2D(Player) < MaxDistance)
		{
			Best = Player;
			BestCorruption = Corruption;
		}
	});
	if (OutDistance != nullptr && Best != Nearest)
	{
		*OutDistance = GetDistanceTo2D(Best);
	}
	return Best;
}

void AVaelOrdensmann::TickBehavior(float DeltaSeconds)
{
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	// a rite in progress (sacrifice, absolution, rising) holds it
	if (GetWorld()->GetTimeSeconds() < BusyUntil)
	{
		return;
	}
	if (Data->Rang == EVaelOrdenRang::Narbenschwester && TickSacrifice(DeltaSeconds))
	{
		return;
	}
	if (Data->Rang == EVaelOrdenRang::Beichtvater && TickAbsolution(DeltaSeconds))
	{
		return;
	}
	if (FleeLeft <= 0.0f && TickFormation(DeltaSeconds))
	{
		return;
	}
	if (Data->Rang == EVaelOrdenRang::Pilger)
	{
		if (FleeLeft > 0.0f)
		{
			PilgrimFlee(DeltaSeconds);
			return;
		}
		// Not a fighter: stands, sways and prays, turning towards whoever comes close
		float Distance = 0.0f;
		if (const AActor* Near = Super::FindTarget(Data->AggroRange, &Distance))
		{
			TurnTowards(Near->GetActorLocation(), DeltaSeconds * 0.5f);
		}
		Loop(Data->IdleClip, 0.5f);
		return;
	}
	Super::TickBehavior(DeltaSeconds);
	if (Data->Rang == EVaelOrdenRang::Beichtvater && Animator != nullptr && GetVelocity().Size2D() > 10.0f)
	{
		// Gliding: no steps, the idle plays slow under the mantle
		Animator->SetRate(0.6f);
	}
}

void AVaelOrdensmann::OnPreyHit(AVaelCharacter* Player, const FVaelNightAttack& Attack)
{
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	if (Player != nullptr && Attack.Clip == TEXT("Brandmal"))
	{
		Brand(Player);
		return;
	}
	if (Player == nullptr || Attack.StunSeconds <= 0.0f)
	{
		return;
	}
	if (Data->Rang == EVaelOrdenRang::Siegelwaechter)
	{
		// The shield's eye opens and stares at the one it seals
		OpenUntil = GetWorld()->GetTimeSeconds() + 1.8f;
	}
	if (Data->Rang == EVaelOrdenRang::Wachsmund || Data->Rang == EVaelOrdenRang::Siegelwaechter)
	{
		UVaelCombatTextSubsystem::PostReaction(Player, LOCTEXT("Versiegelt", "Versiegelt!"));
		// The seal also locks the Nid in him for a moment: he loses his drive (slowed), the corrupted longer
		const float Siegel = Data->Rang == EVaelOrdenRang::Siegelwaechter ? 3.0f + CorruptionOf(Player) / 25.0f : 2.5f;
		UVaelCombatStatics::ApplyStatus(this, Player, EVaelStatus::Slowed, Siegel);
		// ...and for every Wachsmund near he counts as sealed while it lasts: the brand may come down on him
		const float Bis = GetWorld()->GetTimeSeconds() + Siegel;
		for (TActorIterator<AVaelOrdensmann> It(GetWorld()); It; ++It)
		{
			if (!It->IsDead() && It->GetRang() == EVaelOrdenRang::Wachsmund && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < 1500.0f)
			{
				It->MarkPreyHelpless(Player, Bis);
			}
		}
	}
}

void AVaelOrdensmann::OnAttackLanded(const FVaelNightAttack& Attack)
{
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	if (Data->Rang == EVaelOrdenRang::Prediger)
	{
		// The sermon drives the brothers who hear it: their next blows come sooner, their auras flare
		const float Now = GetWorld()->GetTimeSeconds();
		for (TActorIterator<AVaelOrdensmann> It(GetWorld()); It; ++It)
		{
			if (*It != this && !It->IsDead() && It->GetRang() != EVaelOrdenRang::Pilger
				&& FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < Data->SermonRadius)
			{
				It->HastenAttacks(Data->SermonHaste);
				It->ZealUntil = Now + 2.5f;
			}
		}
	}
	if (Attack.Clip == TEXT("Predigen") || Attack.Clip == TEXT("Zaubern") || Attack.Clip == TEXT("Blutschnitt") || Attack.Clip == TEXT("Nidgeschoss") ||
		Attack.Clip == TEXT("Knochenruf") ||
		Attack.Clip == TEXT("Stab_Beschwoeren"))
	{
		// The sewn book tears open and speaks for the preacher
		OpenUntil = GetWorld()->GetTimeSeconds() + 1.4f;
		if (Attack.Element == EVaelElement::Fire)
		{
			ShootBolts();
		}
		else if (Data->Rang == EVaelOrdenRang::Beichtvater)
		{
			PlaceCircle();
		}
		else
		{
			SpikeLine();
		}
	}
	else if (Attack.Clip == TEXT("Werfen") || Attack.Clip == TEXT("Schwenken"))
	{
		StartCloud();
	}
}

void AVaelOrdensmann::ShootBolts()
{
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	const AActor* Target = Prey.Get();
	if (Target == nullptr)
	{
		return;
	}
	const bool bBlood = Data->Rang == EVaelOrdenRang::Narbenschwester;
	// after a blood sacrifice: one cast doubled, and it costs her nothing
	const bool bFrenzy = bBlood && BloodFrenzyCasts > 0;
	if (bFrenzy)
	{
		--BloodFrenzyCasts;
	}
	if (bBlood && Data->BloodCost > 0.0f && !bFrenzy)
	{
		// Her magic is her own blood: every cast opens the cuts
		if (UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent())
		{
			const float Health = AbilitySystem->GetNumericAttribute(UVaelAttributeSet::GetHealthAttribute());
			const float MaxHealth = AbilitySystem->GetNumericAttribute(UVaelAttributeSet::GetMaxHealthAttribute());
			AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetHealthAttribute(), FMath::Max(1.0f, Health - MaxHealth * Data->BloodCost));
		}
	}
	const FVector Ahead = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const int32 Count = FMath::Max(1, Data->BoltsPerCast) * (bFrenzy ? 2 : 1);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Spread = Count > 1 ? FMath::Lerp(bFrenzy ? -24.0f : -14.0f, bFrenzy ? 24.0f : 14.0f, Index / float(Count - 1)) : 0.0f;
		const FVector Direction = Ahead.RotateAngleAxis(Spread, FVector::UpVector);
		FVaelSpellHit Hit;
		Hit.Damage = Data->BoltDamage;
		Hit.Element = EVaelElement::Mark;
		AVaelSpellProjectile* Bolzen = AVaelSpellProjectile::Launch(this, GetAttackLocation(Direction), Direction, Hit, Data->BoltSpeed,
			22.0f, 2.2f, bBlood ? FLinearColor(0.2f, 0.0f, 0.05f) : OrdenNid, 0.0f, 0.0f, 0.0f, nullptr,
			bBlood ? EVaelProjectileLook::BloodGlob : EVaelProjectileLook::MarkShard);
		// the brothers' shields let their own bolts through
		UPrimitiveComponent* Wurzel = Bolzen != nullptr ? Cast<UPrimitiveComponent>(Bolzen->GetRootComponent()) : nullptr;
		for (TActorIterator<AVaelOrdensmann> It(GetWorld()); It && Wurzel != nullptr; ++It)
		{
			if (It->ShieldBlock != nullptr)
			{
				Wurzel->IgnoreActorWhenMoving(*It, true);
			}
		}
	}
}

void AVaelOrdensmann::SpikeLine()
{
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	const AActor* Target = Prey.Get();
	if (Target == nullptr)
	{
		return;
	}
	const FVector Start = GetActorLocation();
	const FVector Direction = (Target->GetActorLocation() - Start).GetSafeNormal2D();
	FVaelSpellHit Hit;
	Hit.Damage = Data->SpikeDamage;
	Hit.Element = EVaelElement::Mark;
	for (int32 Index = 1; Index <= Data->SpikeCount; ++Index)
	{
		const FVector Point = Start + Direction * 120.0f * Index;
		FVector Ground;
		if (!FindGround(GetWorld(), Point + FVector(0.0f, 0.0f, 200.0f), Ground))
		{
			break;
		}
		if (AVaelGroundStrike* Strike = AVaelGroundStrike::SpawnStrike(this, Ground, Hit, Data->SpikeRadius, Data->SpikeDelay + 0.08f * Index, KnochenFarbe))
		{
			Strike->SetLook(EVaelStrikeLook::BoneSpikes);
		}
	}
}

void AVaelOrdensmann::SpikeRing()
{
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	FVaelSpellHit Hit;
	Hit.Damage = Data->SpikeDamage;
	Hit.Element = EVaelElement::Mark;
	for (int32 Index = 0; Index < Data->SpikeCount; ++Index)
	{
		const FVector Point = GetActorLocation() + FVector(160.0f, 0.0f, 0.0f).RotateAngleAxis(360.0f * Index / Data->SpikeCount, FVector::UpVector);
		FVector Ground;
		if (FindGround(GetWorld(), Point + FVector(0.0f, 0.0f, 200.0f), Ground))
		{
			if (AVaelGroundStrike* Strike = AVaelGroundStrike::SpawnStrike(this, Ground, Hit, Data->SpikeRadius, 0.5f, KnochenFarbe))
			{
				Strike->SetLook(EVaelStrikeLook::BoneSpikes);
			}
		}
	}
}

void AVaelOrdensmann::StartCloud()
{
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	// The cloud goes down between him and his prey, among his brothers
	const AActor* Target = Prey.Get();
	const FVector Toward = Target != nullptr ? Target->GetActorLocation() : GetActorLocation() + GetActorForwardVector() * 300.0f;
	const FVector Point = FMath::Lerp(GetActorLocation(), Toward, 0.55f);
	FVector Ground;
	CloudCenter = FindGround(GetWorld(), Point + FVector(0.0f, 0.0f, 200.0f), Ground) ? Ground : Point;
	CloudLeft = Data->CloudSeconds;
	NextPuff = 0.0f;
	UE_LOG(LogVael, Log, TEXT("'%s' swings the censer: Nid smoke at %s"), *GetName(), *CloudCenter.ToCompactString());
}

void AVaelOrdensmann::TickCloud(float DeltaSeconds)
{
	if (CloudLeft <= 0.0f)
	{
		return;
	}
	const UVaelOrdenData* Data = GetData<UVaelOrdenData>();
	CloudLeft -= DeltaSeconds;
	NextPuff -= DeltaSeconds;
	if (NextPuff > 0.0f)
	{
		return;
	}
	NextPuff = 1.0f;
	// A dark, smoky violet, not a bright pink: incense with Nid in it (Boris: violet must never look cheap)
	AVaelPollenBurst::Spawn(GetWorld(), CloudCenter + FVector(FMath::FRandRange(-1.0f, 1.0f) * Data->CloudRadius * 0.4f,
		FMath::FRandRange(-1.0f, 1.0f) * Data->CloudRadius * 0.4f, 30.0f), Data->CloudRadius * 0.45f,
		FLinearColor(0.03f, 0.015f, 0.045f), FLinearColor(0.07f, 0.015f, 0.1f), 2.6f);
	const float Now = GetWorld()->GetTimeSeconds();
	// The Orden breathes it in and fights harder; whoever else stands in it loses the way
	for (TActorIterator<AVaelOrdensmann> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && FVector::Dist2D(It->GetActorLocation(), CloudCenter) <= Data->CloudRadius)
		{
			It->BoostUntil = Now + 1.5f;
			It->BoostFactor = Data->CloudDamageBoost;
		}
	}
	for (TActorIterator<AVaelCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsDowned() && FVector::Dist2D(It->GetActorLocation(), CloudCenter) <= Data->CloudRadius
			&& !UVaelCombatStatics::HasStatus(*It, EVaelStatus::Confused))
		{
			UVaelCombatStatics::ApplyStatus(this, *It, EVaelStatus::Confused, Data->CloudConfusion);
		}
	}
}

void AVaelOrdensmann::PlaceCircle()
{
	const AActor* Target = Prey.Get();
	if (Target == nullptr)
	{
		return;
	}
	FVector Ground;
	if (FindGround(GetWorld(), Target->GetActorLocation() + FVector(0.0f, 0.0f, 200.0f), Ground))
	{
		AVaelSiegelkreis::Place(this, Ground, GetData<UVaelOrdenData>());
	}
}

void AVaelOrdensmann::OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags)
{
	Super::OnDamageTaken(Damage, DamageTags);
	if (Damage > 0.0f && !IsDead() && GetData<UVaelOrdenData>()->Rang == EVaelOrdenRang::Pilger)
	{
		FleeLeft = GetData<UVaelOrdenData>()->FleeSeconds;
	}
}

void AVaelOrdensmann::Die()
{
	if (IsDead())
	{
		return;
	}
	CloudLeft = 0.0f;
	if (Aura != nullptr)
	{
		Aura->SetVisibility(false);
	}
	if (GetRang() == EVaelOrdenRang::Pilger)
	{
		if (!bOffered)
		{
			Martyr();
		}
	}
	else if (GetWorld() != nullptr)
	{
		// remembered for the confessor's absolution
		const float Now = GetWorld()->GetTimeSeconds();
		GOrdenGefallen.RemoveAll([Now](const FOrdenGefallen& Alt) { return !Alt.World.IsValid() || Now - Alt.Time > AbsolutionMaxAge; });
		GOrdenGefallen.Add({ GetWorld(), GetRang(), GetActorLocation(), GetActorRotation(), Now, false });
	}
	// Dying, the bone spikes she carried in her blood break out of the scar sister
	if (GetData<UVaelOrdenData>()->Rang == EVaelOrdenRang::Narbenschwester)
	{
		SpikeRing();
	}
	if (Focus != nullptr)
	{
		Focus->SetSimulatePhysics(false);
		Focus->SetRelativeLocation(GetData<UVaelOrdenData>()->FocusOffset * FVector(1.0f, 1.0f, 0.1f));
	}
	Super::Die();
}

#undef LOCTEXT_NAMESPACE
