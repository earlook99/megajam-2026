// Copyright Epic Games, Inc. All Rights Reserved.

#include "Suspicion/SuspicionSubsystem.h"
#include "LittleGod.h"
#include "Engine/Engine.h"

bool USuspicionSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void USuspicionSubsystem::AddSuspicion(float Amount)
{
	ApplySuspicionValue(CurrentSuspicion + Amount);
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

