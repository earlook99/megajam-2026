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

	/** Plays or cross-fades into the given background music asset. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void PlayBGM(USoundBase* InSound, float FadeInDuration = 1.0f);

	/** Stops current background music with optional fade-out. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void StopBGM(float FadeOutDuration = 1.0f);

	/** Returns the currently playing or requested BGM asset. */
	UFUNCTION(BlueprintPure, Category = "Settings|Audio")
	USoundBase* GetCurrentBGM() const { return CurrentBGMSound; }

	/** Returns true if background music is currently playing. */
	UFUNCTION(BlueprintPure, Category = "Settings|Audio")
	bool IsBGMPlaying() const;

	/** Broadcast whenever BGM or SFX volume changes. */
	UPROPERTY(BlueprintAssignable, Category = "Settings|Audio")
	FOnAudioVolumeChangedSignature OnAudioVolumeChanged;

	/** Plays the configured UI button click SFX (from LittleGod UI settings). */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void PlayButtonClickSound();

	/** Plays the configured UI button hover / focus SFX. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void PlayButtonHoverSound();

	/** Plays the configured UI cancel / back SFX. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void PlayButtonCancelSound();

	/** Plays the configured puzzle / objective complete notification SFX. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void PlayObjectiveCompleteSound();

private:
	void ApplyClassVolume(class USoundMix* SoundMix, class USoundClass* SoundClass, float Volume);
	void HandlePostWorldInitialization(UWorld* World, const UWorld::InitializationValues IVS);

	UFUNCTION()
	void HandleDialogueStarted();

	UFUNCTION()
	void HandleDialogueEnded();

	void BindDialogueSubsystem(UWorld* World);
	void UnbindDialogueSubsystem();
	class USoundMix* ResolveDialogueSoundMix() const;

	float BGMVolume = 1.0f;
	float SFXVolume = 1.0f;

	bool bDialogueDuckingActive = false;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveBGMComponent = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> CurrentBGMSound = nullptr;

	TWeakObjectPtr<class UDialogueSubsystem> BoundDialogueSubsystem;

	FDelegateHandle PostWorldInitHandle;
};

