// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "VaelPlantAmbienceComponent.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class USoundAttenuation;
class UStaticMeshComponent;

/** Small things a plant gives off while it grows untouched */
UENUM(BlueprintType)
enum class EVaelPlantMotes : uint8
{
	None,
	/** Glowing sparks rise, flicker and go out (Firnglut) */
	Sparks,
	/** Spores drift slowly upwards in loose spirals (Bücherschwamm) */
	Spores,
	/** Seeds let go and are carried off by the wind, sinking slowly (Kliffsegel) */
	Seeds,
	/** Small bolts jump between the tips now and then, more in a storm (Blitzbart) */
	Arcs
};

/** A sound the plant makes by itself, made by the game (no sound files) */
UENUM(BlueprintType)
enum class EVaelPlantSound : uint8
{
	None,
	/** Wind howling through pipes, every plant in its own pitch, louder in a storm (Orgelrohr) */
	Howl,
	/** Thin glassy bells (Firnlilie) */
	Chime,
	/** A muffled hum, as if behind a hand (Schweigedorn) */
	Hum,
	/** Crackling like static (Blitzbart) */
	Crackle
};

/** What a plant gives off and how it behaves on its own, besides being gathered (UVaelHarvestableData) */
USTRUCT(BlueprintType)
struct FVaelPlantAmbience
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience")
	EVaelPlantMotes Motes = EVaelPlantMotes::None;

	/** Color and glow of the motes or bolts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience")
	FLinearColor MoteColor = FLinearColor(1.0f, 0.5f, 0.15f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience", meta = (ClampMin = 0))
	float MoteGlow = 6.0f;

	/** Motes per second (bolts: per ten seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience", meta = (ClampMin = 0))
	float MoteRate = 2.0f;

	/** Size of a mote in cm */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience", meta = (ClampMin = 0.2))
	float MoteSize = 2.0f;

	/** Motes start only above this share of the model's height (0 foot, 1 top) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience", meta = (ClampMin = 0, ClampMax = 1))
	float MoteFromHeight = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience")
	EVaelPlantSound Sound = EVaelPlantSound::None;

	/** Seconds between two sounds (a little random), and their loudness */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience", meta = (ClampMin = 0.5))
	float SoundInterval = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience", meta = (ClampMin = 0))
	float SoundVolume = 0.5f;

	/** The bloom turns to the closest player within FaceRange cm (Sturmauge: the eye follows you); FaceYaw is the yaw in the
	 *  model's own frame its face looks along */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience")
	bool bFacePlayer = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience", meta = (EditCondition = "bFacePlayer"))
	float FaceYaw = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience", meta = (EditCondition = "bFacePlayer", ClampMin = 0))
	float FaceRange = 1800.0f;

	/** Degrees per second it turns */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ambience", meta = (EditCondition = "bFacePlayer", ClampMin = 1))
	float FaceTurnSpeed = 40.0f;

	bool IsEmpty() const { return Motes == EVaelPlantMotes::None && Sound == EVaelPlantSound::None && !bFacePlayer; }
};

/**
 *  Lets a plant model give off motes (sparks, spores, seeds) or small bolts, make its own sound, and turn to a player.
 *  Works only while the plant is in the picture; sounds are made once by the game and shared.
 */
UCLASS()
class VAEL_API UVaelPlantAmbienceComponent : public USceneComponent
{
	GENERATED_BODY()

public:

	UVaelPlantAmbienceComponent();

	/** Starts it for a model; Shadow (0-1) turns colors red-violet and bolts dark */
	void Show(UStaticMeshComponent* InModel, const FVaelPlantAmbience& InAmbience, float InShadow);

	/** Hides the motes and stops, until the next Show */
	void Stop();

	/** The shadow form changes the color of the motes and bolts */
	void SetShadow(float InShadow);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	struct FMote
	{
		FVector Place = FVector::ZeroVector;     // in the world
		FVector Velocity = FVector::ZeroVector;
		float Age = -1.0f;
		float Life = 1.0f;
		float Size = 1.0f;
		float Spin = 0.0f;
	};

	void SamplePlaces();
	FVector RandomPlace() const;
	FLinearColor ShownColor() const;
	void UpdateMotes(float DeltaTime, float Storm);
	void UpdateArcs(float DeltaTime, float Storm);
	void UpdateSound(float DeltaTime, float Storm);
	void UpdateFacing(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Model;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> MoteShapes;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MoteMaterial;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Attenuation;

	FVaelPlantAmbience Ambience;
	TArray<FVector> Places;      // in the model's space
	TArray<FMote> Flying;
	float Shadow = 0.0f;
	float Credit = 0.0f;
	float SoundCountdown = 0.0f;
	float Pitch = 1.0f;
	float Seed = 0.0f;
	bool bFacing = false;
	float RestYaw = 0.0f;
};
