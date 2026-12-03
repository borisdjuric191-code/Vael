// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/VaelNightCreature.h"
#include "VaelSturmTier.generated.h"

/**
 *  The creatures of the Sturmzinnen (2026-12-03), made in Tools/Sturmzinnen: Tripo model -> new closed skin (the
 *  Orden way) -> one quadruped skeleton for all -> bone-heat weights -> base clips Stehen_Idle, Gehen, Rennen,
 *  Angriff, Stampfen, Treffer, Tod. Assets in /Game/Vael/Kreaturen/Sturmzinnen/<Name>/.
 *  Two weather families: thunderstorm (Donnerbock, Grollhetzer, Donnerwiesel) and ice (Grabhirsch, Mnemoth,
 *  Schleiermahr, Scherbenuhu). Their own signature attacks come later; for now they walk, charge, stomp and die.
 */
UCLASS(BlueprintType)
class UVaelSturmTierData : public UVaelNightCreatureData
{
	GENERATED_BODY()

public:
	UVaelSturmTierData();
};

UCLASS(BlueprintType) class UVaelDonnerbockData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelDonnerbockData(); };
UCLASS(BlueprintType) class UVaelGrollhetzerData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelGrollhetzerData(); };
UCLASS(BlueprintType) class UVaelDonnerwieselData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelDonnerwieselData(); };
UCLASS(BlueprintType) class UVaelGrabhirschData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelGrabhirschData(); };
UCLASS(BlueprintType) class UVaelMnemothData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelMnemothData(); };
UCLASS(BlueprintType) class UVaelSchleiermahrData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelSchleiermahrData(); };
/** Only to try the pipeline: the Rankenluchs mesh run through Tools/Sturmzinnen (delete with its assets) */
UCLASS(BlueprintType) class UVaelSturmTesttierData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelSturmTesttierData(); };

namespace VaelSturmTier
{
	/** The data of a Sturmzinnen creature by (the start of) its name, null if none fits */
	VAEL_API UVaelSturmTierData* DataFromName(const FString& Name);
	/** All of them, for "alle" */
	VAEL_API TArray<UVaelSturmTierData*> AllData();
}
