// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelRankenluchs.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Creatures/VaelCreatureData.h"
#include "Creatures/VaelSequenceAnimInstance.h"
#include "Player/VaelCharacter.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/VaelRegion.h"

namespace
{
	/** Part of the pounce animation (seconds) in which it is in the air; before it crouches, after it lands */
	constexpr float LynxLeapStart = 0.17f;
	constexpr float LynxLeapEnd = 0.55f;
	/** Speed the leap's hit throws the prey back with; time after the first bite the second follows; the bound away */
	constexpr float LynxLeapKnockback = 500.0f;
	constexpr float LynxSecondBiteDelay = 0.35f;
	constexpr float LynxRetreatDash = 0.45f;

	/** Seconds for blends between animations */
	constexpr float LynxGaitBlend = 0.3f;
	constexpr float LynxPoseBlend = 0.35f;

	/** How often the region's corruption is looked at, in seconds */
	constexpr float FormCheckInterval = 1.0f;
}

AVaelRankenluchs::AVaelRankenluchs()
{
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	GetMesh()->SetAnimInstanceClass(UVaelSequenceAnimInstance::StaticClass());
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

TSubclassOf<UVaelCreatureData> AVaelRankenluchs::GetDefaultDataClass() const
{
	return UVaelRankenluchsData::StaticClass();
}

void AVaelRankenluchs::BeginPlay()
{
	Super::BeginPlay();

	const UVaelRankenluchsData* Data = GetData<UVaelRankenluchsData>();
	USkeletalMesh* LynxMesh = Data->LuchsMesh.LoadSynchronous();
	if (LynxMesh == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("'%s': SK_Rankenluchs is missing, the lynx keeps its placeholder look"), *GetName());
		return;
	}
	GetBody()->SetVisibility(false);
	GetMesh()->SetSkeletalMesh(LynxMesh);
	GetMesh()->SetRelativeScale3D(FVector(Data->BodyScale));
	MeshBaseZ = -GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, MeshBaseZ - Data->AmbushSink * Data->BodyScale), FRotator::ZeroRotator);
	GetMesh()->InitAnim(true);

	// A cat eases into a run and runs in curves
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->RotationRate = FRotator(0.0f, Data->TurnRate, 0.0f);
	Movement->MaxAcceleration = Data->Acceleration;
	Movement->BrakingDecelerationWalking = Data->Braking;
	LastYaw = GetActorRotation().Yaw;
	Animator = Cast<UVaelSequenceAnimInstance>(GetMesh()->GetAnimInstance());

	// A cat in its small movements (Boris 2026-11-12): it watches its prey with a low head, cocks it, the ears turn
	// and flick each by itself, it snarls and pants, the crest breathes and bristles, the spine swings with the stride
	// The bones come from the data: the basic lynx has its own skeleton, its larger kin the Sturmzinnen one
	FVaelLifeSetup LifeSetup;
	Data->FillLifeSetup(LifeSetup);
	LifeSetup.LookYaw = 55.0f;
	LifeSetup.LookPitch = 22.0f;
	LifeSetup.HeadTilt = 13.0f;
	LifeSetup.Stoop = 14.0f;
	LifeSetup.StrideSwing = 6.0f;
	LifeSetup.EarSwivel = 24.0f;
	LifeSetup.CrestBristle = 0.22f;
	LifeSetup.Pant = 7.0f;
	LifeSetup.Snarl = 16.0f;
	Life.Init(GetMesh(), LifeSetup);

	if (Animator != nullptr)
	{
		// Kawaii physics (2026-12-11): the tail lags behind turns and bounces after a leap, the crest leaves flutter;
		// the life layer's sweep stays the tail's will, the physics adds its weight. Collides with the hind legs
		FVaelChainPhysics Chains;
		if (LifeSetup.Tail.Num() > 0)
		{
			Chains.Roots.Add(LifeSetup.Tail[0]);
		}
		Chains.Roots.Append(LifeSetup.Crest);
		for (const FVaelGroundLimb& Leg : LifeSetup.Legs)
		{
			Chains.Colliders.Add(Leg.Upper);
			Chains.Colliders.Add(Leg.Lower);
		}
		Chains.ColliderRadius = 5.0f;
		Chains.Damping = 0.18f;
		Chains.Stiffness = 0.14f;
		Chains.WorldDampingLocation = 0.55f;
		Chains.WorldDampingRotation = 0.6f;
		Chains.Radius = 2.5f;
		Chains.LimitAngle = 45.0f;
		Chains.DummyLength = LifeSetup.Crest.Num() > 0 ? 6.0f : 0.0f;
		Chains.Gravity = FVector(0.0f, 0.0f, -200.0f);
		Animator->SetChainPhysics(Chains);
		StrideLegs = LifeSetup.Legs;
		Animator->SetGrounding(StrideLegs, NAME_None, 0.0f);
	}

	IdleSequence = Data->IdleAnimation.LoadSynchronous();
	CamouflageSequence = Data->CamouflageAnimation.LoadSynchronous();
	WakeSequence = Data->WakeAnimation.LoadSynchronous();
	PounceSequence = Data->PounceAnimation.LoadSynchronous();
	WalkSequence = Data->WalkAnimation.LoadSynchronous();
	RunSequence = Data->RunAnimation.LoadSynchronous();

	for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
	{
		Materials.Add(GetMesh()->CreateDynamicMaterialInstance(Slot));
	}

	// Starts in ambush, in its form already (no fade at the start)
	const AVaelRegion* Region = AVaelRegion::GetRegionAt(GetWorld(), GetActorLocation());
	ShadowTarget = ShadowForm = Region != nullptr && Region->GetCorruption() >= Data->ShadowCorruption ? 1.0f : 0.0f;
	FormCheckCountdown = FMath::FRandRange(0.0f, FormCheckInterval);
	Sunk = 1.0f;
	EnterState(EVaelLynxState::Ambush);
}

bool AVaelRankenluchs::IsHiddenFromAim() const
{
	return State == EVaelLynxState::Ambush || State == EVaelLynxState::Settle;
}

bool AVaelRankenluchs::IsCapturable() const
{
	return !IsDead() && CaptureEndTime > 0.0f && GetWorld()->GetTimeSeconds() < CaptureEndTime;
}

bool AVaelRankenluchs::IsLastOfPack() const
{
	const UVaelRankenluchsData* Data = GetData<UVaelRankenluchsData>();
	for (TActorIterator<AVaelRankenluchs> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->IsDead() && GetDistanceTo2D(*It) <= Data->PackRange)
		{
			return false;
		}
	}
	return true;
}

TArray<FVaelLootEntry> AVaelRankenluchs::GetLoot() const
{
	const UVaelRankenluchsData* Data = GetData<UVaelRankenluchsData>();
	return ShadowForm >= 0.5f ? Data->ShadowLoot : Data->LightLoot;
}

void AVaelRankenluchs::PlayAnimation(UAnimSequence* Sequence, bool bLoop, float BlendTime, float Rate)
{
	if (Animator != nullptr)
	{
		Animator->Play(Sequence, bLoop, BlendTime, Rate);
	}
}

void AVaelRankenluchs::EnterState(EVaelLynxState NewState)
{
	const UVaelRankenluchsData* Data = GetData<UVaelRankenluchsData>();
	State = NewState;
	bStalking = false;
	SecondBiteAt = -1.0f;
	StateTime = 0.0f;
	StateDuration = 0.0f;

	switch (NewState)
	{
	case EVaelLynxState::Ambush:
		PlayAnimation(CamouflageSequence, true, LynxPoseBlend);
		Prey = nullptr;
		break;

	case EVaelLynxState::Waking:
		PlayAnimation(WakeSequence, false, 0.15f);
		StateDuration = WakeSequence != nullptr ? WakeSequence->GetPlayLength() : 1.0f;
		AlarmPack();
		break;

	case EVaelLynxState::Pounce:
		if (Animator != nullptr && PounceSequence != nullptr)
		{
			Animator->Play(PounceSequence, false, 0.1f, 1.0f, true);
		}
		StateDuration = PounceSequence != nullptr ? PounceSequence->GetPlayLength() : 0.8f;
		bLeapHit = false;
		bLeapAimed = false;
		bBitten = false;
		break;

	case EVaelLynxState::Retreat:
		StateDuration = RandomInRange(Data->RetreatTime);
		RetreatSide = FMath::RandBool() ? 1.0f : -1.0f;
		break;

	case EVaelLynxState::Settle:
		PlayAnimation(CamouflageSequence, true, 0.8f);
		StateDuration = 0.9f;
		break;

	case EVaelLynxState::Flee:
	{
		// Away from the players, to a spot it can hide in
		FVector Away = FVector::ZeroVector;
		ForEachActivePlayer([&](AVaelCharacter* Player)
		{
			Away += (GetActorLocation() - Player->GetActorLocation()).GetSafeNormal2D();
		});
		Away = Away.IsNearlyZero() ? GetActorForwardVector() : Away.GetSafeNormal2D();
		FleeGoal = GetActorLocation() + Away.RotateAngleAxis(FMath::FRandRange(-30.0f, 30.0f), FVector::UpVector) * Data->FleeDistance;
		bHasFled = true;
		break;
	}

	default:
		break;
	}
}

void AVaelRankenluchs::ProwlTowards(const FVector& GroupCentre, float GroupDistance)
{
	const UVaelRankenluchsData* Data = GetData<UVaelRankenluchsData>();
	if (State == EVaelLynxState::Ambush && WakeCountdown < 0.0f && GroupDistance < Data->AggroRange)
	{
		WakeUp();
	}
	else if (State == EVaelLynxState::Return)
	{
		HomeLocation = GroupCentre;
	}
}

void AVaelRankenluchs::WakeUp(float Delay)
{
	if (State != EVaelLynxState::Ambush && State != EVaelLynxState::Settle)
	{
		return;
	}
	if (Delay <= 0.0f)
	{
		EnterState(EVaelLynxState::Waking);
	}
	else if (WakeCountdown < 0.0f || Delay < WakeCountdown)
	{
		WakeCountdown = Delay;
	}
}

void AVaelRankenluchs::AlarmPack()
{
	const UVaelRankenluchsData* Data = GetData<UVaelRankenluchsData>();
	for (TActorIterator<AVaelRankenluchs> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->IsDead() && GetDistanceTo2D(*It) <= Data->PackRange)
		{
			It->WakeUp(RandomInRange(Data->PackWakeDelay));
		}
	}
}

int32 AVaelRankenluchs::GetPackSide() const
{
	// Order of the pack by name: the first goes straight in, the others alternate left and right
	const UVaelRankenluchsData* Data = GetData<UVaelRankenluchsData>();
	int32 Before = 0;
	for (TActorIterator<AVaelRankenluchs> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->IsDead() && GetDistanceTo2D(*It) <= Data->PackRange && It->GetFName().LexicalLess(GetFName()))
		{
			++Before;
		}
	}
	return Before == 0 ? 0 : (Before % 2 == 1 ? -(Before + 1) / 2 : Before / 2);
}

void AVaelRankenluchs::Move(const FVector& Direction, float Speed)
{
	MoveInDirection(Direction, IsRallied() ? Speed * RallyFactor : Speed);
}

void AVaelRankenluchs::Rally(float Duration, float SpeedFactor)
{
	if (IsDead())
	{
		return;
	}
	RallyEndTime = GetWorld()->GetTimeSeconds() + Duration;
	RallyFactor = FMath::Max(SpeedFactor, 1.0f);
	PounceCooldown = FMath::Min(PounceCooldown, 0.3f);
	// A lynx still lying in ambush jumps up at its leader's roar
	WakeUp(FMath::FRandRange(0.0f, 0.3f));
	if (State == EVaelLynxState::Return)
	{
		EnterState(EVaelLynxState::Hunt);
	}
}

bool AVaelRankenluchs::IsRallied() const
{
	return RallyEndTime > 0.0f && GetWorld()->GetTimeSeconds() < RallyEndTime;
}

void AVaelRankenluchs::UpdateGait(float DeltaSeconds)
{
	const UVaelRankenluchsData* Data = GetData<UVaelRankenluchsData>();
	const float Yaw = GetActorRotation().Yaw;
	const float YawRate = FMath::FindDeltaAngleDegrees(LastYaw, Yaw) / FMath::Max(DeltaSeconds, KINDA_SMALL_NUMBER);
	LastYaw = Yaw;

	const bool bMovingState = State == EVaelLynxState::Hunt || State == EVaelLynxState::Retreat
		|| State == EVaelLynxState::Return || State == EVaelLynxState::Flee;
	const float Speed = GetVelocity().Size2D();

	// Leans into curves the faster it runs (a right turn drops the right side)
	const float LeanTarget = bMovingState ? FMath::Clamp(YawRate * 0.045f * Speed / FMath::Max(Data->MoveSpeed, 1.0f), -Data->LeanAngle, Data->LeanAngle) : 0.0f;
	Lean = FMath::FInterpTo(Lean, LeanTarget, DeltaSeconds, 6.0f);
	GetMesh()->SetRelativeRotation(FRotator(0.0f, 0.0f, Lean));

	Life.SetTurnRate(YawRate);
	if (!bMovingState || Animator == nullptr)
	{
		if (Animator != nullptr)
		{
			Animator->SetStride(1.0f, Life.GetForward());
		}
		return;
	}
	// Walk, run or stand after the real speed, so starts and stops ease in and out
	const float Middle = (Data->WalkSpeed + Data->MoveSpeed) * 0.5f;
	bRunning = bRunning ? Speed > Middle * 0.85f : Speed > Middle * 1.1f;
	if (Speed < 35.0f)
	{
		PlayAnimation(IdleSequence, true, LynxPoseBlend);
		return;
	}
	UAnimSequence* Gait = bRunning ? RunSequence : WalkSequence;
	// Stride warping (2026-12-11): speed = rate x stride. Half of a change goes into the play rate, half into the
	// stride length, so a slow stalk takes short steps instead of slow-motion ones and the paws never slide
	const float Wanted = Speed / FMath::Max((bRunning ? Data->RunAnimationSpeed : Data->WalkAnimationSpeed) * Data->BodyScale, 1.0f);
	const float StrideScale = FMath::Clamp(FMath::Sqrt(Wanted), 0.75f, 1.3f);
	const float Rate = FMath::Clamp(Wanted / StrideScale, 0.35f, 1.8f);
	Animator->SetStride(StrideScale, Life.GetForward());
	if (Animator->GetCurrent() == WalkSequence || Animator->GetCurrent() == RunSequence)
	{
		Animator->PlayInStep(Gait, LynxGaitBlend, Rate);
	}
	else
	{
		PlayAnimation(Gait, true, LynxGaitBlend, Rate);
	}
	Animator->SetRate(Rate);
}

void AVaelRankenluchs::TurnTowards(const FVector& Location, float DeltaSeconds)
{
	const FVector To = (Location - GetActorLocation()).GetSafeNormal2D();
	if (!To.IsNearlyZero())
	{
		const float Step = GetData<UVaelRankenluchsData>()->TurnRate * DeltaSeconds;
		const float Delta = FMath::Clamp(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, To.Rotation().Yaw), -Step, Step);
		SetActorRotation(FRotator(0.0f, GetActorRotation().Yaw + Delta, 0.0f));
	}
}

void AVaelRankenluchs::TickBehavior(float DeltaSeconds)
{
	const UVaelRankenluchsData* Data = GetData<UVaelRankenluchsData>();
	StateTime += DeltaSeconds;
	PounceCooldown -= DeltaSeconds;

	switch (State)
	{
	case EVaelLynxState::Ambush:
	{
		if (WakeCountdown >= 0.0f)
		{
			WakeCountdown -= DeltaSeconds;
			if (WakeCountdown < 0.0f)
			{
				EnterState(EVaelLynxState::Waking);
			}
			break;
		}
		float Distance = 0.0f;
		if (FindTarget(Data->WakeRange, &Distance) != nullptr)
		{
			EnterState(EVaelLynxState::Waking);
		}
		break;
	}

	case EVaelLynxState::Waking:
	{
		if (AActor* Target = FindTarget(Data->AggroRange))
		{
			// Turns towards the prey while it gets up
			const FVector To = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), To.Rotation(), DeltaSeconds, 6.0f));
		}
		if (StateTime >= StateDuration)
		{
			PounceCooldown = 0.4f;
			EnterState(EVaelLynxState::Hunt);
		}
		break;
	}

	case EVaelLynxState::Hunt:
	{
		float Distance = 0.0f;
		AActor* Target = FindTarget(Data->AggroRange, &Distance);
		Prey = Target;
		if (Target == nullptr)
		{
			NoPreyTime += DeltaSeconds;
			if (NoPreyTime >= Data->LoseInterestTime)
			{
				EnterState(EVaelLynxState::Return);
			}
			break;
		}
		NoPreyTime = 0.0f;

		// Creeps up low on its prey, then explodes into the leap
		if (bStalking)
		{
			StalkLeft -= DeltaSeconds;
			if (Distance > Data->PounceRange.Y * 1.15f || IsBlinded())
			{
				bStalking = false;
			}
			else if (StalkLeft <= 0.0f || Distance <= Data->PounceRange.X * 1.05f)
			{
				bStalking = false;
				FaceTowards(Target->GetActorLocation());
				LeapDirection = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
				EnterState(EVaelLynxState::Pounce);
				break;
			}
			else
			{
				TurnTowards(Target->GetActorLocation(), DeltaSeconds);
				Move((Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(), Data->WalkSpeed * 0.55f);
				break;
			}
		}

		// The pack takes turns: while one creeps or leaps the others wait on their side (not when their leader roared)
		if (Distance >= Data->PounceRange.X && Distance <= Data->PounceRange.Y && PounceCooldown <= 0.0f && !IsBlinded()
			&& (IsRallied() || !IsPackmateAttacking()))
		{
			bStalking = true;
			StalkLeft = Distance > Data->PounceRange.X + 120.0f ? FMath::FRandRange(0.6f, 1.0f) : 0.0f;
			break;
		}

		// Comes in on its side of the pack, a little outside pouncing distance, then closes in
		const FVector FromPrey = (GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
		const FVector Side = FromPrey.RotateAngleAxis(Data->FlankAngle * GetPackSide(), FVector::UpVector);
		const float Wanted = PounceCooldown > 0.0f ? Data->PounceRange.Y * 0.9f : Data->PounceRange.X * 1.4f;
		const FVector Goal = Target->GetActorLocation() + Side * Wanted;
		const FVector ToGoal = (Goal - GetActorLocation()) * FVector(1.0f, 1.0f, 0.0f);
		if (ToGoal.Size() > 60.0f)
		{
			Move(ToGoal.GetSafeNormal(), ToGoal.Size() > 400.0f ? Data->MoveSpeed : Data->WalkSpeed);
		}
		else
		{
			// Waits watching for its moment, turning with the prey
			TurnTowards(Target->GetActorLocation(), DeltaSeconds);
		}
		break;
	}

	case EVaelLynxState::Pounce:
	{
		AActor* Target = Prey.Get();
		if (StateTime >= LynxLeapStart && StateTime <= LynxLeapEnd)
		{
			// Motion warping (2026-12-11): the leap is aimed and sized at take-off so the clip's landing falls on the
			// prey where it will be, not a fixed distance ahead; in its first half it still bends after a dodging prey
			const float Flight = LynxLeapEnd - LynxLeapStart;
			const float Stop = GetCapsuleComponent()->GetScaledCapsuleRadius() + 35.0f;
			if (Target != nullptr)
			{
				const float Left = FMath::Max(LynxLeapEnd - StateTime, 0.05f);
				const FVector Ahead = Target->GetActorLocation() + Target->GetVelocity() * Left * 0.6f;
				const FVector To = (Ahead - GetActorLocation()) * FVector(1.0f, 1.0f, 0.0f);
				if (!bLeapAimed)
				{
					bLeapAimed = true;
					LeapDirection = To.GetSafeNormal2D().IsNearlyZero() ? LeapDirection : To.GetSafeNormal2D();
					LeapSpeed = FMath::Clamp((To.Size() - Stop) / Flight, Data->PounceSpeed * 0.45f, Data->PounceSpeed * 1.3f);
				}
				else if (StateTime < LynxLeapStart + Flight * 0.5f && !To.IsNearlyZero())
				{
					const float Step = FMath::DegreesToRadians(110.0f) * DeltaSeconds;
					const float Off = FMath::Acos(FMath::Clamp(FVector::DotProduct(LeapDirection, To.GetSafeNormal2D()), -1.0f, 1.0f));
					LeapDirection = FMath::Lerp(LeapDirection, To.GetSafeNormal2D(), Off > KINDA_SMALL_NUMBER ? FMath::Min(Step / Off, 1.0f) : 1.0f).GetSafeNormal2D();
					LeapSpeed = FMath::Clamp((To.Size() - Stop) / Left, Data->PounceSpeed * 0.3f, Data->PounceSpeed * 1.3f);
				}
				// Lands short of the prey, not in it
				if (To.Size() <= Stop)
				{
					LeapSpeed = 0.0f;
				}
				SetActorRotation(FRotator(0.0f, LeapDirection.Rotation().Yaw, 0.0f));
			}
			else if (!bLeapAimed)
			{
				bLeapAimed = true;
				LeapSpeed = Data->PounceSpeed;
			}
			GetCharacterMovement()->Velocity = LeapDirection * LeapSpeed;
			MoveInDirection(LeapDirection, LeapSpeed);
			if (!bLeapHit && Target != nullptr && GetDistanceTo2D(Target) < GetCapsuleComponent()->GetScaledCapsuleRadius() + 70.0f)
			{
				bLeapHit = true;
				if (HitPlayer(Target, Data->PounceDamage, EVaelElement::Earth))
				{
					// The weight of the leap throws the prey back
					if (AVaelCharacterBase* Hit = Cast<AVaelCharacterBase>(Target))
					{
						Hit->ApplyKnockback((LeapDirection + FVector(0.0f, 0.0f, 0.3f)).GetSafeNormal(), LynxLeapKnockback);
					}
				}
			}
		}
		else if (StateTime > LynxLeapEnd && !bBitten)
		{
			bBitten = true;
			if (Target != nullptr && GetDistanceTo2D(Target) <= Data->BiteRange)
			{
				FaceTowards(Target->GetActorLocation());
				if (HitPlayer(Target, Data->BiteDamage, EVaelElement::Earth))
				{
					// Hangs on and bites again before it lets go
					SecondBiteAt = StateTime + LynxSecondBiteDelay;
					StateDuration = FMath::Max(StateDuration, SecondBiteAt + 0.25f);
				}
			}
		}
		else if (SecondBiteAt >= 0.0f && StateTime >= SecondBiteAt)
		{
			SecondBiteAt = -1.0f;
			if (Target != nullptr && GetDistanceTo2D(Target) <= Data->BiteRange * 1.2f)
			{
				FaceTowards(Target->GetActorLocation());
				HitPlayer(Target, Data->BiteDamage * 0.5f, EVaelElement::Earth);
			}
		}
		if (StateTime >= StateDuration)
		{
			PounceCooldown = RandomInRange(Data->PounceInterval);
			EnterState(EVaelLynxState::Retreat);
		}
		break;
	}

	case EVaelLynxState::Retreat:
	{
		AActor* Target = Prey.Get();
		if (Target == nullptr || StateTime >= StateDuration)
		{
			EnterState(EVaelLynxState::Hunt);
			break;
		}
		// Backs off and slinks sideways round the prey
		const FVector FromPrey = (GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
		const float Distance = GetDistanceTo2D(Target);
		// First a quick bound away out of reach, then it slinks sideways round the prey
		if (StateTime < LynxRetreatDash)
		{
			Move((FromPrey + FVector::CrossProduct(FVector::UpVector, FromPrey) * RetreatSide * 0.4f).GetSafeNormal(), Data->MoveSpeed);
			break;
		}
		const FVector Around = FVector::CrossProduct(FVector::UpVector, FromPrey) * RetreatSide;
		const FVector Direction = (Around + FromPrey * (Distance < Data->RetreatDistance ? 1.0f : 0.0f)).GetSafeNormal();
		TurnTowards(Target->GetActorLocation(), DeltaSeconds * 0.3f);
		Move(Direction, Data->WalkSpeed * 1.4f);
		break;
	}

	case EVaelLynxState::Return:
	{
		if (FindTarget(Data->WakeRange) != nullptr)
		{
			EnterState(EVaelLynxState::Hunt);
			break;
		}
		const FVector ToHome = (HomeLocation - GetActorLocation()) * FVector(1.0f, 1.0f, 0.0f);
		if (ToHome.Size() > 80.0f)
		{
			Move(ToHome.GetSafeNormal(), Data->WalkSpeed);
		}
		else
		{
			EnterState(EVaelLynxState::Settle);
		}
		break;
	}

	case EVaelLynxState::Settle:
		if (StateTime >= StateDuration)
		{
			NoPreyTime = 0.0f;
			EnterState(EVaelLynxState::Ambush);
		}
		break;

	case EVaelLynxState::Flee:
	{
		const FVector ToGoal = (FleeGoal - GetActorLocation()) * FVector(1.0f, 1.0f, 0.0f);
		if (ToGoal.Size() > 80.0f && StateTime < 4.0f)
		{
			Move(ToGoal.GetSafeNormal(), Data->MoveSpeed);
		}
		else
		{
			// Hides where it is; this is where the Tamer can find and bind it
			HomeLocation = GetActorLocation();
			CaptureEndTime = GetWorld()->GetTimeSeconds() + Data->CaptureWindow;
			EnterState(EVaelLynxState::Settle);
		}
		break;
	}
	}
}

void AVaelRankenluchs::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UVaelRankenluchsData* Data = GetData<UVaelRankenluchsData>();

	// Sunk into the undergrowth while lying in ambush; rises with the waking animation
	float SunkTarget = 0.0f;
	if (State == EVaelLynxState::Ambush || State == EVaelLynxState::Settle)
	{
		SunkTarget = 1.0f;
	}
	else if (State == EVaelLynxState::Waking)
	{
		SunkTarget = 1.0f - FMath::Clamp(StateTime / FMath::Max(StateDuration * 0.6f, 0.1f), 0.0f, 1.0f);
	}
	else if (bStalking)
	{
		// Belly low to the ground while it creeps up
		SunkTarget = 0.45f;
	}
	UpdateGait(DeltaSeconds);

	if (Animator != nullptr && !IsDead())
	{
		const bool bGait = Animator->GetCurrent() != nullptr && (Animator->GetCurrent() == WalkSequence || Animator->GetCurrent() == RunSequence);
		const float Stride = bGait ? FMath::Frac(Animator->GetCurrentTime() / FMath::Max(Animator->GetCurrent()->GetPlayLength(), 0.01f)) : -1.0f;
		Effort = FMath::Clamp(Effort + DeltaSeconds * (bGait && bRunning ? 0.3f : -0.1f), 0.0f, 1.0f);
		const bool bLiesHidden = State == EVaelLynxState::Ambush || State == EVaelLynxState::Settle;
		const float Alert = State == EVaelLynxState::Hunt || State == EVaelLynxState::Pounce || State == EVaelLynxState::Retreat || State == EVaelLynxState::Flee ? 1.0f
			: State == EVaelLynxState::Waking ? 0.6f : bLiesHidden ? 0.0f : 0.25f;
		const FVector PreyPlace = Prey.IsValid() ? Prey->GetActorLocation() : FVector::ZeroVector;
		Life.Update(DeltaSeconds, GetWorld()->GetTimeSeconds(), GetMesh(), Animator, Prey.IsValid() && !bLiesHidden ? &PreyPlace : nullptr, Alert, Stride, Effort);
	}

	Sunk = FMath::FInterpTo(Sunk, SunkTarget, DeltaSeconds, State == EVaelLynxState::Waking ? 20.0f : 3.0f);
	GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, MeshBaseZ - Data->AmbushSink * Data->BodyScale * Sunk));

	// Light or shadow form after the corruption of its region
	FormCheckCountdown -= DeltaSeconds;
	if (FormCheckCountdown <= 0.0f)
	{
		FormCheckCountdown = FormCheckInterval;
		const AVaelRegion* Region = AVaelRegion::GetRegionAt(GetWorld(), GetActorLocation());
		ShadowTarget = Region != nullptr && Region->GetCorruption() >= Data->ShadowCorruption ? 1.0f : 0.0f;
	}
	if (!bFormShown || !FMath::IsNearlyEqual(ShadowForm, ShadowTarget))
	{
		bFormShown = true;
		ShadowForm = FMath::FInterpConstantTo(ShadowForm, ShadowTarget, DeltaSeconds, 1.0f / FMath::Max(Data->FormChangeTime, KINDA_SMALL_NUMBER));
		for (UMaterialInstanceDynamic* Material : Materials)
		{
			if (Material != nullptr)
			{
				Material->SetScalarParameterValue(TEXT("Verderbnis"), ShadowForm);
			}
		}
	}
}

void AVaelRankenluchs::OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags)
{
	Super::OnDamageTaken(Damage, DamageTags);

	// Option A of Boris: the last of the pack, badly hurt, runs off and hides
	if (!IsDead() && !bHasFled && State != EVaelLynxState::Flee && GetMaxHealth() > 0.0f
		&& GetHealth() / GetMaxHealth() < GetData<UVaelRankenluchsData>()->FleeHealthShare && IsLastOfPack())
	{
		EnterState(EVaelLynxState::Flee);
		return;
	}

	// A hit out of nowhere wakes it at once, and the pack with it
	if (!IsDead() && (State == EVaelLynxState::Ambush || State == EVaelLynxState::Settle || State == EVaelLynxState::Return))
	{
		if (State == EVaelLynxState::Return)
		{
			AlarmPack();
			EnterState(EVaelLynxState::Hunt);
		}
		else
		{
			EnterState(EVaelLynxState::Waking);
		}
	}
}

void AVaelRankenluchs::Die()
{
	Life.Clear(Animator);
	// Sinks down as if lying in ambush, then the base removes it
	PlayAnimation(CamouflageSequence, false, 0.3f);
	Super::Die();
}

bool AVaelRankenluchs::IsPackmateAttacking() const
{
	const UVaelRankenluchsData* Data = GetData<UVaelRankenluchsData>();
	for (TActorIterator<AVaelRankenluchs> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->IsDead() && It->IsAttacking() && GetDistanceTo2D(*It) <= Data->PackRange)
		{
			return true;
		}
	}
	return false;
}
