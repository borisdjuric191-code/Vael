// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/VaelWeatherTypes.h"
#include "VaelRegion.generated.h"

class UBoxComponent;
class UMaterialParameterCollection;

/**
 *  A region of the world with its own corruption and weather, like the Aschenmark.
 *  Place it in a level and size its box; a level without regions gets one covering everything when the game starts.
 *  Corruption grows with Mark cast inside the region and makes the weather wilder and the creatures stronger;
 *  killing marked creatures cleanses it.
 *  Early regions of the campaign keep the weather calm: a calm start, few available weathers, long weather windows.
 */
UCLASS()
class AVaelRegion : public AActor
{
	GENERATED_BODY()

private:

	/** Area of the region, unless it covers the whole level */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UBoxComponent> Bounds;

protected:

	/** Name shown to the players */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region")
	FText RegionName;

	/** True if the region is everywhere no other region is */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region")
	bool bCoversWholeLevel = false;

	/** Corruption at the start, 0 to 100. Negative: the default of the project settings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region", meta = (ClampMin = -1, ClampMax = 100))
	float StartCorruption = -1.0f;

	/** Markkristalle a Mark source of this region asks as offering before its guardian rises */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region", meta = (ClampMin = 0))
	int32 OfferingCrystals = 5;

	/** Weather at the start */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather")
	EVaelWeather StartWeather = EVaelWeather::Clear;

	/** False keeps the start weather forever */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather")
	bool bChangingWeather = true;

	/** Weathers that can come in this region. Early regions of the campaign offer few, later ones more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather")
	TArray<EVaelWeather> AvailableWeathers;

	/** True: the sky stays clear for a while at the start (time in the project settings) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather")
	bool bCalmStart = true;

	/** Weather windows last this many times as long as in the project settings; above 1 for calmer regions */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather", meta = (ClampMin = 0.1))
	float WeatherDurationScale = 1.0f;

	/** Where regions overlap, the one with the higher priority counts (the Hörner inside the Sturmzinnen) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region")
	int32 Priority = 0;

	/** A part of a larger region: reads and changes that region's corruption instead of its own */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Region")
	TObjectPtr<AVaelRegion> CorruptionFrom;

	/** Own weights of the weathers in a pure and in a fully corrupted region; empty: those of the project settings.
	 *  Sturmzinnen (Boris 2026-11-13): calm when pure, storm, snow and blizzard the more corrupted */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather")
	TMap<EVaelWeather, float> WeatherWeightsPure;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather")
	TMap<EVaelWeather, float> WeatherWeightsCorrupted;

	/** Collection whose scalar "SchneeAbsenkung" (metres) this region drives: the snow line of its ground sinks with
	 *  corruption, snow and blizzard (M_SZ_Boden) */
	UPROPERTY(EditAnywhere, Category="Weather")
	TSoftObjectPtr<UMaterialParameterCollection> SnowLineCollection;

	/** Polarlicht in klaren Nächten über dieser Region (Sturmzinnen, Boris 04.12.2026) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather")
	bool bNordlicht = false;

	/** Im Gewitter schlagen zusätzlich Blitze in hohe Punkte ein (Actors mit dem Tag VaelBlitzziel: Gipfel, Felsnadeln, Türme), nur zum Ansehen */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather")
	bool bBlitzeInSpitzen = false;

public:

	/** Constructor */
	AVaelRegion();

	/** Initialization */
	virtual void BeginPlay() override;

	/** Update */
	virtual void Tick(float DeltaSeconds) override;

	/** Returns the region at a location: a placed region containing it, else the one covering the whole level, created if missing */
	static AVaelRegion* GetRegionAt(UWorld* World, const FVector& Location);

	/** The region a player's pawn stands in, worked out once per frame for all regions (co-op: every region asked this
	 *  for every player every frame) */
	static AVaelRegion* GetRegionOfPawn(UWorld* World, const APawn* Pawn);

	/** The land a location belongs to: the name of the region there, or of the larger region a part belongs to (the
	 *  Hörner are Sturmzinnen); "Aschenmark", "Wurzelforst", ... Empty without regions */
	static FString GetLandAt(UWorld* World, const FVector& Location);

	/** True if the location lies in the region's box (or anywhere, for one covering the whole level) */
	bool Contains(const FVector& Location) const;

	/** True if this region is the one that counts at the location: its weather falls there and its rules apply */
	bool Governs(const FVector& Location) const;

	/** Corruption from 0 (pure) to 100 (fully corrupted) */
	UFUNCTION(BlueprintPure, Category="Region")
	float GetCorruption() const { return CorruptionFrom != nullptr ? CorruptionFrom->GetCorruption() : Corruption; }

	/** How hard it snows: 0 none, 1 snow, 2.6 blizzard; rises and dies down over a few seconds */
	float GetSnowStrength() const { return SnowStrength; }

	/** Snow or blizzard */
	static bool IsColdWeather(EVaelWeather InWeather) { return InWeather == EVaelWeather::Snow || InWeather == EVaelWeather::Blizzard; }

	/** Corruption that can no longer be cleansed */
	float GetScarredCorruption() const { return ScarredCorruption; }

	/** Sets corruption and scars as a save game had them */
	void RestoreCorruption(float InCorruption, float InScarredCorruption);

	/** Markkristalle a Mark source of this region asks as offering */
	int32 GetOfferingCrystals() const { return OfferingCrystals; }

	/** Changes the corruption, kept between 0 and 100 */
	UFUNCTION(BlueprintCallable, Category="Region")
	void AddCorruption(float Amount);

	UFUNCTION(BlueprintCallable, Category="Region")
	void SetCorruption(float NewCorruption);

	/** Raises the corruption for good: cleansing never brings it below the scars, like those the Offene Wunde leaves */
	UFUNCTION(BlueprintCallable, Category="Region")
	void AddScar(float Amount);

	UFUNCTION(BlueprintPure, Category="Region")
	EVaelWeather GetWeather() const { return Weather; }

	/** The weather that comes when the current window ends; decided in advance, so nature can announce it */
	EVaelWeather GetComingWeather() const;

	/** Seconds until the weather changes, a very long time if it never does */
	float GetWeatherTimeLeft() const { return bChangingWeather ? WeatherTimeLeft : UE_BIG_NUMBER; }

	/** Changes the weather right away and tells the players */
	UFUNCTION(BlueprintCallable, Category="Weather")
	void SetWeather(EVaelWeather NewWeather);

	UFUNCTION(BlueprintPure, Category="Region")
	FText GetRegionName() const { return RegionName; }

	/** Ground the region covers in square meters, 0 if it covers the whole level */
	float GetArea() const;

	/** Name of a weather shown to the players */
	static FText GetWeatherName(EVaelWeather InWeather);

	/** The wind blowing in the region right now in cm/s, flat and gusting; zero unless the weather is wind or storm */
	FVector GetWind() const { return WindDirection * WindStrength * WindGust; }

	/** Direction the wind blows towards, flat; kept for the whole weather window */
	FVector GetWindDirection() const { return WindDirection; }

	/** The wind at a location in cm/s, zero where it doesn't blow */
	static FVector GetWindAt(UWorld* World, const FVector& Location);

	/** How hard it rains: 0 dry, 1 ash rain, more in a storm; rises and dies down over a few seconds */
	float GetRainStrength() const { return RainStrength; }

	/** Real time of the last lightning strike, for the flash on screen */
	double GetLastLightningTime() const { return LastLightningTime; }

	/** Remembers a strike for the flash on screen */
	void NotifyLightning() { LastLightningTime = FPlatformTime::Seconds(); }

private:

	/** Picks the next weather, wilder the more corrupted the region is */
	EVaelWeather PickNextWeather() const;

	/** Keeps players and creatures in the region wet */
	void TickRain(float DeltaSeconds);

	/** Lets rain water gather into puddles around the players in the region */
	void TickRainPuddles(float DeltaSeconds);

	/** Dries everybody in the region */
	void TickDrought(float DeltaSeconds);

	/** Tells the players about a new weather, at length the first time they see it */
	void AnnounceWeather();

	/** Seconds the next weather window lasts */
	float PickWeatherDuration() const;

	/** Lets lightning fall near the players in the region */
	void TickStorm(float DeltaSeconds);

	/** Lets the wind rise or die down with the weather and gust; shows it while it blows */
	void TickWind(float DeltaSeconds);

	/** Direction of the wind, its speed without gusts in cm/s (rising and dying down) and the gust share on top */
	FVector WindDirection = FVector::ForwardVector;
	float WindStrength = 0.0f;
	float WindGust = 1.0f;

	/** Look of the wind around the players, while it blows */
	UPROPERTY(Transient)
	TObjectPtr<class AVaelWeatherWind> WindLook;

	/** How hard it rains, and the look of the rain around the players while it does */
	float SnowStrength = 0.0f;
	float SnowLineDrop = 0.0f;

	/** The look of snow and blizzard around the players */
	UPROPERTY(Transient)
	TObjectPtr<class AVaelWeatherSnow> SnowLook;

	/** Snow strength, its look and the snow line */
	void TickSnow(float DeltaSeconds);

	/** Polarlicht setzen oder ausblenden */
	void TickNordlicht(float DeltaSeconds);

	/** Blitze in Gipfel und Türme rund um die Spieler */
	void TickPeakLightning(float DeltaSeconds);

	UPROPERTY(Transient)
	TObjectPtr<class AVaelNordlicht> NordlichtLook;

	TArray<TWeakObjectPtr<AActor>> PeakTargets;
	float PeakTargetsRefresh = 0.0f;
	float PeakLightningCooldown = 2.0f;

	float RainStrength = 0.0f;

	UPROPERTY(Transient)
	TObjectPtr<class AVaelWeatherRain> RainLook;

	/** Die Waage on the land: a post process that turns grass and ground towards ash and violet in the shadow and warm in
	 *  the light, and the fog of the level tinted with it (M_PP_Verderbnis, Scripts/CreateBalanceAssets.py) */
	UPROPERTY(Transient)
	TObjectPtr<class UPostProcessComponent> BalanceLook;

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> BalanceLookMaterial;

	UPROPERTY(Transient)
	TObjectPtr<class AExponentialHeightFog> BalanceFog;

	FLinearColor FogBaseColor = FLinearColor::Black;
	float FogBaseDensity = 0.0f;
	float ShownBalance = -1.0f;

	/** Moves the look of the land towards the corruption of the region */
	void UpdateBalanceLook(float DeltaSeconds);

	/** True if at least one player stands in the region */
	bool HasPlayerInside() const;

	/** Corruption that can't be cleansed any more */
	float ScarredCorruption = 0.0f;

	float Corruption = 0.0f;
	EVaelWeather Weather = EVaelWeather::Clear;

	/** Seconds until the weather changes */
	float WeatherTimeLeft = 0.0f;

	/** The weather after the current window, picked the first time someone asks */
	mutable TOptional<EVaelWeather> ComingWeather;

	/** Seconds until the next lightning strike */
	float LightningCooldown = 0.0f;

	/** Seconds until wetness is refreshed or dried again */
	float WetnessRefreshTime = 0.0f;

	/** Seconds until rain water gathers again */
	float RainPuddleTime = 0.0f;

	/** Real time of the last lightning strike */
	double LastLightningTime = -100.0;
};
