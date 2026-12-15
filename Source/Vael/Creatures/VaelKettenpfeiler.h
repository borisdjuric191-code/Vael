// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creatures/VaelCreature.h"
#include "Creatures/VaelCreatureData.h"
#include "VaelKettenpfeiler.generated.h"

class AVaelEndgegner;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/** A pillar the Endgegner is chained to in the first phase of its fight */
UCLASS()
class UVaelKettenpfeilerData : public UVaelCreatureData
{
	GENERATED_BODY()

public:

	UVaelKettenpfeilerData();

	/** Seconds a player stays held by the pillar's shadow chain (times their susceptibility) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Pillar")
	float BindSeconds = 2.0f;

	/** Height of the stone (cm) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Pillar")
	float Height = 420.0f;
};

/**
 *  Kettenpfeiler (Boris 16.12.2026): the Endgegner stands chained to four of these in the first phase ("Die Gefangene").
 *  A chain runs from each to its hips and holds it on a short leash. The players can break them: every broken pillar
 *  hurts and stuns it, but its leash grows and the loose chain becomes a weapon in its hands - the players choose how
 *  hard the next phase gets. Now and then an intact pillar throws a shadow chain at a player and binds their feet.
 *  Placeholder look: a dark stone column with a faint Nid glow on top and a dark chain to the boss.
 */
UCLASS()
class AVaelKettenpfeiler : public AVaelCreature
{
	GENERATED_BODY()

public:

	AVaelKettenpfeiler();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Raises a pillar on the ground at a place and chains the boss to it */
	static AVaelKettenpfeiler* Raise(UWorld* World, const FVector& Ground, AVaelEndgegner* Boss);

	/** Throws its shadow chain at a player and binds their feet */
	void Fessel(AActor* Player);

	/** Breaks without a fight: the boss tore its chain out */
	void TearLoose();

	/** Where the chain leaves the stone */
	FVector GetChainAnchor() const;

protected:

	virtual TSubclassOf<UVaelCreatureData> GetDefaultDataClass() const override;
	virtual void TickBehavior(float DeltaSeconds) override {}
	virtual void Die() override;
	virtual bool WantsDeathMotion() const override { return false; }
	virtual float GetStatusTextHeight() const override;

private:

	void Build();

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Stone;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Chain;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Glow;

	TWeakObjectPtr<AVaelEndgegner> Boss;
	float Pulse = 0.0f;
	bool bTorn = false;
};
