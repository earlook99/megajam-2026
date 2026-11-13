// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SnowmanBuildSpot.generated.h"

class USceneComponent;
class ACarrySlot;
class ACarryableObject;

/**
 * Snow chapter actor representing the snowman stacking spot.
 * Coordinates 4 stages of stacking: Body -> Head -> Hat and Nose.
 * Employs ACarrySlot with PrerequisiteLowerSlot / DependentUpperSlot chains.
 * Exposes story flag names in details panel for level designers, and restores
 * stacked state from story flags when loading checkpoints.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API ASnowmanBuildSpot : public AActor
{
	GENERATED_BODY()

public:
	ASnowmanBuildSpot();

	virtual void BeginPlay() override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Visual base plate indicating the snowman build spot on the ground. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> BasePlate;

	// -------------------------------------------------------------------------
	// Story Flags (Exposed in details panel, customizable per level)
	// -------------------------------------------------------------------------

	/** Story flag set when the body snowball is placed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snowman|Flags")
	FName BodyPlacedFlag = FName("Snow_BodyPlaced");

	/** Story flag set when the head snowball is placed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snowman|Flags")
	FName HeadPlacedFlag = FName("Snow_HeadPlaced");

	/** Story flag set when the hat decoration is placed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snowman|Flags")
	FName HatPlacedFlag = FName("Snow_HatPlaced");

	/** Story flag set when the carrot nose decoration is placed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snowman|Flags")
	FName NosePlacedFlag = FName("Snow_NosePlaced");

	// -------------------------------------------------------------------------
	// Item Tags
	// -------------------------------------------------------------------------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snowman|Tags")
	FName BodyItemTag = FName("SnowballBody");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snowman|Tags")
	FName HeadItemTag = FName("SnowballHead");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snowman|Tags")
	FName HatItemTag = FName("SnowmanHat");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snowman|Tags")
	FName NoseItemTag = FName("SnowmanNose");

	// -------------------------------------------------------------------------
	// Slot Placement Offsets
	// -------------------------------------------------------------------------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snowman|Offsets")
	float BodyHeight = 45.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snowman|Offsets")
	float HeadHeight = 135.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snowman|Offsets")
	FVector HatOffset = FVector(0.0f, 0.0f, 195.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snowman|Offsets")
	FVector NoseOffset = FVector(40.0f, 0.0f, 135.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snowman|Placement")
	bool bAutoPlaceOnOverlap = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snowman|Placement")
	float AutoPlaceRadius = 90.0f;

	// -------------------------------------------------------------------------
	// Test Spawning (Auto-spawns test items in PIE for instant playtesting)
	// -------------------------------------------------------------------------

	/** If true, automatically spawns body/head snowballs, hat, nose and a test ramp on BeginPlay for immediate testing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snowman|Test")
	bool bSpawnTestSetup = true;

	// -------------------------------------------------------------------------
	// Spawned Slots
	// -------------------------------------------------------------------------

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Snowman|Slots")
	TObjectPtr<ACarrySlot> BodySlot;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Snowman|Slots")
	TObjectPtr<ACarrySlot> HeadSlot;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Snowman|Slots")
	TObjectPtr<ACarrySlot> HatSlot;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Snowman|Slots")
	TObjectPtr<ACarrySlot> NoseSlot;

	void SetupSlots();
	void SpawnTestItems();

public:
	UFUNCTION(BlueprintPure, Category = "Snowman")
	ACarrySlot* GetBodySlot() const { return BodySlot; }

	UFUNCTION(BlueprintPure, Category = "Snowman")
	ACarrySlot* GetHeadSlot() const { return HeadSlot; }

	UFUNCTION(BlueprintPure, Category = "Snowman")
	ACarrySlot* GetHatSlot() const { return HatSlot; }

	UFUNCTION(BlueprintPure, Category = "Snowman")
	ACarrySlot* GetNoseSlot() const { return NoseSlot; }

	/** Returns true if the snowman is fully completed (body, head, hat, nose). */
	UFUNCTION(BlueprintPure, Category = "Snowman")
	bool IsSnowmanComplete() const;
};

