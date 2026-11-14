#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "StorySequenceActor.h"
#include "StorySequenceSubsystem.generated.h"

class ALevelSequenceActor;
class ULevelSequencePlayer;
class UDialogueSubsystem;
class UStoryCaptionWidget;
class APawn;
class APlayerController;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnStorySequenceEnded);

/**
 * Plays AStorySequenceActor sequences one at a time and freezes gameplay while one runs, like a dialogue does.
 * Requests are queued; a sequence that holds its last frame is released when the next one starts.
 */
UCLASS()
class UStorySequenceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	/** True while a dialogue is active, a story sequence is playing or held on its last frame, or the level is being left. */
	static bool IsStoryTimeFrozen(const UWorld* World);

	/** True while a sequence is playing or held at its last frame. */
	UFUNCTION(BlueprintPure, Category="Story")
	bool IsSequenceActive() const { return ActivePlayer != nullptr; }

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

	TWeakObjectPtr<UDialogueSubsystem> BoundDialogue;
};
