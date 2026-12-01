// Copyright Epic Games, Inc. All Rights Reserved.

#include "Nature/VaelPlantAmbienceComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Magic/VaelLightningBolt.h"
#include "Magic/VaelSpellEffects.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Player/VaelCharacter.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"
#include "StaticMeshResources.h"
#include "World/VaelRegion.h"

namespace
{
	constexpr int32 AmbienceMaxMotes = 24;
	constexpr int32 AmbienceMaxPlaces = 120;
	constexpr int32 AmbienceSampleRate = 22050;

	/** Red-violet of the shadow forms */
	const FLinearColor AmbienceShadowColor(0.9f, 0.05f, 0.18f);

	float SoundSeconds(EVaelPlantSound Sound)
	{
		switch (Sound)
		{
		case EVaelPlantSound::Howl: return 3.2f;
		case EVaelPlantSound::Chime: return 2.4f;
		case EVaelPlantSound::Hum: return 2.6f;
		case EVaelPlantSound::Crackle: return 0.8f;
		default: return 0.0f;
		}
	}

	/** The sounds are made once, as 16 bit mono, and shared by every plant */
	const TArray<uint8>& GetSamples(EVaelPlantSound Sound)
	{
		static TMap<EVaelPlantSound, TArray<uint8>> Made;
		if (const TArray<uint8>* Found = Made.Find(Sound))
		{
			return *Found;
		}

		TArray<uint8>& Bytes = Made.Add(Sound);
		const float Seconds = SoundSeconds(Sound);
		const int32 NumSamples = FMath::RoundToInt(AmbienceSampleRate * Seconds);
		Bytes.SetNumUninitialized(NumSamples * sizeof(int16));
		int16* Samples = reinterpret_cast<int16*>(Bytes.GetData());
		FRandomStream Random(31);
		float Phase = 0.0f;
		float Noise = 0.0f;

		for (int32 Index = 0; Index < NumSamples; ++Index)
		{
			const float Time = static_cast<float>(Index) / AmbienceSampleRate;
			float Value = 0.0f;
			switch (Sound)
			{
			case EVaelPlantSound::Howl:
			{
				// A hollow pipe note that swells and sinks a little in pitch, wrapped in breathy wind
				const float Swell = FMath::Sin(UE_PI * Time / Seconds);
				const float Frequency = 220.0f * (1.0f - 0.06f * Time / Seconds) + 4.0f * FMath::Sin(UE_TWO_PI * 4.5f * Time);
				Phase += UE_TWO_PI * Frequency / AmbienceSampleRate;
				Noise = 0.96f * Noise + 0.04f * Random.FRandRange(-1.0f, 1.0f);
				Value = Swell * Swell * (0.55f * FMath::Sin(Phase) + 0.2f * FMath::Sin(2.0f * Phase) + 0.08f * FMath::Sin(3.0f * Phase) + 2.2f * Noise);
				break;
			}
			case EVaelPlantSound::Chime:
			{
				// Three glassy bells, struck one after another, each ringing out with its inharmonic partials
				for (int32 Bell = 0; Bell < 3; ++Bell)
				{
					const float Start = Bell * 0.35f;
					if (Time < Start)
					{
						continue;
					}
					const float Local = Time - Start;
					const float Base = 1320.0f * (1.0f + 0.19f * Bell);
					const float Decay = FMath::Exp(-Local * 2.6f);
					Value += Decay * (0.5f * FMath::Sin(UE_TWO_PI * Base * Local) + 0.25f * FMath::Sin(UE_TWO_PI * Base * 2.76f * Local) * FMath::Exp(-Local * 5.0f)
						+ 0.12f * FMath::Sin(UE_TWO_PI * Base * 5.4f * Local) * FMath::Exp(-Local * 9.0f)) * FMath::Min(Local / 0.004f, 1.0f);
				}
				Value *= 0.5f;
				break;
			}
			case EVaelPlantSound::Hum:
			{
				// A low voice behind a hand: soft fundamental, the overtones held back, a slow tremble
				const float Envelope = FMath::Min(Time / 0.6f, 1.0f) * FMath::Min((Seconds - Time) / 0.8f, 1.0f);
				Phase += UE_TWO_PI * (98.0f + 2.5f * FMath::Sin(UE_TWO_PI * 0.8f * Time)) / AmbienceSampleRate;
				Value = Envelope * (0.6f * FMath::Sin(Phase) + 0.18f * FMath::Sin(2.0f * Phase) + 0.05f * FMath::Sin(3.0f * Phase)) * (0.8f + 0.2f * FMath::Sin(UE_TWO_PI * 5.0f * Time));
				break;
			}
			case EVaelPlantSound::Crackle:
			{
				// Sharp clicks in bursts, thinning out
				const float Density = 0.02f * FMath::Exp(-Time * 3.0f);
				Noise *= 0.82f;
				if (Random.FRand() < Density)
				{
					Noise = Random.FRandRange(0.5f, 1.0f) * (Random.FRand() < 0.5f ? -1.0f : 1.0f);
				}
				Value = Noise * 0.8f;
				break;
			}
			default:
				break;
			}
			Samples[Index] = static_cast<int16>(FMath::Clamp(Value * 0.5f, -1.0f, 1.0f) * 32767.0f);
		}
		return Bytes;
	}
}

UVaelPlantAmbienceComponent::UVaelPlantAmbienceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UVaelPlantAmbienceComponent::SamplePlaces()
{
	// Corners of the model above the given share of its height: the blossoms, the tips, the caps
	Places.Reset();
	const UStaticMesh* Mesh = Model != nullptr ? Model->GetStaticMesh() : nullptr;
	const FStaticMeshRenderData* RenderData = Mesh != nullptr ? Mesh->GetRenderData() : nullptr;
	if (RenderData == nullptr || RenderData->LODResources.Num() == 0)
	{
		return;
	}
	const FPositionVertexBuffer& Positions = RenderData->LODResources[0].VertexBuffers.PositionVertexBuffer;
	const int32 NumVertices = Positions.GetNumVertices();
	if (NumVertices == 0 || Positions.GetVertexData() == nullptr)
	{
		return;
	}
	const FBox Box = Mesh->GetBoundingBox();
	const float MinZ = Box.Min.Z + (Box.Max.Z - Box.Min.Z) * Ambience.MoteFromHeight;
	FRandomStream Random(GetTypeHash(GetOwner()->GetActorLocation()));
	for (int32 Try = 0; Try < AmbienceMaxPlaces * 30 && Places.Num() < AmbienceMaxPlaces; ++Try)
	{
		const FVector Place(Positions.VertexPosition(Random.RandHelper(NumVertices)));
		if (Place.Z >= MinZ)
		{
			Places.Add(Place);
		}
	}
}

FVector UVaelPlantAmbienceComponent::RandomPlace() const
{
	const FVector Local = Places.IsEmpty() ? FVector(0.0f, 0.0f, 50.0f) : Places[FMath::RandHelper(Places.Num())];
	return Model->GetComponentTransform().TransformPosition(Local);
}

FLinearColor UVaelPlantAmbienceComponent::ShownColor() const
{
	return FLinearColor::LerpUsingHSV(Ambience.MoteColor, AmbienceShadowColor, Shadow);
}

void UVaelPlantAmbienceComponent::Show(UStaticMeshComponent* InModel, const FVaelPlantAmbience& InAmbience, float InShadow)
{
	Model = InModel;
	Ambience = InAmbience;
	Shadow = InShadow;
	if (Model == nullptr || Ambience.IsEmpty())
	{
		Stop();
		return;
	}

	Seed = FMath::FRandRange(0.0f, 100.0f);
	// Every plant its own pitch: smaller ones sound higher
	Pitch = FMath::Clamp(1.0f / FMath::Max(Model->GetRelativeScale3D().Z, 0.5f), 0.7f, 1.4f) * FMath::FRandRange(0.85f, 1.18f);
	SoundCountdown = FMath::FRandRange(0.5f, Ambience.SoundInterval);
	SamplePlaces();

	if (Ambience.Motes != EVaelPlantMotes::None && Ambience.Motes != EVaelPlantMotes::Arcs && MoteShapes == nullptr)
	{
		UMaterialInterface* Core = nullptr;
		UMaterialInterface* Glow = nullptr;
		VaelEffects::LoadLookMaterials(Core, Glow);
		MoteShapes = NewObject<UInstancedStaticMeshComponent>(GetOwner());
		MoteShapes->SetupAttachment(this);
		MoteShapes->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		MoteShapes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MoteShapes->SetCastShadow(false);
		MoteShapes->bReceivesDecals = false;
		MoteShapes->SetCanEverAffectNavigation(false);
		MoteShapes->SetUsingAbsoluteLocation(true);
		MoteShapes->SetUsingAbsoluteRotation(true);
		MoteShapes->SetUsingAbsoluteScale(true);
		MoteShapes->RegisterComponent();
		MoteShapes->SetWorldTransform(FTransform::Identity);
		MoteShapes->SetMaterial(0, Glow);
		MoteMaterial = MoteShapes->CreateDynamicMaterialInstance(0);
		const FTransform Hidden(FQuat::Identity, GetComponentLocation(), FVector::ZeroVector);
		for (int32 Index = 0; Index < AmbienceMaxMotes; ++Index)
		{
			MoteShapes->AddInstance(Hidden, true);
		}
		Flying.Init(FMote(), AmbienceMaxMotes);
	}
	SetShadow(Shadow);
	if (MoteShapes != nullptr)
	{
		MoteShapes->SetVisibility(true);
	}

	if (Ambience.Sound != EVaelPlantSound::None && Attenuation == nullptr)
	{
		Attenuation = NewObject<USoundAttenuation>(this);
		Attenuation->Attenuation.bAttenuate = true;
		Attenuation->Attenuation.AttenuationShapeExtents = FVector(250.0f);
		Attenuation->Attenuation.FalloffDistance = 2200.0f;
	}

	if (Ambience.bFacePlayer && !bFacing)
	{
		bFacing = true;
		RestYaw = Model->GetComponentRotation().Yaw;
	}
	SetComponentTickEnabled(true);
}

void UVaelPlantAmbienceComponent::Stop()
{
	if (MoteShapes != nullptr)
	{
		MoteShapes->SetVisibility(false);
	}
	for (FMote& Mote : Flying)
	{
		Mote.Age = -1.0f;
	}
	Model = nullptr;
	bFacing = false;
	SetComponentTickEnabled(false);
}

void UVaelPlantAmbienceComponent::SetShadow(float InShadow)
{
	Shadow = FMath::Clamp(InShadow, 0.0f, 1.0f);
	if (MoteMaterial != nullptr)
	{
		MoteMaterial->SetVectorParameterValue(VaelEffects::LookColorParameter, ShownColor());
		MoteMaterial->SetScalarParameterValue(VaelEffects::LookGlowParameter, Ambience.MoteGlow);
		MoteMaterial->SetScalarParameterValue(VaelEffects::LookRimParameter, 0.0f);
	}
}

void UVaelPlantAmbienceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (Model == nullptr || !Model->WasRecentlyRendered(0.5f))
	{
		return;
	}

	const AVaelRegion* Region = AVaelRegion::GetRegionAt(GetWorld(), Model->GetComponentLocation());
	const EVaelWeather Weather = Region != nullptr ? Region->GetWeather() : EVaelWeather::Clear;
	const float Storm = Weather == EVaelWeather::Storm || Weather == EVaelWeather::Blizzard ? 1.0f : Weather == EVaelWeather::Wind ? 0.5f : 0.0f;

	if (Ambience.Motes == EVaelPlantMotes::Arcs)
	{
		UpdateArcs(DeltaTime, Storm);
	}
	else if (Ambience.Motes != EVaelPlantMotes::None)
	{
		UpdateMotes(DeltaTime, Storm);
	}
	if (Ambience.Sound != EVaelPlantSound::None)
	{
		UpdateSound(DeltaTime, Storm);
	}
	if (bFacing)
	{
		UpdateFacing(DeltaTime);
	}
}

void UVaelPlantAmbienceComponent::UpdateMotes(float DeltaTime, float Storm)
{
	if (MoteShapes == nullptr || Flying.IsEmpty())
	{
		return;
	}

	const FVector Wind = AVaelRegion::GetWindAt(GetWorld(), Model->GetComponentLocation());
	const float Time = GetWorld()->GetTimeSeconds() + Seed;
	Credit = FMath::Min(Credit + Ambience.MoteRate * DeltaTime * (1.0f + Storm), 3.0f);
	TArray<FTransform> Transforms;
	Transforms.Reserve(Flying.Num());

	for (FMote& Mote : Flying)
	{
		if (Mote.Age < 0.0f && Credit >= 1.0f)
		{
			Credit -= 1.0f;
			Mote.Place = RandomPlace();
			Mote.Age = 0.0f;
			Mote.Size = FMath::FRandRange(0.6f, 1.3f);
			Mote.Spin = FMath::FRandRange(0.0f, UE_TWO_PI);
			switch (Ambience.Motes)
			{
			case EVaelPlantMotes::Sparks:
				Mote.Life = FMath::FRandRange(1.2f, 2.4f);
				Mote.Velocity = FVector(FMath::FRandRange(-12.0f, 12.0f), FMath::FRandRange(-12.0f, 12.0f), FMath::FRandRange(45.0f, 80.0f));
				break;
			case EVaelPlantMotes::Spores:
				Mote.Life = FMath::FRandRange(3.0f, 5.0f);
				Mote.Velocity = FVector(0.0f, 0.0f, FMath::FRandRange(8.0f, 18.0f));
				break;
			case EVaelPlantMotes::Seeds:
				Mote.Life = FMath::FRandRange(3.5f, 6.0f);
				Mote.Velocity = FVector(FMath::FRandRange(-20.0f, 20.0f), FMath::FRandRange(-20.0f, 20.0f), FMath::FRandRange(5.0f, 20.0f));
				break;
			default:
				break;
			}
		}

		if (Mote.Age < 0.0f)
		{
			Transforms.Add(FTransform(FQuat::Identity, Model->GetComponentLocation(), FVector::ZeroVector));
			continue;
		}

		Mote.Age += DeltaTime;
		if (Mote.Age > Mote.Life)
		{
			Mote.Age = -1.0f;
			Transforms.Add(FTransform(FQuat::Identity, Model->GetComponentLocation(), FVector::ZeroVector));
			continue;
		}

		const float Share = Mote.Age / Mote.Life;
		float Scale = Ambience.MoteSize * Mote.Size / 100.0f;
		switch (Ambience.Motes)
		{
		case EVaelPlantMotes::Sparks:
			// Rise, slow down, drift with the wind and flicker out
			Mote.Velocity *= FMath::Pow(0.55f, DeltaTime);
			Mote.Velocity += Wind * 0.05f * DeltaTime + FVector(FMath::FRandRange(-30.0f, 30.0f), FMath::FRandRange(-30.0f, 30.0f), 0.0f) * DeltaTime;
			Scale *= (1.0f - Share) * (0.6f + 0.4f * FMath::Sin(Time * 23.0f + Mote.Spin));
			break;
		case EVaelPlantMotes::Spores:
		{
			// Loose spirals upwards, swelling in and fading out
			const FVector Swirl(FMath::Cos(Time * 1.3f + Mote.Spin), FMath::Sin(Time * 1.3f + Mote.Spin), 0.0f);
			Mote.Place += Swirl * 10.0f * DeltaTime;
			Mote.Velocity += Wind * 0.01f * DeltaTime;
			Scale *= FMath::Sin(UE_PI * Share);
			break;
		}
		case EVaelPlantMotes::Seeds:
			// Carried off by the wind, sinking slowly, a little flutter
			Mote.Velocity = FMath::VInterpTo(Mote.Velocity, Wind * (0.25f + 0.35f * Storm) + FVector(0.0f, 0.0f, -12.0f), DeltaTime, 0.8f);
			Mote.Place += FVector(0.0f, 0.0f, 6.0f * FMath::Sin(Time * 5.0f + Mote.Spin)) * DeltaTime;
			Scale *= FMath::Min(1.0f, (1.0f - Share) * 4.0f);
			break;
		default:
			break;
		}
		Mote.Place += Mote.Velocity * DeltaTime;
		Transforms.Add(FTransform(FQuat::Identity, Mote.Place, FVector(FMath::Max(Scale, 0.0f))));
	}
	MoteShapes->BatchUpdateInstancesTransforms(0, Transforms, true, true, true);
}

void UVaelPlantAmbienceComponent::UpdateArcs(float DeltaTime, float Storm)
{
	// A small bolt between two tips now and then; in a storm much more often
	Credit += Ambience.MoteRate / 10.0f * DeltaTime * (1.0f + 4.0f * Storm);
	if (Credit < 1.0f || Places.Num() < 2)
	{
		return;
	}
	Credit = 0.0f;
	const FVector From = RandomPlace();
	FVector To = RandomPlace();
	for (int32 Try = 0; Try < 6 && FVector::Dist(From, To) < 20.0f; ++Try)
	{
		To = RandomPlace();
	}
	AVaelLightningBolt::Spawn(GetOwner(), From, To, ShownColor() * 2.0f, 0.18f, 0.22f, false, Shadow > 0.5f);
}

void UVaelPlantAmbienceComponent::UpdateSound(float DeltaTime, float Storm)
{
	SoundCountdown -= DeltaTime * (1.0f + Storm);
	if (SoundCountdown > 0.0f)
	{
		return;
	}
	SoundCountdown = Ambience.SoundInterval * FMath::FRandRange(0.7f, 1.4f);
	if (GetNetMode() == NM_DedicatedServer || !FApp::CanEverRenderAudio())
	{
		return;
	}

	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
	Wave->SetSampleRate(AmbienceSampleRate);
	Wave->NumChannels = 1;
	Wave->Duration = SoundSeconds(Ambience.Sound);
	Wave->SoundGroup = SOUNDGROUP_Default;
	Wave->bLooping = false;
	const TArray<uint8>& Samples = GetSamples(Ambience.Sound);
	Wave->QueueAudio(Samples.GetData(), Samples.Num());

	// The shadow forms sound lower and darker
	const float ShownPitch = Pitch * FMath::Lerp(1.0f, 0.75f, Shadow);
	const float Volume = Ambience.SoundVolume * (Ambience.Sound == EVaelPlantSound::Howl || Ambience.Sound == EVaelPlantSound::Crackle ? 0.6f + 0.8f * Storm : 1.0f);
	UGameplayStatics::SpawnSoundAtLocation(this, Wave, RandomPlace(), FRotator::ZeroRotator, Volume, ShownPitch, 0.0f, Attenuation);
}

void UVaelPlantAmbienceComponent::UpdateFacing(float DeltaTime)
{
	// Turns its face (FaceYaw in its own frame) to the closest player within reach, back to rest when nobody is there
	const FVector Here = Model->GetComponentLocation();
	const AVaelCharacter* Closest = nullptr;
	float Best = Ambience.FaceRange;
	for (TActorIterator<AVaelCharacter> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist2D(It->GetActorLocation(), Here);
		if (Distance < Best)
		{
			Best = Distance;
			Closest = *It;
		}
	}
	const float Wanted = Closest != nullptr ? (Closest->GetActorLocation() - Here).Rotation().Yaw - Ambience.FaceYaw : RestYaw;
	FRotator Rotation = Model->GetComponentRotation();
	const float Delta = FMath::FindDeltaAngleDegrees(Rotation.Yaw, Wanted);
	Rotation.Yaw += FMath::Clamp(Delta, -Ambience.FaceTurnSpeed * DeltaTime, Ambience.FaceTurnSpeed * DeltaTime);
	Model->SetWorldRotation(Rotation);
}
