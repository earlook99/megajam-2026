// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "InstructionSubsystem.generated.h"

class UInstructionPopupWidget;
class UTexture2D;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInstructionTriggeredSignature, FName, InstructionId);

/**
 * GameInstance subsystem that manages one-time control instructions and gameplay tip popups.
 * Tracks shown instruction IDs across level transitions and checkpoint restores so each popup
 * is shown exactly once per game session.
 */
UCLASS()
class LITTLEGOD_API UInstructionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Returns true if the specified instruction has already been shown during this game session. */
	UFUNCTION(BlueprintPure, Category = "Instruction")
	bool HasShownInstruction(FName InstructionId) const;

	/** Marks an instruction as already shown without displaying it. */
	UFUNCTION(BlueprintCallable, Category = "Instruction")
	void MarkInstructionShown(FName InstructionId);

	/** Resets the history of shown instructions. */
	UFUNCTION(BlueprintCallable, Category = "Instruction")
	void ResetShownInstructions();

	/**
	 * Attempts to display an instruction popup if it hasn't been shown yet.
	 * Pauses gameplay while the popup is visible, and pauses further popups until dismissed.
	 * @param Illustration Optional picture shown between the title and the text.
	 * @return True if the popup was successfully shown; false if it was already shown or blocked.
	 */
	UFUNCTION(BlueprintCallable, Category = "Instruction")
	bool TryShowInstruction(FName InstructionId, const FText& Title, const FText& Description, const FText& ConfirmText = FText(), UTexture2D* Illustration = nullptr);

	/** Returns true if an instruction popup is currently open on screen. */
	UFUNCTION(BlueprintPure, Category = "Instruction")
	bool IsInstructionActive() const { return ActivePopupWidget != nullptr; }

	/** Broadcast when an instruction popup is displayed. */
	UPROPERTY(BlueprintAssignable, Category = "Instruction")
	FOnInstructionTriggeredSignature OnInstructionTriggered;

	/** Broadcast when an instruction popup is dismissed. */
	UPROPERTY(BlueprintAssignable, Category = "Instruction")
	FOnInstructionTriggeredSignature OnInstructionDismissed;

private:
	UFUNCTION()
	void HandlePopupDismissed(FName DismissedInstructionId);

	UPROPERTY(Transient)
	TObjectPtr<UInstructionPopupWidget> ActivePopupWidget;

	TSet<FName> ShownInstructionIds;

	bool bWasGamePausedBeforePopup = false;
};

