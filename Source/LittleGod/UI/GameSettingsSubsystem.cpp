// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/GameSettingsSubsystem.h"
#include "UI/UISettings.h"
#include "Story/DialogueSubsystem.h"
#include "Story/StoryStateSubsystem.h"
#include "VFX/ScentTrailActor.h"
#include "VFX/DreamAuraActor.h"
#include "LittleGod.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "Sound/SoundAttenuation.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

namespace
{
	const TCHAR* AudioSettingsSection = TEXT("LittleGod.AudioSettings");
	const TCHAR* BGMVolumeKey = TEXT("BGMVolume");
	const TCHAR* SFXVolumeKey = TEXT("SFXVolume");
	const TCHAR* FootstepVolumeKey = TEXT("FootstepVolume");
	const TCHAR* AmbienceVolumeKey = TEXT("AmbienceVolume");
	const TCHAR* VoiceVolumeKey = TEXT("VoiceVolume");

	const TCHAR* DefaultMasterSoundMixPath = TEXT("/Game/Game/Audio/SM_Master.SM_Master");
	const TCHAR* DefaultDialogueSoundMixPath = TEXT("/Game/Game/Audio/SM_DialogueDucking.SM_DialogueDucking");
	const TCHAR* DefaultBGMSoundClassPath = TEXT("/Game/Game/Audio/SC_BGM.SC_BGM");
	const TCHAR* DefaultSFXSoundClassPath = TEXT("/Game/Game/Audio/SC_SFX.SC_SFX");

	// Set by L_Snow's WeatherRecovery (FinishEffect) once the snowman is finished and the spring blend has played.
	const FName SnowSpringFlag(TEXT("Snow_SpringCame"));
}

void UGameSettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UStoryStateSubsystem* Story = Collection.InitializeDependency<UStoryStateSubsystem>())
	{
		Story->OnFlagChanged.AddDynamic(this, &UGameSettingsSubsystem::HandleStoryFlagChanged);
		BoundStoryState = Story;
	}

	LoadSettings();
	ApplyAudioSettings();
	BindDialogueSubsystem(GetWorld());
}

void UGameSettingsSubsystem::Deinitialize()
{
	UnbindDialogueSubsystem();

	if (UStoryStateSubsystem* Story = BoundStoryState.Get())
	{
		Story->OnFlagChanged.RemoveDynamic(this, &UGameSettingsSubsystem::HandleStoryFlagChanged);
	}
	BoundStoryState.Reset();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BirdChirpTimerHandle);
	}

	if (ActiveBGMComponent)
	{
		ActiveBGMComponent->OnAudioFinished.RemoveDynamic(this, &UGameSettingsSubsystem::HandleRecoveryBGMFinished);
		ActiveBGMComponent->Stop();
		ActiveBGMComponent = nullptr;
	}

	bIsPlayingRecoveryBGM = false;
	PendingLevelBGM = nullptr;

	Super::Deinitialize();
}

void UGameSettingsSubsystem::SetBGMVolume(float NewVolume)
{
	BGMVolume = FMath::Clamp(NewVolume, 0.0f, 1.0f);
	ApplyAudioSettings();
	SaveSettings();
	OnAudioVolumeChanged.Broadcast(BGMVolume, SFXVolume);
}

void UGameSettingsSubsystem::SetSFXVolume(float NewVolume)
{
	SFXVolume = FMath::Clamp(NewVolume, 0.0f, 1.0f);
	ApplyAudioSettings();
	if (AmbienceAudioComponent)
	{
		AmbienceAudioComponent->SetVolumeMultiplier(AmbienceVolume * SFXVolume * 0.45f);
	}
	if (SecondaryAmbienceComponent)
	{
		SecondaryAmbienceComponent->SetVolumeMultiplier(AmbienceVolume * SFXVolume * 0.45f);
	}
	SaveSettings();
	OnAudioVolumeChanged.Broadcast(BGMVolume, SFXVolume);
}

void UGameSettingsSubsystem::SetFootstepVolume(float NewVolume)
{
	FootstepVolume = FMath::Clamp(NewVolume, 0.0f, 1.0f);
	SaveSettings();
}

void UGameSettingsSubsystem::SetAmbienceVolume(float NewVolume)
{
	AmbienceVolume = FMath::Clamp(NewVolume, 0.0f, 1.0f);
	if (AmbienceAudioComponent)
	{
		AmbienceAudioComponent->SetVolumeMultiplier(AmbienceVolume * SFXVolume * 0.45f);
	}
	if (SecondaryAmbienceComponent)
	{
		SecondaryAmbienceComponent->SetVolumeMultiplier(AmbienceVolume * SFXVolume * 0.45f);
	}
	SaveSettings();
}

void UGameSettingsSubsystem::SetVoiceVolume(float NewVolume)
{
	VoiceVolume = FMath::Clamp(NewVolume, 0.0f, 1.0f);
	SaveSettings();
}

void UGameSettingsSubsystem::ApplyAudioSettings()
{
	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return;
	}

	const UUISettings* UISettings = GetDefault<UUISettings>();

	USoundMix* SoundMix = UISettings ? UISettings->MasterSoundMix.LoadSynchronous() : nullptr;
	if (!SoundMix)
	{
		SoundMix = LoadObject<USoundMix>(nullptr, DefaultMasterSoundMixPath);
	}

	if (!SoundMix)
	{
		return;
	}

	USoundClass* BGMClass = UISettings ? UISettings->BGMSoundClass.LoadSynchronous() : nullptr;
	if (!BGMClass)
	{
		BGMClass = LoadObject<USoundClass>(nullptr, DefaultBGMSoundClassPath);
	}

	USoundClass* SFXClass = UISettings ? UISettings->SFXSoundClass.LoadSynchronous() : nullptr;
	if (!SFXClass)
	{
		SFXClass = LoadObject<USoundClass>(nullptr, DefaultSFXSoundClassPath);
	}

	UGameplayStatics::PushSoundMixModifier(World, SoundMix);
	ApplyClassVolume(SoundMix, BGMClass, BGMVolume);
	ApplyClassVolume(SoundMix, SFXClass, SFXVolume);
}

void UGameSettingsSubsystem::ApplyClassVolume(USoundMix* SoundMix, USoundClass* SoundClass, float Volume)
{
	UWorld* World = GetWorld();
	if (!World || !SoundMix || !SoundClass)
	{
		return;
	}

	UGameplayStatics::SetSoundMixClassOverride(
		World,
		SoundMix,
		SoundClass,
		Volume,
		1.0f,
		0.0f,
		true
	);
}

void UGameSettingsSubsystem::PlayBGM(USoundBase* InSound, float FadeInDuration)
{
	if (!InSound)
	{
		StopBGM(FadeInDuration);
		return;
	}

	if (CurrentBGMSound == InSound && IsBGMPlaying())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		CurrentBGMSound = InSound;
		return;
	}

	if (ActiveBGMComponent)
	{
		ActiveBGMComponent->OnAudioFinished.RemoveDynamic(this, &UGameSettingsSubsystem::HandleRecoveryBGMFinished);
		if (ActiveBGMComponent->IsPlaying())
		{
			ActiveBGMComponent->FadeOut(FMath::Max(0.1f, FadeInDuration), 0.0f);
		}
	}

	bIsPlayingRecoveryBGM = false;

	const UUISettings* UISettings = GetDefault<UUISettings>();
	USoundClass* BGMClass = UISettings ? UISettings->BGMSoundClass.LoadSynchronous() : nullptr;
	if (!BGMClass)
	{
		BGMClass = LoadObject<USoundClass>(nullptr, DefaultBGMSoundClassPath);
	}

	ActiveBGMComponent = UGameplayStatics::SpawnSound2D(
		World,
		InSound,
		1.0f,
		1.0f,
		0.0f,
		nullptr,
		true,
		false
	);

	if (ActiveBGMComponent)
	{
		if (BGMClass)
		{
			ActiveBGMComponent->SoundClassOverride = BGMClass;
		}

		if (FadeInDuration > 0.0f)
		{
			ActiveBGMComponent->FadeIn(FadeInDuration, 1.0f);
		}
		else
		{
			ActiveBGMComponent->Play();
		}
		UE_LOG(LogLittleGod, Log, TEXT("PlayBGM: Playing '%s' (FadeIn: %.2f)."), *InSound->GetName(), FadeInDuration);
	}

	CurrentBGMSound = InSound;
}

void UGameSettingsSubsystem::StopBGM(float FadeOutDuration)
{
	if (ActiveBGMComponent)
	{
		ActiveBGMComponent->OnAudioFinished.RemoveDynamic(this, &UGameSettingsSubsystem::HandleRecoveryBGMFinished);
		if (FadeOutDuration > 0.0f && ActiveBGMComponent->IsPlaying())
		{
			ActiveBGMComponent->FadeOut(FadeOutDuration, 0.0f);
		}
		else
		{
			ActiveBGMComponent->Stop();
		}
	}

	bIsPlayingRecoveryBGM = false;
	PendingLevelBGM = nullptr;
	CurrentBGMSound = nullptr;
}

void UGameSettingsSubsystem::PlayRecoveryBGM(USoundBase* InRecoverySound)
{
	if (!InRecoverySound)
	{
		return;
	}

	if (CurrentBGMSound == InRecoverySound && IsBGMPlaying())
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		CurrentBGMSound = InRecoverySound;
		return;
	}

	if (ActiveBGMComponent)
	{
		ActiveBGMComponent->OnAudioFinished.RemoveDynamic(this, &UGameSettingsSubsystem::HandleRecoveryBGMFinished);
		if (ActiveBGMComponent->IsPlaying())
		{
			ActiveBGMComponent->FadeOut(1.5f, 0.0f);
		}
	}

	const UUISettings* UISettings = GetDefault<UUISettings>();
	USoundClass* BGMClass = UISettings ? UISettings->BGMSoundClass.LoadSynchronous() : nullptr;
	if (!BGMClass)
	{
		BGMClass = LoadObject<USoundClass>(nullptr, DefaultBGMSoundClassPath);
	}

	bIsPlayingRecoveryBGM = true;

	ActiveBGMComponent = UGameplayStatics::SpawnSound2D(
		World,
		InRecoverySound,
		1.0f,
		1.0f,
		0.0f,
		nullptr,
		true,
		false
	);

	if (ActiveBGMComponent)
	{
		if (BGMClass)
		{
			ActiveBGMComponent->SoundClassOverride = BGMClass;
		}

		ActiveBGMComponent->OnAudioFinished.AddDynamic(this, &UGameSettingsSubsystem::HandleRecoveryBGMFinished);
		ActiveBGMComponent->Play();
	}

	CurrentBGMSound = InRecoverySound;
}

void UGameSettingsSubsystem::HandleRecoveryBGMFinished()
{
	bIsPlayingRecoveryBGM = false;
	if (PendingLevelBGM)
	{
		USoundBase* NextBGM = PendingLevelBGM;
		PendingLevelBGM = nullptr;
		PlayBGM(NextBGM, 2.0f);
	}
}

bool UGameSettingsSubsystem::IsBGMPlaying() const
{
	return ActiveBGMComponent && ActiveBGMComponent->IsPlaying();
}

void UGameSettingsSubsystem::HandleDialogueStarted()
{
	PlayWindowToggleSound();

	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return;
	}

	if (USoundMix* DuckingMix = ResolveDialogueSoundMix())
	{
		UGameplayStatics::PushSoundMixModifier(World, DuckingMix);
		bDialogueDuckingActive = true;
		UE_LOG(LogLittleGod, Log, TEXT("Dialogue started: Pushed DialogueSoundMix for ducking and LPF."));
	}
}

void UGameSettingsSubsystem::HandleDialogueEnded()
{
	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		bDialogueDuckingActive = false;
		return;
	}

	if (bDialogueDuckingActive)
	{
		if (USoundMix* DuckingMix = ResolveDialogueSoundMix())
		{
			UGameplayStatics::PopSoundMixModifier(World, DuckingMix);
			UE_LOG(LogLittleGod, Log, TEXT("Dialogue ended: Popped DialogueSoundMix."));
		}
		bDialogueDuckingActive = false;
	}
}

void UGameSettingsSubsystem::BindDialogueSubsystem(UWorld* World)
{
	UnbindDialogueSubsystem();

	if (!World || !World->IsGameWorld())
	{
		return;
	}

	if (UDialogueSubsystem* DialogueSubsystem = World->GetSubsystem<UDialogueSubsystem>())
	{
		DialogueSubsystem->OnDialogueStarted.AddUniqueDynamic(this, &UGameSettingsSubsystem::HandleDialogueStarted);
		DialogueSubsystem->OnDialogueEnded.AddUniqueDynamic(this, &UGameSettingsSubsystem::HandleDialogueEnded);
		BoundDialogueSubsystem = DialogueSubsystem;
	}
}

void UGameSettingsSubsystem::UnbindDialogueSubsystem()
{
	if (BoundDialogueSubsystem.IsValid())
	{
		BoundDialogueSubsystem->OnDialogueStarted.RemoveDynamic(this, &UGameSettingsSubsystem::HandleDialogueStarted);
		BoundDialogueSubsystem->OnDialogueEnded.RemoveDynamic(this, &UGameSettingsSubsystem::HandleDialogueEnded);
		BoundDialogueSubsystem.Reset();
	}
	bDialogueDuckingActive = false;
}

USoundMix* UGameSettingsSubsystem::ResolveDialogueSoundMix() const
{
	const UUISettings* UISettings = GetDefault<UUISettings>();
	USoundMix* DuckingMix = UISettings ? UISettings->DialogueSoundMix.LoadSynchronous() : nullptr;
	if (!DuckingMix)
	{
		DuckingMix = LoadObject<USoundMix>(nullptr, DefaultDialogueSoundMixPath);
	}
	return DuckingMix;
}

void UGameSettingsSubsystem::UpdateLevelBGM(UWorld* World)
{
	if (!World || !World->IsGameWorld())
	{
		return;
	}

	if (bIsPlayingRecoveryBGM && (!ActiveBGMComponent || !ActiveBGMComponent->IsPlaying()))
	{
		bIsPlayingRecoveryBGM = false;
	}

	const FString MapName = World->GetMapName();
	const FString CleanLevelName = UGameplayStatics::GetCurrentLevelName(World, true);
	USoundBase* DesiredBGM = nullptr;

	if (MapName.Contains(TEXT("MainMenu")) || CleanLevelName.Contains(TEXT("MainMenu")))
	{
		DesiredBGM = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/BGM/BGM_MainMenu.BGM_MainMenu"));
	}
	else if (MapName.Contains(TEXT("Sun")) || CleanLevelName.Contains(TEXT("Sun")))
	{
		DesiredBGM = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/BGM/BGM_SunCalamity.BGM_SunCalamity"));
	}
	else if (MapName.Contains(TEXT("Snow")) || CleanLevelName.Contains(TEXT("Snow")))
	{
		DesiredBGM = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/BGM/BGM_SnowCalamity.BGM_SnowCalamity"));
	}
	else if (MapName.Contains(TEXT("Wind")) || CleanLevelName.Contains(TEXT("Wind")))
	{
		DesiredBGM = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/BGM/BGM_WindCalamity.BGM_WindCalamity"));
	}
	else if (MapName.Contains(TEXT("BabyGodRoom")) || MapName.Contains(TEXT("Room")) || CleanLevelName.Contains(TEXT("BabyGodRoom")) || CleanLevelName.Contains(TEXT("Room")))
	{
		DesiredBGM = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/BGM/BGM_BabyRoom.BGM_BabyRoom"));
	}

	if (!DesiredBGM)
	{
		return;
	}

	if (bIsPlayingRecoveryBGM)
	{
		PendingLevelBGM = DesiredBGM;
		return;
	}

	PendingLevelBGM = nullptr;
	PlayBGM(DesiredBGM, 1.5f);
}

void UGameSettingsSubsystem::NotifyLevelStarted(UWorld* World)
{
	if (!World || !World->IsGameWorld())
	{
		return;
	}

	if (World->GetGameInstance() != GetGameInstance())
	{
		return;
	}

	ApplyAudioSettings();
	BindDialogueSubsystem(World);
	UpdateLevelAmbience(World);
	UpdateLevelBGM(World);

	const FString CleanLevelName = UGameplayStatics::GetCurrentLevelName(World, true);
	if (CleanLevelName.Contains(TEXT("Sun")))
	{
		if (!UGameplayStatics::GetActorOfClass(World, AScentTrailActor::StaticClass()))
		{
			World->SpawnActor<AScentTrailActor>();
		}
	}
	else if (CleanLevelName.Contains(TEXT("BabyGodRoom")) || CleanLevelName.Contains(TEXT("Room")))
	{
		if (!UGameplayStatics::GetActorOfClass(World, ADreamAuraActor::StaticClass()))
		{
			World->SpawnActor<ADreamAuraActor>();
		}
	}
}

void UGameSettingsSubsystem::SaveSettings()
{
	if (!GConfig)
	{
		return;
	}

	GConfig->SetFloat(AudioSettingsSection, BGMVolumeKey, BGMVolume, GGameUserSettingsIni);
	GConfig->SetFloat(AudioSettingsSection, SFXVolumeKey, SFXVolume, GGameUserSettingsIni);
	GConfig->SetFloat(AudioSettingsSection, FootstepVolumeKey, FootstepVolume, GGameUserSettingsIni);
	GConfig->SetFloat(AudioSettingsSection, AmbienceVolumeKey, AmbienceVolume, GGameUserSettingsIni);
	GConfig->SetFloat(AudioSettingsSection, VoiceVolumeKey, VoiceVolume, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void UGameSettingsSubsystem::LoadSettings()
{
	if (!GConfig)
	{
		return;
	}

	float LoadedBGM = 1.0f;
	float LoadedSFX = 1.0f;
	float LoadedFootstep = 1.0f;
	float LoadedAmbience = 1.0f;
	float LoadedVoice = 1.0f;

	if (GConfig->GetFloat(AudioSettingsSection, BGMVolumeKey, LoadedBGM, GGameUserSettingsIni))
	{
		BGMVolume = FMath::Clamp(LoadedBGM, 0.0f, 1.0f);
	}

	if (GConfig->GetFloat(AudioSettingsSection, SFXVolumeKey, LoadedSFX, GGameUserSettingsIni))
	{
		SFXVolume = FMath::Clamp(LoadedSFX, 0.0f, 1.0f);
	}

	if (GConfig->GetFloat(AudioSettingsSection, FootstepVolumeKey, LoadedFootstep, GGameUserSettingsIni))
	{
		FootstepVolume = FMath::Clamp(LoadedFootstep, 0.0f, 1.0f);
	}

	if (GConfig->GetFloat(AudioSettingsSection, AmbienceVolumeKey, LoadedAmbience, GGameUserSettingsIni))
	{
		AmbienceVolume = FMath::Clamp(LoadedAmbience, 0.0f, 1.0f);
	}

	if (GConfig->GetFloat(AudioSettingsSection, VoiceVolumeKey, LoadedVoice, GGameUserSettingsIni))
	{
		VoiceVolume = FMath::Clamp(LoadedVoice, 0.0f, 1.0f);
	}
}

void UGameSettingsSubsystem::PlayButtonClickSound()
{
	if (SFXVolume <= 0.001f)
	{
		return;
	}

	const UUISettings* UISettings = GetDefault<UUISettings>();
	if (!UISettings)
	{
		return;
	}

	if (USoundBase* Sound = UISettings->UIButtonClickSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound, 1.0f * SFXVolume);
	}
}

void UGameSettingsSubsystem::PlayButtonHoverSound()
{
	if (SFXVolume <= 0.001f)
	{
		return;
	}

	const UUISettings* UISettings = GetDefault<UUISettings>();
	if (!UISettings)
	{
		return;
	}

	if (USoundBase* Sound = UISettings->UIButtonHoverSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound, 1.0f * SFXVolume);
	}
}

void UGameSettingsSubsystem::PlayButtonCancelSound()
{
	if (SFXVolume <= 0.001f)
	{
		return;
	}

	const UUISettings* UISettings = GetDefault<UUISettings>();
	if (!UISettings)
	{
		return;
	}

	if (USoundBase* Sound = UISettings->UIButtonCancelSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound, 1.0f * SFXVolume);
	}
}

void UGameSettingsSubsystem::PlayObjectiveCompleteSound()
{
	if (SFXVolume <= 0.001f)
	{
		return;
	}

	const UUISettings* UISettings = GetDefault<UUISettings>();
	USoundBase* Sound = UISettings ? UISettings->UIObjectiveCompleteSound.LoadSynchronous() : nullptr;
	if (!Sound)
	{
		Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Notify_Objective.SFX_Notify_Objective"));
	}
	if (Sound)
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound, 1.0f * SFXVolume);
	}
}

void UGameSettingsSubsystem::PlaySliderSound(float SliderValue)
{
	if (SFXVolume <= 0.001f)
	{
		return;
	}

	USoundBase* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_UI_SliderTick.SFX_UI_SliderTick"));
	if (!Sound)
	{
		Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_UI_Slider.SFX_UI_Slider"));
	}
	if (Sound)
	{
		const float Pitch = FMath::Lerp(0.65f, 1.65f, FMath::Clamp(SliderValue, 0.0f, 1.0f));
		const float Volume = 0.35f * SFXVolume;
		UGameplayStatics::PlaySound2D(GetWorld(), Sound, Volume, Pitch);
	}
}

void UGameSettingsSubsystem::PlayWindowToggleSound()
{
	if (SFXVolume <= 0.001f)
	{
		return;
	}

	USoundBase* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_UI_WindowOpenSoft.SFX_UI_WindowOpenSoft"));
	if (!Sound)
	{
		Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_UI_Cancel.SFX_UI_Cancel"));
	}
	if (Sound)
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound, 0.55f * SFXVolume);
	}
}

void UGameSettingsSubsystem::PlayWindowCloseSound()
{
	if (SFXVolume <= 0.001f)
	{
		return;
	}

	USoundBase* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_UI_WindowCloseSoft.SFX_UI_WindowCloseSoft"));
	if (!Sound)
	{
		const UUISettings* UISettings = GetDefault<UUISettings>();
		Sound = UISettings ? UISettings->UIButtonCancelSound.LoadSynchronous() : nullptr;
	}
	if (!Sound)
	{
		Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_UI_Cancel.SFX_UI_Cancel"));
	}
	if (Sound)
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound, 0.65f * SFXVolume);
	}
}

void UGameSettingsSubsystem::UpdateLevelAmbience(UWorld* World)
{
	if (!World || !World->IsGameWorld())
	{
		return;
	}

	World->GetTimerManager().ClearTimer(BirdChirpTimerHandle);
	BirdChirpMode = EBirdChirpMode::Off;

	const FString MapName = World->GetMapName();
	USoundBase* AmbSound = nullptr;
	USoundBase* SecondarySound = nullptr;

	const bool bIsSunLevel = MapName.Contains(TEXT("Sun"));
	if (bIsSunLevel)
	{
		// AStoryLightStages may already have reported this level's restored stage (e.g. after a checkpoint reload)
		// in its BeginPlay, which runs before the player controller's. Keep it; reset only for a new level.
		if (SunStageWorld.Get() != World)
		{
			CurrentSunStage = 0;
			TotalSunStages = 3;
		}
		BirdChirpMode = EBirdChirpMode::SunStage;
		ScheduleNextBirdChirp();

		// Start with warm daytime breeze while the sun is high; crickets fade in as the sun sets
		AmbSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Sun_AmbDay.SFX_Sun_AmbDay"));
		SecondarySound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Sun_AmbCrickets.SFX_Sun_AmbCrickets"));
	}
	else if (MapName.Contains(TEXT("Snow")))
	{
		// The winter wind loop belongs to ASnowWeather. Spring birds are the Sun chapter's chirps, from the spring flag on;
		// it is already set here when a checkpoint is reloaded after spring came.
		const UStoryStateSubsystem* Story = BoundStoryState.Get();
		if (Story && Story->HasFlag(SnowSpringFlag))
		{
			BirdChirpMode = EBirdChirpMode::Spring;
			ScheduleNextBirdChirp();
		}
	}
	else if (MapName.Contains(TEXT("Wind")))
	{
		AmbSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Wind_AmbStorm.SFX_Wind_AmbStorm"));
	}

	if (AmbienceAudioComponent && AmbienceAudioComponent->IsPlaying())
	{
		AmbienceAudioComponent->FadeOut(1.0f, 0.0f);
		AmbienceAudioComponent = nullptr;
	}

	if (SecondaryAmbienceComponent && SecondaryAmbienceComponent->IsPlaying())
	{
		SecondaryAmbienceComponent->FadeOut(1.0f, 0.0f);
		SecondaryAmbienceComponent = nullptr;
	}

	const float InitialAmbVol = 0.45f * AmbienceVolume * SFXVolume;
	float DayLevel = InitialAmbVol;
	float CricketLevel = 0.0f;
	if (bIsSunLevel)
	{
		GetSunAmbienceLevels(DayLevel, CricketLevel);
	}

	if (AmbSound)
	{
		AmbienceAudioComponent = UGameplayStatics::SpawnSound2D(World, AmbSound, InitialAmbVol, 1.0f, 0.0f, nullptr, true, false);
		if (AmbienceAudioComponent)
		{
			AmbienceAudioComponent->FadeIn(2.0f, DayLevel);
		}
	}

	if (SecondarySound)
	{
		// Same volume multiplier as the day loop: the audible volume is multiplier x fade level, and the stage only moves
		// the fade level, so the crickets start near-silent at stage 0 and AStoryLightStages crossfades them up.
		SecondaryAmbienceComponent = UGameplayStatics::SpawnSound2D(World, SecondarySound, InitialAmbVol, 1.0f, 0.0f, nullptr, true, false);
		if (SecondaryAmbienceComponent)
		{
			SecondaryAmbienceComponent->FadeIn(2.0f, CricketLevel);
		}
	}
}

void UGameSettingsSubsystem::GetSunAmbienceLevels(float& OutDayLevel, float& OutCricketLevel) const
{
	const float Progress = FMath::Clamp(static_cast<float>(CurrentSunStage) / static_cast<float>(FMath::Max(1, TotalSunStages)), 0.0f, 1.0f);
	OutDayLevel = FMath::Max(0.0001f, 0.45f * (1.0f - Progress) * AmbienceVolume * SFXVolume);
	OutCricketLevel = FMath::Max(0.0001f, 0.45f * Progress * AmbienceVolume * SFXVolume);
}

void UGameSettingsSubsystem::UpdateSunAmbienceByStage(int32 Stage, int32 MaxStages, float BlendDuration)
{
	CurrentSunStage = Stage;
	TotalSunStages = MaxStages;
	SunStageWorld = GetWorld();

	if (BirdChirpMode == EBirdChirpMode::SunStage && CurrentSunStage >= TotalSunStages)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(BirdChirpTimerHandle);
		}
	}

	float DayVolume = 0.0f;
	float CricketVolume = 0.0f;
	GetSunAmbienceLevels(DayVolume, CricketVolume);
	const float FadeTime = FMath::Max(0.1f, BlendDuration);

	// Called from BeginPlay, this can run before the level's ambience is spawned, while these still point at the
	// previous level's components; leave those alone. UpdateLevelAmbience starts the new ones at this stage.
	const UWorld* World = GetWorld();
	auto IsInCurrentWorld = [World](const UAudioComponent* Component)
	{
		return IsValid(Component) && Component->GetWorld() == World;
	};

	if (IsInCurrentWorld(AmbienceAudioComponent) && AmbienceAudioComponent->IsPlaying())
	{
		AmbienceAudioComponent->AdjustVolume(FadeTime, DayVolume);
	}

	if (IsInCurrentWorld(SecondaryAmbienceComponent))
	{
		if (!SecondaryAmbienceComponent->IsPlaying())
		{
			SecondaryAmbienceComponent->FadeIn(FadeTime, CricketVolume);
		}
		else
		{
			SecondaryAmbienceComponent->AdjustVolume(FadeTime, CricketVolume);
		}
	}
}

bool UGameSettingsSubsystem::AreBirdChirpsActive() const
{
	switch (BirdChirpMode)
	{
	case EBirdChirpMode::SunStage:
		return CurrentSunStage < TotalSunStages;
	case EBirdChirpMode::Spring:
		return true;
	default:
		return false;
	}
}

void UGameSettingsSubsystem::ScheduleNextBirdChirp()
{
	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld() || !AreBirdChirpsActive())
	{
		return;
	}

	// Sun chirps space out as the sun sets; spring chirps keep the busiest spacing.
	const float StageRatio = BirdChirpMode == EBirdChirpMode::SunStage
		? static_cast<float>(CurrentSunStage) / static_cast<float>(FMath::Max(1, TotalSunStages))
		: 0.0f;
	const float BaseMin = FMath::Lerp(3.5f, 7.5f, StageRatio);
	const float BaseMax = FMath::Lerp(7.0f, 13.5f, StageRatio);
	const float NextDelay = FMath::RandRange(BaseMin, BaseMax);

	World->GetTimerManager().SetTimer(
		BirdChirpTimerHandle,
		this,
		&UGameSettingsSubsystem::PlayRandomBirdChirp,
		NextDelay,
		false
	);
}

void UGameSettingsSubsystem::PlayRandomBirdChirp()
{
	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld() || !AreBirdChirpsActive())
	{
		return;
	}

	if (SFXVolume <= 0.001f || AmbienceVolume <= 0.001f)
	{
		ScheduleNextBirdChirp();
		return;
	}

	static const TCHAR* BirdAssetPaths[] = {
		TEXT("/Game/Game/Audio/SFX_Bird_Chirp_01.SFX_Bird_Chirp_01"),
		TEXT("/Game/Game/Audio/SFX_Bird_Chirp_02.SFX_Bird_Chirp_02"),
		TEXT("/Game/Game/Audio/SFX_Bird_Chirp_03.SFX_Bird_Chirp_03"),
		TEXT("/Game/Game/Audio/SFX_Bird_Chirp_04.SFX_Bird_Chirp_04"),
		TEXT("/Game/Game/Audio/SFX_Bird_Chirp_05.SFX_Bird_Chirp_05"),
	};

	const int32 Choice = FMath::RandRange(0, UE_ARRAY_COUNT(BirdAssetPaths) - 1);
	USoundBase* BirdSound = LoadObject<USoundBase>(nullptr, BirdAssetPaths[Choice]);

	if (BirdSound)
	{
		FVector CenterLoc = FVector::ZeroVector;
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				CenterLoc = Pawn->GetActorLocation();
			}
		}

		const float Angle = FMath::FRand() * 2.0f * UE_PI;
		const float Dist = FMath::RandRange(350.0f, 950.0f);
		const FVector Offset(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, FMath::RandRange(80.0f, 260.0f));

		const float ChirpVolume = FMath::RandRange(0.40f, 0.60f) * AmbienceVolume * SFXVolume;
		const float ChirpPitch = FMath::RandRange(0.92f, 1.08f);

		PlayWorldSoundAtLocation(World, BirdSound, CenterLoc + Offset, ChirpVolume, ChirpPitch, 1800.0f);
	}

	ScheduleNextBirdChirp();
}

void UGameSettingsSubsystem::HandleStoryFlagChanged(FName Flag, bool bNewValue)
{
	if (Flag != SnowSpringFlag)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld() || !World->GetMapName().Contains(TEXT("Snow")))
	{
		return;
	}

	if (bNewValue && BirdChirpMode != EBirdChirpMode::Spring)
	{
		BirdChirpMode = EBirdChirpMode::Spring;
		ScheduleNextBirdChirp();
	}
	else if (!bNewValue && BirdChirpMode == EBirdChirpMode::Spring)
	{
		BirdChirpMode = EBirdChirpMode::Off;
		World->GetTimerManager().ClearTimer(BirdChirpTimerHandle);
	}
}

void UGameSettingsSubsystem::PlayWorldSoundAtLocation(const UObject* WorldContextObject, USoundBase* Sound, const FVector& Location, float VolumeMultiplier, float PitchMultiplier, float MaxDistance)
{
	if (!WorldContextObject || !Sound)
	{
		return;
	}

	UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return;
	}

	float CurrentSFXVol = 1.0f;
	if (UGameInstance* GI = World->GetGameInstance())
	{
		if (UGameSettingsSubsystem* Settings = GI->GetSubsystem<UGameSettingsSubsystem>())
		{
			CurrentSFXVol = Settings->GetSFXVolume();
		}
	}

	if (CurrentSFXVol <= 0.001f)
	{
		return;
	}

	float FinalVolume = VolumeMultiplier * CurrentSFXVol;
	if (APlayerController* PC = World->GetFirstPlayerController())
	{
		FVector ListenerLoc = FVector::ZeroVector;
		if (APawn* Pawn = PC->GetPawn())
		{
			ListenerLoc = Pawn->GetActorLocation();
		}
		else
		{
			FRotator DummyRot;
			PC->GetPlayerViewPoint(ListenerLoc, DummyRot);
		}

		const float Dist = FVector::Dist(Location, ListenerLoc);
		if (Dist >= MaxDistance)
		{
			return;
		}

		constexpr float InnerRadius = 220.0f;
		if (Dist > InnerRadius)
		{
			const float Alpha = (Dist - InnerRadius) / FMath::Max(1.0f, MaxDistance - InnerRadius);
			FinalVolume *= FMath::Clamp(1.0f - Alpha, 0.0f, 1.0f);
		}
	}

	if (FinalVolume <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	USoundAttenuation* Atten = LoadObject<USoundAttenuation>(nullptr, TEXT("/Game/Game/Audio/SA_WorldDefault.SA_WorldDefault"));
	UGameplayStatics::PlaySoundAtLocation(
		WorldContextObject,
		Sound,
		Location,
		FRotator::ZeroRotator,
		FinalVolume,
		PitchMultiplier,
		0.0f,
		Atten
	);
}


