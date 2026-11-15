// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/PauseMenuWidget.h"
#include "UI/LittleGodUIStyle.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Blueprint/WidgetTree.h"
#include "LittleGodGameMode.h"
#include "Checkpoint/CheckpointSubsystem.h"
#include "UI/GameSettingsSubsystem.h"
#include "Kismet/GameplayStatics.h"

void UPauseMenuWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	LittleGodUI::StyleMenuScreen(this, TEXT("PausePanel"), TEXT("PauseTitleText"));
	StyleMenuButtons({ ResumeButton.Get(), RestartCheckpointButton.Get(), SettingsButton.Get(), MainMenuButton.Get() });
}

void UPauseMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameSettingsSubsystem* SettingsSubsystem = GI->GetSubsystem<UGameSettingsSubsystem>())
		{
			SettingsSubsystem->PlayWindowToggleSound();
		}
	}

	if (ResumeButton)
	{
		ResumeButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleResumeClicked);
		ResumeButton->OnHovered.AddUniqueDynamic(this, &UPauseMenuWidget::HandleButtonHovered);

		// If RestartCheckpointButton is not pre-bound in the UMG asset, create and insert it dynamically
		if (!RestartCheckpointButton)
		{
			if (UVerticalBox* VBox = Cast<UVerticalBox>(ResumeButton->GetParent()))
			{
				UButton* NewButton = WidgetTree
					? WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), FName(TEXT("RestartCheckpointButton")))
					: NewObject<UButton>(this, TEXT("RestartCheckpointButton"));

				UTextBlock* NewLabel = WidgetTree
					? WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(TEXT("RestartCheckpointLabel")))
					: NewObject<UTextBlock>(this, TEXT("RestartCheckpointLabel"));

				if (NewButton && NewLabel)
				{
					NewLabel->SetText(NSLOCTEXT("PauseMenu", "RestartCheckpoint", "Restart at Checkpoint"));
					NewButton->SetStyle(ResumeButton->GetStyle());

					// Inherit font from ResumeButton's child text block if available
					if (const UTextBlock* ResumeLabel = Cast<UTextBlock>(ResumeButton->GetChildAt(0)))
					{
						NewLabel->SetFont(ResumeLabel->GetFont());
						NewLabel->SetColorAndOpacity(ResumeLabel->GetColorAndOpacity());
					}

					NewButton->AddChild(NewLabel);

					// Rebuild the box with NewButton right after ResumeButton. Re-adding a child resets its slot,
					// so every child's slot settings are captured first and restored (the new button copies Resume's).
					struct FChildSlotSettings
					{
						UWidget* Widget = nullptr;
						FMargin Padding;
						EHorizontalAlignment HAlign = HAlign_Fill;
						EVerticalAlignment VAlign = VAlign_Fill;
						FSlateChildSize Size;
					};
					TArray<FChildSlotSettings> Children;
					FChildSlotSettings NewButtonSettings;
					NewButtonSettings.Widget = NewButton;
					for (UWidget* Child : VBox->GetAllChildren())
					{
						FChildSlotSettings& Entry = Children.AddDefaulted_GetRef();
						Entry.Widget = Child;
						if (const UVerticalBoxSlot* ChildSlot = Cast<UVerticalBoxSlot>(Child->Slot))
						{
							Entry.Padding = ChildSlot->GetPadding();
							Entry.HAlign = ChildSlot->GetHorizontalAlignment();
							Entry.VAlign = ChildSlot->GetVerticalAlignment();
							Entry.Size = ChildSlot->GetSize();
						}
						if (Child == ResumeButton)
						{
							NewButtonSettings.Padding = Entry.Padding;
							NewButtonSettings.HAlign = Entry.HAlign;
							NewButtonSettings.VAlign = Entry.VAlign;
							NewButtonSettings.Size = Entry.Size;
						}
					}
					const int32 ResumeIndex = Children.IndexOfByPredicate([this](const FChildSlotSettings& Entry) { return Entry.Widget == ResumeButton; });
					Children.Insert(NewButtonSettings, ResumeIndex + 1);

					VBox->ClearChildren();
					for (const FChildSlotSettings& Entry : Children)
					{
						if (UVerticalBoxSlot* ChildSlot = VBox->AddChildToVerticalBox(Entry.Widget))
						{
							ChildSlot->SetPadding(Entry.Padding);
							ChildSlot->SetHorizontalAlignment(Entry.HAlign);
							ChildSlot->SetVerticalAlignment(Entry.VAlign);
							ChildSlot->SetSize(Entry.Size);
						}
					}

					RestartCheckpointButton = NewButton;
				}
			}
		}
	}

	if (RestartCheckpointButton)
	{
		RestartCheckpointButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleRestartCheckpointClicked);
		RestartCheckpointButton->OnHovered.AddUniqueDynamic(this, &UPauseMenuWidget::HandleButtonHovered);
	}

	if (SettingsButton)
	{
		SettingsButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleSettingsClicked);
		SettingsButton->OnHovered.AddUniqueDynamic(this, &UPauseMenuWidget::HandleButtonHovered);
	}

	if (MainMenuButton)
	{
		MainMenuButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleMainMenuClicked);
		MainMenuButton->OnHovered.AddUniqueDynamic(this, &UPauseMenuWidget::HandleButtonHovered);
	}

	// Restart at Checkpoint may have been inserted above, after NativePreConstruct styled the rest.
	StyleMenuButtons({ RestartCheckpointButton.Get() });
	AddMenuHoverMarkers({ ResumeButton.Get(), RestartCheckpointButton.Get(), SettingsButton.Get(), MainMenuButton.Get() }, 240.0f);
}

void UPauseMenuWidget::NativeDestruct()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameSettingsSubsystem* SettingsSubsystem = GI->GetSubsystem<UGameSettingsSubsystem>())
		{
			SettingsSubsystem->PlayWindowCloseSound();
		}
	}

	if (ResumeButton)
	{
		ResumeButton->OnClicked.RemoveDynamic(this, &UPauseMenuWidget::HandleResumeClicked);
		ResumeButton->OnHovered.RemoveDynamic(this, &UPauseMenuWidget::HandleButtonHovered);
	}

	if (RestartCheckpointButton)
	{
		RestartCheckpointButton->OnClicked.RemoveDynamic(this, &UPauseMenuWidget::HandleRestartCheckpointClicked);
		RestartCheckpointButton->OnHovered.RemoveDynamic(this, &UPauseMenuWidget::HandleButtonHovered);
	}

	if (SettingsButton)
	{
		SettingsButton->OnClicked.RemoveDynamic(this, &UPauseMenuWidget::HandleSettingsClicked);
		SettingsButton->OnHovered.RemoveDynamic(this, &UPauseMenuWidget::HandleButtonHovered);
	}

	if (MainMenuButton)
	{
		MainMenuButton->OnClicked.RemoveDynamic(this, &UPauseMenuWidget::HandleMainMenuClicked);
		MainMenuButton->OnHovered.RemoveDynamic(this, &UPauseMenuWidget::HandleButtonHovered);
	}

	Super::NativeDestruct();
}

void UPauseMenuWidget::HandleResumeClicked()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameSettingsSubsystem* SettingsSubsystem = GI->GetSubsystem<UGameSettingsSubsystem>())
		{
			SettingsSubsystem->PlayButtonClickSound();
		}
	}

	if (OnResumeRequested.IsBound())
	{
		OnResumeRequested.Broadcast();
		return;
	}

	UGameplayStatics::SetGamePaused(this, false);
	RemoveFromParent();
}

void UPauseMenuWidget::HandleRestartCheckpointClicked()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameSettingsSubsystem* SettingsSubsystem = GI->GetSubsystem<UGameSettingsSubsystem>())
		{
			SettingsSubsystem->PlayButtonClickSound();
		}
	}

	CloseSettingsOverlay();
	UGameplayStatics::SetGamePaused(this, false);
	RemoveFromParent();

	if (ALittleGodGameMode* GM = Cast<ALittleGodGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		GM->RestoreToLatestCheckpoint();
		return;
	}

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UCheckpointSubsystem* CheckpointSubsystem = GI->GetSubsystem<UCheckpointSubsystem>())
		{
			CheckpointSubsystem->RestoreLatestCheckpoint();
		}
	}
}

void UPauseMenuWidget::HandleSettingsClicked()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameSettingsSubsystem* SettingsSubsystem = GI->GetSubsystem<UGameSettingsSubsystem>())
		{
			SettingsSubsystem->PlayButtonClickSound();
		}
	}

	OpenSettingsOverlay();
}

void UPauseMenuWidget::HandleMainMenuClicked()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameSettingsSubsystem* SettingsSubsystem = GI->GetSubsystem<UGameSettingsSubsystem>())
		{
			SettingsSubsystem->PlayButtonCancelSound();
		}
	}

	CloseSettingsOverlay();
	UGameplayStatics::SetGamePaused(this, false);
	RemoveFromParent();
	TransitionToTitleLevel();
}

void UPauseMenuWidget::HandleButtonHovered()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameSettingsSubsystem* SettingsSubsystem = GI->GetSubsystem<UGameSettingsSubsystem>())
		{
			SettingsSubsystem->PlayButtonHoverSound();
		}
	}
}

