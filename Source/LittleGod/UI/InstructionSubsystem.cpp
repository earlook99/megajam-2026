// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/InstructionSubsystem.h"
#include "UI/InstructionPopupWidget.h"
#include "UI/UISettings.h"
#include "UI/GameSettingsSubsystem.h"
#include "LittleGod.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

void UInstructionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ShownInstructionIds.Empty();
	ActivePopupWidget = nullptr;
}

void UInstructionSubsystem::Deinitialize()
{
	if (ActivePopupWidget)
	{
		ActivePopupWidget->RemoveFromParent();
		ActivePopupWidget = nullptr;
	}
	ShownInstructionIds.Empty();
	Super::Deinitialize();
}

bool UInstructionSubsystem::HasShownInstruction(FName InstructionId) const
{
	if (InstructionId.IsNone())
	{
		return false;
	}
	return ShownInstructionIds.Contains(InstructionId);
}

void UInstructionSubsystem::MarkInstructionShown(FName InstructionId)
{
	if (!InstructionId.IsNone())
	{
		ShownInstructionIds.Add(InstructionId);
	}
}

void UInstructionSubsystem::ResetShownInstructions()
{
	ShownInstructionIds.Empty();
}

bool UInstructionSubsystem::TryShowInstruction(FName InstructionId, const FText& Title, const FText& Description, const FText& ConfirmText, UTexture2D* Illustration)
{
	if (InstructionId.IsNone() || HasShownInstruction(InstructionId))
	{
		return false;
	}

	if (ActivePopupWidget != nullptr)
	{
		// A popup is already visible on screen
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC)
	{
		return false;
	}

	// Mark as shown immediately so rapid overlapping triggers do not fire twice
	MarkInstructionShown(InstructionId);

	bWasGamePausedBeforePopup = UGameplayStatics::IsGamePaused(World);

	ActivePopupWidget = CreateWidget<UInstructionPopupWidget>(PC, UInstructionPopupWidget::StaticClass());
	if (!ActivePopupWidget)
	{
		UE_LOG(LogLittleGod, Error, TEXT("Failed to create UInstructionPopupWidget for '%s'"), *InstructionId.ToString());
		return false;
	}

	ActivePopupWidget->SetupInstruction(InstructionId, Title, Description, ConfirmText, Illustration);
	ActivePopupWidget->OnDismissed.AddUniqueDynamic(this, &UInstructionSubsystem::HandlePopupDismissed);

	// Display on top of gameplay and HUD
	ActivePopupWidget->AddToPlayerScreen(150);

	// Pause game and direct input to UI
	UGameplayStatics::SetGamePaused(World, true);

	FInputModeGameAndUI InputMode;
	InputMode.SetWidgetToFocus(ActivePopupWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(InputMode);
	PC->bShowMouseCursor = true;
	ActivePopupWidget->SetFocus();

	// Optional SFX cue
	if (const UUISettings* UISettings = GetDefault<UUISettings>())
	{
		USoundBase* Sound = UISettings->UIPopupSound.LoadSynchronous();
		if (!Sound)
		{
			Sound = UISettings->DefaultInteractSound.LoadSynchronous();
		}

		if (Sound)
		{
			UGameplayStatics::PlaySound2D(World, Sound);
		}
	}

	OnInstructionTriggered.Broadcast(InstructionId);
	UE_LOG(LogLittleGod, Log, TEXT("Instruction popup displayed: %s"), *InstructionId.ToString());
	return true;
}

void UInstructionSubsystem::HandlePopupDismissed(FName DismissedInstructionId)
{
	ActivePopupWidget = nullptr;

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (UGameInstance* GI = World->GetGameInstance())
	{
		if (UGameSettingsSubsystem* Settings = GI->GetSubsystem<UGameSettingsSubsystem>())
		{
			Settings->PlayWindowCloseSound();
		}
	}

	APlayerController* PC = World->GetFirstPlayerController();
	if (PC)
	{
		FInputModeGameOnly GameInputMode;
		PC->SetInputMode(GameInputMode);
		PC->bShowMouseCursor = false;
	}

	if (!bWasGamePausedBeforePopup)
	{
		UGameplayStatics::SetGamePaused(World, false);
	}

	OnInstructionDismissed.Broadcast(DismissedInstructionId);
	UE_LOG(LogLittleGod, Log, TEXT("Instruction popup dismissed: %s"), *DismissedInstructionId.ToString());
}

