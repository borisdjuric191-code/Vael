// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Player/VaelInteractable.h"
#include "VaelWurzelpfad.generated.h"

class UCapsuleComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 *  Albruns Wurzelpfade (Boris 2026-12-09: "Torbogen mit Portaloptik, anklicken zum Reisen"): a gate arch grown from roots, the Tripo
 *  model Wurzelpfad_Torbogen. Every arch sleeps until a player first uses it, then it is awake for good (story flag
 *  "Wurzelpfad.Bogen.<PathName>", saved with the story). Using an awake arch opens a list of every other awake arch; the whole
 *  group travels there through the root tunnel, a hop inside L_Vael.
 *  The opening holds a veil (M_Wurzelpfad_Schleier) that only glimmers while the arch sleeps and swirls warm once awake; the amber
 *  veins of the bark glow with it (M_Wurzelpfad_Bogen, parameter "Wach").
 *  Placed by Scripts/PlaceWurzelpfade.py, not spatially loaded, so every arch is known wherever the group is.
 */
UCLASS(meta = (DisplayName = "Vael Wurzelpfad"))
class AVaelWurzelpfad : public AActor, public IVaelInteractable
{
	GENERATED_BODY()

public:

	AVaelWurzelpfad();

	/** Name of the arch in the flag and the cheat, like "Glutkammer" */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wurzelpfad")
	FName PathName;

	/** Shown in the list and on arrival, like "Glutkammer" */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wurzelpfad")
	FText DisplayName;

	/** Awake from the start, without a first touch (the arches inside the refugia) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wurzelpfad")
	bool bStartsAwake = false;

	/** Where travellers come out, in the arch's own space (cm): in front of the opening */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wurzelpfad")
	FVector ArrivalOffset = FVector(320.0f, 0.0f, 0.0f);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Arch;

	/** The veil in the opening, a plane standing across it */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Veil;

	/** The two root columns to bump into (the Tripo model has no collision of its own) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCapsuleComponent> LeftColumn;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCapsuleComponent> RightColumn;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> Glow;

	/** Mesh, size and opening in one go (placement script): the arch is scaled to Height, the veil fills the opening */
	UFUNCTION(BlueprintCallable, Category = "Wurzelpfad")
	void SetupArch(UStaticMesh* Mesh, float Height, FVector2D Opening, float OpeningBottom, float ColumnGap);

	/** True once the arch woke */
	bool IsAwake() const;

	/** Wakes the arch (first use, cheat) */
	void Wake();

	/** Where the group lands at this arch (world, cm; Z is the ground under the arch) */
	FVector GetArrivalPoint() const;

	/** Every other awake arch of the world, in a steady order (by name), for the list */
	TArray<AVaelWurzelpfad*> GetDestinations() const;

	/** Takes the whole group through the root tunnel to another arch */
	void TravelTo(AVaelWurzelpfad* Destination);

	/** The flag of an arch name */
	static FName WakeFlag(FName Name);

	//~Begin IVaelInteractable
	virtual bool CanInteract(const AVaelCharacter* Player) const override;
	virtual void Interact(AVaelCharacter* Player) override;
	virtual FText GetInteractPrompt() const override;
	//~End IVaelInteractable

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ArchMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> VeilMaterial;

	/** 0 asleep .. 1 awake, eased so waking blooms over a few seconds */
	float Wakefulness = 0.0f;

	/** Seconds since BeginPlay when the arch woke (a short flare), negative = not this session */
	float WokeAt = -100.0f;

	void ApplyWakefulness();
};
