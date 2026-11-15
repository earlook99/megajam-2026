// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/InstructionPopupWidget.h"
#include "UI/LittleGodUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Input/Reply.h"
#include "Styling/CoreStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

UInstructionPopupWidget::UInstructionPopupWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
	ConfirmButtonLabel = NSLOCTEXT("InstructionPopup", "DefaultConfirm", "Got it  [E]");
}

void UInstructionPopupWidget::SetupInstruction(FName InInstructionId, const FText& InTitle, const FText& InDescription, const FText& InConfirmText, UTexture2D* InIllustration)
{
	InstructionId = InInstructionId;
	TitleText = InTitle;
	DescriptionText = InDescription;
	Illustration = InIllustration;
	IllustrationBrush = FSlateBrush();
	if (Illustration)
	{
		IllustrationBrush.SetResourceObject(Illustration);
		IllustrationBrush.ImageSize = FVector2D(Illustration->GetSizeX(), Illustration->GetSizeY());
	}
	else
	{
		IllustrationBrush.DrawAs = ESlateBrushDrawType::NoDrawType;
	}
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

	using namespace LittleGodUI;

	// Illustrations sit in a fixed 16:9 box and scale to fit inside it.
	constexpr float CardWidth = 720.0f;
	constexpr float IllustrationWidth = 576.0f;
	constexpr float IllustrationHeight = 324.0f;

	// Slate fallback: paper card over a dimmed screen
	TSharedRef<SWidget> RootSlate = SNew(SOverlay)
		// 1. Dimmed background (click to dismiss)
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SNew(SBorder)
			.BorderImage(DimBrush())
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
		// 2. Card
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(CardWidth)
			[
				SNew(SBorder)
				.BorderImage(PanelBrush())
				.Padding(FMargin(32.0f, 28.0f, 32.0f, 26.0f))
				[
					SNew(SVerticalBox)
					// Title
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 14.0f)
					.HAlign(HAlign_Center)
					[
						SAssignNew(SlateTitleText, STextBlock)
						.Text(TitleText)
						.Font(Font(ETextSize::Head, EWeight::SemiBold))
						.ColorAndOpacity(FSlateColor(Coral()))
						.Justification(ETextJustify::Center)
					]
					// Illustration (only when one was given)
					+ SVerticalBox::Slot()
					.AutoHeight()
					.HAlign(HAlign_Center)
					.Padding(0.0f, 0.0f, 0.0f, 16.0f)
					[
						SNew(SBox)
						.Visibility(Illustration ? EVisibility::Visible : EVisibility::Collapsed)
						.WidthOverride(IllustrationWidth)
						.HeightOverride(IllustrationHeight)
						[
							SNew(SOverlay)
							+ SOverlay::Slot()
							.Padding(4.0f)
							[
								SNew(SScaleBox)
								.Stretch(EStretch::ScaleToFit)
								[
									SNew(SImage)
									.Image(&IllustrationBrush)
								]
							]
							+ SOverlay::Slot()
							[
								SNew(SImage)
								.Image(ImageFrameBrush())
							]
						]
					]
					// Description / Body
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(0.0f, 0.0f, 0.0f, 22.0f)
					[
						SAssignNew(SlateDescriptionText, STextBlock)
						.Text(DescriptionText)
						.Font(Font(ETextSize::Body))
						.ColorAndOpacity(FSlateColor(Ink()))
						// Left-aligned: popup texts include "- " lists, which look ragged when centered.
						.Justification(ETextJustify::Left)
						.AutoWrapText(true)
						.LineHeightPercentage(1.15f)
					]
					// Confirm Button
					+ SVerticalBox::Slot()
					.AutoHeight()
					.HAlign(HAlign_Center)
					[
						MakeButton(ConfirmButtonLabel, FOnClicked::CreateLambda([this]()
						{
							DismissPopup();
							return FReply::Handled();
						}), 200.0f, &SlateConfirmText)
					]
				]
			]
		];

	return RootSlate;
}

