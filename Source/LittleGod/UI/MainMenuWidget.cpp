// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/MainMenuWidget.h"
#include "UI/LittleGodUIStyle.h"
#include "Checkpoint/CheckpointSubsystem.h"
#include "UI/GameSettingsSubsystem.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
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
	using namespace LittleGodUI;

	// The card sizes to its text, so the message only breaks at its own line break.
	return SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SNew(SBorder)
			.BorderImage(DimBrush())
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBorder)
				.BorderImage(PanelBrush())
				.Padding(FMargin(44.0f, 32.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					.HAlign(HAlign_Center)
					.Padding(0.0f, 0.0f, 0.0f, 14.0f)
					[
						SNew(STextBlock)
						.Text(NSLOCTEXT("MainMenu", "NewGameWarningTitle", "Start New Game?"))
						.Font(Font(ETextSize::Head, EWeight::SemiBold))
						.ColorAndOpacity(FSlateColor(Coral()))
						.Justification(ETextJustify::Center)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.HAlign(HAlign_Center)
					.Padding(0.0f, 0.0f, 0.0f, 28.0f)
					[
						SNew(STextBlock)
						.Text(NSLOCTEXT("MainMenu", "NewGameWarningMessage", "Saved progress already exists.\nStarting a new game will overwrite your current save data."))
						.Font(Font(ETextSize::Body))
						.ColorAndOpacity(FSlateColor(Ink()))
						.Justification(ETextJustify::Center)
						.LineHeightPercentage(1.15f)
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
							MakeButton(NSLOCTEXT("MainMenu", "NewGameConfirmButton", "Start New Game"),
								FOnClicked::CreateUObject(this, &UNewGameConfirmWidget::HandleConfirmClicked), 170.0f)
						]
						+ SHorizontalBox::Slot()
						.AutoWidth()
						[
							MakeButton(NSLOCTEXT("MainMenu", "NewGameCancelButton", "Cancel"),
								FOnClicked::CreateUObject(this, &UNewGameConfirmWidget::HandleCancelClicked), 170.0f)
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

void UMainMenuWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	using namespace LittleGodUI;
	if (TitleText)
	{
		TitleText->SetFont(OutlinedFont(ETextSize::Display, EWeight::SemiBold, Line(), 3));
		TitleText->SetColorAndOpacity(FSlateColor(TitleFill()));
		TitleText->SetShadowColorAndOpacity(FLinearColor::Transparent);
	}
	StyleMenuButtons({ StartButton.Get(), ContinueButton.Get(), SettingsButton.Get(), QuitButton.Get() });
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

	AddMenuHoverMarkers({ StartButton.Get(), ContinueButton.Get(), SettingsButton.Get(), QuitButton.Get() }, 240.0f);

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

