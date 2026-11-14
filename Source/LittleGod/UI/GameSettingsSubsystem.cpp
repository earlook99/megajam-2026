// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/GameSettingsSubsystem.h"
#include "UI/UISettings.h"
#include "Story/DialogueSubsystem.h"
#include "LittleGod.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

namespace
{
	const TCHAR* AudioSettingsSection = TEXT("LittleGod.AudioSettings");
	const TCHAR* BGMVolumeKey = TEXT("BGMVolume");
	const TCHAR* SFXVolumeKey = TEXT("SFXVolume");

	const TCHAR* DefaultMasterSoundMixPath = TEXT("/Game/Game/Audio/SM_Master.SM_Master");
	const TCHAR* DefaultDialogueSoundMixPath = TEXT("/Game/Game/Audio/SM_DialogueDucking.SM_DialogueDucking");
	const TCHAR* DefaultBGMSoundClassPath = TEXT("/Game/Game/Audio/SC_BGM.SC_BGM");
	const TCHAR* DefaultSFXSoundClassPath = TEXT("/Game/Game/Audio/SC_SFX.SC_SFX");
}

void UGameSettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	LoadSettings();
	PostWorldInitHandle = FWorldDelegates::OnPostWorldInitialization.AddUObject(
		this,
		&UGameSettingsSubsystem::HandlePostWorldInitialization
	);
	ApplyAudioSettings();
	BindDialogueSubsystem(GetWorld());
}

void UGameSettingsSubsystem::Deinitialize()
{
	UnbindDialogueSubsystem();

	if (PostWorldInitHandle.IsValid())
	{
		FWorldDelegates::OnPostWorldInitialization.Remove(PostWorldInitHandle);
		PostWorldInitHandle.Reset();
	}

	if (ActiveBGMComponent)
	{
		ActiveBGMComponent->Stop();
		ActiveBGMComponent = nullptr;
	}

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
	SaveSettings();
	OnAudioVolumeChanged.Broadcast(BGMVolume, SFXVolume);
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

	if (ActiveBGMComponent && ActiveBGMComponent->IsPlaying())
	{
		ActiveBGMComponent->FadeOut(FMath::Max(0.1f, FadeInDuration), 0.0f);
	}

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
	}

	CurrentBGMSound = InSound;
}

void UGameSettingsSubsystem::StopBGM(float FadeOutDuration)
{
	if (ActiveBGMComponent)
	{
		if (FadeOutDuration > 0.0f && ActiveBGMComponent->IsPlaying())
		{
			ActiveBGMComponent->FadeOut(FadeOutDuration, 0.0f);
		}
		else
		{
			ActiveBGMComponent->Stop();
		}
	}

	CurrentBGMSound = nullptr;
}

bool UGameSettingsSubsystem::IsBGMPlaying() const
{
	return ActiveBGMComponent && ActiveBGMComponent->IsPlaying();
}

void UGameSettingsSubsystem::HandleDialogueStarted()
{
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

void UGameSettingsSubsystem::HandlePostWorldInitialization(UWorld* World, const UWorld::InitializationValues IVS)
{
	if (World && World == GetWorld() && World->IsGameWorld())
	{
		ApplyAudioSettings();
		BindDialogueSubsystem(World);

		// Re-spawn BGM if a persistent track was requested and the component was destroyed with the prior world
		if (CurrentBGMSound && (!ActiveBGMComponent || !ActiveBGMComponent->IsPlaying()))
		{
			USoundBase* SoundToResume = CurrentBGMSound;
			CurrentBGMSound = nullptr;
			PlayBGM(SoundToResume, 0.5f);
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

	if (GConfig->GetFloat(AudioSettingsSection, BGMVolumeKey, LoadedBGM, GGameUserSettingsIni))
	{
		BGMVolume = FMath::Clamp(LoadedBGM, 0.0f, 1.0f);
	}

	if (GConfig->GetFloat(AudioSettingsSection, SFXVolumeKey, LoadedSFX, GGameUserSettingsIni))
	{
		SFXVolume = FMath::Clamp(LoadedSFX, 0.0f, 1.0f);
	}
}

void UGameSettingsSubsystem::PlayButtonClickSound()
{
	const UUISettings* UISettings = GetDefault<UUISettings>();
	if (!UISettings)
	{
		return;
	}

	if (USoundBase* Sound = UISettings->UIButtonClickSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound);
	}
}

void UGameSettingsSubsystem::PlayButtonHoverSound()
{
	const UUISettings* UISettings = GetDefault<UUISettings>();
	if (!UISettings)
	{
		return;
	}

	if (USoundBase* Sound = UISettings->UIButtonHoverSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound);
	}
}

void UGameSettingsSubsystem::PlayButtonCancelSound()
{
	const UUISettings* UISettings = GetDefault<UUISettings>();
	if (!UISettings)
	{
		return;
	}

	if (USoundBase* Sound = UISettings->UIButtonCancelSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound);
	}
}

void UGameSettingsSubsystem::PlayObjectiveCompleteSound()
{
	const UUISettings* UISettings = GetDefault<UUISettings>();
	if (!UISettings)
	{
		return;
	}

	if (USoundBase* Sound = UISettings->UIObjectiveCompleteSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySound2D(GetWorld(), Sound);
	}
}


