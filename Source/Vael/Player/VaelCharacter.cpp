// Copyright Epic Games, Inc. All Rights Reserved.

#include "Player/VaelCharacter.h"
#include "World/VaelCave.h"
#include "World/VaelPositionGuard.h"
#include "World/VaelFireSpot.h"
#include "World/VaelWorldSettings.h"
#include "Magic/VaelGroundArea.h"
#include "EngineUtils.h"
#include "Items/VaelPotionEffects.h"
#include "World/VaelSafeZone.h"
#include "UObject/ConstructorHelpers.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/VaelSharedCamera.h"
#include "Combat/VaelAttributeSet.h"
#include "Combat/VaelCombatStatics.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/SkeletalMesh.h"
#include "Player/VaelPoseFollowerAnimInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Floromant/VaelFairyWingsComponent.h"
#include "Floromant/VaelFloromantComponent.h"
#include "Engineer/VaelEngineerComponent.h"
#include "Combat/VaelCravingComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/VaelInventory.h"
#include "Items/VaelItemSettings.h"
#include "Items/VaelMaterial.h"
#include "Items/VaelMaterialBag.h"
#include "World/VaelFireComponent.h"
#include "Magic/VaelAirBlast.h"
#include "Magic/VaelDebrisBurst.h"
#include "Magic/VaelElementComponent.h"
#include "Magic/VaelElementOrbitComponent.h"
#include "Magic/VaelFloatingGrimoireComponent.h"
#include "Magic/VaelHandSteam.h"
#include "Magic/VaelHandWater.h"
#include "Magic/VaelSkyThreads.h"
#include "Magic/VaelGameplayTags.h"
#include "Magic/VaelLightningBolt.h"
#include "Magic/VaelMagicSettings.h"
#include "Magic/VaelSpellEffects.h"
#include "Magic/VaelSpellGust.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Player/VaelHeroSubsystem.h"
#include "Player/VaelPlayerController.h"
#include "Save/VaelSaveSubsystem.h"
#include "World/VaelGround.h"
#include "World/VaelRegion.h"
#include "Magic/VaelFormulaAbility.h"
#include "Compendium/VaelCompendiumSettings.h"
#include "UI/VaelCombatTextSubsystem.h"
#include "UI/VaelNoticeSubsystem.h"
#include "Vael.h"
#include "VaelAssets.h"
#include "VaelGameMode.h"

namespace
{
	/** Bolts lashing out where a dash of lightning lands */
	constexpr int32 DashLightningBolts = 6;

	/** Blend time when a roll montage is cut short */
	constexpr float RollMontageBlendOutTime = 0.15f;

	/** Puff of wind from the foot that pushes off in a skating stride: reach in cm and half the angle of its fan */
	constexpr float SkatePuffReach = 170.0f;
	constexpr float SkatePuffHalfAngle = 30.0f;
}

AVaelCharacter::AVaelCharacter()
{
	// Set size for player capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

	// The character turns towards the aim direction, which the controller stores as control rotation
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->bUseControllerDesiredRotation = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 900.f, 0.f);
	GetCharacterMovement()->bConstrainToPlane = true;
	GetCharacterMovement()->bSnapToPlaneAtStart = true;

	// Placeholder look: the template mannequin, until the classes get their own characters
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -89.f), FRotator(0.f, -90.f, 0.f));

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> PlaceholderMesh(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (PlaceholderMesh.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(PlaceholderMesh.Object);
	}

	static ConstructorHelpers::FClassFinder<UAnimInstance> PlaceholderAnimClass(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));
	if (PlaceholderAnimClass.Succeeded())
	{
		GetMesh()->SetAnimInstanceClass(PlaceholderAnimClass.Class);
	}

	// The head of a base look is its own part; it follows the bones of the body
	HeadMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(GetMesh());
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// So are the hands with fingers
	HandMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("HandMesh"));
	HandMesh->SetupAttachment(GetMesh());
	HandMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Create the player marker from engine placeholder assets
	PlayerMarker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlayerMarker"));

	PlayerMarker->SetupAttachment(RootComponent);
	PlayerMarker->SetRelativeLocation(FVector(0.f, 0.f, -95.f));
	PlayerMarker->SetRelativeScale3D(FVector(1.3f, 1.3f, 0.02f));
	PlayerMarker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlayerMarker->SetCastShadow(false);
	PlayerMarker->bReceivesDecals = false;
	// Boris 2026-11-08: no disc under the players any more; kept as a component for later (a faint colour ring for co-op)
	PlayerMarker->SetVisibility(false);
	PlayerMarker->SetHiddenInGame(true);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> MarkerMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (MarkerMesh.Succeeded())
	{
		PlayerMarker->SetStaticMesh(MarkerMesh.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MarkerMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (MarkerMaterial.Succeeded())
	{
		PlayerMarker->SetMaterial(0, MarkerMaterial.Object);
	}

	// Mana regeneration of the browser prototype
	ManaRegenPerSecond = 13.0f;
	MageManaRegen = ManaRegenPerSecond;

	// Create the element queue
	ElementComponent = CreateDefaultSubobject<UVaelElementComponent>(TEXT("ElementQueue"));

	// Create the material bag
	MaterialBag = CreateDefaultSubobject<UVaelMaterialBag>(TEXT("MaterialBag"));

	PositionGuard = CreateDefaultSubobject<UVaelPositionGuard>(TEXT("PositionGuard"));

	// Create the equipment and backpack
	Inventory = CreateDefaultSubobject<UVaelInventory>(TEXT("Inventory"));

	// Create the circle of element orbs above the head
	ElementOrbit = CreateDefaultSubobject<UVaelElementOrbitComponent>(TEXT("ElementOrbit"));
	ElementOrbit->SetupAttachment(RootComponent);

	// Create the grimoire that floats before a mage
	FloatingGrimoire = CreateDefaultSubobject<UVaelFloatingGrimoireComponent>(TEXT("FloatingGrimoire"));
	FloatingGrimoire->SetupAttachment(RootComponent);

	// Create the seeds and plants and the wings of the Floromant; both rest while the player plays a mage
	Floromant = CreateDefaultSubobject<UVaelFloromantComponent>(TEXT("Floromant"));
	Engineer = CreateDefaultSubobject<UVaelEngineerComponent>(TEXT("Engineer"));
	Craving = CreateDefaultSubobject<UVaelCravingComponent>(TEXT("Craving"));

	Wings = CreateDefaultSubobject<UVaelFairyWingsComponent>(TEXT("Wings"));
	Wings->SetupAttachment(RootComponent);
	Wings->SetVisibility(false, true);

	// Create the light at the casting hand; it moves to the hand socket when the game starts
	HandLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("HandLight"));
	HandLight->SetupAttachment(GetMesh());
	HandLight->SetMobility(EComponentMobility::Movable);
	HandLight->SetIntensityUnits(ELightUnits::Candelas);
	HandLight->SetIntensity(0.0f);
	HandLight->SetAttenuationRadius(420.0f);
	HandLight->SetSourceRadius(6.0f);
	HandLight->SetCastShadows(false);
	HandLight->SetVisibility(false);

	// Activate ticking in order to drive the dodge roll.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

void AVaelCharacter::SetBaseLook(int32 LookIndex)
{
	SetHero(HeroClass, LookIndex == 1);
}

void AVaelCharacter::FollowMesh(AActor* Human)
{
	USkeletalMeshComponent* Body = nullptr;
	// The robe and the body under it are fitted to the mage; the other classes keep the clothes of their own assembly
	// On a trial body only the face of the MetaHuman is worn, with the whole body under the robe: the face mesh has a small hole at the throat

	const bool bMageClothes = HeroClass == EVaelHeroClass::Mage && !bTrialBody;
	TInlineComponentArray<USkeletalMeshComponent*> Meshes(Human);
	for (USkeletalMeshComponent* Part : Meshes)
	{
		// The face follows the body by itself; the plain clothes of the assembly make way for the robe
		if (Part->GetFName() == TEXT("Body"))
		{
			Body = Part;
			if (USkeletalMesh* BodyUnderRobe = bMageClothes ? VaelAssets::LoadOptional(MetaHumanBodyUnderRobe) : nullptr)
			{
				Part->SetSkeletalMesh(BodyUnderRobe);
			}
			Part->SetAnimInstanceClass(UVaelPoseFollowerAnimInstance::StaticClass());
			Part->AddTickPrerequisiteComponent(GetMesh());
			if (UVaelPoseFollowerAnimInstance* Follower = Cast<UVaelPoseFollowerAnimInstance>(Part->GetAnimInstance()))
			{
				Follower->SetSource(GetMesh());
			}
		}
		else if (Part->GetFName() != TEXT("Face") && (bMageClothes || bTrialBody))
		{
			Part->SetVisibility(false);
		}
	}
	if (bTrialBody && Body != nullptr)
	{
		// The face mesh reaches down to the shoulders; drawn in to the neck it stays under the collar of the trial body.
		// Arms and legs of the body shrink as well: the hands of the trial body are the ones seen, its robe hides the rest
		if (UVaelPoseFollowerAnimInstance* Follower = Cast<UVaelPoseFollowerAnimInstance>(Body->GetAnimInstance()))
		{
			Follower->SetShrunkBones({ TEXT("clavicle_l"), TEXT("clavicle_r"), TEXT("clavicle_pec_l"), TEXT("clavicle_pec_r"),
				TEXT("spine_04_latissimus_l"), TEXT("spine_04_latissimus_r"), TEXT("thigh_l"), TEXT("thigh_r") });
		}
	}

	for (const TSoftObjectPtr<USkeletalMesh>& Clothing : bMageClothes ? MetaHumanClothes : TArray<TSoftObjectPtr<USkeletalMesh>>())
	{
		USkeletalMesh* ClothingMesh = VaelAssets::LoadOptional(Clothing);
		if (Body != nullptr && ClothingMesh != nullptr)
		{
			USkeletalMeshComponent* Worn = NewObject<USkeletalMeshComponent>(Human);
			Worn->SetupAttachment(Body);
			Worn->SetSkeletalMesh(ClothingMesh);
			Worn->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Worn->RegisterComponent();
			Worn->SetLeaderPoseComponent(Body);
		}
	}
}

FVector AVaelCharacter::GetFigureScale() const
{
	float Slender = 1.0f;
	float Broad = 1.0f;
	UVaelHeroSubsystem::GetBuildRange(HeroClass, Slender, Broad);
	const float Width = FMath::Lerp(Slender, Broad, (FMath::Clamp(FigureBuild, -1.0f, 1.0f) + 1.0f) * 0.5f);
	const float Tall = 1.0f + 0.05f * FMath::Clamp(FigureHeight, -1.0f, 1.0f);
	return FVector(Width, Width, Tall);
}

void AVaelCharacter::ApplyFigure(float InHeight, float InBuild)
{
	FigureHeight = FMath::Clamp(InHeight, -1.0f, 1.0f);
	FigureBuild = FMath::Clamp(InBuild, -1.0f, 1.0f);
	if (!bOriginalMeshScaleSet)
	{
		return;
	}
	// The base look and the MetaHuman over it grow and broaden together; the feet stay on the ground (pivot at the feet)
	const FVector Figure = GetFigureScale();
	DefaultMeshScale = OriginalMeshScale * Figure;
	GetMesh()->SetRelativeScale3D(DefaultMeshScale);
	if (MetaHuman != nullptr)
	{
		MetaHuman->SetActorScale3D(Figure);
	}
}

TSoftClassPtr<AActor> AVaelCharacter::GetClassMetaHuman() const
{
	switch (HeroClass)
	{
	case EVaelHeroClass::Engineer: return EngineerMetaHumanClass;
	case EVaelHeroClass::Floromant: return BaseLook == 1 ? FloromantMetaHumanClass : TSoftClassPtr<AActor>();
	default: return BaseLook == 0 ? MetaHumanClass : TSoftClassPtr<AActor>();
	}
}

void AVaelCharacter::SpawnMetaHumanCopies(int32 Count)
{
	UClass* MetaHumanActorClass = VaelAssets::LoadOptionalClass(MetaHumanClass);
	for (int32 Index = 0; MetaHumanActorClass != nullptr && Index < Count; ++Index)
	{
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = this;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector Offset = FRotator(0.0f, 120.0f * Index, 0.0f).RotateVector(FVector(160.0f, 0.0f, 0.0f));
		if (AActor* Copy = GetWorld()->SpawnActor<AActor>(MetaHumanActorClass, GetMesh()->GetComponentTransform(), SpawnParameters))
		{
			Copy->SetActorEnableCollision(false);
			Copy->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			Copy->SetActorRelativeLocation(Offset);
			FollowMesh(Copy);
		}
	}
}

void AVaelCharacter::SetMetaHumanShown(bool bShown)
{
	// The MetaHuman of the class and body played now; a class without one keeps its base look
	const TSoftClassPtr<AActor> WantedClass = GetClassMetaHuman();
	UClass* MetaHumanActorClass = bShown && !WantedClass.IsNull() ? VaelAssets::LoadOptionalClass(WantedClass) : nullptr;
	if (MetaHuman != nullptr && MetaHuman->GetClass() == MetaHumanActorClass)
	{
		return;
	}
	if (MetaHuman != nullptr)
	{
		MetaHuman->Destroy();
		MetaHuman = nullptr;
	}
	if (MetaHumanActorClass != nullptr)
	{
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = this;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		MetaHuman = GetWorld()->SpawnActor<AActor>(MetaHumanActorClass, GetMesh()->GetComponentTransform(), SpawnParameters);
	}

	if (MetaHuman != nullptr)
	{
		MetaHuman->SetActorEnableCollision(false);
		MetaHuman->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		MetaHuman->SetActorScale3D(GetFigureScale());
		if (bTrialBody)
		{
			// The MetaHuman keeps its own bone lengths; its head is lowered onto the shoulders of the trial body (cm, -VaelLookKopf=-4)
			float HeadDrop = -4.0f;
			FParse::Value(FCommandLine::Get(), TEXT("-VaelLookKopf="), HeadDrop);
			MetaHuman->SetActorRelativeLocation(FVector(0.0f, 0.0f, HeadDrop));
		}

		FollowMesh(MetaHuman);
	}

	// Hidden, the base look must keep animating: the sockets and the MetaHuman hang on its bones
	const bool bMetaHumanShown = MetaHuman != nullptr;
	GetMesh()->SetVisibility(!bMetaHumanShown || bTrialBody, false);
	HeadMesh->SetVisibility(!bMetaHumanShown, false);
	HandMesh->SetVisibility(!bMetaHumanShown, false);
	GetMesh()->VisibilityBasedAnimTickOption = bMetaHumanShown ? EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones : GetClass()->GetDefaultObject<AVaelCharacter>()->GetMesh()->VisibilityBasedAnimTickOption;
}

void AVaelCharacter::SetTalking(bool bTalk, bool bHoldOpen)
{
	bTalking = bTalk;
	bTalkHoldOpen = bHoldOpen;
	TalkTime = 0.0f;
	if (!bTalk)
	{
		for (const TCHAR* Shape : { TEXT("Kiefer"), TEXT("Mund_O"), TEXT("Mund_Breit") })
		{
			HeadMesh->SetMorphTarget(Shape, 0.0f);
		}
	}
}

void AVaelCharacter::UpdateTalking(float DeltaSeconds)
{
	if (!bTalking)
	{
		return;
	}
	TalkTime += DeltaSeconds;

	// About five syllables a second of uneven length; now and then a short breath with the mouth almost shut.
	// Each syllable opens the jaw and gives the lips a vowel: round (o, u), wide (e, i) or open (a).
	const float Rate = 4.6f;
	const float Phase = TalkTime * Rate + 0.35f * FMath::Sin(TalkTime * 1.7f);
	const int32 Syllable = FMath::FloorToInt(Phase);
	const float InSyllable = Phase - Syllable;
	const uint32 Hash = FCrc::MemCrc32(&Syllable, sizeof(Syllable));
	const bool bBreath = Hash % 9 == 0;
	const float Open = bTalkHoldOpen ? 1.0f : bBreath ? 0.05f : FMath::Sin(InSyllable * PI) * (0.45f + 0.45f * ((Hash >> 4) % 100) / 100.0f);
	const int32 Vowel = bTalkHoldOpen ? 2 : (Hash >> 12) % 3;
	// On the head itself: it follows the pose of the body but keeps its own morph targets
	HeadMesh->SetMorphTarget(TEXT("Kiefer"), Open);
	HeadMesh->SetMorphTarget(TEXT("Mund_O"), Vowel == 0 ? Open * 1.2f : 0.0f);
	HeadMesh->SetMorphTarget(TEXT("Mund_Breit"), Vowel == 1 ? Open * 1.3f : 0.0f);
	UE_CLOG(Syllable % 20 == 0 && InSyllable < 0.1f, LogTemp, Log, TEXT("VaelSprechen: Kiefer %.2f, Kopf %s mit %d Formen"), Open,
		*GetNameSafe(HeadMesh->GetSkeletalMeshAsset()), HeadMesh->GetSkeletalMeshAsset() != nullptr ? HeadMesh->GetSkeletalMeshAsset()->GetMorphTargets().Num() : -1);
}

void AVaelCharacter::SetHero(EVaelHeroClass InClass, bool bFemale)
{
	const int32 LookIndex = bFemale ? 1 : 0;
	const bool bFloromant = InClass == EVaelHeroClass::Floromant;
	const UVaelFloromantSettings* FloromantSettings = UVaelFloromantSettings::Get();

	// Body and head of the class; while they are missing the body stays as it is
	USkeletalMesh* Body = VaelAssets::LoadOptional(bFloromant ? FloromantSettings->BodyMeshes[LookIndex] : BodyMeshes[LookIndex]);
	USkeletalMesh* Head = VaelAssets::LoadOptional(bFloromant ? FloromantSettings->HeadMeshes[LookIndex] : HeadMeshes[LookIndex]);
	// -VaelLook=<Name>: a trial look from the creature factory (/Game/Vael/Characters/Menschen/<Name>/SK_<Name>_Koerper and _Kopf)
	// replaces the base look; its hands are part of the body. Use with -VaelNoMetaHuman to see it.
	FString TrialLook;
	bool bTrialLook = false;
	if (!bFloromant && FParse::Value(FCommandLine::Get(), TEXT("-VaelLook="), TrialLook) && !TrialLook.IsEmpty())
	{
		const FString Folder = FString::Printf(TEXT("/Game/Vael/Characters/Menschen/%s/SK_%s_"), *TrialLook, *TrialLook);
		USkeletalMesh* TrialBody = LoadObject<USkeletalMesh>(nullptr, *(Folder + TEXT("Koerper")));
		USkeletalMesh* TrialHead = LoadObject<USkeletalMesh>(nullptr, *(Folder + TEXT("Kopf")));
		if (TrialBody != nullptr && TrialHead != nullptr)
		{
			Body = TrialBody;
			Head = TrialHead;
			bTrialLook = true;
		}
	}
	if (Body != nullptr && Head != nullptr)
	{
		GetMesh()->SetSkeletalMesh(Body);
		HeadMesh->SetSkeletalMesh(Head);
		HeadMesh->SetLeaderPoseComponent(GetMesh());

		// The Floromant has no hand part yet: its hands are on the body
		USkeletalMesh* Hands = bFloromant || bTrialLook ? nullptr : VaelAssets::LoadOptional(HandMeshes[LookIndex]);
		HandMesh->SetSkeletalMesh(Hands);
		HandMesh->SetLeaderPoseComponent(Hands != nullptr ? GetMesh() : nullptr);
		BaseLook = LookIndex;
		bTrialBody = bTrialLook;

		if (bHasPlayerColor)
		{
			SetPlayerColor(PlayerColor);
		}
	}

	if (bHeroSet && HeroClass == InClass)
	{
		if (GetWorld() != nullptr && GetWorld()->HasBegunPlay())
		{
			SetMetaHumanShown(bMetaHumanByDefault);
		}
		return;
	}

	// A new class: nothing queued or grown stays, the wings come or go, Saft or mana fills up
	if (bHeroSet && HeroClass == EVaelHeroClass::Floromant)
	{
		Floromant->WitherAll();
	}

	HeroClass = InClass;
	bHeroSet = true;

	ElementComponent->ClearQueue();
	// The orbit of queued elements and the floating grimoire belong to the mage alone; the engineer has his tools instead
	const bool bMage = InClass == EVaelHeroClass::Mage;
	ElementOrbit->SetVisibility(bMage, true);
	FloatingGrimoire->SetAllowed(bMage);
	Wings->SetWingsShown(bFloromant);

	UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	const float MaxMana = bFloromant ? FloromantSettings->MaxSaft : StartingMana;
	AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetMaxManaAttribute(), MaxMana);
	AbilitySystem->SetNumericAttributeBase(UVaelAttributeSet::GetManaAttribute(), MaxMana);
	SetManaRegen(bFloromant ? FloromantSettings->SaftPerSecond : MageManaRegen);

	UE_LOG(LogVael, Log, TEXT("'%s' plays the %s"), *GetNameSafe(this), bFloromant ? TEXT("Floromant") : bMage ? TEXT("mage") : TEXT("engineer"));
	ApplyFigure(FigureHeight, FigureBuild);
	if (GetWorld() != nullptr && GetWorld()->HasBegunPlay())
	{
		SetMetaHumanShown(bMetaHumanByDefault);
	}
}

void AVaelCharacter::BeginPlay()
{
	Super::BeginPlay();

	// The animations of the mage take over from the template ones as soon as they are made in the editor
	if (UClass* AnimClass = VaelAssets::LoadOptionalClass(MageAnimClass))
	{
		GetMesh()->SetAnimInstanceClass(AnimClass);
	}

	bMetaHumanByDefault = !FParse::Param(FCommandLine::Get(), TEXT("VaelNoMetaHuman"));
	if (!bHeroSet)
	{
		SetHero(EVaelHeroClass::Mage, false);
	}
	SetMetaHumanShown(bMetaHumanByDefault);

	LoadedDodgeMontage = VaelAssets::LoadOptional(DodgeMontage);
	LoadedSpellDashMontage = VaelAssets::LoadOptional(SpellDashMontage);

	DefaultMeshScale = GetMesh()->GetRelativeScale3D();
	OriginalMeshScale = DefaultMeshScale;
	bOriginalMeshScaleSet = true;
	ApplyFigure(FigureHeight, FigureBuild);
	DefaultMeshLocation = GetMesh()->GetRelativeLocation();
	DefaultWalkSpeed = GetCharacterMovement()->MaxWalkSpeed;

	// Every player starts with a few healing potions in the bag
	const UVaelItemSettings* ItemSettings = UVaelItemSettings::Get();
	if (const UVaelMaterial* Potion = ItemSettings->StartingPotion.LoadSynchronous())
	{
		MaterialBag->AddMaterial(Potion, ItemSettings->StartingPotionCount);
	}

	ElementOrbit->SetRelativeLocation(FVector(0.f, 0.f, QueueOrbHeight));

	const UVaelMagicSettings* MagicSettings = UVaelMagicSettings::Get();
	LoadedElementSelectMontage = VaelAssets::LoadOptional(MagicSettings->ElementSelectMontage);

	// The light sits at the casting hand, or in front of the chest while the mesh has no such socket
	if (GetMesh()->DoesSocketExist(MagicSettings->CastSocketName))
	{
		HandLight->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, MagicSettings->CastSocketName);
	}
	else
	{
		HandLight->AttachToComponent(RootComponent, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		HandLight->SetRelativeLocation(FVector(45.0f, 20.0f, 25.0f));
	}

	// The hand glows in the color of the chosen elements, once the effect exists
	HandEffect = VaelEffects::Attach(VaelAssets::LoadOptional(MagicSettings->HandEffect), GetMesh(), MagicSettings->CastSocketName, FLinearColor::White, 0.0f, false);
	if (HandEffect != nullptr)
	{
		HandEffect->Deactivate();
	}

	ElementComponent->OnQueueChanged.AddUObject(this, &AVaelCharacter::OnElementQueueChanged);
	RefreshQueueOrbs();

	RestoreFromSave();
}

void AVaelCharacter::RefreshHandEffect()
{
	const TArray<EVaelElement>& Queue = ElementComponent->GetQueue();

	// The light at the hand works without the effect: newest element as color, brighter with every element and from the environment
	if (Queue.IsEmpty())
	{
		CurrentHandLightIntensity = 0.0f;
		HandLight->SetVisibility(false);
	}
	else
	{
		const int32 NewestLit = Queue.Num() - 1;
		CurrentHandLightIntensity = HandLightIntensity * (0.6f + 0.4f * Queue.Num()) * (ElementComponent->IsFromEnvironment(NewestLit) ? 2.0f : 1.0f);
		HandLight->SetLightColor(UVaelMagicSettings::Get()->GetElementColor(Queue[NewestLit]));
		HandLight->SetVisibility(true);
	}

	if (HandEffect == nullptr)
	{
		return;
	}

	if (Queue.IsEmpty())
	{
		HandEffect->Deactivate();
		return;
	}

	// The newest element colors the glow; drawn from the environment it shines twice as strong
	const int32 Newest = Queue.Num() - 1;
	HandEffect->SetVariableLinearColor(VaelEffects::ColorParameter, UVaelMagicSettings::Get()->GetElementColor(Queue[Newest]));
	HandEffect->SetVariableFloat(VaelEffects::IntensityParameter, ElementComponent->IsFromEnvironment(Newest) ? 2.0f : 1.0f);
	HandEffect->SetVariableFloat(VaelEffects::RadiusParameter, Queue.Num());

	if (!HandEffect->IsActive())
	{
		HandEffect->Activate(true);
	}
}

void AVaelCharacter::OnElementQueueChanged()
{
	const int32 NumQueued = ElementComponent->GetQueue().Num();
	const bool bElementAdded = NumQueued > NumQueuedElements;
	NumQueuedElements = NumQueued;

	RefreshQueueOrbs();
	RefreshHandEffect();

	// A short gesture of the hand for each chosen element, unless a spell or a roll is playing
	const UAbilitySystemComponent* AbilitySystem = GetAbilitySystemComponent();
	const bool bBusy = bIsDodging || AbilitySystem->HasMatchingGameplayTag(VaelTags::State_Casting) || AbilitySystem->HasMatchingGameplayTag(VaelTags::State_Channeling);

	if (bElementAdded && !bBusy && LoadedElementSelectMontage != nullptr)
	{
		PlayAnimMontage(LoadedElementSelectMontage);
	}
}

void AVaelCharacter::RefreshQueueOrbs()
{
	ElementOrbit->ShowQueue(*ElementComponent);
}

void AVaelCharacter::FlickerHandLight()
{
	const float Time = GetWorld()->GetTimeSeconds();

	if (CurrentHandLightIntensity > 0.0f)
	{
		HandLight->SetIntensity(CurrentHandLightIntensity * (1.0f + 0.16f * FMath::Sin(Time * 9.0f) + 0.09f * FMath::Sin(Time * 23.0f)));
	}
}

void AVaelCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	FlickerHandLight();
	UpdateHover(DeltaSeconds);
	UpdatePalmCharge();
	UpdateTalking(DeltaSeconds);

#if ENABLE_DRAW_DEBUG
	if (bShowStatusText)
	{
		const FString Status = bDowned
			? FString::Printf(TEXT("Am Boden   Wiederbeleben %.0f %%"), 100.f * ReviveProgress / FMath::Max(ReviveDuration, 0.01f))
			: FString::Printf(TEXT("Leben %.0f   Mana %.0f   %s"), GetHealth(), GetMana(), *GetStatusText().ToString());
		DrawDebugString(GetWorld(), FVector(0.f, 0.f, QueueOrbHeight + 45.f), Status, this, bDowned ? FColor(255, 107, 94) : FColor::White, 0.f, true);
	}
#endif

	if (bDowned)
	{
		TickRevive(DeltaSeconds);
		return;
	}

	TickCold(DeltaSeconds);

	// Channeling a spell holds the mage back
	const bool bChanneling = GetAbilitySystemComponent()->HasMatchingGameplayTag(VaelTags::State_Channeling);
	const float Burden = GetWorld()->GetTimeSeconds() < BurdenEndTime ? BurdenMultiplier : 1.0f;
	const float Bracing = IsFloromant() ? Floromant->GetMoveSpeedScale() : IsEngineer() ? Engineer->GetMoveSpeedScale() : 1.0f;
	const UVaelPotionEffects* Potions = UVaelPotionEffects::Find(this);
	const float PotionSpeed = Potions != nullptr ? Potions->GetSpeedMultiplier() : 1.0f;
	const UVaelWorldSettings* ColdSettings = UVaelWorldSettings::Get();
	const float ColdSpeed = FMath::Lerp(1.0f, ColdSettings->ColdSlowest,
		FMath::Clamp((Cold - ColdSettings->ColdSlowFrom) / FMath::Max(100.0f - ColdSettings->ColdSlowFrom, 1.0f), 0.0f, 1.0f));
	GetCharacterMovement()->MaxWalkSpeed = bObserving || IsExhausted() ? 0.0f : DefaultWalkSpeed * (bChanneling ? UVaelMagicSettings::Get()->ChannelMoveSpeedMultiplier : 1.0f) * Burden * Bracing * PotionSpeed * ColdSpeed;

	if (bObserving)
	{
		UpdateFocus();
	}

	if (bIsDodging)
	{
		if (GetWorld()->GetTimeSeconds() >= DodgeEndTime && !(IsEngineer() && Engineer->WantsRollOn()))
		{
			EndDodge();

			// A spell dash ends in a burst around the player
			if (DashBurstRadius > 0.0f)
			{
				UVaelCombatStatics::ApplySpellHitInRadius(this, GetActorLocation(), DashBurstRadius, DashBurst);
				ShowDashBurst();
				DashBurstRadius = 0.0f;
			}
		}
		else
		{
			// Hold the roll speed, leave falling to the movement component
			UCharacterMovementComponent* Movement = GetCharacterMovement();
			Movement->Velocity = FVector(DodgeDirection.X * CurrentDodgeSpeed, DodgeDirection.Y * CurrentDodgeSpeed, Movement->Velocity.Z);
		}
	}
}

bool AVaelCharacter::TeleportTo(const FVector& DestLocation, const FRotator& DestRotation, bool bIsATest, bool bNoCheck)
{
	if (!bIsATest && PositionGuard != nullptr)
	{
		PositionGuard->NoteTeleport(DestLocation);
	}
	return Super::TeleportTo(DestLocation, DestRotation, bIsATest, bNoCheck);
}

void AVaelCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// Class and body the slot has chosen on the page "Gestalt"
	const AVaelPlayerController* LookOwner = Cast<AVaelPlayerController>(NewController);
	if (const UVaelHeroSubsystem* Heroes = LookOwner != nullptr ? UVaelHeroSubsystem::Get(this) : nullptr)
	{
		const FVaelHeroChoice Choice = Heroes->GetChoice(LookOwner->GetPlayerSlot());
		SetHero(Choice.Class, Choice.bFemale);
		ApplyFigure(Choice.Height, Choice.Build);
	}

	const AVaelPlayerController* VaelController = Cast<AVaelPlayerController>(NewController);
	const AVaelGameMode* GameMode = GetWorld()->GetAuthGameMode<AVaelGameMode>();

	if (VaelController != nullptr && GameMode != nullptr)
	{
		SetPlayerColor(GameMode->GetPlayerColor(VaelController->GetPlayerSlot()));

		UE_LOG(LogVael, Log, TEXT("Player slot %d controls '%s'"), VaelController->GetPlayerSlot(), *GetNameSafe(this));
	}

	RestoreFromSave();
}

void AVaelCharacter::RestoreFromSave()
{
	// Once, as soon as the character is set up and it is known which slot plays it; that order differs between the first player and those who join
	const AVaelPlayerController* VaelController = GetController<AVaelPlayerController>();
	const UVaelSaveSubsystem* Save = UVaelSaveSubsystem::Get(this);
	if (bRestoredFromSave || !HasActorBegunPlay() || VaelController == nullptr || Save == nullptr)
	{
		return;
	}

	bRestoredFromSave = true;
	Save->RestorePlayer(this, VaelController->GetPlayerSlot());

	// Come in through a cave mouth: put down in front of the mouth it leads to
	if (UVaelCaveTravel* Travel = UVaelCaveTravel::Get(this))
	{
		Travel->OnPlayerReady(this);
	}
}

bool AVaelCharacter::StartDodge(const FVector& WorldDirection)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (bDowned || bIsDodging || IsExhausted() || Now < NextDodgeTime || !GetCharacterMovement()->IsMovingOnGround())
	{
		return false;
	}

	DodgeDirection = WorldDirection.GetSafeNormal2D();
	if (DodgeDirection.IsNearlyZero())
	{
		DodgeDirection = GetActorForwardVector().GetSafeNormal2D();
	}

	bIsDodging = true;
	CurrentDodgeSpeed = DodgeSpeed;
	DashBurstRadius = 0.0f;
	DodgeEndTime = Now + DodgeDuration;
	DodgeSafeEndTime = DodgeEndTime;
	NextDodgeTime = Now + DodgeCooldown;

	BeginRollLook(LoadedDodgeMontage, DodgeDuration * DodgeLookStretch);

	return true;
}

bool AVaelCharacter::StartSpellDash(const FVector& WorldDirection, float Speed, float Duration, const FVaelSpellHit& InDashBurst, float BurstRadius)
{
	if (bDowned)
	{
		return false;
	}

	DodgeDirection = WorldDirection.GetSafeNormal2D();
	if (DodgeDirection.IsNearlyZero())
	{
		DodgeDirection = GetActorForwardVector().GetSafeNormal2D();
	}

	// Rides on the movement of a dodge roll, which also keeps the player safe while dashing
	bIsDodging = true;
	CurrentDodgeSpeed = Speed;
	DashBurst = InDashBurst;
	DashBurstRadius = BurstRadius;
	DashStartLocation = GetActorLocation();
	DodgeEndTime = GetWorld()->GetTimeSeconds() + Duration;
	DodgeSafeEndTime = DodgeEndTime;

	// A Böe is skated (the gesture poses the stride): no roll, only the body turned the way it goes
	float GestureSeconds = 0.0f;
	if (GetCastGesture(GestureSeconds) == EVaelCastGesture::Skate)
	{
		GetCharacterMovement()->bUseControllerDesiredRotation = false;
		SetActorRotation(DodgeDirection.Rotation());
		ActiveRollMontage = nullptr;
	}
	else
	{
		BeginRollLook(LoadedSpellDashMontage != nullptr ? LoadedSpellDashMontage : LoadedDodgeMontage, Duration);
	}

	// Riding on the wind: streaks wrap the body, shimmer and dust are left along the path
	if (InDashBurst.Element == EVaelElement::Air)
	{
		AVaelAirBlast::SpawnTrail(this, Duration);
	}

	return true;
}

void AVaelCharacter::ShowDashBurst()
{
	const FVector Center = GetActorLocation();
	const FLinearColor Color = UVaelMagicSettings::Get()->GetElementColor(DashBurst.Element);

	if (DashBurst.bLightning)
	{
		// The jump leaves a bolt along its path, and lightning lashes out all around where it lands
		AVaelLightningBolt::Spawn(this, DashStartLocation, Center, Color, 0.3f, 1.3f, false);

		const float FeetHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 0.6f;
		const float FirstAngle = FMath::FRandRange(0.0f, 360.0f);
		for (int32 BoltIndex = 0; BoltIndex < DashLightningBolts; ++BoltIndex)
		{
			const float Angle = FMath::DegreesToRadians(FirstAngle + BoltIndex * 360.0f / DashLightningBolts + FMath::FRandRange(-15.0f, 15.0f));
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);

			AVaelLightningBolt::Spawn(this, Center, Center + Out * DashBurstRadius * FMath::FRandRange(0.75f, 1.0f) - FVector(0.0f, 0.0f, FeetHeight), Color, 0.22f, 0.8f, true);
		}

		return;
	}

	if (DashBurst.Element == EVaelElement::Air)
	{
		// A ring of wind pushes out all around
		AVaelSpellGust::Spawn(this, Center, DodgeDirection, DashBurstRadius, 180.0f, Color);
		return;
	}

#if ENABLE_DRAW_DEBUG
	DrawDebugCircle(GetWorld(), Center, DashBurstRadius, 32, Color.ToFColor(true), false, 0.25f, 0, 4.0f, FVector::ForwardVector, FVector::RightVector, false);
#endif
}

void AVaelCharacter::UpdateHover(float DeltaSeconds)
{
	if (!IsFloromant() || bDowned)
	{
		FlightPose = FVaelFlightPose();
		if (!bDowned && !GetMesh()->GetRelativeLocation().Equals(DefaultMeshLocation))
		{
			GetMesh()->SetRelativeLocation(DefaultMeshLocation);
		}
		if (FlightShadow != nullptr && FlightShadow->IsVisible())
		{
			FlightShadow->SetVisibility(false);
		}
		return;
	}

	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const float Time = GetWorld()->GetTimeSeconds();
	// A hitch must not throw the leg pendulum out of its swing
	const float Delta = FMath::Clamp(DeltaSeconds, 0.001f, 1.0f / 30.0f);

	// How fast she flies and how her speed changes; speeding up, braking and turning all tip her body
	const FVector Velocity = GetVelocity() * FVector(1.0f, 1.0f, 0.0f);
	const float TopSpeed = FMath::Max(DefaultWalkSpeed, 1.0f);
	FlightAccel = FMath::VInterpTo(FlightAccel, (Velocity - FlightLastVelocity) / Delta, Delta, 6.0f);
	FlightLastVelocity = Velocity;
	FlightSpeedShare = FMath::FInterpTo(FlightSpeedShare, FMath::Min(Velocity.Size() / TopSpeed, 1.0f), Delta, 4.0f);
	const float Brake = Velocity.IsNearlyZero(1.0f) && FlightAccel.IsNearlyZero(50.0f) ? 0.0f
		: FMath::Clamp(-(FlightAccel | Velocity.GetSafeNormal()) / Settings->FlightAccelReference, 0.0f, 1.0f);

	// While a hand fires she lands and braces herself; rooted she stands on the ground, anchored against the wind
	// Taking root she comes down at once, so she stands to stamp her feet into the ground (Boris 2026-11-19)
	const float Landed = FMath::Max3(Floromant->GetStance(true), Floromant->GetStance(false), FMath::SmoothStep(0.0f, 0.1f, Floromant->GetRootGrowth()));
	const float Flying = 1.0f - Landed;

	// A little above the ground, rising and sinking slowly, higher when she flies fast, high up on R3; soaked wings carry her lower.
	// Collision and walking stay as for every class
	const float Rise = Floromant->GetRise();
	const float Soaked = Floromant->GetWingWetness();
	const float Bob = FMath::Sin(Time * Settings->HoverBobSpeed * 2.0f * UE_PI + GetUniqueID()) * Settings->HoverBob * (1.0f - 0.6f * FlightSpeedShare);
	const float Height = (Settings->HoverHeight + Bob + Settings->FlightRise * FlightSpeedShare + Settings->RiseHeight * FMath::SmoothStep(0.0f, 1.0f, Rise))
		* (1.0f - Settings->SoakedHeightLoss * Soaked) * Flying;

	// The wind pushes her about in the air, harder up high; on the ground she stands against it
	const FVector Wind = AVaelRegion::GetWindAt(GetWorld(), GetActorLocation()) * FVector(1.0f, 1.0f, 0.0f);
	const float WindShare = FMath::Min(Wind.Size() / Settings->WindReference, 1.5f) * Flying;
	// The wings still shake in the wind while she stands, harder while she flies
	const float WingWind = FMath::Min(Wind.Size() / Settings->WindReference, 1.5f) * FMath::Lerp(0.5f, 1.0f, Flying);
	if (!Wind.IsNearlyZero() && Flying > 0.0f && !bIsDodging)
	{
		AddActorWorldOffset(Wind * Settings->WindDrift * (1.0f + Rise) * Flying * Delta, true);
	}

	// The body tips into the way she flies and further while she speeds up or turns, and leans into the wind; the lean is a
	// horizontal vector, its length the degrees
	FVector TargetLean = Velocity / TopSpeed * Settings->FlightLean + FlightAccel / Settings->FlightAccelReference * Settings->FlightAccelLean
		- Wind.GetSafeNormal() * Settings->WindLean * FMath::Min(WindShare, 1.0f);
	TargetLean = TargetLean.GetClampedToMaxSize(Settings->FlightMaxLean) * Flying;
	FlightLean = FMath::VInterpTo(FlightLean, TargetLean, Delta, Settings->FlightLeanSpeed);

	// The legs hang like a pendulum: they lag behind the tipping body and swing past before they settle
	const FVector LegPull = (FlightLean - FlightLegLag) * Settings->FlightLegStiffness - FlightLegLagSpeed * Settings->FlightLegDamping;
	FlightLegLagSpeed += LegPull * Delta;
	FlightLegLag += FlightLegLagSpeed * Delta;

	// Worked out in the world, handed on in the space of the mesh (animation) and of the actor (wings)
	const FVector LeanAxis = FVector::CrossProduct(FVector::UpVector, FlightLean);
	const FQuat Tilt = LeanAxis.IsNearlyZero(0.001f) ? FQuat::Identity : FQuat(LeanAxis.GetSafeNormal(), FMath::DegreesToRadians(FlightLean.Size()));
	const FQuat MeshRotation = GetMesh()->GetComponentQuat();
	const FQuat ActorRotation = GetActorQuat();

	FlightPose.Weight = Flying;
	FlightPose.Tilt = MeshRotation.Inverse() * Tilt * MeshRotation;
	const FVector TrailingLegSwing = (FlightLean - FlightLegLag) - Velocity / TopSpeed * Settings->FlightLegTrail * Flying;
	FlightPose.LegSwing = MeshRotation.UnrotateVector(TrailingLegSwing);
	// Slow paddling of the legs in turn while she hovers, quieter in fast flight when they trail behind
	const float Paddle = Settings->FlightLegKick * Flying * (1.0f - 0.5f * FlightSpeedShare);
	const float PaddlePhase = Time * 0.65f * 2.0f * UE_PI + GetUniqueID() * 0.7f;
	FlightPose.LegKick[0] = Paddle * FMath::Sin(PaddlePhase);
	FlightPose.LegKick[1] = -Paddle * FMath::Sin(PaddlePhase + 0.4f);
	FlightPose.KneeBend = Settings->FlightKneeBend * Flying * (1.0f + 0.25f * FMath::Sin(PaddlePhase * 0.7f) + 0.4f * FlightSpeedShare);
	FlightPose.FootPoint = Settings->FlightFootPoint * Flying;

	GetMesh()->SetRelativeLocation(DefaultMeshLocation + FVector(0.0f, 0.0f, Height));

	// The wings sit on her back, so they tip with the body around the pelvis
	FVector Pivot(0.0f, 0.0f, Height);
	if (GetMesh()->DoesSocketExist(TEXT("pelvis")))
	{
		Pivot = GetMesh()->GetSocketTransform(TEXT("pelvis"), RTS_Actor).GetLocation();
	}
	const FQuat WingTilt = ActorRotation.Inverse() * Tilt * ActorRotation;
	Wings->SetRelativeLocationAndRotation(Pivot + WingTilt.RotateVector(FVector(0.0f, 0.0f, Height) - Pivot), WingTilt);
	Wings->SetFlight(FlightSpeedShare * Flying, Brake * Flying, Soaked, WingWind);

	UpdateFlightShadow(Height, Landed);
}

void AVaelCharacter::UpdateFlightShadow(float Height, float Landed)
{
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	if (FlightShadow == nullptr)
	{
		UMaterialInterface* Material = VaelAssets::LoadOptional(Settings->ShadowMaterial);
		if (Material == nullptr)
		{
			return;
		}

		FlightShadowMaterial = UMaterialInstanceDynamic::Create(Material, this);
		FlightShadow = NewObject<UDecalComponent>(this, TEXT("FlightShadow"));
		FlightShadow->SetDecalMaterial(FlightShadowMaterial);
		FlightShadow->DecalSize = FVector(30.0f, Settings->ShadowRadius, Settings->ShadowRadius);
		FlightShadow->SetupAttachment(RootComponent);
		FlightShadow->SetUsingAbsoluteRotation(true);
		FlightShadow->SetUsingAbsoluteScale(true);
		FlightShadow->RegisterComponent();
		FlightShadow->SetWorldRotation(FRotator(-90.0f, 0.0f, 0.0f));
	}

	// Under the feet, a box that reaches a little into the ground and not up to the dangling legs; wider and fainter the higher she flies
	const float Feet = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Widen = 1.0f + Height / 120.0f;
	FlightShadow->SetWorldScale3D(FVector(1.0f, Widen, Widen));
	FlightShadow->SetRelativeLocation(FVector(0.0f, 0.0f, -Feet - 10.0f));
	FlightShadow->SetVisibility(true);
	FlightShadowMaterial->SetScalarParameterValue(TEXT("Strength"), Settings->ShadowStrength * (1.0f - Height / 250.0f) * (1.0f - 0.5f * Landed));
}

void AVaelCharacter::BeginRollLook(UAnimMontage* Montage, float Duration)
{
	// The body rolls the way it moves; it turns back to the aim direction afterwards
	GetCharacterMovement()->bUseControllerDesiredRotation = false;
	SetActorRotation(DodgeDirection.Rotation());

	ActiveRollMontage = nullptr;

	// A Floromant doesn't roll: a quick beat of the wings carries it aside in a cloud of pink and turquoise petals
	if (IsFloromant())
	{
		Wings->Burst(Duration + 0.15f);
		for (const FLinearColor& Color : { FLinearColor(0.82f, 0.4f, 0.6f), FLinearColor(0.31f, 0.7f, 0.66f) })
		{
			FVaelDebris Petals;
			Petals.Count = 10;
			Petals.Spread = 30.0f;
			Petals.Speed = 160.0f;
			Petals.Lift = 140.0f;
			Petals.Gravity = 120.0f;
			Petals.Drag = 2.5f;
			Petals.Lifetime = 0.9f;
			Petals.MinSize = 3.0f;
			Petals.MaxSize = 6.0f;
			Petals.Color = Color;
			Petals.Glow = 1.5f;
			Petals.bSoft = true;
			Petals.bLandOnGround = false;
			AVaelDebrisBurst::Spawn(this, GetActorLocation() - DodgeDirection * 40.0f, Petals);
		}
		return;
	}

	if (Montage != nullptr && Duration > 0.0f && PlayAnimMontage(Montage, Montage->GetPlayLength() / Duration) > 0.0f)
	{
		ActiveRollMontage = Montage;
		GetMesh()->SetRelativeScale3D(DefaultMeshScale);
	}
	else
	{
		GetMesh()->SetRelativeScale3D(DefaultMeshScale * FVector(1.f, 1.f, DodgeMeshSquash));
	}
}

void AVaelCharacter::SetPlayerColor(const FLinearColor& Color)
{
	PlayerColor = Color;
	bHasPlayerColor = true;

	if (UMaterialInstanceDynamic* MarkerMaterial = PlayerMarker->CreateAndSetMaterialInstanceDynamic(0))
	{
		MarkerMaterial->SetVectorParameterValue(MarkerColorParameter, Color);
	}

	USkeletalMeshComponent* BodyMesh = GetMesh();
	for (int32 MaterialIndex = 0; MaterialIndex < BodyMesh->GetNumMaterials(); ++MaterialIndex)
	{
		if (UMaterialInstanceDynamic* BodyMaterial = BodyMesh->CreateAndSetMaterialInstanceDynamic(MaterialIndex))
		{
			BodyMaterial->SetVectorParameterValue(BodyTintParameter, Color);
		}
	}
}

void AVaelCharacter::PlayCastGesture(EVaelCastGesture Gesture)
{
	CastGesture = Gesture;
	CastGestureStartTime = GetWorld()->GetTimeSeconds();

	// Every stride of a held Böe pushes off with the other leg
	if (Gesture == EVaelCastGesture::Skate)
	{
		SkateSide = 1 - SkateSide;
	}

	// Water winds round the hands that carry a wave, both for the Flutwelle; grit and dust trickle from the fists of earth;
	// streaks of wind wind round the hands of air (the skating stride rides the wind with the whole body instead)
	const bool bWater = Gesture == EVaelCastGesture::WaveSweep || Gesture == EVaelCastGesture::WaveHeave;
	const bool bEarth = Gesture == EVaelCastGesture::Backfist || Gesture == EVaelCastGesture::WallRise || Gesture == EVaelCastGesture::GroundSlam;
	const bool bAir = Gesture == EVaelCastGesture::FanSlap || Gesture == EVaelCastGesture::Stir;
	if (bWater || bEarth || bAir)
	{
		if (IsValid(HandWater))
		{
			HandWater->Finish();
		}
		const bool bBothHands = Gesture == EVaelCastGesture::WaveHeave || Gesture == EVaelCastGesture::WallRise || Gesture == EVaelCastGesture::GroundSlam;
		HandWater = NewObject<UVaelHandWaterComponent>(this);
		HandWater->RegisterComponent();
		HandWater->Start(GetMesh(), bBothHands, UVaelMagicSettings::Get()->GetGestureRelease(Gesture), bEarth ? EVaelHandMatter::Earth : bAir ? EVaelHandMatter::Air : EVaelHandMatter::Water);
	}
}

void AVaelCharacter::CallToSky(const FVector& SkyPoint, const FLinearColor& Color)
{
	UVaelSkyThreadsComponent* Threads = NewObject<UVaelSkyThreadsComponent>(this);
	Threads->RegisterComponent();
	Threads->Start(SkyPoint, Color, UVaelMagicSettings::Get()->SkyCallReleaseTime);
}

void AVaelCharacter::PushOffWithWind()
{
	// A puff of wind blows out from the foot that pushes off, outwards and back
	const FName FootBone = SkateSide == 0 ? TEXT("foot_l") : TEXT("foot_r");
	const FVector Foot = GetMesh()->GetBoneIndex(FootBone) != INDEX_NONE ? GetMesh()->GetBoneLocation(FootBone) : GetActorLocation() - FVector(0.0f, 0.0f, GetSimpleCollisionHalfHeight());
	const FVector Outward = GetActorRightVector() * (SkateSide == 0 ? -1.0f : 1.0f);
	const FVector Away = (Outward * 0.7f - GetActorForwardVector() * 0.7f).GetSafeNormal();
	AVaelSpellGust::Spawn(this, Foot + FVector(0.0f, 0.0f, 10.0f), Away, SkatePuffReach, SkatePuffHalfAngle, UVaelMagicSettings::Get()->GetElementColor(EVaelElement::Air));
}

void AVaelCharacter::FlingHandWater(const FVector& Direction)
{
	if (IsValid(HandWater))
	{
		HandWater->Fling(Direction);
	}
}

EVaelCastGesture AVaelCharacter::GetCastGesture(float& OutSeconds) const
{
	OutSeconds = GetWorld()->GetTimeSeconds() - CastGestureStartTime;

	// A beam from the palm has no fixed length: it stands while the beam burns and through the pause afterwards
	if (CastGesture == EVaelCastGesture::PalmBeam)
	{
		const bool bBurning = GetAbilitySystemComponent()->HasMatchingGameplayTag(VaelTags::State_Channeling);
		return bBurning || OutSeconds < UVaelMagicSettings::Get()->PalmReleaseTime + 0.2f ? CastGesture : EVaelCastGesture::None;
	}

	// A wave or a slam that left the mage spent stands as long as the pause lasts, and ends with it
	if (CastGesture == EVaelCastGesture::WaveSweep || CastGesture == EVaelCastGesture::WaveHeave || CastGesture == EVaelCastGesture::GroundSlam || CastGesture == EVaelCastGesture::Stir)
	{
		const UVaelMagicSettings* MagicSettings = UVaelMagicSettings::Get();
		const bool bSpentByThis = ExhaustionStartTime >= CastGestureStartTime;
		const bool bBeforeRelease = OutSeconds < MagicSettings->GetGestureRelease(CastGesture) + 0.05f;
		return bBeforeRelease || IsExhausted() || (!bSpentByThis && OutSeconds < MagicSettings->GetGestureDuration(CastGesture)) ? CastGesture : EVaelCastGesture::None;
	}

	return OutSeconds < UVaelMagicSettings::Get()->GetGestureDuration(CastGesture) ? CastGesture : EVaelCastGesture::None;
}

void AVaelCharacter::UpdatePalmCharge()
{
	// While the arm gathers for a beam, fire wells up in the open hand; the ball of the beam takes over from it at the release
	float Seconds = 0.0f;
	const float Release = UVaelMagicSettings::Get()->PalmReleaseTime;
	FVector Palm;
	const bool bGathering = GetCastGesture(Seconds) == EVaelCastGesture::PalmBeam && Seconds < Release && GetGesturePalm(Palm);
	if (!bGathering)
	{
		if (PalmCharge != nullptr)
		{
			PalmCharge->Extinguish(0.12f, true);
			PalmCharge = nullptr;
		}
		return;
	}

	if (PalmCharge == nullptr)
	{
		PalmCharge = NewObject<UVaelFireComponent>(this);
		PalmCharge->SetupAttachment(RootComponent);
		PalmCharge->SetUsingAbsoluteLocation(true);
		PalmCharge->RegisterComponent();
		FVaelFireShape Ball;
		Ball.Radius = 13.0f;
		Ball.Height = 30.0f;
		Ball.Heat = 1.3f;
		Ball.Smoke = 0.1f;
		Ball.Speed = 2.0f;
		Ball.Tongues = 12;
		Ball.bBall = true;
		Ball.bFloating = true;
		Ball.bLight = false;
		PalmCharge->Ignite(Ball, 0.05f);
	}
	PalmCharge->SetWorldLocation(Palm + GetActorForwardVector() * 5.0f);
	PalmCharge->SetSizeScale(FMath::Lerp(0.1f, 1.0f, FMath::SmoothStep(0.0f, Release, Seconds)));
}

void AVaelCharacter::BeginCastExhaustion(float Seconds, bool bSteam)
{
	if (Seconds <= 0.0f || bDowned)
	{
		return;
	}

	ExhaustionStartTime = GetWorld()->GetTimeSeconds();
	ExhaustionEndTime = ExhaustionStartTime + Seconds;

	// Counts as channeling: nothing can be chosen or cast until it is over, and the gesture stays up
	GetAbilitySystemComponent()->AddLooseGameplayTag(VaelTags::State_Channeling);
	GetWorldTimerManager().SetTimer(ExhaustionTimer, this, &AVaelCharacter::EndCastExhaustion, Seconds);

	if (!bSteam)
	{
		return;
	}
	UVaelHandSteamComponent* Steam = NewObject<UVaelHandSteamComponent>(this);
	Steam->SetupAttachment(RootComponent);
	Steam->RegisterComponent();
	if (!Steam->Start(Seconds))
	{
		Steam->DestroyComponent();
	}
}

void AVaelCharacter::EndCastExhaustion()
{
	ExhaustionEndTime = 0.0f;
	GetAbilitySystemComponent()->RemoveLooseGameplayTag(VaelTags::State_Channeling);
}

float AVaelCharacter::GetCastExhaustion() const
{
	if (!IsExhausted())
	{
		return 0.0f;
	}
	return FMath::Clamp((GetWorld()->GetTimeSeconds() - ExhaustionStartTime) / FMath::Max(ExhaustionEndTime - ExhaustionStartTime, 0.01f), 0.0f, 1.0f);
}

bool AVaelCharacter::IsCastStance() const
{
	float Seconds = 0.0f;
	const EVaelCastGesture Gesture = GetCastGesture(Seconds);
	return Gesture == EVaelCastGesture::GripPoint || Gesture == EVaelCastGesture::PalmBeam || Gesture == EVaelCastGesture::WaveHeave
		|| Gesture == EVaelCastGesture::WallRise || Gesture == EVaelCastGesture::GroundSlam;
}

bool AVaelCharacter::GetGesturePalm(FVector& OutLocation) const
{
	const USkeletalMeshComponent* Body = GetMesh();
	if (Body->GetBoneIndex(TEXT("hand_r")) == INDEX_NONE || Body->GetBoneIndex(TEXT("middle_01_r")) == INDEX_NONE)
	{
		return false;
	}

	// The middle of the palm lies between the wrist and the knuckle of the middle finger
	OutLocation = (Body->GetBoneLocation(TEXT("hand_r")) + Body->GetBoneLocation(TEXT("middle_01_r"))) * 0.5f;
	return true;
}

bool AVaelCharacter::GetGestureFingertips(FVector& OutLocation) const
{
	const USkeletalMeshComponent* Body = GetMesh();
	if (Body->GetBoneIndex(TEXT("index_03_r")) == INDEX_NONE || Body->GetBoneIndex(TEXT("middle_03_r")) == INDEX_NONE)
	{
		return false;
	}

	// The last finger bones start at the outer knuckle: a little further along the fingers lie the tips
	const FVector Knuckles = (Body->GetBoneLocation(TEXT("index_03_r")) + Body->GetBoneLocation(TEXT("middle_03_r"))) * 0.5f;
	const FVector Along = (Knuckles - (Body->GetBoneLocation(TEXT("index_02_r")) + Body->GetBoneLocation(TEXT("middle_02_r"))) * 0.5f).GetSafeNormal();
	OutLocation = Knuckles + Along * 4.0f;
	return true;
}

FVector AVaelCharacter::GetMouthLocation() const
{
	const USkeletalMeshComponent* Body = GetMesh();
	if (Body->GetBoneIndex(TEXT("head")) == INDEX_NONE)
	{
		return GetActorLocation() + FVector(0.0f, 0.0f, GetSimpleCollisionHalfHeight());
	}

	// Measured on the mage models: the lips lie about 9 cm in front of the head bone and 7 cm below it
	return Body->GetBoneLocation(TEXT("head")) + GetActorForwardVector() * 9.0f - FVector(0.0f, 0.0f, 7.0f) * Body->GetComponentScale().Z;
}

void AVaelCharacter::EndDodge()
{
	bIsDodging = false;

	GetMesh()->SetRelativeScale3D(DefaultMeshScale);
	GetCharacterMovement()->bUseControllerDesiredRotation = true;

	// The dodge roll lands by itself after the body has stopped (DodgeLookStretch); other rolls end with the dash
	if (ActiveRollMontage != nullptr && ActiveRollMontage == LoadedDodgeMontage && CurrentDodgeSpeed == DodgeSpeed)
	{
		ActiveRollMontage = nullptr;
	}
	if (ActiveRollMontage != nullptr)
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_Stop(RollMontageBlendOutTime, ActiveRollMontage);
		}
		ActiveRollMontage = nullptr;
	}

	// Come out of the roll at no more than walking speed
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	const float ExitSpeed = FMath::Min(CurrentDodgeSpeed, Movement->GetMaxSpeed());
	Movement->Velocity = FVector(DodgeDirection.X * ExitSpeed, DodgeDirection.Y * ExitSpeed, Movement->Velocity.Z);
}

bool AVaelCharacter::IsInvulnerable() const
{
	const float Now = GetWorld()->GetTimeSeconds();
	return (bIsDodging && Now < DodgeSafeEndTime) || Now < InvulnerableEndTime;
}

void AVaelCharacter::HoldDodge(const FVector& WorldDirection, float Speed, float Until)
{
	if (!bIsDodging)
	{
		return;
	}
	const FVector Direction = WorldDirection.GetSafeNormal2D();
	if (!Direction.IsNearlyZero())
	{
		DodgeDirection = Direction;
		SetActorRotation(DodgeDirection.Rotation());
	}
	CurrentDodgeSpeed = Speed;
	DodgeEndTime = FMath::Max(DodgeEndTime, Until);
	NextDodgeTime = FMath::Max(NextDodgeTime, DodgeEndTime + 0.4f);
}

void AVaelCharacter::SetInvulnerableFor(float Seconds)
{
	InvulnerableEndTime = FMath::Max(InvulnerableEndTime, GetWorld()->GetTimeSeconds() + Seconds);
}

void AVaelCharacter::OnHealthChanged(float OldValue, float NewValue)
{
	Super::OnHealthChanged(OldValue, NewValue);

	if (bDowned || NewValue >= OldValue)
	{
		return;
	}

	FloatingGrimoire->NoteCombat();

	if (NewValue <= 0.0f)
	{
		GoDown();
	}
	else
	{
		// A short moment of grace keeps volleys from hitting several times at once
		SetInvulnerableFor(HitInvulnerability);
	}
}

void AVaelCharacter::GoDown()
{
	bDowned = true;
	ReviveProgress = 0.0f;

	if (bIsDodging)
	{
		EndDodge();
	}

	ElementComponent->ClearQueue();

	// Conditions end, nothing burns on
	UVaelCombatStatics::RemoveStatus(this, EVaelStatus::Wet);
	UVaelCombatStatics::RemoveStatus(this, EVaelStatus::Burning);
	UVaelCombatStatics::RemoveStatus(this, EVaelStatus::Frozen);

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->StopMovementImmediately();
	Movement->DisableMovement();

	// Placeholder for a fall animation: the body lies flat
	GetMesh()->SetRelativeScale3D(DefaultMeshScale * FVector(1.f, 1.f, 0.25f));

	UE_LOG(LogVael, Log, TEXT("Player %d is down"), GetPlayerNumber());

	if (AVaelGameMode* GameMode = GetWorld()->GetAuthGameMode<AVaelGameMode>())
	{
		GameMode->OnPlayerDowned(this);
	}
}

void AVaelCharacter::Revive(float Health, float InvulnerableSeconds)
{
	GetAbilitySystemComponent()->SetNumericAttributeBase(UVaelAttributeSet::GetHealthAttribute(), FMath::Clamp(Health, 1.0f, GetMaxHealth()));

	if (!bDowned)
	{
		return;
	}

	bDowned = false;
	ReviveProgress = 0.0f;
	SetInvulnerableFor(InvulnerableSeconds);

	GetMesh()->SetRelativeScale3D(DefaultMeshScale);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	UE_LOG(LogVael, Log, TEXT("Player %d is back on their feet"), GetPlayerNumber());
}

void AVaelCharacter::AddReviveProgress(float Seconds)
{
	if (bDowned)
	{
		ReviveProgress += Seconds;
	}
}

void AVaelCharacter::AddHeartShield(float Amount, float Seconds)
{
	HeartShieldLeft = FMath::Max(HeartShieldLeft, Amount);
	HeartShieldEndTime = GetWorld()->GetTimeSeconds() + Seconds;
}

float AVaelCharacter::GetHeartShieldLeft() const
{
	return GetWorld() != nullptr && GetWorld()->GetTimeSeconds() <= HeartShieldEndTime ? HeartShieldLeft : 0.0f;
}

float AVaelCharacter::AbsorbIncoming(float Damage, AActor* From, bool bFire)
{
	// The engineer's own armour takes its share first
	if (IsEngineer())
	{
		// and his shield, held up against what comes from ahead
		Damage = Engineer->ScaleIncoming(Damage, From, bFire);
		Engineer->OnHurt();
	}
	if (HeartShieldLeft <= 0.0f || GetWorld()->GetTimeSeconds() > HeartShieldEndTime)
	{
		HeartShieldLeft = 0.0f;
		return Damage;
	}
	const float Swallowed = FMath::Min(Damage, HeartShieldLeft);
	HeartShieldLeft -= Swallowed;
	return Damage - Swallowed;
}

void AVaelCharacter::TickRevive(float DeltaSeconds)
{
	// A teammate on their feet next to the downed player helps them up
	bool bHelped = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		const AVaelCharacter* Teammate = PlayerController != nullptr ? PlayerController->GetPawn<AVaelCharacter>() : nullptr;

		if (Teammate != nullptr && Teammate != this && !Teammate->IsDowned() && FVector::Dist2D(Teammate->GetActorLocation(), GetActorLocation()) < ReviveDistance)
		{
			bHelped = true;
			break;
		}
	}

	ReviveProgress = bHelped ? ReviveProgress + DeltaSeconds : FMath::Max(0.0f, ReviveProgress - DeltaSeconds);

	if (ReviveProgress >= ReviveDuration)
	{
		Revive(ReviveHealth, ReviveInvulnerability);
		UVaelNoticeSubsystem::Post(this, FText::Format(NSLOCTEXT("VaelPlayers", "PlayerRevived", "Spieler {0} steht wieder"), GetPlayerNumber()), FText::GetEmpty(), FLinearColor(FColor(159, 224, 168)), 3.0f);
	}
}

int32 AVaelCharacter::GetPlayerNumber() const
{
	const AVaelPlayerController* VaelController = GetController<AVaelPlayerController>();
	return VaelController != nullptr ? VaelController->GetPlayerSlot() + 1 : 1;
}

void AVaelCharacter::SetObserving(bool bInObserving)
{
	bObserving = bInObserving && !bDowned;
	UpdateFocus();
}

void AVaelCharacter::UpdateFocus()
{
	// The mouse points at the spot, the stick at a spot at the reach of the glass
	const UVaelCompendiumSettings* Settings = UVaelCompendiumSettings::Get();
	const FVector Feet = GetActorLocation() - FVector(0.0f, 0.0f, GetSimpleCollisionHalfHeight());
	const AVaelPlayerController* PlayerController = Cast<AVaelPlayerController>(GetController());
	// the engineer's own Fernglas reaches twice as far
	const float Reach = Settings->SpyglassReach * (Engineer != nullptr && Engineer->HasBuilt(VaelEngineerGear::Spyglass) ? 2.0f : 1.0f);

	FVector MouseLocation;
	if (PlayerController != nullptr && PlayerController->GetMouseAimLocation(MouseLocation))
	{
		const FVector Offset = (MouseLocation - Feet) * FVector(1.0f, 1.0f, 0.0f);
		FocusLocation = Feet + Offset.GetClampedToMaxSize(Reach);
	}
	else
	{
		FocusLocation = Feet + UVaelFormulaAbility::GetAimDirection(this) * Reach;
	}

	FHitResult GroundHit;
	if (VaelGround::TraceGround(GetWorld(), FocusLocation + FVector(0.0f, 0.0f, 300.0f), FocusLocation - FVector(0.0f, 0.0f, 600.0f), GroundHit, this))
	{
		FocusLocation = GroundHit.Location;
	}
}

float AVaelCharacter::GetIncomingDamageMultiplier(const FGameplayTagContainer& DamageTags) const
{
	// Nothing hurts players in a safe zone like the camp
	if (AVaelSafeZone::IsSafe(GetWorld(), GetActorLocation()))
	{
		return 0.0f;
	}
	// potions of the witch's kitchen: fire protection, bark skin, dodging as ash
	const UVaelPotionEffects* Potions = UVaelPotionEffects::Find(this);
	return Super::GetIncomingDamageMultiplier(DamageTags) * (Potions != nullptr ? Potions->GetIncomingMultiplier(DamageTags) : 1.0f);
}

bool AVaelCharacter::IsAboveGround() const
{
	return IsFloromant() && !bDowned && Floromant->IsUpHigh();
}

void AVaelCharacter::ApplyKnockback(const FVector& Direction, float Speed)
{
	// A rooted Floromant stands anchored in the earth
	if (!(IsFloromant() && Floromant->IsRooted()))
	{
		Super::ApplyKnockback(Direction, Speed);
	}
}

void AVaelCharacter::ApplyPull(const FVector& Location, float Speed, float DeltaSeconds)
{
	if (!(IsFloromant() && Floromant->IsRooted()))
	{
		Super::ApplyPull(Location, Speed, DeltaSeconds);
	}
}

int32 AVaelCharacter::GetPotionCount() const
{
	int32 Count = 0;
	for (const FVaelMaterialStack& Stack : MaterialBag->GetStacks())
	{
		Count += Stack.Material != nullptr && Stack.Material->IsPotion() ? Stack.Count : 0;
	}
	return Count;
}

bool AVaelCharacter::DrinkPotion()
{
	if (bDowned || GetHealth() >= GetMaxHealth() || GetWorld()->GetTimeSeconds() < NextPotionTime)
	{
		return false;
	}

	// The weakest potion first, the strong ones are kept for later
	const UVaelMaterial* Potion = nullptr;
	for (const FVaelMaterialStack& Stack : MaterialBag->GetStacks())
	{
		if (Stack.Material != nullptr && Stack.Material->IsPotion() && Stack.Count > 0 && (Potion == nullptr || Stack.Material->HealFraction < Potion->HealFraction))
		{
			Potion = Stack.Material;
		}
	}

	if (Potion == nullptr)
	{
		UVaelCombatTextSubsystem::PostPickup(this, NSLOCTEXT("VaelItems", "NoPotion", "Kein Heiltrank"), FLinearColor(FColor(158, 143, 125)));
		NextPotionTime = GetWorld()->GetTimeSeconds() + 0.6f;
		return false;
	}

	const float Amount = GetMaxHealth() * Potion->HealFraction;
	MaterialBag->RemoveMaterial(Potion, 1);
	UVaelCombatStatics::Heal(this, Amount);
	UVaelCombatTextSubsystem::PostPickup(this, FText::Format(NSLOCTEXT("VaelItems", "PotionHeal", "+{0} Leben"), FText::AsNumber(FMath::RoundToInt(Amount))), FLinearColor(FColor(120, 230, 120)));
	NextPotionTime = GetWorld()->GetTimeSeconds() + UVaelItemSettings::Get()->PotionCooldown;

	// Then it keeps healing a little for a while; a new potion starts the regeneration over
	if (Potion->RegenFraction > 0.0f && Potion->RegenSeconds > 0.0f)
	{
		PotionRegenPerSecond = GetMaxHealth() * Potion->RegenFraction / Potion->RegenSeconds;
		PotionRegenEndTime = GetWorld()->GetTimeSeconds() + Potion->RegenSeconds;
		GetWorldTimerManager().SetTimer(PotionRegenTimer, this, &AVaelCharacter::TickPotionRegen, 1.0f, true);
	}

	UE_LOG(LogVael, Log, TEXT("'%s' drinks %s, %d left"), *GetNameSafe(this), *Potion->DisplayName.ToString(), GetPotionCount());
	return true;
}

void AVaelCharacter::TickPotionRegen()
{
	if (GetWorld()->GetTimeSeconds() > PotionRegenEndTime || bDowned)
	{
		GetWorldTimerManager().ClearTimer(PotionRegenTimer);
		return;
	}

	if (GetHealth() < GetMaxHealth())
	{
		UVaelCombatStatics::Heal(this, PotionRegenPerSecond);
	}
}

float AVaelCharacter::GetExperienceFraction() const
{
	return FMath::Clamp(Experience / GetExperienceForNextLevel(), 0.0f, 1.0f);
}

void AVaelCharacter::AddExperience(float Amount)
{
	Experience += FMath::Max(Amount, 0.0f);
	while (Experience >= GetExperienceForNextLevel())
	{
		Experience -= GetExperienceForNextLevel();
		++Level;
		UVaelNoticeSubsystem::Post(this, FText::Format(NSLOCTEXT("VaelPlayers", "LevelUp", "Spieler {0} erreicht Stufe {1}"), GetPlayerNumber(), Level), FText::GetEmpty(), FLinearColor(FColor(232, 205, 140)), 3.0f);
	}
}

float AVaelCharacter::GetDodgeCooldownFraction() const
{
	const float Left = NextDodgeTime - GetWorld()->GetTimeSeconds();
	return DodgeCooldown > 0.0f ? FMath::Clamp(Left / DodgeCooldown, 0.0f, 1.0f) : 0.0f;
}

bool AVaelCharacter::IsWarmed() const
{
	const float Radius = UVaelWorldSettings::Get()->WarmthRadius;
	const FVector Here = GetActorLocation();
	for (TActorIterator<AVaelFireSpot> It(GetWorld()); It; ++It)
	{
		if (FVector::DistSquared(It->GetActorLocation(), Here) < FMath::Square(Radius))
		{
			return true;
		}
	}
	for (TActorIterator<AVaelSafeZone> It(GetWorld()); It; ++It)
	{
		if (FVector::DistSquared2D(It->GetActorLocation(), Here) < FMath::Square(It->GetRadius()))
		{
			return true;
		}
	}
	for (TActorIterator<AVaelGroundArea> It(GetWorld()); It; ++It)
	{
		if (It->GetElement() == EVaelElement::Fire && FVector::DistSquared(It->GetActorLocation(), Here) < FMath::Square(Radius))
		{
			return true;
		}
	}
	return UVaelCombatStatics::HasStatus(this, EVaelStatus::Burning);
}

void AVaelCharacter::TickCold(float DeltaSeconds)
{
	ColdTimer += DeltaSeconds;
	if (ColdTimer < 0.25f)
	{
		return;
	}
	const float Step = ColdTimer;
	ColdTimer = 0.0f;

	const UVaelWorldSettings* Settings = UVaelWorldSettings::Get();
	const AVaelRegion* Region = AVaelRegion::GetRegionAt(GetWorld(), GetActorLocation());
	const EVaelWeather Weather = Region != nullptr ? Region->GetWeather() : EVaelWeather::Clear;

	// Gear like the Sturmmantel halves the cold of the weather
	const bool bWarded = GetAbilitySystemComponent()->HasMatchingGameplayTag(VaelTags::Gear_WeatherWard);
	float Rate = -Settings->ColdFall;
	if (IsWarmed())
	{
		Rate = -Settings->ColdFallByFire;
	}
	else if (Weather == EVaelWeather::Blizzard)
	{
		Rate = Settings->ColdRiseInBlizzard * (bWarded ? 0.5f : 1.0f);
	}
	else if (Weather == EVaelWeather::Snow)
	{
		Rate = Settings->ColdRiseInSnow * (bWarded ? 0.5f : 1.0f);
	}
	Cold = FMath::Clamp(Cold + Rate * Step, 0.0f, 100.0f);

	// Frozen through, it hurts
	if (Cold >= 100.0f)
	{
		UVaelCombatStatics::DealDamage(nullptr, this, Settings->FrostDamagePerSecond * Step, EVaelElement::Water, 0.0f);
	}

	// Warn once on the way up; a warning returns only after warming up again
	const int32 Warning = Cold >= 100.0f ? 2 : Cold >= Settings->ColdSlowFrom ? 1 : 0;
	if (Warning > ColdWarning && IsLocallyControlled())
	{
		UVaelNoticeSubsystem::Post(this,
			Warning == 2 ? NSLOCTEXT("Vael", "ColdFreezing", "Du erfrierst!") : NSLOCTEXT("Vael", "ColdCold", "Dir wird kalt"),
			Warning == 2 ? NSLOCTEXT("Vael", "ColdFreezingDetail", "Die K\u00E4lte zehrt an dir. Sucht sofort ein Feuer oder ein Lager.")
				: NSLOCTEXT("Vael", "ColdColdDetail", "Du wirst langsamer. An einem Feuer oder in einem Lager w\u00E4rmst du dich."),
			FLinearColor(FColor(214, 232, 255)), 4.0f);
	}
	ColdWarning = Cold < Settings->ColdSlowFrom * 0.5f ? 0 : FMath::Max(ColdWarning, Warning);
}

void AVaelCharacter::SetBurden(float SpeedMultiplier, float Duration)
{
	BurdenMultiplier = FMath::Clamp(SpeedMultiplier, 0.0f, 1.0f);
	BurdenEndTime = GetWorld()->GetTimeSeconds() + Duration;
}

USkeletalMeshComponent* AVaelCharacter::GetMetaHumanBody() const
{
	if (MetaHuman == nullptr)
	{
		return nullptr;
	}
	TInlineComponentArray<USkeletalMeshComponent*> Meshes(MetaHuman.Get());
	for (USkeletalMeshComponent* Part : Meshes)
	{
		if (Part->GetFName() == TEXT("Body"))
		{
			return Part;
		}
	}
	return nullptr;
}
