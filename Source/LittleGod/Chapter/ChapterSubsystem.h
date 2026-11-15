// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ChapterSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnChapterTransitionStartedSignature, FName, TargetLevelName);

/**
 * GameInstance subsystem that manages chapter level ordering and level transitions.
 * Story flags in UStoryStateSubsystem persist across transitions; checkpoints can optionally be cleared.
 */
UCLASS()
class LITTLEGOD_API UChapterSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Transitions to the next chapter level in ChapterLevelNames after the current level. */
	UFUNCTION(BlueprintCallable, Category = "Chapter")
	bool TransitionToNextChapter(bool bClearCheckpoints = true);

	/** Transitions directly to the specified level name. */
	UFUNCTION(BlueprintCallable, Category = "Chapter")
	bool TransitionToLevel(FName LevelName, bool bClearCheckpoints = true);

	/** Transitions to the chapter level at ChapterIndex in ChapterLevelNames. */
	UFUNCTION(BlueprintCallable, Category = "Chapter")
	bool TransitionToChapterByIndex(int32 ChapterIndex, bool bClearCheckpoints = true);

	/** Transitions to TitleLevelName configured in UChapterSettings (if set). */
	UFUNCTION(BlueprintCallable, Category = "Chapter")
	bool TransitionToTitle(bool bClearCheckpoints = false);

	/** Overrides the chapter level list at runtime. */
	UFUNCTION(BlueprintCallable, Category = "Chapter")
	void SetChapterLevelNames(const TArray<FName>& NewChapterLevelNames);

	/** Returns the configured ordered list of chapter level names. */
	UFUNCTION(BlueprintPure, Category = "Chapter")
	const TArray<FName>& GetChapterLevelNames() const { return ChapterLevelNames; }

	/** Returns the index of the current level in ChapterLevelNames, or INDEX_NONE if not found. */
	UFUNCTION(BlueprintPure, Category = "Chapter")
	int32 GetCurrentChapterIndex() const;

	/** Returns true if there is another chapter level after the current one in ChapterLevelNames. */
	UFUNCTION(BlueprintPure, Category = "Chapter")
	bool HasNextChapter() const;

	/** Returns the next chapter's level name, or NAME_None if at the end or not in the list. */
	UFUNCTION(BlueprintPure, Category = "Chapter")
	FName GetNextChapterLevelName() const;

	/** Story flag set when the chapter level LevelName is cleared. */
	UFUNCTION(BlueprintPure, Category = "Chapter")
	static FName GetClearedFlag(FName LevelName);

	/** Starts the game: the story level if StoryLevelName is configured, otherwise the first chapter. */
	UFUNCTION(BlueprintCallable, Category = "Chapter")
	bool StartNewGame();

	/** Marks the current chapter cleared, then goes to the story level, or to the next chapter when no story level is configured. */
	UFUNCTION(BlueprintCallable, Category = "Chapter")
	bool CompleteCurrentChapter();

	/** Called by the story level when its slides are done: goes to the first chapter that is not cleared yet, or to the title when all are. */
	UFUNCTION(BlueprintCallable, Category = "Chapter")
	bool ContinueFromStoryLevel();

	/** Broadcast right before OpenLevel is called for a chapter/level transition. */
	UPROPERTY(BlueprintAssignable, Category = "Chapter")
	FOnChapterTransitionStartedSignature OnChapterTransitionStarted;

	virtual void Deinitialize() override;

	/** Sets the fade-out duration used for level transitions. */
	UFUNCTION(BlueprintCallable, Category = "Chapter")
	void SetTransitionFadeDuration(float NewDuration) { TransitionFadeDuration = FMath::Max(0.0f, NewDuration); }

	/** Returns the fade-out duration used for level transitions. */
	UFUNCTION(BlueprintPure, Category = "Chapter")
	float GetTransitionFadeDuration() const { return TransitionFadeDuration; }

private:
	TArray<FName> ChapterLevelNames;
	bool bTransitionInProgress = false;
	float TransitionFadeDuration = 1.0f;
};

