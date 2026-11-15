// Copyright Epic Games, Inc. All Rights Reserved.


#include "LittleGodPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "InputMappingContext.h"
#include "InputCoreTypes.h"
#include "Blueprint/UserWidget.h"
#include "Chapter/ChapterSettings.h"
#include "Kismet/GameplayStatics.h"
#include "LittleGod.h"
#include "UI/PauseMenuWidget.h"
#include "UI/FadeSubsystem.h"
#include "UI/GameSettingsSubsystem.h"
#include "UI/UISettings.h"
#include "UI/ObjectiveSubsystem.h"
#include "UI/ObjectiveWidget.h"
#include "Story/StorySequenceSubsystem.h"
#include "Widgets/Input/SVirtualJoystick.h"

namespace
{
	const TCHAR* DefaultMainMenuWidgetPath = TEXT("/Game/Game/UI/WBP_MainMenu.WBP_MainMenu_C");
	const TCHAR* DefaultPauseMenuWidgetPath = TEXT("/Game/Game/UI/WBP_PauseMenu.WBP_PauseMenu_C");
}

void ALittleGodPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalPlayerController())
	{
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UGameSettingsSubsystem* Settings = GI->GetSubsystem<UGameSettingsSubsystem>())
			{
				Settings->NotifyLevelStarted(GetWorld());
			}
		}

		if (UFadeSubsystem* FadeSubsystem = GetGameInstance() ? GetGameInstance()->GetSubsystem<UFadeSubsystem>() : nullptr)
		{
			FadeSubsystem->NotifyLevelStarted(this);
		}

		if (IsTitleLevel())
		{
			const UUISettings* UISettings = GetDefault<UUISettings>();
			const TSoftClassPtr<UUserWidget> EmptyClass;
			TSubclassOf<UUserWidget> MenuClass = ResolveMenuWidgetClass(
				MainMenuWidgetClass,
				UISettings ? UISettings->MainMenuWidgetClass : EmptyClass,
				DefaultMainMenuWidgetPath
			);

			if (MenuClass)
			{
				MainMenuWidget = CreateWidget<UUserWidget>(this, MenuClass);
				if (MainMenuWidget)
				{
					MainMenuWidget->AddToPlayerScreen(0);
					FInputModeUIOnly InputMode;
					InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
					SetInputMode(InputMode);
					bShowMouseCursor = true;
				}
			}
			return;
		}

		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());

		TSubclassOf<UUserWidget> WidgetClassToSpawn = SuspicionBarWidgetClass;
		if (!WidgetClassToSpawn)
		{
			WidgetClassToSpawn = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Game/UI/WBP_SuspicionBar.WBP_SuspicionBar_C"));
		}

		if (WidgetClassToSpawn)
		{
			SuspicionBarWidget = CreateWidget<UUserWidget>(this, WidgetClassToSpawn);
			if (SuspicionBarWidget)
			{
				SuspicionBarWidget->AddToPlayerScreen(0);
			}
			else
			{
				UE_LOG(LogLittleGod, Error, TEXT("Could not spawn suspicion bar widget."));
			}
		}
	}

	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogLittleGod, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void ALittleGodPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	UpdateStoryHUDVisibility();
}

void ALittleGodPlayerController::UpdateStoryHUDVisibility()
{
	const UStorySequenceSubsystem* Sequences = GetWorld() ? GetWorld()->GetSubsystem<UStorySequenceSubsystem>() : nullptr;
	if (Sequences && Sequences->IsSequenceActive())
	{
		// Checked every frame so a panel created during the sequence (e.g. a first objective) is hidden too.
		HideForStory(SuspicionBarWidget);
		if (const UObjectiveSubsystem* Objectives = GetWorld()->GetSubsystem<UObjectiveSubsystem>())
		{
			HideForStory(Objectives->GetObjectiveWidget());
		}
		return;
	}

	for (const TPair<TWeakObjectPtr<UUserWidget>, ESlateVisibility>& Hidden : StoryHiddenWidgets)
	{
		if (UUserWidget* Widget = Hidden.Key.Get())
		{
			Widget->SetVisibility(Hidden.Value);
		}
	}
	StoryHiddenWidgets.Reset();
}

void ALittleGodPlayerController::HideForStory(UUserWidget* Widget)
{
	if (!Widget || StoryHiddenWidgets.Contains(Widget))
	{
		return;
	}

	StoryHiddenWidgets.Add(Widget, Widget->GetVisibility());
	Widget->SetVisibility(ESlateVisibility::Collapsed);
}

void ALittleGodPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		if (InputComponent)
		{
			FInputKeyBinding& EscPauseBinding = InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ALittleGodPlayerController::TogglePauseMenu);
			EscPauseBinding.bExecuteWhenPaused = true;

			FInputKeyBinding& KeyPPauseBinding = InputComponent->BindKey(EKeys::P, IE_Pressed, this, &ALittleGodPlayerController::TogglePauseMenu);
			KeyPPauseBinding.bExecuteWhenPaused = true;
		}

		// Add Input Mapping Contexts
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
}

bool ALittleGodPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

bool ALittleGodPlayerController::IsTitleLevel() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const FName CurrentLevelName(*UGameplayStatics::GetCurrentLevelName(World, true));
	const UChapterSettings* ChapterSettings = GetDefault<UChapterSettings>();
	if (ChapterSettings && !ChapterSettings->TitleLevelName.IsNone())
	{
		return CurrentLevelName == ChapterSettings->TitleLevelName;
	}

	const UUISettings* UISettings = GetDefault<UUISettings>();
	const FName FallbackTitle = (UISettings && !UISettings->FallbackTitleLevelName.IsNone())
		? UISettings->FallbackTitleLevelName
		: FName(TEXT("L_MainMenu"));

	return CurrentLevelName == FallbackTitle;
}

void ALittleGodPlayerController::TogglePauseMenu()
{
	if (IsTitleLevel())
	{
		return;
	}

	if (PauseMenuWidget && PauseMenuWidget->IsInViewport())
	{
		ClosePauseMenu();
	}
	else
	{
		OpenPauseMenu();
	}
}

void ALittleGodPlayerController::OpenPauseMenu()
{
	if (!IsLocalPlayerController() || IsTitleLevel())
	{
		return;
	}

	if (!PauseMenuWidget)
	{
		const UUISettings* UISettings = GetDefault<UUISettings>();
		const TSoftClassPtr<UUserWidget> EmptyClass;
		TSubclassOf<UUserWidget> MenuClass = ResolveMenuWidgetClass(
			PauseMenuWidgetClass,
			UISettings ? UISettings->PauseMenuWidgetClass : EmptyClass,
			DefaultPauseMenuWidgetPath
		);

		if (!MenuClass)
		{
			UE_LOG(LogLittleGod, Warning, TEXT("OpenPauseMenu failed: PauseMenuWidgetClass could not be resolved."));
			return;
		}

		PauseMenuWidget = CreateWidget<UUserWidget>(this, MenuClass);
		if (UPauseMenuWidget* PauseMenu = Cast<UPauseMenuWidget>(PauseMenuWidget))
		{
			PauseMenu->OnResumeRequested.AddUniqueDynamic(this, &ALittleGodPlayerController::HandlePauseResumeRequested);
		}
	}

	if (PauseMenuWidget && !PauseMenuWidget->IsInViewport())
	{
		PauseMenuWidget->AddToPlayerScreen(5);
	}

	UGameplayStatics::SetGamePaused(this, true);

	FInputModeGameAndUI InputMode;
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	bShowMouseCursor = true;
}

void ALittleGodPlayerController::ClosePauseMenu()
{
	if (PauseMenuWidget)
	{
		if (UPauseMenuWidget* PauseMenu = Cast<UPauseMenuWidget>(PauseMenuWidget))
		{
			PauseMenu->OnResumeRequested.RemoveDynamic(this, &ALittleGodPlayerController::HandlePauseResumeRequested);
		}
		PauseMenuWidget->RemoveFromParent();
		PauseMenuWidget = nullptr;
	}

	UGameplayStatics::SetGamePaused(this, false);
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
}

void ALittleGodPlayerController::HandlePauseResumeRequested()
{
	ClosePauseMenu();
}

TSubclassOf<UUserWidget> ALittleGodPlayerController::ResolveMenuWidgetClass(
	TSubclassOf<UUserWidget> OverrideClass,
	const TSoftClassPtr<UUserWidget>& SettingsClass,
	const TCHAR* DefaultPath) const
{
	if (OverrideClass)
	{
		return OverrideClass;
	}

	if (UClass* LoadedSettingsClass = SettingsClass.LoadSynchronous())
	{
		return LoadedSettingsClass;
	}

	return LoadClass<UUserWidget>(nullptr, DefaultPath);
}
