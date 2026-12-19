// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VaelAdernbaum.generated.h"

class AVaelCharacter;

/** The kinds of knots of the Adernbaum (Vael_Quellen/Skilltree/Entwurf5) */
enum class EVaelAderType : uint8
{
	Start,
	Small,
	Mid,
	Gate,
	Stem,
	Cup,
	Cross,
	CrossMaster,
	Plant,
	TowerRoot,
	Key,
	Boon,
	Master,
	Crown,
	OreCrown,
	OreSmall,
	Ore,
	Tower,
	TowerMaster,
	Portal
};

/** One knot of the net as the design page has it (Source/Vael/Floromant/VaelAdernbaumData.inl, made by Tools/Adernbaum) */
struct FVaelAderNodeDef
{
	const TCHAR* Id;
	EVaelAderType Type;
	/** F, W, E or L for the four limbs, 0 for none */
	TCHAR Element;
	/** Place in the circle of the design page, in its units (the start in the middle, fire upwards) */
	float X;
	float Y;
	const TCHAR* Name;
	const TCHAR* Text;
	const TCHAR* Group;
	const TCHAR* Condition;
	/** Plant id of the garden (Glutdistel, Russrose …) for plant and ore knots */
	const TCHAR* Plant;
	/** By way: for plants their light and shadow form, for masters what each way does */
	const TCHAR* Light;
	const TCHAR* Shadow;
	const TCHAR* Twilight;
	/** The two improvements of a plant */
	const TCHAR* ChoiceA;
	const TCHAR* ChoiceB;
	/** Needs this many taken plants (or ore plants) of an element, or two of each of two elements for a crossway */
	TCHAR NeedElement;
	TCHAR NeedElement2;
	int32 NeedCount;
	bool bNeedOre;
	/** Opens only after the vow at the end of act II */
	bool bAfterVow;
};

enum class EVaelArtKey : uint8;

/** What the knots she has taken add up to (Boris 2026-12-17, block 1 of the Aschenmark: the start ring and the four gates) */
enum class EVaelAderStat : uint8
{
	/** More life, flat */
	Health,
	/** More Saft, flat */
	Saft,
	/** Sown plants grow faster: 0.1 = +10 % */
	Growth,
	/** Damage of her fire plants: 0.05 = +5 % */
	FireDamage,
	/** What her plants heal */
	Healing,
	/** Shots per second of her hands */
	ShotRate,
	/** Damage of her water, air and earth plants (block 2) */
	WaterDamage,
	AirDamage,
	EarthDamage,
	/** Seconds her fire keeps burning */
	BurnDuration,
	/** Less damage she takes from fire and from earth */
	FireResist,
	EarthResist,
	/** Chance that a hit misses her */
	Dodge,
	/** Reach of her shots */
	ShotRange,
	/** Speed of the seeds of the Glutdistel */
	ThistleSpeed,
	/** Holding (lassos, roots) lasts longer */
	HoldTime,
	/** Life of her plants */
	PlantLife,
	Num
};

/** What a knot is for her right now */
enum class EVaelAderState : uint8
{
	/** Taken (cups: picked) */
	Taken,
	/** Next to a taken knot, everything it needs is there and a point is free */
	Open,
	/** Next to a taken knot, but something is missing (GetLockReason says what) */
	Locked,
	/** Not reached yet */
	Far
};

/**
 *  The Adernbaum of the Floromant (Boris 2026-12-17: it replaces the Keimgeflecht and is the template for the trees of all classes).
 *  396 knots in one net from the design page Entwurf 5. She takes a knot for one Adernpunkt when it touches a taken one; plants
 *  open once they have bloomed and her level is high enough, masters after the vow, the gates to other classes after the end of
 *  the Herz. Heilkelch and Erntekelch cost nothing: they are taken the moment she picks them. Points: one per level after the
 *  first plus points from deeds (about 85 at the end of the story, about 120 at level 100).
 *
 *  So far only the fire limb (VaelFireLimb) and the Drachenerbe of the towers act on what is taken; the rest is the frame for
 *  making every knot work.
 */
UCLASS()
class UVaelAdernbaumComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVaelAdernbaumComponent();

	// --- The net, the same for everyone

	static int32 Num();
	static const FVaelAderNodeDef& Node(int32 Index);
	static const TArray<int32>& Neighbours(int32 Index);

	/** Index of a knot by its id (F_A3, t_E2 …), INDEX_NONE if there is none */
	static int32 Find(FName Id);

	/** The knot of a plant of the garden, INDEX_NONE if the tree has none */
	static int32 FindPlant(FName PlantId);

	static FText GetTypeName(EVaelAderType Type);

	// --- What she has

	bool IsTaken(int32 Index) const;
	bool IsTaken(FName Id) const { return IsTaken(Find(Id)); }

	/** True if the plant's knot is taken (or everything is forced open) */
	bool IsPlantTaken(FName PlantId) const;

	EVaelAderState GetState(int32 Index) const;

	/** Why a knot cannot be taken now; empty if it can */
	FText GetLockReason(int32 Index) const;

	/** Takes a knot for a point. False (and a reason) if it cannot */
	bool Take(int32 Index, FText* OutReason = nullptr);

	/** Gives a knot back, if every other taken knot still hangs on the start without it */
	bool Release(int32 Index, FText* OutReason = nullptr);

	/** Gives everything back (the Refugium will charge for this later) */
	void ReleaseAll();

	int32 GetPointsTotal() const;
	int32 GetPointsUsed() const;
	int32 GetPointsFree() const { return GetPointsTotal() - GetPointsUsed(); }

	/** Points from deeds (quests, bosses, seed offerings); the source of these is still to come */
	int32 GetDeedPoints() const { return DeedPoints; }
	void AddDeedPoints(int32 Amount) { DeedPoints = FMath::Max(DeedPoints + Amount, 0); }

	/** Taken plants (or ore plants) of an element: F, W, E, L */
	int32 CountPlants(TCHAR Element, bool bOre) const;

	/** Opens every knot and ignores points and conditions (cheat VaelAdernbaumOffen) */
	void SetForced(bool bInForced);
	bool IsForced() const { return bForced; }

	/** Taken knots by id, for the save */
	TArray<FName> GetTakenIds() const;
	void SetTakenIds(const TArray<FName>& Ids);

	// --- What the taken knots give

	/** Sum of one stat over the taken knots */
	float GetStat(EVaelAderStat Stat) const;

	/** The fastest growth any Floromant in the world has, for the shared garden */
	static float GetWorldGrowth(const UObject* WorldContext);

	/** The tree of the Floromant behind an actor: herself, or her shot, tower or plant (through its instigator). Null for anyone else */
	static const UVaelAdernbaumComponent* Of(const AActor* Actor);

	/** Stat of the Floromant behind an actor, 0 for anyone else */
	static float StatOf(const AActor* Actor, EVaelAderStat Stat);

	// --- Buttons (Boris 2026-12-17): Cross, Square and Triangle carry any active knot she has taken; Circle stays the dodge

	/** True for knots that are a deed on a button (Kreuzschuss, Verwurzeln, the arts …) and are built */
	static bool IsActiveKnot(int32 Index);

	/** The knot on a button, None if it is empty or the knot is not taken */
	FName GetSlot(EVaelArtKey Key) const;
	EVaelArtKey GetKeyOf(FName Knot) const;

	/** Lays a knot on a button (None takes it off); it leaves any other button */
	void SetSlot(EVaelArtKey Key, FName Knot);

	/** Moves a knot to the next button: none, Cross, Square, Triangle, none */
	EVaelArtKey CycleSlot(FName Knot);

	TArray<FName> GetSlotIds() const { return { Slots[0], Slots[1], Slots[2] }; }
	void SetSlotIds(const TArray<FName>& Ids);

private:

	/** Life, Saft and the like follow what is taken */
	void Changed();

	/** A freshly taken active knot lies on its own button, or the first free one */
	void PlaceOnButton(int32 Index);

	AVaelCharacter* GetCharacter() const;

	bool IsNextToTaken(int32 Index) const;

	/** True if all taken knots still reach the start when this one is left out */
	bool StaysConnectedWithout(int32 Index) const;

	TSet<int32> Taken;
	int32 DeedPoints = 0;
	bool bForced = false;
	FName Slots[3];
};
