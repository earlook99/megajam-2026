// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/ObjectiveWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Styling/CoreStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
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
	if (SlateProgressText.IsValid())
	{
		SlateProgressText->SetText(ProgressText);
	}
}

TSharedRef<SWidget> UObjectiveWidget::RebuildWidget()
{
	if (WidgetTree && WidgetTree->RootWidget)
	{
		return Super::RebuildWidget();
	}

	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FLinearColor CardBgColor = FLinearColor(0.08f, 0.07f, 0.06f, 0.82f);
	const FLinearColor GoldColor = FLinearColor(1.0f, 0.82f, 0.35f, 1.0f);
	const FLinearColor BodyTextColor = FLinearColor(0.95f, 0.93f, 0.88f, 1.0f);

	TSharedRef<SWidget> RootSlate =
		SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.0f, 32.0f, 40.0f, 0.0f))
		[
			SNew(SBox)
			.WidthOverride(340.0f)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FSlateColor(CardBgColor))
				.Padding(FMargin(16.0f, 12.0f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.AutoWidth()
						[
							SAssignNew(SlateTitleText, STextBlock)
							.Text(NSLOCTEXT("Objective", "Header", "OBJECTIVE"))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
							.ColorAndOpacity(FSlateColor(GoldColor))
						]
						+ SHorizontalBox::Slot()
						.FillWidth(1.0f)
						[
							SNew(SSpacer)
						]
						+ SHorizontalBox::Slot()
						.AutoWidth()
						[
							SAssignNew(SlateProgressText, STextBlock)
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
							.ColorAndOpacity(FSlateColor(GoldColor))
						]
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(FMargin(0.0f, 6.0f, 0.0f, 0.0f))
					[
						SAssignNew(SlateDescriptionText, STextBlock)
						.Text(ObjectiveDescription)
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 14))
						.ColorAndOpacity(FSlateColor(BodyTextColor))
						.AutoWrapText(true)
					]
				]
			]
		];

	RefreshText();
	return RootSlate;
}

