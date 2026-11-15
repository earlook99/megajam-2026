// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SuspicionBarWidget.generated.h"

class UProgressBar;
class UTextBlock;

/**
 * HUD widget that displays the current suspicion level as a progress bar.
 */
UCLASS(Abstract)
class LITTLEGOD_API USuspicionBarWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> SuspicionProgressBar;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SuspicionText;

	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UFUNCTION()
	void HandleSuspicionChanged(float NewSuspicion, float MaxSuspicion, float Percent);

	void UpdateDisplay(float CurrentSuspicion, float MaxSuspicion, float Percent);
};

