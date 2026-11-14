// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/PauseMenuWidget.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Blueprint/WidgetTree.h"
#include "LittleGodGameMode.h"
#include "Checkpoint/CheckpointSubsystem.h"
#include "Kismet/GameplayStatics.h"

void UPauseMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (ResumeButton)
	{
		ResumeButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleResumeClicked);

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

					// Determine position right after ResumeButton
					const int32 ResumeIndex = VBox->GetChildIndex(ResumeButton);
					const UVerticalBoxSlot* ResumeSlot = Cast<UVerticalBoxSlot>(ResumeButton->Slot);
					UVerticalBoxSlot* NewSlot = VBox->AddChildToVerticalBox(NewButton);
					if (NewSlot && ResumeSlot)
					{
						NewSlot->SetPadding(ResumeSlot->GetPadding());
						NewSlot->SetHorizontalAlignment(ResumeSlot->GetHorizontalAlignment());
						NewSlot->SetVerticalAlignment(ResumeSlot->GetVerticalAlignment());
					}

					// Shift position into the vertical box right below Resume
					if (ResumeIndex != INDEX_NONE && ResumeIndex + 1 < VBox->GetChildrenCount() - 1)
					{
						// Reorder children so NewButton appears right after ResumeButton
						TArray<UWidget*> AllChildren = VBox->GetAllChildren();
						VBox->ClearChildren();
						for (int32 i = 0; i < AllChildren.Num(); ++i)
						{
							if (AllChildren[i] == NewButton)
							{
								continue;
							}
							VBox->AddChildToVerticalBox(AllChildren[i]);
							if (i == ResumeIndex)
							{
								UVerticalBoxSlot* InsertedSlot = VBox->AddChildToVerticalBox(NewButton);
								if (InsertedSlot && ResumeSlot)
								{
									InsertedSlot->SetPadding(ResumeSlot->GetPadding());
									InsertedSlot->SetHorizontalAlignment(ResumeSlot->GetHorizontalAlignment());
									InsertedSlot->SetVerticalAlignment(ResumeSlot->GetVerticalAlignment());
								}
							}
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
	}

	if (SettingsButton)
	{
		SettingsButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleSettingsClicked);
	}

	if (MainMenuButton)
	{
		MainMenuButton->OnClicked.AddUniqueDynamic(this, &UPauseMenuWidget::HandleMainMenuClicked);
	}
}

void UPauseMenuWidget::NativeDestruct()
{
	if (ResumeButton)
	{
		ResumeButton->OnClicked.RemoveDynamic(this, &UPauseMenuWidget::HandleResumeClicked);
	}

	if (RestartCheckpointButton)
	{
		RestartCheckpointButton->OnClicked.RemoveDynamic(this, &UPauseMenuWidget::HandleRestartCheckpointClicked);
	}

	if (SettingsButton)
	{
		SettingsButton->OnClicked.RemoveDynamic(this, &UPauseMenuWidget::HandleSettingsClicked);
	}

	if (MainMenuButton)
	{
		MainMenuButton->OnClicked.RemoveDynamic(this, &UPauseMenuWidget::HandleMainMenuClicked);
	}

	Super::NativeDestruct();
}

void UPauseMenuWidget::HandleResumeClicked()
{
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
	OpenSettingsOverlay();
}

void UPauseMenuWidget::HandleMainMenuClicked()
{
	CloseSettingsOverlay();
	UGameplayStatics::SetGamePaused(this, false);
	RemoveFromParent();
	TransitionToTitleLevel();
}

