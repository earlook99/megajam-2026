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
	/** Root scene component. */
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

	/** Shape type (Sphere vs Cylinder). Used for rolling rotation orientation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling")
	ERollableShapeType ShapeType = ERollableShapeType::Sphere;

	/** Effective rolling radius in centimeters (used to compute visual roll rotation angle). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling", meta = (ClampMin = "5.0"))
	float RollingRadius = 50.0f;

	/** Distance in front of the roller character where the object rests while being pushed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Placement", meta = (ClampMin = "10.0"))
	float ForwardHoldDistance = 120.0f;

	/** Maximum downward trace distance to detect ground and snap to slopes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rolling|Movement", meta = (ClampMin = "20.0"))
	float GroundTraceDistance = 150.0f;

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

	/** Current actor rolling this object, if any. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Rolling")
	TWeakObjectPtr<AActor> RollerActor;

	/** Whether this object is currently being rolled. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Rolling")
	bool bIsRolling = false;

	// Saved movement settings of the roller
	float SavedMaxWalkSpeed = 0.0f;
	float SavedMaxAcceleration = 0.0f;
	FRotator SavedRotationRate = FRotator::ZeroRotator;
	float SavedBrakingDeceleration = 0.0f;

	/** Previous actor location used to calculate delta movement for rolling rotation. */
	FVector LastLocation = FVector::ZeroVector;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Applies inertia movement settings to the roller character. */
	void ApplyInertiaToRoller(AActor* Roller);

	/** Restores saved movement settings to the roller character. */
	void RestoreInertiaFromRoller(AActor* Roller);

	/** Updates actor transform to stay in front of roller and calculates mesh visual roll rotation. */
	void UpdateRollingPosition(float DeltaTime);

public:
	/** Starts rolling this object with the given roller actor. */
	UFUNCTION(BlueprintCallable, Category = "Rolling")
	bool StartRolling(AActor* Roller);

	/** Stops rolling this object and releases it. */
	UFUNCTION(BlueprintCallable, Category = "Rolling")
	bool StopRolling();

	/** Returns true if this object is currently being rolled. */
	UFUNCTION(BlueprintPure, Category = "Rolling")
	bool IsRolling() const { return bIsRolling; }

	/** Returns the actor currently rolling this object. */
	UFUNCTION(BlueprintPure, Category = "Rolling")
	AActor* GetRollerActor() const { return RollerActor.Get(); }

	// --- IInteractable Interface ---
	virtual void OnInteract_Implementation(AActor* Interactor) override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual FText GetInteractPromptText_Implementation() const override;
};

