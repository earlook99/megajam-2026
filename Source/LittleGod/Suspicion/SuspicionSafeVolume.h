// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SuspicionSafeVolume.generated.h"

class UBoxComponent;

/**
 * Trigger volume inside which the player's suspicion will not increase
 * (e.g., indoor safe areas, shaded canopies, or below-deck compartments).
 */
UCLASS(Blueprintable)
class LITTLEGOD_API ASuspicionSafeVolume : public AActor
{
	GENERATED_BODY()

public:
	ASuspicionSafeVolume();

protected:
	/** Box trigger defining the safe zone bounds. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> VolumeBox;

	/** Whether this safe volume is currently active. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspicion|SafeZone")
	bool bVolumeEnabled = true;

	/** If true, suspicion slowly decreases while the player is inside this volume. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspicion|SafeZone")
	bool bDecaySuspicionInside = false;

	/** Suspicion removed per second while the player is inside this volume (when bDecaySuspicionInside is true). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspicion|SafeZone", meta = (ClampMin = "0.0", EditCondition = "bDecaySuspicionInside"))
	float DecayRatePerSecond = 15.0f;

	/** Interval in seconds between suspicion decay ticks while inside this volume. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspicion|SafeZone", meta = (ClampMin = "0.02", EditCondition = "bDecaySuspicionInside"))
	float DecayInterval = 0.1f;

	/** True while the local player pawn is inside this volume. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Suspicion|SafeZone")
	bool bPlayerInside = false;

	FTimerHandle DecayTimerHandle;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION()
	void HandleBoxBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult
	);

	UFUNCTION()
	void HandleBoxEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex
	);

	/** Updates registration with USuspicionSubsystem based on bVolumeEnabled and bPlayerInside. */
	void SyncSafeZoneRegistration();

	/** Periodic decay callback when bDecaySuspicionInside is enabled. */
	void ApplyDecayTick();

	/** Returns true if the given actor is a player-controlled pawn. */
	static bool IsPlayerPawn(const AActor* Actor);

public:
	/** Enables or disables this safe volume at runtime. */
	UFUNCTION(BlueprintCallable, Category = "Suspicion|SafeZone")
	void SetVolumeEnabled(bool bNewEnabled);

	/** Returns true if this safe volume is enabled. */
	UFUNCTION(BlueprintPure, Category = "Suspicion|SafeZone")
	bool IsVolumeEnabled() const { return bVolumeEnabled; }

	/** Returns true if the player pawn is currently inside this volume. */
	UFUNCTION(BlueprintPure, Category = "Suspicion|SafeZone")
	bool IsPlayerInside() const { return bPlayerInside; }
};

