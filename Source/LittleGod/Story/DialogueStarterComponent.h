#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DialogueStarterComponent.generated.h"

class UDataTable;
class UInteractableComponent;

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
 * Starts a dialogue when the owner's UInteractableComponent is used.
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

	TWeakObjectPtr<UInteractableComponent> BoundInteractable;
};
