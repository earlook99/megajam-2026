// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/LittleGodUIStyle.h"
#include "UI/UISettings.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Styling/CoreStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace LittleGodUI
{
	namespace
	{
		FLinearColor Srgb(uint8 R, uint8 G, uint8 B, float Alpha = 1.0f)
		{
			FLinearColor Color = FLinearColor::FromSRGBColor(FColor(R, G, B));
			Color.A = Alpha;
			return Color;
		}

		constexpr float LineWidth = 2.5f;
		constexpr float PanelRadius = 18.0f;
	}

	// ---------- Palette (sRGB values picked from the concept art) ----------

	FLinearColor Paper() { return Srgb(248, 240, 222, 0.95f); }
	FLinearColor Line() { return Srgb(107, 79, 58); }
	FLinearColor Ink() { return Srgb(74, 58, 48); }
	FLinearColor InkSoft() { return Srgb(122, 101, 83); }
	FLinearColor Coral() { return Srgb(217, 119, 79); }
	FLinearColor Gold() { return Srgb(226, 169, 59); }
	FLinearColor Hover() { return Srgb(246, 220, 174); }
	FLinearColor Teal() { return Srgb(111, 168, 160); }
	FLinearColor Clue() { return Srgb(242, 194, 48); }
	FLinearColor ClueLine() { return Srgb(138, 90, 26); }
	FLinearColor ButtonFill() { return Srgb(255, 250, 238, 0.92f); }
	FLinearColor Dim() { return Srgb(60, 44, 36, 0.5f); }
	FLinearColor TitleFill() { return Srgb(255, 246, 228); }
	FLinearColor Fail() { return Srgb(182, 70, 58); }
	FLinearColor Caption() { return Srgb(251, 247, 238); }
	FLinearColor CaptionOutline() { return Srgb(58, 42, 34, 0.9f); }

	FLinearColor SuspicionFill(float Percent)
	{
		// Teal -> gold -> coral, blended in sRGB. A direct teal -> coral blend goes muddy grey in the middle,
		// and an HSV blend passes through green.
		const float T = FMath::Clamp(Percent, 0.0f, 1.0f);
		const bool bFirstHalf = T <= 0.5f;
		const FColor From = (bFirstHalf ? Teal() : Gold()).ToFColorSRGB();
		const FColor To = (bFirstHalf ? Gold() : Coral()).ToFColorSRGB();
		const float Alpha = bFirstHalf ? T * 2.0f : (T - 0.5f) * 2.0f;
		auto Channel = [Alpha](uint8 A, uint8 B) { return static_cast<uint8>(FMath::RoundToInt(FMath::Lerp(static_cast<float>(A), static_cast<float>(B), Alpha))); };
		return Srgb(Channel(From.R, To.R), Channel(From.G, To.G), Channel(From.B, To.B));
	}

	// ---------- Fonts ----------

	float SizeOf(ETextSize Size)
	{
		switch (Size)
		{
		case ETextSize::Label:   return 12.0f;
		case ETextSize::Body:    return 16.0f;
		case ETextSize::Large:   return 20.0f;
		case ETextSize::Head:    return 27.0f;
		case ETextSize::Title:   return 40.0f;
		case ETextSize::Display: return 72.0f;
		}
		return 16.0f;
	}

	FSlateFontInfo Font(ETextSize Size, EWeight Weight)
	{
		const bool bSemiBold = Weight == EWeight::SemiBold;
		// One Font asset per weight, each holding only the "Default" typeface the font importer creates.
		if (const UFont* UIFont = GetMutableDefault<UUISettings>()->ResolveUIFont(bSemiBold))
		{
			return FSlateFontInfo(UIFont, SizeOf(Size));
		}
		return FCoreStyle::GetDefaultFontStyle(bSemiBold ? "Bold" : "Regular", FMath::RoundToInt(SizeOf(Size)));
	}

	FSlateFontInfo OutlinedFont(ETextSize Size, EWeight Weight, const FLinearColor& OutlineColor, int32 OutlineSize)
	{
		FSlateFontInfo Info = Font(Size, Weight);
		Info.OutlineSettings.OutlineSize = OutlineSize;
		Info.OutlineSettings.OutlineColor = OutlineColor;
		return Info;
	}

	// ---------- Brushes ----------
	// Each brush is a function-local static reassigned on every call: the pointer handed to Slate stays
	// valid, and new values from a Live Coding patch apply the next time a widget asks for the brush.

	const FSlateBrush* PanelBrush()
	{
		static FSlateBrush Brush;
		Brush = FSlateRoundedBoxBrush(Paper(), PanelRadius, Line(), LineWidth);
		return &Brush;
	}

	const FSlateBrush* PillBrush()
	{
		static FSlateBrush Brush;
		Brush = FSlateRoundedBoxBrush(ButtonFill(), Line(), LineWidth);
		return &Brush;
	}

	const FSlateBrush* HoverPillBrush()
	{
		static FSlateBrush Brush;
		Brush = FSlateRoundedBoxBrush(Hover(), Line(), LineWidth);
		return &Brush;
	}

	const FSlateBrush* TagBrush()
	{
		static FSlateBrush Brush;
		Brush = FSlateRoundedBoxBrush(Gold(), Line(), LineWidth);
		return &Brush;
	}

	const FSlateBrush* DimBrush()
	{
		static FSlateBrush Brush;
		Brush = FSlateColorBrush(Dim());
		return &Brush;
	}

	const FSlateBrush* MarkerBrush()
	{
		static FSlateBrush Brush;
		Brush = FSlateRoundedBoxBrush(Coral(), Coral(), 0.0f, FVector2f(10.0f, 10.0f));
		return &Brush;
	}

	const FSlateBrush* PipBrush(bool bFilled)
	{
		static FSlateBrush Filled;
		static FSlateBrush Empty;
		Filled = FSlateRoundedBoxBrush(Coral(), Line(), 2.0f, FVector2f(14.0f, 14.0f));
		Empty = FSlateRoundedBoxBrush(FLinearColor::Transparent, Line(), 2.0f, FVector2f(14.0f, 14.0f));
		return bFilled ? &Filled : &Empty;
	}

	const FSlateBrush* ImageFrameBrush()
	{
		static FSlateBrush Brush;
		Brush = FSlateRoundedBoxBrush(FLinearColor::Transparent, 12.0f, Line(), LineWidth);
		return &Brush;
	}

	FSlateBrush BubbleBrush(const FLinearColor& Fill, bool bClue)
	{
		return FSlateRoundedBoxBrush(Fill, 14.0f, bClue ? ClueLine() : Line(), bClue ? 4.0f : LineWidth);
	}

	// ---------- Widget styles ----------

	FButtonStyle ButtonStyle(const FButtonStyle& Base)
	{
		FButtonStyle Style = Base;
		FSlateBrush Disabled = *PillBrush();
		Disabled.TintColor = FSlateColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.5f));
		Style.SetNormal(*PillBrush());
		Style.SetHovered(*HoverPillBrush());
		Style.SetPressed(*HoverPillBrush());
		Style.SetDisabled(Disabled);
		Style.SetNormalPadding(FMargin(30.0f, 8.0f));
		Style.SetPressedPadding(FMargin(30.0f, 9.0f, 30.0f, 7.0f));
		return Style;
	}

	FButtonStyle ChoiceStyle(const FButtonStyle& Base)
	{
		FButtonStyle Style = Base;
		const FSlateBrush Hovered = FSlateRoundedBoxBrush(Hover(), 12.0f);
		Style.SetNormal(FSlateNoResource());
		Style.SetHovered(Hovered);
		Style.SetPressed(Hovered);
		Style.SetDisabled(FSlateNoResource());
		Style.SetNormalPadding(FMargin(34.0f, 4.0f, 14.0f, 4.0f));
		Style.SetPressedPadding(FMargin(34.0f, 5.0f, 14.0f, 3.0f));
		return Style;
	}

	FSliderStyle SliderStyle(const FSliderStyle& Base)
	{
		FSliderStyle Style = Base;
		const FSlateBrush Bar = FSlateRoundedBoxBrush(Srgb(107, 79, 58, 0.25f), 6.0f);
		const FSlateBrush Thumb = FSlateRoundedBoxBrush(ButtonFill(), Line(), 3.0f, FVector2f(24.0f, 24.0f));
		const FSlateBrush ThumbHovered = FSlateRoundedBoxBrush(Hover(), Line(), 3.0f, FVector2f(24.0f, 24.0f));
		Style.SetNormalBarImage(Bar);
		Style.SetHoveredBarImage(Bar);
		Style.SetDisabledBarImage(Bar);
		Style.SetNormalThumbImage(Thumb);
		Style.SetHoveredThumbImage(ThumbHovered);
		Style.SetDisabledThumbImage(Thumb);
		Style.SetBarThickness(12.0f);
		return Style;
	}

	FProgressBarStyle ProgressBarStyle(const FProgressBarStyle& Base)
	{
		FProgressBarStyle Style = Base;
		Style.SetBackgroundImage(FSlateRoundedBoxBrush(Paper(), Line(), LineWidth));
		// White fill so UProgressBar::FillColorAndOpacity alone decides the color.
		Style.SetFillImage(FSlateRoundedBoxBrush(FLinearColor::White, 10.0f));
		return Style;
	}

	// ---------- Slate helpers ----------

	TSharedRef<SWidget> MakeButton(const FText& Label, FOnClicked OnClicked, float MinWidth, TSharedPtr<STextBlock>* OutLabel)
	{
		static FButtonStyle Style;
		Style = ButtonStyle(FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button"));

		// Filled in once the button exists, so the marker can follow its hover state.
		const TSharedRef<TWeakPtr<SButton>> HoverSource = MakeShared<TWeakPtr<SButton>>();

		TSharedPtr<SButton> Button;
		TSharedPtr<STextBlock> LabelText;
		SAssignNew(Button, SButton)
			.ButtonStyle(&Style)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnClicked(OnClicked)
			[
				SNew(SBox)
				.MinDesiredWidth(FMath::Max(MinWidth - 60.0f, 0.0f))
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					[
						SAssignNew(LabelText, STextBlock)
						.Text(Label)
						.Font(Font(ETextSize::Large))
						.ColorAndOpacity(FSlateColor(Ink()))
					]
					+ SOverlay::Slot()
					.HAlign(HAlign_Left)
					.VAlign(VAlign_Center)
					.Padding(FMargin(-18.0f, 0.0f, 0.0f, 0.0f))
					[
						SNew(SImage)
						.Image(MarkerBrush())
						.Visibility_Lambda([HoverSource]()
						{
							const TSharedPtr<SButton> Pinned = HoverSource->Pin();
							return (Pinned.IsValid() && Pinned->IsHovered()) ? EVisibility::HitTestInvisible : EVisibility::Hidden;
						})
					]
				]
			];
		*HoverSource = Button;

		if (OutLabel)
		{
			*OutLabel = LabelText;
		}
		return Button.ToSharedRef();
	}

	// ---------- UMG helpers ----------

	void StyleText(UTextBlock* Text, ETextSize Size, EWeight Weight, const FLinearColor& Color)
	{
		if (!Text)
		{
			return;
		}
		Text->SetFont(Font(Size, Weight));
		Text->SetColorAndOpacity(FSlateColor(Color));
		Text->SetShadowColorAndOpacity(FLinearColor::Transparent);
	}

	namespace
	{
		UTextBlock* FindButtonLabel(UButton* Button)
		{
			UWidget* Content = Button ? Button->GetContent() : nullptr;
			while (Content)
			{
				if (UTextBlock* Text = Cast<UTextBlock>(Content))
				{
					return Text;
				}
				UPanelWidget* Panel = Cast<UPanelWidget>(Content);
				if (!Panel)
				{
					return nullptr;
				}
				UWidget* Next = nullptr;
				for (int32 Index = 0; Index < Panel->GetChildrenCount() && !Next; ++Index)
				{
					UWidget* Child = Panel->GetChildAt(Index);
					// The hover marker is the only image AddHoverMarker puts next to the label.
					if (Child && !Child->IsA<UImage>())
					{
						Next = Child;
					}
				}
				Content = Next;
			}
			return nullptr;
		}

		UImage* FindHoverMarker(UButton* Button)
		{
			UWidget* Content = Button ? Button->GetContent() : nullptr;
			if (USizeBox* Box = Cast<USizeBox>(Content))
			{
				Content = Box->GetContent();
			}
			if (UOverlay* Overlay = Cast<UOverlay>(Content))
			{
				for (UWidget* Child : Overlay->GetAllChildren())
				{
					if (UImage* Marker = Cast<UImage>(Child))
					{
						return Marker;
					}
				}
			}
			return nullptr;
		}
	}

	void StyleMenuButton(UButton* Button)
	{
		if (!Button)
		{
			return;
		}
		Button->SetStyle(ButtonStyle(Button->GetStyle()));
		Button->SetBackgroundColor(FLinearColor::White);
		StyleText(FindButtonLabel(Button), ETextSize::Large, EWeight::Regular, Ink());
	}

	void AddHoverMarker(UButton* Button, float MinContentWidth)
	{
		if (!Button || FindHoverMarker(Button))
		{
			return;
		}

		UWidget* Label = Button->GetContent();
		UUserWidget* OwnerWidget = Button->GetTypedOuter<UUserWidget>();
		UWidgetTree* Tree = OwnerWidget ? OwnerWidget->WidgetTree.Get() : nullptr;
		if (!Label || !Tree)
		{
			return;
		}

		UOverlay* Overlay = Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		UImage* Marker = Tree->ConstructWidget<UImage>(UImage::StaticClass());
		Marker->SetBrush(*MarkerBrush());
		Marker->SetVisibility(ESlateVisibility::Hidden);

		// Re-adding content gives the button a fresh slot, so carry over the label's padding and alignment.
		FMargin ContentPadding;
		EHorizontalAlignment ContentHAlign = HAlign_Center;
		EVerticalAlignment ContentVAlign = VAlign_Center;
		if (const UButtonSlot* OldSlot = Cast<UButtonSlot>(Label->Slot))
		{
			ContentPadding = OldSlot->GetPadding();
			ContentHAlign = OldSlot->GetHorizontalAlignment();
			ContentVAlign = OldSlot->GetVerticalAlignment();
		}

		Button->RemoveChild(Label);
		if (UOverlaySlot* LabelSlot = Overlay->AddChildToOverlay(Label))
		{
			LabelSlot->SetHorizontalAlignment(HAlign_Center);
			LabelSlot->SetVerticalAlignment(VAlign_Center);
		}
		if (UOverlaySlot* MarkerSlot = Overlay->AddChildToOverlay(Marker))
		{
			// Sits in the button's left padding, outside the label area.
			MarkerSlot->SetHorizontalAlignment(HAlign_Left);
			MarkerSlot->SetVerticalAlignment(VAlign_Center);
			MarkerSlot->SetPadding(FMargin(-18.0f, 0.0f, 0.0f, 0.0f));
		}

		UWidget* NewContent = Overlay;
		if (MinContentWidth > 0.0f)
		{
			USizeBox* Box = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Box->SetMinDesiredWidth(MinContentWidth);
			Box->AddChild(Overlay);
			NewContent = Box;
		}
		if (UButtonSlot* NewSlot = Cast<UButtonSlot>(Button->AddChild(NewContent)))
		{
			NewSlot->SetPadding(ContentPadding);
			NewSlot->SetHorizontalAlignment(ContentHAlign);
			NewSlot->SetVerticalAlignment(ContentVAlign);
		}
	}

	void SetHoverMarkerVisible(UButton* Button, bool bVisible)
	{
		if (UImage* Marker = FindHoverMarker(Button))
		{
			const ESlateVisibility Target = bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden;
			if (Marker->GetVisibility() != Target)
			{
				Marker->SetVisibility(Target);
			}
		}
	}

	namespace
	{
		template <typename WidgetType>
		WidgetType* FindNamed(UUserWidget* Widget, const TCHAR* Name)
		{
			return (Widget && Widget->WidgetTree) ? Cast<WidgetType>(Widget->WidgetTree->FindWidget(FName(Name))) : nullptr;
		}
	}

	void StyleMenuScreen(UUserWidget* MenuWidget, const TCHAR* PanelName, const TCHAR* TitleName)
	{
		if (UImage* Dimmer = FindNamed<UImage>(MenuWidget, TEXT("DimBackground")))
		{
			Dimmer->SetColorAndOpacity(Dim());
		}
		if (UBorder* Panel = FindNamed<UBorder>(MenuWidget, PanelName))
		{
			Panel->SetBrush(*PanelBrush());
			Panel->SetBrushColor(FLinearColor::White);
			Panel->SetPadding(FMargin(32.0f, 26.0f, 32.0f, 28.0f));
			if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Panel->Slot))
			{
				PanelSlot->SetAutoSize(true);
			}
		}
		StyleText(FindNamed<UTextBlock>(MenuWidget, TitleName), ETextSize::Title, EWeight::SemiBold, Coral());
	}

	void StyleInteractPrompt(UUserWidget* PromptWidget, bool bFocused)
	{
		if (UBorder* Border = FindNamed<UBorder>(PromptWidget, TEXT("PromptBorder")))
		{
			Border->SetBrush(bFocused ? *HoverPillBrush() : *PillBrush());
			Border->SetBrushColor(FLinearColor::White);
			Border->SetPadding(FMargin(14.0f, 6.0f));
		}
		StyleText(FindNamed<UTextBlock>(PromptWidget, TEXT("KeyHint")), ETextSize::Body, EWeight::SemiBold, Coral());
		StyleText(FindNamed<UTextBlock>(PromptWidget, TEXT("PromptText")), ETextSize::Body, EWeight::Regular, bFocused ? Ink() : InkSoft());
	}

	void StyleChapterClear(UUserWidget* ClearWidget)
	{
		if (UTextBlock* Text = FindNamed<UTextBlock>(ClearWidget, TEXT("ClearText")))
		{
			Text->SetFont(OutlinedFont(ETextSize::Display, EWeight::SemiBold, Line(), 3));
			Text->SetColorAndOpacity(FSlateColor(TitleFill()));
			Text->SetShadowColorAndOpacity(FLinearColor::Transparent);
		}
	}

	void StyleDialogue(UUserWidget* DialogueWidget)
	{
		if (UBorder* Panel = FindNamed<UBorder>(DialogueWidget, TEXT("DialoguePanel")))
		{
			Panel->SetBrush(*PanelBrush());
			Panel->SetBrushColor(FLinearColor::White);
			Panel->SetPadding(FMargin(24.0f, 28.0f, 24.0f, 16.0f));
		}
		if (UBorder* Tag = FindNamed<UBorder>(DialogueWidget, TEXT("SpeakerTag")))
		{
			Tag->SetBrush(*TagBrush());
			Tag->SetBrushColor(FLinearColor::White);
			Tag->SetPadding(FMargin(18.0f, 2.0f));
			// Lift the tag so it sits on the panel's top edge (28 top padding + half its ~38 height),
			// and give the space it leaves back to the line text.
			Tag->SetRenderTranslation(FVector2D(0.0f, -47.0f));
			if (UVerticalBoxSlot* TagSlot = Cast<UVerticalBoxSlot>(Tag->Slot))
			{
				TagSlot->SetHorizontalAlignment(HAlign_Left);
				TagSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, -38.0f));
			}
		}
		StyleText(FindNamed<UTextBlock>(DialogueWidget, TEXT("SpeakerText")), ETextSize::Large, EWeight::SemiBold, Ink());
		StyleText(FindNamed<UTextBlock>(DialogueWidget, TEXT("LineText")), ETextSize::Large, EWeight::Regular, Ink());
		if (UWidget* Choices = FindNamed<UWidget>(DialogueWidget, TEXT("ChoiceBox")))
		{
			if (UVerticalBoxSlot* ChoiceSlot = Cast<UVerticalBoxSlot>(Choices->Slot))
			{
				ChoiceSlot->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 0.0f));
			}
		}
	}

	void SetDialogueSpeakerVisible(UUserWidget* DialogueWidget, bool bHasSpeaker)
	{
		UWidget* Tag = FindNamed<UWidget>(DialogueWidget, TEXT("SpeakerTag"));
		if (!Tag)
		{
			Tag = FindNamed<UWidget>(DialogueWidget, TEXT("SpeakerText"));
		}
		if (Tag)
		{
			Tag->SetVisibility(bHasSpeaker ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	}
}
