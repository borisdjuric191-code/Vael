// Copyright Epic Games, Inc. All Rights Reserved.

// The Adernbaum of the Floromant as a net (Boris 2026-12-17: it replaces the Keimgeflecht). All 396 knots of the design page
// Vael_Quellen/Skilltree/Entwurf5 in their circle: the start in the middle, fire up, water left, earth down, air right. The view
// follows the selection; the panel on the right tells what the knot does and why it is shut. A painted HUD from Tripo will cover
// this net later, so it stays plain: lines, discs, rings and the round plant pictures of the herbarium.

#include "UI/VaelHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Floromant/VaelAdernbaum.h"
#include "Floromant/VaelFireLimb.h"
#include "Floromant/VaelFloromantComponent.h"
#include "Floromant/VaelFloromantSettings.h"
#include "Nature/VaelGarden.h"
#include "Player/VaelCharacter.h"
#include "Player/VaelPlayerController.h"

#define LOCTEXT_NAMESPACE "VaelAdernbaum"

namespace
{
	FLinearColor AstRgb(uint8 R, uint8 G, uint8 B, uint8 A = 255)
	{
		return FLinearColor(FColor(R, G, B, A));
	}

	/** Size of a knot in the units of the net, as on the design page */
	float KnotSize(EVaelAderType Type)
	{
		switch (Type)
		{
		case EVaelAderType::Start:			return 36.0f;
		case EVaelAderType::Small:			return 9.0f;
		case EVaelAderType::OreSmall:		return 10.0f;
		case EVaelAderType::Mid:			return 13.0f;
		case EVaelAderType::Gate:			return 20.0f;
		case EVaelAderType::Stem:			return 17.0f;
		case EVaelAderType::Cup:			return 21.0f;
		case EVaelAderType::Cross:			return 22.0f;
		case EVaelAderType::CrossMaster:	return 23.0f;
		case EVaelAderType::Plant:			return 17.0f;
		case EVaelAderType::TowerRoot:		return 23.0f;
		case EVaelAderType::Key:			return 27.0f;
		case EVaelAderType::Boon:			return 17.0f;
		case EVaelAderType::Master:			return 30.0f;
		case EVaelAderType::Crown:			return 28.0f;
		case EVaelAderType::OreCrown:		return 27.0f;
		case EVaelAderType::Ore:			return 19.0f;
		case EVaelAderType::Tower:			return 18.0f;
		case EVaelAderType::TowerMaster:	return 28.0f;
		case EVaelAderType::Portal:			return 26.0f;
		default:							return 10.0f;
		}
	}

	FLinearColor ElementColor(TCHAR Element)
	{
		switch (Element)
		{
		case TEXT('F'):	return AstRgb(232, 116, 59);
		case TEXT('W'):	return AstRgb(90, 160, 225);
		case TEXT('E'):	return AstRgb(128, 182, 92);
		case TEXT('L'):	return AstRgb(176, 214, 226);
		default:		return AstRgb(201, 164, 106);
		}
	}

	FLinearColor TypeColor(const FVaelAderNodeDef& Def)
	{
		switch (Def.Type)
		{
		case EVaelAderType::Cup:			return AstRgb(127, 208, 192);
		case EVaelAderType::Tower:
		case EVaelAderType::TowerMaster:
		case EVaelAderType::TowerRoot:		return AstRgb(215, 180, 106);
		case EVaelAderType::Ore:
		case EVaelAderType::OreSmall:
		case EVaelAderType::OreCrown:		return AstRgb(185, 192, 204);
		case EVaelAderType::Portal:			return AstRgb(233, 226, 245);
		default:							return ElementColor(Def.Element);
		}
	}
}

void AVaelHUD::DrawAdernbaum(const AVaelPlayerController* PlayerController)
{
	const AVaelCharacter* Player = PlayerController->GetPawn<AVaelCharacter>();
	UVaelFloromantComponent* Floromant = Player != nullptr ? Player->GetFloromant() : nullptr;
	if (Floromant == nullptr)
	{
		return;
	}
	const UVaelAdernbaumComponent* Tree = Floromant->GetAdernbaum();
	const FVaelAstCursor& Cursor = PlayerController->GetAstCursor();
	const EVaelInputGlyphs Glyphs = PlayerController->GetInputGlyphs();
	const int32 Count = UVaelAdernbaumComponent::Num();
	const int32 Selected = FMath::Clamp(Cursor.Knot, 0, Count - 1);
	const FVaelAderNodeDef& Chosen = UVaelAdernbaumComponent::Node(Selected);

	const float K = Canvas->ClipY / 1080.0f;
	const float OX = (Canvas->ClipX - 1920.0f * K) * 0.5f;
	const auto At = [&](float X, float Y) { return FVector2D(OX + X * K, Y * K); };
	const auto Label = [&](const FText& Text, float X, float Y, float Size, const FLinearColor& Color, float Align = 0.0f, float MaxWidth = 0.0f)
	{
		DrawLabel(Text, OX + X * K, Y * K, Size * K, Color, Align, MaxWidth * K);
	};
	const auto Title = [&](const FText& Text, float X, float Y, float Size, const FLinearColor& Color, float Align = 0.0f)
	{
		DrawTitle(Text, OX + X * K, Y * K, Size * K, Color, Align);
	};
	const auto Wrapped = [&](const FText& Text, float X, float Y, float Size, const FLinearColor& Color, float Width)
	{
		// The height the text took, in design pixels
		return DrawWrappedLabel(Text, OX + X * K, Y * K, Size * K, Color, Width * K) / K - Y;
	};
	UTexture2D* Glow = GetKeimPicture(TEXT("T_Keim_Schein"));
	const auto Light = [&](const FVector2D& Centre, float Radius, const FLinearColor& Color)
	{
		if (Glow != nullptr)
		{
			Canvas->K2_DrawTexture(Glow, Centre - FVector2D(Radius, Radius), FVector2D(Radius, Radius) * 2.0f, FVector2D::ZeroVector, FVector2D::UnitVector, Color, BLEND_Additive);
		}
	};

	const FLinearColor Pale = AstRgb(233, 223, 204);
	const FLinearColor Dim = AstRgb(158, 145, 124);
	const FLinearColor Gold = AstRgb(240, 207, 138);
	const FLinearColor WayColors[3] = { AstRgb(242, 208, 112), AstRgb(184, 122, 214), AstRgb(238, 138, 106) };
	const float Time = GetWorld() != nullptr ? GetWorld()->GetRealTimeSeconds() : 0.0f;
	const float Pulse = 0.5f + 0.5f * FMath::Sin(Time * 4.0f);
	const EVaelPath Path = Player->GetPath();

	// ---------------- Ground: the colour of her way under the net
	DrawBox(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, AstRgb(12, 9, 7));
	const FLinearColor WayTint = Path == EVaelPath::Light ? AstRgb(60, 46, 20) : Path == EVaelPath::Shadow ? AstRgb(44, 26, 58) : Path == EVaelPath::Twilight ? AstRgb(62, 34, 28) : AstRgb(36, 28, 18);
	Light(At(690.0f, 540.0f), 760.0f * K, WayTint);

	// ---------------- The net. The view eases to the selection
	constexpr float ViewLeft = 0.0f;
	constexpr float ViewRight = 1380.0f;
	const FVector2D ViewCentre((ViewLeft + ViewRight) * 0.5f, 560.0f);
	const float Scale = Cursor.bOverview ? 0.29f : 0.6f;
	const FVector2D Target = Cursor.bOverview ? FVector2D(0.0f, 0.0f) : FVector2D(Chosen.X, Chosen.Y);
	const float Ease = FMath::Clamp((Time - AstViewTime) * 9.0f, 0.0f, 1.0f);
	AstView = AstViewTime < 0.0f || Time - AstViewTime > 1.0f ? Target : FMath::Lerp(AstView, Target, Ease);
	AstViewTime = Time;
	const auto Place = [&](const FVaelAderNodeDef& Def)
	{
		return At(ViewCentre.X + (Def.X - AstView.X) * Scale, ViewCentre.Y + (Def.Y - AstView.Y) * Scale);
	};
	const float MinX = OX + ViewLeft * K - 40.0f;
	const float MaxX = OX + ViewRight * K + 40.0f;
	const auto Visible = [&](const FVector2D& P) { return P.X > MinX && P.X < MaxX && P.Y > -40.0f && P.Y < Canvas->ClipY + 40.0f; };

	TArray<EVaelAderState> States;
	States.SetNum(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		States[Index] = Tree->GetState(Index);
	}

	// Links: taken on both ends in gold, a step away warm, the rest faint
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector2D From = Place(UVaelAdernbaumComponent::Node(Index));
		for (const int32 Other : UVaelAdernbaumComponent::Neighbours(Index))
		{
			if (Other < Index)
			{
				continue;
			}
			const FVector2D To = Place(UVaelAdernbaumComponent::Node(Other));
			if (!Visible(From) && !Visible(To))
			{
				continue;
			}
			const bool bA = States[Index] == EVaelAderState::Taken;
			const bool bB = States[Other] == EVaelAderState::Taken;
			const FLinearColor Color = bA && bB ? Gold * 0.9f : bA || bB ? AstRgb(120, 92, 60) : AstRgb(64, 50, 38);
			DrawSegment(From, To, Color, (bA && bB ? 3.2f : 1.6f) * K * (Cursor.bOverview ? 0.7f : 1.0f));
		}
	}

	// Knots
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVaelAderNodeDef& Def = UVaelAdernbaumComponent::Node(Index);
		const FVector2D P = Place(Def);
		if (!Visible(P))
		{
			continue;
		}
		const float Radius = FMath::Max(KnotSize(Def.Type) * Scale * 0.85f, 3.0f) * K;
		const FLinearColor Color = TypeColor(Def);
		const EVaelAderState State = States[Index];
		if (State == EVaelAderState::Taken)
		{
			Light(P, Radius * 3.0f, Color * 0.35f);
			DrawDisc(P, Radius, Color);
			DrawRing(P, Radius, Gold, 1.8f * K);
		}
		else
		{
			DrawDisc(P, Radius, AstRgb(22, 17, 13));
			const FLinearColor Edge = State == EVaelAderState::Open ? Color * (0.6f + 0.4f * Pulse) : State == EVaelAderState::Locked ? Color * 0.45f : Color * 0.25f;
			DrawRing(P, Radius, Edge, (State == EVaelAderState::Open ? 2.4f : 1.4f) * K, Def.Type == EVaelAderType::Cup);
		}
		if ((Def.Type == EVaelAderType::Plant || Def.Type == EVaelAderType::Ore) && Def.Plant != nullptr && !Cursor.bOverview)
		{
			if (UTexture2D* Picture = GetKeimPicture(FName(*FString::Printf(TEXT("T_Keim_Rund_%s"), Def.Plant))))
			{
				const float Shade = State == EVaelAderState::Taken ? 1.0f : State == EVaelAderState::Far ? 0.25f : 0.55f;
				Canvas->K2_DrawTexture(Picture, P - FVector2D(Radius, Radius) * 0.9f, FVector2D(Radius, Radius) * 1.8f, FVector2D::ZeroVector, FVector2D::UnitVector,
					FLinearColor(Shade, Shade, Shade, 1.0f), BLEND_Translucent);
			}
		}
		// Names of the bigger knots when close
		const bool bBig = Def.Type != EVaelAderType::Small && Def.Type != EVaelAderType::OreSmall && Def.Type != EVaelAderType::Mid;
		if (!Cursor.bOverview && bBig && Def.Name != nullptr && Index != Selected)
		{
			DrawLabel(FText::FromString(Def.Name), P.X, P.Y + Radius + 4.0f * K, 14.0f * K, State == EVaelAderState::Taken ? Pale : Dim, 0.5f, 150.0f * K);
		}
	}

	// The selection
	{
		const FVector2D P = Place(Chosen);
		const float Radius = FMath::Max(KnotSize(Chosen.Type) * Scale * 0.85f, 3.0f) * K;
		DrawRing(P, Radius + (7.0f + 3.0f * Pulse) * K, Gold, 2.6f * K);
		if (Chosen.Name != nullptr)
		{
			DrawLabel(FText::FromString(Chosen.Name), P.X, P.Y + Radius + 10.0f * K, 17.0f * K, Gold, 0.5f, 200.0f * K);
		}
	}

	// ---------------- The panel
	constexpr float PX = 1410.0f;
	constexpr float PW = 470.0f;
	DrawBox(OX + (PX - 20.0f) * K, 0.0f, (PW + 60.0f) * K, Canvas->ClipY, AstRgb(16, 12, 9, 235));
	DrawSegment(At(PX - 20.0f, 0.0f), At(PX - 20.0f, 1080.0f), AstRgb(93, 71, 50), 2.0f * K);
	DrawMenuTabs(PlayerController, OX + 1860.0f * K, 22.0f * K);
	float Y = 90.0f;
	Title(LOCTEXT("Title", "Adernbaum"), PX, Y, 40.0f, Gold);
	Y += 56.0f;
	Label(FText::Format(LOCTEXT("Points", "Adernpunkte frei: {0}   ·   genommen {1} von {2}"), FMath::Max(Tree->GetPointsFree(), 0), Tree->GetPointsUsed(), Tree->GetPointsTotal()),
		PX, Y, 19.0f, Pale, 0.0f, PW);
	Y += 28.0f;
	Label(FText::Format(LOCTEXT("Elements", "Pflanzen: Feuer {0} · Wasser {1} · Erde {2} · Luft {3}"), Tree->CountPlants(TEXT('F'), false), Tree->CountPlants(TEXT('W'), false),
		Tree->CountPlants(TEXT('E'), false), Tree->CountPlants(TEXT('L'), false)), PX, Y, 17.0f, Dim, 0.0f, PW);
	Y += 30.0f;

	// Deine Werte (Boris 2026-12-17): what all taken knots add up to, so every small knot can be seen
	{
		struct FShownStat { EVaelAderStat Stat; const TCHAR* Name; bool bFlat; };
		static const FShownStat Shown[] =
		{
			{ EVaelAderStat::FireDamage, TEXT("Feuerschaden"), false }, { EVaelAderStat::WaterDamage, TEXT("Wasserschaden"), false },
			{ EVaelAderStat::EarthDamage, TEXT("Erdschaden"), false }, { EVaelAderStat::AirDamage, TEXT("Luftschaden"), false },
			{ EVaelAderStat::ShotRate, TEXT("Schusstempo"), false }, { EVaelAderStat::ShotRange, TEXT("Schussweite"), false },
			{ EVaelAderStat::BurnDuration, TEXT("Brenndauer"), false }, { EVaelAderStat::Healing, TEXT("Heilung"), false },
			{ EVaelAderStat::FireResist, TEXT("Feuerabwehr"), false }, { EVaelAderStat::EarthResist, TEXT("Erdabwehr"), false },
			{ EVaelAderStat::Dodge, TEXT("Ausweichen"), false }, { EVaelAderStat::HoldTime, TEXT("Festhalten"), false },
			{ EVaelAderStat::PlantLife, TEXT("Leben der Pflanzen"), false }, { EVaelAderStat::ThistleSpeed, TEXT("Tempo der Distelsamen"), false },
			{ EVaelAderStat::Growth, TEXT("Wachstum im Beet"), false },
		};
		FString Line = FString::Printf(TEXT("Leben %.0f  ·  Saft %.0f"), Player->GetMaxHealth(), Player->GetMaxMana());
		for (const FShownStat& Entry : Shown)
		{
			const float Value = Tree->GetStat(Entry.Stat);
			if (Value > 0.0f)
			{
				Line += FString::Printf(TEXT("  ·  %s +%.0f %%"), Entry.Name, Value * 100.0f);
			}
		}
		Label(LOCTEXT("Values", "Deine Werte"), PX, Y, 17.0f, Gold);
		Y += 24.0f;
		Y += Wrapped(FText::FromString(Line), PX, Y, 16.0f, Pale, PW) + 18.0f;
	}
	DrawSegment(At(PX, Y), At(PX + PW, Y), AstRgb(93, 71, 50), 1.5f * K);
	Y += 22.0f;

	const FText Name = Chosen.Name != nullptr ? FText::FromString(Chosen.Name) : UVaelAdernbaumComponent::GetTypeName(Chosen.Type);
	Title(Name, PX, Y, 32.0f, TypeColor(Chosen));
	Y += 44.0f;
	Label(Chosen.Group != nullptr ? FText::FromString(Chosen.Group) : UVaelAdernbaumComponent::GetTypeName(Chosen.Type), PX, Y, 17.0f, Dim, 0.0f, PW);
	Y += 30.0f;
	const EVaelAderState State = Tree->GetState(Selected);
	const FText Reason = Tree->GetLockReason(Selected);
	const FText StateText = State == EVaelAderState::Taken ? LOCTEXT("Taken", "genommen")
		: !Reason.IsEmpty() ? Reason
		: State == EVaelAderState::Far ? LOCTEXT("Far", "noch nicht erreicht")
		: Tree->GetPointsFree() <= 0 ? LOCTEXT("NoPoint", "kein Punkt frei")
		: LOCTEXT("Open", "kann genommen werden");
	Label(StateText, PX, Y, 19.0f, State == EVaelAderState::Taken ? AstRgb(150, 214, 140) : State == EVaelAderState::Open ? Gold : AstRgb(214, 150, 120), 0.0f, PW);
	Y += 40.0f;

	if (Chosen.Text != nullptr)
	{
		if (Chosen.Type == EVaelAderType::Plant)
		{
			Label(LOCTEXT("Passive", "Passiv"), PX, Y, 17.0f, Dim);
			Y += 24.0f;
		}
		Y += Wrapped(FText::FromString(Chosen.Text), PX, Y, 19.0f, Pale, PW) + 16.0f;
	}
	// Forms of a plant, or what each way makes of a master
	const bool bPlant = Chosen.Type == EVaelAderType::Plant || Chosen.Type == EVaelAderType::Ore;
	const TCHAR* Ways[3] = { Chosen.Light, Chosen.Shadow, Chosen.Twilight };
	const FText WayNames[3] = { LOCTEXT("Light", "Licht"), LOCTEXT("Shadow", "Schatten"), LOCTEXT("Twilight", "Zwielicht") };
	const EVaelPath WayPaths[3] = { EVaelPath::Light, EVaelPath::Shadow, EVaelPath::Twilight };
	for (int32 Way = 0; Way < 3; ++Way)
	{
		if (Ways[Way] == nullptr)
		{
			continue;
		}
		const bool bMine = Path == WayPaths[Way] || (bPlant && Path == EVaelPath::Twilight && Way < 2);
		Label(WayNames[Way], PX, Y, 17.0f, WayColors[Way == 0 ? 0 : Way == 1 ? 1 : 2] * (bMine || Path == EVaelPath::None ? 1.0f : 0.55f));
		Y += 24.0f;
		Y += Wrapped(FText::FromString(Ways[Way]), PX, Y, 17.0f, bMine || Path == EVaelPath::None ? Pale : Dim, PW) + 10.0f;
	}
	if (bPlant && Path == EVaelPath::Twilight)
	{
		Y += Wrapped(LOCTEXT("TwilightArms", "Im Zwielicht: linker Arm Licht, rechter Arm Schatten. Gekreuzt entsteht das Zwielicht."), PX, Y, 16.0f, Dim, PW) + 10.0f;
	}
	// The choice of a plant
	if (Chosen.ChoiceA != nullptr && Chosen.ChoiceB != nullptr)
	{
		const int32 Choice = Chosen.Plant != nullptr ? UVaelFireLimbComponent::ChoiceOf(Player, FName(Chosen.Plant)) : 0;
		Label(LOCTEXT("Choice", "Wahl"), PX, Y, 17.0f, Dim);
		Y += 24.0f;
		Label(FText::FromString(Chosen.ChoiceA), PX + 20.0f, Y, 18.0f, Choice == 1 ? Gold : Pale, 0.0f, PW - 20.0f);
		Y += 26.0f;
		Label(FText::FromString(Chosen.ChoiceB), PX + 20.0f, Y, 18.0f, Choice == 2 ? Gold : Pale, 0.0f, PW - 20.0f);
		Y += 36.0f;
	}
	// The button a deed lies on (Cross, Square, Triangle are free; Circle stays the dodge)
	const bool bActive = UVaelAdernbaumComponent::IsActiveKnot(Selected);
	if (bActive && Tree->IsTaken(Selected))
	{
		const EVaelArtKey Key = Tree->GetKeyOf(Chosen.Id);
		Label(Key == EVaelArtKey::None ? LOCTEXT("NoKey", "auf keiner Taste") : LOCTEXT("OnKey", "liegt auf"), PX, Y + 8.0f, 18.0f, Pale);
		if (Key != EVaelArtKey::None)
		{
			DrawAstKey(Glyphs, Key, At(PX + 130.0f, Y + 18.0f), 16.0f * K, Gold);
		}
		Y += 50.0f;
	}
	if (Chosen.Condition != nullptr && State != EVaelAderState::Taken)
	{
		Wrapped(FText::Format(LOCTEXT("Needs", "Bedingung: {0}"), FText::FromString(Chosen.Condition)), PX, Y, 16.0f, Dim, PW);
	}

	// What the buttons do
	const bool bTakenPlant = State == EVaelAderState::Taken && Chosen.ChoiceA != nullptr;
	const bool bTakenArt = State == EVaelAderState::Taken && bActive;
	const FText Confirm = bTakenPlant ? LOCTEXT("TurnChoice", "Wahl wechseln") : bTakenArt ? LOCTEXT("TurnKey", "Taste wechseln") : LOCTEXT("TakeKnot", "nehmen");
	Label(FText::Format(LOCTEXT("Buttons", "Bestätigen: {0}   ·   Tasche: zurückgeben"), Confirm), PX, 1030.0f, 16.0f, Dim, 0.0f, PW);
}

void AVaelHUD::DrawAstKey(EVaelInputGlyphs Glyphs, EVaelArtKey Key, const FVector2D& Center, float Radius, const FLinearColor& Color)
{
	DrawDisc(Center, Radius, FLinearColor(FColor(18, 13, 10)));
	const float R = Radius * 0.5f;
	const float Line = FMath::Max(2.0f, Radius * 0.11f);
	const auto Segment = [&](float X0, float Y0, float X1, float Y1)
	{
		DrawSegment(Center + FVector2D(X0, Y0) * R, Center + FVector2D(X1, Y1) * R, Color, Line);
	};
	for (int32 Step = 0; Step < 40; ++Step)
	{
		const float A = Step * UE_TWO_PI / 40.0f;
		const float B = (Step + 1) * UE_TWO_PI / 40.0f;
		DrawSegment(Center + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Radius, Center + FVector2D(FMath::Cos(B), FMath::Sin(B)) * Radius, Color * 0.6f, Line * 0.7f);
	}
	if (Glyphs != EVaelInputGlyphs::PlayStation)
	{
		// The letters of the pad, or the keys of the keyboard as they are bound in CreateFloromantInput
		const FText Letter = AVaelPlayerController::GetArtKeyLetter(Key, Glyphs);
		DrawLabel(Letter, Center.X, Center.Y - Radius * 0.62f, Radius * (Letter.ToString().Len() > 2 ? 0.62f : 1.05f), Color, 0.5f);
		return;
	}
	if (Key == EVaelArtKey::Cross)
	{
		Segment(-0.85f, -0.85f, 0.85f, 0.85f);
		Segment(0.85f, -0.85f, -0.85f, 0.85f);
	}
	else if (Key == EVaelArtKey::Square)
	{
		Segment(-0.8f, -0.8f, 0.8f, -0.8f);
		Segment(0.8f, -0.8f, 0.8f, 0.8f);
		Segment(0.8f, 0.8f, -0.8f, 0.8f);
		Segment(-0.8f, 0.8f, -0.8f, -0.8f);
	}
	else
	{
		Segment(0.0f, -1.0f, 0.95f, 0.7f);
		Segment(0.95f, 0.7f, -0.95f, 0.7f);
		Segment(-0.95f, 0.7f, 0.0f, -1.0f);
	}
}

#undef LOCTEXT_NAMESPACE
