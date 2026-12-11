// Copyright Epic Games, Inc. All Rights Reserved.

#include "Combat/VaelArcShot.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

AVaelArcShot::AVaelArcShot()
{
	PrimaryActorTick.bCanEverTick = true;

	Shell = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Shell"));
	Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shell->SetCastShadow(true);
	RootComponent = Shell;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> ShellMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShellMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (ShellMesh.Succeeded())
	{
		Shell->SetStaticMesh(ShellMesh.Object);
	}
	if (ShellMaterial.Succeeded())
	{
		Shell->SetMaterial(0, ShellMaterial.Object);
	}
}

AVaelArcShot* AVaelArcShot::Lob(UWorld* World, const FVector& InStart, const FVector& InEnd, float InFlightTime, float InApex, const FLinearColor& Color, float Size)
{
	if (World == nullptr)
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AVaelArcShot* Shot = World->SpawnActor<AVaelArcShot>(InStart, FRotator::ZeroRotator, Params);
	if (Shot == nullptr)
	{
		return nullptr;
	}

	Shot->Start = InStart;
	Shot->End = InEnd;
	Shot->FlightTime = FMath::Max(InFlightTime, 0.05f);
	Shot->Apex = InApex;
	Shot->Shell->SetWorldScale3D(FVector(Size / 50.0f) * FVector(2.6f, 0.55f, 0.55f));

	if (UMaterialInstanceDynamic* Material = Shot->Shell->CreateAndSetMaterialInstanceDynamic(0))
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
	}

	return Shot;
}

AVaelArcShot* AVaelArcShot::LobMissile(UWorld* World, const FVector& InStart, const FVector& InEnd, float InFlightTime, float InApex, UStaticMesh* Mesh,
	float InSpinTurns, UStaticMesh* InSplinterMesh, int32 InSplinterCount, float InScale)
{
	if (Mesh == nullptr)
	{
		return Lob(World, InStart, InEnd, InFlightTime, InApex, FLinearColor(0.36f, 0.42f, 0.2f));
	}
	AVaelArcShot* Shot = Lob(World, InStart, InEnd, InFlightTime, InApex, FLinearColor::White);
	if (Shot == nullptr)
	{
		return nullptr;
	}
	Shot->Shell->SetStaticMesh(Mesh);
	Shot->Shell->EmptyOverrideMaterials();
	Shot->Shell->SetWorldScale3D(FVector(InScale));
	Shot->SpinTurns = InSpinTurns;
	Shot->Wobble = FMath::FRandRange(0.0f, UE_TWO_PI);
	Shot->SplinterMesh = InSplinterMesh;
	Shot->SplinterCount = InSplinterMesh != nullptr ? InSplinterCount : 0;
	Shot->SplinterScale = InScale;
	return Shot;
}

bool AVaelArcShot::Burst()
{
	if (SplinterCount <= 0 || SplinterMesh == nullptr || GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	Shell->SetVisibility(false);
	const FVector Ground = GetActorLocation();
	for (int32 Index = 0; Index < SplinterCount; ++Index)
	{
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
		Piece->SetStaticMesh(SplinterMesh);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCastShadow(false);
		Piece->SetUsingAbsoluteLocation(true);
		Piece->SetUsingAbsoluteRotation(true);
		Piece->SetUsingAbsoluteScale(true);
		Piece->SetupAttachment(Shell);
		Piece->RegisterComponent();
		Piece->SetVisibility(true, false);
		FSplinter& Splinter = Splinters.AddDefaulted_GetRef();
		Splinter.Mesh = Piece;
		Splinter.Scale = SplinterScale * FMath::FRandRange(0.7f, 1.25f);
		// Up and out in a ring, some flat along the ground, some high
		const float Angle = UE_TWO_PI * Index / SplinterCount + FMath::FRandRange(-0.4f, 0.4f);
		Splinter.Velocity = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * FMath::FRandRange(180.0f, 420.0f) + FVector(0.0f, 0.0f, FMath::FRandRange(220.0f, 520.0f));
		Splinter.Spin = FVector(FMath::FRandRange(-900.0f, 900.0f), FMath::FRandRange(-900.0f, 900.0f), FMath::FRandRange(-600.0f, 600.0f));
		Piece->SetWorldLocationAndRotation(Ground + FVector(0.0f, 0.0f, 6.0f), FRotator(FMath::FRandRange(0.0f, 360.0f), FMath::FRandRange(0.0f, 360.0f), 0.0f));
		Piece->SetWorldScale3D(FVector(Splinter.Scale));
	}
	BurstAge = 0.0f;
	return true;
}

void AVaelArcShot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// After the burst only the splinters move: they fly, fall, and shrink away on the ground
	if (BurstAge >= 0.0f)
	{
		BurstAge += DeltaSeconds;
		constexpr float SplinterLife = 1.1f;
		for (FSplinter& Splinter : Splinters)
		{
			Splinter.Velocity.Z -= 980.0f * DeltaSeconds;
			FVector At = Splinter.Mesh->GetComponentLocation() + Splinter.Velocity * DeltaSeconds;
			if (Splinter.Velocity.Z < 0.0f && At.Z < End.Z + 2.0f)
			{
				// Lands and skids a little
				At.Z = End.Z + 2.0f;
				Splinter.Velocity *= FVector(0.45f, 0.45f, -0.25f);
				Splinter.Spin *= 0.4f;
			}
			Splinter.Mesh->SetWorldLocation(At);
			Splinter.Mesh->AddWorldRotation(FRotator(Splinter.Spin.Y, Splinter.Spin.Z, Splinter.Spin.X) * DeltaSeconds);
			const float Fade = FMath::Clamp((SplinterLife - BurstAge) / 0.35f, 0.0f, 1.0f);
			Splinter.Mesh->SetWorldScale3D(FVector(Splinter.Scale * Fade));
		}
		if (BurstAge >= SplinterLife)
		{
			Destroy();
		}
		return;
	}

	Age += DeltaSeconds;
	const float Alpha = FMath::Clamp(Age / FlightTime, 0.0f, 1.0f);

	// A parabola through start and end whose top lies the apex above the higher end
	const float Top = FMath::Max(Start.Z, End.Z) + Apex;
	const float Rise = Top - Start.Z;
	const float Fall = Top - End.Z;
	const float Peak = Rise + Fall > 0.0f ? FMath::Sqrt(Rise) / (FMath::Sqrt(Rise) + FMath::Sqrt(Fall)) : 0.5f;
	const float Height = Alpha <= Peak
		? Top - Rise * FMath::Square(1.0f - Alpha / Peak)
		: Top - Fall * FMath::Square((Alpha - Peak) / (1.0f - Peak));

	FVector Location = FMath::Lerp(Start, End, Alpha);
	Location.Z = Height;
	// Points along its flight like a dart
	const FVector Travel = Location - GetActorLocation();
	FQuat Facing = Travel.IsNearlyZero() ? GetActorQuat() : Travel.Rotation().Quaternion();
	if (SpinTurns != 0.0f)
	{
		// Turns round its flight line and wobbles a little, like a thrown nut
		const float Roll = Age * SpinTurns * UE_TWO_PI;
		const float Tumble = FMath::DegreesToRadians(14.0f) * FMath::Sin(Age * 9.0f + Wobble);
		Facing = Facing * FQuat(FVector::ForwardVector, Roll) * FQuat(FVector::RightVector, Tumble);
	}
	SetActorLocationAndRotation(Location, Facing);

	if (Alpha >= 1.0f && !Burst())
	{
		Destroy();
	}
}
