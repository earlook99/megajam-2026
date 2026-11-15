// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/SettingsMenuWidget.h"
#include "UI/GameSettingsSubsystem.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/PanelWidget.h"
#include "Components/PanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/GameInstance.h"

void USettingsMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UGameSettingsSubsystem* SettingsSubsystem = GetSettingsSubsystem())
	{
		SettingsSubsystem->PlayWindowToggleSound();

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

		EnsureCategorySlidersCreated();

		const float FootstepVolume = SettingsSubsystem->GetFootstepVolume();
		if (FootstepSlider)
		{
			FootstepSlider->SetValue(FootstepVolume);
			FootstepSlider->OnValueChanged.AddUniqueDynamic(this, &USettingsMenuWidget::HandleFootstepValueChanged);
		}
		UpdateVolumeText(FootstepValueText, FootstepVolume);

		const float AmbienceVolume = SettingsSubsystem->GetAmbienceVolume();
		if (AmbienceSlider)
		{
			AmbienceSlider->SetValue(AmbienceVolume);
			AmbienceSlider->OnValueChanged.AddUniqueDynamic(this, &USettingsMenuWidget::HandleAmbienceValueChanged);
		}
		UpdateVolumeText(AmbienceValueText, AmbienceVolume);

		const float VoiceVolume = SettingsSubsystem->GetVoiceVolume();
		if (VoiceSlider)
		{
			VoiceSlider->SetValue(VoiceVolume);
			VoiceSlider->OnValueChanged.AddUniqueDynamic(this, &USettingsMenuWidget::HandleVoiceValueChanged);
		}
		UpdateVolumeText(VoiceValueText, VoiceVolume);
	}

	if (BackButton)
	{
		BackButton->OnClicked.AddUniqueDynamic(this, &USettingsMenuWidget::HandleBackClicked);
		BackButton->OnHovered.AddUniqueDynamic(this, &USettingsMenuWidget::HandleButtonHovered);
	}
}

void USettingsMenuWidget::NativeDestruct()
{
	if (UGameSettingsSubsystem* SettingsSubsystem = GetSettingsSubsystem())
	{
		SettingsSubsystem->PlayWindowCloseSound();
	}

	if (BGMSlider)
	{
		BGMSlider->OnValueChanged.RemoveDynamic(this, &USettingsMenuWidget::HandleBGMValueChanged);
	}

	if (SFXSlider)
	{
		SFXSlider->OnValueChanged.RemoveDynamic(this, &USettingsMenuWidget::HandleSFXValueChanged);
	}

	if (FootstepSlider)
	{
		FootstepSlider->OnValueChanged.RemoveDynamic(this, &USettingsMenuWidget::HandleFootstepValueChanged);
	}

	if (AmbienceSlider)
	{
		AmbienceSlider->OnValueChanged.RemoveDynamic(this, &USettingsMenuWidget::HandleAmbienceValueChanged);
	}

	if (VoiceSlider)
	{
		VoiceSlider->OnValueChanged.RemoveDynamic(this, &USettingsMenuWidget::HandleVoiceValueChanged);
	}

	if (BackButton)
	{
		BackButton->OnClicked.RemoveDynamic(this, &USettingsMenuWidget::HandleBackClicked);
		BackButton->OnHovered.RemoveDynamic(this, &USettingsMenuWidget::HandleButtonHovered);
	}

	Super::NativeDestruct();
}

void USettingsMenuWidget::HandleBGMValueChanged(float Value)
{
	if (UGameSettingsSubsystem* SettingsSubsystem = GetSettingsSubsystem())
	{
		SettingsSubsystem->SetBGMVolume(Value);

		const double Now = FPlatformTime::Seconds();
		if (Now - LastBGMSliderSoundTime >= 0.075 && FMath::Abs(Value - LastBGMSoundValue) >= 0.03f)
		{
			LastBGMSliderSoundTime = Now;
			LastBGMSoundValue = Value;
			SettingsSubsystem->PlaySliderSound(Value);
		}
	}
	UpdateVolumeText(BGMValueText, Value);
}

void USettingsMenuWidget::HandleSFXValueChanged(float Value)
{
	if (UGameSettingsSubsystem* SettingsSubsystem = GetSettingsSubsystem())
	{
		SettingsSubsystem->SetSFXVolume(Value);

		const double Now = FPlatformTime::Seconds();
		if (Now - LastSFXSliderSoundTime >= 0.075 && FMath::Abs(Value - LastSFXSoundValue) >= 0.03f)
		{
			LastSFXSliderSoundTime = Now;
			LastSFXSoundValue = Value;
			SettingsSubsystem->PlaySliderSound(Value);
		}
	}
	UpdateVolumeText(SFXValueText, Value);
}

void USettingsMenuWidget::HandleFootstepValueChanged(float Value)
{
	if (UGameSettingsSubsystem* SettingsSubsystem = GetSettingsSubsystem())
	{
		SettingsSubsystem->SetFootstepVolume(Value);

		const double Now = FPlatformTime::Seconds();
		if (Now - LastSFXSliderSoundTime >= 0.075 && FMath::Abs(Value - LastSFXSoundValue) >= 0.03f)
		{
			LastSFXSliderSoundTime = Now;
			LastSFXSoundValue = Value;
			SettingsSubsystem->PlaySliderSound(Value);
		}
	}
	UpdateVolumeText(FootstepValueText, Value);
}

void USettingsMenuWidget::HandleAmbienceValueChanged(float Value)
{
	if (UGameSettingsSubsystem* SettingsSubsystem = GetSettingsSubsystem())
	{
		SettingsSubsystem->SetAmbienceVolume(Value);

		const double Now = FPlatformTime::Seconds();
		if (Now - LastSFXSliderSoundTime >= 0.075 && FMath::Abs(Value - LastSFXSoundValue) >= 0.03f)
		{
			LastSFXSliderSoundTime = Now;
			LastSFXSoundValue = Value;
			SettingsSubsystem->PlaySliderSound(Value);
		}
	}
	UpdateVolumeText(AmbienceValueText, Value);
}

void USettingsMenuWidget::HandleVoiceValueChanged(float Value)
{
	if (UGameSettingsSubsystem* SettingsSubsystem = GetSettingsSubsystem())
	{
		SettingsSubsystem->SetVoiceVolume(Value);

		const double Now = FPlatformTime::Seconds();
		if (Now - LastSFXSliderSoundTime >= 0.075 && FMath::Abs(Value - LastSFXSoundValue) >= 0.03f)
		{
			LastSFXSliderSoundTime = Now;
			LastSFXSoundValue = Value;
			SettingsSubsystem->PlaySliderSound(Value);
		}
	}
	UpdateVolumeText(VoiceValueText, Value);
}

void USettingsMenuWidget::HandleBackClicked()
{
	if (UGameSettingsSubsystem* SettingsSubsystem = GetSettingsSubsystem())
	{
		SettingsSubsystem->PlayButtonCancelSound();
	}

	OnSettingsClosed.Broadcast();
	RemoveFromParent();
}

void USettingsMenuWidget::HandleButtonHovered()
{
	if (UGameSettingsSubsystem* SettingsSubsystem = GetSettingsSubsystem())
	{
		SettingsSubsystem->PlayButtonHoverSound();
	}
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

void USettingsMenuWidget::EnsureCategorySlidersCreated()
{
	if (FootstepSlider && AmbienceSlider)
	{
		return;
	}

	if (!SFXSlider || !WidgetTree)
	{
		return;
	}

	// 1. Locate the row widget containing SFXSlider and the main vertical container
	UWidget* RowWidget = SFXSlider;
	UPanelWidget* MainContainer = nullptr;

	while (RowWidget && RowWidget->GetParent())
	{
		UPanelWidget* Parent = RowWidget->GetParent();
		if (Parent->IsA<UVerticalBox>())
		{
			MainContainer = Parent;
			break;
		}
		RowWidget = Parent;
	}

	if (!MainContainer || !RowWidget)
	{
		return;
	}

	// 2. Find reference styling from the SFX row
	UTextBlock* RefLabel = nullptr;
	USizeBox* RefSizeBox = Cast<USizeBox>(SFXSlider->GetParent());

	if (UPanelWidget* RowPanel = Cast<UPanelWidget>(RowWidget))
	{
		for (int32 i = 0; i < RowPanel->GetChildrenCount(); ++i)
		{
			UWidget* Child = RowPanel->GetChildAt(i);
			if (UTextBlock* TB = Cast<UTextBlock>(Child))
			{
				if (TB != SFXValueText)
				{
					RefLabel = TB;
					break;
				}
			}
		}
	}

	UGameSettingsSubsystem* Settings = GetSettingsSubsystem();

	// Helper to create a cloned sub-slider row
	auto CreateSubSliderRow = [&](
		const FText& InLabel,
		float InitialVal,
		TObjectPtr<USlider>& OutSlider,
		TObjectPtr<UTextBlock>& OutValueText
	) -> UWidget*
	{
		UHorizontalBox* RowBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

		// 1) Label TextBlock
		UTextBlock* LabelTB = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		LabelTB->SetText(InLabel);
		if (RefLabel)
		{
			LabelTB->SetFont(RefLabel->GetFont());
			LabelTB->SetColorAndOpacity(RefLabel->GetColorAndOpacity());
			LabelTB->SetShadowOffset(RefLabel->GetShadowOffset());
			LabelTB->SetShadowColorAndOpacity(RefLabel->GetShadowColorAndOpacity());
		}

		UHorizontalBoxSlot* LabelSlot = RowBox->AddChildToHorizontalBox(LabelTB);
		LabelSlot->SetVerticalAlignment(VAlign_Center);
		if (RefLabel && RefLabel->Slot)
		{
			if (UHorizontalBoxSlot* RefSlot = Cast<UHorizontalBoxSlot>(RefLabel->Slot))
			{
				LabelSlot->SetPadding(RefSlot->GetPadding());
				LabelSlot->SetSize(RefSlot->GetSize());
			}
		}

		// 2) SizeBox holding the slider
		OutSlider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass());
		OutSlider->SetWidgetStyle(SFXSlider->GetWidgetStyle());
		OutSlider->SetMinValue(0.0f);
		OutSlider->SetMaxValue(1.0f);
		OutSlider->SetStepSize(0.01f);
		OutSlider->SetValue(InitialVal);

		UWidget* SliderWidgetToAdd = OutSlider;
		if (RefSizeBox)
		{
			USizeBox* NewSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			NewSizeBox->SetWidthOverride(RefSizeBox->GetWidthOverride());
			NewSizeBox->SetHeightOverride(RefSizeBox->GetHeightOverride());
			NewSizeBox->AddChild(OutSlider);
			SliderWidgetToAdd = NewSizeBox;
		}

		UHorizontalBoxSlot* SliderSlot = RowBox->AddChildToHorizontalBox(SliderWidgetToAdd);
		SliderSlot->SetVerticalAlignment(VAlign_Center);
		if (UWidget* SliderContainerRef = RefSizeBox ? static_cast<UWidget*>(RefSizeBox) : static_cast<UWidget*>(SFXSlider))
		{
			if (SliderContainerRef->Slot)
			{
				if (UHorizontalBoxSlot* RefSlot = Cast<UHorizontalBoxSlot>(SliderContainerRef->Slot))
				{
					SliderSlot->SetPadding(RefSlot->GetPadding());
					SliderSlot->SetSize(RefSlot->GetSize());
				}
			}
		}

		// 3) Value TextBlock
		OutValueText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		if (SFXValueText)
		{
			OutValueText->SetFont(SFXValueText->GetFont());
			OutValueText->SetColorAndOpacity(SFXValueText->GetColorAndOpacity());
			OutValueText->SetShadowOffset(SFXValueText->GetShadowOffset());
			OutValueText->SetShadowColorAndOpacity(SFXValueText->GetShadowColorAndOpacity());
		}
		UpdateVolumeText(OutValueText, InitialVal);

		UHorizontalBoxSlot* ValueSlot = RowBox->AddChildToHorizontalBox(OutValueText);
		ValueSlot->SetVerticalAlignment(VAlign_Center);
		if (SFXValueText && SFXValueText->Slot)
		{
			if (UHorizontalBoxSlot* RefSlot = Cast<UHorizontalBoxSlot>(SFXValueText->Slot))
			{
				ValueSlot->SetPadding(RefSlot->GetPadding());
				ValueSlot->SetSize(RefSlot->GetSize());
			}
		}

		return RowBox;
	};

	// 3. Find insertion position right below SFX row in MainContainer
	int32 SFXIndex = MainContainer->GetChildIndex(RowWidget);
	if (SFXIndex < 0)
	{
		return;
	}

	TArray<UWidget*> TrailingWidgets;
	const int32 TotalChildren = MainContainer->GetChildrenCount();
	for (int32 i = SFXIndex + 1; i < TotalChildren; ++i)
	{
		TrailingWidgets.Add(MainContainer->GetChildAt(i));
	}

	for (UWidget* Trailing : TrailingWidgets)
	{
		MainContainer->RemoveChild(Trailing);
	}

	// 4. Create and add Footsteps row
	if (!FootstepSlider)
	{
		const float FootstepVol = Settings ? Settings->GetFootstepVolume() : 1.0f;
		UWidget* FootstepRow = CreateSubSliderRow(
			NSLOCTEXT("LittleGod", "Settings_Footsteps", "Footsteps"),
			FootstepVol,
			FootstepSlider,
			FootstepValueText
		);

		UPanelSlot* NewSlot = MainContainer->AddChild(FootstepRow);
		if (RowWidget->Slot)
		{
			if (UVerticalBoxSlot* VRefSlot = Cast<UVerticalBoxSlot>(RowWidget->Slot))
			{
				if (UVerticalBoxSlot* VNewSlot = Cast<UVerticalBoxSlot>(NewSlot))
				{
					VNewSlot->SetPadding(VRefSlot->GetPadding());
					VNewSlot->SetHorizontalAlignment(VRefSlot->GetHorizontalAlignment());
					VNewSlot->SetVerticalAlignment(VRefSlot->GetVerticalAlignment());
				}
			}
		}
	}

	// 5. Create and add Ambience row
	if (!AmbienceSlider)
	{
		const float AmbienceVol = Settings ? Settings->GetAmbienceVolume() : 1.0f;
		UWidget* AmbienceRow = CreateSubSliderRow(
			NSLOCTEXT("LittleGod", "Settings_Ambience", "Ambience"),
			AmbienceVol,
			AmbienceSlider,
			AmbienceValueText
		);

		UPanelSlot* NewSlot = MainContainer->AddChild(AmbienceRow);
		if (RowWidget->Slot)
		{
			if (UVerticalBoxSlot* VRefSlot = Cast<UVerticalBoxSlot>(RowWidget->Slot))
			{
				if (UVerticalBoxSlot* VNewSlot = Cast<UVerticalBoxSlot>(NewSlot))
				{
					VNewSlot->SetPadding(VRefSlot->GetPadding());
					VNewSlot->SetHorizontalAlignment(VRefSlot->GetHorizontalAlignment());
					VNewSlot->SetVerticalAlignment(VRefSlot->GetVerticalAlignment());
				}
			}
		}
	}

	// 6. Restore trailing widgets (Spacer, BackButton, etc.)
	for (UWidget* Trailing : TrailingWidgets)
	{
		MainContainer->AddChild(Trailing);
	}
}

