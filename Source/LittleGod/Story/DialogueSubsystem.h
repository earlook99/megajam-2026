#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DialogueLineTypes.h"
#include "DialogueSubsystem.generated.h"

class UDataTable;
class UUserWidget;
class UInputMappingContext;
class APawn;
class APlayerController;
class ACharacter;
class UStoryStateSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDialogueLineStarted, const FDialogueLineView&, Line);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDialogueEnded);

/** Runs a dialogue from a DataTable of FDialogueLineRow. */
UCLASS()
class UDialogueSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintCallable, Category="Dialogue")
	bool StartDialogue(UDataTable* Table, FName StartRow);

	/** Continues to the next line. No-op while choices are shown. */
	UFUNCTION(BlueprintCallable, Category="Dialogue")
	void Advance();

	UFUNCTION(BlueprintCallable, Category="Dialogue")
	void SelectChoice(int32 ChoiceIndex);

	UFUNCTION(BlueprintCallable, Category="Dialogue")
	void EndDialogue();

	UFUNCTION(BlueprintPure, Category="Dialogue")
	bool IsDialogueActive() const { return bActive; }

	UFUNCTION(BlueprintPure, Category="Dialogue")
	FDialogueLineView GetCurrentLine() const { return CurrentView; }

	UPROPERTY(BlueprintAssignable, Category="Dialogue")
	FOnDialogueLineStarted OnLineStarted;

	UPROPERTY(BlueprintAssignable, Category="Dialogue")
	FOnDialogueEnded OnDialogueEnded;

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;

private:

	UFUNCTION()
	void HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn);

	void ShowRow(FName RowName);
	void BroadcastLine(const FDialogueLineRow& Row, FName RowName, const TArray<FText>& ChoiceLabels);
	void SetCursorForChoices(bool bChoicesShown);
	void Cleanup();
	UStoryStateSubsystem* GetStory() const;
	const FDialogueLineRow* FindLine(FName RowName) const;

	bool bActive = false;
	bool bEnding = false;
	int32 SessionId = 0;

	/** Bumped by every ShowRow/SelectChoice so a step can detect that an OnFlagChanged handler re-entered and moved the dialogue on. */
	int32 StepId = 0;
	bool bPawnChangedBound = false;

	UPROPERTY()
	TObjectPtr<UDataTable> ActiveTable;

	FName CurrentRow;
	FDialogueLineView CurrentView;
	TArray<FName> ChoiceRows;

	TWeakObjectPtr<APlayerController> WeakPC;
	TWeakObjectPtr<ACharacter> WeakCharacter;
	TWeakObjectPtr<UInputMappingContext> AddedContext;
	TWeakObjectPtr<UUserWidget> Widget;

	bool bIgnoredMove = false;
	bool bIgnoredLook = false;
	bool bDisabledJump = false;
	bool bContextAdded = false;
	bool bAdvanceBound = false;
	uint32 AdvanceBindingHandle = 0;
};
