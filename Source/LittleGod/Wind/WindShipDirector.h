// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WindShipDirector.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class ASkyWatcher;
class UCameraShakeBase;
class UMaterialParameterCollection;
class UStoryFlagComponent;

/**
 * Stages of the periodic wind gust cycle.
 */
UENUM(BlueprintType)
enum class EGustPhase : uint8
{
	/** Calm waters, wind god is watching actively. */
	Calm UMETA(DisplayName = "Calm"),
	/** Inhaling/anticipation, wind builds up, warning cues. */
	Inhaling UMETA(DisplayName = "Inhaling"),
	/** Strong gust blowing, violent sea sway, wind god closes eyes (watcher disabled). */
	Blowing UMETA(DisplayName = "Blowing"),
	/** Gust subsides, sea rocking gradually calms down, wind god re-opens eyes. */
	Subside UMETA(DisplayName = "Subside")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnGustPhaseChangedSignature, EGustPhase, NewPhase, EGustPhase, OldPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGustIntensityChangedSignature, float, CurrentIntensity);

/**
 * Clock-based director actor for the Wind Chapter ship sequence.
 * 
 * - Drives the periodic gust cycle (Inhale -> Blow -> Subside -> Calm) synced to the Routine clock.
 * - Handles Wind God eye closing via ASkyWatcher::SetWatcherActive during the Blow phase.
 * - Simulates ship rocking by keeping the ship deck fixed in world space while tilting the
 *   Environment Root (sea plane + sky) and applying camera shake.
 * - Exposes current tilt queries for rolling objects (e.g. corks).
 * - Provides event hooks for artists to attach VFX (rain, spray, lightning, wind streaks) and SFX.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API AWindShipDirector : public AActor
{
	GENERATED_BODY()

public:
	AWindShipDirector();

	virtual void Tick(float DeltaTime) override;

	/** Fired when transitioning between gust phases. Hook for VFX/SFX triggers. */
	UPROPERTY(BlueprintAssignable, Category = "Wind|Ship|Events")
	FOnGustPhaseChangedSignature OnGustPhaseChanged;

	/** Fired every frame with the normalized gust intensity [0.0, 1.0]. */
	UPROPERTY(BlueprintAssignable, Category = "Wind|Ship|Events")
	FOnGustIntensityChangedSignature OnGustIntensityChanged;

	// -------------------------------------------------------------------------
	// Queries (for rolling corks, gameplay, and UI)
	// -------------------------------------------------------------------------

	/**
	 * Returns the perceived tilt rotation of the ship deck (relative to world horizontal).
	 * If the environment tilts +Roll, the perceived ship tilt is -Roll.
	 */
	UFUNCTION(BlueprintPure, Category = "Wind|Ship|Tilt")
	FRotator GetCurrentShipTilt() const;

	/**
	 * Returns the normalized 3D gravity/slope direction vector acting on objects on the deck.
	 * Projected onto the world horizontal plane to provide lateral rolling force direction.
	 */
	UFUNCTION(BlueprintPure, Category = "Wind|Ship|Tilt")
	FVector GetTiltGravityDirection() const;

	/** Returns current roll and pitch angles in degrees as experienced on the ship deck. */
	UFUNCTION(BlueprintPure, Category = "Wind|Ship|Tilt")
	void GetCurrentRollPitch(float& OutRollDegrees, float& OutPitchDegrees) const;

	/** Returns the current gust phase. */
	UFUNCTION(BlueprintPure, Category = "Wind|Ship|Gust")
	EGustPhase GetCurrentGustPhase() const { return CurrentPhase; }

	/** Returns the current gust intensity [0.0, 1.0]. */
	UFUNCTION(BlueprintPure, Category = "Wind|Ship|Gust")
	float GetCurrentGustIntensity() const { return CurrentIntensity; }

	/** Returns how stormy it still is: 1 while stormy, easing to 0 as the storm calms. */
	UFUNCTION(BlueprintPure, Category = "Wind|Ship|Gust")
	float GetStormAlpha() const { return StormAlpha; }

	/** Returns the remaining time in seconds for the current phase. */
	UFUNCTION(BlueprintPure, Category = "Wind|Ship|Gust")
	float GetRemainingPhaseTime() const;

	/** Total cycle duration in seconds. */
	UFUNCTION(BlueprintPure, Category = "Wind|Ship|Gust")
	float GetCycleDuration() const;

	/** Returns the configured duration in seconds of the given phase (0 for an unknown phase). */
	UFUNCTION(BlueprintPure, Category = "Wind|Ship|Gust")
	float GetPhaseDuration(EGustPhase Phase) const;

	/** Returns the movable root that tilts the sea and sky. */
	UFUNCTION(BlueprintPure, Category = "Wind|Ship|Components")
	USceneComponent* GetEnvironmentRoot() const { return EnvironmentRoot; }

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Blueprint hook called when the gust phase changes. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Wind|Ship|Events", meta = (DisplayName = "On Gust Phase Changed"))
	void ReceiveOnGustPhaseChanged(EGustPhase NewPhase, EGustPhase OldPhase);

	// -------------------------------------------------------------------------
	// Components
	// -------------------------------------------------------------------------

	/** Fixed root component of this actor (fixed to deck coordinates). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wind|Ship|Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/**
	 * Movable root for environment elements (sea plane, sky meshes, distant background).
	 * Tilting this component tilts the sea and sky while keeping the player and deck fixed.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wind|Ship|Components")
	TObjectPtr<USceneComponent> EnvironmentRoot;

	/**
	 * Temporary sea plane mesh. Placeholders can be replaced or textured under EnvironmentRoot.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wind|Ship|Components")
	TObjectPtr<UStaticMeshComponent> TempSeaPlane;

	// -------------------------------------------------------------------------
	// Calm (chapter clear)
	// -------------------------------------------------------------------------

	/** Once its StateCondition holds, the gust cycle stops and the storm dies down. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wind|Ship|Calm")
	TObjectPtr<UStoryFlagComponent> CalmFlag;

	/** Seconds the storm takes to die down once CalmFlag holds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Calm", meta = (ClampMin = "0.0"))
	float CalmDownDuration = 12.0f;

	/** Fraction of the calm sway left once the storm is gone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Calm", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CalmedRockingScale = 0.35f;

	// -------------------------------------------------------------------------
	// Gust Cycle Durations (Routine Clock Driven)
	// -------------------------------------------------------------------------

	/** Duration of the calm phase in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Gust Cycle", meta = (ClampMin = "0.5"))
	float CalmDuration = 14.0f;

	/** Duration of the inhale (anticipation) phase in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Gust Cycle", meta = (ClampMin = "0.5"))
	float InhaleDuration = 4.0f;

	/** Duration of the active blowing phase in seconds (Wind God eyes closed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Gust Cycle", meta = (ClampMin = "0.5"))
	float BlowingDuration = 6.0f;

	/** Duration of the subsiding phase in seconds (Wind God eyes open again). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Gust Cycle", meta = (ClampMin = "0.5"))
	float SubsideDuration = 4.0f;

	/** Time offset applied to the routine clock cycle in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Gust Cycle")
	float CycleOffset = 0.0f;

	// -------------------------------------------------------------------------
	// Sky Watcher Integration
	// -------------------------------------------------------------------------

	/** Reference to the Wind God SkyWatcher in the level. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "Wind|Ship|Watcher")
	TObjectPtr<ASkyWatcher> SkyWatcher;

	/** If true, automatically calls SkyWatcher->SetWatcherActive(false) during the Blowing phase. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Watcher")
	bool bAutoToggleWatcher = true;

	// -------------------------------------------------------------------------
	// Sea & Deck Rocking Parameters
	// -------------------------------------------------------------------------

	/** Maximum roll angle in degrees during the calm phase. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Rocking|Calm")
	float CalmRollAngle = 3.0f;

	/** Maximum pitch angle in degrees during the calm phase. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Rocking|Calm")
	float CalmPitchAngle = 1.8f;

	/** Primary roll wave frequency (Hz) during calm phase. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Rocking|Calm")
	float CalmRollSpeed = 0.5f;

	/** Primary pitch wave frequency (Hz) during calm phase. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Rocking|Calm")
	float CalmPitchSpeed = 0.35f;

	/** Maximum roll angle in degrees during peak blow. Added on top of calm sway. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Rocking|Blow")
	float BlowingAdditionalRollAngle = 7.0f;

	/** Maximum pitch angle in degrees during peak blow. Added on top of calm sway. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Rocking|Blow")
	float BlowingAdditionalPitchAngle = 4.5f;

	/** Roll wave frequency (Hz) during blow phase. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Rocking|Blow")
	float BlowingRollSpeed = 1.2f;

	/** Pitch wave frequency (Hz) during blow phase. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Rocking|Blow")
	float BlowingPitchSpeed = 0.85f;

	/**
	 * How much of the swell slope under the ship turns into deck tilt (1 = deck follows the water surface exactly).
	 * The long swells of the sea material drive this, so the rocking stays in step with the visible waves.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Rocking|Swell", meta = (ClampMin = "0.0"))
	float SwellRockingResponse = 0.5f;

	/** Collection the sea material reads its wave clock from. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Rocking|Swell")
	TObjectPtr<UMaterialParameterCollection> SeaParameterCollection;

	/** Scalar parameter in SeaParameterCollection that receives the wave clock in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Rocking|Swell")
	FName SeaTimeParameterName = TEXT("SeaTime");

	// -------------------------------------------------------------------------
	// Camera Shake
	// -------------------------------------------------------------------------

	/** Optional camera shake class to play on the local player camera. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Camera Shake")
	TSubclassOf<UCameraShakeBase> RockingCameraShakeClass;

	/** Base camera shake scale during the calm phase. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Camera Shake", meta = (ClampMin = "0.0"))
	float CalmShakeScale = 0.2f;

	/** Additional camera shake scale during peak blow. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Ship|Camera Shake", meta = (ClampMin = "0.0"))
	float BlowingShakeScale = 1.0f;

private:
	/** Current active phase. */
	UPROPERTY(Transient)
	EGustPhase CurrentPhase = EGustPhase::Calm;

	/** Current normalized intensity [0.0, 1.0]. */
	UPROPERTY(Transient)
	float CurrentIntensity = 0.0f;

	/** Current environment tilt rotation (Roll and Pitch applied to EnvironmentRoot). */
	UPROPERTY(Transient)
	FRotator CurrentEnvironmentRotation = FRotator::ZeroRotator;

	/** Wave clock shared with the sea material. Runs on game time, so the sea keeps moving while the routine clock is frozen. */
	double SeaTime = 0.0;

	/** Swell settings read from TempSeaPlane's material at BeginPlay. Heights stay zero for a sea without swells. */
	float CalmSwellHeight = 0.0f;
	float StormSwellHeight = 0.0f;
	float SeaWaveScale = 1.0f;
	float SeaWaveSpeed = 1.0f;
	float SeaWindAngle = 90.0f;

	/** Resolved time in current cycle. */
	double CurrentCycleTime = 0.0;

	/** 1 while stormy, easing to 0 once the calm has begun. */
	float StormAlpha = 1.0f;

	/** True once CalmFlag held; the gust cycle no longer runs. */
	bool bCalming = false;

	/** Gust intensity when the calm began; the storm fades from here. */
	float CalmStartIntensity = 0.0f;

	UFUNCTION()
	void HandleCalmStateChanged(bool bActive, bool bInstant);

	/** Internal helper to read the current Routine clock time or fallback to game time. */
	double GetCurrentClockTime() const;

	/** Updates the gust phase state machine based on the cycle clock. */
	void UpdateGustPhase(double ClockTime);

	/** Calculates environment tilt and updates EnvironmentRoot rotation. */
	void UpdateEnvironmentRocking(double ClockTime, float DeltaTime);

	/** Reads the swell parameters from the sea material so the rocking matches the rendered waves. */
	void CacheSeaSwellParameters();

	/** Advances the wave clock and writes it to SeaParameterCollection. */
	void UpdateSeaTime(float DeltaTime);

	/** Returns the swell surface slope (dh/dx, dh/dy) at the ship, in EnvironmentRoot space. */
	FVector2D ComputeSwellSlopeAtShip() const;

	/** Manages active camera shake intensity. */
	void UpdateCameraShake(float DeltaTime);

	/** Sets the current phase and fires events/watcher transitions. */
	void TransitionToPhase(EGustPhase NewPhase);
};

