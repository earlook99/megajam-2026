// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UI/MenuWidgetBase.h"
#include "PauseMenuWidget.generated.h"

class UButton;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPauseResumeRequestedSignature);

/**
 * Base widget for the in-game Pause Menu screen.
 * Provides Resume, Settings, and Return to Main Menu actions.
 */
UCLASS(Abstract)
class LITTLEGOD_API UPauseMenuWidget : public UMenuWidgetBase
{
	GENERATED_BODY()

public:
	/** Broadcast when the player clicks Resume. */
	UPROPERTY(BlueprintAssignable, Category = "UI|Pause")
	FOnPauseResumeRequestedSignature OnResumeRequested;

protected:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ResumeButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> RestartCheckpointButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> SettingsButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> MainMenuButton;

	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UFUNCTION()
	void HandleResumeClicked();

	UFUNCTION()
	void HandleRestartCheckpointClicked();

	UFUNCTION()
	void HandleSettingsClicked();

	UFUNCTION()
	void HandleMainMenuClicked();

	UFUNCTION()
	void HandleButtonHovered();
};

