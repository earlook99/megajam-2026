#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "Widgets/SOverlay.h"
#include "Story/StorySequenceActor.h"
#include "StorySlideWidget.generated.h"

class SBorder;
class SImage;
class STextBlock;
class UAudioComponent;
class UTexture2D;

/**
 * Full-screen illustration slide show: a black background, an image fitted to the screen and caption text,
 * with fades between slides. Built in Slate so it needs no UMG asset.
 * Runs its own timeline and holds still while the game is paused.
 */
UCLASS()
class UStorySlideWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Fired once, from this widget's tick, when the last slide's Duration elapses or a skip is confirmed. */
	TFunction<void()> OnFinished;

	/**
	 * bHoldLast: the last slide stays fully visible when the show ends, and a skip jumps straight to it.
	 * Otherwise the whole widget fades out at the end, and a confirmed skip fades it out from where it is, before OnFinished fires.
	 */
	void Play(const TArray<FStorySlide>& InSlides, bool bHoldLast);

	/** First call shows the Skip prompt; a call while the prompt is visible ends the show. Ignored once ending or finished. */
	void RequestSkipInput();

	/** Fades the slide content to the black background over Seconds, whatever the timeline is doing and even while paused. */
	void FadeOutForTransition(float Seconds);

	bool IsFinished() const { return bFinished; }

protected:

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:

	FLinearColor GetContentColor() const;
	void BeginSlide(int32 Index);
	void ApplySlideContent();
	void ApplyVisuals();
	void ApplyKenBurns(const FStorySlide& Slide);
	void EnsureBandBrush();
	void Finish();
	void FadeOutSounds();

	UPROPERTY()
	TArray<FStorySlide> Slides;

	/** Sounds the slides started; faded out when the show is skipped or the widget is removed. */
	UPROPERTY()
	TArray<TObjectPtr<UAudioComponent>> SlideSounds;

	/** Transient vertical alpha ramp darkening the bottom of illustrated slides behind the caption. */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> BandTexture;

	FSlateBrush ImageBrush;
	FSlateBrush BandBrush;

	TSharedPtr<SBorder> ContentBorder;
	TSharedPtr<SImage> ImageWidget;
	TSharedPtr<SImage> BandWidget;
	TSharedPtr<STextBlock> CaptionTextA;
	TSharedPtr<STextBlock> CaptionTextB;
	TSharedPtr<STextBlock> SkipText;
	SOverlay::FOverlaySlot* CaptionSlot = nullptr;

	int32 SlideIndex = INDEX_NONE;
	float SlideTime = 0.0f;
	bool bPlaying = false;
	bool bFinished = false;
	bool bHoldLast = true;
	bool bEnding = false;

	float WidgetOpacity = 1.0f;
	float TransitionAlpha = 1.0f;
	float TransitionFadeRate = 0.0f;
	float ContentOpacity = 0.0f;
	float SkipOpacity = 0.0f;
	float SkipPromptRemaining = 0.0f;
};
