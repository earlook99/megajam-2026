// Copyright Epic Games, Inc. All Rights Reserved.

#include "Suspicion/SuspicionBarWidget.h"
#include "Suspicion/SuspicionSubsystem.h"
#include "UI/LittleGodUIStyle.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"

void USuspicionBarWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	using namespace LittleGodUI;
	if (SuspicionProgressBar)
	{
		SuspicionProgressBar->SetWidgetStyle(ProgressBarStyle(SuspicionProgressBar->GetWidgetStyle()));
		SuspicionProgressBar->SetFillColorAndOpacity(SuspicionFill(SuspicionProgressBar->GetPercent()));
	}
	if (SuspicionText)
	{
		// Paper outline keeps the ink label readable over bright scenes without a backing panel.
		SuspicionText->SetFont(OutlinedFont(ETextSize::Label, EWeight::SemiBold, Paper(), 2));
		SuspicionText->SetColorAndOpacity(FSlateColor(Ink()));
		SuspicionText->SetShadowColorAndOpacity(FLinearColor::Transparent);
		SuspicionText->SetJustification(ETextJustify::Center);
		SuspicionText->SetText(NSLOCTEXT("Suspicion", "BarLabel", "Suspicion"));
	}
}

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
		SuspicionProgressBar->SetFillColorAndOpacity(LittleGodUI::SuspicionFill(Percent));
	}
}

