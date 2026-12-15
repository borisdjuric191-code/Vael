// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelEndgegner.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Creatures/VaelSequenceAnimInstance.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AbilitySystemComponent.h"
#include "Combat/VaelArcShot.h"
#include "Combat/VaelAttributeSet.h"
#include "Combat/VaelHitFeedbackSubsystem.h"
#include "Components/PointLightComponent.h"
#include "Creatures/VaelAngst.h"
#include "Creatures/VaelKettenpfeiler.h"
#include "Creatures/VaelPollenBurst.h"
#include "Creatures/VaelSchattensturm.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/VaelCharacter.h"
#include "TimerManager.h"
#include "UI/VaelCombatTextSubsystem.h"
#include "UI/VaelNoticeSubsystem.h"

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

namespace
{
	const FLinearColor SmokeBlack(0.015f, 0.01f, 0.02f);
	const FLinearColor NidViolet(0.75f, 0.08f, 0.62f);
	const FLinearColor NoticeColor(0.72f, 0.3f, 0.95f);

	bool IsAttackState(EVaelEndgegnerState State)
	{
		switch (State)
		{
		case EVaelEndgegnerState::TailStrike:
		case EVaelEndgegnerState::Grab:
		case EVaelEndgegnerState::NidBolt:
		case EVaelEndgegnerState::Scream:
		case EVaelEndgegnerState::HornTear:
		case EVaelEndgegnerState::Strangle:
		case EVaelEndgegnerState::ChainSwing:
		case EVaelEndgegnerState::CocoonAppear:
			return true;
		default:
			return false;
		}
	}
}

AVaelEndgegner::AVaelEndgegner()
{
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	GetMesh()->SetAnimInstanceClass(UVaelSequenceAnimInstance::StaticClass());
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
}

TSubclassOf<UVaelCreatureData> AVaelEndgegner::GetDefaultDataClass() const
{
	return UVaelEndgegnerData::StaticClass();
}

float AVaelEndgegner::Now() const
{
	return GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : 0.0f;
}

float AVaelEndgegner::ClipLength(const UAnimSequence* Sequence, float Fallback) const
{
	return Sequence != nullptr ? Sequence->GetPlayLength() : Fallback;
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
	ScreamSequence = Data->ScreamAnimation.LoadSynchronous();
	HornTearSequence = Data->HornTearAnimation.LoadSynchronous();
	StrangleSequence = Data->StrangleAnimation.LoadSynchronous();
	GrabSequence = Data->GrabAnimation.LoadSynchronous();
	WingStretchSequence = Data->WingStretchAnimation.LoadSynchronous();
	NidBoltSequence = Data->NidBoltAnimation.LoadSynchronous();
	AgonyDone.Init(false, Data->AgonyAtHealth.Num());

	// the Nid shimmer under its skin: faint now, the only thing to see of it in the last phase
	Shimmer = NewObject<UPointLightComponent>(this, TEXT("NidSchimmer"));
	Shimmer->SetupAttachment(GetRootComponent());
	Shimmer->SetRelativeLocation(FVector(0.0f, 0.0f, 40.0f));
	Shimmer->SetLightColor(NidViolet);
	Shimmer->SetIntensityUnits(ELightUnits::Candelas);
	Shimmer->SetIntensity(6.0f);
	Shimmer->SetAttenuationRadius(420.0f);
	Shimmer->SetCastShadows(false);
	Shimmer->RegisterComponent();

	// the loose chains it swings once pillars broke (placeholder: dark rods with a weight at the end)
	for (int32 Index = 0; Index < 2; ++Index)
	{
		UStaticMeshComponent* Rod = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("LoseKette%d"), Index));
		Rod->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
		Rod->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Rod->SetupAttachment(GetRootComponent());
		Rod->RegisterComponent();
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Base, Rod);
			Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.08f, 0.045f, 0.03f));
			Rod->SetMaterial(0, Paint);
		}
		Rod->SetVisibility(false);
		LooseChains.Add(Rod);
	}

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
	// a charge from strangling goes into the next attack that is made
	if (NewState == EVaelEndgegnerState::Lurk && IsAttackState(State) && State != EVaelEndgegnerState::Strangle)
	{
		bNidCharge = false;
	}
	UE_LOG(LogTemp, Display, TEXT("[Endgegner] %s (phase %d, health %.0f/%.0f)"), *UEnum::GetValueAsString(NewState), Phase, GetHealth(), GetMaxHealth());
	State = NewState;
	StateTime = 0.0f;
	bMomentDone = false;
	bSecondMomentDone = false;
	DamageInMove = 0.0f;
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
		StateDuration = ClipLength(TailStrikeSequence, 1.7f);
		Play(TailStrikeSequence, false, 0.15f);
		break;
	case EVaelEndgegnerState::Grab:
		StateDuration = ClipLength(GrabSequence, 2.3f);
		Play(GrabSequence, false, 0.15f);
		break;
	case EVaelEndgegnerState::NidBolt:
		StateDuration = ClipLength(NidBoltSequence, 2.0f);
		Play(NidBoltSequence, false, 0.2f);
		break;
	case EVaelEndgegnerState::Scream:
		StateDuration = ClipLength(ScreamSequence, 2.5f);
		Play(ScreamSequence, false, 0.2f);
		break;
	case EVaelEndgegnerState::HornTear:
		StateDuration = ClipLength(HornTearSequence, 3.0f);
		Play(HornTearSequence, false, 0.2f);
		break;
	case EVaelEndgegnerState::Strangle:
		StateDuration = ClipLength(StrangleSequence, 3.0f);
		ShieldUntil = Now() + StateDuration;
		Play(StrangleSequence, false, 0.25f);
		break;
	case EVaelEndgegnerState::ChainSwing:
		// no own clip yet: wings beating hard while the loose chains whirl round it
		StateDuration = 1.6f;
		SpinYaw = 0.0f;
		Play(FlySequence, true, 0.2f, 1.6f);
		break;
	case EVaelEndgegnerState::CocoonVanish:
		StateDuration = FMath::Min(1.0f, ClipLength(CoverSequence, 1.0f));
		Play(CoverSequence, false, 0.2f, 1.6f);
		break;
	case EVaelEndgegnerState::Hidden:
		StateDuration = 0.55f;
		break;
	case EVaelEndgegnerState::CocoonAppear:
		StateDuration = 0.6f;
		Play(CoverSequence, false, 0.05f, 1.6f);
		break;
	case EVaelEndgegnerState::Agony:
		// into the third phase it veils itself, otherwise it writhes in agony
		StateDuration = Data->AgonyDuration;
		Play(PendingPhase == 3 ? CoverSequence.Get() : AgonySequence.Get(), PendingPhase != 3, 0.5f);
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
		: N.StartsWith(TEXT("flu")) && !N.StartsWith(TEXT("flue")) ? FlySequence.Get()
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

TArray<AActor*> AVaelEndgegner::Players() const
{
	TArray<AActor*> Result;
	ForEachActivePlayer([&Result](AVaelCharacter* Player)
	{
		if (Player != nullptr && !Player->IsDowned())
		{
			Result.Add(Player);
		}
	});
	return Result;
}

void AVaelEndgegner::Smoke(const FVector& Location, float Radius, float Seconds) const
{
	AVaelPollenBurst::Spawn(GetWorld(), Location, Radius, SmokeBlack, NidViolet * 0.5f, Seconds);
}

// ------------------------------------------------------------------ the fight and its phases

void AVaelEndgegner::StartFight()
{
	if (bFightStarted)
	{
		return;
	}
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	bFightStarted = true;
	Phase = 1;
	ArenaCenter = GetActorLocation();

	// more players, more of it to bring down
	int32 Count = 0;
	ForEachActivePlayer([&Count](AVaelCharacter*) { ++Count; });
	const float Scale = 1.0f + Data->HealthPerExtraPlayer * FMath::Max(0, Count - 1);
	if (Scale > 1.0f)
	{
		const float NewMax = GetMaxHealth() * Scale;
		GetAbilitySystemComponent()->SetNumericAttributeBase(UVaelAttributeSet::GetMaxHealthAttribute(), NewMax);
		GetAbilitySystemComponent()->SetNumericAttributeBase(UVaelAttributeSet::GetHealthAttribute(), NewMax);
	}

	if (Data->bRaiseArena)
	{
		for (int32 Index = 0; Index < 4; ++Index)
		{
			const float Angle = (45.0f + 90.0f * Index) * PI / 180.0f;
			const FVector Place = ArenaCenter + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Data->PillarDistance + FVector(0.0f, 0.0f, 300.0f);
			if (AVaelKettenpfeiler* Pillar = AVaelKettenpfeiler::Raise(GetWorld(), Place, this))
			{
				Pillars.Add(Pillar);
			}
		}
	}
	UVaelNoticeSubsystem::Post(this, LOCTEXT("Phase1", "Die Gefangene"),
		LOCTEXT("Phase1Detail", "Angekettet an vier Pfeiler. Brecht sie, und sie ist frei - aber verwundet."), NoticeColor, 5.0f);
	Cooldown(EVaelEndgegnerAttack::Scream, 6.0f);
	Cooldown(EVaelEndgegnerAttack::HornTear, 10.0f);
	Cooldown(EVaelEndgegnerAttack::Fessel, 7.0f);
}

void AVaelEndgegner::EnterPhase(int32 NewPhase)
{
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	Phase = NewPhase;
	if (NewPhase == 2)
	{
		// the last chains tear out of the stone; it takes to the air and the sky comes down round the arena
		// a copy: every torn pillar takes itself off the list
		const TArray<TWeakObjectPtr<AVaelKettenpfeiler>> Standing = Pillars;
		for (const TWeakObjectPtr<AVaelKettenpfeiler>& Pillar : Standing)
		{
			if (Pillar.IsValid())
			{
				Pillar->TearLoose();
			}
		}
		if (Storm == nullptr)
		{
			Storm = AVaelSchattensturm::Raise(GetWorld(), ArenaCenter, Data->StormRadiusPhase2, this);
		}
		UVaelNoticeSubsystem::Post(this, LOCTEXT("Phase2", "Der Himmel stürzt"),
			LOCTEXT("Phase2Detail", "Bleibt im Auge des Sturms."), NoticeColor, 5.0f);
		Cooldown(EVaelEndgegnerAttack::Cocoon, 3.0f);
		Cooldown(EVaelEndgegnerAttack::Strangle, 12.0f);
	}
	else if (NewPhase == 3)
	{
		if (Storm != nullptr)
		{
			Storm->SetTargetRadius(Data->StormRadiusPhase3);
		}
		Shimmer->SetIntensity(16.0f);
		Shimmer->SetAttenuationRadius(650.0f);
		UVaelNoticeSubsystem::Post(this, LOCTEXT("Phase3", "Was sie nicht sehen will"),
			LOCTEXT("Phase3Detail", "Nur Licht zeigt sie. Nur Licht hält die Angst klein."), NoticeColor, 5.0f);
		Cooldown(EVaelEndgegnerAttack::Cocoon, 2.0f);
	}
}

void AVaelEndgegner::JumpToPhase(int32 NewPhase)
{
	StartFight();
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	const int32 Index = NewPhase - 2;
	if (!Data->AgonyAtHealth.IsValidIndex(Index))
	{
		return;
	}
	const float Health = GetMaxHealth() * Data->AgonyAtHealth[Index] - 1.0f;
	if (GetHealth() > Health)
	{
		GetAbilitySystemComponent()->SetNumericAttributeBase(UVaelAttributeSet::GetHealthAttribute(), Health);
	}
}

void AVaelEndgegner::OnPillarBroken(AVaelKettenpfeiler* Pillar, bool bByPlayers)
{
	++BrokenPillars;
	Pillars.Remove(Pillar);
	if (!bByPlayers || IsDead() || Phase != 1)
	{
		return;
	}
	// a chain tears out of its hip: it hurts, it reels - and the leash grows, the loose chain becomes a weapon
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	ReleaseGrab(false);
	UVaelNoticeSubsystem::Post(this, LOCTEXT("KetteReisst", "Eine Kette reißt"),
		FText::Format(LOCTEXT("KetteReisstDetail", "Noch {0} Pfeiler halten sie."), FText::AsNumber(Pillars.Num())), NoticeColor, 3.0f);
	const float Health = FMath::Max(1.0f, GetHealth() - GetMaxHealth() * Data->PillarBreakDamage);
	PendingPhase = 0;
	Enter(EVaelEndgegnerState::Agony);
	StateDuration = 1.6f;
	GetAbilitySystemComponent()->SetNumericAttributeBase(UVaelAttributeSet::GetHealthAttribute(), Health);
}

void AVaelEndgegner::OnHealthChanged(float OldValue, float NewValue)
{
	Super::OnHealthChanged(OldValue, NewValue);
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	const float Max = FMath::Max(1.0f, GetMaxHealth());
	for (int32 i = 0; i < Data->AgonyAtHealth.Num() && i < AgonyDone.Num(); ++i)
	{
		if (!AgonyDone[i] && NewValue > 0.0f && NewValue / Max <= Data->AgonyAtHealth[i])
		{
			AgonyDone[i] = true;
			ReleaseGrab(false);
			SetShown(true);
			PendingPhase = i + 2;
			Enter(EVaelEndgegnerState::Agony);
			break;
		}
	}
}

void AVaelEndgegner::NoteDamageSource(const AActor* Source)
{
	Super::NoteDamageSource(Source);
	LastHurtBy = Source;
}

void AVaelEndgegner::OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags)
{
	Super::OnDamageTaken(Damage, DamageTags);
	if (Damage <= 0.0f)
	{
		return;
	}
	LastStruck = Now();
	DamageInMove += Damage;
	if (const AActor* Source = LastHurtBy.Get())
	{
		// the player who hurts it most is the one who fears it least - and the one it goes for
		Threat.FindOrAdd(TWeakObjectPtr<AActor>(const_cast<AActor*>(Source))) += Damage;
	}
	LastHurtBy.Reset();
	if (!bFightStarted)
	{
		StartFight();
	}

	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	const float Max = FMath::Max(1.0f, GetMaxHealth());
	if (Held.IsValid() && DamageInMove >= Max * Data->GrabBreakShare)
	{
		// the others hacked at its tail: it lets go
		ReleaseGrab(false);
		UVaelCombatTextSubsystem::PostReaction(this, LOCTEXT("Losgerissen", "Losgerissen!"));
	}
	if (State == EVaelEndgegnerState::Strangle && !bMomentDone && DamageInMove >= Max * Data->StrangleBreakShare)
	{
		FinishStrangle(true);
	}
}

float AVaelEndgegner::GetIncomingDamageMultiplier(const FGameplayTagContainer& DamageTags) const
{
	float Multiplier = Super::GetIncomingDamageMultiplier(DamageTags);
	if (State == EVaelEndgegnerState::Hidden || State == EVaelEndgegnerState::CocoonVanish
		|| (State == EVaelEndgegnerState::Agony && PendingPhase != 0))
	{
		return 0.0f;
	}
	if (Now() < ShieldUntil)
	{
		Multiplier *= 0.3f;
	}
	if (Now() < VulnerableUntil)
	{
		Multiplier *= 1.3f;
	}
	return Multiplier;
}

bool AVaelEndgegner::IsHiddenFromAim() const
{
	return !bShown;
}

void AVaelEndgegner::SetShown(bool bInShown)
{
	if (bShown == bInShown)
	{
		return;
	}
	bShown = bInShown;
	GetMesh()->SetHiddenInGame(!bInShown, true);
}

void AVaelEndgegner::Die()
{
	if (IsDead())
	{
		return;
	}
	ReleaseGrab(false);
	SetShown(true);
	for (UStaticMeshComponent* Rod : LooseChains)
	{
		Rod->SetVisibility(false);
	}
	Super::Die();
	// it sinks into its agony, curled up in its wings (the dragon's awakening and the eggs come with the story)
	Play(AgonySequence, true, 0.4f, 0.6f);
	SetLifeSpan(40.0f);
	UVaelNoticeSubsystem::Post(this, LOCTEXT("Ende", "Die Angst schweigt"), FText::GetEmpty(), NoticeColor, 5.0f);
}

// ------------------------------------------------------------------ choosing

AActor* AVaelEndgegner::ChooseTarget(float& OutDistance) const
{
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	AActor* Best = nullptr;
	float BestScore = -1.0f;
	for (AActor* Player : Players())
	{
		const float Distance = FVector::Dist2D(Player->GetActorLocation(), GetActorLocation());
		if (Distance > Data->AggroRange * (bFightStarted ? 2.0f : 1.0f))
		{
			continue;
		}
		const float* Hurt = Threat.Find(Player);
		// the least afraid first, the nearest breaks a tie
		const float Score = (Hurt != nullptr ? *Hurt : 0.0f) + 1000.0f / (100.0f + Distance);
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Player;
			OutDistance = Distance;
		}
	}
	return Best;
}

bool AVaelEndgegner::Ready(EVaelEndgegnerAttack Attack) const
{
	return Now() >= ReadyAt[(int32)Attack];
}

void AVaelEndgegner::Cooldown(EVaelEndgegnerAttack Attack, float Seconds)
{
	ReadyAt[(int32)Attack] = Now() + Seconds;
}

float AVaelEndgegner::Charged(float Damage) const
{
	return Damage * (bNidCharge ? 1.5f : 1.0f);
}

bool AVaelEndgegner::ChooseAttack(AActor* Target, float Distance)
{
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	struct FOption
	{
		EVaelEndgegnerAttack Attack;
		float Weight;
	};
	TArray<FOption, TInlineAllocator<8>> Options;
	const auto Offer = [&](EVaelEndgegnerAttack Attack, bool bFits, float Weight)
	{
		if (bFits && Ready(Attack))
		{
			Options.Add({Attack, Weight});
		}
	};
	Offer(EVaelEndgegnerAttack::TailStrike, Distance <= Data->TailStrikeRange, 3.0f);
	Offer(EVaelEndgegnerAttack::Grab, Distance <= Data->GrabRange, 2.0f);
	Offer(EVaelEndgegnerAttack::NidBolt, Distance > 450.0f && Distance < 2200.0f, Phase == 1 ? 2.0f : 2.5f);
	Offer(EVaelEndgegnerAttack::Scream, Distance <= Data->ScreamRange, Phase == 3 ? 2.0f : 1.2f);
	Offer(EVaelEndgegnerAttack::HornTear, Distance <= Data->BurstRadius * 0.9f, 1.6f);
	Offer(EVaelEndgegnerAttack::ChainSwing, BrokenPillars > 0 && Distance <= Data->ChainSwingRadius, 1.0f + 0.5f * BrokenPillars);
	Offer(EVaelEndgegnerAttack::Strangle, Phase >= 2 && !bNidCharge, 1.0f);
	Offer(EVaelEndgegnerAttack::Cocoon, Phase >= 2, Phase == 3 ? 3.0f : 2.0f);
	if (Options.Num() == 0)
	{
		return false;
	}
	float Total = 0.0f;
	for (const FOption& Option : Options)
	{
		Total += Option.Weight;
	}
	float Roll = FMath::FRandRange(0.0f, Total);
	EVaelEndgegnerAttack Chosen = Options.Last().Attack;
	for (const FOption& Option : Options)
	{
		Roll -= Option.Weight;
		if (Roll <= 0.0f)
		{
			Chosen = Option.Attack;
			break;
		}
	}

	CurrentTarget = Target;
	switch (Chosen)
	{
	case EVaelEndgegnerAttack::TailStrike:
		Cooldown(Chosen, Data->TailStrikeCooldown);
		Enter(EVaelEndgegnerState::TailStrike);
		break;
	case EVaelEndgegnerAttack::Grab:
		Cooldown(Chosen, 12.0f);
		Enter(EVaelEndgegnerState::Grab);
		break;
	case EVaelEndgegnerAttack::NidBolt:
		Cooldown(Chosen, Phase == 1 ? 5.0f : 6.5f);
		Enter(EVaelEndgegnerState::NidBolt);
		break;
	case EVaelEndgegnerAttack::Scream:
		Cooldown(Chosen, Phase == 3 ? 13.0f : 20.0f);
		Enter(EVaelEndgegnerState::Scream);
		break;
	case EVaelEndgegnerAttack::HornTear:
		Cooldown(Chosen, 16.0f);
		Enter(EVaelEndgegnerState::HornTear);
		break;
	case EVaelEndgegnerAttack::ChainSwing:
		Cooldown(Chosen, 7.0f);
		Enter(EVaelEndgegnerState::ChainSwing);
		break;
	case EVaelEndgegnerAttack::Strangle:
		Cooldown(Chosen, 26.0f);
		Enter(EVaelEndgegnerState::Strangle);
		break;
	case EVaelEndgegnerAttack::Cocoon:
		Cooldown(Chosen, Phase == 3 ? 11.0f : 15.0f);
		JumpsLeft = Phase == 3 ? 3 : 2;
		Enter(EVaelEndgegnerState::CocoonVanish);
		break;
	default:
		return false;
	}
	return true;
}

void AVaelEndgegner::Approach(AActor* Target, float Distance, float DeltaSeconds)
{
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	FVector Direction = Target->GetActorLocation() - GetActorLocation();
	if (Phase == 1 && bFightStarted)
	{
		// chained: it can go only as far as the chains let it, then it waits there and throws Nid instead
		const float Leash = Data->Leash + Data->LeashPerBrokenPillar * BrokenPillars;
		const FVector Next = GetActorLocation() + Direction.GetSafeNormal2D() * 60.0f;
		if (BrokenPillars < 4 && FVector::Dist2D(Next, ArenaCenter) > Leash)
		{
			if (State != EVaelEndgegnerState::Lurk)
			{
				Enter(EVaelEndgegnerState::Lurk);
			}
			FaceTowards(Target->GetActorLocation(), DeltaSeconds, 60.0f);
			return;
		}
		if (State != EVaelEndgegnerState::Walk)
		{
			Enter(EVaelEndgegnerState::Walk);
		}
		MoveInDirection(Direction, Data->MoveSpeed);
		return;
	}
	// free: mostly flies to the target; now and then it comes on foot, heavy and slow, and takes off again after a while
	if (State == EVaelEndgegnerState::Lurk)
	{
		const bool bWalk = Distance < Data->AlwaysFlyBeyond && FMath::FRand() < Data->WalkChance;
		Enter(bWalk ? EVaelEndgegnerState::Walk : EVaelEndgegnerState::Fly);
	}
	else if (State == EVaelEndgegnerState::Walk && (StateTime > Data->MaxWalkTime || Distance > Data->AlwaysFlyBeyond))
	{
		Enter(EVaelEndgegnerState::Fly);
	}
	MoveInDirection(Direction, State == EVaelEndgegnerState::Fly ? Data->FlySpeed : Data->MoveSpeed);
}

// ------------------------------------------------------------------ the moments of the attacks

void AVaelEndgegner::LandTailStrike()
{
	// a spear thrust: everyone in a narrow lane in front of it
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	const FVector Origin = GetActorLocation();
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	for (AActor* Player : Players())
	{
		const FVector To = Player->GetActorLocation() - Origin;
		const float Along = FVector::DotProduct(To, Forward);
		const float Side = (To - Forward * Along).Size2D();
		if (Along > 0.0f && Along <= Data->TailStrikeRange * 1.15f && Side <= 130.0f)
		{
			HitPlayer(Player, Charged(Data->TailStrikeDamage), EVaelElement::Mark);
		}
	}
}

void AVaelEndgegner::TryGrab()
{
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	AActor* Best = nullptr;
	float BestDistance = Data->GrabRange * 1.1f;
	for (AActor* Player : Players())
	{
		const FVector To = Player->GetActorLocation() - GetActorLocation();
		const float Distance = To.Size2D();
		if (Distance < BestDistance && FVector::DotProduct(To.GetSafeNormal2D(), Forward) > 0.35f)
		{
			Best = Player;
			BestDistance = Distance;
		}
	}
	if (Best != nullptr)
	{
		Held = Best;
		DamageInMove = 0.0f;
		UVaelAngst::SetHeld(Best, true);
		UVaelCombatTextSubsystem::PostReaction(Best, LOCTEXT("Gepackt", "Gepackt! Schlagt auf den Schweif!"));
	}
}

void AVaelEndgegner::ReleaseGrab(bool bFling)
{
	AActor* Victim = Held.Get();
	Held.Reset();
	if (Victim == nullptr)
	{
		return;
	}
	UVaelAngst::SetHeld(Victim, false);
	if (bFling)
	{
		const FVector Away = (Victim->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().RotateAngleAxis(-60.0f, FVector::UpVector);
		HitPlayer(Victim, Charged(GetData<UVaelEndgegnerData>()->GrabDamage), EVaelElement::Mark);
		if (AVaelCharacterBase* Character = Cast<AVaelCharacterBase>(Victim))
		{
			Character->ApplyKnockback(Away, 1500.0f);
		}
	}
}

void AVaelEndgegner::FireBolts(AActor* Target)
{
	// balls of Nid lobbed at where the players stand; they burst a moment later, so a step aside saves you
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	const FVector Start = GetActorLocation() + GetActorForwardVector() * 90.0f + FVector(0.0f, 0.0f, 80.0f);
	TArray<FVector> Aims;
	if (Target != nullptr)
	{
		Aims.Add(Target->GetActorLocation());
	}
	if (Phase >= 2)
	{
		// a volley: the others as well, or round the target
		for (AActor* Player : Players())
		{
			if (Player != Target && Aims.Num() < 3)
			{
				Aims.Add(Player->GetActorLocation());
			}
		}
		while (Aims.Num() < 3 && Target != nullptr)
		{
			Aims.Add(Target->GetActorLocation() + FMath::VRand().GetSafeNormal2D() * FMath::FRandRange(220.0f, 380.0f));
		}
	}
	const float Damage = Charged(Data->BoltDamage);
	for (FVector Aim : Aims)
	{
		AVaelCreature::FindGround(GetWorld(), Aim + FVector(0.0f, 0.0f, 300.0f), Aim);
		const float Flight = FMath::Clamp(FVector::Dist(Start, Aim) / Data->BoltSpeed, 0.45f, 1.6f);
		AVaelArcShot::Lob(GetWorld(), Start, Aim, Flight, 120.0f, NidViolet, 34.0f);
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, Aim, Damage]()
		{
			AVaelPollenBurst::Spawn(GetWorld(), Aim + FVector(0.0f, 0.0f, 40.0f), 160.0f, NidViolet * 0.6f, SmokeBlack, 1.4f);
			for (AActor* Player : Players())
			{
				if (FVector::Dist2D(Player->GetActorLocation(), Aim) <= 140.0f)
				{
					HitPlayer(Player, Damage, EVaelElement::Mark);
					UVaelAngst::Rot(Player, 6.0f, 4.0f, this);
				}
			}
		}), Flight, false);
	}
}

void AVaelEndgegner::Scream()
{
	// who looks at it freezes; who turned away only shivers
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	const float Freeze = Data->ScreamFreeze * (Phase == 3 ? 1.2f : 1.0f);
	for (AActor* Player : Players())
	{
		const FVector To = GetActorLocation() - Player->GetActorLocation();
		if (To.Size2D() > Data->ScreamRange)
		{
			continue;
		}
		const bool bLooking = FVector::DotProduct(Player->GetActorForwardVector().GetSafeNormal2D(), To.GetSafeNormal2D()) > FMath::Cos(FMath::DegreesToRadians(70.0f));
		if (bLooking)
		{
			UVaelAngst::Terrify(Player, Freeze);
		}
		UVaelAngst::AddFear(Player, 1);
	}
	UVaelHitFeedbackSubsystem::Shake(this, 0.6f);
}

void AVaelEndgegner::Burst()
{
	// the Nid torn out of its own horns bursts round it and strips the players of what helps them (Bann)
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const float Angle = Index * PI / 4.0f;
		Smoke(GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Data->BurstRadius * 0.6f, 200.0f, 1.6f);
	}
	for (AActor* Player : Players())
	{
		if (FVector::Dist2D(Player->GetActorLocation(), GetActorLocation()) <= Data->BurstRadius)
		{
			HitPlayer(Player, Charged(Data->BurstDamage), EVaelElement::Mark);
			UVaelAngst::Dispel(Player);
			UVaelAngst::AddFear(Player, 1);
		}
	}
	UVaelHitFeedbackSubsystem::Shake(this, 0.8f);
}

void AVaelEndgegner::FinishStrangle(bool bBroken)
{
	bMomentDone = true;
	ShieldUntil = -1.0f;
	if (bBroken)
	{
		// the players broke it off: it chokes, reels and lies open for a while
		VulnerableUntil = Now() + 4.0f;
		UVaelCombatTextSubsystem::PostReaction(this, LOCTEXT("WuergenGebrochen", "Würgen gebrochen!"));
		PendingPhase = 0;
		Enter(EVaelEndgegnerState::Agony);
		StateDuration = 2.0f;
		return;
	}
	// it held on: the Nid of its agony goes into the next blow (and in the last phase it heals it a little)
	bNidCharge = true;
	UVaelCombatTextSubsystem::PostReaction(this, LOCTEXT("NidGesammelt", "Nid gesammelt"));
	if (Phase == 3)
	{
		GetAbilitySystemComponent()->SetNumericAttributeBase(UVaelAttributeSet::GetHealthAttribute(),
			FMath::Min(GetMaxHealth(), GetHealth() + GetMaxHealth() * 0.03f));
	}
}

void AVaelEndgegner::SwingChains()
{
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	for (AActor* Player : Players())
	{
		const FVector To = Player->GetActorLocation() - GetActorLocation();
		if (To.Size2D() <= Data->ChainSwingRadius)
		{
			HitPlayer(Player, Charged(Data->ChainSwingDamage), EVaelElement::Earth);
			if (AVaelCharacterBase* Character = Cast<AVaelCharacterBase>(Player))
			{
				Character->ApplyKnockback(To.GetSafeNormal2D(), 700.0f);
			}
		}
	}
}

void AVaelEndgegner::ThrowFessel()
{
	// a living pillar throws its shadow chain round the feet of a player near it
	TArray<AActor*> Candidates = Players();
	Candidates.RemoveAll([](const AActor* Player) { return UVaelAngst::IsBound(Player) || UVaelAngst::IsHeld(Player); });
	if (Candidates.Num() == 0)
	{
		return;
	}
	AActor* Victim = Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
	AVaelKettenpfeiler* Nearest = nullptr;
	float Best = 1600.0f;
	for (const TWeakObjectPtr<AVaelKettenpfeiler>& Pillar : Pillars)
	{
		if (Pillar.IsValid() && !Pillar->IsDead())
		{
			const float Distance = FVector::Dist2D(Pillar->GetActorLocation(), Victim->GetActorLocation());
			if (Distance < Best)
			{
				Best = Distance;
				Nearest = Pillar.Get();
			}
		}
	}
	if (Nearest != nullptr)
	{
		Nearest->Fessel(Victim);
	}
}

void AVaelEndgegner::Vanish()
{
	Smoke(GetActorLocation() + FVector(0.0f, 0.0f, 40.0f), 320.0f, 2.0f);
	SetShown(false);
	Shimmer->SetVisibility(false);
	GetCharacterMovement()->StopMovementImmediately();

	// where it comes back: anywhere in the arena, the last time close behind its target
	const AActor* Target = CurrentTarget.Get();
	const float Spread = Storm != nullptr ? Storm->GetRadius() * 0.7f : 900.0f;
	FVector Place;
	if (JumpsLeft <= 1 && Target != nullptr)
	{
		const FVector Behind = -Target->GetActorForwardVector().GetSafeNormal2D();
		Place = Target->GetActorLocation() + (Behind.IsNearlyZero() ? FVector(1.0f, 0.0f, 0.0f) : Behind) * 280.0f;
	}
	else
	{
		const FVector2D Disc = FMath::RandPointInCircle(Spread);
		Place = ArenaCenter + FVector(Disc.X, Disc.Y, 0.0f);
	}
	FVector Ground = Place;
	if (!AVaelCreature::FindGround(GetWorld(), Place + FVector(0.0f, 0.0f, 600.0f), Ground))
	{
		Ground = FVector(Place.X, Place.Y, GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	}
	NextAppear = Ground + FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.0f);
	// the telegraph: Nid smoke gathers where it will come out, half a second before
	AVaelPollenBurst::Spawn(GetWorld(), Ground + FVector(0.0f, 0.0f, 60.0f), 190.0f, NidViolet * 0.55f, SmokeBlack, 0.9f);
}

void AVaelEndgegner::Reappear()
{
	SetActorLocation(NextAppear, false, nullptr, ETeleportType::TeleportPhysics);
	if (const AActor* Target = CurrentTarget.Get())
	{
		const FVector To = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (!To.IsNearlyZero())
		{
			SetActorRotation(To.Rotation());
		}
	}
	Smoke(GetActorLocation(), 300.0f, 1.6f);
	SetShown(true);
	Shimmer->SetVisibility(true);
	--JumpsLeft;
}

// ------------------------------------------------------------------ every frame

void AVaelEndgegner::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsDead())
	{
		return;
	}

	// the held player hangs in the coil of the tail
	if (AActor* Victim = Held.Get())
	{
		const FVector Coil = GetMesh()->DoesSocketExist(TEXT("tail_22")) ? GetMesh()->GetSocketLocation(TEXT("tail_22")) : GetActorLocation() + FVector(0.0f, 0.0f, 250.0f);
		Victim->SetActorLocation(Coil - FVector(0.0f, 0.0f, 60.0f), false, nullptr, ETeleportType::TeleportPhysics);
		if (ACharacter* Character = Cast<ACharacter>(Victim))
		{
			Character->GetCharacterMovement()->Velocity = FVector::ZeroVector;
		}
	}

	// the loose chains whirl round it
	const bool bSwinging = State == EVaelEndgegnerState::ChainSwing;
	for (int32 Index = 0; Index < LooseChains.Num(); ++Index)
	{
		UStaticMeshComponent* Rod = LooseChains[Index];
		Rod->SetVisibility(bSwinging);
		if (bSwinging)
		{
			const float Reach = GetData<UVaelEndgegnerData>()->ChainSwingRadius;
			const FVector Out = FRotator(0.0f, SpinYaw + 180.0f * Index, 0.0f).Vector();
			Rod->SetRelativeLocation(Out * Reach * 0.5f - FVector(0.0f, 0.0f, 40.0f));
			Rod->SetRelativeRotation(FRotationMatrix::MakeFromZ(Out).Rotator());
			Rod->SetRelativeScale3D(FVector(0.14f, 0.14f, Reach / 100.0f));
		}
	}

	// the last phase: unseen, only its Nid shimmer shows - unless it attacks, was just struck or stands in light
	if (Phase == 3 && State != EVaelEndgegnerState::Hidden && State != EVaelEndgegnerState::CocoonVanish)
	{
		LightCheck -= DeltaSeconds;
		if (LightCheck <= 0.0f)
		{
			LightCheck = 0.4f;
			bInLight = UVaelAngst::IsLit(GetWorld(), GetActorLocation(), 500.0f);
		}
		SetShown(IsAttackState(State) || State == EVaelEndgegnerState::Agony || Now() - LastStruck < 1.5f || bInLight);
	}
}

void AVaelEndgegner::TickBehavior(float DeltaSeconds)
{
	const UVaelEndgegnerData* Data = GetData<UVaelEndgegnerData>();
	StateTime += DeltaSeconds;
	const float Share = StateDuration > 0.0f ? StateTime / StateDuration : 1.0f;

	// threat fades: who stopped hurting it is soon no longer the one it hates
	for (auto It = Threat.CreateIterator(); It; ++It)
	{
		It->Value *= FMath::Exp(-DeltaSeconds / 10.0f);
		if (!It->Key.IsValid() || It->Value < 0.5f)
		{
			It.RemoveCurrent();
		}
	}

	float Distance = 0.0f;
	AActor* Target = ChooseTarget(Distance);
	if (Target != nullptr && !bFightStarted)
	{
		StartFight();
	}
	AActor* Focus = CurrentTarget.IsValid() ? CurrentTarget.Get() : Target;

	// the pillars throw their chains on their own
	if (bFightStarted && Phase == 1 && Pillars.Num() > 0 && Ready(EVaelEndgegnerAttack::Fessel))
	{
		Cooldown(EVaelEndgegnerAttack::Fessel, FMath::FRandRange(8.0f, 12.0f));
		ThrowFessel();
	}

	switch (State)
	{
	case EVaelEndgegnerState::Show:
		if (StateTime >= StateDuration)
		{
			Enter(EVaelEndgegnerState::Lurk);
		}
		return;

	case EVaelEndgegnerState::Agony:
		if (StateTime >= StateDuration)
		{
			const int32 NewPhase = PendingPhase;
			PendingPhase = 0;
			Enter(EVaelEndgegnerState::Lurk);
			if (NewPhase > 0)
			{
				EnterPhase(NewPhase);
			}
		}
		return;

	case EVaelEndgegnerState::TailStrike:
		if (Focus != nullptr && Share < 0.4f)
		{
			FaceTowards(Focus->GetActorLocation(), DeltaSeconds, 55.0f);
		}
		if (!bMomentDone && Share >= Data->TailStrikeHitAt)
		{
			bMomentDone = true;
			LandTailStrike();
		}
		break;

	case EVaelEndgegnerState::Grab:
		if (Focus != nullptr && Share < 0.25f)
		{
			FaceTowards(Focus->GetActorLocation(), DeltaSeconds, 70.0f);
		}
		if (!bMomentDone && Share >= 0.3f)
		{
			bMomentDone = true;
			TryGrab();
		}
		if (!bSecondMomentDone && Share >= 0.75f)
		{
			bSecondMomentDone = true;
			ReleaseGrab(true);
		}
		break;

	case EVaelEndgegnerState::NidBolt:
		if (Focus != nullptr)
		{
			FaceTowards(Focus->GetActorLocation(), DeltaSeconds, 60.0f);
		}
		if (!bMomentDone && Share >= 0.58f)
		{
			bMomentDone = true;
			FireBolts(Focus);
		}
		break;

	case EVaelEndgegnerState::Scream:
		if (!bMomentDone && Share >= 0.35f)
		{
			bMomentDone = true;
			Scream();
		}
		break;

	case EVaelEndgegnerState::HornTear:
		if (!bMomentDone && Share >= 0.78f)
		{
			bMomentDone = true;
			Burst();
		}
		break;

	case EVaelEndgegnerState::Strangle:
		if (!bMomentDone && Share >= 0.75f)
		{
			FinishStrangle(false);
		}
		break;

	case EVaelEndgegnerState::ChainSwing:
		SpinYaw += DeltaSeconds * 520.0f;
		if (!bMomentDone && Share >= 0.35f)
		{
			bMomentDone = true;
			SwingChains();
		}
		if (!bSecondMomentDone && Share >= 0.8f)
		{
			bSecondMomentDone = true;
			SwingChains();
		}
		break;

	case EVaelEndgegnerState::CocoonVanish:
		if (StateTime >= StateDuration)
		{
			Vanish();
			Enter(EVaelEndgegnerState::Hidden);
		}
		return;

	case EVaelEndgegnerState::Hidden:
		if (StateTime >= StateDuration)
		{
			Reappear();
			Enter(EVaelEndgegnerState::CocoonAppear);
		}
		return;

	case EVaelEndgegnerState::CocoonAppear:
		if (StateTime >= StateDuration)
		{
			if (JumpsLeft > 0)
			{
				Enter(EVaelEndgegnerState::CocoonVanish);
				StateDuration = 0.35f;  // curled up already: straight back into the smoke
			}
			else
			{
				// out of the last cloud it strikes
				const float Near = Focus != nullptr ? FVector::Dist2D(Focus->GetActorLocation(), GetActorLocation()) : 1e6f;
				Enter(Near <= Data->GrabRange && FMath::FRand() < 0.45f ? EVaelEndgegnerState::Grab : EVaelEndgegnerState::TailStrike);
			}
		}
		return;

	case EVaelEndgegnerState::Lurk:
	case EVaelEndgegnerState::Walk:
	case EVaelEndgegnerState::Fly:
		break;
	}

	if (IsAttackState(State))
	{
		if (StateTime >= StateDuration)
		{
			ReleaseGrab(false);
			CurrentTarget.Reset();
			Enter(EVaelEndgegnerState::Lurk);
			NextThought = Now() + (Phase == 1 ? 0.9f : 0.6f);
		}
		return;
	}

	if (Target == nullptr)
	{
		if (State != EVaelEndgegnerState::Lurk)
		{
			Enter(EVaelEndgegnerState::Lurk);
		}
		// alone it stretches a wing now and then
		if (StateTime > 9.0f && WingStretchSequence != nullptr)
		{
			Enter(EVaelEndgegnerState::Show);
			StateDuration = WingStretchSequence->GetPlayLength();
			Play(WingStretchSequence, false, 0.4f);
		}
		return;
	}

	if (Now() >= NextThought)
	{
		NextThought = Now() + 0.35f;
		if (ChooseAttack(Target, Distance))
		{
			return;
		}
	}
	if (Distance > Data->TailStrikeRange * 0.7f)
	{
		Approach(Target, Distance, DeltaSeconds);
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
