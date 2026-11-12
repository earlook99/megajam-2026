// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SuspicionSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnSuspicionChangedSignature, float, NewSuspicion, float, MaxSuspicion, float, Percent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSuspicionMaxedSignature);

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

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void ApplySuspicionValue(float TargetSuspicion);

	float CurrentSuspicion = 0.0f;
	float MaxSuspicion = 100.0f;
};

