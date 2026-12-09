// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "VaelWorldBuilder.generated.h"

class UMaterialInterface;
class UTexture2D;
class UTexture2DArray;
class UStaticMesh;
class UMaterial;
class UMaterialExpression;

/** One mesh with its materials and where its copies stand, for UVaelWorldBuilder::SpawnInstanceCell */
USTRUCT(BlueprintType)
struct FVaelInstanceBatch
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vael|World")
	TObjectPtr<UStaticMesh> Mesh;

	/** Material per slot; empty keeps the materials of the mesh */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vael|World")
	TArray<TObjectPtr<UMaterialInterface>> Materials;

	/** World transforms of the copies */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vael|World")
	TArray<FTransform> Transforms;

	/** Blocks like a wall; small things (twigs, pebbles) are walked through */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vael|World")
	bool bCollision = true;

	/** Copies farther than this from the camera are not drawn (cm), 0 = always */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vael|World")
	float CullDistance = 0.0f;
};

/**
 *  Help for the world scripts (Scripts/BuildVaelWelt.py) with what Python can't do in the editor: a landscape made from a
 *  height file, split into streaming pieces for World Partition. Editor only; in a game it does nothing.
 */
UCLASS()
class UVaelWorldBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	/**
	 *  Makes a landscape in the world of the context object from a raw 16 bit height file (little endian, X runs fastest,
	 *  SizeX * SizeY values). The sizes must be a whole number of components of 2 x 63 quads plus one (127, 253 ... 2017, 2521).
	 *  Its lower corner sits at Location, Scale is cm per quad (Z 100: a height value of 128 is one metre).
	 *  GridSize > 0 splits it into streaming proxies of that many components. Returns the landscape, or null.
	 */
	UFUNCTION(BlueprintCallable, Category="Vael|World", meta = (WorldContext = "WorldContext"))
	static AActor* CreateLandscapeFromRaw(UObject* WorldContext, const FString& RawFile, int32 SizeX, int32 SizeY, FVector Location, FVector Scale,
		UMaterialInterface* Material, int32 GridSize);

	/**
	 *  Writes the heights of a landscape (all its loaded proxies, base edit layer) as raw 16 bit little endian, X fastest,
	 *  and gives the extent in landscape quads (MinX/MinY, SizeX x SizeY values). False if that fails.
	 *  With ImportLandscapeHeights a script can change the ground in place: everything standing on it stays.
	 */
	UFUNCTION(BlueprintCallable, Category="Vael|World")
	static bool ExportLandscapeHeights(AActor* Landscape, const FString& RawFile, int32& MinX, int32& MinY, int32& SizeX, int32& SizeY);

	/** As ExportLandscapeHeights, but the final heightmap (all edit layers merged, what the game draws); logs the edit layers */
	UFUNCTION(BlueprintCallable, Category="Vael|World")
	static bool ExportLandscapeFinalHeights(AActor* Landscape, const FString& RawFile);

	/** Puts heights written like ExportLandscapeHeights (same extent) back into the base edit layer of the landscape */
	UFUNCTION(BlueprintCallable, Category="Vael|World")
	static bool ImportLandscapeHeights(AActor* Landscape, const FString& RawFile);

	/** The actors as the text the editor copies (Ctrl+C), without the clipboard; empty in a game */
	UFUNCTION(BlueprintCallable, Category="Vael|World", meta = (WorldContext = "WorldContext"))
	static FString CopyActorsAsText(UObject* WorldContext, const TArray<AActor*>& Actors);

	/** Pastes actors copied as text into the world of the context object, where they were; returns the new actors */
	UFUNCTION(BlueprintCallable, Category="Vael|World", meta = (WorldContext = "WorldContext"))
	static TArray<AActor*> PasteActorsFromText(UObject* WorldContext, const FString& Text);

	/** Fills a texture array from textures of the same size (layer i = texture i) and rebuilds it; false if that fails.
	 *  Python cannot reach the source textures of an array, the ground of the Aschenmark needs them. */
	UFUNCTION(BlueprintCallable, Category="Vael|World")
	static bool FillTextureArray(UTexture2DArray* Array, const TArray<UTexture2D*>& Textures);

	/** One actor for a patch of land with a hierarchical instanced mesh per batch: thousands of scenery pieces as a few
	 *  hundred actors, streamed by World Partition like any other actor. Returns the actor. */
	/** Multiplies every connected input of the material's LandscapeGrassOutput by Gate (0 = no grass there), so landscape
	 *  grass keeps off places the material marks, e.g. the beaches. Returns how many grass inputs were gated. */
	UFUNCTION(BlueprintCallable, Category="Vael|World")
	static int32 GateLandscapeGrass(UMaterial* Material, UMaterialExpression* Gate, const FString& GateOutputName);

	/** Feeds a material output into the Nanite displacement of a material (Python cannot reach that hidden input) and turns
	 *  tessellation on: Magnitude in cm, Center = the value that stays where it is (0..1). False if the output is not there. */
	UFUNCTION(BlueprintCallable, Category="Vael|World")
	static bool ConnectDisplacement(UMaterial* Material, UMaterialExpression* Expression, const FString& OutputName, float Magnitude, float Center);

	/** Blends the material's Nanite displacement towards Value by Alpha (both single outputs, 0..1 like the displacement
	 *  itself); a missing displacement counts as the centre. Keeps the magnitude. False if the material has no tessellation. */
	UFUNCTION(BlueprintCallable, Category="Vael|World")
	static bool BlendDisplacement(UMaterial* Material, UMaterialExpression* Value, UMaterialExpression* Alpha);

	/** Turns Nanite on for every landscape of the world and builds its Nanite meshes and grass maps, so materials with displacement really
	 *  move the ground; returns the number of landscape actors updated */
	UFUNCTION(BlueprintCallable, Category="Vael|World", meta = (WorldContext = "WorldContext"))
	static int32 EnableLandscapeNanite(UObject* WorldContext);

	UFUNCTION(BlueprintCallable, Category="Vael|World", meta = (WorldContext = "WorldContext"))
	static AActor* SpawnInstanceCell(UObject* WorldContext, FVector Origin, const TArray<FVaelInstanceBatch>& Batches, FName Tag,
		const FString& Folder, const FString& Label);

	/**
	 *  Replaces plain static mesh actors by instances (Boris 2026-11-27: the game stutters; the joined caves were ~60 000 single
	 *  actors that World Partition streamed one by one). The actors are grouped by square chunks of ChunkSize cm and by everything
	 *  that must stay the same for a copy (mesh, materials, collision, shadow, draw distance); each chunk becomes one actor with one
	 *  instanced component per group. Only actors with a single static mesh component, nothing attached and no tag but KeepTag are
	 *  taken (tags mark actors the game looks for, like the fading ceilings). The originals are destroyed. Returns how many were replaced.
	 */
	UFUNCTION(BlueprintCallable, Category="Vael|World", meta = (WorldContext = "WorldContext"))
	static int32 InstanceStaticMeshActors(UObject* WorldContext, const TArray<AActor*>& Actors, float ChunkSize, FName KeepTag, const FString& Folder);
};
