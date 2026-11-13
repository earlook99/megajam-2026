// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FailureNoticeWidget.generated.h"

/**
 * Temporary on-screen notice widget shown when suspicion maxes out (e.g. "Someone noticed you...").
 * Implements a C++ Slate fallback so it works without requiring a UMG asset.
 */
UCLASS()
class LITTLEGOD_API UFailureNoticeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFailureNoticeWidget(const FObjectInitializer& ObjectInitializer);

	/** Sets the displayed notice message. */
	UFUNCTION(BlueprintCallable, Category = "UI|Notice")
	void SetNoticeText(const FText& InText);

	/** Returns current notice message. */
	UFUNCTION(BlueprintPure, Category = "UI|Notice")
	FText GetNoticeText() const { return NoticeText; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Notice")
	FText NoticeText;

	TSharedPtr<class STextBlock> SlateTextBlock;
};

