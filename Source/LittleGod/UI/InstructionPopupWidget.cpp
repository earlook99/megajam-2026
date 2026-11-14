// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/InstructionPopupWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Input/Reply.h"
#include "Styling/CoreStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

UInstructionPopupWidget::UInstructionPopupWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
	ConfirmButtonLabel = NSLOCTEXT("InstructionPopup", "DefaultConfirm", "Got it  [E]");
}

void UInstructionPopupWidget::SetupInstruction(FName InInstructionId, const FText& InTitle, const FText& InDescription, const FText& InConfirmText)
{
	InstructionId = InInstructionId;
	TitleText = InTitle;
	DescriptionText = InDescription;
	if (!InConfirmText.IsEmpty())
	{
		ConfirmButtonLabel = InConfirmText;
	}

	// Update UMG widgets if bound
	if (TitleTextBlock)
	{
		TitleTextBlock->SetText(TitleText);
	}
	if (DescriptionTextBlock)
	{
		DescriptionTextBlock->SetText(DescriptionText);
	}
	if (ConfirmButtonText)
	{
		ConfirmButtonText->SetText(ConfirmButtonLabel);
	}

	// Update Slate widgets if built from Slate fallback
	if (SlateTitleText.IsValid())
	{
		SlateTitleText->SetText(TitleText);
	}
	if (SlateDescriptionText.IsValid())
	{
		SlateDescriptionText->SetText(DescriptionText);
	}
	if (SlateConfirmText.IsValid())
	{
		SlateConfirmText->SetText(ConfirmButtonLabel);
	}
}

void UInstructionPopupWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (ConfirmButton)
	{
		ConfirmButton->OnClicked.AddUniqueDynamic(this, &UInstructionPopupWidget::HandleConfirmButtonClicked);
	}

	if (TitleTextBlock && !TitleText.IsEmpty())
	{
		TitleTextBlock->SetText(TitleText);
	}
	if (DescriptionTextBlock && !DescriptionText.IsEmpty())
	{
		DescriptionTextBlock->SetText(DescriptionText);
	}
	if (ConfirmButtonText && !ConfirmButtonLabel.IsEmpty())
	{
		ConfirmButtonText->SetText(ConfirmButtonLabel);
	}

	// Focus this widget so keyboard keys (E, Space, Enter, Escape) work immediately
	SetKeyboardFocus();
}

void UInstructionPopupWidget::NativeDestruct()
{
	if (ConfirmButton)
	{
		ConfirmButton->OnClicked.RemoveDynamic(this, &UInstructionPopupWidget::HandleConfirmButtonClicked);
	}

	Super::NativeDestruct();
}

FReply UInstructionPopupWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::E || Key == EKeys::SpaceBar || Key == EKeys::Enter || Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Bottom)
	{
		DismissPopup();
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UInstructionPopupWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		DismissPopup();
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UInstructionPopupWidget::HandleConfirmButtonClicked()
{
	DismissPopup();
}

void UInstructionPopupWidget::DismissPopup()
{
	const FName DismissedId = InstructionId;
	RemoveFromParent();
	OnDismissed.Broadcast(DismissedId);
}

TSharedRef<SWidget> UInstructionPopupWidget::RebuildWidget()
{
	// If a UMG WidgetTree already exists with a root widget, use the default UMG rebuild
	if (WidgetTree && WidgetTree->RootWidget)
	{
		return Super::RebuildWidget();
	}

	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("WhiteBrush");

	// Slate fallback: book/card styled overlay
	TSharedRef<SWidget> RootSlate = SNew(SOverlay)
		// 1. Semi-transparent dark background (click to dismiss)
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(FLinearColor(0.01f, 0.01f, 0.02f, 0.75f))
			.Padding(0)
			.OnMouseButtonDown_Lambda([this](const FGeometry&, const FPointerEvent& MouseEvent)
			{
				if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
				{
					DismissPopup();
					return FReply::Handled();
				}
				return FReply::Unhandled();
			})
		]
		// 2. Card container
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(580.0f)
			.MinDesiredWidth(440.0f)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FLinearColor(0.12f, 0.11f, 0.14f, 0.96f))
				.Padding(FMargin(32.0f, 28.0f, 32.0f, 26.0f))
				[
					SNew(SVerticalBox)
					// Title
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 16.0f)
					.HAlign(HAlign_Center)
					[
						SAssignNew(SlateTitleText, STextBlock)
						.Text(TitleText)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 22))
						.ColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.90f, 0.65f, 1.0f)))
						.ShadowOffset(FVector2D(1.5f, 1.5f))
						.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f))
						.Justification(ETextJustify::Center)
					]
					// Description / Body
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(4.0f, 0.0f, 4.0f, 22.0f)
					[
						SAssignNew(SlateDescriptionText, STextBlock)
						.Text(DescriptionText)
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 16))
						.ColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.92f, 0.94f, 1.0f)))
						.AutoWrapText(true)
						.LineHeightPercentage(1.4f)
					]
					// Confirm Button
					+ SVerticalBox::Slot()
					.AutoHeight()
					.HAlign(HAlign_Center)
					.Padding(0.0f, 8.0f, 0.0f, 0.0f)
					[
						SNew(SBox)
						.WidthOverride(200.0f)
						.HeightOverride(46.0f)
						[
							SNew(SButton)
							.HAlign(HAlign_Center)
							.VAlign(VAlign_Center)
							.OnClicked_Lambda([this]()
							{
								DismissPopup();
								return FReply::Handled();
							})
							[
								SAssignNew(SlateConfirmText, STextBlock)
								.Text(ConfirmButtonLabel)
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
								.ColorAndOpacity(FSlateColor(FLinearColor(1.0f, 1.0f, 1.0f, 1.0f)))
							]
						]
					]
				]
			]
		];

	return RootSlate;
}

