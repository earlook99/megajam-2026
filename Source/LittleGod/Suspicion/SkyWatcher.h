// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Suspicion/SuspicionSubsystem.h"
#include "SkyWatcher.generated.h"

class ADirectionalLight;
class APawn;

UENUM(BlueprintType)
enum class ESkyWatcherDirectionMode : uint8
{
	/** Traces opposite to the DirectionalLight's forward vector so shade matches real-time shadows. */
	FromDirectionalLight,
	/** Traces toward this actor's world location (useful for localized overhead watchers or holes). */
	FromActorLocation
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSkyWatcherExposureChangedSignature, bool, bExposed);

/**
 * Overhead sky watcher (e.g., Sun in Chapter 1, Wind God in Chapter 3) that periodically
 * checks whether the player is exposed or hidden in shade/cover, adjusting USuspicionSubsystem.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API ASkyWatcher : public AActor
{
	GENERATED_BODY()

public:
	ASkyWatcher();

	/** Broadcast whenever the player transitions between exposed and shaded/covered states. */
	UPROPERTY(BlueprintAssignable, Category = "Suspicion|SkyWatcher")
	FOnSkyWatcherExposureChangedSignature OnExposureChanged;

protected:
	/** Determines whether suspicion rises from mere presence in the open (Sun) or only while using minor magic (Wind). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkyWatcher|Detection")
	EWatcherDetectionMode DetectionMode = EWatcherDetectionMode::Presence;

	/** How the trace direction toward the watcher is determined. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkyWatcher|Detection")
	ESkyWatcherDirectionMode DirectionMode = ESkyWatcherDirectionMode::FromDirectionalLight;

	/** Optional DirectionalLight to match shadows with. If unset in FromDirectionalLight mode, the first DirectionalLight in the level is used. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "SkyWatcher|Detection", meta = (EditCondition = "DirectionMode == ESkyWatcherDirectionMode::FromDirectionalLight"))
	TObjectPtr<ADirectionalLight> TargetDirectionalLight;

	/** Interval in seconds between shade/exposure checks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkyWatcher|Detection", meta = (ClampMin = "0.02"))
	float CheckInterval = 0.1f;

	/** Maximum trace distance toward the sky when checking for cover in FromDirectionalLight mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkyWatcher|Detection", meta = (ClampMin = "100.0"))
	float TraceDistance = 20000.0f;

	/** Vertical offset from the player pawn's origin where the shade check trace starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkyWatcher|Detection")
	float SampleVerticalOffset = 20.0f;

	/** Collision channel used for the occlusion line trace. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkyWatcher|Detection")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;

	/** Suspicion added per second while the player is exposed (and meeting DetectionMode requirements). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkyWatcher|Suspicion", meta = (ClampMin = "0.0"))
	float SuspicionIncreaseRate = 10.0f;

	/** Suspicion removed per second while the player is in shade/cover or not triggering detection. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkyWatcher|Suspicion", meta = (ClampMin = "0.0"))
	float SuspicionDecreaseRate = 15.0f;

	/** One-time suspicion added immediately when the player picks up or puts down an object while exposed in MinorMagic mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkyWatcher|Suspicion", meta = (ClampMin = "0.0", EditCondition = "DetectionMode == EWatcherDetectionMode::MinorMagic"))
	float InstantMagicActionSuspicion = 5.0f;

	/** Whether this watcher is currently active and watching (can be toggled for wind gust gates, etc.). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkyWatcher")
	bool bWatcherActive = true;

	/** If true, draws debug line traces in the world (red = exposed, green = in shade). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SkyWatcher|Debug")
	bool bDrawDebugTrace = false;

	/** Current exposure state from the last check. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "SkyWatcher")
	bool bIsPlayerExposed = false;

	/** True when the player is both exposed and actively raising suspicion according to DetectionMode. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "SkyWatcher")
	bool bIsDetectingPlayer = false;

	FTimerHandle WatchTimerHandle;
	FDelegateHandle InstantMagicQueryHandle;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Resolves the DirectionalLight reference if needed. */
	void ResolveDirectionalLight();

	/** Periodic check executed on WatchTimerHandle. */
	void EvaluatePlayerExposure();

	/** Performs the line trace from the player toward the watcher. Returns true if exposed (no occlusion hit). */
	bool TraceExposureForPawn(APawn* PlayerPawn) const;

	/** Updates registration with USuspicionSubsystem as an active detector. */
	void SetDetectingPlayer(bool bNewDetecting);

	/** Callback invoked when the player performs an instant minor magic action (pick up / put down). */
	void HandleInstantMagicSuspicionQuery(APawn* PlayerPawn, float& InOutMaxInstantSuspicion);

	/** Blueprint hook called when exposure state changes. */
	UFUNCTION(BlueprintImplementableEvent, Category = "SkyWatcher|Events", meta = (DisplayName = "On Exposure Changed"))
	void ReceiveOnExposureChanged(bool bExposed);

public:
	/** Enables or disables watching (e.g., when the wind god closes its eyes during a gust). */
	UFUNCTION(BlueprintCallable, Category = "SkyWatcher")
	void SetWatcherActive(bool bNewActive);

	/** Returns true if the watcher is currently active. */
	UFUNCTION(BlueprintPure, Category = "SkyWatcher")
	bool IsWatcherActive() const { return bWatcherActive; }

	/** Changes the watcher detection mode at runtime (Presence vs MinorMagic). */
	UFUNCTION(BlueprintCallable, Category = "SkyWatcher")
	void SetDetectionMode(EWatcherDetectionMode NewMode);

	/** Returns the current watcher detection mode. */
	UFUNCTION(BlueprintPure, Category = "SkyWatcher")
	EWatcherDetectionMode GetDetectionMode() const { return DetectionMode; }

	/** Returns true if the player was exposed during the last evaluation. */
	UFUNCTION(BlueprintPure, Category = "SkyWatcher")
	bool IsPlayerExposed() const { return bIsPlayerExposed; }

	/** Returns true if the player was in shade/cover during the last evaluation. */
	UFUNCTION(BlueprintPure, Category = "SkyWatcher")
	bool IsPlayerInShade() const { return !bIsPlayerExposed; }

	/** Returns true if the player is currently triggering suspicion from this watcher. */
	UFUNCTION(BlueprintPure, Category = "SkyWatcher")
	bool IsDetectingPlayer() const { return bIsDetectingPlayer; }
};

