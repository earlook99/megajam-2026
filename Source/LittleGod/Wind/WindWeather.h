// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Wind/WindShipDirector.h"
#include "WindWeather.generated.h"

class USceneComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UMaterialInterface;
class UMaterialParameterCollection;
class ADirectionalLight;

/**
 * Storm weather around the wind chapter ship: rain, spray, picture-book wind streaks and lightning.
 *
 * Reads the gust cycle from AWindShipDirector every frame, so the downpour and spray swell with the gust intensity
 * and peak while the wind god's eyes are closed. Small lightning flickers at random during the calm, and one big
 * strike lands just before the blow as a warning.
 *
 * Place it at the centre of the deck at deck height. WindDirection is in this actor's local space.
 * The Niagara systems and the spray material are assigned in BP_WindWeather.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API AWindWeather : public AActor
{
	GENERATED_BODY()

public:
	AWindWeather();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Spawns one lightning bolt in the sky around the ship and starts a flash. Big strikes are closer and brighter. */
	UFUNCTION(BlueprintCallable, Category = "Weather|Lightning")
	void StrikeLightning(bool bBig);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// -------------------------------------------------------------------------
	// Components
	// -------------------------------------------------------------------------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Rain falling from a box RainHeight above the deck (NS_Precipitation; this actor drives its rate, fall direction, fall speed and wind). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|Components")
	TObjectPtr<UNiagaraComponent> RainComponent;

	/** Sea spray thrown over the windward rail (NS_Precipitation driven as spray). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|Components")
	TObjectPtr<UNiagaraComponent> SprayComponent;

	/** Picture-book wind lines crossing the deck (NS_WindStreaks). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|Components")
	TObjectPtr<UNiagaraComponent> StreakComponent;

	// -------------------------------------------------------------------------
	// References
	// -------------------------------------------------------------------------

	/** Gust cycle source. Found in the level at BeginPlay when left empty. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Weather|Refs")
	TObjectPtr<AWindShipDirector> Director;

	/** Light that brightens with each lightning flash. No light flash when empty. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Weather|Refs")
	TObjectPtr<ADirectionalLight> FlashLight;

	// -------------------------------------------------------------------------
	// Audio
	// -------------------------------------------------------------------------

	/** Thunder sound played when lightning strikes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Audio")
	TObjectPtr<USoundBase> ThunderSound;

	/** Sound played when the gust phase enters Inhaling. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Audio")
	TObjectPtr<USoundBase> GustInhaleSound;

	/** Sound played when the gust phase enters Blowing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Audio")
	TObjectPtr<USoundBase> GustBlowSound;

	/** Sound played when the gust phase enters Calm / Subside. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Audio")
	TObjectPtr<USoundBase> GustCalmSound;

	/** Ambience audio component for storm wind and waves. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weather|Audio")
	TObjectPtr<class UAudioComponent> AmbienceAudioComponent;

	/** Loop sound for ambient storm and waves. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Audio")
	TObjectPtr<USoundBase> AmbienceLoopSound;

	// -------------------------------------------------------------------------
	// Wind
	// -------------------------------------------------------------------------

	/** Direction the wind blows across the deck, in this actor's local space. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Wind")
	FVector WindDirection = FVector(1.0f, 0.35f, 0.0f);

	/** Wind speed pushing rain and spray at gust intensity 0 (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Wind", meta = (ClampMin = "0.0"))
	float CalmWindSpeed = 250.0f;

	/** Wind speed pushing rain and spray at gust intensity 1 (cm/s). Streaks always travel at 90% of this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Wind", meta = (ClampMin = "0.0"))
	float StormWindSpeed = 1600.0f;

	// -------------------------------------------------------------------------
	// Rain
	// -------------------------------------------------------------------------

	/** Raindrops per second at gust intensity 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Rain", meta = (ClampMin = "0.0"))
	float CalmRainRate = 2500.0f;

	/** Raindrops per second at gust intensity 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Rain", meta = (ClampMin = "0.0"))
	float StormRainRate = 12000.0f;

	/** Rain opacity at gust intensity 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Rain", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CalmRainOpacity = 0.55f;

	/** Rain opacity at gust intensity 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Rain", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StormRainOpacity = 1.0f;

	/** Height of the rain spawn box above this actor (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Rain")
	float RainHeight = 1500.0f;

	/** Speed raindrops fall along the tilted down axis before the wind is added (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Rain", meta = (ClampMin = "0.0"))
	float RainFallSpeed = 2000.0f;

	// -------------------------------------------------------------------------
	// Spray
	// -------------------------------------------------------------------------

	/** Material for the spray blots (MI_WindSpray). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Spray")
	TObjectPtr<UMaterialInterface> SprayMaterial;

	/** Spray blots per second at gust intensity 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Spray", meta = (ClampMin = "0.0"))
	float SprayMaxRate = 60.0f;

	/** Distance upwind from this actor where spray is thrown up (cm), roughly the windward rail. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Spray")
	float SprayUpwindOffset = 350.0f;

	/** Spray spawn box: depth along the wind, width along the rail, height (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Spray")
	FVector SprayBoxSize = FVector(200.0f, 900.0f, 40.0f);

	/** Spray blot size at spawn (cm). Blots grow by SprayGrowOverLife over their life. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Spray")
	FVector2D SprayBlotSize = FVector2D(70.0f, 70.0f);

	/** Upward speed spray is thrown with before gravity pulls it down (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Spray", meta = (ClampMin = "0.0"))
	float SprayLiftSpeed = 500.0f;

	/** Spray blot lifetime (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Spray", meta = (ClampMin = "0.1"))
	float SprayLifetime = 1.1f;

	/** Size added by the end of a blot's life (0.6 = 1.6 times the spawn size). The mist material draws its own slowing bloom on top. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Spray", meta = (ClampMin = "0.0"))
	float SprayGrowOverLife = 0.6f;

	/** 0 = blots keep full opacity and the mist material dries them away, 1 = blots also fade out evenly over their life. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Spray", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SprayFadeOverLife = 0.0f;

	// -------------------------------------------------------------------------
	// Streaks
	// -------------------------------------------------------------------------

	/** Wind lines per second at gust intensity 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Streaks", meta = (ClampMin = "0.0"))
	float StreakMaxRate = 5.0f;

	/** Gust intensity at which wind lines start to appear. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Streaks", meta = (ClampMin = "0.0", ClampMax = "0.95"))
	float StreakStartIntensity = 0.3f;

	/** Height of the wind line spawn box above this actor (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Streaks")
	float StreakHeight = 250.0f;

	/** How far wind lines lean from the level wind toward the falling rain: 0 = level, 1 = along the raindrops. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Streaks", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StreakRainAlign = 0.5f;

	// -------------------------------------------------------------------------
	// Lightning
	// -------------------------------------------------------------------------

	/** One-shot bolt system (NS_WindLightning). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Lightning")
	TObjectPtr<UNiagaraSystem> LightningSystem;

	/** Collection that receives the normalized flash brightness for the sky material (MPC_Wind). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Lightning")
	TObjectPtr<UMaterialParameterCollection> FlashParameterCollection;

	/** Scalar parameter in FlashParameterCollection: 0 = no flash, 1 = a fresh big strike. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Lightning")
	FName FlashParameterName = TEXT("LightningFlash");

	/** Shortest wait between small strikes during the calm (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Lightning", meta = (ClampMin = "0.5"))
	float SmallStrikeMinInterval = 5.0f;

	/** Longest wait between small strikes during the calm (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Lightning", meta = (ClampMin = "0.5"))
	float SmallStrikeMaxInterval = 12.0f;

	/** How long before the blow starts the big warning strike lands (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Lightning", meta = (ClampMin = "0.0"))
	float BigStrikeLeadTime = 1.0f;

	/** Horizontal distance of a big strike from this actor (cm). Small strikes land 1.6 times farther. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Lightning", meta = (ClampMin = "0.0"))
	float StrikeDistance = 6000.0f;

	/** Small bolt size (cm); big bolts use the system's default size. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Lightning")
	FVector2D SmallBoltSize = FVector2D(500.0f, 3000.0f);

	/** Small bolt opacity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Lightning", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SmallBoltOpacity = 0.6f;

	/** Intensity added to FlashLight by a big strike (lux). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Lightning", meta = (ClampMin = "0.0"))
	float BigFlashLux = 25.0f;

	/** Intensity added to FlashLight by a small strike (lux). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Lightning", meta = (ClampMin = "0.0"))
	float SmallFlashLux = 6.0f;

	/** How fast the flash fades back (FInterpTo speed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather|Lightning", meta = (ClampMin = "0.1"))
	float FlashFadeSpeed = 6.0f;

private:
	/** Unit wind direction in world space. */
	FVector GetWorldWindDirection() const;

	/** Pushes the gust intensity into the rain, spray and streak systems. */
	void UpdatePrecipitation(float GustIntensity);

	/** Schedules strikes from the gust phase and fades the flash. */
	void UpdateLightning(float DeltaSeconds);

	/** Applies FlashLux to the light and the flash parameter. */
	void ApplyFlash();

	void ScheduleNextSmallStrike();

	/** Flash lux currently added on top of FlashLight's intensity, so other systems can change the light underneath it. */
	float AppliedFlashLux = 0.0f;

	/** FlashLight's intensity right after our last write, to notice another system overwriting it. */
	float LastWrittenIntensity = -1.0f;

	/** Intensity currently added to FlashLight by lightning. */
	float FlashLux = 0.0f;

	/** World time of the next small strike. */
	double NextSmallStrikeTime = 0.0;

	/** True once this cycle's warning strike has landed. Cleared when the inhale begins. */
	bool bBigStrikeDone = false;

	/** True once the storm has died down and the particle systems were told to stop. */
	bool bStormEnded = false;

	/** Gust phase seen last frame, to detect the start of the inhale and the return of the calm. */
	EGustPhase LastPhase = EGustPhase::Calm;
};
