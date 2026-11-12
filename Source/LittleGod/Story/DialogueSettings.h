#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DialogueSettings.generated.h"

class UUserWidget;
class UInputMappingContext;
class UInputAction;

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Dialogue"))
class UDialogueSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	UPROPERTY(Config, EditAnywhere, Category="Dialogue")
	TSoftClassPtr<UUserWidget> DialogueWidgetClass;

	UPROPERTY(Config, EditAnywhere, Category="Dialogue")
	TSoftObjectPtr<UInputMappingContext> DialogueMappingContext;

	UPROPERTY(Config, EditAnywhere, Category="Dialogue")
	int32 DialogueMappingContextPriority = 100;

	UPROPERTY(Config, EditAnywhere, Category="Dialogue")
	TSoftObjectPtr<UInputAction> AdvanceAction;

	UPROPERTY(Config, EditAnywhere, Category="Dialogue")
	bool bShowChosenChoiceAsLine = false;
};
