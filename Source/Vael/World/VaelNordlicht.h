// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelNordlicht.generated.h"

class AVaelRegion;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;

/**
 *  Polarlicht in klaren Nächten (Sturmzinnen, Boris 04.12.2026: "klare Nächte mit Polarlichtern"). Weil die Kamera schräg
 *  von oben schaut und kaum Himmel zeigt, hängen die Vorhänge nicht am fernen Himmel, sondern als hohe Schleier rund um die
 *  Spieler über dem Land (grün, blau, rosa), falten sich langsam und wandern mit. Dazu ein schwacher farbiger Schein auf
 *  Schnee und Fels. Die Region setzt es, solange es dort klar ist und ein Spieler drin ist; es blendet mit der Nacht ein.
 *  Material wie die Spur des Scherbenuhus: M_Sturm_Polarlicht (additiv, FarbeA/FarbeB/Staerke, Vertexfarbe Alpha).
 */
UCLASS()
class AVaelNordlicht : public AActor
{
	GENERATED_BODY()

public:

	AVaelNordlicht();

	static AVaelNordlicht* Spawn(AVaelRegion* InRegion);

	virtual void Tick(float DeltaSeconds) override;

	/** 0 bis 1: wie stark es gerade sein soll (die Region blendet damit beim Wetterwechsel aus) */
	void SetWanted(float InWanted) { Wanted = InWanted; }

	/** True, sobald es ganz ausgeblendet ist und weg kann */
	bool IsFaded() const { return Shown <= 0.001f && Wanted <= 0.0f; }

private:

	void Build(const FVector& Middle);

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UProceduralMeshComponent> Curtains;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UPointLightComponent> Glow;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	UPROPERTY(Transient)
	TObjectPtr<AVaelRegion> Region;

	float Age = 0.0f;
	float Wanted = 1.0f;
	float Shown = 0.0f;
	bool bBuilt = false;
	FVector Anchor = FVector::ZeroVector;
};
