// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/ObjectiveWidget.h"
#include "UI/LittleGodUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

UObjectiveWidget::UObjectiveWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UObjectiveWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshText();
}

void UObjectiveWidget::SetObjective(const FText& InDescription, int32 InCurrent, int32 InTotal)
{
	ObjectiveDescription = InDescription;
	CurrentProgress = InCurrent;
	TotalProgress = InTotal;
	RefreshText();
}

void UObjectiveWidget::UpdateProgress(int32 InCurrent, int32 InTotal)
{
	CurrentProgress = InCurrent;
	TotalProgress = InTotal;
	RefreshText();
}

void UObjectiveWidget::RefreshText()
{
	const FText TitleText = NSLOCTEXT("Objective", "Header", "OBJECTIVE");
	const FText ProgressText = (TotalProgress > 0)
		? FText::Format(NSLOCTEXT("Objective", "ProgressFormat", "{0} / {1}"), FText::AsNumber(CurrentProgress), FText::AsNumber(TotalProgress))
		: FText::GetEmpty();

	if (TitleTextBlock)
	{
		TitleTextBlock->SetText(TitleText);
	}
	if (DescriptionTextBlock)
	{
		DescriptionTextBlock->SetText(ObjectiveDescription);
	}
	if (ProgressTextBlock)
	{
		ProgressTextBlock->SetText(ProgressText);
	}

	if (SlateTitleText.IsValid())
	{
		SlateTitleText->SetText(TitleText);
	}
	if (SlateDescriptionText.IsValid())
	{
		SlateDescriptionText->SetText(ObjectiveDescription);
	}
	RefreshPips();
}

void UObjectiveWidget::RefreshPips()
{
	if (!SlatePipBox.IsValid())
	{
		return;
	}
	const int32 Total = FMath::Max(TotalProgress, 0);
	const int32 Current = FMath::Clamp(CurrentProgress, 0, Total);
	if (Total == ShownPipTotal && Current == ShownPipCurrent)
	{
		return;
	}
	ShownPipTotal = Total;
	ShownPipCurrent = Current;

	SlatePipBox->ClearChildren();
	for (int32 Index = 0; Index < Total; ++Index)
	{
		SlatePipBox->AddSlot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(FMargin(Index > 0 ? 6.0f : 0.0f, 0.0f, 0.0f, 0.0f))
			[
				SNew(SImage)
				.Image(LittleGodUI::PipBrush(Index < Current))
			];
	}
}

TSharedRef<SWidget> UObjectiveWidget::RebuildWidget()
{
	if (WidgetTree && WidgetTree->RootWidget)
	{
		return Super::RebuildWidget();
	}

	using namespace LittleGodUI;

	TSharedRef<SWidget> RootSlate =
		SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.0f, 32.0f, 40.0f, 0.0f))
		[
			SNew(SBox)
			.WidthOverride(400.0f)
			[
				SNew(SBorder)
				.BorderImage(PanelBrush())
				.Padding(FMargin(18.0f, 12.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						[
							SAssignNew(SlateTitleText, STextBlock)
							.Text(NSLOCTEXT("Objective", "Header", "OBJECTIVE"))
							.Font(Font(ETextSize::Label, EWeight::SemiBold))
							.ColorAndOpacity(FSlateColor(Coral()))
						]
						+ SHorizontalBox::Slot()
						.FillWidth(1.0f)
						[
							SNew(SSpacer)
						]
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						[
							SAssignNew(SlatePipBox, SHorizontalBox)
						]
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(FMargin(0.0f, 6.0f, 0.0f, 0.0f))
					[
						SAssignNew(SlateDescriptionText, STextBlock)
						.Text(ObjectiveDescription)
						.Font(Font(ETextSize::Body))
						.ColorAndOpacity(FSlateColor(Ink()))
						.AutoWrapText(true)
					]
				]
			]
		];

	ShownPipTotal = -1;
	ShownPipCurrent = -1;
	RefreshText();
	return RootSlate;
}

