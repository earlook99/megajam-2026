// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ChapterClearWatcher.generated.h"

class UStoryFlagComponent;
class UUserWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnChapterClearedSignature);

/**
 * Clears the chapter the moment its story-flag condition becomes true: freezes story time and the player's input
 * until the level unloads, then starts the chapter transition.
 * To play a clear sequence first, set the clear condition on an AStorySequenceActor with EndMode HoldLastFrame
 * and use that actor's PlayedFlag as this watcher's condition.
 * Place one per chapter level and set the clear condition on the StoryFlag component's StateCondition.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API AChapterClearWatcher : public AActor
{
	GENERATED_BODY()

public:
	AChapterClearWatcher();

	/** Fires once when the clear condition becomes true, before the chapter transition starts. */
	UPROPERTY(BlueprintAssignable, Category = "Chapter")
	FOnChapterClearedSignature OnChapterCleared;

	UFUNCTION(BlueprintPure, Category = "Chapter")
	bool IsChapterCleared() const { return bCleared; }

	/** Runs the clear flow without checking the condition. Does nothing if the chapter is already cleared. */
	void ForceClear();

protected:
	virtual void PostInitializeComponents() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Holds the clear condition in StateCondition. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Chapter")
	TObjectPtr<UStoryFlagComponent> StoryFlag;

	/** Shown when the chapter is cleared. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chapter")
	TSubclassOf<UUserWidget> ClearWidgetClass;

	/** Delay in seconds before transitioning to the next chapter after showing the clear widget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter", meta = (ClampMin = "0.0"))
	float TransitionDelay = 2.5f;

	/** Optional chapter recovery sound played when the chapter clears. If null, automatically resolves by level name. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chapter|Audio")
	TObjectPtr<USoundBase> RecoverySound;

private:
	void PlayRecoverySound();
	UFUNCTION()
	void HandleStateChanged(bool bActive, bool bInstant);

	void ShowClearWidget();

	bool bCleared = false;
	FTimerHandle TransitionTimerHandle;
};
