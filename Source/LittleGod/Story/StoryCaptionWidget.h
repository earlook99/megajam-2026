#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "StoryCaptionWidget.generated.h"

class STextBlock;

/**
 * One block of centered text shown over a story sequence, e.g. a storybook sentence on a black opening.
 * Built in Slate so it needs no UMG asset.
 */
UCLASS()
class UStoryCaptionWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	void SetCaption(const FText& InText);

	/** Fades the text in or out. FadeSeconds <= 0 switches at once. */
	void SetCaptionVisible(bool bVisible, float FadeSeconds);

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:

	FText Caption;
	TSharedPtr<STextBlock> TextBlock;

	float Opacity = 0.0f;
	float TargetOpacity = 0.0f;
	float FadeRate = 0.0f;
};
