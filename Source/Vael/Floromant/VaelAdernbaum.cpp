// Copyright Epic Games, Inc. All Rights Reserved.

#include "Floromant/VaelAdernbaum.h"
#include "Engine/World.h"
#include "Floromant/VaelFireLimb.h"
#include "Floromant/VaelFloromantComponent.h"
#include "GameFramework/PlayerController.h"
#include "Nature/VaelGarden.h"
#include "Player/VaelCharacter.h"
#include "Vael.h"

#define LOCTEXT_NAMESPACE "VaelAdernbaum"

#include "Floromant/VaelAdernbaumData.inl"

namespace
{
	struct FAderNet
	{
		TArray<TArray<int32>> Neighbours;
		TMap<FName, int32> ById;
		TMap<FName, int32> ByPlant;
		int32 Start = 0;

		FAderNet()
		{
			const int32 Count = UE_ARRAY_COUNT(GAderNodes);
			Neighbours.SetNum(Count);
			for (int32 Index = 0; Index < Count; ++Index)
			{
				ById.Add(GAderNodes[Index].Id, Index);
				if (GAderNodes[Index].Type == EVaelAderType::Plant && GAderNodes[Index].Plant != nullptr)
				{
					ByPlant.Add(GAderNodes[Index].Plant, Index);
				}
				if (GAderNodes[Index].Type == EVaelAderType::Start)
				{
					Start = Index;
				}
			}
			for (const int32 (&Link)[2] : GAderLinks)
			{
				Neighbours[Link[0]].AddUnique(Link[1]);
				Neighbours[Link[1]].AddUnique(Link[0]);
			}
		}
	};

	const FAderNet& Net()
	{
		static const FAderNet Instance;
		return Instance;
	}

	/** The garden's name for a cup knot, none for the others */
	FName CupOf(const FVaelAderNodeDef& Node)
	{
		if (Node.Type != EVaelAderType::Cup)
		{
			return NAME_None;
		}
		return FCString::Strstr(Node.Id, TEXT("heil")) != nullptr ? FName(TEXT("Heilkelch")) : FName(TEXT("Erntekelch"));
	}

	FText ElementName(TCHAR Element)
	{
		switch (Element)
		{
		case TEXT('F'):	return LOCTEXT("Fire", "Feuer");
		case TEXT('W'):	return LOCTEXT("Water", "Wasser");
		case TEXT('E'):	return LOCTEXT("Earth", "Erde");
		case TEXT('L'):	return LOCTEXT("Air", "Luft");
		default:		return FText::GetEmpty();
		}
	}
}

UVaelAdernbaumComponent::UVaelAdernbaumComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

int32 UVaelAdernbaumComponent::Num()
{
	return UE_ARRAY_COUNT(GAderNodes);
}

const FVaelAderNodeDef& UVaelAdernbaumComponent::Node(int32 Index)
{
	check(Index >= 0 && Index < Num());
	return GAderNodes[Index];
}

const TArray<int32>& UVaelAdernbaumComponent::Neighbours(int32 Index)
{
	return Net().Neighbours[Index];
}

int32 UVaelAdernbaumComponent::Find(FName Id)
{
	const int32* Index = Net().ById.Find(Id);
	return Index != nullptr ? *Index : INDEX_NONE;
}

int32 UVaelAdernbaumComponent::FindPlant(FName PlantId)
{
	const int32* Index = Net().ByPlant.Find(PlantId);
	return Index != nullptr ? *Index : INDEX_NONE;
}

FText UVaelAdernbaumComponent::GetTypeName(EVaelAderType Type)
{
	switch (Type)
	{
	case EVaelAderType::Start:			return LOCTEXT("TStart", "Anfang");
	case EVaelAderType::Small:			return LOCTEXT("TSmall", "Kleiner Knoten");
	case EVaelAderType::Mid:			return LOCTEXT("TMid", "Mittlerer Knoten");
	case EVaelAderType::Gate:			return LOCTEXT("TGate", "Tor eines Asts");
	case EVaelAderType::Stem:			return LOCTEXT("TStem", "Stamm");
	case EVaelAderType::Cup:			return LOCTEXT("TCup", "Passiver Kelch, kostet keinen Punkt");
	case EVaelAderType::Cross:			return LOCTEXT("TCross", "Kreuzweg");
	case EVaelAderType::CrossMaster:	return LOCTEXT("TCrossMaster", "Meister des Kreuzwegs");
	case EVaelAderType::Plant:			return LOCTEXT("TPlant", "Pflanze");
	case EVaelAderType::TowerRoot:		return LOCTEXT("TTowerRoot", "Turmwurzel");
	case EVaelAderType::Key:			return LOCTEXT("TKey", "Fähigkeit");
	case EVaelAderType::Boon:			return LOCTEXT("TBoon", "Verstärkung");
	case EVaelAderType::Master:			return LOCTEXT("TMaster", "Meister");
	case EVaelAderType::Crown:			return LOCTEXT("TCrown", "Krone");
	case EVaelAderType::OreCrown:		return LOCTEXT("TOreCrown", "Erzkrone");
	case EVaelAderType::OreSmall:		return LOCTEXT("TOreSmall", "Erzknoten");
	case EVaelAderType::Ore:			return LOCTEXT("TOre", "Erzpflanze");
	case EVaelAderType::Tower:			return LOCTEXT("TTower", "Turmstufe");
	case EVaelAderType::TowerMaster:	return LOCTEXT("TTowerMaster", "Turmmeister");
	case EVaelAderType::Portal:			return LOCTEXT("TPortal", "Pforte zu einer anderen Klasse");
	default:							return FText::GetEmpty();
	}
}

AVaelCharacter* UVaelAdernbaumComponent::GetCharacter() const
{
	return Cast<AVaelCharacter>(GetOwner());
}

bool UVaelAdernbaumComponent::IsTaken(int32 Index) const
{
	if (Index < 0 || Index >= Num())
	{
		return bForced;
	}
	const FVaelAderNodeDef& Def = GAderNodes[Index];
	if (Def.Type == EVaelAderType::Start)
	{
		return true;
	}
	if (Def.Type == EVaelAderType::Cup)
	{
		const UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(this);
		return bForced || (Garden != nullptr && Garden->IsCupOpen(CupOf(Def), GetCharacter()));
	}
	return bForced || Taken.Contains(Index);
}

bool UVaelAdernbaumComponent::IsPlantTaken(FName PlantId) const
{
	const int32 Index = FindPlant(PlantId);
	return Index == INDEX_NONE ? bForced : IsTaken(Index);
}

int32 UVaelAdernbaumComponent::CountPlants(TCHAR Element, bool bOre) const
{
	int32 Count = 0;
	for (int32 Index = 0; Index < Num(); ++Index)
	{
		const FVaelAderNodeDef& Def = GAderNodes[Index];
		if (Def.Element == Element && Def.Type == (bOre ? EVaelAderType::Ore : EVaelAderType::Plant) && IsTaken(Index))
		{
			++Count;
		}
	}
	return Count;
}

// Boris 2026-12-18: she walks one tower path only (Vielköpfig, Verwachsen or Kreuzturm); the name after the dot of its group
static FString TowerPathOf(const FVaelAderNodeDef& Def)
{
	const FString Group = Def.Group != nullptr ? FString(Def.Group) : FString();
	FString Left, Right;
	if ((Group.StartsWith(TEXT("Turmpfad")) || Group.StartsWith(TEXT("Turmmeister"))) && Group.Split(TEXT(" · "), &Left, &Right))
	{
		return Right;
	}
	return FString();
}

bool UVaelAdernbaumComponent::IsNextToTaken(int32 Index) const
{
	for (const int32 Other : Neighbours(Index))
	{
		if (IsTaken(Other) && GAderNodes[Other].Type != EVaelAderType::Cup)
		{
			return true;
		}
	}
	return false;
}

FText UVaelAdernbaumComponent::GetLockReason(int32 Index) const
{
	if (Index < 0 || Index >= Num() || bForced)
	{
		return FText::GetEmpty();
	}
	const FVaelAderNodeDef& Def = GAderNodes[Index];
	const AVaelCharacter* Character = GetCharacter();
	if (Def.Type == EVaelAderType::Cup)
	{
		return IsTaken(Index) ? FText::GetEmpty() : LOCTEXT("CupShut", "Öffnet sich, wenn sie den Kelch im Regen einer Motte pflückt");
	}
	if (Def.Type == EVaelAderType::Plant)
	{
		const FName PlantId = Def.Plant != nullptr ? FName(Def.Plant) : NAME_None;
		const FVaelSeedPlant* Plant = UVaelGardenSubsystem::FindPlant(PlantId);
		const UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(this);
		if (Plant == nullptr)
		{
			return LOCTEXT("PlantMissing", "Diese Pflanze wächst noch nirgends in Vael");
		}
		if (Garden == nullptr || !Garden->HasBloomed(PlantId))
		{
			return LOCTEXT("PlantShut", "Öffnet sich, wenn ihre Saat gekeimt ist");
		}
		if (Character != nullptr && Character->GetLevel() < Plant->Level)
		{
			return FText::Format(LOCTEXT("PlantLevel", "Ab Stufe {0}"), Plant->Level);
		}
	}
	if (const FString Path = TowerPathOf(Def); !Path.IsEmpty())
	{
		for (int32 Other = 0; Other < Num(); ++Other)
		{
			const FString OtherPath = TowerPathOf(GAderNodes[Other]);
			if (!OtherPath.IsEmpty() && OtherPath != Path && IsTaken(Other))
			{
				return FText::Format(LOCTEXT("TowerPathTaken", "Sie geht schon den Turmpfad {0}"), FText::FromString(OtherPath));
			}
		}
	}
	if (Def.Type == EVaelAderType::Portal)
	{
		return LOCTEXT("PortalShut", "Öffnet sich nach dem Sieg über den Endgegner im Herz");
	}
	if (Def.bAfterVow && (Character == nullptr || Character->GetPath() == EVaelPath::None))
	{
		return LOCTEXT("VowShut", "Öffnet sich nach dem Schwur");
	}
	if (Def.NeedCount > 0)
	{
		if (Def.NeedElement2 != 0)
		{
			if (CountPlants(Def.NeedElement, false) < Def.NeedCount || CountPlants(Def.NeedElement2, false) < Def.NeedCount)
			{
				return FText::Format(LOCTEXT("NeedTwo", "Braucht je {0} Pflanzen {1} und {2}"), Def.NeedCount, ElementName(Def.NeedElement), ElementName(Def.NeedElement2));
			}
		}
		else if (CountPlants(Def.NeedElement, Def.bNeedOre) < Def.NeedCount)
		{
			return FText::Format(Def.bNeedOre ? LOCTEXT("NeedOre", "Braucht {0} Erzpflanzen {1}") : LOCTEXT("NeedPlants", "Braucht {0} Pflanzen {1}"),
				Def.NeedCount, ElementName(Def.NeedElement));
		}
	}
	return FText::GetEmpty();
}

EVaelAderState UVaelAdernbaumComponent::GetState(int32 Index) const
{
	if (IsTaken(Index))
	{
		return EVaelAderState::Taken;
	}
	const FVaelAderNodeDef& Def = Node(Index);
	if (Def.Type == EVaelAderType::Cup)
	{
		return EVaelAderState::Locked;
	}
	if (!IsNextToTaken(Index))
	{
		return EVaelAderState::Far;
	}
	return GetLockReason(Index).IsEmpty() && GetPointsFree() > 0 ? EVaelAderState::Open : EVaelAderState::Locked;
}

bool UVaelAdernbaumComponent::Take(int32 Index, FText* OutReason)
{
	const auto Refuse = [OutReason](const FText& Reason)
	{
		if (OutReason != nullptr)
		{
			*OutReason = Reason;
		}
		return false;
	};
	if (Index < 0 || Index >= Num() || IsTaken(Index))
	{
		return false;
	}
	if (GAderNodes[Index].Type == EVaelAderType::Cup)
	{
		return Refuse(GetLockReason(Index));
	}
	if (!IsNextToTaken(Index))
	{
		return Refuse(LOCTEXT("TooFar", "Muss an einem genommenen Knoten hängen"));
	}
	const FText Reason = GetLockReason(Index);
	if (!Reason.IsEmpty())
	{
		return Refuse(Reason);
	}
	if (GetPointsFree() <= 0)
	{
		return Refuse(LOCTEXT("NoPoints", "Kein Adernpunkt frei"));
	}
	Taken.Add(Index);
	UE_LOG(LogVael, Log, TEXT("Adernbaum: '%s' takes %s (%d of %d points)"), *GetNameSafe(GetOwner()), GAderNodes[Index].Id, GetPointsUsed(), GetPointsTotal());
	PlaceOnButton(Index);
	Changed();
	return true;
}

bool UVaelAdernbaumComponent::StaysConnectedWithout(int32 Index) const
{
	const int32 Start = Net().Start;
	TSet<int32> Seen = { Start };
	TArray<int32> Open = { Start };
	while (Open.Num() > 0)
	{
		const int32 Current = Open.Pop(EAllowShrinking::No);
		for (const int32 Other : Neighbours(Current))
		{
			if (Other != Index && Taken.Contains(Other) && !Seen.Contains(Other))
			{
				Seen.Add(Other);
				Open.Add(Other);
			}
		}
	}
	for (const int32 Other : Taken)
	{
		if (Other != Index && !Seen.Contains(Other))
		{
			return false;
		}
	}
	return true;
}

bool UVaelAdernbaumComponent::Release(int32 Index, FText* OutReason)
{
	if (!Taken.Contains(Index))
	{
		return false;
	}
	if (!StaysConnectedWithout(Index))
	{
		if (OutReason != nullptr)
		{
			*OutReason = LOCTEXT("Holds", "Andere Knoten hängen daran");
		}
		return false;
	}
	Taken.Remove(Index);
	SetSlot(GetKeyOf(GAderNodes[Index].Id), NAME_None);
	Changed();
	return true;
}

void UVaelAdernbaumComponent::ReleaseAll()
{
	Taken.Reset();
	for (FName& Slot : Slots)
	{
		Slot = NAME_None;
	}
	Changed();
}

void UVaelAdernbaumComponent::SetForced(bool bInForced)
{
	bForced = bInForced;
	Changed();
}

int32 UVaelAdernbaumComponent::GetPointsTotal() const
{
	const AVaelCharacter* Character = GetCharacter();
	return (Character != nullptr ? Character->GetLevel() - 1 : 0) + DeedPoints + (bForced ? 1000 : 0);
}

int32 UVaelAdernbaumComponent::GetPointsUsed() const
{
	return Taken.Num();
}

TArray<FName> UVaelAdernbaumComponent::GetTakenIds() const
{
	TArray<FName> Ids;
	for (const int32 Index : Taken)
	{
		Ids.Add(GAderNodes[Index].Id);
	}
	return Ids;
}

void UVaelAdernbaumComponent::SetTakenIds(const TArray<FName>& Ids)
{
	Taken.Reset();
	for (const FName& Id : Ids)
	{
		const int32 Index = Find(Id);
		if (Index != INDEX_NONE && GAderNodes[Index].Type != EVaelAderType::Cup && GAderNodes[Index].Type != EVaelAderType::Start)
		{
			Taken.Add(Index);
		}
	}
	Changed();
}

// --- What the taken knots give (Boris 2026-12-17). Block 1 of the Aschenmark: the start ring and the four gates; the other
// knots follow block by block.

namespace
{
	struct FAderStatDef
	{
		const TCHAR* Id;
		EVaelAderStat Stat;
		float Amount;
	};

	const FAderStatDef GAderStats[] =
	{
		{ TEXT("F_c0"), EVaelAderStat::Health, 5.0f },	{ TEXT("F_c0"), EVaelAderStat::Saft, 5.0f },
		{ TEXT("W_c0"), EVaelAderStat::Health, 5.0f },	{ TEXT("W_c0"), EVaelAderStat::Saft, 5.0f },
		{ TEXT("E_c0"), EVaelAderStat::Health, 5.0f },	{ TEXT("E_c0"), EVaelAderStat::Saft, 5.0f },
		{ TEXT("L_c0"), EVaelAderStat::Health, 5.0f },	{ TEXT("L_c0"), EVaelAderStat::Saft, 5.0f },
		{ TEXT("F_cd"), EVaelAderStat::Growth, 0.1f },
		{ TEXT("W_cd"), EVaelAderStat::Growth, 0.1f },
		{ TEXT("E_cd"), EVaelAderStat::Growth, 0.1f },
		{ TEXT("L_cd"), EVaelAderStat::Growth, 0.1f },
		{ TEXT("F_gate"), EVaelAderStat::FireDamage, 0.05f },
		{ TEXT("W_gate"), EVaelAderStat::Healing, 0.05f },
		{ TEXT("E_gate"), EVaelAderStat::Health, 10.0f },
		{ TEXT("L_gate"), EVaelAderStat::ShotRate, 0.05f },
		// Block 2: the way from the gates to the first plants, the plants themselves and the knots before the stems
		{ TEXT("F_a1"), EVaelAderStat::FireDamage, 0.04f },
		{ TEXT("F_a2"), EVaelAderStat::BurnDuration, 0.06f },
		{ TEXT("W_a1"), EVaelAderStat::Healing, 0.04f },
		{ TEXT("W_a2"), EVaelAderStat::WaterDamage, 0.05f },
		{ TEXT("E_a1"), EVaelAderStat::Health, 8.0f },
		{ TEXT("E_a2"), EVaelAderStat::EarthResist, 0.05f },
		{ TEXT("L_a1"), EVaelAderStat::AirDamage, 0.04f },
		{ TEXT("L_a2"), EVaelAderStat::Dodge, 0.05f },
		{ TEXT("F_stem"), EVaelAderStat::ThistleSpeed, 0.1f },
		{ TEXT("W_stem"), EVaelAderStat::PlantLife, 0.05f },
		{ TEXT("E_stem"), EVaelAderStat::HoldTime, 0.05f },
		{ TEXT("L_stem"), EVaelAderStat::ShotRange, 0.05f },
		{ TEXT("F_h1"), EVaelAderStat::Growth, 0.02f },
		{ TEXT("E_h1"), EVaelAderStat::Growth, 0.02f },
		{ TEXT("L_h1"), EVaelAderStat::Growth, 0.02f },
		{ TEXT("W_h1"), EVaelAderStat::Growth, 0.02f },
		{ TEXT("W_h2"), EVaelAderStat::Saft, 5.0f },
		{ TEXT("F_h2"), EVaelAderStat::Saft, 5.0f },
		{ TEXT("E_h2"), EVaelAderStat::Saft, 5.0f },
		{ TEXT("L_h2"), EVaelAderStat::Saft, 5.0f },
	};

	/** Knots that are a deed on a button, with the button they take first. Only those already built stand here. */
	struct FAderActiveDef
	{
		const TCHAR* Id;
		EVaelArtKey First;
	};

	const FAderActiveDef GAderActives[] =
	{
		{ TEXT("kreuzschuss"), EVaelArtKey::Cross },
		{ TEXT("F_st0"), EVaelArtKey::Square },
		{ TEXT("F_st1"), EVaelArtKey::Triangle },
		{ TEXT("F_st2"), EVaelArtKey::Triangle },
		{ TEXT("E_st0"), EVaelArtKey::Triangle },
		{ TEXT("F_A3"), EVaelArtKey::Cross },
		{ TEXT("F_S3"), EVaelArtKey::Triangle },
	};

	int32 SlotIndex(EVaelArtKey Key)
	{
		return Key == EVaelArtKey::Cross ? 0 : Key == EVaelArtKey::Square ? 1 : Key == EVaelArtKey::Triangle ? 2 : INDEX_NONE;
	}

	const EVaelArtKey GSlotKeys[3] = { EVaelArtKey::Cross, EVaelArtKey::Square, EVaelArtKey::Triangle };
}

float UVaelAdernbaumComponent::GetStat(EVaelAderStat Stat) const
{
	float Sum = 0.0f;
	for (const FAderStatDef& Def : GAderStats)
	{
		if (Def.Stat == Stat && IsTaken(FName(Def.Id)))
		{
			Sum += Def.Amount;
		}
	}
	return Sum;
}

float UVaelAdernbaumComponent::GetWorldGrowth(const UObject* WorldContext)
{
	const UWorld* World = WorldContext != nullptr ? WorldContext->GetWorld() : nullptr;
	float Best = 0.0f;
	if (World == nullptr)
	{
		return Best;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const AVaelCharacter* Player = It->Get() != nullptr ? It->Get()->GetPawn<AVaelCharacter>() : nullptr;
		if (Player != nullptr && Player->IsFloromant() && Player->GetFloromant() != nullptr)
		{
			Best = FMath::Max(Best, Player->GetFloromant()->GetAdernbaum()->GetStat(EVaelAderStat::Growth));
		}
	}
	return Best;
}

const UVaelAdernbaumComponent* UVaelAdernbaumComponent::Of(const AActor* Actor)
{
	// A shot belongs to its instigator, a tower or plant to its gardener (their instigator too); a few steps are enough
	for (int32 Step = 0; Step < 4 && Actor != nullptr; ++Step)
	{
		if (const AVaelCharacter* Character = Cast<AVaelCharacter>(Actor))
		{
			return Character->IsFloromant() && Character->GetFloromant() != nullptr ? Character->GetFloromant()->GetAdernbaum() : nullptr;
		}
		const AActor* Next = Actor->GetInstigator() != nullptr ? static_cast<const AActor*>(Actor->GetInstigator()) : Actor->GetOwner();
		Actor = Next != Actor ? Next : nullptr;
	}
	return nullptr;
}

float UVaelAdernbaumComponent::StatOf(const AActor* Actor, EVaelAderStat Stat)
{
	const UVaelAdernbaumComponent* Tree = Of(Actor);
	return Tree != nullptr ? Tree->GetStat(Stat) : 0.0f;
}

void UVaelAdernbaumComponent::Changed()
{
	if (AVaelCharacter* Character = GetCharacter())
	{
		Character->ApplyAderStats();
	}
}

bool UVaelAdernbaumComponent::IsActiveKnot(int32 Index)
{
	if (Index < 0 || Index >= Num())
	{
		return false;
	}
	for (const FAderActiveDef& Def : GAderActives)
	{
		if (FCString::Strcmp(Def.Id, GAderNodes[Index].Id) == 0)
		{
			return true;
		}
	}
	return false;
}

FName UVaelAdernbaumComponent::GetSlot(EVaelArtKey Key) const
{
	const int32 Slot = SlotIndex(Key);
	return Slot != INDEX_NONE && !Slots[Slot].IsNone() && IsTaken(Slots[Slot]) ? Slots[Slot] : NAME_None;
}

EVaelArtKey UVaelAdernbaumComponent::GetKeyOf(FName Knot) const
{
	for (int32 Slot = 0; Slot < 3; ++Slot)
	{
		if (!Knot.IsNone() && Slots[Slot] == Knot)
		{
			return GSlotKeys[Slot];
		}
	}
	return EVaelArtKey::None;
}

void UVaelAdernbaumComponent::SetSlot(EVaelArtKey Key, FName Knot)
{
	for (FName& Slot : Slots)
	{
		if (!Knot.IsNone() && Slot == Knot)
		{
			Slot = NAME_None;
		}
	}
	const int32 Slot = SlotIndex(Key);
	if (Slot != INDEX_NONE)
	{
		Slots[Slot] = Knot;
	}
}

EVaelArtKey UVaelAdernbaumComponent::CycleSlot(FName Knot)
{
	const EVaelArtKey Now = GetKeyOf(Knot);
	const EVaelArtKey Next = Now == EVaelArtKey::None ? EVaelArtKey::Cross : Now == EVaelArtKey::Cross ? EVaelArtKey::Square
		: Now == EVaelArtKey::Square ? EVaelArtKey::Triangle : EVaelArtKey::None;
	if (Next == EVaelArtKey::None)
	{
		SetSlot(Now, NAME_None);
	}
	else
	{
		SetSlot(Next, Knot);
	}
	return Next;
}

void UVaelAdernbaumComponent::SetSlotIds(const TArray<FName>& Ids)
{
	for (int32 Slot = 0; Slot < 3; ++Slot)
	{
		const FName Knot = Ids.IsValidIndex(Slot) ? Ids[Slot] : NAME_None;
		Slots[Slot] = IsActiveKnot(Find(Knot)) ? Knot : NAME_None;
	}
}

void UVaelAdernbaumComponent::PlaceOnButton(int32 Index)
{
	if (!IsActiveKnot(Index) || GetKeyOf(GAderNodes[Index].Id) != EVaelArtKey::None)
	{
		return;
	}
	EVaelArtKey First = EVaelArtKey::None;
	for (const FAderActiveDef& Def : GAderActives)
	{
		if (FCString::Strcmp(Def.Id, GAderNodes[Index].Id) == 0)
		{
			First = Def.First;
		}
	}
	// Its own button if that is free, else the first free one; with all three full it waits in the tree
	if (GetSlot(First).IsNone())
	{
		SetSlot(First, GAderNodes[Index].Id);
		return;
	}
	for (const EVaelArtKey Key : GSlotKeys)
	{
		if (GetSlot(Key).IsNone())
		{
			SetSlot(Key, GAderNodes[Index].Id);
			return;
		}
	}
}

#undef LOCTEXT_NAMESPACE
