// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelEndgegner.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Creatures/VaelSequenceAnimInstance.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"

#define LOCTEXT_NAMESPACE "VaelEndgegner"

UVaelEndgegnerData::UVaelEndgegnerData()
{
	DisplayName = LOCTEXT("Endgegner", "Endgegner");
	KindId = TEXT("Endgegner");
	CreatureClass = AVaelEndgegner::StaticClass();
	bUnique = true;
	const TCHAR* Folder = TEXT("/Game/Vael/Kreaturen/Herz/Endgegner/");
	BossMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(FString(Folder) + TEXT("SK_Endgegner.SK_Endgegner")));
	const auto Clip = [Folder](const TCHAR* Name)
	{
		return TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(FString::Printf(TEXT("%sA_Endgegner_%s.A_Endgegner_%s"), Folder, Name, Name)));
	};
	LurkAnimation = Clip(TEXT("Lauern"));
	WalkAnimation = Clip(TEXT("Gang"));
	FlyAnimation = Clip(TEXT("Flug"));
	AgonyAnimation = Clip(TEXT("Qual"));
	CoverAnimation = Clip(TEXT("Verhuellen"));
	TailStrikeAnimation = Clip(TEXT("Schweifspeer"));
	ScreamAnimation = Clip(TEXT("Schrei"));
	HornTearAnimation = Clip(TEXT("Hoernerreissen"));
	StrangleAnimation = Clip(TEXT("Wuergen"));
	GrabAnimation = Clip(TEXT("Packen"));
	WingStretchAnimation = Clip(TEXT("Fluegelstrecken"));
	NidBoltAnimation = Clip(TEXT("Nidgeschoss"));

	// Placeholder numbers until the fight is designed: a slow, heavy giant (3 m) that is hard to stagger
	MaxHealth = 4000.0f;
	MoveSpeed = 42.0f;   // on foot: few, heavy steps
	CollisionRadius = 70.0f;
	CollisionHalfHeight = 150.0f;
	KnockbackMultiplier = 0.0f;
	StaggerMultiplier = 0.2f;
	StunMultiplier = 0.25f;
	PullMultiplier = 0.0f;
	AggroRange = 2200.0f;
	AgonyAtHealth = {0.66f, 0.33f};
	// the Blender model looks along +Y
	MeshYaw = -90.0f;
}

AVaelEndgegner::AVaelEndgegner()
{
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	GetMesh()->SetAnimInstanceClass(UVaelSequenceAnimInstance::StaticClass());
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

TSubclassOf<UVaelCreatureData> AVaelEndgegner::GetDefaultDataClass() const
{
	return UVaelEndgegnerData::StaticClass();
}

void AVaelEndgegner::BeginPlay()
{
	Super::BeginPlay();

	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	USkeletalMesh* BossMesh = Data->BossMesh.LoadSynchronous();
	if (BossMesh == nullptr)
	{
		UE_LOG(LogTemp, Warning, TEXT("'%s': SK_Endgegner is missing, the boss keeps its placeholder look"), *GetName());
		return;
	}
	GetBody()->SetVisibility(false);
	GetMesh()->SetSkeletalMesh(BossMesh);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),
		FRotator(0.0f, Data->MeshYaw, 0.0f));
	GetMesh()->InitAnim(true);
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 70.0f, 0.0f);
	Animator = Cast<UVaelSequenceAnimInstance>(GetMesh()->GetAnimInstance());

	if (Animator != nullptr)
	{
		// The hip and collar chains swing and sway with every heavy step (KawaiiPhysics); the first link of each stays
		// where the belt or collar holds it. They may not pass through the legs or the belly
		FVaelChainPhysics Chains;
		Chains.Roots = {TEXT("chain_vorne_01"), TEXT("chain_links_01"), TEXT("chain_rechts_01"), TEXT("chain_hals_01")};
		Chains.Colliders = {TEXT("thigh_l"), TEXT("calf_l"), TEXT("thigh_r"), TEXT("calf_r"), TEXT("pelvis"), TEXT("spine_02")};
		Chains.ColliderRadius = 13.0f;
		Chains.Damping = 0.22f;
		Chains.Stiffness = 0.02f;
		Chains.WorldDampingLocation = 0.75f;
		Chains.WorldDampingRotation = 0.7f;
		Chains.Radius = 3.0f;
		Chains.LimitAngle = 70.0f;
		Chains.Gravity = FVector(0.0f, 0.0f, -450.0f);
		Animator->SetChainPhysics(Chains);
	}

	LurkSequence = Data->LurkAnimation.LoadSynchronous();
	WalkSequence = Data->WalkAnimation.LoadSynchronous();
	FlySequence = Data->FlyAnimation.LoadSynchronous();
	AgonySequence = Data->AgonyAnimation.LoadSynchronous();
	CoverSequence = Data->CoverAnimation.LoadSynchronous();
	TailStrikeSequence = Data->TailStrikeAnimation.LoadSynchronous();
	AgonyDone.Init(false, Data->AgonyAtHealth.Num());
	Enter(EVaelEndgegnerState::Lurk);
}

void AVaelEndgegner::Play(UAnimSequence* Sequence, bool bLoop, float BlendTime, float Rate)
{
	if (Animator != nullptr && Sequence != nullptr)
	{
		Animator->Play(Sequence, bLoop, BlendTime, Rate);
	}
}

void AVaelEndgegner::Enter(EVaelEndgegnerState NewState)
{
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	State = NewState;
	StateTime = 0.0f;
	switch (NewState)
	{
	case EVaelEndgegnerState::Lurk:
		Play(LurkSequence, true, 0.4f);
		break;
	case EVaelEndgegnerState::Walk:
		Play(WalkSequence, true, 0.35f, Data->MoveSpeed / FMath::Max(1.0f, Data->WalkClipSpeed));
		break;
	case EVaelEndgegnerState::Fly:
		Play(FlySequence, true, 0.6f);
		break;
	case EVaelEndgegnerState::TailStrike:
		bStrikeLanded = false;
		StateDuration = TailStrikeSequence != nullptr ? TailStrikeSequence->GetPlayLength() : 1.3f;
		Play(TailStrikeSequence, false, 0.15f);
		break;
	case EVaelEndgegnerState::Agony:
		StateDuration = Data->AgonyDuration;
		Play(AgonySequence, true, 0.5f);
		break;
	case EVaelEndgegnerState::Show:
		break;
	}
}

bool AVaelEndgegner::ShowClip(const FString& Name, float Seconds)
{
	const FString N = Name.ToLower();
	UAnimSequence* Sequence = N.StartsWith(TEXT("lau")) ? LurkSequence.Get()
		: N.StartsWith(TEXT("gan")) ? WalkSequence.Get()
		: N.StartsWith(TEXT("flu")) ? FlySequence.Get()
		: N.StartsWith(TEXT("qua")) ? AgonySequence.Get()
		: N.StartsWith(TEXT("ver")) ? CoverSequence.Get()
		: N.StartsWith(TEXT("schw")) ? TailStrikeSequence.Get() : nullptr;
	if (Sequence == nullptr)
	{
		// every other clip by its asset name, e.g. Schrei, Wuergen, Packen
		const FString Path = FString::Printf(TEXT("/Game/Vael/Kreaturen/Herz/Endgegner/A_Endgegner_%s.A_Endgegner_%s"), *Name, *Name);
		Sequence = LoadObject<UAnimSequence>(nullptr, *Path, nullptr, LOAD_Quiet | LOAD_NoWarn);
	}
	if (Sequence == nullptr)
	{
		return false;
	}
	Enter(EVaelEndgegnerState::Show);
	StateDuration = Seconds;
	Play(Sequence, true, 0.3f);
	return true;
}

void AVaelEndgegner::FaceTowards(const FVector& Point, float DeltaSeconds, float DegreesPerSecond)
{
	const FVector To = (Point - GetActorLocation()).GetSafeNormal2D();
	if (!To.IsNearlyZero())
	{
		SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), To.Rotation(), DeltaSeconds, DegreesPerSecond));
	}
}

void AVaelEndgegner::OnHealthChanged(float OldValue, float NewValue)
{
	Super::OnHealthChanged(OldValue, NewValue);
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	const float Max = FMath::Max(1.0f, Data->MaxHealth);
	for (int32 i = 0; i < Data->AgonyAtHealth.Num() && i < AgonyDone.Num(); ++i)
	{
		if (!AgonyDone[i] && NewValue > 0.0f && NewValue / Max <= Data->AgonyAtHealth[i] && OldValue / Max > Data->AgonyAtHealth[i])
		{
			AgonyDone[i] = true;
			Enter(EVaelEndgegnerState::Agony);
			break;
		}
	}
}

void AVaelEndgegner::TickBehavior(float DeltaSeconds)
{
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	StateTime += DeltaSeconds;
	float Distance = 0.0f;
	AActor* Target = FindTarget(Data->AggroRange, &Distance);

	switch (State)
	{
	case EVaelEndgegnerState::Show:
	case EVaelEndgegnerState::Agony:
		if (StateTime >= StateDuration)
		{
			Enter(EVaelEndgegnerState::Lurk);
		}
		return;

	case EVaelEndgegnerState::TailStrike:
		if (Target != nullptr)
		{
			FaceTowards(Target->GetActorLocation(), DeltaSeconds, 50.0f);
		}
		if (!bStrikeLanded && StateTime >= StateDuration * Data->TailStrikeHitAt)
		{
			bStrikeLanded = true;
			if (Target != nullptr && Distance <= Data->TailStrikeRange * 1.15f)
			{
				HitPlayer(Target, Data->TailStrikeDamage, EVaelElement::Mark);
			}
		}
		if (StateTime >= StateDuration)
		{
			StrikeReadyTime = GetWorld()->GetTimeSeconds() + Data->TailStrikeCooldown;
			Enter(EVaelEndgegnerState::Lurk);
		}
		return;

	case EVaelEndgegnerState::Lurk:
	case EVaelEndgegnerState::Walk:
	case EVaelEndgegnerState::Fly:
		break;
	}

	if (Target == nullptr)
	{
		if (State != EVaelEndgegnerState::Lurk)
		{
			Enter(EVaelEndgegnerState::Lurk);
		}
		return;
	}
	if (Distance <= Data->TailStrikeRange && GetWorld()->GetTimeSeconds() >= StrikeReadyTime)
	{
		Enter(EVaelEndgegnerState::TailStrike);
		return;
	}
	if (Distance > Data->TailStrikeRange * 0.7f)
	{
		// mostly flies to the target; now and then it comes on foot, heavy and slow, and takes off again after a while
		if (State == EVaelEndgegnerState::Lurk)
		{
			const bool bWalk = Distance < Data->AlwaysFlyBeyond && FMath::FRand() < Data->WalkChance;
			Enter(bWalk ? EVaelEndgegnerState::Walk : EVaelEndgegnerState::Fly);
		}
		else if (State == EVaelEndgegnerState::Walk && (StateTime > Data->MaxWalkTime || Distance > Data->AlwaysFlyBeyond))
		{
			Enter(EVaelEndgegnerState::Fly);
		}
		const float Speed = State == EVaelEndgegnerState::Fly ? Data->FlySpeed : Data->MoveSpeed;
		MoveInDirection(Target->GetActorLocation() - GetActorLocation(), Speed);
	}
	else
	{
		if (State != EVaelEndgegnerState::Lurk)
		{
			Enter(EVaelEndgegnerState::Lurk);
		}
		FaceTowards(Target->GetActorLocation(), DeltaSeconds, 60.0f);
	}
}

#undef LOCTEXT_NAMESPACE
