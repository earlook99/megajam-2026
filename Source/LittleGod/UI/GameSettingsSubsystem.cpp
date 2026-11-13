// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/GameSettingsSubsystem.h"
#include "UI/UISettings.h"
#include "LittleGod.h"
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
}

void UGameSettingsSubsystem::Deinitialize()
{
	if (PostWorldInitHandle.IsValid())
	{
		FWorldDelegates::OnPostWorldInitialization.Remove(PostWorldInitHandle);
		PostWorldInitHandle.Reset();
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

void UGameSettingsSubsystem::HandlePostWorldInitialization(UWorld* World, const UWorld::InitializationValues IVS)
{
	if (World && World == GetWorld() && World->IsGameWorld())
	{
		ApplyAudioSettings();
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

