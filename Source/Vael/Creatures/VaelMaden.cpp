// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelMaden.h"
#include "Combat/VaelCombatStatics.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Player/VaelCharacter.h"
#include "Vael.h"
#include "World/VaelGround.h"

namespace
{
	/** The model is 10 cm long */
	constexpr float MaggotMeshLength = 10.0f;
	constexpr int32 SwarmMaxShown = 12;
}

UVaelMadenSettings::UVaelMadenSettings()
{
	MaggotMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Eisenschlund/Maden/SM_Made.SM_Made")));
}

// ---------------------------------------------------------------- On a player

UVaelMadenBefall::UVaelMadenBefall()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UVaelMadenBefall::Add(int32 Count)
{
	const UVaelMadenSettings* Settings = UVaelMadenSettings::Get();
	const int32 Wanted = FMath::Min(Count, Settings->MaxOnPlayer - Shown.Num());
	if (Wanted <= 0)
	{
		return;
	}
	if (Trunk == nullptr)
	{
		Trunk = UVaelMaden::FindTrunk(GetOwner());
	}
	UVaelMaden::AttachMaggots(Trunk, Wanted, Settings->MaggotLength, Shown, Settings->PlayerSurface, true);
	UE_LOG(LogVael, Verbose, TEXT("Maden: on %s of '%s'"), *GetNameSafe(Trunk != nullptr ? Trunk->GetSkeletalMeshAsset() : nullptr), *GetNameSafe(GetOwner()));
}

void UVaelMadenBefall::Remove(int32 Count, bool bWashed)
{
	const int32 Taken = FMath::Min(Count, Shown.Num());
	if (Taken <= 0)
	{
		return;
	}
	for (int32 Index = 0; Index < Taken; ++Index)
	{
		UStaticMeshComponent* Maggot = Shown.Pop();
		if (Maggot != nullptr)
		{
			Maggot->DestroyComponent();
		}
	}
	// Shaken off they don't die: they drop and crawl back at the next one; washed off they are gone
	if (!bWashed && GetOwner() != nullptr)
	{
		const FVector Back = -GetOwner()->GetActorForwardVector() * 160.0f + FVector(FMath::FRandRange(-60.0f, 60.0f), FMath::FRandRange(-60.0f, 60.0f), 0.0f);
		UVaelMaden::SpawnSwarm(GetWorld(), GetOwner()->GetActorLocation() + Back * 0.5f, Taken, Back);
	}
	UE_LOG(LogVael, Log, TEXT("Maden: %d %s from '%s', %d left"), Taken, bWashed ? TEXT("washed") : TEXT("shaken"), *GetNameSafe(GetOwner()), Shown.Num());
	if (Shown.Num() == 0)
	{
		DestroyComponent();
	}
}

void UVaelMadenBefall::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AVaelCharacter* Player = Cast<AVaelCharacter>(GetOwner());
	if (Player == nullptr || Shown.Num() == 0)
	{
		return;
	}
	if (Player->IsDowned())
	{
		Remove(Shown.Num(), true);
		return;
	}
	// They gnaw: a small damage that grows with their number, in whole points now and then
	DamageCredit += UVaelMadenSettings::Get()->DamagePerMaggotPerSecond * Shown.Num() * DeltaTime;
	if (DamageCredit >= 1.0f)
	{
		const float Damage = FMath::FloorToFloat(DamageCredit);
		DamageCredit -= Damage;
		UVaelCombatStatics::DealDamage(nullptr, Player, Damage, EVaelElement::Earth);
	}
	// They wriggle and crawl a little on the body
	const float Time = GetWorld()->GetTimeSeconds();
	for (int32 Index = 0; Index < Shown.Num(); ++Index)
	{
		if (UStaticMeshComponent* Maggot = Shown[Index])
		{
			const float Phase = Time * 2.3f + Index * 1.7f;
			FRotator Turn = Maggot->GetRelativeRotation();
			Turn.Yaw += 25.0f * FMath::Sin(Phase) * DeltaTime;
			Maggot->SetRelativeRotation(Turn);
		}
	}
}

void UVaelMadenBefall::OnUnregister()
{
	for (UStaticMeshComponent* Maggot : Shown)
	{
		if (Maggot != nullptr)
		{
			Maggot->DestroyComponent();
		}
	}
	Shown.Reset();
	Super::OnUnregister();
}

// ---------------------------------------------------------------- Helpers

void UVaelMaden::Infest(AActor* Attacker, AVaelCharacter* Player, int32 Count)
{
	if (Player == nullptr || Player->IsDowned() || Count <= 0)
	{
		return;
	}
	UVaelMadenBefall* Befall = Player->FindComponentByClass<UVaelMadenBefall>();
	if (Befall == nullptr)
	{
		Befall = NewObject<UVaelMadenBefall>(Player);
		Befall->RegisterComponent();
	}
	Befall->Add(Count);
	UE_LOG(LogVael, Log, TEXT("Maden: '%s' carries %d maggots"), *Player->GetName(), Befall->GetCount());
}

int32 UVaelMaden::GetCount(const AActor* Target)
{
	const UVaelMadenBefall* Befall = Target != nullptr ? Target->FindComponentByClass<UVaelMadenBefall>() : nullptr;
	return Befall != nullptr ? Befall->GetCount() : 0;
}

bool UVaelMaden::Resists(AActor* Player)
{
	const int32 Count = GetCount(Player);
	const UVaelMadenSettings* Settings = UVaelMadenSettings::Get();
	if (Count == 0 || FMath::FRand() >= FMath::Min(Count * Settings->MisfirePerMaggot, Settings->MaxMisfire))
	{
		return false;
	}
	if (AVaelCharacter* Character = Cast<AVaelCharacter>(Player))
	{
		Character->ApplyStun(0.25f);
	}
	UE_LOG(LogVael, Log, TEXT("Maden: the body of '%s' jerks"), *GetNameSafe(Player));
	return true;
}

float UVaelMaden::GetDrift(const AActor* Player, float Time)
{
	const int32 Count = GetCount(Player);
	if (Count == 0)
	{
		return 0.0f;
	}
	// Twitchy: faster than the slow sway of the Tropfseuche
	return Count * UVaelMadenSettings::Get()->DriftPerMaggot * (0.6f * FMath::Sin(Time * 2.7f) + 0.4f * FMath::Sin(Time * 6.1f + 2.0f));
}

float UVaelMaden::GetHealShare(const AActor* Target)
{
	const UVaelMadenSettings* Settings = UVaelMadenSettings::Get();
	return FMath::Max(1.0f - GetCount(Target) * Settings->HealLossPerMaggot, Settings->MinHealShare);
}

void UVaelMaden::ShakeOff(AActor* Player)
{
	UVaelMadenBefall* Befall = Player != nullptr ? Player->FindComponentByClass<UVaelMadenBefall>() : nullptr;
	if (Befall != nullptr)
	{
		Befall->Remove(FMath::Max(1, FMath::RoundToInt(Befall->GetCount() * UVaelMadenSettings::Get()->DodgeShedShare)), false);
	}
}

bool UVaelMaden::WashOff(AActor* Target)
{
	UVaelMadenBefall* Befall = Target != nullptr ? Target->FindComponentByClass<UVaelMadenBefall>() : nullptr;
	if (Befall == nullptr)
	{
		return false;
	}
	Befall->Remove(Befall->GetCount(), true);
	return true;
}

AVaelMadenSchwarm* UVaelMaden::SpawnSwarm(UWorld* World, const FVector& Location, int32 Count, const FVector& Fling)
{
	if (World == nullptr || Count <= 0)
	{
		return nullptr;
	}
	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Parameters.bDeferConstruction = true;
	AVaelMadenSchwarm* Swarm = World->SpawnActor<AVaelMadenSchwarm>(AVaelMadenSchwarm::StaticClass(), FTransform(Location), Parameters);
	if (Swarm != nullptr)
	{
		Swarm->SetCount(Count);
		Swarm->FinishSpawning(FTransform(Location));
	}
	return Swarm;
}

USkeletalMeshComponent* UVaelMaden::FindTrunk(AActor* Actor)
{
	if (Actor == nullptr)
	{
		return nullptr;
	}
	// The player's own meshes are mostly hidden: the look shown is a MetaHuman actor hanging on the body
	TArray<USkeletalMeshComponent*> Bodies;
	Actor->GetComponents<USkeletalMeshComponent>(Bodies);
	TArray<AActor*> Attached;
	Actor->GetAttachedActors(Attached, true, true);
	for (const AActor* Look : Attached)
	{
		TArray<USkeletalMeshComponent*> LookBodies;
		Look->GetComponents<USkeletalMeshComponent>(LookBodies);
		Bodies.Append(LookBodies);
	}
	USkeletalMeshComponent* Trunk = nullptr;
	for (USkeletalMeshComponent* Body : Bodies)
	{
		const FString BodyName = Body != nullptr ? Body->GetName() + GetNameSafe(Body->GetSkeletalMeshAsset()) : FString();
		if (Body != nullptr && Body->IsVisible() && !Body->bHiddenInGame && !Body->ComponentHasTag(TEXT("VaelSeuchenHuelle"))
			&& !BodyName.Contains(TEXT("Face")) && !BodyName.Contains(TEXT("Kopf")) && !BodyName.Contains(TEXT("Head"))
			&& Body->GetBoneIndex(TEXT("spine_03")) != INDEX_NONE && (Trunk == nullptr || Body->GetNumBones() > Trunk->GetNumBones()))
		{
			Trunk = Body;
		}
	}
	return Trunk;
}

void UVaelMaden::AttachMaggots(USkeletalMeshComponent* Body, int32 Wanted, float Length, TArray<TObjectPtr<UStaticMeshComponent>>& Maggots, float Surface, bool bUpperOnly)
{
	UStaticMesh* Mesh = UVaelMadenSettings::Get()->MaggotMesh.LoadSynchronous();
	if (Body == nullptr || Mesh == nullptr || Wanted <= 0)
	{
		return;
	}
	// Stretches of the mannequin body (from a bone to the next) and how far the surface lies from them, at 1.8 m
	struct FStretch
	{
		FName Bone;
		FName Next;
		float Radius;
	};
	static const FStretch Stretches[] = {
		{ TEXT("spine_01"), TEXT("spine_02"), 15.0f }, { TEXT("spine_02"), TEXT("spine_03"), 16.0f }, { TEXT("spine_03"), TEXT("neck_01"), 16.0f },
		{ TEXT("pelvis"), TEXT("spine_01"), 15.0f }, { TEXT("neck_01"), TEXT("head"), 6.5f },
		{ TEXT("upperarm_l"), TEXT("lowerarm_l"), 7.0f }, { TEXT("upperarm_r"), TEXT("lowerarm_r"), 7.0f },
		{ TEXT("lowerarm_l"), TEXT("hand_l"), 5.0f }, { TEXT("lowerarm_r"), TEXT("hand_r"), 5.0f },
		{ TEXT("thigh_l"), TEXT("calf_l"), 10.0f }, { TEXT("thigh_r"), TEXT("calf_r"), 10.0f },
		{ TEXT("calf_l"), TEXT("foot_l"), 7.0f }, { TEXT("calf_r"), TEXT("foot_r"), 7.0f }
	};
	TArray<const FStretch*> Usable;
	for (const FStretch& Stretch : Stretches)
	{
		// On a player in a robe only what the camera from above sees: back, shoulders, arms (legs hide under the robe)
		const bool bLower = Stretch.Bone.ToString().StartsWith(TEXT("thigh")) || Stretch.Bone.ToString().StartsWith(TEXT("calf")) || Stretch.Bone == TEXT("pelvis")
			|| Stretch.Bone == TEXT("neck_01");
		if (Body->GetBoneIndex(Stretch.Bone) != INDEX_NONE && Body->GetBoneIndex(Stretch.Next) != INDEX_NONE && !(bUpperOnly && bLower))
		{
			Usable.Add(&Stretch);
		}
	}
	if (Usable.Num() == 0)
	{
		return;
	}
	// The body's size against a 1.8 m human
	const float BodyScale = FMath::Clamp(FVector::Dist(Body->GetBoneLocation(TEXT("pelvis")), Body->GetBoneLocation(TEXT("neck_01"))) / 60.0f, 0.4f, 2.5f);
	for (int32 Index = 0; Index < Wanted; ++Index)
	{
		const FStretch& Stretch = *Usable[FMath::RandRange(0, Usable.Num() - 1)];
		const FVector From = Body->GetBoneLocation(Stretch.Bone);
		const FVector To = Body->GetBoneLocation(Stretch.Next);
		const FVector Axis = (To - From).GetSafeNormal();
		if (Axis.IsNearlyZero())
		{
			continue;
		}
		const FVector Side = FVector::CrossProduct(Axis, FVector::UpVector).IsNearlyZero() ? FVector::ForwardVector : FVector::CrossProduct(Axis, FVector::UpVector).GetSafeNormal();
		FVector Out = Side.RotateAngleAxis(FMath::FRandRange(0.0f, 360.0f), Axis);
		if (bUpperOnly)
		{
			// mostly on the upper side, where the camera looks
			Out = (Out + FVector::UpVector * 0.9f).GetSafeNormal();
		}
		// Lying on the surface (belly to it), heading any way along it
		const FVector Heading = Axis.RotateAngleAxis(FMath::FRandRange(-80.0f, 80.0f), Out);
		UStaticMeshComponent* Maggot = NewObject<UStaticMeshComponent>(Body->GetOwner());
		Maggot->SetStaticMesh(Mesh);
		Maggot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Maggot->SetCastShadow(false);
		Maggot->RegisterComponent();
		// On the clothes, not under them: a little further out than the bare body (Surface)
		Maggot->SetWorldLocationAndRotation(FMath::Lerp(From, To, FMath::FRandRange(0.1f, 0.9f)) + Out * (Stretch.Radius * BodyScale * Surface),
			FRotationMatrix::MakeFromXZ(Heading, Out).Rotator());
		Maggot->SetWorldScale3D(FVector(Length * FMath::FRandRange(0.8f, 1.2f) / MaggotMeshLength));
		Maggot->AttachToComponent(Body, FAttachmentTransformRules::KeepWorldTransform, Stretch.Bone);
		Maggots.Add(Maggot);
	}
}

// ---------------------------------------------------------------- The crawling heap

AVaelMadenSchwarm::AVaelMadenSchwarm()
{
	PrimaryActorTick.bCanEverTick = true;
	Maggots = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Maggots"));
	SetRootComponent(Maggots);
	Maggots->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Maggots->SetCastShadow(false);
	Maggots->SetCanEverAffectNavigation(false);
}

void AVaelMadenSchwarm::SetCount(int32 InCount)
{
	Count = FMath::Max(1, InCount);
}

void AVaelMadenSchwarm::BeginPlay()
{
	Super::BeginPlay();
	const UVaelMadenSettings* Settings = UVaelMadenSettings::Get();
	Maggots->SetStaticMesh(Settings->MaggotMesh.LoadSynchronous());
	const int32 Shown = FMath::Min(Count * 2, SwarmMaxShown);
	const float Spread = 6.0f + 2.0f * Shown;
	for (int32 Index = 0; Index < Shown; ++Index)
	{
		Offsets.Add(FVector(FMath::FRandRange(-Spread, Spread), FMath::FRandRange(-Spread, Spread), 0.0f));
		Maggots->AddInstance(FTransform(FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f), Offsets.Last(), FVector(0.9f)));
	}
}

void AVaelMadenSchwarm::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UVaelMadenSettings* Settings = UVaelMadenSettings::Get();
	Age += DeltaSeconds;
	if (Age > Settings->SwarmLife)
	{
		Destroy();
		return;
	}

	// To the closest player that can be climbed on
	AVaelCharacter* Closest = nullptr;
	float Best = Settings->SwarmSmell;
	for (TActorIterator<AVaelCharacter> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist2D(It->GetActorLocation(), GetActorLocation());
		if (!It->IsDowned() && Distance < Best)
		{
			Best = Distance;
			Closest = *It;
		}
	}
	if (Closest != nullptr && Best <= Settings->SwarmReach + Closest->GetSimpleCollisionRadius())
	{
		UVaelMaden::Infest(this, Closest, Count);
		Destroy();
		return;
	}

	// Flung off, they slide a bit first; then they crawl in short surges
	const FVector Wanted = Closest != nullptr ? (Closest->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() * Settings->SwarmSpeed
		* (0.65f + 0.35f * FMath::Abs(FMath::Sin(Age * 4.0f))) : FVector::ZeroVector;
	Velocity = FMath::VInterpTo(Velocity, Wanted, DeltaSeconds, 3.0f);
	FVector Next = GetActorLocation() + Velocity * DeltaSeconds;
	FHitResult Ground;
	if (VaelGround::TraceGround(GetWorld(), Next + FVector(0.0f, 0.0f, 120.0f), Next - FVector(0.0f, 0.0f, 400.0f), Ground))
	{
		Next.Z = Ground.Location.Z + 1.0f;
	}
	SetActorLocation(Next);
	if (!Velocity.IsNearlyZero())
	{
		SetActorRotation(FRotator(0.0f, Velocity.Rotation().Yaw, 0.0f));
	}

	// Every maggot wriggles in its place of the heap
	TArray<FTransform> Transforms;
	for (int32 Index = 0; Index < Offsets.Num(); ++Index)
	{
		const FVector Wobble(FMath::Sin(Age * 5.0f + Index) * 3.0f, FMath::Cos(Age * 4.3f + Index * 2.0f) * 3.0f, 0.0f);
		Transforms.Add(FTransform(FRotator(0.0f, Index * 47.0f + 30.0f * FMath::Sin(Age * 3.0f + Index), 0.0f), Offsets[Index] + Wobble, FVector(0.9f)));
	}
	Maggots->BatchUpdateInstancesTransforms(0, Transforms, false, true, true);
}

void AVaelMadenSchwarm::NotifySpellImpact(const UWorld* World, const FVector& Location, float Radius, EVaelElement Element)
{
	if (World == nullptr)
	{
		return;
	}
	TArray<AVaelMadenSchwarm*> Hit;
	for (TActorIterator<AVaelMadenSchwarm> It(World); It; ++It)
	{
		if (FVector::Dist2D(It->GetActorLocation(), Location) <= Radius + 60.0f && FMath::Abs(It->GetActorLocation().Z - Location.Z) < 250.0f)
		{
			Hit.Add(*It);
		}
	}
	for (AVaelMadenSchwarm* Swarm : Hit)
	{
		UE_LOG(LogVael, Log, TEXT("Maden: a heap of %d is %s"), Swarm->Count, Element == EVaelElement::Water ? TEXT("washed away") : TEXT("squashed"));
		Swarm->Destroy();
	}
}
