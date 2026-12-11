// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelErzmutter.h"
#include "Creatures/VaelMaden.h"

#include "Combat/VaelCombatStatics.h"
#include "Combat/VaelGroundStrike.h"
#include "Combat/VaelHitFeedbackSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Creatures/VaelErztochter.h"
#include "Creatures/VaelLegIKComponent.h"
#include "Creatures/VaelOreShard.h"
#include "Engine/StaticMesh.h"
#include "Engine/TargetPoint.h"
#include "World/VaelIndoorLevel.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Magic/VaelDebrisBurst.h"
#include "Nature/VaelHarvestable.h"
#include "Nature/VaelHarvestableData.h"
#include "Magic/VaelGameplayTags.h"
#include "Magic/VaelSpellEffects.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/VaelCharacter.h"
#include "TimerManager.h"
#include "UI/VaelNoticeSubsystem.h"
#include "Vael.h"

#define LOCTEXT_NAMESPACE "VaelErzmutter"

namespace
{
	struct FMutterRow { const TCHAR* Bone; const TCHAR* Zone; FVector Location; FVector Axis; FVector Side; float Width; float Length; int32 Bend; bool bMain; };
	const FMutterRow MutterRows[] = {
#include "Creatures/VaelErzmutterFassungen.inl"
	};

	struct FMutterAugeRow { FVector Location; FVector Normal; float Radius; };
	const FMutterAugeRow MutterAugeRows[] = {
#include "Creatures/VaelErzmutterAugen.inl"
	};

	const FVector MutterHerzRows[] = {
#include "Creatures/VaelErzmutterHerz.inl"
	};

	struct FMutterBogenRow { const TCHAR* Ore; const TCHAR* Mesh; float Width; float Length; };
	const FMutterBogenRow MutterBogenRows[] = {
#include "Creatures/VaelErztochterBogen.inl"
	};

	const FName MutterOre(TEXT("Kernerz"));
	constexpr int32 MutterBands = 7;

	/** Blender model space (metres, faces -Y) to the component space of the imported mesh (cm): Y flips on FBX import */
	FVector MutterToMesh(const FVector& V, float Scale)
	{
		return FVector(V.X, -V.Y, V.Z) * Scale;
	}
}

UVaelErzmutterData::UVaelErzmutterData()
{
	DisplayName = LOCTEXT("Erzmutter", "Erzmutter");
	CompendiumId = TEXT("Erzmutter");
	KindId = TEXT("Erzmutter");
	CreatureClass = AVaelErzmutter::StaticClass();
	Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Eisenschlund/Erzmutter/SK_Erzmutter.SK_Erzmutter")));
	bUnique = true;

	MaxHealth = 4200.0f;
	MoveSpeed = 150.0f;
	CollisionRadius = 190.0f;
	CollisionHalfHeight = 190.0f;
	KnockbackMultiplier = 0.0f;
	PullMultiplier = 0.0f;
	AggroRange = 2200.0f;
	BiteDamage = 22.0f;
	BiteReach = 170.0f;
	BiteInterval = 2.2f;
	WanderRadius = 0.0f;
	AngerSeconds = 30.0f;
	AlarmRange = 2600.0f;
	BreakChance = 0.35f;
	EarthBreakChance = 0.8f;
	BreakLootChance = 0.4f;
	BodyColor = FLinearColor(0.88f, 0.80f, 0.64f);

	for (const FMutterAugeRow& Row : MutterAugeRows)
	{
		EyeLocations.Add(Row.Location);
		EyeNormals.Add(Row.Normal);
		EyeRadii.Add(Row.Radius);
	}
	HeartLocation = MutterHerzRows[0];
	for (int32 Index = 1; Index < UE_ARRAY_COUNT(MutterHerzRows); ++Index)
	{
		HeartWindows.Add(MutterHerzRows[Index]);
	}
	for (const FMutterBogenRow& Row : MutterBogenRows)
	{
		if (FName(Row.Ore) == MutterOre)
		{
			FVaelAmeisenKristall& Kristall = BentKristalle.AddDefaulted_GetRef();
			Kristall.Ore = Row.Ore;
			Kristall.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(Row.Mesh));
			Kristall.Width = Row.Width;
			Kristall.Length = Row.Length;
		}
	}
}

AVaelErzmutter::AVaelErzmutter()
{
	Ore = MutterOre;
}

TSubclassOf<UVaelCreatureData> AVaelErzmutter::GetDefaultDataClass() const
{
	return UVaelErzmutterData::StaticClass();
}

void AVaelErzmutter::BeginPlay()
{
	Super::BeginPlay();
	BuildFetters();
}

TArray<UStaticMesh*> AVaelErzmutter::KernerzMeshes() const
{
	TArray<UStaticMesh*> Meshes;
	for (const FVaelAmeisenKristall& Kristall : GetData<UVaelErzmutterData>()->Kristalle)
	{
		if (Kristall.Ore == MutterOre)
		{
			if (UStaticMesh* PieceMesh = Kristall.Mesh.LoadSynchronous())
			{
				Meshes.Add(PieceMesh);
			}
		}
	}
	return Meshes;
}

void AVaelErzmutter::BuildCrystals()
{
	ClearCrystals();
	BandMaterials.Reset();
	BandDistance.Reset();
	CrystalsByHeart.Reset();

	UPoseableMeshComponent* QueenMesh = GetFactoryMesh();
	const UVaelErzmutterData* Data = GetData<UVaelErzmutterData>();
	if (QueenMesh == nullptr || QueenMesh->GetSkinnedAsset() == nullptr)
	{
		return;
	}
	Ore = MutterOre;
	TArray<const FVaelAmeisenKristall*> Straight, Bent;
	for (const FVaelAmeisenKristall& Kristall : Data->Kristalle)
	{
		if (Kristall.Ore == MutterOre)
		{
			Straight.Add(&Kristall);
		}
	}
	for (const FVaelAmeisenKristall& Kristall : Data->BentKristalle)
	{
		Bent.Add(&Kristall);
	}
	if (Straight.IsEmpty())
	{
		UE_LOG(LogVael, Warning, TEXT("Erzmutter: no Kernerz pieces"));
		return;
	}

	// Every crystal as placed in Blender (Tools/Ameisen/erzmutter_kristalle.py): along the flow of the body, bent pieces
	// lay their tip against her, the ridge of the abdomen stands in great columns
	const FVector Heart = MutterToMesh(Data->HeartLocation, 100.0f);
	FRandomStream Random(CrystalSeed);
	float MaxDistance = 1.0f;
	for (const FMutterRow& Row : MutterRows)
	{
		const int32 Piece = Random.RandRange(0, Straight.Num() - 1);
		const FVaelAmeisenKristall& Measure = *Straight[Piece];
		const bool bBent = Row.Bend >= 22 && Bent.IsValidIndex(Piece);
		UStaticMesh* PieceMesh = (bBent ? Bent[Piece] : Straight[Piece])->Mesh.LoadSynchronous();
		if (PieceMesh == nullptr)
		{
			continue;
		}
		const FVector Foot = MutterToMesh(Row.Location, 100.0f);
		const FVector Z = MutterToMesh(Row.Axis, 1.0f).GetSafeNormal();
		FVector X = MutterToMesh(Row.Side, 1.0f);
		X = (X - Z * FVector::DotProduct(X, Z)).GetSafeNormal();
		if (X.IsNearlyZero())
		{
			FVector Unused;
			Z.FindBestAxisVectors(X, Unused);
		}
		const FVector Y = FVector::CrossProduct(Z, X);
		const FQuat Rotation = FMatrix(X, Y, Z, FVector::ZeroVector).ToQuat();
		const float ScaleXY = Row.Width / FMath::Max(0.01f, Measure.Width);
		const float ScaleZ = Row.Length / FMath::Max(0.01f, Measure.Length);
		AddCrystal(PieceMesh, Row.Bone, FTransform(Rotation, Foot, FVector(ScaleXY, ScaleXY, ScaleZ)));
		const float Distance = FVector::Dist(Foot, Heart);
		MaxDistance = FMath::Max(MaxDistance, Distance);
		CrystalsByHeart.Add({Crystals.Last(), Distance});
	}
	TotalCrystals = CrystalCount;

	// Bands of distance from the heart, each with its own copy of the Kernerz material
	UMaterialInterface* Base = Crystals.IsEmpty() || Crystals[0] == nullptr ? nullptr : Crystals[0]->GetMaterial(0);
	for (int32 Band = 0; Band < MutterBands && Base != nullptr; ++Band)
	{
		BandMaterials.Add(UMaterialInstanceDynamic::Create(Base, this));
		BandDistance.Add(MaxDistance * (Band + 0.5f) / MutterBands);
	}
	for (const TPair<UStaticMeshComponent*, float>& Entry : CrystalsByHeart)
	{
		const int32 Band = FMath::Clamp(FMath::FloorToInt(Entry.Value / MaxDistance * MutterBands), 0, MutterBands - 1);
		if (BandMaterials.IsValidIndex(Band))
		{
			Entry.Key->SetMaterial(0, BandMaterials[Band]);
		}
	}
	// The death bursts them from the heart outwards
	CrystalsByHeart.Sort([](const TPair<UStaticMeshComponent*, float>& A, const TPair<UStaticMeshComponent*, float>& B) { return A.Value < B.Value; });
	UE_LOG(LogVael, Log, TEXT("Erzmutter %s: %d crystals"), *GetName(), CrystalCount);

	BuildEyes();
	BuildHeart();
}

void AVaelErzmutter::BuildEyes()
{
	for (UStaticMeshComponent* Part : EyeParts)
	{
		if (Part != nullptr)
		{
			Part->DestroyComponent();
		}
	}
	EyeParts.Reset();
	Eyes.Reset();

	UPoseableMeshComponent* QueenMesh = GetFactoryMesh();
	const UVaelErzmutterData* Data = GetData<UVaelErzmutterData>();
	UMaterialInterface* CoreMaterial = nullptr;
	UMaterialInterface* GlowMaterial = nullptr;
	VaelEffects::LoadLookMaterials(CoreMaterial, GlowMaterial);
	const FName HeadBone(TEXT("head"));
	const FTransform BoneTransform = QueenMesh->GetBoneTransformByName(HeadBone, EBoneSpaces::ComponentSpace);
	for (int32 Index = 0; Index < FMath::Min3(Data->EyeLocations.Num(), Data->EyeNormals.Num(), Data->EyeRadii.Num()); ++Index)
	{
		FEye& Eye = Eyes.AddDefaulted_GetRef();
		Eye.Radius = FMath::Max(3.0f, Data->EyeRadii[Index] * 100.0f);
		Eye.Normal = MutterToMesh(Data->EyeNormals[Index], 1.0f).GetSafeNormal();
		Eye.Centre = MutterToMesh(Data->EyeLocations[Index], 100.0f) - Eye.Normal * Eye.Radius * 0.35f;
		Eye.Bone = BoneTransform;
		Eye.Ball = VaelEffects::AddLookShape(this, CoreMaterial, Data->EyeColor, Data->EyeGlow, 0.6f);
		Eye.Core = VaelEffects::AddLookShape(this, GlowMaterial, Data->EyeColor, Data->EyeGlow * 2.0f);
		for (UStaticMeshComponent* Part : {Eye.Ball, Eye.Core})
		{
			Part->AttachToComponent(QueenMesh, FAttachmentTransformRules::KeepRelativeTransform, HeadBone);
			Part->SetVisibility(true);
			EyeParts.Add(Part);
		}
		const FQuat Facing = FQuat::FindBetweenNormals(FVector::UpVector, Eye.Normal);
		const FTransform BallInMesh(Facing, Eye.Centre, FVector(1.15f, 0.95f, 0.8f) * (2.0f * Eye.Radius / 100.0f));
		Eye.Ball->SetRelativeTransform(BallInMesh.GetRelativeTransform(Eye.Bone));
	}
	UpdateEyes(0.0f);
}

void AVaelErzmutter::BuildHeart()
{
	for (UPointLightComponent* Light : HeartLights)
	{
		if (Light != nullptr)
		{
			Light->DestroyComponent();
		}
	}
	for (UStaticMeshComponent* Glow : HeartGlows)
	{
		if (Glow != nullptr)
		{
			Glow->DestroyComponent();
		}
	}
	HeartLights.Reset();
	HeartGlows.Reset();

	UPoseableMeshComponent* QueenMesh = GetFactoryMesh();
	const UVaelErzmutterData* Data = GetData<UVaelErzmutterData>();
	const FName Bone(TEXT("abdomen"));
	const FTransform BoneTransform = QueenMesh->GetBoneTransformByName(Bone, EBoneSpaces::ComponentSpace);
	const FVector Heart = MutterToMesh(Data->HeartLocation, 100.0f);
	UMaterialInterface* CoreMaterial = nullptr;
	UMaterialInterface* GlowMaterial = nullptr;
	VaelEffects::LoadLookMaterials(CoreMaterial, GlowMaterial);
	for (const FVector& WindowBlender : Data->HeartWindows)
	{
		// The heart shines through the turquoise window of each side: a glow just under the shell and a light outside
		const FVector Window = MutterToMesh(WindowBlender, 100.0f);
		const FVector Out = (Window - Heart).GetSafeNormal2D();
		UStaticMeshComponent* Glow = VaelEffects::AddLookShape(this, GlowMaterial, Data->HeartColor, 2.0f);
		Glow->AttachToComponent(QueenMesh, FAttachmentTransformRules::KeepRelativeTransform, Bone);
		Glow->SetVisibility(true);
		Glow->SetCastShadow(false);
		const FTransform GlowInMesh(FQuat::FindBetweenNormals(FVector::UpVector, Out), Window - Out * 18.0f, FVector(0.9f, 0.7f, 0.35f));
		Glow->SetRelativeTransform(GlowInMesh.GetRelativeTransform(BoneTransform));
		HeartGlows.Add(Glow);

		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(QueenMesh, Bone);
		Light->SetRelativeLocation(FTransform(Window + Out * 60.0f).GetRelativeTransform(BoneTransform).GetLocation());
		Light->SetLightColor(Data->HeartColor);
		Light->SetAttenuationRadius(650.0f);
		Light->SetCastShadows(false);
		Light->SetIntensity(Data->HeartLight);
		Light->RegisterComponent();
		HeartLights.Add(Light);
	}
}

void AVaelErzmutter::BuildFetters()
{
	// Phase 1: her abdomen is grown into the rock: great Kernerz columns stand around it in the ground
	const TArray<UStaticMesh*> Meshes = KernerzMeshes();
	if (Meshes.IsEmpty())
	{
		return;
	}
	const FVector Feet = FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	FRandomStream Random(CrystalSeed + 17);
	for (int32 Index = 0; Index < 9; ++Index)
	{
		// Her front is +X of the actor, the abdomen lies behind the capsule centre
		// Along both flanks of the abdomen and round its end, close to the body
		const float Angle = FMath::DegreesToRadians(75.0f + 210.0f * Index / 8.0f + Random.FRandRange(-6.0f, 6.0f));
		const FVector Around = FVector(-150.0f + FMath::Cos(Angle) * 175.0f, FMath::Sin(Angle) * 140.0f, 0.0f);
		UStaticMeshComponent* Column = NewObject<UStaticMeshComponent>(this);
		Column->SetStaticMesh(Meshes[Random.RandRange(0, Meshes.Num() - 1)]);
		Column->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Column->SetCanEverAffectNavigation(false);
		Column->SetupAttachment(RootComponent);
		// They grow up out of the rock and lean in over her body like a clamp
		const FVector Lean = (-FVector(Around.X + 150.0f, Around.Y, 0.0f).GetSafeNormal() * 0.55f + FVector::UpVector).GetSafeNormal();
		const float Size = Random.FRandRange(2.4f, 3.6f);
		Column->SetRelativeTransform(FTransform(FQuat::FindBetweenNormals(FVector::UpVector, Lean) * FQuat(FVector::UpVector, Random.FRandRange(0.0f, UE_TWO_PI)),
			Feet + Around - FVector(0.0f, 0.0f, 35.0f), FVector(Size, Size, Size * Random.FRandRange(1.3f, 2.0f))));
		Column->RegisterComponent();
		if (BandMaterials.Num() > 0)
		{
			Column->SetMaterial(0, BandMaterials[0]);
		}
		Fetters.Add(Column);
	}
}

float AVaelErzmutter::HeartBeat(float Distance) const
{
	const UVaelErzmutterData* Data = GetData<UVaelErzmutterData>();
	const float Interval = (Phase == EPhase::Loose ? Data->LooseBeatInterval : Data->BeatInterval) * (IsHeartOpen() ? 0.6f : 1.0f);
	const float Phase01 = FMath::Frac((BeatTime - Distance / Data->PulseSpeed) / Interval);
	auto Stoss = [Phase01](float Middle, float Height)
	{
		const float X = FMath::Max(0.0f, 1.0f - FMath::Abs(Phase01 - Middle) / 0.08f);
		return X * X * Height;
	};
	return (Stoss(0.08f, 1.0f) + Stoss(0.30f, 0.6f)) / (1.0f + Distance / 220.0f);
}

void AVaelErzmutter::UpdateHeart(float DeltaSeconds)
{
	const UVaelErzmutterData* Data = GetData<UVaelErzmutterData>();
	BeatTime += DeltaSeconds;
	Flare = FMath::Max(0.0f, Flare - DeltaSeconds * 1.5f);
	const float Life = DeathTime < 0.0f ? 1.0f : FMath::Clamp(1.0f - DeathTime / 3.5f, 0.0f, 1.0f);
	const float Open = IsHeartOpen() ? 1.0f : 0.0f;
	const float Beat = HeartBeat(0.0f);
	for (UPointLightComponent* Light : HeartLights)
	{
		Light->SetIntensity(Data->HeartLight * (0.25f + 1.6f * Beat + 1.2f * Open + Flare) * Life);
	}
	for (UStaticMeshComponent* Glow : HeartGlows)
	{
		VaelEffects::SetLookGlow(Glow, (1.5f + 9.0f * Beat + 6.0f * Open + 5.0f * Flare) * Life);
	}
	// The wave runs into the crystals: Kernerz glows from its aura up with the beat that reaches it
	for (int32 Band = 0; Band < BandMaterials.Num(); ++Band)
	{
		const float Wave = HeartBeat(BandDistance[Band]);
		BandMaterials[Band]->SetScalarParameterValue(TEXT("AuraStaerke"), (1.0f + 3.5f * Wave * (1.0f + Open) + 1.5f * Flare) * Life);
	}
}

void AVaelErzmutter::UpdateEyes(float DeltaSeconds)
{
	if (Eyes.IsEmpty() || GetFactoryMesh() == nullptr)
	{
		return;
	}
	const UVaelErzmutterData* Data = GetData<UVaelErzmutterData>();
	EyeTime += DeltaSeconds;
	EyeAnger = FMath::FInterpTo(EyeAnger, bAwake ? 1.0f : 0.0f, DeltaSeconds, 2.0f);
	EyeLife = FMath::FInterpTo(EyeLife, IsDead() ? 0.0f : 1.0f, DeltaSeconds, 0.6f);
	// Slow breath of light, a little of each heartbeat, a flare when the heart opens or she is hurt hard
	const float Breath = 0.78f + 0.22f * FMath::Sin(EyeTime * (0.9f + EyeAnger * 1.2f)) + 0.3f * HeartBeat(250.0f);
	const float Glow = (FMath::Lerp(Data->EyeGlow, Data->AngryEyeGlow, EyeAnger) * Breath + Flare * 5.0f) * EyeLife;
	const AActor* Target = (EyeAnger > 0.2f && EyeLife > 0.5f) ? FindTarget(Data->AggroRange) : nullptr;
	const FTransform MeshToWorld = GetFactoryMesh()->GetComponentTransform();
	for (int32 Index = 0; Index < Eyes.Num(); ++Index)
	{
		FEye& Eye = Eyes[Index];
		FVector Side1, Side2;
		Eye.Normal.FindBestAxisVectors(Side1, Side2);
		FVector Wish = (Side1 * FMath::Sin(EyeTime * 0.31f + Index * 2.1f) + Side2 * FMath::Sin(EyeTime * 0.19f + Index)) * 0.5f;
		if (Target != nullptr)
		{
			const FVector ToTarget = MeshToWorld.InverseTransformVectorNoScale(Target->GetActorLocation() - MeshToWorld.TransformPosition(Eye.Centre)).GetSafeNormal();
			Wish = ToTarget - Eye.Normal * FVector::DotProduct(ToTarget, Eye.Normal);
		}
		Eye.Gaze = DeltaSeconds > 0.0f ? FMath::VInterpTo(Eye.Gaze, Wish.GetClampedToMaxSize(1.0f), DeltaSeconds, Target != nullptr ? 4.0f : 1.0f) : Wish.GetClampedToMaxSize(1.0f);
		const FVector CoreAt = Eye.Centre + Eye.Normal * Eye.Radius * 0.5f + Eye.Gaze * Eye.Radius * 0.35f;
		const float CoreSize = (0.42f + 0.08f * Breath + Flare * 0.2f) * (2.0f * Eye.Radius / 100.0f) * FMath::Max(0.05f, EyeLife);
		Eye.Core->SetRelativeTransform(FTransform(FQuat::Identity, CoreAt, FVector(CoreSize)).GetRelativeTransform(Eye.Bone));
		VaelEffects::SetLookGlow(Eye.Ball, Glow);
		VaelEffects::SetLookGlow(Eye.Core, Glow * 2.2f);
	}
}

float AVaelErzmutter::BrokenShare() const
{
	if (TotalCrystals <= 0)
	{
		return 0.0f;
	}
	int32 Whole = 0;
	for (const UStaticMeshComponent* Crystal : Crystals)
	{
		Whole += (Crystal != nullptr && Crystal->IsVisible()) ? 1 : 0;
	}
	return 1.0f - static_cast<float>(Whole) / TotalCrystals;
}

float AVaelErzmutter::GetIncomingDamageMultiplier(const FGameplayTagContainer& DamageTags) const
{
	const UVaelErzmutterData* Data = GetData<UVaelErzmutterData>();
	const float Multiplier = Super::GetIncomingDamageMultiplier(DamageTags);
	if (IsHeartOpen())
	{
		return Multiplier * Data->HeartDamage;
	}
	// The shell softens every hit; half of her crystals broken off and it is gone
	return Multiplier * FMath::Lerp(Data->ShellDamage, 1.0f, FMath::Clamp(BrokenShare() * 2.0f, 0.0f, 1.0f));
}

void AVaelErzmutter::OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags)
{
	Super::OnDamageTaken(Damage, DamageTags);
	WakeUp();
	if (IsDead() || Damage <= 0.0f)
	{
		return;
	}
	// Heavy blows break more than one crystal
	if (Damage > 40.0f)
	{
		BreakCrystal();
	}
	if (IsHeartOpen())
	{
		Flare = FMath::Min(1.0f, Flare + 0.35f);
	}
	const UVaelErzmutterData* Data = GetData<UVaelErzmutterData>();
	if (Phase == EPhase::Anchored && Data->LooseAtHealth > 0.0f && GetHealth() < GetMaxHealth() * Data->LooseAtHealth)
	{
		StartTearLoose();
	}
}

void AVaelErzmutter::WakeUp()
{
	if (bAwake || IsDead())
	{
		return;
	}
	bAwake = true;
	Anger();
	Flare = 1.0f;
	UVaelNoticeSubsystem::Post(this, LOCTEXT("Awake", "Die Erzmutter erwacht"), LOCTEXT("AwakeDetail", "Ihr Herz schlägt im Hinterleib. Wenn es sich öffnet, trifft jeder Schlag mehr."),
		GetData<UVaelErzmutterData>()->HeartColor, 6.0f);
}

void AVaelErzmutter::OpenHeart()
{
	HeartOpen = GetData<UVaelErzmutterData>()->HeartOpenTime;
	Flare = 1.0f;
	if (!bHeartNoticed)
	{
		bHeartNoticed = true;
		UVaelNoticeSubsystem::Post(this, LOCTEXT("HeartOpen", "Das Herz liegt offen"), LOCTEXT("HeartOpenDetail", "Jetzt zuschlagen!"), GetData<UVaelErzmutterData>()->HeartColor, 3.5f);
	}
}

void AVaelErzmutter::StartTearLoose()
{
	if (Phase != EPhase::Anchored || IsDead())
	{
		return;
	}
	WakeUp();
	Phase = EPhase::TearingLoose;
	PhaseTime = 0.0f;
	Action = EAction::None;
	UVaelNoticeSubsystem::Post(this, LOCTEXT("Loose", "Die Erzmutter reißt sich los"), FText::GetEmpty(), GetData<UVaelErzmutterData>()->HeartColor, 4.0f);
}

void AVaelErzmutter::TickTearLoose(float DeltaSeconds)
{
	const UVaelErzmutterData* Data = GetData<UVaelErzmutterData>();
	const float Before = PhaseTime;
	PhaseTime += DeltaSeconds;
	UVaelLegIKComponent* Legs = GetFactoryLegs();
	// She strains: the body jerks, faster and harder, until the fetters burst at two thirds of the time
	if (Legs != nullptr && FMath::FloorToInt(PhaseTime * 6.0f) != FMath::FloorToInt(Before * 6.0f))
	{
		const float Strain = FMath::Clamp(PhaseTime / Data->LooseDuration, 0.2f, 1.0f);
		Legs->AddBodyJolt(FVector(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-0.5f, 1.0f)) * 30.0f * Strain);
		UVaelHitFeedbackSubsystem::Shake(this, 0.15f * Strain);
	}
	const float Burst = Data->LooseDuration * 0.65f;
	if (Before < Burst && PhaseTime >= Burst)
	{
		BurstFetters();
		Flare = 1.0f;
		UVaelHitFeedbackSubsystem::Shake(this, 1.0f);
		if (Legs != nullptr)
		{
			Legs->AddBodyJolt(FVector(0.0f, 0.0f, 60.0f));
		}
		// The ground cracks around her: everyone close is thrown back
		FVaelSpellHit Hit;
		Hit.Damage = Data->StompDamage * 0.6f;
		Hit.Element = EVaelElement::Earth;
		Hit.Knockback = 1100.0f;
		if (AVaelGroundStrike* Strike = AVaelGroundStrike::SpawnStrike(this, GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), Hit, Data->StompRadius * 0.8f, 0.05f, Data->HeartColor))
		{
			Strike->SetLook(EVaelStrikeLook::Burst);
		}
	}
	if (PhaseTime >= Data->LooseDuration)
	{
		Phase = EPhase::Loose;
		PhaseTime = 0.0f;
		StompTimer = 2.5f;
		ShardTimer = 5.0f;
		CastCall();
	}
}

void AVaelErzmutter::BurstFetters()
{
	const TArray<UStaticMesh*> Meshes = KernerzMeshes();
	for (UStaticMeshComponent* Column : Fetters)
	{
		if (Column == nullptr || !Column->IsVisible())
		{
			continue;
		}
		FVaelDebris Pieces;
		Pieces.Meshes = Meshes;
		Pieces.Count = 7;
		Pieces.Spread = 70.0f;
		Pieces.Speed = 520.0f;
		Pieces.Lift = 520.0f;
		Pieces.Lifetime = 2.0f;
		Pieces.MinSize = 14.0f;
		Pieces.MaxSize = 40.0f;
		AVaelDebrisBurst::Spawn(this, Column->Bounds.Origin, Pieces);
		Column->SetVisibility(false);
	}
}

void AVaelErzmutter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Heart, eyes and death run on the real time: far from the players she ticks seldom with clamped steps
	const float Now = GetWorld()->GetTimeSeconds();
	const float Real = LastLookTime < 0.0f ? DeltaSeconds : FMath::Clamp(Now - LastLookTime, 0.0f, 0.5f);
	LastLookTime = Now;
	UpdateHeart(Real);
	UpdateEyes(Real);
	if (IsDead())
	{
		TickDeath(Real);
	}
}

bool AVaelErzmutter::CanSee(const AActor* Other) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ErzmutterSight), false, this);
	Params.AddIgnoredActor(Other);
	const FVector Eye = GetActorLocation() + FVector(0.0f, 0.0f, 120.0f);
	const FVector Goal = Other->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);
	return !GetWorld()->LineTraceTestByChannel(Eye, Goal, ECC_Visibility, Params);
}

void AVaelErzmutter::TurnTowards(const FVector& Location, float DeltaSeconds)
{
	const FVector Direction = (Location - GetActorLocation()).GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		return;
	}
	const FRotator Goal(0.0f, Direction.Rotation().Yaw, 0.0f);
	SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), Goal, DeltaSeconds, GetData<UVaelErzmutterData>()->TurnSpeed));
}

int32 AVaelErzmutter::CountColony(int32* OutDaughters) const
{
	int32 Count = 0;
	int32 Daughters = 0;
	const float Range = GetData<UVaelErzmutterData>()->AlarmRange;
	for (TActorIterator<AVaelSchuerfameise> It(GetWorld()); It; ++It)
	{
		if (*It == this || It->IsDead() || FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) > Range)
		{
			continue;
		}
		++Count;
		Daughters += It->IsA<AVaelErztochter>() ? 1 : 0;
	}
	if (OutDaughters != nullptr)
	{
		*OutDaughters = Daughters;
	}
	return Count;
}

void AVaelErzmutter::TickBehavior(float DeltaSeconds)
{
	const UVaelErzmutterData* Data = GetData<UVaelErzmutterData>();
	if (!bAwake)
	{
		// She wakes when someone stands in her chamber, not behind the rock
		const AActor* Near = FindTarget(Data->AggroRange);
		if (Near != nullptr && CanSee(Near))
		{
			WakeUp();
		}
		return;
	}
	Anger();
	HeartTimer -= DeltaSeconds;
	HeartOpen = FMath::Max(0.0f, HeartOpen - DeltaSeconds);
	if (HeartTimer <= 0.0f)
	{
		HeartTimer = Data->HeartOpenEvery * (Phase == EPhase::Loose ? 0.75f : 1.0f);
		OpenHeart();
	}
	if (Phase == EPhase::TearingLoose)
	{
		TickTearLoose(DeltaSeconds);
		return;
	}
	SeedTimer -= DeltaSeconds;
	CallTimer -= DeltaSeconds;
	StompTimer -= DeltaSeconds;
	ShardTimer -= DeltaSeconds;
	BiteTimer -= DeltaSeconds;

	float Distance = 0.0f;
	AActor* Target = FindTarget(Data->AggroRange * 1.5f, &Distance);
	if (Target == nullptr)
	{
		return;
	}
	const float Reach = Data->CollisionRadius * GetActorScale3D().X + Data->BiteReach;

	// A cast in progress: she rears for it, then it goes off
	if (Action != EAction::None)
	{
		ActionTime += DeltaSeconds;
		TurnTowards(Target->GetActorLocation(), DeltaSeconds * 0.5f);
		const float Windup = Action == EAction::Call ? 1.6f : Action == EAction::Stomp ? 0.9f : 0.7f;
		if (ActionTime >= Windup)
		{
			switch (Action)
			{
			case EAction::Seed: CastSeed(); break;
			case EAction::Call: CastCall(); break;
			case EAction::Stomp: CastStomp(Target); break;
			case EAction::Shards: CastShards(Target); break;
			default: break;
			}
			Action = EAction::None;
		}
		return;
	}

	int32 Daughters = 0;
	const int32 Colony = CountColony(&Daughters);
	auto Start = [this](EAction InAction)
	{
		Action = InAction;
		ActionTime = 0.0f;
		Crouch = 0.0f;
		if (UVaelLegIKComponent* Legs = GetFactoryLegs())
		{
			Legs->AddBodyJolt(FVector(0.0f, 0.0f, 25.0f));
		}
	};
	if (CallTimer <= 0.0f && Colony < Data->CallColony)
	{
		CallTimer = Data->CallCooldown;
		Start(EAction::Call);
		return;
	}
	if (Phase == EPhase::Loose && StompTimer <= 0.0f && Distance < Data->StompRadius)
	{
		StompTimer = Data->StompCooldown;
		Start(EAction::Stomp);
		return;
	}
	if (Phase == EPhase::Loose && ShardTimer <= 0.0f && Distance < Data->ShardRange)
	{
		ShardTimer = Data->ShardCooldown;
		Start(EAction::Shards);
		return;
	}
	if (SeedTimer <= 0.0f)
	{
		SeedTimer = Data->SeedCooldown * (Phase == EPhase::Loose ? 1.3f : 1.0f);
		Start(EAction::Seed);
		return;
	}

	// Bite whoever comes close; once loose she walks slowly after her target
	if (Distance <= Reach)
	{
		TurnTowards(Target->GetActorLocation(), DeltaSeconds);
		if (BiteTimer <= 0.0f)
		{
			BiteTimer = Data->BiteInterval;
			const FVector ToTarget = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			if (FVector::DotProduct(ToTarget, GetActorForwardVector()) > 0.4f)
			{
				HitPlayer(Target, Data->BiteDamage, EVaelElement::Earth);
				BiteLunge();
			}
		}
	}
	else if (Phase == EPhase::Loose)
	{
		MoveTowards(Target->GetActorLocation(), Data->LooseSpeed);
	}
	else
	{
		TurnTowards(Target->GetActorLocation(), DeltaSeconds);
	}
}

void AVaelErzmutter::CastSeed()
{
	// Kristallsaat: the warning rings first, then columns of Kernerz burst out of the ground
	const UVaelErzmutterData* Data = GetData<UVaelErzmutterData>();
	FVaelSpellHit Hit;
	Hit.Damage = Data->SeedDamage;
	Hit.Element = EVaelElement::Earth;
	Hit.Knockback = 350.0f;
	Hit.StunDuration = 0.4f;
	const TArray<UStaticMesh*> Meshes = KernerzMeshes();
	TWeakObjectPtr<AVaelErzmutter> WeakThis(this);
	ForEachActivePlayer([&](AVaelCharacter* Player)
	{
		if (FVector::Dist2D(Player->GetActorLocation(), GetActorLocation()) > Data->AggroRange * 1.5f || !CanSee(Player))
		{
			return;
		}
		for (int32 Index = 0; Index < Data->SeedPerPlayer; ++Index)
		{
			// The first right under the player, the next where they are going
			const FVector Lead = Player->GetVelocity() * Data->SeedDelay * (0.5f + 0.5f * Index);
			const FVector Aim = Player->GetActorLocation() + (Index == 0 ? FVector::ZeroVector : Lead) + FVector(FMath::RandPointInCircle(60.0f * Index), 300.0f);
			FVector Ground;
			if (!AVaelCreature::FindGround(GetWorld(), Aim, Ground))
			{
				continue;
			}
			const float Delay = Data->SeedDelay + 0.25f * Index;
			if (AVaelGroundStrike* Strike = AVaelGroundStrike::SpawnStrike(this, Ground, Hit, Data->SeedRadius, Delay, Data->HeartColor))
			{
				Strike->SetLook(EVaelStrikeLook::Crystal);
			}
			FTimerHandle Handle;
			GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakThis, Ground, Meshes, Data]()
			{
				if (!WeakThis.IsValid())
				{
					return;
				}
				FVaelDebris Column;
				Column.Meshes = Meshes;
				Column.Count = 9;
				Column.Spread = 40.0f;
				Column.Speed = 160.0f;
				Column.Lift = 900.0f;
				Column.Lifetime = 1.6f;
				Column.MinSize = 30.0f;
				Column.MaxSize = 70.0f;
				AVaelDebrisBurst::Spawn(WeakThis.Get(), Ground + FVector(0.0f, 0.0f, 20.0f), Column);
				FVaelDebris Light;
				Light.bSoft = true;
				Light.Count = 10;
				Light.Spread = Data->SeedRadius * 0.6f;
				Light.Speed = 200.0f;
				Light.Lift = 380.0f;
				Light.Gravity = -100.0f;
				Light.Lifetime = 0.7f;
				Light.MinSize = 8.0f;
				Light.MaxSize = 18.0f;
				Light.Color = Data->HeartColor;
				Light.Glow = 6.0f;
				Light.bLandOnGround = false;
				AVaelDebrisBurst::Spawn(WeakThis.Get(), Ground + FVector(0.0f, 0.0f, 30.0f), Light);
			}), Delay, false);
		}
	});
	Flare = FMath::Max(Flare, 0.6f);
}

void AVaelErzmutter::CastCall()
{
	// Ruf: the heart flares, a ring of light goes out, the colony comes out of the rock around her
	const UVaelErzmutterData* Data = GetData<UVaelErzmutterData>();
	Flare = 1.0f;
	FVaelDebris Ring;
	Ring.bSoft = true;
	Ring.Count = 60;
	Ring.Spread = 160.0f;
	Ring.Speed = 1500.0f;
	Ring.Lift = 0.0f;
	Ring.Gravity = 0.0f;
	Ring.Drag = 2.0f;
	Ring.Lifetime = 0.8f;
	Ring.MinSize = 12.0f;
	Ring.MaxSize = 24.0f;
	Ring.Color = Data->HeartColor;
	Ring.Glow = 3.0f;
	Ring.bLandOnGround = false;
	AVaelDebrisBurst::Spawn(this, GetActorLocation(), Ring);

	int32 Daughters = 0;
	const int32 Colony = CountColony(&Daughters);
	const int32 Room = FMath::Max(0, Data->CallColony - Colony);
	const int32 NewDaughters = FMath::Max(0, FMath::Min3(Data->CallDaughters, Data->MaxDaughters - Daughters, Room));
	const int32 NewWorkers = FMath::Min(Data->CallWorkers, Room - FMath::Max(0, NewDaughters));
	for (int32 Index = 0; Index < NewDaughters + NewWorkers; ++Index)
	{
		const FVector2D Offset = FMath::RandPointInCircle(1.0f).GetSafeNormal() * FMath::FRandRange(500.0f, 850.0f);
		FVector Ground;
		if (!AVaelCreature::FindGround(GetWorld(), GetActorLocation() + FVector(Offset, 300.0f), Ground))
		{
			continue;
		}
		if (Index < NewDaughters)
		{
			if (AVaelErztochter* Daughter = Cast<AVaelErztochter>(AVaelCreature::SpawnCreature(GetWorld(), GetMutableDefault<UVaelErztochterData>(), Ground, GetActorRotation())))
			{
				Daughter->SetupDaughter(FMath::RandRange(1, 4), false);
				Daughter->Anger();
			}
		}
		else if (AVaelSchuerfameise* Ant = Cast<AVaelSchuerfameise>(AVaelCreature::SpawnCreature(GetWorld(), GetMutableDefault<UVaelSchuerfameiseData>(), Ground, GetActorRotation())))
		{
			Ant->SetupAnt(MutterOre, false, false);
			Ant->Anger();
		}
		FVaelDebris Rocks;
		Rocks.Count = 8;
		Rocks.Spread = 60.0f;
		Rocks.Speed = 260.0f;
		Rocks.Lift = 380.0f;
		Rocks.Lifetime = 1.0f;
		Rocks.MinSize = 6.0f;
		Rocks.MaxSize = 14.0f;
		Rocks.RockShare = 0.8f;
		AVaelDebrisBurst::Spawn(this, Ground + FVector(0.0f, 0.0f, 10.0f), Rocks);
	}
	// Her colony around hears her too
	for (TActorIterator<AVaelSchuerfameise> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->IsDead() && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < Data->AlarmRange)
		{
			It->Anger();
		}
	}
	UE_LOG(LogVael, Log, TEXT("Erzmutter: call, %d daughters + %d workers"), NewDaughters, NewWorkers);
}

void AVaelErzmutter::CastStomp(const AActor* Target)
{
	const UVaelErzmutterData* Data = GetData<UVaelErzmutterData>();
	FVaelSpellHit Hit;
	Hit.Damage = Data->StompDamage;
	Hit.Element = EVaelElement::Earth;
	Hit.Knockback = 900.0f;
	const FVector Feet = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	if (AVaelGroundStrike* Strike = AVaelGroundStrike::SpawnStrike(this, Feet, Hit, Data->StompRadius, 0.6f, Data->HeartColor))
	{
		Strike->SetLook(EVaelStrikeLook::Burst);
	}
	FVaelDebris Rocks;
	Rocks.Count = 22;
	Rocks.Spread = 260.0f;
	Rocks.Speed = 620.0f;
	Rocks.Lift = 480.0f;
	Rocks.Lifetime = 1.3f;
	Rocks.MinSize = 8.0f;
	Rocks.MaxSize = 22.0f;
	Rocks.RockShare = 0.6f;
	Rocks.Meshes = KernerzMeshes();
	AVaelDebrisBurst::Spawn(this, Feet + FVector(0.0f, 0.0f, 20.0f), Rocks);
	if (UVaelLegIKComponent* Legs = GetFactoryLegs())
	{
		Legs->AddBodyJolt(FVector(0.0f, 0.0f, -55.0f));
	}
	UVaelHitFeedbackSubsystem::Shake(this, 0.6f);
}

void AVaelErzmutter::CastShards(const AActor* Target)
{
	// Splitterfächer: Kernerz torn from her ridge, spinning to the ground in a fan towards her target
	const UVaelErzmutterData* Data = GetData<UVaelErzmutterData>();
	FVaelSpellHit Hit;
	Hit.Damage = Data->ShardDamage;
	Hit.Element = EVaelElement::Earth;
	const TArray<UStaticMesh*> Meshes = KernerzMeshes();
	const FVector Aim = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const FVector From = GetActorLocation() + FVector(0.0f, 0.0f, 260.0f);
	constexpr float Flight = 0.7f;
	for (int32 Index = 0; Index < Data->ShardCount; ++Index)
	{
		const float Angle = FMath::Lerp(-35.0f, 35.0f, Data->ShardCount > 1 ? static_cast<float>(Index) / (Data->ShardCount - 1) : 0.5f);
		const FVector Direction = Aim.RotateAngleAxis(Angle + FMath::FRandRange(-4.0f, 4.0f), FVector::UpVector);
		FVector Ground;
		if (!AVaelCreature::FindGround(GetWorld(), GetActorLocation() + Direction * FMath::FRandRange(Data->ShardRange * 0.4f, Data->ShardRange) + FVector(0.0f, 0.0f, 300.0f), Ground))
		{
			continue;
		}
		if (!Meshes.IsEmpty())
		{
			AVaelOreShard::Throw(GetWorld(), From, Ground, Flight, 220.0f, Meshes[FMath::RandRange(0, Meshes.Num() - 1)], FMath::FRandRange(30.0f, 46.0f),
				EVaelShardImpact::Plain, Data->HeartColor);
		}
		if (AVaelGroundStrike* Strike = AVaelGroundStrike::SpawnStrike(this, Ground, Hit, 130.0f, Flight, Data->HeartColor))
		{
			Strike->SetLook(EVaelStrikeLook::Crystal);
		}
	}
	BreakCrystal();
	Flare = FMath::Max(Flare, 0.5f);
}

TArray<FVaelLootEntry> AVaelErzmutter::GetLoot() const
{
	// Kernerz from her body, and now and then an ore of every working group of her colony
	TArray<FVaelLootEntry> Loot = AVaelCreature::GetLoot();
	Loot.Add(OreLoot(MutterOre, 1.0f, 3, 5));
	for (const TCHAR* Each : {TEXT("Rosteisen"), TEXT("Schwefelkies"), TEXT("Gruenspan"), TEXT("Blutzinnober"), TEXT("Salzspat")})
	{
		Loot.Add(OreLoot(Each, 0.5f, 1, 2));
	}
	return Loot;
}

void AVaelErzmutter::Die()
{
	Super::Die();
	DeathTime = 0.0f;
	NextBurst = 0;
	BurstTimer = 0.0f;
	// Her own end takes its time: the heart goes out, then the crystals burst from it outwards
	SetLifeSpan(16.0f);
	UVaelHitFeedbackSubsystem::Shake(this, 1.2f);
	UVaelNoticeSubsystem::Post(this, LOCTEXT("Fallen", "Die Erzmutter ist gefallen"), LOCTEXT("FallenDetail", "Ihr Herz erlischt, das Kernerz bricht von ihr ab."),
		GetData<UVaelErzmutterData>()->HeartColor, 8.0f);
}

void AVaelErzmutter::TickDeath(float DeltaSeconds)
{
	const float Before = DeathTime;
	DeathTime += DeltaSeconds;
	if (DeathTime < 2.5f)
	{
		// Last beats: the light flickers
		Flare = FMath::FRand() < 0.15f ? 0.8f : Flare;
		return;
	}
	if (Before < 2.5f)
	{
		// The fetters break with her
		BurstFetters();
	}
	if (Before < 3.6f && DeathTime >= 3.6f)
	{
		for (UStaticMeshComponent* Glow : HeartGlows)
		{
			Glow->SetVisibility(false);
		}
		for (UPointLightComponent* Light : HeartLights)
		{
			Light->SetVisibility(false);
		}
	}
	if (DeathTime > 10.0f)
	{
		// The bare body sinks into the rock
		SetFactoryMeshOffset(FVector(0.0f, 0.0f, -70.0f * FMath::Square(DeathTime - 10.0f)), 1.0f, 0.0f);
	}
	BurstTimer -= DeltaSeconds;
	if (BurstTimer > 0.0f || NextBurst >= CrystalsByHeart.Num())
	{
		return;
	}
	BurstTimer = 0.06f;
	// A handful at a time, from the heart outwards; some fall whole for the players
	const TArray<UStaticMesh*> Meshes = KernerzMeshes();
	for (int32 Step = 0; Step < 14 && NextBurst < CrystalsByHeart.Num(); ++Step)
	{
		UStaticMeshComponent* Crystal = CrystalsByHeart[NextBurst++].Key;
		if (Crystal == nullptr || !Crystal->IsVisible())
		{
			continue;
		}
		const FBoxSphereBounds Bounds = Crystal->Bounds;
		Crystal->SetVisibility(false);
		if (Step % 3 == 0)
		{
			FVaelDebris Crumbs;
			Crumbs.Meshes = {Crystal->GetStaticMesh()};
			Crumbs.Count = 3;
			Crumbs.Spread = Bounds.SphereRadius * 0.5f;
			Crumbs.Speed = 260.0f;
			Crumbs.Lift = 300.0f;
			Crumbs.Lifetime = 1.6f;
			Crumbs.MinSize = Bounds.SphereRadius * 0.4f;
			Crumbs.MaxSize = Bounds.SphereRadius * 0.8f;
			AVaelDebrisBurst::Spawn(this, Bounds.Origin, Crumbs);
		}
		if (NextBurst % 60 == 0 && !Meshes.IsEmpty())
		{
			DropOrePieces(MutterOre, Bounds.Origin, 2, Meshes[FMath::RandRange(0, Meshes.Num() - 1)], 22.0f);
		}
	}
}

void FVaelAmeisenKolonie::SpawnInCaves(UWorld* World, TFunctionRef<bool(const ATargetPoint*)> Take, TArray<TWeakObjectPtr<AVaelCreature>>* Born)
{
	if (World == nullptr || !World->IsGameWorld())
	{
		return;
	}
	// The places of the Ameisenbau; the one furthest north is the great chamber
	TArray<ATargetPoint*> Places;
	for (TActorIterator<ATargetPoint> It(World); It; ++It)
	{
		if (It->ActorHasTag(TEXT("VaelHoehleGegner")) && AVaelIndoorLevel::PlaceKeyAt(World, It->GetActorLocation()).Contains(TEXT("L_Ameisenbau")))
		{
			Places.Add(*It);
		}
	}
	if (Places.IsEmpty())
	{
		return;
	}
	Places.Sort([](const ATargetPoint& A, const ATargetPoint& B) { return A.GetActorLocation().X > B.GetActorLocation().X; });
	// In the open world not every place may be loaded yet: the great chamber lies at the north edge of the Ameisenbau
	// (about 35 m from it), so 50 m further north is outside; the whole level L_Ameisenbau has all its places loaded
	const ATargetPoint* Chamber = Places[0];
	const bool bWholeLevel = UWorld::RemovePIEPrefix(World->GetMapName()).Contains(TEXT("L_Ameisenbau"));
	if (!bWholeLevel && AVaelIndoorLevel::PlaceKeyAt(World, Chamber->GetActorLocation() + FVector(5000.0f, 0.0f, 0.0f)).Contains(TEXT("L_Ameisenbau")))
	{
		Chamber = nullptr;
	}

	// The workers of the Ameisenbau (Scripts/BuildHoehle.py ERZE) and the pair whose daughter leads each ore
	static const TCHAR* const Ores[] = {TEXT("Rosteisen"), TEXT("Schwefelkies"), TEXT("Gruenspan"), TEXT("Blutzinnober"), TEXT("Salzspat")};
	auto PairOf = [](FName InOre)
	{
		for (int32 Pair = 1; Pair <= 5; ++Pair)
		{
			FName Lead, Companion;
			AVaelErztochter::GetPairOres(Pair, Lead, Companion);
			if (Lead == InOre)
			{
				return Pair;
			}
		}
		return 0;
	};
	int32 Count = 0;
	auto Spawn = [&](UVaelCreatureData* Data, const FVector& Around, float Radius) -> AVaelCreature*
	{
		FVector Ground;
		const FVector2D Offset = FMath::RandPointInCircle(Radius);
		if (!AVaelCreature::FindGround(World, Around + FVector(Offset, 250.0f), Ground) || FMath::Abs(Ground.Z - Around.Z) > 300.0f)
		{
			return nullptr;
		}
		AVaelCreature* Creature = AVaelCreature::SpawnCreature(World, Data, Ground, FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f));
		if (Creature != nullptr)
		{
			++Count;
			if (Born != nullptr)
			{
				Born->Add(Creature);
			}
		}
		return Creature;
	};
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		const ATargetPoint* Place = Places[Index];
		if (!Take(Place))
		{
			continue;
		}
		const FVector At = Place->GetActorLocation();
		if (Place == Chamber)
		{
			// The great chamber: the mother in the middle, her guard and her Kernerz brood around her
			if (Spawn(GetMutableDefault<UVaelErzmutterData>(), At, 50.0f) == nullptr)
			{
				UE_LOG(LogVael, Warning, TEXT("Ameisenbau: no ground for the Erzmutter at %s"), *At.ToCompactString());
			}
			for (int32 Guard = 0; Guard < 2; ++Guard)
			{
				if (AVaelErztochter* Daughter = Cast<AVaelErztochter>(Spawn(GetMutableDefault<UVaelErztochterData>(), At, 1400.0f)))
				{
					Daughter->SetupDaughter(FMath::RandRange(1, 4), false);
				}
			}
			for (int32 Worker = 0; Worker < 4; ++Worker)
			{
				if (AVaelSchuerfameise* Ant = Cast<AVaelSchuerfameise>(Spawn(GetMutableDefault<UVaelSchuerfameiseData>(), At, 1200.0f)))
				{
					Ant->SetupAnt(TEXT("Kernerz"), Worker == 0, false);
				}
			}
			// Kernerz veins round the walls of her chamber, the only ones in the Ameisenbau (the ore she is made of)
			if (UVaelHarvestableData* Vein = LoadObject<UVaelHarvestableData>(nullptr, TEXT("/Game/Vael/Nature/DA_Harvest_Kernerz.DA_Harvest_Kernerz")))
			{
				for (int32 VeinIndex = 0; VeinIndex < 3; ++VeinIndex)
				{
					FVector Ground;
					const float Angle = UE_TWO_PI * (VeinIndex + FMath::FRand() * 0.5f) / 3.0f;
					if (!AVaelCreature::FindGround(World, At + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * FMath::FRandRange(1500.0f, 2100.0f) + FVector(0.0f, 0.0f, 250.0f), Ground)
						|| FMath::Abs(Ground.Z - At.Z) > 300.0f)
					{
						continue;
					}
					const FTransform Where(FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f), Ground);
					if (AVaelHarvestable* Ore = World->SpawnActorDeferred<AVaelHarvestable>(AVaelHarvestable::StaticClass(), Where))
					{
						Ore->SetData(Vein);
						Ore->FinishSpawning(Where);
					}
				}
			}
			continue;
		}
		// A working group of one ore; every third place guarded by a daughter of that ore
		const FName GroupOre = Ores[FMath::RandRange(0, UE_ARRAY_COUNT(Ores) - 1)];
		for (int32 Worker = FMath::RandRange(3, 5); Worker > 0; --Worker)
		{
			if (AVaelSchuerfameise* Ant = Cast<AVaelSchuerfameise>(Spawn(GetMutableDefault<UVaelSchuerfameiseData>(), At, 450.0f)))
			{
				Ant->SetupAnt(GroupOre, FMath::FRand() < 0.15f, false);
				// The Tropfseuche brought the maggots into the colony: now and then one is taken over by the mass
				if (FMath::FRand() < UVaelMadenSettings::Get()->AntChance)
				{
					Ant->MakeMadenameise();
				}
			}
		}
		if (Index % 3 == 1 && PairOf(GroupOre) > 0)
		{
			if (AVaelErztochter* Daughter = Cast<AVaelErztochter>(Spawn(GetMutableDefault<UVaelErztochterData>(), At, 300.0f)))
			{
				Daughter->SetupDaughter(PairOf(GroupOre), false);
			}
		}
	}
	if (Count > 0)
	{
		UE_LOG(LogVael, Log, TEXT("Ameisenbau: %d ants of the colony"), Count);
	}
}

#undef LOCTEXT_NAMESPACE
