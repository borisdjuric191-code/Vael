// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VaelSteamCrossing.generated.h"

class APawn;
class AVaelCharacterBase;
class AVaelGlimmDome;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class USplineMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UVaelCloudCardsComponent;
class UVaelPlantArmData;
enum class EVaelSymbiosis : uint8;

/** The scenes of the Dampf family (Feuer + Wasser, Boris 2026-12-14): no plant loses itself in the pair */
UENUM()
enum class EVaelSteamScene : uint8
{
	None,
	/** Glutdistel + Taublatt: a root dragon rises and spits boiling steam */
	Dragon,
	/** Funkenmohn + Taublatt: the poppy bursts, lightning leaps about in its cloud */
	StormPoppy,
	/** Mondtraufe + Glutdistel: giant blossoms hang out of the cloud and drip hot */
	HotBells,
	/** Wachbeere + Glimmklee: an eye in the steam follows the enemy; who looks into it gets lost */
	MistEye,
	/** Rußrose + Glutdistel: geysers break open with every heartbeat, friends heal */
	AshRose,
	/** Glimmklee + Rußrose: it is warm under the dome, friends heal in it */
	GlassHouse,
	/** Firnglut + Raureifdorn, the wonder: a chimney of roots shoots steam into the sky until it rains */
	CloudVent
};

/**
 *  One crossing of the Dampf family as a scene in the world: the plants themselves grow out of the ground, bigger than life and
 *  in their own colours, the partner grows into them, and all of them share the steam (cloud cards, like the mage's).
 *  Spawned by VaelSymbiosis::Fire when the hands cross; the Wolkenschlot also by its tower.
 */
UCLASS(NotPlaceable)
class AVaelSteamCrossing : public AActor
{
	GENERATED_BODY()

public:

	AVaelSteamCrossing();

	/** The scene of a pair, None for pairs outside the family */
	static EVaelSteamScene FindScene(EVaelSymbiosis Kind);

	/** What the scene is called when it appears */
	static FText GetSceneName(EVaelSteamScene Scene);

	/** Lets the scene grow before the gardener (or where the tower aims, with a Reach) */
	static AVaelSteamCrossing* Raise(APawn* Gardener, EVaelSteamScene Scene, const UVaelPlantArmData* A, const UVaelPlantArmData* B, const FVector& Origin,
		const FVector& Direction, float Power, float Charge, bool bShadow, float Reach = 0.0f);

	/** Enemies it has hurt or touched and friends it has healed, for the tests */
	int32 GetTouched() const { return Touched; }
	EVaelSteamScene GetScene() const { return Scene; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	/** A puff of steam, in world space */
	struct FPuff
	{
		FVector Place = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		float Age = -1.0f;
		float Life = 1.0f;
		float BirthSize = 40.0f;
		float EndSize = 200.0f;
		float Solid = 0.9f;
		float Drag = 1.0f;
		float Rise = 20.0f;
	};

	/** A plant that grows out of the ground (or down out of the cloud): where, how big, when it starts */
	struct FGrown
	{
		TObjectPtr<UStaticMeshComponent> Mesh;
		FVector Place = FVector::ZeroVector;
		FRotator Turn = FRotator::ZeroRotator;
		float Size = 1.0f;
		float Start = 0.0f;
		float Phase = 0.0f;
	};

	/** A strand laid along a path in pieces */
	struct FRope
	{
		TArray<USplineMeshComponent*> Pieces;
		float Phase = 0.0f;
	};

	void Build();
	void BuildDragon();
	void BuildPoppy();
	void BuildBells();
	void BuildEye();
	void BuildRose();
	void BuildGlassHouse();
	void BuildVent();

	void TickDragon(float DeltaSeconds);
	void TickPoppy(float DeltaSeconds);
	void TickBells(float DeltaSeconds);
	void TickEye(float DeltaSeconds);
	void TickRose(float DeltaSeconds);
	void TickGlassHouse(float DeltaSeconds);
	void TickVent(float DeltaSeconds);

	/** Grows the world plant with this id at a place in the frame of the scene; Height in cm */
	FGrown* AddPlant(const TCHAR* Id, const FVector& Place, float Height, float Start, const FRotator& Turn = FRotator::ZeroRotator);
	void UpdatePlants();

	UStaticMeshComponent* AddPart(UStaticMesh* Mesh, UMaterialInterface* Material);
	FRope AddRope(int32 Pieces, int32 Kind, UMaterialInterface* Material = nullptr, UStaticMesh* Mesh = nullptr);
	/** Lays the rope along the path from 0 to the share it has grown to (frame of the scene) */
	void LayRope(FRope& Rope, TFunctionRef<FVector(float)> Path, TFunctionRef<float(float)> Thick, float Grown);

	void Puff(const FVector& Place, const FVector& Velocity, float Life, float BirthSize, float EndSize, float Solid, float Rise = 20.0f, float Drag = 1.0f);
	void UpdatePuffs(float DeltaSeconds);

	/** Falling drops of the bells */
	void UpdateDrops(float DeltaSeconds);

	/** The enemies within the radius of a place in the world */
	TArray<AVaelCharacterBase*> FindEnemies(const FVector& Center, float Radius) const;
	void Scald(AVaelCharacterBase* Enemy, float Damage, const FVector& Push = FVector::ZeroVector, float Knockback = 0.0f);

	/** Heals friends around, in shadow form drains the enemies there instead */
	void Nurse(const FVector& Center, float Radius, float Share);

	/** True once when the scene's age passes the moment */
	bool Passed(float Moment, float DeltaSeconds) const { return Age >= Moment && Age - DeltaSeconds < Moment; }

	/** Growing in and withering, 0 to 1 */
	float GetLife() const;

	FVector ToWorld(const FVector& Local) const { return GetActorTransform().TransformPosition(Local); }

	UPROPERTY(Transient)
	TObjectPtr<UVaelCloudCardsComponent> Cards;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Wood;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> EyeLook;

	UPROPERTY(Transient)
	TObjectPtr<const UVaelPlantArmData> PlantA;

	UPROPERTY(Transient)
	TObjectPtr<const UVaelPlantArmData> PlantB;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Skull;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Jaw;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> EyeBall;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Glows;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Drops;

	TArray<FVector> DropPlaces;
	TArray<float> DropSpeeds;

	TArray<FPuff> Puffs;
	int32 NextPuff = 0;
	TArray<FGrown> Plants;
	TArray<FRope> Ropes;
	TWeakObjectPtr<AVaelGlimmDome> Dome;
	TWeakObjectPtr<APawn> Gardener;

	EVaelSteamScene Scene = EVaelSteamScene::None;
	bool bShadow = false;
	float Power = 1.0f;
	float Grown = 1.0f;
	float Wide = 1.0f;
	float Seconds = 6.0f;
	float Age = 0.0f;
	float PuffDebt = 0.0f;
	float NextBeat = 0.0f;
	float Beat = 0.0f;
	float Lid = 0.0f;
	float JawOpen = 0.0f;
	int32 Beats = 0;
	int32 Touched = 0;
	bool bBurst = false;
};
