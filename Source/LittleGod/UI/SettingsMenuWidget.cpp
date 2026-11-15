// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/SettingsMenuWidget.h"
#include "UI/GameSettingsSubsystem.h"
#include "UI/LittleGodUIStyle.h"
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

namespace
{
	// Wide enough for every row label ("Footsteps", "Ambience") so all sliders start at the same x.
	constexpr float SettingsLabelWidth = 130.0f;
}

void USettingsMenuWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	using namespace LittleGodUI;
	StyleMenuScreen(this, TEXT("SettingsPanel"), TEXT("SettingsTitleText"));

	for (const TCHAR* LabelName : { TEXT("BGMLabel"), TEXT("SFXLabel") })
	{
		if (UTextBlock* Label = Cast<UTextBlock>(WidgetTree ? WidgetTree->FindWidget(FName(LabelName)) : nullptr))
		{
			StyleText(Label, ETextSize::Large, EWeight::Regular, Ink());
			if (USizeBox* LabelBox = Cast<USizeBox>(Label->GetParent()))
			{
				LabelBox->SetWidthOverride(SettingsLabelWidth);
			}
		}
	}
	for (UTextBlock* ValueText : { BGMValueText.Get(), SFXValueText.Get() })
	{
		StyleText(ValueText, ETextSize::Large, EWeight::Regular, Ink());
	}
	for (USlider* Slider : { BGMSlider.Get(), SFXSlider.Get() })
	{
		if (Slider)
		{
			Slider->SetWidgetStyle(SliderStyle(Slider->GetWidgetStyle()));
			Slider->SetSliderBarColor(FLinearColor::White);
			Slider->SetSliderHandleColor(FLinearColor::White);
		}
	}
	StyleMenuButton(BackButton);
}

void USettingsMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	LittleGodUI::SetHoverMarkerVisible(BackButton, BackButton && BackButton->IsHovered());
}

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
		LittleGodUI::AddHoverMarker(BackButton, 140.0f);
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

	// 2. Reference boxes from the SFX row: label box, slider box, value box
	USizeBox* RefLabelBox = nullptr;
	USizeBox* RefSliderBox = Cast<USizeBox>(SFXSlider->GetParent());
	USizeBox* RefValueBox = SFXValueText ? Cast<USizeBox>(SFXValueText->GetParent()) : nullptr;

	if (UPanelWidget* RowPanel = Cast<UPanelWidget>(RowWidget))
	{
		for (int32 i = 0; i < RowPanel->GetChildrenCount(); ++i)
		{
			USizeBox* Box = Cast<USizeBox>(RowPanel->GetChildAt(i));
			if (Box && Box != RefSliderBox && Box != RefValueBox && Cast<UTextBlock>(Box->GetContent()))
			{
				RefLabelBox = Box;
				break;
			}
		}
	}

	UGameSettingsSubsystem* Settings = GetSettingsSubsystem();

	// Wraps Content in a size box like Ref (when there is one) and adds it to RowBox with Ref's slot settings.
	auto AddLikeRef = [this](UHorizontalBox* RowBox, UWidget* Content, USizeBox* Ref)
	{
		UWidget* ToAdd = Content;
		if (Ref)
		{
			USizeBox* NewBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			// The setters switch the override on, so copy only the overrides the reference uses.
			if (Ref->IsWidthOverride())
			{
				NewBox->SetWidthOverride(Ref->GetWidthOverride());
			}
			if (Ref->IsHeightOverride())
			{
				NewBox->SetHeightOverride(Ref->GetHeightOverride());
			}
			if (USizeBoxSlot* NewContentSlot = Cast<USizeBoxSlot>(NewBox->AddChild(Content)))
			{
				if (const USizeBoxSlot* RefContentSlot = Ref->GetContent() ? Cast<USizeBoxSlot>(Ref->GetContent()->Slot) : nullptr)
				{
					NewContentSlot->SetHorizontalAlignment(RefContentSlot->GetHorizontalAlignment());
					NewContentSlot->SetVerticalAlignment(RefContentSlot->GetVerticalAlignment());
				}
			}
			ToAdd = NewBox;
		}

		UHorizontalBoxSlot* NewSlot = RowBox->AddChildToHorizontalBox(ToAdd);
		NewSlot->SetVerticalAlignment(VAlign_Center);
		if (const UHorizontalBoxSlot* RefSlot = Ref ? Cast<UHorizontalBoxSlot>(Ref->Slot) : nullptr)
		{
			NewSlot->SetPadding(RefSlot->GetPadding());
			NewSlot->SetSize(RefSlot->GetSize());
		}
	};

	// Helper to create a cloned sub-slider row that lines up with the BGM and SFX rows
	auto CreateSubSliderRow = [&](
		const FText& InLabel,
		float InitialVal,
		TObjectPtr<USlider>& OutSlider,
		TObjectPtr<UTextBlock>& OutValueText
	) -> UWidget*
	{
		using namespace LittleGodUI;
		UHorizontalBox* RowBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

		// 1) Label
		UTextBlock* LabelTB = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		LabelTB->SetText(InLabel);
		StyleText(LabelTB, ETextSize::Large, EWeight::Regular, Ink());
		AddLikeRef(RowBox, LabelTB, RefLabelBox);

		// 2) Slider
		OutSlider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass());
		OutSlider->SetWidgetStyle(SFXSlider->GetWidgetStyle());
		OutSlider->SetSliderBarColor(SFXSlider->GetSliderBarColor());
		OutSlider->SetSliderHandleColor(SFXSlider->GetSliderHandleColor());
		OutSlider->SetMinValue(0.0f);
		OutSlider->SetMaxValue(1.0f);
		OutSlider->SetStepSize(0.01f);
		OutSlider->SetValue(InitialVal);
		AddLikeRef(RowBox, OutSlider, RefSliderBox);

		// 3) Value
		OutValueText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		StyleText(OutValueText, ETextSize::Large, EWeight::Regular, Ink());
		// Same as the WBP value texts
		OutValueText->SetJustification(ETextJustify::Right);
		UpdateVolumeText(OutValueText, InitialVal);
		AddLikeRef(RowBox, OutValueText, RefValueBox);

		return RowBox;
	};

	// 3. Find insertion position right below SFX row in MainContainer
	int32 SFXIndex = MainContainer->GetChildIndex(RowWidget);
	if (SFXIndex < 0)
	{
		return;
	}

	// Remember each trailing widget's slot settings; re-adding resets them (the Back button would lose its centering).
	struct FTrailingWidget
	{
		UWidget* Widget = nullptr;
		FMargin Padding;
		EHorizontalAlignment HAlign = HAlign_Fill;
		EVerticalAlignment VAlign = VAlign_Fill;
		FSlateChildSize Size;
	};
	TArray<FTrailingWidget> TrailingWidgets;
	const int32 TotalChildren = MainContainer->GetChildrenCount();
	for (int32 i = SFXIndex + 1; i < TotalChildren; ++i)
	{
		FTrailingWidget& Trailing = TrailingWidgets.AddDefaulted_GetRef();
		Trailing.Widget = MainContainer->GetChildAt(i);
		if (const UVerticalBoxSlot* TrailingSlot = Cast<UVerticalBoxSlot>(Trailing.Widget->Slot))
		{
			Trailing.Padding = TrailingSlot->GetPadding();
			Trailing.HAlign = TrailingSlot->GetHorizontalAlignment();
			Trailing.VAlign = TrailingSlot->GetVerticalAlignment();
			Trailing.Size = TrailingSlot->GetSize();
		}
	}

	for (const FTrailingWidget& Trailing : TrailingWidgets)
	{
		MainContainer->RemoveChild(Trailing.Widget);
	}

	// The SFX row's bottom padding is the gap above the Back button, so it moves to the last added row;
	// rows in between use the BGM row's padding as the row gap.
	UVerticalBoxSlot* SFXRowSlot = Cast<UVerticalBoxSlot>(RowWidget->Slot);
	const FMargin LastRowPadding = SFXRowSlot ? SFXRowSlot->GetPadding() : FMargin();
	FMargin RowGapPadding = LastRowPadding;
	for (UWidget* BGMRow = BGMSlider; BGMRow; BGMRow = BGMRow->GetParent())
	{
		if (BGMRow->GetParent() == MainContainer)
		{
			if (const UVerticalBoxSlot* BGMRowSlot = Cast<UVerticalBoxSlot>(BGMRow->Slot))
			{
				RowGapPadding = BGMRowSlot->GetPadding();
			}
			break;
		}
	}
	auto AddRowLikeSFX = [&](UWidget* NewRow, const FMargin& RowPadding)
	{
		if (UVerticalBoxSlot* VNewSlot = Cast<UVerticalBoxSlot>(MainContainer->AddChild(NewRow)))
		{
			VNewSlot->SetPadding(RowPadding);
			if (SFXRowSlot)
			{
				VNewSlot->SetHorizontalAlignment(SFXRowSlot->GetHorizontalAlignment());
				VNewSlot->SetVerticalAlignment(SFXRowSlot->GetVerticalAlignment());
			}
		}
	};
	if (SFXRowSlot && (!FootstepSlider || !AmbienceSlider))
	{
		SFXRowSlot->SetPadding(RowGapPadding);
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

		AddRowLikeSFX(FootstepRow, AmbienceSlider ? LastRowPadding : RowGapPadding);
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

		AddRowLikeSFX(AmbienceRow, LastRowPadding);
	}

	// 6. Restore trailing widgets (Spacer, BackButton, etc.) with their original slot settings
	for (const FTrailingWidget& Trailing : TrailingWidgets)
	{
		if (UVerticalBoxSlot* RestoredSlot = Cast<UVerticalBoxSlot>(MainContainer->AddChild(Trailing.Widget)))
		{
			RestoredSlot->SetPadding(Trailing.Padding);
			RestoredSlot->SetHorizontalAlignment(Trailing.HAlign);
			RestoredSlot->SetVerticalAlignment(Trailing.VAlign);
			RestoredSlot->SetSize(Trailing.Size);
		}
	}
}

