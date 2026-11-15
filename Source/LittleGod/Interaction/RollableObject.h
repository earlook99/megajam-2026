// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/Interactable.h"
#include "RollableObject.generated.h"

class USceneComponent;
class USphereComponent;
class UStaticMeshComponent;
class UInteractableComponent;
class UPointLightComponent;
class ACarrySlot;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRollStateChangedSignature, ARollableObject*, RollableObject, bool, bIsRolling);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRollStartedSignature, ARollableObject*, RollableObject, AActor*, Roller);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRollEndedSignature, ARollableObject*, RollableObject, AActor*, Roller);

/** Shape classification for rolling behavior and visual rotation calculation. */
UENUM(BlueprintType)
enum class ERollableShapeType : uint8
{
	Sphere UMETA(DisplayName = "Sphere"),
	Cylinder UMETA(DisplayName = "Cylinder")
};

/**
 * Base actor for rollable objects (e.g. snowballs, corks) pushed directly by the player.
 * Uses kinematic movement and sweep collision instead of physics simulation.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API ARollableObject : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ARollableObject();

	virtual void Tick(float DeltaTime) override;

	/** Fired when rolling state changes (started or stopped). */
	UPROPERTY(BlueprintAssignable, Category = "Rolling|Events")
	FOnRollStateChangedSignature OnRollStateChanged;

	/** Fired when rolling starts. */
	UPROPERTY(BlueprintAssignable, Category = "Rolling|Events")
	FOnRollStartedSignature OnRollStarted;

	/** Fired when rolling ends. */
	UPROPERTY(BlueprintAssignable, Category = "Rolling|Events")
	FOnRollEndedSignature OnRollEnded;

protected:
	/** Root scene component (kept as root to preserve existing Blueprint component hierarchies). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Visual mesh component that visually rotates as the object is rolled. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	/** Collision sphere component used for sweep movement and obstacle collision. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> CollisionComponent;

	/** Interactable component providing interaction prompt and detection. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInteractableComponent> InteractableComponent;

	/** Audio component for looping rolling sounds. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class UAudioComponent> RollAudioComponent;

	/** Cantrip minor magic glow active while this object is being rolled by the player. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rolling|VFX")
	TObjectPtr<UPointLightComponent> MagicGlowLight;

	/** Looping sound played while rolling along the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Audio")
	TObjectPtr<USoundBase> RollLoopSound;

	/** Shape type (Sphere vs Cylinder). Used for rolling rotation orientation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling")
	ERollableShapeType ShapeType = ERollableShapeType::Sphere;

	/** Item tag identifying this rollable object (e.g. "SnowballBody", "SnowballHead", "Cork"). Checked by ACarrySlot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling")
	FName ItemTag = NAME_None;

	/** Effective rolling radius in centimeters (used to compute visual roll rotation angle). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling", meta = (ClampMin = "5.0"))
	float RollingRadius = 50.0f;

	/** Distance in front of the roller character where the object rests while being pushed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Placement", meta = (ClampMin = "10.0"))
	float ForwardHoldDistance = 120.0f;

	/** Maximum downward trace distance to detect ground and snap to slopes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Movement", meta = (ClampMin = "20.0"))
	float GroundTraceDistance = 150.0f;

	/** Maximum upward height change (cm) allowed in a single step before rolling stops automatically. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Movement", meta = (ClampMin = "10.0"))
	float MaxStepUpHeight = 45.0f;

	/** Maximum downward drop height (cm) before rolling mode terminates and the object falls by gravity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Movement", meta = (ClampMin = "10.0"))
	float MaxDropHeight = 40.0f;

	/**
	 * If true, an obstacle the object cannot climb while being rolled stops it like a wall: a kerb or solid fence taller
	 * than MaxStepUpHeight, or a bank too steep to walk on. The roller is also kept from walking into the stopped object.
	 * If false, a low contact is only a wall when a face too steep to walk on is found 8 cm behind it, MaxStepUpHeight + 15 cm
	 * above it, so lower kerbs and receding banks are rolled into.
	 * Judged with line probes, so an obstacle that is open at probe height (a rail fence) can be missed. Two shapes are
	 * judged wrong: a low bump with a sloped face on rising ground stops the object, and a tread shallower than the object
	 * in front of a wall is stepped onto.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Movement")
	bool bBlockUnclimbableObstacles = false;

	/** Downward gravity acceleration (cm/s^2) when the object falls after rolling ends over a ledge. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Movement", meta = (ClampMin = "100.0"))
	float GravityAcceleration = 980.0f;

	/** Ground friction deceleration (cm/s^2) applied to remaining rolling velocity after release. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Movement", meta = (ClampMin = "10.0"))
	float ReleaseFrictionDeceleration = 320.0f;

	/** Responsiveness of velocity tracking toward the hold point in front of the roller. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Movement", meta = (ClampMin = "1.0"))
	float HoldFollowStiffness = 14.0f;

	/** Multiplier for slope gravity while rolling (uphill resists, downhill accelerates). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Movement", meta = (ClampMin = "0.0"))
	float SlopeGravityMultiplier = 0.65f;

	/** Maximum horizontal distance (cm) the object can lag behind the target hold position before rolling is automatically cancelled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Movement", meta = (ClampMin = "30.0"))
	float MaxDetachDistance = 145.0f;

	/** Maximum vertical height difference (cm) between roller bottom and object bottom before rolling is automatically cancelled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Movement", meta = (ClampMin = "30.0"))
	float MaxVerticalReachDiff = 85.0f;

	/** If true, releasing via Interact (E) stops momentum immediately, while detachments (ledges, obstacles) preserve momentum. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Movement")
	bool bStopMomentumOnIntentionalRelease = true;

	// --- Inertia Settings applied to Roller's CharacterMovementComponent ---

	/** Maximum walk speed while rolling this object. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Inertia", meta = (ClampMin = "50.0"))
	float RollMaxWalkSpeed = 240.0f;

	/** Maximum acceleration while rolling (lower value = slower speed buildup, higher inertia). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Inertia", meta = (ClampMin = "50.0"))
	float RollMaxAcceleration = 350.0f;

	/** Rotation rate yaw in deg/sec while rolling (lower value = harder to turn). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Inertia", meta = (ClampMin = "10.0"))
	float RollRotationRateYaw = 75.0f;

	/** Braking deceleration while rolling (lower value = slides further before coming to a stop). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Inertia", meta = (ClampMin = "50.0"))
	float RollBrakingDeceleration = 450.0f;

	/** Prompt text displayed when ready to roll. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|UI")
	FText RollPromptText;

	/** Prompt text displayed when currently rolling. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|UI")
	FText StopRollPromptText;

	/** If true, the object is pinned/fixed in place (e.g. seated in a slot or mechanism) and cannot be rolled or simulate physics. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling")
	bool bIsFixed = false;

	/** If true, interacting with E triggers heavy two-handed rolling mode. If false, E picks up the object in hands. In both modes, body bump rolls by physics. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Interaction")
	bool bHeavyRollMode = false;

	/** Prompt text displayed when ready to pick up in carry mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|UI")
	FText PickUpPromptText;

	/** Prompt text displayed when currently carried in carry mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|UI")
	FText DropPromptText;

	/** Relative location offset applied when carried in hands. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Attachment")
	FVector HoldOffset = FVector(60.0f, 0.0f, 10.0f);

	/** Relative rotation applied when carried in hands. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Attachment")
	FRotator HoldRotation = FRotator::ZeroRotator;

	// --- Ship Tilt Driven Rolling (Wind Chapter Cork) ---

	/** If true, this object rolls along ShipTiltRollAxis according to AWindShipDirector's tilt after being dropped by the player. Auto-enabled when ItemTag == "Cork". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|ShipTilt")
	bool bUseShipTiltRolling = false;

	/** World-space lateral axis along which positive ship roll (+RollDegrees) drives this object. Positive = toward sailor/leak side (+Y), Negative = toward high-side wall (-Y). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|ShipTilt")
	FVector ShipTiltRollAxis = FVector(0.0f, 1.0f, 0.0f);

	/** Minimum ship roll angle in degrees required to trigger tilt rolling. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|ShipTilt", meta = (ClampMin = "0.1"))
	float ShipTiltAngleThreshold = 0.6f;

	/** Acceleration in cm/s^2 when rolling by ship tilt. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|ShipTilt", meta = (ClampMin = "50.0"))
	float ShipTiltAcceleration = 600.0f;

	/** Maximum rolling speed in cm/s when driven by ship tilt. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|ShipTilt", meta = (ClampMin = "50.0"))
	float ShipTiltMaxSpeed = 420.0f;

	/** World-space start location where the cork is placed when the player interacts to roll it (just outside the hatch light patch). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|ShipTilt")
	FVector TiltRollStartLocation = FVector(0.0f, -195.0f, 42.0f);

	/** True once the player has triggered this object for tilt rolling at least once (keeps it resting in its initial crate until used). */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Rolling|ShipTilt")
	bool bHasBeenDroppedForTiltRoll = false;

	/** True when the object rolled toward the high-side wall (-ShipTiltRollAxis) and stopped there; cleared when picked up again. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Rolling|ShipTilt")
	bool bStoppedAtHighWall = false;

	/** Committed tilt roll direction (+1 = toward sailor/low side, -1 = toward high-side wall, 0 = waiting for tilt). */
	UPROPERTY(Transient)
	int32 CommittedTiltDirection = 0;

	/** Current speed along ShipTiltRollAxis * CommittedTiltDirection. */
	UPROPERTY(Transient)
	float CurrentTiltRollSpeed = 0.0f;

	/** Actor currently carrying this object in hands, if any. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Rolling")
	TWeakObjectPtr<AActor> CarrierActor;

	/** Whether this object is currently carried in hands. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Rolling")
	bool bIsCarried = false;

	/** Current actor rolling this object, if any. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Rolling")
	TWeakObjectPtr<AActor> RollerActor;

	/** Slot currently holding this object, if any. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Rolling")
	TWeakObjectPtr<ACarrySlot> CurrentSlot;

	/** Whether this object is currently being rolled. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Rolling")
	bool bIsRolling = false;

	/** Whether physics was paused because story time / dialogue was frozen. */
	UPROPERTY(Transient)
	bool bPhysicsPausedForStory = false;

	/** Linear velocity saved while story time / dialogue is frozen. */
	FVector SavedStoryFrozenLinearVelocity = FVector::ZeroVector;

	/** Angular velocity saved while story time / dialogue is frozen. */
	FVector SavedStoryFrozenAngularVelocity = FVector::ZeroVector;

	/** Horizontal velocity (cm/s) preserved when rolling stops or the object drops off a ledge. */
	FVector ReleaseVelocity = FVector::ZeroVector;

	/** Last recorded forward direction of the roller for visual cylinder rotation after release. */
	FVector LastRollerForwardAxis = FVector::ForwardVector;

	/** Last recorded right axis of the roller for visual cylinder rotation after release. */
	FVector LastRollerRightAxis = FVector::RightVector;

	// Saved movement settings of the roller
	float SavedMaxWalkSpeed = 0.0f;
	float SavedMaxAcceleration = 0.0f;
	FRotator SavedRotationRate = FRotator::ZeroRotator;
	float SavedBrakingDeceleration = 0.0f;
	bool bSavedOrientRotationToMovement = true;
	ECollisionResponse SavedPawnCollisionResponse = ECR_Block;

	/** Previous actor location used to calculate delta movement for rolling rotation. */
	FVector LastLocation = FVector::ZeroVector;

	/** Mesh rotation relative to the collision sphere as authored, before any rolling; restored when placed in a slot so faced meshes (snowman) look forward. */
	FRotator InitialMeshRelativeRotation = FRotator::ZeroRotator;

	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Applies inertia movement settings to the roller character. */
	void ApplyInertiaToRoller(AActor* Roller);

	/** Restores saved movement settings to the roller character. */
	void RestoreInertiaFromRoller(AActor* Roller);

	/** Updates actor transform to stay in front of roller and calculates mesh visual roll rotation. */
	void UpdateRollingPosition(float DeltaTime);

	/** Updates ship-tilt driven rolling along ShipTiltRollAxis when dropped in a level with AWindShipDirector. */
	void UpdateShipTiltRolling(float DeltaTime);

	/** Monitors story sequence / dialogue pause state and freezes/resumes physics simulation accordingly. */
	void UpdateStoryFreezeState();

	/** Switches physics simulation on the primitive component. */
	void SetSimulatePhysicsState(bool bEnablePhysics);

	/** Returns the primitive component responsible for physics and movement. */
	UPrimitiveComponent* GetPhysicsPrimitive() const;

public:
	/** Starts rolling this object with the given roller actor. */
	UFUNCTION(BlueprintCallable, Category = "Rolling")
	bool StartRolling(AActor* Roller);

	/** Stops rolling this object and releases it. If bIntentionalRelease is true, momentum is stopped when bStopMomentumOnIntentionalRelease is enabled. */
	UFUNCTION(BlueprintCallable, Category = "Rolling")
	bool StopRolling(bool bIntentionalRelease = false);

	/** Pins or unpins this object in place (disabling physics and interaction when fixed). */
	UFUNCTION(BlueprintCallable, Category = "Rolling")
	void SetFixed(bool bNewFixed);

	/** Returns true if this object is fixed in place. */
	UFUNCTION(BlueprintPure, Category = "Rolling")
	bool IsFixed() const { return bIsFixed; }

	/** Returns true if this object is currently being rolled. */
	UFUNCTION(BlueprintPure, Category = "Rolling")
	bool IsRolling() const { return bIsRolling; }

	/** Returns the actor currently rolling this object. */
	UFUNCTION(BlueprintPure, Category = "Rolling")
	AActor* GetRollerActor() const { return RollerActor.Get(); }

	/** Returns the item tag of this rollable object. */
	UFUNCTION(BlueprintPure, Category = "Rolling")
	FName GetItemTag() const { return ItemTag; }

	/** Sets the item tag of this rollable object. */
	UFUNCTION(BlueprintCallable, Category = "Rolling")
	void SetItemTag(FName InTag) { ItemTag = InTag; }

	/** Snaps and pins this rollable object into the given slot. */
	UFUNCTION(BlueprintCallable, Category = "Rolling")
	void NotifyPlacedInSlot(ACarrySlot* Slot, AActor* Placer);

	/** Returns the slot this object is currently placed in, or nullptr. */
	UFUNCTION(BlueprintPure, Category = "Rolling")
	ACarrySlot* GetCurrentSlot() const { return CurrentSlot.Get(); }

	UFUNCTION(BlueprintPure, Category = "Rolling")
	USphereComponent* GetCollisionComponent() const { return CollisionComponent; }

	UFUNCTION(BlueprintPure, Category = "Rolling")
	UStaticMeshComponent* GetMeshComponent() const { return MeshComponent; }

	UFUNCTION(BlueprintPure, Category = "Rolling")
	float GetRollingRadius() const { return RollingRadius; }

	/** Distance in front of the roller at which the object is held while it rolls (clears the roller's capsule). */
	float GetHoldDistance(const AActor* Roller) const;

	/** Walk speed a character rolling this object is limited to. */
	float GetRollMaxWalkSpeed() const { return RollMaxWalkSpeed; }

	UFUNCTION(BlueprintCallable, Category = "Rolling")
	void SetRollingRadius(float NewRadius);

	/** Sets whether this object uses heavy two-handed roll mode (true) or hand carry mode (false). */
	UFUNCTION(BlueprintCallable, Category = "Rolling")
	void SetHeavyRollMode(bool bHeavy);

	UFUNCTION(BlueprintPure, Category = "Rolling")
	bool IsHeavyRollMode() const { return bHeavyRollMode; }

	UFUNCTION(BlueprintPure, Category = "Rolling")
	bool IsCarried() const { return bIsCarried; }

	UFUNCTION(BlueprintPure, Category = "Rolling")
	AActor* GetCarrierActor() const { return CarrierActor.Get(); }

	/** Picks up this object in hands. */
	UFUNCTION(BlueprintCallable, Category = "Rolling")
	bool PickUp(AActor* Carrier);

	/** Drops this object from hands at the given location and rotation. */
	UFUNCTION(BlueprintCallable, Category = "Rolling")
	void Drop(const FVector& DropLocation, const FRotator& DropRotation);

	/** Drops this object from hands at its current held transform into physics simulation. */
	UFUNCTION(BlueprintCallable, Category = "Rolling")
	void DropAtHoldLocation();

	void UpdatePromptText();

	// --- IInteractable Interface ---
	virtual void OnInteract_Implementation(AActor* Interactor) override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual FText GetInteractPromptText_Implementation() const override;
};

