// Copyright Epic Games, Inc. All Rights Reserved.

#include "Floromant/VaelFloromantSettings.h"
#include "Engine/SkeletalMesh.h"
#include "Floromant/VaelPlantArmData.h"
#include "Floromant/VaelPlantData.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"

namespace
{
	/** Materials made by Scripts/CreateFloromantKit.py */
	const TCHAR* FloromantMaterials = TEXT("/Game/Vael/Characters/Floromant/Materialien");

	template<typename T>
	TSoftObjectPtr<T> AssetAt(const FString& Folder, const FString& Name)
	{
		return TSoftObjectPtr<T>(FSoftObjectPath(FString::Printf(TEXT("%s/%s.%s"), *Folder, *Name, *Name)));
	}
}

UVaelFloromantSettings::UVaelFloromantSettings()
{
	// Bodies from the creature factory (Tripo, humans pipeline), on the skeleton of the mage
	const FString Bodies = TEXT("/Game/Vael/Characters/Floromant");
	BodyMeshes[0] = AssetAt<USkeletalMesh>(Bodies / TEXT("FloromantMann"), TEXT("SK_FloromantMann_Koerper"));
	BodyMeshes[1] = AssetAt<USkeletalMesh>(Bodies / TEXT("FloromantinFrau"), TEXT("SK_FloromantinFrau_Koerper"));
	HeadMeshes[0] = AssetAt<USkeletalMesh>(Bodies / TEXT("FloromantMann"), TEXT("SK_FloromantMann_Kopf"));
	HeadMeshes[1] = AssetAt<USkeletalMesh>(Bodies / TEXT("FloromantinFrau"), TEXT("SK_FloromantinFrau_Kopf"));
	WingMaterial = AssetAt<UMaterialInterface>(FloromantMaterials, TEXT("MI_Floromant_Fluegel"));
	RootMaterial = AssetAt<UMaterialInterface>(FloromantMaterials, TEXT("MI_Floromant_Wurzel"));
	// The tiling bark of the stylized trees (as on the Wurzelforst wood), for the mangrove roots of her feet
	RootBarkTexture = AssetAt<UTexture>(TEXT("/Game/Megaplant_Library/Tree_Dead_Pine/Textures"), TEXT("T_Tree_Dead_Pine_tiling_C"));
	RootBarkNormal = AssetAt<UTexture>(TEXT("/Game/Stylized_Tree_Pack/Textures/Stylized_Bark_Texture"), TEXT("T_Stylized_Bark_1_NORM"));
	ShadowMaterial = AssetAt<UMaterialInterface>(FloromantMaterials, TEXT("M_Floromant_Schatten"));
	GlassMaterial = AssetAt<UMaterialInterface>(FloromantMaterials, TEXT("M_Floromant_Glaskugel"));

	// The root wood of the plant dragons (Scripts/CreateWurzelholzKit.py)
	const TCHAR* Wood = TEXT("/Game/Vael/Characters/Floromant/Wurzelholz");
	DragonWoodMaterial = AssetAt<UMaterialInterface>(Wood, TEXT("M_Wurzelholz"));
	DragonSkullMesh = AssetAt<UStaticMesh>(Wood, TEXT("SM_Wurzelholz_Schaedel"));
	DragonJawMesh = AssetAt<UStaticMesh>(Wood, TEXT("SM_Wurzelholz_Kiefer"));
	for (const TCHAR* Strand : { TEXT("SM_Wurzelholz_Strang_1"), TEXT("SM_Wurzelholz_Strang_2"), TEXT("SM_Wurzelholz_Strang_3") })
	{
		DragonStrandMeshes.Add(AssetAt<UStaticMesh>(Wood, Strand));
	}
	DragonFibreMesh = AssetAt<UStaticMesh>(Wood, TEXT("SM_Wurzelholz_Faser"));

	// The sealed bark armour of the fire limb (Scripts/CreateGlutrinde.py)
	const TCHAR* Bark = TEXT("/Game/Vael/Characters/Floromant/Glutrinde");
	FlameJetMesh = AssetAt<UStaticMesh>(TEXT("/Game/Vael/Effects/Feuer"), TEXT("SM_Duesenstrahl"));
	FlameJetMaterial = AssetAt<UMaterialInterface>(TEXT("/Game/Vael/Effects/Feuer"), TEXT("M_Vael_Duesenstrahl"));
	BlackJetMaterial = AssetAt<UMaterialInterface>(TEXT("/Game/Vael/Effects/Feuer"), TEXT("M_Vael_Duesenstrahl_Schwarz"));
	DragonFireCardMaterial = AssetAt<UMaterialInterface>(TEXT("/Game/Vael/Effects/Nebel"), TEXT("M_Vael_Drachenfeuerkarte"));
	BlackFireCardMaterial = AssetAt<UMaterialInterface>(TEXT("/Game/Vael/Effects/Nebel"), TEXT("M_Vael_Schwarzfeuerkarte"));
	BarkMeshes[0] = AssetAt<USkeletalMesh>(Bark, TEXT("SK_Glutrinde_Mann"));
	BarkMeshes[1] = AssetAt<USkeletalMesh>(Bark, TEXT("SK_Glutrinde_Frau"));
	BarkPieceMeshes.Add(AssetAt<UStaticMesh>(Bark, TEXT("SM_Glutrinde_Stueck_A")));
	BarkPieceMeshes.Add(AssetAt<UStaticMesh>(Bark, TEXT("SM_Glutrinde_Stueck_B")));

	// A shooter, a healer, a wall and a helper on the belt to start with; every plant with a model can go there
	for (const TCHAR* Id : { TEXT("Glutdistel"), TEXT("Russrose"), TEXT("Schlotwinde"), TEXT("Glimmklee") })
	{
		SeedBelt.Add(AssetAt<UVaelPlantData>(PlantDataFolder, FString(TEXT("DA_Pflanze_")) + Id));
	}

	// The hands start with the Windhalm; DA_Pflanzenarm_<Id> are made by Scripts/CreatePflanzenarmKit.py
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Windhalm")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Glutdistel")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Taublatt")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Glimmklee")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Russrose")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Funkenmohn")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Schlotwinde")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Harzkolben")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Feenragwurz")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Mondtraufe")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Wachbeere")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Schnappwurz")));
	// the ten plants of the Sturmzinnen (night goal 02.12.2026, Scripts/BuildSturmzinnenArme.py)
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Raureifdorn")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Blitzbart")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Kliffsegel")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Glasurbluete")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Orgelrohr")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Buecherschwamm")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Firnlilie")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Firnglut")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Schweigedorn")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Sturmauge")));
	// star and grove, both with a shadow form of their own (Boris 2026-12-13, Scripts/BuildSchattenarme.py)
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Milchstern")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Hainschoessling")));
	// the four that leave something in the world (Boris 2026-12-14, Scripts/BuildWildwuchsArme.py)
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Blasenfarn")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Honigkanne")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Aschblase")));
	HandBelt.Add(AssetAt<UVaelPlantArmData>(TEXT("/Game/Vael/Characters/Floromant/Pflanzenarm"), TEXT("DA_Pflanzenarm_Wetterkerze")));

	// The moss of the Keimpelz from the world, as a pad on the forearm
	KeimpelzPadMesh = AssetAt<UStaticMesh>(TEXT("/Game/Vael/Requisiten/Aschenmark/Keimpelz"), TEXT("SM_Keimpelz"));
}
