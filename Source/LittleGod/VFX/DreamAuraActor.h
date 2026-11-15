// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DreamAuraActor.generated.h"

class USceneComponent;
class UInstancedStaticMeshComponent;
class UPointLightComponent;

/**
 * Fairytale dream aura effect in the Baby God Room.
 * Gently floats pastel dream sparkles and magical ambient glow around the storybook and sleeping gods.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API ADreamAuraActor : public AActor
{
	GENERATED_BODY()

public:
	ADreamAuraActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Instanced meshes for floating dream sparkle specks. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> SparkleInstances;

	/** Soft magical dream light at the center. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> DreamLight;

	/** Number of floating dream sparkle specks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DreamAura", meta = (ClampMin = "6", ClampMax = "40"))
	int32 SparkleCount = 18;

	/** Radius around the actor origin within which sparkles float (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DreamAura", meta = (ClampMin = "50.0"))
	float FloatRadius = 240.0f;

	/** Maximum float height above the actor origin (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DreamAura", meta = (ClampMin = "50.0"))
	float FloatHeight = 180.0f;

	/** Vertical rising speed (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DreamAura", meta = (ClampMin = "5.0"))
	float RiseSpeed = 28.0f;

private:
	struct FSparkleData
	{
		float Phase = 0.0f;
		float Angle = 0.0f;
		float RadialDist = 0.0f;
		float CurrentZ = 0.0f;
		float SpeedMultiplier = 1.0f;
	};

	TArray<FSparkleData> Sparkles;
};

