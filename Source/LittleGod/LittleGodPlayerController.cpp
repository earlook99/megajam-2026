// Copyright Epic Games, Inc. All Rights Reserved.


#include "LittleGodPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Blueprint/UserWidget.h"
#include "LittleGod.h"
#include "Widgets/Input/SVirtualJoystick.h"

void ALittleGodPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalPlayerController())
	{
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

void ALittleGodPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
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
