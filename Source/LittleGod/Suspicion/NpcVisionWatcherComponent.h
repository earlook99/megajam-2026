// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Suspicion/SuspicionSubsystem.h"
#include "NpcVisionWatcherComponent.generated.h"

class APawn;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnNpcVisionStateChangedSignature, bool, bNewState);

/**
 * Vision-based watcher component for NPCs (e.g., children in the Snow Chapter).
 * Periodically checks whether the player is within view distance, within field-of-view cone,
 * and unoccluded by obstacles, raising suspicion when detection conditions are met.
 */
UCLASS(ClassGroup=(Suspicion), meta=(BlueprintSpawnableComponent))
class LITTLEGOD_API UNpcVisionWatcherComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNpcVisionWatcherComponent();

	/** Broadcast when the player enters or leaves this NPC's clear line of sight. */
	UPROPERTY(BlueprintAssignable, Category = "Suspicion|VisionWatcher")
	FOnNpcVisionStateChangedSignature OnPlayerSightChanged;

	/** Broadcast when the player starts or stops actively triggering suspicion from this NPC. */
	UPROPERTY(BlueprintAssignable, Category = "Suspicion|VisionWatcher")
	FOnNpcVisionStateChangedSignature OnPlayerDetectedChanged;

protected:
	/** Whether this NPC vision watcher is currently active. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VisionWatcher")
	bool bWatcherActive = true;

	/** Determines whether suspicion rises whenever the player is seen or only while using minor magic. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VisionWatcher|Detection")
	EWatcherDetectionMode DetectionMode = EWatcherDetectionMode::MinorMagic;

	/** Maximum sight distance in centimeters. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VisionWatcher|Detection", meta = (ClampMin = "50.0"))
	float VisionDistance = 1200.0f;

	/** Half-angle of the NPC's field-of-view cone in degrees (e.g. 45 = 90 degree total FOV cone). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VisionWatcher|Detection", meta = (ClampMin = "1.0", ClampMax = "180.0"))
	float VisionHalfAngleDegrees = 45.0f;

	/** Socket on the owner NPC's character mesh where the sight line trace starts. Falls back to EyeHeightOffset when the mesh lacks it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VisionWatcher|Detection")
	FName EyeSocketName = TEXT("Eye");

	/** Vertical offset from the owner NPC's origin where the sight line trace starts, used without EyeSocketName. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VisionWatcher|Detection")
	float EyeHeightOffset = 50.0f;

	/** Socket on the player's character mesh where the sight line trace aims. Falls back to TargetHeightOffset when the mesh lacks it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VisionWatcher|Detection")
	FName TargetSocketName = TEXT("Eye");

	/** Vertical offset from the player pawn's origin where the sight line trace aims, used without TargetSocketName. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VisionWatcher|Detection")
	float TargetHeightOffset = 20.0f;

	/** Collision channel used for the line-of-sight occlusion trace. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VisionWatcher|Detection")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;

	/** Interval in seconds between vision evaluations. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VisionWatcher|Detection", meta = (ClampMin = "0.02"))
	float CheckInterval = 0.1f;

	/** Suspicion added per second while the player is detected by this NPC. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VisionWatcher|Suspicion", meta = (ClampMin = "0.0"))
	float SuspicionIncreaseRate = 20.0f;

	/** Suspicion removed per second when no watcher is detecting the player. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VisionWatcher|Suspicion", meta = (ClampMin = "0.0"))
	float SuspicionDecreaseRate = 15.0f;

	/** One-time suspicion added immediately when the player picks up or puts down an object while in this NPC's sight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VisionWatcher|Suspicion", meta = (ClampMin = "0.0", EditCondition = "DetectionMode == EWatcherDetectionMode::MinorMagic"))
	float InstantMagicActionSuspicion = 5.0f;

	/** If true, draws debug vision cone and line-of-sight traces in the world. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "VisionWatcher|Debug")
	bool bDrawDebugVision = false;

	/** True when the player is within distance, FOV cone, and unoccluded line of sight. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "VisionWatcher")
	bool bIsPlayerInSight = false;

	/** True when the player is in sight and actively raising suspicion according to DetectionMode. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "VisionWatcher")
	bool bIsDetectingPlayer = false;

	FTimerHandle VisionTimerHandle;
	FDelegateHandle InstantMagicQueryHandle;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Periodic check executed on VisionTimerHandle. */
	void EvaluateVision();

	/** Checks distance, field-of-view angle, and line-of-sight occlusion to the given player pawn. */
	bool CheckPlayerInSight(APawn* PlayerPawn) const;

	/** Updates registration with USuspicionSubsystem and broadcasts OnPlayerDetectedChanged when changed. */
	void SetDetectingPlayer(bool bNewDetecting);

	/** Updates bIsPlayerInSight and broadcasts OnPlayerSightChanged when changed. */
	void SetPlayerInSight(bool bNewInSight);

	/** Callback invoked when the player performs an instant minor magic action (pick up / put down). */
	void HandleInstantMagicSuspicionQuery(APawn* PlayerPawn, float& InOutMaxInstantSuspicion);

public:
	/** Enables or disables this NPC vision watcher at runtime. */
	UFUNCTION(BlueprintCallable, Category = "VisionWatcher")
	void SetWatcherActive(bool bNewActive);

	/** Returns true if this NPC vision watcher is currently active. */
	UFUNCTION(BlueprintPure, Category = "VisionWatcher")
	bool IsWatcherActive() const { return bWatcherActive; }

	/** Changes the watcher detection mode at runtime (Presence vs MinorMagic). */
	UFUNCTION(BlueprintCallable, Category = "VisionWatcher")
	void SetDetectionMode(EWatcherDetectionMode NewMode);

	/** Returns the current watcher detection mode. */
	UFUNCTION(BlueprintPure, Category = "VisionWatcher")
	EWatcherDetectionMode GetDetectionMode() const { return DetectionMode; }

	/** Returns true if the player was in clear line of sight during the last evaluation. */
	UFUNCTION(BlueprintPure, Category = "VisionWatcher")
	bool IsPlayerInSight() const { return bIsPlayerInSight; }

	/** Returns true if the player is currently triggering suspicion from this NPC. */
	UFUNCTION(BlueprintPure, Category = "VisionWatcher")
	bool IsDetectingPlayer() const { return bIsDetectingPlayer; }
};

