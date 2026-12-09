// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/VaelHUD.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Player/VaelPlayerController.h"
#include "World/VaelCave.h"
#include "World/VaelWurzelpfad.h"

void AVaelHUD::DrawRootTunnel()
{
	const UVaelCaveTravel* Travel = UVaelCaveTravel::Get(this);
	float Seconds = 0.0f;
	const float Alpha = Travel != nullptr ? Travel->GetTunnelAlpha(Seconds) : 0.0f;
	if (Alpha <= 0.0f || Canvas == nullptr)
	{
		return;
	}
	if (TunnelTexture == nullptr)
	{
		TunnelTexture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Vael/UI/Wurzelpfad/T_Wurzeltunnel.T_Wurzeltunnel"));
	}
	const FVector2D Screen(Canvas->ClipX, Canvas->ClipY);
	// dark earth under it, so the edges never show the world
	FCanvasTileItem Ground(FVector2D::ZeroVector, Screen, FLinearColor(0.02f, 0.015f, 0.01f, Alpha));
	Ground.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Ground);
	if (TunnelTexture != nullptr && TunnelTexture->GetResource() != nullptr)
	{
		// fills the screen and draws slowly nearer, as if the group were carried along the roots
		const float Aspect = TunnelTexture->GetSizeY() > 0 ? static_cast<float>(TunnelTexture->GetSizeX()) / TunnelTexture->GetSizeY() : 16.0f / 9.0f;
		const float Zoom = 1.04f + 0.05f * FMath::Min(Seconds, 6.0f);
		FVector2D Size(FMath::Max(Screen.X, Screen.Y * Aspect), FMath::Max(Screen.Y, Screen.X / Aspect));
		Size *= Zoom;
		FCanvasTileItem Picture((Screen - Size) * 0.5f, TunnelTexture->GetResource(), Size, FLinearColor(1.0f, 1.0f, 1.0f, Alpha));
		Picture.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Picture);
	}
}

#define LOCTEXT_NAMESPACE "VaelHUDRootChoice"

void AVaelHUD::DrawRootChoice(const TArray<const AVaelPlayerController*>& PlayerControllers)
{
	const AVaelPlayerController* Chooser = nullptr;
	for (const AVaelPlayerController* Each : PlayerControllers)
	{
		if (Each->GetRootChoiceFrom() != nullptr)
		{
			Chooser = Each;
			break;
		}
	}
	const AVaelWurzelpfad* Arch = Chooser != nullptr ? Chooser->GetRootChoiceFrom() : nullptr;
	if (Arch == nullptr || Canvas == nullptr)
	{
		return;
	}
	const TArray<AVaelWurzelpfad*> Ways = Arch->GetDestinations();
	const float S = UiScale;
	const FLinearColor Panel(FColor(13, 9, 10, 215));
	const FLinearColor Rim(FColor(77, 59, 45));
	const FLinearColor RowText(FColor(234, 220, 196));
	const FLinearColor HelpText(FColor(168, 151, 138));
	const FLinearColor Amber(FColor(255, 176, 88));
	const FLinearColor Moss(FColor(120, 168, 120));

	const float RowHeight = 40.0f * S;
	const float Width = 460.0f * S;
	const float Height = 118.0f * S + Ways.Num() * RowHeight;
	const float Left = (Canvas->ClipX - Width) * 0.5f;
	const float Top = Canvas->ClipY * 0.26f;

	DrawBox(Left - 2.0f * S, Top - 2.0f * S, Width + 4.0f * S, Height + 4.0f * S, Rim);
	DrawBox(Left, Top, Width, Height, Panel);
	DrawTitle(LOCTEXT("Title", "Albruns Wurzelpfade"), Left + Width * 0.5f, Top + 12.0f * S, 30.0f * S, Amber, 0.5f);
	DrawLabel(FText::Format(LOCTEXT("From", "von: {0}"), Arch->DisplayName), Left + Width * 0.5f, Top + 46.0f * S, 16.0f * S, Moss, 0.5f);

	float Y = Top + 74.0f * S;
	for (int32 Index = 0; Index < Ways.Num(); ++Index)
	{
		const bool bChosen = Index == Chooser->GetRootChoiceSelection();
		if (bChosen)
		{
			DrawBox(Left + 14.0f * S, Y, Width - 28.0f * S, RowHeight - 4.0f * S, FLinearColor(FColor(70, 44, 20, 220)));
			DrawBox(Left + 14.0f * S, Y, 4.0f * S, RowHeight - 4.0f * S, Amber);
		}
		DrawLabel(Ways[Index]->DisplayName, Left + 32.0f * S, Y + 6.0f * S, 22.0f * S, bChosen ? Amber : RowText, 0.0f);
		Y += RowHeight;
	}
	DrawLabel(LOCTEXT("Help", "Hoch/Runter: Ziel wählen · Bestätigen: reisen · Zurück: schließen"),
		Left + Width * 0.5f, Y + 10.0f * S, 15.0f * S, HelpText, 0.5f);
}

#undef LOCTEXT_NAMESPACE
