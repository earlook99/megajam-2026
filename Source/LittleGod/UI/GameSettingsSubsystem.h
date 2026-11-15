// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameSettingsSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAudioVolumeChangedSignature, float, NewBGMVolume, float, NewSFXVolume);

/** Which level's random bird chirps are playing. */
enum class EBirdChirpMode : uint8
{
	Off,
	/** Sun chapter: chirps thin out as the sun sets and stop once it has set. */
	SunStage,
	/** Snow chapter: chirps once spring has come. */
	Spring,
};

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

	/** Sets the Footstep volume (clamped 0..1), applies it immediately, and saves settings. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void SetFootstepVolume(float NewVolume);

	/** Sets the Ambience volume (clamped 0..1), applies it immediately, and saves settings. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void SetAmbienceVolume(float NewVolume);

	/** Sets the Voice volume (clamped 0..1), applies it immediately, and saves settings. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void SetVoiceVolume(float NewVolume);

	/** Returns the current BGM volume (0..1). */
	UFUNCTION(BlueprintPure, Category = "Settings|Audio")
	float GetBGMVolume() const { return BGMVolume; }

	/** Returns the current SFX volume (0..1). */
	UFUNCTION(BlueprintPure, Category = "Settings|Audio")
	float GetSFXVolume() const { return SFXVolume; }

	/** Returns the current Footstep volume (0..1). */
	UFUNCTION(BlueprintPure, Category = "Settings|Audio")
	float GetFootstepVolume() const { return FootstepVolume; }

	/** Returns the current Ambience volume (0..1). */
	UFUNCTION(BlueprintPure, Category = "Settings|Audio")
	float GetAmbienceVolume() const { return AmbienceVolume; }

	/** Returns the current Voice volume (0..1). */
	UFUNCTION(BlueprintPure, Category = "Settings|Audio")
	float GetVoiceVolume() const { return VoiceVolume; }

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

	/** Plays a short chapter recovery track across transitions without interrupting it with subsequent level BGM until finished. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void PlayRecoveryBGM(USoundBase* InRecoverySound);

	/** Returns true if a chapter recovery track is currently playing. */
	UFUNCTION(BlueprintPure, Category = "Settings|Audio")
	bool IsPlayingRecoveryBGM() const { return bIsPlayingRecoveryBGM; }

	/**
	 * Called when a level has started play to apply audio settings and start level BGM/ambience.
	 * Call it from BeginPlay, not world initialization: a PIE world gets its audio device only after it initializes,
	 * and a sound started before that stays silent while still reporting itself as playing.
	 */
	void NotifyLevelStarted(UWorld* World);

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

	/** Plays the configured UI volume slider adjustment SFX. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void PlaySliderSound(float SliderValue = 0.5f);

	/** Plays the configured window open / toggle SFX. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void PlayWindowToggleSound();

	/** Plays the configured window close / dismiss SFX. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Audio")
	void PlayWindowCloseSound();

	/** Crossfades Sun chapter daytime ambience to evening crickets as sunset stages progress. */
	void UpdateSunAmbienceByStage(int32 Stage, int32 MaxStages = 3, float BlendDuration = 2.0f);

	/** Plays a 3D world SFX at Location with distance attenuation and spatialization around the player pawn. */
	static void PlayWorldSoundAtLocation(const UObject* WorldContextObject, USoundBase* Sound, const FVector& Location, float VolumeMultiplier = 1.0f, float PitchMultiplier = 1.0f, float MaxDistance = 1400.0f);

private:
	void ApplyClassVolume(class USoundMix* SoundMix, class USoundClass* SoundClass, float Volume);

	UFUNCTION()
	void HandleDialogueStarted();

	UFUNCTION()
	void HandleDialogueEnded();

	void BindDialogueSubsystem(UWorld* World);
	void UnbindDialogueSubsystem();
	class USoundMix* ResolveDialogueSoundMix() const;

	float BGMVolume = 1.0f;
	float SFXVolume = 1.0f;
	float FootstepVolume = 1.0f;
	float AmbienceVolume = 1.0f;
	float VoiceVolume = 1.0f;

	FTimerHandle BirdChirpTimerHandle;
	int32 CurrentSunStage = 0;
	int32 TotalSunStages = 3;

	/** World the sun stage was last reported for. AStoryLightStages can report it before the level's ambience starts. */
	TWeakObjectPtr<UWorld> SunStageWorld;

	/** Day and cricket fade levels for the current sun stage. */
	void GetSunAmbienceLevels(float& OutDayLevel, float& OutCricketLevel) const;

	EBirdChirpMode BirdChirpMode = EBirdChirpMode::Off;

	bool AreBirdChirpsActive() const;
	void ScheduleNextBirdChirp();
	void PlayRandomBirdChirp();

	/** Starts the Snow chapter's spring chirps when the spring flag is set during play. */
	UFUNCTION()
	void HandleStoryFlagChanged(FName Flag, bool bNewValue);

	TWeakObjectPtr<class UStoryStateSubsystem> BoundStoryState;

	bool bDialogueDuckingActive = false;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveBGMComponent = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> AmbienceAudioComponent = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> SecondaryAmbienceComponent = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> CurrentBGMSound = nullptr;

	void UpdateLevelAmbience(UWorld* World);
	void UpdateLevelBGM(UWorld* World);

	UFUNCTION()
	void HandleRecoveryBGMFinished();

	bool bIsPlayingRecoveryBGM = false;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> PendingLevelBGM = nullptr;

	TWeakObjectPtr<class UDialogueSubsystem> BoundDialogueSubsystem;
};

