// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LittleGodGameMode.generated.h"

/**
 * GameMode for LittleGod.
 * Manages player spawn points on level transitions and coordinates checkpoint restoration
 * before actor BeginPlay routines execute.
 */
UCLASS(abstract)
class LITTLEGOD_API ALittleGodGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	/** Constructor */
	ALittleGodGameMode();

	//~ Begin AGameModeBase Interface
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void BeginPlay() override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	//~ End AGameModeBase Interface

	/** Sets a custom spawn transform to be used by the GameMode when spawning the player. */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint|Spawn")
	void SetPlayerSpawnTransform(const FTransform& InTransform);

	/** Clears any custom spawn transform so the GameMode falls back to the level's PlayerStart. */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint|Spawn")
	void ClearPlayerSpawnTransform();

	/** Returns true if the GameMode is currently configured to use a custom spawn transform. */
	UFUNCTION(BlueprintPure, Category = "Checkpoint|Spawn")
	bool HasCustomPlayerSpawnTransform() const { return bUseCustomSpawnTransform; }

	/** Returns the player spawn transform managed by the GameMode. */
	UFUNCTION(BlueprintPure, Category = "Checkpoint|Spawn")
	const FTransform& GetPlayerSpawnTransform() const { return PlayerSpawnTransform; }

	/** Restores the game state and reloads the level at the most recently saved checkpoint. */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	bool RestoreToLatestCheckpoint();

	/** Restores the game state and reloads the level at the specified checkpoint index. */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	bool RestoreToCheckpointAtIndex(int32 CheckpointIndex);

	/** Restores the game state and reloads the level at the latest checkpoint matching CheckpointId. */
	UFUNCTION(BlueprintCallable, Category = "Checkpoint")
	bool RestoreToCheckpointById(FName CheckpointId);

protected:
	/** Connected to USuspicionSubsystem::OnSuspicionMaxed to trigger checkpoint restoration. */
	UFUNCTION()
	void HandleSuspicionMaxed();

private:
	/** Transform used to spawn the player when bUseCustomSpawnTransform is true. */
	UPROPERTY(Transient)
	FTransform PlayerSpawnTransform = FTransform::Identity;

	/** Whether RestartPlayer should spawn the player at PlayerSpawnTransform instead of a PlayerStart. */
	bool bUseCustomSpawnTransform = false;
};
