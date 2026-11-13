// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameSettingsSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAudioVolumeChangedSignature, float, NewBGMVolume, float, NewSFXVolume);

/**
 * GameInstance subsystem managing user audio settings (BGM / SFX volumes)
 * with persistence in GameUserSettings.ini and SoundMix runtime application.
 */
UCLASS()
class LITTLEGOD_API UGameSettingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Sets the BGM volume (clamped 0..1), applies it immediately, and saves settings. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void SetBGMVolume(float NewVolume);

	/** Sets the SFX volume (clamped 0..1), applies it immediately, and saves settings. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void SetSFXVolume(float NewVolume);

	/** Returns the current BGM volume (0..1). */
	UFUNCTION(BlueprintPure, Category = "Settings|Audio")
	float GetBGMVolume() const { return BGMVolume; }

	/** Returns the current SFX volume (0..1). */
	UFUNCTION(BlueprintPure, Category = "Settings|Audio")
	float GetSFXVolume() const { return SFXVolume; }

	/** Applies the current BGM and SFX volumes to the active world's audio device. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void ApplyAudioSettings();

	/** Saves current settings to GameUserSettings.ini. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void SaveSettings();

	/** Loads settings from GameUserSettings.ini. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void LoadSettings();

	/** Broadcast whenever BGM or SFX volume changes. */
	UPROPERTY(BlueprintAssignable, Category = "Settings|Audio")
	FOnAudioVolumeChangedSignature OnAudioVolumeChanged;

private:
	void ApplyClassVolume(class USoundMix* SoundMix, class USoundClass* SoundClass, float Volume);
	void HandlePostWorldInitialization(UWorld* World, const UWorld::InitializationValues IVS);

	float BGMVolume = 1.0f;
	float SFXVolume = 1.0f;

	FDelegateHandle PostWorldInitHandle;
};

