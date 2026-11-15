// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InteractionComponent.generated.h"

class UInteractableComponent;
class ACarryableObject;
class ACarrySlot;
class ARollableObject;

/** Types of minor magic (cantrip) actions performed by the player. */
UENUM(BlueprintType)
enum class EMinorMagicAction : uint8
{
	PickUp UMETA(DisplayName = "Pick Up"),
	PutDown UMETA(DisplayName = "Put Down"),
	StartRoll UMETA(DisplayName = "Start Roll"),
	StopRoll UMETA(DisplayName = "Stop Roll")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMinorMagicActionSignature, AActor*, MagicUser, EMinorMagicAction, Action);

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

	/** Broadcast when the owner performs a minor magic action (pick up, put down, start/stop rolling). */
	UPROPERTY(BlueprintAssignable, Category = "Interaction|MinorMagic")
	FOnMinorMagicActionSignature OnMinorMagicAction;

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

	/** Forward distance in front of the player where a carried object is dropped onto the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "10.0"))
	float DropForwardDistance = 80.0f;

	/** Upward offset from the drop probe origin before tracing down to the floor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "0.0"))
	float DropTraceUpOffset = 50.0f;

	/** Maximum downward trace distance to find the floor when dropping a carried object. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction|Carry", meta = (ClampMin = "50.0"))
	float DropTraceDownDistance = 300.0f;

	/** Currently visible prompt targets in range. */
	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<UInteractableComponent>> ActivePromptTargets;

	/** Current target the player is looking at and can interact with. */
	UPROPERTY(Transient)
	TWeakObjectPtr<UInteractableComponent> CurrentFocusedTarget;

	/** Object currently carried by the owner, if any. */
	UPROPERTY(Transient)
	TWeakObjectPtr<ACarryableObject> CarriedObject;

	/** Rollable object currently carried by the owner, if any. */
	UPROPERTY(Transient)
	TWeakObjectPtr<ARollableObject> CarriedRollableObject;

	/** Object currently being rolled by the owner, if any. */
	UPROPERTY(Transient)
	TWeakObjectPtr<ARollableObject> CurrentRollingObject;

	FTimerHandle DetectionTimerHandle;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Prevents the player and carried object from penetrating walls while carrying an object. */
	void UpdateCarriedWallCollision(float DeltaTime);

	/** Scans nearby actors and updates prompt visibility. */
	void UpdateNearbyInteractables();

	/** Finds the best interactable target the player is currently looking at within range. */
	UInteractableComponent* FindBestLookTarget() const;

	/** Gets the player's camera/eye viewpoint for look-direction checks. */
	void GetViewPoint(FVector& OutLocation, FVector& OutDirection) const;

	/** Broadcasts a minor magic action and notifies USuspicionSubsystem when an instant action (pick up / put down) occurs. */
	void BroadcastMinorMagicAction(EMinorMagicAction Action, bool bTriggerInstantSuspicion);

public:
	/** Attempts to interact with the object/NPC the player is currently looking at, or drops the carried object if no valid target is in focus. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	bool TryInteract();

	/** Returns the interactable component currently in focus (if any). */
	UFUNCTION(BlueprintPure, Category = "Interaction")
	UInteractableComponent* GetCurrentFocusedTarget() const { return CurrentFocusedTarget.Get(); }

	/** Returns true if the owner is currently using minor magic (carrying an object or rolling an object). */
	UFUNCTION(BlueprintPure, Category = "Interaction|MinorMagic")
	bool IsUsingMinorMagic() const { return IsCarrying() || IsRollingObject(); }

	/** Convenience helper that returns true if the given actor has a UInteractionComponent currently using minor magic. */
	UFUNCTION(BlueprintPure, Category = "Interaction|MinorMagic")
	static bool IsActorUsingMinorMagic(const AActor* Actor);

	/** Returns true if the owner is currently carrying an ACarryableObject or ARollableObject. */
	UFUNCTION(BlueprintPure, Category = "Interaction|Carry")
	bool IsCarrying() const { return CarriedObject.IsValid() || CarriedRollableObject.IsValid(); }

	/** Returns true if carrying an ACarryableObject. */
	UFUNCTION(BlueprintPure, Category = "Interaction|Carry")
	bool IsCarryingCarryableObject() const { return CarriedObject.IsValid(); }

	/** Returns true if carrying an ARollableObject. */
	UFUNCTION(BlueprintPure, Category = "Interaction|Carry")
	bool IsCarryingRollableObject() const { return CarriedRollableObject.IsValid(); }

	/** Returns the currently carried object, or nullptr. */
	UFUNCTION(BlueprintPure, Category = "Interaction|Carry")
	ACarryableObject* GetCarriedObject() const { return CarriedObject.Get(); }

	/** Returns the currently carried rollable object, or nullptr. */
	UFUNCTION(BlueprintPure, Category = "Interaction|Carry")
	ARollableObject* GetCarriedRollableObject() const { return CarriedRollableObject.Get(); }

	/** Picks up the specified carryable object if not already carrying one. */
	UFUNCTION(BlueprintCallable, Category = "Interaction|Carry")
	bool PickUpObject(ACarryableObject* ObjectToCarry);

	/** Restores a carried object into the owner's hands during checkpoint restoration without triggering instant suspicion. */
	UFUNCTION(BlueprintCallable, Category = "Interaction|Carry")
	bool RestoreCarriedObject(ACarryableObject* ObjectToCarry);

	/** Picks up the specified rollable object if not already carrying one. */
	UFUNCTION(BlueprintCallable, Category = "Interaction|Carry")
	bool PickUpRollableObject(ARollableObject* ObjectToCarry);

	/** Restores a carried rollable object into the owner's hands during checkpoint restoration without triggering instant suspicion. */
	UFUNCTION(BlueprintCallable, Category = "Interaction|Carry")
	bool RestoreCarriedRollableObject(ARollableObject* ObjectToCarry);

	/** Places the currently carried object into the specified slot if compatible. */
	UFUNCTION(BlueprintCallable, Category = "Interaction|Carry")
	bool PlaceCarriedObjectInSlot(ACarrySlot* TargetSlot);

	/** Drops the currently carried object onto the ground in front of the owner. */
	UFUNCTION(BlueprintCallable, Category = "Interaction|Carry")
	bool DropCarriedObject();

	/** Returns true if the owner is currently rolling an ARollableObject. */
	UFUNCTION(BlueprintPure, Category = "Interaction|Rolling")
	bool IsRollingObject() const { return CurrentRollingObject.IsValid(); }

	/** Returns the object currently being rolled, or nullptr. */
	UFUNCTION(BlueprintPure, Category = "Interaction|Rolling")
	ARollableObject* GetCurrentRollingObject() const { return CurrentRollingObject.Get(); }

	/** Registers an object as currently being rolled. */
	UFUNCTION(BlueprintCallable, Category = "Interaction|Rolling")
	void SetRollingObject(ARollableObject* InRollingObject);

	/** Clears the current rolling object reference. */
	UFUNCTION(BlueprintCallable, Category = "Interaction|Rolling")
	void ClearRollingObject();

	/** Stops rolling the current object and releases it. */
	UFUNCTION(BlueprintCallable, Category = "Interaction|Rolling")
	bool StopCurrentRolling();
};

