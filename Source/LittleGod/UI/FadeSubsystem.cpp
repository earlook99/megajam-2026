// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/FadeSubsystem.h"
#include "UI/GameSettingsSubsystem.h"
#include "LittleGod.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

void UFadeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	bPendingFadeIn = false;
	bIsFadingOut = false;
	PendingFadeOutAction = nullptr;
}

void UFadeSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FadeOutTimerHandle);
		World->GetTimerManager().ClearTimer(FadeInTimerHandle);
	}

	PendingFadeOutAction = nullptr;
	bIsFadingOut = false;
	bPendingFadeIn = false;

	Super::Deinitialize();
}

void UFadeSubsystem::FadeOut(float Duration, bool bHoldWhenFinished)
{
	if (Duration <= 0.0f)
	{
		Duration = DefaultFadeDuration;
	}

	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UGameSettingsSubsystem* Settings = GameInstance->GetSubsystem<UGameSettingsSubsystem>())
		{
			if (!Settings->IsPlayingRecoveryBGM())
			{
				Settings->StopBGM(Duration);
			}
		}
	}

	if (APlayerCameraManager* CameraManager = GetLocalPlayerCameraManager())
	{
		CameraManager->StartCameraFade(0.0f, 1.0f, Duration, DefaultFadeColor, false, bHoldWhenFinished);
	}

	bPendingFadeIn = true;
	PendingFadeInDuration = Duration;
}

void UFadeSubsystem::FadeIn(float Duration)
{
	if (Duration <= 0.0f)
	{
		Duration = DefaultFadeDuration;
	}

	if (APlayerCameraManager* CameraManager = GetLocalPlayerCameraManager())
	{
		CameraManager->StartCameraFade(1.0f, 0.0f, Duration, DefaultFadeColor, false, false);
	}

	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UGameSettingsSubsystem* Settings = GameInstance->GetSubsystem<UGameSettingsSubsystem>())
		{
			Settings->PlayWindowToggleSound();
		}
	}

	bPendingFadeIn = false;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FadeInTimerHandle);
		World->GetTimerManager().SetTimer(
			FadeInTimerHandle,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				OnFadeInFinished.Broadcast();
			}),
			Duration,
			false
		);
	}
}

void UFadeSubsystem::StartFadeOutWithAction(float Duration, TFunction<void()> OnComplete)
{
	if (Duration <= 0.0f)
	{
		Duration = DefaultFadeDuration;
	}

	UWorld* World = GetWorld();
	APlayerCameraManager* CameraManager = GetLocalPlayerCameraManager();

	if (!World || !CameraManager)
	{
		UE_LOG(LogLittleGod, Log, TEXT("StartFadeOutWithAction: World or CameraManager unavailable; executing action immediately."));
		bPendingFadeIn = true;
		PendingFadeInDuration = Duration;
		if (OnComplete)
		{
			OnComplete();
		}
		return;
	}

	bIsFadingOut = true;
	PendingFadeOutAction = MoveTemp(OnComplete);

	FadeOut(Duration, true);

	World->GetTimerManager().ClearTimer(FadeOutTimerHandle);
	World->GetTimerManager().SetTimer(
		FadeOutTimerHandle,
		this,
		&UFadeSubsystem::HandleFadeOutTimerCompleted,
		Duration,
		false
	);
}

void UFadeSubsystem::NotifyLevelStarted(APlayerController* PlayerController)
{
	bIsFadingOut = false;

	if (!bPendingFadeIn)
	{
		return;
	}

	const float Duration = (PendingFadeInDuration > 0.0f) ? PendingFadeInDuration : DefaultFadeDuration;
	FadeIn(Duration);
}

void UFadeSubsystem::SetPendingFadeIn(bool bEnable, float Duration)
{
	bPendingFadeIn = bEnable;
	PendingFadeInDuration = (Duration > 0.0f) ? Duration : DefaultFadeDuration;
}

void UFadeSubsystem::HandleFadeOutTimerCompleted()
{
	bIsFadingOut = false;
	OnFadeOutFinished.Broadcast();

	if (PendingFadeOutAction)
	{
		TFunction<void()> Action = MoveTemp(PendingFadeOutAction);
		PendingFadeOutAction = nullptr;
		Action();
	}
}

APlayerCameraManager* UFadeSubsystem::GetLocalPlayerCameraManager() const
{
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (const APlayerController* PC = GameInstance->GetFirstLocalPlayerController())
		{
			return PC->PlayerCameraManager;
		}
	}
	return nullptr;
}

