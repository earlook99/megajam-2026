// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FadeSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnFadeFinishedSignature);

/**
 * GameInstance subsystem that manages screen fades and BGM ducking across level transitions.
 */
UCLASS()
class LITTLEGOD_API UFadeSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Fades the screen out to black and stops BGM. */
	UFUNCTION(BlueprintCallable, Category = "Fade")
	void FadeOut(float Duration = 1.0f, bool bHoldWhenFinished = true);

	/** Fades the screen in from black. */
	UFUNCTION(BlueprintCallable, Category = "Fade")
	void FadeIn(float Duration = 1.0f);

	/**
	 * C++ helper: fades out the screen to black, stops BGM, and invokes OnComplete when fade finishes.
	 * If Duration <= 0 or CameraManager is unavailable, executes OnComplete immediately.
	 */
	void StartFadeOutWithAction(float Duration, TFunction<void()> OnComplete);

	/** Called by the local PlayerController on BeginPlay to execute pending fade-in if queued. */
	void NotifyLevelStarted(APlayerController* PlayerController);

	/** Sets whether the next level load should automatically fade in. */
	UFUNCTION(BlueprintCallable, Category = "Fade")
	void SetPendingFadeIn(bool bEnable, float Duration = 1.0f);

	/** Returns true if a fade-out is currently running. */
	UFUNCTION(BlueprintPure, Category = "Fade")
	bool IsFadingOut() const { return bIsFadingOut; }

	/** Broadcast when fade-out finishes. */
	UPROPERTY(BlueprintAssignable, Category = "Fade")
	FOnFadeFinishedSignature OnFadeOutFinished;

	/** Broadcast when fade-in finishes. */
	UPROPERTY(BlueprintAssignable, Category = "Fade")
	FOnFadeFinishedSignature OnFadeInFinished;

private:
	void HandleFadeOutTimerCompleted();
	class APlayerCameraManager* GetLocalPlayerCameraManager() const;

	UPROPERTY(EditAnywhere, Category = "Fade")
	float DefaultFadeDuration = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Fade")
	FLinearColor DefaultFadeColor = FLinearColor::Black;

	bool bPendingFadeIn = false;
	float PendingFadeInDuration = 1.0f;
	bool bIsFadingOut = false;

	FTimerHandle FadeOutTimerHandle;
	FTimerHandle FadeInTimerHandle;
	TFunction<void()> PendingFadeOutAction;
};

