// Copyright Epic Games, Inc. All Rights Reserved.

#include "Engineer/VaelEngineerComponent.h"

#include "AbilitySystemComponent.h"
#include "Combat/VaelAttributeSet.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Combat/VaelCombatStatics.h"
#include "Engineer/VaelEngineerDevice.h"
#include "Engineer/VaelGrappleHook.h"
#include "Engineer/VaelEngineerIdeas.h"
#include "Player/VaelPoseFollowerAnimInstance.h"
#include "Engineer/VaelDoubleSickle.h"
#include "Magic/VaelGroundArea.h"
#include "Creatures/VaelEmberCrawler.h"
#include "World/VaelNidVeins.h"
#include "World/VaelMarkSource.h"
#include "Compendium/VaelCompendiumSubsystem.h"
#include "Compendium/VaelCompendiumSettings.h"
#include "Combat/VaelCravingComponent.h"
#include "Engineer/VaelEngineerShot.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"
#include "Items/VaelMaterialDrop.h"
#include "Creatures/VaelCreatureData.h"
#include "Creatures/VaelCreature.h"
#include "Items/VaelMaterial.h"
#include "Items/VaelMaterialBag.h"
#include "Player/VaelCharacter.h"
#include "Save/VaelSaveGame.h"
#include "Save/VaelSaveSubsystem.h"
#include "UI/VaelCombatTextSubsystem.h"
#include "Vael.h"
#include "Magic/VaelMagicSettings.h"
#include "Magic/VaelEnvironmentStatics.h"
#include "Magic/VaelSpellEffects.h"
#include "Combat/VaelHitFeedbackSubsystem.h"
#include "NiagaraSystem.h"
#include "VaelAssets.h"
#include "World/VaelBalance.h"
#include "Engine/SkeletalMesh.h"
#include "TimerManager.h"
#include "Misc/Paths.h"
#include "Components/CapsuleComponent.h"
#include "Components/ShapeComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Magic/VaelDebrisBurst.h"

#define LOCTEXT_NAMESPACE "VaelEngineer"

namespace
{
	/** The Glutkrone's heat from hits (Boris 11.12.): of the damage of a hit, dealt or taken; fire twice */
	constexpr float HeatFromHitDealt = 0.5f;
	constexpr float HeatFromFireDealt = 1.0f;
	constexpr int32 MaxPlaced = 6;
	constexpr float PlaceReach = 700.0f;
	/** Überdruck: how often an overcharged blast device cracks as it is laid, and how many Nid charges he can hold */
	constexpr float OverchargeCrackChance = 0.2f;
	constexpr int32 MaxNidCharges = 5;
	/** How far the Rollwall rolls out at most */
	constexpr float RollReach = 1000.0f;
	/** The Quarzbrille from the point between the eyes (face component space, +Y ahead): the cups sit on the brow and cheeks */
	const FVector QuartzGogglesOffset(0.0f, 1.2f, 0.2f);
	/** The point between the eyes of his Tripo heads (10.12.2026, measured in Blender: man and woman within a few mm), in the
	 *  component space of the base body in its reference pose (+Y ahead); they have no eye bones */
	const FVector TripoEyePoint(0.0f, 9.8f, 168.6f);
	/** How far the head rises out of the high fur collar of a set that leaves the face free (Langfinger), cm, man and woman:
	 *  her chin sits lower and needs more (Boris 11.12.2026: "der sieht aus, als hätte er keinen Hals") */
	constexpr float FreeHeadLift[2] = { 8.0f, 9.5f };
	/** The goggles pushed up on the brow of his Tripo heads (11.12.2026): from the point between the eyes, +Y ahead; tilted far
	 *  back so the lenses lie on the forehead at the hairline and the band runs above the ears */
	const FVector TripoBrowOffset(0.0f, -0.4f, 4.6f);
	constexpr float TripoBrowPitch = 45.0f;
	/** Across (cm, component X) for the fitted brow goggles of man and woman: hers sit 1.5 cm over in the game against Blender
	 *  (seen in game 11.12.2026, Tools/Ingenieur/vael_quarzbrille_stirn.py) */
	constexpr float TripoBrowShift[2] = { 0.0f, -1.5f };
	/** The Doppelsichel of the Aschenjaeger (26.11.): damage per cut, the hold that makes the throw a curve round the aim point (s),
	 *  how early before it arrives the button may go down to catch it (s), and how much faster and harder a caught throw is */
	constexpr float SickleDamage = 16.0f;
	constexpr float SickleCurveHold = 0.3f;
	constexpr float SickleCatchWindow = 0.3f;
	constexpr float SickleCatchBonus = 1.3f;
	/** The Rauchschritt (26.11.): radius of its cloud, how long enemies in it stagger, how long the critical first hit waits (s) */
	constexpr float SmokeStepRadius = 380.0f;
	constexpr float SmokeStepConfuse = 1.5f;
	constexpr float SmokeStrikeSeconds = 3.0f;
	/** The glasses' look under the ground (26.11.): how often, how far the Waermeglas sees burrowed Glutkriecher and the Aderglas
	 *  hidden Nid veins (cm), one glow every so many cm along a vein, at most so many glows a look */
	constexpr float GlassLookEvery = 1.4f;
	constexpr float GlassHeatReach = 1500.0f;
	constexpr float GlassVeinReach = 1200.0f;
	constexpr float GlassVeinSpacing = 220.0f;
	constexpr int32 GlassVeinMaxGlows = 40;
	/** Lockpfeife: how far he can point the call, who hears it, and how long they follow */
	constexpr float WhistleReach = 1200.0f;
	constexpr float WhistleRadius = 1500.0f;
	constexpr float WhistleSeconds = 6.0f;
	constexpr int32 NumArmorPlaces = 5;

	// The tower shield: five rows of Aschenroller bands, 20 cm each; how fast it slides open, and the moment after raising it
	// that blocks perfectly
	constexpr int32 ShieldRows = 5;
	constexpr float ShieldRowHeight = 20.0f;
	constexpr float ShieldOpenSeconds = 0.18f;
	constexpr float ShieldPerfectSeconds = 0.35f;

	// The Glutpanzer's back shell as shield: how long the way from the back to the front takes, how far each of its five bands
	// turns against the next on the way, and where it stands before him. The curl is off: bent, its many small plates came
	// apart, and Boris wants the shell to leave the back and come back as one piece (16.11.)
	constexpr float ShellOpenSeconds = 0.32f;
	constexpr float ShellCurlDegrees = 0.0f;
	constexpr int32 ShellBands = 5;
	constexpr float ShellAhead = 32.0f;
	constexpr float ShellInward = 12.0f;
	constexpr float ShellLift = 25.0f;
}

UVaelEngineerComponent::UVaelEngineerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.25f;
	ResetToStart();
}

void UVaelEngineerComponent::ResetToStart()
{
	Built.Reset();
	Built.Add(VaelEngineerGear::Sling);
	Carried.Reset();
	DeviceReadyAt.Reset();
	Stock.Reset();
	Worn.Init(NAME_None, NumArmorPlaces);
	Weapon = VaelEngineerGear::Sling;
	Ammo = VaelEngineerGear::Standard;
	Device = NAME_None;
	WeaponTiers.Reset();
	WeaponBranches.Reset();
	Plans.Reset();
	Formulas.Reset();
	Ideas.Reset();
	bIdeasPrimed = false;
	LastIdea = NAME_None;
	LastBuilt = NAME_None;
	Tried.Reset();
	Pockets.Reset();
	DelayedBlasts.Reset();
	Fields.Reset();
}

AVaelCharacter* UVaelEngineerComponent::GetPlayer() const
{
	return Cast<AVaelCharacter>(GetOwner());
}

float UVaelEngineerComponent::Now() const
{
	return GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : 0.0f;
}

void UVaelEngineerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Poisons bite every half second
	if (!Poisons.IsEmpty() && Now() >= NextPoisonTick)
	{
		NextPoisonTick = Now() + 0.5f;
		for (int32 Index = Poisons.Num() - 1; Index >= 0; --Index)
		{
			const FPoison& Poison = Poisons[Index];
			if (!Poison.Target.IsValid() || Poison.Target->GetHealth() <= 0.0f || Now() > Poison.End)
			{
				Poisons.RemoveAtSwap(Index);
				continue;
			}
			UVaelCombatStatics::DealDamage(GetOwner(), Poison.Target.Get(), Poison.DamagePerSecond * 0.5f, Poison.Element);
		}
	}
	UpdateGlassSight();
	TickStage2(DeltaTime);
	TickEffects();
	if (bShieldMoving)
	{
		TickShield();
	}

	Placed.RemoveAll([](const TWeakObjectPtr<AVaelEngineerDevice>& Each) { return !Each.IsValid(); });
	// Ideas: whatever the group has met by now; the first look after the start or a load takes them without a fuss
	CheckIdeas(bIdeasPrimed);
	bIdeasPrimed = true;

	if (WhistleMesh != nullptr && WhistleMesh->IsVisible() && Now() > WhistleShownUntil)
	{
		WhistleMesh->SetVisibility(false);
	}
	UpdateSpyglass();
	UpdateWeaponMesh();
	UpdateArmorRoll(DeltaTime);
	UpdateSling(DeltaTime);
	UpdateCarriedMeshes();
	UpdateArmorMeshes();
	UpdateBaseCovered();

	// A reach that is done: from the backpack the pouch fills up first
	if (IsGrabbing() && Now() >= GrabEnd)
	{
		if (bGrabFromPack)
		{
			if (const FVaelGear* Gear = VaelEngineerGear::Find(GrabAmmo))
			{
				const int32 Take = FMath::Min(GetCarryLimit(*Gear) - GetCarried(GrabAmmo), GetStock(GrabAmmo));
				Carried.FindOrAdd(GrabAmmo) += FMath::Max(Take, 0);
				Stock.FindOrAdd(GrabAmmo) -= FMath::Max(Take, 0);
			}
		}
		Ammo = GetCarried(GrabAmmo) > 0 ? GrabAmmo : VaelEngineerGear::Standard;
		GrabAmmo = NAME_None;
		UVaelCombatTextSubsystem::PostPickup(GetOwner(), GetAmmoName(), GetAmmoColor());
	}
}

UStaticMeshComponent* UVaelEngineerComponent::AttachPiece(UStaticMeshComponent* Existing, const TCHAR* Name, const TCHAR* Piece, FName Bone, const FTransform& InActorSpace)
{
	AVaelCharacter* Player = GetPlayer();
	// a piece of the workshop by its name, or (the Glutpanzer) by its whole path
	const FString PieceText(Piece);
	const FString Path = PieceText.StartsWith(TEXT("/Game/")) ? FString::Printf(TEXT("%s.%s"), *PieceText, *FPaths::GetBaseFilename(PieceText))
		: FString::Printf(TEXT("/Game/Vael/Characters/Ingenieur/Werkstuecke/%s.%s"), Piece, Piece);
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Player == nullptr || Mesh == nullptr)
	{
		return Existing;
	}
	UStaticMeshComponent* Component = Existing;
	if (Component == nullptr)
	{
		Component = NewObject<UStaticMeshComponent>(Player, Name);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCastShadow(true);
		Component->RegisterComponent();
	}
	// Hung on a bone of the base look; placed where it belongs on the body as the pose is now
	USkeletalMeshComponent* Body = Player->GetMesh();
	const FName Socket = Body->DoesSocketExist(Bone) ? Bone : NAME_None;
	Component->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
	// The bone as it stands in the reference pose: a piece placed in the middle of a run or a throw would hang crooked for good
	FTransform BoneInActor = Body->GetRelativeTransform();
	const int32 BoneIndex = Socket.IsNone() || Body->GetSkeletalMeshAsset() == nullptr ? INDEX_NONE : Body->GetSkeletalMeshAsset()->GetRefSkeleton().FindBoneIndex(Socket);
	if (BoneIndex != INDEX_NONE)
	{
		const FReferenceSkeleton& Skeleton = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
		FTransform InComponent = FTransform::Identity;
		for (int32 Index = BoneIndex; Index != INDEX_NONE; Index = Skeleton.GetParentIndex(Index))
		{
			InComponent = InComponent * Skeleton.GetRefBonePose()[Index];
		}
		BoneInActor = InComponent * Body->GetRelativeTransform();
	}
	else if (!Socket.IsNone())
	{
		BoneInActor = Body->GetSocketTransform(Socket, RTS_Actor);
	}
	FTransform Relative = InActorSpace.GetRelativeTransform(BoneInActor);
	Relative.SetScale3D(FVector::OneVector);
	Component->SetRelativeTransform(Relative);
	Component->SetStaticMesh(Mesh);
	Component->SetVisibility(true);
	return Component;
}

UStaticMeshComponent* UVaelEngineerComponent::AttachLimbPiece(int32 Slot, const FString& Piece, FName From, FName To, float Along)
{
	AVaelCharacter* Player = GetPlayer();
	USkeletalMeshComponent* Body = Player != nullptr ? Player->GetMesh() : nullptr;
	if (Body == nullptr || !Body->DoesSocketExist(From))
	{
		return nullptr;
	}
	ArmorMeshes.SetNum(FMath::Max(ArmorMeshes.Num(), Slot + 1));
	// A sleeve along the bone, from the joint towards the next one, placed as the pose is now and then carried by the bone
	const FVector Start = Body->GetSocketTransform(From, RTS_Actor).GetLocation();
	const FVector End = Body->DoesSocketExist(To) ? Body->GetSocketTransform(To, RTS_Actor).GetLocation() : Start - FVector(0.0f, 0.0f, 25.0f);
	const FVector Axis = (End - Start).GetSafeNormal();
	const FQuat Turn = FQuat::FindBetweenNormals(FVector::UpVector, Axis);
	ArmorMeshes[Slot] = AttachPiece(ArmorMeshes[Slot], *FString::Printf(TEXT("EngineerArmor%d"), Slot), *Piece, From, FTransform(Turn, FMath::Lerp(Start, End, Along)));
	return ArmorMeshes[Slot];
}

void UVaelEngineerComponent::UpdateArmorMeshes()
{
	AVaelCharacter* Player = GetPlayer();
	if (Player == nullptr)
	{
		return;
	}
	FString Key = Player->IsEngineer() ? FString::JoinBy(Worn, TEXT(","), [](const FName& Id) { return Id.ToString(); }) : FString();
	// man and woman wear different meshes of some sets (her Glutpanzer, 11.12.2026): a new look redraws them
	Key += FString::Printf(TEXT("|%d"), Player->GetBaseLook());
	if (Key == ShownArmor)
	{
		return;
	}
	ShownArmor = Key;
	UpdateShieldMeshes();
	for (UStaticMeshComponent* Piece : ArmorMeshes)
	{
		if (Piece != nullptr)
		{
			Piece->SetVisibility(false);
		}
	}
	if (!Player->IsEngineer())
	{
		// another class: no armour body hangs on the base any more
		for (USkeletalMeshComponent* Part : GlutpanzerBodies)
		{
			if (Part != nullptr)
			{
				Part->SetVisibility(false);
			}
		}
		CoveredPlaces.Reset();
		return;
	}
	// Each worn piece in the look of its creature (Tools/Ingenieur/vael_ingenieur_werkstuecke.py, VAEL_ING_RUESTUNG)
	const USkeletalMeshComponent* Body = Player->GetMesh();
	const auto PieceName = [this](EVaelArmorPlace Place, const TCHAR* Part) -> FString
	{
		const FVaelGear* Gear = GetWorn(Place).IsNone() ? nullptr : VaelEngineerGear::Find(GetWorn(Place));
		return Gear != nullptr ? FString::Printf(TEXT("SM_Ing_R_%s_%s"), *Gear->Set.ToString(), Part) : FString();
	};
	// The Glutpanzer (goal 16.11., Boris: "angelegt so, wie Tripo sie gebaut hat"): the Schwarzglut set as the Tripo armour in its
	// own proportions. Each worn place is a skeletal mesh of its own (Kopf, Brust, Arme, Beine on one skeleton,
	// Tools/Ingenieur/vael_glutpanzer_rig.py) that follows the base body by the rotations of its bones; what it covers of him is
	// hidden by UpdateBaseCovered.
	struct FGlutpanzerPiece { EVaelArmorPlace Place; const TCHAR* Piece; };
	static const FGlutpanzerPiece Glutpanzer[] =
	{
		{ EVaelArmorPlace::Head, TEXT("Kopf") }, { EVaelArmorPlace::Chest, TEXT("Brust") },
		{ EVaelArmorPlace::Arms, TEXT("Arme") }, { EVaelArmorPlace::Legs, TEXT("Beine") },
		// the plates of the left forearm, which the Panzerschleuder replaces while he carries it (UpdateWeaponMesh)
		{ EVaelArmorPlace::Arms, TEXT("UnterarmL") },
	};
	USkeletalMeshComponent* Base = Player->GetMesh();
	TSet<EVaelArmorPlace> GlutpanzerPlaces;
	GlutpanzerBodies.SetNum(UE_ARRAY_COUNT(Glutpanzer));
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Glutpanzer); ++Index)
	{
		const FGlutpanzerPiece& Each = Glutpanzer[Index];
		const FVaelGear* Gear = GetWorn(Each.Place).IsNone() ? nullptr : VaelEngineerGear::Find(GetWorn(Each.Place));
		// the Aschenjaeger (26.11.) is a Tripo body the same way: Tools/Ingenieur/vael_aschenjaeger_rig.py, four pieces on one skeleton
		FString Path;
		// stage II (26.11.): the Glutkrone and the Aschenjaeger II, same pieces, own skeletons
		const bool bStage2 = Gear != nullptr && Gear->SetStage >= 2;
		if (Gear != nullptr && Gear->Set == FName(TEXT("Schwarzglut")))
		{
			// the woman wears her own Glutpanzer (11.12.2026, RIG_PROFILE=GPF)
			const TCHAR* Prefix = !bStage2 && Player->GetBaseLook() == 1 ? TEXT("GPF") : TEXT("GP");
			Path = bStage2 ? FString::Printf(TEXT("/Game/Vael/Characters/Ingenieur/Glutkrone/Koerper/SKM_Ing_GK_%s.SKM_Ing_GK_%s"), Each.Piece, Each.Piece)
				: FString::Printf(TEXT("/Game/Vael/Characters/Ingenieur/Glutpanzer/Koerper/SKM_Ing_%s_%s.SKM_Ing_%s_%s"), Prefix, Each.Piece, Prefix, Each.Piece);
		}
		else if (Gear != nullptr && Gear->Set == FName(TEXT("Aschenjaeger")))
		{
			Path = bStage2 ? FString::Printf(TEXT("/Game/Vael/Characters/Ingenieur/Aschenjaeger/Koerper/SKM_Ing_AJ2_%s.SKM_Ing_AJ2_%s"), Each.Piece, Each.Piece)
				: FString::Printf(TEXT("/Game/Vael/Characters/Ingenieur/Aschenjaeger/Koerper/SKM_Ing_AJ_%s.SKM_Ing_AJ_%s"), Each.Piece, Each.Piece);
		}
		else if (Gear != nullptr && Gear->Set == FName(TEXT("Langfinger")))
		{
			// the Langfinger-Kluft (29.11.): no Kopf mesh, so his face and hair stay (the hood lies in the chest piece)
			Path = FString::Printf(TEXT("/Game/Vael/Characters/Ingenieur/Langfinger/Koerper/SKM_Ing_LF_%s.SKM_Ing_LF_%s"), Each.Piece, Each.Piece);
		}
		USkeletalMesh* Mesh = !Path.IsEmpty()
			? LoadObject<USkeletalMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)
			: nullptr;
		TObjectPtr<USkeletalMeshComponent>& Part = GlutpanzerBodies[Index];
		if (Mesh == nullptr)
		{
			if (Part != nullptr)
			{
				Part->SetVisibility(false);
			}
			continue;
		}
		if (Part == nullptr)
		{
			Part = NewObject<USkeletalMeshComponent>(Player, *FString::Printf(TEXT("EngineerGlutpanzer%s"), Each.Piece));
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetCastShadow(true);
			// the balance mark lies on the skin under the armour, not on its crust (UVaelBalanceSubsystem::UpdateMarks)
			Part->ComponentTags.Add(TEXT("VaelKeinZeichen"));
			Part->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			Part->SetupAttachment(Base);
			Part->RegisterComponent();
			Part->AddTickPrerequisiteComponent(Base);
		}
		Part->SetRelativeTransform(FTransform::Identity);
		if (Part->GetSkeletalMeshAsset() != Mesh)
		{
			Part->SetSkeletalMesh(Mesh);
			Part->SetAnimInstanceClass(UVaelPoseFollowerAnimInstance::StaticClass());
		}
		if (UVaelPoseFollowerAnimInstance* Follower = Cast<UVaelPoseFollowerAnimInstance>(Part->GetAnimInstance()))
		{
			Follower->SetSource(Base);
		}
		Part->SetVisibility(true);
		GlutpanzerPlaces.Add(Each.Place);
	}
	// the back shell rides on the chest, and with a shield worn it is the shield
	UpdateShellShield();
	UpdateSting();
	UpdateShieldMeshes();
	const auto Skip = [&GlutpanzerPlaces](EVaelArmorPlace Place) { return GlutpanzerPlaces.Contains(Place); };
	CoveredPlaces = GlutpanzerPlaces;

	const FString Head = Skip(EVaelArmorPlace::Head) ? FString() : PieceName(EVaelArmorPlace::Head, TEXT("Kopf"));
	if (!Head.IsEmpty() && Body->DoesSocketExist(TEXT("head")))
	{
		ArmorMeshes.SetNum(FMath::Max(ArmorMeshes.Num(), 6));
		const FVector At = Body->GetSocketTransform(TEXT("head"), RTS_Actor).GetLocation() + FVector(2.0f, 0.0f, 15.0f);
		ArmorMeshes[0] = AttachPiece(ArmorMeshes[0], TEXT("EngineerArmor0"), *Head, TEXT("head"), FTransform(FRotator::ZeroRotator, At));
	}
	const FString Chest = Skip(EVaelArmorPlace::Chest) ? FString() : PieceName(EVaelArmorPlace::Chest, TEXT("Brust"));
	const FName Spine = Body->DoesSocketExist(TEXT("spine_04")) ? FName(TEXT("spine_04")) : FName(TEXT("spine_03"));
	if (!Chest.IsEmpty() && Body->DoesSocketExist(Spine))
	{
		ArmorMeshes.SetNum(FMath::Max(ArmorMeshes.Num(), 6));
		const FVector At = Body->GetSocketTransform(Spine, RTS_Actor).GetLocation() + FVector(0.0f, 0.0f, 16.0f);
		ArmorMeshes[1] = AttachPiece(ArmorMeshes[1], TEXT("EngineerArmor1"), *Chest, Spine, FTransform(FRotator::ZeroRotator, At));
	}
	const FString Arm = Skip(EVaelArmorPlace::Arms) ? FString() : PieceName(EVaelArmorPlace::Arms, TEXT("Arm"));
	if (!Arm.IsEmpty())
	{
		AttachLimbPiece(2, Arm, TEXT("lowerarm_l"), TEXT("hand_l"), 0.55f);
		AttachLimbPiece(3, Arm, TEXT("lowerarm_r"), TEXT("hand_r"), 0.55f);
	}
	const FString Leg = Skip(EVaelArmorPlace::Legs) ? FString() : PieceName(EVaelArmorPlace::Legs, TEXT("Bein"));
	if (!Leg.IsEmpty())
	{
		AttachLimbPiece(4, Leg, TEXT("calf_l"), TEXT("foot_l"), 0.45f);
		AttachLimbPiece(5, Leg, TEXT("calf_r"), TEXT("foot_r"), 0.45f);
		// sets with plates over the thighs too (Schwarzglut); the others have none, then nothing is hung there
		const FString Thigh = PieceName(EVaelArmorPlace::Legs, TEXT("Oberschenkel"));
		AttachLimbPiece(6, Thigh, TEXT("thigh_l"), TEXT("calf_l"), 0.5f);
		AttachLimbPiece(7, Thigh, TEXT("thigh_r"), TEXT("calf_r"), 0.5f);
	}
	// The whole Aschenjaeger carries the Doppelsichel (Tripo 26.11., Tools/Ingenieur/vael_tripo_werkstuecke.py) on the right hip,
	// upright against the straw skirt; the throw is not built yet
	if (CountSet(TEXT("Aschenjaeger")) >= 4 && Body->DoesSocketExist(TEXT("pelvis")))
	{
		ArmorMeshes.SetNum(FMath::Max(ArmorMeshes.Num(), 9));
		const FVector At = Body->GetSocketTransform(TEXT("pelvis"), RTS_Actor).GetLocation() + FVector(-6.0f, 26.0f, -6.0f);
		ArmorMeshes[8] = AttachPiece(ArmorMeshes[8], TEXT("EngineerArmor8"), TEXT("/Game/Vael/Characters/Ingenieur/Werkstuecke/SM_Ing_Doppelsichel_Tripo"),
			TEXT("pelvis"), FTransform(FRotator(15.0f, 0.0f, 90.0f), At));
		if (ArmorMeshes[8] != nullptr)
		{
			ArmorMeshes[8]->SetVisibility(true);
		}
	}
}

void UVaelEngineerComponent::UpdateShieldMeshes()
{
	AVaelCharacter* Player = GetPlayer();
	USkeletalMeshComponent* Body = Player != nullptr ? Player->GetMesh() : nullptr;
	const FName Arm(TEXT("lowerarm_l"));
	const FName Hand(TEXT("hand_l"));
	if (!HasShield() || Body == nullptr || !Body->DoesSocketExist(Arm) || !Body->DoesSocketExist(Hand))
	{
		if (ShieldHub != nullptr)
		{
			ShieldHub->SetVisibility(false, true);
		}
		bShieldRaised = false;
		ShieldOpen = 0.0f;
		return;
	}
	if (IsShellShield())
	{
		// the back shell of the Glutpanzer is the shield; the folded Klappschild on the forearm stays away
		if (ShieldHub != nullptr)
		{
			ShieldHub->SetVisibility(false, true);
		}
		return;
	}
	const auto Load = [](const TCHAR* Piece)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Vael/Characters/Ingenieur/Werkstuecke/%s.%s"), Piece, Piece), nullptr, LOAD_NoWarn | LOAD_Quiet);
	};
	if (ShieldHub == nullptr)
	{
		ShieldHub = NewObject<UStaticMeshComponent>(Player, TEXT("EngineerShieldHub"));
		ShieldHub->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ShieldHub->SetStaticMesh(Load(TEXT("SM_Ing_R_Schwarzglut_Schild_Nabe")));
		ShieldHub->SetupAttachment(Body, Arm);
		ShieldHub->RegisterComponent();
		for (int32 Index = 0; Index < ShieldRows; ++Index)
		{
			UStaticMeshComponent* Each = NewObject<UStaticMeshComponent>(Player, *FString::Printf(TEXT("EngineerShieldBand%d"), Index));
			Each->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Each->SetStaticMesh(Load(*FString::Printf(TEXT("SM_Ing_R_Schwarzglut_Schild_Teil_%d"), Index)));
			Each->SetupAttachment(ShieldHub);
			Each->RegisterComponent();
			ShieldBands.Add(Each);
		}
	}
	// Folded: on the outside of the forearm by the wrist, the rows slid into each other and lying along it. Worked out in the bone's own
	// space, where the hand stays put whatever the pose; "outside" is the left of the body
	const FTransform ArmInBody = Body->GetSocketTransform(Arm, RTS_Component);
	const FVector HandInArm = Body->GetSocketTransform(Hand, RTS_Component).GetRelativeTransform(ArmInBody).GetLocation();
	const FVector Along = HandInArm.GetSafeNormal();
	const FVector LeftInBody = Body->GetComponentTransform().InverseTransformVectorNoScale(-Player->GetActorRightVector());
	FVector Out = ArmInBody.InverseTransformVectorNoScale(LeftInBody);
	Out = (Out - Along * FVector::DotProduct(Out, Along)).GetSafeNormal();
	if (Out.IsNearlyZero())
	{
		Out = FVector::CrossProduct(Along, FVector::UpVector).GetSafeNormal();
	}
	ShieldFolded = FTransform(FRotationMatrix::MakeFromXY(Out, Along).ToQuat(), HandInArm * 0.6f + Out * 6.0f);
	ShieldHub->SetVisibility(true, true);
	ShieldHub->SetRelativeTransform(ShieldFolded);
	for (int32 Index = 0; Index < ShieldBands.Num(); ++Index)
	{
		ShieldBands[Index]->SetRelativeTransform(FTransform(FQuat::Identity, FVector(-0.6f * Index, 0.0f, 0.0f), FVector(0.45f)));
	}
}

void UVaelEngineerComponent::TickShield()
{
	const float Delta = FMath::Clamp(Now() - LastShieldTick, 0.0f, 0.1f);
	LastShieldTick = Now();
	const bool bShell = IsShellShield();
	ShieldOpen = ShieldPreview >= 0.0f ? ShieldPreview
		: FMath::Clamp(ShieldOpen + (bShieldRaised ? Delta : -Delta) / (bShell ? ShellOpenSeconds : ShieldOpenSeconds), 0.0f, 1.0f);
	if (bShell)
	{
		if (!TickShellShield())
		{
			bShieldMoving = false;
			RestoreTickRate();
		}
		return;
	}
	if (ShieldHub == nullptr && HasShield())
	{
		// worn just now: the shield is hung on the arm before it moves
		UpdateShieldMeshes();
	}
	AVaelCharacter* Player = GetPlayer();
	USceneComponent* Bone = ShieldHub != nullptr ? ShieldHub->GetAttachParent() : nullptr;
	if (Player == nullptr || Bone == nullptr || !HasShield() || (!bShieldRaised && ShieldOpen <= 0.0f))
	{
		ShieldOpen = bShieldRaised ? ShieldOpen : 0.0f;
		if (ShieldHub != nullptr && HasShield())
		{
			UpdateShieldMeshes();
		}
		bShieldMoving = false;
		RestoreTickRate();
		return;
	}
	// The Rollsehne snaps it open the way the Aschenroller unrolls: from the forearm the shield swings round before him, facing
	// ahead, and the five rows slide out of each other, from the foot near the ground up to his shoulder
	const float Alpha = FMath::SmoothStep(0.0f, 1.0f, ShieldOpen);
	const FTransform Folded = ShieldFolded * Bone->GetSocketTransform(ShieldHub->GetAttachSocketName());
	const FVector Ahead = Player->GetActorForwardVector();
	const FVector Wrist = Player->GetMesh()->GetSocketLocation(TEXT("hand_l"));
	const FQuat Facing = FRotationMatrix::MakeFromXZ(Ahead, FVector::UpVector).ToQuat();
	FTransform Held(FQuat::Slerp(Folded.GetRotation(), Facing, Alpha), FMath::Lerp(Folded.GetLocation(), Wrist + Ahead * 35.0f - FVector(0.0f, 0.0f, 10.0f), Alpha),
		Folded.GetScale3D());
	ShieldHub->SetWorldTransform(Held);
	for (int32 Index = 0; Index < ShieldBands.Num(); ++Index)
	{
		const float Row = (Index - (ShieldRows - 1) * 0.5f) * ShieldRowHeight;
		ShieldBands[Index]->SetRelativeTransform(FTransform(FQuat::Identity, FVector(FMath::Lerp(-0.6f, 0.15f, Alpha) * Index, 0.0f, Row * Alpha),
			FVector(FMath::Lerp(0.45f, 1.0f, Alpha))));
	}
}

void UVaelEngineerComponent::SetShieldPreview(float Open)
{
	ShieldPreview = Open >= 0.0f ? FMath::Min(Open, 1.0f) : -1.0f;
	SetShieldRaised(Open > 0.0f);
	bShieldMoving = true;
	LastShieldTick = Now();
	SetComponentTickInterval(0.0f);
}

bool UVaelEngineerComponent::IsShellShield() const
{
	return HasShield() && ShellShield != nullptr && ShellShield->IsVisible() && ShellShield->GetAttachParent() != nullptr;
}

void UVaelEngineerComponent::UpdateShellShield()
{
	AVaelCharacter* Player = GetPlayer();
	USkeletalMeshComponent* Chest = GlutpanzerBodies.IsValidIndex(1) ? GlutpanzerBodies[1].Get() : nullptr;
	const FName Spine(TEXT("spine_05"));
	// only the Glutpanzer chest carries the armadillo shell (the Aschenjaeger's chest uses the same component)
	const FVaelGear* ChestGear = GetWorn(EVaelArmorPlace::Chest).IsNone() ? nullptr : VaelEngineerGear::Find(GetWorn(EVaelArmorPlace::Chest));
	const bool bGlutpanzer = ChestGear != nullptr && ChestGear->Set == FName(TEXT("Schwarzglut")) && ChestGear->SetStage == 1;
	USkeletalMesh* ChestMesh = bGlutpanzer && Chest != nullptr && Chest->IsVisible() ? Chest->GetSkeletalMeshAsset() : nullptr;
	// hers (11.12.2026) is the shell of her own Glutpanzer
	const bool bHers = Player != nullptr && Player->GetBaseLook() == 1;
	USkeletalMesh* Mesh = ChestMesh != nullptr && Player != nullptr
		? LoadObject<USkeletalMesh>(nullptr, bHers ? TEXT("/Game/Vael/Characters/Ingenieur/Glutpanzer/Koerper/SKM_Ing_GPF_Schild.SKM_Ing_GPF_Schild")
			: TEXT("/Game/Vael/Characters/Ingenieur/Glutpanzer/Koerper/SKM_Ing_GP_Schild.SKM_Ing_GP_Schild"), nullptr, LOAD_NoWarn | LOAD_Quiet)
		: nullptr;
	const int32 SpineIndex = ChestMesh != nullptr ? ChestMesh->GetRefSkeleton().FindBoneIndex(Spine) : INDEX_NONE;
	if (Mesh == nullptr || SpineIndex == INDEX_NONE)
	{
		if (ShellShield != nullptr)
		{
			ShellShield->SetVisibility(false);
		}
		return;
	}
	// A bone's rest transform in the space of its mesh
	const auto RestInMesh = [](const FReferenceSkeleton& Skeleton, int32 Index)
	{
		FTransform Result = FTransform::Identity;
		for (; Index != INDEX_NONE; Index = Skeleton.GetParentIndex(Index))
		{
			Result = Result * Skeleton.GetRefBonePose()[Index];
		}
		return Result;
	};
	if (ShellShield == nullptr)
	{
		ShellShield = NewObject<UPoseableMeshComponent>(Player, TEXT("EngineerGlutpanzerSchild"));
		ShellShield->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ShellShield->SetCastShadow(true);
		ShellShield->ComponentTags.Add(TEXT("VaelKeinZeichen"));
		ShellShield->SetupAttachment(Chest, Spine);
		ShellShield->RegisterComponent();
		ShellShield->AddTickPrerequisiteComponent(Chest);
	}
	// his shell or hers (11.12.2026): the chain is read again when the mesh changes
	if (ShellShield->GetSkinnedAsset() != Mesh || ShellBones.Num() != ShellBands)
	{
		ShellShield->SetSkinnedAssetAndUpdate(Mesh);
		ShellShield->AddTickPrerequisiteComponent(Chest);
		// its chain and the axes it curls by, from its rest pose: down along its bands, in toward the body
		const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
		ShellBones.Reset();
		for (int32 Band = 0; Band < ShellBands; ++Band)
		{
			const int32 Index = Skeleton.FindBoneIndex(*FString::Printf(TEXT("Schild_%d"), Band));
			ShellBones.Add(Index != INDEX_NONE ? RestInMesh(Skeleton, Index) : FTransform::Identity);
		}
		ShellEnd = ShellBones.Last().GetLocation() * 2.0f - ShellBones[ShellBands - 2].GetLocation();
		ShellDown = (ShellEnd - ShellBones[0].GetLocation()).GetSafeNormal();
		// in toward the body: from the middle of the shell to the chest's spine, both in the armour's own space
		const FVector ShellMiddle = (ShellBones[0].GetLocation() + ShellEnd) * 0.5f;
		ShellIn = RestInMesh(ChestMesh->GetRefSkeleton(), SpineIndex).GetLocation() - ShellMiddle;
		ShellIn = (ShellIn - ShellDown * FVector::DotProduct(ShellIn, ShellDown)).GetSafeNormal();
		const int32 Inner = Skeleton.FindBoneIndex(TEXT("Schild_Innen"));
		UE_LOG(LogVael, Verbose, TEXT("Panzerschild: top %s, end %s, spine %s, in %s, helper in %s"), *ShellBones[0].GetLocation().ToCompactString(), *ShellEnd.ToCompactString(),
			*RestInMesh(ChestMesh->GetRefSkeleton(), SpineIndex).GetLocation().ToCompactString(), *ShellIn.ToCompactString(),
			Inner != INDEX_NONE ? *(RestInMesh(Skeleton, Inner).GetLocation() - ShellBones[0].GetLocation()).ToCompactString() : TEXT("-"));
	}
	// The shell keeps the coordinates of the chest: relative to the chest's spine_05 it sits where that bone's rest leaves it
	ShellOnBack = RestInMesh(ChestMesh->GetRefSkeleton(), SpineIndex).Inverse();
	if (ShellShield->GetAttachParent() != Chest || ShellShield->GetAttachSocketName() != Spine)
	{
		ShellShield->AttachToComponent(Chest, FAttachmentTransformRules::KeepRelativeTransform, Spine);
	}
	ShellShield->SetVisibility(true);
	if (!bShieldMoving || !HasShield())
	{
		ShellShield->SetRelativeTransform(ShellOnBack);
		for (int32 Band = 0; Band < ShellBands; ++Band)
		{
			ShellShield->ResetBoneTransformByName(*FString::Printf(TEXT("Schild_%d"), Band));
		}
	}
}

bool UVaelEngineerComponent::TickShellShield()
{
	AVaelCharacter* Player = GetPlayer();
	USceneComponent* Chest = ShellShield != nullptr ? ShellShield->GetAttachParent() : nullptr;
	USkeletalMeshComponent* Body = Player != nullptr ? Player->GetMesh() : nullptr;
	if (Chest == nullptr || Body == nullptr || ShellBones.Num() != ShellBands || (!bShieldRaised && ShieldOpen <= 0.0f))
	{
		ShieldOpen = bShieldRaised ? ShieldOpen : 0.0f;
		if (ShellShield != nullptr)
		{
			ShellShield->SetRelativeTransform(ShellOnBack);
			for (int32 Band = 0; Band < ShellBands; ++Band)
			{
				ShellShield->ResetBoneTransformByName(*FString::Printf(TEXT("Schild_%d"), Band));
			}
		}
		return false;
	}
	const float Alpha = FMath::SmoothStep(0.0f, 1.0f, ShieldOpen);

	// Rolled up like the Aschenroller: the middle band stays, the bands above and below it turn in toward the body, each a little
	// more than the one before, until at the turn of the roll the shell is nearly a closed ball; at both ends it lies open
	// (sin of pi comes out a hair below zero in floats, and a power of that is NaN: the shell vanished when fully open)
	const float Curl = FMath::Pow(FMath::Max(FMath::Sin(Alpha * UE_PI), 0.0f), 0.6f) * FMath::DegreesToRadians(ShellCurlDegrees);
	const FVector Axis = FVector::CrossProduct(ShellDown, ShellIn).GetSafeNormal();
	TArray<FVector> Joints;
	for (const FTransform& Bone : ShellBones)
	{
		Joints.Add(Bone.GetLocation());
	}
	Joints.Add(ShellEnd);
	constexpr int32 Middle = ShellBands / 2;
	const FVector Pivot = (Joints[Middle] + Joints[Middle + 1]) * 0.5f;
	TArray<FVector> Curled = Joints;
	Curled[Middle] = Pivot + (Joints[Middle] - Pivot);
	Curled[Middle + 1] = Pivot + (Joints[Middle + 1] - Pivot);
	for (int32 Joint = Middle + 2; Joint <= ShellBands; ++Joint)
	{
		Curled[Joint] = Curled[Joint - 1] + FQuat(Axis, Curl * (Joint - 1 - Middle)).RotateVector(Joints[Joint] - Joints[Joint - 1]);
	}
	for (int32 Joint = Middle - 1; Joint >= 0; --Joint)
	{
		Curled[Joint] = Curled[Joint + 1] + FQuat(Axis, Curl * (Joint - Middle)).RotateVector(Joints[Joint] - Joints[Joint + 1]);
	}
	for (int32 Band = 0; Band < ShellBands; ++Band)
	{
		const FQuat Turn(Axis, Curl * (Band - Middle));
		ShellShield->SetBoneTransformByName(*FString::Printf(TEXT("Schild_%d"), Band),
			FTransform(Turn * ShellBones[Band].GetRotation(), Curled[Band], ShellBones[Band].GetScale3D()), EBoneSpaces::ComponentSpace);
	}

	// The way: from the back, rolled up over his left shoulder, unrolled before him. Each stop is where the middle of the shell
	// stands and which way its outside looks (its outside is away from the body, its top up)
	const FTransform OnBack = ShellOnBack * Chest->GetSocketTransform(ShellShield->GetAttachSocketName());
	const FVector Scale = OnBack.GetScale3D();
	const FVector Middle3 = (Joints[0] + Joints[ShellBands]) * 0.5f;
	const FQuat ShellFrame = FRotationMatrix::MakeFromXZ(-ShellIn, -ShellDown).ToQuat();
	const FVector Ahead = Player->GetActorForwardVector();
	const FVector Right = Player->GetActorRightVector();
	const FVector Up = FVector::UpVector;
	const FVector Wrist = Body->GetSocketLocation(TEXT("hand_l"));
	const FVector Shoulder = Body->GetSocketLocation(TEXT("upperarm_l"));
	const FQuat AtShoulder = FRotationMatrix::MakeFromXZ(-Right, Up).ToQuat() * ShellFrame.Inverse();
	const FQuat Before = FRotationMatrix::MakeFromXZ(Ahead, Up).ToQuat() * ShellFrame.Inverse();
	const FVector BackCenter = OnBack.TransformPosition(Middle3);
	const FVector ShoulderCenter = Shoulder + Up * 30.0f - Right * 12.0f;
	const FVector FrontCenter = Wrist + Ahead * ShellAhead + Right * ShellInward + Up * ShellLift;
	// a curve from the back over the shoulder to the front that passes the shoulder halfway
	const FVector Control = ShoulderCenter * 2.0f - (BackCenter + FrontCenter) * 0.5f;
	const FVector Center = FMath::Square(1.0f - Alpha) * BackCenter + 2.0f * (1.0f - Alpha) * Alpha * Control + FMath::Square(Alpha) * FrontCenter;
	const FQuat Facing = Alpha < 0.5f
		? FQuat::Slerp(OnBack.GetRotation(), AtShoulder, Alpha * 2.0f)
		: FQuat::Slerp(AtShoulder, Before, Alpha * 2.0f - 1.0f);
	ShellShield->SetWorldTransform(FTransform(Facing, Center - Facing.RotateVector(Middle3 * Scale), Scale));
	if (ShieldPreview >= 0.0f)
	{
		const FTransform Actor = Player->GetActorTransform();
		UE_LOG(LogVael, Verbose, TEXT("Panzerschild %.2f: centre %s, bounds %s, outside %s, top %s (actor space), down %s in %s, scale %s"), Alpha,
			*Actor.InverseTransformPosition(Center).ToCompactString(), *Actor.InverseTransformPosition(ShellShield->Bounds.Origin).ToCompactString(),
			*Actor.InverseTransformVector(Facing.RotateVector(-ShellIn)).ToCompactString(), *Actor.InverseTransformVector(Facing.RotateVector(-ShellDown)).ToCompactString(),
			*ShellDown.ToCompactString(), *ShellIn.ToCompactString(), *Scale.ToCompactString());
	}
	return true;
}

void UVaelEngineerComponent::UpdateCarriedMeshes()
{
	AVaelCharacter* Player = GetPlayer();
	if (Player == nullptr)
	{
		return;
	}
	const bool bShow = Player->IsEngineer();
	const int32 Tier = bShow ? GetPouchTier() : -1;
	// Any armour (Glutpanzer 16.11., in general since Boris 26.11.: "bei Rüstungen den Rucksack entfernen"): a helmet or hood
	// takes the place of the goggles, a chest the place of the backpack, the legs bring their own belt
	const auto IsPanzer = [this](EVaelArmorPlace Place)
	{
		const FVaelGear* Gear = GetWorn(Place).IsNone() ? nullptr : VaelEngineerGear::Find(GetWorn(Place));
		return Gear != nullptr && !Gear->Set.IsNone();
	};
	// the Langfinger-Kluft (29.11.) leaves the face free: its hood is pushed back and the Spürbrille sits up on the brow
	const bool bBrow = bShow && HasLangfinger();
	const bool bGoggles = bShow && ((HasBuilt(VaelEngineerGear::Goggles) && !IsPanzer(EVaelArmorPlace::Head)) || bBrow);
	const bool bPack = bShow && !IsPanzer(EVaelArmorPlace::Chest);
	// the ring of pouches is cut for the bare body and stood out of the Glutpanzer's thick belt: its legs wear their own belt
	const bool bPouchBelt = bShow && !IsPanzer(EVaelArmorPlace::Legs);
	// the goggles are fitted to the head they sit on: a new look (man, woman) sets them anew
	const int32 Look = GetPlayer() != nullptr ? GetPlayer()->GetBaseLook() : 0;
	if (bBrow != bShownGogglesOnBrow || Look != ShownGogglesLook)
	{
		bShownGogglesOnBrow = bBrow;
		ShownGogglesLook = Look;
		bShownGoggles = !bGoggles;
	}
	if (Tier == ShownPouchTier && bGoggles == bShownGoggles && bShow == bShownPack && bPack == bShownBackpack && bPouchBelt == bShownPouchBelt && (!bGoggles || GetGlass() == ShownGlass))
	{
		return;
	}
	ShownPouchTier = Tier;
	bShownGoggles = bGoggles;
	bShownPack = bShow;
	bShownBackpack = bPack;
	bShownPouchBelt = bPouchBelt;
	if (!bShow)
	{
		for (UStaticMeshComponent* Piece : { PackMesh.Get(), PouchMesh.Get(), GogglesMesh.Get() })
		{
			if (Piece != nullptr)
			{
				Piece->SetVisibility(false);
			}
		}
		return;
	}
	// In actor space: the capsule middle is the origin, +X ahead; the back at chest height, the belt at the hip, the goggles on the brow
	const float Half = Player->GetSimpleCollisionHalfHeight();
	PackMesh = AttachPiece(PackMesh, TEXT("EngineerPack"), TEXT("SM_Ing_Rucksack"), TEXT("spine_04"),
		FTransform(FRotator(0.0f, 180.0f, 0.0f), FVector(-7.0f, 0.0f, Half * 0.22f + 8.0f)));
	if (PackMesh != nullptr)
	{
		PackMesh->SetVisibility(bPack);
	}
	const TCHAR* Pouches[] = { TEXT("SM_Ing_Beutel_Leder"), TEXT("SM_Ing_Beutel_Panzer"), TEXT("SM_Ing_Beutel_Seide") };
	PouchMesh = AttachPiece(PouchMesh, TEXT("EngineerPouches"), Pouches[FMath::Clamp(Tier, 0, 2)], TEXT("pelvis"),
		FTransform(FRotator::ZeroRotator, FVector(0.0f, 0.0f, Half * 0.02f)));
	if (PouchMesh != nullptr)
	{
		PouchMesh->SetVisibility(bPouchBelt);
	}
	if (bGoggles && AttachQuartzGoggles())
	{
		// the Quarzbrille sits on his face (25.11., on the Tripo head since 10.12.2026)
	}
	else if (bGoggles)
	{
		// the head may not be there yet: look again on the next update
		bShownGoggles = false;
		const USkeletalMeshComponent* Body = Player->GetMesh();
		const FVector Head = Body->DoesSocketExist(TEXT("head")) ? Body->GetSocketTransform(TEXT("head"), RTS_Actor).GetLocation() : FVector(0.0f, 0.0f, Half * 0.8f);
		GogglesMesh = AttachPiece(GogglesMesh, TEXT("EngineerGoggles"), TEXT("SM_Ing_Brille"), TEXT("head"),
			FTransform(FRotator::ZeroRotator, Head + FVector(-1.0f, 0.0f, 5.0f)));
	}
	else if (GogglesMesh != nullptr)
	{
		GogglesMesh->SetVisibility(false);
	}
}

void UVaelEngineerComponent::UpdateBaseCovered()
{
	AVaelCharacter* Player = GetPlayer();
	if (Player == nullptr)
	{
		return;
	}
	const bool bOwnBody = Player->IsEngineer();
	const auto Covered = [this, bOwnBody](EVaelArmorPlace Place) { return bOwnBody && CoveredPlaces.Contains(Place); };
	USkeletalMeshComponent* Base = Player->GetMesh();
	// Boris 11.12.2026: a set is worn only whole and then replaces all of him; he shows only where it leaves something free (the
	// face under the pushed-back Langfinger hood: that set has no Kopf piece). The body hides but keeps animating: the armour
	// bodies, the head and everything he carries hang on its bones.
	const bool bHideBody = Covered(EVaelArmorPlace::Chest) && Covered(EVaelArmorPlace::Arms) && Covered(EVaelArmorPlace::Legs);
	if (bHideBody && Base->IsVisible())
	{
		Base->SetVisibility(false, false);
		Base->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		bBaseHidden = true;
	}
	else if (!bHideBody && bBaseHidden)
	{
		bBaseHidden = false;
		Base->VisibilityBasedAnimTickOption = Player->GetClass()->GetDefaultObject<AVaelCharacter>()->GetMesh()->VisibilityBasedAnimTickOption;
		Base->SetVisibility(true, false);
	}
	// face and hair under the helmet
	if (USkeletalMeshComponent* Head = Player->GetHeadMesh())
	{
		const bool bShow = !Covered(EVaelArmorPlace::Head);
		if (Head->IsVisible() != bShow)
		{
			Head->SetVisibility(bShow, false);
		}
		// a whole set that leaves the face free (Langfinger) has a high collar: the head rises out of it a little, else he
		// looks as if he had no neck (Boris 11.12.2026); the seam at the neck stays under the collar
		const bool bFree = bHideBody && bShow;
		// and without his shirt collar, which would stick out of the fur
		Player->SetEngineerFreeHead(bFree);
		const FVector Lift(0.0f, 0.0f, bFree ? FreeHeadLift[Player->GetBaseLook() == 1 ? 1 : 0] : 0.0f);
		if (!Head->GetRelativeLocation().Equals(Lift, 0.01f))
		{
			Head->SetRelativeLocation(Lift);
		}
	}
}

bool UVaelEngineerComponent::AttachQuartzGoggles()
{
	// The Quarzbrille (Tools/Ingenieur/vael_ingenieur_werkstuecke.py, VAEL_ING_BRILLE) is built round the point between the
	// eyes, +X ahead, +Z up. It hangs on the head bone of his Tripo head (10.12.2026), which has no eye bones: the point between
	// the eyes is measured (TripoEyePoint) in its reference pose (+Y ahead), so it follows every turn and nod of the head and
	// rises with the head out of a high collar.
	AVaelCharacter* Player = GetPlayer();
	// the Tripo goggles (26.11., Tools/Ingenieur/vael_tripo_werkstuecke.py, same origin and axes) before the Blender ones
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vael/Characters/Ingenieur/Werkstuecke/SM_Ing_Quarzbrille_Tripo.SM_Ing_Quarzbrille_Tripo"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Mesh == nullptr)
	{
		Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vael/Characters/Ingenieur/Werkstuecke/SM_Ing_Quarzbrille.SM_Ing_Quarzbrille"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	USkeletalMeshComponent* OnMesh = Player != nullptr && Player->IsEngineer() ? Player->GetHeadMesh() : nullptr;
	const USkeletalMesh* FaceMesh = OnMesh != nullptr ? OnMesh->GetSkeletalMeshAsset() : nullptr;
	if (Mesh == nullptr || FaceMesh == nullptr)
	{
		return false;
	}
	const FReferenceSkeleton& Skeleton = FaceMesh->GetRefSkeleton();
	const auto InComponent = [&Skeleton](FName Bone, FTransform& Out)
	{
		const int32 BoneIndex = Skeleton.FindBoneIndex(Bone);
		if (BoneIndex == INDEX_NONE)
		{
			return false;
		}
		Out = FTransform::Identity;
		for (int32 Index = BoneIndex; Index != INDEX_NONE; Index = Skeleton.GetParentIndex(Index))
		{
			Out = Out * Skeleton.GetRefBonePose()[Index];
		}
		return true;
	};
	FTransform Head;
	if (!InComponent(TEXT("head"), Head))
	{
		return false;
	}
	FTransform OnFace(FRotationMatrix::MakeFromXZ(FVector(0.0f, 1.0f, 0.0f), FVector::UpVector).ToQuat(), TripoEyePoint + QuartzGogglesOffset);
	if (bShownGogglesOnBrow)
	{
		// pushed up on the brow (Langfinger-Kluft), the lenses tilted to the sky: the goggles with the band laid round his head
		// (11.12.2026, Tools/Ingenieur/vael_quarzbrille_stirn.py, made for this very place on his man's or her woman's head)
		const TCHAR* Fitted = Player->GetBaseLook() == 1
			? TEXT("/Game/Vael/Characters/Ingenieur/Werkstuecke/SM_Ing_Quarzbrille_Stirn_Frau.SM_Ing_Quarzbrille_Stirn_Frau")
			: TEXT("/Game/Vael/Characters/Ingenieur/Werkstuecke/SM_Ing_Quarzbrille_Stirn_Mann.SM_Ing_Quarzbrille_Stirn_Mann");
		if (UStaticMesh* OnBrow = LoadObject<UStaticMesh>(nullptr, Fitted, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Mesh = OnBrow;
		}
		OnFace.SetLocation(OnFace.GetLocation() + TripoBrowOffset + FVector(TripoBrowShift[Player->GetBaseLook() == 1 ? 1 : 0], 0.0f, 0.0f));
		OnFace.SetRotation(OnFace.GetRotation() * FRotator(TripoBrowPitch, 0.0f, 0.0f).Quaternion());
	}
	if (GogglesMesh == nullptr)
	{
		GogglesMesh = NewObject<UStaticMeshComponent>(Player, TEXT("EngineerGoggles"));
		GogglesMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GogglesMesh->SetCastShadow(true);
		GogglesMesh->RegisterComponent();
	}
	GogglesMesh->AttachToComponent(OnMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("head"));
	FTransform Relative = OnFace.GetRelativeTransform(Head);
	Relative.SetScale3D(FVector::OneVector);
	GogglesMesh->SetRelativeTransform(Relative);
	if (GogglesMesh->GetStaticMesh() != Mesh)
	{
		GogglesMesh->SetStaticMesh(Mesh);
		// The workshop colours are warm bronze and ember; the goggles want dark slag iron, smoky quartz with a warm rim and a
		// band of silver grass
		struct FTint { const TCHAR* Slot; const TCHAR* Material; const TCHAR* Param; FLinearColor Color; const TCHAR* Param2; FLinearColor Color2; };
		static const FTint Tints[] =
		{
			{ TEXT("Metall"), TEXT("/Game/Vael/Refugium/Glutkammer/Probe/M_GK_Metall.M_GK_Metall"), TEXT("Farbe"), FLinearColor(0.085f, 0.08f, 0.075f), nullptr, FLinearColor::Black },
			{ TEXT("Glut"), TEXT("/Game/Vael/Refugium/Glutkammer/Probe/M_GK_Glas.M_GK_Glas"), TEXT("Farbe"), FLinearColor(0.05f, 0.035f, 0.025f), TEXT("Rand"), FLinearColor(0.7f, 0.38f, 0.12f) },
			{ TEXT("Faden"), TEXT("/Game/Vael/Refugium/Glutkammer/Probe/M_GK_Faden.M_GK_Faden"), TEXT("Farbe"), FLinearColor(0.13f, 0.14f, 0.12f), nullptr, FLinearColor::Black },
		};
		for (const FTint& Tint : Tints)
		{
			const int32 Index = GogglesMesh->GetMaterialIndex(Tint.Slot);
			UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, Tint.Material, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (Index == INDEX_NONE || Base == nullptr)
			{
				continue;
			}
			UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Base, GogglesMesh);
			Dynamic->SetVectorParameterValue(Tint.Param, Tint.Color);
			if (Tint.Param2 != nullptr)
			{
				Dynamic->SetVectorParameterValue(Tint.Param2, Tint.Color2);
			}
			GogglesMesh->SetMaterial(Index, Dynamic);
		}
		ShownGlass = FName(TEXT("-"));
	}
	// The glass of the Tripo goggles (slot "Glas", Tools/Ingenieur/vael_tripo_werkstuecke.py) in the colour of the glass in the
	// frame: smoky quartz, the red-glowing Waermeglas, the smoke-grey Rauchglas, the violet shimmer of the Aderglas
	const FName Glass = GetGlass();
	const int32 GlassSlot = GogglesMesh->GetMaterialIndex(TEXT("Glas"));
	if (Glass != ShownGlass && GlassSlot != INDEX_NONE)
	{
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Vael/Refugium/Glutkammer/Probe/M_GK_Glas.M_GK_Glas"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			FLinearColor Color(0.05f, 0.035f, 0.025f);
			FLinearColor Rim(0.35f, 0.19f, 0.06f);
			if (Glass == VaelEngineerGear::GlassHeat)
			{
				Color = FLinearColor(0.3f, 0.05f, 0.01f);
				Rim = FLinearColor(1.6f, 0.45f, 0.06f);
			}
			else if (Glass == VaelEngineerGear::GlassSmoke)
			{
				Color = FLinearColor(0.035f, 0.035f, 0.04f);
				Rim = FLinearColor(0.3f, 0.3f, 0.34f);
			}
			else if (Glass == VaelEngineerGear::GlassVein)
			{
				Color = FLinearColor(0.07f, 0.015f, 0.11f);
				Rim = FLinearColor(0.8f, 0.2f, 1.4f);
			}
			UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Base, GogglesMesh);
			Dynamic->SetVectorParameterValue(TEXT("Farbe"), Color);
			Dynamic->SetVectorParameterValue(TEXT("Rand"), Rim);
			GogglesMesh->SetMaterial(GlassSlot, Dynamic);
		}
	}
	ShownGlass = Glass;
	GogglesMesh->SetVisibility(true);
	return true;
}

void UVaelEngineerComponent::UpdateWeaponMesh()
{
	AVaelCharacter* Player = GetPlayer();
	if (Player == nullptr)
	{
		return;
	}
	// the whole Aschenjaeger throws the Doppelsichel from the hip instead (26.11.): no weapon in the hand
	const bool bShow = Player->IsEngineer() && !UsesDoubleSickle() && !UsesBroodGun();
	const FName Branch = GetBranch(Weapon);
	const FName Wanted = bShow ? (Branch.IsNone() ? Weapon : Branch) : NAME_None;
	// the Panzerschleuder on the forearm takes the place of the Zwille in the fist
	const bool bArm = bShow && UsesArmSling();
	if (ArmSlingBracer != nullptr)
	{
		ArmSlingBracer->SetVisibility(bArm);
		ArmSlingFork->SetVisibility(bArm);
	}
	// the Panzerschleuder's bracer takes the place of the Glutpanzer's left forearm plates (Boris 16.11.)
	if (GlutpanzerBodies.IsValidIndex(4) && GlutpanzerBodies[4] != nullptr && GlutpanzerBodies[4]->GetSkeletalMeshAsset() != nullptr)
	{
		// only under the Glutpanzer's own arms (the component keeps its mesh while another set is worn)
		const FVaelGear* ArmsGear = GetWorn(EVaelArmorPlace::Arms).IsNone() ? nullptr : VaelEngineerGear::Find(GetWorn(EVaelArmorPlace::Arms));
		const bool bForearm = !bArm && ArmsGear != nullptr && ArmsGear->Set == FName(TEXT("Schwarzglut"))
			&& GlutpanzerBodies.IsValidIndex(2) && GlutpanzerBodies[2] != nullptr && GlutpanzerBodies[2]->IsVisible();
		if (GlutpanzerBodies[4]->IsVisible() != bForearm)
		{
			GlutpanzerBodies[4]->SetVisibility(bForearm);
		}
	}
	if (Wanted == ShownWeapon && bArm == bShownArmSling && (WeaponMesh == nullptr || WeaponMesh->IsVisible() == (bShow && !bArm)))
	{
		return;
	}
	ShownWeapon = Wanted;
	bShownArmSling = bArm;
	if (bArm)
	{
		if (WeaponMesh != nullptr)
		{
			WeaponMesh->SetVisibility(false);
		}
		if (ArmSlingBracer == nullptr)
		{
			const auto Make = [Player](const TCHAR* Name, const TCHAR* Piece)
			{
				UStaticMeshComponent* Each = NewObject<UStaticMeshComponent>(Player, Name);
				Each->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Each->SetCastShadow(true);
				Each->ComponentTags.Add(TEXT("VaelKeinZeichen"));
				Each->SetUsingAbsoluteLocation(true);
				Each->SetUsingAbsoluteRotation(true);
				Each->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Vael/Characters/Ingenieur/Werkstuecke/%s.%s"), Piece, Piece), nullptr, LOAD_NoWarn | LOAD_Quiet));
				Each->RegisterComponent();
				return Each;
			};
			ArmSlingBracer = Make(TEXT("EngineerArmSlingBracer"), TEXT("SM_Ing_Panzerschleuder_Schiene"));
			ArmSlingFork = Make(TEXT("EngineerArmSlingFork"), TEXT("SM_Ing_Panzerschleuder_Gabel"));
		}
		ArmSlingBracer->SetVisibility(true);
		ArmSlingFork->SetVisibility(true);
		return;
	}
	if (!bShow)
	{
		if (WeaponMesh != nullptr)
		{
			WeaponMesh->SetVisibility(false);
		}
		return;
	}
	if (WeaponMesh == nullptr)
	{
		WeaponMesh = NewObject<UStaticMeshComponent>(Player, TEXT("EngineerWeapon"));
		WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		WeaponMesh->SetCastShadow(true);
		WeaponMesh->RegisterComponent();
	}
	// In the right hand; the pieces have their grip at the origin, the shot along +X. The Zwille is held in the left hand
	// and placed every frame by UpdateSling
	if (Weapon != VaelEngineerGear::Sling)
	{
		const FName Socket = Player->GetMesh()->DoesSocketExist(TEXT("hand_r")) ? FName(TEXT("hand_r")) : NAME_None;
		WeaponMesh->AttachToComponent(Player->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
		WeaponMesh->SetRelativeLocation(FVector(-6.0f, 3.0f, 0.0f));
		WeaponMesh->SetRelativeRotation(FRotator(0.0f, 90.0f, 90.0f));
	}
	else
	{
		WeaponMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		WeaponMesh->SetUsingAbsoluteLocation(true);
		WeaponMesh->SetUsingAbsoluteRotation(true);
	}
	FString Name = Wanted.ToString();
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Vael/Characters/Ingenieur/Werkstuecke/SM_Ing_%s.SM_Ing_%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Mesh == nullptr)
	{
		Name = Weapon.ToString();
		Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Vael/Characters/Ingenieur/Werkstuecke/SM_Ing_%s.SM_Ing_%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	// each tier a little bigger and heavier
	WeaponMesh->SetRelativeScale3D(FVector(1.0f + 0.06f * GetWeaponTier(Weapon)));
	WeaponMesh->SetStaticMesh(Mesh);
	WeaponMesh->SetVisibility(Mesh != nullptr);
}

// ---------------------------------------------------------------- Building

UVaelEngineerComponent::EBuildBlock UVaelEngineerComponent::GetBuildBlock(const FVaelGear& Gear, bool bAtWorkbench) const
{
	const bool bLasting = Gear.Kind == EVaelGearKind::Weapon || Gear.Kind == EVaelGearKind::Armor || Gear.Kind == EVaelGearKind::Tool || Gear.IsKeptDevice();
	if (bLasting && Built.Contains(Gear.Id))
	{
		return EBuildBlock::Built;
	}
	if (!Gear.Requires.IsNone() && !Built.Contains(Gear.Requires) && GetCarried(Gear.Requires) + GetStock(Gear.Requires) <= 0)
	{
		return EBuildBlock::NeedsFirst;
	}
	if (!Gear.UpgradeOf.IsNone() && GetWeaponTier(Gear.UpgradeOf) < Gear.Tier - 1)
	{
		return EBuildBlock::NeedsFirst;
	}
	if (!KnowsRecipe(Gear))
	{
		return VaelEngineerIdeas::FindForGear(Gear.Id) != nullptr ? EBuildBlock::NeedsIdea : EBuildBlock::NeedsPlan;
	}
	if (Gear.IsFormula() && !Formulas.Contains(Gear.Id))
	{
		return EBuildBlock::Unknown;
	}
	if (!bAtWorkbench && !Gear.bField)
	{
		return EBuildBlock::NeedsWorkbench;
	}
	const AVaelCharacter* Player = GetPlayer();
	const UVaelMaterialBag* Bag = Player != nullptr ? Player->GetMaterialBag() : nullptr;
	for (const FVaelGearCost& Cost : Gear.Costs)
	{
		const UVaelMaterial* Material = VaelEngineerGear::LoadMaterial(Cost.Material);
		if (Bag == nullptr || Material == nullptr || Bag->GetCount(Material) < Cost.Count)
		{
			return EBuildBlock::Materials;
		}
	}
	return EBuildBlock::Ok;
}

bool UVaelEngineerComponent::Build(FName Id, bool bAtWorkbench)
{
	const FVaelGear* Gear = VaelEngineerGear::Find(Id);
	AVaelCharacter* Player = GetPlayer();
	if (Gear == nullptr || Player == nullptr || GetBuildBlock(*Gear, bAtWorkbench) != EBuildBlock::Ok)
	{
		return false;
	}
	for (const FVaelGearCost& Cost : Gear->Costs)
	{
		Player->GetMaterialBag()->RemoveMaterial(VaelEngineerGear::LoadMaterial(Cost.Material), Cost.Count);
	}

	switch (Gear->Kind)
	{
	case EVaelGearKind::Weapon:
		Built.Add(Id);
		if (Gear->UpgradeOf.IsNone())
		{
			Weapon = Id;
		}
		else
		{
			// an upgrade: the tier rises, a branch of tier 1 sets the effect and the look of the weapon
			SetWeaponTier(Gear->UpgradeOf, FMath::Max(GetWeaponTier(Gear->UpgradeOf), Gear->Tier));
			if (Gear->Tier == 1)
			{
				WeaponBranches.Add(Gear->UpgradeOf, Id);
			}
			Weapon = Gear->UpgradeOf;
			ShownWeapon = NAME_None;
		}
		break;
	case EVaelGearKind::Armor:
		Built.Add(Id);
		// a shield goes on at once; a set only when its last piece is built and nothing of it is worn yet
		// a stage II set goes on over its stage I as soon as its last piece is built (26.11.)
		{
			const FVaelGear* There = GetWorn(Gear->Place).IsNone() ? nullptr : VaelEngineerGear::Find(GetWorn(Gear->Place));
			const bool bFree = There == nullptr || (Gear->SetStage > 1 && There->Set == Gear->Set && There->SetStage < Gear->SetStage);
			if (bFree && (Gear->Place == EVaelArmorPlace::Shield || CountSetBuilt(Gear->Set, Gear->SetStage) == GetSetPieces(Gear->Set, Gear->SetStage).Num()))
			{
				Wear(Id);
			}
		}
		break;
	case EVaelGearKind::Tool:
		Built.Add(Id);
		break;
	case EVaelGearKind::Refine:
		// A Werkstoff goes into the material bag
		if (const UVaelMaterial* Made = VaelEngineerGear::LoadMaterial(Gear->Output))
		{
			Player->GetMaterialBag()->AddMaterial(Made, Gear->OutputCount);
		}
		else
		{
			UE_LOG(LogVael, Warning, TEXT("Engineer: the material %s of %s is missing"), *Gear->Output.ToString(), *Id.ToString());
		}
		break;
	default:
	{
		// A kind of shot that has no pocket yet goes into the backpack when every pocket is taken
		const bool bPocket = Gear->Kind != EVaelGearKind::Ammo || IsInPocket(Id) || HasFreePocket();
		if (Gear->Kind == EVaelGearKind::Ammo && bPocket)
		{
			Pockets.AddUnique(Id);
		}
		const int32 Room = bPocket ? FMath::Max(GetCarryLimit(*Gear) - GetCarried(Id), 0) : 0;
		const int32 IntoPouch = FMath::Min(Room, Gear->Batch);
		Carried.FindOrAdd(Id) += IntoPouch;
		if (Gear->Batch > IntoPouch)
		{
			Stock.FindOrAdd(Id) += Gear->Batch - IntoPouch;
		}
		if (Gear->IsKeptDevice())
		{
			Built.Add(Id);
		}
		if (Gear->Kind == EVaelGearKind::Device && Device.IsNone())
		{
			Device = Id;
		}
		break;
	}
	}

	LastBuilt = Id;
	if (Id == VaelEngineerGear::GlassHeat || Id == VaelEngineerGear::GlassSmoke || Id == VaelEngineerGear::GlassVein)
	{
		// the new glass goes into the frame
		WornGlass = Id;
	}
	LastBuiltTime = Now();
	UVaelCombatTextSubsystem::PostPickup(Player, FText::Format(LOCTEXT("Built", "Gebaut: {0}"), Gear->Name), Gear->Color);
	UVaelSaveSubsystem::RequestSave(Player);
	UE_LOG(LogVael, Log, TEXT("Engineer: %s builds %s (pouch %d, stock %d)"), *Player->GetName(), *Id.ToString(), GetCarried(Id), GetStock(Id));
	return true;
}

void UVaelEngineerComponent::Restock()
{
	int32 Moved = 0;
	for (TPair<FName, int32>& Entry : Stock)
	{
		const FVaelGear* Gear = VaelEngineerGear::Find(Entry.Key);
		if (Gear == nullptr || Entry.Value <= 0 || (Gear->Kind == EVaelGearKind::Ammo && !IsInPocket(Entry.Key)))
		{
			continue;
		}
		const int32 Room = FMath::Max(GetCarryLimit(*Gear) - GetCarried(Entry.Key), 0);
		const int32 Take = FMath::Min(Room, Entry.Value);
		Carried.FindOrAdd(Entry.Key) += Take;
		Entry.Value -= Take;
		Moved += Take;
	}
	if (Moved > 0)
	{
		UVaelCombatTextSubsystem::PostReaction(GetOwner(), FText::Format(LOCTEXT("Restocked", "Taschen aufgefüllt ({0})"), Moved));
	}
}

bool UVaelEngineerComponent::HasBuilt(FName Id) const
{
	return Built.Contains(Id);
}

int32 UVaelEngineerComponent::GetCarried(FName Id) const
{
	const int32* Count = Carried.Find(Id);
	return Count != nullptr ? *Count : 0;
}

int32 UVaelEngineerComponent::GetStock(FName Id) const
{
	const int32* Count = Stock.Find(Id);
	return Count != nullptr ? *Count : 0;
}

int32 UVaelEngineerComponent::GetPouchTier() const
{
	return HasBuilt(VaelEngineerGear::PouchSilk) ? 2 : HasBuilt(VaelEngineerGear::PouchArmor) ? 1 : 0;
}

int32 UVaelEngineerComponent::GetCarryLimit(const FVaelGear& Gear) const
{
	// the Langfinger-Kluft (29.11.): pockets all over him, ten more per stack and one more device
	const int32 Tier = GetPouchTier();
	const int32 Extra = HasLangfinger() ? 1 : 0;
	return Gear.Kind == EVaelGearKind::Ammo ? 20 + 10 * Tier + 10 * Extra : Gear.IsKeptDevice() ? 1 : Gear.Kind == EVaelGearKind::Device ? 2 + Tier + Extra : 1;
}

bool UVaelEngineerComponent::HasLangfinger() const
{
	const AVaelCharacter* Player = GetPlayer();
	return Player != nullptr && Player->IsEngineer() && CountSet(TEXT("Langfinger")) >= 4;
}

bool UVaelEngineerComponent::ReachIntoPocket(FName Empty)
{
	// Griff in die Tasche (Langfinger-Kluft, 29.11.): a kind runs out and none is left behind it, so he takes the next pocket
	// that still holds something, without a pause
	if (!HasLangfinger() || Pockets.Num() == 0)
	{
		return false;
	}
	const int32 Start = FMath::Max(Pockets.IndexOfByKey(Empty), -1);
	for (int32 Step = 1; Step <= Pockets.Num(); ++Step)
	{
		const FName Next = Pockets[(Start + Step + Pockets.Num()) % Pockets.Num()];
		if (Next != Empty && GetCarried(Next) > 0)
		{
			Ammo = Next;
			++PocketReaches;
			if (AVaelCharacter* Player = GetPlayer())
			{
				UVaelCombatTextSubsystem::PostReaction(Player, FText::Format(LOCTEXT("ReachPocket", "Griff in die Tasche: {0}"), GetAmmoName()));
			}
			return true;
		}
	}
	return false;
}

bool UVaelEngineerComponent::DeliverSupply(AVaelCharacter* Mate, FName ShotAmmo, float Damage)
{
	const FVaelGear* Gear = VaelEngineerGear::Find(ShotAmmo);
	if (Mate == nullptr || Gear == nullptr || !HasLangfinger())
	{
		return false;
	}
	FText Arrived;
	if (Mate->IsEngineer() && Mate->GetEngineer() != nullptr)
	{
		Mate->GetEngineer()->ReceiveSupply(ShotAmmo);
		Arrived = FText::Format(LOCTEXT("SupplyCaught", "{0} gefangen"), Gear->Name);
	}
	else if (Gear->Effect == EVaelAmmoEffect::Heal || Gear->Effect == EVaelAmmoEffect::HealTime)
	{
		// a healing charge bursts on him: it heals the players around, hurts nobody
		ApplyBurst(Mate->GetActorLocation(), ShotAmmo, Damage);
		Arrived = FText::Format(LOCTEXT("SupplyHealed", "{0} angekommen"), Gear->Name);
	}
	else
	{
		return false;
	}
	++SuppliesGiven;
	UVaelCombatTextSubsystem::PostPickup(Mate, Arrived, GetAmmoColor());
	UE_LOG(LogVael, Log, TEXT("Engineer: Versorgungsschuss %s to %s"), *ShotAmmo.ToString(), *Mate->GetName());
	return true;
}

void UVaelEngineerComponent::ReceiveSupply(FName ShotAmmo)
{
	if (VaelEngineerGear::Find(ShotAmmo) == nullptr)
	{
		return;
	}
	// it goes into his pouch, past the limit by one at most; the rest of the day it is his like any other
	Carried.FindOrAdd(ShotAmmo) += 1;
	if (Ammo == VaelEngineerGear::Standard)
	{
		Ammo = ShotAmmo;
	}
}

void UVaelEngineerComponent::AddPlan(FName Id)
{
	if (VaelEngineerGear::Find(Id) != nullptr)
	{
		Plans.Add(Id);
	}
}

int32 UVaelEngineerComponent::RollThiefLuck(const UVaelMaterial* Material) const
{
	if (Material == nullptr || !HasLangfinger())
	{
		return 0;
	}
	// Diebesglück (Boris 29.11.: "noch mehr verstärken"): one more of everything he takes up, rare things less often
	const float Chance = Material->Rarity >= EVaelRarity::Rare ? 0.10f : 0.25f;
	return FMath::FRand() < Chance ? 1 : 0;
}

// ---------------------------------------------------------------- Weapon and shot

const FVaelGear* UVaelEngineerComponent::GetWeapon() const
{
	const FVaelGear* Found = VaelEngineerGear::Find(Weapon);
	return Found != nullptr ? Found : VaelEngineerGear::Find(VaelEngineerGear::Sling);
}

void UVaelEngineerComponent::CycleWeapon()
{
	TArray<FName> Weapons;
	for (const FVaelGear& Gear : VaelEngineerGear::GetAll())
	{
		if (Gear.Kind == EVaelGearKind::Weapon && Gear.UpgradeOf.IsNone() && Built.Contains(Gear.Id))
		{
			Weapons.Add(Gear.Id);
		}
	}
	if (Weapons.Num() < 2)
	{
		return;
	}
	Weapon = Weapons[(Weapons.IndexOfByKey(Weapon) + 1) % Weapons.Num()];
	// Taking up the other weapon takes a moment
	LastShot = FMath::Max(LastShot, Now() - GetInterval() + 0.3f);
	if (const FVaelGear* Gear = GetWeapon())
	{
		UVaelCombatTextSubsystem::PostPickup(GetOwner(), Gear->Name, Gear->Color);
	}
}

FText UVaelEngineerComponent::GetAmmoName() const
{
	if (const FVaelGear* Gear = Ammo != VaelEngineerGear::Standard ? VaelEngineerGear::Find(Ammo) : nullptr)
	{
		return Gear->Name;
	}
	const FVaelGear* WeaponGear = GetWeapon();
	return WeaponGear != nullptr ? WeaponGear->StandardShot : FText::GetEmpty();
}

FLinearColor UVaelEngineerComponent::GetAmmoColor() const
{
	const FVaelGear* Gear = Ammo != VaelEngineerGear::Standard ? VaelEngineerGear::Find(Ammo) : nullptr;
	return Gear != nullptr ? Gear->Color : FLinearColor(0.55f, 0.5f, 0.45f);
}

TArray<FName> UVaelEngineerComponent::GetAmmoChoices() const
{
	// Only what sits in the pockets of the Werkrolle can be loaded in a fight
	TArray<FName> Shots = { VaelEngineerGear::Standard };
	for (const FName Kind : Pockets)
	{
		if (GetCarried(Kind) > 0)
		{
			Shots.Add(Kind);
		}
	}
	return Shots;
}

void UVaelEngineerComponent::CycleAmmo(int32 Step)
{
	const TArray<FName> Shots = GetAmmoChoices();
	const FName From = IsGrabbing() ? GrabAmmo : Ammo;
	const int32 Current = FMath::Max(Shots.IndexOfByKey(From), 0);
	BeginGrab(Shots[(Current + Step + Shots.Num()) % Shots.Num()]);
}

void UVaelEngineerComponent::PickAmmo(FName Id)
{
	if (Id.IsNone() || (Id != VaelEngineerGear::Standard && GetCarried(Id) + GetStock(Id) <= 0) || Id == (IsGrabbing() ? GrabAmmo : Ammo))
	{
		return;
	}
	BeginGrab(Id);
}

void UVaelEngineerComponent::BeginGrab(FName Id)
{
	LastCycle = Now();
	if (Id == VaelEngineerGear::Standard || Id.IsNone())
	{
		// stones, arrows and bolts are always at hand
		GrabAmmo = NAME_None;
		Ammo = VaelEngineerGear::Standard;
		return;
	}
	GrabAmmo = Id;
	bGrabFromPack = GetCarried(Id) <= 0;
	GrabStart = Now();
	GrabEnd = Now() + (bGrabFromPack ? 1.2f : 0.35f);
}

float UVaelEngineerComponent::GetGrabFraction() const
{
	return IsGrabbing() ? FMath::Clamp((Now() - GrabStart) / FMath::Max(GrabEnd - GrabStart, 0.01f), 0.0f, 1.0f) : 0.0f;
}

void UVaelEngineerComponent::OnHurt()
{
	if (IsGrabbing() && bGrabFromPack)
	{
		GrabAmmo = NAME_None;
		UVaelCombatTextSubsystem::PostReaction(GetOwner(), LOCTEXT("GrabLost", "Griff unterbrochen"));
	}
}

float UVaelEngineerComponent::GetInterval() const
{
	// the Glutkrone's sack shoots like the sling, at full heat twice as fast (Boris 11.12.)
	const bool bSack = IsColossus();
	const FVaelGear* Gear = bSack ? VaelEngineerGear::Find(VaelEngineerGear::Sling) : GetWeapon();
	const float Base = Gear != nullptr ? Gear->Interval : 0.6f;
	const FVaelGear* Branch = Gear != nullptr && !bSack && !GetBranch(Gear->Id).IsNone() ? VaelEngineerGear::Find(GetBranch(Gear->Id)) : nullptr;
	return Base * (Branch != nullptr ? Branch->IntervalScale : 1.0f) * (CountSet(TEXT("Russfeder")) >= 4 ? 0.8f : 1.0f) * (bSack && GetHeatStage() >= 3 ? 0.5f : 1.0f);
}

float UVaelEngineerComponent::GetReloadLeft() const
{
	return FMath::Max3(LastShot + GetInterval() - Now(), ReloadEnd - Now(), 0.0f);
}

FName UVaelEngineerComponent::GetBranch(FName WeaponId) const
{
	const FName* Branch = WeaponBranches.Find(WeaponId);
	return Branch != nullptr ? *Branch : NAME_None;
}

FName UVaelEngineerComponent::FindPlan(float Chance)
{
	if (FMath::FRand() >= Chance)
	{
		return NAME_None;
	}
	TArray<const FVaelGear*> Unknown;
	for (const FVaelGear& Gear : VaelEngineerGear::GetAll())
	{
		if (Gear.bNeedsPlan && !Plans.Contains(Gear.Id) && !KnowsRecipe(Gear))
		{
			Unknown.Add(&Gear);
		}
	}
	if (Unknown.IsEmpty())
	{
		return NAME_None;
	}
	const FVaelGear* Found = Unknown[FMath::RandRange(0, Unknown.Num() - 1)];
	Plans.Add(Found->Id);
	UVaelCombatTextSubsystem::PostPickup(GetOwner(), FText::Format(LOCTEXT("PlanFound", "Bauplan gefunden: {0}"), Found->Name), FLinearColor(0.95f, 0.8f, 0.45f));
	UVaelSaveSubsystem::RequestSave(GetOwner());
	UE_LOG(LogVael, Log, TEXT("Engineer: finds the blueprint of %s"), *Found->Id.ToString());
	return Found->Id;
}

void UVaelEngineerComponent::LearnAllPlans()
{
	LearnAllIdeas();
	for (const FVaelGear& Gear : VaelEngineerGear::GetAll())
	{
		if (Gear.bNeedsPlan)
		{
			Plans.Add(Gear.Id);
		}
	}
}

bool UVaelEngineerComponent::KnowsRecipe(const FVaelGear& Gear) const
{
	if (Plans.Contains(Gear.Id))
	{
		return true;
	}
	if (const FVaelEngineerIdea* Idea = VaelEngineerIdeas::FindForGear(Gear.Id))
	{
		return Ideas.Contains(Idea->Id);
	}
	return !Gear.bNeedsPlan;
}

void UVaelEngineerComponent::CheckIdeas(bool bTell)
{
	const UVaelCompendiumSubsystem* Compendium = UVaelCompendiumSubsystem::Get(this);
	if (Compendium == nullptr)
	{
		return;
	}
	for (const FVaelEngineerIdea& Idea : VaelEngineerIdeas::GetAll())
	{
		if (!Ideas.Contains(Idea.Id) && Compendium->GetProgress(Idea.Subject).Stage >= Idea.Stage)
		{
			LearnIdea(Idea.Id, bTell);
		}
	}
}

void UVaelEngineerComponent::LearnIdea(FName Id, bool bTell)
{
	const FVaelEngineerIdea* Idea = VaelEngineerIdeas::Find(Id);
	if (Idea == nullptr || Ideas.Contains(Id))
	{
		return;
	}
	Ideas.Add(Id);
	UE_LOG(LogVael, Log, TEXT("Engineer: idea %s (%s, stage %d) unlocks %d recipes"), *Id.ToString(), *Idea->Subject.ToString(), static_cast<int32>(Idea->Stage), Idea->Gear.Num());
	if (!bTell)
	{
		return;
	}
	// The moment of the idea: a word over his head and the card on the HUD (AVaelHUD::DrawEngineerIdea)
	LastIdea = Id;
	LastIdeaTime = Now();
	UVaelCombatTextSubsystem::PostReaction(GetOwner(), LOCTEXT("Idea", "Einfall!"));
	UVaelSaveSubsystem::RequestSave(GetOwner());
}

void UVaelEngineerComponent::LearnAllIdeas()
{
	for (const FVaelEngineerIdea& Idea : VaelEngineerIdeas::GetAll())
	{
		Ideas.Add(Idea.Id);
	}
}

void UVaelEngineerComponent::LearnAllFormulas()
{
	for (const FVaelGear& Gear : VaelEngineerGear::GetAll())
	{
		if (Gear.IsFormula())
		{
			Formulas.Add(Gear.Id);
		}
	}
}

EVaelMixResult UVaelEngineerComponent::Mix(const TArray<FName>& MixParts, FText& OutHint, FName& OutFormula)
{
	OutFormula = NAME_None;
	AVaelCharacter* Player = GetPlayer();
	if (Player == nullptr || MixParts.Num() < 2)
	{
		OutHint = LOCTEXT("MixTwo", "Mindestens zwei Teile: eine Hülle und einen Kern.");
		return EVaelMixResult::Missing;
	}
	const FVaelGear* Formula = VaelEngineerGear::FindFormula(MixParts);
	if (Formula == nullptr)
	{
		OutHint = VaelEngineerGear::GetMixHint(MixParts);
		// Probierbeutel of the whole Langfinger-Kluft (29.11.): a failed try costs nothing anyway, but he learns which part was
		// missing or too much for the nearest formula (one or two parts off)
		if (HasLangfinger())
		{
			const FVaelGear* Nearest = nullptr;
			FName Missing, Extra;
			int32 Best = 3;
			for (const FVaelGear& Gear : VaelEngineerGear::GetAll())
			{
				if (!Gear.IsFormula())
				{
					continue;
				}
				TArray<FName> Own = { Gear.Hull, Gear.Core };
				Own.Append(Gear.Boosters);
				FName OwnMissing, OwnExtra;
				int32 NumMissing = 0, NumExtra = 0;
				for (const FName Part : Own)
				{
					if (!MixParts.Contains(Part)) { ++NumMissing; OwnMissing = Part; }
				}
				for (const FName Part : MixParts)
				{
					if (!Own.Contains(Part)) { ++NumExtra; OwnExtra = Part; }
				}
				const int32 Off = NumMissing + NumExtra;
				// at least two parts right, else it is no "near"
				if (Off < Best && Own.Num() - NumMissing >= 2)
				{
					Best = Off;
					Nearest = &Gear;
					Missing = OwnMissing;
					Extra = OwnExtra;
				}
			}
			const auto NameOf = [](FName Id) { const UVaelMaterial* M = VaelEngineerGear::LoadMaterial(Id); return M != nullptr ? M->DisplayName : FText::FromName(Id); };
			if (Nearest != nullptr && !Missing.IsNone())
			{
				OutHint = FText::Format(LOCTEXT("ProbierMissing", "Probierbeutel: nah dran. Es fehlt noch {0}."), NameOf(Missing));
			}
			else if (Nearest != nullptr && !Extra.IsNone())
			{
				OutHint = FText::Format(LOCTEXT("ProbierExtra", "Probierbeutel: nah dran. {0} gehört nicht hinein."), NameOf(Extra));
			}
		}
		const FString Key = VaelEngineerGear::GetMixKey(MixParts);
		if (Tried.Contains(Key))
		{
			return EVaelMixResult::Tried;
		}
		Tried.Add(Key);
		UVaelSaveSubsystem::RequestSave(Player);
		return EVaelMixResult::Nothing;
	}
	OutFormula = Formula->Id;
	if (Formula->bNeedsPlan && !Plans.Contains(Formula->Id))
	{
		OutHint = LOCTEXT("MixPlan", "Die Teile würden passen, aber ohne Bauplan gelingt es nicht.");
		return EVaelMixResult::Nothing;
	}
	// The parts must be in the bag: what he mixes, he uses
	for (const FVaelGearCost& Cost : Formula->Costs)
	{
		const UVaelMaterial* Material = VaelEngineerGear::LoadMaterial(Cost.Material);
		if (Material == nullptr || Player->GetMaterialBag()->GetCount(Material) < Cost.Count)
		{
			OutHint = LOCTEXT("MixMissing", "Davon fehlt etwas im Beutel.");
			return EVaelMixResult::Missing;
		}
	}
	const bool bNew = !Formulas.Contains(Formula->Id);
	Formulas.Add(Formula->Id);
	// Mixing works wherever he may build shots, so the workbench rules don't hold him back here
	Build(Formula->Id, true);
	if (bNew)
	{
		UVaelCombatTextSubsystem::PostPickup(GetOwner(), FText::Format(LOCTEXT("FormulaFound", "Neue Formel: {0}"), Formula->Name), FLinearColor(0.95f, 0.75f, 0.4f));
		UE_LOG(LogVael, Log, TEXT("Engineer: finds the formula %s"), *Formula->Id.ToString());
	}
	OutHint = VaelEngineerGear::GetEffectText(*Formula);
	return bNew ? EVaelMixResult::Learned : EVaelMixResult::Built;
}

bool UVaelEngineerComponent::PutInPocket(FName Id)
{
	const FVaelGear* Gear = VaelEngineerGear::Find(Id);
	if (Gear == nullptr || Gear->Kind != EVaelGearKind::Ammo || (!IsInPocket(Id) && !HasFreePocket()))
	{
		return false;
	}
	Pockets.AddUnique(Id);
	ReadyFromStock(Id);
	return true;
}

int32 UVaelEngineerComponent::EmptyPocket(FName Id)
{
	const int32 Moved = GetCarried(Id);
	Pockets.Remove(Id);
	if (Moved <= 0)
	{
		return 0;
	}
	Carried.Remove(Id);
	Stock.FindOrAdd(Id) += Moved;
	if (Ammo == Id)
	{
		Ammo = VaelEngineerGear::Standard;
	}
	return Moved;
}

int32 UVaelEngineerComponent::GetWeaponTier(FName Id) const
{
	const int32* Tier = WeaponTiers.Find(Id);
	return Tier != nullptr ? *Tier : 0;
}

void UVaelEngineerComponent::SetWeaponTier(FName Id, int32 Tier)
{
	WeaponTiers.Add(Id, FMath::Max(Tier, 0));
}

float UVaelEngineerComponent::GetTierScale() const
{
	const FVaelGear* Gear = GetWeapon();
	return FMath::Pow(1.18f, static_cast<float>(Gear != nullptr ? GetWeaponTier(Gear->Id) : 0));
}

bool UVaelEngineerComponent::UsesDraw() const
{
	const FVaelGear* Gear = GetWeapon();
	// The bow and the slingshot are drawn while held and loose on release
	// (the Glutkrone pulls nothing: the heat in his plates is the pull of the sack, R2 held fires on, Boris 11.12.)
	return UsesDoubleSickle() || (!IsColossus() && Gear != nullptr && (Gear->Id == VaelEngineerGear::Bow || Gear->Id == VaelEngineerGear::Sling));
}

void UVaelEngineerComponent::StartDraw()
{
	if (bWhirling)
	{
		const AActor* Owner = GetOwner();
		ReleaseWindDevil(Owner->GetActorLocation() + Owner->GetActorForwardVector() * 600.0f, false);
		return;
	}
	// A Doppelsichel on its way home: the button pressed just before it arrives catches it cleanly (the next throw is faster);
	// with one still out he throws the second (26.11., Boris: two at once), with both out there is nothing to throw
	FlyingSickles.RemoveAll([](const TWeakObjectPtr<AVaelDoubleSickle>& Each) { return !Each.IsValid(); });
	for (const TWeakObjectPtr<AVaelDoubleSickle>& Each : FlyingSickles)
	{
		if (Each->IsReturning() && Each->GetSecondsToHand() <= SickleCatchWindow)
		{
			bSickleCatchPending = true;
			return;
		}
	}
	if (FlyingSickles.Num() >= 2)
	{
		return;
	}
	if (UsesDraw() && DrawStart < 0.0f)
	{
		DrawStart = Now();
	}
}

bool UVaelEngineerComponent::UsesDoubleSickle() const
{
	const AVaelCharacter* Player = GetPlayer();
	return Player != nullptr && Player->IsEngineer() && CountSet(TEXT("Aschenjaeger")) >= 4;
}

bool UVaelEngineerComponent::ThrowDoubleSickle(const FVector& AimLocation, bool bCurve)
{
	AVaelCharacter* Player = GetPlayer();
	if (Player == nullptr || !UsesDoubleSickle() || GetSicklesOut() >= 2 || Player->IsDowned() || IsGrabbing())
	{
		return false;
	}
	const FVector From = Player->GetActorLocation() + Player->GetActorForwardVector() * 40.0f + FVector(0.0f, 0.0f, 40.0f);
	const float Bonus = bSickleCatchBonus ? SickleCatchBonus : 1.0f;
	const float Damage = SickleDamage * GetDamageScale() * GetTierScale() * Bonus;
	// A charge in his hand is not shot but brushed on the blades (Boris 25.11.): every cut of this throw carries its effect,
	// one charge a throw
	if (Ammo != VaelEngineerGear::Standard && GetCarried(Ammo) <= 0)
	{
		Ammo = VaelEngineerGear::Standard;
	}
	const FName Coat = Ammo != VaelEngineerGear::Standard ? Ammo : NAME_None;
	AVaelDoubleSickle* Sickle = AVaelDoubleSickle::Throw(this, From, AimLocation, bCurve, Damage, Bonus, Coat);
	if (Sickle == nullptr)
	{
		return false;
	}
	if (!Coat.IsNone())
	{
		int32& Left = Carried.FindOrAdd(Coat);
		Left = FMath::Max(Left - 1, 0);
		if (Left == 0)
		{
			UVaelCombatTextSubsystem::PostReaction(Player, FText::Format(LOCTEXT("SickleCoatOut", "{0} verbraucht"), GetAmmoName()));
			Ammo = VaelEngineerGear::Standard;
			if (GetStock(Coat) > 0)
			{
				BeginGrab(Coat);
			}
			else
			{
				ReachIntoPocket(Coat);
			}
		}
	}
	bSickleCatchBonus = false;
	bSickleCatchPending = false;
	FlyingSickles.Add(Sickle);
	Sickle->OnCaught.AddUObject(this, &UVaelEngineerComponent::OnSickleCaught);
	LastShot = Now();
	// the sickle leaves the hip while it flies
	if (ArmorMeshes.IsValidIndex(8) && ArmorMeshes[8] != nullptr)
	{
		ArmorMeshes[8]->SetVisibility(false);
	}
	return true;
}

void UVaelEngineerComponent::OnSickleCaught(AVaelDoubleSickle* Sickle)
{
	FlyingSickles.RemoveAll([Sickle](const TWeakObjectPtr<AVaelDoubleSickle>& Each) { return !Each.IsValid() || Each.Get() == Sickle; });
	if (bSickleCatchPending)
	{
		// caught cleanly: the next throw goes out faster and cuts harder
		bSickleCatchBonus = true;
		++SickleCatches;
		UVaelCombatTextSubsystem::PostReaction(GetOwner(), LOCTEXT("SickleCaught", "Gefangen!"));
	}
	bSickleCatchPending = false;
	if (ArmorMeshes.IsValidIndex(8) && ArmorMeshes[8] != nullptr && UsesDoubleSickle() && GetSicklesOut() == 0)
	{
		ArmorMeshes[8]->SetVisibility(true);
	}
}

float UVaelEngineerComponent::GetDrawSeconds() const
{
	return DrawStart >= 0.0f ? Now() - DrawStart : 0.0f;
}

bool UVaelEngineerComponent::ReleaseDraw(const FVector& AimLocation)
{
	if (DrawStart < 0.0f)
	{
		return false;
	}
	const float Held = GetDrawSeconds();
	DrawStart = -1.0f;
	if (UsesDoubleSickle())
	{
		// tapped: straight there and back; held: round the aim point
		return ThrowDoubleSickle(AimLocation, Held >= SickleCurveHold);
	}
	const FVaelGear* Drawn = GetWeapon();
	if (Drawn != nullptr && Drawn->Id == VaelEngineerGear::Sling)
	{
		// The slingshot: the further the band is pulled, the further and harder the stone flies (8 m tapped, 24 m full)
		const float Pull = FMath::Clamp(Held / SlingFullDraw, 0.0f, 1.0f);
		ReleasePull = Pull;
		ShotReach = FMath::Lerp(800.0f, 2400.0f, Pull);
		const bool bFired = Fire(AimLocation, FMath::Lerp(0.6f, 1.4f, Pull), false);
		ShotReach = 0.0f;
		return bFired;
	}
	// Too short a pull still shoots, only weakly
	const float Scale = Held >= 1.2f ? 1.5f : Held >= 0.8f ? 1.2f : Held >= 0.4f ? 1.0f : 0.6f;
	return Fire(AimLocation, Scale, Held >= 1.2f);
}

bool UVaelEngineerComponent::Fire(const FVector& AimLocation, float DrawScale, bool bDrawPierce)
{
	AVaelCharacter* Player = GetPlayer();
	const FVaelGear* Gear = GetWeapon();
	// stage II: in the Drehtanz an attack lets go a Klingenteufel; the Glutkrone shoots what is loaded, as always (Boris 11.12.)
	if (bWhirling)
	{
		ReleaseWindDevil(AimLocation, false);
		return true;
	}
	if (UsesDoubleSickle())
	{
		return ThrowDoubleSickle(AimLocation, false);
	}
	if (Player == nullptr || Gear == nullptr || GetReloadLeft() > 0.0f || Player->IsDowned() || IsGrabbing() || bShieldRaised)
	{
		return false;
	}
	if (Ammo != VaelEngineerGear::Standard && GetCarried(Ammo) <= 0)
	{
		Ammo = VaelEngineerGear::Standard;
	}
	// The Glutkrone shoots out of the sack on his left forearm, driven by the heat in his plates (Boris 11.12.): up to 20 like a
	// sling barely pulled, up to 40 half, from 41 to 60 full - and twice as fast (GetInterval). The sack throws like the sling
	const bool bSack = IsColossus();
	float SackPull = 0.0f;
	if (bSack)
	{
		LastSackStage = GetHeatStage();
		SackPull = (LastSackStage - 1) * 0.5f;
		ShotReach = FMath::Lerp(800.0f, 2400.0f, SackPull);
		DrawScale = FMath::Lerp(0.6f, 1.4f, SackPull);
		LastSackShot = Now();
		if (const FVaelGear* SlingGear = VaelEngineerGear::Find(VaelEngineerGear::Sling))
		{
			Gear = SlingGear;
		}
	}
	// The sling: shots in a quick row charge the Hagel, the fourth throws five stones at once
	const bool bSling = Gear->Id == VaelEngineerGear::Sling && !bSack;
	HagelCount = bSling && Now() - LastShot < GetInterval() + 0.5f ? HagelCount + 1 : 1;
	LastShot = Now();

	// The crossbow: two bolts, then it is spanned again
	if (Gear->Id == VaelEngineerGear::Crossbow && !bSack)
	{
		Magazine = FMath::Max(Magazine - 1, 0);
		if (Magazine == 0)
		{
			ReloadEnd = Now() + 1.4f;
			Magazine = 2;
		}
	}

	// From the hand, towards the aim point; the reach of the weapon is as far as it goes
	const FVector From = bSack ? GetSackMuzzle() : Player->GetActorLocation() + Player->GetActorForwardVector() * 40.0f + FVector(0.0f, 0.0f, 50.0f);
	FVector SlingFrom = From;
	if (bSling)
	{
		FVector TipL, TipR;
		if (SlingTips(TipL, TipR))
		{
			SlingFrom = (TipL + TipR) * 0.5f;
		}
		SlingLastShot = Now();
	}
	FVector Toward = AimLocation - From;
	Toward.Z = 0.0f;
	if (Toward.IsNearlyZero())
	{
		Toward = Player->GetActorForwardVector();
	}
	const float Reach = (ShotReach > 0.0f ? ShotReach : Gear->Range) * (HasBuilt(VaelEngineerGear::LensFog) ? 1.15f : 1.0f);
	const float Distance = FMath::Min(Toward.Size(), Reach);
	const FVector To = From + Toward.GetSafeNormal() * Distance + FVector(0.0f, 0.0f, -10.0f);
	const float ShotDamage = Gear->Damage * GetDamageScale() * GetTierScale() * DrawScale;

	if (bSack)
	{
		// out of the stem: a small stone (or the loaded charge) with a little flash of the heat that drove it, the bigger the hotter
		const float Arc = Gear->Arc * ShotReach / 1100.0f;
		AVaelEngineerShot::Launch(this, From, To, Gear->Speed * (0.85f + 0.4f * SackPull), Arc, ShotDamage, Ammo, PiercesAll(), GetAmmoColor(), 6.0f, true);
		VaelEffects::SpawnAt(this, VaelEffects::Load(EVaelElement::Fire).Impact, From, FRotator::ZeroRotator, FLinearColor(1.0f, 0.45f, 0.12f), 3.0f + 2.0f * LastSackStage);
		if (LastSackStage >= 3)
		{
			UVaelHitFeedbackSubsystem::Shake(this, 0.08f);
		}
		UE_LOG(LogVael, Display, TEXT("Glutkrone: sack shot, heat %.0f, pressure %d, reach %.0f, scale %.2f, next in %.2f s"), BroodHeat * 60.0f, LastSackStage, ShotReach, DrawScale, GetInterval());
		ShotReach = 0.0f;
	}
	else if (bSling)
	{
		// The stones leave the sling at the release of the throw, from where the hand is then
		const bool bHagel = HagelCount >= 4;
		if (bHagel)
		{
			HagelCount = 0;
			UVaelCombatTextSubsystem::PostReaction(Player, LOCTEXT("Hagel", "Hagel!"));
		}
		// The stone leaves the pouch between the prongs; the further it should go, the higher it is sent
		const FVector Offset = To - From;
		const float Arc = Gear->Arc * (ShotReach > 0.0f ? ShotReach / 1100.0f : 1.0f);
		if (bHagel)
		{
			// Hagel: five stones fanned out, each 40 %
			for (int32 Stone = -2; Stone <= 2; ++Stone)
			{
				const FVector Spread = FRotator(0.0f, Stone * 8.0f, 0.0f).RotateVector(Offset);
				AVaelEngineerShot::Launch(this, SlingFrom, SlingFrom + Spread, Gear->Speed, Arc, ShotDamage * 0.4f, Ammo, PiercesAll(), GetAmmoColor(), 7.0f, true);
			}
		}
		else
		{
			AVaelEngineerShot::Launch(this, SlingFrom, SlingFrom + Offset, Gear->Speed, Arc, ShotDamage, Ammo, PiercesAll(), GetAmmoColor(), 9.0f, true);
		}
	}
	else
	{
		AVaelEngineerShot::Launch(this, From, To, Gear->Speed, Gear->Arc, ShotDamage, Ammo, Gear->bPierce || PiercesAll() || bDrawPierce, GetAmmoColor(), 6.0f);
	}

	if (Ammo != VaelEngineerGear::Standard)
	{
		int32& Left = Carried.FindOrAdd(Ammo);
		Left = FMath::Max(Left - 1, 0);
		if (Left == 0)
		{
			UVaelCombatTextSubsystem::PostReaction(Player, FText::Format(LOCTEXT("AmmoOut", "{0} verbraucht"), GetAmmoName()));
			// more in the backpack: he reaches for it by himself
			const FName Empty = Ammo;
			Ammo = VaelEngineerGear::Standard;
			if (GetStock(Empty) > 0)
			{
				BeginGrab(Empty);
			}
			else
			{
				ReachIntoPocket(Empty);
			}
		}
	}
	return true;
}

// ---------------------------------------------------------------- Devices

void UVaelEngineerComponent::CycleDevice(int32 Step)
{
	TArray<FName> Devices;
	for (const FVaelGear& Gear : VaelEngineerGear::GetAll())
	{
		if (Gear.Kind == EVaelGearKind::Device && GetCarried(Gear.Id) > 0)
		{
			Devices.Add(Gear.Id);
		}
	}
	if (Devices.IsEmpty())
	{
		UVaelCombatTextSubsystem::PostReaction(GetOwner(), LOCTEXT("NoDevices", "Keine Vorrichtungen dabei"));
		return;
	}
	const int32 Current = Devices.IndexOfByKey(Device);
	Device = Devices[(FMath::Max(Current, 0) + (Current == INDEX_NONE ? 0 : Step) + Devices.Num()) % Devices.Num()];
	if (const FVaelGear* Gear = VaelEngineerGear::Find(Device))
	{
		UVaelCombatTextSubsystem::PostPickup(GetOwner(), FText::Format(LOCTEXT("DevicePicked", "{0} ({1})"), Gear->Name, GetCarried(Device)), Gear->Color);
	}
}

bool UVaelEngineerComponent::PlaceDevice(const FVector& AimLocation)
{
	AVaelCharacter* Player = GetPlayer();
	if (Player == nullptr || Player->IsDowned())
	{
		return false;
	}
	if (Device.IsNone() || GetCarried(Device) <= 0)
	{
		CycleDevice(0);
		if (Device.IsNone() || GetCarried(Device) <= 0)
		{
			return false;
		}
	}
	const FVaelGear* Gear = VaelEngineerGear::Find(Device);
	if (Gear == nullptr)
	{
		return false;
	}

	FVector Offset = AimLocation - Player->GetActorLocation();
	Offset.Z = 0.0f;

	// The kept devices (Fallen-Paket 25.11.): the whistle and the hook stay with him and are ready again after a while
	if (Gear->IsKeptDevice())
	{
		const float ReadyIn = GetDeviceReadyIn(Device);
		if (ReadyIn > 0.0f)
		{
			UVaelCombatTextSubsystem::PostReaction(Player, FText::Format(LOCTEXT("DeviceNotReady", "{0}: noch {1} s"), Gear->Name, FText::AsNumber(FMath::CeilToInt(ReadyIn))));
			return false;
		}
		bool bUsed = false;
		if (Gear->Device == EVaelDeviceType::Whistle)
		{
			Whistle(Player->GetActorLocation() + Offset.GetClampedToMaxSize(WhistleReach));
			bUsed = true;
		}
		else if (Gear->Device == EVaelDeviceType::Hook)
		{
			const FVector Direction = Offset.IsNearlyZero() ? Player->GetActorForwardVector() : Offset.GetSafeNormal();
			bUsed = AVaelGrappleHook::Throw(this, Player->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f) + Direction * 40.0f, Direction) != nullptr;
		}
		else if (Gear->Device == EVaelDeviceType::Overcharge)
		{
			// the valve presses one Nid charge into the next blast device he lays
			if (bOvercharged)
			{
				UVaelCombatTextSubsystem::PostReaction(Player, LOCTEXT("AlreadyOvercharged", "Schon unter Druck"));
			}
			else if (NidCharges <= 0)
			{
				UVaelCombatTextSubsystem::PostReaction(Player, LOCTEXT("NoNidCharge", "Keine Nidladung"));
			}
			else
			{
				--NidCharges;
				bOvercharged = true;
				bUsed = true;
				UVaelCombatTextSubsystem::PostReaction(Player, LOCTEXT("Overcharged", "Überdruck!"));
				UE_LOG(LogVael, Log, TEXT("Engineer: %s overcharges (%d Nid charges left)"), *Player->GetName(), NidCharges);
			}
		}
		if (bUsed)
		{
			DeviceReadyAt.Add(Device, Now() + Gear->Cooldown);
		}
		return bUsed;
	}

	const FVector Spot = Player->GetActorLocation() + Offset.GetClampedToMaxSize(PlaceReach);
	// the Rollwall starts at his feet and rolls out to the spot
	const bool bRolls = Gear->Device == EVaelDeviceType::Rollwall;
	AVaelEngineerDevice* NewDevice = AVaelEngineerDevice::Lay(this, *Gear, bRolls ? Player->GetActorLocation() + Offset.GetSafeNormal() * 60.0f : Spot);
	if (NewDevice != nullptr && bRolls)
	{
		NewDevice->StartRoll(Player->GetActorLocation() + Offset.GetClampedToMaxSize(RollReach));
	}
	if (NewDevice == nullptr)
	{
		return false;
	}
	// The Rammschild faces away from him, the Stolperdraht spans across the way he looks
	if (Gear->Device == EVaelDeviceType::Ram || Gear->Device == EVaelDeviceType::Tripwire)
	{
		const FVector Facing = Offset.IsNearlyZero() ? Player->GetActorForwardVector() : Offset;
		NewDevice->SetActorRotation(FRotator(0.0f, Facing.Rotation().Yaw, 0.0f));
	}
	// The Glutzapfer needs fire to tap (a Brandherd, a Glutfeld, Glutdisteln): elsewhere he keeps it
	if (Gear->Device == EVaelDeviceType::Tapper && !UVaelEnvironmentStatics::IsElementInEnvironment(NewDevice, EVaelElement::Fire))
	{
		NewDevice->Destroy();
		UVaelCombatTextSubsystem::PostReaction(Player, LOCTEXT("NoFireToTap", "Hier ist keine Glut zum Anzapfen"));
		return false;
	}
	// Überdruck: the next blast device bursts twice as hard; one in five cracks as he lays it
	const bool bBlast = VaelIsMine(Gear->Device) || Gear->Device == EVaelDeviceType::Tripwire || Gear->Device == EVaelDeviceType::OreCharge;
	if (bOvercharged && bBlast)
	{
		bOvercharged = false;
		NewDevice->SetOvercharge(2.0f, FMath::FRand() < OverchargeCrackChance);
	}

	Placed.RemoveAll([](const TWeakObjectPtr<AVaelEngineerDevice>& Each) { return !Each.IsValid(); });
	if (Placed.Num() >= MaxPlaced && Placed[0].IsValid())
	{
		Placed[0]->Destroy();
		Placed.RemoveAt(0);
	}
	Placed.Add(NewDevice);

	int32& Left = Carried.FindOrAdd(Device);
	Left = FMath::Max(Left - 1, 0);
	UE_LOG(LogVael, Log, TEXT("Engineer: %s lays %s (%d left)"), *Player->GetName(), *Device.ToString(), Left);
	if (Left == 0)
	{
		CycleDevice(1);
	}
	return true;
}

void UVaelEngineerComponent::AddNidCharge(int32 Count)
{
	const int32 Before = NidCharges;
	NidCharges = FMath::Clamp(NidCharges + Count, 0, MaxNidCharges);
	if (NidCharges > Before)
	{
		UVaelCombatTextSubsystem::PostReaction(GetOwner(), FText::Format(LOCTEXT("NidCharge", "Nidladung {0}/{1}"), FText::AsNumber(NidCharges), FText::AsNumber(MaxNidCharges)));
	}
}

void UVaelEngineerComponent::UpdateSpyglass()
{
	// The Fernglas (25.11.): raised, it sits in his hand, and whatever creature is inside its focus circle is marked
	AVaelCharacter* Player = Cast<AVaelCharacter>(GetOwner());
	const bool bUse = Player != nullptr && Player->IsObserving() && HasBuilt(VaelEngineerGear::Spyglass);
	if (bUse)
	{
		const FVector Focus = Player->GetFocusLocation();
		const float Radius = UVaelCompendiumSettings::Get()->SpyglassFocusRadius;
		for (TActorIterator<AVaelCreature> It(GetWorld()); It; ++It)
		{
			if (!It->IsDead() && !It->IsOnPlayerSide() && FVector::Dist2D(It->GetActorLocation(), Focus) <= Radius + It->GetSimpleCollisionRadius())
			{
				UVaelCombatStatics::ApplyStatus(Player, *It, EVaelStatus::Marked, 2.0f);
				++SpyglassMarked;
			}
		}
		if (SpyglassMesh == nullptr)
		{
			if (UStaticMesh* Piece = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vael/Characters/Ingenieur/Werkstuecke/SM_Ing_Fernglas.SM_Ing_Fernglas"), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				SpyglassMesh = NewObject<UStaticMeshComponent>(Player, TEXT("EngineerFernglas"));
				SpyglassMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				SpyglassMesh->SetStaticMesh(Piece);
				const FName Socket = Player->GetMesh()->DoesSocketExist(TEXT("hand_r")) ? FName(TEXT("hand_r")) : NAME_None;
				SpyglassMesh->SetupAttachment(Player->GetMesh(), Socket);
				SpyglassMesh->SetRelativeLocation(FVector(-4.0f, 4.0f, 0.0f));
				SpyglassMesh->SetRelativeRotation(FRotator(0.0f, 90.0f, 90.0f));
				SpyglassMesh->RegisterComponent();
			}
		}
	}
	if (SpyglassMesh != nullptr && SpyglassMesh->IsVisible() != bUse)
	{
		SpyglassMesh->SetVisibility(bUse);
	}
}

float UVaelEngineerComponent::GetDeviceReadyIn(FName Id) const
{
	const float* ReadyAt = DeviceReadyAt.Find(Id);
	return ReadyAt != nullptr ? FMath::Max(*ReadyAt - Now(), 0.0f) : 0.0f;
}

int32 UVaelEngineerComponent::Whistle(const FVector& Spot)
{
	AVaelCharacter* Player = GetPlayer();
	if (Player == nullptr)
	{
		return 0;
	}
	int32 Came = 0;
	for (TActorIterator<AVaelCreature> It(GetWorld()); It; ++It)
	{
		if (It->IsDead() || It->IsBossFightActive() || !UVaelCombatStatics::CanDamage(Player, *It)
			|| FVector::Dist2D(It->GetActorLocation(), Player->GetActorLocation()) > WhistleRadius)
		{
			continue;
		}
		// each comes to its own spot round the call, so they bunch up on the trap instead of on one point
		const FVector Near = Spot + FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f).Vector() * FMath::FRandRange(0.0f, 90.0f);
		It->LureTo(Player, Near, It->IsHeavy() ? WhistleSeconds * 0.5f : WhistleSeconds, 1.0f);
		++Came;
	}
	// the whistle at his mouth for a moment (the built piece; nothing where it is missing)
	if (WhistleMesh == nullptr)
	{
		if (UStaticMesh* Piece = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vael/Characters/Ingenieur/Werkstuecke/SM_Ing_Lockpfeife.SM_Ing_Lockpfeife"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			WhistleMesh = NewObject<UStaticMeshComponent>(Player, TEXT("EngineerLockpfeife"));
			WhistleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			WhistleMesh->SetStaticMesh(Piece);
			const FName Socket = Player->GetMesh()->DoesSocketExist(TEXT("hand_r")) ? FName(TEXT("hand_r")) : NAME_None;
			WhistleMesh->SetupAttachment(Player->GetMesh(), Socket);
			WhistleMesh->SetRelativeLocation(FVector(-4.0f, 4.0f, 0.0f));
			WhistleMesh->SetRelativeRotation(FRotator(0.0f, 90.0f, 90.0f));
			WhistleMesh->SetRelativeScale3D(FVector(1.4f));
			WhistleMesh->RegisterComponent();
		}
	}
	if (WhistleMesh != nullptr)
	{
		WhistleMesh->SetVisibility(true);
		WhistleShownUntil = Now() + 1.2f;
	}

	const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();
	VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->HandEffect), Spot, FRotator::ZeroRotator, FLinearColor(1.0f, 0.82f, 0.45f), 160.0f);
	UVaelCombatTextSubsystem::PostReaction(Player, Came > 0 ? FText::Format(LOCTEXT("Whistled", "Pfiff! ({0} folgen)"), FText::AsNumber(Came)) : LOCTEXT("WhistledNone", "Pfiff!"));
	UE_LOG(LogVael, Log, TEXT("Engineer: %s whistles, %d come to %s"), *Player->GetName(), Came, *Spot.ToString());
	return Came;
}

int32 UVaelEngineerComponent::IgniteAll()
{
	int32 Ignited = 0;
	for (const TWeakObjectPtr<AVaelEngineerDevice>& Each : TArray<TWeakObjectPtr<AVaelEngineerDevice>>(Placed))
	{
		if (Each.IsValid() && VaelIsMine(Each->GetDeviceType()))
		{
			Each->Detonate(VaelEngineerGear::Standard);
			++Ignited;
		}
	}
	if (Ignited == 0)
	{
		UVaelCombatTextSubsystem::PostReaction(GetOwner(), LOCTEXT("NoMines", "Keine Mine gelegt"));
	}
	return Ignited;
}

int32 UVaelEngineerComponent::GetNumPlaced() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AVaelEngineerDevice>& Each : Placed)
	{
		Count += Each.IsValid() ? 1 : 0;
	}
	return Count;
}

void UVaelEngineerComponent::OnDeviceShot(AVaelEngineerDevice* Shot, FName ShotAmmo)
{
	if (Shot == nullptr)
	{
		return;
	}
	if (VaelIsMine(Shot->GetDeviceType()))
	{
		Shot->Detonate(ShotAmmo);
	}
	else if (Shot->GetDeviceType() == EVaelDeviceType::Acid)
	{
		Shot->BurstAcid();
	}
	else if (Shot->GetDeviceType() == EVaelDeviceType::Turret && ShotAmmo != VaelEngineerGear::Standard)
	{
		Shot->LoadAmmo(ShotAmmo);
	}
}

// ---------------------------------------------------------------- Shots that land

void UVaelEngineerComponent::ApplyHit(AActor* Target, const FVector& Location, float Damage, FName ShotAmmo, const FVector& From, FName WeaponId)
{
	const FVaelGear* AmmoGear = ShotAmmo != VaelEngineerGear::Standard ? VaelEngineerGear::Find(ShotAmmo) : nullptr;
	EVaelAmmoEffect Effect = AmmoGear != nullptr ? AmmoGear->Effect : EVaelAmmoEffect::None;
	if (AmmoGear == nullptr && !WeaponId.IsNone() && !GetBranch(WeaponId).IsNone())
	{
		const FVaelGear* Branch = VaelEngineerGear::Find(GetBranch(WeaponId));
		Effect = Branch != nullptr ? Branch->StandardEffect : Effect;
	}
	if (Effect == EVaelAmmoEffect::Heal || Effect == EVaelAmmoEffect::HealTime)
	{
		ApplyBurst(Location, ShotAmmo, Damage, From);
		return;
	}

	AVaelCharacterBase* Enemy = Cast<AVaelCharacterBase>(Target);
	if (Enemy == nullptr || !UVaelCombatStatics::CanDamage(GetOwner(), Enemy))
	{
		return;
	}
	float Scaled = Damage * (AmmoGear != nullptr ? AmmoGear->DamageScale : 1.0f);
	LastZone = 1.0f;
	LastDistance = 1.0f;
	bLastCrit = false;
	if (const FVaelGear* WeaponGear = WeaponId.IsNone() ? nullptr : VaelEngineerGear::Find(WeaponId))
	{
		// Zone: the head side is the weak spot (x1.3, x1.5 with the goggles), the back is plain, the flanks are armour (x0.8);
		// what the trap holds is always open at its weak spot
		const FVector Facing = Enemy->GetActorForwardVector().GetSafeNormal2D();
		const FVector ToShooter = (From - Enemy->GetActorLocation()).GetSafeNormal2D();
		const float Dot = FVector::DotProduct(Facing, ToShooter);
		const bool bHeld = UVaelCombatStatics::HasStatus(Enemy, EVaelStatus::Frozen);
		const float Weak = HasBuilt(VaelEngineerGear::Goggles) ? 1.5f : 1.3f;
		LastZone = bHeld || Dot > 0.77f ? Weak : Dot < -0.64f ? 1.0f : 0.8f;
		// The Krustenbolzen goes through: the armoured flank counts as plain
		if (Effect == EVaelAmmoEffect::Pierce && LastZone < 1.0f)
		{
			LastZone = 1.0f;
		}

		// Distance: x1.15 in the sweet spot of the weapon, falling to x0.7 towards point blank and the end of its reach
		const float Meters = FVector::Dist2D(From, Enemy->GetActorLocation());
		if (Meters < WeaponGear->SweetMin)
		{
			LastDistance = FMath::Lerp(0.7f, 1.15f, FMath::Clamp(Meters / WeaponGear->SweetMin, 0.0f, 1.0f));
		}
		else if (Meters > WeaponGear->SweetMax)
		{
			LastDistance = FMath::Lerp(1.15f, 0.7f, FMath::Clamp((Meters - WeaponGear->SweetMax) / FMath::Max(WeaponGear->Range - WeaponGear->SweetMax, 1.0f), 0.0f, 1.0f));
		}
		else
		{
			LastDistance = 1.15f;
		}

		// Crit: 5 %, 15 % with the goggles, x1.6
		bLastCrit = FMath::FRand() < (HasBuilt(VaelEngineerGear::Goggles) ? 0.15f : 0.05f);
		Scaled *= LastZone * LastDistance * (bLastCrit ? 1.6f : 1.0f) * (HasBuilt(VaelEngineerGear::LensMark) ? 1.1f : 1.0f);
		if (bLastCrit)
		{
			UVaelCombatTextSubsystem::PostReaction(Enemy, LOCTEXT("Crit", "Kritisch!"));
		}
		else if (LastZone > 1.2f)
		{
			UVaelCombatTextSubsystem::PostReaction(Enemy, LOCTEXT("WeakSpot", "Schwachstelle"));
		}
	}
	// Out of the smoke (26.11.): through the Rauchglas he sees what the smoke hides, an enemy staggering in it is always hit
	// critically; and the first hit after his Rauchschritt is critical
	const bool bSmokeSight = GetGlass() == VaelEngineerGear::GlassSmoke && UVaelCombatStatics::HasStatus(Enemy, EVaelStatus::Confused);
	const bool bSmokeStrike = Now() < SmokeStrikeUntil;
	if (bSmokeStrike)
	{
		SmokeStrikeUntil = 0.0f;
	}
	if (!bLastCrit && (bSmokeSight || bSmokeStrike))
	{
		bLastCrit = true;
		Scaled *= 1.6f;
		UVaelCombatTextSubsystem::PostReaction(Enemy, LOCTEXT("SmokeCrit", "Aus dem Rauch!"));
	}
	const EVaelElement Element = Effect == EVaelAmmoEffect::BlackFire ? EVaelElement::Mark
		: Effect == EVaelAmmoEffect::Fire || Effect == EVaelAmmoEffect::Crackle || Effect == EVaelAmmoEffect::Flame || Effect == EVaelAmmoEffect::Blast
			|| Effect == EVaelAmmoEffect::FireField ? EVaelElement::Fire
		: Effect == EVaelAmmoEffect::Dew || Effect == EVaelAmmoEffect::Steam ? EVaelElement::Water : EVaelElement::Earth;
	UVaelCombatStatics::DealDamage(GetOwner(), Enemy, Scaled, Element);
	// the Glutkrone's brood chambers fill with the fire of his weapons (26.11.)
	// (the glowing slag pellets of the Brutbuechse count as fire: Boris 26.11. saw no egg come)
	// (11.12.: every hit of his warms them a little, a fiery one twice as much)
	if (!WeaponId.IsNone() && IsColossus())
	{
		AddBroodHeat(Scaled * (Element == EVaelElement::Fire ? HeatFromFireDealt : HeatFromHitDealt));
	}
	if (!WeaponId.IsNone())
	{
		// the Säurenadel eats one spot: parts break sooner
		HitPart(Enemy, Scaled * (AmmoGear != nullptr ? AmmoGear->PartBreak : 1.0f), LastZone);
	}
	UE_LOG(LogVael, Log, TEXT("Engineer: %s hits %s for %.0f (zone %.2f, distance %.2f%s)"), *ShotAmmo.ToString(), *Enemy->GetName(), Scaled, LastZone, LastDistance, bLastCrit ? TEXT(", crit") : TEXT(""));

	// Shadow shots (poison, acid, black fire, Nid) pull Die Waage of the shooter
	if (AmmoGear != nullptr && AmmoGear->ShadowPull > 0.0f)
	{
		UVaelBalanceSubsystem::ChangePlayer(GetOwner(), AmmoGear->ShadowPull, AmmoGear->Name);
	}

	// What works round the spot bursts there; the rest works on the target alone
	const bool bArea = Effect == EVaelAmmoEffect::Shards || Effect == EVaelAmmoEffect::Smoke || Effect == EVaelAmmoEffect::Crackle
		|| Effect == EVaelAmmoEffect::Flame || Effect == EVaelAmmoEffect::Blast || Effect == EVaelAmmoEffect::FireField || Effect == EVaelAmmoEffect::Steam
		|| Effect == EVaelAmmoEffect::Frenzy || Effect == EVaelAmmoEffect::Blind
		|| ((Effect == EVaelAmmoEffect::Sleep || Effect == EVaelAmmoEffect::Dew) && AmmoGear != nullptr && AmmoGear->Radius > 0.0f);
	if (bArea)
	{
		ApplyBurst(Location, ShotAmmo, Damage, From);
	}
	else
	{
		ApplyEffect(Enemy, AmmoGear, Effect, Location, From, Damage);
	}
}

TArray<AVaelCharacterBase*> UVaelEngineerComponent::EnemiesAround(const FVector& Location, float Radius) const
{
	TArray<AVaelCharacterBase*> Found;
	for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It; ++It)
	{
		if (!It->IsA<AVaelCharacter>() && It->GetHealth() > 0.0f && UVaelCombatStatics::CanDamage(GetOwner(), *It)
			&& FVector::Dist2D(It->GetActorLocation(), Location) <= Radius)
		{
			Found.Add(*It);
		}
	}
	return Found;
}

void UVaelEngineerComponent::ApplyEffect(AVaelCharacterBase* Enemy, const FVaelGear* AmmoGear, EVaelAmmoEffect Effect, const FVector& Location, const FVector& From, float Damage)
{
	if (Enemy == nullptr)
	{
		return;
	}
	const auto Secs = [AmmoGear](float Default) { return AmmoGear != nullptr && AmmoGear->Seconds > 0.0f ? AmmoGear->Seconds : Default; };
	switch (Effect)
	{
	case EVaelAmmoEffect::Fire:
		UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Burning, Secs(5.0f), 4.0f);
		break;
	case EVaelAmmoEffect::Poison:
		// the needle gives its poison slowly but harder
		Poisons.Add({ Enemy, AmmoGear != nullptr && AmmoGear->Hull == FName(TEXT("Hohlkiel")) ? 7.0f : 5.0f, Now() + Secs(6.0f) });
		UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Confused, 1.5f);
		break;
	case EVaelAmmoEffect::Acid:
		UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Marked, Secs(8.0f));
		break;
	case EVaelAmmoEffect::Heavy:
	{
		FVaelSpellHit Push;
		Push.Damage = 0.0f;
		Push.Element = EVaelElement::Earth;
		Push.Knockback = 650.0f;
		Push.Status = EVaelStatus::Frozen;
		Push.StatusDuration = 0.8f;
		UVaelCombatStatics::ApplyNatureHit(Enemy, Push, (Enemy->GetActorLocation() - From).GetSafeNormal2D());
		UVaelCombatTextSubsystem::PostReaction(Enemy, LOCTEXT("Stunned", "Betäubt"));
		break;
	}
	case EVaelAmmoEffect::Sticky:
		UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Slowed, Secs(6.0f));
		break;
	case EVaelAmmoEffect::Sleep:
		if (Enemy->GetMaxHealth() <= 160.0f)
		{
			UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Frozen, Secs(5.0f));
			UVaelCombatTextSubsystem::PostReaction(Enemy, LOCTEXT("Asleep", "Schläft"));
		}
		else
		{
			UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Slowed, 4.0f);
		}
		break;
	case EVaelAmmoEffect::Glow:
		UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Marked, Secs(10.0f));
		UVaelCombatTextSubsystem::PostReaction(Enemy, LOCTEXT("Lit", "Leuchtet"));
		break;
	case EVaelAmmoEffect::Thorn:
		Poisons.Add({ Enemy, 4.0f, Now() + 6.0f });
		break;
	case EVaelAmmoEffect::Dew:
		UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Wet, Secs(8.0f));
		break;
	case EVaelAmmoEffect::BlackFire:
		// violet fire of the Nid: bites as Mark, so no resistance to fire holds it back
		Poisons.Add({ Enemy, 6.0f, Now() + Secs(6.0f), EVaelElement::Mark });
		UVaelCombatTextSubsystem::PostReaction(Enemy, LOCTEXT("BlackFire", "Schwarzfeuer"));
		break;
	case EVaelAmmoEffect::Frenzy:
		UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Fevered, Secs(3.0f));
		break;
	case EVaelAmmoEffect::Blind:
		UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Confused, Secs(2.0f));
		UVaelCombatTextSubsystem::PostReaction(Enemy, LOCTEXT("Blinded", "Geblendet"));
		// the Sonnenladung marks everyone in its flash
		if (AmmoGear != nullptr && AmmoGear->Boosters.Contains(FName(TEXT("Lichttropfen"))))
		{
			UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Marked, 6.0f);
		}
		break;
	case EVaelAmmoEffect::Steam:
		UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Confused, FMath::Min(Secs(3.0f), 3.0f));
		UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Wet, 4.0f);
		break;
	default:
		break;
	}
	if (AmmoGear != nullptr && AmmoGear->bAlsoBurn)
	{
		UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Burning, 3.0f, 4.0f);
	}
	if (AmmoGear != nullptr && AmmoGear->bAlsoBleed)
	{
		Poisons.Add({ Enemy, 4.0f, Now() + 6.0f });
	}
	if (AmmoGear != nullptr && AmmoGear->bAlsoSlow)
	{
		UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Slowed, 6.0f);
	}
}

void UVaelEngineerComponent::Explode(const FVector& Location, float Radius, float Damage, bool bBurn)
{
	VaelEffects::SpawnAt(this, VaelEffects::Load(EVaelElement::Fire).Impact, Location, FRotator::ZeroRotator, FLinearColor(1.0f, 0.45f, 0.1f), Radius * 0.6f);
	VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(UVaelMagicSettings::Get()->DustBurstEffect), Location, FRotator::ZeroRotator, FLinearColor(0.3f, 0.26f, 0.22f), Radius * 0.4f);
	for (AVaelCharacterBase* Enemy : EnemiesAround(Location, Radius))
	{
		UVaelCombatStatics::DealDamage(GetOwner(), Enemy, Damage, EVaelElement::Fire);
		FVaelSpellHit Push;
		Push.Damage = 0.0f;
		Push.Element = EVaelElement::Fire;
		Push.Knockback = 500.0f;
		UVaelCombatStatics::ApplyNatureHit(Enemy, Push, (Enemy->GetActorLocation() - Location).GetSafeNormal2D());
		if (bBurn)
		{
			UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Burning, 3.0f, 4.0f);
		}
	}
	// his own mines nearby go off with it
	for (TActorIterator<AVaelEngineerDevice> It(GetWorld()); It; ++It)
	{
		if (It->GetEngineer() == this && VaelIsMine(It->GetDeviceType()) && FVector::Dist2D(It->GetActorLocation(), Location) < Radius)
		{
			It->Detonate(TEXT("Brand"));
		}
	}
}

void UVaelEngineerComponent::TickEffects()
{
	// Glutnadeln that are due go off where the target is now
	for (int32 Index = DelayedBlasts.Num() - 1; Index >= 0; --Index)
	{
		const FDelayedBlast& Blast = DelayedBlasts[Index];
		if (Now() < Blast.At)
		{
			continue;
		}
		const FVector At = Blast.Stuck.IsValid() ? Blast.Stuck->GetActorLocation() : Blast.Location;
		const FDelayedBlast Copy = Blast;
		DelayedBlasts.RemoveAtSwap(Index);
		Explode(At, Copy.Radius, Copy.Damage, Copy.bBurn);
	}

	// Fields bite every half second
	if (Fields.IsEmpty() || Now() < NextFieldTick)
	{
		return;
	}
	NextFieldTick = Now() + 0.5f;
	const bool bShow = FMath::FloorToInt(Now() * 2.0f) % 2 == 0;
	for (int32 Index = Fields.Num() - 1; Index >= 0; --Index)
	{
		const FField Field = Fields[Index];
		if (Now() > Field.End)
		{
			Fields.RemoveAtSwap(Index);
			continue;
		}
		switch (Field.Effect)
		{
		case EVaelAmmoEffect::FireField:
			if (bShow)
			{
				VaelEffects::SpawnAt(this, VaelEffects::Load(EVaelElement::Fire).Impact, Field.Location, FRotator::ZeroRotator, FLinearColor(1.0f, 0.4f, 0.08f), Field.Radius * 0.5f);
			}
			for (AVaelCharacterBase* Enemy : EnemiesAround(Field.Location, Field.Radius))
			{
				UVaelCombatStatics::DealDamage(GetOwner(), Enemy, Field.Damage, EVaelElement::Fire);
				UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Burning, 2.0f, 4.0f);
			}
			break;
		case EVaelAmmoEffect::Steam:
			if (bShow)
			{
				VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(UVaelMagicSettings::Get()->SteamEffect), Field.Location, FRotator::ZeroRotator, FLinearColor(0.9f, 0.9f, 0.92f), Field.Radius);
			}
			for (AVaelCharacterBase* Enemy : EnemiesAround(Field.Location, Field.Radius))
			{
				UVaelCombatStatics::DealDamage(GetOwner(), Enemy, Field.Damage, EVaelElement::Water);
				UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Confused, 1.0f);
			}
			break;
		case EVaelAmmoEffect::HealTime:
			if (bShow)
			{
				VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(UVaelMagicSettings::Get()->HandEffect), Field.Location, FRotator::ZeroRotator, FLinearColor(0.6f, 0.95f, 0.65f), Field.Radius * 0.5f);
			}
			for (TActorIterator<AVaelCharacter> It(GetWorld()); It; ++It)
			{
				if (!It->IsDowned() && FVector::Dist2D(It->GetActorLocation(), Field.Location) < Field.Radius)
				{
					UVaelCombatStatics::Heal(*It, 2.5f);
				}
			}
			break;
		default:
			break;
		}
	}
}

void UVaelEngineerComponent::HitPart(AVaelCharacterBase* Enemy, float Damage, float Zone)
{
	if (Enemy == nullptr || FMath::IsNearlyEqual(Zone, 1.0f))
	{
		return;
	}
	FParts& State = Parts.FindOrAdd(Enemy);
	const bool bHead = Zone > 1.0f;
	if ((bHead && State.bHeadBroken) || (!bHead && State.bFlankBroken))
	{
		return;
	}
	float& Taken = bHead ? State.Head : State.Flank;
	Taken += Damage;
	const float Threshold = Enemy->GetMaxHealth() * (HasBuilt(VaelEngineerGear::LensBreak) ? 0.1875f : 0.25f);
	if (Taken < Threshold)
	{
		return;
	}

	(bHead ? State.bHeadBroken : State.bFlankBroken) = true;
	++BrokenParts;
	if (bHead)
	{
		if (AVaelCreature* Creature = Cast<AVaelCreature>(Enemy))
		{
			Creature->BreakAttack(0.85f);
		}
		UVaelCombatTextSubsystem::PostReaction(Enemy, LOCTEXT("HeadBroken", "Kopf gebrochen!"));
	}
	else
	{
		UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Marked, 60.0f);
		UVaelCombatTextSubsystem::PostReaction(Enemy, LOCTEXT("FlankBroken", "Panzer gebrochen!"));
	}

	// What breaks off: the creature's own break piece (goal 14.11.: Glutkiefer, Rollpanzerkern …; the plain Bruchstück for
	// creatures that have none yet) and two of its own materials
	AVaelCharacter* Player = GetPlayer();
	const FVector At = Enemy->GetActorLocation();
	const AVaelCreature* Broken = Cast<AVaelCreature>(Enemy);
	const UVaelCreatureData* BrokenData = Broken != nullptr ? Broken->GetCreatureData() : nullptr;
	const UVaelMaterial* Piece = BrokenData != nullptr && !BrokenData->BreakPiece.IsNull() ? BrokenData->BreakPiece.LoadSynchronous() : nullptr;
	if (Piece == nullptr)
	{
		Piece = VaelEngineerGear::LoadMaterial(TEXT("Bruchstueck"));
	}
	if (Piece != nullptr)
	{
		AVaelMaterialDrop::DropMaterial(GetWorld(), At, Piece, 1, Player);
	}
	if (const AVaelCreature* Creature = Cast<AVaelCreature>(Enemy))
	{
		const UVaelCreatureData* Data = Creature->GetCreatureData();
		const UVaelMaterial* Own = Data != nullptr && !Data->Loot.IsEmpty() ? Data->Loot[0].Material.LoadSynchronous() : nullptr;
		if (Own != nullptr)
		{
			AVaelMaterialDrop::DropMaterial(GetWorld(), At + FVector(40.0f, 0.0f, 0.0f), Own, 2, Player);
		}
	}
	FindPlan(0.5f);
	UE_LOG(LogVael, Log, TEXT("Engineer: breaks the %s of %s"), bHead ? TEXT("head") : TEXT("armour"), *Enemy->GetName());
}

void UVaelEngineerComponent::ApplyBurst(const FVector& Location, FName ShotAmmo, float Damage, const FVector& From)
{
	const FVaelGear* AmmoGear = ShotAmmo != VaelEngineerGear::Standard ? VaelEngineerGear::Find(ShotAmmo) : nullptr;
	const EVaelAmmoEffect Effect = AmmoGear != nullptr ? AmmoGear->Effect : EVaelAmmoEffect::None;
	const float Radius = AmmoGear != nullptr && AmmoGear->Radius > 0.0f ? AmmoGear->Radius : 0.0f;
	const float Seconds = AmmoGear != nullptr && AmmoGear->Seconds > 0.0f ? AmmoGear->Seconds : 0.0f;
	const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();

	switch (Effect)
	{
	case EVaelAmmoEffect::Heal:
	{
		// The healing capsule bursts among the companions: everyone of his side close by gets life back
		const float Amount = AmmoGear != nullptr && AmmoGear->Boosters.Contains(FName(TEXT("Lichttropfen"))) ? 22.0f : 15.0f;
		VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->HandEffect), Location, FRotator::ZeroRotator, AmmoGear != nullptr ? AmmoGear->Color : FLinearColor::White, 120.0f);
		for (TActorIterator<AVaelCharacter> It(GetWorld()); It; ++It)
		{
			if (!It->IsDowned() && FVector::Dist2D(It->GetActorLocation(), Location) < FMath::Max(Radius, 320.0f))
			{
				UVaelCombatStatics::Heal(*It, Amount);
			}
		}
		return;
	}
	case EVaelAmmoEffect::HealTime:
		Fields.Add({ Location, Now() + FMath::Max(Seconds, 1.0f), FMath::Max(Radius, 320.0f), 0.0f, EVaelAmmoEffect::HealTime });
		NextFieldTick = FMath::Min(NextFieldTick, Now());
		return;

	case EVaelAmmoEffect::Smoke:
	case EVaelAmmoEffect::Sleep:
	case EVaelAmmoEffect::Frenzy:
	{
		// A cloud on the spot: smoke makes them stagger and lose the target; poppy puts the weak to sleep; Raunsamen turns them
		// on each other. The Glutrauch glows and burns inside.
		const FLinearColor Tint = Effect == EVaelAmmoEffect::Sleep ? FLinearColor(0.4f, 0.25f, 0.5f) : Effect == EVaelAmmoEffect::Frenzy ? FLinearColor(0.45f, 0.4f, 0.55f)
			: AmmoGear != nullptr && AmmoGear->bAlsoBurn ? FLinearColor(0.55f, 0.3f, 0.18f) : FLinearColor(0.32f, 0.3f, 0.29f);
		const float Reach = Radius > 0.0f ? Radius : 340.0f;
		VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->SteamEffect), Location, FRotator::ZeroRotator, Tint, Reach * 0.9f);
		if (Effect == EVaelAmmoEffect::Smoke)
		{
			AddSmokeSpot(Location, Reach, FMath::Max(Seconds, 4.0f));
		}
		for (AVaelCharacterBase* Enemy : EnemiesAround(Location, Reach))
		{
			if (Effect == EVaelAmmoEffect::Smoke)
			{
				UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Confused, Seconds > 0.0f ? Seconds : 4.0f);
				if (AmmoGear != nullptr && AmmoGear->bAlsoBurn)
				{
					UVaelCombatStatics::DealDamage(GetOwner(), Enemy, Damage * 0.3f, EVaelElement::Fire);
					UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Burning, 3.0f, 4.0f);
				}
			}
			else
			{
				ApplyEffect(Enemy, AmmoGear, Effect, Location, From, Damage);
			}
		}
		return;
	}

	case EVaelAmmoEffect::Dew:
	case EVaelAmmoEffect::Blind:
	{
		// A splash of water, or a flash of light, round the spot
		const float Reach = Radius > 0.0f ? Radius : 200.0f;
		UNiagaraSystem* Look = Effect == EVaelAmmoEffect::Dew ? VaelAssets::LoadOptional(Magic->WaterBoltTrailEffect) : VaelAssets::LoadOptional(Magic->HandEffect);
		VaelEffects::SpawnAt(this, Look, Location, FRotator::ZeroRotator, AmmoGear != nullptr ? AmmoGear->Color : FLinearColor::White, Reach * 0.6f);
		for (AVaelCharacterBase* Enemy : EnemiesAround(Location, Reach))
		{
			ApplyEffect(Enemy, AmmoGear, Effect, Location, From, Damage);
		}
		return;
	}

	case EVaelAmmoEffect::Steam:
	{
		// Hot steam scalds and blinds; a cloud of it stays for a while
		const float Reach = Radius > 0.0f ? Radius : 250.0f;
		VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->SteamEffect), Location, FRotator::ZeroRotator, FLinearColor(0.92f, 0.92f, 0.95f), Reach);
		for (AVaelCharacterBase* Enemy : EnemiesAround(Location, Reach))
		{
			UVaelCombatStatics::DealDamage(GetOwner(), Enemy, Damage * 0.5f, EVaelElement::Water);
			ApplyEffect(Enemy, AmmoGear, Effect, Location, From, Damage);
		}
		if (Seconds >= 4.0f)
		{
			Fields.Add({ Location, Now() + Seconds, Reach, Damage * 0.08f, EVaelAmmoEffect::Steam });
		}
		return;
	}

	case EVaelAmmoEffect::Flame:
	{
		// Stichflamme: a cone of fire onward from the spot, in the way the shot flew
		FVector Dir = (Location - From).GetSafeNormal2D();
		if (Dir.IsNearlyZero())
		{
			Dir = GetOwner()->GetActorForwardVector().GetSafeNormal2D();
		}
		const float Length = Radius > 0.0f ? Radius : 400.0f;
		UNiagaraSystem* FireLook = VaelEffects::Load(EVaelElement::Fire).Impact;
		for (int32 Step = 0; Step < 4; ++Step)
		{
			VaelEffects::SpawnAt(this, FireLook, Location + Dir * (Length * (0.15f + 0.25f * Step)), FRotator::ZeroRotator, FLinearColor(1.0f, 0.55f, 0.15f), 60.0f + 30.0f * Step);
		}
		const float CosHalf = FMath::Cos(FMath::DegreesToRadians(35.0f));
		for (AVaelCharacterBase* Enemy : EnemiesAround(Location, Length))
		{
			const FVector To = Enemy->GetActorLocation() - Location;
			const bool bInCone = To.Size2D() < 120.0f || FVector::DotProduct(To.GetSafeNormal2D(), Dir) >= CosHalf;
			if (!bInCone)
			{
				continue;
			}
			UVaelCombatStatics::DealDamage(GetOwner(), Enemy, Damage * 0.6f, EVaelElement::Fire);
			UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Burning, Seconds > 0.0f ? Seconds : 3.0f, 4.0f);
		}
		return;
	}

	case EVaelAmmoEffect::Blast:
	{
		const float Reach = Radius > 0.0f ? Radius : 300.0f;
		if (AmmoGear != nullptr && AmmoGear->Delay > 0.0f)
		{
			// The Glutnadel sticks in the nearest enemy and goes off later where that enemy is then
			FDelayedBlast Blast;
			Blast.Location = Location;
			Blast.At = Now() + AmmoGear->Delay;
			Blast.Radius = Reach;
			Blast.Damage = Damage * 1.2f;
			Blast.bBurn = AmmoGear->bAlsoBurn;
			float Best = 160.0f;
			for (AVaelCharacterBase* Enemy : EnemiesAround(Location, 160.0f))
			{
				const float Dist = FVector::Dist2D(Enemy->GetActorLocation(), Location);
				if (Dist <= Best)
				{
					Best = Dist;
					Blast.Stuck = Enemy;
				}
			}
			DelayedBlasts.Add(Blast);
			return;
		}
		Explode(Location, Reach, Damage * 0.8f, AmmoGear != nullptr && AmmoGear->bAlsoBurn);
		return;
	}

	case EVaelAmmoEffect::FireField:
	{
		const float Reach = Radius > 0.0f ? Radius : 300.0f;
		VaelEffects::SpawnAt(this, VaelEffects::Load(EVaelElement::Fire).Impact, Location, FRotator::ZeroRotator, FLinearColor(1.0f, 0.4f, 0.08f), Reach * 0.6f);
		Fields.Add({ Location, Now() + (Seconds > 0.0f ? Seconds : 5.0f), Reach, Damage * 0.15f, EVaelAmmoEffect::FireField });
		NextFieldTick = FMath::Min(NextFieldTick, Now());
		return;
	}

	case EVaelAmmoEffect::Crackle:
	{
		// (older shot, kept for saved turrets) three small bursts of fire round the spot, and his mines nearby go off
		UNiagaraSystem* Burst = VaelAssets::LoadOptional(Magic->DustBurstEffect);
		for (int32 Pop = 0; Pop < 3; ++Pop)
		{
			const FVector At = Location + FRotator(0.0f, Pop * 120.0f + FMath::FRandRange(-20.0f, 20.0f), 0.0f).RotateVector(FVector(140.0f, 0.0f, 0.0f));
			VaelEffects::SpawnAt(this, Burst, At, FRotator::ZeroRotator, FLinearColor(1.0f, 0.45f, 0.1f), 90.0f);
			for (AVaelCharacterBase* Enemy : EnemiesAround(At, 170.0f))
			{
				UVaelCombatStatics::DealDamage(GetOwner(), Enemy, Damage * 0.35f, EVaelElement::Fire);
				UVaelCombatStatics::ApplyStatus(GetOwner(), Enemy, EVaelStatus::Burning, 2.0f, 3.0f);
			}
		}
		return;
	}

	default:
		break;
	}

	// Shards: everything around takes a part of the hit
	for (AVaelCharacterBase* Enemy : EnemiesAround(Location, 260.0f))
	{
		UVaelCombatStatics::DealDamage(GetOwner(), Enemy, Damage * 0.6f, EVaelElement::Earth);
	}
}

float UVaelEngineerComponent::GetDamageScale() const
{
	// a fed craving of a shadow set (Todsünden 25.11.) makes him hit harder
	const AVaelCharacter* Player = Cast<AVaelCharacter>(GetOwner());
	const UVaelCravingComponent* Craving = Player != nullptr ? Player->GetCraving() : nullptr;
	return (CountSet(TEXT("Sichelklinge")) >= 4 ? 1.15f : 1.0f) * (Craving != nullptr ? Craving->GetDamageScale() : 1.0f);
}

bool UVaelEngineerComponent::PiercesAll() const
{
	return CountSet(TEXT("Sichelklinge")) >= 4;
}

// ---------------------------------------------------------------- Armour

FName UVaelEngineerComponent::GetWorn(EVaelArmorPlace Place) const
{
	const int32 Index = static_cast<int32>(Place);
	return Worn.IsValidIndex(Index) ? Worn[Index] : NAME_None;
}

TArray<FName> UVaelEngineerComponent::GetSetPieces(FName Set, int32 Stage)
{
	TArray<FName> Pieces;
	for (const FVaelGear& Each : VaelEngineerGear::GetAll())
	{
		if (Each.Kind == EVaelGearKind::Armor && Each.Set == Set && !Set.IsNone() && Each.Place != EVaelArmorPlace::Shield && Each.SetStage == Stage)
		{
			Pieces.Add(Each.Id);
		}
	}
	return Pieces;
}

int32 UVaelEngineerComponent::CountSetBuilt(FName Set, int32 Stage) const
{
	int32 Count = 0;
	for (const FName& Piece : GetSetPieces(Set, Stage))
	{
		Count += Built.Contains(Piece) ? 1 : 0;
	}
	return Count;
}

int32 UVaelEngineerComponent::GetSetStage(FName Set) const
{
	if (CountSet(Set) < 4)
	{
		return 0;
	}
	const FVaelGear* Chest = GetWorn(EVaelArmorPlace::Chest).IsNone() ? nullptr : VaelEngineerGear::Find(GetWorn(EVaelArmorPlace::Chest));
	return Chest != nullptr && Chest->Set == Set ? Chest->SetStage : 1;
}

bool UVaelEngineerComponent::Wear(FName Id)
{
	const FVaelGear* Gear = VaelEngineerGear::Find(Id);
	if (Gear == nullptr || Gear->Kind != EVaelGearKind::Armor || !Built.Contains(Id))
	{
		return false;
	}
	Worn.SetNum(NumArmorPlaces);

	// A set is built piece by piece but worn only as a whole (Boris 25.11.: half a Glutpanzer looks patched together);
	// the shield stays a piece of its own
	const TArray<FName> Pieces = Gear->Place != EVaelArmorPlace::Shield ? GetSetPieces(Gear->Set, Gear->SetStage) : TArray<FName>();
	if (Pieces.Num() > 0)
	{
		const int32 Ready = CountSetBuilt(Gear->Set, Gear->SetStage);
		if (Ready < Pieces.Num())
		{
			UVaelCombatTextSubsystem::PostReaction(GetOwner(), FText::Format(LOCTEXT("SetIncomplete", "Erst den ganzen Satz bauen ({0} von {1})"),
				FText::AsNumber(Ready), FText::AsNumber(Pieces.Num())));
			return false;
		}
		for (const FName& Piece : Pieces)
		{
			if (const FVaelGear* Each = VaelEngineerGear::Find(Piece))
			{
				Worn[static_cast<int32>(Each->Place)] = Piece;
			}
		}
	}
	else
	{
		Worn[static_cast<int32>(Gear->Place)] = Id;
	}
	ApplyHealthBonus();
	UVaelSaveSubsystem::RequestSave(GetOwner());
	return true;
}

bool UVaelEngineerComponent::TakeOff(EVaelArmorPlace Place)
{
	const int32 Index = static_cast<int32>(Place);
	if (!Worn.IsValidIndex(Index) || Worn[Index].IsNone())
	{
		return false;
	}
	// a shadow set whose craving has taken him over does not let go
	const AVaelCharacter* Wearer = Cast<AVaelCharacter>(GetOwner());
	if (Place != EVaelArmorPlace::Shield && Wearer != nullptr && Wearer->GetCraving() != nullptr && !Wearer->GetCraving()->CanTakeOff())
	{
		UVaelCombatTextSubsystem::PostReaction(GetOwner(), LOCTEXT("WontLetGo", "Sie lässt nicht los"));
		return false;
	}
	if (Place == EVaelArmorPlace::Shield)
	{
		SetShieldRaised(false);
		Worn[Index] = NAME_None;
	}
	else
	{
		// the whole set comes off together
		const FName Removing = Worn[Index];
		const FVaelGear* Gear = VaelEngineerGear::Find(Removing);
		const TArray<FName> Pieces = Gear != nullptr ? GetSetPieces(Gear->Set, Gear->SetStage) : TArray<FName>();
		for (FName& Piece : Worn)
		{
			Piece = Piece == Removing || Pieces.Contains(Piece) ? FName(NAME_None) : Piece;
		}
	}
	ApplyHealthBonus();
	UVaelSaveSubsystem::RequestSave(GetOwner());
	return true;
}

void UVaelEngineerComponent::DropIncompleteSets()
{
	for (FName& Piece : Worn)
	{
		const FVaelGear* Gear = Piece.IsNone() ? nullptr : VaelEngineerGear::Find(Piece);
		if (Gear != nullptr && Gear->Place != EVaelArmorPlace::Shield && !Gear->Set.IsNone() && CountSet(Gear->Set) < GetSetPieces(Gear->Set).Num())
		{
			Piece = NAME_None;
		}
	}
}

namespace
{
	/** The whole Schwarzglut set lies in the toolbox to be tried out (Boris 17.11.); false once it is to be earned again */
	constexpr bool bTestArmorInToolbox = true;
}

void UVaelEngineerComponent::PutTestArmorInToolbox()
{
	if (!bTestArmorInToolbox)
	{
		return;
	}
	// the Aschenjaeger too, since its Tripo model is in (26.11.)
	for (const TCHAR* Set : { TEXT("Schwarzglut"), TEXT("Aschenjaeger"), TEXT("Schwarzglut2"), TEXT("Aschenjaeger2"), TEXT("Langfinger") })
	{
		for (int32 Place = 0; Place < NumArmorPlaces; ++Place)
		{
			const FName Id(*FString::Printf(TEXT("%s_%d"), Set, Place));
			if (VaelEngineerGear::Find(Id) != nullptr)
			{
				Built.Add(Id);
				// and known, as if its plan and idea were found (Boris 26.11.: everything unlocked for testing)
				Plans.Add(Id);
				if (const FVaelEngineerIdea* Idea = VaelEngineerIdeas::FindForGear(Id))
				{
					Ideas.Add(Idea->Id);
				}
			}
		}
	}
}

int32 UVaelEngineerComponent::CountSet(FName Set) const
{
	int32 Count = 0;
	for (int32 Place = 0; Place < Worn.Num(); ++Place)
	{
		const FVaelGear* Gear = Worn[Place].IsNone() || Place == static_cast<int32>(EVaelArmorPlace::Shield) ? nullptr : VaelEngineerGear::Find(Worn[Place]);
		Count += Gear != nullptr && Gear->Set == Set ? 1 : 0;
	}
	return Count;
}

bool UVaelEngineerComponent::HasShield() const
{
	const AVaelCharacter* Player = GetPlayer();
	// the Klappschild is the Glutpanzer's back shell: only with that set (26.11.: the other sets have L2 for their own)
	return Player != nullptr && Player->IsEngineer() && !GetWorn(EVaelArmorPlace::Shield).IsNone() && GetSetStage(TEXT("Schwarzglut")) == 1;
}

void UVaelEngineerComponent::SetShieldRaised(bool bRaised)
{
	bRaised = bRaised && HasShield() && !GetPlayer()->IsDowned();
	if (bRaised == bShieldRaised)
	{
		return;
	}
	bShieldRaised = bRaised;
	if (bRaised)
	{
		ShieldRaisedAt = Now();
	}
	// The shield moves smoothly: the component ticks every frame while it opens, stays open or folds (else four times a second)
	if (!bShieldMoving)
	{
		bShieldMoving = true;
		LastShieldTick = Now();
		SetComponentTickInterval(0.0f);
	}
}

int32 UVaelEngineerComponent::GetBlock(const AActor* From) const
{
	const AActor* Owner = GetOwner();
	if (!bShieldRaised || From == nullptr || Owner == nullptr || From == Owner)
	{
		return 0;
	}
	// Only what comes from ahead, within a wide cone
	const FVector ToAttacker = (From->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D();
	if (FVector::DotProduct(ToAttacker, Owner->GetActorForwardVector().GetSafeNormal2D()) < 0.25f)
	{
		return 0;
	}
	if (Now() - ShieldRaisedAt <= ShieldPerfectSeconds)
	{
		return 2;
	}
	return ShieldOpen >= 0.6f ? 1 : 0;
}

float UVaelEngineerComponent::GetArmorTotal() const
{
	float Total = 0.0f;
	for (const FName& Id : Worn)
	{
		if (const FVaelGear* Gear = Id.IsNone() ? nullptr : VaelEngineerGear::Find(Id))
		{
			Total += Gear->Armor;
		}
	}
	return Total;
}

void UVaelEngineerComponent::AddSmokeSpot(const FVector& Location, float Radius, float Seconds)
{
	SmokeSpots.RemoveAll([this](const FSmokeSpot& Spot) { return Spot.Until < Now(); });
	SmokeSpots.Add({ Location, Radius, Now() + Seconds });
}

bool UVaelEngineerComponent::IsSmokeAt(const FVector& Location) const
{
	for (const FSmokeSpot& Spot : SmokeSpots)
	{
		if (Spot.Until >= Now() && FVector::Dist2D(Spot.Location, Location) < Spot.Radius && FMath::Abs(Spot.Location.Z - Location.Z) < 300.0f)
		{
			return true;
		}
	}
	return false;
}

bool UVaelEngineerComponent::HasSmokeStrike() const
{
	return Now() < SmokeStrikeUntil;
}

void UVaelEngineerComponent::UpdateGlassSight()
{
	// What the glasses show under the ground (26.11.), a look every GlassLookEvery seconds:
	//   Waermeglas  burrowed Glutkriecher glow through the ash, orange
	//   Aderglas    the stretches of the Nid veins that run under the ground glow violet, and open Nid springs pulse
	if (Now() < NextGlassLook)
	{
		return;
	}
	NextGlassLook = Now() + GlassLookEvery;
	const AVaelCharacter* Player = GetPlayer();
	const FName Glass = Player != nullptr && Player->IsEngineer() && !Player->IsDowned() ? GetGlass() : NAME_None;
	if (Glass != VaelEngineerGear::GlassHeat && Glass != VaelEngineerGear::GlassVein)
	{
		GlassGlows = 0;
		return;
	}
	const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();
	// a coloured haze rising out of the ground (a glow alone was lost in daylight)
	UNiagaraSystem* Glow = VaelAssets::LoadOptional(Magic->SteamEffect);
	const FVector Here = Player->GetActorLocation();
	int32 Glows = 0;
	if (Glass == VaelEngineerGear::GlassHeat)
	{
		for (TActorIterator<AVaelEmberCrawler> It(GetWorld()); It; ++It)
		{
			if (It->GetHealth() > 0.0f && It->GetCrawlerState() == EVaelCrawlerState::Burrowed && FVector::Dist2D(It->GetActorLocation(), Here) < GlassHeatReach)
			{
				VaelEffects::SpawnAt(this, Glow, It->GetActorLocation(), FRotator::ZeroRotator, FLinearColor(0.55f, 0.16f, 0.03f), 45.0f);
				++Glows;
			}
		}
	}
	else
	{
		for (TActorIterator<AVaelNidVeins> It(GetWorld()); It && Glows < GlassVeinMaxGlows; ++It)
		{
			float LastAlong = -1.0e9f;
			int32 LastVein = INDEX_NONE;
			for (const FVaelNidVeinPoint& Point : It->Points)
			{
				if (Point.bOpen || FVector::Dist2D(Point.Location, Here) > GlassVeinReach)
				{
					continue;
				}
				// one glow every GlassVeinSpacing along each vein
				if (Point.Vein == LastVein && FMath::Abs(Point.Along - LastAlong) < GlassVeinSpacing)
				{
					continue;
				}
				LastVein = Point.Vein;
				LastAlong = Point.Along;
				VaelEffects::SpawnAt(this, Glow, Point.Location, FRotator::ZeroRotator, FLinearColor(0.3f, 0.07f, 0.45f), FMath::Clamp(Point.Width * 0.6f, 18.0f, 40.0f));
				if (++Glows >= GlassVeinMaxGlows)
				{
					break;
				}
			}
		}
		for (TActorIterator<AVaelMarkSource> It(GetWorld()); It; ++It)
		{
			if (!It->IsSealed() && FVector::Dist2D(It->GetActorLocation(), Here) < GlassVeinReach * 2.0f)
			{
				VaelEffects::SpawnAt(this, Glow, It->GetActorLocation(), FRotator::ZeroRotator, FLinearColor(0.3f, 0.07f, 0.45f), 90.0f);
				++Glows;
			}
		}
	}
	GlassGlows = Glows;
}

FName UVaelEngineerComponent::GetGlass() const
{
	if (!HasBuilt(VaelEngineerGear::Goggles))
	{
		return NAME_None;
	}
	if (!WornGlass.IsNone() && HasBuilt(WornGlass))
	{
		return WornGlass;
	}
	// after a load the last one built is not known: the strongest built glass
	for (const FName& Glass : { VaelEngineerGear::GlassVein, VaelEngineerGear::GlassSmoke, VaelEngineerGear::GlassHeat })
	{
		if (HasBuilt(Glass))
		{
			return Glass;
		}
	}
	return NAME_None;
}

float UVaelEngineerComponent::ScaleIncoming(float Damage, AActor* From, bool bFire)
{
	float Scale = 1.0f - FMath::Clamp(GetArmorTotal(), 0.0f, 60.0f) / 100.0f;
	const int32 Black = CountSet(TEXT("Schwarzglut"));
	// set bonuses only with the whole set (Boris 26.11.: sets are worn whole, pieces are found and built one by one)
	if (CountSet(TEXT("Rollpanzer")) >= 4 || Black >= 4)
	{
		Scale *= 0.9f;
	}
	if (Black >= 4 && bFire)
	{
		Scale *= 0.85f;
	}
	// the Glutkrone (specialization of stage II, Boris 29.11.: a tank instead of ball and shield): 20 % less of everything, and
	// its plates store heat: fire hurts only half and the whole of it fills the brood chambers; standing in fire on the ground is
	// a bath (26.11.)
	const bool bGlutkrone = GetSetStage(TEXT("Schwarzglut")) >= 2;
	if (bGlutkrone)
	{
		Scale *= 0.8f;
	}
	// (11.12.: a hit on him warms them a little, fire twice as much)
	if (!bFire && bGlutkrone)
	{
		AddBroodHeat(Damage * HeatFromHitDealt);
	}
	if (bFire && bGlutkrone)
	{
		AddBroodHeat(Damage * HeatFromFireDealt);
		Scale *= 0.5f;
		if (AVaelGroundArea::IsFireNear(GetWorld(), GetOwner()->GetActorLocation(), 20.0f))
		{
			Scale = 0.0f;
		}
	}
	// the Waermeglas keeps the heat from his face (26.11.)
	if (bFire && GetGlass() == VaelEngineerGear::GlassHeat)
	{
		Scale *= 0.8f;
	}
	// An attacker of his enemies (a creature), not a teammate or a damage over time without one
	AVaelCharacterBase* Attacker = Cast<AVaelCharacterBase>(From);
	if (Attacker != nullptr && (Attacker->IsA<AVaelCharacter>() || Attacker->GetHealth() <= 0.0f))
	{
		Attacker = nullptr;
	}
	if (Now() < CurledUntil)
	{
		Scale *= 0.4f;
		// Schwarzglut: the glowing plates of the curled engineer burn what strikes them
		if (Black >= 4 && Attacker != nullptr)
		{
			UVaelCombatStatics::ApplyStatus(GetOwner(), Attacker, EVaelStatus::Burning, 3.0f, 4.0f);
		}
	}
	const int32 Block = GetBlock(Attacker);
	if (Block == 2)
	{
		Scale = 0.0f;
		UVaelCombatTextSubsystem::PostReaction(GetOwner(), LOCTEXT("PerfectBlock", "Abgewehrt!"));
		VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(UVaelMagicSettings::Get()->DustBurstEffect), IsShellShield() ? ShellShield->Bounds.Origin
			: ShieldHub != nullptr ? ShieldHub->GetComponentLocation() : GetOwner()->GetActorLocation(),
			FRotator::ZeroRotator, FLinearColor(1.0f, 0.45f, 0.12f), 60.0f);
		// With the whole set the snapping fan throws the attacker back and sets it on fire
		if (Black >= 4)
		{
			FVaelSpellHit Push;
			Push.Damage = 0.0f;
			Push.Element = EVaelElement::Fire;
			Push.Knockback = 700.0f;
			UVaelCombatStatics::ApplyNatureHit(Attacker, Push, (Attacker->GetActorLocation() - GetOwner()->GetActorLocation()).GetSafeNormal2D());
			UVaelCombatStatics::ApplyStatus(GetOwner(), Attacker, EVaelStatus::Burning, 3.0f, 5.0f);
		}
	}
	else if (Block == 1)
	{
		Scale *= 0.3f;
	}
	return Damage * Scale;
}

void UVaelEngineerComponent::OnDamageDealt(float Damage)
{
	const int32 Blood = CountSet(TEXT("Blutschuppen"));
	if (Blood >= 4 && Damage > 0.0f)
	{
		UVaelCombatStatics::Heal(GetOwner(), Damage * 0.06f);
	}
}

void UVaelEngineerComponent::OnDodged()
{
	DodgeAt = Now();
	// the curl is the Schwarzglut's specialization of stage I; the Glutkrone (stage II) gives it up for the tank (Boris 29.11.)
	if (CountSet(TEXT("Rollpanzer")) >= 4 || GetSetStage(TEXT("Schwarzglut")) == 1)
	{
		CurledUntil = Now() + 1.0f;
	}
	// The Rauchschritt of the whole Aschenjaeger (Boris 25.11., built 26.11.): the dodge leaves a cloud of ash smoke where he
	// was and where he lands; enemies near him stagger and lose him for a moment, and the first hit out of the smoke is critical.
	// It is the specialization of stage I: stage II has the Pirouette (tapped) and the Sicheltanz (held) instead (Boris 29.11.)
	if (GetSetStage(TEXT("Aschenjaeger")) >= 2)
	{
		bPirouetteDue = true;
		SetComponentTickInterval(0.0f);
	}
	if (GetSetStage(TEXT("Aschenjaeger")) == 1)
	{
		AActor* Owner = GetOwner();
		const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();
		const FVector Start = Owner->GetActorLocation() - FVector(0.0f, 0.0f, 60.0f);
		VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->SteamEffect), Start, FRotator::ZeroRotator, FLinearColor(0.26f, 0.25f, 0.24f), SmokeStepRadius);
		for (AVaelCharacterBase* Enemy : EnemiesAround(Start, SmokeStepRadius))
		{
			UVaelCombatStatics::ApplyStatus(Owner, Enemy, EVaelStatus::Confused, SmokeStepConfuse);
		}
		SmokeStrikeUntil = Now() + SmokeStrikeSeconds;
		AddSmokeSpot(Start, SmokeStepRadius, 4.0f);
		++SmokeSteps;
		UVaelCombatTextSubsystem::PostReaction(Owner, LOCTEXT("SmokeStep", "Rauchschritt"));
		// and a second cloud where the dodge carries him
		TWeakObjectPtr<UVaelEngineerComponent> WeakThis(this);
		FTimerHandle Landing;
		GetWorld()->GetTimerManager().SetTimer(Landing, FTimerDelegate::CreateWeakLambda(this, [WeakThis]()
		{
			if (UVaelEngineerComponent* Self = WeakThis.Get())
			{
				const UVaelMagicSettings* Settings = UVaelMagicSettings::Get();
				VaelEffects::SpawnAt(Self, VaelAssets::LoadOptional(Settings->SteamEffect), Self->GetOwner()->GetActorLocation() - FVector(0.0f, 0.0f, 60.0f),
					FRotator::ZeroRotator, FLinearColor(0.26f, 0.25f, 0.24f), SmokeStepRadius * 0.7f);
			}
		}), 0.3f, false);
	}
	// the Panzerkugel turns every frame (four ticks a second made it jump a quarter turn at a time and look still)
	if (UsesArmorRoll())
	{
		SetComponentTickInterval(0.0f);
	}
}

namespace
{
	/** Speed of the Glutkrone against the bare engineer */
	constexpr float GlutkroneSpeed = 0.55f;
}

float UVaelEngineerComponent::GetMoveSpeedScale() const
{
	// The Schwarzglut is heavy (Boris 17.11.: slow in general, slower still behind the shield): 3 % per piece of armour
	// worn, the shield not counted; behind the open shield he only steps
	int32 Heavy = 0;
	for (const FName& Id : Worn)
	{
		const FVaelGear* Gear = VaelEngineerGear::Find(Id);
		Heavy += Gear != nullptr && Gear->Set == FName(TEXT("Schwarzglut")) && Gear->Place != EVaelArmorPlace::Shield ? 1 : 0;
	}
	// the light Aschenjaeger: 10 % faster, the whole set worn
	const bool bLight = CountSet(TEXT("Russfeder")) >= 4 || CountSet(TEXT("Aschenjaeger")) >= 4;
	// the Glutkrone is a colossus (11.12., Boris: "langsamer, bestimmt"): it walks, it does not run
	const float Weight = GetSetStage(TEXT("Schwarzglut")) >= 2 ? GlutkroneSpeed : 1.0f - 0.03f * Heavy;
	return (bWhirling ? 1.0f + 0.04f * WhirlStacks : 1.0f) * (bLight ? 1.1f : 1.0f) * Weight * (bShieldRaised ? 0.55f : 1.0f);
}

namespace
{
	const TCHAR* const PanzerkugelPath = TEXT("/Game/Vael/Characters/Ingenieur/Glutpanzer/SM_Ing_Panzerkugel.SM_Ing_Panzerkugel");
	/** Radius of the Panzerkugel in the game, cm: the rolling radius of the model (RADIUS in Tools/Ingenieur/vael_panzerkugel.py),
	 *  1.2 m across for the 2 m figure of the Glutpanzer curled up (Boris 17.11.: bigger, matching his size) */
	constexpr float BallRadius = 60.0f;
	constexpr float BallModelRadius = 60.0f;
	/** Seconds it takes to curl up into the ball (and out of it) */
	constexpr float BallCurlSeconds = 0.12f;
	/** Speed of the ball while the dodge is held beyond the plain dodge, cm/s; downhill up to BallSlopeBoost more */
	constexpr float BallRollSpeed = 850.0f;
	constexpr float BallSlopeBoost = 1.2f;
	/** Longest roll in all, seconds */
	constexpr float BallMaxSeconds = 3.0f;
	/** Degrees per second it turns towards the stick */
	constexpr float BallTurnRate = 140.0f;
	/** Seconds he lies dazed after rolling into a wall */
	constexpr float BallDazeSeconds = 0.8f;
	const FLinearColor BallAshColor(0.2f, 0.17f, 0.15f);
}

bool UVaelEngineerComponent::UsesArmorRoll() const
{
	const AVaelCharacter* Player = GetPlayer();
	// stage I only: the Glutkrone gives ball and shield up for the tank (Boris 29.11.)
	return Player != nullptr && Player->IsEngineer() && GetSetStage(TEXT("Schwarzglut")) == 1;
}

void UVaelEngineerComponent::RestoreTickRate()
{
	// every frame while something of his moves smoothly (the shield, the Panzerkugel, the Glutkrone's tail), else four times a second
	SetComponentTickInterval(bShieldMoving || bBallShown || HasSting() ? 0.0f : 0.25f);
}

bool UVaelEngineerComponent::MakeBall()
{
	AVaelCharacter* Player = GetPlayer();
	if (RollBall != nullptr || Player == nullptr)
	{
		return RollBall != nullptr;
	}
	UStaticMesh* Model = LoadObject<UStaticMesh>(nullptr, PanzerkugelPath);
	if (Model == nullptr)
	{
		return false;
	}
	RollBall = NewObject<UStaticMeshComponent>(Player, TEXT("EngineerPanzerkugel"));
	RollBall->SetupAttachment(Player->GetRootComponent());
	RollBall->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RollBall->SetStaticMesh(Model);
	RollBall->ComponentTags.Add(TEXT("VaelKeinZeichen"));
	RollBall->SetVisibility(false);
	RollBall->RegisterComponent();
	return true;
}

bool UVaelEngineerComponent::WantsRollOn() const
{
	return bBallShown && bRollHeld && Now() - BallSince < BallMaxSeconds;
}

void UVaelEngineerComponent::ShowBall(bool bShown)
{
	AVaelCharacter* Player = GetPlayer();
	if (Player == nullptr || bShown == bBallShown)
	{
		return;
	}
	if (bShown && !MakeBall())
	{
		return;
	}
	const float Was = Now() - BallSince;
	bBallShown = bShown;
	BallSince = Now();

	// The whole hero, his body, the armour and whatever he carries, hides while the ball rolls; only what this
	// hid comes back (the armour's own visibility, set every frame, stays untouched)
	if (bShown)
	{
		HiddenForBall.Reset();
		HideHeroForBall();
		RollBall->SetVisibility(true);
		RestoreTickRate();
		UE_LOG(LogVael, Log, TEXT("Panzerkugel: rolled up, %d parts hidden"), HiddenForBall.Num());
		RolledOver.Reset();
		BallSpin = 0.0f;
		BallSpunTotal = 0.0f;
		BallFrames = 0;
		LastBallLocation = Player->GetActorLocation();
	}
	else
	{
		for (const TWeakObjectPtr<UPrimitiveComponent>& Part : HiddenForBall)
		{
			if (Part.IsValid())
			{
				Part->SetHiddenInGame(false);
			}
		}
		HiddenForBall.Reset();
		if (RollBall != nullptr)
		{
			RollBall->SetVisibility(false);
		}
		RestoreTickRate();
		UE_LOG(LogVael, Log, TEXT("Panzerkugel: opened after %.2f s at %s, spun %.0f degrees in %d frames"), Was, *Player->GetActorLocation().ToCompactString(), BallSpunTotal, BallFrames);
	}

	// A puff of ash and embers hides the moment he curls up or opens
	const FVector Ground = Player->GetActorLocation() - FVector(0.0f, 0.0f, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - BallRadius);
	VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(UVaelMagicSettings::Get()->DustBurstEffect), Ground, FRotator::ZeroRotator, FLinearColor(0.35f, 0.24f, 0.16f), 45.0f);
	FVaelDebris Embers;
	Embers.Count = 8;
	Embers.Speed = 180.0f;
	Embers.Lift = 160.0f;
	Embers.Gravity = 200.0f;
	Embers.Lifetime = 0.6f;
	Embers.MinSize = 2.0f;
	Embers.MaxSize = 4.0f;
	Embers.Color = FLinearColor(1.0f, 0.42f, 0.1f);
	Embers.Glow = 3.0f;
	AVaelDebrisBurst::Spawn(this, Ground, Embers);
}

void UVaelEngineerComponent::HideHeroForBall()
{
	AVaelCharacter* Player = GetPlayer();
	if (Player == nullptr)
	{
		return;
	}
	// Every frame of the roll: whatever of him is shown, also what was made only now (a weapon, armour put on), hides
	TArray<AActor*> Owners = { Player };
	for (AActor* Each : Owners)
	{
		TInlineComponentArray<UPrimitiveComponent*> Pieces(Each);
		for (UPrimitiveComponent* Part : Pieces)
		{
			const FString Name = Part->GetName();
			if (Part == RollBall || Part->bHiddenInGame || Part->IsA<UShapeComponent>() || Name.Contains(TEXT("Marker")) || Name.Contains(TEXT("Shadow"))
				|| Part->IsA(UWidgetComponent::StaticClass()))
			{
				continue;
			}
			Part->SetHiddenInGame(true);
			HiddenForBall.Add(Part);
		}
	}
}

void UVaelEngineerComponent::UpdateArmorRoll(float DeltaTime)
{
	AVaelCharacter* Player = GetPlayer();
	const bool bUses = UsesArmorRoll();
	// Made as soon as the set is worn, so the first roll doesn't wait for the model to load
	if (bUses && RollBall == nullptr)
	{
		MakeBall();
	}
	const bool bWant = Player != nullptr && (Player->IsDodging() || bBallPreview) && bUses;
	if (bWant != bBallShown)
	{
		ShowBall(bWant);
	}
	if (!bBallShown || RollBall == nullptr)
	{
		return;
	}
	HideHeroForBall();

	const float Rolled = Now() - BallSince;
	UCharacterMovementComponent* Movement = Player->GetCharacterMovement();
	const float HalfHeight = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector Direction = Player->GetDodgeDirection();

	// Held, the ball rolls on: it turns slowly towards the stick and runs faster downhill. The plain dodge carries itself;
	// the held ball takes over just before it would end.
	if (bRollHeld && Rolled > Player->GetDodgeDuration() - 0.1f && Rolled < BallMaxSeconds)
	{
		const FVector Stick = Player->GetLastMovementInputVector().GetSafeNormal2D();
		if (!Stick.IsNearlyZero())
		{
			const float Angle = FMath::Atan2(FVector::CrossProduct(Direction, Stick).Z, FVector::DotProduct(Direction, Stick));
			const float Step = FMath::DegreesToRadians(BallTurnRate) * DeltaTime;
			Direction = Direction.RotateAngleAxis(FMath::RadiansToDegrees(FMath::Clamp(Angle, -Step, Step)), FVector::UpVector);
		}
		float Speed = BallRollSpeed;
		if (Movement->CurrentFloor.IsWalkableFloor())
		{
			const FVector Downhill = Movement->CurrentFloor.HitResult.ImpactNormal.GetSafeNormal2D() * FMath::Sqrt(1.0f - FMath::Square(Movement->CurrentFloor.HitResult.ImpactNormal.Z));
			Speed *= 1.0f + FMath::Clamp(FVector::DotProduct(Downhill, Direction) * 4.0f, -0.4f, BallSlopeBoost);
		}
		Player->HoldDodge(Direction, Speed, Now() + 0.15f);
	}
	CurledUntil = FMath::Max(CurledUntil, Now() + 0.25f);

	// Spin by the way rolled, like the Aschenroller's ball
	const FVector Location = Player->GetActorLocation();
	const float Moved = FVector::Dist2D(Location, LastBallLocation);
	LastBallLocation = Location;
	BallSpin = FMath::Fmod(BallSpin + FMath::RadiansToDegrees(Moved / BallRadius), 360.0f);
	BallSpunTotal += FMath::RadiansToDegrees(Moved / BallRadius);
	++BallFrames;
	const float Grown = FMath::Lerp(0.55f, 1.0f, FMath::SmoothStep(0.0f, 1.0f, Rolled / BallCurlSeconds));
	const FVector Scale = FVector(BallRadius / BallModelRadius * Grown);
	RollBall->SetRelativeScale3D(Scale);
	RollBall->SetRelativeRotation(FRotator(-BallSpin, 0.0f, 0.0f));
	RollBall->SetRelativeLocation(FVector(0.0f, 0.0f, -HalfHeight + BallRadius * Grown));

	// A trail of ash behind it
	if (Now() >= NextBallDust && Moved > 1.0f)
	{
		NextBallDust = Now() + 0.07f;
		FVaelDebris Dust;
		Dust.Count = 3;
		Dust.Speed = 120.0f;
		Dust.Lift = 140.0f;
		Dust.Gravity = 120.0f;
		Dust.Lifetime = 0.5f;
		Dust.MinSize = 14.0f;
		Dust.MaxSize = 30.0f;
		Dust.Color = BallAshColor;
		Dust.bSoft = true;
		Dust.bDust = true;
		AVaelDebrisBurst::Spawn(this, Location - FVector(0.0f, 0.0f, HalfHeight), Dust);
	}

	// Enemies in the way are thrown aside, each once a roll, with a lick of fire from the glowing plates
	const FVector Middle = Location + FVector(0.0f, 0.0f, -HalfHeight + BallRadius);
	TArray<FOverlapResult> Hits;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(VaelPanzerkugel), false, Player);
	GetWorld()->OverlapMultiByObjectType(Hits, Middle, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(BallRadius + 35.0f), Query);
	for (const FOverlapResult& Hit : Hits)
	{
		AVaelCharacterBase* Enemy = Cast<AVaelCharacterBase>(Hit.GetActor());
		if (Enemy == nullptr || Enemy->IsA<AVaelCharacter>() || Enemy->GetHealth() <= 0.0f || RolledOver.Contains(Enemy))
		{
			continue;
		}
		RolledOver.Add(Enemy);
		FVaelSpellHit Push;
		Push.Damage = 10.0f;
		Push.Element = EVaelElement::Fire;
		Push.Knockback = 650.0f;
		const FVector Side = (Enemy->GetActorLocation() - Location).GetSafeNormal2D();
		UVaelCombatStatics::ApplySpellHit(GetOwner(), Enemy, Push, (Side + Player->GetDodgeDirection()).GetSafeNormal2D());
	}

	// Into a wall: the ball stops dead and he lies dazed for a moment, like the Aschenroller on its back
	if (Rolled > 0.1f && Movement->Velocity.Size2D() > 300.0f)
	{
		FHitResult Wall;
		FCollisionQueryParams Ignore(SCENE_QUERY_STAT(VaelPanzerkugelWand), false, Player);
		const FVector Ahead = Player->GetDodgeDirection() * (BallRadius + Movement->Velocity.Size2D() * FMath::Min(DeltaTime, 0.05f) + 8.0f);
		if (GetWorld()->SweepSingleByChannel(Wall, Middle, Middle + Ahead, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(BallRadius * 0.5f), Ignore)
			&& Wall.ImpactNormal.Z < 0.5f && FVector::DotProduct(Wall.ImpactNormal.GetSafeNormal2D(), Player->GetDodgeDirection()) < -0.5f)
		{
			UE_LOG(LogVael, Log, TEXT("Panzerkugel: into %s"), *GetNameSafe(Wall.GetActor()));
			Player->StopDodge();
			ShowBall(false);
			Player->BeginCastExhaustion(BallDazeSeconds, false);
			UVaelCombatTextSubsystem::PostReaction(GetOwner(), LOCTEXT("BallWall", "Benommen!"));
		}
	}
}

void UVaelEngineerComponent::ApplyHealthBonus()
{
	AVaelCharacter* Player = GetPlayer();
	UAbilitySystemComponent* AbilitySystem = Player != nullptr ? Player->GetAbilitySystemComponent() : nullptr;
	if (AbilitySystem == nullptr)
	{
		return;
	}
	float Bonus = 0.0f;
	if (Player->IsEngineer())
	{
		for (const FName& Id : Worn)
		{
			if (const FVaelGear* Gear = Id.IsNone() ? nullptr : VaelEngineerGear::Find(Id))
			{
				Bonus += Gear->Health;
			}
		}
	}
	const float Base = AbilitySystem->GetNumericAttributeBase(UVaelAttributeSet::GetMaxHealthAttribute()) - AppliedHealth;
	// the Glutkrone is a tank (Boris 11.12.: "er weicht nicht aus, aber er hat doppelt so viel Leben"): twice his whole life
	if (Player->IsEngineer() && IsColossus())
	{
		Bonus += Base + Bonus;
	}
	const float NewMax = Base + Bonus;
	AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetMaxHealthAttribute(), NewMax);
	AppliedHealth = Bonus;
	if (AbilitySystem->GetNumericAttribute(UVaelAttributeSet::GetHealthAttribute()) > NewMax)
	{
		AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetHealthAttribute(), NewMax);
	}
}

// ---------------------------------------------------------------- Gear that falls for him

bool UVaelEngineerComponent::Dismantle(AVaelCharacter* Player, int32 Rarity, int32 ItemLevel)
{
	if (Player == nullptr)
	{
		return false;
	}
	// What a found piece is made of: hide, blade, string, wood, slag; better pieces give more and rarer parts
	static const FName Parts[] = { TEXT("Schlacke"), TEXT("Spannfaden"), TEXT("Narbenholz"), TEXT("Sichelklinge"), TEXT("Rollpanzer"), TEXT("Rankenfaser") };
	const int32 Pieces = 1 + FMath::Clamp(Rarity, 0, 4) + ItemLevel / 10;
	TArray<FString> Got;
	for (int32 Index = 0; Index < Pieces; ++Index)
	{
		const int32 Pick = FMath::RandRange(0, FMath::Min(2 + Rarity, static_cast<int32>(UE_ARRAY_COUNT(Parts)) - 1));
		if (const UVaelMaterial* Material = VaelEngineerGear::LoadMaterial(Parts[Pick]))
		{
			Player->GetMaterialBag()->AddMaterial(Material, 1);
			Got.Add(Material->DisplayName.ToString());
		}
	}
	if (Got.IsEmpty())
	{
		return false;
	}
	UVaelCombatTextSubsystem::PostPickup(Player, FText::Format(LOCTEXT("Dismantled", "Zerlegt: {0}"), FText::FromString(FString::Join(Got, TEXT(", ")))), FLinearColor(0.85f, 0.6f, 0.3f));
	UE_LOG(LogVael, Log, TEXT("Engineer: %s takes a found piece apart into %s"), *Player->GetName(), *FString::Join(Got, TEXT(", ")));
	return true;
}

// ---------------------------------------------------------------- Save

void UVaelEngineerComponent::WriteSave(FVaelSavedPlayer& Saved) const
{
	Saved.EngineerBuilt = Built.Array();
	Saved.EngineerCarried = Carried;
	Saved.EngineerStock = Stock;
	Saved.EngineerWorn = Worn;
	Saved.EngineerWeapon = Weapon;
	Saved.EngineerTiers = WeaponTiers;
	Saved.EngineerBranches = WeaponBranches;
	Saved.EngineerPlans = Plans.Array();
	Saved.EngineerFormulas = Formulas.Array();
	Saved.EngineerTried = Tried.Array();
	Saved.EngineerPockets = Pockets;
	Saved.EngineerIdeas = Ideas.Array();
}

void UVaelEngineerComponent::ReadSave(const FVaelSavedPlayer& Saved)
{
	ResetToStart();
	for (const FName& Id : Saved.EngineerBuilt)
	{
		Built.Add(Id);
	}
	Carried = Saved.EngineerCarried;
	WeaponTiers = Saved.EngineerTiers;
	WeaponBranches = Saved.EngineerBranches;
	Plans = TSet<FName>(Saved.EngineerPlans);
	Stock = Saved.EngineerStock;
	Formulas = TSet<FName>(Saved.EngineerFormulas);
	Tried = TSet<FString>(Saved.EngineerTried);
	Ideas = TSet<FName>(Saved.EngineerIdeas);
	// Saves from before the formulas (goal 14.11.): what he carries he knows how to make
	for (const TMap<FName, int32>* Held : { &Carried, &Stock })
	{
		for (const TPair<FName, int32>& Entry : *Held)
		{
			const FVaelGear* Gear = VaelEngineerGear::Find(Entry.Key);
			if (Gear != nullptr && Gear->IsFormula() && Entry.Value > 0)
			{
				Formulas.Add(Entry.Key);
			}
		}
	}
	// The pockets: saved, or (older saves) the kinds he carries; never more kinds than there are pockets, the rest goes into
	// the backpack, and nothing is carried outside a pocket
	Pockets = Saved.EngineerPockets;
	if (Pockets.IsEmpty())
	{
		for (const FVaelGear& Gear : VaelEngineerGear::GetAll())
		{
			if (Gear.Kind == EVaelGearKind::Ammo && GetCarried(Gear.Id) > 0)
			{
				Pockets.Add(Gear.Id);
			}
		}
	}
	while (Pockets.Num() > GetPocketCount())
	{
		EmptyPocket(Pockets.Last());
	}
	for (const FVaelGear& Gear : VaelEngineerGear::GetAll())
	{
		if (Gear.Kind == EVaelGearKind::Ammo && !IsInPocket(Gear.Id) && GetCarried(Gear.Id) > 0)
		{
			Stock.FindOrAdd(Gear.Id) += GetCarried(Gear.Id);
			Carried.Remove(Gear.Id);
		}
	}
	// saves from before the shield have four places
	if (Saved.EngineerWorn.Num() >= 4)
	{
		Worn = Saved.EngineerWorn;
		Worn.SetNum(NumArmorPlaces);
		// pieces of sets taken out of the game (17.11.: only Schwarzglut) come off
		for (FName& Piece : Worn)
		{
			Piece = !Piece.IsNone() && VaelEngineerGear::Find(Piece) != nullptr ? Piece : NAME_None;
		}
		// sets are worn only whole (25.11.): half a set of an older save comes off
		DropIncompleteSets();
	}
	if (Built.Contains(Saved.EngineerWeapon))
	{
		Weapon = Saved.EngineerWeapon;
	}
	ApplyHealthBonus();
}

#undef LOCTEXT_NAMESPACE

bool UVaelEngineerComponent::UsesArmSling() const
{
	const AVaelCharacter* Player = GetPlayer();
	if (Player == nullptr || !Player->IsEngineer() || Weapon != VaelEngineerGear::Sling || GetWorn(EVaelArmorPlace::Arms).IsNone())
	{
		return false;
	}
	const FVaelGear* Arms = VaelEngineerGear::Find(GetWorn(EVaelArmorPlace::Arms));
	return Arms != nullptr && Arms->Set == FName(TEXT("Schwarzglut"));
}

namespace
{
	// The Panzerschleuder, in cm in the space of its pieces (Tools/Ingenieur/vael_armschleuder.py): where the band is tied on
	// the fork, and where the fork rides on the bracer, at rest (pulled back over the forearm) and while he aims (over the
	// fist). The whole sling sits a little above the forearm's axis, on the Glutpanzer's sleeve
	const FVector ArmSlingTie(25.7f, 10.4f, 3.5f);
	const FVector ArmSlingForkRest(-30.0f, 0.0f, 7.0f);
	const FVector ArmSlingForkAim(0.0f, 0.0f, 7.0f);
	// Over the Glutpanzer's gauntlet, which is as thick as the Tripo armour (scaled x2): the sling in the same scale, on top
	// hers smaller: her Glutpanzer's gauntlet is slimmer (Boris 11.12.2026: "der Waffenarm scheint noch etwas zu groß")
	constexpr float ArmSlingScales[2] = { 1.6f, 1.3f };
	constexpr float ArmSlingLift = 2.0f;
	constexpr float ArmSlingBack = 4.0f;
}

FTransform UVaelEngineerComponent::PlaceArmSling()
{
	AVaelCharacter* Player = GetPlayer();
	// on the bones of the Glutpanzer's arms, which keep their own lengths; the base body without them
	USkeletalMeshComponent* Body = GlutpanzerBodies.IsValidIndex(2) && GlutpanzerBodies[2] != nullptr && GlutpanzerBodies[2]->IsVisible()
		? GlutpanzerBodies[2].Get() : Player->GetMesh();
	const FTransform Hand = Body->DoesSocketExist(TEXT("hand_l")) ? Body->GetSocketTransform(TEXT("hand_l")) : Player->GetActorTransform();
	const FVector Elbow = Body->DoesSocketExist(TEXT("lowerarm_l")) ? Body->GetSocketLocation(TEXT("lowerarm_l")) : Hand.GetLocation() - Player->GetActorForwardVector() * 30.0f;
	// ahead along the forearm; up is the thumb side of the hand, kept square to it. The axes come from the base body's hand:
	// the Glutpanzer's bones were made in Blender and point their axes elsewhere, only its positions are used
	const USkeletalMeshComponent* Base = Player->GetMesh();
	const FTransform BaseHand = Base->DoesSocketExist(TEXT("hand_l")) ? Base->GetSocketTransform(TEXT("hand_l")) : Hand;
	const FVector BaseElbow = Base->DoesSocketExist(TEXT("lowerarm_l")) ? Base->GetSocketLocation(TEXT("lowerarm_l")) : Elbow;
	FVector Ahead = (BaseHand.GetLocation() - BaseElbow).GetSafeNormal();
	if (Ahead.IsNearlyZero())
	{
		Ahead = (Hand.GetLocation() - Elbow).GetSafeNormal();
	}
	FVector Up = BaseHand.GetUnitAxis(EAxis::Y);
	Up = (Up - Ahead * FVector::DotProduct(Up, Ahead)).GetSafeNormal();
	if (Up.IsNearlyZero())
	{
		Up = FVector::UpVector;
	}
	const FQuat Frame = FRotationMatrix::MakeFromXZ(Ahead, Up).ToQuat();
	const float ArmSlingScale = ArmSlingScales[Player->GetBaseLook() == 1 ? 1 : 0];
	const FTransform Forearm(Frame, Hand.GetLocation() - Ahead * ArmSlingBack + Up * ArmSlingLift, FVector(ArmSlingScale));
	const float Slide = FMath::SmoothStep(0.0f, 1.0f, SlingAim);
	if (ArmSlingBracer != nullptr)
	{
		ArmSlingBracer->SetWorldTransform(Forearm);
		ArmSlingFork->SetWorldTransform(FTransform(Frame, Forearm.TransformPosition(FMath::Lerp(ArmSlingForkRest, ArmSlingForkAim, Slide)), FVector(ArmSlingScale)));
	}
	return Forearm;
}

bool UVaelEngineerComponent::SlingTips(FVector& OutLeft, FVector& OutRight) const
{
	if (ArmSlingFork != nullptr && ArmSlingFork->IsVisible() && Weapon == VaelEngineerGear::Sling)
	{
		const FTransform Fork = ArmSlingFork->GetComponentTransform();
		OutLeft = Fork.TransformPosition(FVector(ArmSlingTie.X, -ArmSlingTie.Y, ArmSlingTie.Z));
		OutRight = Fork.TransformPosition(ArmSlingTie);
		return true;
	}
	if (WeaponMesh == nullptr || !WeaponMesh->IsVisible() || Weapon != VaelEngineerGear::Sling)
	{
		return false;
	}
	// SLING_TIP of Tools/Ingenieur/vael_ingenieur_werkstuecke.py, in cm
	const FTransform Grip = WeaponMesh->GetComponentTransform();
	OutLeft = Grip.TransformPosition(FVector(0.0f, -6.2f, 17.5f));
	OutRight = Grip.TransformPosition(FVector(0.0f, 6.2f, 17.5f));
	return true;
}

void UVaelEngineerComponent::UpdateSling(float DeltaTime)
{
	// Hook onto the body (again, if it was swapped): the work is done every frame in OnBodyPoseFinal
	AVaelCharacter* Player = GetPlayer();
	USkeletalMeshComponent* Body = Player != nullptr ? Player->GetMesh() : nullptr;
	if (Body != SlingBody.Get())
	{
		if (USkeletalMeshComponent* Old = SlingBody.Get())
		{
			Old->UnregisterOnBoneTransformsFinalizedDelegate(SlingBodyHandle);
		}
		SlingBody = Body;
		SlingBodyHandle = Body != nullptr
			? Body->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &UVaelEngineerComponent::OnBodyPoseFinal))
			: FDelegateHandle();
	}
	if (Body == nullptr)
	{
		UpdateSlingFrame(DeltaTime);
	}
}

void UVaelEngineerComponent::OnBodyPoseFinal()
{
	const UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}
	const double Time = World->GetTimeSeconds();
	const float DeltaTime = SlingFrameTime < 0.0 ? 0.0f : static_cast<float>(FMath::Clamp(Time - SlingFrameTime, 0.0, 0.1));
	if (Time == SlingFrameTime)
	{
		return;
	}
	SlingFrameTime = Time;
	UpdateSlingFrame(DeltaTime);
	if (FParse::Param(FCommandLine::Get(), TEXT("VaelZwilleLog")) && (SlingAim > 0.0f || IsDrawing()))
	{
		UE_LOG(LogVael, Display, TEXT("[Zwille] t %.2f dt %.3f aim %.2f draw %.2f kick %.2f drawing %d holding %d"), Time, DeltaTime, SlingAim, SlingDrawShown,
			GetSlingKick(), IsDrawing(), IsHoldingSling());
	}
}

void UVaelEngineerComponent::UpdateSlingFrame(float DeltaTime)
{
	AVaelCharacter* Player = GetPlayer();
	const bool bArmSling = ArmSlingFork != nullptr && ArmSlingFork->IsVisible();
	const bool bSling = Player != nullptr && Player->IsEngineer() && Weapon == VaelEngineerGear::Sling
		&& ((WeaponMesh != nullptr && WeaponMesh->IsVisible()) || bArmSling);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (BandMesh[Side] != nullptr)
		{
			BandMesh[Side]->SetVisibility(bSling);
		}
	}
	if (PouchShell != nullptr)
	{
		PouchShell->SetVisibility(bSling);
	}
	if (!bSling)
	{
		SlingAim = SlingDrawShown = 0.0f;
		return;
	}

	// Held up while drawing and a moment after the shot; the band snaps back fast after the release
	const bool bDrawing = IsDrawing();
	// Raised quickly; after the shot held a moment, then lowered calmly (about 0.8 s)
	const float WantAim = bDrawing || Now() - SlingLastShot < 0.6f ? 1.0f : 0.0f;
	SlingAim = SlingAimPreview >= 0.0f ? SlingAimPreview : FMath::FInterpConstantTo(SlingAim, WantAim, DeltaTime, WantAim > SlingAim ? 5.0f : 1.25f);
	// The band gives easily at first and harder towards the cheek: the pull eases out
	const float DrawShare = bDrawing ? FMath::Clamp(GetDrawSeconds() / SlingFullDraw, 0.0f, 1.0f) : 0.0f;
	const float WantDraw = 1.0f - FMath::Square(1.0f - DrawShare);
	if (bDrawing)
	{
		PouchSwing = WantDraw;
		PouchSwingSpeed = 0.0f;
		bPouchSnapping = false;
	}
	else if (!bPouchSnapping && PouchSwing > 0.02f)
	{
		// The release (goal 16.11.): the band snaps the pouch forward, through the fork and out ahead of it, where it swings
		// back and forth a few times and settles; a full draw throws it further
		bPouchSnapping = true;
		PouchSwingSpeed = -(9.0f + 9.0f * ReleasePull);
	}
	if (!bDrawing)
	{
		// a stiff, lightly damped spring round the rest behind the fork, in small steps so a long frame doesn't blow it up
		constexpr float Stiffness = 520.0f;
		constexpr float Damping = 9.0f;
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(DeltaTime / 0.008f), 1, 16);
		const float Step = DeltaTime / Steps;
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			PouchSwingSpeed += (-Stiffness * PouchSwing - Damping * PouchSwingSpeed) * Step;
			PouchSwing += PouchSwingSpeed * Step;
		}
		if (FMath::Abs(PouchSwing) < 0.002f && FMath::Abs(PouchSwingSpeed) < 0.05f)
		{
			PouchSwing = PouchSwingSpeed = 0.0f;
			bPouchSnapping = false;
		}
	}
	SlingDrawShown = FMath::Max(PouchSwing, 0.0f);

	// The fork stands upright in the left fist, the tips ahead; hanging down along the leg while he does not aim
	USkeletalMeshComponent* Body = Player->GetMesh();
	const FVector HandL = Body->DoesSocketExist(TEXT("hand_l")) ? Body->GetSocketLocation(TEXT("hand_l")) : Player->GetActorLocation();
	const FVector HandR = Body->DoesSocketExist(TEXT("hand_r")) ? Body->GetSocketLocation(TEXT("hand_r")) : HandL;
	// Held in the fist (goal 9.11.: it hung beside the hand at a fixed angle): the handle runs along the thumb (hand_l Y,
	// up while aiming), the fork faces where the fingers point (hand_l X); the fist's middle a hand's breadth in front of
	// the wrist, towards the palm (-Z), the handle reaching a little below the thumb
	const FTransform HandBone = Body->DoesSocketExist(TEXT("hand_l")) ? Body->GetSocketTransform(TEXT("hand_l")) : Player->GetActorTransform();
	const FVector Fingers = HandBone.GetUnitAxis(EAxis::X);
	const FVector Thumb = HandBone.GetUnitAxis(EAxis::Y);
	const FVector Palm = -HandBone.GetUnitAxis(EAxis::Z);
	FRotator Held = FRotationMatrix::MakeFromZX(Thumb, Fingers).Rotator();
	if (bArmSling)
	{
		// on the forearm: the fork rides forward with the aim; its "held" frame points along the forearm
		Held = PlaceArmSling().Rotator();
	}
	else
	{
		const float Scale = 1.0f + 0.06f * GetWeaponTier(Weapon);
		WeaponMesh->SetWorldLocationAndRotation(HandL + Fingers * 8.0f + Palm * 2.5f - Thumb * 6.0f * Scale, Held);
		WeaponMesh->SetWorldScale3D(FVector(Scale));
	}

	if (BandMesh[0] == nullptr)
	{
		UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UMaterialInterface* BandLook = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Vael/Refugium/Glutkammer/Probe/M_GK_Faden.M_GK_Faden"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			BandMesh[Side] = NewObject<UStaticMeshComponent>(Player, Side == 0 ? TEXT("ZwilleBandL") : TEXT("ZwilleBandR"));
			BandMesh[Side]->SetStaticMesh(Cylinder);
			BandMesh[Side]->SetMaterial(0, BandLook);
			BandMesh[Side]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			BandMesh[Side]->SetCastShadow(false);
			BandMesh[Side]->SetUsingAbsoluteLocation(true);
			BandMesh[Side]->SetUsingAbsoluteRotation(true);
			BandMesh[Side]->SetUsingAbsoluteScale(true);
			BandMesh[Side]->RegisterComponent();
		}
		PouchShell = NewObject<UStaticMeshComponent>(Player, TEXT("ZwilleSchale"));
		PouchShell->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vael/Characters/Ingenieur/Werkstuecke/SM_Ing_Zwillenschale.SM_Ing_Zwillenschale"), nullptr, LOAD_NoWarn | LOAD_Quiet));
		PouchShell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PouchShell->SetUsingAbsoluteLocation(true);
		PouchShell->SetUsingAbsoluteRotation(true);
		PouchShell->RegisterComponent();
	}

	// The pouch: resting just behind the fork, pulled to the right hand as the band is drawn
	FVector TipL, TipR;
	SlingTips(TipL, TipR);
	const FVector Middle = (TipL + TipR) * 0.5f;
	const FVector Rest = Middle - Held.Vector() * 6.0f - FVector(0.0f, 0.0f, 3.0f);
	const FVector Drawn = HandR + Held.Vector() * 3.0f;
	const FVector Pouch = PouchSwing >= 0.0f
		? FMath::Lerp(Rest, Drawn, FMath::Max(PouchSwing, bDrawing ? SlingAim * 0.12f : 0.0f))
		: Rest - Held.Vector() * PouchSwing * 16.0f + FVector(0.0f, 0.0f, -PouchSwing * 5.0f);
	const FVector Across = (TipR - TipL).GetSafeNormal();
	PouchShell->SetWorldLocationAndRotation(Pouch, FRotationMatrix::MakeFromYZ(Across, FVector::UpVector).Rotator());

	// The loaded shot in the pouch while he draws: the stone (or drop) of the ammo in the weapon
	if (PouchLoad == nullptr)
	{
		PouchLoad = NewObject<UStaticMeshComponent>(GetOwner(), TEXT("ZwilleLadung"));
		PouchLoad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PouchLoad->SetCastShadow(false);
		PouchLoad->SetUsingAbsoluteLocation(true);
		PouchLoad->SetUsingAbsoluteRotation(true);
		PouchLoad->SetUsingAbsoluteScale(true);
		PouchLoad->RegisterComponent();
	}
	const bool bLoaded = IsDrawing();
	PouchLoad->SetVisibility(bLoaded);
	if (bLoaded)
	{
		const AVaelEngineerShot::FLook Look = AVaelEngineerShot::GetLook(Ammo);
		// the real piece of the shot (goal 16.11.); at full draw its core flares up: the moment to let go
		const bool bFull = GetDrawSeconds() >= SlingFullDraw;
		if (PouchLoadAmmo != Ammo || PouchLoad->GetStaticMesh() == nullptr || bPouchLoadFull != bFull)
		{
			PouchLoadAmmo = Ammo;
			bPouchLoadFull = bFull;
			AVaelEngineerShot::DressShot(PouchLoad, Ammo, 5.5f * Look.Scale, bFull ? 2.2f : 1.0f);
		}
		PouchLoad->SetWorldLocationAndRotation(Pouch + FVector(0.0f, 0.0f, 1.5f), Held);
	}
	const FVector Ends[2] = { Pouch - Across * 2.5f, Pouch + Across * 2.5f };
	const FVector Tips[2] = { TipL, TipR };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		// The engine cylinder is 100 cm high around its middle: stretched between tip and pouch, thinner the more it is pulled
		const FVector Span = Ends[Side] - Tips[Side];
		const float Length = FMath::Max(Span.Size(), 1.0f);
		const float Thick = FMath::Lerp(0.009f, 0.0055f, SlingDrawShown);
		BandMesh[Side]->SetWorldLocationAndRotation((Tips[Side] + Ends[Side]) * 0.5f, FRotationMatrix::MakeFromZ(Span / Length).Rotator());
		BandMesh[Side]->SetWorldScale3D(FVector(Thick, Thick, Length / 100.0f));
	}
}

int32 UVaelEngineerComponent::ReadyFromStock(FName Id)
{
	const FVaelGear* Gear = VaelEngineerGear::Find(Id);
	if (Gear == nullptr)
	{
		return 0;
	}
	if (Gear->Kind == EVaelGearKind::Ammo && !IsInPocket(Id))
	{
		// On the way the pockets stay as they are; a new kind gets a pocket only at the workbench or a campfire
		return 0;
	}
	int32& InStock = Stock.FindOrAdd(Id);
	int32& InPocket = Carried.FindOrAdd(Id);
	const int32 Moved = FMath::Clamp(GetCarryLimit(*Gear) - InPocket, 0, InStock);
	InStock -= Moved;
	InPocket += Moved;
	return Moved;
}

bool UVaelEngineerComponent::SetAmmo(FName Id)
{
	if (Id != VaelEngineerGear::Standard && GetCarried(Id) <= 0)
	{
		return false;
	}
	Ammo = Id;
	LastCycle = Now();
	return true;
}

bool UVaelEngineerComponent::IsHoldingSling() const
{
	const AVaelCharacter* Player = GetPlayer();
	// the Panzerschleuder on the forearm counts too: the left hand stays a fist under the fork, not an open hand
	return Player != nullptr && Player->IsEngineer() && Weapon == VaelEngineerGear::Sling
		&& ((WeaponMesh != nullptr && WeaponMesh->IsVisible()) || (ArmSlingFork != nullptr && ArmSlingFork->IsVisible()));
}

float UVaelEngineerComponent::GetSlingKick() const
{
	const float Since = Now() - SlingLastShot;
	return Since >= 0.0f && Since < 0.35f ? 1.0f - Since / 0.35f : 0.0f;
}

float UVaelEngineerComponent::GetSlingTremble() const
{
	return IsDrawing() && Weapon == VaelEngineerGear::Sling ? FMath::Clamp(GetDrawSeconds() - SlingFullDraw, 0.0f, 1.0f) : 0.0f;
}

