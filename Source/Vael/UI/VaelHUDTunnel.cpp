// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/VaelHUD.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "World/VaelCave.h"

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
