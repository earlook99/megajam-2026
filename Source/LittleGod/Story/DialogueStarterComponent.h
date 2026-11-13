#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DialogueStarterComponent.generated.h"

class UDataTable;
class UInteractableComponent;
class UStoryStateSubsystem;
class UDialogueSubsystem;
class UStorySequenceSubsystem;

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

private:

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

	TWeakObjectPtr<UInteractableComponent> BoundInteractable;
	TWeakObjectPtr<UStoryStateSubsystem> BoundStory;
	TWeakObjectPtr<UDialogueSubsystem> BoundDialogue;
	TWeakObjectPtr<UStorySequenceSubsystem> BoundSequences;

	FTimerHandle AutoStartTimer;
	bool bAutoConditionHeld = false;
	bool bAutoStartPending = false;
};
