// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/FailureNoticeWidget.h"
#include "UI/LittleGodUIStyle.h"
#include "Styling/CoreStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

UFailureNoticeWidget::UFailureNoticeWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NoticeText = NSLOCTEXT("FailureNotice", "DefaultNotice", "Someone noticed you...");
}

void UFailureNoticeWidget::SetNoticeText(const FText& InText)
{
	NoticeText = InText;
	if (SlateTextBlock.IsValid())
	{
		SlateTextBlock->SetText(NoticeText);
	}
}

TSharedRef<SWidget> UFailureNoticeWidget::RebuildWidget()
{
	TSharedRef<SWidget> RootSlate = SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBorder)
			.BorderImage(LittleGodUI::PillBrush())
			.Padding(FMargin(34.0f, 10.0f))
			[
				SAssignNew(SlateTextBlock, STextBlock)
				.Text(NoticeText)
				.Font(LittleGodUI::Font(LittleGodUI::ETextSize::Head, LittleGodUI::EWeight::SemiBold))
				.ColorAndOpacity(FSlateColor(LittleGodUI::Fail()))
				.Justification(ETextJustify::Center)
			]
		];

	return RootSlate;
}

