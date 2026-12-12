// Copyright Epic Games, Inc. All Rights Reserved.

#include "Engineer/VaelFeatherStorm.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engineer/VaelEngineerComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/VaelCharacter.h"
#include "UObject/ConstructorHelpers.h"
#include "Vael.h"

namespace
{
	/** Seconds the mantle takes to close and to burst open, and how long the shed feathers stay */
	constexpr float WrapSeconds = 0.5f;
	constexpr float OpenSeconds = 0.32f;
	constexpr float ShedSeconds = 1.9f;
	/** From this share on the cocoon hides him: his armour goes (and comes back when it opens) */
	constexpr float CoverAt = 0.62f;
	/** Widest radius of the cocoon (cm), rows of feathers, feathers in a row, feathers of the pale collar */
	constexpr float CocoonRadius = 25.0f;
	constexpr int32 MantleRows = 17;
	constexpr int32 MantlePerRow = 15;
	constexpr int32 CollarFeathers = 30;
	constexpr int32 LooseCount = 42;
	constexpr int32 ShedCount = 34;
	/** Radius of the funnel mesh at its top; the first funnel of the tornado's wall */
	constexpr float FunnelTop = 50.0f;
	constexpr int32 WallFunnel = 6;

	/** Shape of the cocoon, foot to neck, share of its widest radius (as SM_AJ2_Huelle) */
	float CocoonShape(float T)
	{
		static const FVector2D Points[] = { FVector2D(0.0, 0.1), FVector2D(0.04, 0.38), FVector2D(0.2, 0.62), FVector2D(0.45, 0.84),
			FVector2D(0.72, 1.0), FVector2D(0.86, 0.93), FVector2D(0.95, 0.6), FVector2D(1.0, 0.42) };
		for (int32 Index = 1; Index < UE_ARRAY_COUNT(Points); ++Index)
		{
			if (T <= Points[Index].X)
			{
				const double Share = (T - Points[Index - 1].X) / (Points[Index].X - Points[Index - 1].X);
				return static_cast<float>(FMath::Lerp(Points[Index - 1].Y, Points[Index].Y, FMath::Clamp(Share, 0.0, 1.0)));
			}
		}
		return 0.42f;
	}

	/** Shape of a funnel, foot to top, share of its top radius (as SM_AJ2_Wirbel) */
	float FunnelShape(float T)
	{
		return 0.30f + 0.16f * T + 0.54f * FMath::Pow(T, 1.9f);
	}
}

AVaelFeatherStorm::AVaelFeatherStorm()
{
	PrimaryActorTick.bCanEverTick = true;
	// after his own movement and pose, so the cocoon never lags behind him
	PrimaryActorTick.TickGroup = TG_PostPhysics;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Feather(TEXT("/Game/Vael/Characters/Ingenieur/Aschenjaeger/Federsturm/SM_AJ2_Feder.SM_AJ2_Feder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cocoon(TEXT("/Game/Vael/Characters/Ingenieur/Aschenjaeger/Federsturm/SM_AJ2_Huelle.SM_AJ2_Huelle"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Funnel(TEXT("/Game/Vael/Characters/Ingenieur/Aschenjaeger/Federsturm/SM_AJ2_Wirbel.SM_AJ2_Wirbel"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sickle(TEXT("/Game/Vael/Characters/Ingenieur/Werkstuecke/SM_Ing_Doppelsichel_Tripo.SM_Ing_Doppelsichel_Tripo"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	const auto Setup = [this](UStaticMeshComponent* Part, UStaticMesh* Mesh, bool bShadow)
	{
		Part->SetupAttachment(Root);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetReceivesDecals(false);
		Part->SetCastShadow(bShadow);
	};
	Core = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Core"));
	Setup(Core, Cocoon.Object, true);
	Mantle = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Mantle"));
	Setup(Mantle, Feather.Object, true);
	Mantle->NumCustomDataFloats = 3;
	Loose = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Loose"));
	Setup(Loose, Feather.Object, true);
	Loose->NumCustomDataFloats = 3;
	for (int32 Index = 0; Index < WallFunnel + 2; ++Index)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Funnel%d"), Index));
		Setup(Part, Funnel.Object, false);
		Part->SetVisibility(false);
		Funnels.Add(Part);
	}
	for (int32 Index = 0; Index < 2; ++Index)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Blade%d"), Index));
		Setup(Part, Sickle.Object, true);
		Blades.Add(Part);
	}
}

AVaelFeatherStorm* AVaelFeatherStorm::Begin(UVaelEngineerComponent* InEngineer)
{
	AVaelCharacter* Dancer = InEngineer != nullptr ? Cast<AVaelCharacter>(InEngineer->GetOwner()) : nullptr;
	if (Dancer == nullptr || Dancer->GetWorld() == nullptr)
	{
		return nullptr;
	}
	const FTransform At(Dancer->GetActorRotation(), Dancer->GetActorLocation() - FVector(0.0f, 0.0f, Dancer->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
	AVaelFeatherStorm* Storm = Dancer->GetWorld()->SpawnActorDeferred<AVaelFeatherStorm>(StaticClass(), At, Dancer, Dancer, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Storm != nullptr)
	{
		Storm->Engineer = InEngineer;
		Storm->Player = Dancer;
		Storm->FinishSpawning(At);
	}
	return Storm;
}

void AVaelFeatherStorm::BeginPlay()
{
	Super::BeginPlay();

	if (AVaelCharacter* Dancer = Player.Get())
	{
		BodyBase = Dancer->GetMesh()->GetRelativeRotation();
		BodyPlace = Dancer->GetMesh()->GetRelativeLocation();
		bBodyTaken = true;
		AddTickPrerequisiteComponent(Dancer->GetMesh());
	}
	for (UStaticMeshComponent* Part : Funnels)
	{
		for (int32 Slot = 0; Slot < 2; ++Slot)
		{
			WindMaterials.Add(Slot < Part->GetNumMaterials() ? Part->CreateDynamicMaterialInstance(Slot) : nullptr);
		}
	}
	LayMantle();
	for (FVector& Foot : StormFoot)
	{
		Foot = GetActorLocation();
	}
}

void AVaelFeatherStorm::EndPlay(const EEndPlayReason::Type Reason)
{
	// whatever ends it, he stands there as before
	if (bBodyTaken)
	{
		if (UVaelEngineerComponent* Eng = Engineer.Get())
		{
			Eng->SetMantleClosed(false);
		}
		if (AVaelCharacter* Dancer = Player.Get())
		{
			Dancer->GetMesh()->SetRelativeLocationAndRotation(BodyPlace, BodyBase);
		}
		bBodyTaken = false;
	}
	Super::EndPlay(Reason);
}

void AVaelFeatherStorm::LayMantle()
{
	FRandomStream Random(1212);
	const auto Dye = [](UInstancedStaticMeshComponent* Feathers, int32 Index, float Red, float White, float Bright)
	{
		Feathers->SetCustomDataValue(Index, 0, Red);
		Feathers->SetCustomDataValue(Index, 1, White);
		Feathers->SetCustomDataValue(Index, 2, Bright);
	};
	const FTransform Nothing(FQuat::Identity, FVector::ZeroVector, FVector(0.001f));

	// shingled from the feet up, every row set off by half a feather; the lowest long and ragged
	for (int32 Row = 0; Row < MantleRows; ++Row)
	{
		const float Share = static_cast<float>(Row) / (MantleRows - 1);
		for (int32 Index = 0; Index < MantlePerRow; ++Index)
		{
			FMantleFeather Feather;
			Feather.Angle = 360.0f * (Index + 0.5f * (Row % 2)) / MantlePerRow + Random.FRandRange(-7.0f, 7.0f);
			Feather.Height = FMath::Lerp(0.20f, 0.95f, Share) + Random.FRandRange(-0.015f, 0.015f);
			Feather.Length = FMath::Lerp(50.0f, 34.0f, Share) * Random.FRandRange(0.85f, 1.2f);
			Feather.Tilt = Random.FRandRange(5.0f, 15.0f) + (Random.FRand() < 0.16f ? Random.FRandRange(8.0f, 20.0f) : 0.0f);
			Feather.Seed = Random.FRand();
			MantleFeathers.Add(Feather);
			Dye(Mantle, Mantle->AddInstance(Nothing), Random.FRand() < 0.42f ? Random.FRandRange(0.7f, 1.0f) : 0.0f, 0.0f, Random.FRandRange(0.7f, 1.25f));
		}
	}
	// the pale fur at his neck, standing up and out under the hood
	for (int32 Index = 0; Index < CollarFeathers; ++Index)
	{
		FMantleFeather Feather;
		Feather.Angle = 360.0f * Index / CollarFeathers + Random.FRandRange(-5.0f, 5.0f);
		Feather.Height = Index % 2 == 0 ? 0.94f : 0.90f;
		Feather.Length = Random.FRandRange(20.0f, 30.0f);
		Feather.Tilt = Index % 2 == 0 ? Random.FRandRange(112.0f, 130.0f) : Random.FRandRange(84.0f, 104.0f);
		Feather.Seed = Random.FRand();
		Feather.bCollar = true;
		MantleFeathers.Add(Feather);
		Dye(Mantle, Mantle->AddInstance(Nothing), 0.0f, Random.FRandRange(0.75f, 1.0f), Random.FRandRange(0.8f, 1.2f));
	}
	for (int32 Index = 0; Index < LooseCount + ShedCount; ++Index)
	{
		if (Index < LooseCount)
		{
			FLooseFeather Feather;
			Feather.Storm = Index % 3;
			Feather.Seed = Random.FRand();
			Feather.Phase = Random.FRand();
			Feather.Size = Random.FRandRange(0.26f, 0.46f);
			LooseFeathers.Add(Feather);
		}
		Dye(Loose, Loose->AddInstance(Nothing), Random.FRand() < 0.55f ? 1.0f : 0.0f, Random.FRand() < 0.08f ? 0.8f : 0.0f, Random.FRandRange(0.9f, 1.4f));
	}
}

void AVaelFeatherStorm::Drive(float InTurns, int32 InStacks, float InRing, bool bInTornado)
{
	Turns = InTurns;
	Pace = FMath::Clamp(InStacks / 8.0f, 0.0f, 1.0f);
	Ring = InRing;
	bTornado = bInTornado;
}

void AVaelFeatherStorm::Finish()
{
	if (bFinishing)
	{
		return;
	}
	bFinishing = true;
	bTornado = false;
	FinishAge = 0.0f;
	FinishFrom = SpinYaw;
	// he comes to rest facing ahead again, at least half a turn on
	FinishTo = FMath::CeilToFloat(SpinYaw / 360.0f + 0.5f) * 360.0f;
	if (Wrap > 0.4f)
	{
		Shed();
	}
}

void AVaelFeatherStorm::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AVaelCharacter* Dancer = Player.Get();
	if (Dancer == nullptr || !Engineer.IsValid())
	{
		Destroy();
		return;
	}
	Age += DeltaSeconds;
	if (bFinishing)
	{
		FinishAge += DeltaSeconds;
		Wrap = FMath::Max(Wrap - DeltaSeconds / OpenSeconds, 0.0f);
		if (FinishAge > ShedSeconds)
		{
			Destroy();
			return;
		}
	}
	else
	{
		Wrap = FMath::Min(Wrap + DeltaSeconds / WrapSeconds, 1.0f);
	}
	Gale = FMath::FInterpTo(Gale, bTornado ? 1.0f : 0.0f, DeltaSeconds, bFinishing ? 6.0f : 1.8f);
	SetActorLocationAndRotation(Dancer->GetActorLocation() - FVector(0.0f, 0.0f, Dancer->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), FRotator(0.0f, Dancer->GetActorRotation().Yaw, 0.0f));

	UpdateBody(DeltaSeconds);
	UpdateMantle();
	UpdateStorms(DeltaSeconds);
	UpdateLoose(DeltaSeconds);
}

void AVaelFeatherStorm::UpdateBody(float DeltaSeconds)
{
	if (!bBodyTaken)
	{
		return;
	}
	const AVaelCharacter* Dancer = Player.Get();
	USkeletalMeshComponent* Body = Dancer->GetMesh();
	Engineer->SetMantleClosed(Wrap >= CoverAt);

	// he leans into his way like a top, and staggers a little round his axis
	const FVector Way = GetActorRotation().UnrotateVector(Dancer->GetVelocity()) * FVector(1.0f, 1.0f, 0.0f);
	const FVector Wobble(FMath::Cos(Age * 4.1f), FMath::Sin(Age * 4.1f), 0.0f);
	Lean = FMath::VInterpTo(Lean, bFinishing ? FVector::ZeroVector : Way / 600.0f * 0.13f + Wobble * 0.03f, DeltaSeconds, 6.0f);

	if (bFinishing)
	{
		const float Alpha = FMath::Clamp(FinishAge / 0.45f, 0.0f, 1.0f);
		SpinYaw = FMath::InterpEaseOut(FinishFrom, FinishTo, Alpha, 2.0f);
		if (Alpha >= 1.0f)
		{
			// he is himself again; only the shed feathers still fall
			Engineer->SetMantleClosed(false);
			Body->SetRelativeLocationAndRotation(BodyPlace, BodyBase);
			bBodyTaken = false;
			return;
		}
	}
	else
	{
		SpinYaw = Turns * 360.0f;
	}
	const FQuat Tip = FQuat::FindBetweenNormals(FVector::UpVector, (FVector::UpVector + Lean).GetSafeNormal());
	const FQuat Turned = Tip * FRotator(0.0f, FRotator::NormalizeAxis(SpinYaw), 0.0f).Quaternion();
	Body->SetRelativeLocationAndRotation(BodyPlace - Turned.RotateVector(HeadOff * FMath::SmoothStep(0.3f, 1.0f, Wrap)), Turned * BodyBase.Quaternion());
	Core->SetRelativeRotation(Turned);
	Mantle->SetRelativeRotation(Turned);

	// the cocoon reaches up to his neck, wherever the pose holds it
	if (Body->GetBoneIndex(TEXT("neck_01")) != INDEX_NONE && Body->GetBoneIndex(TEXT("head")) != INDEX_NONE)
	{
		const FTransform Frame = Mantle->GetComponentTransform();
		const FVector Foot = Frame.InverseTransformPosition(Body->GetComponentLocation());
		const FVector Local = Frame.InverseTransformPosition(Body->GetSocketLocation(TEXT("neck_01")));
		const FVector Middle = (Local + Frame.InverseTransformPosition(Body->GetSocketLocation(TEXT("head")))) * 0.5f;
		if (Local.Z > 60.0f && Local.Z < 260.0f)
		{
			const FVector Off = (Middle - Foot) * FVector(1.0f, 1.0f, 0.0f);
			HeadOff = Age < 0.05f ? Off : FMath::VInterpTo(HeadOff, Off, DeltaSeconds, 12.0f);
			Neck = Age < 0.05f ? FVector(0.0f, 0.0f, Local.Z) : FMath::VInterpTo(Neck, FVector(0.0f, 0.0f, Local.Z), DeltaSeconds, 12.0f);
		}
	}
}

void AVaelFeatherStorm::UpdateMantle()
{
	const float Tall = Neck.Z + 11.0f;
	const bool bShow = Wrap > 0.02f;
	const float Closed = FMath::SmoothStep(0.45f, 0.95f, Wrap);
	Mantle->SetVisibility(bShow);
	Core->SetVisibility(Closed > 0.01f);
	if (!bShow)
	{
		return;
	}
	const float CoreWide = CocoonRadius * 0.97f / 100.0f * FMath::Lerp(0.5f, 1.0f, Closed);
	Core->SetRelativeScale3D(FVector(CoreWide, CoreWide, Tall / 100.0f));

	Scratch.SetNum(MantleFeathers.Num());
	for (int32 Index = 0; Index < MantleFeathers.Num(); ++Index)
	{
		const FMantleFeather& Feather = MantleFeathers[Index];
		// it closes from his back round both sides to the front, the shoulders a little before the feet
		const float Facing = FRotator::NormalizeAxis(Feather.Angle);
		const float Late = 0.35f * (1.0f - FMath::Abs(Facing) / 180.0f) + 0.2f * (1.0f - Feather.Height);
		const float On = FMath::SmoothStep(0.0f, 1.0f, (Wrap - Late) / 0.45f);
		const float Angle = Feather.Angle + (Facing >= 0.0f ? 1.0f : -1.0f) * (1.0f - On) * 95.0f;
		const FVector Out = FRotator(0.0f, Angle, 0.0f).Vector();
		const FVector Along(-Out.Y, Out.X, 0.0f);
		// the faster he turns, the more the tips lift and trail behind the turn
		const float Flutter = FMath::Sin(Age * (13.0f + 7.0f * Feather.Seed) + Feather.Seed * 40.0f);
		const float Loft = Feather.bCollar ? 0.0f : (0.35f + 0.65f * Pace) * (7.0f + 13.0f * Feather.Seed);
		const float Tilt = FMath::DegreesToRadians(Feather.Tilt + Loft + Flutter * (2.0f + 3.0f * Pace) + (1.0f - On) * 70.0f);
		const FVector Hang = (Out * FMath::Sin(Tilt) - FVector::UpVector * FMath::Cos(Tilt) - Along * (0.16f + 0.4f * Pace) * (0.6f + 0.8f * Feather.Seed)).GetSafeNormal();
		const float Radius = CocoonRadius * CocoonShape(Feather.Height) * FMath::Lerp(3.0f, 1.0f, On);
		const FVector At = Out * Radius + FVector(0.0f, 0.0f, Feather.Height * Tall + (1.0f - On) * 18.0f);
		const float Size = On > 0.0f ? Feather.Length / 100.0f * FMath::Lerp(0.2f, 1.0f, On) : 0.001f;
		Scratch[Index] = FTransform(FRotationMatrix::MakeFromXZ(Hang, Out + FVector::UpVector * 0.2f).ToQuat(), At, FVector(Size, Size * 1.12f, Size));
	}
	Mantle->BatchUpdateInstancesTransforms(0, Scratch, false, true, true);
}

void AVaelFeatherStorm::UpdateStorms(float DeltaSeconds)
{
	const FVector Foot = GetActorLocation();
	const float Grown = bFinishing ? FMath::Clamp(1.0f - FinishAge / 0.7f, 0.0f, 1.0f) : FMath::SmoothStep(0.25f, 1.0f, Age / 0.9f);

	// the sickles do not just circle: they swing in towards him and out again, one in while the other is out
	const float Circle = Turns * 360.0f * 0.42f + (bFinishing ? FinishAge * 200.0f : 0.0f);
	StormFoot[0] = Foot;
	StormRadius[0] = 72.0f + 30.0f * Pace;
	StormHeight[0] = 205.0f + 30.0f * Pace;
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const float Swing = Ring * (0.86f + 0.14f * FMath::Sin(Age * 3.3f + Index * UE_PI)) * FMath::Lerp(0.35f, 1.0f, Grown);
		const FVector At = Foot + FRotator(0.0f, Circle + Index * 180.0f, 0.0f).Vector() * Swing;
		StormFoot[Index + 1] = FMath::VInterpTo(StormFoot[Index + 1], At, DeltaSeconds, 22.0f);
		StormRadius[Index + 1] = 52.0f + 22.0f * Pace;
		StormHeight[Index + 1] = 150.0f + 45.0f * Pace;
		UStaticMeshComponent* Blade = Blades[Index];
		const bool bOut = !bFinishing || FinishAge < 0.3f;
		Blade->SetVisibility(bOut);
		if (bOut)
		{
			const float Height = 78.0f + 24.0f * FMath::Sin(Age * 4.0f + Index * 2.0f);
			Blade->SetWorldLocation(At + FVector(0.0f, 0.0f, Height));
			Blade->SetWorldRotation(FRotator(14.0f * FMath::Sin(Age * 5.0f + Index), FMath::Fmod(Age * (900.0f + 500.0f * Pace), 360.0f), 10.0f));
			Blade->SetWorldScale3D(FVector(1.15f * FMath::Lerp(0.6f, 1.0f, Grown)));
		}
	}

	for (int32 Index = 0; Index < Funnels.Num(); ++Index)
	{
		const bool bWall = Index >= WallFunnel;
		const bool bInner = Index % 2 == 1;
		const int32 Storm = bWall ? 0 : Index / 2;
		const float Radius = (bWall ? FMath::Lerp(160.0f, 345.0f, Gale) : StormRadius[Storm]) * (bInner ? 0.74f : 1.0f) * FMath::Lerp(0.5f, 1.0f, Grown);
		const float Height = (bWall ? 330.0f * (0.3f + 0.7f * Gale) : StormHeight[Storm]) * (bInner ? 1.12f : 1.0f) * FMath::Lerp(0.4f, 1.0f, Grown);
		const float Density = bWall ? Gale * 0.55f : Grown * (0.75f + 0.45f * Pace) * (Storm == 0 ? (bInner ? 0.4f : 0.7f) : 1.0f);
		UStaticMeshComponent* Part = Funnels[Index];
		Part->SetVisibility(Density > 0.02f);
		const float Spin = FMath::Fmod(Age * (bWall ? 260.0f : 680.0f) * (bInner ? 1.35f : 1.0f) + Index * 67.0f, 360.0f);
		// the funnels bend and breathe, no stiff cones
		const FRotator Sway(3.5f * FMath::Sin(Age * 2.3f + Index), 0.0f, 3.5f * FMath::Cos(Age * 1.9f + Index * 2.0f));
		Part->SetWorldLocationAndRotation(StormFoot[Storm], Sway.Quaternion() * FRotator(0.0f, Spin, 0.0f).Quaternion());
		Part->SetWorldScale3D(FVector(Radius / FunnelTop, Radius / FunnelTop, Height / 100.0f));
		for (int32 Slot = 0; Slot < 2; ++Slot)
		{
			if (UMaterialInstanceDynamic* Wind = WindMaterials.IsValidIndex(Index * 2 + Slot) ? WindMaterials[Index * 2 + Slot].Get() : nullptr)
			{
				// pale ash outside, soot inside: the storm reads before light ground and before dark
				Wind->SetScalarParameterValue(TEXT("Dichte"), Density * (Slot == 0 ? 1.5f : 0.45f));
				Wind->SetVectorParameterValue(TEXT("Farbe"), bInner ? FLinearColor(0.055f, 0.045f, 0.045f) : FLinearColor(0.36f, 0.33f, 0.31f));
				Wind->SetVectorParameterValue(TEXT("Schimmer"), bInner ? FLinearColor(0.012f, 0.003f, 0.002f) : FLinearColor(0.08f, 0.075f, 0.07f));
			}
		}
	}
}

void AVaelFeatherStorm::UpdateLoose(float DeltaSeconds)
{
	Scratch.SetNum(LooseCount + ShedCount);
	const float Grown = bFinishing ? FMath::Clamp(1.0f - FinishAge / 0.35f, 0.0f, 1.0f) : FMath::SmoothStep(0.3f, 1.0f, Age);
	for (int32 Index = 0; Index < LooseCount; ++Index)
	{
		// up the funnel it belongs to, round and round; with the tornado some are carried out to its wall
		const FLooseFeather& Feather = LooseFeathers[Index];
		const bool bFar = Index % 4 == 0;
		const int32 Storm = bFar ? 0 : Feather.Storm;
		const float Rise = FMath::Frac(Feather.Phase + Age * (0.22f + 0.2f * Feather.Seed));
		const float Radius = bFar ? FMath::Lerp(StormRadius[0] * 1.2f, 320.0f, Gale) : StormRadius[Storm];
		const float Height = bFar ? FMath::Lerp(210.0f, 300.0f, Gale) : StormHeight[Storm];
		const float Round = Feather.Seed * 360.0f + Age * (bFar ? 190.0f + 90.0f * Feather.Seed : 420.0f + 260.0f * Feather.Seed);
		const FVector Out = FRotator(0.0f, Round, 0.0f).Vector();
		const FVector Along(-Out.Y, Out.X, 0.0f);
		const FVector At = StormFoot[Storm] + Out * Radius * FunnelShape(Rise) * 1.08f + FVector(0.0f, 0.0f, 12.0f + Rise * Height);
		const FQuat Tumble = FQuat(Along, FMath::Sin(Age * 5.0f + Feather.Seed * 30.0f) * 1.2f) * FQuat(Out, 0.5f * FMath::Sin(Age * 3.0f + Feather.Seed * 50.0f));
		const float Size = Feather.Size * (0.75f + 0.25f * Pace) * Grown * FMath::Sin(FMath::Clamp(Rise, 0.03f, 0.97f) * UE_PI);
		Scratch[Index] = FTransform(Tumble * FRotationMatrix::MakeFromXZ(Along, Out + FVector::UpVector).ToQuat(), At, FVector(FMath::Max(Size, 0.001f)));
	}
	for (int32 Index = 0; Index < ShedCount; ++Index)
	{
		FTransform& Into = Scratch[LooseCount + Index];
		if (!ShedFeathers.IsValidIndex(Index))
		{
			Into = FTransform(FQuat::Identity, GetActorLocation(), FVector(0.001f));
			continue;
		}
		// flung out, braked by the air, then sinking
		FShedFeather& Feather = ShedFeathers[Index];
		Feather.Life += DeltaSeconds;
		const float Brake = FMath::Exp(-2.6f * DeltaSeconds);
		Feather.Velocity.X *= Brake;
		Feather.Velocity.Y *= Brake;
		Feather.Velocity.Z = FMath::Max(Feather.Velocity.Z - 420.0f * DeltaSeconds, -95.0f);
		Feather.Location += Feather.Velocity * DeltaSeconds;
		Feather.Location.Z = FMath::Max(Feather.Location.Z, GetActorLocation().Z + 2.0f);
		Feather.Turn += Feather.Spin * (DeltaSeconds * FMath::Exp(-1.2f * Feather.Life));
		const float Left = FMath::Clamp((ShedSeconds - Feather.Life) / 0.5f, 0.001f, 1.0f);
		Into = FTransform(Feather.Turn, Feather.Location, FVector(Feather.Size * Left));
	}
	Loose->BatchUpdateInstancesTransforms(0, Scratch, true, true, true);
}

void AVaelFeatherStorm::Shed()
{
	ShedFeathers.Reset();
	const FVector Foot = GetActorLocation();
	for (int32 Index = 0; Index < ShedCount; ++Index)
	{
		const FVector Out = FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f).Vector();
		const FVector Along(-Out.Y, Out.X, 0.0f);
		FShedFeather Feather;
		Feather.Location = Foot + Out * CocoonRadius + FVector(0.0f, 0.0f, FMath::FRandRange(0.25f, 0.95f) * Neck.Z);
		Feather.Velocity = Out * FMath::FRandRange(180.0f, 460.0f) + Along * FMath::FRandRange(120.0f, 320.0f) + FVector(0.0f, 0.0f, FMath::FRandRange(20.0f, 190.0f));
		Feather.Turn = FRotator(FMath::FRandRange(-60.0f, 60.0f), FMath::FRandRange(0.0f, 360.0f), FMath::FRandRange(-60.0f, 60.0f));
		Feather.Spin = FRotator(FMath::FRandRange(-160.0f, 160.0f), FMath::FRandRange(200.0f, 620.0f), FMath::FRandRange(-160.0f, 160.0f));
		Feather.Size = FMath::FRandRange(0.22f, 0.42f);
		ShedFeathers.Add(Feather);
	}
}
