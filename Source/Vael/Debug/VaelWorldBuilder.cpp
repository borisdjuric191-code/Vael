// Copyright Epic Games, Inc. All Rights Reserved.

#include "Debug/VaelWorldBuilder.h"
#include "Engine/World.h"
#include "Landscape.h"
#include "LandscapeInfo.h"
#include "LandscapeSubsystem.h"
#include "LandscapeEditTypes.h"
#include "Materials/MaterialExpressionLandscapeGrassOutput.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Engine/Texture2D.h"
#include "Engine/Texture2DArray.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpression.h"
#include "EngineUtils.h"
#include "LandscapeProxy.h"
#include "LandscapeEdit.h"
#include "LandscapeEditLayer.h"
#include "Engine/Engine.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Vael.h"

#if WITH_EDITOR
#include "Exporters/Exporter.h"
#include "Factories/LevelFactory.h"
#include "Misc/StringOutputDevice.h"
#include "UnrealExporter.h"
#endif

namespace
{
	/** Every landscape of the world scripts: 2 sections of 63 quads per component */
	constexpr int32 LandscapeSectionsPerComponent = 2;
	constexpr int32 LandscapeQuadsPerSection = 63;
}

AActor* UVaelWorldBuilder::CreateLandscapeFromRaw(UObject* WorldContext, const FString& RawFile, int32 SizeX, int32 SizeY, FVector Location, FVector Scale,
	UMaterialInterface* Material, int32 GridSize)
{
#if WITH_EDITOR
	UWorld* World = WorldContext != nullptr ? WorldContext->GetWorld() : nullptr;
	const int32 QuadsPerComponent = LandscapeSectionsPerComponent * LandscapeQuadsPerSection;
	if (World == nullptr || SizeX < 2 || SizeY < 2 || (SizeX - 1) % QuadsPerComponent != 0 || (SizeY - 1) % QuadsPerComponent != 0)
	{
		UE_LOG(LogVael, Error, TEXT("CreateLandscapeFromRaw: no world or sizes %d x %d are not whole components of %d quads"), SizeX, SizeY, QuadsPerComponent);
		return nullptr;
	}

	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *RawFile) || Bytes.Num() != SizeX * SizeY * 2)
	{
		UE_LOG(LogVael, Error, TEXT("CreateLandscapeFromRaw: %s missing or not %d x %d 16 bit values"), *RawFile, SizeX, SizeY);
		return nullptr;
	}
	TArray<uint16> Heights;
	Heights.SetNumUninitialized(SizeX * SizeY);
	FMemory::Memcpy(Heights.GetData(), Bytes.GetData(), Bytes.Num());

	TMap<FGuid, TArray<uint16>> HeightsPerLayer;
	HeightsPerLayer.Add(FGuid(), MoveTemp(Heights));
	TMap<FGuid, TArray<FLandscapeImportLayerInfo>> MaterialLayersPerLayer;
	MaterialLayersPerLayer.Add(FGuid(), TArray<FLandscapeImportLayerInfo>());

	ALandscape* Landscape = World->SpawnActor<ALandscape>(Location, FRotator::ZeroRotator);
	if (Landscape == nullptr)
	{
		return nullptr;
	}
	Landscape->LandscapeMaterial = Material;
	Landscape->SetActorRelativeScale3D(Scale);
	Landscape->Import(FGuid::NewGuid(), 0, 0, SizeX - 1, SizeY - 1, LandscapeSectionsPerComponent, LandscapeQuadsPerSection, HeightsPerLayer, *RawFile,
		MaterialLayersPerLayer, ELandscapeImportAlphamapType::Additive, TArrayView<const FLandscapeLayer>());

	// The heights land in an edit layer; the landscape itself only gets them when the layers are rendered together (needs the GPU)
	Landscape->ForceLayersFullUpdate();

	ULandscapeInfo* Info = Landscape->GetLandscapeInfo();
	if (Info != nullptr)
	{
		Info->UpdateLayerInfoMap(Landscape);
		if (GridSize > 0)
		{
			if (ULandscapeSubsystem* Landscapes = World->GetSubsystem<ULandscapeSubsystem>())
			{
				Landscapes->ChangeGridSize(Info, GridSize);
			}
		}
	}
	return Landscape;
#else
	return nullptr;
#endif
}

#if WITH_EDITOR
namespace
{
	/** The landscape, its info and the guid of its base edit layer, or false */
	bool LandscapeBaseLayer(AActor* Actor, ALandscape*& Landscape, ULandscapeInfo*& Info, FGuid& Layer)
	{
		ALandscapeProxy* Proxy = Cast<ALandscapeProxy>(Actor);
		Landscape = Proxy != nullptr ? Proxy->GetLandscapeActor() : nullptr;
		Info = Landscape != nullptr ? Landscape->GetLandscapeInfo() : nullptr;
		const ULandscapeEditLayerBase* Base = Landscape != nullptr ? Landscape->GetEditLayerConst(0) : nullptr;
		Layer = Base != nullptr ? Base->GetGuid() : FGuid();
		return Info != nullptr;
	}
}
#endif

bool UVaelWorldBuilder::ExportLandscapeHeights(AActor* LandscapeActor, const FString& RawFile, int32& MinX, int32& MinY, int32& SizeX, int32& SizeY)
{
#if WITH_EDITOR
	ALandscape* Landscape = nullptr;
	ULandscapeInfo* Info = nullptr;
	FGuid Layer;
	int32 MaxX = 0;
	int32 MaxY = 0;
	if (!LandscapeBaseLayer(LandscapeActor, Landscape, Info, Layer) || !Info->GetLandscapeExtent(MinX, MinY, MaxX, MaxY))
	{
		UE_LOG(LogVael, Error, TEXT("ExportLandscapeHeights: %s is no landscape with an extent"), *GetNameSafe(LandscapeActor));
		return false;
	}
	SizeX = MaxX - MinX + 1;
	SizeY = MaxY - MinY + 1;
	TArray<uint16> Heights;
	Heights.SetNumZeroed(SizeX * SizeY);
	{
		FScopedSetLandscapeEditingLayer Scope(Landscape, Layer);
		FLandscapeEditDataInterface Edit(Info);
		Edit.GetHeightDataFast(MinX, MinY, MaxX, MaxY, Heights.GetData(), 0);
	}
	TArray<uint8> Bytes;
	Bytes.SetNumUninitialized(Heights.Num() * 2);
	FMemory::Memcpy(Bytes.GetData(), Heights.GetData(), Bytes.Num());
	return FFileHelper::SaveArrayToFile(Bytes, *RawFile);
#else
	return false;
#endif
}

bool UVaelWorldBuilder::ExportLandscapeFinalHeights(AActor* LandscapeActor, const FString& RawFile)
{
#if WITH_EDITOR
	ALandscape* Landscape = nullptr;
	ULandscapeInfo* Info = nullptr;
	FGuid Layer;
	int32 MinX = 0, MinY = 0, MaxX = 0, MaxY = 0;
	if (!LandscapeBaseLayer(LandscapeActor, Landscape, Info, Layer) || !Info->GetLandscapeExtent(MinX, MinY, MaxX, MaxY))
	{
		return false;
	}
	for (int32 Index = 0; Index < Landscape->GetEditLayersConst().Num(); ++Index)
	{
		const ULandscapeEditLayerBase* EditLayer = Landscape->GetEditLayerConst(Index);
		UE_LOG(LogVael, Warning, TEXT("[Ebenen] %s %d: %s sichtbar %d alpha %.2f"), *Landscape->GetActorLabel(), Index,
			*EditLayer->GetName().ToString(), EditLayer->IsVisible() ? 1 : 0, EditLayer->GetAlphaForTargetType(ELandscapeToolTargetType::Heightmap));
	}
	const int32 SizeX = MaxX - MinX + 1;
	const int32 SizeY = MaxY - MinY + 1;
	TArray<uint16> Heights;
	Heights.SetNumZeroed(SizeX * SizeY);
	{
		FLandscapeEditDataInterface Edit(Info);
		Edit.GetHeightDataFast(MinX, MinY, MaxX, MaxY, Heights.GetData(), 0);
	}
	TArray<uint8> Bytes;
	Bytes.SetNumUninitialized(Heights.Num() * 2);
	FMemory::Memcpy(Bytes.GetData(), Heights.GetData(), Bytes.Num());
	return FFileHelper::SaveArrayToFile(Bytes, *RawFile);
#else
	return false;
#endif
}

bool UVaelWorldBuilder::ImportLandscapeHeights(AActor* LandscapeActor, const FString& RawFile)
{
#if WITH_EDITOR
	ALandscape* Landscape = nullptr;
	ULandscapeInfo* Info = nullptr;
	FGuid Layer;
	int32 MinX = 0;
	int32 MinY = 0;
	int32 MaxX = 0;
	int32 MaxY = 0;
	if (!LandscapeBaseLayer(LandscapeActor, Landscape, Info, Layer) || !Info->GetLandscapeExtent(MinX, MinY, MaxX, MaxY))
	{
		UE_LOG(LogVael, Error, TEXT("ImportLandscapeHeights: %s is no landscape with an extent"), *GetNameSafe(LandscapeActor));
		return false;
	}
	const int32 SizeX = MaxX - MinX + 1;
	const int32 SizeY = MaxY - MinY + 1;
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *RawFile) || Bytes.Num() != SizeX * SizeY * 2)
	{
		UE_LOG(LogVael, Error, TEXT("ImportLandscapeHeights: %s missing or not %d x %d 16 bit values"), *RawFile, SizeX, SizeY);
		return false;
	}
	TArray<uint16> Heights;
	Heights.SetNumUninitialized(SizeX * SizeY);
	FMemory::Memcpy(Heights.GetData(), Bytes.GetData(), Bytes.Num());
	{
		FScopedSetLandscapeEditingLayer Scope(Landscape, Layer, [Landscape]() { Landscape->RequestLayersContentUpdateForceAll(); });
		FLandscapeEditDataInterface Edit(Info);
		Edit.SetHeightData(MinX, MinY, MaxX, MaxY, Heights.GetData(), 0, true);
		Edit.Flush();
	}
	// as after the import: the layers are rendered together on the GPU (needs -AllowCommandletRendering in a commandlet)
	Landscape->ForceLayersFullUpdate();
	return true;
#else
	return false;
#endif
}

FString UVaelWorldBuilder::CopyActorsAsText(UObject* WorldContext, const TArray<AActor*>& Actors)
{
	FStringOutputDevice Text;
#if WITH_EDITOR
	// As the editor's Ctrl+C does, but with the actors given instead of the selection (works in a commandlet too)
	UWorld* World = WorldContext != nullptr ? WorldContext->GetWorld() : nullptr;
	if (World != nullptr)
	{
		const FSelectedActorExportObjectInnerContext Context(Actors.FilterByPredicate([](const AActor* Actor) { return Actor != nullptr; }));
		UExporter::ExportToOutputDevice(&Context, World, nullptr, Text, TEXT("copy"), 0, PPF_DeepCompareInstances | PPF_ExportsNotFullyQualified, true);
	}
#endif
	return Text;
}

TArray<AActor*> UVaelWorldBuilder::PasteActorsFromText(UObject* WorldContext, const FString& Text)
{
	TArray<AActor*> Pasted;
#if WITH_EDITOR
	// As the editor's Ctrl+V does: the level factory makes the actors where they were; the new ones are those that weren't there
	UWorld* World = WorldContext != nullptr ? WorldContext->GetWorld() : nullptr;
	if (World == nullptr || Text.IsEmpty())
	{
		return Pasted;
	}
	ULevel* Level = World->PersistentLevel;
	TSet<AActor*> Before(Level->Actors);
	ULevelFactory* Factory = NewObject<ULevelFactory>();
	const TCHAR* Start = *Text;
	Factory->FactoryCreateText(ULevel::StaticClass(), Level, Level->GetFName(), RF_Transactional, nullptr, TEXT("paste"), Start, Start + Text.Len(), GWarn);
	for (AActor* Actor : Level->Actors)
	{
		if (Actor != nullptr && !Before.Contains(Actor))
		{
			Pasted.Add(Actor);
		}
	}
#endif
	return Pasted;
}

bool UVaelWorldBuilder::FillTextureArray(UTexture2DArray* Array, const TArray<UTexture2D*>& Textures)
{
#if WITH_EDITOR
	if (Array == nullptr || Textures.IsEmpty())
	{
		return false;
	}
	Array->Modify();
	Array->SourceTextures.Reset();
	for (UTexture2D* Texture : Textures)
	{
		Array->SourceTextures.Add(Texture);
	}
	const bool bDone = Array->UpdateSourceFromSourceTextures(true);
	Array->PostEditChange();
	Array->MarkPackageDirty();
	return bDone;
#else
	return false;
#endif
}

AActor* UVaelWorldBuilder::SpawnInstanceCell(UObject* WorldContext, FVector Origin, const TArray<FVaelInstanceBatch>& Batches, FName Tag,
	const FString& Folder, const FString& Label)
{
	UWorld* World = GEngine != nullptr ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	if (World == nullptr)
	{
		return nullptr;
	}
	AActor* Actor = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Origin));
	if (Actor == nullptr)
	{
		return nullptr;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Actor, TEXT("Zelle"));
	Root->CreationMethod = EComponentCreationMethod::Instance;
	Root->SetMobility(EComponentMobility::Static);
	Actor->SetRootComponent(Root);
	Actor->AddInstanceComponent(Root);
	Root->RegisterComponent();
	Root->SetWorldLocation(Origin);

	for (const FVaelInstanceBatch& Batch : Batches)
	{
		if (Batch.Mesh == nullptr || Batch.Transforms.IsEmpty())
		{
			continue;
		}
		UHierarchicalInstancedStaticMeshComponent* Instances = NewObject<UHierarchicalInstancedStaticMeshComponent>(Actor,
			MakeUniqueObjectName(Actor, UHierarchicalInstancedStaticMeshComponent::StaticClass(), Batch.Mesh->GetFName()));
		Instances->CreationMethod = EComponentCreationMethod::Instance;
		Instances->SetMobility(EComponentMobility::Static);
		Instances->SetStaticMesh(Batch.Mesh);
		for (int32 Slot = 0; Slot < Batch.Materials.Num(); ++Slot)
		{
			if (Batch.Materials[Slot] != nullptr)
			{
				Instances->SetMaterial(Slot, Batch.Materials[Slot]);
			}
		}
		Instances->SetupAttachment(Root);
		Actor->AddInstanceComponent(Instances);
		Instances->RegisterComponent();
		if (Batch.bCollision)
		{
			Instances->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		}
		else
		{
			Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Instances->SetCanEverAffectNavigation(false);
		}
		if (Batch.CullDistance > 0.0f)
		{
			Instances->SetCullDistances(0, FMath::RoundToInt32(Batch.CullDistance));
		}
		Instances->AddInstances(Batch.Transforms, false, true);
	}
	Actor->Tags.Add(Tag);
#if WITH_EDITOR
	Actor->SetFolderPath(FName(*Folder));
	Actor->SetActorLabel(Label);
#endif
	return Actor;
}

int32 UVaelWorldBuilder::GateLandscapeGrass(UMaterial* Material, UMaterialExpression* Gate, const FString& GateOutputName)
{
	int32 Count = 0;
#if WITH_EDITOR
	if (Material == nullptr || Gate == nullptr)
	{
		return 0;
	}
	int32 GateIndex = 0;
	const TArray<FExpressionOutput>& Outputs = Gate->GetOutputs();
	for (int32 Index = 0; Index < Outputs.Num(); ++Index)
	{
		if (!GateOutputName.IsEmpty() && Outputs[Index].OutputName.ToString() == GateOutputName)
		{
			GateIndex = Index;
		}
	}
	Material->Modify();
	TArray<UMaterialExpressionLandscapeGrassOutput*> GrassOutputs;
	for (UMaterialExpression* Expression : Material->GetExpressions())
	{
		if (UMaterialExpressionLandscapeGrassOutput* Grass = Cast<UMaterialExpressionLandscapeGrassOutput>(Expression))
		{
			GrassOutputs.Add(Grass);
		}
	}
	for (UMaterialExpressionLandscapeGrassOutput* Grass : GrassOutputs)
	{
		Grass->Modify();
		for (FGrassInput& Input : Grass->GrassTypes)
		{
			if (Input.Input.Expression == nullptr)
			{
				continue;
			}
			UMaterialExpressionMultiply* Multiply = NewObject<UMaterialExpressionMultiply>(Material, NAME_None, RF_Transactional);
			Material->GetExpressionCollection().AddExpression(Multiply);
			Multiply->Material = Material;
			Multiply->MaterialExpressionEditorX = Grass->MaterialExpressionEditorX - 250;
			Multiply->MaterialExpressionEditorY = Grass->MaterialExpressionEditorY + 120 * Count;
			Multiply->A.Connect(Input.Input.OutputIndex, Input.Input.Expression);
			Multiply->B.Connect(GateIndex, Gate);
			Input.Input.Connect(0, Multiply);
			++Count;
		}
	}
#endif
	return Count;
}

bool UVaelWorldBuilder::BlendDisplacement(UMaterial* Material, UMaterialExpression* Value, UMaterialExpression* Alpha)
{
#if WITH_EDITOR
	if (Material == nullptr || Value == nullptr || Alpha == nullptr || !Material->bEnableTessellation)
	{
		return false;
	}
	Material->Modify();
	FScalarMaterialInput& Displacement = Material->GetEditorOnlyData()->Displacement;
	UMaterialExpressionLinearInterpolate* Lerp = NewObject<UMaterialExpressionLinearInterpolate>(Material, NAME_None, RF_Transactional);
	Material->GetExpressionCollection().AddExpression(Lerp);
	Lerp->Material = Material;
	Lerp->MaterialExpressionEditorX = Value->MaterialExpressionEditorX + 250;
	Lerp->MaterialExpressionEditorY = Value->MaterialExpressionEditorY;
	if (Displacement.Expression != nullptr)
	{
		Lerp->A.Connect(Displacement.OutputIndex, Displacement.Expression);
	}
	else
	{
		Lerp->ConstA = Material->DisplacementScaling.Center;
	}
	Lerp->B.Connect(0, Value);
	Lerp->Alpha.Connect(0, Alpha);
	Displacement.Connect(0, Lerp);
	Material->PostEditChange();
	return true;
#else
	return false;
#endif
}

bool UVaelWorldBuilder::ConnectDisplacement(UMaterial* Material, UMaterialExpression* Expression, const FString& OutputName, float Magnitude, float Center)
{
#if WITH_EDITOR
	if (Material == nullptr || Expression == nullptr)
	{
		return false;
	}
	int32 OutputIndex = 0;
	if (!OutputName.IsEmpty())
	{
		OutputIndex = INDEX_NONE;
		const TArray<FExpressionOutput>& Outputs = Expression->GetOutputs();
		for (int32 Index = 0; Index < Outputs.Num(); ++Index)
		{
			if (Outputs[Index].OutputName.ToString() == OutputName)
			{
				OutputIndex = Index;
			}
		}
		if (OutputIndex == INDEX_NONE)
		{
			return false;
		}
	}
	Material->Modify();
	Material->GetEditorOnlyData()->Displacement.Connect(OutputIndex, Expression);
	Material->bEnableTessellation = true;
	Material->DisplacementScaling.Magnitude = Magnitude;
	Material->DisplacementScaling.Center = Center;
	// Far away the relief is smaller than a few pixels: tessellation stops there, which saves most of its cost
	Material->bEnableDisplacementFade = true;
	Material->DisplacementFadeRange.StartSizePixels = 4.0f;
	Material->DisplacementFadeRange.EndSizePixels = 1.5f;
	Material->PostEditChange();
	return true;
#else
	return false;
#endif
}

int32 UVaelWorldBuilder::EnableLandscapeNanite(UObject* WorldContext)
{
	int32 Count = 0;
#if WITH_EDITOR
	UWorld* World = GEngine != nullptr ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	if (World == nullptr)
	{
		return 0;
	}
	for (TActorIterator<ALandscapeProxy> It(World); It; ++It)
	{
		// bEnableNanite is protected: set it through its reflected property, as the details panel does
		if (FBoolProperty* Property = FindFProperty<FBoolProperty>(ALandscapeProxy::StaticClass(), TEXT("bEnableNanite")))
		{
			It->Modify();
			Property->SetPropertyValue_InContainer(*It, true);
			FPropertyChangedEvent Changed(Property);
			It->PostEditChangeProperty(Changed);
		}
	}
	// build through the landscape subsystem like the editor's Build menu: it waits for every async build and pumps the
	// finalize steps itself (calling UpdateNaniteRepresentation per proxy and saving at once hung a commandlet for hours)
	TArray<ALandscapeProxy*> Proxies;
	for (TActorIterator<ALandscapeProxy> It(World); It; ++It)
	{
		Proxies.Add(*It);
	}
	if (ULandscapeSubsystem* Subsystem = World->GetSubsystem<ULandscapeSubsystem>())
	{
		Subsystem->BuildNanite(UE::Landscape::EBuildFlags::ForceRebuild | UE::Landscape::EBuildFlags::WriteFinalLog, Proxies);
		// the grass maps too: they are saved with the landscape and hold the grass of the old ground and old material
		// (the beaches keep their landscape grass off through the material, StrandBoden.py)
		Subsystem->BuildGrassMaps(UE::Landscape::EBuildFlags::ForceRebuild | UE::Landscape::EBuildFlags::WriteFinalLog);
	}
	for (ALandscapeProxy* Proxy : Proxies)
	{
		Proxy->MarkPackageDirty();
		++Count;
	}
#endif
	return Count;
}


int32 UVaelWorldBuilder::InstanceStaticMeshActors(UObject* WorldContext, const TArray<AActor*>& Actors, float ChunkSize, FName KeepTag, const FString& Folder)
{
#if WITH_EDITOR
	UWorld* World = GEngine != nullptr ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	if (World == nullptr || ChunkSize <= 0.0f)
	{
		return 0;
	}

	struct FGroup
	{
		UStaticMeshComponent* Sample = nullptr;
		TArray<FTransform> Transforms;
		TArray<AActor*> Sources;
	};
	// chunk -> key -> group
	TMap<FIntPoint, TMap<FString, FGroup>> Chunks;
	int32 Taken = 0;
	for (AActor* Actor : Actors)
	{
		AStaticMeshActor* MeshActor = Cast<AStaticMeshActor>(Actor);
		if (MeshActor == nullptr || !IsValid(MeshActor) || MeshActor->GetAttachParentActor() != nullptr)
		{
			continue;
		}
		bool bOtherTag = false;
		for (const FName& Each : MeshActor->Tags)
		{
			bOtherTag |= Each != KeepTag;
		}
		TArray<AActor*> Attached;
		MeshActor->GetAttachedActors(Attached);
		TInlineComponentArray<UActorComponent*> Components(MeshActor);
		UStaticMeshComponent* Mesh = MeshActor->GetStaticMeshComponent();
		if (bOtherTag || !Attached.IsEmpty() || Components.Num() != 1 || Mesh == nullptr || Mesh->GetStaticMesh() == nullptr || !Mesh->ComponentTags.IsEmpty()
			|| Mesh->Mobility != EComponentMobility::Static || Mesh->GetNumChildrenComponents() > 0)
		{
			continue;
		}
		FString Key = Mesh->GetStaticMesh()->GetPathName();
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			Key += TEXT("|") + GetPathNameSafe(Mesh->GetMaterial(Slot));
		}
		const FCollisionResponseContainer& Responses = Mesh->GetCollisionResponseToChannels();
		uint32 ResponseHash = 0;
		for (int32 Channel = 0; Channel < 32; ++Channel)
		{
			ResponseHash = HashCombine(ResponseHash, static_cast<uint32>(Responses.GetResponse(static_cast<ECollisionChannel>(Channel))));
		}
		Key += FString::Printf(TEXT("|%s|%d|%d|%u|%d|%d|%d|%.0f|%d|%s"), *Mesh->GetCollisionProfileName().ToString(), static_cast<int32>(Mesh->GetCollisionEnabled()),
			static_cast<int32>(Mesh->GetCollisionObjectType()), ResponseHash, Mesh->CastShadow ? 1 : 0, Mesh->IsVisible() ? 1 : 0, MeshActor->IsHidden() ? 1 : 0,
			Mesh->LDMaxDrawDistance, Mesh->bReceivesDecals ? 1 : 0, *GetPathNameSafe(Mesh->GetOverlayMaterial()));
		const FVector Location = Mesh->GetComponentLocation();
		const FIntPoint Chunk(FMath::FloorToInt32(Location.X / ChunkSize), FMath::FloorToInt32(Location.Y / ChunkSize));
		FGroup& Group = Chunks.FindOrAdd(Chunk).FindOrAdd(Key);
		Group.Sample = Group.Sample != nullptr ? Group.Sample : Mesh;
		Group.Transforms.Add(Mesh->GetComponentTransform());
		Group.Sources.Add(MeshActor);
	}

	TArray<AActor*> Replaced;
	for (TPair<FIntPoint, TMap<FString, FGroup>>& Chunk : Chunks)
	{
		const FVector Origin((Chunk.Key.X + 0.5f) * ChunkSize, (Chunk.Key.Y + 0.5f) * ChunkSize, 0.0f);
		AActor* Cell = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Origin));
		if (Cell == nullptr)
		{
			continue;
		}
		USceneComponent* Root = NewObject<USceneComponent>(Cell, TEXT("Stueck"));
		Root->CreationMethod = EComponentCreationMethod::Instance;
		Root->SetMobility(EComponentMobility::Static);
		Cell->SetRootComponent(Root);
		Cell->AddInstanceComponent(Root);
		Root->RegisterComponent();
		Root->SetWorldLocation(Origin);
		int32 Count = 0;
		for (TPair<FString, FGroup>& Pair : Chunk.Value)
		{
			FGroup& Group = Pair.Value;
			UStaticMeshComponent* Sample = Group.Sample;
			if (Group.Transforms.Num() < 2)
			{
				// one alone stays as it is: an instanced component costs more than a single actor
				continue;
			}
			UInstancedStaticMeshComponent* Instances = NewObject<UInstancedStaticMeshComponent>(Cell,
				MakeUniqueObjectName(Cell, UInstancedStaticMeshComponent::StaticClass(), Sample->GetStaticMesh()->GetFName()));
			Instances->CreationMethod = EComponentCreationMethod::Instance;
			Instances->SetMobility(EComponentMobility::Static);
			Instances->SetStaticMesh(Sample->GetStaticMesh());
			for (int32 Slot = 0; Slot < Sample->GetNumMaterials(); ++Slot)
			{
				Instances->SetMaterial(Slot, Sample->GetMaterial(Slot));
			}
			Instances->SetOverlayMaterial(Sample->GetOverlayMaterial());
			Instances->SetupAttachment(Root);
			Instances->SetCollisionProfileName(Sample->GetCollisionProfileName());
			Instances->SetCollisionEnabled(Sample->GetCollisionEnabled());
			Instances->SetCollisionObjectType(Sample->GetCollisionObjectType());
			Instances->SetCollisionResponseToChannels(Sample->GetCollisionResponseToChannels());
			Instances->BodyInstance.SetUseCCD(false);
			Instances->SetCanEverAffectNavigation(Sample->CanEverAffectNavigation());
			Instances->SetCastShadow(Sample->CastShadow);
			Instances->bReceivesDecals = Sample->bReceivesDecals;
			Instances->SetVisibility(Sample->IsVisible());
			Instances->SetHiddenInGame(Sample->bHiddenInGame || Sample->GetOwner()->IsHidden());
			Instances->LDMaxDrawDistance = Sample->LDMaxDrawDistance;
			if (Sample->LDMaxDrawDistance > 0.0f)
			{
				Instances->SetCullDistances(0, FMath::RoundToInt32(Sample->LDMaxDrawDistance));
			}
			Cell->AddInstanceComponent(Instances);
			Instances->RegisterComponent();
			Instances->AddInstances(Group.Transforms, false, true);
			Replaced.Append(Group.Sources);
			Count += Group.Transforms.Num();
		}
		if (Count == 0)
		{
			World->DestroyActor(Cell);
			continue;
		}
		Cell->Tags.Add(KeepTag);
		Cell->SetFolderPath(FName(*Folder));
		Cell->SetActorLabel(FString::Printf(TEXT("Instanzen_%d_%d"), Chunk.Key.X, Chunk.Key.Y));
		Taken += Count;
	}
	for (AActor* Each : Replaced)
	{
		World->EditorDestroyActor(Each, true);
	}
	UE_LOG(LogVael, Display, TEXT("InstanceStaticMeshActors: %d of %d actors became instances"), Taken, Actors.Num());
	return Taken;
#else
	return 0;
#endif
}
