// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CheckpointVolume.generated.h"

class UBoxComponent;
class APawn;

/**
 * Volume actor that saves a checkpoint (player transform and story flags) when overlapped by the player.
 * Multiple CheckpointVolumes can be placed in a level.
 */
UCLASS(Blueprintable, BlueprintType)
class LITTLEGOD_API ACheckpointVolume : public AActor
{
	GENERATED_BODY()

	/** Overlap box volume that detects the player character. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UBoxComponent> BoxComponent;

public:
	ACheckpointVolume();

	/** Returns the effective checkpoint identifier (CheckpointId if set, otherwise actor FName). */
	UFUNCTION(BlueprintPure, Category = "Checkpoint")
	FName GetEffectiveCheckpointId() const;

	/** Returns true if this checkpoint volume has already been triggered. */
	UFUNCTION(BlueprintPure, Category = "Checkpoint")
	bool HasTriggered() const { return bHasTriggered; }

	/** Resets the triggered state so a bTriggerOnce volume can be activated again. */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	void ResetTriggerState() { bHasTriggered = false; }

	/** Returns the collision box component. */
	FORCEINLINE UBoxComponent* GetBoxComponent() const { return BoxComponent; }

protected:
	/** Optional identifier for this checkpoint. Defaults to the actor's FName when None. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FName CheckpointId = NAME_None;

	/**
	 * If true, this volume only saves a checkpoint the first time the player enters it.
	 * If false, it saves/updates the checkpoint every time the player enters the volume.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	bool bTriggerOnce = true;

	/** True once this volume has been triggered by the player. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Checkpoint")
	bool bHasTriggered = false;

	/** Handles player overlap with the checkpoint volume. */
	UFUNCTION()
	void OnBoxBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult
	);

	/** Blueprint hook called after a checkpoint is saved by this volume. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Checkpoint", meta = (DisplayName = "On Checkpoint Triggered"))
	void K2_OnCheckpointTriggered(APawn* PlayerPawn, int32 SavedCheckpointIndex);
};

