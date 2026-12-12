// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelPreacher.h"
#include "UObject/ConstructorHelpers.h"
#include "Combat/VaelGroundStrike.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Creatures/VaelCreatureData.h"
#include "Creatures/VaelSequenceAnimInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Magic/VaelElementSource.h"
#include "Magic/VaelMagicSettings.h"
#include "Magic/VaelSpellProjectile.h"
#include "Player/VaelCharacter.h"
#include "VaelAssets.h"
#include "Vael.h"

#define LOCTEXT_NAMESPACE "VaelCreatures"

namespace
{
	/** The preacher stops walking home closer than this, in cm */
	constexpr float PreacherHomeTolerance = 140.0f;

	/** Radians per second of the sideways walk */
	constexpr float StrafeFrequency = 0.9f;

	/** cm/s the walking clip of the Prediger covers, and the fastest it may play */
	constexpr float WalkClipSpeed = 52.4f;
	constexpr float WalkClipMaxRate = 2.4f;
}

AVaelPreacher::AVaelPreacher()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (BodyMesh.Succeeded())
	{
		GetBody()->SetStaticMesh(BodyMesh.Object);
	}

	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	GetMesh()->SetAnimInstanceClass(UVaelSequenceAnimInstance::StaticClass());

	// Always faces its target, also while backing away
	GetCharacterMovement()->bOrientRotationToMovement = false;
}

void AVaelPreacher::BeginPlay()
{
	Super::BeginPlay();

	const UVaelPreacherData* Data = GetData<UVaelPreacherData>();
	BoltCooldown = RandomInRange(Data->BoltInterval);
	SpikeCooldown = RandomInRange(Data->FirstSpikeDelay);
	StrafePhase = FMath::FRandRange(0.0f, UE_TWO_PI);
	Dress();
}

void AVaelPreacher::Dress()
{
	USkeletalMesh* Model = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Vael/Kreaturen/Orden/O_Prediger/SK_O_Prediger.SK_O_Prediger"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Model == nullptr)
	{
		return;
	}
	bDressed = true;
	GetBody()->SetVisibility(false);
	GetMesh()->SetSkeletalMesh(Model);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), FRotator::ZeroRotator);
	GetMesh()->InitAnim(true);
	for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
	{
		DressMaterials.Add(GetMesh()->CreateDynamicMaterialInstance(Slot));
	}
	PlayClip(TEXT("Prediger_Idle"), true);
}

void AVaelPreacher::PlayClip(const TCHAR* Clip, bool bLoop, float Rate)
{
	UVaelSequenceAnimInstance* Animator = Cast<UVaelSequenceAnimInstance>(GetMesh()->GetAnimInstance());
	const FString Name = FString::Printf(TEXT("A_O_Prediger_%s"), Clip);
	UAnimSequence* Sequence = Animator != nullptr ? LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Vael/Kreaturen/Orden/O_Prediger/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	if (Sequence != nullptr)
	{
		Animator->Play(Sequence, bLoop, 0.25f, Rate, !bLoop);
		if (bLoop)
		{
			Animator->SetRate(Rate);
		}
		else
		{
			GestureLeft = Sequence->GetPlayLength() / FMath::Max(Rate, 0.1f);
		}
	}
}

void AVaelPreacher::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bDressed || IsDead())
	{
		return;
	}
	GestureLeft -= DeltaSeconds;
	if (GestureLeft <= 0.0f)
	{
		const float Speed = GetVelocity().Size2D();
		PlayClip(Speed > 15.0f ? TEXT("Prediger_Gehen") : TEXT("Prediger_Idle"), true, Speed > 15.0f ? FMath::Clamp(Speed / WalkClipSpeed, 0.5f, WalkClipMaxRate) : 1.0f);
	}
}

void AVaelPreacher::Die()
{
	if (bDressed)
	{
		PlayClip(TEXT("Orden_Tod"), false);
	}
	Super::Die();
}

void AVaelPreacher::OnBodyColorShown(const FLinearColor& Color, bool bHitFlash)
{
	for (UMaterialInstanceDynamic* Material : DressMaterials)
	{
		if (Material != nullptr)
		{
			Material->SetScalarParameterValue(TEXT("MarkStaerke"), bHitFlash ? 2.5f : IsMarked() ? 1.2f : 0.0f);
			Material->SetVectorParameterValue(TEXT("MarkFarbe"), bHitFlash ? FLinearColor(1.0f, 0.92f, 0.8f) : FLinearColor(0.55f, 0.12f, 1.0f));
		}
	}
}

TSubclassOf<UVaelCreatureData> AVaelPreacher::GetDefaultDataClass() const
{
	return UVaelPreacherData::StaticClass();
}

void AVaelPreacher::TickBehavior(float DeltaSeconds)
{
	const UVaelPreacherData* Data = GetData<UVaelPreacherData>();

	// Calling the spikes: stands still until the windup is over
	if (WindupRemaining > 0.0f)
	{
		WindupRemaining -= DeltaSeconds;
		if (WindupRemaining <= 0.0f)
		{
			// Whoever stood next to the line has seen how the preacher calls the bones of the earth
			bool bWitnessed = false;
			ForEachActivePlayer([this, Data, &bWitnessed](AVaelCharacter* Player)
			{
				const FVector Offset = (Player->GetActorLocation() - GetActorLocation()) * FVector(1.0f, 1.0f, 0.0f);
				const float Along = FVector::DotProduct(Offset, SpikeDirection);
				const float Across = FVector::CrossProduct(SpikeDirection, Offset).Size();

				bWitnessed |= Along > 0.0f && Along < SpikeLineLength + Data->SpikeSpacing && Across < Data->WitnessDistance;
			});

			if (bWitnessed)
			{
				TeachFormula(Data->FormulaOnWitnessedSpikes, LOCTEXT("FormulaFromSpikes", "Du hast gesehen, wie der Prediger die Knochen der Erde ruft."));
			}
		}
		return;
	}

	float TargetDistance = 0.0f;
	AActor* Target = FindTarget(Data->AggroRange, &TargetDistance);

	if (Target == nullptr)
	{
		if (FVector::Dist2D(GetActorLocation(), HomeLocation) > PreacherHomeTolerance)
		{
			FaceTowards(HomeLocation);
			MoveTowards(HomeLocation, Data->MoveSpeed * Data->ReturnSpeedScale);
		}
		return;
	}

	FaceTowards(Target->GetActorLocation());

	// Keeps between the minimum and maximum distance and walks sideways
	const FVector ToTarget = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const FVector Side(-ToTarget.Y, ToTarget.X, 0.0f);
	const float Approach = TargetDistance < Data->MinDistance ? -1.0f : TargetDistance > Data->MaxDistance ? 1.0f : 0.0f;
	const float Strafe = FMath::Sin(GetWorld()->GetTimeSeconds() * StrafeFrequency + StrafePhase) * Data->StrafeScale;

	const FVector Move = ToTarget * Approach + Side * Strafe;
	MoveInDirection(Move, Data->MoveSpeed * FMath::Min(1.0f, Move.Size()));

	BoltCooldown -= DeltaSeconds;
	if (BoltCooldown <= 0.0f && !IsBlinded())
	{
		BoltCooldown = RandomInRange(Data->BoltInterval);
		ShootBolt(Target);
	}

	SpikeCooldown -= DeltaSeconds;
	if (SpikeCooldown <= 0.0f && TargetDistance < Data->SpikeRange && !IsBlinded())
	{
		SpikeCooldown = RandomInRange(Data->SpikeInterval);
		StartSpikeLine(Target);
	}
}

void AVaelPreacher::ShootBolt(const AActor* Target)
{
	const UVaelPreacherData* Data = GetData<UVaelPreacherData>();
	const FVector Direction = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	if (bDressed)
	{
		PlayClip(TEXT("Nidgeschoss"), false, 1.3f);
	}

	FVaelSpellHit Hit;
	Hit.Damage = Data->BoltDamage;
	Hit.Element = EVaelElement::Mark;

	// Mark water still hurts as Mark, but leaves its target wet
	UVaelElementSource* WaterSource = VaelAssets::LoadOptional(Data->BoltWaterSource);
	if (WaterSource != nullptr)
	{
		Hit.Status = EVaelStatus::Wet;
		Hit.StatusDuration = Data->BoltWetDuration;
	}

	AVaelSpellProjectile::Launch(this, GetAttackLocation(Direction), Direction, Hit, Data->BoltSpeed, Data->BoltRadius, Data->BoltLifetime,
		UVaelMagicSettings::Get()->GetElementColor(EVaelElement::Mark), 0.0f, 0.0f, 0.0f, WaterSource);
}

void AVaelPreacher::StartSpikeLine(const AActor* Target)
{
	const UVaelPreacherData* Data = GetData<UVaelPreacherData>();
	const FVector Start = GetActorLocation();

	SpikeDirection = (Target->GetActorLocation() - Start).GetSafeNormal2D();
	SpikeLineLength = 0.0f;
	WindupRemaining = Data->SpikeWindup;
	if (bDressed)
	{
		PlayClip(TEXT("Knochenruf"), false);
	}

	FVaelSpellHit Hit;
	Hit.Damage = Data->SpikeDamage;
	Hit.Element = EVaelElement::Mark;

	const FLinearColor SpikeColor(0.79f, 0.73f, 0.63f);

	for (int32 SpikeIndex = 1; SpikeIndex <= Data->SpikeCount; ++SpikeIndex)
	{
		const FVector Point = Start + SpikeDirection * Data->SpikeSpacing * SpikeIndex;

		// The line ends at walls and rocks
		FHitResult WallHit;
		if (GetWorld()->LineTraceSingleByObjectType(WallHit, Start, Point, FCollisionObjectQueryParams(ECC_WorldStatic)))
		{
			break;
		}

		FVector Ground;
		if (!FindGround(GetWorld(), Point, Ground))
		{
			break;
		}

		if (AVaelGroundStrike* Strike = AVaelGroundStrike::SpawnStrike(this, Ground, Hit, Data->SpikeRadius, Data->SpikeWindup + Data->SpikeStagger * SpikeIndex, SpikeColor))
		{
			Strike->SetLook(EVaelStrikeLook::BoneSpikes);
		}
		SpikeLineLength = Data->SpikeSpacing * SpikeIndex;
	}

	UE_LOG(LogVael, Verbose, TEXT("'%s' calls a spike line of %.0f cm"), *GetNameSafe(this), SpikeLineLength);
}

#undef LOCTEXT_NAMESPACE
