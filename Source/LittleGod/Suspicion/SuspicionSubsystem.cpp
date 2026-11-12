// Copyright Epic Games, Inc. All Rights Reserved.

#include "Suspicion/SuspicionSubsystem.h"
#include "Story/DialogueSubsystem.h"
#include "LittleGod.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

bool USuspicionSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void USuspicionSubsystem::AddSuspicion(float Amount)
{
	if (IsSuspicionPaused())
	{
		return;
	}

	if (Amount > 0.0f && IsInSafeZone())
	{
		return;
	}

	ApplySuspicionValue(CurrentSuspicion + Amount);
}

void USuspicionSubsystem::SetSuspicionPaused(bool bNewPaused)
{
	bManuallyPaused = bNewPaused;
}

bool USuspicionSubsystem::IsSuspicionPaused() const
{
	if (bManuallyPaused)
	{
		return true;
	}

	if (const UWorld* World = GetWorld())
	{
		if (const UDialogueSubsystem* DialogueSubsystem = World->GetSubsystem<UDialogueSubsystem>())
		{
			if (DialogueSubsystem->IsDialogueActive())
			{
				return true;
			}
		}
	}

	return false;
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

	if (!FMath::IsNearlyEqual(CurrentSuspicion, Clamped))
	{
		CurrentSuspicion = Clamped;
		OnSuspicionChanged.Broadcast(CurrentSuspicion, MaxSuspicion, GetSuspicionPercent());
	}

	if (IsMaxSuspicion() && TargetSuspicion >= MaxSuspicion - KINDA_SMALL_NUMBER)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("Suspicion reached maximum (%.1f / %.1f)."), CurrentSuspicion, MaxSuspicion);

		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(
				-1,
				5.0f,
				FColor::Red,
				TEXT("Suspicion is full! (Max Suspicion Reached)")
			);
		}

		if (!bWasMaxed)
		{
			OnSuspicionMaxed.Broadcast();
		}
	}
}

