// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelRudelfuehrer.h"
#include "Animation/AnimSequence.h"
#include "Combat/VaelCharacterBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "UObject/ConstructorHelpers.h"
#include "Creatures/VaelCreatureData.h"
#include "EngineUtils.h"
#include "Player/VaelCharacter.h"
#include "Vael.h"

namespace
{
	/** The vines grow out of the mane round its neck: left, right and over the nape of this bone */
	const FName VineBone = TEXT("hals_2");

	/** Its paw reaches prey in front of it, within this angle to each side */
	constexpr float SwipeHalfAngle = 70.0f;

	/** The vines: strands out of the mane (one each left, right, over the nape), pieces per strand, pieces of the coil */
	constexpr int32 VineStrands = 3;
	constexpr int32 VineSegments = 8;
	constexpr int32 VineRingSegments = 6;

	/** Where in the mane each strand starts, in the neck's frame (cm of the model, times its scale): side, up */
	const FVector2D VineRoots[VineStrands] = { FVector2D(-30.0f, 6.0f), FVector2D(30.0f, 6.0f), FVector2D(0.0f, 34.0f) };

	/** Thickness of a vine piece at the mane and at the prey (the mesh is about 12 cm across), how far the strands bow
	 *  out and how much they sag; seconds to reach the prey, to coil round it, to wither; radius of the coil (cm) */
	constexpr float VineRootScale = 2.4f;
	constexpr float VineTipScale = 1.3f;
	constexpr float VineBow = 0.16f;
	constexpr float VineSag = 0.1f;
	constexpr float VineGrowTime = 0.22f;
	constexpr float VineCoilTime = 0.3f;
	constexpr float VineWitherTime = 0.35f;
	constexpr float VineRingRadius = 40.0f;
}

TSubclassOf<UVaelCreatureData> AVaelRudelfuehrer::GetDefaultDataClass() const
{
	return UVaelRudelfuehrerData::StaticClass();
}

void AVaelRudelfuehrer::BeginPlay()
{
	Super::BeginPlay();

	const UVaelRudelfuehrerData* Data = GetData<UVaelRudelfuehrerData>();
	RoarSequence = Data->RoarAnimation.LoadSynchronous();
	VineSequence = Data->VineAnimation.LoadSynchronous();
	SwipeSequence = Data->SwipeAnimation.LoadSynchronous();
	VineCooldown = FMath::FRandRange(2.0f, 4.0f);

	// The pieces of the vines, hidden until it shoots them: its own vine mesh (tier_ranke.py, mane texture, own
	// material) bent along spline meshes
	if (VineMesh != nullptr)
	{
		for (int32 Index = 0; Index < VineStrands * VineSegments + VineRingSegments; ++Index)
		{
			USplineMeshComponent* Piece = NewObject<USplineMeshComponent>(this);
			Piece->SetMobility(EComponentMobility::Movable);
			Piece->SetStaticMesh(VineMesh);
			Piece->SetForwardAxis(ESplineMeshAxis::Z, false);
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Piece->SetCastShadow(true);
			Piece->SetUsingAbsoluteLocation(true);
			Piece->SetUsingAbsoluteRotation(true);
			Piece->SetUsingAbsoluteScale(true);
			Piece->SetupAttachment(GetRootComponent());
			Piece->SetVisibility(false);
			Piece->RegisterComponent();
			Piece->SetWorldTransform(FTransform::Identity);
			VinePieces.Add(Piece);
		}
	}
}

AVaelRudelfuehrer::AVaelRudelfuehrer()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Vine(TEXT("/Game/Vael/Kreaturen/Wurzelforst/Rudelfuehrer/SM_Rudelfuehrer_Ranke.SM_Rudelfuehrer_Ranke"));
	VineMesh = Vine.Object;
}

void AVaelRudelfuehrer::BeginAttack(EVaelLynxState Attack, UAnimSequence* Sequence, float Rate)
{
	EnterState(Attack);
	PlayAnimation(Sequence, false, 0.15f, Rate);
	StateDuration = Sequence != nullptr ? Sequence->GetPlayLength() / FMath::Max(Rate, 0.1f) : 1.0f;
	bAttackDone = false;
}

void AVaelRudelfuehrer::TickBehavior(float DeltaSeconds)
{
	const UVaelRudelfuehrerData* Data = GetData<UVaelRudelfuehrerData>();
	RoarCooldown -= DeltaSeconds;
	VineCooldown -= DeltaSeconds;
	SwipeCooldown -= DeltaSeconds;

	// The vines hold as long as they last, and follow the prey's struggling
	if (VineEndTime > 0.0f)
	{
		AActor* Held = VineTarget.Get();
		if (Held == nullptr || IsDead() || GetWorld()->GetTimeSeconds() >= VineEndTime)
		{
			DropVines();
		}
		else
		{
			DrawVines(Held);
		}
	}

	// The base lynx runs the hunt; its own attacks only count the time there
	Super::TickBehavior(DeltaSeconds);

	AActor* Target = Prey.Get();
	switch (State)
	{
	case EVaelLynxState::Hunt:
	{
		if (Target == nullptr || IsBlinded())
		{
			break;
		}
		const float Distance = GetDistanceTo2D(Target);
		if (!bRoaredOnWaking || (RoarCooldown <= 0.0f && !IsLastOfPack()))
		{
			bRoaredOnWaking = true;
			FaceTowards(Target->GetActorLocation());
			BeginAttack(EVaelLynxState::Roar, RoarSequence, Data->RoarRate);
		}
		else if (Distance <= Data->SwipeRange && SwipeCooldown <= 0.0f)
		{
			FaceTowards(Target->GetActorLocation());
			BeginAttack(EVaelLynxState::Swipe, SwipeSequence);
		}
		else if (Distance >= Data->VineRange.X && Distance <= Data->VineRange.Y && VineCooldown <= 0.0f)
		{
			FaceTowards(Target->GetActorLocation());
			BeginAttack(EVaelLynxState::VineShot, VineSequence);
		}
		break;
	}

	case EVaelLynxState::Roar:
		if (!bAttackDone && StateTime * Data->RoarRate >= Data->RoarRallyAt)
		{
			bAttackDone = true;
			RallyPack();
		}
		if (StateTime >= StateDuration)
		{
			RoarCooldown = RandomInRange(Data->RoarInterval);
			EnterState(EVaelLynxState::Hunt);
		}
		break;

	case EVaelLynxState::VineShot:
		if (Target != nullptr && !bAttackDone)
		{
			TurnTowards(Target->GetActorLocation(), DeltaSeconds);
		}
		if (!bAttackDone && StateTime >= Data->VineShotAt)
		{
			bAttackDone = true;
			if (Target != nullptr && GetDistanceTo2D(Target) <= Data->VineRange.Y * 1.1f)
			{
				ShootVines(Target);
			}
		}
		if (StateTime >= StateDuration)
		{
			VineCooldown = RandomInRange(Data->VineInterval);
			// The prey is held: now the pack comes in
			PounceCooldown = FMath::Min(PounceCooldown, 0.2f);
			EnterState(EVaelLynxState::Hunt);
		}
		break;

	case EVaelLynxState::Swipe:
		if (Target != nullptr && StateTime < Data->SwipeHitAt)
		{
			TurnTowards(Target->GetActorLocation(), DeltaSeconds);
			// Motion warping (2026-12-11): it steps into the blow so the paw lands where the prey stands, closing what
			// is left of the gap by the moment of the hit (at most one swipe range)
			const float Gap = GetDistanceTo2D(Target) - Data->SwipeRange * 0.6f;
			const float Left = FMath::Max(Data->SwipeHitAt - StateTime, 0.05f);
			if (Gap > 0.0f)
			{
				MoveInDirection((Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(), FMath::Min(Gap / Left, Data->SwipeRange * 2.5f));
			}
		}
		if (!bAttackDone && StateTime >= Data->SwipeHitAt)
		{
			bAttackDone = true;
			StrikeWithPaw(Target);
		}
		if (StateTime >= StateDuration)
		{
			SwipeCooldown = RandomInRange(Data->SwipeInterval);
			EnterState(EVaelLynxState::Retreat);
		}
		break;

	default:
		break;
	}
}

void AVaelRudelfuehrer::RallyPack()
{
	const UVaelRudelfuehrerData* Data = GetData<UVaelRudelfuehrerData>();
	int32 Rallied = 0;
	for (TActorIterator<AVaelRankenluchs> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->IsDead() && GetDistanceTo2D(*It) <= Data->PackRange)
		{
			It->Rally(Data->RallyTime, Data->RallySpeedFactor);
			++Rallied;
		}
	}
	Rally(Data->RallyTime, Data->RallySpeedFactor);
	UE_LOG(LogVael, Verbose, TEXT("'%s' roars: rallies %d of its pack"), *GetName(), Rallied);
}

void AVaelRudelfuehrer::ShootVines(AActor* Target)
{
	const UVaelRudelfuehrerData* Data = GetData<UVaelRudelfuehrerData>();
	HitPlayer(Target, Data->VineDamage, EVaelElement::Earth);
	if (AVaelCharacter* Player = Cast<AVaelCharacter>(Target))
	{
		// Held to the ground: no step until the vines let go
		Player->SetBurden(0.0f, Data->VineRootTime);
	}

	DropVines();
	VineTarget = Target;
	VineStartTime = GetWorld()->GetTimeSeconds();
	VineEndTime = VineStartTime + Data->VineRootTime;
	DrawVines(Target);
	UE_LOG(LogVael, Verbose, TEXT("'%s' shoots its vines at '%s': held %.1f s"), *GetName(), *Target->GetName(), Data->VineRootTime);
}

void AVaelRudelfuehrer::DrawVines(AActor* Held)
{
	if (VinePieces.Num() < VineStrands * VineSegments + VineRingSegments)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const float Age = Now - VineStartTime;
	// Shoot out of the mane, hold, and wither back in the last moments
	const float Reach = FMath::Clamp(Age / VineGrowTime, 0.0f, 1.0f);
	const float Wither = FMath::Clamp((VineEndTime - Now) / VineWitherTime, 0.0f, 1.0f);

	float HalfHeight = 90.0f;
	if (const ACharacter* Character = Cast<ACharacter>(Held))
	{
		HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}
	const FVector Feet = Held->GetActorLocation() - FVector(0.0f, 0.0f, HalfHeight);
	const FVector To = Feet + FVector(0.0f, 0.0f, HalfHeight * 0.5f);

	// The neck: its place, the body's right side, up
	const FTransform Neck = GetMesh()->GetSocketTransform(VineBone);
	const float Scale = GetMesh()->GetComponentScale().X;
	const FVector Right = GetActorRightVector();
	const FVector Up = FVector::UpVector;

	// One piece along the curve from S0 to S1, its thickness from the mane to the prey
	auto Lay = [this, Wither](int32 Index, const TFunctionRef<FVector(float)>& Curve, float S0, float S1, float Thick0, float Thick1)
	{
		USplineMeshComponent* Piece = VinePieces[Index];
		if (S1 - S0 < 0.002f || Wither <= 0.0f)
		{
			Piece->SetVisibility(false);
			return;
		}
		const float Step = (S1 - S0) * 0.25f;
		const FVector A = Curve(S0);
		const FVector B = Curve(S1);
		const FVector TangentA = (Curve(S0 + Step) - Curve(S0 - Step)) * 2.0f;
		const FVector TangentB = (Curve(S1 + Step) - Curve(S1 - Step)) * 2.0f;
		Piece->SetStartAndEnd(A, TangentA, B, TangentB, false);
		Piece->SetStartScale(FVector2D(Thick0 * Wither), false);
		Piece->SetEndScale(FVector2D(Thick1 * Wither), false);
		Piece->SetStartRoll(S0 * 9.0f, false);
		Piece->SetEndRoll(S1 * 9.0f, true);
		Piece->SetVisibility(true);
	};

	// Each strand leaves its place in the mane outwards and forwards, bows out, sags and reaches the prey
	for (int32 Strand = 0; Strand < VineStrands; ++Strand)
	{
		const FVector Root = Neck.GetLocation() + (Right * VineRoots[Strand].X + Up * VineRoots[Strand].Y) * Scale;
		const FVector Out = (Right * VineRoots[Strand].X + Up * VineRoots[Strand].Y).GetSafeNormal();
		const FVector Along = To - Root;
		const float Length = Along.Size();
		const float Sway = FMath::Sin(Now * 3.0f + Strand * 2.1f) * 0.03f;
		auto Curve = [&](float S)
		{
			S = FMath::Clamp(S, 0.0f, 1.0f);
			const float Arc = FMath::Sin(S * UE_PI);
			return Root + Along * S + Out * Length * (VineBow + Sway) * Arc * (1.0f - S * 0.6f)
				- Up * Length * VineSag * Arc * S;
		};
		for (int32 Segment = 0; Segment < VineSegments; ++Segment)
		{
			const float S0 = static_cast<float>(Segment) / VineSegments;
			const float S1 = FMath::Min(static_cast<float>(Segment + 1) / VineSegments, Reach);
			Lay(Strand * VineSegments + Segment, Curve, S0, FMath::Max(S1, S0),
				FMath::Lerp(VineRootScale, VineTipScale, S0), FMath::Lerp(VineRootScale, VineTipScale, S1));
		}
	}

	// Once they arrive they wind up round its legs in two turns
	const float Coil = FMath::Clamp((Age - VineGrowTime) / VineCoilTime, 0.0f, 1.0f);
	auto Ring = [&](float S)
	{
		const float Angle = S * 2.0f * UE_TWO_PI + Now * 0.8f;
		return Feet + FVector(FMath::Cos(Angle) * VineRingRadius, FMath::Sin(Angle) * VineRingRadius, 6.0f + S * HalfHeight * 0.9f);
	};
	for (int32 Segment = 0; Segment < VineRingSegments; ++Segment)
	{
		const float S0 = static_cast<float>(Segment) / VineRingSegments;
		const float S1 = FMath::Min(static_cast<float>(Segment + 1) / VineRingSegments, Coil);
		Lay(VineStrands * VineSegments + Segment, Ring, S0, FMath::Max(S1, S0), VineTipScale * 0.8f, VineTipScale * 0.65f);
	}
}

void AVaelRudelfuehrer::DropVines()
{
	VineTarget = nullptr;
	VineEndTime = -1.0f;
	for (USplineMeshComponent* Piece : VinePieces)
	{
		if (Piece != nullptr)
		{
			Piece->SetVisibility(false);
		}
	}
}

void AVaelRudelfuehrer::StrikeWithPaw(AActor* Target)
{
	const UVaelRudelfuehrerData* Data = GetData<UVaelRudelfuehrerData>();
	if (Target == nullptr)
	{
		return;
	}
	const FVector To = Target->GetActorLocation() - GetActorLocation();
	const float Reach = Data->SwipeRange + GetCapsuleComponent()->GetScaledCapsuleRadius() * 0.3f;
	const bool bInFront = FVector::DotProduct(To.GetSafeNormal2D(), GetActorForwardVector().GetSafeNormal2D()) >= FMath::Cos(FMath::DegreesToRadians(SwipeHalfAngle));
	if (To.Size2D() > Reach || !bInFront)
	{
		return;
	}
	if (HitPlayer(Target, Data->SwipeDamage, EVaelElement::Earth))
	{
		if (AVaelCharacterBase* Hit = Cast<AVaelCharacterBase>(Target))
		{
			Hit->ApplyKnockback((To.GetSafeNormal2D() + FVector(0.0f, 0.0f, 0.35f)).GetSafeNormal(), Data->SwipeKnockback);
		}
	}
}

void AVaelRudelfuehrer::Die()
{
	DropVines();
	Super::Die();
}
