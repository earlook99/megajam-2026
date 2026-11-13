// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProgressCheckpoint.generated.h"

class UArrowComponent;
class UCapsuleComponent;
class UStoryFlagComponent;

/**
 * Saves a checkpoint the moment its story-flag condition becomes true, respawning the player at this actor.
 * Place it like a PlayerStart (capsule on the ground, arrow facing the spawn direction) and set the
 * condition on the StoryFlag component's StateCondition.
 * An empty condition makes it the level-start checkpoint: it saves once when the level is entered
 * with no checkpoint for this level yet.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API AProgressCheckpoint : public AActor
{
	GENERATED_BODY()

public:
	AProgressCheckpoint();

	/** Optional identifier for the saved checkpoint. Defaults to the actor's FName when None. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint")
	FName CheckpointId = NAME_None;

protected:
	virtual void PostInitializeComponents() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Shows the player spawn volume in the editor. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Checkpoint")
	TObjectPtr<UCapsuleComponent> SpawnCapsule;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Checkpoint")
	TObjectPtr<UArrowComponent> FacingArrow;

	/** Holds the progress condition in StateCondition. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Checkpoint")
	TObjectPtr<UStoryFlagComponent> StoryFlag;

private:
	UFUNCTION()
	void HandleStateChanged(bool bActive, bool bInstant);

	bool HasCheckpointForCurrentLevel() const;
	void SaveHere();

	bool bSaved = false;
};
