#include "Story/StorySlideWidget.h"
#include "UI/LittleGodUIStyle.h"
#include "Components/AudioComponent.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"
#include "Styling/StyleDefaults.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	constexpr float SlideFadeSeconds = 0.6f;
	constexpr float SkipPromptFadeSeconds = 0.25f;
	constexpr float SkipPromptVisibleSeconds = 3.0f;
	constexpr float SoundFadeOutSeconds = 0.3f;

	// Caption band: transparent above BandTopFraction of the screen height, ramping to BandMaxAlpha black at the bottom.
	constexpr int32 BandTextureHeight = 128;
	constexpr float BandTopFraction = 0.7f;
	constexpr float BandMaxAlpha = 0.55f;

	// A load hitch would otherwise jump the slide's motion and fades forward in one frame.
	// High enough that ordinary low frame rates still run the slides in real time.
	constexpr float MaxSlideDeltaSeconds = 0.1f;

	/**
	 * Ken Burns progress 0..1: constant speed, easing in and out only over the slide's fade time,
	 * so the motion starts and stops while the picture fades (except at the end of a held last slide).
	 */
	float KenBurnsProgress(float Time, float Duration)
	{
		if (Duration <= 0.0f)
		{
			return 1.0f;
		}
		const float T = FMath::Clamp(Time, 0.0f, Duration);
		const float Ramp = FMath::Min(SlideFadeSeconds, Duration * 0.5f);
		const float PeakSpeed = 1.0f / (Duration - Ramp);
		if (T < Ramp)
		{
			return PeakSpeed * T * T / (2.0f * Ramp);
		}
		if (T > Duration - Ramp)
		{
			const float Left = Duration - T;
			return 1.0f - PeakSpeed * Left * Left / (2.0f * Ramp);
		}
		return PeakSpeed * (T - Ramp * 0.5f);
	}

	FSlateColor WithAlpha(float Alpha)
	{
		return FSlateColor(LittleGodUI::Caption().CopyWithNewOpacity(Alpha));
	}

	FSlateFontInfo CaptionFont(LittleGodUI::ETextSize Size, float Alpha)
	{
		FLinearColor Outline = LittleGodUI::CaptionOutline();
		Outline.A *= Alpha;
		return LittleGodUI::OutlinedFont(Size, LittleGodUI::EWeight::Regular, Outline, 3);
	}

	// Slate draws a text outline in its own color, not modulated by the text color,
	// so fading a caption has to fade its outline too.
	void SetTextAlpha(const TSharedPtr<STextBlock>& Text, float Alpha, LittleGodUI::ETextSize Size)
	{
		Text->SetColorAndOpacity(WithAlpha(Alpha));
		Text->SetFont(CaptionFont(Size, Alpha));
	}
}

void UStorySlideWidget::Play(const TArray<FStorySlide>& InSlides, bool bInHoldLast)
{
	Slides = InSlides;
	bHoldLast = bInHoldLast;
	bFinished = false;
	bEnding = false;
	SkipOpacity = 0.0f;
	SkipPromptRemaining = 0.0f;

	if (Slides.Num() == 0)
	{
		Finish();
		return;
	}

	bPlaying = true;
	BeginSlide(0);
	ApplyVisuals();
}

void UStorySlideWidget::RequestSkipInput()
{
	const bool bLeavingLevel = TransitionFadeRate > 0.0f || TransitionAlpha < 1.0f;
	if (!bPlaying || bFinished || bEnding || bLeavingLevel)
	{
		return;
	}

	if (SkipPromptRemaining > 0.0f)
	{
		SkipPromptRemaining = 0.0f;
		SkipOpacity = 0.0f;
		if (SkipText.IsValid())
		{
			SetTextAlpha(SkipText, 0.0f, LittleGodUI::ETextSize::Body);
		}
		FadeOutSounds();

		if (!bHoldLast)
		{
			bEnding = true;
			return;
		}

		// The sound of the last slide is not played: only its picture and final caption are shown.
		SlideIndex = Slides.Num() - 1;
		const FStorySlide& Last = Slides[SlideIndex];
		SlideTime = Last.Duration;
		if (!Last.ChangedCaption.IsEmpty())
		{
			SlideTime = FMath::Max(SlideTime, Last.ChangeSeconds + SlideFadeSeconds);
		}
		ApplySlideContent();
		ApplyVisuals();
		Finish();
		return;
	}

	SkipPromptRemaining = SkipPromptVisibleSeconds;
}

void UStorySlideWidget::FadeOutForTransition(float Seconds)
{
	SkipPromptRemaining = 0.0f;
	SkipOpacity = 0.0f;
	if (SkipText.IsValid())
	{
		SetTextAlpha(SkipText, 0.0f, LittleGodUI::ETextSize::Body);
	}

	if (Seconds <= 0.0f)
	{
		TransitionAlpha = 0.0f;
		return;
	}
	TransitionFadeRate = 1.0f / Seconds;
}

void UStorySlideWidget::NativeDestruct()
{
	FadeOutSounds();
	Super::NativeDestruct();
}

void UStorySlideWidget::FadeOutSounds()
{
	for (UAudioComponent* Sound : SlideSounds)
	{
		if (IsValid(Sound))
		{
			Sound->FadeOut(SoundFadeOutSeconds, 0.0f);
		}
	}
	SlideSounds.Reset();
}

void UStorySlideWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UStorySlideWidget::EnsureBandBrush()
{
	if (!BandTexture)
	{
		BandTexture = UTexture2D::CreateTransient(1, BandTextureHeight, PF_B8G8R8A8);
		if (!BandTexture)
		{
			return;
		}
		BandTexture->SRGB = false;
		BandTexture->Filter = TF_Bilinear;
		BandTexture->AddressX = TA_Clamp;
		BandTexture->AddressY = TA_Clamp;

		FTexture2DMipMap& Mip = BandTexture->GetPlatformData()->Mips[0];
		FColor* Pixels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
		for (int32 Row = 0; Row < BandTextureHeight; ++Row)
		{
			const float V = (Row + 0.5f) / BandTextureHeight;
			const float Ramp = FMath::SmoothStep(0.0f, 1.0f, (V - BandTopFraction) / (1.0f - BandTopFraction));
			Pixels[Row] = FColor(0, 0, 0, FMath::RoundToInt(255.0f * BandMaxAlpha * Ramp));
		}
		Mip.BulkData.Unlock();
		BandTexture->UpdateResource();
	}

	BandBrush = FSlateBrush();
	BandBrush.DrawAs = ESlateBrushDrawType::Image;
	BandBrush.ImageSize = FVector2D(1.0, BandTextureHeight);
	BandBrush.SetResourceObject(BandTexture);
}

TSharedRef<SWidget> UStorySlideWidget::RebuildWidget()
{
	EnsureBandBrush();

	TSharedRef<SOverlay> Root = SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.Visibility(EVisibility::HitTestInvisible)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor::Black)
		]
		+ SOverlay::Slot()
		[
			SAssignNew(ContentBorder, SBorder)
			.Visibility(EVisibility::HitTestInvisible)
			.BorderImage(FStyleDefaults::GetNoBrush())
			.Padding(0.0f)
			.ColorAndOpacity_UObject(this, &UStorySlideWidget::GetContentColor)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SScaleBox)
					.Visibility(EVisibility::HitTestInvisible)
					.Stretch(EStretch::ScaleToFit)
					[
						// Clips the zoomed image to its fitted rect, so on non-16:9 screens it never spills over the side bars.
						SNew(SBorder)
						.Visibility(EVisibility::HitTestInvisible)
						.BorderImage(FStyleDefaults::GetNoBrush())
						.Padding(0.0f)
						.Clipping(EWidgetClipping::ClipToBounds)
						[
							SAssignNew(ImageWidget, SImage)
							.Visibility(EVisibility::HitTestInvisible)
							.Image(&ImageBrush)
							.RenderTransformPivot(FVector2D(0.5, 0.5))
						]
					]
				]
				+ SOverlay::Slot()
				[
					SAssignNew(BandWidget, SImage)
					.Visibility(EVisibility::Collapsed)
					.Image(&BandBrush)
				]
				+ SOverlay::Slot()
				.Expose(CaptionSlot)
				.HAlign(HAlign_Fill)
				.VAlign(VAlign_Center)
				.Padding(FMargin(80.0f, 0.0f))
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Bottom)
					[
						SAssignNew(CaptionTextA, STextBlock)
						.Visibility(EVisibility::HitTestInvisible)
						.Font(CaptionFont(LittleGodUI::ETextSize::Head, 1.0f))
						.ColorAndOpacity(WithAlpha(1.0f))
						.Justification(ETextJustify::Center)
						.AutoWrapText(true)
						.WrapTextAt(1100.0f)
					]
					+ SOverlay::Slot()
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Bottom)
					[
						SAssignNew(CaptionTextB, STextBlock)
						.Visibility(EVisibility::HitTestInvisible)
						.Font(CaptionFont(LittleGodUI::ETextSize::Head, 0.0f))
						.ColorAndOpacity(WithAlpha(0.0f))
						.Justification(ETextJustify::Center)
						.AutoWrapText(true)
						.WrapTextAt(1100.0f)
					]
				]
			]
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.0f, 0.0f, 40.0f, 28.0f))
		[
			SAssignNew(SkipText, STextBlock)
			.Visibility(EVisibility::HitTestInvisible)
			.Text(FText::FromString(TEXT("Skip")))
			.Font(CaptionFont(LittleGodUI::ETextSize::Body, 0.0f))
			.ColorAndOpacity(WithAlpha(0.0f))
		];

	if (Slides.IsValidIndex(SlideIndex))
	{
		ApplySlideContent();
		ApplyVisuals();
	}

	return Root;
}

void UStorySlideWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	ContentBorder.Reset();
	ImageWidget.Reset();
	BandWidget.Reset();
	CaptionTextA.Reset();
	CaptionTextB.Reset();
	SkipText.Reset();
	CaptionSlot = nullptr;
}

FLinearColor UStorySlideWidget::GetContentColor() const
{
	return FLinearColor(1.0f, 1.0f, 1.0f, ContentOpacity * TransitionAlpha);
}

void UStorySlideWidget::BeginSlide(int32 Index)
{
	SlideIndex = Index;
	SlideTime = 0.0f;
	ApplySlideContent();

	if (USoundBase* Sound = Slides[Index].Sound)
	{
		SlideSounds.RemoveAll([](const UAudioComponent* Existing) { return !IsValid(Existing) || !Existing->IsPlaying(); });
		if (UAudioComponent* Spawned = UGameplayStatics::SpawnSound2D(this, Sound))
		{
			SlideSounds.Add(Spawned);
		}
	}
}

void UStorySlideWidget::ApplySlideContent()
{
	if (!Slides.IsValidIndex(SlideIndex) || !ImageWidget.IsValid())
	{
		return;
	}

	const FStorySlide& Slide = Slides[SlideIndex];

	if (UTexture2D* Texture = Slide.Image)
	{
		ImageBrush = FSlateBrush();
		ImageBrush.DrawAs = ESlateBrushDrawType::Image;
		ImageBrush.ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
		ImageBrush.SetResourceObject(Texture);
	}
	else
	{
		ImageBrush = FSlateBrush();
		ImageBrush.DrawAs = ESlateBrushDrawType::NoDrawType;
	}
	ImageWidget->Invalidate(EInvalidateWidgetReason::Layout | EInvalidateWidgetReason::Paint);
	if (BandWidget.IsValid())
	{
		BandWidget->SetVisibility(Slide.Image && BandTexture ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
	}

	CaptionTextA->SetText(Slide.Caption);
	CaptionTextB->SetText(Slide.ChangedCaption);

	if (CaptionSlot)
	{
		if (Slide.Image)
		{
			CaptionSlot->SetVerticalAlignment(VAlign_Bottom);
			CaptionSlot->SetPadding(FMargin(80.0f, 0.0f, 80.0f, 60.0f));
		}
		else
		{
			CaptionSlot->SetVerticalAlignment(VAlign_Center);
			CaptionSlot->SetPadding(FMargin(80.0f, 0.0f));
		}
	}
}

void UStorySlideWidget::ApplyVisuals()
{
	if (!ContentBorder.IsValid() || !Slides.IsValidIndex(SlideIndex))
	{
		return;
	}

	const FStorySlide& Slide = Slides[SlideIndex];
	const bool bLast = SlideIndex == Slides.Num() - 1;

	const float FadeIn = FMath::Clamp(SlideTime / SlideFadeSeconds, 0.0f, 1.0f);
	const float FadeOut = bLast ? 1.0f : FMath::Clamp((Slide.Duration - SlideTime) / SlideFadeSeconds, 0.0f, 1.0f);
	ContentOpacity = FMath::Min(FadeIn, FadeOut);

	// Without a hold the last slide fades the whole widget, background included, so gameplay shows through.
	if (!bEnding && bLast && !bHoldLast)
	{
		WidgetOpacity = FMath::Clamp((Slide.Duration - SlideTime) / SlideFadeSeconds, 0.0f, 1.0f);
		SetRenderOpacity(WidgetOpacity);
	}

	float ChangedAlpha = 0.0f;
	if (!Slide.ChangedCaption.IsEmpty())
	{
		ChangedAlpha = FMath::Clamp((SlideTime - Slide.ChangeSeconds) / SlideFadeSeconds, 0.0f, 1.0f);
	}
	SetTextAlpha(CaptionTextA, 1.0f - ChangedAlpha, LittleGodUI::ETextSize::Head);
	SetTextAlpha(CaptionTextB, ChangedAlpha, LittleGodUI::ETextSize::Head);

	SetTextAlpha(SkipText, SkipOpacity, LittleGodUI::ETextSize::Body);

	ApplyKenBurns(Slide);
}

void UStorySlideWidget::ApplyKenBurns(const FStorySlide& Slide)
{
	if (!ImageWidget.IsValid())
	{
		return;
	}
	if (!Slide.Image || !Slide.bKenBurns)
	{
		ImageWidget->SetPixelSnapping(EWidgetPixelSnapping::Inherit);
		ImageWidget->SetRenderTransform(FSlateRenderTransform());
		return;
	}

	// Slate snaps vertices to whole pixels by default, which makes a slow zoom step a pixel at a time.
	ImageWidget->SetPixelSnapping(EWidgetPixelSnapping::Disabled);

	const float T = KenBurnsProgress(SlideTime, Slide.Duration);
	const float Scale = FMath::Max(1.0f, FMath::Lerp(Slide.StartScale, Slide.EndScale, T));
	const FVector2D Focus = FMath::Lerp(Slide.StartFocus, Slide.EndFocus, static_cast<double>(T));

	// In the image's own layout units (its brush size): pull the focus point to the center,
	// but only as far as the zoom margin allows, so the image always covers its fitted rect.
	const FVector2D Size = ImageBrush.ImageSize;
	const FVector2D Margin = Size * ((Scale - 1.0f) * 0.5f);
	FVector2D Offset = -(Focus - FVector2D(0.5, 0.5)) * Size * Scale;
	Offset.X = FMath::Clamp(Offset.X, -Margin.X, Margin.X);
	Offset.Y = FMath::Clamp(Offset.Y, -Margin.Y, Margin.Y);

	ImageWidget->SetRenderTransform(FSlateRenderTransform(Scale, Offset));
}

void UStorySlideWidget::Finish()
{
	if (bFinished)
	{
		return;
	}

	bFinished = true;
	bPlaying = false;
	bEnding = false;
	SkipOpacity = 0.0f;
	SkipPromptRemaining = 0.0f;
	if (SkipText.IsValid())
	{
		SetTextAlpha(SkipText, 0.0f, LittleGodUI::ETextSize::Body);
	}

	if (OnFinished)
	{
		OnFinished();
	}
}

void UStorySlideWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (TransitionFadeRate > 0.0f && TransitionAlpha > 0.0f)
	{
		TransitionAlpha = FMath::Max(0.0f, TransitionAlpha - InDeltaTime * TransitionFadeRate);
	}

	if (!bPlaying || bFinished || UGameplayStatics::IsGamePaused(this))
	{
		return;
	}

	if (bEnding)
	{
		WidgetOpacity = FMath::Max(0.0f, WidgetOpacity - InDeltaTime / SlideFadeSeconds);
		SetRenderOpacity(WidgetOpacity);
		if (WidgetOpacity <= 0.0f)
		{
			Finish();
		}
		return;
	}

	SlideTime += FMath::Min(InDeltaTime, MaxSlideDeltaSeconds);

	if (SkipPromptRemaining > 0.0f)
	{
		SkipPromptRemaining = FMath::Max(0.0f, SkipPromptRemaining - InDeltaTime);
	}
	const float SkipTarget = SkipPromptRemaining > 0.0f ? 1.0f : 0.0f;
	SkipOpacity = FMath::FInterpConstantTo(SkipOpacity, SkipTarget, InDeltaTime, 1.0f / SkipPromptFadeSeconds);

	if (SlideTime >= Slides[SlideIndex].Duration)
	{
		if (SlideIndex == Slides.Num() - 1)
		{
			SlideTime = Slides[SlideIndex].Duration;
			ApplyVisuals();
			Finish();
			return;
		}

		const float Carry = SlideTime - Slides[SlideIndex].Duration;
		BeginSlide(SlideIndex + 1);
		SlideTime = Carry;
	}

	ApplyVisuals();
}
