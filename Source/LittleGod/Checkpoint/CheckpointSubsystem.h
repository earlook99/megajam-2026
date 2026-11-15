// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CheckpointSubsystem.generated.h"

/**
 * Snapshot of a carryable object's state at a checkpoint.
 */
USTRUCT(BlueprintType)
struct LITTLEGOD_API FCheckpointCarryableState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FName ActorName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FName ItemTag = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FTransform WorldTransform = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FName PlacedSlotName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	bool bIsLit = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	bool bIsCarriedByPlayer = false;
};

/**
 * Snapshot of a rollable object's state at a checkpoint.
 */
USTRUCT(BlueprintType)
struct LITTLEGOD_API FCheckpointRollableState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FName ActorName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FName ItemTag = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FTransform WorldTransform = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	float RollingRadius = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	bool bIsFixed = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FName PlacedSlotName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	bool bIsCarriedByPlayer = false;
};

/**
 * Snapshot of a world actor (e.g. NPC character) at a checkpoint.
 */
USTRUCT(BlueprintType)
struct LITTLEGOD_API FCheckpointActorState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FName ActorName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	FTransform WorldTransform = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	bool bHiddenInGame = false;
};

/**
 * Snapshot of player and world state at a checkpoint: level, player transform, story flags, and props/NPCs.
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

	/** Routine clock time captured from URoutineSubsystem::GetClockTime(). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	double SavedRoutineClockTime = 0.0;

	/** Snapshot of carryable props in the level at checkpoint time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	TArray<FCheckpointCarryableState> SavedCarryables;

	/** Snapshot of rollable props in the level at checkpoint time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	TArray<FCheckpointRollableState> SavedRollables;

	/** Snapshot of non-player characters in the level at checkpoint time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Checkpoint")
	TArray<FCheckpointActorState> SavedActors;
};

/**
 * Persistent save game object written to disk whenever a checkpoint is saved.
 */
UCLASS()
class LITTLEGOD_API ULittleGodCheckpointSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TArray<FCheckpointData> Checkpoints;

	UPROPERTY()
	int32 LatestCheckpointIndex = INDEX_NONE;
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
	void ClearAllCheckpoints(bool bDeleteDiskSave = false);

	/** Saves the current checkpoints array and latest index to disk. */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	bool SaveCheckpointsToDisk();

	/** Loads saved checkpoints from disk into memory. */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	bool LoadCheckpointsFromDisk();

	/** Deletes the checkpoint save file from disk without clearing in-memory state unless ClearAllCheckpoints is called. */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	bool DeleteDiskSave();

	/** Returns true if a checkpoint save file exists on disk. */
	UFUNCTION(BlueprintPure, Category = "Checkpoint")
	bool HasDiskSave() const;

	/**
	 * Called by ALittleGodGameMode::InitGame during level load (after old world teardown and before new actors' BeginPlay).
	 * Restores saved story flags and outputs the checkpoint data so the GameMode can set the player spawn transform.
	 */
	bool ConsumePendingRestore(FCheckpointData& OutCheckpointData);

	/**
	 * True from ConsumePendingRestore until the restored world's OnWorldBeginPlay, where ApplyRestoredWorldState
	 * places carryables and rollables back into their saved slots. Slots check this to leave placement to the snapshot.
	 */
	bool HasPendingWorldStateRestore() const { return bHasPendingWorldStateRestore; }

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
	void HandleWorldBeginPlay(UWorld* World);
	void CaptureWorldStateIntoCheckpoint(UWorld* World, FCheckpointData& OutCheckpoint) const;
	void ApplyRestoredWorldState(UWorld* World, const FCheckpointData& Data);

	UPROPERTY()
	TArray<FCheckpointData> Checkpoints;

	int32 LatestCheckpointIndex = INDEX_NONE;
	int32 PendingRestoreIndex = INDEX_NONE;
	bool bPendingRestore = false;

	bool bHasPendingWorldStateRestore = false;
	FCheckpointData PendingWorldStateRestoreData;

	bool bRestoredOverlapGuardActive = false;
	FCheckpointData LastRestoredCheckpoint;

	bool bRestoreInProgress = false;
	float RestoreFadeDuration = 1.0f;

	FDelegateHandle WorldInitializedActorsHandle;
};

