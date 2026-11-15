// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ObjectiveWidget.generated.h"

class UTextBlock;
class UBorder;
class SBorder;
class SHorizontalBox;
class STextBlock;

/**
 * HUD widget that displays the current chapter objective and progress (e.g. 1/3).
 * Appears once all clue characters' dialogue has been read in the chapter.
 */
UCLASS()
class LITTLEGOD_API UObjectiveWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UObjectiveWidget(const FObjectInitializer& ObjectInitializer);

	/** Sets the objective description and current progress. */
	UFUNCTION(BlueprintCallable, Category = "UI|Objective")
	void SetObjective(const FText& InDescription, int32 InCurrent, int32 InTotal);

	/** Updates the progress count without changing the objective text. */
	UFUNCTION(BlueprintCallable, Category = "UI|Objective")
	void UpdateProgress(int32 InCurrent, int32 InTotal);

protected:
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> CardBorder;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleTextBlock;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DescriptionTextBlock;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ProgressTextBlock;

	virtual void NativeConstruct() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void RefreshText();

	FText ObjectiveDescription;
	int32 CurrentProgress = 0;
	int32 TotalProgress = 0;

	void RefreshPips();

	TSharedPtr<STextBlock> SlateTitleText;
	TSharedPtr<STextBlock> SlateDescriptionText;
	/** One pip per progress flag; flags complete in any order, so this shows a count, not a step. */
	TSharedPtr<SHorizontalBox> SlatePipBox;
	int32 ShownPipTotal = -1;
	int32 ShownPipCurrent = -1;
};

