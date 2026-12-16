// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelSeelenplatz.generated.h"

class UAnimSequence;
class UBillboardComponent;
class UPointLightComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class USpotLightComponent;

/**
 *  Where the soul of the Urdrachin lies (Region 5, Herz; story idea of Boris + partner, 15.12.2026): a veiled woman, huddled,
 *  no face, sunk half into the thick Nid of the hollow in the middle of the heart chamber; a single shaft of light falls on her.
 *  The figure itself is not made yet: set FigureMesh (and FigureAnimation) in the editor or the build script, nothing else is
 *  needed. Until then the place shows only its light. OpenPortal lets the mirror tagged PortalTag light up (her memory world).
 */
UCLASS()
class AVaelSeelenplatz : public AActor
{
	GENERATED_BODY()

public:

	AVaelSeelenplatz();

	virtual void BeginPlay() override;

	/** The veiled soul (skeletal mesh); empty until she is made */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Seele")
	TSoftObjectPtr<USkeletalMesh> FigureMesh;

	/** Her loop: huddled, breathing, a hand that twitches */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Seele")
	TSoftObjectPtr<UAnimSequence> FigureAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Seele")
	float FigureScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Seele")
	float FigureYaw = 0.0f;

	/** How deep she lies in the Nid (cm below the place) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Seele")
	float SinkDepth = 40.0f;

	/** The mirror she opens into her memory (Tag on its actor) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Seele")
	FName PortalTag = TEXT("VaelHerzPortal");

	/** Lights the mirror up (Portal 0 = dark .. 1 = open) */
	UFUNCTION(BlueprintCallable, Category="Seele")
	void SetPortal(float Open);

	/** True once a figure is set and shown */
	UFUNCTION(BlueprintPure, Category="Seele")
	bool HasFigure() const;

protected:

	UPROPERTY(VisibleAnywhere, Category="Seele")
	TObjectPtr<USkeletalMeshComponent> Figure;

	/** The shaft of light from far above (H11) */
	UPROPERTY(VisibleAnywhere, Category="Seele")
	TObjectPtr<USpotLightComponent> Shaft;

	/** Nid glow under the surface round her */
	UPROPERTY(VisibleAnywhere, Category="Seele")
	TObjectPtr<UPointLightComponent> Glow;

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UBillboardComponent> Marker;
#endif
};
