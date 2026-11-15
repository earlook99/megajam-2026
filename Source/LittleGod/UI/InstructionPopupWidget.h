// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InstructionPopupWidget.generated.h"

class UTextBlock;
class UButton;
class UTexture2D;
class STextBlock;
class SButton;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInstructionDismissedSignature, FName, InstructionId);

/**
 * Storybook-styled instruction / control guide popup widget.
 * Pauses game input or time while active, and dismisses on button click or confirm key.
 */
UCLASS()
class LITTLEGOD_API UInstructionPopupWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UInstructionPopupWidget(const FObjectInitializer& ObjectInitializer);

	/** Sets the content and identifier for this instruction popup. Illustration is optional and shows between title and text. */
	UFUNCTION(BlueprintCallable, Category = "UI|Instruction")
	void SetupInstruction(FName InInstructionId, const FText& InTitle, const FText& InDescription, const FText& InConfirmText = FText(), UTexture2D* InIllustration = nullptr);

	/** Dismisses this popup, broadcasting OnDismissed. */
	UFUNCTION(BlueprintCallable, Category = "UI|Instruction")
	void DismissPopup();

	/** Broadcast when the player closes this popup. */
	UPROPERTY(BlueprintAssignable, Category = "UI|Instruction")
	FOnInstructionDismissedSignature OnDismissed;

	FName GetInstructionId() const { return InstructionId; }

protected:
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleTextBlock;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DescriptionTextBlock;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> ConfirmButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ConfirmButtonText;

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleConfirmButtonClicked();

	FName InstructionId = NAME_None;
	FText TitleText;
	FText DescriptionText;
	FText ConfirmButtonLabel;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Illustration;

	FSlateBrush IllustrationBrush;

	// Slate pointers used if rendered via C++ Slate fallback
	TSharedPtr<STextBlock> SlateTitleText;
	TSharedPtr<STextBlock> SlateDescriptionText;
	TSharedPtr<STextBlock> SlateConfirmText;
};

