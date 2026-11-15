// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/SpeechBubbleWidget.h"
#include "UI/LittleGodUIStyle.h"
#include "Story/DialogueStarterComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/WidgetComponent.h"
#include "Styling/CoreStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

USpeechBubbleWidget::USpeechBubbleWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void USpeechBubbleWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (const UWidgetComponent* WidgetComp = Cast<UWidgetComponent>(GetOuter()))
	{
		if (const AActor* Owner = WidgetComp->GetOwner())
		{
			if (const UDialogueStarterComponent* Starter = Owner->FindComponentByClass<UDialogueStarterComponent>())
			{
				bIsClue = Starter->bClueNPC;
			}
		}
	}

	UpdateVisuals();
}

void USpeechBubbleWidget::SetIsClue(bool bInIsClue)
{
	bIsClue = bInIsClue;
	UpdateVisuals();
}

void USpeechBubbleWidget::UpdateVisuals()
{
	const FLinearColor BgColor = bIsClue ? ClueBackgroundColor : NormalBackgroundColor;
	const FLinearColor TextColor = bIsClue ? ClueTextColor : NormalTextColor;
	const FText ContentText = bIsClue ? FText::FromString(TEXT("!")) : FText::FromString(TEXT("···"));

	if (BubbleBorder)
	{
		BubbleBorder->SetBrushColor(BgColor);
	}
	if (BubbleText)
	{
		BubbleText->SetText(ContentText);
		BubbleText->SetColorAndOpacity(FSlateColor(TextColor));
	}

	if (SlateBorder.IsValid())
	{
		SlateBubbleBrush = LittleGodUI::BubbleBrush(BgColor, bIsClue);
		SlateBorder->SetBorderImage(&SlateBubbleBrush);
	}
	if (SlateTextBlock.IsValid())
	{
		SlateTextBlock->SetText(ContentText);
		SlateTextBlock->SetColorAndOpacity(FSlateColor(TextColor));
	}
}

TSharedRef<SWidget> USpeechBubbleWidget::RebuildWidget()
{
	if (WidgetTree && WidgetTree->RootWidget)
	{
		return Super::RebuildWidget();
	}

	const FLinearColor BgColor = bIsClue ? ClueBackgroundColor : NormalBackgroundColor;
	SlateBubbleBrush = LittleGodUI::BubbleBrush(BgColor, bIsClue);
	const FLinearColor TextColor = bIsClue ? ClueTextColor : NormalTextColor;
	const FText ContentText = bIsClue ? FText::FromString(TEXT("!")) : FText::FromString(TEXT("···"));

	TSharedRef<SWidget> RootSlate =
		SNew(SBox)
		.WidthOverride(56.0f)
		.HeightOverride(42.0f)
		[
			SAssignNew(SlateBorder, SBorder)
			.BorderImage(&SlateBubbleBrush)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.Padding(FMargin(6.0f, 3.0f))
			[
				SAssignNew(SlateTextBlock, STextBlock)
				.Text(ContentText)
				.Font(LittleGodUI::Font(LittleGodUI::ETextSize::Large, LittleGodUI::EWeight::SemiBold))
				.ColorAndOpacity(FSlateColor(TextColor))
			]
		];

	return RootSlate;
}
