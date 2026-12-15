// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VaelAngst.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 *  What the Endgegner's fear does to a player (Boris 16.12.2026). Added to a player the first time it touches them.
 *    Angst          stacks (up to 3) from its scream, the Nid burst and the shadow storm; one fades every few seconds.
 *                   The third stack turns into Panik: the player is slower and hits weaker for a while.
 *    Angststarre    frozen with fear: no steps, no spells, no attacks (the scream, for those who look at it)
 *    Gepackt        held in its tail: helpless like the Angststarre, but without the fear
 *    Schattenfessel a pillar's chain holds the feet: no steps, but spells and attacks work
 *    Nid-Fäule      Nid damage over time, healing works at half strength
 *  Light shortens everything: near fire, a glass dome or a lamp every timer runs twice as fast.
 *  How hard it bites depends on the player's own corruption: who drank a lot of Nid is more open to its fear,
 *  who went the pure way resists it (Anfaelligkeit, 0.6 .. 1.5).
 *  Hooks: AVaelPlayerController (steps, actions), AVaelCharacter (outgoing damage), UVaelCombatStatics::Heal.
 */
UCLASS()
class UVaelAngst : public UActorComponent
{
	GENERATED_BODY()

public:

	UVaelAngst();

	static UVaelAngst* Find(const AActor* Player);
	static UVaelAngst* Get(AActor* Player);

	/** 0.6 for a pure player .. 1.5 for one deep in Nid (corruption 0..100) */
	static float GetSusceptibility(const AActor* Player);

	/** True if a light keeps the fear down here: fire on the ground, a warm glass dome, or a lamp or glow close by */
	static bool IsLit(const UWorld* World, const FVector& Location, float Radius = 650.0f);

	static void AddFear(AActor* Player, int32 Stacks);
	static void Terrify(AActor* Player, float Seconds);
	static void Bind(AActor* Player, float Seconds, const FVector& Anchor);
	static void Rot(AActor* Player, float Seconds, float DamagePerSecond, AActor* Source);
	static void SetHeld(AActor* Player, bool bHeld);

	/** The Bann: ends the player's lasting potion effects and lowers their glass domes; how many went */
	static int32 Dispel(AActor* Player);

	static bool IsFrozen(const AActor* Player);
	static bool IsBound(const AActor* Player);
	static bool IsHeld(const AActor* Player);
	/** 1, or less in panic */
	static float GetMoveScale(const AActor* Player);
	static float GetDamageScale(const AActor* Player);
	static float GetHealShare(const AActor* Player);
	static int32 GetStacks(const AActor* Player);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Stacks that turn into panic, seconds a stack lasts, the panic */
	static constexpr int32 PanicStacks = 3;
	static constexpr float StackSeconds = 9.0f;
	static constexpr float PanicSeconds = 4.5f;
	static constexpr float PanicMoveScale = 0.55f;
	static constexpr float PanicDamageScale = 0.7f;

private:

	void Say(const FText& Text, const FLinearColor& Color) const;
	void UpdateChain(float DeltaTime);

	int32 Stacks = 0;
	float StackTimer = 0.0f;
	float Panic = 0.0f;
	float Frozen = 0.0f;
	float Bound = 0.0f;
	float RotLeft = 0.0f;
	float RotDps = 0.0f;
	float RotTick = 0.0f;
	bool bHeld = false;
	bool bLit = false;
	float LightCheck = 0.0f;
	FVector ChainAnchor = FVector::ZeroVector;
	TWeakObjectPtr<AActor> RotSource;

	/** The shadow chain from the pillar to the feet while bound */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Chain;
};
