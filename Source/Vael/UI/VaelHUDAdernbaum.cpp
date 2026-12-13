// Copyright Epic Games, Inc. All Rights Reserved.

// A limb of the Adernbaum, the tree of the Floromant (Boris 2026-12-13): the plants hang as buds from the limb and open once they
// have bloomed in the garden; enough of them open the two arts of the limb, then their boons, then the master of her way. Each
// bloomed plant takes one of two improvements. So far there is the fire limb. The fixed picture T_Ast_Feuer is drawn by
// Vael_Quellen/Skilltree/Werkzeug/spiel_ast.html in design pixels of 1920 x 1080; the places here and there belong together.

#include "UI/VaelHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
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

	struct FAstMaster
	{
		FText Name;
		FText Text;
	};

	struct FAstCard
	{
		FText Kind;
		FText Name;
		FText Text;
		FText Boons[2];
		FText BoonTexts[2];
		FAstMaster Masters[3];
	};
}

void AVaelHUD::DrawAdernbaum(const AVaelPlayerController* PlayerController)
{
	const AVaelCharacter* Player = PlayerController->GetPawn<AVaelCharacter>();
	UVaelFloromantComponent* Floromant = Player != nullptr ? Player->GetFloromant() : nullptr;
	const UVaelFireLimbComponent* Limb = Floromant != nullptr ? Floromant->GetFireLimb() : nullptr;
	if (Limb == nullptr)
	{
		return;
	}
	const UVaelFloromantSettings* Settings = UVaelFloromantSettings::Get();
	const FVaelAstCursor& Cursor = PlayerController->GetAstCursor();
	const EVaelInputGlyphs Glyphs = PlayerController->GetInputGlyphs();

	const float K = Canvas->ClipY / 1080.0f;
	const float OX = (Canvas->ClipX - 1920.0f * K) * 0.5f;
	const auto At = [&](float X, float Y) { return FVector2D(OX + X * K, Y * K); };
	const auto Picture = [&](const FString& Name, float X, float Y, float W, float H, const FLinearColor& Tint, EBlendMode Blend = BLEND_Translucent)
	{
		if (UTexture2D* Texture = GetKeimPicture(FName(*Name)))
		{
			Canvas->K2_DrawTexture(Texture, At(X, Y), FVector2D(W * K, H * K), FVector2D::ZeroVector, FVector2D::UnitVector, Tint, Blend);
		}
	};
	const auto Light = [&](float X, float Y, float Radius, const FLinearColor& Color)
	{
		Picture(TEXT("T_Keim_Schein"), X - Radius, Y - Radius, Radius * 2.0f, Radius * 2.0f, Color, BLEND_Additive);
	};
	const auto Label = [&](const FText& Text, float X, float Y, float Size, const FLinearColor& Color, float Align = 0.0f, float MaxWidth = 0.0f)
	{
		DrawLabel(Text, OX + X * K, Y * K, Size * K, Color, Align, MaxWidth * K);
	};
	const auto Wrapped = [&](const FText& Text, float X, float Y, float Size, const FLinearColor& Color, float Width)
	{
		DrawWrappedLabel(Text, OX + X * K, Y * K, Size * K, Color, Width * K);
	};
	const auto Title = [&](const FText& Text, float X, float Y, float Size, const FLinearColor& Color, float Align = 0.0f)
	{
		DrawTitle(Text, OX + X * K, Y * K, Size * K, Color, Align);
	};
	const auto Frame = [&](float X, float Y, float W, float H, const FLinearColor& Color, float Thickness)
	{
		DrawFrame(OX + X * K, Y * K, W * K, H * K, Color, Thickness * K);
	};
	const auto Ring = [&](float X, float Y, float Radius, const FLinearColor& Color, float Thickness)
	{
		FVector2D Last = At(X + Radius, Y);
		for (int32 Step = 1; Step <= 48; ++Step)
		{
			const float Angle = Step * UE_TWO_PI / 48.0f;
			const FVector2D Next = At(X + Radius * FMath::Cos(Angle), Y + Radius * FMath::Sin(Angle));
			DrawSegment(Last, Next, Color, Thickness * K);
			Last = Next;
		}
	};

	const FLinearColor Fire = AstRgb(232, 130, 74);
	const FLinearColor Pale = AstRgb(233, 223, 204);
	const FLinearColor Sand = AstRgb(227, 207, 163);
	const FLinearColor Dim = AstRgb(158, 145, 124);
	const FLinearColor Gold = AstRgb(240, 207, 138);
	const FLinearColor WayColors[3] = { AstRgb(242, 208, 112), AstRgb(184, 122, 214), AstRgb(238, 138, 106) };
	const float Time = GetWorld() != nullptr ? GetWorld()->GetRealTimeSeconds() : 0.0f;
	const float Pulse = 0.5f + 0.5f * FMath::Sin(Time * 4.0f);
	const int32 Bloomed = Limb->GetBloomedPlants();

	DrawBox(0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY, AstRgb(8, 6, 5));
	Picture(TEXT("T_Ast_Feuer"), 0.0f, 0.0f, 1920.0f, 1080.0f, FLinearColor::White);
	Title(LOCTEXT("Fire", "Feuer"), 960.0f, 34.0f, 58.0f, Fire, 0.5f);
	Label(LOCTEXT("FireSub", "Was im Garten geblüht hat, öffnet sich hier"), 960.0f, 104.0f, 19.0f, Dim, 0.5f);
	DrawMenuTabs(PlayerController, OX + 1860.0f * K, 22.0f * K);

	// ---------------- The two cups of the rain, above the limb: they always work, whatever her way
	const UVaelGardenSubsystem* Garden = UVaelGardenSubsystem::Get(Player);
	for (int32 Index = 0; Index < 2 && Garden != nullptr; ++Index)
	{
		const FName Id = Index == 0 ? FName(TEXT("Heilkelch")) : FName(TEXT("Erntekelch"));
		const float X = 78.0f + Index * 356.0f;
		const float Y = 70.0f;
		const bool bFound = Garden->HasFoundCup(Id);
		const bool bOpen = Garden->IsCupOpen(Id, Player);
		const FLinearColor Glow = Index == 0 ? AstRgb(255, 226, 168) : AstRgb(120, 190, 215);
		if (bOpen)
		{
			Light(X, Y, 92.0f, Glow * (0.3f + 0.06f * Pulse));
		}
		DrawDisc(At(X, Y), 46.0f * K, AstRgb(17, 11, 8, 235));
		if (UTexture2D* Texture = GetKeimPicture(FName(*FString::Printf(TEXT("T_Ast_%s"), *Id.ToString()))))
		{
			// Only the blossom
			const FLinearColor Shade = bOpen ? FLinearColor::White : bFound ? FLinearColor(0.45f, 0.42f, 0.4f, 1.0f) : FLinearColor(0.12f, 0.1f, 0.09f, 0.9f);
			Canvas->K2_DrawTexture(Texture, At(X - 36.0f, Y - 36.0f), FVector2D(72.0f * K, 72.0f * K), FVector2D(0.27f, 0.02f), FVector2D(0.47f, 0.47f), Shade, BLEND_Translucent);
		}
		Ring(X, Y, 46.0f, bOpen ? Glow * 0.85f : AstRgb(93, 71, 50), 2.5f);
		Label(Index == 0 ? LOCTEXT("HealCup", "Heilkelch") : LOCTEXT("HarvestCup", "Erntekelch"), X + 62.0f, 36.0f, 24.0f, bOpen ? Gold : bFound ? Pale : Dim);
		const int32 CupLevel = UVaelGardenSettings::Get()->CupLevel;
		const FText Effect = !bFound ? LOCTEXT("CupSleeps", "Wächst im Regen der Falter")
			: !bOpen ? FText::Format(LOCTEXT("CupLevel", "Öffnet sich auf Stufe {0}"), FText::AsNumber(CupLevel))
			: Index == 0 ? FText::Format(LOCTEXT("HealCupText", "Pflanzen heilen {0} % mehr"), FText::AsNumber(FMath::RoundToInt((UVaelGardenSettings::Get()->HealCupBoost - 1.0f) * 100.0f)))
			: LOCTEXT("HarvestCupText", "Gegner geben mehr Samen");
		Label(Effect, X + 62.0f, 68.0f, 18.0f, bOpen ? Pale : Dim);
	}

	// ---------------- The buds
	const TArray<FName>& Plants = Settings->FireLimbPlants;
	for (int32 Index = 0; Index < 6; ++Index)
	{
		const float X = 230.0f + Index * 292.0f;
		const float Y = 290.0f + (Index % 2 == 1 ? 16.0f : 0.0f);
		// The last bud is the Laternenglocke, whose arm does not exist yet
		const bool bExists = Plants.IsValidIndex(Index);
		const FName Id = bExists ? Plants[Index] : FName(TEXT("Laternenglocke"));
		const bool bOpen = bExists && Limb->IsPlantOpen(Id);
		const bool bChosen = Cursor.Row == 0 ? Cursor.Bud == Index : Cursor.Row == 1 && Cursor.Bud == Index;
		if (bOpen)
		{
			Light(X, Y, 150.0f, Fire * 0.34f);
		}
		const float Shade = bOpen ? 1.0f : 0.16f;
		Picture(FString::Printf(TEXT("T_Ast_%s"), *Id.ToString()), X - 70.0f, Y - 70.0f, 140.0f, 140.0f, FLinearColor(Shade, Shade * (bOpen ? 1.0f : 0.92f), Shade * (bOpen ? 1.0f : 0.86f), bOpen ? 1.0f : 0.85f));
		if (bChosen)
		{
			Ring(X, Y, 86.0f, Cursor.Row == 0 ? Gold * (0.75f + 0.25f * Pulse) : Gold * 0.45f, 3.0f);
		}
		const FVaelSeedPlant* Plant = UVaelGardenSubsystem::FindPlant(Id);
		Label(Plant != nullptr ? Plant->DisplayName : FText::FromName(Id), X, Y + 92.0f, 22.0f, bChosen ? Gold : bOpen ? Pale : Dim, 0.5f);
		const FText Below = !bExists ? LOCTEXT("NoArm", "Arm fehlt noch") : bOpen ? LOCTEXT("Bloomed", "hat geblüht") : LOCTEXT("Sleeps", "noch nicht geblüht");
		Label(Below, X, Y + 119.0f, 16.0f, Dim, 0.5f);
	}

	// ---------------- The knot: how many have bloomed, and the two improvements of the chosen plant beside it
	Title(FText::AsNumber(Bloomed), 960.0f, 474.0f, 46.0f, Limb->IsOpen() ? Gold : Pale, 0.5f);
	const FName Chosen = Plants.IsValidIndex(Cursor.Bud) ? Plants[Cursor.Bud] : NAME_None;
	if (!Chosen.IsNone())
	{
		const bool bOpen = Limb->IsPlantOpen(Chosen);
		for (int32 Option = 0; Option < 2; ++Option)
		{
			const float X = Option == 0 ? 430.0f : 1050.0f;
			const bool bTaken = Limb->GetChoice(Chosen) == Option + 1;
			const bool bHere = Cursor.Row == 1 && Cursor.Option == Option;
			DrawBox(OX + X * K, 466.0f * K, 440.0f * K, 62.0f * K, bTaken ? AstRgb(78, 46, 22, 235) : AstRgb(14, 9, 6, 225));
			Frame(X, 466.0f, 440.0f, 62.0f, bHere ? Gold * (0.75f + 0.25f * Pulse) : bTaken ? Fire : AstRgb(93, 71, 50), bHere ? 3.0f : 1.5f);
			Label(UVaelFireLimbComponent::GetChoiceText(Chosen, Option), X + 220.0f, 485.0f, 21.0f, !bOpen ? Dim : bTaken ? Gold : Pale, 0.5f, 420.0f);
		}
	}

	// ---------------- The two arts
	static const FAstCard Cards[2] =
	{
		{ LOCTEXT("Attack", "Angriff"), LOCTEXT("Flames", "Flammenwerfer"), LOCTEXT("FlamesText", "Gehalten: Aus beiden Armen wachsen Drachenköpfe und speien Feuer."),
			{ LOCTEXT("WhiteHeat", "Weißglut"), LOCTEXT("Trail", "Brandspur") },
			{ LOCTEXT("WhiteHeatText", "Je länger sie speit, desto heißer wird es."), LOCTEXT("TrailText", "Der Boden brennt nach.") },
			{ { LOCTEXT("GoldenFire", "Drachenodem"), LOCTEXT("GoldenFireText", "Goldenes Feuer verbrennt Gegner und heilt Mitspieler.") },
				{ LOCTEXT("BlackFire", "Schwarzbrand"), LOCTEXT("BlackFireText", "Brennt stärker und länger. Es frisst auch ihr Leben.") },
				{ LOCTEXT("TwoFires", "Zwei Flammen"), LOCTEXT("TwoFiresText", "Golden und schwarz im Wechsel. Beide werden stärker.") } } },
		{ LOCTEXT("Defence", "Schutz"), LOCTEXT("Bark", "Glutrinde"), LOCTEXT("BarkText", "Glühende Rinde schließt sie ganz ein. Treffer brechen Stücke heraus. Wer sie schlägt, brennt."),
			{ LOCTEXT("DrinkHeat", "Hitze trinken"), LOCTEXT("BurstOpen", "Aufplatzen") },
			{ LOCTEXT("DrinkHeatText", "Feindliches Feuer füllt ihren Saft."), LOCTEXT("BurstOpenText", "Bricht die Rinde, fliegen Funken.") },
			{ { LOCTEXT("Ashes", "Aus der Asche"), LOCTEXT("AshesText", "Fällt sie, steht sie einmal wieder auf.") },
				{ LOCTEXT("Sacrifice", "Brandopfer"), LOCTEXT("SacrificeText", "Treffer laden eine Explosion auf.") },
				{ LOCTEXT("Exchange", "Glutwechsel"), LOCTEXT("ExchangeText", "Sie schluckt Feuer und gibt es schwarz zurück.") } } },
	};
	static const FText Ways[3] = { LOCTEXT("Light", "Licht"), LOCTEXT("Shadow", "Schatten"), LOCTEXT("Twilight", "Zwielicht") };
	const EVaelPath Path = Player->GetPath();
	const int32 Way = Path == EVaelPath::Light ? 0 : Path == EVaelPath::Shadow ? 1 : Path == EVaelPath::Twilight ? 2 : INDEX_NONE;

	for (int32 Index = 0; Index < 2; ++Index)
	{
		const FAstCard& Card = Cards[Index];
		const float X = Index == 0 ? 90.0f : 980.0f;
		const bool bOpen = Limb->IsOpen();
		const bool bHere = Cursor.Row == 2 && Cursor.Card == Index;
		if (bHere)
		{
			Frame(X - 3.0f, 609.0f, 856.0f, 438.0f, Gold * (0.75f + 0.25f * Pulse), 3.0f);
		}
		Label(Card.Kind, X + 24.0f, 626.0f, 18.0f, bOpen ? Fire : Dim);
		Title(Card.Name, X + 24.0f, 644.0f, 38.0f, bOpen ? Gold : Dim);
		Wrapped(Card.Text, X + 24.0f, 692.0f, 20.0f, bOpen ? Pale : Dim, 560.0f);

		// The button it lies on
		const float KeyX = X + 722.0f;
		const EVaelArtKey Key = Limb->GetArtKey(static_cast<EVaelFireArt>(Index));
		if (!bOpen)
		{
			Title(FText::Format(LOCTEXT("CountOf", "{0} / {1}"), Bloomed, Settings->LimbPlantsForArt), KeyX, 640.0f, 36.0f, Dim, 0.5f);
			Label(LOCTEXT("PlantsMissing", "Pflanzen"), KeyX, 686.0f, 17.0f, Dim, 0.5f);
		}
		else if (Key == EVaelArtKey::None)
		{
			Ring(KeyX, 662.0f, 25.0f, Dim, 2.0f);
			Label(LOCTEXT("NoKey", "keine Taste"), KeyX, 698.0f, 17.0f, Dim, 0.5f);
		}
		else
		{
			DrawAstKey(Glyphs, Key, At(KeyX, 662.0f), 25.0f * K, Gold);
			Label(Index == 0 ? LOCTEXT("Hold", "halten") : LOCTEXT("Tap", "tippen"), KeyX, 698.0f, 17.0f, Pale, 0.5f);
		}

		// Two boons side by side
		const bool bBoons = Limb->AreBoonsOpen();
		for (int32 Boon = 0; Boon < 2; ++Boon)
		{
			const float BoonX = X + 24.0f + Boon * 410.0f;
			Label(FText::Format(LOCTEXT("Plus", "+ {0}"), Card.Boons[Boon]), BoonX, 768.0f, 23.0f, bBoons ? Sand : Dim);
			Wrapped(Card.BoonTexts[Boon], BoonX, 798.0f, 19.0f, bBoons ? Pale : Dim, 385.0f);
		}
		if (!bBoons)
		{
			Label(FText::Format(LOCTEXT("FromPlants", "ab {0} Pflanzen"), Settings->LimbPlantsForBoons), X + 826.0f, 828.0f, 16.0f, Dim, 1.0f);
		}

		// The masters of the three ways; hers is lit
		const bool bMaster = Limb->IsMasterOpen();
		for (int32 Master = 0; Master < 3; ++Master)
		{
			const float MasterX = X + 36.0f + Master * 268.0f;
			const bool bHers = bMaster && Master == Way;
			if (bHers)
			{
				DrawBox(OX + (MasterX - 10.0f) * K, 862.0f * K, 256.0f * K, 158.0f * K, WayColors[Master] * FLinearColor(1.0f, 1.0f, 1.0f, 0.14f));
			}
			const FLinearColor NameColor = bHers ? WayColors[Master] : WayColors[Master] * FLinearColor(0.62f, 0.62f, 0.62f, 1.0f);
			Label(Ways[Master], MasterX, 868.0f, 16.0f, NameColor);
			Label(Card.Masters[Master].Name, MasterX, 887.0f, 24.0f, NameColor);
			Wrapped(Card.Masters[Master].Text, MasterX, 918.0f, 18.0f, bHers ? Pale : Dim, 244.0f);
		}
		if (!bMaster)
		{
			Label(FText::Format(LOCTEXT("MasterFrom", "Meister, ab {0} Pflanzen"), Settings->LimbPlantsForMaster), X + 820.0f, 1002.0f, 16.0f, Dim, 1.0f);
		}
	}

	// What the confirm button does here
	const FText Confirm = Glyphs == EVaelInputGlyphs::Keyboard ? LOCTEXT("ConfirmKey", "Eingabe") : Glyphs == EVaelInputGlyphs::PlayStation ? LOCTEXT("ConfirmCross", "Kreuz") : LOCTEXT("ConfirmA", "A");
	const FText What = Cursor.Row == 2 ? LOCTEXT("DoKey", "Taste wechseln") : Cursor.Row == 1 ? LOCTEXT("DoChoose", "wählen") : LOCTEXT("DoImprove", "verbessern");
	Label(FText::Format(LOCTEXT("Help", "{0}: {1}"), Confirm, What), 960.0f, 1052.0f, 18.0f, Dim, 0.5f);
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
