// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SettingsMenuWidget.generated.h"

class USlider;
class UButton;
class UTextBlock;
class UGameSettingsSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSettingsClosedSignature);

/**
 * Base widget for the Settings screen.
 * Provides BGM and SFX volume sliders bound to UGameSettingsSubsystem.
 */
UCLASS(Abstract)
class LITTLEGOD_API USettingsMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Broadcast when the Back button is clicked and the settings menu closes. */
	UPROPERTY(BlueprintAssignable, Category = "UI|Settings")
	FOnSettingsClosedSignature OnSettingsClosed;

protected:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USlider> BGMSlider;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USlider> SFXSlider;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USlider> FootstepSlider;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USlider> AmbienceSlider;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USlider> VoiceSlider;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BGMValueText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SFXValueText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> FootstepValueText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> AmbienceValueText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> VoiceValueText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> BackButton;

	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION()
	void HandleBGMValueChanged(float Value);

	UFUNCTION()
	void HandleSFXValueChanged(float Value);

	UFUNCTION()
	void HandleFootstepValueChanged(float Value);

	UFUNCTION()
	void HandleAmbienceValueChanged(float Value);

	UFUNCTION()
	void HandleVoiceValueChanged(float Value);

	UFUNCTION()
	void HandleBackClicked();

	UFUNCTION()
	void HandleButtonHovered();

	UGameSettingsSubsystem* GetSettingsSubsystem() const;
	void UpdateVolumeText(UTextBlock* TextBlock, float Volume) const;
	void EnsureCategorySlidersCreated();

	double LastBGMSliderSoundTime = 0.0;
	float LastBGMSoundValue = -1.0f;
	double LastSFXSliderSoundTime = 0.0;
	float LastSFXSoundValue = -1.0f;
};

