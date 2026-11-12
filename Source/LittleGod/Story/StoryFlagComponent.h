#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "StoryFlagComponent.generated.h"

class UInteractableComponent;
class UStoryStateSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnStoryFlagStateChanged, bool, bActive, bool, bInstant);

/**
 * Lets a level actor apply a story-flag effect when its UInteractableComponent is used,
 * and report a boolean state derived from a flag condition.
 */
UCLASS(ClassGroup=(Story), meta=(BlueprintSpawnableComponent))
class UStoryFlagComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UStoryFlagComponent();

	/** Interaction is allowed only while this condition holds. Empty = interactability is left untouched. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	FString InteractCondition;

	/** Effect applied when the owner's interactable is used. Empty = no interaction handling. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	FString InteractEffect;

	/** Condition that drives the reported state. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	FString StateCondition;

	/** Fires once at BeginPlay with bInstant = true, then whenever the state changes with bInstant = false. */
	UPROPERTY(BlueprintAssignable, Category="Story")
	FOnStoryFlagStateChanged OnStateChanged;

	UFUNCTION(BlueprintPure, Category="Story")
	bool IsStateActive() const { return bStateActive; }

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	UFUNCTION()
	void HandleFlagChanged(FName Flag, bool bNewValue);

	UFUNCTION()
	void HandleInteracted(AActor* Interactor);

	void RefreshInteractable();

	TWeakObjectPtr<UStoryStateSubsystem> BoundStory;
	TWeakObjectPtr<UInteractableComponent> BoundInteractable;

	bool bStateActive = false;
};
