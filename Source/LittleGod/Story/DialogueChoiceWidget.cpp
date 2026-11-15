// Copyright Epic Games, Inc. All Rights Reserved.

#include "Story/DialogueChoiceWidget.h"
#include "UI/LittleGodUIStyle.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/TextBlock.h"

void UDialogueChoiceWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	using namespace LittleGodUI;
	if (ChoiceButton)
	{
		ChoiceButton->SetStyle(ChoiceStyle(ChoiceButton->GetStyle()));
		ChoiceButton->SetBackgroundColor(FLinearColor::White);
	}
	StyleText(ChoiceLabel, ETextSize::Large, EWeight::Regular, InkSoft());
	if (ChoiceLabel)
	{
		ChoiceLabel->SetJustification(ETextJustify::Left);
	}
	bShownHovered = false;
}

void UDialogueChoiceWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (ChoiceButton)
	{
		LittleGodUI::AddHoverMarker(ChoiceButton);
		// Choices read as a left-aligned list inside the dialogue box.
		if (UButtonSlot* ContentSlot = ChoiceButton->GetContent() ? Cast<UButtonSlot>(ChoiceButton->GetContent()->Slot) : nullptr)
		{
			ContentSlot->SetHorizontalAlignment(HAlign_Left);
		}
	}
	ApplyHoverLook(false);
}

void UDialogueChoiceWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const bool bHovered = ChoiceButton && ChoiceButton->IsHovered();
	if (bHovered != bShownHovered)
	{
		ApplyHoverLook(bHovered);
	}
}

void UDialogueChoiceWidget::ApplyHoverLook(bool bHovered)
{
	bShownHovered = bHovered;
	LittleGodUI::SetHoverMarkerVisible(ChoiceButton, bHovered);
	if (ChoiceLabel)
	{
		ChoiceLabel->SetColorAndOpacity(FSlateColor(bHovered ? LittleGodUI::Ink() : LittleGodUI::InkSoft()));
	}
}
