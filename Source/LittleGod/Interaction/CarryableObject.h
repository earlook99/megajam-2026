// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "CarryableObject.generated.h"

class UStaticMeshComponent;
class UInteractableComponent;
class UPointLightComponent;
class ACarrySlot;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCarryStateChangedSignature, ACarryableObject*, CarryableObject, AActor*, Interactor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCarryPlacedInSlotSignature, ACarryableObject*, CarryableObject, ACarrySlot*, Slot);

/**
 * Common actor for objects that the player can pick up, carry around, drop on the ground,
 * or place into an ACarrySlot (e.g., bones, pots, lanterns, snowman substitutes).
 */
UCLASS(Blueprintable)
class LITTLEGOD_API ACarryableObject : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ACarryableObject();

	/** Fired when this object is picked up by an actor. */
	UPROPERTY(BlueprintAssignable, Category = "Carry|Events")
	FOnCarryStateChangedSignature OnPickedUp;

	/** Fired when this object is dropped onto the ground. */
	UPROPERTY(BlueprintAssignable, Category = "Carry|Events")
	FOnCarryStateChangedSignature OnDropped;

	/** Fired when this object is placed into a slot. */
	UPROPERTY(BlueprintAssignable, Category = "Carry|Events")
	FOnCarryPlacedInSlotSignature OnPlacedInSlot;

protected:
	/** Visual and collision mesh for the carryable item. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	/** Interactable component that displays the pickup prompt and handles interaction range. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInteractableComponent> InteractableComponent;

	/** Cantrip minor magic glow active while this object is lifted and carried. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Carry|VFX")
	TObjectPtr<UPointLightComponent> MagicGlowLight;

	/** Tag identifying the kind of item (e.g. "Bone", "Pot", "Lantern"). Checked by ACarrySlot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carry")
	FName ItemTag = NAME_None;

	/** Optional socket on the carrier's skeletal mesh to attach to. If None or not found, attaches to the carrier root with HoldOffset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carry|Attachment")
	FName AttachSocketName = TEXT("Carry");

	/** Relative location offset applied when attached to the carrier root (no socket). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carry|Attachment")
	FVector HoldOffset = FVector(60.0f, 0.0f, 10.0f);

	/** Relative location offset applied when attached to AttachSocketName. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carry|Attachment")
	FVector SocketHoldOffset = FVector::ZeroVector;

	/** Relative rotation applied when attached to the carrier. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carry|Attachment")
	FRotator HoldRotation = FRotator::ZeroRotator;

	/** Whether this object can be picked up again after being placed in an ACarrySlot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carry")
	bool bCanPickUpAfterPlaced = true;

	/**
	 * If true, disables wall collision checks while carried so the object can pass through walls freely.
	 * If false, UInteractionComponent blocks the carrier from pushing this object into non-walkable walls.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carry")
	bool bDisableCollisionWhileCarried = false;

	/** If true, dropping this object will release it at its current held transform instead of tracing down to the floor. Useful for physics drops like falling snowballs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carry|Drop")
	bool bDropFromCarrierHoldLocation = false;

	/** If true, physics simulation is always enabled when dropped onto the ground (e.g. falling snowballs). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carry|Physics")
	bool bSimulatePhysicsWhenDropped = false;

	/** Optional story flag effect applied via UStoryStateSubsystem::ApplyEffect when picked up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carry|Story")
	FString OnPickedUpEffect;

	/** Optional story flag effect applied via UStoryStateSubsystem::ApplyEffect when dropped on the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carry|Story")
	FString OnDroppedEffect;

	/** Optional story flag condition required before the player is allowed to pick up this object. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carry|Story")
	FString PickupCondition;

	/** Actor currently carrying this object, if any. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Carry")
	TWeakObjectPtr<AActor> CarrierActor;

	/** Slot currently holding this object, if any. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Carry")
	TWeakObjectPtr<ACarrySlot> CurrentSlot;

	/** Whether this object is currently being carried. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Carry")
	bool bIsCarried = false;

	/** Saved collision mode from before the object was picked up. */
	ECollisionEnabled::Type SavedCollisionEnabled = ECollisionEnabled::QueryAndPhysics;

	/** Saved physics simulation state from before the object was picked up. */
	bool bSavedSimulatePhysics = false;

	virtual void BeginPlay() override;

	/** Applies a story flag effect string through UStoryStateSubsystem if non-empty. */
	void ApplyStoryEffect(const FString& EffectString) const;

	/** Evaluates a story flag condition string through UStoryStateSubsystem. Empty returns true. */
	bool EvaluateStoryCondition(const FString& ConditionString) const;

	/** Blueprint hook called when picked up. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Carry|Events", meta = (DisplayName = "On Picked Up"))
	void ReceiveOnPickedUp(AActor* Carrier);

	/** Blueprint hook called when dropped on the ground. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Carry|Events", meta = (DisplayName = "On Dropped"))
	void ReceiveOnDropped(AActor* FormerCarrier);

	/** Blueprint hook called when placed into a slot. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Carry|Events", meta = (DisplayName = "On Placed In Slot"))
	void ReceiveOnPlacedInSlot(ACarrySlot* Slot, AActor* Placer);

public:
	// ~Begin IInteractable Interface
	virtual void OnInteract_Implementation(AActor* Interactor) override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual FText GetInteractPromptText_Implementation() const override;
	// ~End IInteractable Interface

	/** Returns true if the given actor can pick up this object right now. */
	UFUNCTION(BlueprintPure, Category = "Carry")
	bool CanBePickedUpBy(AActor* Interactor) const;

	/** Attaches the object to Carrier and disables collision/physics. Called by UInteractionComponent. */
	UFUNCTION(BlueprintCallable, Category = "Carry")
	bool PickUp(AActor* Carrier);

	/** Detaches the object from its carrier and places it at the given world transform on the ground. */
	UFUNCTION(BlueprintCallable, Category = "Carry")
	void DropAtLocation(const FVector& DropLocation, const FRotator& DropRotation);

	/** Snaps and attaches the object to the given slot. Called by ACarrySlot. */
	UFUNCTION(BlueprintCallable, Category = "Carry")
	void NotifyPlacedInSlot(ACarrySlot* Slot, AActor* Placer);

	/** Returns the item tag used for slot filtering. */
	UFUNCTION(BlueprintPure, Category = "Carry")
	FName GetItemTag() const { return ItemTag; }

	/** Sets the item tag used for slot filtering. */
	UFUNCTION(BlueprintCallable, Category = "Carry")
	void SetItemTag(FName InTag) { ItemTag = InTag; }

	/** Sets whether this object drops directly from its held transform instead of floor-tracing. */
	UFUNCTION(BlueprintCallable, Category = "Carry|Drop")
	void SetDropFromCarrierHoldLocation(bool bDrop) { bDropFromCarrierHoldLocation = bDrop; }

	/** Sets whether physics simulation is enabled when dropped. */
	UFUNCTION(BlueprintCallable, Category = "Carry|Physics")
	void SetSimulatePhysicsWhenDropped(bool bSimulate) { bSimulatePhysicsWhenDropped = bSimulate; }

	/** Returns true if physics simulation is enabled when dropped. */
	UFUNCTION(BlueprintPure, Category = "Carry|Physics")
	bool ShouldSimulatePhysicsWhenDropped() const { return bSimulatePhysicsWhenDropped; }

	/** Returns whether this object is currently carried by an actor. */
	UFUNCTION(BlueprintPure, Category = "Carry")
	bool IsCarried() const { return bIsCarried; }

	/** Returns the actor currently carrying this object, or nullptr. */
	UFUNCTION(BlueprintPure, Category = "Carry")
	AActor* GetCarrierActor() const { return CarrierActor.Get(); }

	/** Returns true if this object drops directly from its held transform instead of floor-tracing. */
	UFUNCTION(BlueprintPure, Category = "Carry|Drop")
	bool ShouldDropFromCarrierHoldLocation() const { return bDropFromCarrierHoldLocation; }

	/** Returns the slot this object is currently placed in, or nullptr. */
	UFUNCTION(BlueprintPure, Category = "Carry")
	ACarrySlot* GetCurrentSlot() const { return CurrentSlot.Get(); }

	/** Returns whether this object is allowed to be picked up again once placed in a slot. */
	UFUNCTION(BlueprintPure, Category = "Carry")
	bool CanPickUpAfterPlaced() const { return bCanPickUpAfterPlaced; }

	/** Returns true if wall collision checks are disabled while this object is carried. */
	UFUNCTION(BlueprintPure, Category = "Carry")
	bool IsCollisionDisabledWhileCarried() const { return bDisableCollisionWhileCarried; }

	/** Returns the static mesh component. */
	UFUNCTION(BlueprintPure, Category = "Carry")
	UStaticMeshComponent* GetMeshComponent() const { return MeshComponent; }

	/** Returns the interactable component. */
	UFUNCTION(BlueprintPure, Category = "Carry")
	UInteractableComponent* GetInteractableComponent() const { return InteractableComponent; }
};

