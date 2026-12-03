// Copyright Epic Games, Inc. All Rights Reserved.

// Their own ways (Boris 2026-12-03): what each Sturmzinnen creature does beyond walking on four legs. The clips come
// from Tools/Sturmzinnen/tier_clips.py (acts like Beben, Rolle, Putzen_L), what moves without bones from the vertex
// colour of tier_bewegung.py, driven here through the parameters of M_Sturm_Kreatur.

#include "Creatures/VaelSturmTier.h"
#include "Combat/VaelCombatStatics.h"
#include "Combat/VaelHitFeedbackSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Creatures/VaelPolarlicht.h"
#include "Creatures/VaelSequenceAnimInstance.h"
#include "Engine/Texture2D.h"
#include "Magic/VaelCloudCards.h"
#include "Magic/VaelDebrisBurst.h"
#include "Magic/VaelElementComponent.h"
#include "Magic/VaelFormula.h"
#include "Magic/VaelLightningBolt.h"
#include "Magic/VaelMagicSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Player/VaelCharacter.h"
#include "VaelAssets.h"

namespace
{
	TAutoConsoleVariable<int32> CVarSturmZahm(TEXT("vael.SturmZahm"), 0,
		TEXT("1: the Sturmzinnen creatures ignore players and only stand about doing their own things (to look at them)"));

	// The cloud card the wool is made of: lit from inside it becomes warm shimmering air
	const TCHAR* SchwadenKarte = TEXT("/Game/Vael/Effects/Nebel/MI_Vael_Wolke_Sturm.MI_Vael_Wolke_Sturm");

	constexpr int32 DampfZahl = 40;
	constexpr int32 FlimmerZahl = 14;

	UVaelCloudCardsComponent* MakeWorldCards(AActor* Owner, UMaterialInterface* Material, int32 Count)
	{
		UVaelCloudCardsComponent* Cards = NewObject<UVaelCloudCardsComponent>(Owner);
		Cards->SetupAttachment(Owner->GetRootComponent());
		// card places are world places
		Cards->SetUsingAbsoluteLocation(true);
		Cards->SetUsingAbsoluteRotation(true);
		Cards->SetUsingAbsoluteScale(true);
		Cards->RegisterComponent();
		Cards->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		Cards->SetWorldScale3D(FVector::OneVector);
		Cards->Init(Material);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Cards->AddCard(Owner->GetActorLocation(), 1.0f, 0.0f);
		}
		return Cards;
	}
}

bool AVaelSturmTier::IstRuhig() const
{
	const UVaelSturmTierData* Data = GetSturmData();
	if (Data == nullptr || IsDead())
	{
		return false;
	}
	if (GetNightState() == EVaelNightState::Lurk)
	{
		return true;
	}
	// those that lie in wait (the owl) only do their own things while they sit
	if (!Data->LurkClip.IsNone() || GetNightState() != EVaelNightState::Fight || IsMovingNow() || GetLoopClip() != Data->IdleClip)
	{
		return false;
	}
	bool bJemandNah = false;
	const float Weite = Data->AggroRange * 1.1f;
	ForEachActivePlayer([&](AVaelCharacter* Player) { bJemandNah |= GetDistanceTo2D(Player) < Weite; });
	return !bJemandNah;
}

bool AVaelSturmTier::PlayEigenheit(FName Clip)
{
	UAnimSequence* Sequence = FindClip(Clip);
	if (Sequence == nullptr || Animator == nullptr || IsDead())
	{
		return false;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	Play(Clip, false, 0.3f, 1.0f, true);
	EigenClip = Clip;
	EigenStart = Now;
	EigenEnde = Now + FMath::Max(Sequence->GetPlayLength() - 0.3f, 0.2f);
	return true;
}

void AVaelSturmTier::TickBehavior(float DeltaSeconds)
{
	const UVaelSturmTierData* Data = GetSturmData();
	const bool bZahm = CVarSturmZahm.GetValueOnGameThread() != 0;
	if (Data != nullptr && !EigenClip.IsNone())
	{
		const bool bLaeuft = Animator != nullptr && Animator->GetCurrent() == FindClip(EigenClip);
		if (!bLaeuft)
		{
			// something else took over (an attack, a hit, a new gait)
			EigenClip = NAME_None;
		}
		else if (GetWorld()->GetTimeSeconds() >= EigenEnde || (!bZahm && !IstRuhig()))
		{
			EigenClip = NAME_None;
			Play(GetNightState() == EVaelNightState::Lurk ? Data->LurkClip : Data->IdleClip, true, 0.4f);
		}
	}
	if (bZahm && Data != nullptr && !IsDead())
	{
		// tame: stands where it is (the owl stays sitting) and does its own things
		if (GetNightState() != EVaelNightState::Lurk && EigenClip.IsNone())
		{
			Loop(Data->IdleClip);
		}
		TickEigenheit(DeltaSeconds);
		return;
	}
	TickStreifen(DeltaSeconds);
	Super::TickBehavior(DeltaSeconds);
	TickEigenheit(DeltaSeconds);
}

float AVaelSturmTier::GetHuntRange() const
{
	const UVaelSturmTierData* Data = GetSturmData();
	const float Range = Super::GetHuntRange();
	return Data != nullptr && GetWorld()->GetTimeSeconds() < RacheBis ? FMath::Max(Range, Data->RacheWeite) : Range;
}

void AVaelSturmTier::TickStreifen(float DeltaSeconds)
{
	const UVaelSturmTierData* Data = GetSturmData();
	const float Now = GetWorld()->GetTimeSeconds();
	if (!bStreifMitte)
	{
		bStreifMitte = true;
		StreifMitte = HomeLocation;
		StreifNaechste = Now + FMath::FRandRange(1.0f, 4.0f);
		return;
	}
	if (Data == nullptr || Data->StreifRadius <= 0.0f || IsDead() || GetNightState() != EVaelNightState::Fight || IsMovingNow()
		|| !EigenClip.IsNone() || Now < StreifNaechste || !GetCurrentAttackClip().IsNone())
	{
		return;
	}
	// nobody to hunt about
	bool bBeute = false;
	const float Weite = GetHuntRange();
	ForEachActivePlayer([&](AVaelCharacter* Player) { bBeute |= GetDistanceTo(Player) < Weite; });
	if (bBeute)
	{
		StreifNaechste = Now + 2.0f;
		return;
	}
	// a new spot round where it was put, on ground it can stand on; it walks there (the night creature's way home)
	for (int32 Versuch = 0; Versuch < 6; ++Versuch)
	{
		const float Winkel = FMath::FRandRange(0.0f, UE_TWO_PI);
		const FVector Ziel = StreifMitte + FVector(FMath::Cos(Winkel), FMath::Sin(Winkel), 0.0f) * Data->StreifRadius * FMath::FRandRange(0.3f, 1.0f);
		FVector Boden;
		if (FindGround(GetWorld(), Ziel + FVector(0.0f, 0.0f, 600.0f), Boden) && FMath::Abs(Boden.Z - (GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight())) < 300.0f)
		{
			HomeLocation = FVector(Boden.X, Boden.Y, GetActorLocation().Z);
			UE_LOG(LogTemp, Log, TEXT("Sturmtier %s streift %.0f m weiter"), *GetName(), FVector::Dist2D(GetActorLocation(), HomeLocation) / 100.0f);
			const float Weg = FVector::Dist2D(GetActorLocation(), HomeLocation) / FMath::Max(Data->WalkSpeed, 30.0f);
			StreifNaechste = Now + Weg + FMath::FRandRange(Data->StreifPause.X, Data->StreifPause.Y);
			return;
		}
	}
	StreifNaechste = Now + 3.0f;
}

void AVaelSturmTier::TickEigenheit(float DeltaSeconds)
{
	const UVaelSturmTierData* Data = GetSturmData();
	if (Data == nullptr || Data->Eigenheiten.Num() == 0 || !EigenClip.IsNone() || IsDead())
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (EigenNaechste <= 0.0f)
	{
		EigenNaechste = Now + FMath::FRandRange(Data->EigenheitPause.X * 0.4f, Data->EigenheitPause.Y * 0.6f);
		return;
	}
	if (Now < EigenNaechste)
	{
		return;
	}
	if (CVarSturmZahm.GetValueOnGameThread() == 0 && !IstRuhig())
	{
		EigenNaechste = Now + 1.5f;
		return;
	}
	const FName Clip = Data->Eigenheiten[FMath::RandRange(0, Data->Eigenheiten.Num() - 1)];
	PlayEigenheit(Clip);
	EigenNaechste = FMath::Max(EigenEnde, Now) + FMath::FRandRange(Data->EigenheitPause.X, Data->EigenheitPause.Y);
}

void AVaelSturmTier::SetMaterialScalar(FName Name, float Value)
{
	// sent only when it changes visibly: every send dirties the material's render state
	if (const FLinearColor* Alt = MaterialWerte.Find(Name); Alt != nullptr && FMath::Abs(Alt->R - Value) < 0.01f)
	{
		return;
	}
	MaterialWerte.Add(Name, FLinearColor(Value, 0.0f, 0.0f));
	for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
	{
		if (UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(GetMesh()->GetMaterial(Slot)))
		{
			Material->SetScalarParameterValue(Name, Value);
		}
	}
}

void AVaelSturmTier::SetMaterialVector(FName Name, const FLinearColor& Value)
{
	if (const FLinearColor* Alt = MaterialWerte.Find(Name); Alt != nullptr && FMath::Abs(Alt->R - Value.R) < 0.05f
		&& FMath::Abs(Alt->G - Value.G) < 0.05f && FMath::Abs(Alt->B - Value.B) < 0.05f)
	{
		return;
	}
	MaterialWerte.Add(Name, Value);
	for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
	{
		if (UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(GetMesh()->GetMaterial(Slot)))
		{
			Material->SetVectorParameterValue(Name, Value);
		}
	}
}

void AVaelSturmTier::TickEigenart(float DeltaSeconds)
{
	if (DeltaSeconds <= 0.0f || GetSturmData() == nullptr || GetMesh()->GetSkeletalMeshAsset() == nullptr)
	{
		return;
	}
	// all its clips are loaded at once, so the first time it does something there is no load in the middle of play
	if (!bClipsGeladen)
	{
		bClipsGeladen = true;
		const UVaelSturmTierData* Data = GetSturmData();
		for (const FName Clip : Data->Eigenheiten)
		{
			FindClip(Clip);
		}
		for (const FVaelNightAttack& Attack : Data->Attacks)
		{
			FindClip(Attack.Clip);
		}
		for (const FName Clip : { Data->IdleClip, Data->MoveClip, Data->WalkClip, Data->HitClip, Data->DeathClip, Data->LurkClip })
		{
			FindClip(Clip);
		}
	}
	// what is only for the eye runs only while someone sees it (the game's rules, like damage, always run)
	bGesehen = WasRecentlyRendered(0.5f);
	if (bGesehen)
	{
		TickSchwapp(DeltaSeconds);
		TickFunken(DeltaSeconds);
	}
	TickSchmiede(DeltaSeconds);
	TickTritte();
	TickZeichen(DeltaSeconds);
	TickPolarlicht(DeltaSeconds);
}

void AVaelSturmTier::TickSchwapp(float DeltaSeconds)
{
	const UVaelSturmTierData* Data = GetSturmData();
	if (Data->Schwapp <= 0.0f && Data->Wind <= 0.0f && Data->WindLauf <= 0.0f)
	{
		return;
	}
	// The loose mass (braids, hair, veil, wool) hangs after the pelvis: whenever the body is jolted (each footfall,
	// a leap, a stop) it swings the other way on a spring and settles
	const FVector Becken = GetMesh()->GetBoneIndex(TEXT("becken")) != INDEX_NONE ? GetMesh()->GetBoneLocation(TEXT("becken")) : GetActorLocation();
	const FVector Tempo = bBeckenBekannt ? (Becken - BeckenAlt) / DeltaSeconds : FVector::ZeroVector;
	FVector Ruck = bBeckenBekannt ? (Tempo - BeckenTempoAlt) / DeltaSeconds : FVector::ZeroVector;
	Ruck = Ruck.GetClampedToMaxSize(4000.0f);
	BeckenAlt = Becken;
	BeckenTempoAlt = Tempo;
	bBeckenBekannt = true;

	const FVector Ziel = -Ruck / 100.0f * Data->Schwapp * Size;
	const float Step = FMath::Min(DeltaSeconds, 1.0f / 30.0f);
	for (float Left = DeltaSeconds; Left > 0.0f; Left -= Step)
	{
		const float Dt = FMath::Min(Step, Left);
		SchwappTempo += ((Ziel - SchwappOrt) * Data->SchwappFeder - SchwappTempo * Data->SchwappDaempfung) * Dt;
		SchwappOrt += SchwappTempo * Dt;
	}
	SchwappOrt = SchwappOrt.GetClampedToMaxSize(30.0f * Size);
	SetMaterialVector(TEXT("Schwapp"), FLinearColor(SchwappOrt.X, SchwappOrt.Y, SchwappOrt.Z));

	// the wind plucks at it, harder as it runs; it streams back against the way it goes
	const float Lauf = FMath::Clamp(GetVelocity().Size2D() / FMath::Max(Data->MoveSpeed, 1.0f), 0.0f, 1.0f);
	SetMaterialScalar(TEXT("Wind"), (Data->Wind + Data->WindLauf * Lauf) * Size);
	FVector Richtung = FVector(0.3f, 1.0f, 0.25f).GetSafeNormal();
	if (Lauf > 0.05f)
	{
		Richtung = FMath::Lerp(Richtung, (-GetVelocity().GetSafeNormal2D() + FVector(0.0f, 0.0f, 0.3f)).GetSafeNormal(), FMath::Min(Lauf * 2.0f, 1.0f));
	}
	SetMaterialVector(TEXT("WindRichtung"), FLinearColor(Richtung.X, Richtung.Y, Richtung.Z));
	SetMaterialScalar(TEXT("WindTempo"), 4.0f + 6.0f * Lauf);
}

void AVaelSturmTier::TickSchmiede(float DeltaSeconds)
{
	const UVaelSturmTierData* Data = GetSturmData();
	if (!Data->bSchmiede)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bBebt = EigenClip == TEXT("Beben");
	const FName Angriff = GetCurrentAttackClip();
	// The forge in it heats up as it runs, glows as it charges and stomps, white-hot as it shudders
	const float Lauf = FMath::Clamp(GetVelocity().Size2D() / FMath::Max(Data->MoveSpeed, 1.0f), 0.0f, 1.0f);
	float Ziel = 0.2f + 0.45f * Lauf;
	if (!Angriff.IsNone())
	{
		Ziel = 0.85f;
	}
	if (bBebt)
	{
		Ziel = 1.0f;
	}
	if (IsDead())
	{
		Ziel = 0.0f;
	}
	Hitze = FMath::FInterpTo(Hitze, Ziel, DeltaSeconds, Ziel > Hitze ? 2.0f : 0.35f);
	// the seams between the plates go red, the back spikes always ring a little, hard while it shudders
	SetMaterialScalar(TEXT("Hitze"), Hitze);
	float Beben = IsDead() ? 0.0f : 0.25f + 0.5f * Hitze;
	if (bBebt)
	{
		const float T = Now - EigenStart;
		Beben = 2.2f * FMath::Clamp(T / 0.3f, 0.0f, 1.0f) * FMath::Clamp((EigenEnde - Now) / 0.4f, 0.0f, 1.0f) + 0.4f;
	}
	SetMaterialScalar(TEXT("Beben"), Beben);

	// Steam off its back and heat shimmering round it (only while someone sees it)
	if (!bGesehen)
	{
		return;
	}
	if (DampfKarten == nullptr)
	{
		UMaterialInterface* Steam = VaelAssets::LoadOptional(UVaelMagicSettings::Get()->CloudCardMaterial);
		UMaterialInterface* Schwaden = LoadObject<UMaterialInterface>(nullptr, SchwadenKarte);
		if (Steam == nullptr)
		{
			return;
		}
		DampfKarten = MakeWorldCards(this, Steam, DampfZahl);
		if (Schwaden != nullptr)
		{
			UMaterialInstanceDynamic* Warm = UMaterialInstanceDynamic::Create(Schwaden, this);
			Warm->SetVectorParameterValue(TEXT("Farbe"), FLinearColor(0.32f, 0.2f, 0.13f));
			Warm->SetScalarParameterValue(TEXT("Eigenlicht"), 0.25f);
			Warm->SetScalarParameterValue(TEXT("Schatten"), 0.0f);
			FlimmerKarten = MakeWorldCards(this, Warm, FlimmerZahl);
		}
		Dampf.SetNum(DampfZahl + FlimmerZahl);
		for (int32 Index = 0; Index < Dampf.Num(); ++Index)
		{
			Dampf[Index].bFlimmern = Index >= DampfZahl;
			Dampf[Index].Alter = Dampf[Index].Leben = 1.0f;
		}
	}
	const float HalbeHoehe = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Boden = GetActorLocation() - FVector(0.0f, 0.0f, HalbeHoehe);
	auto Frei = [this](bool bFlimmern) -> FDampf*
	{
		for (int32 Index = bFlimmern ? DampfZahl : 0; Index < (bFlimmern ? Dampf.Num() : DampfZahl); ++Index)
		{
			if (Dampf[Index].Alter >= Dampf[Index].Leben)
			{
				return &Dampf[Index];
			}
		}
		return nullptr;
	};
	DampfUhr += DeltaSeconds * (IsDead() ? 0.0f : 2.0f + 7.0f * Hitze);
	static const FName Ruecken[] = { TEXT("ruecken_1"), TEXT("ruecken_2"), TEXT("ruecken_3"), TEXT("hals") };
	while (DampfUhr >= 1.0f)
	{
		DampfUhr -= 1.0f;
		if (FDampf* Puff = Frei(false))
		{
			const FName Bone = Ruecken[FMath::RandRange(0, 3)];
			const FVector Am = GetMesh()->GetBoneIndex(Bone) != INDEX_NONE ? GetMesh()->GetBoneLocation(Bone) : GetActorLocation();
			Puff->Ort = Am + FVector(FMath::FRandRange(-20.0f, 20.0f), FMath::FRandRange(-20.0f, 20.0f), 25.0f) * Size;
			Puff->Tempo = FVector(FMath::FRandRange(-15.0f, 15.0f), FMath::FRandRange(-15.0f, 15.0f), FMath::FRandRange(70.0f, 130.0f)) - GetVelocity() * 0.35f;
			Puff->Alter = 0.0f;
			Puff->Leben = FMath::FRandRange(1.4f, 2.3f);
			Puff->Groesse = FMath::FRandRange(16.0f, 26.0f) * Size;
		}
		// now and then a wave of hot air rises from the ground round it
		if (FMath::FRand() < 0.18f)
		{
			if (FDampf* Welle = Frei(true))
			{
				const float Winkel = FMath::FRandRange(0.0f, UE_TWO_PI);
				Welle->Ort = Boden + FVector(FMath::Cos(Winkel), FMath::Sin(Winkel), 0.0f) * FMath::FRandRange(70.0f, 190.0f) * Size + FVector(0.0f, 0.0f, 30.0f);
				Welle->Tempo = FVector(0.0f, 0.0f, FMath::FRandRange(45.0f, 80.0f));
				Welle->Alter = 0.0f;
				Welle->Leben = FMath::FRandRange(2.0f, 3.2f);
				Welle->Groesse = FMath::FRandRange(70.0f, 120.0f) * Size;
			}
		}
	}
	for (int32 Index = 0; Index < Dampf.Num(); ++Index)
	{
		FDampf& Puff = Dampf[Index];
		UVaelCloudCardsComponent* Cards = Puff.bFlimmern ? FlimmerKarten.Get() : DampfKarten.Get();
		const int32 Card = Puff.bFlimmern ? Index - DampfZahl : Index;
		if (Cards == nullptr)
		{
			continue;
		}
		if (Puff.Alter >= Puff.Leben)
		{
			Cards->SetCard(Card, Boden, 1.0f, 0.0f);
			continue;
		}
		Puff.Alter += DeltaSeconds;
		const float Leben = FMath::Clamp(Puff.Alter / Puff.Leben, 0.0f, 1.0f);
		Puff.Tempo.X *= FMath::Exp(-1.2f * DeltaSeconds);
		Puff.Tempo.Y *= FMath::Exp(-1.2f * DeltaSeconds);
		Puff.Ort += (Puff.Tempo + FVector(FMath::Sin(Puff.Alter * 3.1f + Index) * 12.0f, FMath::Cos(Puff.Alter * 2.7f + Index) * 12.0f, 0.0f)) * DeltaSeconds;
		const float Ein = FMath::Min(Leben * 6.0f, 1.0f) * (1.0f - Leben);
		if (Puff.bFlimmern)
		{
			Cards->SetCard(Card, Puff.Ort, Puff.Groesse * (0.8f + 0.5f * Leben), (0.04f + 0.1f * Hitze) * Ein);
		}
		else
		{
			Cards->SetCard(Card, Puff.Ort, Puff.Groesse * (1.0f + 2.2f * Leben), 0.26f * Ein);
		}
	}
	DampfKarten->Commit();
	if (FlimmerKarten != nullptr)
	{
		FlimmerKarten->Commit();
	}
}

void AVaelSturmTier::TickTritte()
{
	const UVaelSturmTierData* Data = GetSturmData();
	if (Data->TrittBeben <= 0.0f || IsDead())
	{
		return;
	}
	// The ground shakes under every step: a foot that was up and comes down
	static const FName Fuesse[4] = { TEXT("zehe_vorne_l"), TEXT("zehe_vorne_r"), TEXT("zehe_hinten_l"), TEXT("zehe_hinten_r") };
	FVector Ort[4];
	float Tiefste = TNumericLimits<float>::Max();
	for (int32 Index = 0; Index < 4; ++Index)
	{
		if (GetMesh()->GetBoneIndex(Fuesse[Index]) == INDEX_NONE)
		{
			return;
		}
		Ort[Index] = GetMesh()->GetBoneLocation(Fuesse[Index]);
		Tiefste = FMath::Min(Tiefste, Ort[Index].Z);
	}
	const bool bGeht = GetVelocity().Size2D() > 15.0f || !GetCurrentAttackClip().IsNone() || !EigenClip.IsNone();
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const float Hoch = Ort[Index].Z - Tiefste;
		if (!bFussOben[Index] && Hoch > 14.0f * Size)
		{
			bFussOben[Index] = true;
		}
		else if (bFussOben[Index] && Hoch < 4.0f * Size)
		{
			bFussOben[Index] = false;
			if (!bGeht)
			{
				continue;
			}
			// dust and grit round the foot
			FVaelDebris Staub;
			Staub.Count = 8;
			Staub.Spread = 40.0f * Size;
			Staub.Speed = 160.0f;
			Staub.Lift = 90.0f;
			Staub.Lifetime = 0.8f;
			Staub.MinSize = 3.0f;
			Staub.MaxSize = 8.0f;
			Staub.Color = FLinearColor(0.42f, 0.42f, 0.44f);
			Staub.RockShare = 0.2f;
			Staub.bDust = true;
			// only the puff of dust, no flung pieces: one actor with eight parts per step of every foot was a stutter with a herd
			Staub.bSoft = true;
			if (bGesehen)
			{
				AVaelDebrisBurst::Spawn(this, Ort[Index], Staub);
			}
			// the view of the player nearest shakes, less the further away
			float Staerke = 0.0f;
			ForEachActivePlayer([&](AVaelCharacter* Player)
			{
				const float Weite = FVector::Dist(Player->GetActorLocation(), Ort[Index]);
				Staerke = FMath::Max(Staerke, Data->TrittBeben * FMath::Square(FMath::Clamp(1.0f - Weite / Data->TrittWeite, 0.0f, 1.0f)));
			});
			if (Staerke > 0.02f)
			{
				UVaelHitFeedbackSubsystem::Shake(this, Staerke);
			}
		}
	}
	// the trumpet call shakes the air
	if (EigenClip == TEXT("Trompeten"))
	{
		const float T = GetWorld()->GetTimeSeconds() - EigenStart;
		const float Davor = T - GetWorld()->GetDeltaSeconds();
		if (Davor < 1.1f && T >= 1.1f)
		{
			bool bNah = false;
			ForEachActivePlayer([&](AVaelCharacter* Player) { bNah |= GetDistanceTo(Player) < Data->TrittWeite * 1.5f; });
			if (bNah)
			{
				UVaelHitFeedbackSubsystem::Shake(this, 0.35f);
			}
		}
	}
}

void AVaelSturmTier::TickZeichen(float DeltaSeconds)
{
	const UVaelSturmTierData* Data = GetSturmData();
	if (!Data->bZeichenGedaechtnis)
	{
		return;
	}
	// The texture of its memory: one pixel per sign on the tusks (8 round x 2 along, M_Sturm_Kreatur "ZeichenFarben"):
	// colour = the spell's element, alpha = how deep it is cut in
	if (ZeichenTextur == nullptr)
	{
		if (GetMesh()->GetNumMaterials() == 0 || Cast<UMaterialInstanceDynamic>(GetMesh()->GetMaterial(0)) == nullptr)
		{
			return;
		}
		ZeichenTextur = UTexture2D::CreateTransient(16, 1, PF_B8G8R8A8);
		if (ZeichenTextur == nullptr)
		{
			return;
		}
		ZeichenTextur->SRGB = true;
		ZeichenTextur->Filter = TF_Nearest;
		ZeichenTextur->AddressX = TA_Clamp;
		ZeichenTextur->AddressY = TA_Clamp;
		ZeichenTextur->NeverStream = true;
		// it is old: some spells it has seen long ago are cut in already
		static const EVaelElement Alte[] = { EVaelElement::Fire, EVaelElement::Water, EVaelElement::Earth, EVaelElement::Air };
		const int32 Schon = FMath::RandRange(3, 6);
		for (int32 Index = 0; Index < Schon; ++Index)
		{
			const int32 Slot = FMath::RandRange(0, 15);
			ZeichenElement[Slot] = Alte[FMath::RandRange(0, 3)];
			ZeichenFarbe[Slot] = UVaelMagicSettings::Get()->GetElementColor(ZeichenElement[Slot]);
			ZeichenTiefe[Slot] = ZeichenZiel[Slot] = 1.0f;
		}
		bZeichenGeaendert = true;
		for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
		{
			if (UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(GetMesh()->GetMaterial(Slot)))
			{
				Material->SetTextureParameterValue(TEXT("ZeichenFarben"), ZeichenTextur);
			}
		}
	}
	// It watches every player near: it binds to their casting once
	ZeichenSuchUhr -= DeltaSeconds;
	if (ZeichenSuchUhr <= 0.0f)
	{
		ZeichenSuchUhr = 2.0f;
		ForEachActivePlayer([this](AVaelCharacter* Player)
		{
			UVaelElementComponent* Elements = Player->GetElementComponent();
			if (Elements != nullptr && !ZeichenQuellen.Contains(Elements))
			{
				ZeichenQuellen.Add(Elements);
				Elements->OnCastFinished.AddUObject(this, &AVaelSturmTier::SpielerZauber, TWeakObjectPtr<AActor>(Player));
			}
		});
	}
	for (int32 Slot = 0; Slot < 16; ++Slot)
	{
		const float Tiefe = FMath::FInterpConstantTo(ZeichenTiefe[Slot], ZeichenZiel[Slot], DeltaSeconds, 0.8f);
		const float Blitz = ZeichenBlitz[Slot] * FMath::Exp(-1.4f * DeltaSeconds);
		bZeichenGeaendert |= Tiefe != ZeichenTiefe[Slot] || (ZeichenBlitz[Slot] > 0.01f);
		ZeichenTiefe[Slot] = Tiefe;
		ZeichenBlitz[Slot] = Blitz < 0.01f ? 0.0f : Blitz;
	}
	ZeichenSchreibUhr -= DeltaSeconds;
	if (!bZeichenGeaendert || ZeichenSchreibUhr > 0.0f || !bGesehen)
	{
		return;
	}
	bZeichenGeaendert = false;
	ZeichenSchreibUhr = 0.1f;
	TArray<FColor> Neu;
	Neu.SetNum(16);
	FColor* Pixel = Neu.GetData();
	for (int32 Slot = 0; Slot < 16; ++Slot)
	{
		// the colour at most 1; resting signs glow faintly, a freshly cut or echoed one flares
		const FLinearColor& Farbe = ZeichenFarbe[Slot];
		const float Hellste = FMath::Max3(Farbe.R, Farbe.G, Farbe.B);
		const FLinearColor Licht = (Hellste > 0.0f ? Farbe / Hellste : FLinearColor::Black) * (0.2f + 0.8f * ZeichenBlitz[Slot]);
		FColor Wert = FLinearColor(Licht.R, Licht.G, Licht.B, 1.0f).ToFColor(true);
		Wert.A = static_cast<uint8>(FMath::Clamp(ZeichenTiefe[Slot], 0.0f, 1.0f) * 255.0f);
		Pixel[Slot] = Wert;
	}
	if (!bZeichenErstellt)
	{
		// the first time the texture is built with its pixels; after that only its 16 pixels are sent
		FTexturePlatformData* Platform = ZeichenTextur->GetPlatformData();
		if (Platform == nullptr || Platform->Mips.Num() == 0)
		{
			return;
		}
		void* Daten = Platform->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
		if (Daten != nullptr)
		{
			FMemory::Memcpy(Daten, Pixel, 16 * sizeof(FColor));
		}
		Platform->Mips[0].BulkData.Unlock();
		ZeichenTextur->UpdateResource();
		bZeichenErstellt = true;
		return;
	}
	FUpdateTextureRegion2D* Bereich = new FUpdateTextureRegion2D(0, 0, 0, 0, 16, 1);
	uint8* Kopie = new uint8[16 * sizeof(FColor)];
	FMemory::Memcpy(Kopie, Pixel, 16 * sizeof(FColor));
	ZeichenTextur->UpdateTextureRegions(0, 1, Bereich, 16 * sizeof(FColor), sizeof(FColor), Kopie,
		[](uint8* SrcData, const FUpdateTextureRegion2D* Regions)
		{
			delete[] SrcData;
			delete Regions;
		});
}

void AVaelSturmTier::SpielerZauber(EVaelCastResult Result, const UVaelFormula* Formula, TWeakObjectPtr<AActor> Caster)
{
	const UVaelSturmTierData* Data = GetSturmData();
	if (Result != EVaelCastResult::Success || Formula == nullptr || !Caster.IsValid() || Data == nullptr || IsDead()
		|| GetDistanceTo(Caster.Get()) > Data->AggroRange * 1.5f)
	{
		return;
	}
	const EVaelElement Element = Formula->DamageElement;
	// the signs of that element it already knows light up as it sees it again
	for (int32 Slot = 0; Slot < 16; ++Slot)
	{
		if (ZeichenZiel[Slot] > 0.0f && ZeichenElement[Slot] == Element)
		{
			ZeichenBlitz[Slot] = FMath::Max(ZeichenBlitz[Slot], 0.7f);
		}
	}
	// and it cuts this spell's own sign into its tusks (its place on the tusk is the spell's, always the same)
	const int32 Slot = static_cast<int32>(GetTypeHash(Formula->GetFName()) % 16u);
	ZeichenElement[Slot] = Element;
	ZeichenFarbe[Slot] = UVaelMagicSettings::Get()->GetElementColor(Element);
	ZeichenZiel[Slot] = 1.0f;
	ZeichenBlitz[Slot] = 1.0f;
	bZeichenGeaendert = true;
}

void AVaelSturmTier::TickFunken(float DeltaSeconds)
{
	const UVaelSturmTierData* Data = GetSturmData();
	if (Data->FunkenClip.IsNone() || EigenClip != Data->FunkenClip)
	{
		return;
	}
	// While it is rolled up in the air, sparks jump between its fur and the spikes of its back
	const float T = GetWorld()->GetTimeSeconds() - EigenStart;
	if (T < 0.35f || T > 1.45f)
	{
		return;
	}
	FunkenUhr -= DeltaSeconds;
	if (FunkenUhr > 0.0f)
	{
		return;
	}
	FunkenUhr = FMath::FRandRange(0.07f, 0.13f);
	static const FName Ruecken[] = { TEXT("ruecken_1"), TEXT("ruecken_2"), TEXT("ruecken_3") };
	static const FName Fell[] = { TEXT("becken"), TEXT("ruecken_1"), TEXT("ruecken_2"), TEXT("hals"), TEXT("kopf"), TEXT("oberschenkel_l"), TEXT("oberschenkel_r"), TEXT("oberarm_l"), TEXT("oberarm_r") };
	if (GetMesh()->GetBoneIndex(TEXT("ruecken_2")) == INDEX_NONE)
	{
		return;
	}
	// the middle of the ball: the spikes point away from it
	const FVector Mitte = (GetMesh()->GetBoneLocation(TEXT("becken")) + GetMesh()->GetBoneLocation(TEXT("ruecken_2")) + GetMesh()->GetBoneLocation(TEXT("kopf"))) / 3.0f;
	const FVector Wirbel = GetMesh()->GetBoneLocation(Ruecken[FMath::RandRange(0, 2)]);
	const FVector Stachel = Wirbel + (Wirbel - Mitte).GetSafeNormal() * 16.0f * Size;
	const FName Von = Fell[FMath::RandRange(0, UE_ARRAY_COUNT(Fell) - 1)];
	if (GetMesh()->GetBoneIndex(Von) == INDEX_NONE)
	{
		return;
	}
	const FVector Haar = GetMesh()->GetBoneLocation(Von) + FMath::VRand() * 10.0f * Size;
	const bool bHin = FMath::RandBool();
	AVaelLightningBolt::Spawn(this, bHin ? Haar : Stachel, bHin ? Stachel : Haar, FLinearColor(0.6f, 0.85f, 1.0f), 0.12f, 0.25f, FMath::FRand() < 0.3f, false);
}

FLinearColor AVaelSturmTier::GetAuroraA() const
{
	const UVaelSturmTierData* Data = GetSturmData();
	return bAuroraB && Data != nullptr ? Data->VarianteBLeucht : FLinearColor(0.15f, 1.6f, 0.7f);
}

FLinearColor AVaelSturmTier::GetAuroraB() const
{
	const UVaelSturmTierData* Data = GetSturmData();
	return bAuroraB && Data != nullptr ? Data->VarianteBLeuchtB : FLinearColor(0.3f, 0.5f, 1.9f);
}

void AVaelSturmTier::TickPolarlicht(float DeltaSeconds)
{
	const UVaelSturmTierData* Data = GetSturmData();
	const float Now = GetWorld()->GetTimeSeconds();
	const FName Licht(TEXT("Polarlicht"));
	const bool bAngriff = GetCurrentAttackClip() == Licht;
	const bool bAkt = bAngriff || EigenClip == Licht;
	if (bAkt && !bSpur && !IsDead())
	{
		// It sets off from where it is, straight over its prey (or ahead) and on beyond it
		bSpur = true;
		SpurZeit = Now;
		SpurPunktUhr = 0.0f;
		FVector Boden = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		FindGround(GetWorld(), GetActorLocation(), Boden);
		SpurStart = Boden;
		SpurRichtung = Prey.IsValid() ? (Prey->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : GetActorForwardVector().GetSafeNormal2D();
		if (SpurRichtung.IsNearlyZero())
		{
			SpurRichtung = GetActorForwardVector().GetSafeNormal2D();
		}
		SpurBiege = FMath::FRandRange(120.0f, 220.0f) * (FMath::RandBool() ? 1.0f : -1.0f);
		Vorhang = AVaelPolarlicht::Spawn(GetWorld(), SpurStart, Data->PolarlichtDauer, GetAuroraA(), GetAuroraB());
		PolarTakt = Now + 0.6f;
	}
	if (bSpur)
	{
		constexpr float Von = 0.35f, Bis = 2.3f;
		const float T = Now - SpurZeit;
		if (bAkt && T >= Von && T <= Bis)
		{
			// the owl flies on along its way (sitting, called by the cheat, it only calls and the light runs ahead)
			if (bAngriff)
			{
				MoveInDirection(SpurRichtung, Data->PolarlichtTempo);
			}
			SpurPunktUhr -= DeltaSeconds;
			if (SpurPunktUhr <= 0.0f && Vorhang.IsValid())
			{
				SpurPunktUhr = 0.08f;
				const float Anteil = (T - Von) / (Bis - Von);
				const FVector Seite(-SpurRichtung.Y, SpurRichtung.X, 0.0f);
				// along its way, gently bowed to one side: a bent wall, never a ring
				const FVector Punkt = SpurStart + SpurRichtung * Data->PolarlichtTempo * (T - Von) + Seite * FMath::Sin(Anteil * UE_PI) * SpurBiege;
				FVector Boden = Punkt;
				if (FindGround(GetWorld(), Punkt + FVector(0.0f, 0.0f, 400.0f), Boden))
				{
					Vorhang->AddPoint(Boden);
				}
			}
		}
		if (!bAkt || T > Bis || IsDead())
		{
			bSpur = false;
			if (Vorhang.IsValid())
			{
				Vorhang->Finish();
			}
		}
	}
	// cold burns whoever touches the curtain, and slows them
	if (!Vorhang.IsValid() || Now < PolarTakt || IsDead())
	{
		return;
	}
	PolarTakt = Now + 0.5f;
	AVaelPolarlicht* Wand = Vorhang.Get();
	ForEachActivePlayer([&](AVaelCharacter* Player)
	{
		if (Wand->GetDistanceTo(Player->GetActorLocation()) < Data->PolarlichtRadius)
		{
			HitPlayer(Player, Data->PolarlichtSchaden * GetOutgoingDamageMultiplier(), EVaelElement::Water);
			UVaelCombatStatics::ApplyStatus(this, Player, EVaelStatus::Slowed, 1.0f);
		}
	});
}
