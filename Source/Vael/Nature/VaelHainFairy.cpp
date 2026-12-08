// Copyright Epic Games, Inc. All Rights Reserved.

#include "Nature/VaelHainFairy.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"
#include "World/VaelRefugiumClutch.h"

namespace
{
	/** The fairy meshes look along +Y, an actor along +X */
	constexpr float HainMeshYaw = -90.0f;

	constexpr int32 HainCustomFloats = 5;

	/** Drops in the stream of the pouring Schleierfee */
	constexpr int32 HainDropCount = 14;

	/** Closer than this a flying fairy has arrived, in cm */
	constexpr float HainArriveDistance = 12.0f;

	/** Wing beat of the small fairies, radians (positive = forward): middle, swing, lag of the lower wings */
	constexpr float HainBeatMiddle = -0.25f;
	constexpr float HainBeatSwing = 0.6f;
	constexpr float HainLowerWingLag = 0.9f;
	constexpr float HainLegTrailFlight = 0.9f;
	constexpr float HainLegTrailHover = 0.15f;
	constexpr float HainLegSwing = 0.12f;

	/** How long each gesture runs, in seconds */
	float HainGestureLength(EVaelFairyGesture Gesture)
	{
		switch (Gesture)
		{
		case EVaelFairyGesture::EyeSpots: return 3.6f;
		case EVaelFairyGesture::LeafHide: return 4.5f;
		case EVaelFairyGesture::Shiver: return 3.2f;
		case EVaelFairyGesture::VeilGlow: return 6.0f;
		case EVaelFairyGesture::ElderSpread: return 7.0f;
		default: return 0.0f;
		}
	}

	/** 0 → 1 → 0 over [0, 1] with soft ramps of the given share at both ends */
	float HainPlateau(float T, float RampIn, float RampOut)
	{
		const float In = FMath::SmoothStep(0.0f, RampIn, T);
		const float Out = 1.0f - FMath::SmoothStep(1.0f - RampOut, 1.0f, T);
		return FMath::Min(In, Out);
	}
}

namespace VaelHainFairy
{
	APawn* FindNearestPlayer(const UWorld* World, const FVector& Place, float& OutDistance)
	{
		APawn* Nearest = nullptr;
		OutDistance = TNumericLimits<float>::Max();
		if (World == nullptr)
		{
			return nullptr;
		}
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr;
			if (Pawn == nullptr)
			{
				continue;
			}
			const float Distance = FVector::Dist(Pawn->GetActorLocation(), Place);
			if (Distance < OutDistance)
			{
				OutDistance = Distance;
				Nearest = Pawn;
			}
		}
		return Nearest;
	}

	bool IsStageReached(const UObject* WorldContext, FName Refugium, int32 Stage)
	{
		return Stage <= 1 || AVaelRefugiumClutch::GetReachedStage(WorldContext, Refugium) >= Stage;
	}
}

// ---------------------------------------------------------------- Flock

AVaelFairyFlock::AVaelFairyFlock()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.0f;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Fairies = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Fairies"));
	Fairies->SetupAttachment(Root);
	Fairies->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fairies->SetGenerateOverlapEvents(false);
	Fairies->NumCustomDataFloats = HainCustomFloats;
	Fairies->SetCastShadow(false);
}

void AVaelFairyFlock::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	BuildFlock();
}

void AVaelFairyFlock::BeginPlay()
{
	Super::BeginPlay();
	// The flock is not saved with the level
	BuildFlock();
	Random.Initialize(GetTypeHash(GetActorLocation().ToString()) ^ 0x5f3a);

	for (UPointLightComponent* Old : Lights)
	{
		if (Old != nullptr)
		{
			Old->DestroyComponent();
		}
	}
	Lights.Reset();
	for (int32 Index = 0; LightIntensity > 0.0f && Index < FMath::Min(MaxLights, Count); ++Index)
	{
		UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
		Lamp->SetupAttachment(Root);
		Lamp->SetIntensityUnits(ELightUnits::Candelas);
		Lamp->SetIntensity(LightIntensity);
		Lamp->SetLightColor(LightColor);
		Lamp->SetAttenuationRadius(420.0f);
		Lamp->SetCastShadows(false);
		Lamp->RegisterComponent();
		Lights.Add(Lamp);
	}
}

VaelFairyFlight::FSettings AVaelFairyFlock::GetFlight() const
{
	VaelFairyFlight::FSettings Settings;
	Settings.FlySpeed = FlySpeed;
	Settings.BeatRate = BeatRate;
	Settings.Scale = 1.0f;
	return Settings;
}

FVector AVaelFairyFlock::PickPlace(FRandomStream& Stream, const FVector& Around, float Reach) const
{
	const float Angle = Stream.FRandRange(0.0f, UE_TWO_PI);
	const float Distance = FMath::Sqrt(Stream.FRand()) * Reach;
	FVector Place = Around + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0f);
	Place.Z = Stream.FRandRange(Heights.X, Heights.Y);
	return Place;
}

void AVaelFairyFlock::BuildFlock()
{
	Fairies->ClearInstances();
	Fairies->SetHasPerInstancePrevTransforms(true);
	Fairies->SetStaticMesh(FairyMesh);
	if (FairyMaterial != nullptr)
	{
		Fairies->SetMaterial(0, FairyMaterial);
	}
	Flock.Reset();
	if (FairyMesh == nullptr)
	{
		return;
	}
	FRandomStream Stream(GetTypeHash(GetActorLocation().ToString()));
	SwarmMiddle = PickPlace(Stream, FVector::ZeroVector, Radius * 0.5f);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FFairy& Fairy = Flock.AddDefaulted_GetRef();
		Fairy.Target = bSwarm ? SwarmMiddle + Stream.GetUnitVector() * SwarmSpread : PickPlace(Stream, FVector::ZeroVector, Radius);
		Fairy.Location = Fairy.Target;
		Fairy.Yaw = Stream.FRandRange(-180.0f, 180.0f);
		Fairy.Seconds = Stream.FRandRange(HoverTime.X, HoverTime.Y);
		Fairy.Seed = Stream.FRandRange(0.0f, UE_TWO_PI);
		Fairy.BeatPhase = Fairy.Seed;
		Fairies->AddInstance(FTransform::Identity);
		ShowFairy(Index, Index == Count - 1);
	}
}

void AVaelFairyFlock::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Flock.Num() == 0)
	{
		return;
	}
	float Distance = 0.0f;
	const APawn* Player = VaelHainFairy::FindNearestPlayer(GetWorld(), GetActorLocation(), Distance);
	const bool bAwake = Player != nullptr && Distance < AwakeRange;
	SetActorTickInterval(bAwake ? 0.0f : 1.0f);
	if (!bAwake)
	{
		return;
	}
	Clock += DeltaSeconds;
	const FTransform& Frame = GetActorTransform();
	const FVector PlayerLocal = Player != nullptr ? Frame.InverseTransformPosition(Player->GetActorLocation()) : FVector::ZeroVector;
	const bool bWatch = Player != nullptr && Distance < WatchRange;

	if (bSwarm)
	{
		SwarmSeconds -= DeltaSeconds;
		if (SwarmSeconds <= 0.0f)
		{
			SwarmMiddle = PickPlace(Random, FVector::ZeroVector, Radius);
			SwarmSeconds = Random.FRandRange(HoverTime.X, HoverTime.Y) * 2.0f;
		}
	}
	const VaelFairyFlight::FSettings Settings = GetFlight();
	for (int32 Index = 0; Index < Flock.Num(); ++Index)
	{
		FFairy& Fairy = Flock[Index];
		Fairy.Seconds -= DeltaSeconds;
		if (Fairy.Seconds <= 0.0f)
		{
			Fairy.Target = bSwarm ? SwarmMiddle + Random.GetUnitVector() * Random.FRandRange(0.3f, 1.0f) * SwarmSpread
				: PickPlace(Random, FVector::ZeroVector, Radius);
			Fairy.Seconds = bSwarm ? Random.FRandRange(0.4f, 1.6f) : Random.FRandRange(HoverTime.X, HoverTime.Y);
		}
		const bool bThere = FVector::Dist(Fairy.Location, Fairy.Target) < HainArriveDistance;
		const FVector Goal = Fairy.Target + (bThere ? VaelFairyFlight::Drift(Fairy, Clock) : FVector::ZeroVector);
		const FVector Look = bWatch ? PlayerLocal - Fairy.Location : FRotator(0.0f, Fairy.Yaw, 0.0f).Vector();
		VaelFairyFlight::Steer(Fairy, Goal, Look, DeltaSeconds, Settings);
		ShowFairy(Index, Index == Flock.Num() - 1);
	}
}

void AVaelFairyFlock::ShowFairy(int32 Index, bool bLast)
{
	const FFairy& Fairy = Flock[Index];
	// The Laternenfee rocks her lantern: a small sway all the time, now and then a wide swing
	float Sway = 0.0f;
	if (LanternSwing > 0.0f)
	{
		const float Wide = FMath::Pow(FMath::Max(FMath::Sin(Clock * 0.45f + Fairy.Seed), 0.0f), 4.0f);
		Sway = LanternSwing * (0.25f + 0.75f * Wide) * FMath::Sin(Clock * 2.6f + Fairy.Seed * 1.7f);
	}
	const FRotator Pose(Fairy.Pitch, Fairy.Yaw, Fairy.Roll + Sway);
	const FQuat Turn = Pose.Quaternion() * FRotator(0.0f, HainMeshYaw, 0.0f).Quaternion();
	const FVector Middle(0.0f, 0.0f, BodyHeight);
	const FVector Place = Fairy.Location + Middle - Turn.RotateVector(Middle);
	const FTransform Now(Turn, Place);
	FTransform Before;
	Fairies->GetInstanceTransform(Index, Before);
	Fairies->BatchUpdateInstancesTransforms(Index, { Now }, { Before }, false, false, false);

	const float SpeedShare = FMath::Min(Fairy.Velocity.Size() / FMath::Max(FlySpeed, 1.0f), 1.0f);
	const float Swing = FMath::Sin(Clock * 2.2f + Fairy.Seed);
	Fairies->SetCustomDataValue(Index, 0, HainBeatMiddle + HainBeatSwing * FMath::Sin(Fairy.BeatPhase), false);
	Fairies->SetCustomDataValue(Index, 1, HainBeatMiddle + HainBeatSwing * FMath::Sin(Fairy.BeatPhase - HainLowerWingLag), false);
	Fairies->SetCustomDataValue(Index, 2, FMath::Lerp(HainLegTrailHover, HainLegTrailFlight, SpeedShare), false);
	Fairies->SetCustomDataValue(Index, 3, HainLegSwing * Swing, false);
	Fairies->SetCustomDataValue(Index, 4, Glow * (0.85f + 0.15f * FMath::Sin(Clock * 3.1f + Fairy.Seed)), bLast);

	if (Lights.IsValidIndex(Index) && Lights[Index] != nullptr)
	{
		Lights[Index]->SetRelativeLocation(Now.TransformPosition(LightOffset));
	}
}

// ---------------------------------------------------------------- One fairy with a gesture

AVaelHainFairy::AVaelHainFairy()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Body = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->NumCustomDataFloats = HainCustomFloats;

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Root);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(0.0f);
	Light->SetAttenuationRadius(500.0f);
	Light->SetCastShadows(false);

	Drops = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Drops"));
	Drops->SetupAttachment(Root);
	Drops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Drops->SetGenerateOverlapEvents(false);
	Drops->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DropShape(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (DropShape.Succeeded())
	{
		Drops->SetStaticMesh(DropShape.Object);
	}
}

void AVaelHainFairy::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	BuildFairy();
}

void AVaelHainFairy::BuildFairy()
{
	Body->ClearInstances();
	Body->SetHasPerInstancePrevTransforms(true);
	Body->SetStaticMesh(FairyMesh);
	if (FairyMaterial != nullptr)
	{
		Body->SetMaterial(0, FairyMaterial);
	}
	Light->SetLightColor(LightColor);
	Light->SetRelativeLocation(FVector(0.0f, 0.0f, HoverHeight + BodyHeight * 1.3f));
	Light->SetIntensity(0.0f);
	Light->SetVisibility(LightIntensity > 0.0f);
	Drops->ClearInstances();
	if (FairyMesh == nullptr)
	{
		return;
	}
	Body->AddInstance(FTransform::Identity);
	if (DropMaterial != nullptr)
	{
		Drops->SetMaterial(0, DropMaterial);
		for (int32 Index = 0; Index < HainDropCount; ++Index)
		{
			Drops->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector));
		}
	}
	Show(IdlePose());
}

void AVaelHainFairy::ShowDrops(float Share)
{
	const int32 Count = Drops->GetInstanceCount();
	if (Count == 0)
	{
		return;
	}
	// from her hands, a little in front of her, down to the bed: a thin stream of glowing drops
	const FVector Front = FRotator(0.0f, Yaw, 0.0f).Vector();
	const FVector Hands = Front * BodyHeight * 0.75f + FVector(0.0f, 0.0f, HoverHeight + BodyHeight * 0.9f);
	const float Fall = Hands.Z;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Phase = FMath::Frac(Clock * 1.4f + float(Index) / Count + 0.13f * FMath::Sin(Index * 2.3f));
		const FVector Place = Hands + Front * (Phase * 18.0f) - FVector(0.0f, 0.0f, Fall * Phase * Phase);
		const float Size = Share > 0.01f ? 0.035f * Share * (1.0f - 0.4f * Phase) : 0.0f;
		Drops->UpdateInstanceTransform(Index, FTransform(FQuat::Identity, Place, FVector(Size, Size, Size * 1.7f)), false,
			Index == Count - 1, true);
	}
}

void AVaelHainFairy::BeginPlay()
{
	Super::BeginPlay();
	BuildFairy();
	Seed = FMath::FRandRange(0.0f, UE_TWO_PI);
	NextOwnGesture = FMath::FRandRange(3.0f, OwnGestureEvery.X);
	RefreshStage();
}

void AVaelHainFairy::RefreshStage()
{
	bShown = VaelHainFairy::IsStageReached(this, Refugium, RequiredStage);
	SetActorHiddenInGame(!bShown);
	Light->SetVisibility(bShown && LightIntensity > 0.0f);
}

void AVaelHainFairy::StartGesture()
{
	if (Gesture != EVaelFairyGesture::None)
	{
		GestureTime = 0.0f;
		Cooldown = GestureCooldown;
	}
}

float AVaelHainFairy::GetGestureSeconds() const
{
	return HainGestureLength(Gesture);
}

void AVaelHainFairy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Body->GetInstanceCount() == 0)
	{
		return;
	}
	// The Hainälteste appears as soon as the refugium reaches her stage
	if (!bShown)
	{
		SetActorTickInterval(1.0f);
		RefreshStage();
		return;
	}
	float Distance = 0.0f;
	const APawn* Player = VaelHainFairy::FindNearestPlayer(GetWorld(), GetActorLocation(), Distance);
	const bool bAwake = Player != nullptr && Distance < 4000.0f;
	SetActorTickInterval(bAwake ? 0.0f : 1.0f);
	if (!bAwake && GestureTime < 0.0f)
	{
		return;
	}
	Clock += DeltaSeconds;
	Cooldown -= DeltaSeconds;
	NextOwnGesture -= DeltaSeconds;
	if (GestureTime < 0.0f && Cooldown <= 0.0f && (Distance < GestureRange || NextOwnGesture <= 0.0f))
	{
		StartGesture();
		NextOwnGesture = FMath::FRandRange(OwnGestureEvery.X, OwnGestureEvery.Y);
	}

	// Turns slowly towards a player who comes close, back to her place when they leave
	float WantedYaw = 0.0f;
	if (Player != nullptr && Distance < WatchRange)
	{
		const FVector ToPlayer = GetActorTransform().InverseTransformVector(Player->GetActorLocation() - GetActorLocation());
		WantedYaw = FMath::Clamp(ToPlayer.Rotation().Yaw, -70.0f, 70.0f);
	}
	Yaw = FMath::FInterpTo(Yaw, WantedYaw, DeltaSeconds, 1.5f);

	FPose Pose = IdlePose();
	float Pouring = 0.0f;
	if (GestureTime >= 0.0f)
	{
		const float Length = HainGestureLength(Gesture);
		GestureTime += DeltaSeconds;
		if (GestureTime >= Length)
		{
			GestureTime = -1.0f;
		}
		else
		{
			const float T = GestureTime / Length;
			Pose = GesturePose(T);
			// the Schleierfee waters the bed before her while she bends forward (same timing as her pose)
			if (Gesture == EVaelFairyGesture::VeilGlow)
			{
				Pouring = HainPlateau(FMath::Clamp((T - 0.45f) / 0.4f, 0.0f, 1.0f), 0.2f, 0.25f);
			}
		}
	}
	Show(Pose);
	ShowDrops(Pouring);
}

AVaelHainFairy::FPose AVaelHainFairy::IdlePose() const
{
	FPose Pose;
	const float Breath = FMath::Sin(Clock * 1.3f + Seed);
	switch (Gesture)
	{
	case EVaelFairyGesture::EyeSpots:
		// rests with the wings folded up behind her back, they tremble a little
		Pose.Upper = -1.15f + 0.04f * FMath::Sin(Clock * 9.0f + Seed);
		Pose.Lower = -1.05f + 0.04f * FMath::Sin(Clock * 9.0f + Seed - 0.7f);
		break;
	case EVaelFairyGesture::VeilGlow:
		// floats, the veil waves slowly
		Pose.Upper = -0.1f + 0.18f * FMath::Sin(Clock * 1.1f + Seed);
		Pose.Lower = -0.1f + 0.18f * FMath::Sin(Clock * 1.1f + Seed - 0.9f);
		Pose.Lift = 0.04f * Breath;
		Pose.Legs = 0.25f;
		Pose.Glow = 0.25f;
		break;
	case EVaelFairyGesture::ElderSpread:
		Pose.Upper = -0.35f + 0.05f * Breath;
		Pose.Lower = -0.3f + 0.05f * Breath;
		break;
	default:
		// slow fanning, like a butterfly sunning herself
		Pose.Upper = -0.3f + 0.16f * FMath::Sin(Clock * 1.6f + Seed);
		Pose.Lower = -0.3f + 0.16f * FMath::Sin(Clock * 1.6f + Seed - 0.6f);
		break;
	}
	Pose.Pitch = 1.5f * Breath;
	return Pose;
}

AVaelHainFairy::FPose AVaelHainFairy::GesturePose(float T) const
{
	FPose Pose = IdlePose();
	const float Seconds = T * HainGestureLength(Gesture);
	switch (Gesture)
	{
	case EVaelFairyGesture::EyeSpots:
	{
		// snap open within a fifth of a second, two hard flutters, hold the eye spots up, close slowly
		const float Open = FMath::Min(FMath::SmoothStep(0.0f, 0.06f, T), 1.0f - FMath::SmoothStep(0.72f, 1.0f, T));
		const float Flutter = Seconds < 0.9f ? 0.22f * FMath::Sin(Seconds * 22.0f) * FMath::SmoothStep(0.05f, 0.15f, T) : 0.0f;
		Pose.Upper = FMath::Lerp(Pose.Upper, 0.08f + Flutter, Open);
		Pose.Lower = FMath::Lerp(Pose.Lower, 0.05f + Flutter, Open);
		Pose.Pitch = -6.0f * Open;
		Pose.Lift = 0.02f * Open;
		break;
	}
	case EVaelFairyGesture::LeafHide:
	{
		const float Fold = HainPlateau(T, 0.18f, 0.2f);
		Pose.Upper = FMath::Lerp(Pose.Upper, 1.15f, Fold);
		Pose.Lower = FMath::Lerp(Pose.Lower, 1.05f, Fold);
		Pose.Pitch = 14.0f * Fold;
		Pose.Lift = -0.06f * Fold;
		break;
	}
	case EVaelFairyGesture::Shiver:
	{
		if (T < 0.45f)
		{
			// warming up: a fast small shiver, growing
			const float Shake = 0.1f * FMath::SmoothStep(0.0f, 0.2f, T) * FMath::Sin(Seconds * 95.0f);
			Pose.Upper = -0.45f + Shake;
			Pose.Lower = -0.45f + Shake;
		}
		else
		{
			// three strong beats and a hop
			const float Beat = (T - 0.45f) / 0.55f;
			const float Strong = FMath::Sin(Beat * 3.0f * UE_TWO_PI);
			Pose.Upper = -0.2f + 0.75f * Strong * (1.0f - Beat);
			Pose.Lower = -0.2f + 0.75f * FMath::Sin(Beat * 3.0f * UE_TWO_PI - 0.8f) * (1.0f - Beat);
			Pose.Lift = 0.35f * FMath::Sin(Beat * UE_PI);
			Pose.Legs = 0.5f * FMath::Sin(Beat * UE_PI);
		}
		break;
	}
	case EVaelFairyGesture::VeilGlow:
	{
		const float Rise = HainPlateau(T, 0.25f, 0.25f);
		const float Pour = HainPlateau(FMath::Clamp((T - 0.45f) / 0.4f, 0.0f, 1.0f), 0.3f, 0.3f);
		Pose.Upper = FMath::Lerp(Pose.Upper, 0.35f + 0.1f * FMath::Sin(Seconds * 2.0f), Rise);
		Pose.Lower = FMath::Lerp(Pose.Lower, 0.3f + 0.1f * FMath::Sin(Seconds * 2.0f - 0.8f), Rise);
		Pose.Lift += 0.12f * Rise;
		Pose.Pitch = 16.0f * Pour;
		Pose.Glow = FMath::Lerp(Pose.Glow, 1.0f, Rise);
		break;
	}
	case EVaelFairyGesture::ElderSpread:
	{
		const float Spread = HainPlateau(T, 0.35f, 0.3f);
		const float Bow = HainPlateau(FMath::Clamp((T - 0.4f) / 0.35f, 0.0f, 1.0f), 0.35f, 0.35f);
		Pose.Upper = FMath::Lerp(Pose.Upper, 0.4f, Spread);
		Pose.Lower = FMath::Lerp(Pose.Lower, 0.3f, Spread);
		Pose.Lift = 0.04f * Spread;
		Pose.Pitch = 10.0f * Bow;
		Pose.Glow = 0.35f * Spread;
		break;
	}
	default:
		break;
	}
	return Pose;
}

void AVaelHainFairy::Show(const FPose& Pose)
{
	const FQuat Turn = FRotator(Pose.Pitch, Yaw, 0.0f).Quaternion() * FRotator(0.0f, HainMeshYaw, 0.0f).Quaternion();
	const FVector Middle(0.0f, 0.0f, BodyHeight);
	const FVector Feet(0.0f, 0.0f, HoverHeight + Pose.Lift * BodyHeight * 2.0f);
	const FVector Place = Feet + Middle - Turn.RotateVector(Middle);
	FTransform Before;
	Body->GetInstanceTransform(0, Before);
	Body->BatchUpdateInstancesTransforms(0, { FTransform(Turn, Place) }, { Before }, false, false, false);
	Body->SetCustomDataValue(0, 0, Pose.Upper, false);
	Body->SetCustomDataValue(0, 1, Pose.Lower, false);
	Body->SetCustomDataValue(0, 2, Pose.Legs, false);
	Body->SetCustomDataValue(0, 3, 0.0f, false);
	Body->SetCustomDataValue(0, 4, Pose.Glow, true);
	if (LightIntensity > 0.0f)
	{
		Light->SetIntensity(LightIntensity * Pose.Glow);
	}
}
