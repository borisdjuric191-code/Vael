// Copyright Epic Games, Inc. All Rights Reserved.

// Stage II of the engineer's sets (Boris 26.11.), worn whole like stage I and keeping all of it:
//   Glutkrone (Schwarzglut II, Glutkoenigin): fire fills brood chambers, a full one lays a heat-seeking Glutei; the rolling
//     Panzerkugel lays them along its way; fire on the ground heals instead of burning (Glutbad); the Brutbuechse, a pressure
//     sack of slag pellets without powder, takes the place of the sling.
//   Aschenjaeger II (Harpyien-Aelteste, wind): the dodge held becomes the Drehtanz; every turn makes him faster, the sickles
//     circle wider and cut; an attack lets go a Klingenteufel; from eight turns a tornado grows round him, and letting go of
//     the dodge then sends it off as the Aschenteufel. Too long a dance without letting go makes him dizzy. Players untouched.

#include "Engineer/VaelEngineerComponent.h"
#include "Combat/VaelCharacterBase.h"
#include "Combat/VaelCombatStatics.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engineer/VaelEngineerShot.h"
#include "Engineer/VaelDoubleSickle.h"
#include "Engineer/VaelFeatherStorm.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Combat/VaelHitFeedbackSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engineer/VaelEngineerStage2Actors.h"
#include "EngineUtils.h"
#include "Magic/VaelGroundArea.h"
#include "Magic/VaelMagicSettings.h"
#include "Magic/VaelSpellEffects.h"
#include "HAL/IConsoleManager.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Player/VaelCharacter.h"
#include "UI/VaelCombatTextSubsystem.h"
#include "Vael.h"
#include "VaelAssets.h"

#define LOCTEXT_NAMESPACE "VaelEngineerStage2"

namespace
{
	/** Heat for one Glutei (fire damage dealt counts whole, taken half), most eggs at once, damage of an egg's burst */
	constexpr float HeatPerEgg = 60.0f;
	constexpr int32 MaxEggs = 4;
	constexpr float EggDamage = 30.0f;
	/** Seconds between eggs the Panzerkugel lays */
	constexpr float BallEggEvery = 1.0f;
	/** Life a second the Glutbad gives him while he stands in fire */
	constexpr float GlutbadHeal = 6.0f;
	/** The Brutbuechse: pellets in the sack, seconds for one more (half by a fire), damage, speed, spread of the clutch */
	constexpr int32 BroodPelletsMax = 6;
	constexpr float BroodRefill = 0.7f;
	constexpr float BroodDamage = 20.0f;
	constexpr float BroodSpeed = 2600.0f;
	constexpr float BroodClutchSpread = 7.0f;
	constexpr float BroodHoldForClutch = 0.35f;
	/** The heat of the Glutkrone (Boris 11.12.): what his hits give (of their damage; fire twice), what hits on him give (fire
	 *  twice), how long it holds before it cools and how fast it cools then (heat of 60 a second) */
	constexpr float HeatFromHit = 0.5f;
	constexpr float HeatFromFire = 1.0f;
	constexpr float HeatHoldSeconds = 6.0f;
	constexpr float HeatCoolRate = 1.0f;
	/** Fires round him he draws into his plates: how far, how long one takes, heat a second while it flows */
	constexpr float FireDrawRange = 450.0f;
	constexpr float FireDrawSeconds = 2.0f;
	constexpr float FireDrawHeat = 9.0f;
	/** The stem on the sack of his left forearm, in the space of the Glutkrone's arm piece (cm, Blender: x right, y back, z up) */
	const FVector SackStemTip(61.0f, -38.0f, 118.0f);
	/** The Drehtanz: seconds after the dodge before it starts, turns a second (rising with the stacks), most stacks, speed per
	 *  stack, turns for the tornado, blade ring radius, how often the blades cut, tornado radius and pull, devil cooldown,
	 *  seconds before dizziness and how long it lasts */
	constexpr float WhirlDelay = 0.3f;
	constexpr float WhirlTurnRate = 1.4f;
	constexpr int32 WhirlStacksMax = 10;
	constexpr float WhirlSpeedPerStack = 0.04f;
	constexpr int32 TornadoStacks = 8;
	constexpr float WhirlRing = 130.0f;
	constexpr float WhirlCutEvery = 0.35f;
	constexpr float Stage2WhirlDamage = 8.0f;
	constexpr float TornadoRadius = 380.0f;
	constexpr float TornadoPull = 220.0f;
	constexpr float DevilEvery = 0.8f;
	constexpr float DevilDamage = 10.0f;
	constexpr float BigDevilDamage = 16.0f;
	constexpr float WhirlDizzyAfter = 8.0f;
	constexpr float DizzySeconds = 1.2f;
}

bool UVaelEngineerComponent::UsesBroodGun() const
{
	const AVaelCharacter* Player = GetPlayer();
	return Player != nullptr && Player->IsEngineer() && GetSetStage(TEXT("Schwarzglut")) >= 2;
}

int32 UVaelEngineerComponent::GetEggsAlive() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AActor>& Egg : GlutEggs)
	{
		Count += Egg.IsValid() ? 1 : 0;
	}
	return Count;
}

bool UVaelEngineerComponent::IsDizzy() const
{
	return Now() < DizzyUntil;
}

void UVaelEngineerComponent::AddBroodHeat(float Heat)
{
	if (GetSetStage(TEXT("Schwarzglut")) < 2 || Heat <= 0.0f)
	{
		return;
	}
	BroodHeat += Heat / HeatPerEgg;
	LastHeatGain = Now();
	while (BroodHeat >= 1.0f)
	{
		BroodHeat -= 1.0f;
		// the sting strikes it into the ground (26.11.); without the sting it is laid behind him
		if (HasSting())
		{
			++PendingStrikes;
			continue;
		}
		const AActor* Owner = GetOwner();
		LayGlutEgg(Owner->GetActorLocation() - Owner->GetActorForwardVector() * 70.0f);
	}
}

int32 UVaelEngineerComponent::GetHeatStage() const
{
	const float Heat = BroodHeat * HeatPerEgg;
	return Heat > 40.0f ? 3 : Heat > 20.0f ? 2 : 1;
}

float UVaelEngineerComponent::GetSackAim() const
{
	// up with the first shot, held while he keeps shooting, down again a little after the last
	const float Since = Now() - LastSackShot;
	return Since < 0.0f ? 0.0f : 1.0f - FMath::SmoothStep(0.7f, 1.1f, Since);
}

float UVaelEngineerComponent::GetSackKick() const
{
	const float Since = Now() - LastSackShot;
	return Since >= 0.0f && Since < 0.3f ? 1.0f - Since / 0.3f : 0.0f;
}

FVector UVaelEngineerComponent::GetSackMuzzle()
{
	AVaelCharacter* Player = GetPlayer();
	USkeletalMeshComponent* Arms = GlutpanzerBodies.IsValidIndex(2) && GlutpanzerBodies[2] != nullptr && GlutpanzerBodies[2]->IsVisible() ? GlutpanzerBodies[2].Get() : nullptr;
	const int32 Hand = Arms != nullptr ? Arms->GetBoneIndex(TEXT("hand_l")) : INDEX_NONE;
	if (Hand == INDEX_NONE)
	{
		return Player->GetActorLocation() + Player->GetActorForwardVector() * 50.0f + FVector(0.0f, 0.0f, 30.0f);
	}
	// the tip in the hand's own space, from the rest pose of the piece (the hand carries the sack as the arm moves)
	if (!bSackMuzzleKnown)
	{
		const FReferenceSkeleton& Ref = Arms->GetSkeletalMeshAsset()->GetRefSkeleton();
		FTransform HandRest = FTransform::Identity;
		for (int32 Bone = Hand; Bone != INDEX_NONE; Bone = Ref.GetParentIndex(Bone))
		{
			HandRest = HandRest * Ref.GetRefBonePose()[Bone];
		}
		// the import may have turned Blender's y round: the hand lies forward (-y in Blender), so does the stem
		const FVector Rest = HandRest.GetLocation();
		const FVector Tip(SackStemTip.X * FMath::Sign(Rest.X), FMath::Abs(SackStemTip.Y) * FMath::Sign(Rest.Y), SackStemTip.Z);
		SackMuzzleLocal = HandRest.InverseTransformPosition(Tip);
		bSackMuzzleKnown = true;
		UE_LOG(LogVael, Display, TEXT("Glutkrone: sack stem at %s in the hand (hand rest %s)"), *SackMuzzleLocal.ToCompactString(), *Rest.ToCompactString());
	}
	return Arms->GetBoneTransform(Hand).TransformPosition(SackMuzzleLocal);
}

void UVaelEngineerComponent::TickFireAbsorb(float DeltaTime, const FVector& Chest, const FRotator& Yaw)
{
	// The plates drink the fires round him (Boris 11.12.): each fire in reach flows into him as glowing drops for a while, its
	// heat filling the chamber, then it is gone. A burst Glutei leaves such a fire, so the round goes on
	const AActor* Owner = GetOwner();
	const FVector Here = Owner->GetActorLocation();
	int32 Flowing = 0;
	for (TActorIterator<AVaelGroundArea> It(GetWorld()); It; ++It)
	{
		AVaelGroundArea* Area = *It;
		if (Area->GetElement() != EVaelElement::Fire || Area->IsActorBeingDestroyed() || FVector::Dist2D(Area->GetActorLocation(), Here) > FireDrawRange + Area->GetRadius() * 0.5f)
		{
			continue;
		}
		float& Drawn = FireAbsorb.FindOrAdd(Area);
		Drawn += DeltaTime;
		++Flowing;
		AddBroodHeat(FireDrawHeat * DeltaTime);
		// the drops: from anywhere on the fire up into his chest
		if (Puffs.Num() > 0 && FMath::FRand() < DeltaTime * 30.0f)
		{
			const int32 Free = PuffAge.IndexOfByPredicate([](float Age) { return Age < 0.0f; });
			if (Free != INDEX_NONE)
			{
				const FVector Start = Area->GetActorLocation() + FVector(FMath::VRand().GetSafeNormal2D() * FMath::FRandRange(0.0f, Area->GetRadius() * 0.7f)) + FVector(0.0f, 0.0f, 10.0f);
				PuffAge[Free] = 0.0f;
				PuffKind[Free] = 3;
				PuffFrom[Free] = Yaw.UnrotateVector(Start - Chest);
				PuffDrift[Free] = FMath::VRand() * 25.0f;
				PuffLife[Free] = FMath::FRandRange(0.5f, 0.8f);
			}
		}
		if (Drawn >= FireDrawSeconds)
		{
			const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();
			VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->SteamEffect), Area->GetActorLocation(), FRotator::ZeroRotator, FLinearColor(0.45f, 0.4f, 0.38f), 60.0f);
			UE_LOG(LogVael, Display, TEXT("Glutkrone: drew a fire into the plates, heat now %.0f"), BroodHeat * HeatPerEgg);
			FireAbsorb.Remove(Area);
			Area->Destroy();
		}
	}
	for (auto It = FireAbsorb.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	AbsorbFlow = FMath::FInterpTo(AbsorbFlow, static_cast<float>(Flowing), DeltaTime, 6.0f);
}

void UVaelEngineerComponent::LayGlutEgg(const FVector& At)
{
	GlutEggs.RemoveAll([](const TWeakObjectPtr<AActor>& Egg) { return !Egg.IsValid(); });
	if (GlutEggs.Num() >= MaxEggs)
	{
		return;
	}
	FHitResult Hit;
	const bool bGround = GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0.0f, 0.0f, 100.0f), At - FVector(0.0f, 0.0f, 400.0f), ECC_Visibility);
	const FVector Spot = (bGround ? Hit.ImpactPoint : At - FVector(0.0f, 0.0f, 80.0f)) + FVector(0.0f, 0.0f, 14.0f);
	if (AVaelGlutEgg* Egg = AVaelGlutEgg::Lay(this, Spot, EggDamage * GetDamageScale() * GetTierScale()))
	{
		GlutEggs.Add(Egg);
		++EggsLaid;
		const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();
		VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->DustBurstEffect), Spot, FRotator::ZeroRotator, FLinearColor(1.0f, 0.45f, 0.1f), 45.0f);
		UVaelCombatTextSubsystem::PostReaction(GetOwner(), LOCTEXT("EggLaid", "Glutei"));
	}
}

AVaelDoubleSickle* UVaelEngineerComponent::GetFlyingSickle() const
{
	for (const TWeakObjectPtr<AVaelDoubleSickle>& Each : FlyingSickles)
	{
		if (Each.IsValid())
		{
			return Each.Get();
		}
	}
	return nullptr;
}

int32 UVaelEngineerComponent::GetSicklesOut() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AVaelDoubleSickle>& Each : FlyingSickles)
	{
		Count += Each.IsValid() ? 1 : 0;
	}
	return Count;
}

void UVaelEngineerComponent::TickSickleBand()
{
	// Two Doppelsicheln out at once (Boris 26.11.: "die 2 hin und her"): between them a band of whirling ash cuts what stands on
	// the line from one to the other; in the Aschenjaeger II the wind makes it a gale
	TArray<AVaelDoubleSickle*> Out;
	for (const TWeakObjectPtr<AVaelDoubleSickle>& Each : FlyingSickles)
	{
		if (Each.IsValid())
		{
			Out.Add(Each.Get());
		}
	}
	if (Out.Num() < 2 || Now() < NextBandCut)
	{
		return;
	}
	NextBandCut = Now() + 0.3f;
	const bool bGale = GetSetStage(TEXT("Aschenjaeger")) >= 2;
	const FVector A = Out[0]->GetActorLocation();
	const FVector B = Out[1]->GetActorLocation();
	const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();
	for (int32 Step = 1; Step <= 3; ++Step)
	{
		VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->SteamEffect), FMath::Lerp(A, B, Step / 4.0f), FRotator::ZeroRotator,
			FLinearColor(0.4f, 0.38f, 0.36f), bGale ? 50.0f : 30.0f);
	}
	for (AVaelCharacterBase* Enemy : EnemiesAround((A + B) * 0.5f, FVector::Dist2D(A, B) * 0.5f + 80.0f))
	{
		const FVector Closest = FMath::ClosestPointOnSegment(Enemy->GetActorLocation(), A, B);
		if (FVector::Dist2D(Closest, Enemy->GetActorLocation()) > (bGale ? 90.0f : 55.0f) + Enemy->GetSimpleCollisionRadius() * 0.5f)
		{
			continue;
		}
		++BandCuts;
		ApplyHit(Enemy, Closest, (bGale ? 9.0f : 6.0f) * GetDamageScale() * GetTierScale(), VaelEngineerGear::Standard, Closest, NAME_None);
	}
}

void UVaelEngineerComponent::TickStage2(float DeltaTime)
{
	TickSickleBand();
	// the sting is looked for again while the Glutkrone is on and it is not there yet (the body may come after the armour)
	const bool bGlutkrone = GetSetStage(TEXT("Schwarzglut")) >= 2;
	if (bGlutkrone != HasSting() && Now() >= NextStingLook)
	{
		NextStingLook = Now() + 0.5f;
		UpdateSting();
	}
	if (GetSetStage(TEXT("Schwarzglut")) >= 2)
	{
		TickGlutkrone(DeltaTime);
	}
	else if (ChestSteam.Num() > 0 || Threads.Num() > 0 || Puffs.Num() > 0)
	{
		for (UNiagaraComponent* Each : ChestSteam)
		{
			if (Each != nullptr)
			{
				Each->DestroyComponent();
			}
		}
		ChestSteam.Reset();
		for (UStaticMeshComponent* Piece : Threads)
		{
			if (Piece != nullptr)
			{
				Piece->DestroyComponent();
			}
		}
		Threads.Reset();
		for (UStaticMeshComponent* Piece : Puffs)
		{
			if (Piece != nullptr)
			{
				Piece->DestroyComponent();
			}
		}
		Puffs.Reset();
		SteamShown[0] = SteamShown[1] = SteamShown[2] = 0.0f;
	}
	if (GetSetStage(TEXT("Aschenjaeger")) >= 2 || bWhirling)
	{
		TickWhirl(DeltaTime);
	}
}

namespace
{
	/** The breath of the brood (11.12., Boris: "wie Dampf, dünne, feine Stränge"): out of the Glutkrone's chest, by the heat in the
	 *  brood chamber (0..60 for one Glutei): thin strands always, more of them up to 20; from 21 smoke with them; from 41 to the
	 *  birth of the egg a red-orange smoke that wraps the chest */
	constexpr float SteamHeatFull = 60.0f;
	/** Where each one sits (actor frame from the chest bone: forward, right, up, cm), which system, and its share: 0 strand, 1 smoke, 2 wrap */
	struct FSteamVent { FVector Offset; int32 Kind; };
	const FSteamVent SteamVents[] = {
		{ FVector(42.0f, 0.0f, -26.0f), 0 },
		{ FVector(38.0f, -16.0f, -14.0f), 0 },
		{ FVector(38.0f, 16.0f, -14.0f), 0 },
		{ FVector(40.0f, 8.0f, -36.0f), 0 },
	};
	/** The geyser puffs come out of the gaps of the armour (Boris 11.12.: "mehr wirklich aus den Lücken der Rüstung"): the
	 *  collar, the seams between the chest and the shoulder plates, the flanks under the arms and the belt. Each at a bone of
	 *  his body, set off in the actor frame (forward, right, up, cm), so they start inside the plates and come out through
	 *  the gap; kind 1 the smoke from 21, kind 2 the red-orange from 41 */
	struct FGapVent { const TCHAR* Bone; FVector Offset; int32 Kind; };
	const FGapVent GapVents[] = {
		{ TEXT("neck_01"), FVector(7.0f, 0.0f, 2.0f), 1 },
		{ TEXT("neck_01"), FVector(-5.0f, -9.0f, 0.0f), 1 },
		{ TEXT("neck_01"), FVector(-5.0f, 9.0f, 0.0f), 1 },
		{ TEXT("upperarm_l"), FVector(0.0f, 4.0f, 7.0f), 1 },
		{ TEXT("upperarm_r"), FVector(0.0f, -4.0f, 7.0f), 1 },
		{ TEXT("spine_03"), FVector(0.0f, -22.0f, 2.0f), 1 },
		{ TEXT("spine_03"), FVector(0.0f, 22.0f, 2.0f), 1 },
		{ TEXT("neck_01"), FVector(6.0f, -6.0f, 0.0f), 2 },
		{ TEXT("neck_01"), FVector(6.0f, 6.0f, 0.0f), 2 },
		{ TEXT("upperarm_l"), FVector(4.0f, 2.0f, 4.0f), 2 },
		{ TEXT("upperarm_r"), FVector(4.0f, -2.0f, 4.0f), 2 },
		{ TEXT("spine_03"), FVector(6.0f, -20.0f, -4.0f), 2 },
		{ TEXT("spine_03"), FVector(6.0f, 20.0f, -4.0f), 2 },
		{ TEXT("spine_01"), FVector(18.0f, -10.0f, 0.0f), 2 },
		{ TEXT("spine_01"), FVector(18.0f, 10.0f, 0.0f), 2 },
	};

	/** The threads (kind 0 vents): drawn ourselves, as thin see-through glow, since the smoke sprites only scatter into dots.
	 *  Each grows out of its seam, swaying wider the higher it rises, then lets go and fades */
	constexpr int32 ThreadSegments = 10;
	constexpr int32 ThreadPool = 12;
	constexpr float ThreadLife = 1.5f;
	constexpr float ThreadRise = 42.0f;
	constexpr float ThreadSpacing = 6.5f;
	constexpr float ThreadWidth = 1.2f;
	const FLinearColor ThreadColor(0.7f, 0.12f, 0.04f);
	/** The puffs of the geyser (kinds 1 smoke, 2 red-orange round the chest): per second at full, size in cm, colour, glow */
	constexpr int32 PuffPool = 120;
	const float PuffRate[2] = { 70.0f, 120.0f };
	/** (the third kind: the drops of a fire he draws into his plates) */
	const float PuffSize[3] = { 3.2f, 4.6f, 5.5f };
	const FLinearColor PuffTint[3] = { FLinearColor(0.42f, 0.13f, 0.06f), FLinearColor(1.0f, 0.34f, 0.08f), FLinearColor(1.0f, 0.45f, 0.1f) };
	const float PuffGlow[3] = { 0.4f, 0.5f, 0.9f };
	TAutoConsoleVariable<float> PuffTuneRate(TEXT("vael.Dampf.Rate"), 1.0f, TEXT("Chest puffs of the Glutkrone: rate factor"));
	TAutoConsoleVariable<float> PuffTuneSize(TEXT("vael.Dampf.Size"), 1.0f, TEXT("Chest puffs of the Glutkrone: size factor"));
	TAutoConsoleVariable<float> PuffTuneGlow(TEXT("vael.Dampf.Glow"), 1.0f, TEXT("Chest puffs of the Glutkrone: glow factor"));
	TAutoConsoleVariable<float> ThreadGlow(TEXT("vael.Dampf.Faden"), 0.45f, TEXT("Chest threads of the Glutkrone: glow"));

	/** The colossus' steps: foot bone heights over the ground (cm) that count as lifted and as set down, and the shake of a step */
	constexpr float ColossusFootUp = 20.0f;
	constexpr float ColossusFootDown = 9.0f;
	constexpr float ColossusStepShake = 0.16f;
}

void UVaelEngineerComponent::TickChestSteam(float DeltaTime)
{
	AVaelCharacter* Player = GetPlayer();
	USkeletalMeshComponent* Body = Player != nullptr ? Player->GetMesh() : nullptr;
	const bool bShow = Body != nullptr && !Player->IsDowned() && !IsBall() && Body->GetBoneIndex(TEXT("spine_05")) != INDEX_NONE;
	// the heat in the chamber as Boris counts it, 0..60
	const float Heat = BroodHeat * SteamHeatFull;
	const float Strand = bShow ? 0.35f + 0.65f * FMath::Clamp(Heat / 20.0f, 0.0f, 1.0f) + 0.5f * FMath::Clamp((Heat - 20.0f) / 40.0f, 0.0f, 1.0f) : 0.0f;
	const float Smoke = bShow ? FMath::SmoothStep(20.0f, 26.0f, Heat) * (0.55f + 0.45f * FMath::Clamp((Heat - 20.0f) / 20.0f, 0.0f, 1.0f)) : 0.0f;
	const float Wrap = bShow ? FMath::SmoothStep(40.0f, 46.0f, Heat) * (0.6f + 0.4f * FMath::Clamp((Heat - 40.0f) / 20.0f, 0.0f, 1.0f)) : 0.0f;
	SteamShown[0] = FMath::FInterpTo(SteamShown[0], Strand, DeltaTime, 3.0f);
	SteamShown[1] = FMath::FInterpTo(SteamShown[1], Smoke, DeltaTime, 3.0f);
	SteamShown[2] = FMath::FInterpTo(SteamShown[2], Wrap, DeltaTime, 3.0f);
	const FVector Chest = Body != nullptr && bShow ? Body->GetBoneLocation(TEXT("spine_05")) : FVector::ZeroVector;
	const FRotator Yaw(0.0f, Player != nullptr ? Player->GetActorRotation().Yaw : 0.0f, 0.0f);
	TickChestThreads(DeltaTime, Chest, Yaw, SteamShown[0]);
	if (bShow)
	{
		TickFireAbsorb(DeltaTime, Chest, Yaw);
	}
	TickChestPuffs(DeltaTime, Chest, Yaw);
}

void UVaelEngineerComponent::TickChestPuffs(float DeltaTime, const FVector& Chest, const FRotator& Yaw)
{
	// Smoke like an undersea vent (Boris 11.12.: "weniger lang, kleinere, dichter beieinander, wie ein Unterwassergeysir"):
	// many small puffs that shoot up close behind each other, swell a little and are gone within half a second
	AActor* Owner = GetOwner();
	if (Puffs.Num() == 0 && Owner != nullptr && (SteamShown[1] > 0.03f || SteamShown[2] > 0.03f || FireAbsorb.Num() > 0))
	{
		UMaterialInterface* Core = nullptr;
		UMaterialInterface* Glowing = nullptr;
		VaelEffects::LoadLookMaterials(Core, Glowing);
		for (int32 Index = 0; Index < PuffPool; ++Index)
		{
			UStaticMeshComponent* Piece = VaelEffects::AddLookShape(Owner, Glowing, PuffTint[0], 0.0f, 0.0f);
			Piece->SetUsingAbsoluteLocation(true);
			Piece->SetUsingAbsoluteRotation(true);
			Piece->SetUsingAbsoluteScale(true);
			Piece->ComponentTags.Add(TEXT("VaelKeinZeichen"));
			Puffs.Add(Piece);
		}
		PuffAge.Init(-1.0f, PuffPool);
		PuffKind.Init(1, PuffPool);
		PuffFrom.Init(FVector::ZeroVector, PuffPool);
		PuffDrift.Init(FVector::ZeroVector, PuffPool);
		PuffLife.Init(0.5f, PuffPool);
	}
	if (Puffs.Num() == 0)
	{
		return;
	}
	// new puffs: the smoke from 21, the red-orange round the chest from 41, each the more the hotter
	for (int32 Kind = 1; Kind <= 2; ++Kind)
	{
		PuffClock[Kind - 1] += DeltaTime * PuffRate[Kind - 1] * SteamShown[Kind] * PuffTuneRate.GetValueOnGameThread();
		while (PuffClock[Kind - 1] >= 1.0f)
		{
			PuffClock[Kind - 1] -= 1.0f;
			const int32 Free = PuffAge.IndexOfByPredicate([](float Age) { return Age < 0.0f; });
			if (Free == INDEX_NONE)
			{
				PuffClock[Kind - 1] = 0.0f;
				break;
			}
			// the hotter, the more gaps breathe: the red-orange comes out of all of them, the smoke out of its own
			int32 Vents[UE_ARRAY_COUNT(GapVents)];
			int32 Count = 0;
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(GapVents); ++Index)
			{
				if (GapVents[Index].Kind == Kind || Kind == 2)
				{
					Vents[Count++] = Index;
				}
			}
			const FGapVent& Vent = GapVents[Vents[FMath::RandHelper(Count)]];
			const USkeletalMeshComponent* Body = GetPlayer() != nullptr ? GetPlayer()->GetMesh() : nullptr;
			const FVector Bone = Body != nullptr && Body->GetBoneIndex(Vent.Bone) != INDEX_NONE ? Body->GetBoneLocation(Vent.Bone) : Chest;
			const FVector Offset = Yaw.UnrotateVector(Bone - Chest) + Vent.Offset + FMath::VRand() * 2.0f;
			PuffAge[Free] = 0.0f;
			PuffKind[Free] = Kind;
			// relative to the chest, so they rise out of him also while he walks
			PuffFrom[Free] = Offset;
			// up fast, a little out from the body
			const FVector Out = FVector(Offset.X, Offset.Y, 0.0f).GetSafeNormal();
			PuffDrift[Free] = FVector(0.0f, 0.0f, FMath::FRandRange(95.0f, 140.0f)) + Out * FMath::FRandRange(8.0f, 22.0f) + FMath::VRand() * 6.0f;
			PuffLife[Free] = FMath::FRandRange(0.35f, 0.6f);
		}
	}
	const float Shrink = PuffTuneSize.GetValueOnGameThread();
	for (int32 Index = 0; Index < Puffs.Num(); ++Index)
	{
		UStaticMeshComponent* Piece = Puffs[Index];
		float& Age = PuffAge[Index];
		if (Age < 0.0f)
		{
			Piece->SetVisibility(false);
			continue;
		}
		Age += DeltaTime;
		const float T = Age / PuffLife[Index];
		if (T >= 1.0f)
		{
			Age = -1.0f;
			Piece->SetVisibility(false);
			continue;
		}
		const int32 Kind = PuffKind[Index];
		// they slow as they rise, swell a little and fade; the drops of a fire fly in an arc into his chest and shrink there
		const float Ease = FMath::InterpEaseIn(0.0f, 1.0f, T, 2.0f);
		const FVector Local = Kind == 3
			? FMath::Lerp(PuffFrom[Index], FVector(12.0f, 0.0f, -14.0f), Ease) + FVector(0.0f, 0.0f, 45.0f * FMath::Sin(T * UE_PI)) + PuffDrift[Index] * FMath::Sin(T * UE_PI)
			: PuffFrom[Index] + PuffDrift[Index] * Age * (1.0f - 0.35f * T);
		const float Size = Kind == 3 ? PuffSize[2] * (1.0f - 0.6f * T) * Shrink : PuffSize[Kind - 1] * (0.55f + 0.7f * T) * Shrink;
		Piece->SetVisibility(true);
		Piece->SetWorldLocation(Chest + Yaw.RotateVector(Local));
		Piece->SetWorldScale3D(FVector(Size, Size, Size * 1.25f) / 100.0f);
		if (UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(0)))
		{
			Dynamic->SetVectorParameterValue(VaelEffects::LookColorParameter, PuffTint[Kind - 1]);
		}
		const float Fade = Kind == 3 ? FMath::SmoothStep(0.0f, 0.15f, T) * (1.0f - FMath::SmoothStep(0.85f, 1.0f, T)) : FMath::SmoothStep(0.0f, 0.12f, T) * (1.0f - T) * (1.0f - T);
		VaelEffects::SetLookGlow(Piece, PuffGlow[Kind - 1] * Fade * PuffTuneGlow.GetValueOnGameThread());
	}
}

void UVaelEngineerComponent::TickChestThreads(float DeltaTime, const FVector& Chest, const FRotator& Yaw, float Amount)
{
	AActor* Owner = GetOwner();
	if (Threads.Num() == 0 && Amount > 0.0f && Owner != nullptr)
	{
		UMaterialInterface* Core = nullptr;
		UMaterialInterface* Glowing = nullptr;
		VaelEffects::LoadLookMaterials(Core, Glowing);
		for (int32 Index = 0; Index < ThreadPool * ThreadSegments; ++Index)
		{
			UStaticMeshComponent* Piece = VaelEffects::AddLookShape(Owner, Glowing, ThreadColor, 0.0f, 0.0f);
			Piece->SetUsingAbsoluteLocation(true);
			Piece->SetUsingAbsoluteRotation(true);
			Piece->SetUsingAbsoluteScale(true);
			Piece->ComponentTags.Add(TEXT("VaelKeinZeichen"));
			Threads.Add(Piece);
		}
		ThreadAge.Init(-1.0f, ThreadPool);
		ThreadSeed.Init(0.0f, ThreadPool);
		ThreadVent.Init(0, ThreadPool);
	}
	if (Threads.Num() == 0)
	{
		return;
	}
	// new threads, more the hotter it is: about one a second when cold, four at the birth of the egg
	ThreadClock += DeltaTime * 2.6f * Amount;
	while (ThreadClock >= 1.0f)
	{
		ThreadClock -= FMath::FRandRange(0.6f, 1.0f);
		const int32 Free = ThreadAge.IndexOfByPredicate([](float Age) { return Age < 0.0f; });
		if (Free == INDEX_NONE)
		{
			break;
		}
		ThreadAge[Free] = 0.0f;
		ThreadSeed[Free] = FMath::FRandRange(0.0f, 100.0f);
		int32 Vents[UE_ARRAY_COUNT(SteamVents)];
		int32 Count = 0;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(SteamVents); ++Index)
		{
			if (SteamVents[Index].Kind == 0)
			{
				Vents[Count++] = Index;
			}
		}
		ThreadVent[Free] = Vents[FMath::RandHelper(Count)];
	}
	const FVector Right = Yaw.RotateVector(FVector::RightVector);
	const FVector Forward = Yaw.RotateVector(FVector::ForwardVector);
	for (int32 Thread = 0; Thread < ThreadPool; ++Thread)
	{
		float& Age = ThreadAge[Thread];
		if (Age >= 0.0f)
		{
			Age += DeltaTime;
		}
		const bool bAlive = Age >= 0.0f && Age < ThreadLife && Amount > 0.0f;
		if (!bAlive)
		{
			Age = -1.0f;
		}
		const float Seed = ThreadSeed[Thread];
		// the thread is drawn out of the seam for the first half of its life; then it lets go and drifts up after its head
		const float Head = Age * ThreadRise;
		const float Tail = FMath::Max(0.0f, (Age - ThreadLife * 0.45f) * ThreadRise * 1.3f);
		const float Fade = bAlive ? FMath::SmoothStep(0.0f, 0.15f, Age) * (1.0f - FMath::SmoothStep(ThreadLife * 0.6f, ThreadLife, Age)) : 0.0f;
		const FVector Root = Chest + Yaw.RotateVector(SteamVents[ThreadVent[Thread]].Offset);
		const auto PointAt = [&](float Height)
		{
			// it sways wider the higher it rises, and the sway runs up along it like a breath in still air
			const float Sway = Height / 30.0f;
			return Root + FVector::UpVector * Height
				+ Right * (FMath::Sin(Height * 0.11f - Age * 3.0f + Seed) * 4.5f * Sway + FMath::Sin(Seed * 1.7f) * 3.0f * Sway)
				+ Forward * (FMath::Sin(Height * 0.07f + Seed * 0.6f) * 3.0f * Sway + 2.0f * Sway);
		};
		for (int32 Segment = 0; Segment < ThreadSegments; ++Segment)
		{
			UStaticMeshComponent* Piece = Threads[Thread * ThreadSegments + Segment];
			const float From = Tail + (Head - Tail) * Segment / ThreadSegments;
			const float To = Tail + (Head - Tail) * (Segment + 1) / ThreadSegments;
			if (!bAlive || To - From < 0.3f)
			{
				Piece->SetVisibility(false);
				continue;
			}
			const FVector A = PointAt(From);
			const FVector B = PointAt(To);
			// thinner and fainter towards its tip
			const float Along = (Segment + 0.5f) / ThreadSegments;
			const float Width = ThreadWidth * (1.0f - 0.45f * Along) * (0.8f + 0.4f * Fade);
			Piece->SetVisibility(true);
			Piece->SetWorldLocationAndRotation((A + B) * 0.5f, (B - A).Rotation());
			Piece->SetWorldScale3D(FVector(FVector::Dist(A, B) * 1.7f, Width, Width) / 100.0f);
			VaelEffects::SetLookGlow(Piece, Fade * (1.0f - 0.5f * Along) * ThreadGlow.GetValueOnGameThread());
		}
	}
}

float UVaelEngineerComponent::GetStompJolt() const
{
	// in quickly with the foot, out slowly again
	const float Since = Now() - LastStompAt;
	return Since < 0.0f || Since > 1.0f ? 0.0f : Since < 0.07f ? Since / 0.07f : FMath::Exp(-(Since - 0.07f) * 6.0f);
}

void UVaelEngineerComponent::TickColossusSteps()
{
	AVaelCharacter* Player = GetPlayer();
	USkeletalMeshComponent* Body = Player != nullptr ? Player->GetMesh() : nullptr;
	if (Body == nullptr || Player->GetCharacterMovement() == nullptr)
	{
		return;
	}
	const float Ground = Player->GetActorLocation().Z - Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const bool bWalking = Player->GetCharacterMovement()->IsMovingOnGround() && Player->GetVelocity().Size2D() > 60.0f;
	static const FName Feet[2] = { TEXT("foot_l"), TEXT("foot_r") };
	for (int32 Side = 0; Side < 2; ++Side)
	{
		if (Body->GetBoneIndex(Feet[Side]) == INDEX_NONE)
		{
			continue;
		}
		const FVector At = Body->GetBoneLocation(Feet[Side]);
		const float Height = At.Z - Ground;
		if (FParse::Param(FCommandLine::Get(), TEXT("VaelSchwanzLog")))
		{
			UE_LOG(LogTemp, Display, TEXT("[Schritt] %d height %.1f walking %d"), Side, Height, bWalking);
		}
		if (Height > ColossusFootUp)
		{
			bFootLifted[Side] = true;
		}
		else if (bFootLifted[Side] && Height < ColossusFootDown)
		{
			bFootLifted[Side] = false;
			if (bWalking)
			{
				UVaelHitFeedbackSubsystem::Shake(this, ColossusStepShake);
				LastStompAt = Now();
				const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();
				VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->DustPuffEffect), FVector(At.X, At.Y, Ground), FRotator::ZeroRotator, FLinearColor(0.22f, 0.18f, 0.15f), 22.0f);
			}
		}
	}
}

void UVaelEngineerComponent::TickGlutkrone(float DeltaTime)
{
	TickSting(DeltaTime);
	TickColossusSteps();
	TickChestSteam(DeltaTime);
	AActor* Owner = GetOwner();
	const bool bInFire = AVaelGroundArea::IsFireNear(GetWorld(), Owner->GetActorLocation(), 20.0f);
	// Glutbad: fire on the ground heals him (the burning itself is held off in ScaleIncoming)
	if (bInFire)
	{
		UVaelCombatStatics::Heal(Owner, GlutbadHeal * DeltaTime);
	}
	// the heat holds a while, then the plates cool (11.12.: the pressure falls back if he does not keep it up)
	if (Now() - LastHeatGain > HeatHoldSeconds && BroodHeat > 0.0f)
	{
		BroodHeat = FMath::Max(BroodHeat - HeatCoolRate * DeltaTime / HeatPerEgg, 0.0f);
	}
	// the rolling Panzerkugel lays its eggs along the way
	if (IsBall() && Now() >= NextBallEgg)
	{
		NextBallEgg = Now() + BallEggEvery;
		LayGlutEgg(Owner->GetActorLocation() - Owner->GetActorForwardVector() * 60.0f);
	}
	// the sack fills again from the heat, twice as fast by a fire
	if (BroodPellets < BroodPelletsMax && Now() >= NextPellet)
	{
		++BroodPellets;
		NextPellet = Now() + BroodRefill * (bInFire ? 0.5f : 1.0f);
	}
}

bool UVaelEngineerComponent::FireBroodGun(const FVector& AimLocation, bool bClutch)
{
	AVaelCharacter* Player = GetPlayer();
	if (Player == nullptr || Player->IsDowned() || IsGrabbing() || BroodPellets <= 0)
	{
		return false;
	}
	const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();
	const FVector From = Player->GetActorLocation() + Player->GetActorForwardVector() * 50.0f + FVector(0.0f, 0.0f, 30.0f);
	// wet, the sack misfires: a cloud of steam, a pellet lost
	if (UVaelCombatStatics::HasStatus(Player, EVaelStatus::Wet))
	{
		--BroodPellets;
		VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->SteamEffect), From, FRotator::ZeroRotator, FLinearColor(0.7f, 0.7f, 0.72f), 120.0f);
		UVaelCombatTextSubsystem::PostReaction(Player, LOCTEXT("BroodMisfire", "Fehlzündung"));
		NextPellet = Now() + BroodRefill;
		return true;
	}
	FVector Toward = AimLocation - From;
	Toward.Z = 0.0f;
	if (Toward.IsNearlyZero())
	{
		Toward = Player->GetActorForwardVector();
	}
	const float Distance = FMath::Clamp(Toward.Size(), 300.0f, 1600.0f);
	const FVector Offset = Toward.GetSafeNormal() * Distance + FVector(0.0f, 0.0f, -20.0f);
	// a charge in the hand goes into the sack: one charge for the shot or the clutch
	if (Ammo != VaelEngineerGear::Standard && GetCarried(Ammo) <= 0)
	{
		Ammo = VaelEngineerGear::Standard;
	}
	const FName Load = Ammo;
	const int32 Count = bClutch ? BroodPellets : 1;
	const float Damage = BroodDamage * GetDamageScale() * GetTierScale();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Spread = Count > 1 ? (Index - (Count - 1) * 0.5f) * BroodClutchSpread : 0.0f;
		const FVector Way = FRotator(0.0f, Spread, 0.0f).RotateVector(Offset);
		AVaelEngineerShot::Launch(this, From, From + Way, BroodSpeed, 0.04f, Damage, Load, false, FLinearColor(1.0f, 0.45f, 0.1f), 14.0f, false);
	}
	VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->SteamEffect), From, FRotator::ZeroRotator, FLinearColor(0.8f, 0.35f, 0.1f), bClutch ? 90.0f : 45.0f);
	BroodPellets -= Count;
	NextPellet = Now() + BroodRefill;
	LastShot = Now();
	if (Load != VaelEngineerGear::Standard)
	{
		int32& Left = Carried.FindOrAdd(Load);
		Left = FMath::Max(Left - 1, 0);
		if (Left == 0)
		{
			Ammo = VaelEngineerGear::Standard;
		}
	}
	if (bClutch)
	{
		UVaelCombatTextSubsystem::PostReaction(Player, LOCTEXT("BroodClutch", "Gelege!"));
	}
	return true;
}

namespace
{
	/** The Pirouette: seconds for the one turn, how far it looks for an enemy to throw at, how far ahead it throws without one */
	constexpr float PirouetteSeconds = 0.35f;
	constexpr float PirouetteReach = 1100.0f;
	constexpr float PirouetteAhead = 800.0f;
}

void UVaelEngineerComponent::StartPirouette()
{
	AVaelCharacter* Player = GetPlayer();
	USkeletalMeshComponent* Body = Player != nullptr ? Player->GetMesh() : nullptr;
	if (Body == nullptr)
	{
		return;
	}
	// the sickle at the nearest enemy in reach, else straight ahead
	const FVector Here = Player->GetActorLocation();
	FVector Aim = Here + Player->GetActorForwardVector() * PirouetteAhead;
	float Best = PirouetteReach;
	for (AVaelCharacterBase* Enemy : EnemiesAround(Here, PirouetteReach))
	{
		const float Distance = FVector::Dist2D(Here, Enemy->GetActorLocation());
		if (Distance < Best)
		{
			Best = Distance;
			Aim = Enemy->GetActorLocation();
		}
	}
	ThrowDoubleSickle(Aim, false);
	if (PirouetteStart < 0.0f)
	{
		PirouetteBase = Body->GetRelativeRotation();
	}
	PirouetteStart = Now();
	++Pirouettes;
	SetComponentTickInterval(0.0f);
	UVaelCombatTextSubsystem::PostReaction(Player, LOCTEXT("Pirouette", "Pirouette"));
}

void UVaelEngineerComponent::TickPirouette()
{
	if (PirouetteStart < 0.0f)
	{
		return;
	}
	AVaelCharacter* Player = GetPlayer();
	USkeletalMeshComponent* Body = Player != nullptr ? Player->GetMesh() : nullptr;
	const float Alpha = (Now() - PirouetteStart) / PirouetteSeconds;
	if (Body == nullptr || Alpha >= 1.0f)
	{
		// round once: back to how the body stood
		if (Body != nullptr)
		{
			Body->SetRelativeRotation(PirouetteBase);
		}
		PirouetteStart = -1.0f;
		if (!bWhirling)
		{
			RestoreTickRate();
		}
		return;
	}
	// quick out, slow in, like a dancer's turn
	const float Turn = FMath::InterpEaseOut(0.0f, 360.0f, Alpha, 2.0f);
	Body->SetRelativeRotation(PirouetteBase + FRotator(0.0f, Turn, 0.0f));
}

void UVaelEngineerComponent::TickWhirl(float DeltaTime)
{
	AVaelCharacter* Player = GetPlayer();
	if (Player == nullptr)
	{
		return;
	}
	const bool bHeldNow = bWhirlHeld || (bRollHeld && Now() - DodgeAt >= WhirlDelay);
	// the dodge tapped: a Pirouette with a sickle thrown; held past the delay it becomes the dance instead (Boris 29.11.)
	if (bPirouetteDue)
	{
		if (bWhirling || bHeldNow)
		{
			bPirouetteDue = false;
		}
		else if (!bRollHeld && !bWhirlHeld)
		{
			bPirouetteDue = false;
			StartPirouette();
		}
	}
	TickPirouette();
	const bool bWant = bHeldNow && GetSetStage(TEXT("Aschenjaeger")) >= 2 && !IsDizzy() && !Player->IsDowned();
	if (!bWhirling)
	{
		if (bWant)
		{
			bWhirling = true;
			WhirlTime = 0.0f;
			WhirlTurns = 0.0f;
			WhirlStacks = 0;
			SetComponentTickInterval(0.0f);
			// a Pirouette or an older dance still turning him is over, so this one starts from how he stands
			if (PirouetteStart >= 0.0f)
			{
				Player->GetMesh()->SetRelativeRotation(PirouetteBase);
				PirouetteStart = -1.0f;
			}
			for (TActorIterator<AVaelFeatherStorm> It(GetWorld()); It; ++It)
			{
				if (It->GetOwner() == Player)
				{
					It->Destroy();
				}
			}
			FeatherStorm = AVaelFeatherStorm::Begin(this);
			UVaelCombatTextSubsystem::PostReaction(Player, LOCTEXT("WhirlStart", "Drehtanz"));
		}
		return;
	}
	if (!bWant)
	{
		// let go: after a long dance the tornado leaves as the Aschenteufel
		EndWhirl(!bRollHeld && !bWhirlHeld);
		return;
	}
	WhirlTime += DeltaTime;
	if (WhirlTime > WhirlDizzyAfter)
	{
		DizzyUntil = Now() + DizzySeconds;
		UVaelCombatStatics::ApplyStatus(Player, Player, EVaelStatus::Slowed, DizzySeconds);
		UVaelCombatTextSubsystem::PostReaction(Player, LOCTEXT("Dizzy", "Schwindlig"));
		EndWhirl(false);
		return;
	}
	const float Before = WhirlTurns;
	WhirlTurns += DeltaTime * WhirlTurnRate * (1.0f + 0.08f * WhirlStacks);
	if (FMath::FloorToInt(WhirlTurns) > FMath::FloorToInt(Before) && WhirlStacks < WhirlStacksMax)
	{
		++WhirlStacks;
		if (WhirlStacks == TornadoStacks)
		{
			UVaelCombatTextSubsystem::PostReaction(Player, LOCTEXT("Tornado", "Tornado!"));
		}
	}

	// the look of it: the feather cocoon and the three storms; the sickles circle wider with every turn
	const FVector Here = Player->GetActorLocation();
	const float Ring = WhirlRing + 12.0f * WhirlStacks;
	if (FeatherStorm != nullptr)
	{
		FeatherStorm->Drive(WhirlTurns, WhirlStacks, Ring, WhirlStacks >= TornadoStacks);
	}
	const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();
	const bool bTornado = WhirlStacks >= TornadoStacks;
	if (Now() >= NextWhirlPuff)
	{
		// dust torn off the ground; the wind itself is the storm's funnels
		NextWhirlPuff = Now() + (bTornado ? 0.16f : 0.3f);
		const float Radius = bTornado ? TornadoRadius * 0.8f : Ring;
		const FVector Puff = Here + FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f).RotateVector(FVector(Radius * FMath::FRandRange(0.5f, 1.0f), 0.0f, FMath::FRandRange(-85.0f, -60.0f)));
		VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->DustPuffEffect), Puff, FRotator::ZeroRotator, FLinearColor(0.2f, 0.18f, 0.16f), bTornado ? 34.0f : 22.0f);
	}
	// the blades cut what is in their ring; the tornado also draws light enemies into them; players untouched
	const bool bCut = Now() >= NextWhirlCut;
	if (bCut)
	{
		NextWhirlCut = Now() + WhirlCutEvery;
	}
	const float Reach = bTornado ? TornadoRadius : Ring + 60.0f;
	for (AVaelCharacterBase* Enemy : EnemiesAround(Here, Reach))
	{
		if (bTornado && Enemy->GetSimpleCollisionRadius() <= 70.0f)
		{
			FVector ToMiddle = Here - Enemy->GetActorLocation();
			ToMiddle.Z = 0.0f;
			if (ToMiddle.Size() > Ring)
			{
				Enemy->SetActorLocation(Enemy->GetActorLocation() + ToMiddle.GetSafeNormal() * TornadoPull * DeltaTime, true);
			}
		}
		if (bCut)
		{
			++WhirlCuts;
			ApplyHit(Enemy, Enemy->GetActorLocation(), Stage2WhirlDamage * GetDamageScale() * GetTierScale() * (1.0f + 0.05f * WhirlStacks), VaelEngineerGear::Standard, Here, NAME_None);
		}
	}
}

void UVaelEngineerComponent::ReleaseWindDevil(const FVector& AimLocation, bool bBig)
{
	AVaelCharacter* Player = GetPlayer();
	if (Player == nullptr || (!bBig && Now() < NextDevil))
	{
		return;
	}
	NextDevil = Now() + DevilEvery;
	FVector Toward = AimLocation - Player->GetActorLocation();
	Toward.Z = 0.0f;
	if (Toward.IsNearlyZero())
	{
		Toward = Player->GetActorForwardVector();
	}
	const float Damage = (bBig ? BigDevilDamage : DevilDamage) * GetDamageScale() * GetTierScale();
	if (AVaelWindDevil::Release(this, Player->GetActorLocation() - FVector(0.0f, 0.0f, 60.0f) + Toward.GetSafeNormal() * 80.0f, Toward, Damage, bBig))
	{
		++DevilsReleased;
		UVaelCombatTextSubsystem::PostReaction(Player, bBig ? LOCTEXT("Aschenteufel", "Aschenteufel!") : LOCTEXT("Klingenteufel", "Klingenteufel"));
	}
}

void UVaelEngineerComponent::EndWhirl(bool bRelease)
{
	AVaelCharacter* Player = GetPlayer();
	if (bRelease && WhirlStacks >= TornadoStacks && Player != nullptr)
	{
		ReleaseWindDevil(Player->GetActorLocation() + Player->GetActorForwardVector() * 600.0f, true);
	}
	bWhirling = false;
	WhirlStacks = 0;
	WhirlTime = 0.0f;
	if (FeatherStorm != nullptr)
	{
		FeatherStorm->Finish();
		FeatherStorm = nullptr;
	}
}

void UVaelEngineerComponent::SetMantleClosed(bool bClosed)
{
	AVaelCharacter* Player = GetPlayer();
	if (bClosed == bMantleClosed || Player == nullptr)
	{
		return;
	}
	bMantleClosed = bClosed;
	if (!bClosed)
	{
		for (const TWeakObjectPtr<USceneComponent>& Part : MantleHides)
		{
			if (Part.IsValid())
			{
				Part->SetVisibility(true);
			}
		}
		MantleHides.Reset();
		return;
	}
	// everything that hangs on him, except the head and what sits on it
	const USceneComponent* Hood = GlutpanzerBodies.IsValidIndex(0) ? GlutpanzerBodies[0].Get() : nullptr;
	TArray<USceneComponent*> Hanging;
	Player->GetMesh()->GetChildrenComponents(true, Hanging);
	for (USceneComponent* Part : Hanging)
	{
		bool bHead = false;
		for (const USceneComponent* Each = Part; Each != nullptr && Each != Player->GetMesh(); Each = Each->GetAttachParent())
		{
			bHead |= Each == Hood || Each == Player->GetHeadMesh() || Each->GetAttachSocketName() == TEXT("head");
		}
		if (!bHead && Part->IsVisible() && Part->IsA<UMeshComponent>())
		{
			Part->SetVisibility(false);
			MantleHides.Add(Part);
		}
	}
}

bool UVaelEngineerComponent::HandleL2(bool bHeld, const FVector& AimLocation)
{
	if (GetSetStage(TEXT("Aschenjaeger")) >= 2)
	{
		bWhirlHeld = bHeld;
		return true;
	}
	// the Glutkrone has no L2 (Boris 11.12.): a tank neither blocks nor rolls, nor lays devices with it; the slot shows his state
	if (IsColossus())
	{
		return true;
	}
	return false;
}

// ---------------------------------------------------------------- the sting of the Glutkrone (Boris 26.11.)

namespace
{
	constexpr int32 StingBones = 10;
	constexpr int32 StingFlaps = 3;
	/** Seconds of a strike: the egg wanders down the tail as it rears up, the flaps open and the egg comes out, the tail slams
	 *  down into the ground (the egg goes in at the start of the hold), held there, back to rest */
	constexpr float StingTravel = 0.8f;
	constexpr float StingOpen = 0.3f;
	constexpr float StingDown = 0.3f;
	constexpr float StingHold = 0.3f;
	constexpr float StingUp = 0.5f;
	/** Degrees: reared up the root lifts and every link curls the tip up a little (scorpion-like); the slam drives it down;
	 *  at rest it is held a little off the ground and sways */
	constexpr float StingRearRoot = 28.0f;
	constexpr float StingRearCurl = 8.0f;
	constexpr float StingSlamRoot = 26.0f;
	constexpr float StingSlamCurl = 4.0f;
	constexpr float StingRestLift = 3.0f;
	constexpr float StingSway = 3.0f;
	constexpr float StingSideSway = 4.0f;
	constexpr float StingFlapOpen = 42.0f;
	/** How far round it watches an enemy (degrees either side of straight back) and from how far (cm) */
	constexpr float StingWatchYaw = 75.0f;
	constexpr float StingWatchRange = 1600.0f;
	/** How much thicker the tail swells where the egg passes, and how wide the swelling is (fraction of the length) */
	constexpr float StingBulge = 0.4f;
	constexpr float StingBulgeWidth = 0.09f;
	/** The egg as it sits at the spike (it is shown at full size again once it is in the ground) */
	constexpr float StingEggScale = 0.55f;

	FTransform RestInMeshOf(const FReferenceSkeleton& Skeleton, int32 Index)
	{
		FTransform Result = FTransform::Identity;
		for (; Index != INDEX_NONE; Index = Skeleton.GetParentIndex(Index))
		{
			Result = Result * Skeleton.GetRefBonePose()[Index];
		}
		return Result;
	}

	/** The chain turned joint by joint about one axis (component space): each angle turns its bone and all after it */
	TArray<FTransform> BendChain(const TArray<FTransform>& Rest, const FVector& Axis, const TArray<float>& Degrees)
	{
		TArray<FTransform> Out = Rest;
		for (int32 K = 0; K < Out.Num() && K < Degrees.Num(); ++K)
		{
			if (FMath::IsNearlyZero(Degrees[K]))
			{
				continue;
			}
			const FQuat Turn(Axis, FMath::DegreesToRadians(Degrees[K]));
			const FVector Pivot = Out[K].GetLocation();
			for (int32 J = K; J < Out.Num(); ++J)
			{
				Out[J].SetRotation(Turn * Out[J].GetRotation());
				Out[J].SetLocation(Pivot + Turn.RotateVector(Out[J].GetLocation() - Pivot));
			}
		}
		return Out;
	}
}

bool UVaelEngineerComponent::HasSting() const
{
	return StingMesh != nullptr && StingMesh->IsVisible() && StingRest.Num() == StingBones;
}

void UVaelEngineerComponent::UpdateSting()
{
	AVaelCharacter* Player = GetPlayer();
	USkeletalMeshComponent* Chest = GlutpanzerBodies.IsValidIndex(1) ? GlutpanzerBodies[1].Get() : nullptr;
	USkeletalMesh* ChestMesh = Chest != nullptr && Chest->IsVisible() ? Chest->GetSkeletalMeshAsset() : nullptr;
	// 11.12.: the thick tail from Tripo (Tools/Ingenieur/vael_glutkrone_schwanz.py) in place of the thin sting
	USkeletalMesh* Mesh = Player != nullptr && ChestMesh != nullptr && GetSetStage(TEXT("Schwarzglut")) >= 2
		? LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Vael/Characters/Ingenieur/Glutkrone/Schwanz/SKM_Ing_GK_Schwanz.SKM_Ing_GK_Schwanz"), nullptr, LOAD_NoWarn | LOAD_Quiet)
		: nullptr;
	const FName Spine(TEXT("spine_05"));
	const int32 SpineIndex = ChestMesh != nullptr ? ChestMesh->GetRefSkeleton().FindBoneIndex(Spine) : INDEX_NONE;
	if (Mesh == nullptr || SpineIndex == INDEX_NONE)
	{
		if (StingMesh != nullptr)
		{
			StingMesh->SetVisibility(false, true);
		}
		RestoreTickRate();
		return;
	}
	if (StingMesh == nullptr)
	{
		StingMesh = NewObject<UPoseableMeshComponent>(Player, TEXT("EngineerGlutkroneSchwanz"));
		StingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		StingMesh->SetCastShadow(true);
		StingMesh->ComponentTags.Add(TEXT("VaelKeinZeichen"));
		StingMesh->RegisterComponent();
		StingGlow = NewObject<UPointLightComponent>(Player, TEXT("EngineerGlutkroneSchwanzGlut"));
		StingGlow->SetLightColor(FLinearColor(1.0f, 0.42f, 0.1f));
		StingGlow->SetAttenuationRadius(110.0f);
		StingGlow->SetIntensity(0.0f);
		StingGlow->SetCastShadows(false);
		StingGlow->SetupAttachment(StingMesh);
		StingGlow->RegisterComponent();
	}
	if (StingMesh->GetSkinnedAsset() != Mesh)
	{
		StingMesh->SetSkinnedAssetAndUpdate(Mesh);
		StingShell = StingMesh->CreateDynamicMaterialInstance(0);
	}
	// like the Glutpanzer's shell: the tail keeps the coordinates of the armour, hung on the chest's spine_05
	StingMesh->AttachToComponent(Chest, FAttachmentTransformRules::KeepRelativeTransform, Spine);
	StingMesh->SetRelativeTransform(RestInMeshOf(ChestMesh->GetRefSkeleton(), SpineIndex).Inverse());
	StingMesh->AddTickPrerequisiteComponent(Chest);
	StingMesh->SetVisibility(true, true);
	const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
	StingRest.Reset();
	StingFlapRest.Reset();
	StingFlapOut.Reset();
	for (int32 Bone = 0; Bone < StingBones; ++Bone)
	{
		const int32 Index = Skeleton.FindBoneIndex(*FString::Printf(TEXT("Schwanz_%d"), Bone));
		if (Index == INDEX_NONE)
		{
			StingRest.Reset();
			return;
		}
		StingRest.Add(RestInMeshOf(Skeleton, Index));
	}
	// the flaps: each opens away from the tail's middle line
	const FVector LineFrom = StingRest[StingBones - 2].GetLocation();
	const FVector LineDir = (StingRest.Last().GetLocation() - LineFrom).GetSafeNormal();
	for (int32 Flap = 0; Flap < StingFlaps; ++Flap)
	{
		const int32 Index = Skeleton.FindBoneIndex(*FString::Printf(TEXT("Klappe_%d"), Flap));
		if (Index == INDEX_NONE)
		{
			StingFlapRest.Reset();
			StingFlapOut.Reset();
			break;
		}
		const FTransform Rest = RestInMeshOf(Skeleton, Index);
		const FVector Off = Rest.GetLocation() - LineFrom;
		StingFlapRest.Add(Rest);
		StingFlapOut.Add((Off - LineDir * FVector::DotProduct(Off, LineDir)).GetSafeNormal());
	}
	// it rears and slams about the axis across his back; the sign that brings the tip lowest is "down"
	FVector Back = StingRest[0].GetLocation() - RestInMeshOf(ChestMesh->GetRefSkeleton(), SpineIndex).GetLocation();
	Back.Z = 0.0f;
	StingAxis = FVector::CrossProduct(Back.GetSafeNormal(), FVector::UpVector).GetSafeNormal();
	TArray<float> Try;
	Try.Init(0.0f, StingBones);
	Try[0] = 30.0f;
	const float TipPlus = BendChain(StingRest, StingAxis, Try).Last().GetLocation().Z;
	Try[0] = -30.0f;
	const float TipMinus = BendChain(StingRest, StingAxis, Try).Last().GetLocation().Z;
	StingStrikeSign = TipPlus < TipMinus ? 1.0f : -1.0f;
	// the tail moves every frame (11.12., Boris: "extrem ruckelig" at four updates a second)
	RestoreTickRate();
}

void UVaelEngineerComponent::TickSting(float DeltaTime)
{
	if (!HasSting())
	{
		return;
	}
	StingClock += DeltaTime;
	if (StingStrikeAge < 0.0f && PendingStrikes > 0)
	{
		--PendingStrikes;
		StingStrikeAge = 0.0f;
		bStingEggSent = false;
		// the egg is made inside at the root, wanders down the tail and comes out at the spike (11.12.)
		GlutEggs.RemoveAll([](const TWeakObjectPtr<AActor>& Egg) { return !Egg.IsValid(); });
		StingEgg.Reset();
		if (GlutEggs.Num() < MaxEggs)
		{
			if (AVaelGlutEgg* Egg = AVaelGlutEgg::Lay(this, StingMesh->GetComponentTransform().TransformPosition(StingRest[0].GetLocation()), EggDamage * GetDamageScale() * GetTierScale()))
			{
				Egg->SetCarried(true);
				Egg->SetActorHiddenInGame(true);
				Egg->SetActorScale3D(FVector(StingEggScale * 0.4f));
				StingEgg = Egg;
				GlutEggs.Add(Egg);
				++EggsLaid;
			}
		}
	}
	// the phases of a strike: Rear 0..1 while the egg wanders, Out 0..1 as the flaps open, Slam 0..1 down and back
	float Rear = 0.0f;
	float Out = 0.0f;
	float Slam = 0.0f;
	float Wander = -1.0f;
	if (StingStrikeAge >= 0.0f)
	{
		StingStrikeAge += DeltaTime;
		const float T = StingStrikeAge;
		const float TOpen = StingTravel;
		const float TDown = TOpen + StingOpen;
		const float THold = TDown + StingDown;
		const float TUp = THold + StingHold;
		const float TEnd = TUp + StingUp;
		Wander = T < TOpen ? T / StingTravel : -1.0f;
		Rear = T < TOpen ? FMath::InterpEaseInOut(0.0f, 1.0f, T / StingTravel, 2.0f)
			: T < TDown ? 1.0f
			: T < THold ? FMath::InterpEaseIn(1.0f, 0.0f, (T - TDown) / StingDown, 2.0f)
			: 0.0f;
		Slam = T < TDown ? 0.0f
			: T < THold ? FMath::InterpEaseIn(0.0f, 1.0f, (T - TDown) / StingDown, 2.0f)
			: T < TUp ? 1.0f
			: FMath::InterpEaseOut(1.0f, 0.0f, FMath::Clamp((T - TUp) / StingUp, 0.0f, 1.0f), 2.0f);
		Out = T < TOpen ? 0.0f
			: T < TDown ? FMath::InterpEaseOut(0.0f, 1.0f, (T - TOpen) / StingOpen, 2.0f)
			: T < TUp ? 1.0f
			: FMath::Clamp(1.0f - (T - TUp) / (StingUp * 0.6f), 0.0f, 1.0f);
		if (T >= TEnd)
		{
			StingStrikeAge = -1.0f;
		}
	}
	const float Calm = 1.0f - FMath::Max(Rear, Slam);
	// its own life (11.12., Boris: "wie der Schlangendrachenturm ... links und rechts schaut"): idle it roams from side to side,
	// now and then lifts its tip like a head to look about or lowers it to sniff the ground; an enemy near him it watches,
	// tip turned towards it, raised and curled like a scorpion's
	StingRoam += DeltaTime;
	const float R = StingRoam;
	const FTransform& Frame = StingMesh->GetComponentTransform();
	if (Now() >= NextStingWatch)
	{
		NextStingWatch = Now() + 0.4f;
		StingWatch.Reset();
		float Best = StingWatchRange;
		const AActor* Owner = GetOwner();
		for (TActorIterator<AVaelCharacterBase> It(GetWorld()); It && Owner != nullptr; ++It)
		{
			if (It->IsA<AVaelCharacter>() || It->GetHealth() <= 0.0f || !UVaelCombatStatics::CanDamage(Owner, *It))
			{
				continue;
			}
			const float Distance = FVector::Dist2D(It->GetActorLocation(), Owner->GetActorLocation());
			if (Distance < Best)
			{
				Best = Distance;
				StingWatch = *It;
			}
		}
	}
	float YawGoal = 42.0f * FMath::Sin(R * 0.31f) + 16.0f * FMath::Sin(R * 0.77f + 1.3f);
	const float Look = FMath::SmoothStep(0.55f, 0.9f, FMath::Sin(R * 0.13f + 4.0f));
	const float Sniff = FMath::SmoothStep(0.6f, 0.95f, FMath::Sin(R * 0.17f + 2.0f));
	float RiseGoal = 8.0f * FMath::Sin(R * 0.23f + 0.5f) + 4.0f * FMath::Sin(R * 0.61f) + 16.0f * Look - 10.0f * Sniff;
	float CurlGoal = 18.0f * Look - 8.0f * Sniff;
	if (const AActor* Watched = StingWatch.Get())
	{
		const FVector Way = Frame.InverseTransformVectorNoScale(Watched->GetActorLocation() - Frame.GetLocation()).GetSafeNormal2D();
		// +Y of the tail's frame is straight back from him; it turns as far round as it can reach
		const float Toward = FMath::RadiansToDegrees(FMath::Atan2(-Way.X, Way.Y));
		YawGoal = FMath::Clamp(Toward, -StingWatchYaw, StingWatchYaw) + 5.0f * FMath::Sin(R * 0.9f);
		// an enemy in front of him: it rears over his shoulder, the tip curled forward like a scorpion's
		const float Front = FMath::Clamp((FMath::Abs(Toward) - 60.0f) / 60.0f, 0.0f, 1.0f);
		RiseGoal = 16.0f + 22.0f * Front + 3.0f * FMath::Sin(R * 1.1f);
		CurlGoal = 12.0f + 30.0f * Front;
	}
	StingYaw = FMath::FInterpTo(StingYaw, YawGoal, DeltaTime, StingWatch.IsValid() ? 3.0f : 1.2f);
	StingRise = FMath::FInterpTo(StingRise, RiseGoal, DeltaTime, 2.0f);
	StingCurl = FMath::FInterpTo(StingCurl, CurlGoal, DeltaTime, 2.0f);
	StingLinkYaw.SetNum(StingBones);
	TArray<float> Degrees;
	TArray<float> Side;
	Degrees.Init(0.0f, StingBones);
	Side.Init(0.0f, StingBones);
	for (int32 Bone = 0; Bone < StingBones; ++Bone)
	{
		// each link turns its share of the whole, the ones further out a little later: the turn runs down the tail like a wave
		StingLinkYaw[Bone] = FMath::FInterpTo(StingLinkYaw[Bone], StingYaw * 1.3f / StingBones, DeltaTime, 7.0f - 0.45f * Bone);
		Side[Bone] = StingLinkYaw[Bone] + StingSideSway * FMath::Sin(StingClock * 0.9f - Bone * 0.5f) * Calm;
		// at rest a slow wave runs down it; the outer half carries the curl
		const float Sway = StingSway * FMath::Sin(StingClock * 1.4f - Bone * 0.6f) * Calm;
		const float Curl = Bone >= StingBones / 2 ? StingCurl / (StingBones - StingBones / 2) : 0.0f;
		const float Lift = Bone == 0 ? StingRestLift + StingRise * Calm + StingRearRoot * Rear : StingRearCurl * Rear + Curl * Calm;
		const float Down = Bone == 0 ? StingSlamRoot * Slam : StingSlamCurl * Slam;
		Degrees[Bone] = Sway + StingStrikeSign * (Down - Lift);
	}
	// first from side to side about the up axis, then up and down about the axis across his back
	TArray<FTransform> Pose = BendChain(BendChain(StingRest, FVector::UpVector, Side), StingAxis, Degrees);
	// where the egg is on its way down, the tail swells around it and glows from inside
	float GlowAt = -1.0f;
	if (Wander >= 0.0f && StingEgg.IsValid())
	{
		GlowAt = Wander;
	}
	// the poses are written as local transforms straight away: setting them in component space bone by bone reads the parents
	// of the frame before, which runs away as soon as a link is scaled (the swelling)
	TArray<float> Swell;
	Swell.Init(1.0f, StingBones);
	if (GlowAt >= 0.0f)
	{
		for (int32 Bone = 0; Bone < StingBones; ++Bone)
		{
			const float Along = (Bone + 0.5f) / StingBones;
			Swell[Bone] = 1.0f + StingBulge * FMath::Exp(-FMath::Square((GlowAt - Along) / StingBulgeWidth));
		}
	}
	const FReferenceSkeleton& Ref = StingMesh->GetSkinnedAsset()->GetRefSkeleton();
	TArray<FTransform>& Local = StingMesh->BoneSpaceTransforms;
	const int32 First = Ref.FindBoneIndex(TEXT("Schwanz_0"));
	FTransform ParentPose = First != INDEX_NONE && Ref.GetParentIndex(First) != INDEX_NONE ? RestInMeshOf(Ref, Ref.GetParentIndex(First)) : FTransform::Identity;
	float ParentScale = 1.0f;
	for (int32 Bone = 0; Bone < StingBones; ++Bone)
	{
		const int32 Index = Ref.FindBoneIndex(*FString::Printf(TEXT("Schwanz_%d"), Bone));
		if (Local.IsValidIndex(Index))
		{
			// scaled on its own: the child undoes the parent's scale so only this link swells
			FTransform L = Pose[Bone].GetRelativeTransform(ParentPose);
			L.SetLocation(L.GetLocation() / ParentScale);
			L.SetScale3D(FVector(Swell[Bone] / ParentScale));
			Local[Index] = L;
		}
		ParentPose = Pose[Bone];
		ParentScale = Swell[Bone];
	}
	// the flaps ride the last link and open about their hinge
	const FTransform LastRestInv = StingRest.Last().Inverse();
	for (int32 Flap = 0; Flap < StingFlapRest.Num(); ++Flap)
	{
		FTransform Rest = StingFlapRest[Flap];
		const FVector Tangent = (StingRest.Last().GetLocation() - StingRest[StingBones - 2].GetLocation()).GetSafeNormal();
		const FVector Hinge = FVector::CrossProduct(Tangent, StingFlapOut[Flap]).GetSafeNormal();
		const FQuat Open(Hinge, FMath::DegreesToRadians(StingFlapOpen * Out));
		Rest.SetRotation(Open * Rest.GetRotation());
		const int32 Index = Ref.FindBoneIndex(*FString::Printf(TEXT("Klappe_%d"), Flap));
		if (Local.IsValidIndex(Index))
		{
			FTransform L = (Rest * LastRestInv * Pose.Last()).GetRelativeTransform(Pose.Last());
			L.SetLocation(L.GetLocation() / ParentScale);
			L.SetScale3D(FVector(1.0f / ParentScale));
			Local[Index] = L;
		}
	}
	StingMesh->MarkRefreshTransformDirty();
	if (FParse::Param(FCommandLine::Get(), TEXT("VaelSchwanzLog")))
	{
		UE_LOG(LogTemp, Display, TEXT("[SchwanzLog] t %.3f dt %.4f set %s shown %s frame %llu"), StingClock, DeltaTime, *Pose.Last().GetLocation().ToCompactString(),
			*StingMesh->GetBoneLocation(TEXT("Schwanz_9"), EBoneSpaces::ComponentSpace).ToCompactString(), (unsigned long long)GFrameCounter);
	}
	const FTransform& ToWorld = StingMesh->GetComponentTransform();
	// the tip: the last link carried on by its own length
	const FVector TipLocal = Pose.Last().GetLocation() * 2.0f - Pose[StingBones - 2].GetLocation();
	if (StingShell != nullptr)
	{
		StingShell->SetScalarParameterValue(TEXT("Glut"), 1.0f + 2.5f * FMath::Max(Rear, Out) + 0.3f * FMath::Sin(StingClock * 2.2f));
	}
	if (StingGlow != nullptr)
	{
		float Light = 0.0f;
		FVector LightAt = TipLocal;
		if (GlowAt >= 0.0f)
		{
			const float Pos = GlowAt * StingBones;
			const int32 A = FMath::Clamp(FMath::FloorToInt(Pos), 0, StingBones - 1);
			const FVector Next = A + 1 < StingBones ? Pose[A + 1].GetLocation() : TipLocal;
			LightAt = FMath::Lerp(Pose[A].GetLocation(), Next, FMath::Clamp(Pos - A, 0.0f, 1.0f));
			Light = 4000.0f;
		}
		else if (Out > 0.0f)
		{
			Light = 5000.0f * Out;
		}
		StingGlow->SetRelativeLocation(LightAt + FVector(0.0f, 0.0f, 14.0f));
		StingGlow->SetIntensity(Light);
	}
	// the egg: hidden inside while it wanders, then it grows out between the opened flaps and rides the spike down
	if (AVaelGlutEgg* Riding = StingEgg.Get(); Riding != nullptr && !bStingEggSent)
	{
		const FVector Dir = (Pose.Last().GetLocation() - Pose[StingBones - 2].GetLocation()).GetSafeNormal();
		if (Out > 0.0f)
		{
			Riding->SetActorHiddenInGame(false);
			Riding->SetActorScale3D(FVector(StingEggScale * (0.4f + 0.6f * Out)));
			Riding->SetActorRotation(FRotationMatrix::MakeFromZ(ToWorld.TransformVectorNoScale(Dir)).Rotator());
			Riding->SetActorLocation(ToWorld.TransformPosition(TipLocal - Dir * (12.0f * (1.0f - Out))));
		}
		else
		{
			Riding->SetActorLocation(ToWorld.TransformPosition(TipLocal));
		}
	}
	// in the ground: the spike pushes the Glutei under the earth where it went in
	if (StingStrikeAge >= StingTravel + StingOpen + StingDown && !bStingEggSent)
	{
		bStingEggSent = true;
		++StingStrikes;
		const FVector Tip = ToWorld.TransformPosition(TipLocal);
		FHitResult Hit;
		const bool bGround = GetWorld()->LineTraceSingleByChannel(Hit, Tip + FVector(0.0f, 0.0f, 150.0f), Tip - FVector(0.0f, 0.0f, 400.0f), ECC_Visibility);
		const FVector Spot = bGround ? Hit.ImpactPoint : Tip;
		const UVaelMagicSettings* Magic = UVaelMagicSettings::Get();
		VaelEffects::SpawnAt(this, VaelAssets::LoadOptional(Magic->DustBurstEffect), Spot, FRotator::ZeroRotator, FLinearColor(0.9f, 0.4f, 0.1f), 45.0f);
		if (AVaelGlutEgg* Riding = StingEgg.Get())
		{
			Riding->SetActorHiddenInGame(false);
			Riding->SetActorRotation(FRotator::ZeroRotator);
			Riding->SetActorScale3D(FVector::OneVector);
			Riding->PushInto(Spot);
		}
		StingEgg.Reset();
	}
}
#undef LOCTEXT_NAMESPACE
