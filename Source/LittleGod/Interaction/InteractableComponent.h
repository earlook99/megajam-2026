// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "InteractableComponent.generated.h"

class UUserWidget;
class UWidgetComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInteractedSignature, AActor*, Interactor);

/**
 * Attach this component to any object or NPC to make it interactable
 * and display an interaction key prompt widget above it when the player is nearby.
 */
UCLASS(ClassGroup=(Interaction), meta=(BlueprintSpawnableComponent))
class LITTLEGOD_API UInteractableComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UInteractableComponent();

	/** Event fired when the player interacts with this component. */
	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FOnInteractedSignature OnInteracted;

protected:
	/** Widget class displayed above the object when the player is in range. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction|UI")
	TSubclassOf<UUserWidget> PromptWidgetClass;

	/** Draw size of the floating prompt widget in screen space. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction|UI")
	FVector2D PromptDrawSize = FVector2D(160.0f, 50.0f);

	/** Optional SFX played when the interaction is triggered. Falls back to UUISettings::DefaultInteractSound if null. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction|Audio")
	TObjectPtr<USoundBase> InteractSound;

	/** When true, suppresses falling back to UUISettings::DefaultInteractSound when InteractSound is null. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction|Audio")
	bool bSuppressDefaultSound = false;

	/** Optional periodic SFX interval for testing audio ducking / beacons. If > 0, plays InteractSound repeatedly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction|Audio", meta = (ClampMin = "0.0"))
	float PeriodicSoundInterval = 0.0f;

	FTimerHandle PeriodicSoundTimerHandle;

	void PlayPeriodicSound();

	/** Prompt text describing the interaction (e.g. "Interact", "Talk"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	FText PromptText;

	/** Whether this object can currently be interacted with. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	bool bIsInteractable = true;

	/** Maximum distance from which the player can interact with this object. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "50.0"))
	float InteractionRadius = 250.0f;

	/** Runtime widget component created at BeginPlay to show the prompt above this component. */
	UPROPERTY(Transient)
	TObjectPtr<UWidgetComponent> PromptWidgetComponent;

	/** Whether this interactable is currently focused (looked at) by the player. */
	bool bIsFocused = false;

	/** Saved vertical offset above the parent component in world +Z so parent rotation never orbits the prompt UI. */
	float InitialVerticalOffset = 60.0f;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Updates world position directly above the attach parent (+Z) regardless of parent rotation. */
	void UpdateWorldPromptPosition() const;
	/** Shows or hides the floating interaction prompt widget. */
	UFUNCTION(BlueprintCallable, Category = "Interaction|UI")
	void SetPromptVisible(bool bNewVisible);

	/** Updates the prompt highlight state when the player is looking at this object. */
	UFUNCTION(BlueprintCallable, Category = "Interaction|UI")
	void SetPromptFocused(bool bNewFocused);

	/** Executes the interaction callback. Currently delegates to OnInteracted and IInteractable::OnInteract. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	virtual void TriggerInteract(AActor* Interactor);

	/** Returns true if the given actor is allowed to interact with this component. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	virtual bool CanInteract(AActor* Interactor) const;

	/** Enables or disables interaction at runtime. The prompt updates on the interactor's next scan. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void SetInteractable(bool bNewInteractable);

	UFUNCTION(BlueprintPure, Category = "Interaction")
	FText GetPromptText() const { return PromptText; }

	/** Changes the prompt text dynamically and updates the widget. */
	UFUNCTION(BlueprintCallable, Category = "Interaction|UI")
	void SetPromptText(const FText& NewPromptText);

	UFUNCTION(BlueprintPure, Category = "Interaction")
	float GetInteractionRadius() const { return InteractionRadius; }

	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void SetInteractionRadius(float NewRadius) { InteractionRadius = FMath::Max(50.0f, NewRadius); }

	/** Set the prompt widget class at runtime or from construction if needed. */
	UFUNCTION(BlueprintCallable, Category = "Interaction|UI")
	void SetPromptWidgetClass(TSubclassOf<UUserWidget> NewWidgetClass);

private:
	/** Writes PromptText into the prompt widget's TextBlock named "PromptText", if the widget has one. */
	void ApplyPromptText();
};
