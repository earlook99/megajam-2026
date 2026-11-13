// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/SettingsMenuWidget.h"
#include "UI/GameSettingsSubsystem.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"

void USettingsMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UGameSettingsSubsystem* SettingsSubsystem = GetSettingsSubsystem())
	{
		const float BGMVolume = SettingsSubsystem->GetBGMVolume();
		const float SFXVolume = SettingsSubsystem->GetSFXVolume();

		if (BGMSlider)
		{
			BGMSlider->SetValue(BGMVolume);
			BGMSlider->OnValueChanged.AddUniqueDynamic(this, &USettingsMenuWidget::HandleBGMValueChanged);
		}
		UpdateVolumeText(BGMValueText, BGMVolume);

		if (SFXSlider)
		{
			SFXSlider->SetValue(SFXVolume);
			SFXSlider->OnValueChanged.AddUniqueDynamic(this, &USettingsMenuWidget::HandleSFXValueChanged);
		}
		UpdateVolumeText(SFXValueText, SFXVolume);
	}

	if (BackButton)
	{
		BackButton->OnClicked.AddUniqueDynamic(this, &USettingsMenuWidget::HandleBackClicked);
	}
}

void USettingsMenuWidget::NativeDestruct()
{
	if (BGMSlider)
	{
		BGMSlider->OnValueChanged.RemoveDynamic(this, &USettingsMenuWidget::HandleBGMValueChanged);
	}

	if (SFXSlider)
	{
		SFXSlider->OnValueChanged.RemoveDynamic(this, &USettingsMenuWidget::HandleSFXValueChanged);
	}

	if (BackButton)
	{
		BackButton->OnClicked.RemoveDynamic(this, &USettingsMenuWidget::HandleBackClicked);
	}

	Super::NativeDestruct();
}

void USettingsMenuWidget::HandleBGMValueChanged(float Value)
{
	if (UGameSettingsSubsystem* SettingsSubsystem = GetSettingsSubsystem())
	{
		SettingsSubsystem->SetBGMVolume(Value);
	}
	UpdateVolumeText(BGMValueText, Value);
}

void USettingsMenuWidget::HandleSFXValueChanged(float Value)
{
	if (UGameSettingsSubsystem* SettingsSubsystem = GetSettingsSubsystem())
	{
		SettingsSubsystem->SetSFXVolume(Value);
	}
	UpdateVolumeText(SFXValueText, Value);
}

void USettingsMenuWidget::HandleBackClicked()
{
	OnSettingsClosed.Broadcast();
	RemoveFromParent();
}

UGameSettingsSubsystem* USettingsMenuWidget::GetSettingsSubsystem() const
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		return GameInstance->GetSubsystem<UGameSettingsSubsystem>();
	}
	return nullptr;
}

void USettingsMenuWidget::UpdateVolumeText(UTextBlock* TextBlock, float Volume) const
{
	if (TextBlock)
	{
		const int32 Percent = FMath::RoundToInt(FMath::Clamp(Volume, 0.0f, 1.0f) * 100.0f);
		TextBlock->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), Percent)));
	}
}

