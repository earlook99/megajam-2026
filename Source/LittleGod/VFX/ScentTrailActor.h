// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScentTrailActor.generated.h"

class USceneComponent;
class UInstancedStaticMeshComponent;
class UStoryStateSubsystem;

/**
 * Visual aroma/scent ribbon trail flowing from House A's kitchen window to Kid A in the village square.
 * Active while Sun_PotOnStove and Sun_WindowOpen hold, dissipating once Sun_KidAHome is achieved.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API AScentTrailActor : public AActor
{
	GENERATED_BODY()

public:
	AScentTrailActor();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Instanced meshes representing drifting scent puffs along the trail. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> ScentPuffInstances;

	/** Story condition string required for the scent trail to stream. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ScentTrail")
	FString ActiveCondition = TEXT("Sun_PotOnStove,Sun_WindowOpen,!Sun_KidAHome");

	/** World location where the scent originates (kitchen window). Auto-resolved if zero. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ScentTrail")
	FVector WindowOrigin = FVector::ZeroVector;

	/** World location where the scent flows toward (village square / Kid A). Auto-resolved if zero. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ScentTrail")
	FVector TargetDestination = FVector::ZeroVector;

	/** Number of animated scent puffs streaming along the trail. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ScentTrail", meta = (ClampMin = "4", ClampMax = "32"))
	int32 PuffCount = 14;

	/** Speed at which scent puffs travel along the trail curve (cycles per second). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ScentTrail", meta = (ClampMin = "0.05"))
	float FlowSpeed = 0.18f;

	/** Amplitude of the vertical sinusoidal drift wave. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ScentTrail")
	float WaveAmplitude = 35.0f;

private:
	UFUNCTION()
	void HandleStoryFlagChanged(FName Flag, bool bNewValue);

	void RefreshActiveState();
	void ResolveEndpoints();

	bool bIsTrailActive = false;
	float TrailProgress = 0.0f;
	float FadeAlpha = 0.0f;
};

