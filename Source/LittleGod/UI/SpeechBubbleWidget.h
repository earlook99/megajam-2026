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
	FLinearColor NormalBackgroundColor = FLinearColor(0.96f, 0.94f, 0.90f, 0.95f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Appearance")
	FLinearColor ClueBackgroundColor = FLinearColor(1.0f, 0.82f, 0.25f, 0.98f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Appearance")
	FLinearColor NormalTextColor = FLinearColor(0.2f, 0.18f, 0.15f, 0.9f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Appearance")
	FLinearColor ClueTextColor = FLinearColor(0.35f, 0.2f, 0.02f, 1.0f);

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
};

