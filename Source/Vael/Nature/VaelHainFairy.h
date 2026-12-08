// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Nature/VaelFairyFlight.h"
#include "VaelHainFairy.generated.h"

class APawn;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UPointLightComponent;
class USceneComponent;
class UStaticMesh;

/**
 *  The fairies of the Hain (Lore-Bibel, tab Feenwesen) have no skeleton, like the Ragwurzfee: wings and legs are bent by
 *  the material M_Vael_Fee from the custom data of their instances (Tools/Kreaturenfabrik/blender/vael_feen_takt.py
 *  writes the UV map "Takt"). Custom data: 0/1 = upper/lower wing angle, 2 = legs trailing, 3 = legs swinging (radians,
 *  wings positive = forward), 4 = glow (0..1). The meshes look along +Y with their feet at the origin.
 *  Placed by Scripts/BuildHainFeen.py.
 */
namespace VaelHainFairy
{
	/** Nearest player pawn to a place and its distance, or null */
	APawn* FindNearestPlayer(const UWorld* World, const FVector& Place, float& OutDistance);

	/** True if the fairy may be seen: no stage needed, or the refugium has reached it (story flags Refugium.<Name>.StufeN) */
	bool IsStageReached(const UObject* WorldContext, FName Refugium, int32 Stage);
}

/**
 *  Small fairies in the air around a place (Kleeling, Laternenfee, Rosenmantis).
 *  As a swarm (Kleelinge) they keep close around one middle that wanders, darting between places in it;
 *  otherwise each flies from one hovering place to the next on her own. A player nearby is watched.
 */
UCLASS()
class VAEL_API AVaelFairyFlock : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInstancedStaticMeshComponent> Fairies;

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Look")
	TObjectPtr<UStaticMesh> FairyMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Look")
	TObjectPtr<UMaterialInterface> FairyMaterial;

	/** Middle of the body above the feet in the mesh, in cm: she turns and leans around it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Look", meta = (ClampMin = 1))
	float BodyHeight = 10.0f;

	/** Glow of her material (lantern and the like), 0..1 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Look", meta = (ClampMin = 0, ClampMax = 1))
	float Glow = 0.0f;

	/** A light that flies with each of the first fairies (0 = none), its colour and where it sits in the mesh, in cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Look", meta = (ClampMin = 0))
	float LightIntensity = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Look")
	FLinearColor LightColor = FLinearColor(1.0f, 0.62f, 0.3f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Look")
	FVector LightOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Look", meta = (ClampMin = 0, ClampMax = 4))
	int32 MaxLights = 2;

	/** Laternenfee: she swings her lantern; the body rocks sideways by up to this many degrees, now and then wide
	 *  (0 = no swinging). Her light swings with it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Look", meta = (ClampMin = 0, ClampMax = 45))
	float LanternSwing = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Flight", meta = (ClampMin = 0, ClampMax = 24))
	int32 Count = 3;

	/** Keep together around one wandering middle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Flight")
	bool bSwarm = false;

	/** How far from the actor they fly, in cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Flight", meta = (ClampMin = 0))
	float Radius = 600.0f;

	/** Lowest and highest flight above the actor, in cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Flight")
	FVector2D Heights = FVector2D(60.0f, 260.0f);

	/** A swarm: how far a fairy strays from its middle, in cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Flight", meta = (ClampMin = 0))
	float SwarmSpread = 70.0f;

	/** Seconds at one place, least and most */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Flight")
	FVector2D HoverTime = FVector2D(1.5f, 5.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Flight", meta = (ClampMin = 1))
	float FlySpeed = 260.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Flight")
	FVector2D BeatRate = FVector2D(9.0f, 14.0f);

	/** A player within this distance (cm) is watched */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Flight", meta = (ClampMin = 0))
	float WatchRange = 600.0f;

	/** Beyond this distance to every player (cm) they rest and the clock runs once a second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fairy Flock|Flight", meta = (ClampMin = 0))
	float AwakeRange = 4000.0f;

	AVaelFairyFlock();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Sets mesh and material and puts the fairies at their first places (for placement scripts) */
	UFUNCTION(BlueprintCallable, Category="Vael|Fairies")
	void BuildFlock();

private:

	struct FFairy : VaelFairyFlight::FFairy
	{
		FVector Target = FVector::ZeroVector;
		float Seconds = 0.0f;
	};

	FVector PickPlace(FRandomStream& Random, const FVector& Around, float Reach) const;
	void ShowFairy(int32 Index, bool bLast);
	VaelFairyFlight::FSettings GetFlight() const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> Lights;

	TArray<FFairy> Flock;
	FVector SwarmMiddle = FVector::ZeroVector;
	float SwarmSeconds = 0.0f;
	float Clock = 0.0f;
	FRandomStream Random;
};

/** What a larger fairy does when a player comes close, or now and then on her own */
UENUM(BlueprintType)
enum class EVaelFairyGesture : uint8
{
	None,
	/** Pfauenauge: rests with closed wings, snaps them open to show the eye spots, flutters, closes again */
	EyeSpots,
	/** Welkblatt: folds her leaf wings forward around herself and sinks a little, still as a fallen leaf */
	LeafHide,
	/** Fühlermotte: shivers her wings warm like a moth, then three strong beats and a short hop */
	Shiver,
	/** Schleierfee: hovers; rises, spreads the veil wide and glows, then bends forward and waters the bed before her (DropMaterial) */
	VeilGlow,
	/** Hainälteste: spreads her wings slowly and wide, lifts, and bows her head */
	ElderSpread,
};

/** One larger fairy at her place (Welkblatt, Fühlermotte, Pfauenauge, Schleierfee, Hainälteste) with her own gesture */
UCLASS()
class VAEL_API AVaelHainFairy : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> Root;

	/** One instance, so the material gets its custom data like the small fairies */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInstancedStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPointLightComponent> Light;

	/** Schleierfee: water drops that fall from in front of her while she pours (only with a DropMaterial) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInstancedStaticMeshComponent> Drops;

public:

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hain Fairy|Look")
	TObjectPtr<UStaticMesh> FairyMesh;

	/** Schleierfee: while she pours, drops of this glowing water fall onto the bed before her (none = no drops) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hain Fairy|Gesture")
	TObjectPtr<UMaterialInterface> DropMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hain Fairy|Look")
	TObjectPtr<UMaterialInterface> FairyMaterial;

	/** Middle of the body above the feet in the mesh, in cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hain Fairy|Look", meta = (ClampMin = 1))
	float BodyHeight = 30.0f;

	/** She floats this high over her place instead of standing, in cm (0 = stands) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hain Fairy|Look", meta = (ClampMin = 0))
	float HoverHeight = 0.0f;

	/** Light at her for the gesture (0 = none) and its colour */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hain Fairy|Look", meta = (ClampMin = 0))
	float LightIntensity = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hain Fairy|Look")
	FLinearColor LightColor = FLinearColor(0.7f, 1.0f, 0.9f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hain Fairy|Gesture")
	EVaelFairyGesture Gesture = EVaelFairyGesture::None;

	/** A player coming this close (cm) starts the gesture */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hain Fairy|Gesture", meta = (ClampMin = 0))
	float GestureRange = 500.0f;

	/** Seconds before she can do it again */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hain Fairy|Gesture", meta = (ClampMin = 0))
	float GestureCooldown = 8.0f;

	/** Now and then she does it on her own, every this many seconds (least, most) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hain Fairy|Gesture")
	FVector2D OwnGestureEvery = FVector2D(14.0f, 26.0f);

	/** She turns towards a player within this distance (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hain Fairy|Gesture", meta = (ClampMin = 0))
	float WatchRange = 900.0f;

	/** Only seen once the refugium reached this stage (0 = always): the Hainälteste comes with Akt II (stage 2) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hain Fairy|Story", meta = (ClampMin = 0, ClampMax = 5))
	int32 RequiredStage = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hain Fairy|Story")
	FName Refugium = TEXT("Urbaum");

	AVaelHainFairy();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category="Vael|Fairies")
	void BuildFairy();

	/** Starts the gesture now (cheat VaelFeenGeste, tests) */
	UFUNCTION(BlueprintCallable, Category="Vael|Fairies")
	void StartGesture();

	/** Shows or hides her by the stage of the refugium */
	UFUNCTION(BlueprintCallable, Category="Vael|Fairies")
	void RefreshStage();

	float GetGestureSeconds() const;

private:

	/** Wing angles, leg trail, lift (share of the body height), pitch (degrees), glow, all for this moment */
	struct FPose
	{
		float Upper = 0.0f;
		float Lower = 0.0f;
		float Legs = 0.0f;
		float Lift = 0.0f;
		float Pitch = 0.0f;
		float Glow = 0.0f;
	};

	FPose IdlePose() const;
	FPose GesturePose(float T) const;
	void Show(const FPose& Pose);

	/** The drops of her pouring; Share = how strongly she pours (0 = none) */
	void ShowDrops(float Share);

	float Clock = 0.0f;
	float Seed = 0.0f;
	float Yaw = 0.0f;
	float BaseYaw = 0.0f;
	/** Seconds into the gesture, negative while none runs */
	float GestureTime = -1.0f;
	float Cooldown = 0.0f;
	float NextOwnGesture = 10.0f;
	bool bShown = true;
};
