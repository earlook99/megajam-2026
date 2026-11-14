// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SuspicionSubsystem.generated.h"

class APawn;
class UAudioComponent;

/** Determines how a watcher evaluates whether an exposed/visible player raises suspicion. */
UENUM(BlueprintType)
enum class EWatcherDetectionMode : uint8
{
	/** Suspicion increases whenever the player is exposed or in sight (e.g., Sun in Chapter 1). */
	Presence UMETA(DisplayName = "Presence"),
	/** Suspicion increases only when the player is exposed or in sight AND using minor magic (e.g., Snow NPCs in Chapter 2, Wind in Chapter 3). */
	MinorMagic UMETA(DisplayName = "Minor Magic")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnSuspicionChangedSignature, float, NewSuspicion, float, MaxSuspicion, float, Percent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSuspicionMaxedSignature);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnQueryInstantMagicSuspicionSignature, APawn* /*PlayerPawn*/, float& /*InOutMaxInstantSuspicion*/);

/**
 * World subsystem that tracks the player's suspicion level (0 .. MaxSuspicion).
 */
UCLASS()
class LITTLEGOD_API USuspicionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Adds Amount to the current suspicion level, clamping between 0 and MaxSuspicion. */
	UFUNCTION(BlueprintCallable, Category = "Suspicion")
	void AddSuspicion(float Amount);

	/** Sets the current suspicion level directly, clamping between 0 and MaxSuspicion. */
	UFUNCTION(BlueprintCallable, Category = "Suspicion")
	void SetSuspicion(float NewSuspicion);

	/** Resets the current suspicion level back to 0. */
	UFUNCTION(BlueprintCallable, Category = "Suspicion")
	void ResetSuspicion();

	/** Returns the current suspicion value. */
	UFUNCTION(BlueprintPure, Category = "Suspicion")
	float GetCurrentSuspicion() const { return CurrentSuspicion; }

	/** Returns the maximum suspicion value. */
	UFUNCTION(BlueprintPure, Category = "Suspicion")
	float GetMaxSuspicion() const { return MaxSuspicion; }

	/** Returns the normalized suspicion level in [0, 1]. */
	UFUNCTION(BlueprintPure, Category = "Suspicion")
	float GetSuspicionPercent() const;

	/** Returns true when suspicion has reached MaxSuspicion. */
	UFUNCTION(BlueprintPure, Category = "Suspicion")
	bool IsMaxSuspicion() const;

	/** Broadcast whenever CurrentSuspicion changes. */
	UPROPERTY(BlueprintAssignable, Category = "Suspicion")
	FOnSuspicionChangedSignature OnSuspicionChanged;

	/** Broadcast when suspicion reaches MaxSuspicion. */
	UPROPERTY(BlueprintAssignable, Category = "Suspicion")
	FOnSuspicionMaxedSignature OnSuspicionMaxed;

	/** Manually pauses or resumes suspicion changes via AddSuspicion. */
	UFUNCTION(BlueprintCallable, Category = "Suspicion")
	void SetSuspicionPaused(bool bNewPaused);

	/** Returns true if suspicion is currently paused (manually or because a dialogue or story sequence is active). */
	UFUNCTION(BlueprintPure, Category = "Suspicion")
	bool IsSuspicionPaused() const;

	/** Registers a safe-zone source (e.g., ASuspicionSafeVolume) that prevents suspicion from increasing. */
	UFUNCTION(BlueprintCallable, Category = "Suspicion")
	void RegisterSafeZoneSource(const UObject* Source);

	/** Unregisters a previously registered safe-zone source. */
	UFUNCTION(BlueprintCallable, Category = "Suspicion")
	void UnregisterSafeZoneSource(const UObject* Source);

	/** Returns true if the player is currently inside at least one active safe-zone source. */
	UFUNCTION(BlueprintPure, Category = "Suspicion")
	bool IsInSafeZone() const;

	/** Registers a watcher that is actively detecting the player and increasing suspicion. */
	void RegisterActiveDetector(const UObject* Detector);

	/** Unregisters a watcher when it stops detecting the player. */
	void UnregisterActiveDetector(const UObject* Detector);

	/** Returns true if at least one watcher is currently detecting the player and raising suspicion. */
	UFUNCTION(BlueprintPure, Category = "Suspicion")
	bool IsBeingDetected() const;

	/**
	 * Applies suspicion decay at DecayRatePerSecond when no watcher is actively detecting the player.
	 * Deduplicates across multiple watchers so having N non-detecting NPCs does not multiply decay by N.
	 */
	void RequestSuspicionDecay(float DecayRatePerSecond, float IntervalHint);

	/** Called when the player performs an instant minor magic action (pick up / put down) to apply a one-time suspicion penalty if watched. */
	void NotifyMinorMagicInstantAction(AActor* Performer);

	/** Native delegate queried when the player performs an instant minor magic action. */
	FOnQueryInstantMagicSuspicionSignature OnQueryInstantMagicSuspicion;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;

private:
	void ApplySuspicionValue(float TargetSuspicion);
	void UpdateSuspicionLoopAudio();

	float CurrentSuspicion = 0.0f;
	float MaxSuspicion = 100.0f;
	bool bManuallyPaused = false;
	double LastDecayWorldTime = -1.0;
	TSet<TWeakObjectPtr<const UObject>> SafeZoneSources;
	TSet<TWeakObjectPtr<const UObject>> ActiveDetectors;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> SuspicionLoopComponent = nullptr;
};

