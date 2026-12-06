// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/VaelNightCreature.h"
#include "Magic/VaelElementTypes.h"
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
	Wolkensprung,
	/** Scherbenuhu: sweeps over its prey calling; an aurora curtain falls behind it along its way, cold burns at it */
	Polarlicht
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
	/** Variant B recolours the skin too (Grottenulm young: pink like the Schatten adult or white-blue like the Licht
	 *  adult): pulls the baked colour to grey by this much (Entsaettigen of M_Sturm_Kreatur) and tints it; below 0 = off */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	float VarianteBEntsaettigen = -1.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Look")
	FLinearColor VarianteBTint = FLinearColor::White;

	/**
	 *  Its own ways (Boris 2026-12-03): clips of tier_clips.py it plays now and then while it stands at rest (the owl
	 *  also while it sits waiting), one of them every EigenheitPause seconds
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Eigenart")
	TArray<FName> Eigenheiten;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Eigenart")
	FVector2D EigenheitPause = FVector2D(6.0f, 14.0f);

	/**
	 *  What moves on its skin without bones (vertex colour R of tier_bewegung.py, World Position Offset of
	 *  M_Sturm_Kreatur): loose mass swings after the jolts of its body, on a spring (cm per m/s² of the pelvis, the
	 *  spring's stiffness and damping), and flutters in the wind (cm at rest, more as it runs)
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Eigenart", meta = (ClampMin = 0))
	float Schwapp = 0.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Eigenart", meta = (ClampMin = 0.1))
	float SchwappFeder = 40.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Eigenart", meta = (ClampMin = 0))
	float SchwappDaempfung = 5.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Eigenart", meta = (ClampMin = 0))
	float Wind = 0.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Eigenart", meta = (ClampMin = 0))
	float WindLauf = 0.0f;

	/** The forge in it (Donnerbock): steam rises off its back, the air shimmers round it, the seams go red-hot and the
	 *  back spikes ring (vertex colour G) as it heats up running, shuddering and stomping */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Eigenart")
	bool bSchmiede = false;

	/** Its weight (Mnemoth): every footfall shakes the view of players near (1 = a heavy blow) out to TrittWeite cm,
	 *  and throws up dust */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Eigenart", meta = (ClampMin = 0))
	float TrittBeben = 0.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Eigenart", meta = (ClampMin = 0))
	float TrittWeite = 1600.0f;

	/** It remembers the spells it sees (Mnemoth): each one is cut into its tusks as a sign in the spell's colour, and
	 *  the signs of that element light up whenever a player near casts it */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Eigenart")
	bool bZeichenGedaechtnis = false;

	/** Sparks jump between its fur and the spikes of its back while it plays this clip (Donnerwiesel: Rolle) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Eigenart")
	FName FunkenClip;

	/**
	 *  Roaming (Boris 2026-12-03): with nobody about it walks to a spot within this radius of where it was put (cm),
	 *  stands there a while (doing its own things) and goes on; 0 stays put (the owl waits on its perch)
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Eigenart", meta = (ClampMin = 0))
	float StreifRadius = 1200.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Eigenart")
	FVector2D StreifPause = FVector2D(6.0f, 14.0f);

	/** Whoever hurts it, it hunts down: for these seconds it looks for prey out to RacheWeite (cm) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Eigenart", meta = (ClampMin = 0))
	float RacheDauer = 15.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Eigenart", meta = (ClampMin = 0))
	float RacheWeite = 6000.0f;

	/** Polarlicht: how near the curtain burns (cm), damage every half second, how long it hangs after the sweep, how
	 *  fast the owl sweeps (cm/s) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Kraft")
	float PolarlichtRadius = 170.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Kraft")
	float PolarlichtSchaden = 4.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Kraft")
	float PolarlichtDauer = 3.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Kraft")
	float PolarlichtTempo = 650.0f;
};

/** A creature of the Sturmzinnen: the night creature's walking, charging and dying, plus what is its own (the wool) */
UCLASS()
class AVaelSturmTier : public AVaelNightCreature
{
	GENERATED_BODY()

public:
	AVaelSturmTier();
	virtual void Tick(float DeltaSeconds) override;

	/** Plays one of its own clips now (tier_clips.py acts: Beben, Rolle, Putzen_L ...); false if it has no such clip */
	bool PlayEigenheit(FName Clip);

	/** Share of its cloud wool still on it (1 without wool) */
	float GetWool() const;

protected:
	virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override;
	virtual void OnDamageTaken(float Damage, const FGameplayTagContainer& DamageTags) override;
	virtual void Die() override;
	virtual void OnAttackLanded(const FVaelNightAttack& Attack) override;
	virtual void TickBehavior(float DeltaSeconds) override;
	virtual float GetHuntRange() const override;
	virtual void OnConstruction(const FTransform& Transform) override;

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

	// ---- its own ways (VaelSturmEigenart.cpp)
	void TickEigenart(float DeltaSeconds);
	void TickEigenheit(float DeltaSeconds);
	void TickSchwapp(float DeltaSeconds);
	void TickSchmiede(float DeltaSeconds);
	void TickTritte();
	void TickZeichen(float DeltaSeconds);
	void TickFunken(float DeltaSeconds);
	void SetMaterialScalar(FName Name, float Value);
	void SetMaterialVector(FName Name, const FLinearColor& Value);
	void SpielerZauber(EVaelCastResult Result, const class UVaelFormula* Formula, TWeakObjectPtr<AActor> Caster);
	void TickPolarlicht(float DeltaSeconds);
	bool IstRuhig() const;
	FLinearColor GetAuroraA() const;
	FLinearColor GetAuroraB() const;

	/** The clip of its own it plays, when it ends, when the next comes */
	FName EigenClip;
	float EigenEnde = 0.0f;
	float EigenNaechste = 0.0f;
	float EigenStart = 0.0f;

	/** The spring of its loose mass (world cm) and the pelvis it swings after */
	FVector SchwappOrt = FVector::ZeroVector;
	FVector SchwappTempo = FVector::ZeroVector;
	FVector BeckenAlt = FVector::ZeroVector;
	FVector BeckenTempoAlt = FVector::ZeroVector;
	bool bBeckenBekannt = false;

	/** The forge: heat 0..1, steam and shimmer cards */
	float Hitze = 0.0f;
	float DampfUhr = 0.0f;
	struct FDampf
	{
		FVector Ort = FVector::ZeroVector;
		FVector Tempo = FVector::ZeroVector;
		float Alter = 0.0f;
		float Leben = 1.0f;
		float Groesse = 20.0f;
		bool bFlimmern = false;
	};
	TArray<FDampf> Dampf;
	UPROPERTY(Transient)
	TObjectPtr<class UVaelCloudCardsComponent> DampfKarten;
	UPROPERTY(Transient)
	TObjectPtr<class UVaelCloudCardsComponent> FlimmerKarten;

	/** Footfalls: whether each foot was up */
	bool bFussOben[4] = { false, false, false, false };

	/** The signs on its tusks: per slot colour, depth (0..1, cut in over a second) and flash; the 16 x 1 texture */
	FLinearColor ZeichenFarbe[16];
	float ZeichenTiefe[16] = {};
	float ZeichenZiel[16] = {};
	float ZeichenBlitz[16] = {};
	EVaelElement ZeichenElement[16] = {};
	bool bZeichenGeaendert = false;
	float ZeichenSuchUhr = 0.0f;
	TArray<TWeakObjectPtr<class UVaelElementComponent>> ZeichenQuellen;
	UPROPERTY(Transient)
	TObjectPtr<class UTexture2D> ZeichenTextur;

	float FunkenUhr = 0.0f;
	bool bAuroraB = false;

	/** Cost: the material values last sent (sent again only when they change), the signs' texture written at most
	 *  ten times a second, and whether anyone sees it (its steam, dust and sparks only run then) */
	TMap<FName, FLinearColor> MaterialWerte;
	float ZeichenSchreibUhr = 0.0f;
	bool bZeichenErstellt = false;
	bool bGesehen = true;

	/** The aurora sweep: its curtain, where it set off, which way, how much it bends, when; the next burn */
	TWeakObjectPtr<class AVaelPolarlicht> Vorhang;
	FVector SpurStart = FVector::ZeroVector;
	FVector SpurRichtung = FVector::ForwardVector;
	float SpurBiege = 0.0f;
	float SpurZeit = 0.0f;
	float SpurPunktUhr = 0.0f;
	bool bSpur = false;
	float PolarTakt = 0.0f;
	bool bClipsGeladen = false;

	/** Roaming: where it was put, when it sets off next; until when it hunts for revenge */
	void TickStreifen(float DeltaSeconds);
	FVector StreifMitte = FVector::ZeroVector;
	bool bStreifMitte = false;
	float StreifNaechste = 0.0f;
	float RacheBis = 0.0f;
};

/**
 *  The creatures to place in a level (Place Actors, or BP_<Name> in their folder): each brings its own values, its
 *  model and its whole behaviour; no data asset needed
 */
UCLASS() class AVaelDonnerbock : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
UCLASS() class AVaelGrollhetzer : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
UCLASS() class AVaelDonnerwiesel : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
UCLASS() class AVaelGrabhirsch : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
UCLASS() class AVaelMnemoth : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
UCLASS() class AVaelSchleiermahr : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
UCLASS() class AVaelScherbenuhu : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
UCLASS() class AVaelBannkatze : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
UCLASS() class AVaelLawinenschrat : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
UCLASS() class AVaelSturmhulda : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
/** 2026-12-06 night: built with the same tools, living in the Aschenmark (four) and the Eisenschlund (Grottenulm stages) */
UCLASS() class AVaelDornmoloch : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
UCLASS() class AVaelMalachitstier : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
UCLASS() class AVaelDreirachen : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
UCLASS() class AVaelZunderfuchs : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
UCLASS() class AVaelGrottenulmBaby : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
UCLASS() class AVaelGrottenulmJugend : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
UCLASS() class AVaelGrottenulmSchatten : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };
UCLASS() class AVaelGrottenulmLicht : public AVaelSturmTier { GENERATED_BODY() protected: virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override; };

UCLASS(BlueprintType) class UVaelDonnerbockData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelDonnerbockData(); };
UCLASS(BlueprintType) class UVaelGrollhetzerData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelGrollhetzerData(); };
UCLASS(BlueprintType) class UVaelDonnerwieselData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelDonnerwieselData(); };
UCLASS(BlueprintType) class UVaelGrabhirschData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelGrabhirschData(); };
UCLASS(BlueprintType) class UVaelMnemothData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelMnemothData(); };
UCLASS(BlueprintType) class UVaelSchleiermahrData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelSchleiermahrData(); };
UCLASS(BlueprintType) class UVaelScherbenuhuData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelScherbenuhuData(); };
UCLASS(BlueprintType) class UVaelBannkatzeData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelBannkatzeData(); };
UCLASS(BlueprintType) class UVaelLawinenschratData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelLawinenschratData(); };
UCLASS(BlueprintType) class UVaelSturmhuldaData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelSturmhuldaData(); };
UCLASS(BlueprintType) class UVaelDornmolochData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelDornmolochData(); };
UCLASS(BlueprintType) class UVaelMalachitstierData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelMalachitstierData(); };
UCLASS(BlueprintType) class UVaelDreirachenData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelDreirachenData(); };
UCLASS(BlueprintType) class UVaelZunderfuchsData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelZunderfuchsData(); };
UCLASS(BlueprintType) class UVaelGrottenulmBabyData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelGrottenulmBabyData(); };
UCLASS(BlueprintType) class UVaelGrottenulmJugendData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelGrottenulmJugendData(); };
UCLASS(BlueprintType) class UVaelGrottenulmSchattenData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelGrottenulmSchattenData(); };
UCLASS(BlueprintType) class UVaelGrottenulmLichtData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelGrottenulmLichtData(); };
/** Only to try the pipeline: the Rankenluchs mesh run through Tools/Sturmzinnen (delete with its assets) */
UCLASS(BlueprintType) class UVaelSturmTesttierData : public UVaelSturmTierData { GENERATED_BODY() public: UVaelSturmTesttierData(); };

namespace VaelSturmTier
{
	/** The data of a Sturmzinnen creature by (the start of) its name, null if none fits */
	VAEL_API UVaelSturmTierData* DataFromName(const FString& Name);
	/** All of them, for "alle" */
	VAEL_API TArray<UVaelSturmTierData*> AllData();
}
