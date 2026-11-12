// Copyright Epic Games, Inc. All Rights Reserved.

#include "Suspicion/SuspicionBarWidget.h"
#include "Suspicion/SuspicionSubsystem.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"

void USuspicionBarWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UWorld* World = GetWorld())
	{
		if (USuspicionSubsystem* SuspicionSubsystem = World->GetSubsystem<USuspicionSubsystem>())
		{
			SuspicionSubsystem->OnSuspicionChanged.AddUniqueDynamic(this, &USuspicionBarWidget::HandleSuspicionChanged);
			UpdateDisplay(
				SuspicionSubsystem->GetCurrentSuspicion(),
				SuspicionSubsystem->GetMaxSuspicion(),
				SuspicionSubsystem->GetSuspicionPercent()
			);
		}
	}
}

void USuspicionBarWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		if (USuspicionSubsystem* SuspicionSubsystem = World->GetSubsystem<USuspicionSubsystem>())
		{
			SuspicionSubsystem->OnSuspicionChanged.RemoveDynamic(this, &USuspicionBarWidget::HandleSuspicionChanged);
		}
	}

	Super::NativeDestruct();
}

void USuspicionBarWidget::HandleSuspicionChanged(float NewSuspicion, float MaxSuspicion, float Percent)
{
	UpdateDisplay(NewSuspicion, MaxSuspicion, Percent);
}

void USuspicionBarWidget::UpdateDisplay(float CurrentSuspicion, float MaxSuspicion, float Percent)
{
	if (SuspicionProgressBar)
	{
		SuspicionProgressBar->SetPercent(Percent);
	}

	if (SuspicionText)
	{
		SuspicionText->SetText(FText::FromString(FString::Printf(TEXT("Suspicion: %.0f / %.0f"), CurrentSuspicion, MaxSuspicion)));
	}
}

