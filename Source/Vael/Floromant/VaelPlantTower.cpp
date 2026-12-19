// Copyright Epic Games, Inc. All Rights Reserved.

#include "Floromant/VaelPlantTower.h"
#include "Floromant/VaelFloromantComponent.h"
#include "Floromant/VaelEyeBerry.h"
#include "Floromant/VaelMoonVeil.h"
#include "World/VaelGround.h"
#include "Components/SplineMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Floromant/VaelBindweedLasso.h"
#include "Floromant/VaelFairyEscort.h"
#include "Floromant/VaelFloromantSettings.h"
#include "Floromant/VaelFireLimb.h"
#include "Floromant/VaelAdernbaum.h"
#include "Floromant/VaelGlimmDome.h"
#include "Floromant/VaelPlantArmData.h"
#include "Floromant/VaelPlant.h"
#include "Floromant/VaelRoseHeart.h"
#include "Floromant/VaelSymbiosisKnotComponent.h"
#include "Magic/VaelDebrisBurst.h"
#include "Combat/VaelHitFeedbackSubsystem.h"
#include "Magic/VaelSpellEffects.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/VaelCharacter.h"
#include "UI/VaelCombatTextSubsystem.h"
#include "World/VaelSafeZone.h"
#include "Combat/VaelCombatStatics.h"
#include "Combat/VaelCharacterBase.h"
#include "Magic/VaelElementTypes.h"
#include "Magic/VaelGroundArea.h"
#include "Magic/VaelCloudCards.h"
#include "Magic/VaelLightningBolt.h"
#include "Magic/VaelMagicSettings.h"
#include "Magic/VaelSurfacePool.h"
#include "Creatures/VaelPollenBurst.h"
#include "Magic/VaelSpellVortex.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/IConsoleManager.h"

// Until the earth pair is chosen the Erddrache can be looked at on any dragon (1 = every dragon grows as the Erddrache)
static TAutoConsoleVariable<int32> CVarVaelEarthDragonTest(TEXT("Vael.Drache.ErdTest"), 0, TEXT("1: every dragon grows as the Erddrache (look test)"));
static TAutoConsoleVariable<int32> CVarVaelPollenDragonTest(
	TEXT("Vael.Drache.PollenTest"),
	0,
	TEXT("1: every storm dragon on the Drachenweg is a Bluetenstaubdrache (test)"));
static TAutoConsoleVariable<int32> CVarVaelPitchDragonTest(
	TEXT("Vael.Drache.PechTest"),
	0,
	TEXT("1: every fire dragon on the Drachenweg is a Pechdrache (test)"));
static TAutoConsoleVariable<int32> CVarVaelSwampDragonTest(
	TEXT("Vael.Drache.SumpfTest"),
	0,
	TEXT("1 = every earth dragon is a swamp dragon (to test it without a water and earth pair)."));
#include "Vael.h"
#include "VaelAssets.h"

namespace
{
	/** Twisted vines of the column, stalks of the crown */
	constexpr int32 TowerColumnVines = 4;
	constexpr int32 TowerCrownStalks = 5;

	/** Glutdisteln in the throat ring of the plant dragon, all fired in one drumfire */
	constexpr int32 DragonDrumHeads = 8;

	/** Seconds a tower needs to grow out of the ground, and to wither */
	constexpr float TowerGrowTime = 0.8f;
	constexpr float TowerWitherTime = 0.6f;

	/** Length of the stalk meshes along +Z, in cm (Tools/Pflanzenarm) */
	constexpr float TowerStalkMeshLength = 100.0f;

	/** Shared trunk of a symbiosis: how much taller than a tower, where on it the legs of both towers meet, how often the two
	 *  strands twist round each other above, and the pieces each vine is split into up the trunk */
	constexpr float TrunkHeightScale = 1.3f;
	constexpr float TrunkMerge = 0.3f;
	constexpr float TrunkTwist = 3.0f * UE_PI;
	constexpr int32 TrunkPieces = 3;

	/** Part of the fusion in which the towers lean in until their tops meet; the trunk already grows up meanwhile, so the crowns
	 *  hardly sink on their way into the blossom */
	constexpr float TrunkGather = 0.5f;

	float TrunkGatherAlpha(float Fuse)
	{
		return FMath::SmoothStep(0.0f, TrunkGather, Fuse);
	}

	/** How far up the trunk has grown */
	float TrunkTop(float Fuse)
	{
		return TrunkMerge + (1.0f - TrunkMerge) * FMath::SmoothStep(0.1f, 1.0f, Fuse);
	}

	/** Point and direction of the trunk's middle line at T (0 foot, 1 top), bent as a bow like a single column */
	FVector TrunkPoint(const FVector& Center, const FVector& Bend, float Length, float T)
	{
		const float Angle = Bend.Size();
		if (Angle < KINDA_SMALL_NUMBER)
		{
			return Center + FVector::UpVector * Length * T;
		}
		return Center + Bend / Angle * Length * (1.0f - FMath::Cos(Angle * T)) / Angle + FVector::UpVector * Length * FMath::Sin(Angle * T) / Angle;
	}

	FVector TrunkTangent(const FVector& Bend, float T)
	{
		const float Angle = Bend.Size();
		return Angle < KINDA_SMALL_NUMBER ? FVector::UpVector : FVector::UpVector * FMath::Cos(Angle * T) + Bend / Angle * FMath::Sin(Angle * T);
	}

	/** One vine of a tower's strand: the two strands (Phase 0 and pi) wind round the middle line, the vines of each round their
	 *  strand twice as fast; at the top they draw together into the blossom */
	FVector TrunkVine(const FVector& Center, const FVector& Bend, float Length, float T, float Phase, int32 Index, int32 Count)
	{
		const FVector Middle = TrunkPoint(Center, Bend, Length, T);
		const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector, TrunkTangent(Bend, T));
		const FVector U = Tilt.RotateVector(FVector::ForwardVector);
		const FVector V = Tilt.RotateVector(FVector::RightVector);
		const float Narrow = 1.0f - 0.6f * FMath::SmoothStep(0.8f, 1.0f, T);
		const float Up = T - TrunkMerge;
		const float StrandAngle = Phase + TrunkTwist * Up;
		const float VineAngle = Index * 2.0f * UE_PI / FMath::Max(Count, 1) + 2.0f * TrunkTwist * Up;
		return Middle + (U * FMath::Cos(StrandAngle) + V * FMath::Sin(StrandAngle)) * 14.0f * Narrow + (U * FMath::Cos(VineAngle) + V * FMath::Sin(VineAngle)) * 7.0f * Narrow;
	}

	/** Derivative of a trunk vine by T */
	FVector TrunkVineSlope(const FVector& Center, const FVector& Bend, float Length, float T, float Phase, int32 Index, int32 Count)
	{
		constexpr float Step = 0.01f;
		return (TrunkVine(Center, Bend, Length, T + Step, Phase, Index, Count) - TrunkVine(Center, Bend, Length, T - Step, Phase, Index, Count)) / (2.0f * Step);
	}

	/** The first mesh of the lists that can be loaded */
	UStaticMesh* TowerFirstMesh(std::initializer_list<const TArray<TSoftObjectPtr<UStaticMesh>>*> Lists, int32 Pick = 0)
	{
		for (const TArray<TSoftObjectPtr<UStaticMesh>>* List : Lists)
		{
			if (!List->IsEmpty())
			{
				if (UStaticMesh* Loaded = VaelAssets::LoadOptional((*List)[Pick % List->Num()]))
				{
					return Loaded;
				}
			}
		}
		return nullptr;
	}
}

AVaelPlantTower::AVaelPlantTower()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

AVaelPlantTower* AVaelPlantTower::PlantTower(AVaelCharacter* Gardener, UVaelPlantArmData* InPlant, const FVector& GroundLocation, bool bInShadow)
{
	UWorld* World = Gardener != nullptr ? Gardener->GetWorld() : nullptr;
	if (World == nullptr || InPlant == nullptr)
	{
		return nullptr;
	}

	const FTransform SpawnTransform(FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f), GroundLocation);
	AVaelPlantTower* Tower = World->SpawnActorDeferred<AVaelPlantTower>(AVaelPlantTower::StaticClass(), SpawnTransform, Gardener, Gardener, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Tower == nullptr)
	{
		return nullptr;
	}
	Tower->Plant = InPlant;
	Tower->bShadow = bInShadow && !InPlant->IsLightOnly();
	Tower->LifeLeft = UVaelFloromantSettings::Get()->TowerLifetime;
	Tower->LookDirection = Gardener->GetActorForwardVector();
	Tower->FinishSpawning(SpawnTransform);
	Tower->Build();

	// A Glimmklee tower doesn't fire: it holds a smaller glass dome around itself
	if (InPlant->bShield)
	{
		Tower->Dome = AVaelGlimmDome::Raise(Gardener, Tower, InPlant, EVaelSymbiosis::None,
			InPlant->TowerShieldRadius * (UVaelFireLimbComponent::ChoiceOf(Gardener, InPlant) == 1 ? UVaelFloromantSettings::Get()->LargeDomeScale : 1.0f), Tower->bShadow);
	}

	// Earth breaks open where it goes in
	FVaelDebris Earth;
	Earth.Count = 16;
	Earth.Spread = 50.0f;
	Earth.Speed = 220.0f;
	Earth.Lift = 260.0f;
	Earth.Lifetime = 0.9f;
	Earth.MinSize = 3.0f;
	Earth.MaxSize = 8.0f;
	Earth.Color = FLinearColor(0.16f, 0.12f, 0.09f);
	Earth.bStones = true;
	Earth.Count *= 2;
	AVaelDebrisBurst::Spawn(Gardener, GroundLocation, Earth);

	// A tower close by of a plant it can pair with: they grow together, the closest one first
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	AVaelPlantTower* Closest = nullptr;
	float Best = FMath::Square(1000.0f);
	for (TActorIterator<AVaelPlantTower> It(World); It; ++It)
	{
		AVaelPlantTower* Other = *It;
		// A pair of no kind of its own may still grow a dragon of their elements on the Drachenweg (Bluetenstaub: air and earth)
		bool bAnyEarth = false;
		if (Other == Tower || !Other->IsStanding() || Other->Partner.IsValid()
			|| (VaelSymbiosis::Find(InPlant, Other->Plant) == EVaelSymbiosis::None && VaelSymbiosis::FindDragon(InPlant, Other->Plant, bAnyEarth) == EVaelSymbiosis::None))
		{
			continue;
		}
		const float Distance = FVector::DistSquared2D(Other->GetActorLocation(), GroundLocation);
		// Two Schlotwinde span a Rankenbrücke between them from much further apart (Boris 2026-11-06: up to 10 m)
		const bool bBridge = InPlant->bLasso && Other->Plant->bLasso;
		if (Distance < (bBridge ? FMath::Square(1000.0f) : FMath::Square(Settings->SymbiosisRadius)) && Distance < Best)
		{
			Best = Distance;
			Closest = Other;
		}
	}
	// Towers close by fuse only on the Kreuzturm path (Geflecht) or as the Drachenweg's Drachenerbe (Boris 2026-12-18)
	const UVaelAdernbaumComponent* Tree = UVaelAdernbaumComponent::Of(Gardener);
	// On the Drachenweg only a pair that grows a dragon fuses: the plant of her other hand crosses its element into the tower
	const bool bCrossTower = Tree != nullptr && Tree->IsTaken(FName(TEXT("t_W2")));
	bool bEarthCross = false;
	const bool bDragonCross = Tree != nullptr && Tree->IsTaken(FName(TEXT("t_E4b"))) && Closest != nullptr && VaelSymbiosis::FindDragon(InPlant, Closest->Plant, bEarthCross) != EVaelSymbiosis::None;
	if (Closest != nullptr && (bCrossTower || bDragonCross))
	{
		Tower->FuseWith(Closest);
	}
	return Tower;
}

AVaelCharacter* AVaelPlantTower::GetGardener() const
{
	return Cast<AVaelCharacter>(GetInstigator());
}

USplineMeshComponent* AVaelPlantTower::MakeStalk(UStaticMesh* Mesh)
{
	USplineMeshComponent* Stalk = NewObject<USplineMeshComponent>(this);
	Stalk->SetMobility(EComponentMobility::Movable);
	Stalk->SetForwardAxis(ESplineMeshAxis::Z, false);
	Stalk->SetStaticMesh(Mesh);
	Stalk->SetMaterial(0, Material);
	Stalk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Stalk->SetCanEverAffectNavigation(false);
	Stalk->SetupAttachment(RootComponent);
	Stalk->RegisterComponent();
	return Stalk;
}

void AVaelPlantTower::MakeWoodBody(const UVaelPlantArmData* PartnerPlant)
{
	const UVaelFloromantSettings* WoodSettings = UVaelFloromantSettings::Get();
	UMaterialInterface* Wood = VaelAssets::LoadOptional(WoodSettings->DragonWoodMaterial);
	if (Wood == nullptr || WoodSettings->DragonStrandMeshes.IsEmpty())
	{
		return;
	}
	if (WoodMaterial == nullptr)
	{
		WoodMaterial = UMaterialInstanceDynamic::Create(Wood, this);
	}
	WoodMaterial->SetScalarParameterValue(TEXT("Schatten"), bShadow ? 1.0f : 0.0f);
	WoodMaterial->SetVectorParameterValue(TEXT("Leuchtfarbe"), VaelSymbiosis::GetPlantColor(Plant, bShadow));
	if (PartnerPlant != nullptr)
	{
		WoodMaterial->SetVectorParameterValue(TEXT("Akzentfarbe"), VaelSymbiosis::GetPlantColor(PartnerPlant, bShadow));
		WoodMaterial->SetScalarParameterValue(TEXT("Akzentanteil"), 0.6f);
	}
	WoodMaterial->SetScalarParameterValue(TEXT("Leuchten"), 0.4f);
	WoodMaterial->SetScalarParameterValue(TEXT("Wuchs"), FMath::Clamp(Grow, 0.0f, 1.0f));
	int32 Pick = 0;
	for (TArray<TObjectPtr<USplineMeshComponent>>* Pieces : { &Column, &HookNeck })
	{
		for (USplineMeshComponent* Piece : *Pieces)
		{
			if (UStaticMesh* Strand = VaelAssets::LoadOptional(WoodSettings->DragonStrandMeshes[Pick++ % WoodSettings->DragonStrandMeshes.Num()]))
			{
				Piece->SetStaticMesh(Strand);
			}
			Piece->SetMaterial(0, WoodMaterial);
		}
	}
}

void AVaelPlantTower::Build()
{
	Material = UMaterialInstanceDynamic::Create(VaelAssets::LoadOptional(Plant->GetLook(bShadow)->Material), this);
	if (Material != nullptr)
	{
		Material->SetScalarParameterValue(TEXT("Schatten"), Plant->GetShadowTint(bShadow));
		Material->SetScalarParameterValue(TEXT("Wind"), Plant->GetLook(bShadow)->RestWind);
	}

	// A Dornenfaust tower stands on a few strands of root wood (Turm-Baukasten, Boris 2026-12-18)
	{
		FString FistId = Plant->GetName();
		FistId.RemoveFromStart(TEXT("DA_Pflanzenarm_"));
		bFist = !bShadow && UVaelFloromantSettings::Get()->FistTowerPlants.Contains(FName(*FistId));
		const UVaelFloromantSettings* FistSettings = UVaelFloromantSettings::Get();
		const UVaelAdernbaumComponent* FistTree = UVaelAdernbaumComponent::Of(GetGardener());
		// Any tower path grows the fist (stage 1 of all three); the ring reaches some knots from both ends, so any knot of a path counts
		bFistGrown = bFist && FistSettings->bFistAlwaysGrown;
		FistNeckCapacity = 1;
		for (const FName& Node : FistSettings->FistGrownNodes)
		{
			bFistGrown = bFistGrown || (bFist && FistTree != nullptr && FistTree->IsTaken(Node));
		}
		for (int32 Step = 0; Step < FistSettings->FistNeckNodes.Num(); ++Step)
		{
			if (bFist && FistTree != nullptr && FistTree->IsTaken(FistSettings->FistNeckNodes[Step]))
			{
				bFistGrown = true;
				FistNeckCapacity = FMath::Max(FistNeckCapacity, FistSettings->FistNeckCaps.IsValidIndex(Step) ? FistSettings->FistNeckCaps[Step] : Step + 2);
			}
		}
		bDragonScales = bFist && FistTree != nullptr && !FistSettings->FistDragonNode.IsNone() && FistTree->IsTaken(FistSettings->FistDragonNode);
		bDragonSkull = bDragonScales && !FistSettings->FistSkullNode.IsNone() && FistTree->IsTaken(FistSettings->FistSkullNode);
		if (bFistGrown && FistSettings->bFistAlwaysGrown)
		{
			FistNeckCapacity = FMath::Max(FistNeckCapacity, FistSettings->FistTestNecks);
		}
		FistNecks = 1;
		// Vielköpfig from the second neck on: one tower that holds both, and stands that much longer
		if (FistNeckCapacity > 1)
		{
			LifeLeft *= FistSettings->FistOneTowerLifeScale;
		}
	}

	// The column: the plant's thick vines twisted round each other
	for (int32 Index = 0; Index < (bFist ? (bFistGrown ? UVaelFloromantSettings::Get()->FistStrands : UVaelFloromantSettings::Get()->FistYoungStrands) : TowerColumnVines); ++Index)
	{
		Column.Add(MakeStalk(TowerFirstMesh({ &Plant->GetLook(bShadow)->VineMeshes, &Plant->GetLook(bShadow)->ArmMeshes, &Plant->GetLook(bShadow)->FingerMeshes }, Index)));
	}

	// A question-mark tower: each vine goes on over the top of the curl as its hanging neck down into the crown
	bHook = IsHookTower();
	if (bHook)
	{
		// Two pieces per vine: the neck hanging down from the curl, and the head lifting out of the dip to look straight ahead
		for (const USplineMeshComponent* Vine : Column)
		{
			HookNeck.Add(MakeStalk(Vine->GetStaticMesh()));
			HookNeck.Add(MakeStalk(Vine->GetStaticMesh()));
		}
	}

	if (bFist)
	{
		MakeWoodBody(nullptr);
	}

	// A Schlotwinde: its own vines that lash and catch, instead of a crown while it stands alone
	if (Plant->bLasso)
	{
		BuildBindweedTower();
	}

	// The crown: the big rose of the Rußrose with its heart, the open rose of the Taublatt, or the finger stalks with their heads
	if (UStaticMesh* RoseMesh = Plant->bVineArm ? VaelAssets::LoadOptional(Plant->GetLook(bShadow)->ShoulderMesh) : nullptr)
	{
		UStaticMeshComponent* Rose = NewObject<UStaticMeshComponent>(this);
		Rose->SetMobility(EComponentMobility::Movable);
		Rose->SetStaticMesh(RoseMesh);
		Rose->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Rose->SetupAttachment(RootComponent);
		Rose->RegisterComponent();
		CrownPieces.Add(Rose);
		return;
	}
	if (UStaticMesh* PetalMesh = VaelAssets::LoadOptional(Plant->GetLook(bShadow)->PetalMesh))
	{
		for (int32 Index = 0; Index < Plant->GetLook(bShadow)->InnerPetals + Plant->GetLook(bShadow)->OuterPetals; ++Index)
		{
			UStaticMeshComponent* Petal = NewObject<UStaticMeshComponent>(this);
			Petal->SetMobility(EComponentMobility::Movable);
			Petal->SetStaticMesh(PetalMesh);
			UMaterialInterface* PartMaterial = VaelAssets::LoadOptional(Plant->GetLook(bShadow)->PartMaterial);
			Petal->SetMaterial(0, PartMaterial != nullptr ? PartMaterial : Material.Get());
			Petal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Petal->SetupAttachment(RootComponent);
			Petal->RegisterComponent();
			CrownPieces.Add(Petal);
		}
		if (UStaticMesh* CoreMesh = VaelAssets::LoadOptional(Plant->GetLook(bShadow)->CoreMesh))
		{
			CrownCore = NewObject<UStaticMeshComponent>(this);
			CrownCore->SetMobility(EComponentMobility::Movable);
			CrownCore->SetStaticMesh(CoreMesh);
			UMaterialInterface* PartMaterial = VaelAssets::LoadOptional(Plant->GetLook(bShadow)->PartMaterial);
			CrownCore->SetMaterial(0, PartMaterial != nullptr ? PartMaterial : Material.Get());
			CrownCore->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			CrownCore->SetupAttachment(RootComponent);
			CrownCore->RegisterComponent();
		}
		if (Plant->bFairies)
		{
			Escort = GetWorld()->SpawnActor<AVaelFairyEscort>();
			if (Escort != nullptr)
			{
				Escort->Setup(GetGardener(), Plant, 0.0f, this, 170.0f);
			}
		}
		return;
	}

	UStaticMesh* TipMesh = VaelAssets::LoadOptional(Plant->GetLook(bShadow)->TipMesh);
	const int32 CrownCount = bFist ? (bFistGrown ? UVaelFloromantSettings::Get()->FistHeads : UVaelFloromantSettings::Get()->FistYoungHeads) : TowerCrownStalks;
	StalkCharges.Init(0.0f, CrownCount);
	StalkRegrow.Init(1.0f, CrownCount);
	StalkKicks.Init(0.0f, CrownCount);
	StalkTips.Init(GetActorLocation(), CrownCount);
	StalkDirections.Init(FVector::UpVector, CrownCount);
	UMaterialInterface* GlowMaterial = nullptr;
	if (!Plant->bShield)
	{
		UMaterialInterface* Core = nullptr;
		VaelEffects::LoadLookMaterials(Core, GlowMaterial);
	}
	for (int32 Index = 0; Index < CrownCount; ++Index)
	{
		// The glow ball the head charges in before it fires (a Glimmklee tower doesn't fire)
		if (GlowMaterial != nullptr)
		{
			UStaticMeshComponent* Orb = VaelEffects::AddLookShape(this, GlowMaterial, VaelSymbiosis::GetPlantColor(Plant, bShadow), 0.0f);
			Orb->SetUsingAbsoluteLocation(true);
			Orb->SetUsingAbsoluteRotation(true);
			Orb->SetUsingAbsoluteScale(true);
			Orb->SetVisibility(false);
			ChargeOrbs.Add(Orb);
		}
		CrownStalks.Add(MakeStalk(TowerFirstMesh({ &Plant->GetLook(bShadow)->FingerMeshes, &Plant->GetLook(bShadow)->ArmMeshes }, Index)));
		if (TipMesh != nullptr)
		{
			UStaticMeshComponent* Tip = NewObject<UStaticMeshComponent>(this);
			Tip->SetMobility(EComponentMobility::Movable);
			Tip->SetStaticMesh(TipMesh);
			Tip->SetMaterial(0, Material);
			Tip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Tip->SetupAttachment(RootComponent);
			Tip->RegisterComponent();
			CrownPieces.Add(Tip);
		}
	}

	// The Dornenfaust: wooden claws round the heads and the glowing core between them
	if (bFistGrown)
	{
		const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
		const int32 ClawCount = Settings->FistClaws;
		for (int32 Index = 0; Index < ClawCount && !Settings->DragonStrandMeshes.IsEmpty(); ++Index)
		{
			if (UStaticMesh* Strand = VaelAssets::LoadOptional(Settings->DragonStrandMeshes[(Index + 1) % Settings->DragonStrandMeshes.Num()]))
			{
				USplineMeshComponent* Claw = MakeStalk(Strand);
				Claw->SetMaterial(0, WoodMaterial != nullptr ? static_cast<UMaterialInterface*>(WoodMaterial.Get()) : static_cast<UMaterialInterface*>(Material.Get()));
				FistClawPieces.Add(Claw);
			}
		}
		UMaterialInterface* Core = nullptr;
		UMaterialInterface* Glow = nullptr;
		VaelEffects::LoadLookMaterials(Core, Glow);
		if (Glow != nullptr)
		{
			UStaticMeshComponent* FistCore = VaelEffects::AddLookShape(this, Glow, VaelSymbiosis::GetPlantColor(Plant, bShadow), 0.0f);
			FistCore->SetUsingAbsoluteLocation(true);
			FistCore->SetUsingAbsoluteRotation(true);
			FistCore->SetUsingAbsoluteScale(true);
			FistCores.Add(FistCore);
		}
	}
	// Drachenweg: the Kieferkopf, a wooden jaw under the fist (and the skull over it once she has the Holzschädel); it opens to fire
	if (bFistGrown && bDragonScales && WoodMaterial != nullptr)
	{
		const UVaelFloromantSettings* JawSettings = UVaelFloromantSettings::Get();
		KieferFrame = NewObject<USceneComponent>(this);
		KieferFrame->SetupAttachment(RootComponent);
		KieferFrame->SetUsingAbsoluteLocation(true);
		KieferFrame->SetUsingAbsoluteRotation(true);
		KieferFrame->SetUsingAbsoluteScale(true);
		KieferFrame->RegisterComponent();
		KieferJawFrame = NewObject<USceneComponent>(this);
		KieferJawFrame->SetupAttachment(KieferFrame);
		KieferJawFrame->RegisterComponent();
		KieferJawFrame->SetRelativeLocation(FVector(-6.0f, 0.0f, -6.0f));
		// Kiefer-Knospe: a second jaw, upside down, closes over the fist from above like a bud
		KieferUpperFrame = NewObject<USceneComponent>(this);
		KieferUpperFrame->SetupAttachment(KieferFrame);
		KieferUpperFrame->RegisterComponent();
		KieferUpperFrame->SetRelativeLocation(FVector(-6.0f, 0.0f, 6.0f));
		auto MakeWoodPart = [this](UStaticMesh* Mesh, USceneComponent* Parent) -> UStaticMeshComponent*
		{
			UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
			Part->SetMobility(EComponentMobility::Movable);
			Part->SetStaticMesh(Mesh);
			Part->SetMaterial(0, WoodMaterial);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetCanEverAffectNavigation(false);
			Part->SetupAttachment(Parent);
			Part->RegisterComponent();
			return Part;
		};
		if (UStaticMesh* JawMesh = VaelAssets::LoadOptional(JawSettings->DragonJawMesh))
		{
			MakeWoodPart(JawMesh, KieferJawFrame);
			MakeWoodPart(JawMesh, KieferUpperFrame);
		}
		// Holzschädel: only a flat, empty mask of skull wood over the bud, no eyes, no snout; the dragon is coming, not here yet
		if (bDragonSkull)
		{
			if (UStaticMesh* SkullMesh = VaelAssets::LoadOptional(JawSettings->DragonSkullMesh))
			{
				UStaticMeshComponent* Mask = MakeWoodPart(SkullMesh, KieferFrame);
				Mask->SetRelativeLocation(FVector(-10.0f, 0.0f, 16.0f));
				Mask->SetRelativeScale3D(FVector(0.7f, 1.15f, 0.4f));
			}
		}
	}

	// The first neck is the tower's own
	NeckPlants = { Plant };
	NeckShadows = { bShadow };
	NeckFirstHead = { 0 };
	NeckFirstClaw = { 0 };

	// Test switch: grow all the necks it may carry at once, of its own plant
	if (bFistGrown && UVaelFloromantSettings::Get()->bFistAlwaysGrown)
	{
		while (FistNecks < FistNeckCapacity)
		{
			AddNeck(Plant, bShadow);
		}
	}
}

bool AVaelPlantTower::CanGraftNeck(const UVaelPlantArmData* NeckPlant) const
{
	// Only shooters grow as a neck: their heads fire in the drumfire of the tower
	return NeckPlant != nullptr && bFistGrown && !bWithering && !bDragon && Symbiosis == EVaelSymbiosis::None && FistNecks < FistNeckCapacity
		&& !NeckPlant->bShield && !NeckPlant->bVineArm && !NeckPlant->bMortar && !NeckPlant->bLasso && !NeckPlant->bFairies && !NeckPlant->bVeil
		&& !NeckPlant->bEyeBerry && !NeckPlant->bJaw;
}

void AVaelPlantTower::GraftNeck(UVaelPlantArmData* NeckPlant, bool bNeckShadow)
{
	if (!CanGraftNeck(NeckPlant))
	{
		return;
	}
	AddNeck(NeckPlant, bNeckShadow);
	// The tower stands a while longer with the new neck, and the earth breaks where it roots
	LifeLeft = FMath::Max(LifeLeft, UVaelFloromantSettings::Get()->TowerLifetime * UVaelFloromantSettings::Get()->FistOneTowerLifeScale * 0.6f);
	FVaelDebris Earth;
	Earth.Count = 12;
	Earth.Spread = 40.0f;
	Earth.Speed = 200.0f;
	Earth.Lift = 220.0f;
	Earth.Lifetime = 0.8f;
	Earth.MinSize = 3.0f;
	Earth.MaxSize = 7.0f;
	Earth.Color = VaelSymbiosis::GetPlantColor(NeckPlant, bNeckShadow);
	AVaelDebrisBurst::Spawn(GetGardener(), GetActorLocation() + NeckFootOffset(FistNecks - 1), Earth);
	UE_LOG(LogVael, Log, TEXT("Tower %s grows neck %d of %s"), *GetName(), FistNecks, *GetNameSafe(NeckPlant));
}

void AVaelPlantTower::AddNeck(UVaelPlantArmData* NeckPlant, bool bNeckShadow)
{
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const UVaelPlantArmData* Look = NeckPlant->GetLook(bNeckShadow);
	NeckPlants.Add(NeckPlant);
	NeckShadows.Add(bNeckShadow);
	NeckFirstHead.Add(CrownStalks.Num());
	NeckFirstClaw.Add(FistClawPieces.Num());
	++FistNecks;

	// Its wood: as many strands as the first neck, each with its two hanging pieces
	UMaterialInterface* Wood = WoodMaterial != nullptr ? static_cast<UMaterialInterface*>(WoodMaterial.Get()) : static_cast<UMaterialInterface*>(Material.Get());
	for (int32 Index = 0; Index < Settings->FistStrands && !Settings->DragonStrandMeshes.IsEmpty(); ++Index)
	{
		UStaticMesh* Strand = VaelAssets::LoadOptional(Settings->DragonStrandMeshes[(Column.Num() + Index) % Settings->DragonStrandMeshes.Num()]);
		for (int32 Piece = 0; Piece < 3; ++Piece)
		{
			USplineMeshComponent* Vine = MakeStalk(Strand);
			Vine->SetMaterial(0, Wood);
			(Piece == 0 ? Column : HookNeck).Add(Vine);
		}
	}

	// Its heads, of its own plant
	UMaterialInstanceDynamic* HeadMaterial = UMaterialInstanceDynamic::Create(VaelAssets::LoadOptional(Look->Material), this);
	if (HeadMaterial != nullptr)
	{
		HeadMaterial->SetScalarParameterValue(TEXT("Schatten"), NeckPlant->GetShadowTint(bNeckShadow));
	}
	UStaticMesh* TipMesh = VaelAssets::LoadOptional(Look->TipMesh);
	UMaterialInterface* Core = nullptr;
	UMaterialInterface* Glow = nullptr;
	VaelEffects::LoadLookMaterials(Core, Glow);
	for (int32 Index = 0; Index < Settings->FistHeadsPerNeck; ++Index)
	{
		StalkCharges.Add(0.0f);
		StalkRegrow.Add(1.0f);
		StalkKicks.Add(0.0f);
		StalkTips.Add(GetActorLocation());
		StalkDirections.Add(FVector::UpVector);
		if (Glow != nullptr)
		{
			UStaticMeshComponent* Orb = VaelEffects::AddLookShape(this, Glow, VaelSymbiosis::GetPlantColor(NeckPlant, bNeckShadow), 0.0f);
			Orb->SetUsingAbsoluteLocation(true);
			Orb->SetUsingAbsoluteRotation(true);
			Orb->SetUsingAbsoluteScale(true);
			Orb->SetVisibility(false);
			ChargeOrbs.Add(Orb);
		}
		USplineMeshComponent* Stalk = MakeStalk(TowerFirstMesh({ &Look->FingerMeshes, &Look->ArmMeshes }, Index));
		if (HeadMaterial != nullptr)
		{
			Stalk->SetMaterial(0, HeadMaterial);
		}
		CrownStalks.Add(Stalk);
		UStaticMeshComponent* Tip = NewObject<UStaticMeshComponent>(this);
		Tip->SetMobility(EComponentMobility::Movable);
		Tip->SetStaticMesh(TipMesh);
		Tip->SetMaterial(0, HeadMaterial);
		Tip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Tip->SetupAttachment(RootComponent);
		Tip->RegisterComponent();
		CrownPieces.Add(Tip);
	}

	// Its claws and its glowing core
	for (int32 Index = 0; Index < Settings->FistClawsPerNeck && !Settings->DragonStrandMeshes.IsEmpty(); ++Index)
	{
		USplineMeshComponent* Claw = MakeStalk(VaelAssets::LoadOptional(Settings->DragonStrandMeshes[(Index + 1) % Settings->DragonStrandMeshes.Num()]));
		Claw->SetMaterial(0, Wood);
		FistClawPieces.Add(Claw);
	}
	if (Glow != nullptr)
	{
		UStaticMeshComponent* FistCore = VaelEffects::AddLookShape(this, Glow, VaelSymbiosis::GetPlantColor(NeckPlant, bNeckShadow), 0.0f);
		FistCore->SetUsingAbsoluteLocation(true);
		FistCore->SetUsingAbsoluteRotation(true);
		FistCore->SetUsingAbsoluteScale(true);
		FistCores.Add(FistCore);
	}
}

const UVaelPlantArmData* AVaelPlantTower::PlantOfHead(int32 Head, bool& bOutShadow) const
{
	for (int32 Neck = NeckFirstHead.Num() - 1; Neck >= 0; --Neck)
	{
		if (Head >= NeckFirstHead[Neck] && NeckPlants.IsValidIndex(Neck) && NeckPlants[Neck] != nullptr)
		{
			bOutShadow = NeckShadows.IsValidIndex(Neck) ? NeckShadows[Neck] : bShadow;
			return NeckPlants[Neck];
		}
	}
	bOutShadow = bShadow;
	return Plant;
}

float AVaelPlantTower::FistIntervalScale() const
{
	return IsMultiNeck() ? 1.0f / FistNecks : 1.0f;
}

bool AVaelPlantTower::GetTrunk(FVector& OutCenter, FVector& OutBend, float& OutLength, float& OutFuse) const
{
	const AVaelPlantTower* Other = Partner.Get();
	if (Symbiosis == EVaelSymbiosis::None || Other == nullptr)
	{
		return false;
	}
	const AVaelPlantTower* Leader = bLeads ? this : Other;
	OutFuse = Leader->FuseGrow;
	OutCenter = (GetActorLocation() + Other->GetActorLocation()) * 0.5f;
	OutBend = Leader->Bend;
	const float Shown = FMath::Clamp(FMath::Min(Grow, Other->Grow), 0.0f, 1.0f);
	const float Grown = 1.0f + (UVaelFloromantSettings::Get()->TowerCallSizeScale - 1.0f) * FMath::Max(Giant, Other->Giant);
	OutLength = UVaelFloromantSettings::Get()->TowerHeight * TrunkHeightScale * FMath::Sin(Shown * UE_HALF_PI) * Grown;
	return OutFuse > 0.0f;
}

FVector AVaelPlantTower::GetCrown() const
{
	// Fused, the crown rides the top of the shared trunk as part of the mixed blossom
	FVector Center, TrunkBend;
	float Length = 0.0f;
	float Fuse = 0.0f;
	if (GetTrunk(Center, TrunkBend, Length, Fuse))
	{
		return FMath::Lerp(GetOwnCrown(), TrunkPoint(Center, TrunkBend, Length, TrunkTop(Fuse)), TrunkGatherAlpha(Fuse));
	}
	return GetOwnCrown();
}

FVector AVaelPlantTower::GetCrownAxis() const
{
	FVector Center, TrunkBend;
	float Length = 0.0f;
	float Fuse = 0.0f;
	if (GetTrunk(Center, TrunkBend, Length, Fuse))
	{
		return FMath::Lerp(GetOwnCrownAxis(), TrunkTangent(TrunkBend, TrunkTop(Fuse)), TrunkGatherAlpha(Fuse)).GetSafeNormal();
	}
	return GetOwnCrownAxis();
}

bool AVaelPlantTower::IsHookTower() const
{
	if (Plant == nullptr)
	{
		return false;
	}
	FString Id = Plant->GetName();
	Id.RemoveFromStart(TEXT("DA_Pflanzenarm_"));
	// On the Drachenweg every tower is a snake that can grow into a dragon, whatever its plant (Boris 2026-12-18)
	const UVaelAdernbaumComponent* Tree = UVaelAdernbaumComponent::Of(GetGardener());
	if (Tree != nullptr && Tree->IsTaken(FName(TEXT("t_E4b"))))
	{
		return true;
	}
	return UVaelFloromantSettings::Get()->HookTowerPlants.Contains(FName(*Id));
}

namespace
{
	/** Flat direction a question-mark tower hangs its crown to */
	FVector HookForward(const FVector& LookDirection)
	{
		const FVector Flat = LookDirection.GetSafeNormal2D();
		return Flat.IsNearlyZero() ? FVector::ForwardVector : Flat;
	}
}

FVector AVaelPlantTower::GetHookApex() const
{
	// The dragon's neck is a chain of springy joints of its own (UpdateDragonNeck)
	if (bDragon && bNeckPlaced)
	{
		return NeckApex;
	}
	const float Length = UVaelFloromantSettings::Get()->TowerHeight * SizeScale() * FMath::Sin(FMath::Clamp(Grow, 0.0f, 1.0f) * UE_HALF_PI)
		* (1.0f + (UVaelFloromantSettings::Get()->TowerCallSizeScale - 1.0f) * Giant);
	// The bend of the spring only sways the curl a little; the neck below swings further
	return GetActorLocation() + HookForward(LookDirection) * Length * 0.05f + FVector::UpVector * Length + Bend * Length * 0.25f;
}

FVector AVaelPlantTower::GetOwnCrown() const
{
	if (bHook && bDragon && bNeckPlaced)
	{
		return NeckHead;
	}
	if (HasFistBody())
	{
		FVector Points[4];
		FVector Axis;
		GetFistNeckPose(0, Points, Axis);
		return Points[3];
	}
	if (bHook)
	{
		// The crown hangs down in front of the curl at about half the height
		const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
		const float Length = Settings->TowerHeight * SizeScale() * FMath::Sin(FMath::Clamp(Grow, 0.0f, 1.0f) * UE_HALF_PI) * (1.0f + (Settings->TowerCallSizeScale - 1.0f) * Giant);
		return GetActorLocation() + HookForward(LookDirection) * Length * Settings->HookHeadReach + FVector::UpVector * Length * Settings->HookHeadHeight + Bend * Length * 0.4f;
	}

	// The column bends as a bow of constant curve: its length stays, the crown sinks and moves out the more it bends
	const float Length = UVaelFloromantSettings::Get()->TowerHeight * SizeScale() * FMath::Sin(FMath::Clamp(Grow, 0.0f, 1.0f) * UE_HALF_PI)
		* (1.0f + (UVaelFloromantSettings::Get()->TowerCallSizeScale - 1.0f) * Giant);
	const float Angle = Bend.Size();
	if (Angle < KINDA_SMALL_NUMBER)
	{
		return GetActorLocation() + FVector(0.0f, 0.0f, Length);
	}
	const FVector Out = Bend / Angle;
	return GetActorLocation() + Out * Length * (1.0f - FMath::Cos(Angle)) / Angle + FVector::UpVector * Length * FMath::Sin(Angle) / Angle;
}

FVector AVaelPlantTower::GetOwnCrownAxis() const
{
	if (bHook && bDragon && bNeckPlaced)
	{
		return HeadFacing;
	}
	if (HasFistBody())
	{
		FVector Points[4];
		FVector Axis;
		GetFistNeckPose(0, Points, Axis);
		return Axis;
	}
	if (bHook)
	{
		// The lifted head looks straight ahead, where it shoots
		return (HookForward(LookDirection) + Bend * 0.5f).GetSafeNormal();
	}
	const float Angle = Bend.Size();
	return Angle < KINDA_SMALL_NUMBER ? FVector::UpVector : (FVector::UpVector * FMath::Cos(Angle) + Bend / Angle * FMath::Sin(Angle));
}

bool AVaelPlantTower::IsMultiNeck() const
{
	return bFist && FistNecks > 1 && !bDragon && Symbiosis == EVaelSymbiosis::None;
}

FVector AVaelPlantTower::NeckForward(int32 Neck) const
{
	const FVector Forward = HookForward(LookDirection);
	return IsMultiNeck() ? Forward.RotateAngleAxis((Neck - (FistNecks - 1) * 0.5f) * UVaelFloromantSettings::Get()->FistNeckSpread, FVector::UpVector) : Forward;
}

FVector AVaelPlantTower::NeckFootOffset(int32 Neck) const
{
	// The necks stand side by side on the foot, the middle one in front
	const FVector Forward = HookForward(LookDirection);
	const float Off = Neck - (FistNecks - 1) * 0.5f;
	return IsMultiNeck() ? FVector(-Forward.Y, Forward.X, 0.0f) * Off * 20.0f - Forward * FMath::Abs(Off) * 10.0f : FVector::ZeroVector;
}

float AVaelPlantTower::NeckScale(int32 Neck) const
{
	// The outer necks stand a little lower, so the fists don't hide each other
	return IsMultiNeck() ? 1.0f - 0.12f * FMath::Abs(Neck - (FistNecks - 1) * 0.5f) : 1.0f;
}

FVector AVaelPlantTower::GetNeckApex(int32 Neck) const
{
	if (!IsMultiNeck())
	{
		return GetHookApex();
	}
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const float Length = Settings->TowerHeight * SizeScale() * NeckScale(Neck) * FMath::Sin(FMath::Clamp(Grow, 0.0f, 1.0f) * UE_HALF_PI) * (1.0f + (Settings->TowerCallSizeScale - 1.0f) * Giant);
	return GetActorLocation() + NeckFootOffset(Neck) + NeckForward(Neck) * Length * 0.05f + FVector::UpVector * Length + Bend * Length * 0.25f;
}

FVector AVaelPlantTower::GetNeckCrown(int32 Neck) const
{
	if (HasFistBody())
	{
		FVector Points[4];
		FVector Axis;
		GetFistNeckPose(Neck, Points, Axis);
		return Points[3];
	}
	if (!IsMultiNeck())
	{
		return GetCrown();
	}
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const float Length = Settings->TowerHeight * SizeScale() * NeckScale(Neck) * FMath::Sin(FMath::Clamp(Grow, 0.0f, 1.0f) * UE_HALF_PI) * (1.0f + (Settings->TowerCallSizeScale - 1.0f) * Giant);
	return GetActorLocation() + NeckFootOffset(Neck) + NeckForward(Neck) * Length * Settings->HookHeadReach + FVector::UpVector * Length * Settings->HookHeadHeight + Bend * Length * 0.4f;
}

FVector AVaelPlantTower::GetNeckAxis(int32 Neck) const
{
	if (HasFistBody())
	{
		FVector Points[4];
		FVector Axis;
		GetFistNeckPose(Neck, Points, Axis);
		return Axis;
	}
	return IsMultiNeck() ? (NeckForward(Neck) + Bend * 0.5f).GetSafeNormal() : GetCrownAxis();
}

bool AVaelPlantTower::HasFistBody() const
{
	return bFist && bHook && !bDragon && Symbiosis == EVaelSymbiosis::None;
}

void AVaelPlantTower::GetFistNeckPose(int32 Neck, FVector OutPoints[4], FVector& OutAxis) const
{
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const float L = Settings->TowerHeight * SizeScale() * FMath::Sin(FMath::Clamp(Grow, 0.0f, 1.0f) * UE_HALF_PI) * (1.0f + (Settings->TowerCallSizeScale - 1.0f) * Giant);
	const FVector Base = GetActorLocation();
	const FVector Forward = HookForward(LookDirection);
	const FVector Side(-Forward.Y, Forward.X, 0.0f);
	const FVector Up = FVector::UpVector;
	const float Sway = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() * 0.9f + GetUniqueID() * 0.37f : 0.0f;

	// The trunk: out of the ground forward, bulging back, over the top and the head forward on top, looking where it fires
	const FVector Back = Base - Forward * L * 0.2f + Up * L * 0.45f + Bend * L * 0.15f + Side * FMath::Sin(Sway) * L * 0.03f;
	const FVector Apex = Base + Forward * L * 0.02f + Up * L * 0.95f + Bend * L * 0.3f + Side * FMath::Sin(Sway - 1.2f) * L * 0.04f;
	const FVector Head = Base + Forward * L * 0.32f + Up * L * 0.84f + Bend * L * 0.4f;
	if (Neck <= 0)
	{
		OutPoints[0] = Base;
		OutPoints[1] = Back;
		OutPoints[2] = Apex;
		OutPoints[3] = Head;
		OutAxis = (Forward + Bend * 0.5f - Up * 0.1f).GetSafeNormal();
		return;
	}

	// A forked neck branches off the trunk below the curl, out to its side (right, left, further right, further left), a little lower
	const float Way = (Neck % 2 == 1 ? 1.0f : -1.0f) * ((Neck + 1) / 2);
	const float Lower = 1.0f - 0.08f * FMath::Abs(Way);
	const FVector Fork = FMath::Lerp(Back, Apex, 0.25f);
	const FVector BranchApex = Base + Side * Way * L * 0.5f - Forward * L * 0.05f + Up * L * 0.85f * Lower + Bend * L * 0.3f + Up * FMath::Sin(Sway + Neck) * L * 0.02f;
	OutPoints[0] = Fork;
	OutPoints[1] = FMath::Lerp(Fork, BranchApex, 0.5f) + Side * Way * L * 0.12f - Forward * L * 0.08f - Up * L * 0.05f;
	OutPoints[2] = BranchApex;
	OutPoints[3] = BranchApex + Forward * L * 0.28f - Up * L * 0.1f + Side * Way * L * 0.04f;
	OutAxis = (Forward + Side * Way * 0.2f + Bend * 0.5f - Up * 0.1f).GetSafeNormal();
}

bool AVaelPlantTower::AimsLikeHydra() const
{
	return Symbiosis == EVaelSymbiosis::None && !Plant->bShield && !Plant->bVineArm && !Plant->bMortar && !Plant->bLasso && !Plant->bFairies;
}

void AVaelPlantTower::UpdateBend(float DeltaSeconds)
{
	// A long frame must not blow the spring up
	const float Step = FMath::Min(DeltaSeconds, 0.04f);
	const float Time = GetWorld()->GetTimeSeconds();
	const float Seed = GetUniqueID() * 0.37f;

	// The crown turns towards what it fires at
	const AActor* Goal = Target.Get();
	if (Goal != nullptr)
	{
		const FVector Way = (Goal->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (!Way.IsNearlyZero())
		{
			LookDirection = FMath::VInterpNormalRotationTo(LookDirection, Way, Step, 150.0f);
		}
	}
	AimBlend = FMath::FInterpTo(AimBlend, Goal != nullptr && !bWithering ? 1.0f : 0.0f, Step, 4.0f);
	BudOpen = FMath::Max(0.0f, BudOpen - Step * 1.6f);

	// Where it wants to lean: a shooter bows its neck far towards the target, a Mohnmörser only a little, shield and rose stand
	// upright and rock gently in the air; all of them wander a little so they look alive
	float Lean = 0.0f;
	float Wander = 0.05f;
	if (bHook && (bDragon || bAbsorbed))
	{
		// The dragon snake leans like a single one, a little further while it aims
		Lean = FMath::Lerp(0.0f, 0.3f, AimBlend);
	}
	else if (Symbiosis != EVaelSymbiosis::None)
	{
		// The shared trunk (bent by the leader) bows its blossom towards the target, less than a single neck
		Lean = FMath::Lerp(0.06f, 0.45f, AimBlend);
	}
	else if (bHook)
	{
		// The hanging head only reaches out a little towards its target; the curl turns with the look
		Lean = FMath::Lerp(0.0f, 0.25f, AimBlend);
	}
	else if (AimsLikeHydra())
	{
		Lean = FMath::Lerp(0.12f, 0.95f, AimBlend);
	}
	else if (Plant->bMortar)
	{
		Lean = FMath::Lerp(0.05f, 0.25f, AimBlend);
		Wander = 0.06f;
	}
	else if (Plant->bShield || Plant->bVineArm)
	{
		Wander = 0.11f;
	}
	const FVector Rock(FMath::Sin(Time * 0.9f + Seed) + 0.4f * FMath::Sin(Time * 2.1f + Seed * 2.3f), FMath::Cos(Time * 0.7f + Seed * 1.7f) + 0.4f * FMath::Sin(Time * 1.7f + Seed), 0.0f);
	const FVector Rest = LookDirection * Lean + Rock * Wander;

	// A damped spring: turning, the kick of a shot and the swing of a throw overshoot a little and settle
	const float Stiffness = 32.0f;
	const float Damping = 4.5f;
	BendVelocity += ((Rest - Bend) * Stiffness - BendVelocity * Damping) * Step;
	Bend += BendVelocity * Step;
	Bend.Z = 0.0f;
	if (Bend.Size() > 1.25f)
	{
		Bend = Bend.GetSafeNormal() * 1.25f;
	}
}

void AVaelPlantTower::BeginPlay()
{
	Super::BeginPlay();
	VaelWatering::Register(this);
}

void AVaelPlantTower::ReceiveWater(float Amount, AActor* Giver)
{
	// Only the gardener's own choice of the Taublatt makes water count for a tower
	if (bWithering || Amount <= 0.0f || UVaelFireLimbComponent::ChoiceOf(GetGardener(), FName(TEXT("Taublatt"))) != 2)
	{
		return;
	}
	WateredUntil = GetWorld()->GetTimeSeconds() + 5.0;
}

void AVaelPlantTower::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	VaelWatering::Unregister(this);
	if (Escort != nullptr)
	{
		Escort->Destroy();
		Escort = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AVaelPlantTower::Wither()
{
	if (bWithering)
	{
		return;
	}
	bWithering = true;
	if (AVaelVineWall* Wall = Bridge.Get())
	{
		Wall->WitherNow();
	}
	if (AVaelGlimmDome* Glass = Dome.Get())
	{
		Glass->Lower();
	}

	// Grown together they wither together
	if (AVaelPlantTower* Other = Partner.Get())
	{
		Other->Wither();
	}
}

void AVaelPlantTower::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (Plant == nullptr)
	{
		Destroy();
		return;
	}

	if (bWithering)
	{
		Grow -= DeltaSeconds / TowerWitherTime;
		if (Grow <= 0.0f)
		{
			Destroy();
			return;
		}
	}
	else
	{
		Grow = FMath::Min(1.0f, Grow + DeltaSeconds / TowerGrowTime);
		LifeLeft -= DeltaSeconds;

		// It withers when its time is over, when its Floromant is gone, or when the tower it grew together with is gone
		const bool bLostPartner = Symbiosis != EVaelSymbiosis::None && (!Partner.IsValid() || !Partner->IsStanding());
		if (LifeLeft <= 0.0f || GetGardener() == nullptr || bLostPartner)
		{
			Wither();
		}
	}

	if (Material != nullptr)
	{
		Material->SetScalarParameterValue(TEXT("Wuchs"), FMath::Clamp(Grow, 0.0f, 1.0f));
	}
	if (WoodMaterial != nullptr)
	{
		WoodMaterial->SetScalarParameterValue(TEXT("Wuchs"), FMath::Clamp(Grow, 0.0f, 1.0f));
	}

	// The tower that leads a symbiosis grows the knot between both and acts for both; the other only stands
	const bool bActs = !bWithering && Grow >= 1.0f && (Symbiosis == EVaelSymbiosis::None || bLeads);
	if (bActs && !IsBindweedTower())
	{
		// Called up by the Turmruf it fires faster
		FireCountdown -= DeltaSeconds * (1.0f + (UVaelFloromantSettings::Get()->TowerCallFireScale - 1.0f) * Giant);
		if (FireCountdown <= 0.0f)
		{
			const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
			AActor* Goal = AVaelSafeZone::IsSafe(GetWorld(), GetActorLocation()) ? nullptr : VaelSymbiosis::FindTarget(GetGardener(), GetActorLocation(), Symbiosis == EVaelSymbiosis::None && Plant->bLasso ? Plant->SnareRange : Plant->ShotRange);
			Target = Goal;
			// A shooter fires only once its crown looks at the target, like a Hydra
			const FVector GoalWay = Goal != nullptr ? (Goal->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
			// The dragon waits with its drumfire while it bites
			if (Goal != nullptr && (((AimsLikeHydra() || bDragon) && (FVector::DotProduct(LookDirection, GoalWay) < 0.95f || AimBlend < 0.7f)) || (bDragon && BiteTime >= 0.0f)))
			{
				FireCountdown = 0.05f;
			}
			else if (Goal != nullptr)
			{
				Fire(Goal, 1.0f);
				FireCountdown = Symbiosis != EVaelSymbiosis::None ? VaelSymbiosis::GetTowerInterval(Symbiosis) : (Plant->bLasso ? Plant->SnareInterval : Plant->bVeil ? Plant->VeilSeconds + 2.0f : Plant->bEyeBerry ? Plant->EyeSeconds : Plant->FireInterval * Settings->TowerFireIntervalScale * FistIntervalScale());
				// Watered by her Taublatt it fires a third faster
				if (GetWorld()->GetTimeSeconds() < WateredUntil)
				{
					FireCountdown *= 0.7f;
				}
			}
			else
			{
				FireCountdown = 0.3f;
			}
		}
	}

	// A Rußrose tower, or the leader of a rose pair, beats with care every two seconds
	const bool bBeats = !bWithering && Grow >= 1.0f && ((Symbiosis == EVaelSymbiosis::None && Plant->bVineArm) || (VaelSymbiosis::HasRose(Symbiosis) && bLeads));
	if (bBeats)
	{
		RoseBeatCountdown -= DeltaSeconds;
		if (RoseBeatCountdown <= 0.0f)
		{
			RoseBeatCountdown = 2.0f;
			VaelSymbiosis::RoseBeat(GetGardener(), Symbiosis, GetActorLocation(), 1.0f, bShadow);
		}
	}

	// The giant form of the Turmruf grows in and fades again
	CallLeft = FMath::Max(0.0f, CallLeft - DeltaSeconds);
	Giant = FMath::FInterpTo(Giant, CallLeft > 0.0f && !bWithering ? 1.0f : 0.0f, DeltaSeconds, 3.0f);

	// A tower that sank into a dragon snake is not seen any more; it only keeps the pair alive
	if (bAbsorbed)
	{
		return;
	}

	UpdatePairCharge(DeltaSeconds);
	UpdateStalkShots(DeltaSeconds);
	UpdateLook(DeltaSeconds);
	if (bDragon)
	{
		UpdateDragon(DeltaSeconds);
	}
	if (!WindTendrils.IsEmpty())
	{
		// Both Schlotwinde of a Rankenbrücke act, each with its own vines
		UpdateBindweedTower(DeltaSeconds, IsBindweedTower() ? !bWithering && Grow >= 1.0f : bActs);
	}

	if (Knot != nullptr && Partner.IsValid())
	{
		const float Before = FuseGrow;
		FuseGrow = bWithering ? FMath::Min(FuseGrow, Grow) : FMath::Min(1.0f, FuseGrow + DeltaSeconds / UVaelFloromantSettings::Get()->SymbiosisGrowTime);

		// The moment both columns meet in the middle: a flash in the colour of the pair and a puff of both plants' pieces
		if (Before < TrunkGather && FuseGrow >= TrunkGather)
		{
			Knot->Flash();
			FVaelDebris Burst;
			Burst.Count = 22;
			Burst.Spread = 30.0f;
			Burst.Speed = 260.0f;
			Burst.Lift = 180.0f;
			Burst.Lifetime = 1.1f;
			Burst.MinSize = 3.0f;
			Burst.MaxSize = 7.0f;
			Burst.Color = VaelSymbiosis::GetColor(Symbiosis);
			AVaelDebrisBurst::Spawn(GetGardener(), GetCrown(), Burst);
		}

		// The knot is the glowing heart in the middle of the mixed blossom; its own vines are not needed any more
		const FVector Heart = GetCrown() + GetCrownAxis() * 8.0f;
		Knot->Update(Heart, Heart, Heart, FuseGrow);
	}
}

void AVaelPlantTower::FuseWith(AVaelPlantTower* Other)
{
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	Symbiosis = VaelSymbiosis::Find(Plant, Other->Plant);
	// On the Drachenweg the elements choose the dragon (Boris 2026-12-18): the pair takes on the kind of its dragon
	bool bEarthPair = false;
	bool bFrostPair = false;
	bool bSwampPair = false;
	bool bPitchPair = false;
	bool bPollenPair = false;
	const EVaelSymbiosis DragonKind = VaelSymbiosis::FindDragon(Plant, Other->Plant, bEarthPair, &bFrostPair, &bSwampPair, &bPitchPair, &bPollenPair);
	{
		const UVaelAdernbaumComponent* Tree = UVaelAdernbaumComponent::Of(GetGardener());
		if (DragonKind != EVaelSymbiosis::None && Tree != nullptr && Tree->IsTaken(FName(TEXT("t_E4b"))))
		{
			Symbiosis = DragonKind;
		}
		else
		{
			bEarthPair = false;
			bFrostPair = false;
			bSwampPair = false;
			bPitchPair = false;
			bPollenPair = false;
		}
	}
	if (Symbiosis == EVaelSymbiosis::None)
	{
		return;
	}
	if (AVaelCharacter* Gardener = GetGardener(); Gardener != nullptr && Gardener->GetFloromant() != nullptr)
	{
		Gardener->GetFloromant()->LearnPair(Symbiosis);
	}

	Partner = Other;
	Other->Partner = this;
	Other->Symbiosis = Symbiosis;
	bLeads = true;
	Other->bLeads = false;

	// Together they stand longer
	LifeLeft = FMath::Max(LifeLeft, Other->LifeLeft) + Settings->SymbiosisLifetimeBonus;
	Other->LifeLeft = LifeLeft;
	FireCountdown = Settings->SymbiosisGrowTime;

	// Two Glutdistel snakes (Boris 2026-11-06): the new one sinks into the ground, its glow runs through the old snake up to the
	// head, and the head grows into a plant dragon that fires a drumfire of thistles out of its jaws
	// Only once her Drachenerbe of the pair blooms (Keimgeflecht); before that they grow into the twisted trunk. The Glutdistel is
	// always the snake that carries the head; the other plant sinks in and builds the organ in its jaws (Dampfdrache: Taublatt)
	const AVaelCharacter* Grower = GetGardener();
	const bool bHeritage = Grower != nullptr && Grower->GetFloromant() != nullptr && Grower->GetFloromant()->IsHeritageAwake(Symbiosis);
	// Which plant carries the head: the Glutdistel before the Taublatt before any other,
	// with two of a kind the older tower
	auto BodyRank = [](const AVaelPlantTower* Tower)
	{
		FString Id = Tower->Plant != nullptr ? Tower->Plant->GetName() : FString();
		Id.RemoveFromStart(TEXT("DA_Pflanzenarm_"));
		return Id == TEXT("Glutdistel") ? 2 : Id == TEXT("Taublatt") ? 1 : 0;
	};
	AVaelPlantTower* Body = Other;
	AVaelPlantTower* Sunk = this;
	if (BodyRank(this) > BodyRank(Other))
	{
		Swap(Body, Sunk);
	}
	// The body must be a snake; the plant that sinks in may be any (the Glimmklee of a Glutglasdrache stands upright)
	if (VaelSymbiosis::HasHeritage(Symbiosis) && bHeritage && Body->bHook && !Other->bDragon && !bDragon)
	{
		if (AVaelGlimmDome* SunkDome = Sunk->Dome.Get())
		{
			SunkDome->Lower();
		}
		Sunk->Dome = nullptr;
		Sunk->bLeads = false;
		Body->bLeads = true;
		Sunk->bAbsorbed = true;
		Sunk->SetActorHiddenInGame(true);
		Body->FeedFrom = Sunk->GetActorLocation();
		Body->DragonPartner = Sunk->Plant;
		Body->PartnerMaterial = Sunk->Material;
		Body->bSteamDragon = Symbiosis == EVaelSymbiosis::Dampfstoss;
		Body->bThunderDragon = Symbiosis == EVaelSymbiosis::Funkenflug;
		Body->bSunDragon = Symbiosis == EVaelSymbiosis::Glutglas;
		Body->bWingDragon = Symbiosis == EVaelSymbiosis::Sturmgras;
		Body->bFloodDragon = Symbiosis == EVaelSymbiosis::Quellrose;
		Body->bEarthDragon = bEarthPair || CVarVaelEarthDragonTest.GetValueOnGameThread() != 0;
		if (Body->bEarthDragon)
		{
			Body->bSteamDragon = Body->bThunderDragon = Body->bSunDragon = Body->bWingDragon = Body->bFloodDragon = false;
		}
		Body->bSwampDragon = Body->bEarthDragon && (bSwampPair || CVarVaelSwampDragonTest.GetValueOnGameThread() != 0);
		Body->bFrostDragon = bFrostPair && !Body->bEarthDragon;
		Body->bPitchDragon = Symbiosis == EVaelSymbiosis::Glutbusch && !Body->bEarthDragon && (bPitchPair || CVarVaelPitchDragonTest.GetValueOnGameThread() != 0);
		Body->bPollenDragon = Body->bWingDragon && (bPollenPair || CVarVaelPollenDragonTest.GetValueOnGameThread() != 0);
		if (Body->bFrostDragon)
		{
			// Its breath is a cloud of frost like the steam dragon's steam (Boris 2026-12-18), not the flood dragon's jet
			Body->bSteamDragon = Body->bThunderDragon = Body->bSunDragon = Body->bWingDragon = Body->bFloodDragon = false;
		}
		Body->BuildDragon();
		Body->FireCountdown = 1.8f;
		// The tower bursts open and the dragon breaks out in a blast of its element
		{
			FVaelDebris Blast;
			Blast.Count = 48;
			Blast.Spread = 140.0f;
			Blast.Speed = 520.0f;
			Blast.Lift = 640.0f;
			Blast.Lifetime = 1.5f;
			Blast.MinSize = 4.0f;
			Blast.MaxSize = 13.0f;
			Blast.Color = VaelSymbiosis::GetColor(Symbiosis);
			AVaelDebrisBurst::Spawn(GetGardener(), Body->GetActorLocation() + FVector(0.0f, 0.0f, 120.0f), Blast);
			FVaelDebris Bark = Blast;
			Bark.Count = 24;
			Bark.Color = FLinearColor(0.2f, 0.13f, 0.08f);
			AVaelDebrisBurst::Spawn(GetGardener(), Body->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f), Bark);
		}
		if (AVaelCharacter* Gardener = GetGardener())
		{
			UVaelCombatTextSubsystem::PostPickup(Gardener, FText::Format(NSLOCTEXT("VaelSymbiosis", "TowersFuse", "Symbiose: {0}"), VaelSymbiosis::GetHeritageName(Symbiosis)), VaelSymbiosis::GetColor(Symbiosis));
		}
		return;
	}

	// Two Schlotwinde (Boris 2026-11-06): no shared crown; both stay as they are and span a living fence between them, the
	// Rankenbrücke: it holds enemies back and entangles them, the vines of both pull enemies against it and lash those caught
	if (Symbiosis == EVaelSymbiosis::Windenzaun)
	{
		const FVector A = GetActorLocation();
		const FVector B = Other->GetActorLocation();
		// Always to be seen: at least 2.6 m long, also when the towers stand right beside each other (then across her view)
		const float Span = FVector::Dist2D(A, B);
		FVector Way = (B - A).GetSafeNormal2D();
		if (Span < 40.0f)
		{
			const AVaelCharacter* Gardener = GetGardener();
			Way = Gardener != nullptr ? Gardener->GetActorRightVector().GetSafeNormal2D() : FVector::RightVector;
		}
		const float LengthScale = FMath::Max(Span + 60.0f, 260.0f) / FMath::Max(Settings->WallLength, 1.0f);
		AVaelVineWall* Wall = AVaelVineWall::Raise(GetWorld(), (A + B) * 0.5f, Way.Rotation().Yaw - 90.0f, LifeLeft, 1.1f, GetGardener(), Plant, bShadow, LengthScale);
		Bridge = Wall;
		Other->Bridge = Wall;
		if (AVaelCharacter* Gardener = GetGardener())
		{
			UVaelCombatTextSubsystem::PostPickup(Gardener, FText::Format(NSLOCTEXT("VaelSymbiosis", "TowersFuse", "Symbiose: {0}"), NSLOCTEXT("VaelSymbiosis", "Rankenbruecke", "Rankenbrücke")), VaelSymbiosis::GetColor(Symbiosis));
		}
		return;
	}

	// A pair with a Glimmklee raises one dome of the pair over both towers instead of the single domes
	if (VaelSymbiosis::HasDome(Symbiosis))
	{
		for (AVaelPlantTower* Tower : { this, Other })
		{
			if (AVaelGlimmDome* Glass = Tower->Dome.Get())
			{
				Glass->Lower();
			}
			Tower->Dome = nullptr;
		}
		const UVaelPlantArmData* Glimm = Plant->bShield ? Plant.Get() : Other->Plant.Get();
		const float Radius = Symbiosis == EVaelSymbiosis::Lichtkuppel ? 400.0f : 300.0f;
		Dome = AVaelGlimmDome::Raise(GetGardener(), this, Glimm, Symbiosis, Radius, bShadow);
		if (AVaelGlimmDome* Glass = Dome.Get())
		{
			Glass->SetAnchored(1.0f);
		}
	}

	// Turm-Baukasten (Boris 2026-12-17): the pairs built so far stand on a trunk of root wood like the dragons; the partner's
	// own vines only wind round it as a net of veins
	if (VaelSymbiosis::IsWoodPair(Symbiosis))
	{
		MakeWoodBody(Other->Plant);
		Other->bVeinStrands = true;
	}

	// Each tower gets the pieces its vines twist up the shared trunk with
	for (AVaelPlantTower* Tower : { this, Other })
	{
		for (const USplineMeshComponent* Vine : Tower->Column)
		{
			for (int32 Piece = 0; Piece < TrunkPieces; ++Piece)
			{
				USplineMeshComponent* Strand = Tower->MakeStalk(Vine->GetStaticMesh());
				Strand->SetVisibility(false);
				Tower->Braid.Add(Strand);
			}
		}
	}

	// The sparks that run into the heart of the blossom while the pair charges
	{
		UMaterialInterface* Core = nullptr;
		UMaterialInterface* GlowMaterial = nullptr;
		VaelEffects::LoadLookMaterials(Core, GlowMaterial);
		for (int32 Index = 0; Index < 10; ++Index)
		{
			UStaticMeshComponent* Orb = VaelEffects::AddLookShape(this, GlowMaterial, VaelSymbiosis::GetColor(Symbiosis), 0.0f);
			Orb->SetUsingAbsoluteLocation(true);
			Orb->SetUsingAbsoluteRotation(true);
			Orb->SetUsingAbsoluteScale(true);
			Orb->SetVisibility(false);
			StreamOrbs.Add(Orb);
		}
	}

	Knot = NewObject<UVaelSymbiosisKnotComponent>(this, TEXT("SymbiosisKnot"));
	Knot->SetupAttachment(RootComponent);
	Knot->RegisterComponent();
	Knot->Setup(Plant, Other->Plant, VaelSymbiosis::GetColor(Symbiosis), bShadow);

	if (AVaelCharacter* Gardener = GetGardener())
	{
		UVaelCombatTextSubsystem::PostPickup(Gardener, FText::Format(NSLOCTEXT("VaelSymbiosis", "TowersFuse", "Symbiose: {0}"), VaelSymbiosis::GetName(Symbiosis)), VaelSymbiosis::GetColor(Symbiosis));
	}
	UE_LOG(LogVael, Log, TEXT("Towers '%s' and '%s' grow together: %s"), *GetNameSafe(this), *GetNameSafe(Other), *VaelSymbiosis::GetName(Symbiosis).ToString());
}

void AVaelPlantTower::FireNow(float Power)
{
	if (bWithering || Grow < 1.0f)
	{
		return;
	}
	// The tower the other leads passes the wave on to it
	if (Symbiosis != EVaelSymbiosis::None && !bLeads)
	{
		if (AVaelPlantTower* Leader = Partner.Get())
		{
			Leader->FireNow(Power);
		}
		return;
	}
	// A rose beats at once, stronger
	if ((Symbiosis == EVaelSymbiosis::None && Plant->bVineArm) || VaelSymbiosis::HasRose(Symbiosis))
	{
		VaelSymbiosis::RoseBeat(GetGardener(), Symbiosis, GetActorLocation(), Power, bShadow);
	}
	if (AActor* Goal = VaelSymbiosis::FindTarget(GetGardener(), GetActorLocation(), Plant->ShotRange))
	{
		Target = Goal;
		Fire(Goal, Power);
	}
}

void AVaelPlantTower::Fire(AActor* Goal, float Power)
{
	AVaelCharacter* Gardener = GetGardener();
	if (Gardener == nullptr || Goal == nullptr)
	{
		return;
	}
	// The Erddrache never shoots: it bites only who its roots hold (UpdateEarth)
	if (bDragon && bEarthDragon)
	{
		return;
	}

	// A Glimmklee or Rußrose tower alone doesn't shoot: it holds its dome or beats with care
	if (Symbiosis == EVaelSymbiosis::None && (Plant->bShield || Plant->bVineArm))
	{
		return;
	}

	// A Feenragwurz tower sends a fairy of its ring at the enemy; she comes back and rests
	if (Symbiosis == EVaelSymbiosis::None && Plant->bFairies)
	{
		if (Escort != nullptr && Escort->Send(Goal, bShadow))
		{
			VaelSymbiosis::MuzzlePuff(this, Plant, GetCrown(), bShadow, 1.2f);
		}
		return;
	}

	// Windenfalle: tendrils crawl over the ground from the foot to the enemies around and hold them a while
	if (Symbiosis == EVaelSymbiosis::None && Plant->bLasso)
	{
		FVaelLassoSpec Spec;
		Spec.HoldSeconds = Plant->SnareHold;
		Spec.bOverGround = true;
		Spec.DamagePerSecond = bShadow ? Plant->StrangleDamagePerSecond : 0.0f;
		Spec.DamageGrowth = bShadow ? Plant->StrangleGrowth : 0.0f;
		Spec.Power = Power;
		Spec.Color = bShadow ? Plant->StrangleColor : Plant->PollenColor;
		for (AActor* Caught : AVaelBindweedLasso::FindTargets(Gardener, GetActorLocation(), FVector::ZeroVector, Plant->SnareRange, 180.0f, Plant->SnareTargets))
		{
			AVaelBindweedLasso::Throw(Gardener, Plant, GetActorLocation() + FVector(0.0f, 0.0f, 5.0f), Caught, Spec, bShadow);
		}
		BendVelocity -= LookDirection * 1.5f;
		VaelSymbiosis::MuzzlePuff(this, Plant, GetCrown(), bShadow, 1.5f);
		return;
	}

	// The plant dragon opens its jaws and the thistle ring in its throat fires round and round (UpdateDragon)
	// The steam dragon squeezes its gland and breathes a jet of steam over a fan (UpdateDragon)
	// The thunder dragon opens its jaws, the blades crackle, and lightning strikes twice out of its throat (UpdateDragon)
	if (bDragon && bThunderDragon)
	{
		ThunderLeft = UVaelFloromantSettings::Get()->DragonThunderSeconds;
		ThunderTimer = 0.22f;
		ThunderStrikes = 2;
		ThunderPower = Power;
		BurstTarget = Goal;
		return;
	}
	// The flood dragon fans its frill open and a gush of water pours out of its jaws (UpdateDragon)
	if (bDragon && bFloodDragon)
	{
		SunLeft = UVaelFloromantSettings::Get()->DragonFloodSeconds;
		bSunLit = false;
		SunPower = Power;
		BurstTarget = Goal;
		return;
	}
	// The storm dragon roars, raises its wings and sweeps them forward: their blades fly off as a fan of darts (UpdateWings)
	if (bDragon && bWingDragon)
	{
		WingStrike = 0.0f;
		bWingFired = false;
		WingPower = Power;
		BurstTarget = Goal;
		return;
	}
	// The sun dragon opens its jaws and a focused sun beam leaves its burning glass, sweeping over the fan (UpdateDragon)
	if (bDragon && bSunDragon)
	{
		SunLeft = UVaelFloromantSettings::Get()->DragonSunSeconds;
		bSunLit = false;
		SunPower = Power;
		BurstTarget = Goal;
		return;
	}
	if (bDragon && (bSteamDragon || bFrostDragon))
	{
		JetLeft = UVaelFloromantSettings::Get()->DragonSteamSeconds;
		JetTimer = 0.0f;
		JetPower = Power;
		JetPuffs = 0;
		BurstTarget = Goal;
		bSprayed = false;
		return;
	}
	if (bDragon)
	{
		BurstLeft = DragonDrumHeads;
		BurstTimer = 0.0f;
		BurstPower = Power;
		BurstTarget = Goal;
		bSprayed = false;
		return;
	}

	// A pair with a Glimmklee works through its dome, one with a Rußrose through its heartbeat; the other plant fires its own
	// shots out of the knot, the burning glass hotter, and the seeds of the Aschenrose heal the allies near the tower
	if ((VaelSymbiosis::HasDome(Symbiosis) || VaelSymbiosis::HasRose(Symbiosis)) && Partner.IsValid())
	{
		const UVaelPlantArmData* Other = Partner->Plant.Get();
		const UVaelPlantArmData* Shooter = !Plant->bShield && !Plant->bVineArm ? Plant.Get() : (Other != nullptr && !Other->bShield && !Other->bVineArm ? Other : nullptr);
		if (Shooter == nullptr)
		{
			return;
		}
		const FVector Middle = GetCrown() + GetCrownAxis() * 25.0f;
		const float Hotter = Symbiosis == EVaelSymbiosis::Glutglas ? 1.5f : 1.0f;
		VaelSymbiosis::FireShot(Gardener, Shooter, Middle, (Goal->GetActorLocation() - Middle).GetSafeNormal(), Power * Hotter, bShadow, UVaelFloromantSettings::Get()->TowerShotScale, 1.0f, FVector::Dist2D(Middle, Goal->GetActorLocation()));
		if (Symbiosis == EVaelSymbiosis::Aschenrose && !bShadow)
		{
			VaelRoseCare::HealAround(Gardener, GetActorLocation(), 600.0f, 0.02f * Power);
		}
		if (Knot != nullptr)
		{
			Knot->Flash();
			BendVelocity -= LookDirection * 1.2f;
			VaelSymbiosis::MuzzlePuff(this, Plant, Middle, bShadow, 1.6f);
			VaelSymbiosis::MuzzlePuff(this, Partner->Plant, Middle, bShadow, 1.6f);
		}
		return;
	}

	if (Symbiosis != EVaelSymbiosis::None && Partner.IsValid())
	{
		// The pair acts out of the mixed blossom on top of the shared trunk
		const FVector Middle = GetCrown() + GetCrownAxis() * 25.0f;
		const FVector Way = Goal->GetActorLocation() - Middle;
		VaelSymbiosis::Fire(Gardener, Symbiosis, Plant, Partner->Plant, Middle, Way, Power, 0.0f, bShadow, Way.Size2D(), GetVeilScale());
		if (Knot != nullptr)
		{
			Knot->Flash();
			BendVelocity -= LookDirection * 1.2f;
			VaelSymbiosis::MuzzlePuff(this, Plant, Middle, bShadow, 1.6f);
			VaelSymbiosis::MuzzlePuff(this, Partner->Plant, Middle, bShadow, 1.6f);
		}
		return;
	}

	// A Mondtraufe tower raises its veil between itself and the enemy, a Wachbeere tower throws an eye berry at it
	if (Symbiosis == EVaelSymbiosis::None && Plant->bVeil)
	{
		const FVector Way = (Goal->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		FVector Place = GetActorLocation() + Way * FMath::Min(FVector::Dist2D(Goal->GetActorLocation(), GetActorLocation()) * 0.5f, 400.0f);
		FHitResult Ground;
		if (VaelGround::TraceGround(GetWorld(), Place + FVector(0.0f, 0.0f, 400.0f), Place - FVector(0.0f, 0.0f, 1200.0f), Ground, this))
		{
			Place = Ground.ImpactPoint;
		}
		AVaelMoonVeil::Raise(Gardener, Plant, Place, Way);
		VaelSymbiosis::MuzzlePuff(this, Plant, GetCrown(), bShadow, 1.5f);
		return;
	}
	if (Symbiosis == EVaelSymbiosis::None && Plant->bEyeBerry)
	{
		FVector Place = Goal->GetActorLocation();
		FHitResult Ground;
		if (VaelGround::TraceGround(GetWorld(), Place + FVector(0.0f, 0.0f, 300.0f), Place - FVector(0.0f, 0.0f, 800.0f), Ground, this))
		{
			Place = Ground.ImpactPoint;
		}
		AVaelEyeBerry::Throw(Gardener, Plant, GetCrown(), Place, bShadow);
		VaelSymbiosis::MuzzlePuff(this, Plant, GetCrown(), bShadow, 1.3f);
		return;
	}

	// A Schnappwurz tower is a trap (2026-11-19): its buds snap at whoever comes close (its reach is short), bite, hold and
	// (as Würgmaul) drain; the crown lunges at the prey
	if (Symbiosis == EVaelSymbiosis::None && Plant->bJaw)
	{
		if (FVector::Dist2D(Goal->GetActorLocation(), GetActorLocation()) <= Plant->BiteReach * 1.4f && UVaelCombatStatics::CanDamage(Gardener, Goal))
		{
			const float Damage = Plant->BiteDamage * Power * UVaelFloromantSettings::Get()->TowerShotScale * 0.6f;
			if (bShadow)
			{
				VaelRoseCare::DrainAround(Gardener, Goal->GetActorLocation(), 60.0f, Damage, Plant->BiteDrainShare);
			}
			else
			{
				FVaelSpellHit Hit;
				Hit.Damage = Damage;
				Hit.Element = EVaelElement::Earth;
				Hit.StunDuration = Plant->BiteHold;
				UVaelCombatStatics::ApplySpellHit(Gardener, Goal, Hit, (Goal->GetActorLocation() - GetActorLocation()).GetSafeNormal2D());
			}
			VaelSymbiosis::MuzzlePuff(this, Plant, Goal->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f), bShadow, 1.4f);
			BendVelocity += LookDirection * 4.0f;
		}
		return;
	}

	// The shot leaves the head whose turn it is, which flies off as the shot; without stalks the crown where it looks
	const FVector Axis = GetCrownAxis();
	FVector Muzzle = GetCrown() + Axis * (CrownCore != nullptr ? Plant->GetLook(bShadow)->CoreLength * 1.8f : 20.0f);
	// Vielköpfig: the head fires the shot of its own neck's plant
	bool bShotShadow = bShadow;
	const UVaelPlantArmData* ShotPlant = StalkTips.IsValidIndex(NextStalk) && !CrownStalks.IsEmpty() ? PlantOfHead(NextStalk, bShotShadow) : Plant.Get();
	if (StalkTips.IsValidIndex(NextStalk) && !CrownStalks.IsEmpty())
	{
		Muzzle = StalkTips[NextStalk];
		StalkRegrow[NextStalk] = 0.0f;
		StalkKicks[NextStalk] = 1.0f;
		StalkCharges[NextStalk] = 0.0f;
		VaelSymbiosis::MuzzlePuff(this, ShotPlant, Muzzle, bShotShadow, 1.3f);
		NextStalk = (NextStalk + 1) % StalkTips.Num();
	}
	else if (Plant->bMortar)
	{
		VaelSymbiosis::MuzzlePuff(this, Plant, Muzzle, bShadow, 1.6f);
	}
	FVector Toward = Goal->GetActorLocation() - Muzzle;
	// A question-mark tower shoots flat and straight out of its hanging head like the arms, not down from above
	if (bHook)
	{
		Toward.Z = 0.0f;
	}
	const FVector Spread = FRotator(0.0f, FMath::FRandRange(-Plant->ShotSpread, Plant->ShotSpread), 0.0f).RotateVector(Toward);
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	// A Mohnmörser throws its capsule to where the enemy stands
	// Drachenweg "Schuppen und Kiefer": the single head hits harder
	VaelSymbiosis::FireShot(Gardener, ShotPlant, Muzzle, Spread.GetSafeNormal(), Power * (bDragonScales ? Settings->FistDragonDamage : 1.0f), bShotShadow, Settings->TowerShotScale, 1.0f, Spread.Size2D());

	// A shooter's neck kicks back; a Mohnmörser swings forward with the throw, opens its bud and rocks back and forth
	if (Plant->bMortar)
	{
		BendVelocity += LookDirection * 5.5f;
		BudOpen = 1.0f;
	}
	else
	{
		BendVelocity -= LookDirection * FMath::Clamp(2.0f * Plant->FireInterval, 0.6f, 2.5f);
	}
}

float AVaelPlantTower::SizeScale() const
{
	// The dragon grows out of the tower to its full size as it appears
	if (bDragon)
	{
		return FMath::Lerp(1.0f, UVaelFloromantSettings::Get()->DragonSizeScale * (bEarthDragon ? UVaelFloromantSettings::Get()->DragonEarthSize : 1.0f), FMath::SmoothStep(0.0f, 1.0f, DragonGrow));
	}
	return bFist && !bFistGrown ? UVaelFloromantSettings::Get()->FistYoungSize : 1.0f;
}

void AVaelPlantTower::UpdateFist(const FVector& Crown, const FVector& Axis, const FVector& U, const FVector& V, float Bloom, float Time)
{
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const FTransform& Transform = GetActorTransform();
	const float Shown = FMath::Max(Bloom, 0.01f);
	// A young arm carries its one head straight on its tip, no ball
	const bool bYoung = !bFistGrown;
	const bool bMulti = IsMultiNeck();
	const float FullRadius = (bYoung ? Settings->FistRadius * 0.5f : Settings->FistRadius) * Shown;
	// Vielköpfig: each neck carries a fist of its own share of the heads and claws
	const int32 Necks = bMulti ? FistNecks : 1;
	float AllCharge = 0.0f;
	for (int32 Neck = 0; Neck < Necks; ++Neck)
	{
		// Each neck its own range of heads and claws, its own plant's heads; the grafted fists are a little smaller
		const int32 First = NeckFirstHead.IsValidIndex(Neck) ? NeckFirstHead[Neck] : 0;
		const int32 Count = (Neck + 1 < Necks && NeckFirstHead.IsValidIndex(Neck + 1) ? NeckFirstHead[Neck + 1] : CrownStalks.Num()) - First;
		const int32 ClawFirst = NeckFirstClaw.IsValidIndex(Neck) ? NeckFirstClaw[Neck] : 0;
		const int32 ClawsPer = (Neck + 1 < Necks && NeckFirstClaw.IsValidIndex(Neck + 1) ? NeckFirstClaw[Neck + 1] : FistClawPieces.Num()) - ClawFirst;
		bool bHeadShadow = bShadow;
		const UVaelPlantArmData* HeadLook = PlantOfHead(First, bHeadShadow)->GetLook(bHeadShadow);
		const FVector FistAxis = bMulti ? GetNeckAxis(Neck) : Axis;
		const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector, FistAxis);
		const FVector FistU = bMulti ? Tilt.RotateVector(FVector::ForwardVector) : U;
		const FVector FistV = bMulti ? Tilt.RotateVector(FVector::RightVector) : V;
		// In the Kiefer-Knospe the heads sit packed tight inside the mouth, smaller, and the jaws stand in for the claws
		const bool bInJaw = Neck == 0 && KieferFrame != nullptr;
		const float Radius = FullRadius * (Neck > 0 ? Settings->FistMultiScale : 1.0f) * (bInJaw ? 0.45f : 1.0f);
		const FVector Center = (bMulti ? GetNeckCrown(Neck) : Crown) + FistAxis * Radius * (bYoung ? 0.0f : 0.7f);
		float Charge = 0.0f;
		for (int32 Index = First; Index < First + Count; ++Index)
		{
			Charge = FMath::Max(Charge, StalkCharges.IsValidIndex(Index) ? StalkCharges[Index] : 0.0f);
		}
		AllCharge = FMath::Max(AllCharge, Charge);
		// At rest the claws hold the fist shut; in a fight they spread open round the heads
		const float Open = FMath::Clamp(FMath::Max(AimBlend, Charge * 0.5f), 0.0f, 1.0f);

		// The heads, normal size, pressed into a ball that leans to the front (golden spiral, so they never overlap in rows)
		for (int32 Local = 0; Local < Count; ++Local)
		{
			const int32 Index = First + Local;
			const float Z = 1.0f - 2.0f * (Local + 0.5f) / FMath::Max(Count, 1);
			const float Ring = FMath::Sqrt(FMath::Max(0.0f, 1.0f - Z * Z));
			const float Phi = Local * 2.39996f + Neck;
			const FVector Point = FistAxis * Z + (FistU * FMath::Cos(Phi) + FistV * FMath::Sin(Phi)) * Ring;
			const FVector Direction = Count == 1 ? FistAxis : (Point + FistAxis * (bYoung ? 1.2f : 0.35f)).GetSafeNormal();
			// The head whose turn it is draws in while it charges and is thrown out with its shot
			const float Kick = StalkKicks.IsValidIndex(Index) ? StalkKicks[Index] * 0.3f - StalkCharges[Index] * 0.12f : 0.0f;
			const FVector End = Center + Direction * Radius * (0.75f + Kick + 0.04f * FMath::Sin(Time * 2.0f + Index));
			const FVector Foot = Center - Direction * Radius * 0.4f;
			USplineMeshComponent* Stalk = CrownStalks[Index];
			Stalk->SetStartAndEnd(Transform.InverseTransformPosition(Foot), Transform.InverseTransformVectorNoScale(Direction * Radius),
				Transform.InverseTransformPosition(End), Transform.InverseTransformVectorNoScale(Direction * Radius), false);
			Stalk->SetStartScale(FVector2D(HeadLook->FingerThickness * 1.6f), false);
			Stalk->SetEndScale(FVector2D(HeadLook->FingerThickness * 1.2f), false);
			Stalk->UpdateMesh();
			if (StalkTips.IsValidIndex(Index))
			{
				StalkTips[Index] = End;
				StalkDirections[Index] = Direction;
			}
			if (CrownPieces.IsValidIndex(Index))
			{
				const float Regrown = StalkRegrow.IsValidIndex(Index) ? FMath::SmoothStep(0.0f, 1.0f, StalkRegrow[Index]) : 1.0f;
				const float Swell = StalkCharges.IsValidIndex(Index) ? 1.0f + 0.35f * StalkCharges[Index] : 1.0f;
				CrownPieces[Index]->SetWorldLocationAndRotation(End, FRotationMatrix::MakeFromZ(Direction).Rotator());
				CrownPieces[Index]->SetWorldScale3D(FVector(FMath::Max(HeadLook->TipSize * 1.6f / 10.0f * Settings->FistHeadScale * (bInJaw ? 0.65f : 1.0f) * Bloom * Regrown * Swell, 0.001f)));
			}
		}

		// The wooden claws grow out of the neck below the fist and curl round it like fingers
		for (int32 Local = 0; Local < ClawsPer && FistClawPieces.IsValidIndex(ClawFirst + Local); ++Local)
		{
			const int32 Index = ClawFirst + Local;
			const float Angle = Local * 2.0f * UE_PI / ClawsPer + 0.3f;
			const FVector Out = FistU * FMath::Cos(Angle) + FistV * FMath::Sin(Angle);
			const float Sway = 0.06f * FMath::Sin(Time * 1.7f + Index * 1.3f);
			const FVector Start = Center - FistAxis * Radius * 1.5f + Out * Radius * 0.45f;
			const FVector Tip = Center + Out * Radius * (0.8f + 0.8f * Open + Sway) + FistAxis * Radius * (1.3f - 0.7f * Open);
			const FVector StartTangent = (FistAxis * 0.6f + Out * 0.9f) * Radius * 2.2f;
			const FVector EndTangent = (FistAxis - Out * (0.9f * (1.0f - Open) - 0.4f * Open)) * Radius * 1.6f;
			USplineMeshComponent* Claw = FistClawPieces[Index];
			Claw->SetVisibility(Bloom > 0.05f && !bInJaw);
			Claw->SetStartAndEnd(Transform.InverseTransformPosition(Start), Transform.InverseTransformVectorNoScale(StartTangent),
				Transform.InverseTransformPosition(Tip), Transform.InverseTransformVectorNoScale(EndTangent), false);
			Claw->SetStartScale(FVector2D(1.1f * Shown), false);
			Claw->SetEndScale(FVector2D(0.2f * Shown), false);
			Claw->SetStartRoll(Index * 1.1f, false);
			Claw->SetEndRoll(Index * 1.1f + 1.5f, false);
			Claw->UpdateMesh();
		}

		// Drachenweg: the jaw (and skull) round the first fist, the jaw dropping open as it charges and fires
		if (Neck == 0 && KieferFrame != nullptr)
		{
			const float JawSize = FMath::Max(FullRadius / 24.0f * Settings->FistJawScale, 0.001f);
			KieferFrame->SetVisibility(Bloom > 0.05f, true);
			KieferFrame->SetWorldLocationAndRotation(Center - FistAxis * FullRadius * 0.9f, FRotationMatrix::MakeFromXZ(FistAxis, FVector::UpVector).Rotator());
			KieferFrame->SetWorldScale3D(FVector(JawSize));
			const float Gape = 38.0f * FMath::Clamp(0.25f + 0.75f * FMath::Max(Open * 0.6f, Charge), 0.0f, 1.0f);
			KieferJawFrame->SetRelativeRotation(FRotator(-Gape, 0.0f, 0.0f));
			if (KieferUpperFrame != nullptr)
			{
				KieferUpperFrame->SetRelativeRotation(FRotator(Gape, 0.0f, 180.0f));
			}
		}

		// The core glows between the heads, brighter the fuller the charge
		if (FistCores.IsValidIndex(Neck))
		{
			UStaticMeshComponent* Core = FistCores[Neck];
			Core->SetVisibility(Bloom > 0.05f);
			Core->SetWorldLocation(Center);
			Core->SetWorldScale3D(FVector(Radius * 1.3f / 100.0f));
			VaelEffects::SetLookGlow(Core, 0.8f + 5.0f * Charge + 0.3f * FMath::Sin(Time * 3.0f + Neck));
		}
	}
	// The veins of the wood glow with the fullest charge
	if (WoodMaterial != nullptr && Symbiosis == EVaelSymbiosis::None && !bDragon)
	{
		WoodMaterial->SetScalarParameterValue(TEXT("Leuchten"), 0.4f + 3.0f * AllCharge * AllCharge);
	}
}

void AVaelPlantTower::UpdateStalkShots(float DeltaSeconds)
{
	if (StalkCharges.IsEmpty())
	{
		return;
	}
	const float Interval = FMath::Max(Plant->FireInterval * UVaelFloromantSettings::Get()->TowerFireIntervalScale * FistIntervalScale(), 0.05f);
	const float RegrowSeconds = FMath::Max(Interval * StalkCharges.Num() * 0.8f, 0.3f);
	const bool bAiming = AimsLikeHydra() && !bWithering && Grow >= 1.0f && Target.IsValid();
	for (int32 Index = 0; Index < StalkCharges.Num(); ++Index)
	{
		StalkRegrow[Index] = FMath::Min(1.0f, StalkRegrow[Index] + DeltaSeconds / RegrowSeconds);
		StalkKicks[Index] = FMath::Max(0.0f, StalkKicks[Index] - DeltaSeconds * 6.0f);

		// The head whose turn it is charges up over the pause before its shot; in the blossom all heads charge with the pair
		const AVaelPlantTower* Leader = Symbiosis != EVaelSymbiosis::None ? (bLeads ? this : Partner.Get()) : nullptr;
		const float Shared = Leader != nullptr ? Leader->PairCharge * 0.8f : 0.0f;
		const float Goal = FMath::Max(Shared, bAiming && Index == NextStalk ? FMath::Clamp(1.0f - FireCountdown / Interval, 0.25f, 1.0f) : 0.0f);
		StalkCharges[Index] = FMath::FInterpTo(StalkCharges[Index], Goal, DeltaSeconds, Goal > StalkCharges[Index] ? 20.0f : 10.0f);

		if (UStaticMeshComponent* Orb = ChargeOrbs.IsValidIndex(Index) ? ChargeOrbs[Index].Get() : nullptr)
		{
			const float Glow = StalkCharges[Index];
			Orb->SetVisibility(Glow > 0.03f);
			if (Glow > 0.03f)
			{
				Orb->SetWorldLocation(StalkTips[Index] + StalkDirections[Index] * FMath::Min(Plant->GetLook(bShadow)->TipSize, 12.0f) * 0.6f);
				Orb->SetWorldScale3D(FVector(FMath::Min(Plant->GetLook(bShadow)->TipSize * 1.6f, 16.0f) * Glow / 100.0f));
				VaelEffects::SetLookGlow(Orb, 4.0f * Glow);
			}
		}
	}
}

void AVaelPlantTower::UpdatePairCharge(float DeltaSeconds)
{
	AVaelPlantTower* Other = Partner.Get();
	if (!bLeads || Other == nullptr || Symbiosis == EVaelSymbiosis::None)
	{
		return;
	}

	// It charges over the last stretch before the pair acts, and falls off after
	const float Lead = FMath::Min(VaelSymbiosis::GetTowerInterval(Symbiosis), 0.9f);
	const bool bReady = !bWithering && FuseGrow >= 1.0f && Target.IsValid();
	const float Goal = bReady ? FMath::Clamp(1.0f - FireCountdown / Lead, 0.0f, 1.0f) : 0.0f;
	PairCharge = FMath::FInterpTo(PairCharge, Goal, DeltaSeconds, Goal > PairCharge ? 14.0f : 8.0f);
	// The glow veins of a wood trunk light up before every strike (Turm-Regel 5: announce the attack)
	if (WoodMaterial != nullptr && !bDragon)
	{
		WoodMaterial->SetScalarParameterValue(TEXT("Leuchten"), 0.4f + 3.5f * PairCharge * PairCharge);
	}
	if (Knot != nullptr)
	{
		Knot->SetCharge(PairCharge);
	}

	// Where the light comes from: the heads of the crown stalks of both towers, or a ring round the blossom for roses and petals
	const FVector Heart = GetCrown() + GetCrownAxis() * 8.0f;
	TArray<FVector, TInlineAllocator<12>> Sources;
	for (const AVaelPlantTower* Tower : { static_cast<const AVaelPlantTower*>(this), static_cast<const AVaelPlantTower*>(Other) })
	{
		if (!Tower->StalkTips.IsEmpty() && !Tower->CrownStalks.IsEmpty())
		{
			Sources.Append(Tower->StalkTips);
		}
		else
		{
			for (int32 Index = 0; Index < 4; ++Index)
			{
				const float Angle = Index * UE_HALF_PI + (Tower == this ? 0.0f : 0.8f);
				Sources.Add(Heart + FVector(FMath::Cos(Angle), FMath::Sin(Angle), -0.3f) * 30.0f);
			}
		}
	}

	// Sparks run from them into the heart, faster the fuller the charge
	const float Time = GetWorld()->GetTimeSeconds();
	for (int32 Index = 0; Index < StreamOrbs.Num(); ++Index)
	{
		UStaticMeshComponent* Orb = StreamOrbs[Index];
		Orb->SetVisibility(PairCharge > 0.05f && !Sources.IsEmpty());
		if (PairCharge <= 0.05f || Sources.IsEmpty())
		{
			continue;
		}
		const float Way = FMath::Frac(Time * (1.2f + 1.5f * PairCharge) + Index * 0.37f);
		const FVector Source = Sources[Index % Sources.Num()];
		// A little arc outwards on the way in
		const FVector Bow = (Source - Heart).GetSafeNormal() * 10.0f * FMath::Sin(Way * UE_PI);
		Orb->SetWorldLocation(FMath::Lerp(Source, Heart, Way * Way) + Bow);
		Orb->SetWorldScale3D(FVector((2.0f + 3.0f * (1.0f - Way)) * PairCharge / 100.0f));
		VaelEffects::SetLookGlow(Orb, 5.0f * PairCharge);
	}
}

void AVaelPlantTower::UpdateLook(float DeltaSeconds)
{
	UpdateBend(DeltaSeconds);
	if (bDragon)
	{
		const UVaelFloromantSettings* NeckSettings = UVaelFloromantSettings::Get();
		UpdateDragonNeck(DeltaSeconds, NeckSettings->TowerHeight * SizeScale() * FMath::Sin(FMath::Clamp(Grow, 0.0f, 1.0f) * UE_HALF_PI) * (1.0f + (NeckSettings->TowerCallSizeScale - 1.0f) * Giant));
	}

	const FVector Base = GetActorLocation();
	const float Shown = FMath::Clamp(Grow, 0.0f, 1.0f);
	const FVector Crown = GetCrown();
	const float Height = FMath::Max(UVaelFloromantSettings::Get()->TowerHeight * SizeScale() * FMath::Sin(Shown * UE_HALF_PI) * (1.0f + (UVaelFloromantSettings::Get()->TowerCallSizeScale - 1.0f) * Giant), 1.0f);
	const float Time = GetWorld()->GetTimeSeconds();

	// Fused: the shared trunk, how far the column has leaned in (Gather) and how far the twisted trunk has grown up (Top)
	FVector TrunkCenter, TrunkBend;
	float TrunkLength = 0.0f;
	float Fuse = 0.0f;
	const bool bFused = GetTrunk(TrunkCenter, TrunkBend, TrunkLength, Fuse);
	const float Gather = bFused ? TrunkGatherAlpha(Fuse) : 0.0f;
	const float Top = TrunkTop(Fuse);
	const float Phase = bLeads ? 0.0f : UE_PI;

	// The storm dragon is slim: its neck is thinner
	// The braided strands of the root wood are fuller than the plant vines, so they are laid thinner
	const float NeckSlim = (bDragon && bWingDragon ? 0.55f : 1.0f) * (WoodMaterial != nullptr ? 0.62f : 1.0f) * (bVeinStrands ? 0.4f : 1.0f) * (bFist && !bDragon ? UVaelFloromantSettings::Get()->FistNeckSlim * (bFistGrown ? 1.0f : UVaelFloromantSettings::Get()->FistYoungSlim) : 1.0f);

	// The crown grows bigger in the mixed blossom
	// The crown of a dragon snake withers away while the dragon head grows out of it
	const float Bloom = Shown * (1.0f + 0.3f * Gather) * (1.0f + 0.3f * Giant) * (bDragon ? FMath::Max(0.02f, 1.0f - 2.0f * DragonGrow) : 1.0f);

	// The frame of the crown turns smoothly with the bend of the column (no flip when it stands upright); in the blossom the
	// second crown turns half a step so the pieces of both plants sit between each other
	const FVector Axis = GetCrownAxis();
	const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector, Axis) * FQuat(FVector::UpVector, bLeads ? 0.0f : 0.6f * Gather);
	const FVector U = Tilt.RotateVector(FVector::ForwardVector);
	const FVector V = Tilt.RotateVector(FVector::RightVector);

	// Column: the vines wind round each other up to the crown, following the bow of the bend; fused, they lean in to the foot of
	// the shared trunk and twist up it round the vines of the other tower
	const FTransform& Transform = GetActorTransform();
	for (int32 Index = 0; Index < Column.Num(); ++Index)
	{
		// Vielköpfig: the vines are shared out among the necks, each neck its own question mark to its own fist
		const bool bMulti = IsMultiNeck();
		const int32 PerNeck = bMulti ? FMath::Max(Column.Num() / FistNecks, 1) : Column.Num();
		const int32 Neck = bMulti ? FMath::Min(Index / PerNeck, FistNecks - 1) : 0;
		const int32 Local = Index - Neck * PerNeck;
		const float NeckHeight = Height * NeckScale(Neck);
		const FVector NeckCrownAt = bMulti ? GetNeckCrown(Neck) : Crown;
		const FVector NeckAxis = bMulti ? GetNeckAxis(Neck) : Axis;
		const FQuat NeckTilt = FQuat::FindBetweenNormals(FVector::UpVector, NeckAxis);
		const FVector NeckU = bMulti ? NeckTilt.RotateVector(FVector::ForwardVector) : U;
		const FVector NeckV = bMulti ? NeckTilt.RotateVector(FVector::RightVector) : V;
		const float A0 = Local * 2.0f * UE_PI / PerNeck + GetUniqueID() * 0.3f + Neck * 1.1f;

		// Dornenfaust: each neck a standing question mark of twisted strands, the forked ones out of the trunk
		if (HasFistBody() && !bFused && HookNeck.IsValidIndex(Index * 2 + 1))
		{
			const int32 Strands = FMath::Max(bFistGrown ? UVaelFloromantSettings::Get()->FistStrands : UVaelFloromantSettings::Get()->FistYoungStrands, 1);
			const int32 BodyNeck = FMath::Min(Index / Strands, FistNecks - 1);
			const int32 Strand = Index - BodyNeck * Strands;
			FVector Points[4];
			FVector BodyAxis;
			GetFistNeckPose(BodyNeck, Points, BodyAxis);
			const float Thick = BodyNeck == 0 ? 1.0f : 0.75f;
			const float Scales[4] = { 3.0f * Thick, 2.4f * Thick, 2.0f * Thick, 1.6f * Thick };
			FVector Tangents[4];
			for (int32 Point = 0; Point < 4; ++Point)
			{
				const FVector Before = Point > 0 ? Points[Point - 1] : Points[0] - (Points[1] - Points[0]);
				const FVector After = Point < 3 ? Points[Point + 1] : Points[3] + BodyAxis * FVector::Dist(Points[2], Points[3]);
				Tangents[Point] = (After - Before) * 0.55f;
			}
			// The trunk leaves the ground leaning forward before it swings back
			if (BodyNeck == 0)
			{
				Tangents[0] = (HookForward(LookDirection) * 0.7f + FVector::UpVector).GetSafeNormal() * FVector::Dist(Points[0], Points[1]) * 1.4f;
			}
			// The strands twist round the middle line
			FVector Laid[4];
			for (int32 Point = 0; Point < 4; ++Point)
			{
				const FQuat Frame = FQuat::FindBetweenNormals(FVector::UpVector, Tangents[Point].GetSafeNormal());
				const float Turn = A0 + Point * 1.3f;
				Laid[Point] = Points[Point] + Frame.RotateVector(FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.0f)) * (Strands > 1 ? 7.0f * Thick * NeckSlim / 0.6f : 0.0f);
			}
			USplineMeshComponent* Pieces[3] = { Column[Index], HookNeck[Index * 2], HookNeck[Index * 2 + 1] };
			for (int32 Piece = 0; Piece < 3; ++Piece)
			{
				USplineMeshComponent* Vine = Pieces[Piece];
				Vine->SetVisibility(Shown > 0.01f);
				Vine->SetStartAndEnd(Transform.InverseTransformPosition(Laid[Piece]), Transform.InverseTransformVectorNoScale(Tangents[Piece]),
					Transform.InverseTransformPosition(Laid[Piece + 1]), Transform.InverseTransformVectorNoScale(Tangents[Piece + 1]), false);
				Vine->SetStartScale(FVector2D(Scales[Piece] * NeckSlim), false);
				Vine->SetEndScale(FVector2D(Scales[Piece + 1] * NeckSlim), false);
				Vine->SetStartRoll(A0 + Piece * 1.5f, false);
				Vine->SetEndRoll(A0 + Piece * 1.5f + 1.5f, false);
				Vine->UpdateMesh();
			}
			continue;
		}
		const float A1 = A0 + UE_PI * 0.8f;
		const FVector Out0(FMath::Cos(A0), FMath::Sin(A0), 0.0f);
		const FVector Out1 = NeckU * FMath::Cos(A1) + NeckV * FMath::Sin(A1);
		const FVector Around0(-FMath::Sin(A0), FMath::Cos(A0), 0.0f);
		const FVector Around1 = NeckV * FMath::Cos(A1) - NeckU * FMath::Sin(A1);
		const FVector Start = Base + NeckFootOffset(Neck) + Out0 * 16.0f - FVector(0.0f, 0.0f, 6.0f);
		FVector StartTangent = FVector::UpVector * NeckHeight * 1.1f + Around0 * NeckHeight * 0.5f;
		FVector End = NeckCrownAt + Out1 * 7.0f;
		FVector EndTangent = NeckAxis * NeckHeight * 0.9f + Around1 * NeckHeight * 0.4f;
		float EndScale = 1.8f;

		// A question-mark tower, bent like a rearing snake (Boris 2026-11-06): the column rises bulging back, turns over forward at
		// the top of the curl, the neck hangs down to the dip, and from there the head lifts again so the plant looks straight
		// ahead out of it; the curl and the dip sway sideways against each other like a snake
		const bool bHookShape = bHook && HookNeck.IsValidIndex(Index * 2 + 1);
		FVector NeckEnd = End;
		FVector Dip = End;
		FVector DipTangent = EndTangent;
		FVector HeadTangent = EndTangent;
		if (bHookShape)
		{
			const FVector Forward = NeckForward(Neck);
			const FVector Side(-Forward.Y, Forward.X, 0.0f);
			const float Sway = Time * 0.9f + GetUniqueID() * 0.37f;
			const FQuat ApexTilt = FQuat::FindBetweenNormals(FVector::UpVector, Forward);
			const FVector ApexOut = ApexTilt.RotateVector(FVector(FMath::Cos(A1), FMath::Sin(A1), 0.0f));
			const FVector ApexAround = ApexTilt.RotateVector(FVector(-FMath::Sin(A1), FMath::Cos(A1), 0.0f));
			End = GetNeckApex(Neck) + Side * FMath::Sin(Sway) * NeckHeight * 0.07f + ApexOut * 9.0f;
			EndTangent = Forward * NeckHeight * 0.7f + ApexAround * NeckHeight * 0.2f;
			StartTangent = FVector::UpVector * NeckHeight * 1.2f - Forward * NeckHeight * 0.5f + Around0 * NeckHeight * 0.3f;
			EndScale = 2.3f;

			// The dip: the lowest point of the hanging neck, a little in front of and below the head
			Dip = Base + Forward * NeckHeight * 0.42f + FVector::UpVector * NeckHeight * 0.32f + Bend * NeckHeight * 0.35f
				+ Side * FMath::Sin(Sway - 1.4f) * NeckHeight * 0.08f + Out1 * 8.0f;
			DipTangent = (Forward * 0.55f - FVector::UpVector + Bend * 0.4f).GetSafeNormal() * NeckHeight * 0.55f + Around1 * NeckHeight * 0.1f;

			// The head arrives level, so the crown on it looks straight out
			HeadTangent = NeckAxis * NeckHeight * 0.45f;

			// The dragon's neck runs through its own joints: the dip follows late, the curl turns over towards it
			if (bDragon && bNeckPlaced)
			{
				Dip = NeckDip + Out1 * 8.0f;
				DipTangent = (NeckHead - NeckApex) * 0.55f + Around1 * NeckHeight * 0.1f;
				EndTangent = ((NeckDip - NeckApex).GetSafeNormal() * 0.5f + Forward * 0.5f).GetSafeNormal() * NeckHeight * 0.7f + ApexAround * NeckHeight * 0.2f;
			}

			// The first vine stands for the middle line (the dragon's sparks run up it)
			if (Index == 0)
			{
				HookPoints[0] = Start;
				HookPoints[1] = End;
				HookPoints[2] = Dip;
				HookPoints[3] = NeckEnd;
				HookTangents[0] = StartTangent;
				HookTangents[1] = EndTangent;
				HookTangents[2] = DipTangent;
				HookTangents[3] = HeadTangent;
			}
		}

		if (bFused)
		{
			const FVector Merge = TrunkVine(TrunkCenter, TrunkBend, TrunkLength, TrunkMerge, Phase, Index, Column.Num());
			const float Span = FVector::Dist(Start, Merge);
			End = FMath::Lerp(End, Merge, Gather);
			StartTangent = FMath::Lerp(StartTangent, (FVector::UpVector * 0.8f + (Merge - Start).GetSafeNormal2D() * 0.5f) * Span, Gather);
			EndTangent = FMath::Lerp(EndTangent, TrunkVineSlope(TrunkCenter, TrunkBend, TrunkLength, TrunkMerge, Phase, Index, Column.Num()).GetSafeNormal() * Span, Gather);
			EndScale = FMath::Lerp(1.8f, 2.4f, Gather);
		}

		USplineMeshComponent* Vine = Column[Index];
		Vine->SetStartAndEnd(Transform.InverseTransformPosition(Start), Transform.InverseTransformVectorNoScale(StartTangent),
			Transform.InverseTransformPosition(End), Transform.InverseTransformVectorNoScale(EndTangent), false);
		Vine->SetStartScale(FVector2D(3.0f * NeckSlim), false);
		Vine->SetEndScale(FVector2D(EndScale * NeckSlim), false);
		Vine->SetStartRoll(A0, false);
		Vine->SetEndRoll(A1 + 2.0f, false);
		Vine->UpdateMesh();

		if (bHookShape)
		{
			// Fused, neck and head draw into the shared trunk and are gone once both columns have met
			const float NeckShown = 1.0f - Gather;
			const FVector DipAt = FMath::Lerp(Dip, End, Gather);
			const FVector HeadAt = FMath::Lerp(NeckEnd, End, Gather);
			const float Thin = FMath::Max(NeckShown, 0.2f);
			const FVector Points[3] = { End, DipAt, HeadAt };
			const FVector Tangents[3] = { EndTangent, DipTangent * NeckShown, HeadTangent * NeckShown };
			const float Scales[3] = { EndScale * NeckSlim, 2.0f * NeckSlim, 1.7f * NeckSlim };
			for (int32 Piece = 0; Piece < 2; ++Piece)
			{
				USplineMeshComponent* NeckPiece = HookNeck[Index * 2 + Piece];
				NeckPiece->SetVisibility(NeckShown > 0.02f);
				if (NeckShown <= 0.02f)
				{
					continue;
				}
				NeckPiece->SetStartAndEnd(Transform.InverseTransformPosition(Points[Piece]), Transform.InverseTransformVectorNoScale(Tangents[Piece]),
					Transform.InverseTransformPosition(Points[Piece + 1]), Transform.InverseTransformVectorNoScale(Tangents[Piece + 1]), false);
				NeckPiece->SetStartScale(FVector2D(Scales[Piece] * Thin), false);
				NeckPiece->SetEndScale(FVector2D(Scales[Piece + 1] * Thin), false);
				NeckPiece->SetStartRoll(A1 + 2.0f + Piece * 1.5f, false);
				NeckPiece->SetEndRoll(A1 + 3.5f + Piece * 1.5f, false);
				NeckPiece->UpdateMesh();
			}
		}

		// Up the trunk, in pieces, as far as it has grown
		for (int32 Piece = 0; Piece < TrunkPieces; ++Piece)
		{
			if (!Braid.IsValidIndex(Index * TrunkPieces + Piece))
			{
				break;
			}
			USplineMeshComponent* Strand = Braid[Index * TrunkPieces + Piece];
			const bool bShow = bFused && Top > TrunkMerge + 0.01f;
			Strand->SetVisibility(bShow);
			if (!bShow)
			{
				continue;
			}
			const float T0 = TrunkMerge + (Top - TrunkMerge) * Piece / TrunkPieces;
			const float T1 = TrunkMerge + (Top - TrunkMerge) * (Piece + 1) / TrunkPieces;
			const FVector P0 = TrunkVine(TrunkCenter, TrunkBend, TrunkLength, T0, Phase, Index, Column.Num());
			const FVector P1 = TrunkVine(TrunkCenter, TrunkBend, TrunkLength, T1, Phase, Index, Column.Num());
			const FVector S0 = TrunkVineSlope(TrunkCenter, TrunkBend, TrunkLength, T0, Phase, Index, Column.Num()) * (T1 - T0);
			const FVector S1 = TrunkVineSlope(TrunkCenter, TrunkBend, TrunkLength, T1, Phase, Index, Column.Num()) * (T1 - T0);
			Strand->SetStartAndEnd(Transform.InverseTransformPosition(P0), Transform.InverseTransformVectorNoScale(S0),
				Transform.InverseTransformPosition(P1), Transform.InverseTransformVectorNoScale(S1), false);
			const float StrandSlim = (WoodMaterial != nullptr ? 0.8f : 1.0f) * (bVeinStrands ? 0.4f : 1.0f);
			Strand->SetStartScale(FVector2D(FMath::Lerp(2.4f, 1.3f, (T0 - TrunkMerge) / (1.0f - TrunkMerge)) * StrandSlim), false);
			Strand->SetEndScale(FVector2D(FMath::Lerp(2.4f, 1.3f, (T1 - TrunkMerge) / (1.0f - TrunkMerge)) * StrandSlim), false);
			Strand->SetStartRoll(A0 + Piece * 2.0f, false);
			Strand->SetEndRoll(A0 + Piece * 2.0f + 2.0f, false);
			Strand->UpdateMesh();
		}
	}

	// The dragon of root wood moves on its own free spine: the snake it grew from is gone
	if (bDragon && !SpinePieces.IsEmpty() && Spine.Num() >= 3)
	{
		for (TArray<TObjectPtr<USplineMeshComponent>>* Vines : { &Column, &HookNeck })
		{
			for (USplineMeshComponent* Vine : *Vines)
			{
				if (Vine->IsVisible())
				{
					Vine->SetVisibility(false);
				}
			}
		}
		LaySpine(Height, NeckSlim);
	}

	// Crown of stalks: they fan up and out of the top, each ending in its head
	for (int32 Index = 0; Index < (bFist ? 0 : CrownStalks.Num()); ++Index)
	{
		const float Angle = Index * 2.0f * UE_PI / CrownStalks.Num() + 0.4f;
		const FVector Out = U * FMath::Cos(Angle) + V * FMath::Sin(Angle);
		// Aiming, the stalks draw together into a bundle towards the target like the fingers of the hand; the one whose turn it
		// is draws back while it charges and snaps forward with its shot
		const float Fan = FMath::Lerp(bHook ? 0.45f : 0.65f, 0.1f, AimBlend);
		// The hanging head of a question-mark tower fans its stalks ahead and upwards, never into the ground
		const FVector Lift = bHook ? FVector::UpVector * 0.15f * (1.0f - AimBlend) : FVector::ZeroVector;
		const FVector Direction = (Axis * 0.75f + Out * Fan + Lift + Out * 0.06f * FMath::Sin(Time * 1.3f + Index)).GetSafeNormal();
		const float Pull = StalkCharges.IsValidIndex(Index) ? StalkKicks[Index] * 0.2f - StalkCharges[Index] * 0.15f : 0.0f;
		// Short fingers (Milchstern, Hainschoessling) still make a crown here; the stalks start down among the vines, whose thin ends
		// would leave the crown floating
		const float Length = FMath::Max(Plant->GetLook(bShadow)->FingerLength, 30.0f) * 1.3f * Bloom * (1.0f + Pull);
		const FVector End = Crown + Direction * Length;
		const FVector Foot = Crown - Axis * 24.0f * Bloom + Out * 7.0f * Bloom;
		USplineMeshComponent* Stalk = CrownStalks[Index];
		Stalk->SetStartAndEnd(Transform.InverseTransformPosition(Foot), Transform.InverseTransformVectorNoScale(Axis * Length),
			Transform.InverseTransformPosition(End), Transform.InverseTransformVectorNoScale(Direction * Length), false);
		Stalk->SetStartScale(FVector2D(Plant->GetLook(bShadow)->FingerThickness * 1.8f), false);
		Stalk->SetEndScale(FVector2D(Plant->GetLook(bShadow)->FingerThickness * 1.4f), false);
		Stalk->UpdateMesh();
		if (StalkTips.IsValidIndex(Index))
		{
			StalkTips[Index] = End;
			StalkDirections[Index] = Direction;
		}
		if (CrownPieces.IsValidIndex(Index))
		{
			// The head swells while it charges; after its shot it is gone and grows again
			const float Regrown = StalkRegrow.IsValidIndex(Index) ? FMath::SmoothStep(0.0f, 1.0f, StalkRegrow[Index]) : 1.0f;
			const float Swell = StalkCharges.IsValidIndex(Index) ? 1.0f + 0.35f * StalkCharges[Index] : 1.0f;
			CrownPieces[Index]->SetWorldLocationAndRotation(End, FRotationMatrix::MakeFromZ(Direction).Rotator());
			CrownPieces[Index]->SetWorldScale3D(FVector(FMath::Max(Plant->GetLook(bShadow)->TipSize * 1.6f / 10.0f * Bloom * Regrown * Swell, 0.001f)));
		}
	}

	if (bFist)
	{
		UpdateFist(Crown, Axis, U, V, Bloom, Time);
	}

	// The blossoms of the shadow looks have no stem of their own: they sit down on the ends of the vines
	const float Seat = Plant->GetLook(bShadow) != Plant ? 16.0f * Bloom : 0.0f;
	// The big rose of the Rußrose on top, beating with its heart
	if (Plant->bVineArm && CrownPieces.Num() == 1)
	{
		const float Beat = 1.0f + 0.06f * FMath::Square(FMath::Sin(Time * 3.0f));
		CrownPieces[0]->SetWorldLocationAndRotation(Crown - Axis * (6.0f + Seat), FRotationMatrix::MakeFromZ(Axis).Rotator());
		CrownPieces[0]->SetWorldScale3D(FVector(Plant->GetLook(bShadow)->ShoulderRoseSize * 1.6f / 10.0f * Bloom * Beat));
	}
	if (CrownCore != nullptr)
	{
		CrownCore->SetWorldLocationAndRotation(Crown - Axis * 3.0f, FRotationMatrix::MakeFromZ(Axis).Rotator());
		CrownCore->SetWorldScale3D(FVector(FMath::Max(Plant->GetLook(bShadow)->CoreLength * 1.8f / 10.0f * Bloom, 0.001f)));
	}
	// Crown of petals: the rose stands open on top, breathing, the inner ring half shut; aiming it closes round the hole it fires
	// from like the hand; the poppy of a Mohnmörser stays a shut bud that bursts open at each throw
	else if (CrownStalks.IsEmpty())
	{
		const float Open = Plant->bMortar ? FMath::Lerp(0.15f, 1.0f, FMath::Sqrt(BudOpen)) : FMath::Lerp(1.0f, 0.55f, AimBlend);
		for (int32 Index = 0; Index < CrownPieces.Num(); ++Index)
		{
			const bool bInner = Index < Plant->GetLook(bShadow)->InnerPetals;
			const int32 Count = bInner ? Plant->GetLook(bShadow)->InnerPetals : Plant->GetLook(bShadow)->OuterPetals;
			const int32 InRing = bInner ? Index : Index - Plant->GetLook(bShadow)->InnerPetals;
			const float Angle = 2.0f * UE_PI * (InRing + (bInner ? 0.0f : 0.5f)) / FMath::Max(Count, 1);
			const float Size = Plant->GetLook(bShadow)->PetalSize * 1.8f * (bInner ? 0.72f : 1.0f);
			const float Lean = FMath::DegreesToRadians((bInner ? 15.0f : Plant->GetLook(bShadow)->RoseOpenAngle * 0.8f) * Open + 4.0f * FMath::Sin(Time * 1.5f + Index));
			const FVector Out = U * FMath::Cos(Angle) + V * FMath::Sin(Angle);
			const FVector Up = (Axis * FMath::Cos(Lean) + Out * FMath::Sin(Lean)).GetSafeNormal();
			const FVector Outside = (Out - Up * FVector::DotProduct(Out, Up)).GetSafeNormal();
			const FVector Foot = Crown - Axis * Seat + Out * (bInner ? 6.0f : 11.0f) * Bloom;
			CrownPieces[Index]->SetWorldLocationAndRotation(Foot, FRotationMatrix::MakeFromXZ(Outside, Up).Rotator());
			CrownPieces[Index]->SetWorldScale3D(FVector(Size / 10.0f * Bloom));
		}
	}
}

void AVaelPlantTower::CallUp(float Seconds)
{
	if (bWithering)
	{
		return;
	}
	// A call while it already stands giant grows the veil of a Mondtraufe pair one step more
	CallStacks = CallLeft > 0.0f ? FMath::Min(CallStacks + 1, 3) : 1;
	// The pair grows up together, and the call keeps it standing at least that long
	CallLeft = FMath::Max(CallLeft, Seconds);
	LifeLeft = FMath::Max(LifeLeft, Seconds);
	if (AVaelPlantTower* Other = Partner.Get())
	{
		Other->CallLeft = FMath::Max(Other->CallLeft, Seconds);
		Other->LifeLeft = FMath::Max(Other->LifeLeft, Seconds);
	}
	VaelSymbiosis::MuzzlePuff(this, Plant, GetCrown(), bShadow, 2.5f);
}

float AVaelPlantTower::GetVeilScale() const
{
	// Fused it is a little bigger than from the hands; every Turmruf while it stands giant adds a little more
	const AVaelPlantTower* Other = Partner.Get();
	const int32 Stacks = FMath::Max(CallLeft > 0.0f ? CallStacks : 0, Other != nullptr && Other->CallLeft > 0.0f ? Other->CallStacks : 0);
	return FMath::Min(1.2f + 0.12f * Stacks, 1.5f);
}

// ---------------------------------------------------------------- Schlotwinde tower (Boris 2026-11-06)

namespace
{
	constexpr int32 WindVines = 4;
	constexpr int32 WindPieces = 10;
	constexpr int32 WindTrumpetsEach = 2;
	/** Seconds a lash takes, the share winding up, and how many enemies a tower holds at once */
	constexpr float WindLashSeconds = 0.5f;
	constexpr float WindWindUp = 0.3f;
	constexpr int32 WindMaxLassos = 2;
}

bool AVaelPlantTower::IsBindweedTower() const
{
	return Plant != nullptr && Plant->bLasso && (Symbiosis == EVaelSymbiosis::None || Symbiosis == EVaelSymbiosis::Windenzaun);
}

void AVaelPlantTower::BuildBindweedTower()
{
	UStaticMesh* VineMesh = nullptr;
	for (const TSoftObjectPtr<UStaticMesh>& Mesh : Plant->GetLook(bShadow)->FingerMeshes)
	{
		VineMesh = VaelAssets::LoadOptional(Mesh) != nullptr ? VaelAssets::LoadOptional(Mesh) : VineMesh;
	}
	UStaticMesh* TipMesh = VaelAssets::LoadOptional(Plant->GetLook(bShadow)->TipMesh);
	UStaticMesh* TrumpetMesh = VaelAssets::LoadOptional(Plant->GetLook(bShadow)->LeafMesh);
	const auto MakePiece = [this](UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
		Piece->SetMobility(EComponentMobility::Movable);
		Piece->SetStaticMesh(Mesh);
		Piece->SetMaterial(0, Material);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetUsingAbsoluteLocation(true);
		Piece->SetUsingAbsoluteRotation(true);
		Piece->SetUsingAbsoluteScale(true);
		Piece->SetupAttachment(RootComponent);
		Piece->RegisterComponent();
		return Piece;
	};
	for (int32 Vine = 0; Vine < WindVines && VineMesh != nullptr; ++Vine)
	{
		for (int32 Piece = 0; Piece < WindPieces; ++Piece)
		{
			USplineMeshComponent* Stalk = MakeStalk(VineMesh);
			Stalk->SetUsingAbsoluteLocation(true);
			Stalk->SetUsingAbsoluteRotation(true);
			Stalk->SetUsingAbsoluteScale(true);
			Stalk->SetWorldTransform(FTransform::Identity);
			WindTendrils.Add(Stalk);
		}
		if (TipMesh != nullptr)
		{
			WindTips.Add(MakePiece(TipMesh));
		}
		for (int32 Index = 0; Index < WindTrumpetsEach && TrumpetMesh != nullptr; ++Index)
		{
			WindTrumpets.Add(MakePiece(TrumpetMesh));
		}
	}
	WindWhipTime.Init(-1.0f, WindVines);
	WindCooldown.Init(0.0f, WindVines);
	WindWhipDir.Init(FVector::ForwardVector, WindVines);
	WindWhipReach.Init(300.0f, WindVines);
	WindWhipTarget.SetNum(WindVines);
	WindLassos.SetNum(WindVines);
	WindHit.Init(true, WindVines);
	WindBound.Init(true, WindVines);
}

void AVaelPlantTower::UpdateBindweedTower(float DeltaSeconds, bool bActs)
{
	const bool bAlone = IsBindweedTower();
	for (USplineMeshComponent* Stalk : WindTendrils)
	{
		Stalk->SetVisibility(bAlone && Grow > 0.05f);
	}
	for (UStaticMeshComponent* Piece : WindTips)
	{
		Piece->SetVisibility(bAlone && Grow > 0.3f);
	}
	for (UStaticMeshComponent* Piece : WindTrumpets)
	{
		Piece->SetVisibility(bAlone && Grow > 0.5f);
	}
	// Alone it has no crown: the crown stalks only show once it grows together with another tower
	for (USplineMeshComponent* Stalk : CrownStalks)
	{
		Stalk->SetVisibility(!bAlone && Stalk->IsVisible());
	}
	for (UStaticMeshComponent* Piece : CrownPieces)
	{
		Piece->SetVisibility(!bAlone && Piece->IsVisible());
	}
	for (UStaticMeshComponent* Orb : ChargeOrbs)
	{
		Orb->SetVisibility(!bAlone && Orb->IsVisible());
	}
	// Alone, the column is only a thick tangle on the ground; the vines that rise out of it are the tower
	if (bAlone)
	{
		const float Shown0 = FMath::Clamp(Grow, 0.0f, 1.0f);
		for (int32 Index = 0; Index < Column.Num(); ++Index)
		{
			const float A0 = Index * 2.0f * UE_PI / Column.Num() + GetUniqueID() * 0.3f;
			const float A1 = A0 + UE_PI * 1.1f;
			const FVector Start(FMath::Cos(A0) * 30.0f, FMath::Sin(A0) * 30.0f, -8.0f);
			const FVector End(FMath::Cos(A1) * 12.0f, FMath::Sin(A1) * 12.0f, 34.0f * Shown0);
			const FVector Around(-FMath::Sin(A0), FMath::Cos(A0), 0.0f);
			USplineMeshComponent* Tangle = Column[Index];
			Tangle->SetStartAndEnd(Start, Around * 60.0f + FVector(0.0f, 0.0f, 30.0f), End, FVector(0.0f, 0.0f, 50.0f) - Around * 30.0f, false);
			Tangle->SetStartScale(FVector2D(4.5f * Shown0), false);
			Tangle->SetEndScale(FVector2D(3.5f * Shown0), false);
			Tangle->UpdateMesh();
		}
	}
	if (!bAlone || WindTendrils.IsEmpty())
	{
		for (TWeakObjectPtr<AVaelBindweedLasso>& Lasso : WindLassos)
		{
			if (Lasso.IsValid())
			{
				Lasso->Finish(EVaelLassoEnd::Release);
			}
			Lasso = nullptr;
		}
		return;
	}

	AVaelCharacter* Gardener = GetGardener();
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const float Time = GetWorld()->GetTimeSeconds();
	const FVector Base = GetActorLocation();
	const FVector Crown = GetCrown();
	const float Shown = FMath::Clamp(Grow, 0.0f, 1.0f);
	const float Big = 1.0f + 0.4f * Giant;
	if (AVaelVineWall* Fence = Bridge.Get(); Fence != nullptr && bLeads)
	{
		Fence->SetSwell(FMath::Max(Giant, Partner.IsValid() ? Partner->Giant : 0.0f));
	}
	// The vines ARE the tower (Boris 2026-11-06): they rise from a thick tangle on the ground, wind round each other up to its height
	const float Length = Settings->TowerHeight * 1.05f * Big * FMath::Sin(Shown * UE_HALF_PI);
	const float Inner = Plant->WhipReach * 0.95f * Big;
	const float Outer = Plant->LassoRange * Big;

	// Choose what each vine does: close enemies are lashed, those further out caught and pulled in (at most two at once)
	if (bActs && Gardener != nullptr && !AVaelSafeZone::IsSafe(GetWorld(), Base))
	{
		int32 Holding = 0;
		for (const TWeakObjectPtr<AVaelBindweedLasso>& Lasso : WindLassos)
		{
			Holding += Lasso.IsValid() && !Lasso->IsDone() ? 1 : 0;
		}
		const TArray<AActor*> Enemies = AVaelBindweedLasso::FindTargets(Gardener, Base, FVector::ZeroVector, Outer, 180.0f, 8);
		for (AActor* Enemy : Enemies)
		{
			const float Distance = FVector::Dist2D(Enemy->GetActorLocation(), Base);
			bool bTaken = false;
			for (int32 Vine = 0; Vine < WindVines; ++Vine)
			{
				bTaken |= WindWhipTarget[Vine].Get() == Enemy && WindWhipTime[Vine] >= 0.0f;
				bTaken |= WindLassos[Vine].IsValid() && !WindLassos[Vine]->IsDone() && WindLassos[Vine]->GetTarget() == Enemy;
			}
			if (bTaken)
			{
				continue;
			}
			const bool bClose = Distance <= Inner;
			if (!bClose && Holding >= WindMaxLassos)
			{
				continue;
			}
			// The free vine on the side of the enemy
			int32 Best = INDEX_NONE;
			float BestDot = -2.0f;
			const FVector Way = (Enemy->GetActorLocation() - Base).GetSafeNormal2D();
			for (int32 Vine = 0; Vine < WindVines; ++Vine)
			{
				const bool bFree = WindCooldown[Vine] <= 0.0f && WindWhipTime[Vine] < 0.0f && (!WindLassos[Vine].IsValid() || WindLassos[Vine]->IsDone());
				const float Angle = Vine * 2.0f * UE_PI / WindVines + GetUniqueID() * 0.3f;
				const float Dot = FVector::DotProduct(FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f), Way);
				if (bFree && Dot > BestDot)
				{
					Best = Vine;
					BestDot = Dot;
				}
			}
			if (Best == INDEX_NONE)
			{
				break;
			}
			if (bClose)
			{
				WindWhipTime[Best] = 0.0f;
				WindWhipDir[Best] = Way;
				WindWhipReach[Best] = FMath::Clamp(Distance + 60.0f, 160.0f, Inner * 1.1f);
				WindWhipTarget[Best] = Enemy;
				WindHit[Best] = false;
				WindCooldown[Best] = WindLashSeconds + 0.35f;
			}
			else
			{
				FVaelLassoSpec Spec;
				Spec.HoldSeconds = 0.9f;
				Spec.OnEnd = bShadow ? EVaelLassoEnd::Slam : EVaelLassoEnd::Yank;
				Spec.DamagePerSecond = bShadow ? Plant->StrangleDamagePerSecond : 0.0f;
				Spec.DamageGrowth = bShadow ? Plant->StrangleGrowth : 0.0f;
				Spec.Color = bShadow ? Plant->StrangleColor : Plant->PollenColor;
				Spec.bPullToPoint = true;
				Spec.PullPoint = Base + Way * Inner * 0.5f;
				// With a Rankenbrücke the enemy is flung against the fence, on its own side
				if (Bridge.IsValid() && Partner.IsValid())
				{
					const FVector Other = Partner->GetActorLocation();
					const FVector Line = Other - Base;
					const float Along = FMath::Clamp(FVector::DotProduct(Enemy->GetActorLocation() - Base, Line) / FMath::Max(Line.SizeSquared(), 1.0f), 0.15f, 0.85f);
					const FVector OnLine = Base + Line * Along;
					Spec.PullPoint = OnLine + (Enemy->GetActorLocation() - OnLine).GetSafeNormal2D() * 55.0f;
				}
				const UVaelFloromantComponent* Floromant = Gardener->GetFloromant();
				Spec.Power = Floromant != nullptr ? Floromant->GetPlantPower(Plant) : 1.0f;
				if (AVaelBindweedLasso* Lasso = AVaelBindweedLasso::Throw(Gardener, Plant, Base + FVector(0.0f, 0.0f, Length * 0.8f), Enemy, Spec, bShadow))
				{
					WindLassos[Best] = Lasso;
					WindBound[Best] = false;
					WindCooldown[Best] = 1.2f;
					++Holding;
					VaelSymbiosis::MuzzlePuff(this, Plant, Crown, bShadow, 1.2f);
				}
			}
		}
	}

	// Each vine: rising from the top of the column, curving in so the tips stop short of each other; lashing it winds back and
	// sweeps across its enemy in a wide flat bow; throwing a lasso it reaches out after it
	const int32 TrumpetsEach = WindTrumpets.Num() / FMath::Max(WindVines, 1);
	for (int32 Vine = 0; Vine < WindVines; ++Vine)
	{
		WindCooldown[Vine] = FMath::Max(0.0f, WindCooldown[Vine] - DeltaSeconds);
		const float Angle = Vine * 2.0f * UE_PI / WindVines + GetUniqueID() * 0.3f;
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
		const FVector Around(-Out.Y, Out.X, 0.0f);
		const FVector Root = Base + Out * 16.0f + FVector(0.0f, 0.0f, 22.0f);

		// The lash
		float Lash = 0.0f;
		float StrikeTime = -1.0f;
		if (WindWhipTime[Vine] >= 0.0f)
		{
			const float Before = WindWhipTime[Vine] / WindLashSeconds;
			WindWhipTime[Vine] += DeltaSeconds;
			StrikeTime = WindWhipTime[Vine] / WindLashSeconds;
			const float HitAt = WindWindUp + 0.45f * (1.0f - WindWindUp);
			if (!WindHit[Vine] && StrikeTime >= HitAt)
			{
				WindHit[Vine] = true;
				// It strikes its enemy and whoever stands close to it
				FVaelSpellHit Hit;
				const UVaelFloromantComponent* Floromant = Gardener != nullptr ? Gardener->GetFloromant() : nullptr;
				Hit.Damage = Plant->WhipDamage * (Floromant != nullptr ? Floromant->GetPlantPower(Plant) : 1.0f);
				Hit.Element = EVaelElement::Earth;
				Hit.Knockback = Plant->WhipKnockback * 0.4f;
				Hit.StunDuration = Plant->WhipStun;
				const FVector Strike = Base + WindWhipDir[Vine] * WindWhipReach[Vine] * 0.8f;
				for (AActor* Struck : AVaelBindweedLasso::FindTargets(Gardener, Strike, FVector::ZeroVector, 160.0f, 180.0f, 4))
				{
					// Caught in the Rankenbrücke it takes half again as much
					const AVaelVineWall* Fence = Bridge.Get();
					FVaelSpellHit StruckHit = Hit;
					StruckHit.Damage *= Fence != nullptr && Fence->IsEntangled(Struck) ? 1.5f : 1.0f;
					UVaelCombatStatics::ApplySpellHit(Gardener, Struck, StruckHit, (Struck->GetActorLocation() - Base).GetSafeNormal2D());
					VaelSymbiosis::MuzzlePuff(this, Plant, Struck->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f), bShadow, 1.4f);
				}
			}
			if (StrikeTime >= 1.0f)
			{
				WindWhipTime[Vine] = -1.0f;
				StrikeTime = -1.0f;
			}
			(void)Before;
		}
		if (StrikeTime >= 0.0f)
		{
			const float X = StrikeTime >= WindWindUp ? (StrikeTime - WindWindUp) / (1.0f - WindWindUp) : 0.0f;
			Lash = StrikeTime < WindWindUp ? 0.4f * StrikeTime / WindWindUp : FMath::Max(0.4f * (1.0f - X), FMath::Sin(UE_PI * X));
		}
		const FVector Aim = WindWhipDir[Vine];
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Aim).GetSafeNormal();
		const float StartSide = Vine % 2 == 0 ? 1.0f : -1.0f;
		const FVector Diagonal = (Side * StartSide + FVector::UpVector * 0.35f).GetSafeNormal();
		const FVector BackHigh = (Diagonal * 0.6f - Aim * 0.5f + FVector::UpVector * 0.7f).GetSafeNormal();
		const float Arc = FMath::DegreesToRadians(Plant->WhipArcDegrees * 0.8f);
		const auto StrokeAt = [&](float Share)
		{
			const float A = Arc * FMath::Cos(UE_PI * Share);
			return (Aim * FMath::Cos(A) + Diagonal * FMath::Sin(A) - FVector::UpVector * 0.25f).GetSafeNormal();
		};
		const auto StrokeDirection = [&](float P)
		{
			P = FMath::Clamp(P, 0.0f, 1.0f);
			if (P < WindWindUp)
			{
				return FMath::Lerp(StrokeAt(0.0f), BackHigh, FMath::SmoothStep(0.0f, 1.0f, P / WindWindUp)).GetSafeNormal();
			}
			const float X = (P - WindWindUp) / (1.0f - WindWindUp);
			return FMath::Lerp(BackHigh, StrokeAt(X * X * (3.0f - 2.0f * X)), FMath::SmoothStep(0.0f, 0.3f, X)).GetSafeNormal();
		};
		const float Reach = FMath::Lerp(Length, WindWhipReach[Vine], FMath::Clamp(Lash, 0.0f, 1.0f));
		// Pulled in against the Rankenbrücke: tied to it a while, so it fills with enemies for the vines to lash
		if (AVaelBindweedLasso* Done = WindLassos[Vine].Get(); Done != nullptr && Done->IsDone() && !WindBound[Vine])
		{
			WindBound[Vine] = true;
			if (AVaelVineWall* Fence = Bridge.Get())
			{
				Fence->Bind(Done->GetTarget(), 2.5f);
			}
		}
		AVaelBindweedLasso* Lasso = WindLassos[Vine].Get();
		const bool bThrowing = Lasso != nullptr && !Lasso->IsDone();

		const auto PointAt = [&](float S)
		{
			// At rest: the vines wind round each other up into the tower, the tips bending in at the top and stopping a hand short
			// of each other; slowly the whole tower turns and the tips dance
			const float Spin = Angle + S * 1.3f * 2.0f * UE_PI + Time * 0.25f;
			const float Radius = FMath::Lerp(16.0f, 9.0f, S) + 6.0f * FMath::Sin(S * UE_PI);
			const FVector Ring(FMath::Cos(Spin), FMath::Sin(Spin), 0.0f);
			FVector Point = Root + FVector::UpVector * Length * S + Ring * Radius - Out * 16.0f * FMath::Min(S * 4.0f, 1.0f);
			// the top fifth bends in towards the middle
			const float TopBend = FMath::SmoothStep(0.78f, 1.0f, S);
			Point += (Ring * -Radius * 0.6f - FVector::UpVector * Length * 0.05f) * TopBend;
			Point += Around * 9.0f * FMath::Square(S) * FMath::Sin(Time * 1.6f + Vine * 1.7f) + Out * 5.0f * FMath::Square(S) * FMath::Sin(Time * 1.1f + Vine);
			if (bThrowing)
			{
				// Reaching after the lasso, out of which it grows
				const FVector Goal = Lasso->GetTarget() != nullptr ? Lasso->GetTarget()->GetActorLocation() : Root;
				const FVector Toward = Root + (Goal - Root).GetSafeNormal() * Length * 0.6f * S + FVector::UpVector * 30.0f * FMath::Sin(S * UE_PI);
				Point = FMath::Lerp(Point, Toward, 0.85f);
			}
			else if (StrikeTime >= 0.0f)
			{
				FVector Lashed = Root;
				const int32 Steps = 10;
				for (int32 Step = 1; Step <= Steps; ++Step)
				{
					const float Along = S * Step / Steps;
					Lashed += StrokeDirection(StrikeTime - 0.42f * Along) * Reach * S / Steps;
				}
				Point = FMath::Lerp(Point, Lashed, FMath::Min(1.0f, Lash * 2.2f));
			}
			return Point;
		};
		if (bThrowing)
		{
			Lasso->SetStart(PointAt(1.0f));
		}

		const float Thickness = Plant->TendrilThickness * Plant->TendrilBulk * (1.0f + 0.6f * Lash) * Shown * Big;
		for (int32 Piece = 0; Piece < WindPieces; ++Piece)
		{
			USplineMeshComponent* Stalk = WindTendrils[Vine * WindPieces + Piece];
			const float A = Piece / static_cast<float>(WindPieces) * Shown;
			const float B = (Piece + 1) / static_cast<float>(WindPieces) * Shown;
			const FVector P0 = PointAt(A);
			const FVector P1 = PointAt(B);
			const float Span = FVector::Dist(P0, P1);
			// The points are in world space; the pieces follow the tower, so into their own space
			const FTransform& Local = Stalk->GetComponentTransform();
			Stalk->SetStartAndEnd(Local.InverseTransformPosition(P0), Local.InverseTransformVectorNoScale((PointAt(A + 0.02f) - PointAt(FMath::Max(A - 0.02f, 0.0f))).GetSafeNormal() * Span),
				Local.InverseTransformPosition(P1), Local.InverseTransformVectorNoScale((PointAt(B + 0.02f) - PointAt(B - 0.02f)).GetSafeNormal() * Span), false);
			Stalk->SetStartScale(FVector2D(Thickness * FMath::Lerp(1.3f, 0.6f, A)), false);
			Stalk->SetEndScale(FVector2D(Thickness * FMath::Lerp(1.3f, 0.6f, B)), false);
			Stalk->SetStartRoll(Piece * 1.3f + Vine, false);
			Stalk->SetEndRoll(Piece * 1.3f + Vine + 1.1f, false);
			Stalk->UpdateMesh();
		}
		if (WindTips.IsValidIndex(Vine))
		{
			const FVector Tip = PointAt(Shown);
			WindTips[Vine]->SetWorldLocationAndRotation(Tip, FRotationMatrix::MakeFromZ((Tip - PointAt(Shown * 0.9f)).GetSafeNormal()).Rotator());
			WindTips[Vine]->SetWorldScale3D(FVector(Plant->GetLook(bShadow)->TipSize / 10.0f * 1.4f * Shown * Big));
		}
		for (int32 Index = 0; Index < TrumpetsEach; ++Index)
		{
			const float S = Shown * (0.3f + 0.4f * Index);
			const FVector Here = PointAt(S);
			const FVector Mouth = (Out + FVector::UpVector * 0.4f + (Index % 2 == 0 ? Around : -Around) * 0.5f).GetSafeNormal();
			UStaticMeshComponent* Trumpet = WindTrumpets[Vine * TrumpetsEach + Index];
			Trumpet->SetWorldLocationAndRotation(Here, FRotationMatrix::MakeFromZ(Mouth).Rotator());
			Trumpet->SetWorldScale3D(FVector(1.5f * Shown * Big));
		}
	}
}

// --- Plant dragon ---------------------------------------------------------------------------------------------------------

namespace
{
	/** One vine of the dragon head in its own frame (cm at full size; X ahead, Y right, Z up, the crown of the snake at 0):
	 *  from A to B with their tangents, thick to thin; jaw vines sit in the jaw; mirrored ones come in pairs. Each is laid as a
	 *  bundle of a thick strand and thinner ones tangled round it, so the head is a dense mass of roots */
	struct FDragonVine
	{
		FVector A, TA, B, TB;
		float S0, S1;
		bool bJaw;
		bool bMirror;
	};

	const FDragonVine DragonVineTable[] =
	{
		// Skull: a heavy, round mass; ridge, the mass at the back, brows, the heavy ridge over the sunken eyes, cheeks, upper lip,
		// blunt nostrils
		{ FVector(-18, 0, 22), FVector(70, 0, 30), FVector(72, 0, 6), FVector(45, 0, -35), 2.8f, 1.6f, false, false },
		{ FVector(-24, 0, 8), FVector(10, 0, 40), FVector(-2, 0, 30), FVector(40, 0, 10), 3.2f, 2.4f, false, false },
		{ FVector(-22, 14, 6), FVector(10, 10, 30), FVector(2, 18, 24), FVector(40, 0, 0), 2.8f, 2.0f, false, true },
		{ FVector(-14, 12, 20), FVector(55, 6, 30), FVector(58, 9, 9), FVector(45, -4, -30), 2.5f, 1.5f, false, true },
		{ FVector(6, 14, 24), FVector(30, 10, 16), FVector(42, 17, 15), FVector(20, 3, -12), 2.6f, 1.4f, false, true },
		{ FVector(-14, 20, 2), FVector(55, 4, 0), FVector(68, 11, -2), FVector(55, -10, -4), 2.6f, 1.5f, false, true },
		{ FVector(2, 17, -8), FVector(55, 0, 0), FVector(76, 6, -4), FVector(35, -6, 4), 2.0f, 1.2f, false, true },
		{ FVector(62, 6, 8), FVector(18, 8, 8), FVector(74, 10, -3), FVector(0, 0, -18), 1.6f, 1.0f, false, true },
		// Lower jaw, deep and heavy: jaw line, chin, the inside
		{ FVector(-10, 18, -10), FVector(50, -2, -15), FVector(66, 7, -16), FVector(45, -8, 5), 2.6f, 1.4f, true, true },
		{ FVector(4, 0, -24), FVector(55, 0, -6), FVector(62, 0, -18), FVector(35, 0, 6), 2.4f, 1.4f, true, false },
		{ FVector(0, 11, -17), FVector(55, -2, 0), FVector(58, 5, -12), FVector(35, -4, 0), 1.8f, 1.1f, true, true },
		// Short horns of twisted root swept back, and roots hanging off the chin and jaw
		{ FVector(-10, 10, 24), FVector(-25, 8, 30), FVector(-38, 20, 40), FVector(-20, 4, -15), 2.0f, 0.6f, false, true },
		{ FVector(-16, 6, 18), FVector(-30, 4, 15), FVector(-34, 12, 30), FVector(-6, 4, 24), 1.6f, 0.5f, false, true },
		{ FVector(10, 6, -24), FVector(0, 2, -25), FVector(4, 9, -46), FVector(-6, 0, -20), 1.4f, 0.3f, true, true },
		{ FVector(30, 4, -22), FVector(0, 0, -20), FVector(32, 6, -40), FVector(0, 0, -20), 1.2f, 0.25f, true, true },
	};

	/** Strands per vine (the first thick, the others thinner and tangled round it) */
	constexpr int32 DragonStrands = 3;

	/** Hinge of the jaw and how far it opens */
	const FVector DragonJawHinge(-6.0f, 0.0f, -6.0f);
	constexpr float DragonJawDegrees = 38.0f;

	/** Size of the head against a 2 m tower */
	constexpr float DragonHeadScale = 0.62f;
	// Sumpfdrache: a great head lurking in the swamp like a crocodile, only its top out of the mud (Boris 2026-12-19)
	constexpr float SwampHeadScale = 1.8f;
	// Where the mud stands on the head, in the head's own units above its middle
	constexpr float SwampWaterline = 20.0f;
	constexpr int32 SwampRings = 5;
	constexpr int32 SwampRingPieces = 8;
	constexpr int32 SwampStringCount = 10;

	/** Long thorn teeth on each side of the upper and lower jaw, and the front teeth */
	constexpr int32 DragonTeethPerSide = 9;

	/** Root fibres sticking out of the skull all over, thistles grown into the tangle, root tufts along the neck */
	constexpr int32 DragonFibres = 46;
	constexpr int32 DragonSkullThistles = 6;
	constexpr int32 DragonNeckTufts = 10;
	constexpr int32 DragonNeckThistles = 3;

	/** Sparks that run up the snake while the head grows */
	constexpr int32 DragonSurgeOrbs = 8;

	/** Roots of the sunk partner winding up the neck, and the pieces each is laid in */
	constexpr int32 DragonPartnerRoots = 5;
	constexpr int32 DragonPartnerPieces = 8;

	/** Side shoots branching off each of those roots */
	constexpr int32 DragonPartnerSpurs = 3;

	/** Cloud cards of the steam jet, how many are born per second, how long one lives, how fast it leaves the jaws (cm/s, against
	 *  a 2 m tower), its size at birth and at the end, how dense it is; the eyes and sparks of the steam dragon */
	constexpr int32 DragonJetCards = 72;
	/** Dampfdrache: steam holes on the neck, on the spines and on the head, and the cards that well out of them */
	// Small openings in rows like the sole of an iron (Boris 2026-12-18): along every spine and over the horns of the head
	constexpr int32 SteamSpineVents = 4;
	constexpr int32 SteamHeadVents = 12;
	constexpr int32 SteamVentCards = 1000;
	constexpr float SteamVentLife = 0.55f;
	constexpr float DragonJetRate = 60.0f;
	constexpr float DragonJetLife = 1.1f;
	constexpr float DragonJetSpeed = 1500.0f;
	constexpr float DragonJetBirthSize = 40.0f;
	constexpr float DragonJetEndSize = 230.0f;
	constexpr float DragonJetSolid = 0.95f;
	const FLinearColor DragonSteamEyes(0.35f, 0.9f, 1.0f);
	const FLinearColor DragonThunderLight(0.6f, 0.8f, 1.0f);
	const FLinearColor DragonSunLight(1.0f, 0.85f, 0.4f);
	const FLinearColor DragonWindLight(0.75f, 1.0f, 0.6f);
	const FLinearColor DragonFloodLight(0.3f, 0.6f, 1.0f);

	/** Frostdrache: patches of frost film it keeps on the ground at once, and stones of ice in each */
	constexpr int32 FrostPatchCount = 24;
	constexpr int32 FrostPatchStoneCount = 3;

	/** Blades in each wing of the storm dragon */
	constexpr int32 DragonWingFeathers = 8;

	/** Blades along the arm of each wing in each of the two inner rows */
	constexpr int32 DragonWingInner = 10;

	/** Wooden ribs in the inner wing */
	constexpr int32 DragonWingInnerRibs = 4;

	/** Ribs of root strands in each wing (the blades span the gaps between them, two in each) */
	constexpr int32 DragonWingRibs = 5;

	FVector DragonHermite(const FVector& P0, const FVector& T0, const FVector& P1, const FVector& T1, float T)
	{
		const float T2 = T * T;
		const float T3 = T2 * T;
		return P0 * (2.0f * T3 - 3.0f * T2 + 1.0f) + T0 * (T3 - 2.0f * T2 + T) + P1 * (3.0f * T2 - 2.0f * T3) + T1 * (T3 - T2);
	}

	/** Lays a spline piece once, in the frame of its parent */
	void LayPiece(USplineMeshComponent* Piece, const FVector& A, const FVector& TA, const FVector& B, const FVector& TB, float S0, float S1, float Roll)
	{
		Piece->SetStartAndEnd(A, TA, B, TB, false);
		Piece->SetStartScale(FVector2D(S0), false);
		Piece->SetEndScale(FVector2D(S1), false);
		Piece->SetStartRoll(Roll, false);
		Piece->SetEndRoll(Roll + 2.0f, false);
		Piece->UpdateMesh();
	}
}

FVector AVaelPlantTower::GetSpinePoint(float U) const
{
	const int32 Count = Spine.Num();
	if (Count < 2)
	{
		return GetActorLocation();
	}
	const float At = FMath::Clamp(U, 0.0f, 1.0f) * (Count - 1);
	const int32 K = FMath::Min(FMath::FloorToInt(At), Count - 2);
	const float F = At - K;
	// Catmull-Rom through the joints
	const FVector P0 = Spine[FMath::Max(K - 1, 0)];
	const FVector P1 = Spine[K];
	const FVector P2 = Spine[K + 1];
	const FVector P3 = Spine[FMath::Min(K + 2, Count - 1)];
	const float F2 = F * F;
	const float F3 = F2 * F;
	return 0.5f * ((2.0f * P1) + (P2 - P0) * F + (2.0f * P0 - 5.0f * P1 + 4.0f * P2 - P3) * F2 + (3.0f * P1 - P0 - 3.0f * P2 + P3) * F3);
}

FVector AVaelPlantTower::GetHookCurve(float T) const
{
	// The dragon's body is its free spine (0 at the roots, 3 at the head, as the question mark it grew from)
	if (bDragon && bNeckPlaced && Spine.Num() >= 2)
	{
		return GetSpinePoint(T / 3.0f);
	}
	const int32 Piece = FMath::Clamp(FMath::FloorToInt(T), 0, 2);
	const float Along = FMath::Clamp(T - Piece, 0.0f, 1.0f);
	return DragonHermite(HookPoints[Piece], HookTangents[Piece], HookPoints[Piece + 1], HookTangents[Piece + 1], Along);
}

USplineMeshComponent* AVaelPlantTower::AddWoodStrand(USceneComponent* Parent)
{
	const UVaelFloromantSettings* StrandSettings = UVaelFloromantSettings::Get();
	UStaticMesh* StrandMesh = StrandSettings->DragonStrandMeshes.IsEmpty() ? nullptr : VaelAssets::LoadOptional(StrandSettings->DragonStrandMeshes[0]);
	if (StrandMesh == nullptr || WoodMaterial == nullptr || Parent == nullptr)
	{
		return nullptr;
	}
	USplineMeshComponent* Strand = NewObject<USplineMeshComponent>(this);
	Strand->SetMobility(EComponentMobility::Movable);
	Strand->SetForwardAxis(ESplineMeshAxis::Z, false);
	Strand->SetStaticMesh(StrandMesh);
	Strand->SetMaterial(0, WoodMaterial);
	Strand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Strand->SetCanEverAffectNavigation(false);
	Strand->SetupAttachment(Parent);
	Strand->RegisterComponent();
	return Strand;
}

void AVaelPlantTower::LayStrand(USplineMeshComponent* Strand, const FVector& A, const FVector& TangentA, const FVector& B, const FVector& TangentB, const FVector2D& ScaleA, const FVector2D& ScaleB, const FVector& UpDir)
{
	if (Strand == nullptr)
	{
		return;
	}
	if (!UpDir.IsNearlyZero())
	{
		Strand->SetSplineUpDir(UpDir, false);
	}
	Strand->SetStartAndEnd(A, TangentA, B, TangentB, false);
	Strand->SetStartScale(ScaleA, false);
	Strand->SetEndScale(ScaleB, false);
	Strand->UpdateMesh();
}

void AVaelPlantTower::BuildDragon()
{
	if (bDragon)
	{
		return;
	}
	bDragon = true;
	DragonGrow = 0.0f;
	FRandomStream Random(GetUniqueID() * 7 + 13);

	HeadFrame = NewObject<USceneComponent>(this);
	HeadFrame->SetupAttachment(RootComponent);
	HeadFrame->SetUsingAbsoluteLocation(true);
	HeadFrame->SetUsingAbsoluteRotation(true);
	HeadFrame->SetUsingAbsoluteScale(true);
	HeadFrame->RegisterComponent();
	HeadFrame->SetVisibility(false, true);

	JawFrame = NewObject<USceneComponent>(this);
	JawFrame->SetupAttachment(HeadFrame);
	JawFrame->RegisterComponent();
	JawFrame->SetRelativeLocation(DragonJawHinge);

	UMaterialInterface* PieceMaterial = Material;
	auto MakePiece = [this, PieceMaterial](UStaticMesh* Mesh, USceneComponent* Parent)
	{
		USplineMeshComponent* Piece = NewObject<USplineMeshComponent>(this);
		Piece->SetMobility(EComponentMobility::Movable);
		Piece->SetForwardAxis(ESplineMeshAxis::Z, false);
		Piece->SetStaticMesh(Mesh);
		Piece->SetMaterial(0, PieceMaterial);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetupAttachment(Parent);
		Piece->RegisterComponent();
		DragonVines.Add(Piece);
		return Piece;
	};
	UStaticMesh* TipMesh = VaelAssets::LoadOptional(Plant->GetLook(bShadow)->TipMesh);
	auto MakeHead = [this, TipMesh, PieceMaterial](USceneComponent* Parent)
	{
		UStaticMeshComponent* Head = NewObject<UStaticMeshComponent>(this);
		Head->SetMobility(EComponentMobility::Movable);
		Head->SetStaticMesh(TipMesh);
		Head->SetMaterial(0, PieceMaterial);
		Head->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Head->SetCanEverAffectNavigation(false);
		Head->SetupAttachment(Parent);
		Head->RegisterComponent();
		DragonHeads.Add(Head);
		return Head;
	};

	// The shared root wood (Boris 2026-11-19): every dragon has the same woody skull, jaw and neck; the body plant colours its
	// veins, the partner adds its colour to them, and the plants adorn it with their organs and leaves
	const UVaelFloromantSettings* WoodSettings = UVaelFloromantSettings::Get();
	UStaticMesh* SkullMesh = VaelAssets::LoadOptional(WoodSettings->DragonSkullMesh);
	UStaticMesh* JawMesh = VaelAssets::LoadOptional(WoodSettings->DragonJawMesh);
	if (UMaterialInterface* Wood = VaelAssets::LoadOptional(WoodSettings->DragonWoodMaterial))
	{
		WoodMaterial = UMaterialInstanceDynamic::Create(Wood, this);
		WoodMaterial->SetScalarParameterValue(TEXT("Schatten"), bShadow ? 1.0f : 0.0f);
		WoodMaterial->SetVectorParameterValue(TEXT("Leuchtfarbe"), VaelSymbiosis::GetPlantColor(Plant, bShadow));
		if (DragonPartner != nullptr)
		{
			WoodMaterial->SetVectorParameterValue(TEXT("Akzentfarbe"), VaelSymbiosis::GetPlantColor(DragonPartner, bShadow));
			WoodMaterial->SetScalarParameterValue(TEXT("Akzentanteil"), 0.6f);
		}
		// The wood leans towards the dragon's element (Boris 2026-12-18), still wood, so one sees at a glance what it is:
		// the fire dragon: charred wood like the Glutrinde, embers smouldering in its cracks
		if (Symbiosis == EVaelSymbiosis::Glutbusch && !bEarthDragon && !bShadow)
		{
			// The old pine bark, charred: black-brown wood, grey ash on the ridges, no moss, embers deep in the grooves only
			WoodMaterial->SetVectorParameterValue(TEXT("Rindenton"), FLinearColor(0.2f, 0.16f, 0.14f));
			WoodMaterial->SetScalarParameterValue(TEXT("Moos"), 0.0f);
			WoodMaterial->SetScalarParameterValue(TEXT("Asche"), 1.0f);
			WoodMaterial->SetScalarParameterValue(TEXT("Glutrisse"), 6.0f);
			WoodMaterial->SetScalarParameterValue(TEXT("Glutschwelle"), 0.5f);
			WoodMaterial->SetVectorParameterValue(TEXT("Glutfarbe"), FLinearColor(1.0f, 0.22f, 0.03f));
		}
		// The pitch dragon: wood soaked black in tar, glossy, the glow of the resin deep in its grooves
		if (bPitchDragon && !bShadow)
		{
			WoodMaterial->SetVectorParameterValue(TEXT("Rindenton"), FLinearColor(0.07f, 0.055f, 0.045f));
			WoodMaterial->SetScalarParameterValue(TEXT("Naesse"), 0.85f);
			WoodMaterial->SetScalarParameterValue(TEXT("Moos"), 0.0f);
			WoodMaterial->SetScalarParameterValue(TEXT("Asche"), 0.15f);
			WoodMaterial->SetScalarParameterValue(TEXT("Glutrisse"), 5.0f);
			WoodMaterial->SetScalarParameterValue(TEXT("Glutschwelle"), 0.45f);
			WoodMaterial->SetVectorParameterValue(TEXT("Glutfarbe"), FLinearColor(1.0f, 0.42f, 0.05f));
		}
		// The steam dragon (fire and water): wood boiled in its own steam (Boris 2026-12-19: no white, that is the frost dragon),
		// a deep wet reddish brown like stewed mahogany with a copper sheen, a faint heat glowing deep in its grooves, no moss
		if (bSteamDragon && !bShadow)
		{
			WoodMaterial->SetVectorParameterValue(TEXT("Rindenton"), FLinearColor(0.85f, 0.42f, 0.28f));
			WoodMaterial->SetScalarParameterValue(TEXT("Moos"), 0.0f);
			WoodMaterial->SetScalarParameterValue(TEXT("Naesse"), 0.55f);
			WoodMaterial->SetScalarParameterValue(TEXT("Asche"), 0.6f);
			WoodMaterial->SetVectorParameterValue(TEXT("Aschefarbe"), FLinearColor(1.1f, 0.62f, 0.42f));
			WoodMaterial->SetScalarParameterValue(TEXT("Glutrisse"), 3.0f);
			WoodMaterial->SetScalarParameterValue(TEXT("Glutschwelle"), 0.5f);
			WoodMaterial->SetVectorParameterValue(TEXT("Glutfarbe"), FLinearColor(1.0f, 0.38f, 0.12f));
		}
		// The thunder dragon (fire and wind): storm wood struck by lightning (Boris 2026-12-19), a dark violet-grey,
		// electric violet-white light crackling in its grooves like a charge that cannot get out, no moss
		if (bThunderDragon && !bShadow)
		{
			WoodMaterial->SetVectorParameterValue(TEXT("Rindenton"), FLinearColor(0.5f, 0.32f, 0.95f));
			WoodMaterial->SetScalarParameterValue(TEXT("Moos"), 0.0f);
			WoodMaterial->SetScalarParameterValue(TEXT("Naesse"), 0.2f);
			WoodMaterial->SetScalarParameterValue(TEXT("Glutrisse"), 8.0f);
			WoodMaterial->SetScalarParameterValue(TEXT("Glutschwelle"), 0.5f);
			WoodMaterial->SetVectorParameterValue(TEXT("Glutfarbe"), FLinearColor(0.35f, 0.3f, 1.0f));
		}
		// The storm dragon (wind and wind): wood worn by the wind like driftwood on a cliff (Boris 2026-12-19), a dry sage
		// grey-green, its ridges polished pale and smooth by the gusts, pale lichen clinging in the grooves
		if (bWingDragon && !bShadow)
		{
			WoodMaterial->SetVectorParameterValue(TEXT("Rindenton"), FLinearColor(0.62f, 0.78f, 0.78f));
			WoodMaterial->SetScalarParameterValue(TEXT("Naesse"), 0.0f);
			WoodMaterial->SetVectorParameterValue(TEXT("Moosfarbe"), FLinearColor(0.32f, 0.48f, 0.3f));
			WoodMaterial->SetScalarParameterValue(TEXT("Moos"), 0.3f);
			WoodMaterial->SetScalarParameterValue(TEXT("Moosgrenze"), 0.85f);
			WoodMaterial->SetScalarParameterValue(TEXT("Asche"), 1.0f);
			WoodMaterial->SetVectorParameterValue(TEXT("Aschefarbe"), FLinearColor(0.9f, 1.0f, 0.95f));
		}
		// The pollen dragon (wind and earth): wood bleached by sun and wind like an old fence post, soft moss on its back, gold
		// pollen dust caught in its grooves, glinting faintly
		if (bPollenDragon && !bShadow)
		{
			WoodMaterial->SetVectorParameterValue(TEXT("Rindenton"), FLinearColor(0.85f, 0.8f, 0.72f));
			WoodMaterial->SetScalarParameterValue(TEXT("Naesse"), 0.0f);
			WoodMaterial->SetVectorParameterValue(TEXT("Moosfarbe"), FLinearColor(0.28f, 0.4f, 0.12f));
			WoodMaterial->SetScalarParameterValue(TEXT("Moos"), 0.35f);
			WoodMaterial->SetScalarParameterValue(TEXT("Asche"), 0.8f);
			WoodMaterial->SetVectorParameterValue(TEXT("Aschefarbe"), FLinearColor(0.95f, 0.93f, 0.86f));
			WoodMaterial->SetScalarParameterValue(TEXT("Glutrisse"), 0.0f);
		}
		// The earth dragon: old root wood dug out of the ground (Boris 2026-12-19), a deep umber, loam caked dry and ochre on
		// its ridges, thick dark-green moss on its back like a forest floor
		if (bEarthDragon && !bShadow)
		{
			WoodMaterial->SetVectorParameterValue(TEXT("Rindenton"), FLinearColor(0.55f, 0.45f, 0.42f));
			WoodMaterial->SetScalarParameterValue(TEXT("Naesse"), 0.15f);
			WoodMaterial->SetVectorParameterValue(TEXT("Moosfarbe"), FLinearColor(0.05f, 0.09f, 0.03f));
			WoodMaterial->SetScalarParameterValue(TEXT("Moos"), 0.6f);
			WoodMaterial->SetScalarParameterValue(TEXT("Moosgrenze"), 0.8f);
			WoodMaterial->SetScalarParameterValue(TEXT("Asche"), 1.0f);
			WoodMaterial->SetVectorParameterValue(TEXT("Aschefarbe"), FLinearColor(0.75f, 0.52f, 0.3f));
		}
		// The swamp dragon: soaked root wood out of the bog (Boris 2026-12-19), dark and glossy wet, a slimy green film of
		// algae all over its back, black mud in the grooves
		if (bSwampDragon && !bShadow)
		{
			WoodMaterial->SetVectorParameterValue(TEXT("Rindenton"), FLinearColor(0.42f, 0.42f, 0.34f));
			WoodMaterial->SetScalarParameterValue(TEXT("Naesse"), 1.0f);
			WoodMaterial->SetVectorParameterValue(TEXT("Moosfarbe"), FLinearColor(0.07f, 0.1f, 0.025f));
			WoodMaterial->SetScalarParameterValue(TEXT("Moos"), 1.0f);
			WoodMaterial->SetScalarParameterValue(TEXT("Moosgrenze"), 0.7f);
			WoodMaterial->SetScalarParameterValue(TEXT("Asche"), 0.0f);
		}
		// The frost dragon: wood frozen through, cold grey and pale, rime on every face that looks up, an icy sheen, no moss
		if (bFrostDragon && !bShadow)
		{
			WoodMaterial->SetVectorParameterValue(TEXT("Rindenton"), FLinearColor(0.18f, 0.4f, 0.95f));
			WoodMaterial->SetScalarParameterValue(TEXT("Moos"), 0.0f);
			WoodMaterial->SetScalarParameterValue(TEXT("Reif"), 1.0f);
			WoodMaterial->SetVectorParameterValue(TEXT("Reiffarbe"), FLinearColor(0.62f, 0.82f, 1.0f));
			WoodMaterial->SetScalarParameterValue(TEXT("Naesse"), 0.35f);
			WoodMaterial->SetScalarParameterValue(TEXT("Asche"), 0.5f);
			WoodMaterial->SetVectorParameterValue(TEXT("Aschefarbe"), FLinearColor(0.55f, 0.78f, 1.0f));
		}
		// The water dragon: drowned wood, dark and wet with a sheen, cool grey-brown, slick algae instead of moss
		if (Symbiosis == EVaelSymbiosis::Quellrose && !bEarthDragon && !bFrostDragon && !bShadow)
		{
			WoodMaterial->SetVectorParameterValue(TEXT("Rindenton"), FLinearColor(0.42f, 0.44f, 0.46f));
			WoodMaterial->SetScalarParameterValue(TEXT("Naesse"), 0.85f);
			WoodMaterial->SetVectorParameterValue(TEXT("Moosfarbe"), FLinearColor(0.03f, 0.2f, 0.34f));
			WoodMaterial->SetScalarParameterValue(TEXT("Moos"), 0.8f);
			WoodMaterial->SetScalarParameterValue(TEXT("Moosgrenze"), 0.85f);
			WoodMaterial->SetScalarParameterValue(TEXT("Moos"), 1.0f);
			WoodMaterial->SetScalarParameterValue(TEXT("Schuppen"), 0.6f);
		}
	}
	const bool bWood = WoodMaterial != nullptr && SkullMesh != nullptr && JawMesh != nullptr;
	if (bWood)
	{
		auto MakeWood = [this](UStaticMesh* Mesh, USceneComponent* Parent)
		{
			UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
			Part->SetMobility(EComponentMobility::Movable);
			Part->SetStaticMesh(Mesh);
			Part->SetMaterial(0, WoodMaterial);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetCanEverAffectNavigation(false);
			Part->SetupAttachment(Parent);
			Part->RegisterComponent();
			return Part;
		};
		WoodSkull = MakeWood(SkullMesh, HeadFrame);
		// The jaw mesh has its origin at the hinge, like the jaw frame
		WoodJaw = MakeWood(JawMesh, JawFrame);

		// A crest of scale plates along its back: the tower never had it, the dragon does
		// The spikes are grown of the same root wood as the body, a strand tapering to a point
		if (UStaticMesh* StrandMesh = WoodSettings->DragonStrandMeshes.IsEmpty() ? nullptr : VaelAssets::LoadOptional(WoodSettings->DragonStrandMeshes[0]))
		{
			for (int32 Plate = 0; Plate < 8; ++Plate)
			{
				USplineMeshComponent* Piece = MakeStalk(StrandMesh);
				Piece->SetMaterial(0, WoodMaterial);
				Piece->SetVisibility(false);
				DragonCrest.Add(Piece);
			}
			// The water dragon's back carries soft fins instead of spines (Boris 2026-12-18): the same wood, overgrown with
			// its algae and scaled
			if (bFloodDragon && !bFrostDragon && !bShadow)
			{
				UMaterialInstanceDynamic* FinWood = UMaterialInstanceDynamic::Create(WoodMaterial->Parent, this);
				FinWood->CopyParameterOverrides(WoodMaterial);
				FinWood->SetScalarParameterValue(TEXT("Moos"), 1.6f);
				FinWood->SetScalarParameterValue(TEXT("Moosgrenze"), 0.45f);
				FinWood->SetScalarParameterValue(TEXT("Schuppen"), 0.0f);
				FinWood->SetScalarParameterValue(TEXT("Leuchten"), 1.4f);
				for (USplineMeshComponent* Piece : DragonCrest)
				{
					Piece->SetMaterial(0, FinWood);
				}
				for (int32 Fin = 0; Fin < 6; ++Fin)
				{
					USplineMeshComponent* Piece = MakeStalk(StrandMesh);
					Piece->SetMaterial(0, FinWood);
					Piece->SetVisibility(false);
					SideFins.Add(Piece);
				}
			}
		}

		// The snake itself turns to root wood: its vines become braided strands
		int32 StrandPick = 0;
		for (TArray<TObjectPtr<USplineMeshComponent>>* Vines : { &Column, &HookNeck })
		{
			for (USplineMeshComponent* Vine : *Vines)
			{
				if (UStaticMesh* Strand = VaelAssets::LoadOptional(WoodSettings->DragonStrandMeshes.IsEmpty() ? TSoftObjectPtr<UStaticMesh>() : WoodSettings->DragonStrandMeshes[StrandPick++ % WoodSettings->DragonStrandMeshes.Num()]))
				{
					Vine->SetStaticMesh(Strand);
				}
				Vine->SetMaterial(0, WoodMaterial);
			}
		}

		// The free spine: per vine one strand for each of the five pieces of the body, a thick core, and the roots in the ground
		// (laid each frame by LaySpine; the column and neck of the snake it grew from are hidden then)
		constexpr int32 Segments = 5;
		for (int32 Index = 0; Index < (Column.Num() + 1) * Segments; ++Index)
		{
			// One kind of strand along a whole vine, so its pieces meet seamlessly
			UStaticMesh* Strand = WoodSettings->DragonStrandMeshes.IsEmpty() ? nullptr : VaelAssets::LoadOptional(WoodSettings->DragonStrandMeshes[(Index / Segments) % WoodSettings->DragonStrandMeshes.Num()]);
			USplineMeshComponent* Piece = MakeStalk(Strand);
			Piece->SetMaterial(0, WoodMaterial);
			SpinePieces.Add(Piece);
		}
		for (int32 Index = 0; Index < 7; ++Index)
		{
			UStaticMesh* Strand = WoodSettings->DragonStrandMeshes.IsEmpty() ? nullptr : VaelAssets::LoadOptional(WoodSettings->DragonStrandMeshes[(Index + 1) % WoodSettings->DragonStrandMeshes.Num()]);
			USplineMeshComponent* Root = MakeStalk(Strand);
			Root->SetMaterial(0, WoodMaterial);
			GroundRoots.Add(Root);
		}
		// It bursts out of the earth (UpdateDragonNeck)
		EmergeTime = 0.0f;
		EmergeRumble = 0.0f;
	}

	// The storm dragon is slim: thinner strands in its skull
	const float Slim = bWingDragon ? 0.55f : 1.0f;

	// Skull and jaw: every vine a bundle of tangled strands (only without the root wood)
	int32 Pick = 0;
	for (const FDragonVine& Vine : bWood ? TArrayView<const FDragonVine>() : TArrayView<const FDragonVine>(DragonVineTable))
	{
		for (int32 Mirror = 0; Mirror < (Vine.bMirror ? 2 : 1); ++Mirror)
		{
			const FVector Flip(1.0f, Mirror == 0 ? 1.0f : -1.0f, 1.0f);
			const FVector Shift = Vine.bJaw ? DragonJawHinge : FVector::ZeroVector;
			for (int32 Strand = 0; Strand < DragonStrands; ++Strand)
			{
				const FVector Jitter = Strand == 0 ? FVector::ZeroVector : FVector(Random.FRandRange(-3.0f, 3.0f), Random.FRandRange(-4.0f, 4.0f), Random.FRandRange(-4.0f, 4.0f));
				const FVector Bow = Strand == 0 ? FVector::ZeroVector : Random.GetUnitVector() * 18.0f;
				const float Thin = Strand == 0 ? 1.0f : Random.FRandRange(0.45f, 0.65f);
				USplineMeshComponent* Piece = MakePiece(TowerFirstMesh({ &Plant->GetLook(bShadow)->VineMeshes, &Plant->GetLook(bShadow)->ArmMeshes, &Plant->GetLook(bShadow)->FingerMeshes }, Pick++), Vine.bJaw ? JawFrame.Get() : HeadFrame.Get());
				LayPiece(Piece, Vine.A * Flip - Shift + Jitter, Vine.TA * Flip + Bow, Vine.B * Flip - Shift - Jitter, Vine.TB * Flip - Bow,
					Vine.S0 * Thin * Slim, Vine.S1 * Thin * Slim, Random.FRandRange(0.0f, 6.0f));
			}
		}
	}

	// Long thorn teeth hanging from the upper jaw and standing up from the lower one, the front ones longest (the root wood has
	// its own splinter teeth)
	for (int32 Mirror = 0; Mirror < (bWood ? 0 : 2); ++Mirror)
	{
		const float SideSign = Mirror == 0 ? 1.0f : -1.0f;
		for (int32 Tooth = 0; Tooth < DragonTeethPerSide; ++Tooth)
		{
			const float Along = Tooth / float(DragonTeethPerSide - 1);
			const float Length = FMath::Lerp(7.0f, 13.0f, Along) * Random.FRandRange(0.8f, 1.2f);
			// Upper
			{
				const FVector Root(FMath::Lerp(10.0f, 72.0f, Along), SideSign * FMath::Lerp(15.0f, 5.0f, Along), -6.0f);
				const FVector Tip = Root + FVector(-2.0f, -SideSign * 1.5f, -Length);
				LayPiece(MakePiece(TowerFirstMesh({ &Plant->GetLook(bShadow)->FingerMeshes, &Plant->GetLook(bShadow)->ArmMeshes }, Pick++), HeadFrame), Root, (Tip - Root), Tip, (Tip - Root) + FVector(-3.0f, 0.0f, 0.0f),
					0.75f, 0.06f, Random.FRandRange(0.0f, 6.0f));
			}
			// Lower (in the jaw)
			{
				const FVector Root(FMath::Lerp(8.0f, 62.0f, Along), SideSign * FMath::Lerp(16.0f, 6.0f, Along), -15.0f);
				const FVector Tip = Root + FVector(1.5f, -SideSign * 1.5f, Length * 0.85f);
				LayPiece(MakePiece(TowerFirstMesh({ &Plant->GetLook(bShadow)->FingerMeshes, &Plant->GetLook(bShadow)->ArmMeshes }, Pick++), JawFrame), Root - DragonJawHinge, (Tip - Root), Tip - DragonJawHinge, (Tip - Root) + FVector(3.0f, 0.0f, 0.0f),
					0.7f, 0.06f, Random.FRandRange(0.0f, 6.0f));
			}
		}
	}

	// Root fibres sticking out of the skull all over, bending back, and thistles grown into the tangle
	TArray<FVector> FibreRoots;
	for (int32 Index = 0; Index < DragonFibres; ++Index)
	{
		// A point on the upper half of the skull, roughly an egg round its middle
		FVector Out = Random.GetUnitVector();
		Out.Z = FMath::Abs(Out.Z) * 1.2f - 0.2f;
		Out = Out.GetSafeNormal();
		const FVector Root = FVector(20.0f, 0.0f, 6.0f) + Out * FVector(42.0f, 19.0f, 18.0f);
		const FVector Way = (Out + FVector(-0.5f, 0.0f, 0.15f) + Random.GetUnitVector() * 0.35f).GetSafeNormal();
		const float Length = Random.FRandRange(8.0f, 22.0f);
		const FVector Tip = Root + Way * Length;
		// The root wood brings its own shaggy fibres; the roots are still the places of the thistles
		const float Thin = Random.FRandRange(0.3f, 0.5f);
		const float FibreRoll = Random.FRandRange(0.0f, 6.0f);
		if (!bWood)
		{
			LayPiece(MakePiece(TowerFirstMesh({ &Plant->GetLook(bShadow)->FingerMeshes, &Plant->GetLook(bShadow)->ArmMeshes }, Pick++), HeadFrame), Root, Way * Length, Tip, (Way + FVector(-0.4f, 0.0f, -0.3f)).GetSafeNormal() * Length,
				Thin, 0.05f, FibreRoll);
		}
		FibreRoots.Add(Root + Way * 3.0f);
	}

	// Heads: the throat ring first (placed each frame), then the thistles in the tangle, then those of the neck
	if (TipMesh != nullptr)
	{
		for (int32 Index = 0; Index < DragonDrumHeads; ++Index)
		{
			MakeHead(HeadFrame);
		}
		const float HeadScale = FMath::Max(Plant->GetLook(bShadow)->TipSize * 1.6f / 10.0f, 0.01f);
		for (int32 Index = 0; Index < DragonSkullThistles; ++Index)
		{
			UStaticMeshComponent* Thistle = MakeHead(HeadFrame);
			FVector Root = FibreRoots[(Index * 7 + 3) % FibreRoots.Num()];
			FVector Out = (Root - FVector(20.0f, 0.0f, 6.0f)).GetSafeNormal();
			// On the root wood they grow in an arc over the back of the skull, in the mane, so they don't read as more eyes
			if (bWood)
			{
				const float Around = FMath::Lerp(-1.1f, 1.1f, Index / float(FMath::Max(DragonSkullThistles - 1, 1)));
				Out = FVector(-0.6f, FMath::Sin(Around), FMath::Cos(Around)).GetSafeNormal();
				Root = FVector(-16.0f - 4.0f * (Index % 2), FMath::Sin(Around) * 17.0f, 13.0f + FMath::Cos(Around) * 15.0f);
			}
			Thistle->SetRelativeLocationAndRotation(Root, FRotationMatrix::MakeFromZ(Out).Rotator());
			// The swamp dragon's head stays clean, a crocodile's (Boris 2026-12-19)
			Thistle->SetRelativeScale3D(FVector(bSwampDragon ? 0.001f : HeadScale * 0.6f));
		}
		for (int32 Index = 0; Index < DragonNeckThistles; ++Index)
		{
			UStaticMeshComponent* Thistle = MakeHead(RootComponent);
			Thistle->SetUsingAbsoluteLocation(true);
			Thistle->SetUsingAbsoluteRotation(true);
			Thistle->SetUsingAbsoluteScale(true);
			Thistle->SetVisibility(false);
		}
	}
	DrumRegrow.Init(1.0f, DragonDrumHeads);

	// Feuerdrache (Boris 2026-12-18): short, broad horns of root wood sweeping back, and glowing Glutdistel balls between the
	// spines along its neck
	// Erddrache (Boris 2026-12-18): stones grown into the wood, along the neck between the spines and on the skull, half sunk in
	if (bEarthDragon)
	{
		if (UStaticMesh* Rock = bSwampDragon ? nullptr : VaelAssets::LoadOptional(UVaelFloromantSettings::Get()->DragonStoneMesh))
		{
			const float RockSize = FMath::Max(Rock->GetBounds().SphereRadius * 2.0f, 1.0f);
			auto MakeStone = [this, Rock](USceneComponent* Parent)
			{
				UStaticMeshComponent* Stone = NewObject<UStaticMeshComponent>(this);
				Stone->SetMobility(EComponentMobility::Movable);
				Stone->SetStaticMesh(Rock);
				Stone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Stone->SetCanEverAffectNavigation(false);
				Stone->SetupAttachment(Parent);
				Stone->RegisterComponent();
				return Stone;
			};
			for (int32 Index = 0; Index < 3 * FMath::Max(DragonCrest.Num() - 1, 0); ++Index)
			{
				UStaticMeshComponent* Stone = MakeStone(RootComponent);
				Stone->SetUsingAbsoluteLocation(true);
				Stone->SetUsingAbsoluteRotation(true);
				Stone->SetUsingAbsoluteScale(true);
				Stone->SetVisibility(false);
				DragonStones.Add(Stone);
			}
			// On the skull: a ridge over the brows and one stone on each cheek, sunk half into the wood
			struct FSkullStone { FVector At; FRotator Turn; float Size; };
			const FSkullStone SkullStones[] = {
				{ FVector(-4.0f, 15.0f, 24.0f), FRotator(10.0f, 20.0f, 30.0f), 18.0f },
				{ FVector(-4.0f, -15.0f, 24.0f), FRotator(-10.0f, 70.0f, -20.0f), 18.0f },
				{ FVector(-26.0f, 0.0f, 30.0f), FRotator(25.0f, 0.0f, 0.0f), 22.0f },
				{ FVector(2.0f, 21.0f, 8.0f), FRotator(0.0f, 40.0f, 60.0f), 14.0f },
				{ FVector(2.0f, -21.0f, 8.0f), FRotator(0.0f, -40.0f, -60.0f), 14.0f },
				{ FVector(22.0f, 0.0f, 20.0f), FRotator(15.0f, 10.0f, 0.0f), 12.0f } };
			for (const FSkullStone& Each : SkullStones)
			{
				UStaticMeshComponent* Stone = MakeStone(HeadFrame);
				Stone->SetRelativeLocationAndRotation(Each.At, Each.Turn);
				Stone->SetRelativeScale3D(FVector(Each.Size * 1.6f / RockSize) * FVector(1.0f, 1.0f, 0.75f));
			}
		}
		UE_LOG(LogVael, Log, TEXT("Erddrache %s: %d stones in the neck"), *GetName(), DragonStones.Num());
		// Its roots, each of four pieces of the neck's wood, over a wide field round its foot
		for (int32 Index = 0; Index < UVaelFloromantSettings::Get()->DragonEarthRoots * 4; ++Index)
		{
			if (USplineMeshComponent* Root = AddWoodStrand(RootComponent))
			{
				EarthRoots.Add(Root);
			}
		}
		// Sumpfdrache: curtains of mud hanging off its neck into the swamp, and a beard of wet roots under its chin
		if (bSwampDragon && WoodMaterial != nullptr)
		{
			UMaterialInstanceDynamic* Mud = UMaterialInstanceDynamic::Create(WoodMaterial->Parent, this);
			Mud->CopyParameterOverrides(WoodMaterial);
			Mud->SetVectorParameterValue(TEXT("Rindenton"), FLinearColor(0.2f, 0.22f, 0.1f));
			Mud->SetScalarParameterValue(TEXT("Naesse"), 1.0f);
			// Mud does not glow: no veins of light in it
			Mud->SetScalarParameterValue(TEXT("Leuchten"), 0.0f);
			Mud->SetScalarParameterValue(TEXT("Akzentanteil"), 0.0f);
			Mud->SetVectorParameterValue(TEXT("Leuchtfarbe"), FLinearColor(0.05f, 0.06f, 0.025f));
			Mud->SetVectorParameterValue(TEXT("Moosfarbe"), FLinearColor(0.12f, 0.2f, 0.04f));
			Mud->SetScalarParameterValue(TEXT("Moos"), 0.0f);
			Mud->SetScalarParameterValue(TEXT("Moosgrenze"), 0.75f);
			for (int32 Index = 0; Index < SwampRings * SwampRingPieces; ++Index)
			{
				if (USplineMeshComponent* Curtain = AddWoodStrand(HeadFrame))
				{
					Curtain->SetMaterial(0, Mud);
					Curtain->SetVisibility(false);
					SwampCurtains.Add(Curtain);
				}
			}
			// Its roots are arms of mud
			for (USplineMeshComponent* Arm : EarthRoots)
			{
				Arm->SetMaterial(0, Mud);
			}
			for (int32 Index = 0; Index < SwampStringCount * 2; ++Index)
			{
				if (USplineMeshComponent* String = AddWoodStrand(HeadFrame))
				{
					String->SetMaterial(0, Mud);
					String->SetVisibility(false);
					SwampStrings.Add(String);
				}
			}
			for (int32 Strand = 0; Strand < 9; ++Strand)
			{
				const float Across = (Strand - 4) / 4.0f;
				const FVector Chin(14.0f - 6.0f * FMath::Abs(Across), Across * 11.0f, -13.0f);
				const float Length = 30.0f + 12.0f * FMath::Frac(Strand * 0.618f) - 8.0f * FMath::Abs(Across);
				const FVector Tip = Chin + FVector(-0.45f, Across * 0.25f, -1.0f).GetSafeNormal() * Length;
				LayStrand(AddWoodStrand(HeadFrame), Chin, FVector(-0.1f, Across * 0.2f, -1.0f) * Length * 0.6f, Tip, FVector(-0.7f, Across * 0.2f, -0.6f) * Length * 0.6f,
					FVector2D(0.55f), FVector2D(0.08f));
			}
		}
		// Its jaws from below: a frame with a lower and an upper jaw of root wood, like the Kieferknospe's
		if (UStaticMesh* EarthJawMesh = VaelAssets::LoadOptional(UVaelFloromantSettings::Get()->DragonJawMesh))
		{
			EarthJawFrame = NewObject<USceneComponent>(this);
			EarthJawFrame->SetupAttachment(RootComponent);
			EarthJawFrame->SetUsingAbsoluteLocation(true);
			EarthJawFrame->SetUsingAbsoluteRotation(true);
			EarthJawFrame->SetUsingAbsoluteScale(true);
			EarthJawFrame->RegisterComponent();
			EarthJawLower = NewObject<USceneComponent>(this);
			EarthJawLower->SetupAttachment(EarthJawFrame);
			EarthJawLower->RegisterComponent();
			EarthJawUpper = NewObject<USceneComponent>(this);
			EarthJawUpper->SetupAttachment(EarthJawFrame);
			EarthJawUpper->RegisterComponent();
			for (USceneComponent* Half : { EarthJawLower.Get(), EarthJawUpper.Get() })
			{
				UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
				Part->SetMobility(EComponentMobility::Movable);
				Part->SetStaticMesh(EarthJawMesh);
				if (WoodMaterial != nullptr)
				{
					Part->SetMaterial(0, WoodMaterial);
				}
				Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Part->SetCanEverAffectNavigation(false);
				Part->SetupAttachment(Half);
				Part->RegisterComponent();
			}
			EarthJawFrame->SetVisibility(false, true);
		}
		// The swamp dragon has no horns: two rows of short, curved spikes like its teeth run back over its skull, like the
		// scutes of a crocodile (Boris 2026-12-19)
		for (int32 Side = 0; bSwampDragon && Side < 2; ++Side)
		{
			const float S = Side == 0 ? 1.0f : -1.0f;
			for (int32 Row = 0; Row < 7; ++Row)
			{
				const float Along = Row / 6.0f;
				const FVector Foot(24.0f - 70.0f * Along, S * (8.0f + 4.0f * FMath::Sin(Along * UE_PI)), 23.0f + 6.0f * FMath::Sin(Along * UE_PI * 0.8f));
				const float Length = (9.0f + 8.0f * FMath::Sin(Along * UE_PI)) * (Row % 2 == 0 ? 1.0f : 0.8f);
				const FVector Way = FVector(-0.45f, S * 0.2f, 1.0f).GetSafeNormal();
				const FVector Tip = Foot + Way * Length + FVector(-0.25f, 0.0f, 0.0f) * Length;
				LayStrand(AddWoodStrand(HeadFrame), Foot - Way * 3.0f, Way * Length, Tip, (Way + FVector(-0.8f, 0.0f, -0.2f)).GetSafeNormal() * Length,
					FVector2D(1.3f), FVector2D(0.06f));
			}
		}
		// Short, blunt horns of root wood, thick like the neck
		for (int32 Side = 0; !bSwampDragon && Side < 2; ++Side)
		{
			const float S = Side == 0 ? 1.0f : -1.0f;
			LayStrand(AddWoodStrand(HeadFrame), FVector(-4.0f, S * 6.0f, 14.0f), FVector(-0.8f, S * 0.3f, 0.6f) * 40.0f,
				FVector(-62.0f, S * 30.0f, 44.0f), FVector(-0.9f, S * 0.5f, -0.2f) * 36.0f, FVector2D(6.5f), FVector2D(1.8f));
		}
	}

	// Frostdrache (Boris 2026-12-18): clusters of ice crystals grown out of the wood, along the neck between the spines and as a
	// crown on the skull; they are shapes of our own, glassy and faintly lit from inside
	if (bFrostDragon)
	{
		UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
		UMaterialInterface* IceCore = nullptr;
		UMaterialInterface* IceGlow = nullptr;
		VaelEffects::LoadLookMaterials(IceCore, IceGlow);
		if (Cone != nullptr && IceGlow != nullptr)
		{
			auto MakeCrystal = [this, Cone, IceGlow]()
			{
				UStaticMeshComponent* Crystal = VaelEffects::AddLookShape(this, IceGlow, FLinearColor(0.62f, 0.86f, 1.0f), 0.9f);
				Crystal->SetStaticMesh(Cone);
				Crystal->SetUsingAbsoluteLocation(true);
				Crystal->SetUsingAbsoluteRotation(true);
				Crystal->SetUsingAbsoluteScale(true);
				Crystal->SetVisibility(false);
				return Crystal;
			};
			// Our stones turned to ice (Boris 2026-12-18), on the neck and skull as where the breath comes down; the cones only if
			// the stone or the ice is missing
			UStaticMesh* Rock = VaelAssets::LoadOptional(UVaelFloromantSettings::Get()->DragonStoneMesh);
			UMaterialInterface* Ice = VaelAssets::LoadOptional(UVaelFloromantSettings::Get()->DragonIceMaterial);
			auto MakeIce = [&]()
			{
				if (Rock == nullptr || Ice == nullptr)
				{
					UStaticMeshComponent* Crystal = MakeCrystal();
					Crystal->SetCastShadow(false);
					return Crystal;
				}
				UStaticMeshComponent* Stone = NewObject<UStaticMeshComponent>(this);
				Stone->SetMobility(EComponentMobility::Movable);
				// Nanite draws no clear material: the ice stone takes the plain mesh
				Stone->bDisallowNanite = true;
				Stone->SetStaticMesh(Rock);
				for (int32 Slot = 0; Slot < Rock->GetStaticMaterials().Num(); ++Slot)
				{
					Stone->SetMaterial(Slot, Ice);
				}
				Stone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Stone->SetCanEverAffectNavigation(false);
				Stone->SetCastShadow(false);
				Stone->SetupAttachment(RootComponent);
				Stone->SetUsingAbsoluteLocation(true);
				Stone->SetUsingAbsoluteRotation(true);
				Stone->SetUsingAbsoluteScale(true);
				Stone->RegisterComponent();
				Stone->SetVisibility(false);
				return Stone;
			};
			for (int32 Index = 0; Index < 7 * FMath::Max(DragonCrest.Num() - 1, 0) + 14; ++Index)
			{
				FrostCrystals.Add(MakeIce());
			}
			for (int32 Index = 0; Index < 14; ++Index)
			{
				FrostSpikes.Add(MakeIce());
			}
			// The frost film the breath leaves on the ground: decals of hoarfrost, each with three small stones of ice
			UMaterialInterface* Film = VaelAssets::LoadOptional(UVaelFloromantSettings::Get()->DragonFrostFilmMaterial);
			for (int32 Index = 0; Film != nullptr && Index < FrostPatchCount; ++Index)
			{
				UDecalComponent* Decal = NewObject<UDecalComponent>(this);
				Decal->SetupAttachment(RootComponent);
				Decal->SetUsingAbsoluteLocation(true);
				Decal->SetUsingAbsoluteRotation(true);
				Decal->SetUsingAbsoluteScale(true);
				Decal->RegisterComponent();
				UMaterialInstanceDynamic* Look = UMaterialInstanceDynamic::Create(Film, this);
				Decal->SetDecalMaterial(Look);
				Decal->SetVisibility(false);
				FrostFilms.Add(Decal);
				FrostFilmLooks.Add(Look);
				FrostPatches.AddDefaulted();
				for (int32 Stone = 0; Stone < FrostPatchStoneCount; ++Stone)
				{
					UStaticMeshComponent* Shard = NewObject<UStaticMeshComponent>(this);
					Shard->SetMobility(EComponentMobility::Movable);
					Shard->bDisallowNanite = true;
					Shard->SetStaticMesh(Rock != nullptr && Ice != nullptr ? Rock : Cone);
					for (int32 Slot = 0; Slot < Shard->GetNumMaterials(); ++Slot)
					{
						Shard->SetMaterial(Slot, Ice != nullptr ? Ice : IceGlow);
					}
					Shard->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					Shard->SetCanEverAffectNavigation(false);
					Shard->SetCastShadow(false);
					Shard->SetupAttachment(RootComponent);
					Shard->SetUsingAbsoluteLocation(true);
					Shard->SetUsingAbsoluteRotation(true);
					Shard->SetUsingAbsoluteScale(true);
					Shard->RegisterComponent();
					Shard->SetVisibility(false);
					FrostPatchStones.Add(Shard);
				}
			}
		}
	}

	// Pechdrache (Boris 2026-12-19): no horns, a scarf of thick neck wood wound round behind the skull like a mane, cobs of the
	// Harzkolben stuck in it (placed by UpdatePitch)
	if (bPitchDragon)
	{
		constexpr int32 ScarfPieces = 10;
		for (int32 Ring = 0; Ring < 2; ++Ring)
		{
			const float X = Ring == 0 ? -26.0f : -42.0f;
			const float Radius = Ring == 0 ? 27.0f : 31.0f;
			auto Around = [X, Radius, Ring](float Angle)
			{
				// Lies loose: lower and wider under the throat, a twist in it
				const float Droop = 6.0f * (1.0f - FMath::Sin(Angle));
				return FVector(X - 4.0f * FMath::Sin(Angle * 2.0f + Ring), FMath::Cos(Angle) * Radius, 4.0f 	+ FMath::Sin(Angle) * Radius * 1.05f - Droop);
			};
			for (int32 Piece = 0; Piece < ScarfPieces; ++Piece)
			{
				const float A = (Piece + 0.5f * Ring) * 2.0f * UE_PI / ScarfPieces;
				const float B = (Piece + 1 + 0.5f * Ring) * 2.0f * UE_PI / ScarfPieces;
				const FVector From = Around(A);
				const FVector To = Around(B);
				const FVector Way = (Around(B + 0.2f) - Around(A - 0.2f)) * 0.6f;
				LayStrand(AddWoodStrand(HeadFrame), From, Way, To, Way, FVector2D(Ring == 0 ? 1.7f : 1.45f), FVector2D(Ring == 0 ? 1.7f : 1.45f));
			}
		}
		// The ends of the scarf hang down the back like a mane, thick at the knot, thin at their tips
		for (int32 Lock = 0; Lock < 7; ++Lock)
		{
			const float Angle = FMath::Lerp(-0.3f, UE_PI + 0.3f, Lock / 6.0f);
			const FVector Root(-40.0f, FMath::Cos(Angle) * 30.0f, 4.0f + FMath::Sin(Angle) * 32.0f);
			const FVector Out = FVector(0.0f, FMath::Cos(Angle), FMath::Sin(Angle));
			const FVector Tip = Root + FVector(-48.0f - 10.0f * (Lock % 2), 0.0f, -22.0f) + Out * 16.0f;
			LayStrand(AddWoodStrand(HeadFrame), Root, FVector(-1.0f, 0.0f, 0.2f) * 30.0f + Out * 20.0f, Tip, FVector(-0.6f, 0.0f, -1.0f) * 35.0f,
				FVector2D(1.4f), FVector2D(0.3f));
		}
	}
	if (Symbiosis == EVaelSymbiosis::Glutbusch && !bEarthDragon)
	{
		for (int32 Side = 0; !bPitchDragon && Side < 2; ++Side)
		{
			const float S = Side == 0 ? 1.0f : -1.0f;
			LayStrand(AddWoodStrand(HeadFrame), FVector(8.0f, S * 5.0f, 12.0f), FVector(-0.9f, S * 0.15f, 0.5f) * 50.0f,
				FVector(-64.0f, S * 24.0f, 46.0f), FVector(-1.0f, S * 0.2f, -0.35f) * 44.0f, FVector2D(5.0f), FVector2D(0.4f));
			LayStrand(AddWoodStrand(HeadFrame), FVector(0.0f, S * 8.0f, 6.0f), FVector(-0.95f, S * 0.35f, 0.15f) * 40.0f,
				FVector(-52.0f, S * 32.0f, 8.0f), FVector(-1.0f, S * 0.3f, -0.4f) * 32.0f, FVector2D(3.6f), FVector2D(0.3f));
		}
		if (!DragonHeads.IsEmpty() && DragonHeads[0] != nullptr)
		{
			for (int32 Index = 0; Index < 2 * FMath::Max(DragonCrest.Num() - 1, 0); ++Index)
			{
				UStaticMeshComponent* Ember = NewObject<UStaticMeshComponent>(this);
				Ember->SetMobility(EComponentMobility::Movable);
				Ember->SetStaticMesh(DragonHeads[0]->GetStaticMesh());
				Ember->SetMaterial(0, DragonHeads[0]->GetMaterial(0));
				Ember->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Ember->SetCanEverAffectNavigation(false);
				Ember->SetUsingAbsoluteLocation(true);
				Ember->SetUsingAbsoluteRotation(true);
				Ember->SetUsingAbsoluteScale(true);
				Ember->SetupAttachment(RootComponent);
				Ember->RegisterComponent();
				Ember->SetVisibility(false);
				DragonEmbers.Add(Ember);
			}
		}
	}

	// The steam gland: four petals of the sunk Taublatt round the throat, clamping a glowing Glutdistel (placed each frame); a
	// few more of its petals grow out of the tangle of the skull like leaves
	UStaticMesh* PetalMesh = DragonPartner != nullptr ? VaelAssets::LoadOptional(DragonPartner->GetLook(bShadow)->PetalMesh) : nullptr;
	if (bSteamDragon && PetalMesh != nullptr)
	{
		// The petals grown into the dragon are toned down towards the root wood, so they belong to it (Boris 2026-12-18)
		UMaterialInterface* PetalMaterial = PartnerMaterial != nullptr ? PartnerMaterial.Get() : PieceMaterial;
		auto MakePetal = [this, PetalMesh, PetalMaterial]()
		{
			UStaticMeshComponent* Petal = NewObject<UStaticMeshComponent>(this);
			Petal->SetMobility(EComponentMobility::Movable);
			Petal->SetStaticMesh(PetalMesh);
			Petal->SetMaterial(0, PetalMaterial);
			Petal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Petal->SetCanEverAffectNavigation(false);
			Petal->SetupAttachment(HeadFrame);
			Petal->RegisterComponent();
			return Petal;
		};
		for (int32 Index = 0; Index < 4; ++Index)
		{
			GlandPetals.Add(MakePetal());
		}
		// The head adorned with Taublatt as a headdress (Boris 2026-11-19): a crown of large petals fanning up and back from the
		// back of the skull, two long petals sweeping back from the temples like horns, a ruff fanning back from each cheek, and
		// a petal over each eye
		const float LeafScale = DragonPartner->GetLook(bShadow)->PetalSize / 15.0f;
		auto LayLeaf = [&](const FVector& Foot, const FVector& Up, const FVector& Face, float Length)
		{
			UStaticMeshComponent* Leaf = MakePetal();
			Leaf->SetRelativeLocationAndRotation(Foot, FRotationMatrix::MakeFromZX(Up.GetSafeNormal(), Face).Rotator());
			Leaf->SetRelativeScale3D(FVector(Length / 10.0f * LeafScale));
			HeadLeaves.Add(Leaf);
		};
		// Crown: a fan over the back of the skull, the middle petals longest, the outer ones leaning out to the sides
		constexpr int32 CrownLeaves = 3;
		for (int32 Index = 0; Index < CrownLeaves; ++Index)
		{
			const float Fan = FMath::Lerp(-0.8f, 0.8f, Index / float(CrownLeaves - 1));
			const FVector Up(-1.3f, FMath::Sin(Fan) * 0.9f, FMath::Cos(Fan) * 0.95f);
			const FVector FanWay(0.0f, FMath::Cos(Fan), -FMath::Sin(Fan));
			const FVector Face = (FanWay * 0.7f + FVector::CrossProduct(Up.GetSafeNormal(), FanWay) * 0.3f).GetSafeNormal();
			// Out of the back of the skull, lying back along the neck like a frill
			LayLeaf(FVector(-20.0f, FMath::Sin(Fan) * 9.0f, 14.0f + FMath::Cos(Fan) * 3.0f), Up, Face, 40.0f - 12.0f * FMath::Abs(Fan) / 0.8f);
		}
		// Dampfdrache (Boris 2026-12-18): gills of root wood torn open into vents on each cheek, the steam's own shape
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const float SideSign = Side == 0 ? 1.0f : -1.0f;
			for (int32 Index = 0; Index < 3; ++Index)
			{
				const FVector Foot(2.0f - Index * 7.0f, SideSign * 8.0f, 4.0f + Index * 3.0f);
				const FVector Way = FVector(-0.75f, SideSign * 0.55f, 0.35f + 0.1f * Index).GetSafeNormal();
				const float Length = 48.0f - Index * 6.0f;
				LayStrand(AddWoodStrand(HeadFrame), Foot, FVector(-1.0f, SideSign * 0.2f, 0.1f) * Length, Foot + Way * Length, (Way + FVector(0.0f, 0.0f, 0.3f)).GetSafeNormal() * Length,
					FVector2D(5.5f, 1.2f), FVector2D(2.4f, 0.45f), FVector(1.0f, 0.0f, 0.0f));
			}
		}
	}

	// The flood dragon: a frill of its own Taublatt petals round the back of its head (placed each frame, it folds and fans), and
	// in its jaws a bulb of five petals shut round a heart with an opening at the front, out of which the jet shoots (like the
	// gland of the steam dragon, Boris 2026-11-19)
	if (bFloodDragon)
	{
		if (UStaticMesh* FrillMesh = VaelAssets::LoadOptional(Plant->GetLook(bShadow)->PetalMesh))
		{
			for (int32 Index = 0; Index < 16; ++Index)
			{
				UStaticMeshComponent* Petal = NewObject<UStaticMeshComponent>(this);
				Petal->SetMobility(EComponentMobility::Movable);
				Petal->SetStaticMesh(FrillMesh);
				Petal->SetMaterial(0, PieceMaterial);
				Petal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Petal->SetCanEverAffectNavigation(false);
				Petal->SetupAttachment(HeadFrame);
				Petal->RegisterComponent();
				// The first eleven are the frill (now of root wood, below), the last five the bulb
				if (Index < 11)
				{
					Petal->DestroyComponent();
					if (USplineMeshComponent* Lamella = bFrostDragon ? nullptr : AddWoodStrand(HeadFrame))
					{
						WoodFrill.Add(Lamella);
					}
				}
				else
				{
					GlandPetals.Add(Petal);
				}
			}
		}
	}

	// The thunder dragon: blades of the sunk Windhalm standing out of the cheeks like gills, long ones sweeping back from the
	// skull like horns, and a ring of short ones round the glowing core in its throat, pointing out of the jaws
	if (bThunderDragon && DragonPartner != nullptr)
	{
		UMaterialInterface* BladeMaterial = PartnerMaterial != nullptr ? PartnerMaterial.Get() : PieceMaterial;
		auto LayBlade = [&](const FVector& Foot, const FVector& Way, float Length, float Width, int32 MeshPick, bool bTip)
		{
			USplineMeshComponent* Blade = MakePiece(TowerFirstMesh({ &DragonPartner->GetLook(bShadow)->FingerMeshes, &DragonPartner->GetLook(bShadow)->ArmMeshes, &DragonPartner->GetLook(bShadow)->VineMeshes }, MeshPick), HeadFrame);
			Blade->SetMaterial(0, BladeMaterial);
			const FVector Dir = Way.GetSafeNormal();
			// Each blade curves back a little towards its tip, like grass bent by wind
			const FVector Tip = Foot + Dir * Length + FVector(-0.25f, 0.0f, -0.1f) * Length * 0.3f;
			LayPiece(Blade, Foot, Dir * Length, Tip, (Dir + FVector(-0.5f, 0.0f, -0.15f)).GetSafeNormal() * Length, Width, Width * 0.12f, Random.FRandRange(0.0f, 6.0f));
			if (bTip)
			{
				BladeTips.Add(Tip);
			}
		};
		int32 BladePick = 0;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const float SideSign = Side == 0 ? 1.0f : -1.0f;
			// Gills: two Windhalm blades out of each cheek, only an accent now
			for (int32 Index = 0; Index < 2; ++Index)
			{
				const float Along = 0.5f + Index * 0.5f;
				LayBlade(FVector(FMath::Lerp(18.0f, -12.0f, Along), SideSign * 17.0f, FMath::Lerp(-4.0f, 14.0f, Along)),
					FVector(-1.0f, SideSign * 0.65f, 0.15f + 0.35f * Along), FMath::Lerp(26.0f, 40.0f, Along), 0.9f, BladePick++, true);
			}
			// Blitzdrache antlers (Boris 2026-12-19): four thin strands of root wood twist round each other out of the skull, then
			// the twist opens into single tines fanning out like a stag's, each curling on in the turn of the twist; the sparks
			// jump between their tips
			const float S = SideSign;
			const FVector Root(6.0f, S * 5.0f, 12.0f);
			const FVector Axis = FVector(-1.0f, S * 0.3f, 0.8f).GetSafeNormal();
			const FVector Across = FVector::CrossProduct(Axis, FVector::UpVector).GetSafeNormal() * S;
			const FVector Over = FVector::CrossProduct(Across, Axis).GetSafeNormal();
			constexpr float BaseLength = 48.0f;
			constexpr float Twist = UE_PI * 1.1f;
			constexpr int32 AntlerTines = 4;
			for (int32 Tine = 0; Tine < AntlerTines; ++Tine)
			{
				// Where this strand ends round the beam: fanned over the top, from inward to outward
				const float EndAngle = FMath::DegreesToRadians(-75.0f + 50.0f * Tine);
				auto Radial = [&](float Angle) { return Over * FMath::Cos(Angle) + Across * FMath::Sin(Angle); };
				TArray<FVector, TInlineAllocator<7>> Points;
				// The twisted base, wound tight round the beam; the strands peel off one after another, like the tines of a stag
				const float Leave = 0.45f + 0.25f * Tine;
				for (int32 Step = 0; Step <= 3; ++Step)
				{
					const float T = Step / 3.0f * Leave;
					const float Wrap = FMath::Lerp(1.2f, 2.6f, T / 1.2f);
					Points.Add(Root + Axis * BaseLength * T + Radial(EndAngle - Twist * (Leave - T)) * Wrap);
				}
				// Then free: out along its own way, curling on in the turn of the twist
				const FVector Out = Radial(EndAngle);
				FVector Swirl = FVector::CrossProduct(Axis, Out).GetSafeNormal();
				// The curl never bends a tine down into the skull: turned over to curl upwards instead
				if (Swirl.Z < 0.0f)
				{
					Swirl = (Swirl - FVector::UpVector * Swirl.Z * 1.6f).GetSafeNormal();
				}
				const float Length = 48.0f + 12.0f * Tine;
				const FVector Fork = Points.Last();
				const FVector Mid = Fork + (Axis * 0.7f + Out * 0.6f + Swirl * 0.35f).GetSafeNormal() * Length * 0.45f;
				const FVector Curl = Mid + (Axis * 0.45f + Out * 0.4f + Swirl * 0.85f).GetSafeNormal() * Length * 0.35f;
				const FVector Tip = Curl + (Axis * 0.15f + Out * 0.05f + Swirl * 1.0f + FVector(0.0f, 0.0f, 0.45f)).GetSafeNormal() * Length * 0.25f;
				Points.Add(Mid);
				Points.Add(Curl);
				Points.Add(Tip);
				// Thin all the way, finest at the tip
				const float Thick[7] = { 0.75f, 0.7f, 0.65f, 0.6f, 0.45f, 0.3f, 0.1f };
				for (int32 Piece = 0; Piece + 1 < Points.Num(); ++Piece)
				{
					const FVector Before = Points[FMath::Max(Piece - 1, 0)];
					const FVector After = Points[FMath::Min(Piece + 2, Points.Num() - 1)];
					const FVector TangentA = (Points[Piece + 1] - Before) * 0.5f;
					const FVector TangentB = (After - Points[Piece]) * 0.5f;
					LayStrand(AddWoodStrand(HeadFrame), Points[Piece], TangentA, Points[Piece + 1], TangentB, FVector2D(Thick[Piece]), FVector2D(Thick[Piece + 1]));
				}
				BladeTips.Add(Tip);
			}
		}
		// The ring in the throat: six short blades round the core, pointing out of the jaws
		for (int32 Index = 0; Index < 6; ++Index)
		{
			const float Around = Index * UE_PI / 3.0f;
			const FVector Out(0.0f, FMath::Cos(Around), FMath::Sin(Around));
			LayBlade(FVector(16.0f, 0.0f, -12.0f) + Out * 6.0f, FVector(1.0f, 0.0f, 0.0f) + Out * 0.35f, 20.0f, 0.6f, BladePick++, false);
		}
	}

	// The sun dragon: a burning glass (the warm glass of the Glimmklee dome) held in its jaws, framed by a ring of glowing clover
	// leaves; more clover grows out of its brows and stands as a small crown on its skull
	if (bSunDragon && DragonPartner != nullptr)
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		UMaterialInterface* Glass = VaelAssets::LoadOptional(UVaelFloromantSettings::Get()->GlassMaterial);
		if (Sphere != nullptr)
		{
			LensGlass = NewObject<UStaticMeshComponent>(this);
			LensGlass->SetMobility(EComponentMobility::Movable);
			LensGlass->SetStaticMesh(Sphere);
			LensGlass->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			LensGlass->SetCanEverAffectNavigation(false);
			LensGlass->SetCastShadow(false);
			LensGlass->SetupAttachment(HeadFrame);
			LensGlass->RegisterComponent();
			if (Glass != nullptr)
			{
				LensMaterial = UMaterialInstanceDynamic::Create(Glass, this);
				LensMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.5f, 0.15f));
				LensGlass->SetMaterial(0, LensMaterial);
			}
		}
		UStaticMesh* Clover = VaelAssets::LoadOptional(DragonPartner->GetLook(bShadow)->TipMesh);
		UMaterialInterface* CloverMaterial = PartnerMaterial != nullptr ? PartnerMaterial.Get() : PieceMaterial;
		const float CloverScale = FMath::Max(DragonPartner->GetLook(bShadow)->TipSize * 1.6f / 10.0f, 0.01f);
		auto MakeClover = [this, Clover, CloverMaterial]()
		{
			UStaticMeshComponent* Leaf = NewObject<UStaticMeshComponent>(this);
			Leaf->SetMobility(EComponentMobility::Movable);
			Leaf->SetStaticMesh(Clover);
			Leaf->SetMaterial(0, CloverMaterial);
			Leaf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Leaf->SetCanEverAffectNavigation(false);
			Leaf->SetupAttachment(HeadFrame);
			Leaf->RegisterComponent();
			return Leaf;
		};
		if (Clover != nullptr)
		{
			for (int32 Index = 0; Index < 8; ++Index)
			{
				LensLeaves.Add(MakeClover());
			}
			auto SetClover = [&](const FVector& Place, const FVector& Out, float Scale)
			{
				UStaticMeshComponent* Leaf = MakeClover();
				Leaf->SetRelativeLocationAndRotation(Place, FRotationMatrix::MakeFromZ(Out.GetSafeNormal()).Rotator());
				Leaf->SetRelativeScale3D(FVector(CloverScale * Scale));
				HeadLeaves.Add(Leaf);
			};
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const float SideSign = Side == 0 ? 1.0f : -1.0f;
				SetClover(FVector(38.0f, SideSign * 15.0f, 19.0f), FVector(-0.4f, SideSign * 0.6f, 0.7f), 1.1f);
				SetClover(FVector(28.0f, SideSign * 17.0f, 21.0f), FVector(-0.6f, SideSign * 0.7f, 0.5f), 0.9f);
			}
			for (int32 Index = 0; Index < 5; ++Index)
			{
				const float Fan = FMath::Lerp(-0.8f, 0.8f, Index / 4.0f);
				SetClover(FVector(-6.0f, FMath::Sin(Fan) * 10.0f, 26.0f), FVector(-0.5f, FMath::Sin(Fan), FMath::Cos(Fan) * 1.2f), 1.5f - 0.3f * FMath::Abs(Fan));
			}
		}

		// The pieces of its own thin sun beam: core and halo are stretched cylinders of glow, the end and the motes small balls
		UMaterialInterface* BeamCore = nullptr;
		UMaterialInterface* BeamGlow = nullptr;
		VaelEffects::LoadLookMaterials(BeamCore, BeamGlow);
		UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		if (BeamGlow != nullptr)
		{
			auto MakeGlow = [this, BeamGlow](const FLinearColor& Color, UStaticMesh* Mesh)
			{
				UStaticMeshComponent* Shape = VaelEffects::AddLookShape(this, BeamGlow, Color, 0.0f);
				if (Mesh != nullptr)
				{
					Shape->SetStaticMesh(Mesh);
				}
				Shape->SetUsingAbsoluteLocation(true);
				Shape->SetUsingAbsoluteRotation(true);
				Shape->SetUsingAbsoluteScale(true);
				Shape->SetCastShadow(false);
				Shape->SetVisibility(false);
				return Shape;
			};
			SunCore = MakeGlow(FLinearColor(1.0f, 0.97f, 0.85f), Cylinder);
			SunHalo = MakeGlow(DragonSunLight, Cylinder);
			SunEnd = MakeGlow(DragonSunLight, nullptr);
			for (int32 Index = 0; Index < 6; ++Index)
			{
				SunMotes.Add(MakeGlow(FLinearColor(1.0f, 0.95f, 0.7f), nullptr));
			}
		}
	}

	// The flood dragon's water jet uses the pieces of the sun beam, in the colours of water
	if (bFloodDragon)
	{
		UMaterialInterface* BeamCore = nullptr;
		UMaterialInterface* BeamGlow = nullptr;
		VaelEffects::LoadLookMaterials(BeamCore, BeamGlow);
		UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		if (BeamGlow != nullptr)
		{
			auto MakeGlow = [this, BeamGlow](const FLinearColor& Color, UStaticMesh* Mesh)
			{
				UStaticMeshComponent* Shape = VaelEffects::AddLookShape(this, BeamGlow, Color, 0.0f);
				if (Mesh != nullptr)
				{
					Shape->SetStaticMesh(Mesh);
				}
				Shape->SetUsingAbsoluteLocation(true);
				Shape->SetUsingAbsoluteRotation(true);
				Shape->SetUsingAbsoluteScale(true);
				Shape->SetCastShadow(false);
				Shape->SetVisibility(false);
				return Shape;
			};
			SunCore = MakeGlow(bFrostDragon ? FLinearColor(0.95f, 0.98f, 1.0f) : FLinearColor(0.85f, 0.95f, 1.0f), Cylinder);
			SunHalo = MakeGlow(bFrostDragon ? FLinearColor(0.55f, 0.85f, 1.0f) : DragonFloodLight, Cylinder);
			SunEnd = MakeGlow(FLinearColor(0.7f, 0.9f, 1.0f), nullptr);
			for (int32 Index = 0; Index < 8; ++Index)
			{
				SunMotes.Add(MakeGlow(FLinearColor(0.8f, 0.95f, 1.0f), nullptr));
			}
		}
	}

	// The wings of the storm dragon (Boris 2026-11-19): built of the root strands of its neck: an arm of two strands to the
	// elbow, ribs of strands fanning from it, and Windhalm blades spanned between the ribs as the skin; the blades are the darts
	if (bWingDragon)
	{
		UStaticMesh* StrandMesh = TowerFirstMesh({ &Plant->GetLook(bShadow)->VineMeshes, &Plant->GetLook(bShadow)->ArmMeshes, &Plant->GetLook(bShadow)->FingerMeshes });
		if (bWood && !WoodSettings->DragonStrandMeshes.IsEmpty())
		{
			if (UStaticMesh* WoodStrand = VaelAssets::LoadOptional(WoodSettings->DragonStrandMeshes.Last()))
			{
				StrandMesh = WoodStrand;
			}
		}
		for (int32 Index = 0; Index < 2 * (2 + DragonWingRibs); ++Index)
		{
			USplineMeshComponent* Bone = MakeStalk(StrandMesh);
			if (bWood)
			{
				Bone->SetMaterial(0, WoodMaterial);
			}
			Bone->SetVisibility(false);
			WingBones.Add(Bone);
		}
		for (int32 Index = 0; Index < 2 * DragonWingFeathers; ++Index)
		{
			USplineMeshComponent* Blade = MakeStalk(TowerFirstMesh({ &Plant->GetLook(bShadow)->FingerMeshes, &Plant->GetLook(bShadow)->ArmMeshes, &Plant->GetLook(bShadow)->VineMeshes }, Index));
			Blade->SetVisibility(false);
			WingBlades.Add(Blade);
		}
		FeatherGrow.Init(1.0f, 2 * DragonWingFeathers);
		FeatherTips.Init(FVector::ZeroVector, 2 * DragonWingFeathers);
		for (int32 Index = 0; Index < 2 * 2 * DragonWingInner; ++Index)
		{
			USplineMeshComponent* Covert = MakeStalk(TowerFirstMesh({ &Plant->GetLook(bShadow)->FingerMeshes, &Plant->GetLook(bShadow)->ArmMeshes, &Plant->GetLook(bShadow)->VineMeshes }, Index + 3));
			Covert->SetVisibility(false);
			WingCoverts.Add(Covert);
		}
		for (int32 Index = 0; Index < 2 * DragonWingInnerRibs; ++Index)
		{
			USplineMeshComponent* Rib = MakeStalk(StrandMesh);
			if (bWood)
			{
				Rib->SetMaterial(0, WoodMaterial);
			}
			Rib->SetVisibility(false);
			WingInnerRibs.Add(Rib);
		}
	}

	// Roots of the partner in its colour, winding up round the neck from the foot to the head (laid each frame)
	if (DragonPartner != nullptr && (bSteamDragon || bThunderDragon || bSunDragon))
	{
		UStaticMesh* RootMesh = TowerFirstMesh({ &DragonPartner->GetLook(bShadow)->VineMeshes, &DragonPartner->GetLook(bShadow)->ArmMeshes, &DragonPartner->GetLook(bShadow)->FingerMeshes });
		for (int32 Index = 0; Index < DragonPartnerRoots * (DragonPartnerPieces + DragonPartnerSpurs); ++Index)
		{
			USplineMeshComponent* PartnerRoot = MakeStalk(RootMesh);
			if (PartnerMaterial != nullptr)
			{
				PartnerRoot->SetMaterial(0, PartnerMaterial);
			}
			PartnerRoot->SetVisibility(false);
			PartnerVines.Add(PartnerRoot);
		}
		if (bSteamDragon)
		{
			UMaterialInterface* PulseCore = nullptr;
			UMaterialInterface* PulseGlow = nullptr;
			VaelEffects::LoadLookMaterials(PulseCore, PulseGlow);
			for (int32 Index = 0; PulseGlow != nullptr && Index < DragonPartnerRoots * 6; ++Index)
			{
				UStaticMeshComponent* Pulse = VaelEffects::AddLookShape(this, PulseGlow, FLinearColor(0.45f, 1.0f, 0.95f), 0.0f);
				Pulse->SetUsingAbsoluteLocation(true);
				Pulse->SetUsingAbsoluteRotation(true);
				Pulse->SetUsingAbsoluteScale(true);
				Pulse->SetCastShadow(false);
				Pulse->SetVisibility(false);
				PartnerPulses.Add(Pulse);
			}
			PulseAlong.Init(-1.0f, PartnerPulses.Num());
			PulseRoot.Init(0, PartnerPulses.Num());
			PulseRootTimers.Init(0.0f, DragonPartnerRoots);
			for (int32 Root = 0; Root < DragonPartnerRoots; ++Root)
			{
				PulseRootTimers[Root] = 0.3f + 0.35f * Root;
			}
		}
	}

	// The cards of the steam jet (and of the frost breath), in the material of the mage's steam; they live in world space
	if (bFrostDragon)
	{
		UMaterialInterface* GlintCore = nullptr;
		UMaterialInterface* GlintGlow = nullptr;
		VaelEffects::LoadLookMaterials(GlintCore, GlintGlow);
		for (int32 Index = 0; GlintGlow != nullptr && Index < DragonJetCards / 2; ++Index)
		{
			UStaticMeshComponent* Glint = VaelEffects::AddLookShape(this, GlintGlow, Index % 3 == 0 ? FLinearColor(0.9f, 0.97f, 1.0f) : FLinearColor(0.55f, 0.85f, 1.0f), 0.0f);
			Glint->SetUsingAbsoluteLocation(true);
			Glint->SetUsingAbsoluteRotation(true);
			Glint->SetUsingAbsoluteScale(true);
			Glint->SetCastShadow(false);
			Glint->SetVisibility(false);
			FrostGlints.Add(Glint);
		}
	}
	if (bSteamDragon)
	{
		UMaterialInterface* MouthCore = nullptr;
		UMaterialInterface* MouthGlow = nullptr;
		VaelEffects::LoadLookMaterials(MouthCore, MouthGlow);
		const int32 VentCount = SteamSpineVents * DragonCrest.Num() + SteamHeadVents;
		for (int32 Index = 0; MouthGlow != nullptr && Index < VentCount; ++Index)
		{
			// The hole: a flat hot mouth sunk into the wood, glowing faintly from inside
			UStaticMeshComponent* Mouth = VaelEffects::AddLookShape(this, MouthGlow, FLinearColor(1.0f, 0.5f, 0.25f), 1.2f);
			Mouth->SetUsingAbsoluteLocation(true);
			Mouth->SetUsingAbsoluteRotation(true);
			Mouth->SetUsingAbsoluteScale(true);
			Mouth->SetCastShadow(false);
			Mouth->SetVisibility(false);
			VentMouths.Add(Mouth);
		}
		VentTimers.Init(0.0f, VentCount);
		VentBursts.Init(0.0f, VentCount);
		VentEmits.Init(0.0f, VentCount);
		for (int32 Index = 0; Index < VentCount; ++Index)
		{
			VentTimers[Index] = FMath::Frac(Index * 0.618f) * 0.8f;
		}
		if (UMaterialInterface* CloudMaterial = VaelAssets::LoadOptional(UVaelMagicSettings::Get()->CloudCardMaterial))
		{
			VentCards = NewObject<UVaelCloudCardsComponent>(this);
			VentCards->SetupAttachment(RootComponent);
			VentCards->SetUsingAbsoluteLocation(true);
			VentCards->SetUsingAbsoluteRotation(true);
			VentCards->SetUsingAbsoluteScale(true);
			VentCards->RegisterComponent();
			VentCards->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
			VentCards->SetWorldScale3D(FVector::OneVector);
			VentCards->Init(CloudMaterial);
			for (int32 Index = 0; Index < SteamVentCards; ++Index)
			{
				VentCards->AddCard(FVector::ZeroVector, 1.0f, 0.0f);
			}
			VentCardPlaces.Init(FVector::ZeroVector, SteamVentCards);
			VentCardVelocities.Init(FVector::ZeroVector, SteamVentCards);
			VentCardAges.Init(-1.0f, SteamVentCards);
			VentCardGrowth.Init(1.0f, SteamVentCards);
		}
	}
	if (bSteamDragon || bFrostDragon)
	{
		if (UMaterialInterface* CloudMaterial = VaelAssets::LoadOptional(UVaelMagicSettings::Get()->CloudCardMaterial))
		{
			JetCards = NewObject<UVaelCloudCardsComponent>(this);
			JetCards->SetupAttachment(RootComponent);
			JetCards->SetUsingAbsoluteLocation(true);
			JetCards->SetUsingAbsoluteRotation(true);
			JetCards->SetUsingAbsoluteScale(true);
			JetCards->RegisterComponent();
			JetCards->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
			JetCards->SetWorldScale3D(FVector::OneVector);
			JetCards->Init(CloudMaterial);
			for (int32 Index = 0; Index < DragonJetCards; ++Index)
			{
				JetCards->AddCard(FVector::ZeroVector, 1.0f, 0.0f);
			}
			JetCardPlaces.Init(FVector::ZeroVector, DragonJetCards);
			JetCardVelocities.Init(FVector::ZeroVector, DragonJetCards);
			JetCardAges.Init(-1.0f, DragonJetCards);
		}
	}

	// Shaggy root tufts along the lifted neck (thin roots of the root wood)
	UStaticMesh* FibreMesh = bWood ? VaelAssets::LoadOptional(WoodSettings->DragonFibreMesh) : nullptr;
	bWoodTufts = FibreMesh != nullptr;
	for (int32 Index = 0; Index < DragonNeckTufts; ++Index)
	{
		USplineMeshComponent* Tuft = MakeStalk(FibreMesh != nullptr ? FibreMesh : TowerFirstMesh({ &Plant->GetLook(bShadow)->FingerMeshes, &Plant->GetLook(bShadow)->ArmMeshes }, Index));
		if (FibreMesh != nullptr)
		{
			Tuft->SetMaterial(0, WoodMaterial);
		}
		Tuft->SetVisibility(false);
		DragonManeStalks.Add(Tuft);
	}

	UMaterialInterface* Core = nullptr;
	UMaterialInterface* GlowMaterial = nullptr;
	VaelEffects::LoadLookMaterials(Core, GlowMaterial);
	if (GlowMaterial != nullptr)
	{
		for (int32 Index = 0; Index < 3 + DragonSurgeOrbs; ++Index)
		{
			// The steam dragon looks out of turquoise eyes, and its sparks run up in the colour of the Taublatt; the throat glows
			const bool bTurquoise = (bSteamDragon || bThunderDragon || bSunDragon || bWingDragon || bFloodDragon || bFrostDragon) && Index != 2;
			UStaticMeshComponent* Orb = VaelEffects::AddLookShape(this, GlowMaterial, bTurquoise ? (bThunderDragon ? DragonThunderLight : bSunDragon ? DragonSunLight : bWingDragon ? DragonWindLight : bFloodDragon ? DragonFloodLight : DragonSteamEyes) : VaelSymbiosis::GetColor(EVaelSymbiosis::Glutbusch), 0.0f);
			Orb->SetUsingAbsoluteLocation(true);
			Orb->SetUsingAbsoluteRotation(true);
			Orb->SetUsingAbsoluteScale(true);
			Orb->SetVisibility(false);
			DragonGlows.Add(Orb);
		}
	}
}

void AVaelPlantTower::UpdateDragon(float DeltaSeconds)
{
	if (HeadFrame == nullptr || JawFrame == nullptr)
	{
		return;
	}
	const float Before = DragonGrow;
	DragonGrow = bWithering ? FMath::Min(DragonGrow, FMath::Max(Grow, 0.0f)) : FMath::Min(1.0f, DragonGrow + DeltaSeconds / 1.6f);
	// The root-wood dragon comes out of the earth at its full size (see EmergeTime); it only shrinks again when it withers
	const bool bFromEarth = !SpinePieces.IsEmpty();
	const float Appear = bFromEarth && !bWithering ? 1.0f : FMath::SmoothStep(0.45f, 1.0f, DragonGrow);
	const float Time = GetWorld()->GetTimeSeconds();

	// The moment the head breaks out of the crown: a burst of embers
	if (Before < 0.5f && DragonGrow >= 0.5f && !bFromEarth)
	{
		FVaelDebris Burst;
		Burst.Count = 26;
		Burst.Spread = 30.0f;
		Burst.Speed = 280.0f;
		Burst.Lift = 200.0f;
		Burst.Lifetime = 1.1f;
		Burst.MinSize = 3.0f;
		Burst.MaxSize = 8.0f;
		Burst.Color = VaelSymbiosis::GetColor(EVaelSymbiosis::Glutbusch);
		Burst.Glow = 5.0f;
		AVaelDebrisBurst::Spawn(GetGardener(), GetCrown(), Burst);
	}

	// The old crown is gone once the head has broken out
	for (USplineMeshComponent* Stalk : CrownStalks)
	{
		Stalk->SetVisibility(DragonGrow < 0.5f && !bFromEarth);
	}
	for (UStaticMeshComponent* Piece : CrownPieces)
	{
		Piece->SetVisibility(DragonGrow < 0.5f && !bFromEarth);
	}

	// The jaw: shut and breathing at rest, ajar while it charges, torn wide open through the drumfire
	const bool bCharging = Target.IsValid() && !bWithering && FireCountdown < 0.7f;
	// Biting it roars open while it draws back, tears wide open as it lunges and snaps shut on the prey
	float JawGoal = IsBreathing() ? (bSteamDragon ? 0.7f : bThunderDragon ? 0.85f : bSunDragon ? 0.6f : bFloodDragon ? 0.8f : 1.0f) : (bCharging ? 0.35f : 0.06f + 0.04f * FMath::Sin(Time * 1.7f));
	float JawSpeed = JawGoal > Jaw ? 10.0f : 5.0f;
	// Towering up out of the earth it roars with its jaws wide open
	if (EmergeTime >= 1.3f && EmergeTime < 2.4f)
	{
		JawGoal = 1.0f;
		JawSpeed = 8.0f;
	}
	if (BiteTime >= 0.0f)
	{
		JawGoal = BiteTime < 0.22f ? 0.75f : (BiteTime < 0.34f ? 1.0f : 0.0f);
		JawSpeed = BiteTime < 0.34f ? 14.0f : 34.0f;
	}
	Jaw = FMath::FInterpTo(Jaw, JawGoal, DeltaSeconds, JawSpeed);
	DrumAngle += DeltaSeconds * (BurstLeft > 0 ? 10.0f : 1.2f);

	// The head sits on the crown of the snake, sized with the tower
	FVector Forward = GetCrownAxis().GetSafeNormal2D();
	if (Forward.IsNearlyZero())
	{
		Forward = FVector::ForwardVector;
	}
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const float Height = Settings->TowerHeight * SizeScale() * FMath::Sin(FMath::Clamp(Grow, 0.0f, 1.0f) * UE_HALF_PI) * (1.0f + (Settings->TowerCallSizeScale - 1.0f) * Giant);
	const float Size = Height / 200.0f * DragonHeadScale * Appear * (bSwampDragon ? SwampHeadScale : 1.0f);
	const bool bShown = Appear > 0.02f;
	if (HeadFrame->IsVisible() != bShown)
	{
		HeadFrame->SetVisibility(bShown, true);
	}
	// It looks along the facing of its neck, down when it sniffs or strikes
	const FVector Facing = GetCrownAxis().IsNearlyZero() ? Forward : GetCrownAxis();
	HeadFrame->SetWorldLocationAndRotation(GetCrown(), FRotationMatrix::MakeFromXZ(Facing, FVector::UpVector).Rotator());
	// The storm dragon has a slim, long head
	HeadFrame->SetWorldScale3D(bWingDragon ? FVector(FMath::Max(Size * 1.1f, 0.001f), FMath::Max(Size * 0.72f, 0.001f), FMath::Max(Size * 0.8f, 0.001f)) : FVector(FMath::Max(Size, 0.001f)));
	// A slow snarl of the head, and the jaw on its hinge
	JawFrame->SetRelativeRotation(FRotator(-DragonJawDegrees * Jaw, 0.0f, 0.0f));
	const FTransform Head = HeadFrame->GetComponentTransform();
	// The veins of the root wood glow up as the jaws open
	if (WoodMaterial != nullptr)
	{
		WoodMaterial->SetScalarParameterValue(TEXT("Leuchten"), 0.5f + 3.0f * Jaw);
	}

	// The thistle ring in the throat, turning; the mouth is the middle between the jaws
	const FVector MouthLocal(28.0f, 0.0f, -9.0f - Jaw * 10.0f);
	const float HeadScale = FMath::Max(Plant->GetLook(bShadow)->TipSize * 1.6f / 10.0f, 0.01f);
	for (int32 Index = 0; Index < DrumRegrow.Num(); ++Index)
	{
		DrumRegrow[Index] = FMath::Min(1.0f, DrumRegrow[Index] + DeltaSeconds / 0.9f);
		UStaticMeshComponent* Thistle = DragonHeads.IsValidIndex(Index) ? DragonHeads[Index].Get() : nullptr;
		if (Thistle == nullptr)
		{
			continue;
		}
		// The steam dragon keeps only one glowing thistle, in the heart of its gland
		if (bSteamDragon || bThunderDragon || bSunDragon || bWingDragon || bFloodDragon)
		{
			Thistle->SetVisibility(Index == 0 && HeadFrame->IsVisible());
			if (Index == 0)
			{
				const float Glow = 1.0f + 0.25f * Squeeze;
				Thistle->SetRelativeLocationAndRotation(MouthLocal - FVector(2.0f, 0.0f, 0.0f), FRotator(-90.0f, DrumAngle * 20.0f, 0.0f));
				Thistle->SetRelativeScale3D(FVector(HeadScale * 0.9f * Glow));
			}
			continue;
		}
		const float Angle = DrumAngle + Index * 2.0f * UE_PI / DragonDrumHeads;
		Thistle->SetRelativeLocationAndRotation(MouthLocal + FVector(0.0f, FMath::Cos(Angle) * 8.0f, FMath::Sin(Angle) * 8.0f), FRotator(-90.0f, 0.0f, 0.0f));
		Thistle->SetRelativeScale3D(FVector(FMath::Max(HeadScale * 0.7f * FMath::SmoothStep(0.0f, 1.0f, DrumRegrow[Index]), 0.001f)));
	}

	// The burning glass: a flat lens before the glowing thistle, framed by clover leaves; light gathers in it while the dragon
	// charges (it glows hotter and the leaves turn to it), and it burns white while the beam runs
	if (LensGlass != nullptr)
	{
		const bool bGathering = Target.IsValid() && !bWithering && FireCountdown < 1.0f && !IsBreathing();
		Squeeze = FMath::FInterpTo(Squeeze, bGathering ? 1.0f : (SunLeft > 0.0f ? 1.0f : 0.0f), DeltaSeconds, 4.0f);
		const FVector LensAt = MouthLocal + FVector(10.0f, 0.0f, 0.0f);
		LensGlass->SetRelativeLocationAndRotation(LensAt, FRotator::ZeroRotator);
		LensGlass->SetRelativeScale3D(FVector(0.035f, 0.11f, 0.11f) * (1.0f + 0.1f * Squeeze));
		if (LensMaterial != nullptr)
		{
			LensMaterial->SetScalarParameterValue(TEXT("Glow"), 0.3f + 1.0f * Squeeze + (SunLeft > 0.0f ? 1.2f : 0.0f));
		}
		const float CloverScale = DragonPartner != nullptr ? FMath::Max(DragonPartner->GetLook(bShadow)->TipSize * 1.6f / 10.0f, 0.01f) : 1.0f;
		for (int32 Index = 0; Index < LensLeaves.Num(); ++Index)
		{
			const float Around = Index * 2.0f * UE_PI / LensLeaves.Num() + 0.2f * FMath::Sin(Time * 0.7f);
			const FVector Out(0.0f, FMath::Cos(Around), FMath::Sin(Around));
			// Spread round the rim, tipping forward to the light while it gathers
			const FVector Way = (Out + FVector(0.3f + 0.6f * Squeeze, 0.0f, 0.0f)).GetSafeNormal();
			LensLeaves[Index]->SetRelativeLocationAndRotation(LensAt + Out * 6.0f, FRotationMatrix::MakeFromZ(Way).Rotator());
			LensLeaves[Index]->SetRelativeScale3D(FVector(CloverScale * 0.5f));
		}
		SunMouth = Head.TransformPosition(LensAt + FVector(4.0f, 0.0f, 0.0f));
	}

	// The frill of the flood dragon: petals in a half ring round the back of the head; folded back flat against the neck at
	// rest, fanned wide open and upright while it charges and gushes, trembling a little
	// The flood dragon's frill of root wood: flat lamellae like gills, folded back at rest, fanned wide while it gushes
	if (!WoodFrill.IsEmpty())
	{
		const bool bFlaring = IsBreathing() || (Target.IsValid() && !bWithering && FireCountdown < 0.9f);
		FrillOpen = FMath::FInterpTo(FrillOpen, bFlaring ? 1.0f : 0.0f, DeltaSeconds, bFlaring ? 9.0f : 3.0f);
		for (int32 Index = 0; Index < WoodFrill.Num(); ++Index)
		{
			const float Around = FMath::Lerp(-1.45f, 1.45f, Index / float(WoodFrill.Num() - 1));
			const FVector Out(0.0f, FMath::Sin(Around), FMath::Cos(Around));
			// Rounded fin rays now (Boris 2026-12-18), with a slow wave running round them like fins under water
			const float Lean = FMath::Lerp(1.2f, 0.25f, FrillOpen) + 0.04f * FMath::Sin(Time * 9.0f + Index) * FrillOpen + 0.1f * FMath::Sin(Time * 2.0f - Index * 0.6f);
			const FVector Way = (Out * FMath::Cos(Lean) - FVector::ForwardVector * FMath::Sin(Lean)).GetSafeNormal();
			const float Length = (58.0f - 14.0f * FMath::Abs(Around) / 1.45f) * (0.85f + 0.25f * FrillOpen);
			const FVector Foot = FVector(-4.0f, 0.0f, 6.0f) + Out * 6.0f;
			// Wide across the ring, thin front to back, tapering to the tip
			const FVector Across = FVector::CrossProduct(Out, FVector::ForwardVector).GetSafeNormal();
			LayStrand(WoodFrill[Index], Foot, (Way - FVector::ForwardVector * 0.8f).GetSafeNormal() * Length, Foot + Way * Length, (Way - Out * 0.3f).GetSafeNormal() * Length,
				FVector2D(6.0f, 1.0f), FVector2D(4.5f, 0.35f), Across);
		}
	}
	if (!FrillPetals.IsEmpty())
	{
		const bool bFlaring = IsBreathing() || (Target.IsValid() && !bWithering && FireCountdown < 0.9f);
		FrillOpen = FMath::FInterpTo(FrillOpen, bFlaring ? 1.0f : 0.0f, DeltaSeconds, bFlaring ? 9.0f : 3.0f);
		const float PetalScale = FMath::Max(Plant->GetLook(bShadow)->PetalSize * 2.6f / 10.0f, 0.01f);
		for (int32 Index = 0; Index < FrillPetals.Num(); ++Index)
		{
			// From one jaw hinge over the skull to the other
			const float Around = FMath::Lerp(-1.45f, 1.45f, Index / float(FrillPetals.Num() - 1));
			const FVector Out(0.0f, FMath::Sin(Around), FMath::Cos(Around));
			const float Lean = FMath::Lerp(1.25f, 0.15f, FrillOpen) + 0.04f * FMath::Sin(Time * 9.0f + Index) * FrillOpen;
			const FVector Up = (Out * FMath::Cos(Lean) - FVector::ForwardVector * FMath::Sin(Lean)).GetSafeNormal();
			const FVector Face = FVector::ForwardVector;
			FrillPetals[Index]->SetRelativeLocationAndRotation(FVector(-12.0f, 0.0f, 6.0f) + Out * 16.0f, FRotationMatrix::MakeFromZX(Up, Face).Rotator());
			FrillPetals[Index]->SetRelativeScale3D(FVector(PetalScale * (0.75f + 0.35f * FrillOpen) * (1.0f - 0.25f * FMath::Abs(Around) / 1.45f)));
		}
	}

	// The steam gland: four Taublatt petals grow forward from the back of the throat round the glowing thistle, their inner
	// sides to it like a shut rose. While the dragon charges they press tight round it; through the jet their tips spread a
	// little and the steam streams out between them
	if (!GlandPetals.IsEmpty())
	{
		// The bulb of the flood dragon stays pressed tight through its jet, the pressure behind the opening
		const bool bGlandCharging = (Target.IsValid() && !bWithering && FireCountdown < 0.9f && !IsBreathing()) || (bFloodDragon && SunLeft > 0.0f);
		Squeeze = FMath::FInterpTo(Squeeze, bGlandCharging ? 1.0f : 0.0f, DeltaSeconds, bGlandCharging ? 4.0f : 8.0f);
		const float Spread = JetLeft > 0.0f ? 1.0f : 0.0f;
		const float PetalScale = FMath::Max(26.0f / 10.0f * (DragonPartner != nullptr ? DragonPartner->GetLook(bShadow)->PetalSize / 15.0f : 1.0f), 0.01f);
		const FVector Heart = MouthLocal - FVector(2.0f, 0.0f, 0.0f);
		for (int32 Index = 0; Index < GlandPetals.Num(); ++Index)
		{
			const float Around = Index * 2.0f * UE_PI / GlandPetals.Num() + UE_PI * 0.25f + 0.08f * FMath::Sin(Time * 2.0f + Index);
			const FVector Out(0.0f, FMath::Cos(Around), FMath::Sin(Around));
			// Lean of the petal out from the axis of the mouth: shut at rest, pressed while charging, spread through the jet
			const float Lean = FMath::DegreesToRadians(FMath::Lerp(14.0f, 2.0f, Squeeze) + 26.0f * Spread + 3.0f * FMath::Sin(Time * 3.1f + Index * 1.7f));
			const FVector Up = (FVector::ForwardVector * FMath::Cos(Lean) + Out * FMath::Sin(Lean)).GetSafeNormal();
			const FVector Outside = (Out - Up * FVector::DotProduct(Out, Up)).GetSafeNormal();
			const FVector Foot = Heart - FVector(12.0f, 0.0f, 0.0f) + Out * FMath::Lerp(7.0f, 5.0f, Squeeze);
			GlandPetals[Index]->SetRelativeLocationAndRotation(Foot, FRotationMatrix::MakeFromXZ(Outside, Up).Rotator());
			GlandPetals[Index]->SetRelativeScale3D(FVector(PetalScale * (1.0f - 0.08f * Squeeze)));
		}
	}

	// Root tufts and a few thistles along the lifted neck, bristling out of the snake
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Forward);
	const float NeckSize = Height / 200.0f * Appear;
	const FTransform& Transform = GetActorTransform();
	for (int32 Index = 0; Index < DragonManeStalks.Num(); ++Index)
	{
		USplineMeshComponent* Tuft = DragonManeStalks[Index];
		Tuft->SetVisibility(bShown);
		const int32 ThistleIndex = DragonDrumHeads + DragonSkullThistles + Index / 3;
		if (bSwampDragon)
		{
			Tuft->SetVisibility(false);
			if (DragonHeads.IsValidIndex(ThistleIndex))
			{
				DragonHeads[ThistleIndex]->SetVisibility(false);
			}
			continue;
		}
		if (!bShown)
		{
			if (Index % 3 == 1 && DragonHeads.IsValidIndex(ThistleIndex))
			{
				DragonHeads[ThistleIndex]->SetVisibility(false);
			}
			continue;
		}
		const float SideSign = Index % 2 == 0 ? 1.0f : -1.0f;
		const float Along = 2.0f + 0.95f * Index / FMath::Max(DragonNeckTufts - 1, 1);
		const FVector Root = GetHookCurve(Along);
		const float Sway = FMath::Sin(Time * 1.6f + Index * 0.7f) * 0.1f;
		const FVector Way = (FVector::UpVector * (0.6f + 0.3f * FMath::Frac(Index * 0.37f)) + Side * SideSign * (0.7f + Sway) - Forward * 0.4f).GetSafeNormal();
		const float Length = (16.0f + 10.0f * FMath::Frac(Index * 0.61f)) * NeckSize;
		const FVector Tip = Root + Way * Length;
		Tuft->SetStartAndEnd(Transform.InverseTransformPosition(Root), Transform.InverseTransformVectorNoScale(Way * Length),
			Transform.InverseTransformPosition(Tip), Transform.InverseTransformVectorNoScale((Way - FVector::UpVector * 0.5f).GetSafeNormal() * Length), false);
		// The thin root of the root wood is a few times thinner than the stalks of the plants
		const float TuftThick = bWoodTufts ? 3.0f : 1.0f;
		Tuft->SetStartScale(FVector2D(0.6f * NeckSize * TuftThick), false);
		Tuft->SetEndScale(FVector2D(0.06f * NeckSize * TuftThick), false);
		Tuft->UpdateMesh();

		if (Index % 3 == 1 && DragonHeads.IsValidIndex(ThistleIndex))
		{
			UStaticMeshComponent* Thistle = DragonHeads[ThistleIndex];
			Thistle->SetVisibility(true);
			Thistle->SetWorldLocationAndRotation(Root + Way * 4.0f * NeckSize, FRotationMatrix::MakeFromZ(Way).Rotator());
			Thistle->SetWorldScale3D(FVector(FMath::Max(HeadScale * 0.6f * NeckSize, 0.001f)));
		}
	}

	// The crest of scale plates rides the top of the neck, biggest over the middle
	for (int32 Plate = 0; Plate < DragonCrest.Num(); ++Plate)
	{
		USplineMeshComponent* Piece = DragonCrest[Plate];
		Piece->SetVisibility(bShown);
		if (!bShown)
		{
			continue;
		}
		const float T = 0.9f + 1.9f * Plate / FMath::Max(DragonCrest.Num() - 1, 1);
		const FVector Tangent = (GetHookCurve(FMath::Min(T + 0.03f, 3.0f)) - GetHookCurve(FMath::Max(T - 0.03f, 0.0f))).GetSafeNormal();
		FVector PlateSide = FVector::CrossProduct(Tangent, FVector::UpVector).GetSafeNormal();
		if (PlateSide.IsNearlyZero())
		{
			PlateSide = Side;
		}
		// The back of the neck is the side facing away from its bend
		FVector Back = FVector::CrossProduct(PlateSide, Tangent).GetSafeNormal();
		if (FVector::DotProduct(Back, FVector::UpVector - Forward * 0.5f) < 0.0f)
		{
			Back = -Back;
		}
		const float Rise = (8.0f + 9.0f * FMath::Sin(UE_PI * (T - 0.7f) / 2.3f)) * NeckSize;
		const float Round = (13.0f - 2.5f * T) * NeckSize;
		if (bFloodDragon)
		{
			// One soft dorsal fin along the back (Boris 2026-12-18): low overlapping pieces, broad along the neck and thin across,
			// raking back, a slow wave running down them
			const float Wave = FMath::Sin(Time * 1.8f - Plate * 0.7f);
			const FVector FinRoot = GetHookCurve(T) + Back * Round * 0.35f;
			const FVector FinWay = (Back - Tangent * 0.55f + PlateSide * 0.08f * Wave).GetSafeNormal();
			const float FinLength = Rise * 0.9f + Round * 0.5f;
			Piece->SetSplineUpDir(Transform.InverseTransformVectorNoScale(Tangent), false);
			Piece->SetStartAndEnd(Transform.InverseTransformPosition(FinRoot), Transform.InverseTransformVectorNoScale(Back * FinLength),
				Transform.InverseTransformPosition(FinRoot + FinWay * FinLength), Transform.InverseTransformVectorNoScale((FinWay - Tangent * 0.3f).GetSafeNormal() * FinLength), false);
			Piece->SetStartScale(FVector2D(0.4f * NeckSize, 5.5f * NeckSize), false);
			Piece->SetEndScale(FVector2D(0.15f * NeckSize, 4.0f * NeckSize), false);
			Piece->SetStartRoll(0.0f, false);
			Piece->SetEndRoll(0.0f, false);
			Piece->UpdateMesh();
			continue;
		}
		// Out of the back, raking back towards the foot like a dragon's spines
		// Rooted deep inside the neck and leaving it along its back, so no cut end shows; it bends out into the spine
		const FVector Root = GetHookCurve(T) + Back * Round * 0.15f;
		const FVector Way = (Back - Tangent * 0.35f).GetSafeNormal();
		const float Length = Rise * 2.4f + Round * 0.85f;
		// The pitch dragon carries cobs of the Harzkolben there instead (Boris 2026-12-19), placed by UpdatePitch
		if (bPitchDragon)
		{
			Piece->SetVisibility(false);
			PitchCrestRoot.SetNum(DragonCrest.Num());
			PitchCrestWay.SetNum(DragonCrest.Num());
			PitchCrestLength.SetNum(DragonCrest.Num());
			PitchCrestRoot[Plate] = Root;
			PitchCrestWay[Plate] = Way;
			PitchCrestLength[Plate] = Length;
			continue;
		}
		Piece->SetStartAndEnd(Transform.InverseTransformPosition(Root), Transform.InverseTransformVectorNoScale((Back * 0.6f - Tangent * 0.8f).GetSafeNormal() * Length),
			Transform.InverseTransformPosition(Root + Way * Length), Transform.InverseTransformVectorNoScale((Way - Tangent * 0.3f).GetSafeNormal() * Length), false);
		Piece->SetStartScale(FVector2D(2.0f * NeckSize), false);
		Piece->SetEndScale(FVector2D(0.08f * NeckSize), false);
		Piece->SetStartRoll(Plate * 0.9f, false);
		Piece->SetEndRoll(Plate * 0.9f + 0.8f, false);
		Piece->UpdateMesh();
	}

	// The water dragon's side fins: three pairs on the flanks of the neck, parallel, raking back and down, rowing slowly in turn
	for (int32 Fin = 0; Fin < SideFins.Num(); ++Fin)
	{
		USplineMeshComponent* Piece = SideFins[Fin];
		Piece->SetVisibility(bShown);
		if (!bShown)
		{
			continue;
		}
		const int32 Pair = Fin / 2;
		const float Sign = Fin % 2 == 0 ? 1.0f : -1.0f;
		const float T = 1.0f + 0.6f * Pair;
		const FVector Tangent = (GetHookCurve(FMath::Min(T + 0.03f, 3.0f)) - GetHookCurve(FMath::Max(T - 0.03f, 0.0f))).GetSafeNormal();
		FVector FinSide = FVector::CrossProduct(Tangent, FVector::UpVector).GetSafeNormal();
		if (FinSide.IsNearlyZero())
		{
			FinSide = Side;
		}
		FVector Back = FVector::CrossProduct(FinSide, Tangent).GetSafeNormal();
		if (FVector::DotProduct(Back, FVector::UpVector - Forward * 0.5f) < 0.0f)
		{
			Back = -Back;
		}
		const float Round = (13.0f - 2.5f * T) * NeckSize;
		const float Row = FMath::Sin(Time * 1.5f - Pair * 0.9f);
		const FVector Out = FinSide * Sign;
		const FVector FinRoot = GetHookCurve(T) + Out * Round * 0.7f;
		const FVector FinWay = (Out * 0.85f - Tangent * (0.8f + 0.15f * Row) - Back * (0.15f + 0.1f * Row)).GetSafeNormal();
		const float FinLength = Round * (2.3f - 0.3f * Pair);
		Piece->SetSplineUpDir(Transform.InverseTransformVectorNoScale(Tangent), false);
		Piece->SetStartAndEnd(Transform.InverseTransformPosition(FinRoot), Transform.InverseTransformVectorNoScale(Out * FinLength),
			Transform.InverseTransformPosition(FinRoot + FinWay * FinLength), Transform.InverseTransformVectorNoScale((FinWay - Tangent * 0.4f).GetSafeNormal() * FinLength), false);
		Piece->SetStartScale(FVector2D(0.35f * NeckSize, 3.0f * NeckSize), false);
		Piece->SetEndScale(FVector2D(0.12f * NeckSize, 4.2f * NeckSize), false);
		Piece->UpdateMesh();
	}

	// Dampfdrache: where its steam holes sit this frame, scattered over the neck (mostly its back and flanks), on each spine and
	// on the head among the horns
	VentPlaces.Reset();
	VentNormals.Reset();
	if (bSteamDragon && bShown)
	{
		// Along each spine a row of small holes on its flanks, left and right in turn, from its foot towards its tip
		for (USplineMeshComponent* CrestSpine : DragonCrest)
		{
			const FTransform& Along = CrestSpine->GetComponentTransform();
			const FVector From = Along.TransformPosition(CrestSpine->GetStartPosition());
			const FVector To = Along.TransformPosition(CrestSpine->GetEndPosition());
			const FVector Way = (To - From).GetSafeNormal();
			FVector Across = FVector::CrossProduct(Way, FVector::UpVector).GetSafeNormal();
			if (Across.IsNearlyZero())
			{
				Across = Side;
			}
			const FVector Over = FVector::CrossProduct(Across, Way).GetSafeNormal();
			for (int32 Hole = 0; Hole < SteamSpineVents; ++Hole)
			{
				const float At = 0.12f + 0.16f * Hole;
				const float Radius = 7.0f * FMath::Lerp(CrestSpine->GetStartScale().X, CrestSpine->GetEndScale().X, At) * 0.85f;
				const float Turn = (Hole % 2 == 0 ? 1.0f : -1.0f) * 1.0f;
				const FVector Out = (Over * FMath::Cos(Turn) + Across * FMath::Sin(Turn)).GetSafeNormal();
				VentPlaces.Add(FMath::Lerp(From, To, At) + Out * Radius);
				VentNormals.Add(Out);
			}
		}
		if (HeadFrame != nullptr)
		{
			const FTransform& Skull = HeadFrame->GetComponentTransform();
			for (int32 Index = 0; Index < SteamHeadVents; ++Index)
			{
				const float S = Index % 2 == 0 ? 1.0f : -1.0f;
				const int32 Row = Index / 2;
				// Two rows over the horns of the crown, running back from the brow
				const FVector Local(-1.0f - Row * 4.2f, S * (3.8f + Row * 1.3f), 17.5f - Row * 0.6f);
				const FVector NormalLocal = FVector(-0.3f, S * 0.45f, 1.0f).GetSafeNormal();
				VentPlaces.Add(Skull.TransformPosition(Local));
				VentNormals.Add(Skull.TransformVectorNoScale(NormalLocal));
			}
		}
	}

	// Erddrache: the stones sit half sunk in the neck, in the gaps between the spines, on both flanks and on the back
	const float RockSize = DragonStones.IsEmpty() ? 1.0f : FMath::Max(DragonStones[0]->GetStaticMesh()->GetBounds().SphereRadius * 2.0f, 1.0f);
	for (int32 Index = 0; Index < DragonStones.Num(); ++Index)
	{
		UStaticMeshComponent* Stone = DragonStones[Index];
		Stone->SetVisibility(bShown);
		if (!bShown)
		{
			continue;
		}
		const int32 Gap = Index / 3;
		const int32 Slot = Index % 3;
		const float T = 0.9f + 1.9f * (Gap + 0.35f + 0.3f * Slot / 2.0f) / FMath::Max(DragonCrest.Num() - 1, 1);
		const FVector Tangent = (GetHookCurve(FMath::Min(T + 0.03f, 3.0f)) - GetHookCurve(FMath::Max(T - 0.03f, 0.0f))).GetSafeNormal();
		FVector StoneSide = FVector::CrossProduct(Tangent, FVector::UpVector).GetSafeNormal();
		if (StoneSide.IsNearlyZero())
		{
			StoneSide = Side;
		}
		FVector Back = FVector::CrossProduct(StoneSide, Tangent).GetSafeNormal();
		if (FVector::DotProduct(Back, FVector::UpVector - Forward * 0.5f) < 0.0f)
		{
			Back = -Back;
		}
		const float Round = (13.0f - 2.5f * T) * NeckSize * 1.35f;
		const float Around = Slot == 0 ? 1.1f : Slot == 1 ? -1.1f : (Gap % 2 == 0 ? 0.5f : -0.5f) + 2.0f;
		const FVector Out = (StoneSide * FMath::Sin(Around) + Back * FMath::Cos(Around)).GetSafeNormal();
		const float StoneSize = Round * (Slot == 2 ? 1.5f : 2.0f) * (0.8f + 0.4f * FMath::Frac(Index * 0.618f));
		Stone->SetWorldLocationAndRotation(GetHookCurve(T) + Out * Round * 0.95f,
			(FRotationMatrix::MakeFromZX(Out, Tangent).Rotator() + FRotator(0.0f, Index * 47.0f, Index * 23.0f)));
		Stone->SetWorldScale3D(FVector(FMath::Max(StoneSize / RockSize, 0.001f)) * FVector(1.0f, 1.0f, 0.7f));
	}

	// Frostdrache: a cluster of ice crystals in each gap between the spines, splayed from one root on the back, and a crown of
	// them over the skull sweeping back
	{
		const int32 NeckCrystals = 7 * FMath::Max(DragonCrest.Num() - 1, 0);
		for (int32 Index = 0; Index < FrostCrystals.Num(); ++Index)
		{
			UStaticMeshComponent* Crystal = FrostCrystals[Index];
			Crystal->SetVisibility(bShown);
			if (!bShown)
			{
				continue;
			}
			if (Index < NeckCrystals)
			{
				const int32 Gap = Index / 7;
				const int32 Slot = Index % 7;
				const float T = 0.9f + 1.9f * (Gap + 0.5f) / FMath::Max(DragonCrest.Num() - 1, 1);
				const FVector Tangent = (GetHookCurve(FMath::Min(T + 0.03f, 3.0f)) - GetHookCurve(FMath::Max(T - 0.03f, 0.0f))).GetSafeNormal();
				FVector CrystalSide = FVector::CrossProduct(Tangent, FVector::UpVector).GetSafeNormal();
				if (CrystalSide.IsNearlyZero())
				{
					CrystalSide = Side;
				}
				FVector Back = FVector::CrossProduct(CrystalSide, Tangent).GetSafeNormal();
				if (FVector::DotProduct(Back, FVector::UpVector - Forward * 0.5f) < 0.0f)
				{
					Back = -Back;
				}
				const float Round = (13.0f - 2.5f * T) * NeckSize;
				// One tall in the middle, six splayed round it, alternating to the flanks and along the neck
				const float Around = Slot == 0 ? 0.0f : (Slot % 2 == 1 ? 1.0f : -1.0f) * (0.35f + 0.22f * ((Slot - 1) / 2));
				const float Lean = Slot == 0 ? 0.0f : ((Slot - 1) / 2 - 1) * 0.35f;
				const FVector Out = (CrystalSide * FMath::Sin(Around) + Back * FMath::Cos(Around)).GetSafeNormal();
				const FVector Way = (Out + Tangent * Lean - Tangent * 0.25f).GetSafeNormal();
				const float Length = Round * (Slot == 0 ? 4.2f : 2.3f + 0.8f * FMath::Frac(Index * 0.618f));
				PlaceIceStone(Crystal, GetHookCurve(T) + Out * Round * 0.55f, Way, Length * 1.15f, Index, 0.5f);
			}
			else if (HeadFrame != nullptr)
			{
				const int32 Slot = Index - NeckCrystals;
				const FTransform& Skull = HeadFrame->GetComponentTransform();
				const float S = Slot % 2 == 0 ? 1.0f : -1.0f;
				const int32 Row = Slot / 2;
				const FVector FootLocal(-4.0f - Row * 5.0f, S * (4.0f + Row * 1.8f), 18.0f + 2.0f * FMath::Sin(Row * 1.3f));
				const FVector WayLocal = FVector(-0.75f - Row * 0.04f, S * (0.25f + Row * 0.05f), 0.65f - Row * 0.06f).GetSafeNormal();
				const float Scale = Skull.GetScale3D().X;
				const float Length = (Row == 0 ? 50.0f : 38.0f - Row * 2.5f) * Scale;
				PlaceIceStone(Crystal, Skull.TransformPosition(FootLocal), Skull.TransformVectorNoScale(WayLocal), Length, Index, 0.5f);
			}
		}
	}

	// Feuerdrache: the glowing balls sit in the gaps between the spines, one on each flank
	for (int32 Index = 0; Index < DragonEmbers.Num(); ++Index)
	{
		UStaticMeshComponent* Ember = DragonEmbers[Index];
		// The pitch dragon has its cobs, no glowing balls
		Ember->SetVisibility(bShown && !bPitchDragon);
		if (!bShown)
		{
			continue;
		}
		const int32 Gap = Index / 2;
		const float SideSign = Index % 2 == 0 ? 1.0f : -1.0f;
		const float T = 0.9f + 1.9f * (Gap + 0.5f) / FMath::Max(DragonCrest.Num() - 1, 1);
		const FVector Tangent = (GetHookCurve(FMath::Min(T + 0.03f, 3.0f)) - GetHookCurve(FMath::Max(T - 0.03f, 0.0f))).GetSafeNormal();
		FVector EmberSide = FVector::CrossProduct(Tangent, FVector::UpVector).GetSafeNormal();
		if (EmberSide.IsNearlyZero())
		{
			EmberSide = Side;
		}
		FVector Back = FVector::CrossProduct(EmberSide, Tangent).GetSafeNormal();
		if (FVector::DotProduct(Back, FVector::UpVector - Forward * 0.5f) < 0.0f)
		{
			Back = -Back;
		}
		const float Round = (13.0f - 2.5f * T) * NeckSize;
		const FVector Out = (EmberSide * SideSign + Back * 0.8f).GetSafeNormal();
		const float Pulse = 1.0f + 0.12f * FMath::Sin(Time * 3.0f + Index * 1.7f);
		Ember->SetWorldLocationAndRotation(GetHookCurve(T) + Out * Round * 0.95f, FRotationMatrix::MakeFromZ(Out).Rotator());
		Ember->SetWorldScale3D(FVector(FMath::Max(HeadScale * 0.5f * NeckSize * Pulse, 0.001f)));
	}

	// The partner's roots wind up through the neck in their own colour, from the foot to the head, growing in with the head:
	// thin, crossing into a net, weaving in and out of the snake, with side shoots branching off (Boris 2026-11-19)
	if (!PartnerVines.IsEmpty())
	{
		const float Thick = Height / 200.0f;
		auto Frame = [this](float T, FVector& OutSide, FVector& OutUp)
		{
			const FVector Tangent = (GetHookCurve(FMath::Min(T + 0.02f, 3.0f)) - GetHookCurve(FMath::Max(T - 0.02f, 0.0f))).GetSafeNormal();
			OutSide = FVector::CrossProduct(Tangent, FVector::UpVector).GetSafeNormal();
			if (OutSide.IsNearlyZero())
			{
				OutSide = FVector::RightVector;
			}
			OutUp = FVector::CrossProduct(OutSide, Tangent).GetSafeNormal();
		};
		auto RootPoint = [&](int32 Root, float T)
		{
			FVector Side, Up;
			Frame(T, Side, Up);
			// Every other root winds the other way round, so they cross into a net; each weaves into the snake and out again
			const float Turn = Root % 2 == 0 ? 3.4f : -2.8f;
			const float Angle = Root * 2.0f * UE_PI / DragonPartnerRoots + T * Turn + Time * 0.25f * (Root % 2 == 0 ? 1.0f : -1.0f);
			const float Round = (10.0f + 5.0f * FMath::Sin(T * 6.5f + Root * 1.9f) - 2.0f * T / 3.0f) * Thick;
			return GetHookCurve(T) + (Side * FMath::Cos(Angle) + Up * FMath::Sin(Angle)) * Round;
		};
		const float Reach = 3.0f * FMath::SmoothStep(0.0f, 1.0f, Appear);

		// Short side shoots branching off each root, reaching out a little along the neck and bending back into it
		for (int32 Root = 0; Root < DragonPartnerRoots; ++Root)
		{
			for (int32 Spur = 0; Spur < DragonPartnerSpurs; ++Spur)
			{
				const int32 Slot = DragonPartnerRoots * DragonPartnerPieces + Root * DragonPartnerSpurs + Spur;
				if (!PartnerVines.IsValidIndex(Slot))
				{
					continue;
				}
				USplineMeshComponent* Shoot = PartnerVines[Slot];
				const float T = 0.4f + (Spur + 0.3f * Root / float(DragonPartnerRoots)) * 2.4f / DragonPartnerSpurs;
				const bool bShow = bShown && T < Reach;
				Shoot->SetVisibility(bShow);
				if (!bShow)
				{
					continue;
				}
				const FVector Start = RootPoint(Root, T);
				const FVector Middle = GetHookCurve(T);
				const FVector Out = (Start - Middle).GetSafeNormal();
				const FVector Along = (GetHookCurve(FMath::Min(T + 0.05f, 3.0f)) - GetHookCurve(FMath::Max(T - 0.05f, 0.0f))).GetSafeNormal();
				const float Length = (10.0f + 5.0f * ((Root + Spur) % 3)) * Thick;
				const FVector End = Start + (Out * 0.7f + Along * (Spur % 2 == 0 ? 0.7f : -0.7f)).GetSafeNormal() * Length;
				Shoot->SetStartAndEnd(Transform.InverseTransformPosition(Start), Transform.InverseTransformVectorNoScale((Out + Along * 0.3f) * Length),
					Transform.InverseTransformPosition(End), Transform.InverseTransformVectorNoScale((Along * (Spur % 2 == 0 ? 1.0f : -1.0f) - Out * 0.6f) * Length), false);
				Shoot->SetStartScale(FVector2D(0.3f * Thick), false);
				Shoot->SetEndScale(FVector2D(0.06f * Thick), false);
				Shoot->UpdateMesh();
			}
		}

		for (int32 Root = 0; Root < DragonPartnerRoots; ++Root)
		{
			for (int32 Piece = 0; Piece < DragonPartnerPieces; ++Piece)
			{
				USplineMeshComponent* Vine = PartnerVines[Root * DragonPartnerPieces + Piece];
				const float T0 = Reach * Piece / DragonPartnerPieces;
				const float T1 = Reach * (Piece + 1) / DragonPartnerPieces;
				const bool bShow = bShown && T1 > 0.05f;
				Vine->SetVisibility(bShow);
				if (!bShow)
				{
					continue;
				}
				const FVector P0 = RootPoint(Root, T0);
				const FVector P1 = RootPoint(Root, T1);
				const FVector S0 = (RootPoint(Root, FMath::Min(T0 + 0.05f, 3.0f)) - RootPoint(Root, FMath::Max(T0 - 0.05f, 0.0f))) / 0.1f * (T1 - T0);
				const FVector S1 = (RootPoint(Root, FMath::Min(T1 + 0.05f, 3.0f)) - RootPoint(Root, FMath::Max(T1 - 0.05f, 0.0f))) / 0.1f * (T1 - T0);
				Vine->SetStartAndEnd(Transform.InverseTransformPosition(P0), Transform.InverseTransformVectorNoScale(S0),
					Transform.InverseTransformPosition(P1), Transform.InverseTransformVectorNoScale(S1), false);
				// Thin roots, finer up towards the head
				Vine->SetStartScale(FVector2D(FMath::Lerp(0.55f, 0.28f, T0 / 3.0f) * Thick), false);
				Vine->SetEndScale(FVector2D(FMath::Lerp(0.55f, 0.28f, T1 / 3.0f) * Thick), false);
				Vine->SetStartRoll(Root * 2.0f + Piece * 1.3f, false);
				Vine->SetEndRoll(Root * 2.0f + Piece * 1.3f + 1.3f, false);
				Vine->UpdateMesh();
			}
		}
	}

	// Dampfdrache: little surges of water run up its turquoise roots, two or three close behind each other, swelling the root
	// as they pass; when one reaches the head, the steam boils out of the nozzles
	if (!PartnerPulses.IsEmpty() && !PartnerVines.IsEmpty())
	{
		const float Thick = Height / 200.0f;
		const float Reach = 3.0f * FMath::SmoothStep(0.0f, 1.0f, Appear);
		auto PulsePoint = [this, Thick, Time](int32 Root, float T)
		{
			const FVector Tangent = (GetHookCurve(FMath::Min(T + 0.02f, 3.0f)) - GetHookCurve(FMath::Max(T - 0.02f, 0.0f))).GetSafeNormal();
			FVector PulseSide = FVector::CrossProduct(Tangent, FVector::UpVector).GetSafeNormal();
			if (PulseSide.IsNearlyZero())
			{
				PulseSide = FVector::RightVector;
			}
			const FVector PulseUp = FVector::CrossProduct(PulseSide, Tangent).GetSafeNormal();
			// The same winding as the roots themselves
			const float Turn = Root % 2 == 0 ? 3.4f : -2.8f;
			const float Angle = Root * 2.0f * UE_PI / DragonPartnerRoots + T * Turn + Time * 0.25f * (Root % 2 == 0 ? 1.0f : -1.0f);
			const float Round = (10.0f + 5.0f * FMath::Sin(T * 6.5f + Root * 1.9f) - 2.0f * T / 3.0f) * Thick;
			return GetHookCurve(T) + (PulseSide * FMath::Cos(Angle) + PulseUp * FMath::Sin(Angle)) * Round;
		};
		for (int32 Root = 0; bShown && !bWithering && Root < PulseRootTimers.Num(); ++Root)
		{
			PulseRootTimers[Root] -= DeltaSeconds;
			if (PulseRootTimers[Root] > 0.0f)
			{
				continue;
			}
			PulseRootTimers[Root] = FMath::FRandRange(1.2f, 2.2f);
			// A little surge: two or three pulses close behind each other
			const int32 Count = FMath::RandRange(2, 3);
			int32 Started = 0;
			for (int32 Index = 0; Index < PulseAlong.Num() && Started < Count; ++Index)
			{
				// -1 marks a free pulse; one about to enter the root waits at a small negative place
				if (PulseAlong[Index] > -0.5f)
				{
					continue;
				}
				PulseAlong[Index] = -0.001f - 0.12f * Started;
				PulseRoot[Index] = Root;
				++Started;
			}
		}
		for (int32 Index = 0; Index < PartnerPulses.Num(); ++Index)
		{
			UStaticMeshComponent* Pulse = PartnerPulses[Index];
			if (PulseAlong[Index] < -0.5f || !bShown || Reach < 0.2f)
			{
				Pulse->SetVisibility(false);
				continue;
			}
			PulseAlong[Index] += DeltaSeconds * 1.7f;
			const float T = PulseAlong[Index];
			if (T >= Reach - 0.05f)
			{
				// Arrived at the head: the steam boils out of a few nozzles at once
				PulseAlong[Index] = -1.0f;
				Pulse->SetVisibility(false);
				for (int32 Kick = 0; Kick < 3 && !VentTimers.IsEmpty(); ++Kick)
				{
					VentTimers[FMath::RandRange(0, VentTimers.Num() - 1)] = 0.0f;
				}
				continue;
			}
			if (T <= 0.0f)
			{
				Pulse->SetVisibility(false);
				continue;
			}
			const FVector Here = PulsePoint(PulseRoot[Index], T);
			const FVector Way = (PulsePoint(PulseRoot[Index], FMath::Min(T + 0.03f, 3.0f)) - Here).GetSafeNormal();
			const float Fine = FMath::Lerp(1.0f, 0.6f, T / 3.0f);
			const float Fade = FMath::Min(T * 4.0f, 1.0f) * FMath::Min((Reach - T) * 5.0f, 1.0f);
			Pulse->SetVisibility(true);
			Pulse->SetWorldLocationAndRotation(Here, FRotationMatrix::MakeFromZ(Way).Rotator());
			Pulse->SetWorldScale3D(FVector(1.5f, 1.5f, 3.2f) * Fine * Thick * 4.0f / 100.0f);
			VaelEffects::SetLookGlow(Pulse, 4.0f * Fade);
		}
	}

	// Eyes sunk under the heavy brow, and the glow in the throat
	if (DragonGlows.Num() >= 3)
	{
		for (int32 Eye = 0; Eye < 2; ++Eye)
		{
			UStaticMeshComponent* Orb = DragonGlows[Eye];
			Orb->SetVisibility(bShown);
			// The swamp dragon's eyes sit high on its skull, like a crocodile's, just out of the mud
			Orb->SetWorldLocation(Head.TransformPosition(bSwampDragon ? FVector(20.0f, Eye == 0 ? 12.0f : -12.0f, 23.0f) : FVector(38.0f, Eye == 0 ? 13.0f : -13.0f, 13.0f)));
			Orb->SetWorldScale3D(FVector(FMath::Max(6.0f * Size / 100.0f, 0.001f)));
			VaelEffects::SetLookGlow(Orb, 3.0f + 4.0f * Jaw);
		}
		UStaticMeshComponent* Throat = DragonGlows[2];
		const float Heat = FMath::Clamp((Jaw - 0.1f) / 0.6f, 0.0f, 1.0f);
		Throat->SetVisibility(bShown && Heat > 0.03f);
		Throat->SetWorldLocation(Head.TransformPosition(MouthLocal - FVector(6.0f, 0.0f, 0.0f)));
		Throat->SetWorldScale3D(FVector(FMath::Max(16.0f * Size * Heat / 100.0f, 0.001f)));
		VaelEffects::SetLookGlow(Throat, 5.0f * Heat);
	}

	// While the head grows, sparks run from where the other Glutdistel sank in, into the foot and up the snake
	for (int32 Index = 0; Index < DragonSurgeOrbs; ++Index)
	{
		UStaticMeshComponent* Orb = DragonGlows.IsValidIndex(3 + Index) ? DragonGlows[3 + Index].Get() : nullptr;
		if (Orb == nullptr)
		{
			continue;
		}
		const float Way = DragonGrow * 1.5f - Index * 0.06f;
		const bool bRuns = Way > 0.0f && Way < 1.0f && !bWithering;
		Orb->SetVisibility(bRuns);
		if (!bRuns)
		{
			continue;
		}
		const FVector Place = Way < 0.25f
			? FMath::Lerp(FeedFrom, GetActorLocation(), Way / 0.25f) + FVector(0.0f, 0.0f, 8.0f + 20.0f * FMath::Sin(Way / 0.25f * UE_PI))
			: GetHookCurve((Way - 0.25f) / 0.75f * 3.0f);
		Orb->SetWorldLocation(Place);
		Orb->SetWorldScale3D(FVector(9.0f / 100.0f));
		VaelEffects::SetLookGlow(Orb, 6.0f);
	}

	// The drumfire: when the jaws tear open earth sprays out, then one thistle after the other round the ring, flat and
	// straight at the target
	AVaelCharacter* Gardener = GetGardener();
	if (bWithering)
	{
		BurstLeft = 0;
	}
	else if (BurstLeft > 0 && Gardener != nullptr)
	{
		if (!bSprayed && Jaw > 0.55f)
		{
			bSprayed = true;
			FVaelDebris Earth;
			Earth.Count = 34;
			Earth.Spread = 14.0f;
			Earth.Speed = 320.0f;
			Earth.Lift = 120.0f;
			Earth.Lifetime = 0.9f;
			Earth.MinSize = 1.5f;
			Earth.MaxSize = 5.0f;
			Earth.Color = FLinearColor(0.12f, 0.09f, 0.06f);
			Earth.bStones = true;
			Earth.Count *= 2;
			AVaelDebrisBurst::Spawn(Gardener, Head.TransformPosition(MouthLocal + FVector(30.0f, 0.0f, 0.0f)), Earth);
		}
		BurstTimer -= DeltaSeconds;
		if (Jaw > 0.6f && BurstTimer <= 0.0f)
		{
			BurstTimer = 0.075f;
			--BurstLeft;
			const int32 Index = NextDrum;
			NextDrum = (NextDrum + 1) % DragonDrumHeads;
			const float Angle = DrumAngle + Index * 2.0f * UE_PI / DragonDrumHeads;
			const FVector Muzzle = Head.TransformPosition(MouthLocal + FVector(16.0f, FMath::Cos(Angle) * 8.0f, FMath::Sin(Angle) * 8.0f));
			// The shots leave where the head looks (also down, it may hold its head high), so the fire sweeps with the neck
			const FVector Toward = FRotator(0.0f, FMath::FRandRange(-3.0f, 3.0f), 0.0f).RotateVector(GetCrownAxis().GetSafeNormal());
			// The pitch dragon spits lumps of pitch in an arc instead, every other shot
			if (bPitchDragon)
			{
				if (Index % 2 == 0)
				{
					const AActor* Aim = BurstTarget.Get();
					FVector Goal = Aim != nullptr ? Aim->GetActorLocation() - FVector(0.0f, 0.0f, Aim->GetSimpleCollisionHalfHeight()) : Muzzle + Toward * 900.0f;
					Goal += FVector(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f), 0.0f) * 110.0f;
					SpitPitch(Muzzle, Goal, FMath::Clamp(FVector::Dist2D(Muzzle, Goal) / 900.0f, 0.5f, 1.2f), false);
				}
			}
			else
			{
				VaelSymbiosis::FireShot(Gardener, Plant, Muzzle, Toward, BurstPower, bShadow, Settings->TowerShotScale * 0.85f, 0.6f);
				VaelSymbiosis::MuzzlePuff(this, Plant, Muzzle, bShadow, 0.8f);
			}
			if (DrumRegrow.IsValidIndex(Index))
			{
				DrumRegrow[Index] = 0.0f;
			}
			// Every shot knocks the head back on its neck
			BendVelocity -= Forward * 0.2f;
			NeckHeadVelocity -= Forward * 230.0f * Size / DragonHeadScale - FVector::UpVector * 60.0f * Size / DragonHeadScale;
		}
	}

	// The steam jet: once the jaws are open a puff leaves the gland every tenth of a second along where the head looks, so the
	// steam sweeps with the neck over the fan
	if (bWithering)
	{
		JetLeft = 0.0f;
	}
	else if (JetLeft > 0.0f && Gardener != nullptr && Jaw > 0.45f)
	{
		JetLeft -= DeltaSeconds;
		JetTimer -= DeltaSeconds;
		if (JetTimer <= 0.0f)
		{
			JetTimer = 0.1f;
			PuffSteam(Head.TransformPosition(MouthLocal + FVector(16.0f, 0.0f, 0.0f)), Forward, Height);
			NeckHeadVelocity -= Forward * 70.0f * Size / DragonHeadScale;
		}
		JetLeft = FMath::Max(JetLeft, 0.0f);
	}

	// The sun beam (or the water jet of the flood dragon): once the jaws are open it is lit out of the mouth and follows the head
	// over the fan until its time is out
	if (bFloodDragon)
	{
		SunMouth = Head.TransformPosition(MouthLocal + FVector(12.0f, 0.0f, 0.0f));
		if (SunShown > 0.05f)
		{
			NeckHeadVelocity -= Forward * 40.0f * DeltaSeconds * 10.0f * Size / DragonHeadScale;
		}
	}
	if (bSunDragon || bFloodDragon)
	{
		if (bWithering)
		{
			SunLeft = 0.0f;
		}
		if (SunLeft > 0.0f)
		{
			SunLeft = FMath::Max(SunLeft - DeltaSeconds, 0.0f);
			if (!bSunLit && Jaw > 0.45f && Gardener != nullptr)
			{
				bSunLit = true;
				SunBurnTimer = 0.0f;
				SunFireTimer = 0.0f;
				VaelSymbiosis::MuzzlePuff(this, DragonPartner != nullptr ? DragonPartner.Get() : Plant.Get(), SunMouth, bShadow, 1.2f);
			}
		}
		else
		{
			bSunLit = false;
		}
		UpdateSunBeam(DeltaSeconds, Height);
	}

	// The wings of the storm dragon
	if (bWingDragon)
	{
		UpdateWings(DeltaSeconds, Height);
	}
	if (bEarthDragon)
	{
		UpdateEarth(DeltaSeconds, Height);
	}
	if (bSwampDragon)
	{
		UpdateSwamp(DeltaSeconds, Height);
	}
	if (bPitchDragon)
	{
		UpdatePitch(DeltaSeconds, Height);
	}
	if (bPollenDragon)
	{
		UpdatePollen(DeltaSeconds, Height);
	}
	if (bFrostDragon)
	{
		UpdateFrost(DeltaSeconds, Height);
	}

	// The thunder: while it charges and breathes, arcs crackle between the tips of its blades; once the jaws are open lightning
	// strikes out of the throat, and a moment later a second, weaker strike follows
	if (bThunderDragon)
	{
		if (bWithering)
		{
			ThunderLeft = 0.0f;
		}
		const bool bCrackles = bShown && !bWithering && (ThunderLeft > 0.0f || (Target.IsValid() && FireCountdown < 0.9f));
		CrackleTimer -= DeltaSeconds;
		if (bCrackles && CrackleTimer <= 0.0f && BladeTips.Num() >= 2 && Gardener != nullptr)
		{
			CrackleTimer = FMath::FRandRange(0.06f, 0.14f);
			const int32 First = FMath::RandRange(0, BladeTips.Num() - 1);
			const int32 Second = (First + FMath::RandRange(1, BladeTips.Num() - 1)) % BladeTips.Num();
			AVaelLightningBolt::Spawn(this, Head.TransformPosition(BladeTips[First]), Head.TransformPosition(BladeTips[Second]), DragonThunderLight, 0.12f, 0.35f, false);
		}
		if (ThunderLeft > 0.0f && Gardener != nullptr)
		{
			ThunderLeft -= DeltaSeconds;
			ThunderTimer -= DeltaSeconds;
			if (ThunderStrikes > 0 && ThunderTimer <= 0.0f && Jaw > 0.5f)
			{
				StrikeThunder(Head.TransformPosition(MouthLocal + FVector(18.0f, 0.0f, 0.0f)), ThunderPower * (ThunderStrikes == 2 ? 1.0f : 0.55f), Height);
				--ThunderStrikes;
				ThunderTimer = 0.32f;
				NeckHeadVelocity -= Forward * 260.0f * Size / DragonHeadScale;
			}
			ThunderLeft = FMath::Max(ThunderLeft, 0.0f);
		}
	}

	if (VentCards != nullptr || !VentMouths.IsEmpty())
	{
		UpdateSteamVents(DeltaSeconds, Height);
	}
	if (JetCards != nullptr)
	{
		UpdateJetCards(DeltaSeconds, Head.TransformPosition(MouthLocal + FVector(14.0f, 0.0f, 0.0f)), Forward, Height);
	}

	// The bite: an enemy close to the foot is struck at; it draws back roaring, earth bursts at the foot, the head lunges out
	// on the stretched neck, the jaws snap shut on the prey (it burns and is thrown away), and the neck draws back
	BiteCooldown = FMath::Max(0.0f, BiteCooldown - DeltaSeconds);
	const FVector Base = GetActorLocation();
	const float Reach = Height * Settings->DragonBiteReach;
	if (BiteTime < 0.0f && BiteCooldown <= 0.0f && !IsBreathing() && Appear >= 0.99f && !bWithering && Gardener != nullptr && !bEarthDragon)
	{
		if (AActor* Prey = VaelSymbiosis::FindTarget(Gardener, Base, Reach))
		{
			BiteTime = 0.0f;
			BiteTarget = Prey;
			BitePoint = Prey->GetActorLocation();
			bBitten = false;
		}
		else
		{
			// Nothing close: look again in a moment
			BiteCooldown = 0.2f;
		}
	}
	if (BiteTime >= 0.0f)
	{
		const float BiteBefore = BiteTime;
		BiteTime += DeltaSeconds;
		if (const AActor* Prey = BiteTarget.Get(); Prey != nullptr && !bBitten)
		{
			// Strike where it stands, as far as the neck reaches
			FVector Way = Prey->GetActorLocation() - Base;
			const float Flat = FMath::Min(Way.Size2D(), Reach);
			Way = Way.GetSafeNormal2D() * Flat;
			BitePoint = Base + Way + FVector::UpVector * FMath::Max(Prey->GetActorLocation().Z - Base.Z, Height * 0.2f);
		}
		if (BiteBefore < 0.22f && BiteTime >= 0.22f && Gardener != nullptr)
		{
			FVaelDebris Earth;
			Earth.Count = 26;
			Earth.Spread = 50.0f;
			Earth.Speed = 260.0f;
			Earth.Lift = 220.0f;
			Earth.Lifetime = 0.9f;
			Earth.MinSize = 2.0f;
			Earth.MaxSize = 6.0f;
			Earth.Color = FLinearColor(0.12f, 0.09f, 0.06f);
			Earth.bStones = true;
			Earth.Count *= 2;
			AVaelDebrisBurst::Spawn(Gardener, Base + FVector(0.0f, 0.0f, 10.0f), Earth);
		}
		if (!bBitten && BiteTime >= 0.36f)
		{
			bBitten = true;
			AActor* Prey = BiteTarget.Get();
			const FVector Mouth = Head.TransformPosition(MouthLocal + FVector(20.0f, 0.0f, 0.0f));
			if (Gardener != nullptr && Prey != nullptr && FVector::Dist2D(Prey->GetActorLocation(), Base) <= Reach * 1.2f && UVaelCombatStatics::CanDamage(Gardener, Prey))
			{
				UVaelCombatStatics::DealDamage(Gardener, Prey, Settings->DragonBiteDamage, EVaelElement::Fire);
				UVaelCombatStatics::ApplyStatus(Gardener, Prey, EVaelStatus::Burning, Settings->DragonBiteBurnSeconds, 4.0f);
				if (AVaelCharacterBase* Bitten = Cast<AVaelCharacterBase>(Prey))
				{
					Bitten->ApplyKnockback((Prey->GetActorLocation() - Base).GetSafeNormal2D(), Settings->DragonBiteKnockback);
				}
				FVaelDebris Embers;
				Embers.Count = 20;
				Embers.Spread = 40.0f;
				Embers.Speed = 300.0f;
				Embers.Lift = 140.0f;
				Embers.Lifetime = 0.8f;
				Embers.MinSize = 2.0f;
				Embers.MaxSize = 6.0f;
				Embers.Color = VaelSymbiosis::GetColor(EVaelSymbiosis::Glutbusch);
				Embers.Glow = 5.0f;
				AVaelDebrisBurst::Spawn(Gardener, Mouth, Embers);
			}
			VaelSymbiosis::MuzzlePuff(this, Plant, Mouth, bShadow, 1.4f);
		}
		if (BiteTime >= 0.85f || bWithering)
		{
			BiteTime = -1.0f;
			BiteTarget = nullptr;
			BiteCooldown = Settings->DragonBiteInterval;
		}
	}
}

void AVaelPlantTower::UpdateDragonNeck(float DeltaSeconds, float Height)
{
	// A long frame must not blow the springs up
	const float Step = FMath::Min(DeltaSeconds, 0.04f);
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const FVector Up = FVector::UpVector;
	const float H = FMath::Max(Height, 1.0f);
	// The Erddrache lies mostly under the earth: its body grows from deep down and only its neck and head break out
	const FVector Ground = GetActorLocation();
	const FVector Base = bEarthDragon ? Ground - Up * H * Settings->DragonEarthSink : Ground;
	const float Time = GetWorld()->GetTimeSeconds();
	const float Seed = GetUniqueID() * 0.37f;

	// Idle it looks around now and then and lowers its head to sniff; with a target it watches it
	const float Idle = 1.0f - AimBlend;
	const float LookYaw = Idle * (0.45f * FMath::Sin(Time * 0.31f + Seed) + 0.2f * FMath::Sin(Time * 0.83f + Seed * 1.3f));
	const float Sniff = Idle * FMath::SmoothStep(0.55f, 0.95f, FMath::Sin(Time * 0.23f + Seed * 2.1f));

	// Before the drumfire it draws back and rears up like a cobra
	const bool bCharging = Target.IsValid() && !bWithering && FireCountdown < 0.7f && !IsBreathing() && BiteTime < 0.0f;
	Coil = FMath::FInterpTo(Coil, bCharging ? 1.0f : 0.0f, Step, bCharging ? 5.0f : 12.0f);

	// Through the drumfire the head sweeps from one side of the fan to the other; charging it already turns to where it begins
	const float SweepWidth = FMath::DegreesToRadians(Settings->DragonSweepDegrees);
	if (IsBreathing())
	{
		BurstAge += Step;
		const float Along = FMath::Clamp((BurstAge - 0.15f) / GetBreathSeconds(), 0.0f, 1.0f);
		Sweep = SweepWidth * FMath::Sin((Along - 0.5f) * UE_PI);
	}
	else
	{
		BurstAge = 0.0f;
		Sweep = FMath::FInterpTo(Sweep, bCharging ? -SweepWidth : 0.0f, Step, 4.0f);
	}
	const float Burst = IsBreathing() ? 1.0f : 0.0f;

	// The head roams freely round its roots (Boris 2026-11-19): idle it wanders all round the foot, high and low, looking out the
	// way it is turned; with a target it keeps circling, rising and sinking on the target's side, always facing it. It holds
	// still while it breathes so the fire leaves straight, and moves slower while it charges
	RoamTime += Step * (IsBreathing() ? 0.0f : (bCharging ? 0.35f : 1.0f));
	const float Roam = RoamTime;
	const AActor* Goal = Target.Get();
	const FVector Forward = HookForward(LookDirection);
	const float Aim = AimBlend;
	const float Wander = FMath::Lerp(1.7f * FMath::Sin(Roam * 0.11f + Seed) + 0.8f * FMath::Sin(Roam * 0.27f + Seed * 2.0f),
		0.75f * FMath::Sin(Roam * 0.33f + Seed) + 0.25f * FMath::Sin(Roam * 0.71f + Seed * 1.4f), Aim);
	const FVector Out = Forward.RotateAngleAxis(FMath::RadiansToDegrees(Wander), Up);
	float Reach = H * (FMath::Lerp(0.55f, 0.5f, Aim) + 0.22f * FMath::Sin(Roam * 0.19f + Seed * 3.0f));
	float Rise = H * (FMath::Lerp(0.95f, 0.8f, Aim) + 0.3f * FMath::Sin(Roam * 0.23f + Seed * 1.1f) + 0.1f * FMath::Sin(Roam * 0.61f + Seed));
	// The storm dragon stands upright with its head held high over its roots (Boris 2026-11-19)
	if (bWingDragon)
	{
		Reach = H * (0.22f + 0.12f * FMath::Sin(Roam * 0.19f + Seed));
		Rise = H * (1.3f + 0.08f * FMath::Sin(Roam * 0.23f + Seed));
	}
	FVector HeadGoal = Base + Out * Reach + Up * Rise;
	// Sniffing it lowers its snout towards the ground ahead
	HeadGoal += Out * H * 0.15f * Sniff - Up * H * 0.5f * Sniff;
	// Charging it draws back over its roots and rears up like a cobra; breathing it pushes out
	FVector GoalWay = Out;
	if (Goal != nullptr)
	{
		const FVector ToGoal = (Goal->GetActorLocation() - Base).GetSafeNormal2D();
		if (!ToGoal.IsNearlyZero())
		{
			GoalWay = ToGoal;
		}
	}
	HeadGoal = FMath::Lerp(HeadGoal, Base - GoalWay * H * 0.1f + Out * H * 0.12f + Up * H * 1.2f, 0.6f * Coil);
	HeadGoal += GoalWay * H * 0.12f * Burst;
	const FVector HeadWay = Out;

	// Where it looks: idle out the way it roams, glancing about; aiming at the target (down too), sweeping the fan as it breathes
	float Pitch = -0.15f - 0.55f * Sniff;
	FVector FacingWay = Out.RotateAngleAxis(FMath::RadiansToDegrees(LookYaw), Up);
	FVector AimFacing = FVector::ZeroVector;
	if (Goal != nullptr && Aim > 0.05f)
	{
		AimFacing = (Goal->GetActorLocation() + Up * 40.0f - NeckHead).GetSafeNormal().RotateAngleAxis(FMath::RadiansToDegrees(Sweep), Up);
		AimFacing.Z = FMath::Clamp(AimFacing.Z, -0.75f, 0.35f);
		AimFacing.Normalize();
	}
	float HeadStiffness = Settings->DragonNeckStiffness;

	// The bite: draw back and up, lunge out to the prey on the stretched neck, then back
	if (BiteTime >= 0.0f)
	{
		FVector ToPrey = BitePoint - Base;
		ToPrey.Z = 0.0f;
		const FVector PreyWay = ToPrey.IsNearlyZero() ? HeadWay : ToPrey.GetSafeNormal();
		if (BiteTime < 0.22f)
		{
			const float Draw = FMath::SmoothStep(0.0f, 0.22f, BiteTime);
			HeadGoal = FMath::Lerp(HeadGoal, Base + PreyWay * H * 0.3f + Up * H * 0.95f, Draw);
			FacingWay = PreyWay;
			Pitch = -0.35f;
		}
		else if (BiteTime < 0.5f)
		{
			HeadGoal = BitePoint - PreyWay * H * 0.15f + Up * H * 0.08f;
			FacingWay = (BitePoint - HeadGoal).GetSafeNormal();
			Pitch = 0.0f;
			HeadStiffness *= 5.0f;
		}
	}
	// The Erddrache's dive: it plunges its head into the earth, stays under while its jaws break out under the held enemy, and
	// comes up again
	const bool bDiving = bEarthDragon && DiveTime >= 0.0f;
	if (bDiving)
	{
		FVector ToPrey = DivePoint - Ground;
		ToPrey.Z = 0.0f;
		const FVector PreyWay = ToPrey.IsNearlyZero() ? HeadWay : ToPrey.GetSafeNormal();
		const FVector Under = Ground + PreyWay * H * 0.3f - Up * H * 0.7f;
		if (DiveTime < 0.5f)
		{
			HeadGoal = FMath::Lerp(HeadGoal + Up * H * 0.25f * FMath::Sin(DiveTime * UE_PI / 0.5f), Under, FMath::SmoothStep(0.15f, 0.5f, DiveTime));
			FacingWay = PreyWay;
			Pitch = FMath::Lerp(0.3f, -1.3f, FMath::SmoothStep(0.1f, 0.45f, DiveTime));
		}
		else if (DiveTime < 1.6f + GetDiveHold())
		{
			HeadGoal = Under;
			FacingWay = PreyWay;
			Pitch = -1.3f;
		}
		else
		{
			HeadGoal = FMath::Lerp(Under, HeadGoal, FMath::SmoothStep(1.6f + GetDiveHold(), 2.3f + GetDiveHold(), DiveTime));
		}
		HeadStiffness *= 2.0f;
	}
	if (!bDiving)
	{
		HeadGoal.Z = FMath::Max(HeadGoal.Z, bEarthDragon ? Ground.Z + H * 0.12f : Base.Z + H * 0.15f);
	}
	// The swamp dragon lies in wait like a crocodile: its head flat in the mud, only brow, eyes and the ridge of the snout
	// above it; the neck stays below
	if (bSwampDragon && !bDiving)
	{
		HeadGoal.Z = Ground.Z - SwampWaterline * H / 200.0f * DragonHeadScale * SwampHeadScale;
		Pitch = 0.0f;
	}
	// It keeps its head out of its gardener: roaming close by, it bends round her instead of through her
	if (const AActor* Keeper = GetInstigator())
	{
		const FVector Her = Keeper->GetActorLocation();
		FVector Away = HeadGoal - Her;
		Away.Z = 0.0f;
		const float Room = 130.0f + H * 0.35f;
		if (Away.SizeSquared() < FMath::Square(Room) && FMath::Abs(HeadGoal.Z - Her.Z) < 140.0f)
		{
			const FVector Push = Away.IsNearlyZero() ? (HeadGoal - Base).GetSafeNormal2D() : Away.GetSafeNormal();
			HeadGoal = Her + Push * Room + FVector(0.0f, 0.0f, HeadGoal.Z - Her.Z);
		}
	}
	FVector FacingGoal = FacingWay.GetSafeNormal2D() * FMath::Cos(Pitch) + Up * FMath::Sin(Pitch);
	if (BiteTime >= 0.22f && BiteTime < 0.5f)
	{
		FacingGoal = FacingWay;
	}
	else if (BiteTime < 0.0f && !bDiving && !AimFacing.IsNearlyZero())
	{
		FacingGoal = FMath::Lerp(FacingGoal.GetSafeNormal(), AimFacing, FMath::Clamp(Aim * 1.5f, 0.0f, 1.0f));
	}
	if (bSwampDragon && !bDiving && !FacingGoal.GetSafeNormal2D().IsNearlyZero())
	{
		FacingGoal = FacingGoal.GetSafeNormal2D();
	}

	// Bursting out of the earth (Boris 2026-11-19): the ground rumbles and cracks, the head breaks out of it and screws itself up,
	// the body slides out of the hole after it, it towers up high and roars, then settles into its own movement
	bool bUnderground = false;
	if (EmergeTime >= 0.0f)
	{
		const float Was = EmergeTime;
		EmergeTime += Step;
		const float T = EmergeTime;
		AVaelCharacter* Gardener = GetGardener();
		const FVector Side = FVector::CrossProduct(Up, Forward);
		auto Earth = [&](const FVector& At, int32 Count, float Speed, float Lift, float Spread)
		{
			FVaelDebris Clods;
			Clods.Count = Count;
			Clods.Spread = Spread;
			Clods.Speed = Speed;
			Clods.Lift = Lift;
			Clods.Lifetime = 1.1f;
			Clods.MinSize = 2.0f;
			Clods.MaxSize = 7.0f;
			Clods.Color = bSwampDragon ? FLinearColor(0.05f, 0.06f, 0.025f) : FLinearColor(0.14f, 0.1f, 0.07f);
			Clods.bStones = !bSwampDragon;
			Clods.bMud = bSwampDragon;
			Clods.Count = Count * 2;
			AVaelDebrisBurst::Spawn(Gardener, At, Clods);
		};
		// The rumble: earth jumps up here and there round the foot, the ground shakes a little
		EmergeRumble -= Step;
		if (T < 0.55f && EmergeRumble <= 0.0f && Gardener != nullptr)
		{
			EmergeRumble = 0.09f;
			const float Around = FMath::FRandRange(0.0f, 2.0f * UE_PI);
			Earth(Base + FVector(FMath::Cos(Around), FMath::Sin(Around), 0.0f) * FMath::FRandRange(10.0f, 60.0f) * H / 200.0f, 6, 120.0f, 90.0f, 10.0f);
			UVaelHitFeedbackSubsystem::Shake(this, 0.12f);
		}
		// The burst: the earth breaks open where it comes out
		if (Was < 0.55f && T >= 0.55f && Gardener != nullptr)
		{
			Earth(Base, 60, 420.0f, 520.0f, 45.0f * H / 200.0f);
			UVaelHitFeedbackSubsystem::Shake(this, 0.45f);
		}
		// While the body slides out, clods keep falling off it at the hole
		if (T >= 0.55f && T < 1.6f && EmergeRumble <= 0.0f && Gardener != nullptr)
		{
			EmergeRumble = 0.14f;
			Earth(Base + Up * 10.0f, 8, 180.0f, 220.0f, 25.0f);
		}

		FVector RiseGoal;
		FVector RiseFacing;
		if (T < 0.55f)
		{
			// Still under the ground, pushing up
			RiseGoal = Base - Up * H * (0.35f - 0.15f * T);
			RiseFacing = Up;
		}
		else if (T < 1.45f)
		{
			// Out, screwing itself up in a turn and a half
			const float RiseShare = FMath::SmoothStep(0.55f, 1.45f, T);
			const float Turn = RiseShare * 3.0f * UE_PI;
			const FVector Swirl = (Side * FMath::Cos(Turn) + Forward * FMath::Sin(Turn)) * H * 0.14f * (1.0f - RiseShare);
			RiseGoal = FMath::Lerp(Base - Up * H * 0.2f, Base + Up * H * 1.55f + Forward * H * 0.1f, RiseShare) + Swirl;
			RiseFacing = FMath::Lerp(Up, (Forward + Up * 0.4f).GetSafeNormal(), RiseShare).GetSafeNormal();
		}
		else
		{
			// Towering up, roaring at the sky, swaying
			RiseGoal = Base + Up * H * 1.5f + Forward * H * 0.15f + Side * FMath::Sin((T - 1.45f) * 5.0f) * H * 0.04f;
			RiseFacing = (Forward + Up * 0.45f).GetSafeNormal();
		}
		const float Settle = FMath::SmoothStep(2.2f, 3.2f, T);
		HeadGoal = FMath::Lerp(RiseGoal, HeadGoal, Settle);
		FacingGoal = FMath::Lerp(RiseFacing, FacingGoal.GetSafeNormal(), Settle);
		HeadStiffness *= FMath::Lerp(3.0f, 1.0f, Settle);
		bUnderground = T < 1.6f;
		if (T >= 3.2f)
		{
			EmergeTime = -1.0f;
		}
	}

	// The body: from the roots fast in the ground a curve rises and turns into the head; snake waves run along it, less while it
	// aims and hardly while it breathes. The joints follow their place on it late, the ones near the roots latest
	constexpr int32 Joints = 6;
	const float NeckLength = H * (bWingDragon ? 1.7f : 1.8f);
	const float Rest = NeckLength / (Joints - 1);
	const FVector Root = Base + Up * 4.0f;
	const float WaveAmount = H * 0.13f * (1.0f - 0.5f * Aim) * (1.0f - 0.7f * Burst) * (1.0f - 0.6f * Coil);
	auto BodyAt = [&](float S, const FVector& Head, const FVector& Facing)
	{
		const FVector Chord = Head - Root;
		FVector Flat = Chord.GetSafeNormal2D();
		if (Flat.IsNearlyZero())
		{
			Flat = Forward;
		}
		const FVector Side = FVector::CrossProduct(Up, Flat);
		// It rises from its roots leaning a little away from its head, like a snake rearing
		const FVector P1 = Root + Up * NeckLength * (bWingDragon ? 0.45f : 0.35f) - Flat * H * 0.12f;
		const FVector P2 = Head - Facing.GetSafeNormal() * NeckLength * 0.28f;
		const float T = 1.0f - S;
		const FVector Curve = Root * (T * T * T) + P1 * (3.0f * T * T * S) + P2 * (3.0f * T * S * S) + Head * (S * S * S);
		const float Envelope = FMath::Sin(S * UE_PI);
		return Curve + Side * WaveAmount * FMath::Sin(2.0f * UE_PI * 1.1f * S - Time * 1.7f + Seed) * Envelope
			+ Up * WaveAmount * 0.4f * FMath::Cos(2.0f * UE_PI * 0.8f * S - Time * 1.3f + Seed) * Envelope;
	};

	if (!bNeckPlaced || Spine.Num() != Joints)
	{
		bNeckPlaced = true;
		NeckHead = HeadGoal;
		NeckHeadVelocity = FVector::ZeroVector;
		HeadFacing = FacingGoal.GetSafeNormal();
		Spine.SetNum(Joints);
		SpineVelocity.Init(FVector::ZeroVector, Joints);
		for (int32 K = 0; K < Joints; ++K)
		{
			// Bursting out of the earth it starts coiled straight down in the ground below its roots
			Spine[K] = EmergeTime >= 0.0f ? Root - Up * Rest * 0.9f * K : BodyAt(K / float(Joints - 1), NeckHead, HeadFacing);
		}
		NeckHead = Spine[Joints - 1];
		NeckApex = Spine[2];
		NeckDip = Spine[3];
		return;
	}

	// Under the earth while it dives, the body follows the head straight down
	if (bEarthDragon && DiveTime >= 0.3f && DiveTime < 1.9f + GetDiveHold())
	{
		bUnderground = true;
	}
	// Damped springs: the head leads, the body follows late and overshoots a little
	auto Follow = [Step](FVector& Point, FVector& Velocity, const FVector& Goal, float Stiffness)
	{
		const float Damping = 2.0f * 0.7f * FMath::Sqrt(Stiffness);
		Velocity += ((Goal - Point) * Stiffness - Velocity * Damping) * Step;
		Point += Velocity * Step;
	};
	Follow(NeckHead, NeckHeadVelocity, HeadGoal, HeadStiffness);
	HeadFacing = FMath::VInterpNormalRotationTo(HeadFacing, FacingGoal.GetSafeNormal(), Step, BiteTime >= 0.0f ? 720.0f : 260.0f);
	for (int32 K = 1; K < Joints - 1; ++K)
	{
		const float S = K / float(Joints - 1);
		// Coming out of the hole the body follows the head straight through it
		const FVector BodyGoal = bUnderground ? FMath::Lerp(Root, NeckHead, S) : BodyAt(S, NeckHead, HeadFacing);
		Follow(Spine[K], SpineVelocity[K], BodyGoal, Settings->DragonNeckStiffness * (bUnderground ? 1.2f : 0.25f + 0.45f * S));
	}
	Spine[0] = Root;
	Spine[Joints - 1] = NeckHead;

	// The body keeps its length: no joint gets further from the one below than its piece allows (it may coil up shorter), and the
	// body stays off the ground; so the head can only go as far as the neck reaches
	for (int32 K = 1; K < Joints; ++K)
	{
		const FVector Piece = Spine[K] - Spine[K - 1];
		const float Length = Piece.Size();
		FVector Placed = Spine[K - 1] + (Length > KINDA_SMALL_NUMBER ? Piece / Length : Up) * FMath::Clamp(Length, Rest * 0.5f, Rest * 1.08f);
		if (K >= 2 && !bUnderground)
		{
			// Just out of the earth the last of the body rises smoothly off the ground instead of popping up
			const float Floor = Base.Z + H * 0.1f;
			if (Placed.Z < Floor)
			{
				Placed.Z = EmergeTime >= 0.0f ? FMath::Lerp(Placed.Z, Floor, FMath::Min(1.0f, Step * 5.0f)) : Floor;
			}
		}
		const FVector Correction = Placed - Spine[K];
		Spine[K] = Placed;
		FVector& Velocity = K == Joints - 1 ? NeckHeadVelocity : SpineVelocity[K];
		if (!Correction.IsNearlyZero())
		{
			// What pushes against the length is lost
			const FVector Against = Correction.GetSafeNormal();
			Velocity -= Against * FMath::Min(FVector::DotProduct(Velocity, Against), 0.0f);
		}
	}
	NeckHead = Spine[Joints - 1];
	NeckApex = Spine[2];
	NeckDip = Spine[3];

	// The Erddrache tears the earth open where its body breaks through the ground, and earth falls off it as it moves
	if (bEarthDragon && DragonGrow > 0.5f)
	{
		EarthTear -= Step;
		AVaelCharacter* Gardener = GetGardener();
		if (EarthTear <= 0.0f && Gardener != nullptr)
		{
			EarthTear = 0.2f;
			for (int32 K = 1; K < Joints; ++K)
			{
				const float Below = Ground.Z - Spine[K - 1].Z;
				const float Above = Spine[K].Z - Ground.Z;
				if ((Below >= 0.0f) != (Above < 0.0f))
				{
					continue;
				}
				const float Share = FMath::Clamp(Below / FMath::Max(Below + Above, 1.0f), 0.0f, 1.0f);
				FVector Hole = FMath::Lerp(Spine[K - 1], Spine[K], Share);
				Hole.Z = Ground.Z;
				const float Moving = FMath::Clamp(SpineVelocity.IsValidIndex(K) ? SpineVelocity[K].Size() / 150.0f : 0.0f, 0.2f, 1.5f);
				FVaelDebris Clods;
				Clods.Count = FMath::RoundToInt(6.0f * Moving);
				Clods.Spread = H * 0.12f;
				Clods.Speed = 120.0f * Moving;
				Clods.Lift = 160.0f * Moving;
				Clods.Lifetime = 1.0f;
				Clods.MinSize = 3.0f;
				Clods.MaxSize = 9.0f;
				Clods.Color = bSwampDragon ? FLinearColor(0.05f, 0.06f, 0.025f) : FLinearColor(0.14f, 0.1f, 0.07f);
				Clods.bStones = !bSwampDragon;
				Clods.bMud = bSwampDragon;
				Clods.Count *= 2;
				AVaelDebrisBurst::Spawn(Gardener, Hole, Clods);
			}
		}
	}
}

void AVaelPlantTower::LaySpine(float Height, float NeckSlim)
{
	const int32 Joints = Spine.Num();
	const int32 Segments = Joints - 1;
	if (Joints < 3 || SpinePieces.Num() < Segments * 2)
	{
		return;
	}
	const int32 Vines = SpinePieces.Num() / Segments - 1;
	const FTransform& Transform = GetActorTransform();
	const float Size = FMath::Max(Height / 200.0f, 0.05f);
	const float Seed = GetUniqueID() * 0.3f;

	// Frames along the body, carried from joint to joint without twisting; the last one turns into the facing of the head
	TArray<FVector, TInlineAllocator<8>> Tangents, Normals, Binormals;
	for (int32 K = 0; K < Joints; ++K)
	{
		FVector Tangent = (Spine[FMath::Min(K + 1, Segments)] - Spine[FMath::Max(K - 1, 0)]).GetSafeNormal();
		if (K == Segments)
		{
			Tangent = (Tangent + HeadFacing).GetSafeNormal();
		}
		const FVector Before = K == 0 ? (FMath::Abs(Tangent.Z) < 0.9f ? FVector::UpVector : FVector::ForwardVector) : Normals[K - 1];
		const FVector Normal = (Before - Tangent * FVector::DotProduct(Before, Tangent)).GetSafeNormal();
		Tangents.Add(Tangent);
		Normals.Add(Normal);
		Binormals.Add(FVector::CrossProduct(Tangent, Normal));
	}

	// Each vine winds round the body, spread wide at the roots and close at the nape, where it runs into the skull; the core in
	// the middle fills the gaps between them
	for (int32 Vine = 0; Vine <= Vines; ++Vine)
	{
		const bool bCore = Vine == Vines;
		TArray<FVector, TInlineAllocator<8>> Points;
		TArray<float, TInlineAllocator<8>> Rolls;
		for (int32 K = 0; K < Joints; ++K)
		{
			const float Along = K / float(Segments);
			const float Angle = Vine * 2.0f * UE_PI / FMath::Max(Vines, 1) + Along * 4.2f + Seed;
			const float Round = bCore ? 0.0f : FMath::Lerp(K == 0 ? 15.0f : 10.0f, 4.0f, Along) * Size * (bEarthDragon ? 1.35f : 1.0f);
			FVector Point = Spine[K] + (Normals[K] * FMath::Cos(Angle) + Binormals[K] * FMath::Sin(Angle)) * Round;
			// Into the ground at the roots
			if (K == 0)
			{
				Point.Z -= 8.0f * Size;
			}
			Points.Add(Point);
			Rolls.Add(Angle);
		}
		for (int32 K = 0; K < Segments; ++K)
		{
			USplineMeshComponent* Piece = SpinePieces[Vine * Segments + K];
			if (Piece == nullptr)
			{
				continue;
			}
			const FVector T0 = (Points[FMath::Min(K + 1, Segments)] - Points[FMath::Max(K - 1, 0)]) * (K == 0 ? 1.0f : 0.5f);
			const FVector T1 = K + 1 == Segments ? Tangents[Segments] * FVector::Dist(Points[K], Points[K + 1])
				: (Points[K + 2] - Points[K]) * 0.5f;
			const float Thick0 = FMath::Lerp(3.0f, 1.6f, K / float(Segments)) * NeckSlim * (bCore ? 1.6f : 1.0f) * (bEarthDragon ? 1.4f : 1.0f);
			const float Thick1 = FMath::Lerp(3.0f, 1.6f, (K + 1) / float(Segments)) * NeckSlim * (bCore ? 1.6f : 1.0f) * (bEarthDragon ? 1.4f : 1.0f);
			Piece->SetStartAndEnd(Transform.InverseTransformPosition(Points[K]), Transform.InverseTransformVectorNoScale(T0),
				Transform.InverseTransformPosition(Points[K + 1]), Transform.InverseTransformVectorNoScale(T1), false);
			Piece->SetStartScale(FVector2D(Thick0), false);
			Piece->SetEndScale(FVector2D(Thick1), false);
			Piece->SetStartRoll(Rolls[K], false);
			Piece->SetEndRoll(Rolls[K + 1], false);
			Piece->UpdateMesh();
		}
	}

	// Roots spreading out from the foot and down into the ground, holding it fast
	for (int32 Index = 0; Index < GroundRoots.Num(); ++Index)
	{
		const float Angle = Index * 2.0f * UE_PI / GroundRoots.Num() + Seed * 2.0f + 0.3f * FMath::Sin(Index * 2.7f);
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
		// They spread out of the cracked earth while the dragon bursts out
		const float Spread = EmergeTime >= 0.0f ? FMath::SmoothStep(0.5f, 1.8f, EmergeTime) : 1.0f;
		const float Length = FMath::Max((55.0f + 25.0f * FMath::Frac(Index * 0.618f)) * Size * Spread, 1.0f);
		const FVector Start = Spine[0] + Out * 10.0f * Size + FVector(0.0f, 0.0f, 10.0f * Size);
		const FVector End = Spine[0] + Out * Length - FVector(0.0f, 0.0f, 14.0f * Size);
		USplineMeshComponent* Root = GroundRoots[Index];
		Root->SetStartAndEnd(Transform.InverseTransformPosition(Start), Transform.InverseTransformVectorNoScale((Out * 0.7f - FVector::UpVector * 0.4f) * Length),
			Transform.InverseTransformPosition(End), Transform.InverseTransformVectorNoScale((Out - FVector::UpVector * 0.6f) * Length), false);
		Root->SetStartScale(FVector2D(2.2f * NeckSlim), false);
		Root->SetEndScale(FVector2D(0.5f * NeckSlim), false);
		Root->SetStartRoll(Angle, false);
		Root->SetEndRoll(Angle + 1.5f, false);
		Root->UpdateMesh();
	}
}

float AVaelPlantTower::GetBreathSeconds() const
{
	return bSteamDragon || bFrostDragon ? UVaelFloromantSettings::Get()->DragonSteamSeconds : bThunderDragon ? UVaelFloromantSettings::Get()->DragonThunderSeconds : bSunDragon ? UVaelFloromantSettings::Get()->DragonSunSeconds : bWingDragon ? 0.6f : bFloodDragon ? UVaelFloromantSettings::Get()->DragonFloodSeconds : DragonDrumHeads * 0.075f;
}

void AVaelPlantTower::PuffSteam(const FVector& Mouth, const FVector& Way, float Height)
{
	AVaelCharacter* Gardener = GetGardener();
	if (Gardener == nullptr)
	{
		return;
	}
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const float Grown = FMath::Max(Height / 200.0f, 0.1f);
	const float Reach = Settings->DragonSteamReach * Grown;
	const float Width = Settings->DragonSteamWidth * Grown;
	const FVector Flat = Way.GetSafeNormal2D();
	++JetPuffs;

	// Whoever stands in the jet is scalded, a tenth of a second at a time
	for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
	{
		AVaelCharacterBase* Enemy = *It;
		if (!UVaelCombatStatics::CanDamage(Gardener, Enemy))
		{
			continue;
		}
		const FVector To = Enemy->GetActorLocation() - Mouth;
		const float Along = FVector::DotProduct(FVector(To.X, To.Y, 0.0f), Flat);
		const float Aside = FMath::Abs(FVector::CrossProduct(Flat, FVector(To.X, To.Y, 0.0f)).Z);
		// The jet widens a little as it flies
		if (Along > 0.0f && Along < Reach && Aside < Width * (0.6f + 0.6f * Along / Reach) && bFrostDragon)
		{
			// The frost breath bites with cold and slows; whoever stays in it long enough freezes, a wet one at once
			UVaelCombatStatics::DealDamage(Gardener, Enemy, Settings->DragonSteamDamagePerSecond * 0.1f * JetPower * 0.6f, EVaelElement::Water);
			if (!UVaelCombatStatics::HasStatus(Enemy, EVaelStatus::Frozen))
			{
				float& Exposure = FrostExposure.FindOrAdd(TWeakObjectPtr<AActor>(Enemy));
				Exposure += 0.1f;
				if (Exposure >= Settings->DragonFrostFreezeAfter || UVaelCombatStatics::HasStatus(Enemy, EVaelStatus::Wet))
				{
					UVaelCombatStatics::ApplyStatus(Gardener, Enemy, EVaelStatus::Frozen, Settings->DragonFrostFreezeSeconds);
					UVaelCombatTextSubsystem::PostReaction(Enemy, NSLOCTEXT("VaelPlantTower", "FrostFreeze", "Eingefroren!"));
					Exposure = 0.0f;
				}
				else
				{
					UVaelCombatStatics::ApplyStatus(Gardener, Enemy, EVaelStatus::Slowed, Settings->DragonFrostSlowSeconds);
				}
			}
		}
		else if (Along > 0.0f && Along < Reach && Aside < Width * (0.6f + 0.6f * Along / Reach))
		{
			UVaelCombatStatics::DealDamage(Gardener, Enemy, Settings->DragonSteamDamagePerSecond * 0.1f * JetPower, EVaelElement::Fire);
		}
	}

	if (DragonPartner != nullptr && JetPuffs % 2 == 1)
	{
		VaelSymbiosis::MuzzlePuff(this, DragonPartner, Mouth, bShadow, 1.0f);
	}

	// The frost breath leaves no steam: where it comes down, ice spikes shoot out of the frozen ground
	if (bFrostDragon)
	{
		// Each puff lays hoarfrost where the breath brushes the ground, on a free spot along its way, so a film of frost
		// spreads over all of it
		if (!FrostPatches.IsEmpty())
		{
			const FVector PatchSide = FVector::CrossProduct(FVector::UpVector, Flat);
			FVector Place = Mouth + Flat * Reach * FMath::FRandRange(0.3f, 1.0f) + PatchSide * FMath::FRandRange(-0.5f, 0.5f) * Width;
			FHitResult Ground;
			if (VaelGround::TraceGround(GetWorld(), Place + FVector(0.0f, 0.0f, 300.0f), Place - FVector(0.0f, 0.0f, 1200.0f), Ground, this))
			{
				Place = Ground.ImpactPoint;
				const float Radius = Width * FMath::FRandRange(0.7f, 1.1f);
				int32 Free = INDEX_NONE;
				float Oldest = -1.0f;
				bool bCovered = false;
				for (int32 Index = 0; Index < FrostPatches.Num(); ++Index)
				{
					const FFrostPatch& Patch = FrostPatches[Index];
					if (Patch.Age < 0.0f)
					{
						Free = Free == INDEX_NONE || FrostPatches[Free].Age >= 0.0f ? Index : Free;
						continue;
					}
					if (FVector::Dist2D(Patch.At, Place) < (Patch.Radius + Radius) * 0.45f && Patch.Age < Settings->DragonFrostFilmSeconds - 1.5f)
					{
						bCovered = true;
						break;
					}
					if ((Free == INDEX_NONE || FrostPatches[Free].Age >= 0.0f) && Patch.Age > Oldest)
					{
						Oldest = Patch.Age;
						Free = Index;
					}
				}
				if (!bCovered && Free != INDEX_NONE)
				{
					FFrostPatch& Patch = FrostPatches[Free];
					Patch.At = Place;
					Patch.Age = 0.0f;
					Patch.Radius = Radius;
					Patch.Seed = FMath::Rand();
				}
			}
		}
		if (JetPuffs % 4 == 2)
		{
			FVector Place = Mouth + Flat * Reach * FMath::FRandRange(0.55f, 0.9f);
			FHitResult Ground;
			if (VaelGround::TraceGround(GetWorld(), Place + FVector(0.0f, 0.0f, 300.0f), Place - FVector(0.0f, 0.0f, 1200.0f), Ground, this))
			{
				Place = Ground.ImpactPoint;
			}
			FrostBloomAt = Place;
			FrostBloomAge = 0.0f;
		}
		return;
	}

	// Every third puff leaves a cloud of scalding steam where the jet comes down, streaming out of the jaws to it (like the
	// steam the mage blows): it blinds and burns whoever stands in it, and puts out fires
	if (JetPuffs % 3 == 1)
	{
		FVector Place = Mouth + Flat * Reach * FMath::FRandRange(0.6f, 0.95f);
		FHitResult Ground;
		if (VaelGround::TraceGround(GetWorld(), Place + FVector(0.0f, 0.0f, 300.0f), Place - FVector(0.0f, 0.0f, 1200.0f), Ground, this))
		{
			Place = Ground.ImpactPoint;
		}
		if (AVaelGroundArea* Cloud = AVaelGroundArea::SpawnArea(GetWorld(), Place, EVaelElement::Water, Settings->DragonSteamCloudRadius * FMath::Sqrt(Grown),
			Settings->DragonSteamCloudSeconds, Settings->DragonSteamCloudDamage * JetPower, Gardener, true, EVaelGroundEffect::Blind))
		{
			Cloud->SetBreathOrigin(Mouth, Flat);
		}
	}
}

void AVaelPlantTower::UpdateJetCards(float DeltaSeconds, const FVector& Mouth, const FVector& Way, float Height)
{
	const float Grown = FMath::Max(Height / 200.0f, 0.1f);
	const FVector Flat = Way.GetSafeNormal2D();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Flat);

	// While the jet runs, new cards are born at the gland, many a second, flying out fast with a little scatter
	if (JetLeft > 0.0f && Jaw > 0.45f && !bWithering)
	{
		JetSpawnDebt += DeltaSeconds * DragonJetRate;
		for (int32 Index = 0; Index < JetCardAges.Num() && JetSpawnDebt >= 1.0f; ++Index)
		{
			if (JetCardAges[Index] >= 0.0f)
			{
				continue;
			}
			JetSpawnDebt -= 1.0f;
			JetCardAges[Index] = 0.0f;
			JetCardPlaces[Index] = Mouth + Side * FMath::FRandRange(-4.0f, 4.0f) * Grown;
			const FVector Scatter = Side * FMath::FRandRange(-0.12f, 0.12f) + FVector::UpVector * FMath::FRandRange(-0.08f, 0.05f);
			JetCardVelocities[Index] = (Flat + Scatter).GetSafeNormal() * DragonJetSpeed * Grown * FMath::FRandRange(0.85f, 1.1f);
		}
		JetSpawnDebt = FMath::Min(JetSpawnDebt, 2.0f);
	}
	else
	{
		JetSpawnDebt = 0.0f;
	}

	// Each card slows in the air, sinks a little at first and then rises as the steam cools; it swells and fades like the
	// mage's breath of steam
	const float Drag = FMath::Exp(-2.4f * DeltaSeconds);
	for (int32 Index = 0; Index < JetCardAges.Num(); ++Index)
	{
		if (JetCardAges[Index] < 0.0f)
		{
			JetCards->SetCard(Index, FVector::ZeroVector, 1.0f, 0.0f);
			continue;
		}
		JetCardAges[Index] += DeltaSeconds;
		const float Life = JetCardAges[Index] / DragonJetLife;
		if (Life >= 1.0f)
		{
			JetCardAges[Index] = -1.0f;
			JetCards->SetCard(Index, FVector::ZeroVector, 1.0f, 0.0f);
			continue;
		}
		JetCardVelocities[Index] = JetCardVelocities[Index] * Drag + FVector::UpVector * 70.0f * Grown * DeltaSeconds;
		JetCardPlaces[Index] += JetCardVelocities[Index] * DeltaSeconds;
		const float Swell = 1.0f - FMath::Square(1.0f - Life);
		const float Fade = FMath::Min(Life * 10.0f, 1.0f) * FMath::Pow(1.0f - Life, 1.3f);
		JetCards->SetCard(Index, JetCardPlaces[Index], FMath::Lerp(DragonJetBirthSize, DragonJetEndSize, Swell) * (bFrostDragon ? 0.8f : 1.0f) * Grown, DragonJetSolid * Fade * (bFrostDragon ? 0.8f : 1.0f));
	}
	JetCards->Commit();

	// The glints of cold: every other card of the frost breath carries a tiny light-blue spark that twinkles inside it
	const float Time = GetWorld()->GetTimeSeconds();
	for (int32 Index = 0; Index < FrostGlints.Num(); ++Index)
	{
		UStaticMeshComponent* Glint = FrostGlints[Index];
		const int32 Card = Index * 2 + 1;
		const bool bAlive = JetCardAges.IsValidIndex(Card) && JetCardAges[Card] >= 0.0f;
		Glint->SetVisibility(bAlive);
		if (!bAlive)
		{
			continue;
		}
		const float Life = JetCardAges[Card] / DragonJetLife;
		const float Swirl = Index * 2.39996f + Time * (1.5f + 0.3f * (Index % 4));
		const float Out = FMath::Lerp(DragonJetBirthSize, DragonJetEndSize, 1.0f - FMath::Square(1.0f - Life)) * 0.28f * Grown;
		const FVector Offset = (Side * FMath::Cos(Swirl) + FVector::UpVector * FMath::Sin(Swirl * 1.3f)) * Out;
		const float Twinkle = FMath::Max(0.0f, FMath::Sin(Time * (17.0f + Index % 5 * 3.0f) + Index * 1.7f));
		Glint->SetWorldLocation(JetCardPlaces[Card] + Offset);
		Glint->SetWorldScale3D(FVector((1.2f + 2.2f * Twinkle) * Grown * (1.0f - Life * 0.6f) / 100.0f));
		VaelEffects::SetLookGlow(Glint, (3.0f + 9.0f * Twinkle) * (1.0f - Life));
	}
}

void AVaelPlantTower::UpdateSteamVents(float DeltaSeconds, float Height)
{
	const float Grown = FMath::Max(Height / 200.0f, 0.1f);
	const float Time = GetWorld()->GetTimeSeconds();
	const bool bLive = !bWithering && !VentPlaces.IsEmpty();
	// The holes themselves: flat hot mouths, breathing a little brighter while steam wells out
	for (int32 Index = 0; Index < VentMouths.Num(); ++Index)
	{
		UStaticMeshComponent* Mouth = VentMouths[Index];
		const bool bThere = bLive && VentPlaces.IsValidIndex(Index);
		Mouth->SetVisibility(bThere);
		if (!bThere)
		{
			continue;
		}
		const float Size = 2.4f * Grown * (0.85f + 0.3f * FMath::Frac(Index * 0.7548f));
		Mouth->SetWorldLocationAndRotation(VentPlaces[Index] + VentNormals[Index] * 0.4f * Grown, FRotationMatrix::MakeFromZ(VentNormals[Index]).Rotator());
		Mouth->SetWorldScale3D(FVector(Size, Size, Size * 0.3f) / 100.0f);
		VaelEffects::SetLookGlow(Mouth, 2.2f + 0.8f * FMath::Sin(Time * 1.3f + Index * 2.1f));
	}
	if (VentCards == nullptr)
	{
		return;
	}

	const float Drag = FMath::Exp(-3.5f * DeltaSeconds);
	for (int32 Card = 0; Card < VentCardAges.Num(); ++Card)
	{
		if (VentCardAges[Card] < 0.0f)
		{
			VentCards->SetCard(Card, FVector::ZeroVector, 1.0f, 0.0f);
			continue;
		}
		VentCardAges[Card] += DeltaSeconds;
		const float Life = VentCardAges[Card] / SteamVentLife;
		if (Life >= 1.0f)
		{
			VentCardAges[Card] = -1.0f;
			VentCards->SetCard(Card, FVector::ZeroVector, 1.0f, 0.0f);
			continue;
		}
		// Shot out fast, braking quickly, then rising as it cools
		const FVector Sway(FMath::Sin(Time * 0.9f + Card * 1.3f), FMath::Cos(Time * 0.7f + Card * 0.9f), 0.0f);
		VentCardVelocities[Card] = VentCardVelocities[Card] * Drag + (FVector::UpVector * 30.0f + Sway * 4.0f) * Grown * DeltaSeconds;
		VentCardPlaces[Card] += VentCardVelocities[Card] * DeltaSeconds;
		// Thin at the nozzle, opening only at its end
		const float Swell = Life * Life;
		const float Fade = FMath::SmoothStep(0.0f, 0.06f, Life) * FMath::Pow(1.0f - Life, 1.3f);
		VentCards->SetCard(Card, VentCardPlaces[Card], FMath::Lerp(1.3f, 8.0f, Swell) * VentCardGrowth[Card] * Grown, 0.3f * Fade);
	}
	// Each hole hisses a short, narrow jet of steam straight out every second or so, like an iron (Boris 2026-12-19):
	// fast and thin at the nozzle, slowing, widening and rising as it cools
	for (int32 Vent = 0; bLive && Vent < VentPlaces.Num() && Vent < VentTimers.Num() && Vent < VentBursts.Num() && Vent < VentEmits.Num(); ++Vent)
	{
		VentTimers[Vent] -= DeltaSeconds;
		if (VentTimers[Vent] <= 0.0f)
		{
			VentTimers[Vent] = FMath::FRandRange(1.4f, 2.4f);
			VentBursts[Vent] = FMath::FRandRange(0.6f, 0.9f);
			VentEmits[Vent] = 0.0f;
		}
		if (VentBursts[Vent] <= 0.0f)
		{
			continue;
		}
		VentBursts[Vent] -= DeltaSeconds;
		// A card every 15 ms, each already aged and carried by the part of the frame since it left the nozzle
		constexpr float CardEvery = 0.015f;
		VentEmits[Vent] += DeltaSeconds;
		int32 Card = 0;
		while (VentEmits[Vent] >= CardEvery)
		{
			VentEmits[Vent] -= CardEvery;
			while (Card < VentCardAges.Num() && VentCardAges[Card] >= 0.0f)
			{
				++Card;
			}
			if (Card >= VentCardAges.Num())
			{
				VentEmits[Vent] = 0.0f;
				break;
			}
			const FVector Aim = (VentNormals[Vent] + FMath::VRand() * 0.03f).GetSafeNormal();
			const float Speed = FMath::FRandRange(85.0f, 100.0f) * Grown;
			const float Since = VentEmits[Vent];
			VentCardAges[Card] = Since;
			VentCardPlaces[Card] = VentPlaces[Vent] + VentNormals[Vent] * 1.0f * Grown + Aim * Speed * Since;
			VentCardVelocities[Card] = Aim * Speed;
			VentCardGrowth[Card] = FMath::FRandRange(0.85f, 1.15f);
		}
	}
	VentCards->Commit();
}

void AVaelPlantTower::StrikeThunder(const FVector& Mouth, float Power, float Height)
{
	AVaelCharacter* Gardener = GetGardener();
	if (Gardener == nullptr)
	{
		return;
	}
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const float Grown = FMath::Max(Height / 200.0f, 0.1f);

	// First the one it aimed at, if it still stands; else the nearest in reach
	AActor* First = BurstTarget.Get();
	const AVaelCharacterBase* FirstCharacter = Cast<AVaelCharacterBase>(First);
	if (FirstCharacter == nullptr || FirstCharacter->IsDefeated())
	{
		First = VaelSymbiosis::FindTarget(Gardener, GetActorLocation(), Plant->ShotRange);
	}
	if (First == nullptr)
	{
		// Nothing there: it strikes the ground ahead
		AVaelLightningBolt::Spawn(this, Mouth, Mouth + HeadFacing.GetSafeNormal2D() * 500.0f * Grown - FVector(0.0f, 0.0f, Height * 0.5f), DragonThunderLight, 0.3f, 1.6f, true);
		return;
	}

	// Then it leaps from enemy to enemy, nearest first; a wet one, or one standing in steam, carries it further and farther
	FVaelSpellHit Bolt;
	Bolt.Element = EVaelElement::Air;
	Bolt.bLightning = true;
	TArray<AActor*> Struck;
	AActor* Current = First;
	FVector From = Mouth;
	int32 LeapsLeft = Settings->DragonThunderJumps;
	float Damage = Settings->DragonThunderDamage * Power;
	while (Current != nullptr)
	{
		const FVector To = Current->GetActorLocation() + FVector(0.0f, 0.0f, 30.0f);
		AVaelLightningBolt::Spawn(this, From, To, DragonThunderLight, 0.3f, Struck.IsEmpty() ? 1.8f : 1.3f, true);
		Bolt.Damage = Damage;
		UVaelCombatStatics::ApplySpellHit(Gardener, Current, Bolt, (To - From).GetSafeNormal2D());
		Struck.Add(Current);

		const bool bConducts = UVaelCombatStatics::HasStatus(Current, EVaelStatus::Wet)
			|| AVaelGroundArea::FindEffectAt(GetWorld(), Current->GetActorLocation(), EVaelGroundEffect::Blind) != nullptr;
		LeapsLeft += bConducts ? Settings->DragonThunderWetJumps : 0;
		if (LeapsLeft <= 0)
		{
			break;
		}
		--LeapsLeft;
		const float Range = Settings->DragonThunderJumpRange * (bConducts ? Settings->DragonThunderWetRange : 1.0f);

		AActor* Next = nullptr;
		float Best = Range * Range;
		for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
		{
			if (Struck.Contains(*It) || It->IsDefeated() || !UVaelCombatStatics::CanDamage(Gardener, *It))
			{
				continue;
			}
			const float Distance = FVector::DistSquared(It->GetActorLocation(), Current->GetActorLocation());
			if (Distance < Best)
			{
				Best = Distance;
				Next = *It;
			}
		}
		From = To;
		Current = Next;
		Damage *= Settings->DragonThunderJumpKeep;
	}
}

void AVaelPlantTower::UpdateSunBeam(float DeltaSeconds, float Height)
{
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const bool bOn = bSunLit && SunLeft > 0.0f && !bWithering;
	// It shoots out of the glass at once and fades quickly when it ends
	SunShown = FMath::FInterpTo(SunShown, bOn ? 1.0f : 0.0f, DeltaSeconds, bOn ? 14.0f : 9.0f);
	const bool bVisible = SunShown > 0.02f;
	const float Grown = FMath::Max(Height / 200.0f, 0.1f);
	const float Time = GetWorld()->GetTimeSeconds();

	// Where it reaches: as far as it has shot out, stopped by walls
	const FVector Start = SunMouth;
	FVector Way = HeadFacing.GetSafeNormal2D();
	if (Way.IsNearlyZero())
	{
		Way = GetActorForwardVector();
	}
	float Length = (bFloodDragon ? Settings->DragonFloodReach : Settings->DragonSunReach) * Grown * SunShown;
	FHitResult Wall;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(VaelSunBeam), false, this);
	bool bImpact = false;
	if (bVisible && GetWorld()->LineTraceSingleByObjectType(Wall, Start, Start + Way * Length, FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		Length = Wall.Distance;
		bImpact = true;
	}

	// The focused beam ends on the first enemy it meets (Boris 2026-11-19: it burns only where it strikes)
	AVaelCharacter* Gardener = GetGardener();
	AVaelCharacterBase* Struck = nullptr;
	if (bVisible && Gardener != nullptr)
	{
		const float Width = (bFloodDragon ? Settings->DragonFloodHalfWidth : Settings->DragonSunHalfWidth) * Grown;
		for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
		{
			if (!UVaelCombatStatics::CanDamage(Gardener, *It))
			{
				continue;
			}
			const FVector To = It->GetActorLocation() - Start;
			const float Ahead = FVector::DotProduct(FVector(To.X, To.Y, 0.0f), Way);
			const float Aside = FMath::Abs(Way.X * To.Y - Way.Y * To.X);
			if (Ahead > 0.0f && Ahead < Length && Aside < Width)
			{
				Length = Ahead;
				Struck = *It;
				bImpact = true;
			}
		}
	}
	const FVector End = Start + Way * Length;

	// The look: a thin white-hot core inside a narrow golden halo, flickering, a glow where it ends, motes of light running out
	const FRotator Along = FRotationMatrix::MakeFromZ(Way).Rotator();
	const float Flicker = 0.85f + 0.15f * FMath::Sin(Time * 47.0f) * FMath::Sin(Time * 31.0f);
	auto Stretch = [&](UStaticMeshComponent* Shape, float Radius, float Glow)
	{
		if (Shape == nullptr)
		{
			return;
		}
		Shape->SetVisibility(bVisible);
		if (bVisible)
		{
			Shape->SetWorldLocationAndRotation((Start + End) * 0.5f, Along);
			Shape->SetWorldScale3D(FVector(Radius / 50.0f, Radius / 50.0f, FMath::Max(Length, 1.0f) / 100.0f));
			VaelEffects::SetLookGlow(Shape, Glow);
		}
	};
	// Water leaves the bulb as a narrow high-pressure jet; light as a thin white-hot line
	const float Thick = bFloodDragon ? 1.25f : 1.0f;
	Stretch(SunCore, 1.6f * Thick * Grown * Flicker * SunShown, (bFloodDragon ? 7.0f : 9.0f) * SunShown);
	Stretch(SunHalo, 5.5f * Thick * Grown * Flicker * SunShown, (bFloodDragon ? 1.2f : 1.8f) * SunShown);
	if (SunEnd != nullptr)
	{
		SunEnd->SetVisibility(bVisible);
		if (bVisible)
		{
			SunEnd->SetWorldLocation(End);
			SunEnd->SetWorldScale3D(FVector(22.0f * Grown * Flicker * SunShown / 100.0f));
			VaelEffects::SetLookGlow(SunEnd, 6.0f * SunShown);
		}
	}
	for (int32 Index = 0; Index < SunMotes.Num(); ++Index)
	{
		UStaticMeshComponent* Mote = SunMotes[Index];
		Mote->SetVisibility(bVisible);
		if (bVisible)
		{
			const float Share = FMath::Frac(Time * (bFloodDragon ? 5.0f : 2.2f) + Index / float(SunMotes.Num()));
			Mote->SetWorldLocation(Start + Way * Length * Share + FVector(0.0f, 0.0f, FMath::Sin(Time * 9.0f + Index) * 2.0f * Grown));
			Mote->SetWorldScale3D(FVector(3.5f * Grown * SunShown / 100.0f));
			VaelEffects::SetLookGlow(Mote, 5.0f * SunShown);
		}
	}

	if (!bOn || Gardener == nullptr || Length < 10.0f)
	{
		return;
	}

	// The water jet of the flood dragon: it soaks and pushes back the one it strikes and splashes where it hits; no fire
	if (bFloodDragon)
	{
		SunBurnTimer -= DeltaSeconds;
		if (SunBurnTimer <= 0.0f)
		{
			SunBurnTimer = 0.15f;
			if (Struck != nullptr)
			{
				UVaelCombatStatics::DealDamage(Gardener, Struck, Settings->DragonFloodDamagePerSecond * 0.15f * SunPower, EVaelElement::Water);
				UVaelCombatStatics::ApplyStatus(Gardener, Struck, EVaelStatus::Wet, 4.0f);
				Struck->ApplyKnockback(Way, Settings->DragonFloodPush);
			}
			if (bImpact)
			{
				VaelSymbiosis::MuzzlePuff(this, Plant, End, bShadow, 1.4f);
			}
		}
		return;
	}

	// It burns the one it strikes, a tenth of a second at a time
	SunBurnTimer -= DeltaSeconds;
	if (SunBurnTimer <= 0.0f)
	{
		SunBurnTimer = 0.1f;
		if (Struck != nullptr)
		{
			UVaelCombatStatics::DealDamage(Gardener, Struck, Settings->DragonSunDamagePerSecond * 0.1f * SunPower, EVaelElement::Fire);
		}
	}

	// Only where it strikes (an enemy or a wall) the ground catches fire, no trail through the air: a new fire only once the
	// point has moved on from the last one, or that one is burning low
	SunFireTimer -= DeltaSeconds;
	const float FireRadius = Settings->DragonSunFireRadius * FMath::Sqrt(Grown);
	if (bImpact && (SunFireTimer <= 0.0f || FVector::Dist2D(End, SunFirePlace) > FireRadius * 1.6f))
	{
		FHitResult Ground;
		if (VaelGround::TraceGround(GetWorld(), End + FVector(0.0f, 0.0f, 300.0f), End - FVector(0.0f, 0.0f, 1200.0f), Ground, this))
		{
			SunFireTimer = Settings->DragonSunFireSeconds * 0.8f;
			SunFirePlace = Ground.ImpactPoint;
			AVaelGroundArea::SpawnArea(GetWorld(), Ground.ImpactPoint + FVector(0.0f, 0.0f, 2.0f), EVaelElement::Fire, FireRadius,
				Settings->DragonSunFireSeconds, Settings->DragonSunFireDamage * SunPower, Gardener);
		}
	}
}

void AVaelPlantTower::PlaceIceStone(UStaticMeshComponent* Stone, const FVector& Foot, const FVector& Way, float Length, int32 Index, float Slim) const
{
	const UStaticMesh* Shape = Stone->GetStaticMesh();
	if (Shape != nullptr && !Shape->GetName().StartsWith(TEXT("Cone")))
	{
		// A stone of ice: stretched up into a shard, turned each its own way, its middle a little above the ground
		const FBoxSphereBounds Bounds = Shape->GetBounds();
		const FVector Extent = Bounds.BoxExtent.ComponentMax(FVector(1.0f));
		const float Width = Length * (0.42f + 0.18f * FMath::Frac(Index * 0.37f)) * Slim;
		const FVector Scale(FMath::Max(Width / (2.0f * Extent.X), 0.001f), FMath::Max(Width * 0.8f / (2.0f * Extent.Y), 0.001f), FMath::Max(Length / (2.0f * Extent.Z), 0.001f));
		const FQuat Turn = FRotationMatrix::MakeFromZ(Way).ToQuat() * FQuat(FVector::UpVector, Index * 1.9f);
		Stone->SetWorldScale3D(Scale);
		Stone->SetWorldLocationAndRotation(Foot + Way * Length * 0.4f - Turn.RotateVector(Bounds.Origin * Scale), Turn);
		return;
	}
	Stone->SetWorldLocationAndRotation(Foot + Way * Length * 0.5f, FRotationMatrix::MakeFromZ(Way).Rotator());
	Stone->SetWorldScale3D(FVector(FMath::Max(Length * 0.3f / 100.0f, 0.001f), FMath::Max(Length * 0.3f / 100.0f, 0.001f), FMath::Max(Length / 100.0f, 0.001f)));
}

void AVaelPlantTower::UpdateFrost(float DeltaSeconds, float Height)
{
	// The ice spikes where the frost breath strikes: they shoot out of the ground, stand a while and melt back
	const float H = FMath::Max(Height, 1.0f);
	if (FrostBloomAge >= 0.0f)
	{
		FrostBloomAge += DeltaSeconds;
	}
	const float Bloom = FrostBloomAge < 0.0f ? 0.0f : FMath::SmoothStep(0.0f, 0.18f, FrostBloomAge) * (1.0f - FMath::SmoothStep(1.4f, 2.0f, FrostBloomAge));
	for (int32 Index = 0; Index < FrostSpikes.Num(); ++Index)
	{
		UStaticMeshComponent* Spike = FrostSpikes[Index];
		const bool bOn = Bloom > 0.02f && !bAbsorbed;
		Spike->SetVisibility(bOn);
		if (!bOn)
		{
			continue;
		}
		const float Angle = Index * 2.39996f;
		const float Ring = Index == 0 ? 0.0f : 0.35f + 0.65f * FMath::Sqrt(Index / float(FrostSpikes.Num()));
		const FVector Flat(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
		const FVector Way = (FVector::UpVector + Flat * Ring * 0.9f).GetSafeNormal();
		const float Length = H * (Index == 0 ? 0.42f : 0.3f - 0.12f * Ring) * Bloom * (0.8f + 0.4f * FMath::Frac(Index * 0.618f));
		const FVector Foot = FrostBloomAt + Flat * Ring * H * 0.22f - FVector(0.0f, 0.0f, Length * 0.1f);
		PlaceIceStone(Spike, Foot, Way, Length, Index);
	}
	// The frost film: each patch frosts over quickly, lies a while and thaws; its stones of ice grow out of it and melt
	const float FilmSeconds = UVaelFloromantSettings::Get()->DragonFrostFilmSeconds;
	for (int32 Index = 0; Index < FrostPatches.Num(); ++Index)
	{
		FFrostPatch& Patch = FrostPatches[Index];
		if (Patch.Age >= 0.0f)
		{
			Patch.Age += DeltaSeconds;
			if (Patch.Age > FilmSeconds)
			{
				Patch.Age = -1.0f;
			}
		}
		const bool bOn = Patch.Age >= 0.0f && !bAbsorbed;
		const float Cover = bOn ? FMath::SmoothStep(0.0f, 0.35f, Patch.Age) * (1.0f - FMath::SmoothStep(FilmSeconds - 1.5f, FilmSeconds, Patch.Age)) : 0.0f;
		if (FrostFilms.IsValidIndex(Index))
		{
			UDecalComponent* Decal = FrostFilms[Index];
			Decal->SetVisibility(bOn);
			if (bOn)
			{
				const float Spread = Patch.Radius * (0.55f + 0.45f * FMath::SmoothStep(0.0f, 0.5f, Patch.Age));
				Decal->DecalSize = FVector(60.0f, Spread, Spread);
				Decal->SetWorldLocationAndRotation(Patch.At, FRotator(-90.0f, (Patch.Seed % 360), 0.0f));
				FrostFilmLooks[Index]->SetScalarParameterValue(TEXT("Deckung"), Cover);
			}
		}
		FRandomStream Stream(Patch.Seed);
		for (int32 Stone = 0; Stone < FrostPatchStoneCount; ++Stone)
		{
			const int32 Slot = Index * FrostPatchStoneCount + Stone;
			if (!FrostPatchStones.IsValidIndex(Slot))
			{
				break;
			}
			UStaticMeshComponent* Shard = FrostPatchStones[Slot];
			const float Angle = Stream.FRandRange(0.0f, 2.0f * UE_PI);
			const FVector Flat(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
			const float Out = Stream.FRandRange(0.1f, 0.6f) * Patch.Radius;
			const float Tall = H * Stream.FRandRange(0.07f, 0.16f) * FMath::SmoothStep(0.1f, 0.5f, Patch.Age) * (1.0f - FMath::SmoothStep(FilmSeconds - 1.2f, FilmSeconds - 0.2f, Patch.Age));
			Shard->SetVisibility(bOn && Tall > 1.0f);
			if (bOn && Tall > 1.0f)
			{
				const FVector Way = (FVector::UpVector + Flat * Stream.FRandRange(0.1f, 0.7f)).GetSafeNormal();
				PlaceIceStone(Shard, Patch.At + Flat * Out - FVector(0.0f, 0.0f, Tall * 0.1f), Way, Tall, Slot);
			}
		}
	}

	// The cold wears off on whoever leaves the breath
	for (auto It = FrostExposure.CreateIterator(); It; ++It)
	{
		It.Value() -= DeltaSeconds * 0.5f;
		if (!It.Key().IsValid() || It.Value() <= 0.0f)
		{
			It.RemoveCurrent();
		}
	}
}

namespace
{
	constexpr int32 PitchNeckBoils = 10;
	constexpr int32 PitchSkullBoils = 5;
	constexpr int32 PitchMaxPools = 10;
	constexpr int32 PitchMaxLumps = 40;
	constexpr float PitchGravity = 980.0f;
	constexpr float PitchPoolSeconds = 9.0f;
	const FLinearColor PitchGlowColor(0.75f, 0.24f, 0.015f);
	const TCHAR* PitchCobPath = TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm/Harzkolben/SM_Harzkolben_Kolben.SM_Harzkolben_Kolben");

	/** The cob of the Harzkolben (Boris 2026-12-19: the boils are its cobs): a component of it */
	UStaticMeshComponent* MakePitchCob(AActor* Owner)
	{
		UStaticMesh* Cob = LoadObject<UStaticMesh>(nullptr, PitchCobPath);
		if (Cob == nullptr)
		{
			return nullptr;
		}
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Owner);
		Piece->SetStaticMesh(Cob);
		Piece->SetMobility(EComponentMobility::Movable);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCastShadow(true);
		Piece->SetUsingAbsoluteLocation(true);
		Piece->SetUsingAbsoluteRotation(true);
		Piece->SetUsingAbsoluteScale(true);
		Piece->SetupAttachment(Owner->GetRootComponent());
		Piece->RegisterComponent();
		Piece->SetVisibility(false);
		return Piece;
	}

	const TCHAR* PitchMaterialPath = TEXT("/Game/Vael/Effects/Pech/M_Vael_Pech.M_Vael_Pech");

	/** A cob scorched to its grade (0 fresh, 1 charred black): its own copy of the Harzkolben's material, swaying a little */
	void BurnPitchCob(UStaticMeshComponent* Cob, float Burn)
	{
		// In the pitch made of the cob itself: a fresh one glows through its resin, a charred one is black and dull
		UMaterialInterface* Liquid = LoadObject<UMaterialInterface>(nullptr, PitchMaterialPath);
		if (Cob == nullptr || Liquid == nullptr)
		{
			return;
		}
		UMaterialInstanceDynamic* Scorched = UMaterialInstanceDynamic::Create(Liquid, Cob);
		Scorched->SetScalarParameterValue(TEXT("Kachel"), 1.0f);
		Scorched->SetScalarParameterValue(TEXT("Fluss"), 0.02f);
		Scorched->SetScalarParameterValue(TEXT("Verzerrung"), 0.04f);
		Scorched->SetVectorParameterValue(TEXT("Pechton"), FMath::Lerp(FLinearColor(1.0f, 0.82f, 0.62f), FLinearColor(0.09f, 0.075f, 0.065f), Burn));
		Scorched->SetScalarParameterValue(TEXT("Glut"), FMath::Lerp(3.0f, 0.35f, Burn));
		Scorched->SetScalarParameterValue(TEXT("Rauheit"), FMath::Lerp(0.15f, 0.75f, Burn));
		Cob->SetMaterial(0, Scorched);
	}

	/** Stands a cob with its foot at Foot, its tip along Way, Length long, Girth times as thick as its own shape */
	void PlacePitchCob(UStaticMeshComponent* Piece, const FVector& Foot, const FVector& Way, float Length, float Girth, float Spin)
	{
		const UStaticMesh* Cob = Piece != nullptr ? Piece->GetStaticMesh() : nullptr;
		if (Cob == nullptr)
		{
			return;
		}
		// Its long side is the axis of its largest extent; its foot is the low end of that axis
		const FBoxSphereBounds Bounds = Cob->GetBounds();
		const FVector Extent = Bounds.BoxExtent;
		const int32 Long = Extent.Z >= Extent.X && Extent.Z >= Extent.Y ? 2 : (Extent.X >= Extent.Y ? 0 : 1);
		FVector Axis = FVector::ZeroVector;
		Axis[Long] = 1.0f;
		const float Own = FMath::Max(2.0f * Extent[Long], 1.0f);
		const float Stretch = FMath::Max(Length, 0.01f) / Own;
		FVector Scale(Stretch * Girth);
		Scale[Long] = Stretch;
		const FQuat Turn = FQuat::FindBetweenNormals(Axis, Way.GetSafeNormal()) * FQuat(Axis, Spin);
		const FVector LocalFoot = Bounds.Origin - Axis * Extent[Long];
		Piece->SetWorldTransform(FTransform(Turn, Foot - Turn.RotateVector(LocalFoot * Scale), Scale));
	}
}

void AVaelPlantTower::SpitPitch(const FVector& From, const FVector& To, float FlightSeconds, bool bBurning)
{
	int32 Free = INDEX_NONE;
	for (int32 Index = 0; Index < PitchLumps.Num(); ++Index)
	{
		if (PitchLumpAge[Index] < 0.0f)
		{
			Free = Index;
			break;
		}
	}
	if (Free == INDEX_NONE)
	{
		if (PitchLumps.Num() >= PitchMaxLumps)
		{
			return;
		}
		UMaterialInterface* Core = nullptr;
		UMaterialInterface* Glow = nullptr;
		VaelEffects::LoadLookMaterials(Core, Glow);
		UStaticMeshComponent* Lump = VaelEffects::AddLookShape(this, Core, PitchGlowColor, 2.0f);
		Lump->SetUsingAbsoluteLocation(true);
		Lump->SetUsingAbsoluteRotation(true);
		Lump->SetUsingAbsoluteScale(true);
		Free = PitchLumps.Add(Lump);
		PitchLumpVelocity.Add(FVector::ZeroVector);
		PitchLumpAge.Add(-1.0f);
		PitchLumpBurning.Add(false);
		PitchLumpCobs.Add(nullptr);
		// The lump is liquid pitch: its own copy of the flowing pitch, soft and wobbling
		if (UMaterialInterface* Liquid = LoadObject<UMaterialInterface>(nullptr, PitchMaterialPath))
		{
			UMaterialInstanceDynamic* Blob = UMaterialInstanceDynamic::Create(Liquid, Lump);
			Blob->SetScalarParameterValue(TEXT("Wackeln"), 4.0f);
			Blob->SetScalarParameterValue(TEXT("WackelTempo"), 9.0f);
			Blob->SetScalarParameterValue(TEXT("Fluss"), 0.4f);
			Lump->SetMaterial(0, Blob);
		}
	}
	const float Flight = FMath::Max(FlightSeconds, 0.2f);
	PitchLumpVelocity[Free] = (To - From) / Flight + FVector(0.0f, 0.0f, 0.5f * PitchGravity * Flight);
	PitchLumpAge[Free] = 0.0f;
	PitchLumpBurning[Free] = bBurning;
	UStaticMeshComponent* Lump = PitchLumps[Free];
	Lump->SetWorldLocation(From);
	// A stub of cob flies; a burning one has its glow round it, a plain one is only the cob
	UStaticMeshComponent* Cob = PitchLumpCobs.IsValidIndex(Free) ? PitchLumpCobs[Free].Get() : nullptr;
	Lump->SetVisibility(true);
	if (UMaterialInstanceDynamic* Blob = Cast<UMaterialInstanceDynamic>(Lump->GetMaterial(0)))
	{
		Blob->SetScalarParameterValue(TEXT("Glut"), bBurning ? 9.0f : 1.2f);
		Blob->SetVectorParameterValue(TEXT("Pechton"), bBurning ? FLinearColor(1.3f, 0.6f, 0.25f) : FLinearColor(0.45f, 0.38f, 0.32f));
	}
	if (Cob != nullptr)
	{
		Cob->SetVisibility(true);
	}
	// A burning lump is a ball of fire, a plain one a dark lump glowing through

}

void AVaelPlantTower::LayPitch(const FVector& At, bool bBurning)
{
	AVaelCharacter* Gardener = GetGardener();
	// It runs into a pool already there: that one spreads and lasts again
	for (int32 Index = 0; Index < PitchPools.Num(); ++Index)
	{
		if (PitchPoolAge[Index] >= 0.0f && FVector::Dist2D(PitchPoolAt[Index], At) < PitchPoolRadius[Index] * 0.7f)
		{
			PitchPoolAge[Index] = FMath::Min(PitchPoolAge[Index], 1.0f);
			PitchPoolRadius[Index] = FMath::Min(PitchPoolRadius[Index] + 15.0f, 260.0f);
			if (bBurning && !PitchPoolLit[Index] && Gardener != nullptr)
			{
				PitchPoolLit[Index] = true;
				AVaelGroundArea::SpawnArea(GetWorld(), PitchPoolAt[Index], EVaelElement::Fire, PitchPoolRadius[Index], PitchPoolSeconds * 0.6f, 14.0f, Gardener, true);
			}
			return;
		}
	}
	int32 Slot = INDEX_NONE;
	float Oldest = -1.0f;
	for (int32 Index = 0; Index < PitchPools.Num(); ++Index)
	{
		if (PitchPoolAge[Index] < 0.0f)
		{
			Slot = Index;
			break;
		}
		if (PitchPoolAge[Index] > Oldest)
		{
			Oldest = PitchPoolAge[Index];
			Slot = Index;
		}
	}
	if (PitchPools.Num() < PitchMaxPools && (Slot == INDEX_NONE || PitchPoolAge[Slot] >= 0.0f))
	{
		Slot = PitchPools.Add(nullptr);
		PitchPoolAt.Add(At);
		PitchPoolAge.Add(-1.0f);
		PitchPoolRadius.Add(0.0f);
		PitchPoolLit.Add(false);
	}
	if (Slot == INDEX_NONE)
	{
		return;
	}
	if (UVaelSurfacePoolComponent* Old = PitchPools[Slot])
	{
		Old->DestroyComponent();
	}
	UVaelSurfacePoolComponent* Pool = NewObject<UVaelSurfacePoolComponent>(this);
	Pool->SetupAttachment(RootComponent);
	Pool->SetUsingAbsoluteLocation(true);
	Pool->SetUsingAbsoluteRotation(true);
	Pool->SetUsingAbsoluteScale(true);
	Pool->RegisterComponent();
	Pool->SetWorldLocation(At);
	const float Radius = FMath::FRandRange(120.0f, 160.0f);
	Pool->Spread(VaelAssets::LoadOptional(UVaelMagicSettings::Get()->MoorPoolMaterial), Radius, PitchPoolSeconds);
	if (UMaterialInstanceDynamic* Pitch = Pool->GetLiquid())
	{
		// Thick black pitch, hardly flowing, its glow showing through where it is thin
		Pitch->SetScalarParameterValue(TEXT("Strudel"), 0.0f);
		Pitch->SetScalarParameterValue(TEXT("Kachel"), 3.0f);
		Pitch->SetScalarParameterValue(TEXT("Fluss"), 0.03f);
		Pitch->SetScalarParameterValue(TEXT("Blasen"), 0.35f);
		Pitch->SetScalarParameterValue(TEXT("Relief"), 3.0f);
		Pitch->SetScalarParameterValue(TEXT("Rauheit"), 0.08f);
		Pitch->SetVectorParameterValue(TEXT("FarbeTief"), FLinearColor(0.008f, 0.006f, 0.004f));
		Pitch->SetVectorParameterValue(TEXT("FarbeHell"), FLinearColor(0.05f, 0.025f, 0.008f));
		Pitch->SetVectorParameterValue(TEXT("Randfarbe"), FLinearColor(0.02f, 0.012f, 0.006f));
		Pitch->SetScalarParameterValue(TEXT("Eigenlicht"), 0.15f);
	}
	PitchPools[Slot] = Pool;
	PitchPoolAt[Slot] = At;
	PitchPoolAge[Slot] = 0.0f;
	PitchPoolRadius[Slot] = Radius;
	PitchPoolLit[Slot] = false;
	if (bBurning && Gardener != nullptr)
	{
		PitchPoolLit[Slot] = true;
		AVaelGroundArea::SpawnArea(GetWorld(), At, EVaelElement::Fire, Radius, PitchPoolSeconds * 0.6f, 14.0f, Gardener, true);
	}
}

void AVaelPlantTower::UpdatePitch(float DeltaSeconds, float Height)
{
	AVaelCharacter* Gardener = GetGardener();
	const float H = FMath::Max(Height, 1.0f);
	const float Grown = H / 200.0f;
	const float Appear = FMath::SmoothStep(0.45f, 1.0f, DragonGrow);
	const bool bShown = Appear > 0.02f && !bAbsorbed && HeadFrame != nullptr;
	const FVector Up = FVector::UpVector;

	// The boils: amber blisters of glowing resin along the neck and on the skull
	if (PitchBoils.IsEmpty())
	{
		UMaterialInterface* Core = nullptr;
		UMaterialInterface* Glow = nullptr;
		VaelEffects::LoadLookMaterials(Core, Glow);
		FRandomStream Random(GetUniqueID());
		for (int32 Index = 0; Index < PitchNeckBoils + PitchSkullBoils; ++Index)
		{
			UStaticMeshComponent* Boil = MakePitchCob(this);
			if (Boil == nullptr)
			{
				Boil = VaelEffects::AddLookShape(this, Core, PitchGlowColor, 2.5f);
			}
			else
			{
				BurnPitchCob(Boil, FMath::Frac(Index * 0.618f + 0.2f));
			}
			Boil->SetUsingAbsoluteLocation(true);
			Boil->SetUsingAbsoluteRotation(true);
			Boil->SetUsingAbsoluteScale(true);
			PitchBoils.Add(Boil);
			PitchBoilRegrow.Add(1.0f);
			if (Index < PitchNeckBoils)
			{
				// Along the neck, on alternating sides, and how big
				PitchBoilPlaces.Add(FVector(1.0f + 1.9f * Index / float(PitchNeckBoils - 1), Index % 2 == 0 ? 1.0f : -1.0f, Random.FRandRange(0.8f, 1.3f)));
			}
			else
			{
				const int32 Skull = Index - PitchNeckBoils;
				PitchBoilPlaces.Add(FVector(-1.0f - Skull, 0.0f, 0.0f));
			}
		}
	}
	const FTransform Head = HeadFrame != nullptr ? HeadFrame->GetComponentTransform() : GetActorTransform();
	const float HeadSize = Head.GetScale3D().X;
	const float Time = GetWorld()->GetTimeSeconds();
	TArray<FVector, TInlineAllocator<16>> BoilAt;
	for (int32 Index = 0; Index < PitchBoils.Num(); ++Index)
	{
		UStaticMeshComponent* Boil = PitchBoils[Index];
		PitchBoilRegrow[Index] = FMath::Min(PitchBoilRegrow[Index] + DeltaSeconds / 5.0f, 1.0f);
		const FVector Place = PitchBoilPlaces[Index];
		FVector At;
		float Size;
		FVector CobWay = Up;
		if (Place.X > 0.0f)
		{
			const FVector Spot = GetHookCurve(Place.X);
			const FVector Ahead = (GetHookCurve(FMath::Min(Place.X + 0.05f, 3.0f)) - Spot).GetSafeNormal();
			const FVector Aside = FVector::CrossProduct(Up, Ahead).GetSafeNormal();
			At = Spot + (Aside * Place.Y * 0.8f + Up * 0.6f) * 9.0f * Grown;
			Size = 15.0f * Grown * Place.Z;
			CobWay = (Aside * Place.Y * 0.8f + Up * 0.7f - Ahead * 0.5f).GetSafeNormal();
		}
		else
		{
			const int32 Skull = int32(-Place.X) - 1;
			const FVector Local(18.0f - 13.0f * Skull, (Skull % 2 == 0 ? 1.0f : -1.0f) * (10.0f + 2.0f * Skull), 20.0f - Skull);
			At = Head.TransformPosition(Local);
			Size = 12.0f * HeadSize * (1.0f - 0.08f * Skull);
			CobWay = Head.TransformVectorNoScale(FVector(-0.7f, (Skull % 2 == 0 ? 0.4f : -0.4f), 0.8f)).GetSafeNormal();
		}
		// They swell and sink a little, like something boiling under the skin
		const float Pulse = 1.0f + 0.08f * FMath::Sin(Time * 2.3f + Index * 1.7f);
		const float Swell = FMath::SmoothStep(0.0f, 1.0f, PitchBoilRegrow[Index]);
		BoilAt.Add(At);
		Boil->SetVisibility(bShown && Swell > 0.05f);
		// A cob of the Harzkolben grows out of the wood there, as long as three boils, swelling a little as it seethes
		const float CobLength = FMath::Max(Size * 2.6f * Pulse * Swell * Appear, 0.01f);
		PitchBoilTips.SetNum(PitchBoils.Num());
		PitchBoilTips[Index] = At + CobWay * CobLength * 0.85f;
		if (Boil->GetStaticMesh() != nullptr && Boil->GetStaticMesh()->GetName().Contains(TEXT("Kolben")))
		{
			// On the neck they are stubby clots of pitch, on the skull longer cobs
			const bool bClot = Place.X > 0.0f;
			PlacePitchCob(Boil, At - CobWay * CobLength * (bClot ? 0.25f : 0.0f), CobWay, CobLength * (bClot ? 0.55f : 1.0f), (bClot ? 2.8f : 1.9f) + 0.1f * FMath::Sin(Time * 2.3f + Index * 1.7f), Index * 1.3f);
		}
		else
		{
			Boil->SetWorldTransform(FTransform(FRotator(0.0f, Index * 37.0f, 0.0f), At, FVector(1.1f, 0.95f, 0.75f) * FMath::Max(Size * Pulse * Swell * Appear / 100.0f, 0.001f)));
			VaelEffects::SetLookGlow(Boil, 0.6f + 0.35f * FMath::Sin(Time * 2.3f + Index * 1.7f));
		}
	}

	// The crest: cobs of the Harzkolben stand where the spines would, scorched each to its own grade, swaying a little
	if (PitchCrestCobs.Num() < PitchCrestRoot.Num())
	{
		for (int32 Index = PitchCrestCobs.Num(); Index < PitchCrestRoot.Num(); ++Index)
		{
			UStaticMeshComponent* Cob = MakePitchCob(this);
			BurnPitchCob(Cob, FMath::Frac(Index * 0.4142f + 0.55f));
			PitchCrestCobs.Add(Cob);
		}
	}
	for (int32 Index = 0; Index < PitchCrestCobs.Num(); ++Index)
	{
		UStaticMeshComponent* Cob = PitchCrestCobs[Index];
		if (Cob == nullptr)
		{
			continue;
		}
		Cob->SetVisibility(bShown);
		if (!bShown || !PitchCrestRoot.IsValidIndex(Index))
		{
			continue;
		}
		const float Sway = FMath::Sin(Time * 1.4f + Index * 0.9f) * 0.08f;
		const FVector Way = (PitchCrestWay[Index] + FVector(Sway, -Sway, 0.0f)).GetSafeNormal();
		PlacePitchCob(Cob, PitchCrestRoot[Index], Way, PitchCrestLength[Index] * 0.9f, 2.6f, Index * 2.1f);
	}

	// The cobs in the scarf: stuck all round it, pointing out and back like a mane
	constexpr int32 ScarfCobs = 11;
	if (PitchScarfCobs.IsEmpty())
	{
		for (int32 Index = 0; Index < ScarfCobs; ++Index)
		{
			UStaticMeshComponent* Cob = MakePitchCob(this);
			BurnPitchCob(Cob, FMath::Frac(Index * 0.618f + 0.1f));
			PitchScarfCobs.Add(Cob);
		}
	}
	for (int32 Index = 0; Index < PitchScarfCobs.Num(); ++Index)
	{
		UStaticMeshComponent* Cob = PitchScarfCobs[Index];
		if (Cob == nullptr)
		{
			continue;
		}
		Cob->SetVisibility(bShown);
		if (!bShown)
		{
			continue;
		}
		// Over the top and the flanks, none under the throat
		const float Angle = FMath::Lerp(-0.45f, UE_PI + 0.45f, Index / float(ScarfCobs - 1));
		const float X = Index % 2 == 0 ? -30.0f : -44.0f;
		const FVector Out(0.0f, FMath::Cos(Angle), FMath::Sin(Angle));
		const FVector Foot = FVector(X, 0.0f, 4.0f) + Out * 22.0f;
		const float Sway = 0.1f * FMath::Sin(Time * 1.6f + Index * 1.1f);
		const FVector LocalWay = (Out + FVector(-0.9f - 0.3f * (Index % 3), Sway, 0.15f)).GetSafeNormal();
		const float Length = (38.0f + 14.0f * FMath::Sin(Angle)) * (Index % 2 == 0 ? 1.0f : 0.8f);
		PlacePitchCob(Cob, Head.TransformPosition(Foot), Head.TransformVectorNoScale(LocalWay), Length * HeadSize * Appear, 2.4f, Index * 1.9f);
	}

	// Runnels of resin run down the neck from its top, on its back and flanks, flowing
	constexpr int32 PitchRunnelCount = 8;
	if (PitchRunnels.IsEmpty())
	{
		if (UMaterialInterface* Liquid = LoadObject<UMaterialInterface>(nullptr, PitchMaterialPath))
		{
			PitchRunnelMaterial = UMaterialInstanceDynamic::Create(Liquid, this);
			PitchRunnelMaterial->SetScalarParameterValue(TEXT("Kachel"), 1.0f);
			PitchRunnelMaterial->SetScalarParameterValue(TEXT("Fluss"), 0.25f);
			PitchRunnelMaterial->SetScalarParameterValue(TEXT("Glut"), 1.4f);
			PitchRunnelMaterial->SetScalarParameterValue(TEXT("Wackeln"), 0.4f);
			for (int32 Index = 0; Index < PitchRunnelCount * 2; ++Index)
			{
				if (USplineMeshComponent* Runnel = AddWoodStrand(RootComponent))
				{
					Runnel->SetMaterial(0, PitchRunnelMaterial);
					Runnel->SetVisibility(false);
					PitchRunnels.Add(Runnel);
				}
			}
		}
	}
	if (PitchRunnels.Num() == PitchRunnelCount * 2)
	{
		const FTransform& Frame = GetActorTransform();
		const float NeckSize = H / 200.0f * Appear;
		// The top of the neck: from there the resin runs down both ways
		float Apex = 1.5f;
		float ApexZ = -1.0e9f;
		for (float T = 0.5f; T <= 2.9f; T += 0.1f)
		{
			const float Z = GetHookCurve(T).Z;
			if (Z > ApexZ)
			{
				ApexZ = Z;
				Apex = T;
			}
		}
		auto Surface = [this, NeckSize, Up](float T, float Around)
		{
			const FVector Tangent = (GetHookCurve(FMath::Min(T + 0.03f, 3.0f)) - GetHookCurve(FMath::Max(T - 0.03f, 0.0f))).GetSafeNormal();
			FVector Flank = FVector::CrossProduct(Tangent, Up).GetSafeNormal();
			if (Flank.IsNearlyZero())
			{
				Flank = FVector::RightVector;
			}
			FVector Back = FVector::CrossProduct(Flank, Tangent).GetSafeNormal();
			if (FVector::DotProduct(Back, Up) < 0.0f)
			{
				Back = -Back;
			}
			const float Round = (13.0f - 2.5f * T) * NeckSize;
			return GetHookCurve(T) + (Back * FMath::Cos(Around) + Flank * FMath::Sin(Around)) * Round * 0.95f;
		};
		for (int32 Runnel = 0; Runnel < PitchRunnelCount; ++Runnel)
		{
			const bool bToFoot = Runnel < 5;
			const float Around = (Runnel % 4 - 1.5f) * 0.75f;
			const float From = FMath::Clamp(Apex + (bToFoot ? -0.05f - 0.12f * (Runnel % 2) : 0.08f), 0.2f, 2.9f);
			const float Run = 0.45f + 0.35f * FMath::Frac(Runnel * 0.37f);
			const float To = FMath::Clamp(From + (bToFoot ? -Run : Run * 0.8f), 0.2f, 2.9f);
			const FVector A = Surface(From, Around);
			const FVector M = Surface((From + To) * 0.5f, Around + 0.15f);
			const FVector B = Surface(To, Around + 0.25f);
			for (int32 Piece = 0; Piece < 2; ++Piece)
			{
				USplineMeshComponent* Strand = PitchRunnels[Runnel * 2 + Piece];
				Strand->SetVisibility(bShown);
				if (!bShown)
				{
					continue;
				}
				const FVector P = Piece == 0 ? A : M;
				const FVector Q = Piece == 0 ? M : B;
				const FVector Way = Frame.InverseTransformVectorNoScale(Q - P);
				const float Wide = 0.55f * NeckSize;
				LayStrand(Strand, Frame.InverseTransformPosition(P), Way, Frame.InverseTransformPosition(Q), Way,
					FVector2D(Piece == 0 ? Wide : Wide * 0.75f), FVector2D(Piece == 0 ? Wide * 0.75f : Wide * 0.9f));
			}
		}
	}

	// Resin drips off the boils, glowing drops that splat where they land
	PitchDripTick -= DeltaSeconds;
	if (bShown && PitchDripTick <= 0.0f && Gardener != nullptr && !BoilAt.IsEmpty())
	{
		PitchDripTick = FMath::FRandRange(0.12f, 0.3f);
		const int32 Pick = FMath::RandRange(0, BoilAt.Num() - 1);
		if (PitchBoilRegrow[Pick] > 0.8f)
		{
			FVaelDebris Drip;
			Drip.Count = 1;
			Drip.Spread = 3.0f;
			Drip.Speed = 10.0f;
			Drip.Lift = 0.0f;
			Drip.Gravity = 500.0f;
			Drip.Drag = 0.0f;
			Drip.Lifetime = 1.6f;
			Drip.MinSize = 2.5f;
			Drip.MaxSize = 4.5f;
			Drip.Color = PitchGlowColor;
			Drip.Glow = 0.8f;
			Drip.bMud = true;
			AVaelDebrisBurst::Spawn(Gardener, PitchBoilTips.IsValidIndex(Pick) ? PitchBoilTips[Pick] : BoilAt[Pick], Drip);
		}
	}

	// The enemies about
	TArray<AVaelCharacterBase*, TInlineAllocator<16>> Enemies;
	if (Gardener != nullptr && !bWithering)
	{
		for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
		{
			if (UVaelCombatStatics::CanDamage(Gardener, *It) && !It->IsDefeated() && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < 2200.0f)
			{
				Enemies.Add(*It);
			}
		}
	}

	// A boil bursts over whoever comes close: he is spattered with burning pitch and sticks
	PitchBoilTick -= DeltaSeconds;
	if (bShown && Appear > 0.9f && PitchBoilTick <= 0.0f && Gardener != nullptr)
	{
		PitchBoilTick = 0.2f;
		for (int32 Index = 0; Index < BoilAt.Num(); ++Index)
		{
			if (PitchBoilRegrow[Index] < 1.0f)
			{
				continue;
			}
			bool bClose = false;
			for (const AVaelCharacterBase* Enemy : Enemies)
			{
				if (FVector::Dist(Enemy->GetActorLocation(), BoilAt[Index]) < 170.0f + Enemy->GetSimpleCollisionRadius())
				{
					bClose = true;
					break;
				}
			}
			if (!bClose)
			{
				continue;
			}
			PitchBoilRegrow[Index] = 0.0f;
			for (AVaelCharacterBase* Enemy : Enemies)
			{
				if (FVector::Dist(Enemy->GetActorLocation(), BoilAt[Index]) < 240.0f + Enemy->GetSimpleCollisionRadius())
				{
					UVaelCombatStatics::ApplyStatus(Gardener, Enemy, EVaelStatus::Pitched, 3.0f);
					UVaelCombatStatics::ApplyStatus(Gardener, Enemy, EVaelStatus::Burning, 3.0f);
					UVaelCombatStatics::DealDamage(Gardener, Enemy, 10.0f, EVaelElement::Fire);
				}
			}
			FVaelDebris Spatter;
			Spatter.Count = 22;
			Spatter.Spread = 8.0f;
			Spatter.Speed = 380.0f;
			Spatter.Lift = 260.0f;
			Spatter.Lifetime = 1.2f;
			Spatter.MinSize = 3.0f;
			Spatter.MaxSize = 8.0f;
			Spatter.Color = PitchGlowColor;
			Spatter.Glow = 1.5f;
			Spatter.bMud = true;
			AVaelDebrisBurst::Spawn(Gardener, BoilAt[Index], Spatter);
			UVaelHitFeedbackSubsystem::Shake(this, 0.15f);
		}
	}

	// The rain of pitch: now and then it throws its head up and spits burning pitch high into the air, which rains down over
	// the enemies and sets every pool it falls in alight
	PitchRainCooldown -= DeltaSeconds;
	if (bShown && Appear > 0.99f && PitchRainCooldown <= 0.0f && !Enemies.IsEmpty() && !IsBreathing() && Gardener != nullptr)
	{
		PitchRainCooldown = 10.0f;
		const AVaelCharacterBase* Aim = Enemies[FMath::RandRange(0, Enemies.Num() - 1)];
		const FVector Middle = Aim->GetActorLocation() - Up * Aim->GetSimpleCollisionHalfHeight();
		const FVector Mouth = Head.TransformPosition(FVector(50.0f, 0.0f, 0.0f));
		for (int32 Lump = 0; Lump < 14; ++Lump)
		{
			const float Angle = FMath::FRandRange(0.0f, 2.0f * UE_PI);
			const FVector Goal = Middle + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * 380.0f * FMath::Sqrt(FMath::FRand());
			SpitPitch(Mouth, Goal, FMath::FRandRange(1.5f, 2.3f), true);
		}
		NeckHeadVelocity += Up * 400.0f * Grown;
		UVaelHitFeedbackSubsystem::Shake(this, 0.2f);
	}

	// The lumps fly their arcs and splash down into pools
	for (int32 Index = 0; Index < PitchLumps.Num(); ++Index)
	{
		if (PitchLumpAge[Index] < 0.0f)
		{
			continue;
		}
		UStaticMeshComponent* Lump = PitchLumps[Index];
		const FVector Before = Lump->GetComponentLocation();
		PitchLumpAge[Index] += DeltaSeconds;
		PitchLumpVelocity[Index].Z -= PitchGravity * DeltaSeconds;
		const FVector After = Before + PitchLumpVelocity[Index] * DeltaSeconds;
		FHitResult Hit;
		const bool bDown = PitchLumpVelocity[Index].Z < 0.0f && VaelGround::TraceGround(GetWorld(), Before, After, Hit, this);
		if (bDown || PitchLumpAge[Index] > 4.0f)
		{
			PitchLumpAge[Index] = -1.0f;
			Lump->SetVisibility(false);
			if (PitchLumpCobs.IsValidIndex(Index) && PitchLumpCobs[Index] != nullptr)
			{
				PitchLumpCobs[Index]->SetVisibility(false);
			}
			if (bDown && Gardener != nullptr)
			{
				LayPitch(Hit.ImpactPoint, PitchLumpBurning[Index]);
				FVaelDebris Splash;
				Splash.Count = 10;
				Splash.Spread = 10.0f;
				Splash.Speed = 160.0f;
				Splash.Lift = 160.0f;
				Splash.Lifetime = 0.9f;
				Splash.MinSize = 3.0f;
				Splash.MaxSize = 7.0f;
				Splash.Color = PitchLumpBurning[Index] ? PitchGlowColor : FLinearColor(0.03f, 0.02f, 0.012f);
				Splash.Glow = PitchLumpBurning[Index] ? 1.5f : 0.0f;
				Splash.bMud = true;
				AVaelDebrisBurst::Spawn(Gardener, Hit.ImpactPoint + Up * 4.0f, Splash);
			}
			continue;
		}
		// A lump of pitch is an uneven, stretched blob along its flight
		const FVector Way = PitchLumpVelocity[Index].GetSafeNormal();
		// A blob as big as the dragon, drawn out along its flight and wobbling
		const float Speed = PitchLumpVelocity[Index].Size();
		const float Draw = 1.0f + FMath::Clamp(Speed / 1500.0f, 0.0f, 0.8f);
		const float Squish = 1.0f + 0.12f * FMath::Sin(PitchLumpAge[Index] * 14.0f + Index);
		Lump->SetWorldTransform(FTransform(FRotationMatrix::MakeFromX(Way).Rotator(), After, FVector(Draw * Squish, 1.0f / Squish, 1.0f / FMath::Sqrt(Draw)) * 0.3f * FMath::Max(Grown, 0.6f)));
		if (PitchLumpCobs.IsValidIndex(Index) && PitchLumpCobs[Index] != nullptr)
		{
			// The stub tumbles end over end
			const float Tumble = PitchLumpAge[Index] * 9.0f + Index;
			const FVector Spin = (Way * FMath::Cos(Tumble) + FVector::CrossProduct(Way, Up).GetSafeNormal() * FMath::Sin(Tumble)).GetSafeNormal();
			const float Stub = 30.0f * FMath::Max(Grown, 0.6f);
			PlacePitchCob(PitchLumpCobs[Index], After - Spin * Stub * 0.5f, Spin, Stub, 1.5f, Tumble);
		}
	}

	// The pools: whoever wades in them sticks and smoulders; fire close by sets one alight
	PitchPoolTick -= DeltaSeconds;
	const bool bPoolStep = PitchPoolTick <= 0.0f;
	if (bPoolStep)
	{
		PitchPoolTick = 0.25f;
	}
	for (int32 Index = 0; Index < PitchPools.Num(); ++Index)
	{
		if (PitchPoolAge[Index] < 0.0f)
		{
			continue;
		}
		PitchPoolAge[Index] += DeltaSeconds;
		if (PitchPoolAge[Index] > PitchPoolSeconds)
		{
			PitchPoolAge[Index] = -1.0f;
			if (UVaelSurfacePoolComponent* Pool = PitchPools[Index])
			{
				Pool->DestroyComponent();
			}
			PitchPools[Index] = nullptr;
			continue;
		}
		if (!bPoolStep || Gardener == nullptr)
		{
			continue;
		}
		for (AVaelCharacterBase* Enemy : Enemies)
		{
			const FVector Feet = Enemy->GetActorLocation() - Up * Enemy->GetSimpleCollisionHalfHeight();
			if (FVector::Dist2D(Feet, PitchPoolAt[Index]) < PitchPoolRadius[Index] && FMath::Abs(Feet.Z - PitchPoolAt[Index].Z) < 120.0f)
			{
				UVaelCombatStatics::ApplyStatus(Gardener, Enemy, EVaelStatus::Pitched, 1.5f);
				UVaelCombatStatics::DealDamage(Gardener, Enemy, 1.0f, EVaelElement::Fire);
			}
		}
		if (!PitchPoolLit[Index] && AVaelGroundArea::IsFireNear(GetWorld(), PitchPoolAt[Index], PitchPoolRadius[Index] * 0.3f))
		{
			PitchPoolLit[Index] = true;
			AVaelGroundArea::SpawnArea(GetWorld(), PitchPoolAt[Index], EVaelElement::Fire, PitchPoolRadius[Index], FMath::Max(PitchPoolSeconds - PitchPoolAge[Index], 2.0f), 14.0f, Gardener, true);
		}
	}
}

void AVaelPlantTower::UpdateSwamp(float DeltaSeconds, float Height)
{
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	AVaelCharacter* Gardener = GetGardener();
	const FVector Ground = GetActorLocation();
	const float Time = GetWorld()->GetTimeSeconds();
	const float H = FMath::Max(Height, 1.0f);
	const float Appear = FMath::SmoothStep(0.3f, 1.0f, DragonGrow);
	const bool bShown = Appear > 0.02f && !bAbsorbed;
	const float Thick = H / 200.0f;
	const float Reach = Settings->DragonEarthRootReach;

	// The swamp wells out round it as it rises, as wide as its roots reach
	if (SwampPool == nullptr && bShown && Appear > 0.3f)
	{
		SwampPool = NewObject<UVaelSurfacePoolComponent>(this);
		SwampPool->SetupAttachment(RootComponent);
		SwampPool->SetUsingAbsoluteRotation(true);
		SwampPool->SetUsingAbsoluteScale(true);
		SwampPool->RegisterComponent();
		// Not a smooth whirl: a thick, slowly crawling bog, full of bubbles
		SwampPool->Spread(VaelAssets::LoadOptional(UVaelMagicSettings::Get()->MoorPoolMaterial), Reach * 0.95f, 0.0f);
		if (UMaterialInstanceDynamic* BogLiquid = SwampPool->GetLiquid())
		{
			BogLiquid->SetScalarParameterValue(TEXT("Strudel"), 0.0f);
			BogLiquid->SetScalarParameterValue(TEXT("Kachel"), 5.0f);
			BogLiquid->SetScalarParameterValue(TEXT("Fluss"), 0.06f);
			BogLiquid->SetScalarParameterValue(TEXT("Blasen"), 0.6f);
			BogLiquid->SetScalarParameterValue(TEXT("Relief"), 4.0f);
			BogLiquid->SetScalarParameterValue(TEXT("Rauheit"), 0.2f);
			BogLiquid->SetVectorParameterValue(TEXT("FarbeTief"), FLinearColor(0.012f, 0.016f, 0.006f));
			BogLiquid->SetVectorParameterValue(TEXT("FarbeHell"), FLinearColor(0.07f, 0.075f, 0.03f));
		}
	}

	// The mud flows over its head like a living sludge: rings of it well up on the crown of the skull and slide down over it,
	// widening, sagging and wobbling, until they run into the swamp at the waterline; a new one wells up as the last sinks
	for (int32 Ring = 0; Ring < SwampRings; ++Ring)
	{
		const float Phase = FMath::Frac(Time * 0.32f + Ring / float(SwampRings));
		const float Z = FMath::Lerp(34.0f, SwampWaterline - 2.0f, Phase);
		const float Open = FMath::Sqrt(FMath::Max(1.0f - FMath::Square((Z - SwampWaterline + 2.0f) / 22.0f), 0.0f));
		const float Swell = FMath::Sin(Phase * UE_PI);
		FVector Points[SwampRingPieces];
		for (int32 Piece = 0; Piece < SwampRingPieces; ++Piece)
		{
			const float Angle = 2.0f * UE_PI * Piece / SwampRingPieces;
			const float Wobble = 1.0f + 0.1f * FMath::Sin(Angle * 3.0f + Time * 2.3f + Ring * 1.7f);
			// Sagging lower on the flanks than over the ridge, like a drop running down
			const float Sag = 3.0f * Phase * FMath::Square(FMath::Sin(Angle));
			Points[Piece] = FVector(-4.0f + 44.0f * Open * Wobble * FMath::Cos(Angle), 27.0f * Open * Wobble * FMath::Sin(Angle), Z - Sag);
		}
		for (int32 Piece = 0; Piece < SwampRingPieces; ++Piece)
		{
			if (!SwampCurtains.IsValidIndex(Ring * SwampRingPieces + Piece))
			{
				continue;
			}
			USplineMeshComponent* Strand = SwampCurtains[Ring * SwampRingPieces + Piece];
			Strand->SetVisibility(bShown);
			if (!bShown)
			{
				continue;
			}
			const FVector& A = Points[Piece];
			const FVector& B = Points[(Piece + 1) % SwampRingPieces];
			const FVector TA = (B - Points[(Piece + SwampRingPieces - 1) % SwampRingPieces]) * 0.5f;
			const FVector TB = (Points[(Piece + 2) % SwampRingPieces] - A) * 0.5f;
			const float Width = FMath::Max(0.4f + 1.3f * Swell, 0.05f);
			LayStrand(Strand, A, TA, B, TB, FVector2D(Width), FVector2D(Width));
		}
	}

	// The mud draws out in strings: a lump of it slides off the head and sinks towards the swamp, stretching a string behind it
	// that grows longer and thinner until it tears, and the next one starts somewhere else
	for (int32 Index = 0; Index < SwampStringCount; ++Index)
	{
		const float Run = Time * 0.35f + Index * 0.37f;
		const float Phase = FMath::Frac(Run);
		const float Seed = FMath::Frac(FMath::Floor(Run) * 0.6180339f + Index * 0.4142f);
		const float Angle = Seed * 2.0f * UE_PI;
		const float AnchorZ = 26.0f + 4.0f * FMath::Frac(Seed * 7.3f);
		const FVector Anchor(-4.0f + 34.0f * FMath::Cos(Angle), 21.0f * FMath::Sin(Angle), AnchorZ);
		const FVector Out = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
		// The lump sinks slowly at first, then faster as the string thins
		const float Fall = (AnchorZ - SwampWaterline + 3.0f) * FMath::Square(Phase);
		const FVector Lump = Anchor + Out * (4.0f + 6.0f * Phase) - FVector(0.0f, 0.0f, Fall);
		const FVector Middle = FMath::Lerp(Anchor, Lump, 0.55f) + Out * 2.0f;
		const float Neck = FMath::Lerp(0.6f, 0.05f, Phase);
		const bool bShow = bShown && Phase < 0.97f;
		for (int32 Piece = 0; Piece < 2; ++Piece)
		{
			if (!SwampStrings.IsValidIndex(Index * 2 + Piece))
			{
				continue;
			}
			USplineMeshComponent* String = SwampStrings[Index * 2 + Piece];
			String->SetVisibility(bShow);
			if (!bShow)
			{
				continue;
			}
			const FVector A = Piece == 0 ? Anchor : Middle;
			const FVector B = Piece == 0 ? Middle : Lump;
			const FVector Way = (B - A) + FVector(0.0f, 0.0f, -2.0f);
			LayStrand(String, A, Way, B, Way, FVector2D(Piece == 0 ? 0.9f : Neck), FVector2D(Piece == 0 ? Neck : 0.5f + 0.4f * Phase));
		}
	}

	// The swamp is thick and alive: bubbles of mud swell up all over it and burst, spattering
	SwampBubbleTick -= DeltaSeconds;
	if (SwampBubbleTick <= 0.0f && bShown && Appear > 0.5f && Gardener != nullptr)
	{
		SwampBubbleTick = FMath::FRandRange(0.08f, 0.2f);
		const float Around = FMath::FRandRange(0.0f, 2.0f * UE_PI);
		const float Out = Reach * 0.9f * FMath::Sqrt(FMath::FRand());
		FVaelDebris Splash;
		Splash.Count = FMath::RandRange(4, 9);
		Splash.Spread = 10.0f;
		Splash.Speed = 40.0f;
		Splash.Lift = FMath::FRandRange(90.0f, 170.0f);
		Splash.Lifetime = 0.7f;
		Splash.MinSize = 2.0f;
		Splash.MaxSize = 6.0f;
		Splash.Color = FLinearColor(0.05f, 0.06f, 0.03f);
		Splash.bMud = true;
		AVaelDebrisBurst::Spawn(Gardener, Ground + FVector(FMath::Cos(Around), FMath::Sin(Around), 0.0f) * Out + FVector(0.0f, 0.0f, 3.0f), Splash);
	}

	// Whoever wades in the swamp is slowed
	SwampSlowTick -= DeltaSeconds;
	if (SwampSlowTick <= 0.0f && bShown && Appear > 0.9f && !bWithering && Gardener != nullptr)
	{
		SwampSlowTick = 0.25f;
		for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
		{
			AVaelCharacterBase* Enemy = *It;
			if (FVector::Dist2D(Enemy->GetActorLocation(), Ground) <= Reach * 0.95f && UVaelCombatStatics::CanDamage(Gardener, Enemy))
			{
				UVaelCombatStatics::ApplyStatus(Gardener, Enemy, EVaelStatus::Slowed, 0.6f);
			}
		}
	}
}

void AVaelPlantTower::UpdateEarth(float DeltaSeconds, float Height)
{
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	AVaelCharacter* Gardener = GetGardener();
	const FVector Ground = GetActorLocation();
	const FVector Up = FVector::UpVector;
	const float Time = GetWorld()->GetTimeSeconds();
	const float H = FMath::Max(Height, 1.0f);
	const float Appear = FMath::SmoothStep(0.3f, 1.0f, DragonGrow);
	const bool bShown = Appear > 0.02f && !bAbsorbed;
	const int32 Roots = EarthRoots.Num() / 4;
	const float Reach = Settings->DragonEarthRootReach * Appear;
	const float Thick = H / 200.0f;

	// The roots lie in rings round the dragon: each ring is a few arches of root that break out of the earth, bow over it and
	// dive back in. The rings turn slowly, each the other way than the next, are never quite round, and every arch rises and
	// sinks on its own, so roots keep surfacing and going under again all over the field
	const int32 RingCount = 3;
	TArray<FVector, TInlineAllocator<128>> Points;
	TArray<float, TInlineAllocator<32>> Surfaced;
	Points.SetNum(Roots * 5);
	Surfaced.SetNum(Roots);
	int32 Root = 0;
	for (int32 Ring = 0; Ring < RingCount; ++Ring)
	{
		const int32 Arches = Ring < RingCount - 1 ? FMath::Max(1, Roots * (Ring + 2) / 12) : Roots - Root;
		const float Dir = Ring % 2 == 0 ? 1.0f : -1.0f;
		const float RingRadius = FMath::Max(H * 0.55f, Reach * (0.4f + 0.3f * Ring));
		for (int32 Arch = 0; Arch < Arches && Root < Roots; ++Arch, ++Root)
		{
			const float Slot = 2.0f * UE_PI / Arches;
			const float Center = Arch * Slot + Ring * 0.9f + Dir * Time * 0.12f + 0.25f * FMath::Sin(Time * 0.3f + Root);
			const float Span = Slot * (0.55f + 0.12f * FMath::Sin(Time * 0.4f + Root * 1.9f));
			const float Surface = FMath::Clamp(0.35f + 0.85f * FMath::Sin(Time * 0.6f * (1.0f + 0.1f * Ring) + Root * 2.1f), -0.3f, 1.0f);
			Surfaced[Root] = Surface;
			for (int32 K = 0; K < 5; ++K)
			{
				const float Along = K / 4.0f;
				const float Angle = Center + (Along - 0.5f) * Span;
				const float Radius = RingRadius * (1.0f + 0.09f * FMath::Sin(Angle * 3.0f + Ring * 1.3f + Time * 0.25f * Dir));
				FVector Point = Ground + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Radius;
				const float Bow = FMath::Sin(UE_PI * Along);
				Point.Z += -H * 0.1f + (H * 0.1f + H * 0.22f * Surface) * Bow;
				Points[Root * 5 + K] = Point;
			}
		}
	}

	// Sumpfdrache: no rings of roots, arms of mud (Boris 2026-12-19). They rise out of the swamp, most of them right by an
	// enemy wading in it, stand up, bend over and curl their tips, and sink back; one that touches him seizes him
	if (bSwampDragon)
	{
		TArray<const AActor*, TInlineAllocator<16>> Waders;
		if (Gardener != nullptr)
		{
			for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
			{
				if (FVector::Dist2D(It->GetActorLocation(), Ground) < Reach * 0.95f && UVaelCombatStatics::CanDamage(Gardener, *It) && !It->IsDefeated())
				{
					Waders.Add(*It);
				}
			}
		}
		for (int32 Arm = 0; Arm < Roots; ++Arm)
		{
			const float Run = Time * 0.22f + Arm * 0.618f;
			const float Phase = FMath::Frac(Run);
			const float Seed = FMath::Frac(FMath::Sin(FMath::Floor(Run) * 12.9898f + Arm * 78.233f) * 43758.5453f);
			const float Surface = FMath::Clamp(FMath::Sin(Phase * UE_PI) * 1.4f - 0.2f, -0.3f, 1.0f);
			Surfaced[Arm] = Surface;
			const float Angle = Seed * 2.0f * UE_PI;
			FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
			FVector Foot = Ground + Out * Reach * (0.3f + 0.6f * FMath::Frac(Seed * 7.1f));
			if (!Waders.IsEmpty() && Seed < 0.75f)
			{
				const AActor* Wader = Waders[FMath::Min(int32(Seed * 7.0f), Waders.Num() - 1) % Waders.Num()];
				Foot = Wader->GetActorLocation() + Out * (60.0f + Wader->GetSimpleCollisionRadius());
				Foot.Z = Ground.Z;
				Out = -Out;
			}
			const FVector Curl = Out;
			const FVector Across = FVector::CrossProduct(Up, Out);
			const float Rise = 120.0f * Thick * FMath::Max(Surface, 0.0f);
			const float Sway = FMath::Sin(Time * 1.3f + Arm * 1.7f);
			Points[Arm * 5 + 0] = Foot - Up * 25.0f * Thick;
			Points[Arm * 5 + 1] = Foot + Up * Rise * 0.35f + Across * Sway * 8.0f * Thick;
			Points[Arm * 5 + 2] = Foot + Up * Rise * 0.7f + Curl * Rise * 0.1f + Across * Sway * 12.0f * Thick;
			Points[Arm * 5 + 3] = Foot + Up * Rise * 0.9f + Curl * Rise * 0.3f;
			Points[Arm * 5 + 4] = Foot + Up * Rise * 0.65f + Curl * Rise * 0.5f - Across * Sway * 6.0f * Thick;
		}
	}

	// A root holding an enemy reaches its end to him and winds round his feet
	for (const TPair<TWeakObjectPtr<AActor>, int32>& Hold : EarthHeldBy)
	{
		const AActor* Held = Hold.Key.Get();
		if (Held == nullptr || !Points.IsValidIndex(Hold.Value * 5 + 4))
		{
			continue;
		}
		const FVector Feet = Held->GetActorLocation() - Up * Held->GetSimpleCollisionHalfHeight() * 0.8f;
		const FVector Wind = FVector(FMath::Cos(Time * 6.0f), FMath::Sin(Time * 6.0f), 0.0f) * 25.0f;
		const int32 First = Hold.Value * 5;
		// A mud arm winds up round him in a spiral, up to his chest
		if (bSwampDragon)
		{
			const float Girth = Held->GetSimpleCollisionRadius() + 12.0f;
			const float Tall = Held->GetSimpleCollisionHalfHeight() * 1.3f;
			for (int32 K = 0; K < 5; ++K)
			{
				const float Along = K / 4.0f;
				const float Turn = Time * 1.5f + Along * 2.0f * UE_PI * 1.2f;
				Points[First + K] = Feet - Up * (K == 0 ? 25.0f : 0.0f) + FVector(FMath::Cos(Turn), FMath::Sin(Turn), 0.0f) * Girth * (K == 0 ? 1.6f : 1.0f - 0.2f * Along) + Up * Tall * Along;
			}
			Surfaced[Hold.Value] = 1.0f;
			continue;
		}
		Points[First + 2] = Feet + Wind + Up * 30.0f;
		Points[First + 1] = FMath::Lerp(Points[First + 1], Feet - Wind + Up * 10.0f, 0.5f);
		Points[First + 3] = FMath::Lerp(Points[First + 3], Feet - Wind + Up * 10.0f, 0.5f);
		Surfaced[Hold.Value] = 1.0f;
	}

	for (Root = 0; Root < Roots; ++Root)
	{
		for (int32 K = 0; K < 4; ++K)
		{
			USplineMeshComponent* Piece = EarthRoots[Root * 4 + K];
			Piece->SetVisibility(bShown && Surfaced[Root] > -0.25f);
			if (!bShown)
			{
				continue;
			}
			const FVector A = Points[Root * 5 + K];
			const FVector B = Points[Root * 5 + K + 1];
			const FVector TA = (B - Points[Root * 5 + FMath::Max(K - 1, 0)]) * 0.5f;
			const FVector TB = (Points[Root * 5 + FMath::Min(K + 2, 4)] - A) * 0.5f;
			const FTransform& Frame = GetActorTransform();
			Piece->SetStartAndEnd(Frame.InverseTransformPosition(A), Frame.InverseTransformVectorNoScale(TA), Frame.InverseTransformPosition(B), Frame.InverseTransformVectorNoScale(TB), false);
			// A mud arm runs out to a point, so it can wind round its prey (Boris 2026-12-19)
			const float StartWidth = bSwampDragon ? FMath::Lerp(1.7f, 0.06f, FMath::Pow(K / 4.0f, 1.3f)) : (K == 0 ? 1.1f : 1.5f);
			const float EndWidth = bSwampDragon ? FMath::Lerp(1.7f, 0.06f, FMath::Pow((K + 1) / 4.0f, 1.3f)) : (K == 3 ? 1.1f : 1.5f);
			Piece->SetStartScale(FVector2D(StartWidth * Thick), false);
			Piece->SetEndScale(FVector2D(EndWidth * Thick), false);
			Piece->SetStartRoll(Root + K * 0.7f, false);
			Piece->SetEndRoll(Root + K * 0.7f + 0.7f, false);
			Piece->UpdateMesh();
		}
	}

	// An arch coming up tears the earth open: clods fly where it breaks through and where its ends go into the ground; one
	// sinking back crumbles a little earth after it
	EarthRootTear -= DeltaSeconds;
	if (EarthRootTear <= 0.0f && bShown && Gardener != nullptr)
	{
		EarthRootTear = 0.2f;
		EarthRootSurface.SetNumZeroed(Roots);
		for (int32 Arch = 0; Arch < Roots; ++Arch)
		{
			const float Change = Surfaced[Arch] - EarthRootSurface[Arch];
			EarthRootSurface[Arch] = Surfaced[Arch];
			if (Surfaced[Arch] < -0.25f || FMath::Abs(Change) < 0.01f)
			{
				continue;
			}
			const bool bRising = Change > 0.0f;
			const float Force = FMath::Clamp(FMath::Abs(Change) * 6.0f, 0.3f, 1.4f) * (bRising ? 1.0f : 0.4f);
			for (int32 K = 0; K < 5; K += 2)
			{
				const bool bBreaking = K == 2;
				if (bBreaking && (!bRising || Surfaced[Arch] > 0.35f))
				{
					continue;
				}
				FVector Hole = Points[Arch * 5 + K];
				Hole.Z = Ground.Z;
				FVaelDebris Clods;
				Clods.Count = FMath::RoundToInt((bBreaking ? 22.0f : 12.0f) * Force);
				Clods.Spread = Thick * (bBreaking ? 30.0f : 18.0f);
				Clods.Speed = 110.0f * Force;
				Clods.Lift = (bBreaking ? 260.0f : 170.0f) * Force;
				Clods.Lifetime = 1.4f;
				Clods.MinSize = 6.0f;
				Clods.MaxSize = bBreaking ? 20.0f : 14.0f;
				Clods.Color = bSwampDragon ? FLinearColor(0.06f, 0.07f, 0.03f) : FLinearColor(0.32f, 0.24f, 0.16f);
				Clods.bStones = !bSwampDragon;
				Clods.bMud = bSwampDragon;
				Clods.Count = Clods.Count * 3 / 2;
				AVaelDebrisBurst::Spawn(Gardener, Hole, Clods);
			}
		}
	}

	// Who the roots touch is held: he can't move while a root is on him, a while after it left him too
	const float Now = Time;
	EarthHoldTick -= DeltaSeconds;
	if (EarthHoldTick <= 0.0f && bShown && Appear > 0.9f && !bWithering && Gardener != nullptr)
	{
		EarthHoldTick = 0.15f;
		for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
		{
			AVaelCharacterBase* Enemy = *It;
			if (FVector::Dist2D(Enemy->GetActorLocation(), Ground) > Reach + 200.0f || !UVaelCombatStatics::CanDamage(Gardener, Enemy))
			{
				continue;
			}
			const FVector At = Enemy->GetActorLocation();
			const float Touch = 55.0f + Enemy->GetSimpleCollisionRadius();
			int32 Toucher = INDEX_NONE;
			for (int32 Arch = 0; Arch < Roots && Toucher == INDEX_NONE; ++Arch)
			{
				for (int32 K = 1; K < 5 && Surfaced[Arch] > 0.0f; ++K)
				{
					const FVector Near = FMath::ClosestPointOnSegment(At, Points[Arch * 5 + K - 1], Points[Arch * 5 + K]);
					if (FVector::Dist2D(Near, At) < Touch)
					{
						Toucher = Arch;
						break;
					}
				}
			}
			const TWeakObjectPtr<AActor> Key(Enemy);
			if (Toucher != INDEX_NONE)
			{
				if (!EarthHeld.Contains(Key))
				{
					EarthHeldBy.Add(Key, Toucher);
					UVaelCombatTextSubsystem::PostReaction(Enemy, NSLOCTEXT("VaelPlantTower", "EarthHold", "Gefesselt!"));
				}
				EarthHeld.Add(Key, Now + Settings->DragonEarthHoldSeconds);
			}
			if (const float* Until = EarthHeld.Find(Key); Until != nullptr && *Until > Now)
			{
				Enemy->ApplyStun(0.25f);
			}
		}
	}
	for (auto It = EarthHeld.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || It.Value() < Now)
		{
			EarthHeldBy.Remove(It.Key());
			It.RemoveCurrent();
		}
	}

	// Only a held enemy is bitten: the head dives, and the jaws break out of the ground under him
	DiveCooldown = FMath::Max(0.0f, DiveCooldown - DeltaSeconds);
	if (DiveTime < 0.0f && DiveCooldown <= 0.0f && !bWithering && Gardener != nullptr)
	{
		for (const TPair<TWeakObjectPtr<AActor>, float>& Hold : EarthHeld)
		{
			if (AActor* Prey = Hold.Key.Get())
			{
				DiveTime = 0.0f;
				DiveTarget = Prey;
				DivePoint = Prey->GetActorLocation();
				bDiveSnapped = false;
				break;
			}
		}
	}
	if (DiveTime < 0.0f)
	{
		if (EarthJawFrame != nullptr && EarthJawFrame->IsVisible())
		{
			EarthJawFrame->SetVisibility(false, true);
		}
		return;
	}
	const float Before = DiveTime;
	DiveTime += DeltaSeconds;
	if (const AActor* Prey = DiveTarget.Get(); Prey != nullptr && DiveTime < 0.75f)
	{
		DivePoint = Prey->GetActorLocation();
	}
	auto Earth = [&](const FVector& At, int32 Count, float Speed, float Lift, float Spread)
	{
		FVaelDebris Clods;
		Clods.Count = Count;
		Clods.Spread = Spread;
		Clods.Speed = Speed;
		Clods.Lift = Lift;
		Clods.Lifetime = 1.2f;
		Clods.MinSize = 3.0f;
		Clods.MaxSize = 10.0f;
		Clods.Color = bSwampDragon ? FLinearColor(0.05f, 0.06f, 0.025f) : FLinearColor(0.14f, 0.1f, 0.07f);
		Clods.bStones = !bSwampDragon;
		Clods.bMud = bSwampDragon;
		Clods.Count = Count * 2;
		AVaelDebrisBurst::Spawn(Gardener, At, Clods);
	};
	FVector Floor = DivePoint;
	if (const AActor* Prey = DiveTarget.Get())
	{
		Floor.Z -= Prey->GetSimpleCollisionHalfHeight();
	}
	// The head plunges into the earth by its foot
	if (Before < 0.45f && DiveTime >= 0.45f && Gardener != nullptr)
	{
		Earth(Ground + (DivePoint - Ground).GetSafeNormal2D() * H * 0.3f, 40, 300.0f, 380.0f, H * 0.15f);
		UVaelHitFeedbackSubsystem::Shake(this, 0.3f);
	}
	// The ground rumbles on the way to the prey
	if (DiveTime >= 0.45f && DiveTime < 0.75f && Gardener != nullptr && FMath::FRand() < 0.4f)
	{
		Earth(FMath::Lerp(Ground, Floor, (DiveTime - 0.45f) / 0.3f), 5, 100.0f, 120.0f, 20.0f);
	}
	// The jaws: out of the ground under the prey, wide open, snapping shut on him, and back down
	// The swamp dragon holds its prey in its jaws a while and drags him down into the mud (Boris 2026-12-19)
	const float Hold = GetDiveHold();
	const float SnapTime = DiveTime - 0.75f;
	const float Snap = SnapTime < 0.44f ? SnapTime / 0.8f : (SnapTime < 0.44f + Hold ? 0.55f : (SnapTime - Hold) / 0.8f);
	if (Hold > 0.0f && SnapTime >= 0.44f && SnapTime < 0.44f + Hold && Gardener != nullptr)
	{
		SwampDragTick -= DeltaSeconds;
		if (SwampDragTick <= 0.0f)
		{
			SwampDragTick = 0.4f;
			if (AActor* Prey = DiveTarget.Get(); Prey != nullptr && FVector::Dist2D(Prey->GetActorLocation(), DivePoint) < 250.0f)
			{
				FVaelSpellHit Drag;
				Drag.Element = EVaelElement::Earth;
				Drag.Damage = Settings->DragonEarthBiteDamage * 0.25f;
				Drag.StunDuration = 0.5f;
				UVaelCombatStatics::ApplySpellHit(Gardener, Prey, Drag, -Up);
			}
			FVaelDebris Mud;
			Mud.Count = 14;
			Mud.Spread = 40.0f;
			Mud.Speed = 90.0f;
			Mud.Lift = 160.0f;
			Mud.Lifetime = 0.9f;
			Mud.MinSize = 3.0f;
			Mud.MaxSize = 9.0f;
			Mud.Color = FLinearColor(0.05f, 0.06f, 0.025f);
			Mud.bMud = true;
			AVaelDebrisBurst::Spawn(Gardener, Floor, Mud);
		}
	}
	if (EarthJawFrame != nullptr)
	{
		const bool bJaws = Snap > 0.0f && Snap < 1.0f;
		if (EarthJawFrame->IsVisible() != bJaws)
		{
			EarthJawFrame->SetVisibility(bJaws, true);
		}
		if (bJaws)
		{
			const float JawLength = H * 0.45f;
			const float Rise = FMath::Sin(FMath::Min(Snap, 1.0f) * UE_PI);
			FVector Toward = (Ground - Floor).GetSafeNormal2D();
			if (Toward.IsNearlyZero())
			{
				Toward = FVector::ForwardVector;
			}
			EarthJawFrame->SetWorldLocationAndRotation(Floor - Up * JawLength * (1.0f - Rise) * 0.9f + Up * JawLength * 0.1f, FRotationMatrix::MakeFromXZ(Up, Toward).Rotator());
			EarthJawFrame->SetWorldScale3D(FVector(JawLength / 150.0f));
			const float Gape = Snap < 0.45f ? 45.0f * FMath::SmoothStep(0.0f, 0.3f, Snap) : 45.0f * (1.0f - FMath::SmoothStep(0.45f, 0.55f, Snap));
			EarthJawLower->SetRelativeLocationAndRotation(FVector(-6.0f, 0.0f, -6.0f), FRotator(-Gape, 0.0f, 0.0f));
			EarthJawUpper->SetRelativeLocationAndRotation(FVector(-6.0f, 0.0f, 6.0f), FRotator(Gape, 0.0f, 180.0f));
		}
	}
	if (Snap > 0.0f && Before < 0.75f && Gardener != nullptr)
	{
		Earth(Floor, 60, 420.0f, 560.0f, H * 0.15f);
		UVaelHitFeedbackSubsystem::Shake(this, 0.4f);
	}
	if (!bDiveSnapped && Snap >= 0.5f)
	{
		bDiveSnapped = true;
		if (AActor* Prey = DiveTarget.Get(); Prey != nullptr && Gardener != nullptr && FVector::Dist2D(Prey->GetActorLocation(), DivePoint) < 200.0f)
		{
			FVaelSpellHit Bite;
			Bite.Element = EVaelElement::Earth;
			Bite.Damage = Settings->DragonEarthBiteDamage;
			Bite.StunDuration = Settings->DragonEarthBiteStun;
			UVaelCombatStatics::ApplySpellHit(Gardener, Prey, Bite, Up);
		}
		Earth(Floor + Up * 40.0f, 30, 260.0f, 300.0f, 40.0f);
	}
	// It comes up again by its foot
	if (Before < 1.6f + Hold && DiveTime >= 1.6f + Hold && Gardener != nullptr)
	{
		Earth(Ground + (DivePoint - Ground).GetSafeNormal2D() * H * 0.3f, 40, 300.0f, 420.0f, H * 0.15f);
	}
	if (DiveTime >= 2.3f + Hold || bWithering)
	{
		DiveTime = -1.0f;
		DiveTarget = nullptr;
		DiveCooldown = Settings->DragonEarthBitePause;
	}
}

void AVaelPlantTower::UpdateWings(float DeltaSeconds, float Height)
{
	if (WingBlades.IsEmpty() || WingBones.IsEmpty())
	{
		return;
	}
	const float Grown = FMath::Max(Height / 200.0f, 0.1f);
	const float H = FMath::Max(Height, 1.0f);
	const float Time = GetWorld()->GetTimeSeconds();
	const float Appear = FMath::SmoothStep(0.45f, 1.0f, DragonGrow);
	const bool bShown = Appear > 0.02f && !bAbsorbed;
	const FVector Up = FVector::UpVector;
	FVector Forward = HeadFacing.GetSafeNormal2D();
	if (Forward.IsNearlyZero())
	{
		Forward = FVector::ForwardVector;
	}
	const FVector Side = FVector::CrossProduct(Up, Forward);

	// The strike: raise and draw back (0 to 0.2 s), then sweep forward so the fan flies ahead (loosed at 0.26 s), settle
	float SpreadGoal = 0.85f;
	float LiftGoal = 0.45f + 0.2f * FMath::Sin(Time * 2.3f);
	float SweepGoal = 0.0f;
	float Speed = 6.0f;
	const bool bCharging = Target.IsValid() && !bWithering && FireCountdown < 0.8f && WingStrike < 0.0f;
	if (bCharging)
	{
		SpreadGoal = 1.0f;
		LiftGoal = 0.9f;
		SweepGoal = -0.4f;
	}
	if (WingStrike >= 0.0f)
	{
		WingStrike += DeltaSeconds;
		const bool bDraw = WingStrike < 0.2f;
		SpreadGoal = 1.0f;
		LiftGoal = bDraw ? 1.0f : 0.15f;
		SweepGoal = bDraw ? -0.5f : 0.75f;
		Speed = bDraw ? 14.0f : 26.0f;
		if (!bWingFired && WingStrike >= 0.26f)
		{
			bWingFired = true;
			bWhirlBeat = !bWhirlBeat;
			AVaelCharacter* Gardener = GetGardener();
			const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
			// The blast beat: a gust of air throws the enemies ahead back, and the blades fly in it
			// The pollen dragon breathes pollen at the enemy on every beat instead of the gust and the blades
			if (bPollenDragon && Gardener != nullptr)
			{
				BreathePollen(BurstTarget.IsValid() ? BurstTarget->GetActorLocation() : GetActorLocation() + Forward * 600.0f);
			}
			if (!bWhirlBeat && Gardener != nullptr && !bPollenDragon)
			{
				const FVector From = GetActorLocation();
				FVaelSpellHit Blast;
				Blast.Element = EVaelElement::Air;
				Blast.Damage = Settings->DragonBlastDamage * WingPower;
				Blast.Knockback = Settings->DragonBlastKnockback;
				const float MinDot = FMath::Cos(FMath::DegreesToRadians(Settings->DragonBlastAngle));
				for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
				{
					const FVector Offset = (It->GetActorLocation() - From) * FVector(1.0f, 1.0f, 0.0f);
					if (Offset.Size() > Settings->DragonBlastReach || FVector::DotProduct(Offset.GetSafeNormal(), Forward) < MinDot || !UVaelCombatStatics::CanDamage(Gardener, *It))
					{
						continue;
					}
					UVaelCombatStatics::ApplySpellHit(Gardener, *It, Blast, Offset.GetSafeNormal());
				}
				for (int32 Puff = 1; Puff <= 4; ++Puff)
				{
					VaelSymbiosis::MuzzlePuff(this, Plant, From + Forward * Settings->DragonBlastReach * Puff / 5.0f + Up * 60.0f * Grown, bShadow, 0.6f + 0.35f * Puff);
				}
			}
			// Each grown blade flies off its wing straight ahead, the fan spread from the left wing's edge to the right wing's
			for (int32 Index = 0; Index < FeatherTips.Num() && Gardener != nullptr && !bWhirlBeat && !bPollenDragon; ++Index)
			{
				if (FeatherGrow[Index] < 0.9f)
				{
					continue;
				}
				const bool bLeft = Index < DragonWingFeathers;
				const float Share = (Index % DragonWingFeathers) / float(DragonWingFeathers - 1);
				const float Yaw = (bLeft ? -1.0f : 1.0f) * FMath::Lerp(4.0f, 30.0f, Share);
				VaelSymbiosis::FireShot(Gardener, Plant, FeatherTips[Index], Forward.RotateAngleAxis(Yaw, Up), WingPower, bShadow, Settings->TowerShotScale * 0.9f, 0.8f);
				FeatherGrow[Index] = 0.0f;
				if (Index % 3 == 0)
				{
					VaelSymbiosis::MuzzlePuff(this, Plant, FeatherTips[Index], bShadow, 0.9f);
				}
			}
			// The whirl beat raises two whirlwinds, one at each wing; they wander in towards the enemy and drag everyone into one heap
			if (Gardener != nullptr && bWhirlBeat)
			{
				const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();
				FVaelVortexSettings Vortex;
				Vortex.Hit.Element = EVaelElement::Air;
				Vortex.FireHit = Vortex.Hit;
				Vortex.FireHit.Element = EVaelElement::Fire;
				Vortex.FireHit.Status = EVaelStatus::Burning;
				Vortex.FireHit.StatusDuration = 3.0f;
				Vortex.FireHit.StatusDamagePerSecond = 4.0f;
				Vortex.DamagePerSecond = Settings->DragonWhirlDamagePerSecond * WingPower;
				Vortex.FireDamageBonus = Settings->DragonWhirlDamagePerSecond;
				Vortex.Radius = Settings->DragonWhirlRadius;
				Vortex.Speed = Settings->DragonWhirlSpeed;
				Vortex.Lifetime = Settings->DragonWhirlSeconds;
				Vortex.PullSpeed = Settings->DragonWhirlPull;
				Vortex.bAirWhirl = true;
				Vortex.GrowSeconds = 0.4f;
				Vortex.Color = bPollenDragon ? FLinearColor(1.0f, 0.78f, 0.25f) : Magic->GetElementColor(EVaelElement::Air);
				Vortex.FireColor = Magic->GetElementColor(EVaelElement::Fire);
				const FVector Ground = GetActorLocation() + Forward * 160.0f;
				const FVector Goal = BurstTarget.IsValid() ? BurstTarget->GetActorLocation() : Ground + Forward * 600.0f;
				for (int32 Whirl = 0; Whirl < 2; ++Whirl)
				{
					const FVector Start = Ground + Side * (Whirl == 0 ? -1.0f : 1.0f) * Settings->DragonWhirlSpread;
					const FVector Way = (Goal - Start).GetSafeNormal2D();
					const AVaelSpellVortex* Raised = AVaelSpellVortex::Launch(Gardener, Start, Way.IsNearlyZero() ? Forward : Way, Vortex);
					UE_LOG(LogVael, Log, TEXT("Storm dragon %s raises a whirlwind at %s: %s"), *GetName(), *Start.ToCompactString(), Raised != nullptr ? TEXT("ok") : TEXT("failed"));
				}
			}
			BendVelocity -= Forward * 0.4f;
			NeckHeadVelocity -= Forward * 120.0f * Grown;
		}
		if (WingStrike >= 0.6f || bWithering)
		{
			WingStrike = -1.0f;
		}
	}
	WingSpread = FMath::FInterpTo(WingSpread, SpreadGoal * Appear, DeltaSeconds, Speed);
	WingLift = FMath::FInterpTo(WingLift, LiftGoal, DeltaSeconds, Speed);
	WingSweep = FMath::FInterpTo(WingSweep, SweepGoal, DeltaSeconds, Speed);

	const FTransform& Transform = GetActorTransform();
	auto Lay = [&](USplineMeshComponent* Piece, const FVector& A, const FVector& TA, const FVector& B, const FVector& TB, float S0, float S1, float Roll)
	{
		Piece->SetVisibility(bShown);
		if (!bShown)
		{
			return;
		}
		Piece->SetStartAndEnd(Transform.InverseTransformPosition(A), Transform.InverseTransformVectorNoScale(TA),
			Transform.InverseTransformPosition(B), Transform.InverseTransformVectorNoScale(TB), false);
		Piece->SetStartScale(FVector2D(S0), false);
		Piece->SetEndScale(FVector2D(S1), false);
		Piece->SetStartRoll(Roll, false);
		Piece->SetEndRoll(Roll + 0.8f, false);
		Piece->UpdateMesh();
	};

	// The wings leave the back of the upright body, between the low back bulge and the forward one
	const FVector Shoulder = GetHookCurve(1.45f) - Forward * 6.0f * Grown;
	const float Lift = 0.5f + 0.6f * WingLift;
	for (int32 Wing = 0; Wing < 2; ++Wing)
	{
		const float SideSign = Wing == 0 ? -1.0f : 1.0f;
		const FVector Out = Side * SideSign;

		// Big curved wings (Boris 2026-12-18): an arm of two strands, shoulder up and out to the elbow, then out and a little
		// forward to the wrist, so the leading edge arches; a slow beat runs through them all the time
		const float Beat = FMath::Sin(Time * 2.2f) * (1.0f - FMath::Abs(WingSweep)) * 0.18f;
		const FVector ArmWay = (Out * FMath::Cos(Lift + Beat) + Up * FMath::Sin(Lift + Beat) + Forward * (0.8f * WingSweep - 0.3f)).GetSafeNormal();
		const FVector Elbow = Shoulder + Out * 8.0f * Grown + ArmWay * 0.42f * H * Appear;
		const FVector WristWay = (Out * 0.85f + Up * (0.2f - Beat) + Forward * (0.25f + 0.8f * WingSweep)).GetSafeNormal();
		const FVector Wrist = Elbow + WristWay * 0.36f * H * Appear;
		const int32 BoneBase = Wing * (2 + DragonWingRibs);
		Lay(WingBones[BoneBase], Shoulder, (ArmWay + Up * 0.3f).GetSafeNormal() * 0.5f * H * Appear, Elbow, (ArmWay + WristWay).GetSafeNormal() * 0.42f * H * Appear, 2.6f * Grown, 2.0f * Grown, SideSign);
		Lay(WingBones[BoneBase + 1], Elbow, (ArmWay + WristWay).GetSafeNormal() * 0.36f * H * Appear, Wrist, (WristWay - Up * 0.25f).GetSafeNormal() * 0.36f * H * Appear, 2.0f * Grown, 1.5f * Grown, SideSign + 1.0f);

		// Fingers: long strands from the wrist, from the leading one (up and out, hooking back at its tip) to the trailing one
		// (back towards the tail); each curves back towards its tip, so the edge of the wing is a row of swept arcs
		const FVector UpWay = (Up * 0.75f + Out * 0.6f + Forward * (0.9f * WingSweep - 0.1f)).GetSafeNormal();
		const FVector BackWay = (-Forward * (1.0f - 0.7f * WingSweep) - Up * 0.45f + Out * 0.15f).GetSafeNormal();
		FVector RibTips[DragonWingRibs];
		for (int32 Rib = 0; Rib < DragonWingRibs; ++Rib)
		{
			const float Share = Rib / float(DragonWingRibs - 1);
			const float Angle = FMath::Lerp(0.0f, 1.45f, Share) * WingSpread;
			const FVector Way = (UpWay * FMath::Cos(Angle) + BackWay * FMath::Sin(Angle)).GetSafeNormal();
			const float Length = FMath::Lerp(0.95f, 0.55f, Share) * H * Appear;
			const FVector Hook = (Way - Forward * (0.55f - 0.6f * WingSweep) - Up * 0.25f).GetSafeNormal();
			RibTips[Rib] = Wrist + (Way * 0.7f + Hook * 0.3f) * Length + Up * FMath::Sin(Time * 2.2f + Rib * 0.4f) * 3.0f * Grown;
			Lay(WingBones[BoneBase + 2 + Rib], Wrist, Way * Length * 1.1f, RibTips[Rib], Hook * Length * 0.9f,
				FMath::Lerp(1.5f, 1.1f, Share) * Grown, 0.15f * Grown, Rib * 0.9f);
		}

		// Skin: two Windhalm blades in each gap between two ribs, from near the elbow out to the edge between their tips
		for (int32 Gap = 0; Gap < DragonWingRibs - 1; ++Gap)
		{
			for (int32 Fill = 0; Fill < 2; ++Fill)
			{
				const int32 Index = Wing * DragonWingFeathers + Gap * 2 + Fill;
				if (!WingBlades.IsValidIndex(Index))
				{
					continue;
				}
				FeatherGrow[Index] = FMath::Min(1.0f, FeatherGrow[Index] + DeltaSeconds / 1.2f);
				const float BladeGrown = FMath::SmoothStep(0.0f, 1.0f, FeatherGrow[Index]);
				USplineMeshComponent* Blade = WingBlades[Index];
				const bool bShow = bShown && BladeGrown > 0.03f;
				Blade->SetVisibility(bShow);
				const FVector Edge = FMath::Lerp(RibTips[Gap], RibTips[Gap + 1], (Fill + 1) / 3.0f);
				const FVector Start = FMath::Lerp(Wrist, Edge, 0.06f);
				const FVector Tip = Start + (FMath::Lerp(Wrist, Edge, 0.94f) - Start) * BladeGrown;
				FeatherTips[Index] = Tip;
				if (!bShow)
				{
					continue;
				}
				const FVector Way = Tip - Start;
				Lay(Blade, Start, Way, Tip, Way, Plant->GetLook(bShadow)->FingerThickness * 2.6f * Grown, Plant->GetLook(bShadow)->FingerThickness * 1.2f * Grown, SideSign * 1.57f);
			}
		}

		// The inner wing: along the arm from the shoulder to the wrist hang long blades back towards the body (the lower tier),
		// longest at the wrist where they meet the trailing finger, and over them a row of short ones (the upper tier)
		const FVector HangWay = (-Forward * (0.8f - 0.6f * WingSweep) - Up * 0.55f + Out * 0.1f).GetSafeNormal();
		// Wooden ribs carry the inner wing too, curving back at their tips like the fingers
		for (int32 Rib = 0; Rib < DragonWingInnerRibs; ++Rib)
		{
			const int32 Index = Wing * DragonWingInnerRibs + Rib;
			if (!WingInnerRibs.IsValidIndex(Index))
			{
				continue;
			}
			const float T = (Rib + 0.6f) / DragonWingInnerRibs;
			const FVector Foot = T < 0.5f ? FMath::Lerp(Shoulder + Out * 6.0f * Grown, Elbow, T * 2.0f) : FMath::Lerp(Elbow, Wrist, T * 2.0f - 1.0f);
			const FVector Way = (HangWay + Out * (0.25f * T)).GetSafeNormal();
			const FVector Hook = (Way - Forward * 0.4f - Up * 0.2f).GetSafeNormal();
			const float Length = FMath::Lerp(0.34f, 0.6f, T) * H * Appear;
			const FVector Tip = Foot + (Way * 0.75f + Hook * 0.25f) * Length + Up * FMath::Sin(Time * 2.2f + Rib * 0.6f) * 2.0f * Grown;
			Lay(WingInnerRibs[Index], Foot, Way * Length * 1.1f, Tip, Hook * Length * 0.9f, FMath::Lerp(1.2f, 1.4f, T) * Grown, 0.15f * Grown, Rib * 0.7f);
		}
		for (int32 Tier = 0; Tier < 2; ++Tier)
		{
			for (int32 Along = 0; Along < DragonWingInner; ++Along)
			{
				const int32 Index = (Wing * 2 + Tier) * DragonWingInner + Along;
				if (!WingCoverts.IsValidIndex(Index))
				{
					continue;
				}
				const float T = (Along + 0.5f) / DragonWingInner;
				const FVector Foot = T < 0.5f ? FMath::Lerp(Shoulder + Out * 6.0f * Grown, Elbow, T * 2.0f) : FMath::Lerp(Elbow, Wrist, T * 2.0f - 1.0f);
				const float Length = (Tier == 0 ? FMath::Lerp(0.3f, 0.6f, T) : FMath::Lerp(0.16f, 0.3f, T)) * H * Appear;
				const FVector Way = (HangWay + Out * (0.25f * T) + Up * (Tier == 1 ? 0.15f : 0.0f)).GetSafeNormal();
				const FVector Start = Foot + Up * (Tier == 1 ? 2.0f : -1.0f) * Grown;
				const FVector Tip = Start + Way * Length + Up * FMath::Sin(Time * 2.2f + Along * 0.5f) * 2.0f * Grown;
				Lay(WingCoverts[Index], Start, Way * Length, Tip, (Way - Up * 0.2f).GetSafeNormal() * Length,
					Plant->GetLook(bShadow)->FingerThickness * (Tier == 0 ? 2.8f : 2.2f) * Grown, Plant->GetLook(bShadow)->FingerThickness * 1.0f * Grown, SideSign * 1.57f);
			}
		}
	}
}

namespace
{
	constexpr int32 PollenNeckCups = 6;
	constexpr int32 PollenHeadCups = 5;
	constexpr int32 PollenFieldMax = 6;
	constexpr int32 PollenFeverDensity = 3;
	constexpr float PollenCloudSeconds = 6.0f;
	constexpr float PollenFieldSeconds = 7.0f;
	const FLinearColor PollenGold(1.0f, 0.72f, 0.12f);
	const FLinearColor PollenPale(1.0f, 0.95f, 0.55f);
	const FLinearColor FeverRed(1.0f, 0.32f, 0.08f);
	const FLinearColor FeverRose(0.9f, 0.15f, 0.3f);
	constexpr int32 PollenCollarInner = 14;
	constexpr int32 PollenCollarOuter = 12;
	constexpr int32 PollenBraidCount = 4;
	constexpr int32 PollenBraidPetals = 7;
	const TCHAR* PollenPetalPath = TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm/Glasurbluete/SM_Glasurbluete_Blatt.SM_Glasurbluete_Blatt");
	const TCHAR* PollenCupPath = TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm/Glasurbluete/SM_Glasurbluete_Kelch.SM_Glasurbluete_Kelch");

	/** The open lily of the Glasurbluete (Boris 2026-12-19: the pollen dragon's chalices), 10 cm from its stalk up on +Z */
	UStaticMeshComponent* MakePollenCup(AActor* Owner, const TCHAR* Path = PollenCupPath)
	{
		UStaticMesh* Cup = LoadObject<UStaticMesh>(nullptr, Path);
		if (Cup == nullptr)
		{
			return nullptr;
		}
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Owner);
		Piece->SetStaticMesh(Cup);
		Piece->SetMobility(EComponentMobility::Movable);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCastShadow(true);
		Piece->SetUsingAbsoluteLocation(true);
		Piece->SetUsingAbsoluteRotation(true);
		Piece->SetUsingAbsoluteScale(true);
		Piece->SetupAttachment(Owner->GetRootComponent());
		Piece->RegisterComponent();
		Piece->SetVisibility(false);
		return Piece;
	}

	/** Lays a petal of the Glasurbluete with its root at Foot along Way, Length long and Wide as broad (1: its own shape),
	 *  its inner face towards Face */
	void PlacePetal(UStaticMeshComponent* Petal, const FVector& Foot, const FVector& Way, const FVector& Face, float Length, float Wide)
	{
		const FMatrix Turn = FRotationMatrix::MakeFromZX(Way.GetSafeNormal(), -Face);
		const float Size = FMath::Max(Length / 10.0f, 0.001f);
		Petal->SetWorldTransform(FTransform(Turn.ToQuat(), Foot, FVector(Size, Size * Wide, Size)));
	}

	/** Stands a chalice with its stalk at Foot, opening along Way, Length long; Open 0 shut to 1 wide */
	void PlacePollenCup(UStaticMeshComponent* Cup, const FVector& Foot, const FVector& Way, float Length, float Open, float Spin)
	{
		FRotator Turn = FRotationMatrix::MakeFromZ(Way.GetSafeNormal()).Rotator();
		const FQuat Rotation = Turn.Quaternion() * FQuat(FVector::UpVector, Spin);
		const float Size = FMath::Max(Length / 10.0f, 0.001f);
		const float Wide = FMath::Lerp(0.62f, 1.12f, Open);
		Cup->SetWorldTransform(FTransform(Rotation, Foot, FVector(Wide, Wide, FMath::Lerp(1.08f, 0.95f, Open)) * Size));
	}
}

void AVaelPlantTower::BreathePollen(const FVector& Goal)
{
	AVaelCharacter* Gardener = GetGardener();
	if (Gardener == nullptr || HeadFrame == nullptr)
	{
		return;
	}
	const FTransform Head = HeadFrame->GetComponentTransform();
	const FVector Mouth = Head.TransformPosition(FVector(34.0f, 0.0f, -12.0f));
	FHitResult Hit;
	FVector Ground = Goal;
	if (VaelGround::TraceGround(GetWorld(), Goal + FVector(0.0f, 0.0f, 300.0f), Goal - FVector(0.0f, 0.0f, 800.0f), Hit, this))
	{
		Ground = Hit.ImpactPoint;
	}

	// A cloud already there grows denser; the third breath into it turns it to fever pollen
	int32 Cloud = INDEX_NONE;
	for (int32 Index = 0; Index < PollenCloudAt.Num(); ++Index)
	{
		if (FVector::Dist2D(PollenCloudAt[Index], Ground) < PollenCloudRadius[Index] * 0.9f)
		{
			Cloud = Index;
			break;
		}
	}
	if (Cloud == INDEX_NONE)
	{
		Cloud = PollenCloudAt.Add(Ground);
		PollenCloudAge.Add(0.0f);
		PollenCloudRadius.Add(230.0f);
		PollenCloudDensity.Add(1);
		PollenCloudPuff.Add(0.0f);
	}
	else
	{
		PollenCloudAt[Cloud] = FMath::Lerp(PollenCloudAt[Cloud], Ground, 0.3f);
		PollenCloudAge[Cloud] = 0.0f;
		PollenCloudRadius[Cloud] = FMath::Min(PollenCloudRadius[Cloud] + 30.0f, 320.0f);
		PollenCloudDensity[Cloud] += 1;
	}
	const bool bFever = PollenCloudDensity[Cloud] >= PollenFeverDensity;

	// The stream: puffs from the jaws to the cloud, swelling as they go
	for (int32 Puff = 1; Puff <= 5; ++Puff)
	{
		const float Share = Puff / 5.0f;
		const FVector At = FMath::Lerp(Mouth, Ground + FVector(0.0f, 0.0f, 80.0f), Share) + FVector(0.0f, 0.0f, 40.0f * FMath::Sin(Share * UE_PI));
		AVaelPollenBurst::Spawn(GetWorld(), At, FMath::Lerp(35.0f, 120.0f, Share), bFever && Puff == 5 ? FeverRed : PollenGold, bFever && Puff == 5 ? FeverRose : PollenPale, FMath::Lerp(0.9f, 1.8f, Share));
	}
	AVaelPollenBurst::Spawn(GetWorld(), Ground + FVector(0.0f, 0.0f, 90.0f), PollenCloudRadius[Cloud] * 0.75f, bFever ? FeverRed : PollenGold, bFever ? FeverRose : PollenPale, 2.2f);

	// It stings a little where it lands
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	FVaelSpellHit Sting;
	Sting.Element = EVaelElement::Air;
	Sting.Damage = Settings->DragonBlastDamage * 0.5f;
	Sting.Status = bFever ? EVaelStatus::Fevered : EVaelStatus::Confused;
	Sting.StatusDuration = bFever ? 3.0f : 2.0f;
	UVaelCombatStatics::ApplySpellHitInRadius(Gardener, Ground, PollenCloudRadius[Cloud], Sting);
	NeckHeadVelocity -= (Goal - GetActorLocation()).GetSafeNormal2D() * 60.0f;
	UE_LOG(LogVael, Log, TEXT("Pollen dragon %s breathes pollen at %s: density %d%s"), *GetName(), *Ground.ToCompactString(), PollenCloudDensity[Cloud], bFever ? TEXT(" (fever)") : TEXT(""));
}

void AVaelPlantTower::UpdatePollen(float DeltaSeconds, float Height)
{
	AVaelCharacter* Gardener = GetGardener();
	const float H = FMath::Max(Height, 1.0f);
	const float Grown = H / 200.0f;
	const float Appear = FMath::SmoothStep(0.45f, 1.0f, DragonGrow);
	const bool bShown = Appear > 0.02f && !bAbsorbed && HeadFrame != nullptr;
	const FVector Up = FVector::UpVector;
	const float Time = GetWorld()->GetTimeSeconds();

	// The chalices: along the neck on alternating sides, and a ring of them behind the head like a ruff
	if (PollenCups.IsEmpty())
	{
		FRandomStream Random(GetUniqueID());
		for (int32 Index = 0; Index < PollenNeckCups + PollenHeadCups; ++Index)
		{
			UStaticMeshComponent* Cup = MakePollenCup(this);
			if (Cup == nullptr)
			{
				break;
			}
			PollenCups.Add(Cup);
			PollenCupPuff.Add(Random.FRandRange(1.0f, 5.0f));
			PollenCupRegrow.Add(1.0f);
			PollenCupMouth.Add(FVector::ZeroVector);
		}
	}
	const FTransform Head = HeadFrame != nullptr ? HeadFrame->GetComponentTransform() : GetActorTransform();
	const float HeadSize = Head.GetScale3D().X;
	for (int32 Index = 0; Index < PollenCups.Num(); ++Index)
	{
		UStaticMeshComponent* Cup = PollenCups[Index];
		PollenCupRegrow[Index] = FMath::Min(PollenCupRegrow[Index] + DeltaSeconds / 7.0f, 1.0f);
		const float Swell = FMath::SmoothStep(0.0f, 1.0f, PollenCupRegrow[Index]);
		Cup->SetVisibility(bShown && Swell > 0.05f);
		if (!bShown)
		{
			continue;
		}
		// They breathe open and shut, each in its own time
		const float Open = 0.5f + 0.5f * FMath::Sin(Time * 1.3f + Index * 0.83f);
		FVector Foot;
		FVector Way;
		float Length;
		if (Index < PollenNeckCups)
		{
			const float Along = 1.0f + 1.8f * Index / float(PollenNeckCups - 1);
			const FVector Spot = GetHookCurve(Along);
			const FVector Ahead = (GetHookCurve(FMath::Min(Along + 0.05f, 3.0f)) - Spot).GetSafeNormal();
			const FVector Aside = FVector::CrossProduct(Up, Ahead).GetSafeNormal();
			const float Side = Index % 2 == 0 ? 1.0f : -1.0f;
			Foot = Spot + (Aside * Side * 0.8f + Up * 0.5f) * 8.0f * Grown;
			Way = (Aside * Side * 0.9f + Up * 0.8f - Ahead * 0.35f).GetSafeNormal();
			Length = 50.0f * Grown * (1.0f - 0.15f * Index / float(PollenNeckCups));
		}
		else
		{
			// Over the top and the flanks behind the skull, opening back and out
			const int32 Ring = Index - PollenNeckCups;
			const float Angle = FMath::Lerp(-0.25f, UE_PI + 0.25f, Ring / float(PollenHeadCups - 1));
			const FVector Out(0.0f, FMath::Cos(Angle), FMath::Sin(Angle));
			const float Sway = 0.08f * FMath::Sin(Time * 1.5f + Ring * 1.3f);
			Foot = Head.TransformPosition(FVector(-28.0f, 0.0f, 6.0f) + Out * 16.0f);
			Way = Head.TransformVectorNoScale((Out * 0.9f + FVector(-0.75f, Sway, 0.25f)).GetSafeNormal());
			Length = (Ring == PollenHeadCups / 2 ? 48.0f : 40.0f) * HeadSize;
		}
		Length *= Swell * Appear;
		PlacePollenCup(Cup, Foot, Way, Length, Open, Index * 1.7f);
		PollenCupMouth[Index] = Foot + Way * Length * 0.8f;
		// Each time one opens wide it dusts a little pollen
		PollenCupPuff[Index] -= DeltaSeconds;
		if (PollenCupPuff[Index] <= 0.0f && Swell > 0.9f && Appear > 0.99f)
		{
			PollenCupPuff[Index] = FMath::FRandRange(3.0f, 6.0f);
			AVaelPollenBurst::Spawn(GetWorld(), PollenCupMouth[Index] + Way * 8.0f * Grown, 40.0f * Grown, PollenGold, PollenPale, 1.4f);
		}
	}

	// The rose look: the collar, petals on the wings, the braids
	if (PollenCollar.IsEmpty())
	{
		for (int32 Index = 0; Index < PollenCollarInner + PollenCollarOuter; ++Index)
		{
			if (UStaticMeshComponent* Petal = MakePollenCup(this, PollenPetalPath))
			{
				PollenCollar.Add(Petal);
			}
		}
		for (int32 Index = 0; Index < WingBlades.Num() + WingCoverts.Num(); ++Index)
		{
			if (UStaticMeshComponent* Petal = MakePollenCup(this, PollenPetalPath))
			{
				PollenWingPetals.Add(Petal);
			}
		}
		for (int32 Index = 0; Index < PollenBraidCount * PollenBraidPetals; ++Index)
		{
			if (UStaticMeshComponent* Petal = MakePollenCup(this, PollenPetalPath))
			{
				PollenBraids.Add(Petal);
			}
		}
	}
	// The collar: two rings round the neck right behind the skull, opening out and back like a rose round the head
	for (int32 Index = 0; Index < PollenCollar.Num(); ++Index)
	{
		UStaticMeshComponent* Petal = PollenCollar[Index];
		Petal->SetVisibility(bShown);
		if (!bShown)
		{
			continue;
		}
		const bool bOuter = Index >= PollenCollarInner;
		const int32 Count = bOuter ? PollenCollarOuter : PollenCollarInner;
		const int32 Ring = bOuter ? Index - PollenCollarInner : Index;
		const float Angle = (Ring + (bOuter ? 0.5f : 0.0f)) / float(Count) * 2.0f * UE_PI;
		const FVector Out(0.0f, FMath::Cos(Angle), FMath::Sin(Angle));
		const float Breath = 0.06f * FMath::Sin(Time * 1.3f + Ring * 0.7f);
		const FVector LocalFoot = FVector(bOuter ? -40.0f : -30.0f, 0.0f, 2.0f) + Out * (bOuter ? 20.0f : 16.0f);
		const FVector LocalWay = (Out * (bOuter ? 1.0f : 0.85f) + FVector(bOuter ? -0.55f : -0.3f + Breath, 0.0f, 0.0f)).GetSafeNormal();
		// Longest over the top and the flanks, short under the throat
		const float Length = (bOuter ? 125.0f : 100.0f) * FMath::Lerp(0.7f, 1.0f, 0.5f + 0.5f * FMath::Sin(Angle)) * HeadSize * Appear;
		PlacePetal(Petal, Head.TransformPosition(LocalFoot), Head.TransformVectorNoScale(LocalWay), Head.TransformVectorNoScale(FVector(1.0f, 0.0f, 0.0f) - Out * 0.3f), Length, 1.3f);
	}
	// The wings: a petal over each blade and each covert, broad and overlapping like the petals of a rose; the blades are hidden
	{
		const FTransform& Frame = GetActorTransform();
		int32 Slot = 0;
		for (const TArray<TObjectPtr<USplineMeshComponent>>* Blades : { &WingBlades, &WingCoverts })
		{
			for (int32 Index = 0; Index < Blades->Num(); ++Index, ++Slot)
			{
				USplineMeshComponent* Blade = (*Blades)[Index];
				const bool bBladeShown = Blade != nullptr && Blade->IsVisible();
				if (Blade != nullptr)
				{
					Blade->SetVisibility(false);
				}
				if (!PollenWingPetals.IsValidIndex(Slot))
				{
					continue;
				}
				UStaticMeshComponent* Petal = PollenWingPetals[Slot];
				Petal->SetVisibility(bShown && bBladeShown);
				if (!bShown || !bBladeShown)
				{
					continue;
				}
				const FVector Start = Frame.TransformPosition(Blade->GetStartPosition());
				const FVector End = Frame.TransformPosition(Blade->GetEndPosition());
				const FVector Way = End - Start;
				const float Length = Way.Size();
				if (Length < 1.0f)
				{
					Petal->SetVisibility(false);
					continue;
				}
				const FVector Across = FVector::CrossProduct(Way, Up);
				const FVector Face = (Up + FVector::CrossProduct(Across, Way).GetSafeNormal() * 0.2f).GetSafeNormal();
				PlacePetal(Petal, Start - Way * 0.05f, Way, Face, Length * (Blades == &WingCoverts ? 1.3f : 1.1f), Blades == &WingCoverts ? 1.4f : 0.95f);
			}
		}
	}
	// The braids: long chains of petals hanging back and down from the skull, swaying
	for (int32 Tress = 0; Tress < PollenBraidCount; ++Tress)
	{
		const float Side = (Tress % 2 == 0 ? 1.0f : -1.0f) * (Tress < 2 ? 0.35f : 1.0f);
		const FVector Root = FVector(-16.0f, Side * 8.0f, 22.0f - (Tress < 2 ? 0.0f : 6.0f));
		const float Reach = (Tress < 2 ? 340.0f : 270.0f);
		auto Along = [&](float S)
		{
			const float Sway = FMath::Sin(Time * 1.1f + Tress * 1.7f - S * 3.0f) * 18.0f * S;
			return Root + FVector(-S * Reach, Side * (10.0f + 70.0f * S) + Sway, 150.0f * S - 260.0f * S * S);
		};
		for (int32 Link = 0; Link < PollenBraidPetals; ++Link)
		{
			const int32 Index = Tress * PollenBraidPetals + Link;
			if (!PollenBraids.IsValidIndex(Index))
			{
				continue;
			}
			UStaticMeshComponent* Petal = PollenBraids[Index];
			Petal->SetVisibility(bShown);
			if (!bShown)
			{
				continue;
			}
			const float S0 = Link / float(PollenBraidPetals);
			const float S1 = (Link + 1.4f) / float(PollenBraidPetals);
			const FVector A = Head.TransformPosition(Along(S0 * Appear));
			const FVector B = Head.TransformPosition(Along(S1 * Appear));
			const float Twist = Link * 1.1f + Tress;
			const FVector Face = Head.TransformVectorNoScale(FVector(0.0f, FMath::Cos(Twist), FMath::Sin(Twist)));
			PlacePetal(Petal, A, B - A, Face, FVector::Dist(A, B), FMath::Lerp(1.7f, 0.9f, S0));
		}
	}

	// The enemies about
	TArray<AVaelCharacterBase*, TInlineAllocator<16>> Enemies;
	if (Gardener != nullptr && !bWithering)
	{
		for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
		{
			if (UVaelCombatStatics::CanDamage(Gardener, *It) && !It->IsDefeated() && FVector::Dist2D(It->GetActorLocation(), GetActorLocation()) < 2200.0f)
			{
				Enemies.Add(*It);
			}
		}
	}
	PollenStatusTick -= DeltaSeconds;
	const bool bStatusBeat = PollenStatusTick <= 0.0f;
	if (bStatusBeat)
	{
		PollenStatusTick = 0.25f;
	}

	// The clouds hang where they were breathed, drifting a little, and fade unless they are fed
	for (int32 Index = PollenCloudAt.Num() - 1; Index >= 0; --Index)
	{
		PollenCloudAge[Index] += DeltaSeconds;
		if (PollenCloudAge[Index] > PollenCloudSeconds || bWithering)
		{
			PollenCloudAt.RemoveAt(Index);
			PollenCloudAge.RemoveAt(Index);
			PollenCloudRadius.RemoveAt(Index);
			PollenCloudDensity.RemoveAt(Index);
			PollenCloudPuff.RemoveAt(Index);
			continue;
		}
		const bool bFever = PollenCloudDensity[Index] >= PollenFeverDensity;
		const float Radius = PollenCloudRadius[Index];
		PollenCloudPuff[Index] -= DeltaSeconds;
		if (PollenCloudPuff[Index] <= 0.0f)
		{
			PollenCloudPuff[Index] = 0.6f;
			const float Angle = FMath::FRandRange(0.0f, 2.0f * UE_PI);
			const FVector At = PollenCloudAt[Index] + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Radius * 0.6f * FMath::Sqrt(FMath::FRand()) + Up * FMath::FRandRange(50.0f, 150.0f);
			AVaelPollenBurst::Spawn(GetWorld(), At, Radius * 0.4f, bFever ? FeverRed : PollenGold, bFever ? FeverRose : PollenPale, 1.6f);
		}
		if (bStatusBeat)
		{
			for (AVaelCharacterBase* Enemy : Enemies)
			{
				const FVector Offset = Enemy->GetActorLocation() - PollenCloudAt[Index];
				if (Offset.Size2D() < Radius && FMath::Abs(Offset.Z) < 300.0f)
				{
					UVaelCombatStatics::ApplyStatus(Gardener, Enemy, bFever ? EVaelStatus::Fevered : EVaelStatus::Confused, bFever ? 1.5f : 1.0f);
				}
			}
		}
	}

	// The field: now and then it shakes chalices off its neck among the enemies, where they root and dust pollen
	if (PollenFieldCups.IsEmpty())
	{
		for (int32 Index = 0; Index < PollenFieldMax; ++Index)
		{
			UStaticMeshComponent* Cup = MakePollenCup(this);
			if (Cup == nullptr)
			{
				break;
			}
			PollenFieldCups.Add(Cup);
			PollenFieldVelocity.Add(FVector::ZeroVector);
			PollenFieldAge.Add(-1.0f);
			PollenFieldLanded.Add(false);
			PollenFieldPuff.Add(0.0f);
		}
	}
	PollenFieldCooldown -= DeltaSeconds;
	if (bShown && Appear > 0.99f && PollenFieldCooldown <= 0.0f && !Enemies.IsEmpty() && Gardener != nullptr)
	{
		PollenFieldCooldown = 9.0f;
		const AVaelCharacterBase* Aim = Enemies[FMath::RandRange(0, Enemies.Num() - 1)];
		const FVector Middle = Aim->GetActorLocation() - Up * Aim->GetSimpleCollisionHalfHeight();
		int32 Thrown = 0;
		for (int32 Index = 0; Index < PollenNeckCups && Index < PollenCups.Num() && Thrown < 3; ++Index)
		{
			if (PollenCupRegrow[Index] < 1.0f)
			{
				continue;
			}
			const int32 Free = PollenFieldAge.IndexOfByPredicate([](float Age) { return Age < 0.0f; });
			if (Free == INDEX_NONE)
			{
				break;
			}
			PollenCupRegrow[Index] = 0.0f;
			const float Angle = (Thrown / 3.0f + FMath::FRandRange(-0.08f, 0.08f)) * 2.0f * UE_PI;
			const FVector Goal = Middle + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * FMath::FRandRange(110.0f, 220.0f);
			const FVector From = PollenCups[Index]->GetComponentLocation();
			const float Flight = 1.1f;
			PollenFieldVelocity[Free] = (Goal - From) / Flight + FVector(0.0f, 0.0f, 0.5f * 980.0f * Flight);
			PollenFieldAge[Free] = 0.0f;
			PollenFieldLanded[Free] = false;
			PollenFieldCups[Free]->SetWorldLocation(From);
			PollenFieldCups[Free]->SetWorldScale3D(FVector(3.0f * Grown));
			PollenFieldCups[Free]->SetVisibility(true);
			++Thrown;
		}
		if (Thrown > 0)
		{
			NeckHeadVelocity += Up * 250.0f * Grown;
		}
	}
	for (int32 Index = 0; Index < PollenFieldCups.Num(); ++Index)
	{
		if (PollenFieldAge[Index] < 0.0f)
		{
			continue;
		}
		UStaticMeshComponent* Cup = PollenFieldCups[Index];
		PollenFieldAge[Index] += DeltaSeconds;
		if (!PollenFieldLanded[Index])
		{
			// Tumbling through the air
			const FVector Before = Cup->GetComponentLocation();
			PollenFieldVelocity[Index].Z -= 980.0f * DeltaSeconds;
			const FVector After = Before + PollenFieldVelocity[Index] * DeltaSeconds;
			FHitResult Hit;
			if (PollenFieldVelocity[Index].Z < 0.0f && VaelGround::TraceGround(GetWorld(), Before, After, Hit, this))
			{
				PollenFieldLanded[Index] = true;
				PollenFieldAge[Index] = 0.0f;
				PollenFieldPuff[Index] = 0.2f;
				Cup->SetWorldLocation(Hit.ImpactPoint - Up * 4.0f);
				AVaelPollenBurst::Spawn(GetWorld(), Hit.ImpactPoint + Up * 40.0f, 110.0f, PollenGold, PollenPale, 1.2f);
			}
			else if (PollenFieldAge[Index] > 4.0f)
			{
				PollenFieldAge[Index] = -1.0f;
				Cup->SetVisibility(false);
			}
			else
			{
				const float Tumble = PollenFieldAge[Index] * 540.0f + Index * 60.0f;
				Cup->SetWorldLocationAndRotation(After, FRotator(Tumble, Index * 50.0f, Tumble * 0.4f));
			}
			continue;
		}
		// Rooted: it rises upright out of the ground, breathes and dusts pollen, then withers and sinks
		const float Age = PollenFieldAge[Index];
		if (Age > PollenFieldSeconds + 1.0f || bWithering)
		{
			PollenFieldAge[Index] = -1.0f;
			Cup->SetVisibility(false);
			continue;
		}
		const float Rise = FMath::SmoothStep(0.0f, 0.5f, Age);
		const float Wither = FMath::SmoothStep(PollenFieldSeconds, PollenFieldSeconds + 1.0f, Age);
		const FVector Foot = Cup->GetComponentLocation();
		const float Open = (0.6f + 0.4f * FMath::Sin(Time * 1.8f + Index)) * (1.0f - Wither);
		const FVector Way = (Up + FVector(FMath::Sin(Index * 2.3f) * 0.2f + Wither * 0.8f, FMath::Cos(Index * 2.3f) * 0.2f, 0.0f)).GetSafeNormal();
		const float Length = FMath::Max(55.0f * Grown * Rise * (1.0f - 0.6f * Wither), 0.1f);
		PlacePollenCup(Cup, Foot, Way, Length, Open, Index * 1.1f);
		PollenFieldPuff[Index] -= DeltaSeconds;
		if (PollenFieldPuff[Index] <= 0.0f && Wither < 0.1f)
		{
			PollenFieldPuff[Index] = 0.6f;
			AVaelPollenBurst::Spawn(GetWorld(), Foot + Way * Length + Up * 30.0f, 140.0f, PollenGold, PollenPale, 1.6f);
		}
		if (bStatusBeat && Wither < 0.1f && Gardener != nullptr)
		{
			for (AVaelCharacterBase* Enemy : Enemies)
			{
				const FVector Offset = Enemy->GetActorLocation() - Foot;
				if (Offset.Size2D() < 200.0f && FMath::Abs(Offset.Z) < 300.0f)
				{
					UVaelCombatStatics::ApplyStatus(Gardener, Enemy, EVaelStatus::Confused, 1.0f);
				}
			}
		}
	}
}
