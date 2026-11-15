// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/CarryableObject.h"
#include "Interaction/Interactable.h"
#include "WindPuzzleActors.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UInteractableComponent;
class AWindShipDirector;

/**
 * Carryable ship lantern with both Unlit and Lit visual/gameplay states.
 * Lit at AWindFireSource (cabin stove) and used to light AWindCompassBinnacle.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API AWindLantern : public ACarryableObject
{
	GENERATED_BODY()

public:
	AWindLantern();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Inner glowing flame mesh visible when bIsLit is true. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wind|Lantern")
	TObjectPtr<UStaticMeshComponent> FlameMesh;

	/** Warm point light active when bIsLit is true. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wind|Lantern")
	TObjectPtr<UPointLightComponent> FlameLight;

	/** Whether the lantern currently holds fire. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Lantern")
	bool bIsLit = false;

	/** Sets the lit state and updates flame mesh, light, and prompt text. */
	UFUNCTION(BlueprintCallable, Category = "Wind|Lantern")
	void SetLit(bool bNewLit);

	/** Returns true if the lantern is currently lit. */
	UFUNCTION(BlueprintPure, Category = "Wind|Lantern")
	bool IsLit() const { return bIsLit; }

private:
	UFUNCTION()
	void HandleStoryFlagChanged(FName Flag, bool bNewValue);

	void RefreshVisualState();
};

/**
 * Cabin stove / hearth where the player lights AWindLantern.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API AWindFireSource : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AWindFireSource();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> StoveBodyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> EmberMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> HearthLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInteractableComponent> InteractableComponent;

	/** Story flag applied when the lantern is lit from this stove. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|FireSource")
	FString OnLitEffect = TEXT("Wind_LanternLit");

	/** Sound played when the lantern is lit from this stove. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|FireSource|Audio")
	TObjectPtr<USoundBase> IgniteSound;

	// ~Begin IInteractable Interface
	virtual void OnInteract_Implementation(AActor* Interactor) override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual FText GetInteractPromptText_Implementation() const override;
	// ~End IInteractable Interface
};

/**
 * Compass Binnacle at the helm with a movable Wind-Shield Hood and a Compass Lamp (Unlit / Lit states).
 * Gusts blow out the compass lamp if lit while the Wind-Shield Hood is open.
 * Lighting the compass lamp with the Wind-Shield Hood closed sets Wind_CompassLit.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API AWindCompassBinnacle : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AWindCompassBinnacle();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PedestalMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> CompassBowlMesh;

	/** Compass card sitting inside the compass box (CompassBowlMesh). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> CompassDialMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> HoodPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> HoodMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> CompassLampMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> CompassFlameMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> CompassLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> LanternDockPoint;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInteractableComponent> InteractableComponent;

	/** True when the wind-shield hood is closed over the compass lamp to block wind gusts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Compass")
	bool bIsHoodClosed = false;

	/** True when the compass lamp is currently lit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Compass")
	bool bIsCompassLit = false;

	/** Story flag set when the wind-shield hood is closed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Compass")
	FString HoodClosedFlag = TEXT("Wind_HoodClosed");

	/** Story flag set when the compass lamp is lit AND protected by the wind-shield hood. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Compass")
	FString CompassLitFlag = TEXT("Wind_CompassLit");

	/** Sound played when closing the wind-shield hood. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Compass|Audio")
	TObjectPtr<USoundBase> CloseHoodSound;

	/** Sound played when lighting the compass lamp. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Compass|Audio")
	TObjectPtr<USoundBase> IgniteSound;

	// ~Begin IInteractable Interface
	virtual void OnInteract_Implementation(AActor* Interactor) override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual FText GetInteractPromptText_Implementation() const override;
	// ~End IInteractable Interface

private:
	UFUNCTION()
	void HandleStoryFlagChanged(FName Flag, bool bNewValue);

	void RefreshVisualState();
	void CheckSolvedAndDockLantern(AActor* Interactor);

	TWeakObjectPtr<AWindShipDirector> CachedDirector;
};

/**
 * Mast, Sail, high Pulley, and Hanging Bucket mechanism.
 * Unhooking the bucket lets the next wind gust swing the bucket into the pulley,
 * freeing the jammed pulley and reefing/lowering the sail (setting Wind_SailLowered).
 */
UCLASS(Blueprintable)
class LITTLEGOD_API AWindBucketPulley : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	AWindBucketPulley();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PulleyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> HookPostMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> BucketPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> BucketRopeMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> BucketMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SailPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> SailMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInteractableComponent> InteractableComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Pulley")
	bool bBucketUnhooked = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Pulley")
	bool bSailLowered = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Pulley")
	FString UnhookedFlag = TEXT("Wind_BucketUnhooked");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Pulley")
	FString SailLoweredFlag = TEXT("Wind_SailLowered");

	/** Sound played when unhooking the bucket latch. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Pulley|Audio")
	TObjectPtr<USoundBase> UnhookSound;

	/** Sound played when the swinging bucket strikes the pulley. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Pulley|Audio")
	TObjectPtr<USoundBase> PulleyClankSound;

	/** Sound played when reefing the sail ropes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|Pulley|Audio")
	TObjectPtr<USoundBase> RopePullSound;

	// ~Begin IInteractable Interface
	virtual void OnInteract_Implementation(AActor* Interactor) override;
	virtual bool CanInteract_Implementation(AActor* Interactor) const override;
	virtual FText GetInteractPromptText_Implementation() const override;
	// ~End IInteractable Interface

private:
	UFUNCTION()
	void HandleStoryFlagChanged(FName Flag, bool bNewValue);

	void RefreshVisualState();

	float GustStrikeProgress = 0.0f;
	TWeakObjectPtr<AWindShipDirector> CachedDirector;
};

/**
 * Cargo hold hanging lamp that continuously points downward relative to AWindShipDirector's tilt,
 * giving the player a clear visual indicator of the ship's current roll direction below deck.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API AWindHangingLamp : public AActor
{
	GENERATED_BODY()

public:
	AWindHangingLamp();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> PendulumPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> ChainMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> LampMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> LampLight;

	/** Multiplier applied to ship tilt so the pendulum swing is easy to read in the cargo hold. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|HangingLamp")
	float TiltVisualMultiplier = 2.5f;

	/** Sound played as the ship rocks and the lamp swings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|HangingLamp|Audio")
	TObjectPtr<USoundBase> ShipCreakSound;

private:
	TWeakObjectPtr<AWindShipDirector> CachedDirector;
	float LastCreakTime = 0.0f;
};

/**
 * Cargo hold pooling bilge water and hull leak visual indicator.
 * Tilts toward the low side of the hold with AWindShipDirector and drains when Wind_LeakPlugged becomes true.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API AWindBilgeWater : public AActor
{
	GENERATED_BODY()

public:
	AWindBilgeWater();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> WaterPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> WaterPlaneMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> LeakSprayMesh;

	/** Continuous water leaking audio component active until the leak is plugged. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class UAudioComponent> LeakAudioComponent;

	/** Sound asset played while water is leaking into the hold. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|BilgeWater|Audio")
	TObjectPtr<USoundBase> WaterLeakSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind|BilgeWater")
	FString LeakPluggedFlag = TEXT("Wind_LeakPlugged");

private:
	UFUNCTION()
	void HandleStoryFlagChanged(FName Flag, bool bNewValue);

	bool bLeakPlugged = false;
	float DrainAlpha = 0.0f;
	TWeakObjectPtr<AWindShipDirector> CachedDirector;
};

