#include "Story/StoryCaptionWidget.h"
#include "UI/LittleGodUIStyle.h"
#include "Styling/CoreStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void UStoryCaptionWidget::SetCaption(const FText& InText)
{
	Caption = InText;
	if (TextBlock.IsValid())
	{
		TextBlock->SetText(Caption);
	}
}

void UStoryCaptionWidget::SetCaptionVisible(bool bVisible, float FadeSeconds)
{
	TargetOpacity = bVisible ? 1.0f : 0.0f;
	if (FadeSeconds <= 0.0f)
	{
		Opacity = TargetOpacity;
		SetRenderOpacity(Opacity);
		return;
	}
	FadeRate = 1.0f / FadeSeconds;
}

TSharedRef<SWidget> UStoryCaptionWidget::RebuildWidget()
{
	SetRenderOpacity(Opacity);

	return SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.Padding(FMargin(80.0f, 0.0f))
		[
			SAssignNew(TextBlock, STextBlock)
			// Otherwise the text block swallows clicks meant for a menu opened over it, even while faded out.
			.Visibility(EVisibility::HitTestInvisible)
			.Text(Caption)
			// Outline instead of a shadow: Slate text shadows cannot blur, and the caption sits over bright snow.
			// The widget fades with SetRenderOpacity, which fades the outline as well.
			.Font(LittleGodUI::OutlinedFont(LittleGodUI::ETextSize::Head, LittleGodUI::EWeight::Regular, LittleGodUI::CaptionOutline(), 3))
			.ColorAndOpacity(FSlateColor(LittleGodUI::Caption()))
			.Justification(ETextJustify::Center)
			.AutoWrapText(true)
			.WrapTextAt(1100.0f)
		];
}

void UStoryCaptionWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	TextBlock.Reset();
}

void UStoryCaptionWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (Opacity != TargetOpacity)
	{
		Opacity = FMath::FInterpConstantTo(Opacity, TargetOpacity, InDeltaTime, FadeRate);
		SetRenderOpacity(Opacity);
	}
}
