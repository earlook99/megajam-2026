// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DialogueChoiceWidget.generated.h"

class UButton;
class UTextBlock;

/**
 * Parent of WBP_DialogueChoice. Only gives the choice row its look (soft ink text, pale gold
 * highlight and coral dot while hovered); the Blueprint keeps handling the click.
 */
UCLASS(Abstract)
class LITTLEGOD_API UDialogueChoiceWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	// BlueprintReadOnly: the WBP graph binds ChoiceButton's click and sets ChoiceLabel's text.
	UPROPERTY(BlueprintReadOnly, Category = "UI|Dialogue", meta = (BindWidgetOptional))
	TObjectPtr<UButton> ChoiceButton;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Dialogue", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ChoiceLabel;

	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void ApplyHoverLook(bool bHovered);

	bool bShownHovered = false;
};
