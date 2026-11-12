// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "CarrySlot.generated.h"

class USceneComponent;
class USphereComponent;
class UInteractableComponent;
class ACarryableObject;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnCarrySlotChangedSignature, ACarrySlot*, Slot, ACarryableObject*, CarryableObject, AActor*, Interactor);

/**
 * Target placement slot where the player can place a carried ACarryableObject
 * (e.g., stove for the pot, stepping-stone spots for bones, snowman stack slots).
 * Applies story flag effects through UStoryStateSubsystem::ApplyEffect when items are placed or removed.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API ACarrySlot : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ACarrySlot();

	/** Fired when an item is placed into this slot. */
	UPROPERTY(BlueprintAssignable, Category = "CarrySlot|Events")
	FOnCarrySlotChangedSignature OnItemPlaced;

	/** Fired when an item is removed from this slot. */
	UPROPERTY(BlueprintAssignable, Category = "CarrySlot|Events")
	FOnCarrySlotChangedSignature OnItemRemoved;

protected:
	/** Root scene component. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Query-only sphere volume so UInteractionComponent::UpdateNearbyInteractables overlap scans detect this slot even without a mesh. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> DetectionSphere;

	/** Transform point where a placed ACarryableObject snaps and attaches. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SnapPoint;

	/** Interactable component that displays the placement prompt when the player approaches while holding a matching item. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInteractableComponent> InteractableComponent;

	/** Required ItemTag on the ACarryableObject. If None, any ACarryableObject is accepted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CarrySlot")
	FName RequiredItemTag = NAME_None;

	/** Whether an item placed in this slot is allowed to be picked up again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CarrySlot")
	bool bAllowRemovingPlacedItem = true;

	/** Optional lower slot that must hold an item before this slot can accept an item (used for ordered stacking). */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "CarrySlot|Stacking")
	TObjectPtr<ACarrySlot> PrerequisiteLowerSlot;

	/** Optional upper slot stacked on top of this slot; while the upper slot is occupied, this slot's item cannot be removed. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "CarrySlot|Stacking")
	TObjectPtr<ACarrySlot> DependentUpperSlot;

	/** Optional object already placed in this slot when the level starts. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "CarrySlot")
	TObjectPtr<ACarryableObject> InitialPlacedObject;

	/** Optional story flag condition required to place an item into this slot (evaluated via UStoryStateSubsystem::EvaluateCondition). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CarrySlot|Story")
	FString PlaceCondition;

	/** Story flag effect string applied via UStoryStateSubsystem::ApplyEffect when an item is placed (e.g. "Sun_BonePlaced1"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CarrySlot|Story")
	FString OnPlacedEffect;

	/** Story flag effect string applied via UStoryStateSubsystem::ApplyEffect when an item is removed (e.g. "!Sun_BonePlaced1"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CarrySlot|Story")
	FString OnRemovedEffect;

	/** Currently placed object in this slot, if any. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "CarrySlot")
	TWeakObjectPtr<ACarryableObject> PlacedObject;

	virtual void BeginPlay() override;

	/** Applies a story flag effect string through UStoryStateSubsystem if non-empty. */
	void ApplyStoryEffect(const FString& EffectString) const;

	/** Evaluates a story flag condition string through UStoryStateSubsystem. Empty returns true. */
	bool EvaluateStoryCondition(const FString& ConditionString) const;

	/** Blueprint hook called when an item is placed into this slot. */
	UFUNCTION(BlueprintImplementableEvent, Category = "CarrySlot|Events", meta = (DisplayName = "On Item Placed"))
	void ReceiveOnItemPlaced(ACarryableObject* Object, AActor* Placer);

	/** Blueprint hook called when an item is removed from this slot. */
	UFUNCTION(BlueprintImplementableEvent, Category = "CarrySlot|Events", meta = (DisplayName = "On Item Removed"))
	void ReceiveOnItemRemoved(ACarryableObject* Object, AActor* Remover);

public:
	// ~Begin IInteractable Interface
	virtual void OnInteract_Implementation(AActor* Interactor) override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual FText GetInteractPromptText_Implementation() const override;
	// ~End IInteractable Interface

	/** Returns true if this slot is currently empty and can accept the given CarryableObject. */
	UFUNCTION(BlueprintPure, Category = "CarrySlot")
	bool CanAcceptObject(const ACarryableObject* Object) const;

	/** Returns true if the currently placed item is allowed to be removed right now. */
	UFUNCTION(BlueprintPure, Category = "CarrySlot")
	bool CanRemoveItem() const;

	/** Places the given object into this slot, snapping it to SnapPoint and applying OnPlacedEffect. */
	UFUNCTION(BlueprintCallable, Category = "CarrySlot")
	bool PlaceObject(ACarryableObject* Object, AActor* Placer = nullptr, bool bApplyStoryEffect = true);

	/** Called when the placed object is picked up from this slot; clears PlacedObject and applies OnRemovedEffect. */
	UFUNCTION(BlueprintCallable, Category = "CarrySlot")
	void NotifyItemRemoved(ACarryableObject* Object, AActor* Remover = nullptr);

	/** Returns true if an object is currently placed in this slot. */
	UFUNCTION(BlueprintPure, Category = "CarrySlot")
	bool IsOccupied() const { return PlacedObject.IsValid(); }

	/** Returns the object currently placed in this slot, or nullptr. */
	UFUNCTION(BlueprintPure, Category = "CarrySlot")
	ACarryableObject* GetPlacedObject() const { return PlacedObject.Get(); }

	/** Returns the scene component where placed items snap to. */
	UFUNCTION(BlueprintPure, Category = "CarrySlot")
	USceneComponent* GetSnapPoint() const { return SnapPoint; }

	/** Returns the interactable component. */
	UFUNCTION(BlueprintPure, Category = "CarrySlot")
	UInteractableComponent* GetInteractableComponent() const { return InteractableComponent; }
};

