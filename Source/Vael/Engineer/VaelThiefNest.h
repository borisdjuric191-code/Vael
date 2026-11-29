// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Player/VaelInteractable.h"
#include "VaelThiefNest.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

/**
 *  The Diebesnest of the Schleieraffen (Boris 29.11., Docs/Ingenieur_Aschenmark_Materialien.md 6e): a hollow stump in the first
 *  village where the monkeys hoard what they stole. The first to search it takes the hoard (once per save, story flag
 *  Ingenieur.Diebesnest): Schleierpelz and Klammerfinger for the first armour and a handful of other stolen materials. Every
 *  engineer who searches it finds the four plans of the Langfinger-Kluft scratched into the wood, so the monkey, shy in healthy
 *  land, need not be found first. Place it in the level; its mesh is a broken stump unless the level gives it another one.
 */
UCLASS(meta = (DisplayName = "Vael Thief Nest"))
class AVaelThiefNest : public AActor, public IVaelInteractable
{
	GENERATED_BODY()

public:

	AVaelThiefNest();

	//~Begin IVaelInteractable
	virtual bool CanInteract(const AVaelCharacter* Player) const override;
	virtual void Interact(AVaelCharacter* Player) override;
	virtual FText GetInteractPrompt() const override;
	//~End IVaelInteractable

	/** Whether the hoard was taken in this save */
	bool IsEmptied() const;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** A faint glint of stolen brass and glass inside, out once it is emptied */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> Glint;

	/** Whether this engineer still lacks a plan of the Langfinger-Kluft */
	static bool LacksPlans(const AVaelCharacter* Player);
};
