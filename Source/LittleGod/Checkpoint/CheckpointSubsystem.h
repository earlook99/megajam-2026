// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CheckpointSubsystem.generated.h"

/**
 * Snapshot of player state at a checkpoint: level, player transform, and story flags.
 */
USTRUCT(BlueprintType)
struct LITTLEGOD_API FCheckpointData
{
	GENERATED_BODY()

	/** Optional identifier for the checkpoint volume or source. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FName CheckpointId = NAME_None;

	/** Name of the level where the checkpoint was created. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FName LevelName = NAME_None;

	/** Player transform at the moment the checkpoint was created. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FTransform PlayerTransform = FTransform::Identity;

	/** Story flags captured from UStoryStateSubsystem::GetAllFlags(). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	TArray<FName> SavedFlags;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCheckpointSavedSignature, int32, CheckpointIndex, const FCheckpointData&, CheckpointData);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCheckpointRestoredSignature, int32, CheckpointIndex, const FCheckpointData&, CheckpointData);

/**
 * GameInstance subsystem that stores checkpoints across level loads and coordinates
 * restoring story flags and player spawn transforms when reloading a level.
 */
UCLASS()
class LITTLEGOD_API UCheckpointSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/**
	 * Saves a new checkpoint with the given player transform and current story flags.
	 * Appends to the checkpoint history and updates the latest active checkpoint.
	 * @return Index of the newly saved checkpoint, or INDEX_NONE on failure.
	 */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	int32 SaveCheckpoint(const FTransform& PlayerTransform, FName CheckpointId = NAME_None);

	/**
	 * Saves a new checkpoint using the given actor's transform and current story flags.
	 * @return Index of the newly saved checkpoint, or INDEX_NONE on failure.
	 */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	int32 SaveCheckpointForActor(AActor* PlayerActor, FName CheckpointId = NAME_None);

	/**
	 * Reloads the level and restores the most recently saved/active checkpoint.
	 * Story flags are restored in the new world before any actor's BeginPlay runs.
	 */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	bool RestoreLatestCheckpoint();

	/**
	 * Reloads the level and restores the checkpoint at the specified index in the saved history.
	 * Story flags are restored in the new world before any actor's BeginPlay runs.
	 */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	bool RestoreCheckpointAtIndex(int32 Index);

	/**
	 * Reloads the level and restores the most recent checkpoint matching CheckpointId.
	 * Story flags are restored in the new world before any actor's BeginPlay runs.
	 */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	bool RestoreCheckpointById(FName CheckpointId);

	/** Returns true if at least one checkpoint is saved. */
	UFUNCTION(BlueprintPure, Category = "Checkpoint")
	bool HasSavedCheckpoint() const { return !Checkpoints.IsEmpty(); }

	/** Returns the total number of saved checkpoints in the history array. */
	UFUNCTION(BlueprintPure, Category = "Checkpoint")
	int32 GetCheckpointCount() const { return Checkpoints.Num(); }

	/** Returns the index of the latest/current checkpoint, or INDEX_NONE if none exist. */
	UFUNCTION(BlueprintPure, Category = "Checkpoint")
	int32 GetLatestCheckpointIndex() const { return LatestCheckpointIndex; }

	/** Returns all saved checkpoints in chronological order. */
	UFUNCTION(BlueprintPure, Category = "Checkpoint")
	const TArray<FCheckpointData>& GetAllCheckpoints() const { return Checkpoints; }

	/** Retrieves the checkpoint data at a specific index. */
	UFUNCTION(BlueprintPure, Category = "Checkpoint")
	bool GetCheckpointAtIndex(int32 Index, FCheckpointData& OutCheckpoint) const;

	/** Retrieves the most recently saved/active checkpoint data. */
	UFUNCTION(BlueprintPure, Category = "Checkpoint")
	bool GetLatestCheckpoint(FCheckpointData& OutCheckpoint) const;

	/** Returns true if a checkpoint restoration is queued for the upcoming level load. */
	UFUNCTION(BlueprintPure, Category = "Checkpoint")
	bool IsRestorePending() const { return bPendingRestore; }

	/** Clears all saved checkpoints and resets pending restoration state. */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	void ClearAllCheckpoints();

	/**
	 * Called by ALittleGodGameMode::InitGame during level load (after old world teardown and before new actors' BeginPlay).
	 * Restores saved story flags and outputs the checkpoint data so the GameMode can set the player spawn transform.
	 */
	bool ConsumePendingRestore(FCheckpointData& OutCheckpointData);

	/**
	 * Checks and consumes the initial spawn overlap guard when the player is spawned directly inside
	 * the checkpoint volume that was just restored.
	 */
	bool ConsumeRestoredOverlapGuard(FName CheckpointId, const FVector& PawnLocation, float Tolerance = 100.0f);

	/** Sets the fade-out duration used for checkpoint restoration. */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	void SetRestoreFadeDuration(float NewDuration) { RestoreFadeDuration = FMath::Max(0.0f, NewDuration); }

	/** Returns the fade-out duration used for checkpoint restoration. */
	UFUNCTION(BlueprintPure, Category = "Checkpoint")
	float GetRestoreFadeDuration() const { return RestoreFadeDuration; }

	/** Broadcast when a checkpoint is saved. */
	UPROPERTY(BlueprintAssignable, Category = "Checkpoint")
	FOnCheckpointSavedSignature OnCheckpointSaved;

	/** Broadcast when a checkpoint's flags are restored in the new world. */
	UPROPERTY(BlueprintAssignable, Category = "Checkpoint")
	FOnCheckpointRestoredSignature OnCheckpointRestored;

private:
	void HandleWorldInitializedActors(const UWorld::FActorsInitializedParams& Params);

	UPROPERTY()
	TArray<FCheckpointData> Checkpoints;

	int32 LatestCheckpointIndex = INDEX_NONE;
	int32 PendingRestoreIndex = INDEX_NONE;
	bool bPendingRestore = false;

	bool bRestoredOverlapGuardActive = false;
	FCheckpointData LastRestoredCheckpoint;

	bool bRestoreInProgress = false;
	float RestoreFadeDuration = 1.0f;

	FDelegateHandle WorldInitializedActorsHandle;
};

