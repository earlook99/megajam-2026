#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DialogueSettings.generated.h"

class UUserWidget;
class UInputMappingContext;
class UInputAction;
class UAnimMontage;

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

	/** Looping gesture the NPC that started a dialogue plays while it lasts; the one whose skeleton matches the NPC's mesh is used. */
	UPROPERTY(Config, EditAnywhere, Category="Dialogue")
	TArray<TSoftObjectPtr<UAnimMontage>> TalkMontages;

	/** Default maximum distance (in cm) from the player to show speech bubbles overhead. Configurable in Project Settings -> Game -> Dialogue. */
	UPROPERTY(Config, EditAnywhere, Category="Dialogue|SpeechBubble", meta=(ClampMin="100.0"))
	float DefaultBubbleMaxVisibleDistance = 1400.0f;
};
