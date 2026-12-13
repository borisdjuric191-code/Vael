// Copyright Epic Games, Inc. All Rights Reserved.

#include "Floromant/VaelPlantArmComponent.h"
#include "AbilitySystemComponent.h"
#include "Combat/VaelAttributeSet.h"
#include "Combat/VaelCombatStatics.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Floromant/VaelFloromantComponent.h"
#include "Floromant/VaelFloromantSettings.h"
#include "Floromant/VaelFireLimb.h"
#include "Floromant/VaelFairyEscort.h"
#include "Floromant/VaelPlantArmData.h"
#include "Floromant/VaelBindweedLasso.h"
#include "Floromant/VaelSapJet.h"
#include "Floromant/VaelSymbiosis.h"
#include "Floromant/VaelRoseHeart.h"
#include "Components/PointLightComponent.h"
#include "Magic/VaelMagicSettings.h"
#include "ProceduralMeshComponent.h"
#include "Magic/VaelElementSource.h"
#include "Magic/VaelFormulaAbility.h"
#include "Magic/VaelSpellEffects.h"
#include "Magic/VaelSpellProjectile.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Player/VaelCharacter.h"
#include "UI/VaelCombatTextSubsystem.h"
#include "World/VaelSafeZone.h"
#include "World/VaelGround.h"
#include "Magic/VaelDebrisBurst.h"
#include "VaelAssets.h"
#include "Floromant/VaelMoonVeil.h"
#include "Floromant/VaelEyeBerry.h"
#include "EngineUtils.h"
#include "Combat/VaelCharacterBase.h"

namespace
{
	/** Fingers from thumb to little finger, as the bones of the body are named */
	const TCHAR* const FingerNames[] = { TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") };
	constexpr int32 NumFingers = UE_ARRAY_COUNT(FingerNames);

	/** Pieces of spline per vine of a vine arm, and how often the vines wind round each other from shoulder to tip */
	constexpr int32 VineArmSegments = 4;
	constexpr float VineArmTwistTurns = 1.6f;

	/** Length of each finger stalk compared with the plant's finger length: the middle ones reach farthest */
	constexpr float FingerLengthShares[] = { 0.75f, 1.0f, 1.15f, 0.95f, 0.8f };

	/** Length of the stalk meshes along +Z, in cm (Tools/Pflanzenarm/halme_zerlegen.py) */
	constexpr float StalkMeshLength = 100.0f;

	/** Material parameters of M_Halm */
	const FName GrowParameter(TEXT("Wuchs"));
	const FName WindParameter(TEXT("Wind"));
	const FName SpinParameter(TEXT("Spin"));
	const FName ShadowParameter(TEXT("Schatten"));
	const FName TextureParameter(TEXT("Textur"));
	const FName GlutParameter(TEXT("Glut"));
	const FName TipFlashParameter(TEXT("Aufleuchten"));
	const FName PhaseParameter(TEXT("Zeitversatz"));
	const FName ArmPointParameter(TEXT("ArmPunkt"));
	const FName ArmAxisParameter(TEXT("ArmAchse"));

	/** Any direction across the given one */
	FVector Across(const FVector& Direction)
	{
		const FVector Side = FVector::CrossProduct(Direction, FVector::UpVector);
		return Side.IsNearlyZero() ? FVector::ForwardVector : Side.GetSafeNormal();
	}
}

UVaelPlantArmComponent::UVaelPlantArmComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

AVaelCharacter* UVaelPlantArmComponent::GetCharacter() const
{
	return Cast<AVaelCharacter>(GetOwner());
}

USkeletalMeshComponent* UVaelPlantArmComponent::GetBody() const
{
	const AVaelCharacter* Character = GetCharacter();
	return Character != nullptr ? Character->GetMesh() : nullptr;
}

FName UVaelPlantArmComponent::Bone(const TCHAR* Name) const
{
	return FName(FString::Printf(TEXT("%s_%s"), Name, bLeft ? TEXT("l") : TEXT("r")));
}

FVector UVaelPlantArmComponent::BoneLocation(const TCHAR* Name) const
{
	return GetBody()->GetSocketTransform(Bone(Name), RTS_Component).GetLocation();
}

// ---------------------------------------------------------------- Plant

void UVaelPlantArmComponent::SetPlant(UVaelPlantArmData* InPlant)
{
	if (InPlant == (bChanging ? NextPlant.Get() : Plant.Get()))
	{
		return;
	}

	// The stalks there are wither back into the hand first; the new plant grows once they are gone
	NextPlant = InPlant;
	bChanging = true;
	if (Plant == nullptr)
	{
		Grow = 0.0f;
	}
}

const UVaelPlantArmData* UVaelPlantArmComponent::Look() const
{
	return ShownLook != nullptr ? ShownLook.Get() : Plant.Get();
}

UVaelPlantArmData* UVaelPlantArmComponent::GetPlant() const
{
	return bChanging ? NextPlant.Get() : Plant.Get();
}

void UVaelPlantArmComponent::SetFiring(bool bInFiring)
{
	if (bInFiring && !bFiring)
	{
		FireTime = 0.0f;
	}
	bFiring = bInFiring;
}

bool UVaelPlantArmComponent::IsFiring() const
{
	return bFiring && !bCrossing && Plant != nullptr && !bChanging;
}

int32 UVaelPlantArmComponent::GetBarShots() const
{
	return FMath::FloorToInt32(BarShots);
}

float UVaelPlantArmComponent::GetBarFraction() const
{
	return Plant != nullptr ? FMath::Clamp(BarShots / FMath::Max(Plant->BarSize, 1), 0.0f, 1.0f) : 0.0f;
}

void UVaelPlantArmComponent::RefillBar(int32 Shots)
{
	if (Plant != nullptr)
	{
		BarShots = FMath::Min<float>(BarShots + Shots, Plant->BarSize);
	}
}

int32 UVaelPlantArmComponent::GetMissingShots() const
{
	return Plant != nullptr && !bChanging ? FMath::Max(0, Plant->BarSize - FMath::CeilToInt32(BarShots)) : 0;
}

void UVaelPlantArmComponent::StartReload(int32 Shots, float Duration)
{
	ReloadShots = Shots;
	ReloadDuration = FMath::Max(Duration, 0.05f);
	ReloadTimeLeft = ReloadDuration;
}

void UVaelPlantArmComponent::Clear()
{
	ReleaseLassos(false);
	bLassoHeld = false;
	bLassoThrown = false;
	WhipTime = -1.0f;

	for (USplineMeshComponent* Piece : WoodPieces)
	{
		if (Piece != nullptr)
		{
			Piece->DestroyComponent();
		}
	}
	WoodPieces.Reset();
	for (UStaticMeshComponent* Patch : PeltPatches)
	{
		if (Patch != nullptr)
		{
			Patch->DestroyComponent();
		}
	}
	PeltPatches.Reset();
	WoodMaterial = nullptr;
	bWoodArm = false;

	// The maw of the Schnappwurz goes (its teeth are children of its halves)
	for (USplineMeshComponent* Part : JawParts)
	{
		if (Part != nullptr)
		{
			Part->DestroyComponent();
		}
	}
	JawParts.Reset();
	for (USplineMeshComponent* Piece : JawVine)
	{
		if (Piece != nullptr)
		{
			Piece->DestroyComponent();
		}
	}
	JawVine.Reset();
	for (UStaticMeshComponent* Half : { JawUpper.Get(), JawLower.Get() })
	{
		if (Half != nullptr)
		{
			Half->DestroyComponent();
		}
	}
	JawUpper = nullptr;
	JawLower = nullptr;
	bJawHeld = false;
	bJawActed = false;
	BiteTime = -1.0f;
	BitesLeft = 0;
	JawOpen = 0.0f;
	JawOut = 0.0f;
	Dragged = nullptr;
	DragLeft = 0.0f;
	if (KeimpelzPad != nullptr)
	{
		KeimpelzPad->DestroyComponent();
		KeimpelzPad = nullptr;
	}
	ReloadShots = 0;
	ReloadTimeLeft = 0.0f;
	for (TArray<TObjectPtr<USplineMeshComponent>>* Stalks : { &FingerStalks, &WrapStalks, &WildStalks, &ForearmVines, &UpperArmVines, &OvergrowthWild, &Tendrils, &AmmoStalks })
	{
		for (USplineMeshComponent* Stalk : *Stalks)
		{
			if (Stalk != nullptr)
			{
				Stalk->DestroyComponent();
			}
		}
		Stalks->Reset();
	}
	StopJet();
	PumpStartTime = -100.0f;
	bPumpLoop = false;
	HoldTime = 0.0f;
	bPumpedThisPress = false;
	PendingShotTime = -1.0f;
	Barrel = 0.0f;
	LeafShapes.Reset();
	PetalShapes.Reset();
	for (TArray<TObjectPtr<UStaticMeshComponent>>* Parts : { &FringeThreads, &FringeDrops, &ChargeDrops })
	{
		for (UStaticMeshComponent* Part : *Parts)
		{
			if (Part != nullptr)
			{
				Part->DestroyComponent();
			}
		}
		Parts->Reset();
	}
	VeilDropLooks.Reset();
	FringeLengths.Reset();
	VeilFlare = 0.0f;

	// The vine arm: the vines and the rose go, the arm of the body comes back
	for (USplineMeshComponent* Vine : ArmVines)
	{
		if (Vine != nullptr)
		{
			Vine->DestroyComponent();
		}
	}
	ArmVines.Reset();
	ArmVineShapes.Reset();
	if (HeartLight != nullptr)
	{
		HeartLight->DestroyComponent();
		HeartLight = nullptr;
	}
	if (bArmHidden)
	{
		if (USkeletalMeshComponent* Body = GetBody())
		{
			Body->UnHideBoneByName(Bone(TEXT("upperarm")));
		}
		bArmHidden = false;
	}
	// The mortar: the hand comes out of the bud again
	if (bHandHidden)
	{
		if (USkeletalMeshComponent* Body = GetBody())
		{
			Body->UnHideBoneByName(Bone(TEXT("hand")));
		}
		bHandHidden = false;
	}
	if (BudCapsule != nullptr)
	{
		BudCapsule->DestroyComponent();
		BudCapsule = nullptr;
	}
	if (SapCore != nullptr)
	{
		SapCore->DestroyComponent();
		SapCore = nullptr;
	}
	CoreMaterial = nullptr;
	if (Escort != nullptr)
	{
		Escort->Destroy();
		Escort = nullptr;
	}
	FairyHoldTime = -1.0f;
	bFairiesLuring = false;
	BudCapsuleMaterial = nullptr;
	Charge = 0.0f;
	bCharging = false;
	bThrowQueued = false;
	ThrowCountdown = 0.0f;
	ThrowHold = 0.0f;
	BudOpen = 0.0f;
	MortarDraw = 0.0f;
	TetherTarget = nullptr;
	Tether = 0.0f;
	for (TArray<TObjectPtr<UStaticMeshComponent>>* Pieces : { &FingerTips, &OvergrowthPads, &Leaves, &Petals, &TetherPulses, &TargetDots, &ChargeOrbs, &TendrilTips, &TendrilTrumpets })
	{
		for (UStaticMeshComponent* Piece : *Pieces)
		{
			if (Piece != nullptr)
			{
				Piece->DestroyComponent();
			}
		}
		Pieces->Reset();
	}
	if (ShoulderRose != nullptr)
	{
		ShoulderRose->DestroyComponent();
		ShoulderRose = nullptr;
	}
	if (WhipTrail != nullptr)
	{
		WhipTrail->DestroyComponent();
		WhipTrail = nullptr;
	}
	WhipTrailPoints.Reset();
	OvergrowthMaterialA = nullptr;
	OvergrowthMaterialB = nullptr;
	Overgrowth = 0.0f;
	FingerMaterials.Reset();
	ArmMaterial = nullptr;
	ShoulderMaterial = nullptr;
	LightTexture = nullptr;
	ShadowFormTexture = nullptr;
	bFormLooked = false;
	ShownLook = nullptr;
	Plant = nullptr;
	NextPlant = nullptr;
	bChanging = false;
	Grow = 0.0f;
	Stance = 0.0f;
}

void UVaelPlantArmComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Clear();
	Super::EndPlay(EndPlayReason);
}

USplineMeshComponent* UVaelPlantArmComponent::MakeStalk(UStaticMesh* Mesh, UMaterialInstanceDynamic* Material)
{
	USplineMeshComponent* Stalk = NewObject<USplineMeshComponent>(GetOwner());
	Stalk->SetMobility(EComponentMobility::Movable);
	Stalk->SetForwardAxis(ESplineMeshAxis::Z, false);
	Stalk->SetStaticMesh(Mesh);
	Stalk->SetMaterial(0, Material);
	Stalk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Stalk->SetCanEverAffectNavigation(false);
	Stalk->SetupAttachment(GetBody());
	Stalk->RegisterComponent();
	return Stalk;
}

void UVaelPlantArmComponent::BuildStalks()
{
	UVaelPlantArmData* Data = Plant;
	Plant = nullptr;
	Clear();
	Plant = Data;
	ShownLook = Plant != nullptr ? Plant->GetLook(IsShadowForm()) : nullptr;
	if (Plant == nullptr || GetBody() == nullptr)
	{
		return;
	}

	// The Rußrose has no hand any more: the whole arm becomes vines with the rose on the shoulder
	if (Plant->bVineArm)
	{
		BuildVineArm();
		return;
	}

	UMaterialInterface* BaseMaterial = VaelAssets::LoadOptional(Look()->Material);
	TArray<UStaticMesh*> FingerMeshes;
	for (const TSoftObjectPtr<UStaticMesh>& Mesh : Look()->FingerMeshes)
	{
		if (UStaticMesh* Loaded = VaelAssets::LoadOptional(Mesh))
		{
			FingerMeshes.Add(Loaded);
		}
	}
	TArray<UStaticMesh*> ArmMeshes;
	for (const TSoftObjectPtr<UStaticMesh>& Mesh : Look()->ArmMeshes)
	{
		if (UStaticMesh* Loaded = VaelAssets::LoadOptional(Mesh))
		{
			ArmMeshes.Add(Loaded);
		}
	}
	if (ArmMeshes.IsEmpty())
	{
		ArmMeshes = FingerMeshes;
	}
	if (FingerMeshes.IsEmpty())
	{
		return;
	}

	// The left hand starts with another stalk, so the two hands don't look mirrored
	const int32 Offset = bLeft ? 1 : 0;
	for (int32 Finger = 0; Finger < (Plant->bVeil ? 0 : NumFingers); ++Finger)
	{
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		Material->SetScalarParameterValue(PhaseParameter, Finger * 1.3f + Offset * 0.7f);
		FingerMaterials.Add(Material);
		FingerStalks.Add(MakeStalk(FingerMeshes[(Finger + Offset) % FingerMeshes.Num()], Material));

		// A rose takes the place of the heads
		UStaticMesh* TipMesh = HasRose() ? nullptr : VaelAssets::LoadOptional(Look()->TipMesh);
		if (TipMesh != nullptr)
		{
			UStaticMeshComponent* Tip = NewObject<UStaticMeshComponent>(GetOwner());
			Tip->SetMobility(EComponentMobility::Movable);
			Tip->SetStaticMesh(TipMesh);
			Tip->SetMaterial(0, (Plant->bEyeBerry || Plant->Special != EVaelArmSpecial::None) && !Look()->PartMaterial.IsNull() ? VaelAssets::LoadOptional(Look()->PartMaterial) : static_cast<UMaterialInterface*>(Material));
			Tip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Tip->SetupAttachment(GetBody());
			Tip->RegisterComponent();
			FingerTips.Add(Tip);
		}
	}

	ArmMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	ArmMaterial->SetScalarParameterValue(PhaseParameter, Offset * 2.1f);

	// The wood arm: the root wood of the dragons carries the plant; its veins glow in the plant's colour
	{
		const UVaelFloromantSettings* WoodSettings = UVaelFloromantSettings::Get();
		FString WoodId = Plant->GetName();
		WoodId.RemoveFromStart(TEXT("DA_Pflanzenarm_"));
		UMaterialInterface* Wood = WoodSettings->WoodArmPlants.Contains(FName(*WoodId)) ? VaelAssets::LoadOptional(WoodSettings->DragonWoodMaterial) : nullptr;
		bWoodArm = Wood != nullptr && !WoodSettings->DragonStrandMeshes.IsEmpty();
		if (bWoodArm)
		{
			WoodMaterial = UMaterialInstanceDynamic::Create(Wood, this);
			WoodMaterial->SetVectorParameterValue(TEXT("Leuchtfarbe"), VaelSymbiosis::GetPlantColor(Plant, IsShadowForm()));
			WoodMaterial->SetScalarParameterValue(TEXT("Leuchten"), 0.6f);
			UStaticMesh* Thorn = VaelAssets::LoadOptional(WoodSettings->DragonFibreMesh);
			for (int32 Index = 0; Index < 21; ++Index)
			{
				// Trunk and branches braided, the finger twigs and the roots up the arm the thinnest strand, two thorns on each twig
				UStaticMesh* Strand = Index >= 11 && Thorn != nullptr ? Thorn
					: VaelAssets::LoadOptional(WoodSettings->DragonStrandMeshes[Index < 4 ? (Index % 2) : WoodSettings->DragonStrandMeshes.Num() - 1]);
				WoodPieces.Add(MakeStalk(Strand, WoodMaterial));
			}
		}
	}
	for (int32 Index = 0; Index < (bWoodArm ? 0 : Look()->WrapCount); ++Index)
	{
		WrapStalks.Add(MakeStalk(ArmMeshes[(Index + Offset) % ArmMeshes.Num()], ArmMaterial));
	}

	// Wild stalks: where on the upper arm, at which angle around it, how long, each a little different
	FRandomStream Random(GetOwner()->GetUniqueID() * 2 + Offset);
	WildShapes.Reset();
	for (int32 Index = 0; Index < (bWoodArm ? 0 : Look()->WildCount); ++Index)
	{
		WildShapes.Add(FVector(Random.FRandRange(0.2f, 1.0f), Random.FRandRange(0.0f, 2.0f * UE_PI), Random.FRandRange(0.6f, 1.2f)));
		WildStalks.Add(MakeStalk(ArmMeshes[(Index + 1 + Offset) % ArmMeshes.Num()], ArmMaterial));
	}

	// Ammunition stalks (Windhalm, Boris 2026-11-06): the arm overgrown with the plant itself, one stalk per share of the bar
	AmmoShapes.Reset();
	AmmoShown.Reset();
	{
		const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
		FString Id = Plant->GetName();
		Id.RemoveFromStart(TEXT("DA_Pflanzenarm_"));
		if (Settings->AmmoStalkPlants.Contains(FName(*Id)))
		{
			for (int32 Index = 0; Index < Settings->AmmoStalkCount; ++Index)
			{
				// Spread evenly along the arm with a little jitter, in order from the wrist up to the shoulder
				const float Along = FMath::Clamp((Index + Random.FRandRange(0.1f, 0.9f)) / Settings->AmmoStalkCount, 0.0f, 1.0f);
				AmmoShapes.Add(FVector4(Along, Random.FRandRange(0.0f, 2.0f * UE_PI), Random.FRandRange(0.65f, 1.25f), Random.FRandRange(-0.25f, 0.3f)));
				AmmoShown.Add(0.0f);
				AmmoStalks.Add(MakeStalk(ArmMeshes[(Index + Offset) % ArmMeshes.Num()], ArmMaterial));
			}
		}
	}

	// The Keimpelz pelt: patches over her shoulder and down her back on this arm's side
	if (UStaticMesh* PeltMesh = VaelAssets::LoadOptional(UVaelFloromantSettings::Get()->KeimpelzPadMesh))
	{
		PeltShapes.Reset();
		constexpr int32 PeltCount = 18;
		for (int32 Index = 0; Index < PeltCount; ++Index)
		{
			// Along the way from the shoulder (0) down the back (1), a little to either side, its own turn and size
			PeltShapes.Add(FVector4((Index + Random.FRandRange(0.1f, 0.9f)) / PeltCount, Random.FRandRange(-1.0f, 1.0f), Random.FRandRange(0.0f, 360.0f), Random.FRandRange(0.75f, 1.25f)));
			UStaticMeshComponent* Patch = NewObject<UStaticMeshComponent>(GetOwner());
			Patch->SetMobility(EComponentMobility::Movable);
			Patch->SetStaticMesh(PeltMesh);
			Patch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Patch->SetCanEverAffectNavigation(false);
			Patch->SetupAttachment(GetBody());
			Patch->RegisterComponent();
			Patch->SetVisibility(false);
			PeltPatches.Add(Patch);
		}
	}

	// The Keimpelz pad on the forearm
	if (UStaticMesh* PadMesh = VaelAssets::LoadOptional(UVaelFloromantSettings::Get()->KeimpelzPadMesh))
	{
		KeimpelzPad = NewObject<UStaticMeshComponent>(GetOwner());
		KeimpelzPad->SetMobility(EComponentMobility::Movable);
		KeimpelzPad->SetStaticMesh(PadMesh);
		KeimpelzPad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		KeimpelzPad->SetCanEverAffectNavigation(false);
		KeimpelzPad->SetupAttachment(GetBody());
		KeimpelzPad->RegisterComponent();
	}

	// Overgrowth while aiming: vines climbing the arm, more wild stalks and more Keimpelz, each with its own growing material
	TArray<UStaticMesh*> VineMeshes;
	for (const TSoftObjectPtr<UStaticMesh>& Mesh : Look()->VineMeshes)
	{
		if (UStaticMesh* Loaded = VaelAssets::LoadOptional(Mesh))
		{
			VineMeshes.Add(Loaded);
		}
	}
	OvergrowthMaterialA = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	OvergrowthMaterialB = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	OvergrowthMaterialA->SetScalarParameterValue(PhaseParameter, 0.4f + Offset);
	OvergrowthMaterialB->SetScalarParameterValue(PhaseParameter, 1.7f + Offset);
	// The wood arm is overgrown by its own wood only, not by vines and wild stalks of the plant
	for (int32 Index = 0; Index < (bWoodArm ? 0 : Look()->VineCount) && !VineMeshes.IsEmpty(); ++Index)
	{
		ForearmVines.Add(MakeStalk(VineMeshes[(Index + Offset) % VineMeshes.Num()], OvergrowthMaterialA));
		UpperArmVines.Add(MakeStalk(VineMeshes[(Index + 1 + Offset) % VineMeshes.Num()], OvergrowthMaterialB));
	}
	OvergrowthShapes.Reset();
	for (int32 Index = 0; Index < (bWoodArm ? 0 : Look()->OvergrowthWildCount); ++Index)
	{
		OvergrowthShapes.Add(FVector(Random.FRandRange(0.0f, 1.0f), Random.FRandRange(0.0f, 2.0f * UE_PI), Random.FRandRange(0.6f, 1.3f)));
		OvergrowthWild.Add(MakeStalk(ArmMeshes[(Index + Offset) % ArmMeshes.Num()], OvergrowthMaterialB));
	}
	if (UStaticMesh* PadMesh = VaelAssets::LoadOptional(UVaelFloromantSettings::Get()->KeimpelzPadMesh))
	{
		for (int32 Index = 0; Index < 3; ++Index)
		{
			UStaticMeshComponent* Pad = NewObject<UStaticMeshComponent>(GetOwner());
			Pad->SetMobility(EComponentMobility::Movable);
			Pad->SetStaticMesh(PadMesh);
			Pad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Pad->SetCanEverAffectNavigation(false);
			Pad->SetupAttachment(GetBody());
			Pad->RegisterComponent();
			Pad->SetVisibility(false);
			OvergrowthPads.Add(Pad);
		}
	}
	Overgrowth = 0.0f;

	// Funnel leaves along the arm, from the shoulder to the wrist, each turned its own way round the arm
	if (UStaticMesh* LeafMesh = VaelAssets::LoadOptional(Look()->LeafMesh))
	{
		for (int32 Index = 0; Index < Look()->LeafCount; ++Index)
		{
			const float Share = (Index + 0.5f) / Look()->LeafCount;
			LeafShapes.Add(FVector(FMath::Clamp(Share + Random.FRandRange(-0.04f, 0.04f), 0.08f, 0.92f), Index * 2.4f + Random.FRandRange(-0.4f, 0.4f) + Offset, Random.FRandRange(0.8f, 1.15f)));
			UStaticMeshComponent* Leaf = NewObject<UStaticMeshComponent>(GetOwner());
			Leaf->SetMobility(EComponentMobility::Movable);
			Leaf->SetStaticMesh(LeafMesh);
			UMaterialInterface* PartMaterial = VaelAssets::LoadOptional(Look()->PartMaterial);
			Leaf->SetMaterial(0, PartMaterial != nullptr ? PartMaterial : ArmMaterial.Get());
			Leaf->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Leaf->SetCanEverAffectNavigation(false);
			Leaf->SetupAttachment(GetBody());
			Leaf->RegisterComponent();
			Leaves.Add(Leaf);
		}
	}

	// The rose at the hand: an inner ring of smaller petals and an outer ring of large ones, set off against each other
	if (UStaticMesh* PetalMesh = HasRose() ? VaelAssets::LoadOptional(Look()->PetalMesh) : nullptr)
	{
		for (int32 Ring = 0; Ring < 2; ++Ring)
		{
			const int32 Count = Ring == 0 ? Look()->InnerPetals : Look()->OuterPetals;
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const float Angle = 2.0f * UE_PI * (Index + 0.5f * Ring) / FMath::Max(Count, 1) + Random.FRandRange(-0.12f, 0.12f) + Offset * 0.4f;
				PetalShapes.Add(FVector(Ring, Angle, Random.FRandRange(0.88f, 1.1f)));
				UStaticMeshComponent* Petal = NewObject<UStaticMeshComponent>(GetOwner());
				Petal->SetMobility(EComponentMobility::Movable);
				Petal->SetStaticMesh(PetalMesh);
				UMaterialInterface* PartMaterial = VaelAssets::LoadOptional(Look()->PartMaterial);
				Petal->SetMaterial(0, PartMaterial != nullptr ? PartMaterial : ArmMaterial.Get());
				Petal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Petal->SetCanEverAffectNavigation(false);
				Petal->SetupAttachment(GetBody());
				Petal->RegisterComponent();
				Petals.Add(Petal);
			}
		}
	}

	if (Plant->bVeil)
	{
		BuildVeilParts(Random);
	}

	// Real fairies follow the scent of this blossom
	if (Plant->bFairies)
	{
		Escort = GetWorld()->SpawnActor<AVaelFairyEscort>();
		if (Escort != nullptr)
		{
			Escort->Setup(Cast<APawn>(GetOwner()), Plant, bLeft ? 0.17f : 0.0f);
		}
	}

	// The core in the rose: the sap is pumped out of it
	if (UStaticMesh* CoreMesh = HasRose() ? VaelAssets::LoadOptional(Look()->CoreMesh) : nullptr)
	{
		SapCore = NewObject<UStaticMeshComponent>(GetOwner());
		SapCore->SetMobility(EComponentMobility::Movable);
		SapCore->SetStaticMesh(CoreMesh);
		SapCore->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SapCore->SetCanEverAffectNavigation(false);
		SapCore->SetupAttachment(GetBody());
		SapCore->RegisterComponent();
		UMaterialInterface* PartMaterial = VaelAssets::LoadOptional(Look()->PartMaterial);
		CoreMaterial = UMaterialInstanceDynamic::Create(PartMaterial != nullptr ? PartMaterial : BaseMaterial, this);
		SapCore->SetMaterial(0, CoreMaterial);
	}

	// The maw (Schnappwurz): the hand vanishes, the two halves of the bud sit in its place hinged at the wrist, thorn teeth along
	// their rims; the pieces of the vine it shoots out on wait hidden
	if (Plant->bJaw)
	{
		GetBody()->HideBoneByName(Bone(TEXT("hand")), EPhysBodyOp::PBO_None);
		bHandHidden = true;
		// An own instance of the stalk material: no wind or twirl (the whole bud counts as tip), and a red glow from inside that
		// flares when it opens
		JawMaterialInstance = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		JawMaterialInstance->SetScalarParameterValue(GrowParameter, 1.0f);
		JawMaterialInstance->SetScalarParameterValue(WindParameter, 0.0f);
		JawMaterialInstance->SetScalarParameterValue(SpinParameter, 0.0f);
		JawMaterialInstance->SetVectorParameterValue(TEXT("Leuchtfarbe"), FLinearColor(0.95f, 0.2f, 0.12f));
		UMaterialInterface* JawMaterial = JawMaterialInstance;
		auto MakeHalf = [this, JawMaterial](UStaticMesh* Mesh)
		{
			UStaticMeshComponent* Half = NewObject<UStaticMeshComponent>(GetOwner());
			Half->SetMobility(EComponentMobility::Movable);
			Half->SetStaticMesh(Mesh);
			if (JawMaterial != nullptr)
			{
				Half->SetMaterial(0, JawMaterial);
			}
			Half->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Half->SetCanEverAffectNavigation(false);
			Half->SetUsingAbsoluteLocation(true);
			Half->SetUsingAbsoluteRotation(true);
			Half->SetUsingAbsoluteScale(true);
			Half->SetupAttachment(GetBody());
			Half->RegisterComponent();
			return Half;
		};
		// Both halves are the flytrap lobe of Tools/Pflanzenarm/schnappwurz_maul.py (its thorny lashes are part of it); the lower one
		// is turned over in UpdateJawLook
		JawUpper = MakeHalf(VaelAssets::LoadOptional(Look()->JawUpperMesh));
		JawLower = MakeHalf(VaelAssets::LoadOptional(Look()->JawLowerMesh));
		UStaticMesh* ToothMesh = Look()->FingerMeshes.IsEmpty() ? nullptr : VaelAssets::LoadOptional(Look()->FingerMeshes[0]);

		// The vine the maw shoots out on, in world space
		UStaticMesh* VineMesh = Look()->VineMeshes.IsEmpty() ? nullptr : VaelAssets::LoadOptional(Look()->VineMeshes[0]);
		for (int32 Index = 0; Index < 5; ++Index)
		{
			USplineMeshComponent* Piece = MakeStalk(VineMesh != nullptr ? VineMesh : ToothMesh, FingerMaterials.IsEmpty() ? nullptr : FingerMaterials[0].Get());
			Piece->SetUsingAbsoluteLocation(true);
			Piece->SetUsingAbsoluteRotation(true);
			Piece->SetUsingAbsoluteScale(true);
			Piece->SetWorldTransform(FTransform::Identity);
			Piece->SetVisibility(false);
			JawVine.Add(Piece);
		}
	}

	// The mortar (Funkenmohn): the hand vanishes into the shut bud, a capsule glows inside it, a ring on the ground shows the aim
	if (Plant->bMortar)
	{
		GetBody()->HideBoneByName(Bone(TEXT("hand")), EPhysBodyOp::PBO_None);
		bHandHidden = true;

		BudCapsule = NewObject<UStaticMeshComponent>(GetOwner());
		BudCapsule->SetMobility(EComponentMobility::Movable);
		BudCapsule->SetStaticMesh(VaelAssets::LoadOptional(Look()->CapsuleMesh));
		BudCapsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BudCapsule->SetCanEverAffectNavigation(false);
		BudCapsule->SetupAttachment(GetBody());
		BudCapsule->RegisterComponent();
		BudCapsuleMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		BudCapsule->SetMaterial(0, BudCapsuleMaterial);

		HeartLight = NewObject<UPointLightComponent>(GetOwner());
		HeartLight->SetupAttachment(GetBody());
		HeartLight->SetMobility(EComponentMobility::Movable);
		HeartLight->SetIntensityUnits(ELightUnits::Candelas);
		HeartLight->SetIntensity(0.0f);
		HeartLight->SetLightColor(Plant->EmberColor);
		HeartLight->SetAttenuationRadius(220.0f);
		HeartLight->SetCastShadows(false);
		HeartLight->RegisterComponent();

		UMaterialInterface* Core = nullptr;
		UMaterialInterface* Glow = nullptr;
		VaelEffects::LoadLookMaterials(Core, Glow);
		for (int32 Index = 0; Index < UVaelFloromantSettings::Get()->MortarRingDots; ++Index)
		{
			UStaticMeshComponent* Dot = VaelEffects::AddLookShape(GetOwner(), Glow, Plant->EmberColor, 4.0f);
			Dot->SetUsingAbsoluteLocation(true);
			Dot->SetUsingAbsoluteRotation(true);
			Dot->SetUsingAbsoluteScale(true);
			Dot->SetVisibility(false);
			TargetDots.Add(Dot);
		}
	}

	Muzzles.Init(FVector::ZeroVector, NumFingers);
	MuzzleDirections.Init(FVector::ForwardVector, NumFingers);
	Flashes.Init(0.0f, NumFingers);
	TipCharges.Init(0.0f, NumFingers);
	TipRegrow.Init(1.0f, NumFingers);
	TipKicks.Init(0.0f, NumFingers);

	// The glow ball each fingertip charges in before it fires
	if (ShootsFromFingers())
	{
		UMaterialInterface* Core = nullptr;
		UMaterialInterface* Glow = nullptr;
		VaelEffects::LoadLookMaterials(Core, Glow);
		for (int32 Finger = 0; Finger < NumFingers; ++Finger)
		{
			UStaticMeshComponent* Orb = VaelEffects::AddLookShape(GetOwner(), Glow, VaelSymbiosis::GetPlantColor(Plant, false), 0.0f);
			Orb->SetUsingAbsoluteLocation(true);
			Orb->SetUsingAbsoluteRotation(true);
			Orb->SetUsingAbsoluteScale(true);
			Orb->SetVisibility(false);
			ChargeOrbs.Add(Orb);
		}
	}
	// A lasso hand: the long tendrils hanging from the fingers (world space, they reach far out of the hand), a heart leaf at each end
	else if (Plant->bLasso)
	{
		UStaticMesh* TendrilMesh = nullptr;
		for (const TSoftObjectPtr<UStaticMesh>& Mesh : Look()->FingerMeshes)
		{
			TendrilMesh = VaelAssets::LoadOptional(Mesh) != nullptr ? VaelAssets::LoadOptional(Mesh) : TendrilMesh;
		}
		UStaticMesh* LeafMesh = VaelAssets::LoadOptional(Look()->TipMesh);
		UMaterialInstanceDynamic* TendrilMaterial = FingerMaterials.IsEmpty() ? nullptr : FingerMaterials[0].Get();
		for (int32 Tendril = 0; Tendril < Plant->TendrilCount; ++Tendril)
		{
			for (int32 Piece = 0; Piece < 8; ++Piece)
			{
				USplineMeshComponent* Stalk = MakeStalk(TendrilMesh, TendrilMaterial);
				Stalk->SetUsingAbsoluteLocation(true);
				Stalk->SetUsingAbsoluteRotation(true);
				Stalk->SetUsingAbsoluteScale(true);
				Stalk->SetWorldTransform(FTransform::Identity);
				Tendrils.Add(Stalk);
			}
			if (LeafMesh != nullptr)
			{
				UStaticMeshComponent* Tip = NewObject<UStaticMeshComponent>(GetOwner());
				Tip->SetMobility(EComponentMobility::Movable);
				Tip->SetStaticMesh(LeafMesh);
				Tip->SetMaterial(0, TendrilMaterial);
				Tip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Tip->SetUsingAbsoluteLocation(true);
				Tip->SetUsingAbsoluteRotation(true);
				Tip->SetUsingAbsoluteScale(true);
				Tip->SetupAttachment(GetBody());
				Tip->RegisterComponent();
				TendrilTips.Add(Tip);
			}
			// Golden bindweed trumpets along each tendril (Boris 2026-11-06: thick vines with the Schlotwinde round them)
			if (UStaticMesh* TrumpetMesh = VaelAssets::LoadOptional(Look()->LeafMesh))
			{
				for (int32 Index = 0; Index < Plant->TrumpetsPerTendril; ++Index)
				{
					UStaticMeshComponent* Trumpet = NewObject<UStaticMeshComponent>(GetOwner());
					Trumpet->SetMobility(EComponentMobility::Movable);
					Trumpet->SetStaticMesh(TrumpetMesh);
					Trumpet->SetMaterial(0, TendrilMaterial);
					Trumpet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					Trumpet->SetUsingAbsoluteLocation(true);
					Trumpet->SetUsingAbsoluteRotation(true);
					Trumpet->SetUsingAbsoluteScale(true);
					Trumpet->SetupAttachment(GetBody());
					Trumpet->RegisterComponent();
					TendrilTrumpets.Add(Trumpet);
				}
			}
		}
	}
	// A water hand: the drop that swells in the hole of the rose while the pump wave runs down the arm
	else if (!Plant->WaterSource.IsNull())
	{
		UMaterialInterface* Core = nullptr;
		UMaterialInterface* Glow = nullptr;
		VaelEffects::LoadLookMaterials(Core, Glow);
		UStaticMeshComponent* Drop = VaelEffects::AddLookShape(GetOwner(), Core, VaelSymbiosis::GetPlantColor(Plant, false), 1.5f, 2.0f);
		Drop->SetUsingAbsoluteLocation(true);
		Drop->SetUsingAbsoluteRotation(true);
		Drop->SetUsingAbsoluteScale(true);
		Drop->SetVisibility(false);
		ChargeOrbs.Add(Drop);
	}
	BarShots = Plant->BarSize;
	FireCountdown = 0.0f;
	NextFinger = 0;
	SpinTurns = 0.0f;
	SpinRate = 0.0f;
	Fan = 0.0f;

	// A short burst while the hand turns
	const FVector Hand = GetBody()->GetSocketLocation(Bone(TEXT("hand")));
	const bool bShadow = IsShadowForm();
	UNiagaraSystem* Burst = VaelAssets::LoadOptional(Plant->GrowEffect);
	if (Burst == nullptr)
	{
		Burst = VaelEffects::Load(Plant->ShotElement).Cast;
	}
	VaelEffects::SpawnAt(this, Burst, Hand, FRotator::ZeroRotator, Plant->GetColor(bShadow), 40.0f);
}

// ---------------------------------------------------------------- Update

void UVaelPlantArmComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (GetBody() == nullptr)
	{
		return;
	}

	// After a tower the plant grows back into the hand
	if (RegrowTimeLeft > 0.0f)
	{
		RegrowTimeLeft -= DeltaTime;
		if (RegrowTimeLeft <= 0.0f)
		{
			RegrowTimeLeft = 0.0f;
			SetPlant(RegrowPlant);
			RegrowPlant = nullptr;
		}
	}

	// The form turned and the shadow has its own model: the plant withers and grows back as the other one
	if (!bChanging && Plant != nullptr && Look() != Plant->GetLook(IsShadowForm()))
	{
		NextPlant = Plant;
		bChanging = true;
	}

	// Wither and grow: the old plant goes back into the hand, then the new one comes out
	const float GrowSpeed = 1.0f / FMath::Max(Plant != nullptr ? Plant->GrowTime : 0.4f, 0.01f);
	if (bChanging)
	{
		Grow = FMath::Max(0.0f, Grow - GrowSpeed * DeltaTime);
		if (Grow <= 0.0f)
		{
			bChanging = false;
			// The same plant turning its form keeps the shots of its bar
			const float KeptShots = NextPlant == Plant ? BarShots : -1.0f;
			Plant = NextPlant;
			NextPlant = nullptr;
			BuildStalks();
			BarShots = KeptShots >= 0.0f ? KeptShots : BarShots;
		}
	}
	else if (Plant != nullptr)
	{
		Grow = FMath::Min(1.0f, Grow + GrowSpeed * DeltaTime);
	}

	if (Plant != nullptr && Plant->bVineArm && !ArmVines.IsEmpty())
	{
		Stance = 0.0f;
		UpdateVineArm(DeltaTime);
		return;
	}

	if (Plant == nullptr || (FingerStalks.IsEmpty() && !Plant->bVeil))
	{
		Stance = FMath::FInterpTo(Stance, 0.0f, DeltaTime, 8.0f);
		return;
	}

	// A reload ends: the stalks have drawn the moss in, the bar is full again and every tip flares up
	if (ReloadTimeLeft > 0.0f)
	{
		ReloadTimeLeft -= DeltaTime;
		if (ReloadTimeLeft <= 0.0f)
		{
			ReloadTimeLeft = 0.0f;
			RefillBar(ReloadShots);
			ReloadShots = 0;
			for (float& Flash : Flashes)
			{
				Flash = 1.0f;
			}
		}
	}

	// A water hand keeps aiming until its pumped shot is out and its jet has torn off
	const bool bWaterHand = !Plant->WaterSource.IsNull();
	const bool bShieldHand = Plant->bShield;
	const bool bShieldUp = bShieldHand && IsFiring() && Grow >= 1.0f;
	// A mortar hand keeps the arm up until its throw is out
	const bool bMortarHand = Plant->bMortar;
	const bool bLassoHand = Plant->bLasso;
	const bool bFairyHand = Plant->bFairies;
	const bool bFiringNow = !bShieldHand && (IsFiring() || (bWaterHand && (PendingShotTime >= 0.0f || Jet != nullptr)) || (bMortarHand && (bThrowQueued || ThrowHold > 0.0f))
		|| (bLassoHand && (!Lassos.IsEmpty() || WhipTime >= 0.0f)) || (Plant->bJaw && (BiteTime >= 0.0f || bJawHeld)) || bCrossing) && !bFairyHand && Grow >= 1.0f;
	Stance = FMath::FInterpTo(Stance, bFiringNow ? 1.0f : 0.0f, DeltaTime, bFiringNow ? 12.0f : 5.0f);

	// A shield hand doesn't aim: the forearm comes up before the face, and the clover overgrows the arm as if it fired
	ShieldStance = FMath::FInterpTo(ShieldStance, bShieldUp ? 1.0f : 0.0f, DeltaTime, bShieldUp ? 10.0f : 6.0f);
	Fan = FMath::FInterpTo(Fan, bFiringNow ? 1.0f : 0.0f, DeltaTime, 10.0f);
	Barrel = (Plant->bFingersFormBarrel || HasRose()) && !Plant->bVeil ? FMath::FInterpTo(Barrel, bFiringNow ? 1.0f : 0.0f, DeltaTime, bFiringNow ? 14.0f : 6.0f) : 0.0f;
	// The bud stays shut; it only bursts open for a moment when it throws
	if (bMortarHand)
	{
		BudOpen = FMath::FInterpTo(BudOpen, 0.0f, DeltaTime, 5.0f);
		Barrel = 1.0f - BudOpen;
	}

	// While the hand aims the plant overruns the whole arm; it falls back more slowly when the hand rests
	Overgrowth = bFiringNow || bShieldUp
		? FMath::Min(1.0f, Overgrowth + DeltaTime / Plant->OvergrowthTime)
		: FMath::Max(0.0f, Overgrowth - DeltaTime / Plant->OvergrowthFadeTime);

	// The stalks first, so the barrel is where the water leaves
	StalkDelta = DeltaTime;
	UpdateStalks();
	if (bShieldHand)
	{
		// The dome is raised by the Floromant, who knows what the other hand does
	}
	else if (bWaterHand)
	{
		UpdateWaterFiring(DeltaTime);

		// The Tauperle swells in the hole of the rose as the pump wave comes down, and is gone when it leaves
		if (UStaticMeshComponent* Drop = ChargeOrbs.IsEmpty() ? nullptr : ChargeOrbs[0].Get())
		{
			const float Swell = PendingShotTime >= 0.0f ? FMath::Clamp(1.0f - (PendingShotTime - GetWorld()->GetTimeSeconds()) / FMath::Max(Plant->PumpWaveTime, 0.05f), 0.1f, 1.0f) : 0.0f;
			Drop->SetVisibility(Swell > 0.0f && Jet == nullptr);
			if (Swell > 0.0f)
			{
				Drop->SetWorldLocation(BarrelMuzzle - BarrelDirection * 3.0f);
				Drop->SetWorldScale3D(FVector(FMath::Lerp(2.0f, 9.0f, Swell) / 100.0f));
			}
		}
	}
	else if (bMortarHand)
	{
		UpdateMortarFiring(DeltaTime);
	}
	else if (Plant->bJaw)
	{
		UpdateJawFiring(DeltaTime);
		UpdateJawLook(DeltaTime);
	}
	else if (bLassoHand)
	{
		UpdateLassoFiring(DeltaTime);
		UpdateTendrils(DeltaTime);
	}
	else if (bFairyHand)
	{
		UpdateFairyCalling(DeltaTime);
	}
	else
	{
		UpdateFiring(DeltaTime);
		UpdateCharge(DeltaTime);
	}
	UpdateMaterials(DeltaTime);
}

void UVaelPlantArmComponent::UpdateStalks()
{
	const USkeletalMeshComponent* Body = GetBody();
	const FTransform BodyTransform = Body->GetComponentTransform();

	const FVector Shoulder = BoneLocation(TEXT("upperarm"));
	const FVector Elbow = BoneLocation(TEXT("lowerarm"));
	const FVector Wrist = BoneLocation(TEXT("hand"));
	const FVector Axis = (Wrist - Elbow).GetSafeNormal();
	const FVector U = Across(Axis);
	const FVector V = FVector::CrossProduct(Axis, U);
	const float Radius = Plant->WrapRadius;

	// The middle line of the hand, from the wrist through the middle finger
	const FVector HandAxis = (BoneLocation(TEXT("middle_03")) - Wrist).GetSafeNormal();
	const float FanRadians = FMath::DegreesToRadians(Look()->FanAngle) * Fan;

	// The barrel: the finger heads nest into each other in a line in front of the hand, towards where the player aims, each
	// funnel's foot inside the cup of the one before; the stems behind them bend in from the forearm
	FVector AimLocal = HandAxis;
	if (Barrel > 0.0f || Plant->bMortar)
	{
		FVector Aim = RootedAim(UVaelFormulaAbility::GetAimDirection(GetCharacter()));
		Aim.Z = 0.0f;
		Aim = Aim.IsNearlyZero() ? GetCharacter()->GetActorForwardVector() : Aim.GetSafeNormal();
		// The mortar aims up into the sky, so the capsule leaves in its arc
		if (Plant->bMortar)
		{
			const float Pitch = FMath::DegreesToRadians(UVaelFloromantSettings::Get()->MortarArmPitch);
			Aim = Aim * FMath::Cos(Pitch) + FVector::UpVector * FMath::Sin(Pitch);
		}
		AimLocal = BodyTransform.InverseTransformVectorNoScale(Aim).GetSafeNormal();
	}
	const FVector BarrelBase = BoneLocation(TEXT("middle_01")) + AimLocal * 4.0f;
	// From the hand outwards: index, middle, ring, little finger, thumb in front
	const int32 BarrelRank[] = { 4, 0, 1, 2, 3 };

	// A rose sits on the hand along the middle line of the hand; folding shut it turns towards the aim. The finger stalks are
	// short and end in its foot, like the green under a blossom. The bud of the mortar takes the whole hand in, from the wrist,
	// and turns to the sky as the arm comes up
	const bool bRose = !Petals.IsEmpty();
	const FVector RoseAxis = FMath::Lerp(HandAxis, AimLocal, Plant->bMortar ? Stance : Barrel).GetSafeNormal();
	const FVector RoseBase = Plant->bMortar || Plant->bVeil ? Wrist - RoseAxis * 1.0f : BoneLocation(TEXT("middle_01")) + RoseAxis * 2.0f;
	if (BudCapsule != nullptr)
	{
		const float Size = FMath::Lerp(Plant->CapsuleSize, Plant->MaxCapsuleSize, Charge) * 0.42f;
		BudCapsule->SetRelativeLocationAndRotation(RoseBase + RoseAxis * Look()->PetalSize * 0.2f, FRotationMatrix::MakeFromZ(RoseAxis).Rotator());
		BudCapsule->SetRelativeScale3D(FVector(Size / 10.0f * Grow * (ThrowCountdown > 0.0f ? 1.0f - ThrowCountdown / FMath::Max(Plant->ThrowInterval, 0.01f) : 1.0f)));
		if (HeartLight != nullptr)
		{
			HeartLight->SetRelativeLocation(RoseBase + RoseAxis * Look()->PetalSize * 0.5f);
		}
	}

	if (SapCore != nullptr)
	{
		// It swells across when the pump wave arrives, and its resin dims as the bar runs dry
		const float Pump = 1.0f + GetPumpSwell(1.0f) * Barrel;
		const float Scale = Look()->CoreLength / 10.0f * Grow;
		SapCore->SetRelativeLocationAndRotation(RoseBase - RoseAxis * 2.0f, FRotationMatrix::MakeFromZ(RoseAxis).Rotator());
		SapCore->SetRelativeScale3D(FVector(Scale * Pump, Scale * Pump, Scale));
		CoreMaterial->SetScalarParameterValue(TEXT("Glut"), 4.0f * Pump * FMath::Clamp(BarShots / FMath::Max(Plant->BarSize, 1), 0.0f, 1.0f));
	}

	// The wood arm gives each finger stalk the twig it grows out of
	FVector WoodStarts[5];
	if (bWoodArm)
	{
		UpdateWoodArm(Shoulder, Elbow, Wrist, Axis, U, V, WoodStarts);
	}

	// Fingers: from the forearm past the fingertip into a long stalk
	for (int32 Finger = 0; Finger < FingerStalks.Num(); ++Finger)
	{
		const FString Name = FingerNames[Finger];
		const FVector Root = BoneLocation(*(Name + TEXT("_01")));
		const FVector Middle = BoneLocation(*(Name + TEXT("_02")));
		const FVector Last = BoneLocation(*(Name + TEXT("_03")));
		const FVector Tip = Last + (Last - Middle).GetSafeNormal() * 2.0f;

		// The finger points along itself at rest; while firing the stalks turn along the stretched arm and fan away from the
		// middle of the hand, each bent its own way and of its own length, so they don't stand stiffly ahead
		const FVector Along = (Axis + HandAxis).GetSafeNormal();
		FVector Direction = FMath::Lerp((Tip - Root).GetSafeNormal(), Along, Stance * 0.65f).GetSafeNormal();
		const float CurlAngle = Finger * 1.257f + (bLeft ? 0.9f : 0.0f);
		const FVector Curl = (U * FMath::Cos(CurlAngle) + V * FMath::Sin(CurlAngle)) * (0.25f + 0.2f * Stance);
		const float LengthShare = FingerLengthShares[Finger];
		const FVector Outward = (Direction - HandAxis * FVector::DotProduct(Direction, HandAxis)).GetSafeNormal();
		// The wood fingers spread wide like a clawing hand (Boris 2026-11-19)
		const float Spread = FanRadians + (bWoodArm ? 0.45f : 0.0f);
		if (!Outward.IsNearlyZero() && Spread > 0.0f)
		{
			Direction = (Direction * FMath::Cos(Spread) + Outward * FMath::Sin(Spread)).GetSafeNormal();
		}

		// It comes out of the forearm on the side of its finger
		const FVector OnArm = FMath::Lerp(Wrist, Elbow, Plant->FingerRootReach);
		const FVector Side = Root - (Elbow + Axis * FVector::DotProduct(Root - Elbow, Axis));
		const FVector Start = bWoodArm && Finger < 5 ? WoodStarts[Finger] : OnArm + Side.GetSafeNormal() * Radius * 0.8f;
		FVector End = Tip + (Direction + Curl * 0.5f).GetSafeNormal() * Look()->FingerLength * LengthShare;
		if (bRose)
		{
			FVector Out = Root - RoseBase;
			Out = (Out - RoseAxis * FVector::DotProduct(Out, RoseAxis)).GetSafeNormal();
			End = RoseBase + Out * Look()->RoseHoleRadius * 1.6f - RoseAxis * 1.5f;
			Direction = RoseAxis;
		}
		else if (Barrel > 0.0f)
		{
			const FVector InBarrel = BarrelBase + AimLocal * Look()->BarrelSpacing * BarrelRank[Finger];
			End = FMath::Lerp(End, InBarrel, Barrel);
			Direction = FMath::Lerp(Direction, AimLocal, Barrel).GetSafeNormal();
		}
		// The finger whose turn it is draws back like a bowstring, and snaps forward with its shot
		if (TipCharges.IsValidIndex(Finger))
		{
			End += Direction * (TipKicks[Finger] * 5.0f - TipCharges[Finger] * 3.0f);
		}
		// The wood arm: a thick knotty twig reaches from its fork most of the way, with two thorns standing off it, and only the
		// last short piece is the stalk of the plant carrying the head
		FVector StalkStart = Start;
		if (bWoodArm && Finger < 5 && WoodPieces.Num() >= 21)
		{
			const FVector TwigEnd = FMath::Lerp(Start, End, 0.62f) - Direction * 1.0f;
			const FVector Twig = TwigEnd - Start;
			const float TwigLength = Twig.Size();
			UpdateWoodPiece(WoodPieces[4 + Finger], Start, (Twig.GetSafeNormal() * 0.5f + Axis * 0.5f).GetSafeNormal() * TwigLength * 1.2f, TwigEnd,
				Direction * TwigLength, 0.62f, 0.36f, Finger * 1.3f);
			for (int32 Spike = 0; Spike < 2; ++Spike)
			{
				const FVector Foot = FMath::Lerp(Start, TwigEnd, Spike == 0 ? 0.4f : 0.75f);
				const float Around = Finger * 2.1f + Spike * 2.6f;
				FVector Off = (U * FMath::Cos(Around) + V * FMath::Sin(Around));
				Off = (Off - Direction * FVector::DotProduct(Off, Direction)).GetSafeNormal();
				const FVector Way = (Off * 0.8f - Direction * 0.35f).GetSafeNormal();
				const float Length = Spike == 0 ? 7.0f : 5.0f;
				UpdateWoodPiece(WoodPieces[11 + Finger * 2 + Spike], Foot, Way * Length, Foot + Way * Length, (Way - Direction * 0.3f).GetSafeNormal() * Length,
					2.2f, 0.12f, Around);
			}
			StalkStart = TwigEnd;
		}
		const float Span = FVector::Dist(StalkStart, End);

		USplineMeshComponent* Stalk = FingerStalks[Finger];
		// Out of its twig it leaves along the twig; otherwise along the forearm
		const FVector StartWay = bWoodArm ? Direction : Axis;
		Stalk->SetStartAndEnd(StalkStart, StartWay * Span * 0.8f, End, (Direction - Curl).GetSafeNormal() * Span * 0.9f, false);
		// Out of the wood the stalks are stout, so the heavy heads have something to sit on
		const float Stout = bWoodArm ? 2.4f : 1.0f;
		Stalk->SetStartScale(FVector2D(Look()->FingerThickness * 0.7f * Stout), false);
		Stalk->SetEndScale(FVector2D(Look()->FingerThickness * Stout), false);
		Stalk->SetStartRoll(Finger * 1.1f, false);
		Stalk->SetEndRoll(Finger * 1.1f + 0.8f, false);
		Stalk->UpdateMesh();

		if (FingerTips.IsValidIndex(Finger))
		{
			// The head swells while it charges; after its shot it is gone and grows again
			const float Regrown = TipRegrow.IsValidIndex(Finger) ? FMath::SmoothStep(0.0f, 1.0f, TipRegrow[Finger]) : 1.0f;
			const float Swell = TipCharges.IsValidIndex(Finger) ? 1.0f + 0.35f * TipCharges[Finger] : 1.0f;
			FingerTips[Finger]->SetRelativeLocationAndRotation(End, FRotationMatrix::MakeFromZ(Direction).Rotator());
			FingerTips[Finger]->SetRelativeScale3D(FVector(FMath::Max(Look()->TipSize / 10.0f * Grow * Regrown * Swell, 0.001f)));
		}

		Muzzles[Finger] = BodyTransform.TransformPosition(End);
		MuzzleDirections[Finger] = BodyTransform.TransformVectorNoScale(Direction);
	}

	// The water leaves at the rim of the front funnel; the pump wave swells the funnels of the barrel as it passes
	const FVector BarrelFront = bRose ? UpdateRose(RoseBase, RoseAxis) : BarrelBase + AimLocal * (Look()->BarrelSpacing * (NumFingers - 1) + Look()->TipSize);
	BarrelMuzzle = BodyTransform.TransformPosition(SapCore != nullptr ? RoseBase + RoseAxis * Look()->CoreLength : BarrelFront);
	BarrelDirection = BodyTransform.TransformVectorNoScale(AimLocal);

	// Sucked dry, the core smokes until the bar is reloaded
	if (SapCore != nullptr && GetBarShots() <= 0 && !IsReloading() && Grow >= 1.0f)
	{
		SmokeCountdown -= GetWorld()->GetDeltaSeconds();
		if (SmokeCountdown <= 0.0f)
		{
			SmokeCountdown = 1.0f;
			// The dust puff of the magic settings, small enough for a wisp
			if (UNiagaraComponent* Smoke = VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(UVaelMagicSettings::Get()->DustPuffEffect), BarrelMuzzle, FRotator::ZeroRotator, FLinearColor(0.09f, 0.08f, 0.07f), 8.0f))
			{
				Smoke->SetWorldScale3D(FVector(0.2f));
			}
		}
	}
	if (Barrel > 0.0f)
	{
		for (int32 Finger = 0; Finger < FingerTips.Num(); ++Finger)
		{
			const float Share = 1.0f + 0.04f * BarrelRank[Finger];
			FingerTips[Finger]->SetRelativeScale3D(FVector(Look()->TipSize / 10.0f * Grow * (1.0f + GetPumpSwell(Share) * Barrel)));
		}
	}
	UpdateLeaves(Shoulder, Elbow, Wrist);
	UpdateVeilParts(Elbow, Wrist);

	// Winding stalks: half a turn around the forearm, from a little above the elbow to the wrist
	const FVector WrapStart = FMath::Lerp(Elbow, Shoulder, 0.15f);
	const float WrapLength = FVector::Dist(WrapStart, Wrist);
	const float TurnRadians = Look()->WrapTurns * 2.0f * UE_PI;
	for (int32 Index = 0; Index < WrapStalks.Num(); ++Index)
	{
		const float A0 = Index * 2.0f * UE_PI / WrapStalks.Num() + (bLeft ? 0.6f : 0.0f) + SpinTurns * 2.0f * UE_PI * (bLeft ? -1.0f : 1.0f);
		const float A1 = A0 + TurnRadians;
		const FVector Out0 = U * FMath::Cos(A0) + V * FMath::Sin(A0);
		const FVector Out1 = U * FMath::Cos(A1) + V * FMath::Sin(A1);
		const FVector Around0 = -U * FMath::Sin(A0) + V * FMath::Cos(A0);
		const FVector Around1 = -U * FMath::Sin(A1) + V * FMath::Cos(A1);

		// Tangents with 4 x radius across follow a half circle closely
		const float Sideways = 4.0f * Radius * Look()->WrapTurns * 2.0f;
		USplineMeshComponent* Stalk = WrapStalks[Index];
		Stalk->SetStartAndEnd(WrapStart + Out0 * Radius, Axis * WrapLength + Around0 * Sideways, Wrist + Out1 * Radius * 0.8f, Axis * WrapLength + Around1 * Sideways, false);
		Stalk->SetStartScale(FVector2D(0.6f * Look()->ArmThickness), false);
		Stalk->SetEndScale(FVector2D(0.45f * Look()->ArmThickness), false);
		Stalk->SetStartRoll(A0, false);
		Stalk->SetEndRoll(A1, false);
		Stalk->UpdateMesh();
	}

	// Wild stalks: out of the upper arm, down over the elbow and off into nothing
	const FVector UpperAxis = (Elbow - Shoulder).GetSafeNormal();
	const FVector UpperU = Across(UpperAxis);
	const FVector UpperV = FVector::CrossProduct(UpperAxis, UpperU);
	for (int32 Index = 0; Index < WildStalks.Num(); ++Index)
	{
		const FVector& Shape = WildShapes[Index];
		const FVector Out = UpperU * FMath::Cos(Shape.Y) + UpperV * FMath::Sin(Shape.Y);
		const FVector Start = FMath::Lerp(Elbow, Shoulder, Plant->UpperArmReach * Shape.X) + Out * Radius * 1.2f;
		const FVector Direction = (UpperAxis * 0.8f + Out * 0.6f).GetSafeNormal();
		const float Length = Plant->WildLength * Shape.Z;

		USplineMeshComponent* Stalk = WildStalks[Index];
		Stalk->SetStartAndEnd(Start, UpperAxis * Length, Start + Direction * Length, Direction * Length * 1.4f, false);
		Stalk->SetStartScale(FVector2D(0.5f * Look()->ArmThickness), false);
		Stalk->SetEndScale(FVector2D(0.35f * Look()->ArmThickness), false);
		Stalk->SetStartRoll(Shape.Y, false);
		Stalk->SetEndRoll(Shape.Y + 1.2f, false);
		Stalk->UpdateMesh();
	}

	UpdateAmmoStalks(Shoulder, Elbow, Wrist);
	// The Keimpelz pad lies on top of the forearm, where the camera above sees it
	const FVector Top = (FVector::UpVector - Axis * FVector::DotProduct(FVector::UpVector, Axis)).GetSafeNormal();
	UpdatePad(Elbow, Wrist, Top.IsNearlyZero() ? U : Top);
	UpdatePelt();
	UpdateOvergrowth(Shoulder, Elbow, Wrist);

	// The axis the tips twirl around in the material
	ArmMaterial->SetVectorParameterValue(ArmPointParameter, FLinearColor(BodyTransform.TransformPosition(Elbow)));
	ArmMaterial->SetVectorParameterValue(ArmAxisParameter, FLinearColor(BodyTransform.TransformVectorNoScale(Axis)));
}

void UVaelPlantArmComponent::SetMergedIntoBarrel(bool bMerged)
{
	if (bMergedIntoBarrel == bMerged)
	{
		return;
	}
	bMergedIntoBarrel = bMerged;
	// Hidden in game, apart from the visibility the arm sets on its parts each frame, so they come back exactly as they were
	auto Hide = [bMerged](USceneComponent* Part)
	{
		if (Part != nullptr)
		{
			Part->SetHiddenInGame(bMerged, true);
		}
	};
	auto HideAll = [&Hide](const auto& Parts)
	{
		for (const auto& Part : Parts)
		{
			Hide(Part.Get());
		}
	};
	HideAll(FingerStalks);
	HideAll(FingerTips);
	HideAll(WrapStalks);
	HideAll(WildStalks);
	HideAll(WoodPieces);
	HideAll(ForearmVines);
	HideAll(UpperArmVines);
	HideAll(OvergrowthWild);
	HideAll(OvergrowthPads);
	HideAll(Leaves);
	HideAll(FringeThreads);
	HideAll(FringeDrops);
	HideAll(ChargeDrops);
	HideAll(Petals);
	HideAll(ArmVines);
	HideAll(TetherPulses);
	HideAll(TargetDots);
	HideAll(JawParts);
	HideAll(JawVine);
	HideAll(Tendrils);
	HideAll(TendrilTips);
	HideAll(TendrilTrumpets);
	HideAll(AmmoStalks);
	HideAll(ChargeOrbs);
	Hide(KeimpelzPad);
	Hide(ShoulderRose);
	Hide(BudCapsule);
	Hide(SapCore);
	Hide(JawUpper);
	Hide(JawLower);
}

FVector UVaelPlantArmComponent::GetElbowLocation() const
{
	const USkeletalMeshComponent* Body = GetBody();
	return Body != nullptr ? Body->GetSocketLocation(Bone(TEXT("lowerarm"))) : FVector::ZeroVector;
}

void UVaelPlantArmComponent::UpdateWoodPiece(USplineMeshComponent* Piece, const FVector& A, const FVector& TA, const FVector& B, const FVector& TB, float S0, float S1, float Roll)
{
	if (Piece == nullptr)
	{
		return;
	}
	Piece->SetStartAndEnd(A, TA, B, TB, false);
	Piece->SetStartScale(FVector2D(S0), false);
	Piece->SetEndScale(FVector2D(S1), false);
	Piece->SetStartRoll(Roll, false);
	Piece->SetEndRoll(Roll + 2.0f, false);
	Piece->UpdateMesh();
}

void UVaelPlantArmComponent::UpdateWoodArm(const FVector& Shoulder, const FVector& Elbow, const FVector& Wrist, const FVector& Axis, const FVector& U, const FVector& V, FVector OutFingerStarts[5])
{
	// Like the Glutdistel grows out of the ground: one trunk that forks into branches and the branches into twigs, each twig
	// carrying a stalk with its head (Boris 2026-11-19)
	const float Radius = Plant->WrapRadius;
	auto Lay = [](USplineMeshComponent* Piece, const FVector& A, const FVector& TA, const FVector& B, const FVector& TB, float S0, float S1, float Roll)
	{
		if (Piece == nullptr)
		{
			return;
		}
		Piece->SetStartAndEnd(A, TA, B, TB, false);
		Piece->SetStartScale(FVector2D(S0), false);
		Piece->SetEndScale(FVector2D(S1), false);
		Piece->SetStartRoll(Roll, false);
		Piece->SetEndRoll(Roll + 2.0f, false);
		Piece->UpdateMesh();
	};
	auto Piece = [this](int32 Index) { return WoodPieces.IsValidIndex(Index) ? WoodPieces[Index].Get() : nullptr; };

	// The knot on the back of the wrist the trunk gathers in, and the side of the hand the knuckles face
	FVector Knuckles = FVector::ZeroVector;
	for (int32 Finger = 1; Finger < 5; ++Finger)
	{
		Knuckles += BoneLocation(*(FString(FingerNames[Finger]) + TEXT("_01"))) / 4.0f;
	}
	const FVector HandWay = (Knuckles - Wrist).GetSafeNormal();
	const FVector Knot = Wrist + HandWay * 2.5f;

	// Trunk: two braided strands winding half way round the forearm from below the elbow into the knot
	const FVector TrunkStart = FMath::Lerp(Elbow, Shoulder, 0.12f);
	const float TrunkLength = FVector::Dist(TrunkStart, Knot);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const float A0 = Index * UE_PI + (bLeft ? 0.6f : 0.0f);
		const float A1 = A0 + UE_PI * 0.9f;
		const FVector Out0 = U * FMath::Cos(A0) + V * FMath::Sin(A0);
		const FVector Out1 = U * FMath::Cos(A1) + V * FMath::Sin(A1);
		const FVector Around0 = -U * FMath::Sin(A0) + V * FMath::Cos(A0);
		const FVector Around1 = -U * FMath::Sin(A1) + V * FMath::Cos(A1);
		const float Sideways = 3.0f * Radius;
		Lay(Piece(Index), TrunkStart + Out0 * Radius * 0.9f, Axis * TrunkLength + Around0 * Sideways,
			Knot + Out1 * Radius * 0.35f, HandWay * TrunkLength + Around1 * Sideways * 0.5f, 0.7f, 0.55f, A0);
	}

	// Branches: from the knot over the back of the hand, one to the index and middle finger, one to the ring and little finger
	const FVector Fork[2] = {
		FMath::Lerp(Knot, (BoneLocation(TEXT("index_01")) + BoneLocation(TEXT("middle_01"))) * 0.5f, 0.55f),
		FMath::Lerp(Knot, (BoneLocation(TEXT("ring_01")) + BoneLocation(TEXT("pinky_01"))) * 0.5f, 0.55f) };
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const FVector Way = Fork[Index] - Knot;
		Lay(Piece(2 + Index), Knot, (HandWay * 0.7f + Way.GetSafeNormal() * 0.3f) * Way.Size() * 1.2f, Fork[Index], Way * 1.1f, 0.48f, 0.36f, Index * 2.0f);
	}

	// Where each finger twig leaves: out of the forks (the thumb straight out of the knot); the twigs themselves are laid with
	// the fingers, since they reach out to where the heads are
	for (int32 Finger = 0; Finger < 5; ++Finger)
	{
		OutFingerStarts[Finger] = Finger == 0 ? Knot : Fork[Finger <= 2 ? 0 : 1];
	}

	// Roots of the trunk reaching up over the elbow into the upper arm, thinning out
	const FVector UpperAxis = (Shoulder - Elbow).GetSafeNormal();
	const FVector UpperU = Across(UpperAxis);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const float Around = Index * UE_PI + 0.8f;
		const FVector Out = UpperU * FMath::Cos(Around) + FVector::CrossProduct(UpperAxis, UpperU) * FMath::Sin(Around);
		const FVector From = FMath::Lerp(Elbow, Shoulder, 0.05f) + Out * Radius;
		const FVector To = FMath::Lerp(Elbow, Shoulder, 0.6f) + Out * Radius * 0.8f;
		Lay(Piece(9 + Index), From, (To - From) * 1.1f, To, (To - From), 0.5f, 0.08f, Around);
	}
}

void UVaelPlantArmComponent::UpdateMaterials(float DeltaTime)
{
	const bool bShadow = IsShadowForm();

	// The winding stalks spin faster the longer the hand fires, and slow down again after
	const float TargetRate = IsFiring() ? Plant->SpinSpeed * FMath::Clamp(FireTime / Plant->SpinRampTime, 0.0f, 1.0f) : 0.0f;
	SpinRate = FMath::FInterpTo(SpinRate, TargetRate, DeltaTime, IsFiring() ? 6.0f : 2.0f);
	SpinTurns = FMath::Fmod(SpinTurns + SpinRate * DeltaTime, 1000.0f);

	const float Wind = Look()->RestWind * (1.0f + Fan);
	for (int32 Finger = 0; Finger < FingerMaterials.Num(); ++Finger)
	{
		Flashes[Finger] = FMath::Max(0.0f, Flashes[Finger] - DeltaTime * 8.0f);

		UMaterialInstanceDynamic* Material = FingerMaterials[Finger];
		Material->SetScalarParameterValue(GrowParameter, Grow);
		Material->SetScalarParameterValue(WindParameter, Wind * (1.0f - Fan * 0.7f));
		ApplyForm(Material, bShadow);
		Material->SetScalarParameterValue(TipFlashParameter, FMath::Max(Flashes[Finger], TipCharges.IsValidIndex(Finger) ? TipCharges[Finger] : 0.0f));
	}

	ArmMaterial->SetScalarParameterValue(GrowParameter, Grow);
	ArmMaterial->SetScalarParameterValue(WindParameter, Wind);
	if (WoodMaterial != nullptr)
	{
		// The wood grows with the arm; its veins glow up while the hand fires
		WoodMaterial->SetScalarParameterValue(GrowParameter, Grow);
		WoodMaterial->SetScalarParameterValue(ShadowParameter, bShadow ? 1.0f : 0.0f);
		WoodMaterial->SetScalarParameterValue(TEXT("Leuchten"), IsFiring() ? 2.0f : 0.6f);
	}
	// The spiral itself turns in UpdateStalks; in the material the tips lag behind, the faster it turns the more
	ArmMaterial->SetScalarParameterValue(SpinParameter, SpinRate * 0.15f);
	ApplyForm(ArmMaterial, bShadow);
	ApplyForm(ShoulderMaterial, bShadow);
}

void UVaelPlantArmComponent::ApplyForm(UMaterialInstanceDynamic* Material, bool bShadow)
{
	if (Material == nullptr || Plant == nullptr)
	{
		return;
	}
	// Its own shadow model brings its own pictures and glow
	if (Look() != Plant)
	{
		Material->SetScalarParameterValue(ShadowParameter, 0.0f);
		return;
	}
	// Once per plant: does it have a shadow texture, and what does its light form show
	if (!bFormLooked)
	{
		bFormLooked = true;
		ShadowFormTexture = Plant->LoadShadowTexture();
		UTexture* Light = nullptr;
		LightTexture = Material->GetTextureParameterValue(TextureParameter, Light) ? Light : nullptr;
		float Glut = 0.0f;
		LightGlut = Material->GetScalarParameterValue(GlutParameter, Glut) ? Glut : 0.0f;
	}
	if (ShadowFormTexture == nullptr || LightTexture == nullptr)
	{
		Material->SetScalarParameterValue(ShadowParameter, bShadow ? 1.0f : 0.0f);
		return;
	}
	// Its own shadow picture: shown as it is (no violet tint), its red glows like embers
	Material->SetTextureParameterValue(TextureParameter, bShadow ? ShadowFormTexture.Get() : LightTexture.Get());
	Material->SetScalarParameterValue(ShadowParameter, 0.0f);
	Material->SetScalarParameterValue(GlutParameter, bShadow ? Plant->ShadowGlut : LightGlut);
}

// ---------------------------------------------------------------- Shots

void UVaelPlantArmComponent::UpdateFiring(float DeltaTime)
{
	const float Now = GetWorld()->GetTimeSeconds();
	FireCountdown = FMath::Max(0.0f, FireCountdown - DeltaTime);

	if (!IsFiring() || Grow < 1.0f)
	{
		// Until reloading with Keimpelz exists, a resting hand slowly fills its bar
		if (Now - LastShotTime > Plant->BarRefillDelay)
		{
			BarShots = FMath::Min<float>(Plant->BarSize, BarShots + Plant->BarRefillPerSecond * DeltaTime);
		}
		return;
	}

	FireTime += DeltaTime;

	AVaelCharacter* Character = GetCharacter();
	if (Character->IsDowned() || Character->IsDodging() || IsReloading() || FireCountdown > 0.0f || Stance < 0.6f)
	{
		return;
	}

	// Nothing fires in the camp, like the spells of the mage
	if (AVaelSafeZone::IsSafe(GetWorld(), Character->GetActorLocation()))
	{
		return;
	}

	if (BarShots < 1.0f)
	{
		return;
	}

	if (Character->GetMana() < ShotSaft())
	{
		UVaelCombatTextSubsystem::PostPickup(Character, NSLOCTEXT("VaelFloromant", "NoSaft", "Zu wenig Saft"), FLinearColor(FColor(158, 143, 125)));
		FireCountdown = 0.6f;
		return;
	}

	Character->GetAbilitySystemComponent()->SetNumericAttributeBase(UVaelAttributeSet::GetManaAttribute(), Character->GetMana() - ShotSaft());
	BarShots -= 1.0f;
	LastShotTime = Now;
	FireCountdown = Plant->FireInterval * GeneScale(EVaelGeneEffect::FireSpeed);

	// The Mondtraufe raises its veil instead of shooting
	if (Plant->bVeil)
	{
		CastVeil();
		return;
	}

	// The fingers fire in turn, from thumb to little finger
	Shoot(NextFinger);
	NextFinger = (NextFinger + 1) % NumFingers;
}

bool UVaelPlantArmComponent::ShootsFromFingers() const
{
	return Plant != nullptr && !Plant->bShield && !Plant->bMortar && !Plant->bVineArm && !Plant->bLasso && !Plant->bFairies && !Plant->bJaw && Plant->WaterSource.IsNull() && !HasRose() && !Plant->bFingersFormBarrel;
}

void UVaelPlantArmComponent::UpdateCharge(float DeltaTime)
{
	if (!ShootsFromFingers() || TipCharges.Num() != NumFingers)
	{
		return;
	}

	// A head is back before the finger's next turn comes round
	const float RegrowSeconds = FMath::Max(Plant->FireInterval * NumFingers * 0.8f, 0.25f);
	const bool bAiming = IsFiring() && Grow >= 1.0f && Stance > 0.3f && !IsReloading();
	for (int32 Finger = 0; Finger < NumFingers; ++Finger)
	{
		TipRegrow[Finger] = FMath::Min(1.0f, TipRegrow[Finger] + DeltaTime / RegrowSeconds);
		TipKicks[Finger] = FMath::Max(0.0f, TipKicks[Finger] - DeltaTime * 7.0f);

		// The finger whose turn it is charges up over the pause before its shot
		const float Goal = bAiming && Finger == NextFinger ? FMath::Clamp(1.0f - FireCountdown / FMath::Max(Plant->FireInterval, 0.01f), 0.25f, 1.0f) : 0.0f;
		TipCharges[Finger] = FMath::FInterpTo(TipCharges[Finger], Goal, DeltaTime, Goal > TipCharges[Finger] ? 30.0f : 12.0f);

		if (UStaticMeshComponent* Orb = ChargeOrbs.IsValidIndex(Finger) ? ChargeOrbs[Finger].Get() : nullptr)
		{
			const float Glow = TipCharges[Finger];
			Orb->SetVisibility(Glow > 0.03f);
			if (Glow > 0.03f)
			{
				Orb->SetWorldLocation(Muzzles[Finger] + MuzzleDirections[Finger] * Look()->TipSize * 0.4f);
				Orb->SetWorldScale3D(FVector(FMath::Min(Look()->TipSize * 1.6f, 9.0f) * Glow / 100.0f));
				VaelEffects::SetLookGlow(Orb, 4.0f * Glow);
			}
		}
	}
}

void UVaelPlantArmComponent::Shoot(int32 Finger)
{
	AVaelCharacter* Character = GetCharacter();
	const bool bBarrel = !Flashes.IsValidIndex(Finger);
	if (bBarrel)
	{
		for (float& Flash : Flashes)
		{
			Flash = 0.6f;
		}
		// A splash of the plant where the Tauperle leaves the rose
		VaelSymbiosis::MuzzlePuff(this, Plant, BarrelMuzzle, IsShadowForm(), 1.4f);
	}
	else
	{
		Flashes[Finger] = 1.0f;
		// The head itself is the shot: it flies off, the stalk snaps forward and a puff of the plant is left in the air
		TipRegrow[Finger] = 0.0f;
		TipKicks[Finger] = 1.0f;
		TipCharges[Finger] = 0.0f;
		VaelSymbiosis::MuzzlePuff(this, Plant, Muzzles[Finger], IsShadowForm());
	}

	// Out of the fingertip, or the front of the barrel, towards where the player aims, flat over the ground
	const FVector Muzzle = bBarrel ? BarrelMuzzle : Muzzles[Finger];
	FVector Direction = RootedAim(UVaelFormulaAbility::GetAimDirection(Character));
	Direction.Z = 0.0f;
	Direction = Direction.GetSafeNormal();
	if (Direction.IsNearlyZero())
	{
		Direction = Character->GetActorForwardVector();
	}
	Direction = FRotator(0.0f, FMath::FRandRange(-Plant->ShotSpread, Plant->ShotSpread), 0.0f).RotateVector(Direction);

	// The Wachbeere throws the berry itself in an arc, to the enemy nearest the aim or far ahead
	if (Plant->bEyeBerry)
	{
		AVaelEyeBerry::Throw(Character, Plant, Muzzle, GetEyeBerryTarget(Direction), IsShadowForm());
		return;
	}

	// Rooted in the earth, her hands hit harder
	const float Power = Character->GetFloromant() != nullptr ? Character->GetFloromant()->GetPlantPower(Plant) : 1.0f;

	// The plant's own shot: a burning seed head, a blade of grass, a Tauperle of its water (VaelSymbiosis::FireShot)
	VaelSymbiosis::FireShot(Character, Plant, Muzzle, Direction, Power, IsShadowForm());
}

// ---------------------------------------------------------------- Lasso (Schlotwinde)

void UVaelPlantArmComponent::ReleaseLassos(bool bWithEnd)
{
	for (const TWeakObjectPtr<AVaelBindweedLasso>& Lasso : Lassos)
	{
		if (AVaelBindweedLasso* Out = Lasso.Get())
		{
			if (bWithEnd)
			{
				Out->Finish();
			}
			else
			{
				Out->Finish(EVaelLassoEnd::Release);
			}
		}
	}
	Lassos.Reset();
}

void UVaelPlantArmComponent::UpdateFairyCalling(float DeltaTime)
{
	AVaelCharacter* Character = GetCharacter();
	if (Character == nullptr || Escort == nullptr)
	{
		return;
	}

	const bool bShadowPath = IsShadowForm();
	FVector Aim = RootedAim(UVaelFormulaAbility::GetAimDirection(Character));
	Aim = Aim.GetSafeNormal2D().IsNearlyZero() ? Character->GetActorForwardVector() : Aim.GetSafeNormal2D();
	const FVector Ahead = Character->GetActorLocation() + Aim * Plant->FairyReach;

	const bool bPressed = IsFiring() && Grow >= 1.0f && !Character->IsDowned() && !Character->IsDodging();
	if (bPressed)
	{
		FairyHoldTime = FMath::Max(FairyHoldTime, 0.0f) + DeltaTime;
		if (!bFairiesLuring && FairyHoldTime >= Plant->FairyHoldDelay)
		{
			bFairiesLuring = true;
			Escort->SendAll(Ahead, bShadowPath);
		}
	}
	else if (FairyHoldTime >= 0.0f)
	{
		if (!bFairiesLuring)
		{
			Escort->Send(VaelSymbiosis::FindTarget(Character, Ahead, Plant->FairyReach), bShadowPath);
		}
		FairyHoldTime = -1.0f;
		bFairiesLuring = false;
	}
}

void UVaelPlantArmComponent::UpdateLassoFiring(float DeltaTime)
{
	AVaelCharacter* Character = GetCharacter();
	const bool bShadow = IsShadowForm();
	FireCountdown = FMath::Max(0.0f, FireCountdown - DeltaTime);
	Lassos.RemoveAll([](const TWeakObjectPtr<AVaelBindweedLasso>& Lasso) { return !Lasso.IsValid() || Lasso->IsDone(); });

	// The lassos come out of the fingers wherever the hand moves
	const FVector Fingers = Muzzles.IsValidIndex(1) ? Muzzles[1] : Character->GetActorLocation();
	for (const TWeakObjectPtr<AVaelBindweedLasso>& Lasso : Lassos)
	{
		Lasso->SetStart(Fingers);
	}

	const bool bCamp = AVaelSafeZone::IsSafe(GetWorld(), Character->GetActorLocation());
	const bool bPressed = IsFiring() && Grow >= 1.0f && !Character->IsDowned() && !Character->IsDodging() && !IsReloading() && !bCamp;
	if (bPressed)
	{
		if (!bLassoHeld)
		{
			bLassoHeld = true;
			bLassoThrown = false;
			LassoHoldTime = 0.0f;
		}
		LassoHoldTime += DeltaTime;

		// Held long enough: a tendril shoots out as a lasso (rooted: one for each of the nearest enemies ahead)
		if (!bLassoThrown && LassoHoldTime >= Plant->LassoHoldDelay && Stance > 0.6f)
		{
			bLassoThrown = true;
			if (Character->GetMana() < ShotSaft())
			{
				UVaelCombatTextSubsystem::PostPickup(Character, NSLOCTEXT("VaelFloromant", "NoSaft", "Zu wenig Saft"), FLinearColor(FColor(158, 143, 125)));
				return;
			}
			const UVaelFloromantComponent* Floromant = Character->GetFloromant();
			const int32 Count = Floromant != nullptr && Floromant->IsRooted() ? Plant->RootedLassos : 1;
			FVector Aim = RootedAim(UVaelFormulaAbility::GetAimDirection(Character));
			Aim = Aim.GetSafeNormal2D().IsNearlyZero() ? Character->GetActorForwardVector() : Aim.GetSafeNormal2D();
			const TArray<AActor*> Targets = AVaelBindweedLasso::FindTargets(Character, Character->GetActorLocation(), Aim, Plant->LassoRange, Plant->LassoHalfAngle, Count);
			if (Targets.IsEmpty())
			{
				// Nothing to catch: the tendrils lash at the air
				Whip();
				return;
			}
			Character->GetAbilitySystemComponent()->SetNumericAttributeBase(UVaelAttributeSet::GetManaAttribute(), Character->GetMana() - ShotSaft());
			FVaelLassoSpec Spec;
			Spec.OnEnd = bShadow ? EVaelLassoEnd::Slam : EVaelLassoEnd::Yank;
			Spec.DamagePerSecond = bShadow ? Plant->StrangleDamagePerSecond : 0.0f;
			Spec.DamageGrowth = bShadow ? Plant->StrangleGrowth : 0.0f;
			Spec.Power = Floromant != nullptr ? Floromant->GetPlantPower(Plant) : 1.0f;
			Spec.Color = bShadow ? Plant->StrangleColor : Plant->PollenColor;
			for (AActor* Target : Targets)
			{
				if (AVaelBindweedLasso* Lasso = AVaelBindweedLasso::Throw(Character, Plant, Fingers, Target, Spec, bShadow))
				{
					Lassos.Add(Lasso);
				}
			}
			VaelSymbiosis::MuzzlePuff(this, Plant, Fingers, bShadow, 1.2f);
		}

		// Holding costs Saft every second; when it runs out the vines let go on their own
		if (!Lassos.IsEmpty())
		{
			const float Cost = Plant->LassoSaftPerSecond * DeltaTime;
			if (Character->GetMana() < Cost)
			{
				ReleaseLassos(true);
			}
			else
			{
				Character->GetAbilitySystemComponent()->SetNumericAttributeBase(UVaelAttributeSet::GetManaAttribute(), Character->GetMana() - Cost);
			}
		}
		return;
	}

	if (bLassoHeld)
	{
		bLassoHeld = false;
		// Let go: the lassos yank (or slam); a short tap lashes the fan
		if (!Lassos.IsEmpty())
		{
			ReleaseLassos(true);
		}
		else if (!bLassoThrown && LassoHoldTime < Plant->LassoHoldDelay && !Character->IsDowned() && !bCamp)
		{
			Whip();
		}
	}
}

void UVaelPlantArmComponent::Whip()
{
	AVaelCharacter* Character = GetCharacter();
	if (FireCountdown > 0.0f || Character->GetMana() < ShotSaft())
	{
		return;
	}
	Character->GetAbilitySystemComponent()->SetNumericAttributeBase(UVaelAttributeSet::GetManaAttribute(), Character->GetMana() - ShotSaft());
	FireCountdown = Plant->FireInterval * GeneScale(EVaelGeneEffect::FireSpeed);

	// Two strokes per arm (Boris 2026-11-06): the first diagonal from high on its own side down across, a quick second tap strikes
	// back the other way; after a pause it starts with the first again
	const float Now = GetWorld()->GetTimeSeconds();
	WhipCombo = Now - LastWhipTime <= Plant->WhipComboWindow ? 1 - WhipCombo : 0;
	LastWhipTime = Now;
	WhipStartSeconds = Now;
	WhipTime = 0.0f;
	bWhipHit = false;

	FVector Aim = RootedAim(UVaelFormulaAbility::GetAimDirection(Character));
	WhipAim = Aim.GetSafeNormal2D().IsNearlyZero() ? Character->GetActorForwardVector() : Aim.GetSafeNormal2D();
	if (Tendrils.IsEmpty())
	{
		WhipHit();
	}
}

float UVaelPlantArmComponent::GetWhipStroke(float& OutDuration, float& OutStartSide) const
{
	OutDuration = Plant != nullptr ? Plant->WhipSeconds : 0.34f;
	// Right arm: the first stroke starts high on her right, the second high on her left; the left arm the other way round
	OutStartSide = (bLeft ? -1.0f : 1.0f) * (WhipCombo == 0 ? 1.0f : -1.0f);
	const float Since = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() - WhipStartSeconds : -1.0f;
	return Plant != nullptr && Plant->bLasso && Since >= 0.0f && Since < OutDuration + 0.35f ? Since : -1.0f;
}

void UVaelPlantArmComponent::WhipHit()
{
	bWhipHit = true;
	AVaelCharacter* Character = GetCharacter();
	if (Character == nullptr)
	{
		return;
	}
	// Everyone in the fan the stroke sweeps is lashed: hurt, pushed back and interrupted
	const UVaelFloromantComponent* Floromant = Character->GetFloromant();
	FVaelSpellHit Hit;
	Hit.Damage = Plant->WhipDamage * (Floromant != nullptr ? Floromant->GetPlantPower(Plant) : 1.0f);
	Hit.Element = EVaelElement::Earth;
	Hit.Knockback = Plant->WhipKnockback;
	Hit.StunDuration = Plant->WhipStun;
	const float HalfAngle = FMath::Max(Plant->WhipHalfAngle, Plant->WhipArcDegrees * 0.6f);
	for (AActor* Target : AVaelBindweedLasso::FindTargets(Character, Character->GetActorLocation(), WhipAim, Plant->WhipReach, HalfAngle, 12))
	{
		UVaelCombatStatics::ApplySpellHit(Character, Target, Hit, (Target->GetActorLocation() - Character->GetActorLocation()).GetSafeNormal2D());
		VaelSymbiosis::MuzzlePuff(this, Plant, Target->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f), IsShadowForm(), 1.6f);
	}
}

void UVaelPlantArmComponent::UpdateWhipTrail(const FVector& Tip, bool bStriking, bool bShadow)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const float Life = 0.16f;
	if (bStriking)
	{
		WhipTrailPoints.Add(FVector4(Tip.X, Tip.Y, Tip.Z, Now));
	}
	WhipTrailPoints.RemoveAll([Now, Life](const FVector4& Point) { return Now - Point.W > Life; });
	if (WhipTrail == nullptr)
	{
		if (WhipTrailPoints.Num() < 2)
		{
			return;
		}
		WhipTrail = NewObject<UProceduralMeshComponent>(GetOwner());
		WhipTrail->SetupAttachment(GetBody());
		WhipTrail->SetUsingAbsoluteLocation(true);
		WhipTrail->SetUsingAbsoluteRotation(true);
		WhipTrail->SetUsingAbsoluteScale(true);
		WhipTrail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		WhipTrail->SetCastShadow(false);
		WhipTrail->RegisterComponent();
		WhipTrail->SetWorldTransform(FTransform::Identity);
		if (UMaterialInterface* Core = VaelAssets::LoadOptional(UVaelMagicSettings::Get()->ElementOrbCoreMaterial))
		{
			WhipTrailLook = UMaterialInstanceDynamic::Create(Core, this);
			WhipTrail->SetMaterial(0, WhipTrailLook);
		}
	}
	if (WhipTrailPoints.Num() < 2)
	{
		WhipTrail->ClearAllMeshSections();
		return;
	}
	if (WhipTrailLook != nullptr)
	{
		// Grim, not cheerful (Boris 2026-11-06): a dim smouldering amber, the shadow form a sickly dark green
		WhipTrailLook->SetVectorParameterValue(TEXT("Color"), bShadow ? FLinearColor(0.02f, 0.07f, 0.025f) : FLinearColor(0.13f, 0.04f, 0.008f));
	}
	// A band, widest just behind the tip, narrowing and thinning to where the tip was longest ago; it faces up to the camera
	TArray<FVector> Vertices, Normals;
	TArray<FVector2D> UVs;
	TArray<int32> Triangles;
	const int32 Count = WhipTrailPoints.Num();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector Here(WhipTrailPoints[Index]);
		const FVector Next(WhipTrailPoints[FMath::Min(Index + 1, Count - 1)]);
		const FVector Prev(WhipTrailPoints[FMath::Max(Index - 1, 0)]);
		FVector Across = FVector::CrossProduct((Next - Prev).GetSafeNormal(), FVector::UpVector);
		Across = Across.IsNearlyZero(0.01f) ? FVector::RightVector : Across.GetSafeNormal();
		const float Fresh = 1.0f - (Now - WhipTrailPoints[Index].W) / Life;
		const float Width = 9.0f * FMath::Square(FMath::Clamp(Fresh, 0.0f, 1.0f));
		Vertices.Add(Here + Across * Width);
		Vertices.Add(Here - Across * Width);
		Normals.Add(FVector::UpVector);
		Normals.Add(FVector::UpVector);
		UVs.Add(FVector2D(Index / static_cast<float>(Count - 1), 0.0f));
		UVs.Add(FVector2D(Index / static_cast<float>(Count - 1), 1.0f));
		if (Index + 1 < Count)
		{
			const int32 A = Index * 2;
			Triangles.Append({ A, A + 2, A + 1, A + 1, A + 2, A + 3, A, A + 1, A + 2, A + 1, A + 3, A + 2 });
		}
	}
	WhipTrail->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
}

void UVaelPlantArmComponent::UpdateTendrils(float DeltaTime)
{
	if (Tendrils.IsEmpty() || Muzzles.Num() < 4)
	{
		return;
	}
	AVaelCharacter* Character = GetCharacter();
	const bool bShadow = IsShadowForm();
	const float Time = GetWorld()->GetTimeSeconds();
	FVector Aim = RootedAim(UVaelFormulaAbility::GetAimDirection(Character));
	Aim = Aim.GetSafeNormal2D().IsNearlyZero() ? Character->GetActorForwardVector() : Aim.GetSafeNormal2D();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Aim).GetSafeNormal();

	// The stroke (Boris 2026-11-06: more swing): first it winds up far back over the shoulder, then it lashes through in a wide
	// bow, fastest in the middle, and swishes past
	const float Before = WhipTime;
	if (WhipTime >= 0.0f)
	{
		WhipTime += DeltaTime / FMath::Max(Plant->WhipSeconds, 0.05f);
		if (WhipTime >= 1.0f)
		{
			WhipTime = -1.0f;
		}
	}
	const float Wind = 0.32f;
	const float HitAt = Wind + 0.45f * (1.0f - Wind);
	// It hits as the tendrils pass the middle of the swing
	if (!bWhipHit && (WhipTime >= HitAt || (Before >= 0.0f && WhipTime < 0.0f)))
	{
		WhipHit();
	}
	const bool bPuff = Before >= 0.0f && Before < HitAt + 0.05f && (WhipTime >= HitAt + 0.05f || WhipTime < 0.0f);
	const float StrikeShare = WhipTime >= Wind ? (WhipTime - Wind) / (1.0f - Wind) : 0.0f;
	const float Lash = WhipTime < 0.0f ? 0.0f : WhipTime < Wind ? 0.35f * WhipTime / Wind : FMath::Max(0.35f * (1.0f - StrikeShare), FMath::Sin(UE_PI * StrikeShare));
	// Right arm: first stroke from high right down to the left, second from high left down to the right; the left arm mirrored
	const float StartSide = ((bLeft ? -1.0f : 1.0f) * (WhipCombo == 0 ? 1.0f : -1.0f));
	const FVector StrikeAim = WhipTime >= 0.0f ? WhipAim : Aim;
	const FVector StrikeSide = FVector::CrossProduct(FVector::UpVector, StrikeAim).GetSafeNormal();
	// Mostly across the ground before her (the camera looks from above: a steep stroke would hardly show), a little high to low
	const FVector Diagonal = (StrikeSide * StartSide + FVector::UpVector * 0.35f).GetSafeNormal();
	const FVector BackHigh = (Diagonal * 0.8f - StrikeAim * 0.6f + FVector::UpVector * 0.55f).GetSafeNormal();
	const float Arc = FMath::DegreesToRadians(Plant->WhipArcDegrees);
	const auto StrokeAt = [&](float Share)
	{
		const float Angle = Arc * FMath::Cos(UE_PI * Share);
		return (StrikeAim * FMath::Cos(Angle) + Diagonal * FMath::Sin(Angle) - FVector::UpVector * 0.15f).GetSafeNormal();
	};
	// The way at time P of the stroke: wound back, then through the bow (smoothstep: slow out of the wind-up, fastest in the middle)
	const auto StrokeDirection = [&](float P)
	{
		P = FMath::Clamp(P, 0.0f, 1.0f);
		if (P < Wind)
		{
			return FMath::Lerp(StrokeAt(0.0f), BackHigh, FMath::SmoothStep(0.0f, 1.0f, P / Wind)).GetSafeNormal();
		}
		const float X = (P - Wind) / (1.0f - Wind);
		const float Eased = X * X * (3.0f - 2.0f * X);
		return FMath::Lerp(BackHigh, StrokeAt(Eased), FMath::SmoothStep(0.0f, 0.3f, X)).GetSafeNormal();
	};

	const float Bulk = Plant->TendrilBulk;
	const float RestLength = Plant->TendrilLength * Plant->TendrilLengthScale;
	const int32 Pieces = Tendrils.Num() / FMath::Max(Plant->TendrilCount, 1);
	const int32 TrumpetsEach = Plant->TendrilCount > 0 ? TendrilTrumpets.Num() / Plant->TendrilCount : 0;
	for (int32 Tendril = 0; Tendril < Plant->TendrilCount; ++Tendril)
	{
		// From the index, middle and ring finger; the first one is the lasso while one is out
		const int32 Finger = 1 + Tendril % 3;
		const FVector Root = Muzzles[Finger];
		const FVector Out = MuzzleDirections[Finger].GetSafeNormal();
		const bool bIsLasso = Tendril == 0 && !Lassos.IsEmpty();
		// Each tendril a moment behind the one before, so the three fan out in the stroke
		// In the stroke the three braid into one thick rope (as the lasso), so they move as one
		const float Lag = 0.0f;
		const float Length = RestLength * (1.0f + Lash * (Plant->WhipReach * 1.05f / RestLength - 1.0f));
		// Thicker while it lashes, so the bow it strikes is plain to see (Boris 2026-11-06)
		const float LashBulk = 1.0f + 1.0f * Lash;

		const auto PointAt = [&](float S)
		{
			// At rest they hang heavy from the fingers and sway; aiming they reach forward; striking they sweep the diagonal
			const FVector Hanging = Root + Out * Length * S * 0.35f + FVector(0.0f, 0.0f, -Length * S * S * 0.7f);
			const FVector Reaching = Root + Aim * Length * S * 1.05f - FVector(0.0f, 0.0f, Length * 0.14f * S * S);
			FVector Point = FMath::Lerp(Hanging, Reaching, Stance);
			if (WhipTime >= 0.0f)
			{
				// Integrate along the tendril: further out it follows the stroke later, so it bends into a bow
				const auto Rope = [&](float At)
				{
					FVector Lashed = Root;
					const int32 Steps = 10;
					for (int32 Step = 1; Step <= Steps; ++Step)
					{
						const float Along = At * Step / Steps;
						Lashed += StrokeDirection(WhipTime - Lag - 0.42f * Along) * Length * At / Steps;
					}
					return Lashed;
				};
				FVector Lashed = Rope(S);
				// Braided round the rope: each tendril winds round it, the braid opening a little towards the tip
				const FVector Tangent = (Rope(FMath::Min(S + 0.03f, 1.0f)) - Rope(FMath::Max(S - 0.03f, 0.0f))).GetSafeNormal();
				FVector Across = FVector::CrossProduct(Tangent, FVector::UpVector);
				Across = Across.IsNearlyZero(0.01f) ? Side : Across.GetSafeNormal();
				const FVector Over = FVector::CrossProduct(Across, Tangent);
				const float BraidAngle = S * 5.0f * 2.0f * UE_PI + Tendril * 2.0f * UE_PI / FMath::Max(Plant->TendrilCount, 1);
				const float BraidRadius = Plant->TendrilThickness * Plant->TendrilBulk * (0.9f + 0.5f * S);
				Lashed += (Across * FMath::Cos(BraidAngle) + Over * FMath::Sin(BraidAngle)) * BraidRadius * FMath::Min(1.0f, Lash * 2.0f);
				Point = FMath::Lerp(Point, Lashed, FMath::Min(1.0f, Lash * 2.2f));
			}
			Point += Side * 6.0f * S * FMath::Sin(Time * 2.6f + S * 5.0f + Tendril * 2.1f) * (1.0f - Lash);
			return Point;
		};

		for (int32 Piece = 0; Piece < Pieces; ++Piece)
		{
			USplineMeshComponent* Stalk = Tendrils[Tendril * Pieces + Piece];
			Stalk->SetVisibility(!bIsLasso && Grow > 0.01f);
			if (bIsLasso)
			{
				continue;
			}
			const float A = Piece / static_cast<float>(Pieces) * Grow;
			const float B = (Piece + 1) / static_cast<float>(Pieces) * Grow;
			const FVector P0 = PointAt(A);
			const FVector P1 = PointAt(B);
			const float Span = FVector::Dist(P0, P1);
			Stalk->SetStartAndEnd(P0, (PointAt(A + 0.02f) - PointAt(FMath::Max(A - 0.02f, 0.0f))).GetSafeNormal() * Span,
				P1, (PointAt(B + 0.02f) - PointAt(B - 0.02f)).GetSafeNormal() * Span, false);
			Stalk->SetStartScale(FVector2D(Plant->TendrilThickness * Bulk * LashBulk * FMath::Lerp(1.0f, 0.5f, A)), false);
			Stalk->SetEndScale(FVector2D(Plant->TendrilThickness * Bulk * LashBulk * FMath::Lerp(1.0f, 0.5f, B)), false);
			Stalk->SetStartRoll(Piece * 1.4f + Tendril, false);
			Stalk->SetEndRoll(Piece * 1.4f + Tendril + 1.2f, false);
			Stalk->UpdateMesh();
		}

		// The golden trumpets sit along it, their mouths turned out and a little forward
		for (int32 Index = 0; Index < TrumpetsEach; ++Index)
		{
			UStaticMeshComponent* Trumpet = TendrilTrumpets[Tendril * TrumpetsEach + Index];
			const float S = Grow * (0.3f + 0.45f * (Index + 0.5f) / TrumpetsEach);
			const FVector Here = PointAt(S);
			const FVector Along = (PointAt(S + 0.03f) - PointAt(FMath::Max(S - 0.03f, 0.0f))).GetSafeNormal();
			FVector Across = FVector::CrossProduct(Along, FVector::UpVector).GetSafeNormal();
			Across = Across.IsNearlyZero() ? Side : Across * ((Index + Tendril) % 2 == 0 ? 1.0f : -1.0f);
			const FVector Mouth = (Across + Along * 0.5f + FVector::UpVector * 0.3f).GetSafeNormal();
			Trumpet->SetVisibility(!bIsLasso && Grow > 0.3f);
			Trumpet->SetWorldLocationAndRotation(Here, FRotationMatrix::MakeFromZ(Mouth).Rotator());
			Trumpet->SetWorldScale3D(FVector(1.15f * Grow * (1.0f - 0.25f * Index / FMath::Max(TrumpetsEach, 1))));
		}

		if (TendrilTips.IsValidIndex(Tendril))
		{
			const FVector End = PointAt(Grow);
			TendrilTips[Tendril]->SetVisibility(!bIsLasso && Grow > 0.01f);
			TendrilTips[Tendril]->SetWorldLocationAndRotation(End, FRotationMatrix::MakeFromZ((End - PointAt(Grow * 0.9f)).GetSafeNormal()).Rotator());
			TendrilTips[Tendril]->SetWorldScale3D(FVector(Look()->TipSize / 10.0f * Grow * 1.3f));

			// Where the lash cracks, a puff of golden pollen (green for the Würgwinde), and along the way it swept
			if (bPuff && !bIsLasso)
			{
				VaelSymbiosis::MuzzlePuff(this, Plant, End, bShadow, 1.4f);
				VaelSymbiosis::MuzzlePuff(this, Plant, PointAt(Grow * 0.6f), bShadow, 0.9f);
			}
		}
	}

	// The swish of the stroke along the way its tip went
	if (TendrilTips.Num() > 0)
	{
		const UStaticMeshComponent* TipLeaf = TendrilTips[TendrilTips.Num() / 2];
		UpdateWhipTrail(TipLeaf->GetComponentLocation(), WhipTime >= Wind && Lassos.IsEmpty(), bShadow);
	}
}

// ---------------------------------------------------------------- Mortar (Funkenmohn)

bool UVaelPlantArmComponent::IsMortar() const
{
	return Plant != nullptr && Plant->bMortar && !bChanging;
}

FVector UVaelPlantArmComponent::GetThrowTarget(float WithCharge) const
{
	const AVaelCharacter* Character = GetCharacter();
	FVector Aim = RootedAim(UVaelFormulaAbility::GetAimDirection(Character));
	Aim.Z = 0.0f;
	Aim = Aim.IsNearlyZero() ? Character->GetActorForwardVector() : Aim.GetSafeNormal();
	const FVector Flat = Character->GetActorLocation() + Aim * FMath::Lerp(Plant->MinThrow, Plant->MaxThrow, WithCharge);
	FHitResult Hit;
	if (VaelGround::TraceGround(GetWorld(), Flat + FVector(0.0f, 0.0f, 400.0f), Flat - FVector(0.0f, 0.0f, 800.0f), Hit, Character))
	{
		return Hit.ImpactPoint;
	}
	return Flat - FVector(0.0f, 0.0f, Character->GetSimpleCollisionHalfHeight());
}

void UVaelPlantArmComponent::UpdateMortarFiring(float DeltaTime)
{
	AVaelCharacter* Character = GetCharacter();
	const bool bShadow = IsShadowForm();
	ThrowCountdown = FMath::Max(0.0f, ThrowCountdown - DeltaTime);
	ThrowHold = FMath::Max(0.0f, ThrowHold - DeltaTime);

	// Held: the arm stretches out and up, then the longer it is held the further it draws back and the further it will throw
	const bool bHeld = IsFiring() && Grow >= 1.0f && !Character->IsDowned() && !IsReloading();
	if (bHeld)
	{
		if (!bCharging)
		{
			bCharging = true;
			Charge = 0.0f;
			FireTime = 0.0f;
		}
		FireTime += DeltaTime;
		if (Stance > 0.6f)
		{
			Charge = FMath::Min(1.0f, Charge + DeltaTime / FMath::Max(Plant->ChargeTime, 0.1f));
		}
	}
	else if (bCharging)
	{
		// Let go: the throw leaves as soon as the arm is up (at once after a long hold, a moment later after a tap)
		bCharging = false;
		bThrowQueued = !Character->IsDowned();
		QueuedCharge = Charge;
	}

	if (bThrowQueued && Stance >= 0.6f && ThrowCountdown <= 0.0f && !Character->IsDodging())
	{
		bThrowQueued = false;
		ThrowNow(QueuedCharge);
		Charge = 0.0f;
	}

	// The arm springs forward when it throws and draws back slowly while charging
	MortarDraw = FMath::FInterpTo(MortarDraw, bCharging ? Charge * UVaelFloromantSettings::Get()->MortarDrawBack : 0.0f, DeltaTime, bCharging ? 8.0f : 22.0f);

	// The bud glows hotter the more it is charged, and flares open when it throws
	const float Heat = 0.12f + 0.7f * (bCharging ? Charge : 0.0f) + BudOpen;
	ArmMaterial->SetScalarParameterValue(TipFlashParameter, Heat * 0.1f);
	if (BudCapsuleMaterial != nullptr)
	{
		BudCapsuleMaterial->SetScalarParameterValue(GrowParameter, Grow);
		BudCapsuleMaterial->SetScalarParameterValue(ShadowParameter, Plant->GetShadowTint(bShadow));
		BudCapsuleMaterial->SetScalarParameterValue(TipFlashParameter, Heat * 0.35f);
	}
	if (HeartLight != nullptr)
	{
		HeartLight->SetLightColor(bShadow ? Plant->SleepColor : Plant->EmberColor);
		HeartLight->SetIntensity(Grow * (0.8f + 4.0f * Heat) * Look()->HeartLightScale);
	}

	// A ring of embers on the ground shows where the capsule will land and how wide it bursts
	const bool bShowRing = bCharging && Stance > 0.6f && !AVaelSafeZone::IsSafe(GetWorld(), Character->GetActorLocation());
	if (bShowRing)
	{
		const FVector Target = GetThrowTarget(Charge);
		const float Giant = UVaelFireLimbComponent::ChoiceOf(Character, Plant) == 2 ? UVaelFloromantSettings::Get()->GiantCapsuleScale : 1.0f;
		const float Radius = FMath::Lerp(Plant->CapsuleBurstRadius, Plant->MaxCapsuleBurstRadius, Charge) * Giant;
		const float DotSize = UVaelFloromantSettings::Get()->MortarRingDotSize;
		const float Spin = GetWorld()->GetTimeSeconds() * 0.6f;
		const FLinearColor Color = bShadow ? Plant->SleepColor : Plant->EmberColor;
		for (int32 Index = 0; Index < TargetDots.Num(); ++Index)
		{
			const float Angle = 2.0f * UE_PI * Index / TargetDots.Num() + Spin;
			UStaticMeshComponent* Dot = TargetDots[Index];
			Dot->SetWorldLocation(Target + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 4.0f));
			Dot->SetWorldScale3D(FVector(DotSize / 100.0f, DotSize / 100.0f, DotSize / 250.0f));
			if (UMaterialInstanceDynamic* DotMaterial = Cast<UMaterialInstanceDynamic>(Dot->GetMaterial(0)))
			{
				DotMaterial->SetVectorParameterValue(VaelEffects::LookColorParameter, Color);
			}
			Dot->SetVisibility(true);
		}
	}
	else
	{
		for (UStaticMeshComponent* Dot : TargetDots)
		{
			Dot->SetVisibility(false);
		}
	}
}

bool UVaelPlantArmComponent::ThrowNow(float WithCharge)
{
	AVaelCharacter* Character = GetCharacter();

	// Nothing is thrown in the camp, like the spells of the mage
	if (AVaelSafeZone::IsSafe(GetWorld(), Character->GetActorLocation()) || BarShots < 1.0f)
	{
		return false;
	}
	const float Cost = ShotSaft() + Plant->ChargeSaftCost * WithCharge;
	if (Character->GetMana() < Cost)
	{
		UVaelCombatTextSubsystem::PostPickup(Character, NSLOCTEXT("VaelFloromant", "NoSaft", "Zu wenig Saft"), FLinearColor(FColor(158, 143, 125)));
		return false;
	}
	Character->GetAbilitySystemComponent()->SetNumericAttributeBase(UVaelAttributeSet::GetManaAttribute(), Character->GetMana() - Cost);
	BarShots -= 1.0f;
	LastShotTime = GetWorld()->GetTimeSeconds();
	ThrowCountdown = Plant->ThrowInterval * (UVaelFireLimbComponent::ChoiceOf(Character, Plant) == 2 ? UVaelFloromantSettings::Get()->GiantCapsulePause : 1.0f);
	ThrowHold = 0.35f;
	BudOpen = 1.0f;

	// Out of the opening bud to where the ring lay; rooted in the earth it hits harder and breaks into several in the air
	const UVaelFloromantComponent* Floromant = Character->GetFloromant();
	const float Power = Floromant != nullptr ? Floromant->GetPlantPower(Plant) : 1.0f;
	const int32 Split = Floromant != nullptr && Floromant->IsRooted() ? Plant->RootedSplit : 0;
	VaelSymbiosis::ThrowCapsule(Character, Plant, BarrelMuzzle, GetThrowTarget(WithCharge), WithCharge, Power, IsShadowForm(), Split);

	// Petals and sparks fly off the bud as it bursts open
	FVaelDebris Burst;
	Burst.Count = 10;
	Burst.Spread = 50.0f;
	Burst.Speed = 160.0f;
	Burst.Lift = 120.0f;
	Burst.Gravity = 300.0f;
	Burst.Lifetime = 0.5f;
	Burst.MinSize = 2.0f;
	Burst.MaxSize = 4.0f;
	Burst.Color = IsShadowForm() ? Plant->SleepColor : Plant->EmberColor;
	Burst.Glow = 6.0f;
	Burst.bLandOnGround = false;
	AVaelDebrisBurst::Spawn(this, BarrelMuzzle, Burst);
	return true;
}

// ---------------------------------------------------------------- Keimpelz

void UVaelPlantArmComponent::UpdatePad(const FVector& Elbow, const FVector& Wrist, const FVector& Out)
{
	if (KeimpelzPad == nullptr)
	{
		return;
	}

	// The fuller the pelt, the bigger the pad; while the stalks draw it in it shrinks and swells back
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const AVaelCharacter* Character = GetCharacter();
	const float Fill = Character->GetFloromant() != nullptr ? Character->GetFloromant()->GetKeimpelzFraction() : 1.0f;
	const float Progress = IsReloading() ? 1.0f - ReloadTimeLeft / ReloadDuration : 0.0f;
	const float Draw = 1.0f - 0.45f * FMath::Sin(Progress * UE_PI);

	// The moss is a flat clump: its widest side gives the size
	const float MeshHeight = FMath::Max(KeimpelzPad->GetStaticMesh()->GetBoundingBox().GetSize().GetMax(), 1.0f);
	const float Scale = Settings->KeimpelzPadSize / MeshHeight * FMath::Lerp(0.3f, 1.0f, Fill) * Grow * Draw;

	// A flat mat of moss lying on the forearm, not a clump (Boris 2026-11-19)
	const FVector Place = FMath::Lerp(Elbow, Wrist, 0.55f) + Out * Plant->WrapRadius * 0.45f;
	KeimpelzPad->SetRelativeLocationAndRotation(Place, FRotationMatrix::MakeFromZX(Out, Wrist - Elbow).Rotator());
	KeimpelzPad->SetRelativeScale3D(FVector(Scale * 1.1f, Scale * 0.75f, Scale * 0.3f));
	KeimpelzPad->SetVisibility(Scale > 0.01f);
}

void UVaelPlantArmComponent::UpdatePelt()
{
	const USkeletalMeshComponent* Body = GetBody();
	const AVaelCharacter* Character = GetCharacter();
	if (Body == nullptr || PeltPatches.IsEmpty() || Character == nullptr)
	{
		return;
	}
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const float Fill = Character->GetFloromant() != nullptr ? Character->GetFloromant()->GetKeimpelzFraction() : 1.0f;
	auto At = [Body](const TCHAR* Name) { return Body->GetSocketTransform(FName(Name), RTS_Component).GetLocation(); };

	// The way of the pelt in the space of the body (it faces +Y, up is +Z): from the round of the shoulder over the top of the
	// shoulder to the neck, then down the back beside the spine; each stop with the way the skin faces there
	const FVector Upper = BoneLocation(TEXT("upperarm"));
	const FVector Clavicle = BoneLocation(TEXT("clavicle"));
	const FVector Neck = At(TEXT("neck_01"));
	const float Out = FMath::Sign(Upper.X - Neck.X);
	const FVector Chest = At(TEXT("spine_05"));
	const FVector Middle = At(TEXT("spine_03"));
	const FVector Stops[] = {
		Upper + FVector(Out * 7.0f, -1.0f, 9.0f),
		FMath::Lerp(Upper, Clavicle, 0.5f) + FVector(Out * 2.0f, -4.0f, 12.0f),
		Clavicle + FVector(0.0f, -1.0f, 6.0f),
		// Down the back it lies close on the skin, under her hair (Boris 2026-11-19)
		Chest + FVector(Out * 10.0f, -8.0f, 2.0f),
		FMath::Lerp(Chest, Middle, 0.5f) + FVector(Out * 9.0f, -9.0f, 0.0f),
		Middle + FVector(Out * 6.0f, -9.0f, 0.0f) };
	const FVector Faces[] = {
		FVector(Out * 0.6f, -0.1f, 0.8f), FVector(Out * 0.2f, -0.3f, 0.95f), FVector(0.0f, -0.6f, 0.8f),
		FVector(Out * 0.2f, -0.95f, 0.25f), FVector(Out * 0.15f, -1.0f, 0.0f), FVector(Out * 0.1f, -1.0f, -0.1f) };
	constexpr int32 StopCount = UE_ARRAY_COUNT(Stops);

	const float MeshSize = FMath::Max(PeltPatches[0]->GetStaticMesh()->GetBoundingBox().GetSize().GetMax(), 1.0f);
	for (int32 Index = 0; Index < PeltPatches.Num(); ++Index)
	{
		UStaticMeshComponent* Patch = PeltPatches[Index];
		const FVector4& Shape = PeltShapes[Index];
		// The pelt spreads from the shoulder down the back as it fills: each patch grows in its turn
		const float Grown = FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp((Fill * 1.15f - float(Shape.X)) / 0.15f, 0.0f, 1.0f)) * Grow;
		Patch->SetVisibility(Grown > 0.02f);
		if (Grown <= 0.02f)
		{
			continue;
		}
		const float Along = float(Shape.X) * (StopCount - 1);
		const int32 Stop = FMath::Min(FMath::FloorToInt(Along), StopCount - 2);
		const float Blend = Along - Stop;
		const FVector Face = FMath::Lerp(Faces[Stop], Faces[Stop + 1], Blend).GetSafeNormal();
		// Sideways across the way, so the patches overlap into a mat rather than a line
		const FVector Across = FVector::CrossProduct(Face, (Stops[Stop + 1] - Stops[Stop]).GetSafeNormal()).GetSafeNormal();
		const FVector Place = FMath::Lerp(Stops[Stop], Stops[Stop + 1], Blend) + Across * float(Shape.Y) * 7.5f;
		const FRotator Turn = FRotationMatrix::MakeFromZX(Face, Across).Rotator();
		Patch->SetRelativeLocationAndRotation(Place, (FQuat(Turn) * FQuat(FVector::UpVector, FMath::DegreesToRadians(float(Shape.Z)))).Rotator());
		// Small and flat, the size of a palm: many of them make the pelt
		const float Size = Settings->KeimpelzPadSize * 0.7f * float(Shape.W) / MeshSize * Grown;
		Patch->SetRelativeScale3D(FVector(Size * 1.15f, Size, Size * 0.2f));
	}
}

// ---------------------------------------------------------------- Ammunition stalks (Windhalm)

void UVaelPlantArmComponent::UpdateAmmoStalks(const FVector& Shoulder, const FVector& Elbow, const FVector& Wrist)
{
	const int32 Count = AmmoStalks.Num();
	if (Count == 0)
	{
		return;
	}
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	// As many stalks as the bar holds shots; the missing ones are those nearest the hand: firing strips the arm from the wrist
	// up, the reload grows them back from the elbow down
	const int32 Visible = Grow > 0.5f ? FMath::RoundToInt(GetBarFraction() * Count) : 0;
	// The ammunition stalks are the whole overgrowth of the arm: the fixed wild stalks give way to them, and the stalks wound
	// round the forearm go with the last shot, so an empty arm shows only the Keimpelz
	for (USplineMeshComponent* Wild : WildStalks)
	{
		Wild->SetVisibility(false);
	}
	for (USplineMeshComponent* Wrap : WrapStalks)
	{
		Wrap->SetVisibility(Visible > 0);
	}

	const FVector LowerAxis = (Elbow - Wrist).GetSafeNormal();
	const FVector UpperAxis = (Shoulder - Elbow).GetSafeNormal();
	const float Radius = Plant->WrapRadius;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Target = Index >= Count - Visible ? 1.0f : 0.0f;
		// a fired stalk withers fast, a new one grows in a moment
		AmmoShown[Index] = FMath::FInterpTo(AmmoShown[Index], Target, StalkDelta, Target > AmmoShown[Index] ? 5.0f : 16.0f);
		USplineMeshComponent* Stalk = AmmoStalks[Index];
		const float Shown = AmmoShown[Index];
		Stalk->SetVisibility(Shown > 0.02f);
		if (Shown <= 0.02f)
		{
			continue;
		}

		// Where on the arm: the forearm takes the first 45 %, the upper arm up to the shoulder the rest
		const FVector4& Shape = AmmoShapes[Index];
		const bool bUpper = Shape.X >= 0.45f;
		const FVector Axis = bUpper ? UpperAxis : LowerAxis;
		const FVector Place = bUpper ? FMath::Lerp(Elbow, Shoulder, (Shape.X - 0.45f) / 0.55f * 1.02f)
			: FMath::Lerp(FMath::Lerp(Wrist, Elbow, 0.12f), Elbow, Shape.X / 0.45f);
		const FVector U = Across(Axis);
		const FVector V = FVector::CrossProduct(Axis, U);
		const FVector Out = U * FMath::Cos(Shape.Y) + V * FMath::Sin(Shape.Y);
		// They stand out and sweep back towards the shoulder like feathers, a little upwards
		const FVector Direction = (Out * 0.8f + Axis * (0.55f + Shape.W) + FVector::UpVector * 0.15f).GetSafeNormal();
		const float Length = Settings->AmmoStalkLength * Shape.Z * FMath::SmoothStep(0.0f, 1.0f, Shown);
		const FVector Start = Place + Out * Radius * 0.85f;
		Stalk->SetStartAndEnd(Start, Out * Length * 0.9f, Start + Direction * Length, Direction * Length * 1.1f, false);
		Stalk->SetStartScale(FVector2D(0.32f * Look()->ArmThickness * (0.6f + 0.4f * Shown)), false);
		Stalk->SetEndScale(FVector2D(0.2f * Look()->ArmThickness * (0.6f + 0.4f * Shown)), false);
		Stalk->SetStartRoll(Shape.Y, false);
		Stalk->SetEndRoll(Shape.Y + 0.8f, false);
		Stalk->UpdateMesh();
	}
}

// ---------------------------------------------------------------- Overgrowth

void UVaelPlantArmComponent::UpdateOvergrowth(const FVector& Shoulder, const FVector& Elbow, const FVector& Wrist)
{
	const bool bShown = Overgrowth > 0.0f;
	for (TArray<TObjectPtr<USplineMeshComponent>>* Stalks : { &ForearmVines, &UpperArmVines, &OvergrowthWild })
	{
		for (USplineMeshComponent* Stalk : *Stalks)
		{
			Stalk->SetVisibility(bShown);
		}
	}
	for (UStaticMeshComponent* Pad : OvergrowthPads)
	{
		Pad->SetVisibility(bShown);
	}
	if (!bShown || OvergrowthMaterialA == nullptr)
	{
		return;
	}

	// First the forearm is overrun, then the upper arm
	const bool bShadow = IsShadowForm();
	for (UMaterialInstanceDynamic* Material : { OvergrowthMaterialA.Get(), OvergrowthMaterialB.Get() })
	{
		const bool bUpper = Material == OvergrowthMaterialB;
		Material->SetScalarParameterValue(GrowParameter, FMath::Clamp(Overgrowth * 2.0f - (bUpper ? 1.0f : 0.0f), 0.0f, 1.0f));
		Material->SetScalarParameterValue(WindParameter, Look()->RestWind * 0.6f);
		ApplyForm(Material, bShadow);
	}

	const FVector LowerAxis = (Elbow - Wrist).GetSafeNormal();
	const FVector UpperAxis = (Shoulder - Elbow).GetSafeNormal();
	const float Radius = Plant->WrapRadius * 1.5f;
	const float Thickness = Look()->VineThickness;

	// A vine winds a third of a turn along one bone, from one joint to the next, a little beyond
	const auto Wind = [Radius, Thickness](USplineMeshComponent* Vine, const FVector& From, const FVector& To, const FVector& Axis, float Angle, float StartScale, float EndScale)
	{
		const FVector U = Across(Axis);
		const FVector V = FVector::CrossProduct(Axis, U);
		const float Turn = 0.35f * 2.0f * UE_PI;
		const FVector Out0 = U * FMath::Cos(Angle) + V * FMath::Sin(Angle);
		const FVector Out1 = U * FMath::Cos(Angle + Turn) + V * FMath::Sin(Angle + Turn);
		const FVector Around0 = -U * FMath::Sin(Angle) + V * FMath::Cos(Angle);
		const FVector Around1 = -U * FMath::Sin(Angle + Turn) + V * FMath::Cos(Angle + Turn);
		const float Length = FVector::Dist(From, To);
		const float Sideways = 4.0f * Radius * 0.35f * 2.0f;
		Vine->SetStartAndEnd(From + Out0 * Radius, Axis * Length + Around0 * Sideways, To + Out1 * Radius, Axis * Length + Around1 * Sideways, false);
		Vine->SetStartScale(FVector2D(StartScale * Thickness), false);
		Vine->SetEndScale(FVector2D(EndScale * Thickness), false);
		Vine->SetStartRoll(Angle, false);
		Vine->SetEndRoll(Angle + Turn, false);
		Vine->UpdateMesh();
	};

	for (int32 Index = 0; Index < ForearmVines.Num(); ++Index)
	{
		const float Angle = Index * 2.0f * UE_PI / ForearmVines.Num() + (bLeft ? 1.1f : 0.3f);
		Wind(ForearmVines[Index], Wrist - LowerAxis * 4.0f, Elbow + LowerAxis * 3.0f, LowerAxis, Angle, 1.3f, 1.0f);
		Wind(UpperArmVines[Index], Elbow - UpperAxis * 3.0f, FMath::Lerp(Elbow, Shoulder, 1.08f), UpperAxis, Angle + 0.35f * 2.0f * UE_PI, 1.1f, 0.7f);
	}

	// Wild stalks out of the upper arm and the shoulder, sticking out and back like heavy armament
	const FVector U = Across(UpperAxis);
	const FVector V = FVector::CrossProduct(UpperAxis, U);
	for (int32 Index = 0; Index < OvergrowthWild.Num(); ++Index)
	{
		const FVector& Shape = OvergrowthShapes[Index];
		const FVector Out = U * FMath::Cos(Shape.Y) + V * FMath::Sin(Shape.Y);
		const FVector Start = FMath::Lerp(Elbow, Shoulder, 0.3f + 0.75f * Shape.X) + Out * Radius;
		const FVector Direction = (Out * 0.8f + UpperAxis * 0.5f).GetSafeNormal();
		const float Length = Plant->OvergrowthWildLength * Shape.Z;

		USplineMeshComponent* Stalk = OvergrowthWild[Index];
		Stalk->SetStartAndEnd(Start, Out * Length, Start + Direction * Length, Direction * Length * 1.3f, false);
		Stalk->SetStartScale(FVector2D(0.6f * Look()->ArmThickness), false);
		Stalk->SetEndScale(FVector2D(0.4f * Look()->ArmThickness), false);
		Stalk->SetStartRoll(Shape.Y, false);
		Stalk->SetEndRoll(Shape.Y + 1.5f, false);
		Stalk->UpdateMesh();
	}

	// More Keimpelz: over the elbow, on the upper arm and on the shoulder, sized by the pelt
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const float Fill = GetCharacter()->GetFloromant() != nullptr ? GetCharacter()->GetFloromant()->GetKeimpelzFraction() : 1.0f;
	const FVector Top = (FVector::UpVector - UpperAxis * FVector::DotProduct(FVector::UpVector, UpperAxis)).GetSafeNormal();
	const FVector Places[] = { Elbow, FMath::Lerp(Elbow, Shoulder, 0.55f), Shoulder };
	const float Sizes[] = { 0.8f, 0.9f, 0.9f };
	for (int32 Index = 0; Index < OvergrowthPads.Num(); ++Index)
	{
		UStaticMeshComponent* Pad = OvergrowthPads[Index];
		const float MeshSize = FMath::Max(Pad->GetStaticMesh()->GetBoundingBox().GetSize().GetMax(), 1.0f);
		const float Appear = FMath::Clamp(Overgrowth * 3.0f - Index * 0.6f, 0.0f, 1.0f);
		const float Scale = Settings->KeimpelzPadSize * Sizes[Index] / MeshSize * FMath::Lerp(0.3f, 1.0f, Fill) * Appear;
		const FVector Out = (Top.IsNearlyZero() ? U : Top);
		Pad->SetRelativeLocationAndRotation(Places[Index] + Out * Radius * 0.8f, FRotationMatrix::MakeFromZX(Out, UpperAxis).Rotator());
		Pad->SetRelativeScale3D(FVector(Scale * 1.2f, Scale * 0.8f, Scale * 0.3f));
	}
}

// ---------------------------------------------------------------- Funnel leaves and pump (Taublatt)

float UVaelPlantArmComponent::GetPumpPosition() const
{
	const float Wave = (GetWorld()->GetTimeSeconds() - PumpStartTime) / FMath::Max(Plant->PumpWaveTime, 0.05f);
	if (Wave < 0.0f || (!bPumpLoop && Wave > 1.3f))
	{
		return -10.0f;
	}
	// It runs from a little before the shoulder to a little past the barrel
	return (bPumpLoop ? FMath::Frac(Wave) : Wave) * 1.3f - 0.1f;
}

float UVaelPlantArmComponent::GetPumpSwell(float Share) const
{
	const float Distance = (Share - GetPumpPosition()) / 0.13f;
	return Plant->PumpSwell * FMath::Exp(-Distance * Distance);
}

void UVaelPlantArmComponent::PlantAway(float Seconds)
{
	RegrowPlant = bChanging ? NextPlant.Get() : Plant.Get();
	RegrowDuration = FMath::Max(Seconds, 0.01f);
	RegrowTimeLeft = RegrowDuration;
	SetFiring(false);
	SetPlant(nullptr);
}

FVector UVaelPlantArmComponent::GetHandLocation() const
{
	const USkeletalMeshComponent* Body = GetBody();
	return Body != nullptr ? Body->GetSocketLocation(Bone(TEXT("hand"))) : FVector::ZeroVector;
}

// ---------------------------------------------------------------- Vine arm (Rußrose)

void UVaelPlantArmComponent::BuildVineArm()
{
	USkeletalMeshComponent* Body = GetBody();
	UMaterialInterface* BaseMaterial = VaelAssets::LoadOptional(Look()->Material);
	ArmMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	ArmMaterial->SetScalarParameterValue(PhaseParameter, bLeft ? 1.3f : 0.0f);

	// The arm of the body goes; the vines take its place from the shoulder
	Body->HideBoneByName(Bone(TEXT("upperarm")), EPhysBodyOp::PBO_None);
	bArmHidden = true;

	UStaticMesh* VineMesh = nullptr;
	for (const TArray<TSoftObjectPtr<UStaticMesh>>* List : { &Look()->VineMeshes, &Look()->ArmMeshes, &Look()->FingerMeshes })
	{
		for (const TSoftObjectPtr<UStaticMesh>& Mesh : *List)
		{
			VineMesh = VineMesh != nullptr ? VineMesh : VaelAssets::LoadOptional(Mesh);
		}
	}
	FRandomStream Random(GetOwner()->GetUniqueID() * 3 + (bLeft ? 1 : 0));
	for (int32 Index = 0; Index < Look()->ArmVineCount; ++Index)
	{
		ArmVineShapes.Add(FVector(Index * 2.0f * UE_PI / Look()->ArmVineCount + Random.FRandRange(-0.15f, 0.15f), Random.FRandRange(0.0f, 2.0f * UE_PI), Random.FRandRange(0.85f, 1.15f)));
		for (int32 Segment = 0; Segment < VineArmSegments; ++Segment)
		{
			ArmVines.Add(MakeStalk(VineMesh, ArmMaterial));
		}
	}

	// The rose on the shoulder with its glowing heart
	if (UStaticMesh* RoseMesh = VaelAssets::LoadOptional(Look()->ShoulderMesh))
	{
		ShoulderRose = NewObject<UStaticMeshComponent>(GetOwner());
		ShoulderRose->SetMobility(EComponentMobility::Movable);
		ShoulderRose->SetStaticMesh(RoseMesh);
		ShoulderRose->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ShoulderRose->SetCanEverAffectNavigation(false);
		ShoulderRose->SetupAttachment(Body);
		ShoulderRose->RegisterComponent();
		ShoulderMaterial = ShoulderRose->CreateAndSetMaterialInstanceDynamic(0);
	}
	HeartLight = NewObject<UPointLightComponent>(GetOwner());
	HeartLight->SetupAttachment(Body);
	HeartLight->SetMobility(EComponentMobility::Movable);
	HeartLight->SetIntensityUnits(ELightUnits::Candelas);
	HeartLight->SetIntensity(0.0f);
	HeartLight->SetAttenuationRadius(260.0f);
	HeartLight->SetCastShadows(false);
	HeartLight->RegisterComponent();

	// Beats of light (or blood) running along a holding vine
	UMaterialInterface* Core = VaelAssets::LoadOptional(UVaelMagicSettings::Get()->ElementOrbCoreMaterial);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		UStaticMeshComponent* Pulse = NewObject<UStaticMeshComponent>(GetOwner());
		Pulse->SetMobility(EComponentMobility::Movable);
		Pulse->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		Pulse->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Pulse->SetCastShadow(false);
		Pulse->SetupAttachment(Body);
		Pulse->RegisterComponent();
		Pulse->SetVisibility(false);
		if (Core != nullptr)
		{
			Pulse->SetMaterial(0, UMaterialInstanceDynamic::Create(Core, this));
		}
		TetherPulses.Add(Pulse);
	}

	RoseGrow = 1.0f;
	RoseAway = -1.0f;
	Tether = 0.0f;
	TetherTarget = nullptr;

	// The bar still counts for crossing with another plant
	BarShots = Plant->BarSize;
}

bool UVaelPlantArmComponent::IsRoseReady() const
{
	return Plant != nullptr && Plant->bVineArm && Grow >= 1.0f && RoseGrow >= 1.0f && RoseAway < 0.0f && ShoulderRose != nullptr;
}

void UVaelPlantArmComponent::SendRoseTo(const FVector& WorldPoint)
{
	RoseAwayPoint = WorldPoint;
	RoseAway = 0.0f;
}

FVector UVaelPlantArmComponent::GetRoseLocation() const
{
	const USkeletalMeshComponent* Body = GetBody();
	return Body != nullptr ? Body->GetComponentTransform().TransformPosition(RoseLocation) : FVector::ZeroVector;
}

void UVaelPlantArmComponent::UpdateVineArm(float DeltaTime)
{
	USkeletalMeshComponent* Body = GetBody();
	AVaelCharacter* Character = GetCharacter();
	const FTransform BodyTransform = Body->GetComponentTransform();
	const float Time = GetWorld()->GetTimeSeconds();
	const bool bShadow = IsShadowForm();

	// --- Holding: the vines reach for the most hurt ally (herself without one), or as Blutrose for an enemy
	const bool bHolding = IsFiring() && Grow >= 1.0f && !Character->IsDowned()
		&& !AVaelSafeZone::IsSafe(GetWorld(), Character->GetActorLocation()) && Character->GetMana() >= Plant->VineSaftPerSecond * DeltaTime;
	RetargetCountdown -= DeltaTime;
	if (!bHolding)
	{
		TetherTarget = nullptr;
	}
	else if (RetargetCountdown <= 0.0f || !TetherTarget.IsValid())
	{
		RetargetCountdown = 0.3f;
		FVector Aim = RootedAim(UVaelFormulaAbility::GetAimDirection(Character));
		if (bShadow)
		{
			TetherTarget = VaelSymbiosis::FindTarget(Character, Character->GetActorLocation(), Plant->TetherRange);
		}
		else
		{
			AVaelCharacter* Ally = VaelRoseCare::FindHurtAlly(Character, Character->GetActorLocation(), Plant->TetherRange, false, false, Aim);
			TetherTarget = Ally != nullptr ? static_cast<AActor*>(Ally) : static_cast<AActor*>(Character);
		}
	}
	AActor* Held = TetherTarget.Get();
	const bool bReachOut = Held != nullptr && Held != Character;
	Tether = FMath::FInterpConstantTo(Tether, bReachOut ? 1.0f : 0.0f, DeltaTime, bReachOut ? 6.0f : 4.0f);

	if (bHolding && Held != nullptr)
	{
		Character->GetAbilitySystemComponent()->ApplyModToAttribute(UVaelAttributeSet::GetManaAttribute(), EGameplayModOp::Additive, -Plant->VineSaftPerSecond * DeltaTime);
		const float Power = Character->GetFloromant() != nullptr ? Character->GetFloromant()->GetPlantPower(Plant) : 1.0f;
		CareGathered += (bShadow ? Plant->DrainPerSecond : Plant->HealPerSecond * (Held == Character ? Plant->SelfHealShare : 1.0f)) * Power * DeltaTime;
		CareCountdown -= DeltaTime;
		if (CareCountdown <= 0.0f && (Held == Character || Tether > 0.8f))
		{
			CareCountdown = 0.25f;
			if (bShadow)
			{
				FVaelSpellHit Drain;
				Drain.Damage = CareGathered;
				Drain.Element = EVaelElement::Earth;
				UVaelCombatStatics::ApplySpellHit(Character, Held, Drain, FVector::ZeroVector);
				VaelRoseCare::HealFromPlant(Character, Character, CareGathered * Plant->DrainHealShare);
			}
			else
			{
				VaelRoseCare::HealFromPlant(Character, Held, CareGathered);
			}
			CareGathered = 0.0f;
		}
	}
	else
	{
		CareGathered = 0.0f;
	}

	// --- The vines: they hang from the shoulder along where the arm would be, each whipping in its own time
	const FVector Shoulder = BoneLocation(TEXT("upperarm"));
	const FVector Elbow = BoneLocation(TEXT("lowerarm"));
	const FVector Wrist = BoneLocation(TEXT("hand"));
	const FVector ArmAxis = (Wrist - Shoulder).GetSafeNormal();
	const FVector U = Across(ArmAxis);
	const FVector V = FVector::CrossProduct(ArmAxis, U);
	const FVector HeldPoint = Held != nullptr ? BodyTransform.InverseTransformPosition(Held->GetActorLocation() + FVector(0.0f, 0.0f, 20.0f)) : Wrist;
	const FVector Up = BodyTransform.InverseTransformVectorNoScale(FVector::UpVector);
	const float Shown = FMath::Clamp(Grow, 0.0f, 1.0f);

	// The vines braid round each other like the strands of a rope, so together they make one thick arm (Boris 2026-10-26);
	// the bundle sways as a whole, only towards the end the strands come apart and whip on their own
	const int32 NumVines = ArmVineShapes.Num();
	FVector TetherCurve[3] = { Shoulder, Shoulder, Shoulder };
	for (int32 Index = 0; Index < NumVines; ++Index)
	{
		const FVector& Shape = ArmVineShapes[Index];
		const float Length = Look()->ArmVineLength * Shape.Z * Shown;
		const FVector Reach = Shoulder + ArmAxis * Length;
		const FVector Sway = (U * FMath::Sin(Time * 1.7f) + V * FMath::Cos(Time * 1.3f)) * 6.0f;
		const bool bHolds = Index < Plant->TetherVines && Tether > 0.0f;

		// Where a holding vine goes: an arc from the shoulder to who it holds
		const FVector To = HeldPoint + (U * FMath::Cos(Shape.X) + V * FMath::Sin(Shape.X)) * 8.0f;
		const FVector Arc = (Shoulder + To) * 0.5f + Up * (40.0f + 10.0f * Index) + U * 10.0f * FMath::Sin(Time * 6.0f + Index);
		if (Index == 0)
		{
			TetherCurve[1] = Arc;
			TetherCurve[2] = To;
		}

		FVector Points[VineArmSegments + 1];
		for (int32 Point = 0; Point <= VineArmSegments; ++Point)
		{
			const float T = Point / static_cast<float>(VineArmSegments);

			// Along the arm, bent through the elbow; each strand winds round the middle line
			const FVector Along = FMath::Lerp(FMath::Lerp(Shoulder, Elbow, T), FMath::Lerp(Elbow, Reach, T), T);
			const float Angle = Shape.X + T * VineArmTwistTurns * 2.0f * UE_PI + Time * 0.5f;
			const FVector Around = U * FMath::Cos(Angle) + V * FMath::Sin(Angle);
			const float Radius = FMath::Lerp(5.5f, 3.5f, T) + 12.0f * FMath::Pow(T, 3.0f);
			const FVector Whip = (U * FMath::Cos(Shape.X + 1.6f) + V * FMath::Sin(Shape.X + 1.6f)) * 16.0f * FMath::Square(T) * FMath::Sin(Time * 4.0f + Shape.Y);
			FVector Here = Along + Around * Radius + Sway * T + Whip;

			// The holding vines shoot out to who they hold
			if (bHolds)
			{
				const FVector OnArc = FMath::Lerp(FMath::Lerp(Shoulder, Arc, T), FMath::Lerp(Arc, To, T), T) + Around * 3.0f * (1.0f - T);
				Here = FMath::Lerp(Here, OnArc, Tether * FMath::SmoothStep(0.0f, 0.35f, T));
			}
			Points[Point] = Here;
		}

		for (int32 Segment = 0; Segment < VineArmSegments; ++Segment)
		{
			USplineMeshComponent* Piece = ArmVines.IsValidIndex(Index * VineArmSegments + Segment) ? ArmVines[Index * VineArmSegments + Segment].Get() : nullptr;
			if (Piece == nullptr)
			{
				continue;
			}
			const FVector& From = Points[Segment];
			const FVector& Next = Points[Segment + 1];
			const FVector StartTangent = (Next - Points[FMath::Max(Segment - 1, 0)]) * (Segment == 0 ? 1.0f : 0.5f);
			const FVector EndTangent = (Points[FMath::Min(Segment + 2, VineArmSegments)] - From) * (Segment + 1 == VineArmSegments ? 1.0f : 0.5f);
			Piece->SetStartAndEnd(From, StartTangent, Next, EndTangent, false);
			const float T0 = Segment / static_cast<float>(VineArmSegments);
			const float T1 = (Segment + 1) / static_cast<float>(VineArmSegments);
			Piece->SetStartScale(FVector2D(Look()->ArmVineThickness * FMath::Lerp(1.0f, 0.3f, T0)), false);
			Piece->SetEndScale(FVector2D(Look()->ArmVineThickness * FMath::Lerp(1.0f, 0.3f, T1)), false);
			Piece->SetStartRoll(Shape.Y + T0 * 4.0f, false);
			Piece->SetEndRoll(Shape.Y + T1 * 4.0f, false);
			Piece->UpdateMesh();
		}
	}
	ArmMaterial->SetScalarParameterValue(GrowParameter, Shown);
	ArmMaterial->SetScalarParameterValue(WindParameter, Look()->RestWind);
	ApplyForm(ArmMaterial, bShadow);
	ApplyForm(ShoulderMaterial, bShadow);

	// --- The rose stands nearly upright against the shoulder, its foot grown into it, its face turned out to the side
	// (Boris 2026-10-26: it must touch the shoulder, not float above it); it wanders off for the heart shot and grows back
	const FVector Chest = BoneLocation(TEXT("spine_03"));
	FVector Outward = (Shoulder - Chest) * FVector(1.0f, 0.0f, 0.0f);
	Outward = Outward.IsNearlyZero() ? U : Outward.GetSafeNormal();
	const FVector Home = Shoulder + Up * 3.0f + Outward * 1.5f;
	FVector Place = Home;
	float RoseScale = Look()->ShoulderRoseSize / 10.0f * Shown * FMath::SmoothStep(0.0f, 1.0f, RoseGrow);
	if (RoseAway >= 0.0f)
	{
		RoseAway += DeltaTime / 0.35f;
		Place = FMath::Lerp(Home, BodyTransform.InverseTransformPosition(RoseAwayPoint), FMath::SmoothStep(0.0f, 1.0f, FMath::Min(RoseAway, 1.0f)));
		if (RoseAway >= 1.0f)
		{
			RoseAway = -1.0f;
			RoseGrow = 0.0f;
		}
	}
	else if (RoseGrow < 1.0f)
	{
		RoseGrow = FMath::Min(1.0f, RoseGrow + DeltaTime / FMath::Max(Plant->RoseRegrowTime, 0.1f));
	}
	if (RoseAway >= 0.0f)
	{
		RoseScale = Look()->ShoulderRoseSize / 10.0f;
	}
	RoseLocation = Place;
	if (ShoulderRose != nullptr)
	{
		const FVector Facing = (Outward * 0.85f + Up * 0.35f + BodyTransform.InverseTransformVectorNoScale(Character->GetActorForwardVector()) * 0.15f).GetSafeNormal();
		ShoulderRose->SetRelativeLocationAndRotation(Place, FRotationMatrix::MakeFromZX(Facing, Up).Rotator());
		ShoulderRose->SetRelativeScale3D(FVector(FMath::Max(RoseScale, 0.001f)));
		ShoulderRose->SetVisibility(RoseScale > 0.01f);
	}

	// The heart glows, beating harder while it heals
	const FLinearColor Glow = bShadow ? Plant->BloodColor : Plant->HeartColor;
	const float Beat = 1.0f + (bHolding ? 0.8f : 0.2f) * FMath::Square(FMath::Sin(Time * (bHolding ? 7.0f : 2.5f)));
	HeartLight->SetRelativeLocation(Place + Outward * 12.0f);
	HeartLight->SetLightColor(Glow);
	// Blutrose a little dimmer (Boris 2026-11-06): red light floods more than green
	HeartLight->SetIntensity((bShadow ? 2.2f : 3.5f) * Beat * RoseScale / FMath::Max(Look()->ShoulderRoseSize / 10.0f, 0.01f) * Look()->HeartLightScale);

	// Beats run along the first holding vine: to the ally, or from the enemy back to her
	const bool bShowPulses = Tether > 0.9f;
	for (int32 Index = 0; Index < TetherPulses.Num(); ++Index)
	{
		UStaticMeshComponent* Pulse = TetherPulses[Index];
		Pulse->SetVisibility(bShowPulses);
		if (!bShowPulses)
		{
			continue;
		}
		float Along = FMath::Fmod(Time * 1.4f + Index / static_cast<float>(TetherPulses.Num()), 1.0f);
		Along = bShadow ? 1.0f - Along : Along;
		const FVector Point = FMath::Lerp(FMath::Lerp(TetherCurve[0], TetherCurve[1], Along), FMath::Lerp(TetherCurve[1], TetherCurve[2], Along), Along);
		Pulse->SetRelativeLocation(Point);
		Pulse->SetRelativeScale3D(FVector(FMath::Lerp(0.05f, 0.09f, FMath::Clamp(Look()->HeartLightScale, 0.0f, 1.0f)) * (1.0f + 0.3f * FMath::Sin(Time * 12.0f + Index))));
		if (UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Pulse->GetMaterial(0)))
		{
			Material->SetVectorParameterValue(TEXT("Color"), Glow);
			Material->SetScalarParameterValue(TEXT("Glow"), FMath::Max(10.0f * Look()->HeartLightScale, 0.8f));
		}
	}
}

bool UVaelPlantArmComponent::HasRose() const
{
	return Plant != nullptr && !Look()->PetalMesh.IsNull();
}

FVector UVaelPlantArmComponent::UpdateRose(const FVector& Base, const FVector& Axis)
{
	const FVector U = Across(Axis);
	const FVector V = FVector::CrossProduct(Axis, U);
	const float Time = GetWorld()->GetTimeSeconds();
	const float Hole = Look()->RoseHoleRadius;

	for (int32 Index = 0; Index < Petals.Num(); ++Index)
	{
		const FVector& Shape = PetalShapes[Index];
		const bool bInner = Shape.X < 0.5f;
		const float Size = Look()->PetalSize * (bInner ? 0.72f : 1.0f) * Shape.Z;

		// Open they lean out like a blossom and breathe a little; shut they lean in, the inner ring around the hole, the outer
		// ring wrapped over it, all of them twisted a little round the axis like the petals of a rose
		const float Open = FMath::DegreesToRadians(Look()->RoseOpenAngle * (bInner ? 0.75f : 1.0f) + 3.0f * FMath::Sin(Time * 1.7f + Index) + 35.0f * VeilFlare);
		const float Shut = -FMath::DegreesToRadians(Look()->RoseClosedAngle * (bInner ? 1.25f : 0.7f));
		const float Lean = FMath::Lerp(Open, Shut, Barrel);
		const FVector Out = U * FMath::Cos(Shape.Y) + V * FMath::Sin(Shape.Y);
		const FVector Round = FVector::CrossProduct(Axis, Out);

		// The foot stands far enough out that the tips of the shut inner ring leave the hole open
		const float FootRadius = bInner ? Hole + Size * FMath::Sin(-Shut) * 0.9f : Hole + Size * 0.45f;
		const FVector Foot = Base + Out * FootRadius * FMath::Lerp(0.6f, 1.0f, Barrel) - Axis * (bInner ? 0.0f : 1.5f);
		const FVector Up = (Axis * FMath::Cos(Lean) + Out * FMath::Sin(Lean) + Round * 0.18f * Barrel).GetSafeNormal();
		const FVector Outside = (Out - Up * FVector::DotProduct(Out, Up)).GetSafeNormal();

		// The pump wave swells the petals as it reaches the hand
		const float Swell = 1.0f + GetPumpSwell(1.0f + 0.03f * Shape.X) * Barrel;
		Petals[Index]->SetRelativeLocationAndRotation(Foot, FRotationMatrix::MakeFromXZ(Outside, Up).Rotator());
		Petals[Index]->SetRelativeScale3D(FVector(Size / 10.0f * Grow * Swell));
	}

	// The shots leave through the hole at the front of the rose
	return Base + Axis * Look()->PetalSize * 0.85f;
}

void UVaelPlantArmComponent::StartPump(bool bLoop)
{
	PumpStartTime = GetWorld()->GetTimeSeconds();
	bPumpLoop = bLoop;
}

void UVaelPlantArmComponent::UpdateLeaves(const FVector& Shoulder, const FVector& Elbow, const FVector& Wrist)
{
	if (Leaves.IsEmpty())
	{
		return;
	}

	// The way from the shoulder to the hand: the upper arm takes the first part, the forearm the rest
	const float Upper = FVector::Dist(Shoulder, Elbow);
	const float Lower = FVector::Dist(Elbow, Wrist);
	const float UpperShare = Upper / FMath::Max(Upper + Lower, 1.0f);
	const float Open = FMath::DegreesToRadians(Look()->LeafOpenAngle) * (1.0f - Stance) + FMath::DegreesToRadians(8.0f) * Stance;
	const float Radius = Plant->WrapRadius * FMath::Lerp(1.3f, 0.75f, Stance);

	for (int32 Index = 0; Index < Leaves.Num(); ++Index)
	{
		const FVector& Shape = LeafShapes[Index];
		const bool bOnUpper = Shape.X < UpperShare;
		const FVector From = bOnUpper ? Shoulder : Elbow;
		const FVector To = bOnUpper ? Elbow : Wrist;
		const float Along = bOnUpper ? Shape.X / FMath::Max(UpperShare, 0.01f) : (Shape.X - UpperShare) / FMath::Max(1.0f - UpperShare, 0.01f);
		const FVector Axis = (To - From).GetSafeNormal();
		const FVector U = Across(Axis);
		const FVector V = FVector::CrossProduct(Axis, U);
		const FVector Out = U * FMath::Cos(Shape.Y) + V * FMath::Sin(Shape.Y);

		// The cup looks towards the hand: open at rest it stands off the arm, while aiming it lies flat against it
		const FVector Opening = (Axis * FMath::Cos(Open) + Out * FMath::Sin(Open)).GetSafeNormal();
		const float Swell = 1.0f + GetPumpSwell(Shape.X);
		const float Size = Look()->LeafSize / 10.0f * Shape.Z * Grow * Swell;

		UStaticMeshComponent* Leaf = Leaves[Index];
		Leaf->SetRelativeLocationAndRotation(FMath::Lerp(From, To, Along) + Out * Radius, FRotationMatrix::MakeFromZX(Opening, Out).Rotator());
		Leaf->SetRelativeScale3D(FVector(Size, Size, Size * FMath::Lerp(1.0f, 0.85f, Stance)));
		Leaf->SetVisibility(Size > 0.01f);
	}
}

// ---------------------------------------------------------------- Water: Tauperle and jet

void UVaelPlantArmComponent::StopJet()
{
	if (Jet != nullptr)
	{
		Jet->Stop();
		Jet = nullptr;
	}
	bPumpLoop = false;
}

void UVaelPlantArmComponent::UpdateWaterFiring(float DeltaTime)
{
	const float Now = GetWorld()->GetTimeSeconds();
	FireCountdown = FMath::Max(0.0f, FireCountdown - DeltaTime);
	AVaelCharacter* Character = GetCharacter();

	// What stops the water: no hand, a dodge, a reload, the camp
	const bool bBlocked = Grow < 1.0f || Character->IsDowned() || Character->IsDodging() || IsReloading() || AVaelSafeZone::IsSafe(GetWorld(), Character->GetActorLocation());
	if (bBlocked)
	{
		StopJet();
		PendingShotTime = -1.0f;
		HoldTime = 0.0f;
		return;
	}

	// The pumped Tauperle leaves the barrel when the wave arrives at the hand
	if (PendingShotTime >= 0.0f && Now >= PendingShotTime)
	{
		PendingShotTime = -1.0f;
		if (BarShots >= 1.0f && Character->GetMana() >= ShotSaft())
		{
			Character->GetAbilitySystemComponent()->SetNumericAttributeBase(UVaelAttributeSet::GetManaAttribute(), Character->GetMana() - ShotSaft());
			BarShots -= 1.0f;
			LastShotTime = Now;
			Shoot(-1);
		}
	}

	// Tap or hold, decided early and only one of them (Boris 2026-11-06: no shot and jet at once): a press let go within the
	// decision time pumps one Tauperle; held past it, it is the jet and nothing else
	const float Decide = Plant->JetHoldTime > 0.0f ? FMath::Min(Plant->JetHoldTime, 0.2f) : 0.0f;
	if (!IsFiring())
	{
		const bool bTapped = HoldTime > 0.0f && (Decide <= 0.0f || HoldTime < Decide) && !bPumpedThisPress;
		StopJet();
		HoldTime = 0.0f;
		bPumpedThisPress = false;
		if (!bTapped || FireCountdown > 0.0f || BarShots < 1.0f)
		{
			return;
		}
		if (Character->GetMana() < ShotSaft())
		{
			UVaelCombatTextSubsystem::PostPickup(Character, NSLOCTEXT("VaelFloromant", "NoSaft", "Zu wenig Saft"), FLinearColor(FColor(158, 143, 125)));
			return;
		}
		StartPump(false);
		PendingShotTime = Now + Plant->PumpWaveTime;
		FireCountdown = FMath::Max(Plant->FireInterval * GeneScale(EVaelGeneEffect::FireSpeed), Plant->PumpWaveTime);
		return;
	}
	HoldTime += DeltaTime;

	// Held past the decision: the jet, the pump going on and on; it costs bar and Saft every second, and sputters out when they are gone
	if (Decide <= 0.0f)
	{
		// a plant without a jet shoots at once on the press
		if (!bPumpedThisPress && FireCountdown <= 0.0f && BarShots >= 1.0f && Character->GetMana() >= ShotSaft())
		{
			bPumpedThisPress = true;
			StartPump(false);
			PendingShotTime = Now + Plant->PumpWaveTime;
			FireCountdown = FMath::Max(Plant->FireInterval * GeneScale(EVaelGeneEffect::FireSpeed), Plant->PumpWaveTime);
		}
		return;
	}
	if (HoldTime < Decide)
	{
		return;
	}
	bPumpedThisPress = true;
	const float BarCost = Plant->JetShotsPerSecond * DeltaTime;
	const float SaftCost = Plant->JetSaftPerSecond * DeltaTime;
	if (BarShots < BarCost || Character->GetMana() < SaftCost)
	{
		StopJet();
		return;
	}
	if (Jet == nullptr)
	{
		Jet = AVaelSapJet::StartJet(Character, Plant, BarrelMuzzle, BarrelDirection, IsShadowForm());
		StartPump(true);
	}
	if (Jet == nullptr)
	{
		return;
	}
	Character->GetAbilitySystemComponent()->SetNumericAttributeBase(UVaelAttributeSet::GetManaAttribute(), Character->GetMana() - SaftCost);
	BarShots -= BarCost;
	LastShotTime = Now;

	// Each wave arriving at the barrel pushes the jet harder for a moment
	const float Arrival = FMath::Exp(-FMath::Square((GetPumpPosition() - 1.0f) / 0.15f));
	Jet->Aim(BarrelMuzzle, BarrelDirection, Arrival);
}

// ---------------------------------------------------------------- Veil (Mondtraufe)

void UVaelPlantArmComponent::BuildVeilParts(FRandomStream& Random)
{
	UStaticMesh* DropMesh = VaelAssets::LoadOptional(Plant->DropMesh);
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* DropLook = VaelAssets::LoadOptional(Plant->DropMaterial);
	UMaterialInterface* ThreadLook = VaelAssets::LoadOptional(Plant->ThreadMaterial);
	if (DropMesh == nullptr || Cylinder == nullptr)
	{
		return;
	}

	const auto MakePart = [this](UStaticMesh* Mesh, UMaterialInterface* Look)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(GetOwner());
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(false);
		Part->SetupAttachment(GetBody());
		Part->RegisterComponent();
		if (Look != nullptr)
		{
			Part->SetMaterial(0, Look);
		}
		return Part;
	};

	// The fringe under the cuff: threads of uneven length, each with its Mondtropfen
	for (int32 Index = 0; Index < Plant->FringeCount; ++Index)
	{
		FringeLengths.Add(Random.FRandRange(Plant->FringeLength.X, Plant->FringeLength.Y));
		FringeThreads.Add(MakePart(Cylinder, ThreadLook));
		UStaticMeshComponent* Drop = MakePart(DropMesh, DropLook);
		FringeDrops.Add(Drop);
		VeilDropLooks.Add(Drop->CreateAndSetMaterialInstanceDynamic(0));
	}

	// The palm glows in the light of the veil
	HeartLight = NewObject<UPointLightComponent>(GetOwner());
	HeartLight->SetupAttachment(GetBody());
	HeartLight->SetMobility(EComponentMobility::Movable);
	HeartLight->SetIntensityUnits(ELightUnits::Candelas);
	HeartLight->SetIntensity(0.0f);
	HeartLight->SetLightColor(Plant->VeilColor);
	HeartLight->SetAttenuationRadius(160.0f);
	HeartLight->SetCastShadows(false);
	HeartLight->RegisterComponent();

	// The charges: one Mondtropfen in the bud of the vine along the forearm for each shot of the bar
	for (int32 Index = 0; Index < FMath::Min(Plant->BarSize, 5); ++Index)
	{
		UStaticMeshComponent* Drop = MakePart(DropMesh, DropLook);
		ChargeDrops.Add(Drop);
		VeilDropLooks.Add(Drop->CreateAndSetMaterialInstanceDynamic(0));
	}
}

void UVaelPlantArmComponent::UpdateVeilParts(const FVector& Elbow, const FVector& Wrist)
{
	if (FringeDrops.IsEmpty() && ChargeDrops.IsEmpty())
	{
		return;
	}

	const float DeltaTime = GetWorld()->GetDeltaSeconds();
	VeilFlare = FMath::Max(0.0f, VeilFlare - DeltaTime * 0.8f);
	const float Time = GetWorld()->GetTimeSeconds();
	const FVector Axis = (Wrist - Elbow).GetSafeNormal();
	const FVector U = Across(Axis);
	const FVector V = FVector::CrossProduct(Axis, U);

	// Down in the space of the body: the fringe always hangs, whatever the arm does
	const FVector Down = GetBody()->GetComponentTransform().InverseTransformVectorNoScale(FVector::DownVector);
	const float DropScale = Plant->ArmDropScale * Grow;

	for (int32 Index = 0; Index < FringeDrops.Num(); ++Index)
	{
		const float Angle = Index * UE_TWO_PI / FringeDrops.Num() + 0.4f;
		const FVector Rim = Wrist + Axis * 3.0f + (U * FMath::Cos(Angle) + V * FMath::Sin(Angle)) * Plant->WrapRadius * 1.4f;
		const float Swing = 0.18f * FMath::Sin(Time * 2.1f + Index * 1.7f) + 0.25f * VeilFlare;
		const FVector Hang = (Down + Axis * Swing + U * 0.12f * FMath::Cos(Time * 1.6f + Index)).GetSafeNormal();
		const float Length = FringeLengths[Index] * Grow;
		const FVector End = Rim + Hang * Length;

		UStaticMeshComponent* Thread = FringeThreads[Index];
		Thread->SetRelativeLocationAndRotation((Rim + End) * 0.5f, FRotationMatrix::MakeFromZ(Hang).Rotator());
		Thread->SetRelativeScale3D(FVector(0.0035f, 0.0035f, Length / 100.0f));
		Thread->SetVisibility(Length > 0.5f);

		UStaticMeshComponent* Drop = FringeDrops[Index];
		Drop->SetRelativeLocationAndRotation(End, FRotationMatrix::MakeFromZ(-Hang).Rotator());
		Drop->SetRelativeScale3D(FVector(DropScale));
		Drop->SetVisibility(DropScale > 0.01f);
	}

	// The charges sit in a spiral along the forearm, glowing while they are there, dim when spent
	for (int32 Index = 0; Index < ChargeDrops.Num(); ++Index)
	{
		const float Share = 0.3f + 0.45f * Index / FMath::Max(ChargeDrops.Num() - 1, 1);
		const float Angle = 0.9f + Index * 2.2f;
		const FVector Out = U * FMath::Cos(Angle) + V * FMath::Sin(Angle);
		UStaticMeshComponent* Drop = ChargeDrops[Index];
		Drop->SetRelativeLocationAndRotation(FMath::Lerp(Elbow, Wrist, Share) + Out * Plant->WrapRadius * 1.7f, FRotationMatrix::MakeFromZ(-Out).Rotator());
		Drop->SetRelativeScale3D(FVector(DropScale * 1.3f));
		Drop->SetVisibility(DropScale > 0.01f);

		const bool bCharged = BarShots >= Index + 1.0f;
		if (UMaterialInstanceDynamic* Look = VeilDropLooks.IsValidIndex(FringeDrops.Num() + Index) ? VeilDropLooks[FringeDrops.Num() + Index].Get() : nullptr)
		{
			Look->SetScalarParameterValue(TEXT("Leuchten"), bCharged ? 2.4f + 0.6f * FMath::Sin(Time * 2.0f + Index) : 0.15f);
		}
	}

	if (HeartLight != nullptr)
	{
		HeartLight->SetRelativeLocation(BoneLocation(TEXT("middle_01")));
		HeartLight->SetIntensity(Grow * (1.2f + 6.0f * VeilFlare));
	}

	// The fringe flares when the veil goes up
	for (int32 Index = 0; Index < FringeDrops.Num(); ++Index)
	{
		if (UMaterialInstanceDynamic* Look = VeilDropLooks.IsValidIndex(Index) ? VeilDropLooks[Index].Get() : nullptr)
		{
			Look->SetScalarParameterValue(TEXT("Leuchten"), 1.4f + 3.0f * VeilFlare);
		}
	}
}

void UVaelPlantArmComponent::CastVeil()
{
	AVaelCharacter* Character = GetCharacter();
	FVector Direction = RootedAim(UVaelFormulaAbility::GetAimDirection(Character));
	Direction.Z = 0.0f;
	Direction = Direction.GetSafeNormal();
	if (Direction.IsNearlyZero())
	{
		Direction = Character->GetActorForwardVector();
	}

	// It stands where it was cast, a little before her, on the ground there
	FVector Center = Character->GetActorLocation() + Direction * Plant->VeilDistance;
	FHitResult Ground;
	if (VaelGround::TraceGround(GetWorld(), Center + FVector(0.0f, 0.0f, 200.0f), Center - FVector(0.0f, 0.0f, 600.0f), Ground, Character))
	{
		Center = Ground.ImpactPoint;
	}
	AVaelMoonVeil::Raise(Character, Plant, Center, Direction);
	VeilFlare = 1.0f;
}

// ---------------------------------------------------------------- Eye berries (Wachbeere)

FVector UVaelPlantArmComponent::GetEyeBerryTarget(const FVector& Direction) const
{
	const AVaelCharacter* Character = GetCharacter();
	const FVector From = Character->GetActorLocation();

	// The enemy nearest the aim within reach, in a cone of about 30 degrees
	FVector Target = From + Direction * Plant->EyeThrowRange * 0.7f;
	float Best = 0.86f;
	for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
	{
		const AVaelCharacterBase* Other = *It;
		const FVector To = Other->GetActorLocation() - From;
		const float Distance = To.Size2D();
		if (Other->IsOnPlayerSide() || Other->IsDefeated() || Other->GetHealth() <= 0.0f || Distance > Plant->EyeThrowRange || Distance < 100.0f)
		{
			continue;
		}
		const float Facing = FVector::DotProduct(To.GetSafeNormal2D(), Direction);
		if (Facing > Best)
		{
			Best = Facing;
			Target = Other->GetActorLocation();
		}
	}

	FHitResult Ground;
	if (VaelGround::TraceGround(GetWorld(), Target + FVector(0.0f, 0.0f, 300.0f), Target - FVector(0.0f, 0.0f, 800.0f), Ground, Character))
	{
		return Ground.ImpactPoint;
	}
	return Target - FVector(0.0f, 0.0f, Character->GetSimpleCollisionHalfHeight());
}

bool UVaelPlantArmComponent::IsShadowForm() const
{
	return bShadowForm && Plant != nullptr && !Plant->IsLightOnly();
}

float UVaelPlantArmComponent::GeneScale(EVaelGeneEffect Effect) const
{
	const AVaelCharacter* Character = Cast<AVaelCharacter>(GetOwner());
	const UVaelFloromantComponent* Floromant = Character != nullptr ? Character->GetFloromant() : nullptr;
	return Floromant != nullptr ? Floromant->GetGeneScale(Plant, Effect) : 1.0f;
}

float UVaelPlantArmComponent::ShotSaft() const
{
	return Plant != nullptr ? Plant->SaftPerShot * GeneScale(EVaelGeneEffect::SaftCost) : 0.0f;
}

FVector UVaelPlantArmComponent::RootedAim(const FVector& Aim) const
{
	const AVaelCharacter* Character = Cast<AVaelCharacter>(GetOwner());
	const UVaelFloromantComponent* Floromant = Character != nullptr ? Character->GetFloromant() : nullptr;
	return Floromant != nullptr ? Floromant->ClampAimToRoots(Aim) : Aim;
}

// ---------------------------------------------------------------- Jaw (Schnappwurz)

void UVaelPlantArmComponent::UpdateJawFiring(float DeltaTime)
{
	AVaelCharacter* Character = GetCharacter();
	if (Character == nullptr)
	{
		return;
	}
	FireCountdown = FMath::Max(0.0f, FireCountdown - DeltaTime);
	const bool bCamp = AVaelSafeZone::IsSafe(GetWorld(), Character->GetActorLocation());
	const bool bPressed = IsFiring() && Grow >= 1.0f && !Character->IsDowned() && !Character->IsDodging() && !IsReloading() && !bCamp;

	// Tap: snap close by; held long enough: shoot out on the vine
	if (bPressed)
	{
		if (!bJawHeld)
		{
			bJawHeld = true;
			bJawActed = false;
			JawHoldTime = 0.0f;
		}
		JawHoldTime += DeltaTime;
		if (!bJawActed && JawHoldTime >= Plant->LungeHoldDelay && BiteTime < 0.0f)
		{
			bJawActed = true;
			StartBite(true);
		}
	}
	else if (bJawHeld)
	{
		bJawHeld = false;
		if (!bJawActed && BiteTime < 0.0f)
		{
			StartBite(false);
		}
	}

	// The bite in progress: a snap opens and shuts at once; a lunge opens, flies out, shuts on the prey and comes back
	if (BiteTime >= 0.0f)
	{
		BiteTime += DeltaTime;
		const float Land = bBiteLunge ? 0.3f : 0.16f;
		const float End = bBiteLunge ? 0.65f : 0.32f;
		if (!bBiteLanded && BiteTime >= Land)
		{
			bBiteLanded = true;
			LandBite();
		}
		if (BiteTime >= End)
		{
			BiteTime = -1.0f;
			// Rooted it bites a second time
			if (BitesLeft > 0)
			{
				--BitesLeft;
				BiteTime = 0.0f;
				bBiteLanded = false;
			}
		}
	}

	// The lunge drags the bitten one to her
	if (DragLeft > 0.0f)
	{
		DragLeft -= DeltaTime;
		if (AVaelCharacterBase* Prey = Cast<AVaelCharacterBase>(Dragged.Get()))
		{
			Prey->ApplyPull(Character->GetActorLocation() + JawAim * 110.0f, Plant->LungePullSpeed, DeltaTime);
		}
	}
}

void UVaelPlantArmComponent::StartBite(bool bLunge)
{
	AVaelCharacter* Character = GetCharacter();
	if (Character == nullptr || FireCountdown > 0.0f)
	{
		return;
	}
	if (Character->GetMana() < ShotSaft())
	{
		UVaelCombatTextSubsystem::PostPickup(Character, NSLOCTEXT("VaelFloromant", "NoSaft", "Zu wenig Saft"), FLinearColor(FColor(158, 143, 125)));
		return;
	}
	Character->GetAbilitySystemComponent()->SetNumericAttributeBase(UVaelAttributeSet::GetManaAttribute(), Character->GetMana() - ShotSaft());
	FireCountdown = Plant->FireInterval * GeneScale(EVaelGeneEffect::FireSpeed);

	FVector Aim = RootedAim(UVaelFormulaAbility::GetAimDirection(Character));
	JawAim = Aim.GetSafeNormal2D().IsNearlyZero() ? Character->GetActorForwardVector() : Aim.GetSafeNormal2D();
	const float Reach = bLunge ? Plant->LungeReach : Plant->BiteReach;
	const TArray<AActor*> Targets = AVaelBindweedLasso::FindTargets(Character, Character->GetActorLocation(), JawAim, Reach, Plant->BiteHalfAngle, 1);
	BiteTarget = Targets.IsEmpty() ? nullptr : Targets[0];
	BitePoint = BiteTarget.IsValid() ? BiteTarget->GetActorLocation() : Character->GetActorLocation() + JawAim * Reach * 0.7f + FVector(0.0f, 0.0f, 40.0f);
	if (BiteTarget.IsValid())
	{
		JawAim = (BitePoint - Character->GetActorLocation()).GetSafeNormal2D();
	}
	bBiteLunge = bLunge;
	BiteTime = 0.0f;
	bBiteLanded = false;
	const UVaelFloromantComponent* Floromant = Character->GetFloromant();
	BitesLeft = Floromant != nullptr && Floromant->IsRooted() ? 1 : 0;
}

void UVaelPlantArmComponent::LandBite()
{
	AVaelCharacter* Character = GetCharacter();
	AActor* Prey = BiteTarget.Get();
	const bool bShadow = IsShadowForm();
	const FVector Mouth = JawUpper != nullptr ? JawUpper->GetComponentLocation() + JawAim * Plant->JawSize * 0.6f : BitePoint;
	VaelSymbiosis::MuzzlePuff(this, Plant, Mouth, bShadow, 1.3f);
	if (Character == nullptr || Prey == nullptr || !UVaelCombatStatics::CanDamage(Character, Prey))
	{
		return;
	}
	const float Reach = (bBiteLunge ? Plant->LungeReach : Plant->BiteReach) * 1.25f;
	if (FVector::Dist2D(Prey->GetActorLocation(), Character->GetActorLocation()) > Reach)
	{
		return;
	}
	const UVaelFloromantComponent* Floromant = Character->GetFloromant();
	const float Damage = Plant->BiteDamage * (Floromant != nullptr ? Floromant->GetPlantPower(Plant) : 1.0f);

	// Wuergmaul: the bite drains life for her; else it bites and holds
	if (bShadow)
	{
		VaelRoseCare::DrainAround(Character, Prey->GetActorLocation(), 60.0f, Damage, Plant->BiteDrainShare);
	}
	else
	{
		FVaelSpellHit Hit;
		Hit.Damage = Damage;
		Hit.Element = EVaelElement::Earth;
		Hit.StunDuration = Plant->BiteHold;
		UVaelCombatStatics::ApplySpellHit(Character, Prey, Hit, JawAim);
	}

	// The lunge drags the bitten one back to her
	if (bBiteLunge)
	{
		Dragged = Prey;
		DragLeft = 0.4f;
	}
}

void UVaelPlantArmComponent::UpdateJawLook(float DeltaTime)
{
	// The maw replaces the hand: the finger stalks are not shown
	for (USplineMeshComponent* Finger : FingerStalks)
	{
		if (Finger != nullptr && Finger->IsVisible())
		{
			Finger->SetVisibility(false);
		}
	}
	// Nor the buds on the fingertips
	for (UStaticMeshComponent* Tip : FingerTips)
	{
		if (Tip != nullptr && Tip->IsVisible())
		{
			Tip->SetVisibility(false);
		}
	}
	if (JawUpper == nullptr || JawLower == nullptr)
	{
		return;
	}

	// How far open and how far out: a snap opens and shuts quickly; a lunge opens, flies out open, shuts on the prey, comes back;
	// held before the lunge the maw gapes a little, at rest it breathes shut
	const float Time = GetWorld()->GetTimeSeconds();
	float OpenGoal = 0.05f + 0.04f * FMath::Sin(Time * 2.3f + (bLeft ? 0.0f : 1.7f));
	float OutGoal = 0.0f;
	float OpenSpeed = 10.0f;
	float OutSpeed = 8.0f;
	if (bJawHeld && BiteTime < 0.0f)
	{
		OpenGoal = 0.45f;
	}
	if (BiteTime >= 0.0f)
	{
		const float Land = bBiteLunge ? 0.3f : 0.16f;
		OpenGoal = BiteTime < Land - 0.04f ? 1.0f : 0.0f;
		OpenSpeed = BiteTime < Land - 0.04f ? 18.0f : 40.0f;
		if (bBiteLunge)
		{
			OutGoal = BiteTime < Land ? 1.0f : 0.0f;
			OutSpeed = BiteTime < Land ? 14.0f : 7.0f;
		}
	}
	JawOpen = FMath::FInterpTo(JawOpen, OpenGoal, DeltaTime, OpenSpeed);
	JawOut = FMath::FInterpTo(JawOut, OutGoal, DeltaTime, OutSpeed);

	// Where it sits: on the wrist along the forearm at rest, turned to the aim while it bites, out at the prey on its vine
	const FVector Elbow = BoneLocation(TEXT("lowerarm"));
	const FVector Wrist = BoneLocation(TEXT("hand"));
	const FVector Forearm = (Wrist - Elbow).GetSafeNormal();
	const FVector Way = FMath::Lerp(Forearm, JawAim, FMath::Clamp(Stance, 0.0f, 1.0f)).GetSafeNormal();
	const FVector Base = Wrist + Forearm * 2.0f;
	const FVector Out = BitePoint - Way * Plant->JawSize * 0.55f;
	const FVector Hinge = FMath::Lerp(Base, Out, JawOut);
	const FVector Up = FMath::Abs(FVector::DotProduct(Way, FVector::UpVector)) > 0.9f ? FVector::ForwardVector : FVector::UpVector;
	const FQuat Frame = FRotationMatrix::MakeFromZX(Way, Up).ToQuat();
	const float Angle = FMath::DegreesToRadians(Plant->JawOpenDegrees * 0.5f) * JawOpen;
	const float Scale = FMath::Max(Plant->JawSize / 10.0f * Grow, 0.001f);
	// The lobe bulges to +X with its hollow to -X: the upper one as it is, the lower one turned over about its length, both
	// turning open about the hinge
	const FQuat UpperTurn = Frame * FQuat(FVector::YAxisVector, Angle);
	const FQuat LowerTurn = Frame * FQuat(FVector::YAxisVector, -Angle) * FQuat(FVector::ZAxisVector, UE_PI);
	JawUpper->SetWorldLocationAndRotation(Hinge, UpperTurn);
	JawLower->SetWorldLocationAndRotation(Hinge, LowerTurn);
	JawUpper->SetWorldScale3D(FVector(Scale));
	JawLower->SetWorldScale3D(FVector(Scale));
	if (JawMaterialInstance != nullptr)
	{
		JawMaterialInstance->SetScalarParameterValue(ShadowParameter, Plant->GetShadowTint(IsShadowForm()));
		JawMaterialInstance->SetScalarParameterValue(TEXT("Leuchten"), 0.08f + 0.9f * JawOpen);
	}

	// The vine from the wrist out to the maw, sagging a little, only while it is out
	const bool bVine = JawOut > 0.02f;
	const FVector Span = Hinge - Base;
	auto At = [&](float T)
	{
		return Base + Span * T - FVector::UpVector * FMath::Sin(T * UE_PI) * Span.Size() * 0.08f + Up * FMath::Sin(T * 9.0f + Time * 12.0f) * 2.0f * (1.0f - T);
	};
	for (int32 Index = 0; Index < JawVine.Num(); ++Index)
	{
		USplineMeshComponent* Piece = JawVine[Index];
		Piece->SetVisibility(bVine);
		if (!bVine)
		{
			continue;
		}
		const float T0 = Index / float(JawVine.Num());
		const float T1 = (Index + 1) / float(JawVine.Num());
		const FVector P0 = At(T0);
		const FVector P1 = At(T1);
		Piece->SetStartAndEnd(P0, P1 - P0, P1, P1 - P0, false);
		Piece->SetStartScale(FVector2D(1.1f), false);
		Piece->SetEndScale(FVector2D(0.8f), false);
		Piece->UpdateMesh();
	}
}
