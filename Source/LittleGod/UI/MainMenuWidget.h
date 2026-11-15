// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/MenuWidgetBase.h"
#include "MainMenuWidget.generated.h"

class UButton;
class UTextBlock;

/**
 * Slate confirmation overlay shown when the player clicks Start while saved checkpoint data exists.
 */
UCLASS()
class LITTLEGOD_API UNewGameConfirmWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	TFunction<void()> OnConfirmed;
	TFunction<void()> OnCanceled;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	FReply HandleConfirmClicked();
	FReply HandleCancelClicked();
};

/**
 * Base widget for the Main Menu (Title) screen.
 * Provides Start, optional Continue (checkpoint), Settings, and Quit actions.
 */
UCLASS(Abstract)
class LITTLEGOD_API UMainMenuWidget : public UMenuWidgetBase
{
	GENERATED_BODY()

protected:
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> StartButton;

	/** Optional button reserved for continuing from the latest checkpoint / save point. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> ContinueButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> SettingsButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> QuitButton;

	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UFUNCTION()
	void HandleStartClicked();

	UFUNCTION()
	void HandleContinueClicked();

	UFUNCTION()
	void HandleSettingsClicked();

	UFUNCTION()
	void HandleButtonHovered();

	UFUNCTION()
	void HandleQuitClicked();

	void RefreshContinueButtonState();
	void ShowNewGameConfirmDialog();
	void CloseNewGameConfirmDialog();

	UPROPERTY(Transient)
	TObjectPtr<UNewGameConfirmWidget> ActiveConfirmDialog;
};

