// Copyright Epic Games, Inc. All Rights Reserved.

#include "Creatures/VaelMaden.h"
#include "Combat/VaelCombatStatics.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/SkinnedMeshComponent.h"
#include "Magic/VaelSpellEffects.h"
#include "Materials/MaterialInstanceDynamic.h"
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
	StrandMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Vael/Kreaturen/Eisenschlund/Maden/SM_Madenstrang.SM_Madenstrang")));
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

// ---------------------------------------------------------------- The engulfing mass

namespace
{
	/** Bones a sleeve is not worth on: fingers, helpers, attachments */
	bool SkipBone(const FString& Name)
	{
		static const TCHAR* Skip[] = { TEXT("ik_"), TEXT("twist"), TEXT("weapon"), TEXT("root"), TEXT("attach"), TEXT("socket"), TEXT("camera"),
			TEXT("index"), TEXT("middle"), TEXT("ring_"), TEXT("pinky"), TEXT("thumb"), TEXT("laterne"), TEXT("prop"), TEXT("eye"), TEXT("jaw_end") };
		const FString Lower = Name.ToLower();
		for (const TCHAR* Part : Skip)
		{
			if (Lower.Contains(Part))
			{
				return true;
			}
		}
		return false;
	}

	/** The trunk carries the most mass */
	bool IsTrunk(const FString& Name)
	{
		static const TCHAR* Trunk[] = { TEXT("spine"), TEXT("pelvis"), TEXT("body"), TEXT("abdomen"), TEXT("thorax"), TEXT("chest"), TEXT("neck"),
			TEXT("head"), TEXT("hip"), TEXT("torso"), TEXT("rumpf"), TEXT("brust"), TEXT("bauch") };
		const FString Lower = Name.ToLower();
		for (const TCHAR* Part : Trunk)
		{
			if (Lower.Contains(Part))
			{
				return true;
			}
		}
		return false;
	}

	/** The maggot of the mass is 16 cm long and 2.3 cm thick */
	constexpr float StrandMeshLength = 16.0f;
}

UVaelMadenHuelle::UVaelMadenHuelle()
{
	PrimaryComponentTick.bCanEverTick = true;
}

UInstancedStaticMeshComponent* UVaelMadenHuelle::MakeWorms(AActor* Owner, USceneComponent* Parent, FName Socket, int32 Count, bool bAbsolute)
{
	UStaticMesh* Strand = UVaelMadenSettings::Get()->StrandMesh.LoadSynchronous();
	if (Owner == nullptr || Parent == nullptr || Strand == nullptr)
	{
		return nullptr;
	}
	UInstancedStaticMeshComponent* Worms = NewObject<UInstancedStaticMeshComponent>(Owner);
	Worms->SetupAttachment(Parent, Socket);
	Worms->SetStaticMesh(Strand);
	Worms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Worms->SetCastShadow(false);
	Worms->bReceivesDecals = false;
	Worms->SetCanEverAffectNavigation(false);
	Worms->NumCustomDataFloats = 0;
	if (bAbsolute)
	{
		Worms->SetUsingAbsoluteLocation(true);
		Worms->SetUsingAbsoluteRotation(true);
		Worms->SetUsingAbsoluteScale(true);
	}
	Worms->RegisterComponent();
	if (bAbsolute)
	{
		Worms->SetWorldTransform(FTransform::Identity);
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Worms->AddInstance(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), true);
	}
	return Worms;
}

void UVaelMadenHuelle::Flow(UInstancedStaticMeshComponent* Worms, const TArray<FTransform>& Full, const FVector& Source, float Share, float Spread)
{
	if (Worms == nullptr || Full.IsEmpty())
	{
		return;
	}
	const FTransform Space = Worms->GetComponentTransform();
	const FVector From = Space.InverseTransformPosition(Source);
	const float Inverse = 1.0f / FMath::Max(Space.GetScale3D().GetMax(), 0.01f);
	TArray<FTransform> Now;
	Now.Reserve(Full.Num());
	for (int32 Index = 0; Index < Full.Num(); ++Index)
	{
		// each maggot in its own moment (a fixed scatter by its number), so the mass pours instead of jumping
		const uint32 Hash = ::GetTypeHash(Index * 7919 + 13);
		const float Moment = static_cast<float>(Hash % 1000) / 1000.0f;
		const float T = FMath::InterpEaseOut(0.0f, 1.0f, FMath::Clamp(Share * 1.7f - Moment * 0.7f, 0.0f, 1.0f), 2.0f);
		const FVector Scatter = FVector(static_cast<float>((Hash >> 3) % 200) - 100.0f, static_cast<float>((Hash >> 11) % 200) - 100.0f,
			static_cast<float>((Hash >> 19) % 200) - 100.0f) * 0.01f * Spread * Inverse;
		FTransform Place = Full[Index];
		Place.SetLocation(FMath::Lerp(From + Scatter, Full[Index].GetLocation(), T));
		Place.SetScale3D(Full[Index].GetScale3D() * FMath::Lerp(0.6f, 1.0f, T));
		Now.Add(Place);
	}
	if (Worms->GetInstanceCount() != Now.Num())
	{
		Worms->ClearInstances();
		Worms->AddInstances(Now, false);
	}
	else
	{
		Worms->BatchUpdateInstancesTransforms(0, Now, false, true, true);
	}
}

void UVaelMadenHuelle::Engulf(USkinnedMeshComponent* InBody, float Thickness, float ArmourHealth, float ReachShare, float DensityScale)
{
	Body = InBody;
	AActor* Owner = GetOwner();
	UStaticMesh* Strand = UVaelMadenSettings::Get()->StrandMesh.LoadSynchronous();
	if (Body == nullptr || Owner == nullptr || Strand == nullptr)
	{
		return;
	}
	MaxArmour = ArmourHealth;
	Armour = ArmourHealth;
	// hidden under the mass the skeleton must keep moving, or the maggots would stand still
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	const float BodySize = FMath::Max(Body->Bounds.SphereRadius, 30.0f);
	const float Coverage = UVaelMadenSettings::Get()->Coverage * DensityScale;
	FRandomStream Random(GetTypeHash(Owner->GetName()));
	float BestHeadZ = -UE_BIG_NUMBER;

	for (int32 BoneIndex = 0; BoneIndex < Body->GetNumBones(); ++BoneIndex)
	{
		const FName Bone = Body->GetBoneName(BoneIndex);
		const FName Parent = Body->GetParentBone(Bone);
		const FString Name = Bone.ToString();
		if (Parent == NAME_None || SkipBone(Name) || SkipBone(Parent.ToString()))
		{
			continue;
		}
		if (Name.ToLower().Contains(TEXT("head")) && Body->GetBoneLocation(Bone).Z > BestHeadZ)
		{
			BestHeadZ = Body->GetBoneLocation(Bone).Z;
			HeadBone = Bone;
		}
		const FVector From = Body->GetBoneLocation(Parent);
		FVector To = Body->GetBoneLocation(Bone);
		if (FVector::Dist(From, To) < 4.0f)
		{
			continue;
		}
		const bool bTrunk = IsTrunk(Parent.ToString()) || IsTrunk(Name);
		float Radius = FMath::Clamp(FVector::Dist(From, To) * (bTrunk ? 0.42f : 0.28f), 3.0f, BodySize * (bTrunk ? 0.26f : 0.16f)) * Thickness;
		// the head and the hands end past their bone: the mass reaches on over the skull and the fist
		const FString Lower = Name.ToLower();
		const bool bCap = Lower.Contains(TEXT("head")) || Lower.Contains(TEXT("hand"));
		if (Lower.Contains(TEXT("head")))
		{
			const float Skull = FMath::Clamp(BodySize * 0.2f, 10.0f, 40.0f) * Thickness;
			To += (To - From).GetSafeNormal() * Skull;
			Radius = FMath::Max(Radius, Skull * 0.6f);
		}
		else if (Lower.Contains(TEXT("hand")))
		{
			To += (To - From).GetSafeNormal() * FVector::Dist(From, To) * 0.45f;
		}
		const float Length = FVector::Dist(From, To);
		// maggot-sized: short and plump, never the long worms of before (Boris 02.12.2026)
		const float BaseScale = FMath::Clamp(Radius / 10.0f, 0.6f, 1.35f);
		// Boris 02.12.2026: no lumps, only single maggots. As many as it takes to lie over the whole skin of the limb
		// several times over, so they overlap and no gap is left; a third as many again fill it from inside
		const float Skin = 2.0f * UE_PI * Radius * (Length + Radius);
		const float Patch = StrandMeshLength * 2.3f * BaseScale * BaseScale;
		const int32 Outer = FMath::Clamp(FMath::RoundToInt(Skin / Patch * Coverage), 6, FMath::RoundToInt(700 * DensityScale));
		const int32 Count = Outer + Outer / 3;

		UInstancedStaticMeshComponent* Sleeve = MakeWorms(Owner, Body, Parent, 0, false);
		if (Sleeve == nullptr)
		{
			continue;
		}
		const FTransform Space = Sleeve->GetComponentTransform();
		const FVector Axis = (To - From).GetSafeNormal();
		const FVector Side = FMath::Abs(Axis.Z) > 0.9f ? FVector::ForwardVector : FVector::CrossProduct(Axis, FVector::UpVector).GetSafeNormal();
		TArray<FTransform> Strands;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FVector Out = Side.RotateAngleAxis(Random.FRandRange(0.0f, 360.0f), Axis);
			if (Index >= Outer)
			{
				// the fill: thicker maggots lying along the limb deep inside, seen only through a gap of the skin above
				const FVector Deep = FMath::Lerp(From, To, Random.FRandRange(-0.1f, 1.1f)) + Out * Radius * Random.FRandRange(0.2f, 0.65f);
				const FVector Along = Axis.RotateAngleAxis(Random.FRandRange(-35.0f, 35.0f), Out);
				const float Thick = BaseScale * Random.FRandRange(1.1f, 1.4f);
				Strands.Add(FTransform(FRotationMatrix::MakeFromXZ(Along, Out).Rotator(), Deep, FVector(Thick, Thick * 1.3f, Thick * 1.3f)).GetRelativeTransform(Space));
				continue;
			}
			// the skin: two layers deep, the ends of the limb closed by maggots reaching over the joint
			const float T = Random.FRandRange(-0.12f, bCap ? 1.0f : 1.12f);
			// over the skull and the fist the mass ends round: the skin narrows into a dome and its maggots lie across it
			const float Dome = bCap ? FMath::Clamp((T - 0.62f) / 0.38f, 0.0f, 1.0f) : 0.0f;
			const FVector Place = FMath::Lerp(From, To, T) + Out * Radius * Random.FRandRange(0.72f, 1.05f) * FMath::Sqrt(FMath::Max(1.0f - Dome * Dome, 0.06f));
			// Boris 02.12.2026: no stiff maggots standing off. Most lie along the limb, flat on it, and flow with it; a few
			// wind around it at a slant (a straight maggot across a thin limb would stick out at both ends)
			FVector Heading = Axis.RotateAngleAxis(Random.FRand() < 0.75f ? Random.FRandRange(-28.0f, 28.0f) : Random.FRandRange(-70.0f, 70.0f), Out);
			// at the joints they reach over into the next limb; lying along it they would stand off when the limb bends, so
			// there they wind across it, a little shorter
			const float Joint = FMath::Clamp(FMath::Max(0.1f - T, T - 0.9f) / 0.22f, 0.0f, 1.0f);
			if (Dome > 0.0f || Joint > 0.3f)
			{
				Heading = FVector::CrossProduct(Axis, Out).GetSafeNormal().RotateAngleAxis(Random.FRandRange(-35.0f, 35.0f), Out);
			}
			FVector Lift = FVector::ZeroVector;
			if (Random.FRand() < ReachShare)
			{
				Heading = (Out * 1.4f + Axis * Random.FRandRange(-0.6f, 0.6f) + FVector(0.0f, 0.0f, Random.FRandRange(-0.3f, 0.5f))).GetSafeNormal();
				Lift = Heading * StrandMeshLength * 0.35f;
			}
			// across a thin limb they are a little shorter, so they hug it
			const float Scale = BaseScale * Random.FRandRange(0.8f, 1.2f);
			const float Short = FMath::Clamp(Radius / 9.0f, 0.65f, 1.0f) * (1.0f - 0.35f * Joint);
			const FTransform World(FRotationMatrix::MakeFromXZ(Heading, Out).Rotator(), Place + Lift * Scale, FVector(Scale * Short, Scale * 1.15f, Scale * 1.15f));
			Strands.Add(World.GetRelativeTransform(Space));
		}
		Sleeve->SetMaterial(0, Strand->GetMaterial(0));
		Sleeves.Add(Sleeve);
		SleeveBones.Add(Parent);
		// the limb's axis in the sleeve's own frame: the mass swirls about it
		SleeveAxes.Add(Space.InverseTransformVectorNoScale(Axis).GetSafeNormal());
		SleeveReach.Add(FVector::Dist(From, Body->Bounds.Origin + FVector(0.0f, 0.0f, Body->Bounds.BoxExtent.Z * 0.45f)));
		Full.Add(Strands);
	}
	if (HeadBone == NAME_None)
	{
		HeadBone = Body->GetBoneName(FMath::Min(1, Body->GetNumBones() - 1));
	}

	// The heart of the mass: the bone closest to the middle of the chest (on a lying ant: the middle of its body)
	{
		const FVector Chest = Body->Bounds.Origin + FVector(0.0f, 0.0f, Body->Bounds.BoxExtent.Z * 0.45f);
		float Best = UE_BIG_NUMBER;
		for (int32 BoneIndex = 0; BoneIndex < Body->GetNumBones(); ++BoneIndex)
		{
			const FName Bone = Body->GetBoneName(BoneIndex);
			if (SkipBone(Bone.ToString()))
			{
				continue;
			}
			const float Distance = FVector::DistSquared(Body->GetBoneLocation(Bone), Chest);
			if (Distance < Best)
			{
				Best = Distance;
				HeartBone = Bone;
			}
		}
		BodyRadius = FMath::Clamp(FMath::Min(Body->Bounds.BoxExtent.X, Body->Bounds.BoxExtent.Y) * 0.55f, 15.0f, 90.0f);
	}
	// The cycle: maggots that spring from the heart, run down, drop off and crawl back (world space, moved every frame)
	Cycle = MakeWorms(Owner, Owner->GetRootComponent(), NAME_None, FMath::RoundToInt(150 * DensityScale), true);

	// Two small red eyes smouldering out of the mass at the front of the head
	UMaterialInterface* Core = nullptr;
	UMaterialInterface* Glow = nullptr;
	VaelEffects::LoadLookMaterials(Core, Glow);
	const FVector Head = Body->GetBoneLocation(HeadBone);
	const float HeadSize = FMath::Clamp(BodySize * 0.09f, 5.0f, 30.0f);
	for (const float Sign : { -1.0f, 1.0f })
	{
		UStaticMeshComponent* Eye = VaelEffects::AddLookShape(Owner, Glow, FLinearColor(1.0f, 0.05f, 0.02f), 1.2f);
		Eye->SetUsingAbsoluteScale(true);
		Eye->AttachToComponent(Body, FAttachmentTransformRules::KeepWorldTransform, HeadBone);
		Eye->SetWorldLocation(Head + Owner->GetActorForwardVector() * HeadSize * 1.1f + Owner->GetActorRightVector() * Sign * HeadSize * 0.55f
			+ FVector(0.0f, 0.0f, HeadSize * 0.2f));
		Eye->SetWorldScale3D(FVector(HeadSize * 0.0025f));
		Eye->SetVisibility(true);
		Eyes.Add(Eye);
	}
	Grown = 0.0f;
	Wanted = 1.0f;
	SetComponentTickEnabled(true);
	int32 Total = 0;
	for (const TArray<FTransform>& Strands : Full)
	{
		Total += Strands.Num();
	}
	UE_LOG(LogVael, Log, TEXT("Maden: '%s' is engulfed: %d strands on %d bones, armour %.0f"), *Owner->GetName(), Total, Sleeves.Num(), MaxArmour);
}

void UVaelMadenHuelle::ShowShare(float Share)
{
	if (FMath::IsNearlyEqual(Share, Shown, 0.01f))
	{
		return;
	}
	Shown = Share;
	// Whole, the mass is the body: the skeleton inside is hidden (it still moves the mass). It shows while the maggots pour
	// over it and once they are torn half away or washed off
	if (Body != nullptr)
	{
		Body->SetVisibility(Share < 0.5f || Grown < 0.7f, false);
	}
	for (int32 Index = 0; Index < Sleeves.Num(); ++Index)
	{
		UInstancedStaticMeshComponent* Sleeve = Sleeves[Index];
		if (Sleeve == nullptr)
		{
			continue;
		}
		const TArray<FTransform>& Strands = Full[Index];
		const int32 Keep = FMath::RoundToInt(Strands.Num() * Share);
		TArray<FTransform> Now;
		Now.Reserve(Strands.Num());
		for (int32 Strand = 0; Strand < Strands.Num(); ++Strand)
		{
			FTransform Shown3 = Strands[Strand];
			// Growing in, the maggots pour over the limb one after another; torn off, they are gone
			const float Moment = static_cast<float>(Strand) / FMath::Max(Strands.Num(), 1);
			Shown3.SetScale3D(Strand < Keep ? Strands[Strand].GetScale3D() * FMath::Clamp(Grown * 1.6f - Moment * 0.6f, 0.0f, 1.0f) : FVector::ZeroVector);
			Now.Add(Shown3);
		}
		if (Sleeve->GetInstanceCount() != Now.Num())
		{
			Sleeve->ClearInstances();
			Sleeve->AddInstances(Now, false);
		}
		else
		{
			Sleeve->BatchUpdateInstancesTransforms(0, Now, false, true, true);
		}
	}
	for (UStaticMeshComponent* Eye : Eyes)
	{
		if (Eye != nullptr)
		{
			Eye->SetVisibility(Share > 0.2f);
		}
	}
}

void UVaelMadenHuelle::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	// Floods over the body in well under a second: the mass is quick
	if (Grown < 1.0f)
	{
		Grown = FMath::Min(1.0f, Grown + DeltaTime * 1.6f);
		Shown = -1.0f;
	}
	ShowShare(Wanted);
	TickSlosh(DeltaTime);
	TickCycle(DeltaTime);
	// The eyes smoulder
	const float Time = GetWorld()->GetTimeSeconds();
	for (int32 Index = 0; Index < Eyes.Num(); ++Index)
	{
		if (Eyes[Index] != nullptr)
		{
			VaelEffects::SetLookGlow(Eyes[Index], 0.9f + 0.3f * FMath::Sin(Time * 2.3f + Index));
		}
	}
}

FVector UVaelMadenHuelle::GetHeartLocation() const
{
	return Body != nullptr && HeartBone != NAME_None ? Body->GetBoneLocation(HeartBone) : GetHeadLocation();
}

FVector UVaelMadenHuelle::GetGroundLocation() const
{
	// the model's origin is at its feet (it only turns about them when it sways)
	return Body != nullptr ? Body->GetComponentLocation() : (GetOwner() != nullptr ? GetOwner()->GetActorLocation() : FVector::ZeroVector);
}

void UVaelMadenHuelle::TickSlosh(float DeltaTime)
{
	const AActor* Owner = GetOwner();
	if (Owner == nullptr || Body == nullptr || DeltaTime <= 0.0f)
	{
		return;
	}
	// The mass is heavy and loose on the body: when the body speeds up, stops or turns it swings behind it like water in a
	// bucket and settles again (a damped spring driven by the body's acceleration)
	const FVector Location = Owner->GetActorLocation();
	const FVector Velocity = bHasLast ? (Location - LastLocation) / DeltaTime : FVector::ZeroVector;
	const FVector Accel = bHasLast ? ((Velocity - LastVelocity) / DeltaTime).GetClampedToMaxSize(2500.0f) : FVector::ZeroVector;
	LastLocation = Location;
	LastVelocity = Velocity;
	bHasLast = true;
	const float Step = FMath::Min(DeltaTime, 0.05f);
	SloshVelocity += (-Accel * 0.9f - Slosh * 55.0f - SloshVelocity * 4.5f) * Step;
	Slosh = (Slosh + SloshVelocity * Step).GetClampedToMaxSize(30.0f);

	// The sleeves swing with it, the more the higher they hang
	const float Ground = GetGroundLocation().Z;
	const float Height = FMath::Max(GetHeartLocation().Z - Ground, 30.0f);
	// Boris 02.12.2026: no fixed form, a pulsing, flowing surge around the frame. Each sleeve swirls about its limb, back
	// and forth and on, and swells with the beat that runs out from the heart (cheap: one transform per limb, not per maggot)
	const float Now = GetWorld()->GetTimeSeconds();
	const float Beat = Now * (1.3f + 1.2f * Gather);
	for (int32 Index = 0; Index < Sleeves.Num() && Index < SleeveBones.Num() && Index < SleeveAxes.Num(); ++Index)
	{
		if (Sleeves[Index] != nullptr)
		{
			const FVector Socket = Body->GetSocketLocation(SleeveBones[Index]);
			const float Share = FMath::Clamp((Socket.Z - Ground) / Height, 0.0f, 1.3f);
			const float Side = Index % 2 == 0 ? 1.0f : -1.0f;
			const float Swirl = Side * (Now * 14.0f + 32.0f * FMath::Sin(Now * 1.7f + Index * 0.9f)) + Slosh.Size() * 2.0f * Side;
			// the beat: a swell that leaves the heart and runs out along the body to the hands and feet
			const float Pulse = FMath::Pow(0.5f + 0.5f * FMath::Sin(UE_TWO_PI * (Beat - SleeveReach[Index] / 90.0f)), 3.0f);
			Sleeves[Index]->SetWorldLocation(Socket + Slosh * Share);
			Sleeves[Index]->SetRelativeRotation(FQuat(SleeveAxes[Index], FMath::DegreesToRadians(Swirl)));
			Sleeves[Index]->SetRelativeScale3D(FVector(1.0f + (0.05f + 0.06f * Gather) * Pulse));
		}
	}
}

void UVaelMadenHuelle::TickCycle(float DeltaTime)
{
	const AActor* Owner = GetOwner();
	if (Cycle == nullptr || Owner == nullptr || Body == nullptr)
	{
		return;
	}
	// Gathered for a blow it runs faster and the fountain springs higher and heavier
	CycleTime += DeltaTime * (1.0f + 1.4f * Gather);
	const float Heavy = 1.0f + 1.6f * Gather;
	const float Running = Wanted * FMath::Clamp(Grown * 1.5f - 0.5f, 0.0f, 1.0f);
	const FVector Heart = GetHeartLocation();
	const FVector Ground = GetGroundLocation();
	const float HeartHeight = FMath::Max(Heart.Z - Ground.Z, 25.0f);
	const float Yaw = Owner->GetActorRotation().Yaw;
	const float Radius = BodyRadius;
	// Boris 02.12.2026: no stiff maggots flying off: the fountain wells up and spills over the shoulders close to the body,
	// a surge rather than a jet; gathered for a blow it swells higher
	const float Rise = 8.0f + 16.0f * (Heavy - 1.0f) + 6.0f;
	const FVector Up = FVector::UpVector;

	// One maggot's place along the cycle at T (0-1)
	const auto Out = [Yaw](float Degrees) { return FRotator(0.0f, Yaw + Degrees, 0.0f).Vector(); };
	const auto Place = [&](float T, float Angle, float Seed) -> FVector
	{
		const float DropReach = Radius * (1.7f + 0.9f * Seed);
		const float Low = HeartHeight * 0.3f;
		if (T < 0.16f)
		{
			// out of the heart, up and over like a fountain onto the shoulders
			const float S = T / 0.16f;
			const FVector From = Heart + Out(Angle) * Radius * 0.2f + Up * 6.0f;
			const FVector To = Ground + Out(Angle) * Radius * 0.9f + Up * (HeartHeight + 10.0f);
			const float Arc = 4.0f * S * (1.0f - S);
			return FMath::Lerp(From, To, S) + Up * Rise * Arc + Out(Angle) * Radius * 0.2f * (Heavy - 1.0f) * Arc;
		}
		if (T < 0.42f)
		{
			// running down over the body, winding a little
			const float S = (T - 0.16f) / 0.26f;
			return Ground + Out(Angle + 40.0f * S) * Radius * 0.9f + Up * FMath::Lerp(HeartHeight + 10.0f, Low, FMath::InterpEaseIn(0.0f, 1.0f, S, 1.4f));
		}
		if (T < 0.5f)
		{
			// dropping off, out and down to the ground
			const float S = (T - 0.42f) / 0.08f;
			return Ground + Out(Angle + 40.0f) * FMath::Lerp(Radius * 0.9f, DropReach, S) + Up * (2.0f + Low * (1.0f - S * S));
		}
		if (T < 0.86f)
		{
			// crawling back over the ground in little wriggles
			const float S = (T - 0.5f) / 0.36f;
			const float Wriggle = 18.0f * FMath::Sin(S * 9.0f + Seed * 6.0f);
			return Ground + Out(Angle + 40.0f + Wriggle * (1.0f - S)) * FMath::Lerp(DropReach, Radius * 0.6f, S) + Up * 2.5f;
		}
		// climbing in at the feet, back up to the heart inside
		const float S = (T - 0.86f) / 0.14f;
		return Ground + Out(Angle + 40.0f) * Radius * 0.6f * (1.0f - S) + Up * (2.5f + 30.0f * S);
	};

	const int32 Count = Cycle->GetInstanceCount();
	TArray<FTransform> Now;
	Now.Reserve(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const uint32 Hash = ::GetTypeHash(static_cast<uint32>(Index) * 2654435761u + 77u);
		const float Seed = static_cast<float>(Hash % 1000) / 1000.0f;
		const float Period = 2.6f + 1.2f * static_cast<float>((Hash >> 10) % 1000) / 1000.0f;
		const float Angle = static_cast<float>((Hash >> 4) % 360);
		const float T = FMath::Fractional(CycleTime / Period + Seed);
		const float Next = FMath::Fractional(T + 0.004f);
		FVector Here = Place(T, Angle, Seed);
		FVector Ahead = Place(Next, Angle, Seed);
		// the higher on the body, the more it swings with the mass
		Here += Slosh * FMath::Clamp((Here.Z - Ground.Z) / HeartHeight, 0.0f, 1.3f);
		Ahead += Slosh * FMath::Clamp((Ahead.Z - Ground.Z) / HeartHeight, 0.0f, 1.3f);
		const float Climb = T >= 0.86f ? 1.0f - (T - 0.86f) / 0.14f : 1.0f;
		// as many run as the armour still holds
		const bool bOn = Seed < Running;
		const FVector Heading = (Ahead - Here).GetSafeNormal();
		Now.Add(FTransform(Heading.IsNearlyZero() ? FRotator::ZeroRotator : Heading.Rotation(), Here, FVector((bOn ? 0.85f : 0.0f) * Climb)));
	}
	Cycle->BatchUpdateInstancesTransforms(0, Now, true, true, true);
}

float UVaelMadenHuelle::GetAbsorbedShare() const
{
	return Armour > 0.0f ? UVaelMadenSettings::Get()->HostArmourTakes : 0.0f;
}

void UVaelMadenHuelle::TakeHit(float DamageThrough)
{
	if (Armour <= 0.0f)
	{
		return;
	}
	const UVaelMadenSettings* Settings = UVaelMadenSettings::Get();
	const float Takes = Settings->HostArmourTakes;
	const float Taken = DamageThrough * Takes / FMath::Max(1.0f - Takes, 0.05f);
	Armour = FMath::Max(0.0f, Armour - Taken);
	ArmourSinceShed += Taken;
	const float Step = MaxArmour * Settings->ShedEveryShare;
	while (Step > 0.0f && ArmourSinceShed >= Step)
	{
		ArmourSinceShed -= Step;
		Shed(Settings->MaggotsPerShed);
	}
	// Never quite bare while it lives: the last of the mass clings on
	Wanted = 0.25f + 0.75f * GetArmourShare();
}

void UVaelMadenHuelle::Shed(int32 Count)
{
	AActor* Owner = GetOwner();
	if (Owner == nullptr || Count <= 0)
	{
		return;
	}
	const FVector Out = FVector(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f), 0.0f).GetSafeNormal() * 220.0f;
	FVector Origin;
	FVector Extent;
	Owner->GetActorBounds(true, Origin, Extent);
	UVaelMaden::SpawnSwarm(GetWorld(), FVector(Origin.X, Origin.Y, Origin.Z - Extent.Z) + Out * 0.3f, Count, Out);
	UE_LOG(LogVael, Log, TEXT("Maden: %d fall off '%s', armour %.0f of %.0f"), Count, *Owner->GetName(), Armour, MaxArmour);
}

void UVaelMadenHuelle::WashOff()
{
	if (Armour <= 0.0f && Wanted <= 0.05f)
	{
		return;
	}
	Armour = 0.0f;
	Wanted = 0.0f;
	UE_LOG(LogVael, Log, TEXT("Maden: water washes the mass off '%s'"), *GetNameSafe(GetOwner()));
}

void UVaelMadenHuelle::ReleaseOnDeath()
{
	if (Wanted > 0.05f)
	{
		Shed(FMath::Max(2, FMath::RoundToInt(UVaelMadenSettings::Get()->MaggotsPerShed * 1.5f * Wanted)));
	}
	Armour = 0.0f;
	Wanted = 0.0f;
}

FVector UVaelMadenHuelle::GetHeadLocation() const
{
	return Body != nullptr && HeadBone != NAME_None ? Body->GetBoneLocation(HeadBone) : (GetOwner() != nullptr ? GetOwner()->GetActorLocation() : FVector::ZeroVector);
}

void UVaelMadenHuelle::OnUnregister()
{
	for (UInstancedStaticMeshComponent* Sleeve : Sleeves)
	{
		if (Sleeve != nullptr)
		{
			Sleeve->DestroyComponent();
		}
	}
	Sleeves.Reset();
	if (Body != nullptr)
	{
		Body->SetVisibility(true, false);
	}
	if (Cycle != nullptr)
	{
		Cycle->DestroyComponent();
		Cycle = nullptr;
	}
	for (UStaticMeshComponent* Eye : Eyes)
	{
		if (Eye != nullptr)
		{
			Eye->DestroyComponent();
		}
	}
	Eyes.Reset();
	Super::OnUnregister();
}
