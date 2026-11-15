#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "StoryStateSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnFlagChanged, FName, Flag, bool, bNewValue);

/** Persistent story flags for the whole game session. */
UCLASS()
class UStoryStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintCallable, Category="Story")
	void SetFlag(FName Flag, bool bValue = true);

	UFUNCTION(BlueprintPure, Category="Story")
	bool HasFlag(FName Flag) const;

	UFUNCTION(BlueprintCallable, Category="Story")
	void ResetAllFlags();

	/** All flags currently set, e.g. to save a checkpoint. Order is unspecified. */
	UFUNCTION(BlueprintPure, Category="Story")
	TArray<FName> GetAllFlags() const;

	/** Replaces every flag with SavedFlags, e.g. to load a checkpoint. Broadcasts OnFlagChanged for each flag that changes, skipping changes a listener has already superseded. */
	UFUNCTION(BlueprintCallable, Category="Story")
	void RestoreFlags(const TArray<FName>& SavedFlags);

	/** Comma-separated flag tokens, AND. "!" prefix negates. Empty = true. */
	UFUNCTION(BlueprintPure, Category="Story")
	bool EvaluateCondition(const FString& Condition) const;

	/** Comma-separated flag tokens. Plain = set true, "!" prefix = set false. */
	UFUNCTION(BlueprintCallable, Category="Story")
	void ApplyEffect(const FString& Effect);

	/** Marks a dialogue row as seen by the player. */
	UFUNCTION(BlueprintCallable, Category="Story")
	void MarkDialogueSeen(FName RowName);

	/** Returns true if the dialogue row has been seen by the player. */
	UFUNCTION(BlueprintPure, Category="Story")
	bool HasSeenDialogue(FName RowName) const;

	UPROPERTY(BlueprintAssignable, Category="Story")
	FOnFlagChanged OnFlagChanged;

private:

	void NotifyFlagChanged(FName Flag, bool bNewValue);

	TSet<FName> Flags;
	TSet<FName> PersistentSeenDialogues;
};
