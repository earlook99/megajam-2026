// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "CarrySlot.generated.h"

class USceneComponent;
class USphereComponent;
class UStaticMeshComponent;
class UInteractableComponent;
class ACarryableObject;
class ARollableObject;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnCarrySlotChangedSignature, ACarrySlot*, Slot, ACarryableObject*, CarryableObject, AActor*, Interactor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnRollablePlacedInSlotSignature, ACarrySlot*, Slot, ARollableObject*, RollableObject, AActor*, Interactor);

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

	virtual void Tick(float DeltaTime) override;

	/** Fired when an item is placed into this slot. */
	UPROPERTY(BlueprintAssignable, Category = "CarrySlot|Events")
	FOnCarrySlotChangedSignature OnItemPlaced;

	/** Fired when an item is removed from this slot. */
	UPROPERTY(BlueprintAssignable, Category = "CarrySlot|Events")
	FOnCarrySlotChangedSignature OnItemRemoved;

	/** Fired when a rollable object is placed into this slot. */
	UPROPERTY(BlueprintAssignable, Category = "CarrySlot|Events")
	FOnRollablePlacedInSlotSignature OnRollablePlaced;

protected:
	/** Root scene component. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Query-only sphere volume so UInteractionComponent::UpdateNearbyInteractables overlap scans detect this slot even without a mesh. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> DetectionSphere;

	/** Overlap trigger sphere for auto-placement. If bAutoPlaceOnOverlap is true, falling/dropped objects entering this sphere are placed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> OverlapSphere;

	/** Transform point where a placed ACarryableObject snaps and attaches. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SnapPoint;

	/** Rising steam visual mesh active when boiling cooking pot is placed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CarrySlot|VFX")
	TObjectPtr<UStaticMeshComponent> SteamVFXMesh;

	/** Dynamic billowing steam puffs animated in Tick. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> SteamPuffs;

	/** Returns true if this slot currently holds a boiling pot (Pot tag or PotOnStove). */
	UFUNCTION(BlueprintPure, Category = "CarrySlot|VFX")
	bool IsBoilingPot() const;

	/** Interactable component that displays the placement prompt when the player approaches while holding a matching item. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInteractableComponent> InteractableComponent;

	/** Required ItemTag on the ACarryableObject. If None, any ACarryableObject is accepted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CarrySlot")
	FName RequiredItemTag = NAME_None;

	/** If true, overlapping carryable objects that match requirements are automatically placed into this slot (useful for falling snowballs). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CarrySlot|Placement")
	bool bAutoPlaceOnOverlap = true;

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

	/** Optional story flag that determines whether this slot should be restored as occupied when loading a checkpoint. If None, checks the first token in OnPlacedEffect. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CarrySlot|Story")
	FName RestoredByFlag = NAME_None;

	/** Specific object to restore in this slot when RestoredByFlag is active. If nullptr, falls back to InitialPlacedObject. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "CarrySlot|Story")
	TObjectPtr<ACarryableObject> RestoreTargetObject;

	/** Specific rollable object to restore in this slot when RestoredByFlag is active. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "CarrySlot|Story")
	TObjectPtr<ARollableObject> RestoreTargetRollableObject;

	/** Optional story flag condition required to place an item into this slot (evaluated via UStoryStateSubsystem::EvaluateCondition). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CarrySlot|Story")
	FString PlaceCondition;

	/** Story flag effect string applied via UStoryStateSubsystem::ApplyEffect when an item is placed (e.g. "Sun_BonePlaced1"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CarrySlot|Story")
	FString OnPlacedEffect;

	/** Story flag effect string applied via UStoryStateSubsystem::ApplyEffect when an item is removed (e.g. "!Sun_BonePlaced1"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CarrySlot|Story")
	FString OnRemovedEffect;

	/** Optional sound played when an object is placed in this slot. Falls back to SFX_Action_Place if null. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CarrySlot|Audio")
	TObjectPtr<USoundBase> PlaceSound;

	/** Looping audio component played while an item rests in this slot (e.g. pot boiling on stove). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class UAudioComponent> PlacedLoopAudioComponent;

	/** Optional looping sound played while this slot is occupied. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CarrySlot|Audio")
	TObjectPtr<USoundBase> PlacedLoopSound;

	/** Currently placed object in this slot, if any. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "CarrySlot")
	TWeakObjectPtr<ACarryableObject> PlacedObject;

	/** Currently placed rollable object in this slot, if any. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "CarrySlot")
	TWeakObjectPtr<ARollableObject> PlacedRollableObject;

	virtual void BeginPlay() override;

	/** Applies a story flag effect string through UStoryStateSubsystem if non-empty. */
	void ApplyStoryEffect(const FString& EffectString) const;

	/** Evaluates a story flag condition string through UStoryStateSubsystem. Empty returns true. */
	bool EvaluateStoryCondition(const FString& ConditionString) const;

	UFUNCTION()
	void OnOverlapSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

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

	/** Returns true if this slot is currently empty and can accept the given RollableObject. */
	UFUNCTION(BlueprintPure, Category = "CarrySlot")
	bool CanAcceptRollableObject(const ARollableObject* Object) const;

	/** Returns true if the currently placed item is allowed to be removed right now. */
	UFUNCTION(BlueprintPure, Category = "CarrySlot")
	bool CanRemoveItem() const;

	/** Places the given object into this slot, snapping it to SnapPoint and applying OnPlacedEffect. */
	UFUNCTION(BlueprintCallable, Category = "CarrySlot")
	bool PlaceObject(ACarryableObject* Object, AActor* Placer = nullptr, bool bApplyStoryEffect = true, bool bPlaySound = true);

	/** Places the given rollable object into this slot, snapping it to SnapPoint, setting it Fixed, and applying OnPlacedEffect. */
	UFUNCTION(BlueprintCallable, Category = "CarrySlot")
	bool PlaceRollableObject(ARollableObject* Object, AActor* Placer = nullptr, bool bApplyStoryEffect = true, bool bPlaySound = true);

	/** Called when the placed object is picked up from this slot; clears PlacedObject and applies OnRemovedEffect. */
	UFUNCTION(BlueprintCallable, Category = "CarrySlot")
	void NotifyItemRemoved(ACarryableObject* Object, AActor* Remover = nullptr);

	/** Returns true if an object is currently placed in this slot. */
	UFUNCTION(BlueprintPure, Category = "CarrySlot")
	bool IsOccupied() const { return PlacedObject.IsValid() || PlacedRollableObject.IsValid(); }

	/** Returns the object currently placed in this slot, or nullptr. */
	UFUNCTION(BlueprintPure, Category = "CarrySlot")
	ACarryableObject* GetPlacedObject() const { return PlacedObject.Get(); }

	/** Returns the rollable object currently placed in this slot, or nullptr. */
	UFUNCTION(BlueprintPure, Category = "CarrySlot")
	ARollableObject* GetPlacedRollableObject() const { return PlacedRollableObject.Get(); }

	/** Returns the scene component where placed items snap to. */
	UFUNCTION(BlueprintPure, Category = "CarrySlot")
	USceneComponent* GetSnapPoint() const { return SnapPoint; }

	/** Returns the auto-placement overlap sphere component. */
	UFUNCTION(BlueprintPure, Category = "CarrySlot")
	USphereComponent* GetOverlapSphere() const { return OverlapSphere; }

	/** Returns the interactable component. */
	UFUNCTION(BlueprintPure, Category = "CarrySlot")
	UInteractableComponent* GetInteractableComponent() const { return InteractableComponent; }

	/** Returns the required item tag. */
	UFUNCTION(BlueprintPure, Category = "CarrySlot")
	FName GetRequiredItemTag() const { return RequiredItemTag; }

	/** Returns the story flag effect applied when an item is placed. */
	UFUNCTION(BlueprintPure, Category = "CarrySlot")
	const FString& GetOnPlacedEffect() const { return OnPlacedEffect; }

	/** Returns RestoredByFlag, or the first non-negated token of OnPlacedEffect when RestoredByFlag is None. */
	FName GetRestoreFlag() const;

	/** Returns true if the restore flag is set, meaning this slot should hold an item. */
	bool IsRestoreFlagActive() const;

	/**
	 * Fills this slot without story effects or sound because its restore flag is set: RestoreTargetObject (or InitialPlacedObject),
	 * then RestoreTargetRollableObject, then the nearest free object whose ItemTag equals RequiredItemTag.
	 * Returns true if the slot is occupied afterwards.
	 */
	bool RestorePlacementFromStoryFlag();

	// ~Begin Setters
	UFUNCTION(BlueprintCallable, Category = "CarrySlot")
	void SetRequiredItemTag(FName InTag) { RequiredItemTag = InTag; }

	UFUNCTION(BlueprintCallable, Category = "CarrySlot")
	void SetAutoPlaceOnOverlap(bool bAuto) { bAutoPlaceOnOverlap = bAuto; }

	UFUNCTION(BlueprintCallable, Category = "CarrySlot")
	void SetPrerequisiteLowerSlot(ACarrySlot* InSlot) { PrerequisiteLowerSlot = InSlot; }

	UFUNCTION(BlueprintCallable, Category = "CarrySlot")
	void SetDependentUpperSlot(ACarrySlot* InSlot) { DependentUpperSlot = InSlot; }

	UFUNCTION(BlueprintCallable, Category = "CarrySlot")
	void SetOnPlacedEffect(const FString& InEffect) { OnPlacedEffect = InEffect; }

	UFUNCTION(BlueprintCallable, Category = "CarrySlot")
	void SetRestoredByFlag(FName InFlag) { RestoredByFlag = InFlag; }

	UFUNCTION(BlueprintCallable, Category = "CarrySlot")
	void SetRestoreTargetObject(ACarryableObject* InObject) { RestoreTargetObject = InObject; }

	UFUNCTION(BlueprintCallable, Category = "CarrySlot")
	void SetRestoreTargetRollableObject(ARollableObject* InObject) { RestoreTargetRollableObject = InObject; }
	// ~End Setters
};

