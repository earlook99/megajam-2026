#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "StoryFlagComponent.generated.h"

class UInteractableComponent;
class UStoryStateSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnStoryFlagStateChanged, bool, bActive, bool, bInstant);

/**
 * Lets a level actor apply a story-flag effect when its UInteractableComponent is used,
 * and report a boolean state derived from a flag condition.
 * Can also hide the owner on a condition and move it while the state is active, so simple reactions need no Blueprint graph.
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

	/**
	 * While this condition holds, the owner is hidden, cannot be interacted with, and does not block.
	 * A hidden character's capsule keeps its WorldStatic/WorldDynamic responses so it stays on the floor; nothing else collides with it.
	 * When shown again, interaction is turned back on (or follows InteractCondition if set).
	 * Use at most one StoryFlagComponent with a HideCondition per actor. Empty = visibility is left untouched.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	FString HideCondition;

	/**
	 * While the state is active, the owner's root is moved by this offset in its own local space, relative to where it started.
	 * Translation is in unscaled centimeters. An empty StateCondition counts as always active. Identity = the owner is not moved.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story")
	FTransform ActiveOffset;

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
	void RefreshHidden();
	void ApplyActiveOffset();

	TWeakObjectPtr<UStoryStateSubsystem> BoundStory;
	TWeakObjectPtr<UInteractableComponent> BoundInteractable;

	bool bStateActive = false;

	bool bStartedHidden = false;
	bool bStartedWithCollision = true;
	bool bHideApplied = false;
	FCollisionResponseContainer StartedCapsuleResponses;
	TEnumAsByte<ECollisionEnabled::Type> StartedMeshCollision = ECollisionEnabled::QueryOnly;
	FTransform StartRelativeTransform;
};
