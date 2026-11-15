// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SpeechBubbleWidget.generated.h"

class UBorder;
class UTextBlock;
class SBorder;
class STextBlock;

/**
 * World/Screen space speech bubble indicator shown above NPCs with unread dialogue.
 * Changes appearance (color/accents) when the NPC is a clue character.
 */
UCLASS()
class LITTLEGOD_API USpeechBubbleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USpeechBubbleWidget(const FObjectInitializer& ObjectInitializer);

	/** Sets whether this bubble indicates a clue character (different color / accent). */
	UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
	void SetIsClue(bool bInIsClue);

	UFUNCTION(BlueprintPure, Category = "UI|Dialogue")
	bool IsClue() const { return bIsClue; }

protected:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Appearance")
	FLinearColor NormalBackgroundColor = FLinearColor(0.94f, 0.87f, 0.73f, 0.95f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Appearance")
	FLinearColor ClueBackgroundColor = FLinearColor(0.89f, 0.54f, 0.03f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Appearance")
	FLinearColor NormalTextColor = FLinearColor(0.07f, 0.04f, 0.03f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Appearance")
	FLinearColor ClueTextColor = FLinearColor(0.07f, 0.04f, 0.03f, 1.0f);

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UBorder> BubbleBorder;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BubbleText;

	virtual void NativeConstruct() override;
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void UpdateVisuals();

	bool bIsClue = false;

	TSharedPtr<SBorder> SlateBorder;
	TSharedPtr<STextBlock> SlateTextBlock;

	/** Rounded bubble with an ink line; rebuilt when the clue state changes. */
	FSlateBrush SlateBubbleBrush;
};

