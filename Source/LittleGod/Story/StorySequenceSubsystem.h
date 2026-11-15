#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "StorySequenceActor.h"
#include "StorySequenceSubsystem.generated.h"

class ALevelSequenceActor;
class ULevelSequencePlayer;
class UDialogueSubsystem;
class UChapterSubsystem;
class UStoryCaptionWidget;
class UStorySlideWidget;
class UInputComponent;
class APawn;
class APlayerController;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnStorySequenceEnded);

/**
 * Plays AStorySequenceActor sequences one at a time and freezes gameplay while one runs, like a dialogue does.
 * Actors with Slides play an illustration slide show on screen instead of a level sequence; both kinds share the queue and the end modes.
 * Requests are queued; a sequence that holds its last frame is released when the next one starts.
 */
UCLASS()
class UStorySequenceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	/** True while a dialogue is active, a story sequence is playing or held on its last frame, or the level is being left. */
	static bool IsStoryTimeFrozen(const UWorld* World);

	/** True while a sequence or slide show is playing or held at its last frame. */
	UFUNCTION(BlueprintPure, Category="Story")
	bool IsSequenceActive() const { return HasActive(); }

	/**
	 * True while more story content is still to come: a request is queued or about to be looked at,
	 * or a sequence or slide show is playing. One held on its last frame does not count.
	 */
	bool HasPendingSequences() const;

	/**
	 * Freezes story time and disables the player's input until the level unloads, e.g. once the chapter is cleared.
	 * Queued sequences no longer start, and a sequence that ends does not give input back.
	 */
	void BeginLevelExit();

	UFUNCTION(BlueprintPure, Category="Story")
	bool IsLevelExiting() const { return bLevelExiting; }

	/** Queues Actor to play as soon as no dialogue or sequence is running. Always starts on a later tick. */
	void RequestPlay(AStorySequenceActor* Actor);

	void CancelRequest(AStorySequenceActor* Actor);

	/** Called when Actor leaves play. If it is the active sequence, gameplay is released without applying its flags. */
	void HandleActorEndPlay(AStorySequenceActor* Actor);

	/** Fires when a sequence releases gameplay. Not fired for a sequence that holds its last frame. */
	UPROPERTY(BlueprintAssignable, Category="Story")
	FOnStorySequenceEnded OnSequenceEnded;

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

private:

	struct FHiddenActor
	{
		TWeakObjectPtr<AActor> Actor;
		bool bWasHidden = false;
	};

	UFUNCTION()
	void HandleDialogueEnded();

	UFUNCTION()
	void HandleChapterTransitionStarted(FName TargetLevelName);

	UFUNCTION()
	void HandlePlayerFinished();

	UFUNCTION()
	void HandlePlayerStopped();

	void ScheduleTryStartNext();
	void TryStartNext();
	void Start(AStorySequenceActor* Actor);
	void FinishWithoutPlaying(AStorySequenceActor* Actor);
	void CompleteAsReturned();
	void Release();
	void ReleaseOrphaned();
	void Abandon();
	bool IsWorldTearingDown() const;
	void DisablePlayerInput();

	/** True while a sequence player or a slide widget is the active story content. */
	bool HasActive() const { return ActivePlayer != nullptr || SlideWidget != nullptr; }

	void HideActorsOf(const AStorySequenceActor* Actor);
	void StartSlides(AStorySequenceActor* Actor);
	void HandleSlidesFinished(UStorySlideWidget* Finished);
	void HandleSkipPressed();
	void PushSkipInput(APlayerController* PC);
	void PopSkipInput();

	void StartCaption(const AStorySequenceActor* Actor);
	void ShowCaption();
	void HideCaption();
	void ClearCaption();

	TArray<TWeakObjectPtr<AStorySequenceActor>> Queue;

	UPROPERTY()
	TObjectPtr<AStorySequenceActor> ActiveActor;

	UPROPERTY()
	TObjectPtr<ULevelSequencePlayer> ActivePlayer;

	UPROPERTY()
	TObjectPtr<ALevelSequenceActor> ActiveSequenceActor;

	EStorySequenceEndMode ActiveEndMode = EStorySequenceEndMode::ReturnToGameplay;
	bool bHeld = false;
	bool bTryStartScheduled = false;
	bool bLevelExiting = false;

	/** The pawn whose input this subsystem disabled; only that pawn gets it back. */
	TWeakObjectPtr<APlayerController> WeakPC;
	TWeakObjectPtr<APawn> WeakPawn;
	TArray<FHiddenActor> HiddenActors;

	/** The active sequence's caption; removed when the sequence releases gameplay. */
	UPROPERTY()
	TObjectPtr<UStoryCaptionWidget> CaptionWidget;
	FTimerHandle CaptionShowTimer;
	FTimerHandle CaptionHideTimer;

	/** The active slide show. Removed when it releases gameplay; stays on screen while held. */
	UPROPERTY()
	TObjectPtr<UStorySlideWidget> SlideWidget;

	/** Pushed on the player controller while a slide show can still be skipped. */
	UPROPERTY()
	TObjectPtr<UInputComponent> SkipInput;
	TWeakObjectPtr<APlayerController> SkipInputPC;

	TWeakObjectPtr<UDialogueSubsystem> BoundDialogue;
	TWeakObjectPtr<UChapterSubsystem> BoundChapter;
};
