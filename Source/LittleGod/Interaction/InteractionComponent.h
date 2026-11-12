// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InteractionComponent.generated.h"

class UInteractableComponent;

/**
 * Player-side component that detects nearby interactable objects/NPCs,
 * displays their floating key prompt, and triggers interaction when looking at one.
 */
UCLASS(ClassGroup=(Interaction), meta=(BlueprintSpawnableComponent))
class LITTLEGOD_API UInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInteractionComponent();

protected:
	/** Radius around the player within which nearby interactable prompts are shown. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "50.0"))
	float PromptDetectRadius = 350.0f;

	/** Maximum distance from the player to trigger an interaction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "50.0"))
	float InteractDistance = 300.0f;

	/** Minimum dot product between camera look direction and direction to target (0.75 ~= 41 deg cone). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float MinLookDotProduct = 0.75f;

	/** If true, the character itself must also be facing toward the target (not just the camera). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	bool bRequireCharacterFacing = true;

	/** Minimum dot product between character forward vector (XY) and direction to target (0.5 ~= 60 deg cone). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "-1.0", ClampMax = "1.0", EditCondition = "bRequireCharacterFacing"))
	float MinCharacterFacingDot = 0.5f;

	/** Interval in seconds between nearby interactable scans. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction", meta = (ClampMin = "0.02"))
	float DetectionInterval = 0.1f;

	/** If true, performs a visibility trace to ensure no wall blocks the target. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
	bool bCheckLineOfSight = true;

	/** Currently visible prompt targets in range. */
	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<UInteractableComponent>> ActivePromptTargets;

	/** Current target the player is looking at and can interact with. */
	UPROPERTY(Transient)
	TWeakObjectPtr<UInteractableComponent> CurrentFocusedTarget;

	FTimerHandle DetectionTimerHandle;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Scans nearby actors and updates prompt visibility. */
	void UpdateNearbyInteractables();

	/** Finds the best interactable target the player is currently looking at within range. */
	UInteractableComponent* FindBestLookTarget() const;

	/** Gets the player's camera/eye viewpoint for look-direction checks. */
	void GetViewPoint(FVector& OutLocation, FVector& OutDirection) const;

public:
	/** Attempts to interact with the object/NPC the player is currently looking at. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	bool TryInteract();

	/** Returns the interactable component currently in focus (if any). */
	UFUNCTION(BlueprintPure, Category = "Interaction")
	UInteractableComponent* GetCurrentFocusedTarget() const { return CurrentFocusedTarget.Get(); }
};

