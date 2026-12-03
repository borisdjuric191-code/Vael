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
/** What a Sturmzinnen creature does beyond walking, charging and stomping */
UENUM(BlueprintType)
enum class EVaelSturmKraft : uint8
{
	None,
	/** Donnerbock: its stomp rings out, metal around it melts into glowing puddles, its seams glow as it charges */
	Schmiedstampfen,
	/** Donnerwiesel: three of them close a lightning triangle, whoever stands inside is struck */
	Blitzdreieck,
	/** Grabhirsch: it shakes itself, fine ice needles fly out all round */
	Nadelschauer,
	/** Grollhetzer: every leap flings wool up into its thundercloud; once it is thick enough, it strikes down at the prey */
	Wolkensprung
};

UCLASS(BlueprintType)
class UVaelSturmTierData : public UVaelNightCreatureData
{
	GENERATED_BODY()

public:
	UVaelSturmTierData();

	/**
	 *  Wool of living cloud (Grollhetzer): bone -> radius of the body around it (cm, at the model's size). Empty: none.
	 *  Puffs per bone follow from the radius; WollPuff is the size of one puff (cm)
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wolle")
	TMap<FName, float> Wolle;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wolle", meta = (ClampMin = 1))
	float WollPuff = 34.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wolle")
	FLinearColor WollFarbe = FLinearColor(0.035f, 0.038f, 0.05f);
	/** Puffs torn off by a leap (Angriff) and by a hit taken */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wolle", meta = (ClampMin = 0))
	int32 WollSprung = 4;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Wolle", meta = (ClampMin = 0))
	int32 WollTreffer = 2;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Kraft")
	EVaelSturmKraft Kraft = EVaelSturmKraft::None;
	/** Blitzdreieck: how far apart three may stand to close it (cm), damage per strike, seconds between strikes */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Kraft")
	float DreieckWeite = 1500.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Kraft")
	float DreieckSchaden = 7.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Kraft")
	float DreieckTakt = 2.6f;
	/** Wolkensprung: puffs the thundercloud needs before it strikes, damage of a strike, seconds between strikes */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Kraft")
	int32 WolkeBlitzPuffs = 6;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Kraft")
	float WolkeBlitzSchaden = 9.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Kraft")
	float WolkeBlitzTakt = 5.0f;

	/**
	 *  A second colouring some of them wear (Scherbenuhu: aurora B pink-gold-white instead of A green): chance per
	 *  creature, and the two colours of the material's aurora wave (Key2Leucht, Key2LeuchtB of M_Sturm_Kreatur)
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look", meta = (ClampMin = 0, ClampMax = 1))
	float VarianteBChance = 0.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	FLinearColor VarianteBLeucht = FLinearColor::Black;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	FLinearColor VarianteBLeuchtB = FLinearColor::Black;
};

/** A creature of the Sturmzinnen: the night creature's walking, charging and dying, plus what is its own (the wool) */
UCLASS()
class AVaelSturmTier : public AVaelNightCreature
{
	GENERATED_BODY()

public:
	AVaelSturmTier();
	virtual void Tick(float DeltaSeconds) override;

	/** Share of its cloud wool still on it (1 without wool) */
	float GetWool() const;

protected:
	virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override;
	virtual void OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags) override;
	virtual void Die() override;
	virtual void OnAttackLanded(const FVaelNightAttack& Attack) override;

private:
	const UVaelSturmTierData* GetSturmData() const;
	EVaelSturmKraft GetKraft() const;
	void TickWool();
	void TickDreieck(float DeltaSeconds);
	void Schmiedstampfen();
	void Nadelschauer();
	void TickWolke(float DeltaSeconds);

	float WolkeUhr = 0.0f;

	float DreieckUhr = 0.0f;
	bool bDreieckAngekuendigt = false;

	UPROPERTY(Transient)
	TObjectPtr<class UVaelWolkenwolleComponent> Wool;

	bool bWoolTried = false;
	bool bVarianteGewaehlt = false;
	void TickVariante();
	FName LastAttackClip;
};

UCLASS(BlueprintType) class UVaelDonnerbockData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelDonnerbockData(); };
UCLASS(BlueprintType) class UVaelGrollhetzerData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelGrollhetzerData(); };
UCLASS(BlueprintType) class UVaelDonnerwieselData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelDonnerwieselData(); };
UCLASS(BlueprintType) class UVaelGrabhirschData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelGrabhirschData(); };
UCLASS(BlueprintType) class UVaelMnemothData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelMnemothData(); };
UCLASS(BlueprintType) class UVaelSchleiermahrData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelSchleiermahrData(); };
UCLASS(BlueprintType) class UVaelScherbenuhuData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelScherbenuhuData(); };
/** Only to try the pipeline: the Rankenluchs mesh run through Tools/Sturmzinnen (delete with its assets) */
UCLASS(BlueprintType) class UVaelSturmTesttierData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelSturmTesttierData(); };

namespace VaelSturmTier
{
	/** The data of a Sturmzinnen creature by (the start of) its name, null if none fits */
	VAEL_API UVaelSturmTierData* DataFromName(const FString& Name);
	/** All of them, for "alle" */
	VAEL_API TArray<UVaelSturmTierData*> AllData();
}
