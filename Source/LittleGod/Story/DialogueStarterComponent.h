#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DialogueStarterComponent.generated.h"

class UDataTable;
class UInteractableComponent;
class UStoryStateSubsystem;
class UDialogueSubsystem;
class UStorySequenceSubsystem;
class UAnimMontage;
class UWidgetComponent;
class UUserWidget;

USTRUCT(BlueprintType)
struct FDialogueStartEntry
{
	GENERATED_BODY()

	/** Story-flag condition for this entry. Empty = always matches. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dialogue")
	FString Condition;

	/** Row of DialogueTable to start from when this entry is picked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dialogue")
	FName StartRow;
};

/**
 * Starts a dialogue when the owner's UInteractableComponent is used and/or when AutoStartCondition becomes true.
 * Entries are checked top to bottom and the first whose condition holds is started,
 * so put the empty-condition default entry last.
 */
UCLASS(ClassGroup=(Story), meta=(BlueprintSpawnableComponent))
class UDialogueStarterComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UDialogueStarterComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dialogue", meta=(RequiredAssetDataTags="RowStructure=/Script/LittleGod.DialogueLineRow"))
	TObjectPtr<UDataTable> DialogueTable;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dialogue")
	TArray<FDialogueStartEntry> Entries;

	/**
	 * Starts the matching entry without interaction when this condition becomes true, or if it already holds at level start.
	 * Waits while a dialogue or story sequence is running. Empty = interaction only.
	 * Include a flag that the dialogue's own CSV effect sets, negated (e.g. "Sun_MidPlayed,!Sun_MomGreeted"),
	 * so it does not restart after a checkpoint reload. If a story sequence should play first (e.g. an intro at level start),
	 * include that sequence's PlayedFlag; otherwise whichever starts first wins.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dialogue")
	FString AutoStartCondition;

	/** How fast a Character owner turns to face the player while its dialogue runs, in degrees per second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dialogue", meta=(ClampMin="1.0"))
	float TalkTurnRateDegrees = 360.f;

	/** Whether to show a speech bubble overhead when unread dialogue is available. Defaults to true for Characters/NPCs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	bool bShowSpeechBubble = true;

	/** Maximum distance from the player to show the speech bubble (in cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue", meta=(ClampMin="100.0"))
	float BubbleMaxVisibleDistance = 1400.0f;

	/** If true, checks whether the bubble is blocked by walls/geometry before showing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	bool bCheckBubbleOcclusion = true;

	/** Whether this NPC provides clue dialogue needed to discover the chapter objective. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	bool bClueNPC = false;

	/** Vertical offset from actor origin for the speech bubble widget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	float BubbleVerticalOffset = 110.0f;

	/** Optional custom speech bubble widget class. If unset, uses USpeechBubbleWidget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Dialogue")
	TSubclassOf<UUserWidget> BubbleWidgetClass;

	/** Returns true if this NPC has matching dialogue for current story flags that the player has not seen yet. */
	UFUNCTION(BlueprintPure, Category="Dialogue")
	bool HasUnreadDialogue() const;

	/** Returns the first matching dialogue entry row for current story flags, or NAME_None if none matches. */
	UFUNCTION(BlueprintPure, Category="Dialogue")
	FName GetCurrentMatchingStartRow() const;

	/** Returns true if the player has read at least one dialogue from this clue NPC. */
	UFUNCTION(BlueprintPure, Category="Dialogue")
	bool HasReadClueDialogue() const;

	/** Refreshes speech bubble visibility and appearance. */
	UFUNCTION(BlueprintCallable, Category="Dialogue")
	void UpdateBubbleVisibility();

	/** Sets the maximum distance from the player to show the speech bubble (in cm). */
	UFUNCTION(BlueprintCallable, Category="Dialogue")
	void SetBubbleMaxVisibleDistance(float NewDistance);

	/**
	 * Starts the first matching entry. Returns false if nothing matched or the dialogue could not start.
	 * Called from an OnDialogueEnded listener, the start is queued: true means "queued", and the entry is
	 * picked from the flags at call time.
	 */
	UFUNCTION(BlueprintCallable, Category="Dialogue")
	bool StartMatchingDialogue();

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	UFUNCTION()
	void HandleDialogueStarted();

	/** The owner's dialogue began: keep it animating through the routine freeze, play the talk gesture and turn to the player. */
	void BeginTalking();
	void EndTalking();

	UFUNCTION()
	void HandleInteracted(AActor* Interactor);

	UFUNCTION()
	void HandleFlagChanged(FName Flag, bool bNewValue);

	UFUNCTION()
	void HandleDialogueEnded();

	UFUNCTION()
	void HandleSequenceEnded();

	void ScheduleTryAutoStart();
	void TryAutoStart();
	void CheckBubbleDistanceAndOcclusion();

	FTimerHandle BubbleDistanceTimerHandle;

	TWeakObjectPtr<UInteractableComponent> BoundInteractable;
	TWeakObjectPtr<UStoryStateSubsystem> BoundStory;
	TWeakObjectPtr<UDialogueSubsystem> BoundDialogue;
	TWeakObjectPtr<UStorySequenceSubsystem> BoundSequences;

	FTimerHandle AutoStartTimer;
	bool bAutoConditionHeld = false;
	bool bAutoStartPending = false;

	/** Set before StartDialogue: the next OnDialogueStarted is this component's dialogue (it may start later if queued). */
	bool bTalkPending = false;
	bool bTalking = false;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> TalkMontage;

	UPROPERTY(Transient)
	TObjectPtr<UWidgetComponent> BubbleWidgetComponent;
};
