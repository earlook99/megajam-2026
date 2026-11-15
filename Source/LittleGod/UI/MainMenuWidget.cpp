// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/MainMenuWidget.h"
#include "Checkpoint/CheckpointSubsystem.h"
#include "UI/GameSettingsSubsystem.h"
#include "Components/Button.h"
#include "Engine/GameInstance.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

TSharedRef<SWidget> UNewGameConfirmWidget::RebuildWidget()
{
	return SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
			.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.75f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBox)
				.WidthOverride(560.0f)
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
					.BorderBackgroundColor(FLinearColor(0.06f, 0.06f, 0.08f, 0.96f))
					.Padding(FMargin(36.0f, 32.0f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.0f, 0.0f, 0.0f, 16.0f)
						[
							SNew(STextBlock)
							.Text(NSLOCTEXT("MainMenu", "NewGameWarningTitle", "Start New Game?"))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 24))
							.ColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.85f, 0.35f, 1.0f)))
							.Justification(ETextJustify::Center)
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(0.0f, 0.0f, 0.0f, 28.0f)
						[
							SNew(STextBlock)
							.Text(NSLOCTEXT("MainMenu", "NewGameWarningMessage", "Saved progress already exists.\nStarting a new game will overwrite your current save data."))
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 16))
							.ColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.92f, 0.92f, 1.0f)))
							.Justification(ETextJustify::Center)
							.AutoWrapText(true)
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot()
							.AutoWidth()
							.Padding(0.0f, 0.0f, 20.0f, 0.0f)
							[
								SNew(SBox)
								.WidthOverride(160.0f)
								.HeightOverride(44.0f)
								[
									SNew(SButton)
									.HAlign(HAlign_Center)
									.VAlign(VAlign_Center)
									.OnClicked(FOnClicked::CreateUObject(this, &UNewGameConfirmWidget::HandleConfirmClicked))
									[
										SNew(STextBlock)
										.Text(NSLOCTEXT("MainMenu", "NewGameConfirmButton", "Start New Game"))
										.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
									]
								]
							]
							+ SHorizontalBox::Slot()
							.AutoWidth()
							[
								SNew(SBox)
								.WidthOverride(140.0f)
								.HeightOverride(44.0f)
								[
									SNew(SButton)
									.HAlign(HAlign_Center)
									.VAlign(VAlign_Center)
									.OnClicked(FOnClicked::CreateUObject(this, &UNewGameConfirmWidget::HandleCancelClicked))
									[
										SNew(STextBlock)
										.Text(NSLOCTEXT("MainMenu", "NewGameCancelButton", "Cancel"))
										.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
									]
								]
							]
						]
					]
				]
			]
		];
}

FReply UNewGameConfirmWidget::HandleConfirmClicked()
{
	if (OnConfirmed)
	{
		OnConfirmed();
	}
	return FReply::Handled();
}

FReply UNewGameConfirmWidget::HandleCancelClicked()
{
	if (OnCanceled)
	{
		OnCanceled();
	}
	return FReply::Handled();
}

void UMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameSettingsSubsystem* Settings = GI->GetSubsystem<UGameSettingsSubsystem>())
		{
			USoundBase* MainMenuBGM = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/BGM/BGM_MainMenu.BGM_MainMenu"));
			if (MainMenuBGM)
			{
				Settings->PlayBGM(MainMenuBGM, 1.0f);
			}
		}
	}

	if (StartButton)
	{
		StartButton->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleStartClicked);
		StartButton->OnHovered.AddUniqueDynamic(this, &UMainMenuWidget::HandleButtonHovered);
	}

	if (ContinueButton)
	{
		ContinueButton->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleContinueClicked);
		ContinueButton->OnHovered.AddUniqueDynamic(this, &UMainMenuWidget::HandleButtonHovered);
		RefreshContinueButtonState();
	}

	if (SettingsButton)
	{
		SettingsButton->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleSettingsClicked);
		SettingsButton->OnHovered.AddUniqueDynamic(this, &UMainMenuWidget::HandleButtonHovered);
	}

	if (QuitButton)
	{
		QuitButton->OnClicked.AddUniqueDynamic(this, &UMainMenuWidget::HandleQuitClicked);
		QuitButton->OnHovered.AddUniqueDynamic(this, &UMainMenuWidget::HandleButtonHovered);
	}
}

void UMainMenuWidget::NativeDestruct()
{
	CloseNewGameConfirmDialog();

	if (StartButton)
	{
		StartButton->OnClicked.RemoveDynamic(this, &UMainMenuWidget::HandleStartClicked);
		StartButton->OnHovered.RemoveDynamic(this, &UMainMenuWidget::HandleButtonHovered);
	}

	if (ContinueButton)
	{
		ContinueButton->OnClicked.RemoveDynamic(this, &UMainMenuWidget::HandleContinueClicked);
		ContinueButton->OnHovered.RemoveDynamic(this, &UMainMenuWidget::HandleButtonHovered);
	}

	if (SettingsButton)
	{
		SettingsButton->OnClicked.RemoveDynamic(this, &UMainMenuWidget::HandleSettingsClicked);
		SettingsButton->OnHovered.RemoveDynamic(this, &UMainMenuWidget::HandleButtonHovered);
	}

	if (QuitButton)
	{
		QuitButton->OnClicked.RemoveDynamic(this, &UMainMenuWidget::HandleQuitClicked);
		QuitButton->OnHovered.RemoveDynamic(this, &UMainMenuWidget::HandleButtonHovered);
	}

	Super::NativeDestruct();
}

void UMainMenuWidget::HandleStartClicked()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameSettingsSubsystem* SettingsSubsystem = GI->GetSubsystem<UGameSettingsSubsystem>())
		{
			SettingsSubsystem->PlayButtonClickSound();
		}
	}

	bool bHasExistingSave = false;
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (const UCheckpointSubsystem* CheckpointSubsystem = GameInstance->GetSubsystem<UCheckpointSubsystem>())
		{
			bHasExistingSave = CheckpointSubsystem->HasSavedCheckpoint() || CheckpointSubsystem->HasDiskSave();
		}
	}

	if (bHasExistingSave)
	{
		ShowNewGameConfirmDialog();
		return;
	}

	TransitionToFirstChapter();
}

void UMainMenuWidget::HandleContinueClicked()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameSettingsSubsystem* SettingsSubsystem = GI->GetSubsystem<UGameSettingsSubsystem>())
		{
			SettingsSubsystem->PlayButtonClickSound();
		}
	}

	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UCheckpointSubsystem* CheckpointSubsystem = GameInstance->GetSubsystem<UCheckpointSubsystem>())
		{
			if (!CheckpointSubsystem->HasSavedCheckpoint())
			{
				CheckpointSubsystem->LoadCheckpointsFromDisk();
			}
			if (CheckpointSubsystem->HasSavedCheckpoint())
			{
				CheckpointSubsystem->RestoreLatestCheckpoint();
			}
		}
	}
}

void UMainMenuWidget::HandleSettingsClicked()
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

void UMainMenuWidget::HandleQuitClicked()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameSettingsSubsystem* SettingsSubsystem = GI->GetSubsystem<UGameSettingsSubsystem>())
		{
			SettingsSubsystem->PlayButtonCancelSound();
		}
	}

	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UMainMenuWidget::HandleButtonHovered()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UGameSettingsSubsystem* SettingsSubsystem = GI->GetSubsystem<UGameSettingsSubsystem>())
		{
			SettingsSubsystem->PlayButtonHoverSound();
		}
	}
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
		if (UCheckpointSubsystem* CheckpointSubsystem = GameInstance->GetSubsystem<UCheckpointSubsystem>())
		{
			if (!CheckpointSubsystem->HasSavedCheckpoint())
			{
				CheckpointSubsystem->LoadCheckpointsFromDisk();
			}
			bCanContinue = CheckpointSubsystem->HasSavedCheckpoint();
		}
	}

	ContinueButton->SetIsEnabled(bCanContinue);
}

void UMainMenuWidget::ShowNewGameConfirmDialog()
{
	if (ActiveConfirmDialog && ActiveConfirmDialog->IsInViewport())
	{
		return;
	}

	APlayerController* OwningPlayer = GetOwningPlayer();
	UNewGameConfirmWidget* Dialog = OwningPlayer
		? CreateWidget<UNewGameConfirmWidget>(OwningPlayer, UNewGameConfirmWidget::StaticClass())
		: CreateWidget<UNewGameConfirmWidget>(GetWorld(), UNewGameConfirmWidget::StaticClass());
	if (!Dialog)
	{
		TransitionToFirstChapter();
		return;
	}

	TWeakObjectPtr<UMainMenuWidget> WeakThis(this);
	Dialog->OnConfirmed = [WeakThis]()
	{
		if (UMainMenuWidget* StrongThis = WeakThis.Get())
		{
			StrongThis->CloseNewGameConfirmDialog();
			StrongThis->TransitionToFirstChapter();
		}
	};
	Dialog->OnCanceled = [WeakThis]()
	{
		if (UMainMenuWidget* StrongThis = WeakThis.Get())
		{
			StrongThis->CloseNewGameConfirmDialog();
		}
	};

	ActiveConfirmDialog = Dialog;
	SetVisibility(ESlateVisibility::Collapsed);
	ActiveConfirmDialog->AddToViewport(20);
}

void UMainMenuWidget::CloseNewGameConfirmDialog()
{
	if (ActiveConfirmDialog)
	{
		ActiveConfirmDialog->OnConfirmed = nullptr;
		ActiveConfirmDialog->OnCanceled = nullptr;
		ActiveConfirmDialog->RemoveFromParent();
		ActiveConfirmDialog = nullptr;
		SetVisibility(ESlateVisibility::Visible);
	}
}

