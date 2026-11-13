// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/MainMenuWidget.h"
#include "Checkpoint/CheckpointSubsystem.h"
#include "Components/Button.h"
#include "Engine/GameInstance.h"
#include "Kismet/KismetSystemLibrary.h"

void UMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (StartButton)
	{
		StartButton->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleStartClicked);
	}

	if (ContinueButton)
	{
		ContinueButton->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleContinueClicked);
		RefreshContinueButtonState();
	}

	if (SettingsButton)
	{
		SettingsButton->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleSettingsClicked);
	}

	if (QuitButton)
	{
		QuitButton->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleQuitClicked);
	}
}

void UMainMenuWidget::NativeDestruct()
{
	if (StartButton)
	{
		StartButton->OnClicked.RemoveDynamic(this, &UMainMenuWidget::HandleStartClicked);
	}

	if (ContinueButton)
	{
		ContinueButton->OnClicked.RemoveDynamic(this, &UMainMenuWidget::HandleContinueClicked);
	}

	if (SettingsButton)
	{
		SettingsButton->OnClicked.RemoveDynamic(this, &UMainMenuWidget::HandleSettingsClicked);
	}

	if (QuitButton)
	{
		QuitButton->OnClicked.RemoveDynamic(this, &UMainMenuWidget::HandleQuitClicked);
	}

	Super::NativeDestruct();
}

void UMainMenuWidget::HandleStartClicked()
{
	TransitionToFirstChapter();
}

void UMainMenuWidget::HandleContinueClicked()
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UCheckpointSubsystem* CheckpointSubsystem = GameInstance->GetSubsystem<UCheckpointSubsystem>())
		{
			if (CheckpointSubsystem->HasSavedCheckpoint())
			{
				CheckpointSubsystem->RestoreLatestCheckpoint();
			}
		}
	}
}

void UMainMenuWidget::HandleSettingsClicked()
{
	OpenSettingsOverlay();
}

void UMainMenuWidget::HandleQuitClicked()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UMainMenuWidget::RefreshContinueButtonState()
{
	if (!ContinueButton)
	{
		return;
	}

	bool bCanContinue = false;
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (const UCheckpointSubsystem* CheckpointSubsystem = GameInstance->GetSubsystem<UCheckpointSubsystem>())
		{
			bCanContinue = CheckpointSubsystem->HasSavedCheckpoint();
		}
	}

	ContinueButton->SetIsEnabled(bCanContinue);
}

