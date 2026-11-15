// Copyright Epic Games, Inc. All Rights Reserved.

#include "Suspicion/SuspicionSubsystem.h"
#include "Story/StorySequenceSubsystem.h"
#include "UI/UISettings.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "Kismet/GameplayStatics.h"
#include "LittleGod.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

bool USuspicionSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void USuspicionSubsystem::Deinitialize()
{
	if (SuspicionLoopComponent)
	{
		if (SuspicionLoopComponent->IsPlaying())
		{
			SuspicionLoopComponent->Stop();
		}
		SuspicionLoopComponent->DestroyComponent();
		SuspicionLoopComponent = nullptr;
	}

	Super::Deinitialize();
}

void USuspicionSubsystem::AddSuspicion(float Amount)
{
	if (IsSuspicionPaused())
	{
		return;
	}

	if (Amount > 0.0f)
	{
		if (IsInSafeZone())
		{
			return;
		}

		if (const UWorld* World = GetWorld())
		{
			LastDecayWorldTime = World->GetTimeSeconds();
		}
	}

	ApplySuspicionValue(CurrentSuspicion + Amount);
}

void USuspicionSubsystem::SetSuspicionPaused(bool bNewPaused)
{
	if (bManuallyPaused == bNewPaused)
	{
		return;
	}

	bManuallyPaused = bNewPaused;
	UpdateSuspicionLoopAudio();
}

bool USuspicionSubsystem::IsSuspicionPaused() const
{
	if (bManuallyPaused)
	{
		return true;
	}

	return UStorySequenceSubsystem::IsStoryTimeFrozen(GetWorld());
}

void USuspicionSubsystem::RegisterSafeZoneSource(const UObject* Source)
{
	if (IsValid(Source))
	{
		SafeZoneSources.Add(Source);
	}
}

void USuspicionSubsystem::UnregisterSafeZoneSource(const UObject* Source)
{
	SafeZoneSources.Remove(Source);
}

bool USuspicionSubsystem::IsInSafeZone() const
{
	for (const TWeakObjectPtr<const UObject>& Source : SafeZoneSources)
	{
		if (Source.IsValid())
		{
			return true;
		}
	}
	return false;
}

void USuspicionSubsystem::RegisterActiveDetector(const UObject* Detector)
{
	if (IsValid(Detector))
	{
		ActiveDetectors.Add(Detector);
		if (const UWorld* World = GetWorld())
		{
			LastDecayWorldTime = World->GetTimeSeconds();
		}
		UpdateSuspicionLoopAudio();
	}
}

void USuspicionSubsystem::UnregisterActiveDetector(const UObject* Detector)
{
	ActiveDetectors.Remove(Detector);
	UpdateSuspicionLoopAudio();
}

bool USuspicionSubsystem::IsBeingDetected() const
{
	for (const TWeakObjectPtr<const UObject>& Detector : ActiveDetectors)
	{
		if (Detector.IsValid())
		{
			return true;
		}
	}
	return false;
}

void USuspicionSubsystem::RequestSuspicionDecay(float DecayRatePerSecond, float IntervalHint)
{
	if (DecayRatePerSecond <= 0.0f || CurrentSuspicion <= 0.0f || IsSuspicionPaused() || IsBeingDetected())
	{
		return;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const double CurrentTime = World->GetTimeSeconds();
	float EffectiveDelta = IntervalHint;

	if (LastDecayWorldTime >= 0.0)
	{
		const double Elapsed = CurrentTime - LastDecayWorldTime;
		if (Elapsed <= KINDA_SMALL_NUMBER)
		{
			return;
		}
		EffectiveDelta = FMath::Min(static_cast<float>(Elapsed), FMath::Max(IntervalHint * 1.5f, 0.02f));
	}

	LastDecayWorldTime = CurrentTime;
	AddSuspicion(-DecayRatePerSecond * EffectiveDelta);
}

void USuspicionSubsystem::NotifyMinorMagicInstantAction(AActor* Performer)
{
	APawn* PlayerPawn = Cast<APawn>(Performer);
	if (!PlayerPawn || !PlayerPawn->IsPlayerControlled())
	{
		return;
	}

	float MaxInstantSuspicion = 0.0f;
	OnQueryInstantMagicSuspicion.Broadcast(PlayerPawn, MaxInstantSuspicion);

	if (MaxInstantSuspicion > 0.0f)
	{
		AddSuspicion(MaxInstantSuspicion);
	}
}

void USuspicionSubsystem::SetSuspicion(float NewSuspicion)
{
	ApplySuspicionValue(NewSuspicion);
}

void USuspicionSubsystem::ResetSuspicion()
{
	ApplySuspicionValue(0.0f);
}

float USuspicionSubsystem::GetSuspicionPercent() const
{
	if (MaxSuspicion <= KINDA_SMALL_NUMBER)
	{
		return 0.0f;
	}
	return FMath::Clamp(CurrentSuspicion / MaxSuspicion, 0.0f, 1.0f);
}

bool USuspicionSubsystem::IsMaxSuspicion() const
{
	return CurrentSuspicion >= MaxSuspicion - KINDA_SMALL_NUMBER;
}

void USuspicionSubsystem::ApplySuspicionValue(float TargetSuspicion)
{
	const bool bWasMaxed = IsMaxSuspicion();
	const float Clamped = FMath::Clamp(TargetSuspicion, 0.0f, MaxSuspicion);
	const float PreviousSuspicion = CurrentSuspicion;

	if (!FMath::IsNearlyEqual(CurrentSuspicion, Clamped))
	{
		CurrentSuspicion = Clamped;
		OnSuspicionChanged.Broadcast(CurrentSuspicion, MaxSuspicion, GetSuspicionPercent());
	}

	if (IsMaxSuspicion() && TargetSuspicion >= MaxSuspicion - KINDA_SMALL_NUMBER)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("Suspicion reached maximum (%.1f / %.1f)."), CurrentSuspicion, MaxSuspicion);

		if (!bWasMaxed)
		{
			if (const UUISettings* UISettings = GetDefault<UUISettings>())
			{
				if (USoundBase* Sound = UISettings->UISuspicionBustSound.LoadSynchronous())
				{
					UGameplayStatics::PlaySound2D(GetWorld(), Sound);
				}
			}
			OnSuspicionMaxed.Broadcast();
		}
	}

	UpdateSuspicionLoopAudio();
}

void USuspicionSubsystem::UpdateSuspicionLoopAudio()
{
	const bool bShouldPlay = IsBeingDetected() && !IsSuspicionPaused() && !IsMaxSuspicion();

	if (bShouldPlay)
	{
		const UUISettings* UISettings = GetDefault<UUISettings>();
		if (!UISettings)
		{
			return;
		}

		USoundBase* LoopSound = UISettings->UISuspicionLoopSound.LoadSynchronous();
		if (!LoopSound)
		{
			return;
		}

		if (USoundWave* SoundWave = Cast<USoundWave>(LoopSound))
		{
			SoundWave->bLooping = true;
		}

		UWorld* World = GetWorld();
		if (!World)
		{
			return;
		}

		if (!SuspicionLoopComponent || !IsValid(SuspicionLoopComponent))
		{
			SuspicionLoopComponent = UGameplayStatics::SpawnSound2D(World, LoopSound, 0.0f, 1.0f, 0.0f, nullptr, false);
		}

		if (SuspicionLoopComponent)
		{
			// Clean dynamic curve: volume 0.55 -> 1.65 (punchy at max), pitch 1.0 -> 1.3
			const float SuspicionPercent = GetSuspicionPercent();
			const float TargetVolume = FMath::Lerp(0.55f, 1.65f, SuspicionPercent);
			const float TargetPitch = FMath::Lerp(1.0f, 1.3f, SuspicionPercent);

			if (!SuspicionLoopComponent->IsPlaying())
			{
				SuspicionLoopComponent->FadeIn(0.4f, TargetVolume);
				SuspicionLoopComponent->SetPitchMultiplier(TargetPitch);
			}
			else
			{
				SuspicionLoopComponent->SetVolumeMultiplier(TargetVolume);
				SuspicionLoopComponent->SetPitchMultiplier(TargetPitch);
			}
		}
	}
	else
	{
		if (SuspicionLoopComponent && SuspicionLoopComponent->IsPlaying())
		{
			SuspicionLoopComponent->FadeOut(0.5f, 0.0f);
		}
	}
}

