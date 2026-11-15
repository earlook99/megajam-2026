// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeatherRecovery.generated.h"

class ALight;
class ASkyLight;
class AExponentialHeightFog;
class APostProcessVolume;
class USceneComponent;
class UMaterialInstanceDynamic;
class UMaterialParameterCollection;
class UStoryFlagComponent;

USTRUCT(BlueprintType)
struct FWeatherLightTrack
{
	GENERATED_BODY()

	/** Must not be Static; static lights ignore runtime changes. The rotation track also needs it to be Movable. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Weather Recovery")
	TObjectPtr<ALight> Light;

	/** Blend the intensity to Intensity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	bool bIntensity = false;

	/** Intensity the light ends at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery", meta=(EditCondition="bIntensity"))
	float Intensity = 0.0f;

	/** Blend the color to Color. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	bool bColor = false;

	/** Color the light ends at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery", meta=(EditCondition="bColor"))
	FLinearColor Color = FLinearColor::White;

	/** Blend the actor rotation to Rotation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	bool bRotation = false;

	/** World rotation the light ends at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery", meta=(EditCondition="bRotation"))
	FRotator Rotation = FRotator::ZeroRotator;
};

USTRUCT(BlueprintType)
struct FWeatherSkyLightTrack
{
	GENERATED_BODY()

	/** Must not be Static. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Weather Recovery")
	TObjectPtr<ASkyLight> SkyLight;

	/** Intensity the sky light ends at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	float Intensity = 1.0f;
};

USTRUCT(BlueprintType)
struct FWeatherFogTrack
{
	GENERATED_BODY()

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Weather Recovery")
	TObjectPtr<AExponentialHeightFog> Fog;

	/** Blend the fog density to Density. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	bool bDensity = false;

	/** Fog density the fog ends at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery", meta=(EditCondition="bDensity"))
	float Density = 0.0f;

	/** Blend the fog inscattering color to InscatteringColor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	bool bInscatteringColor = false;

	/** Fog inscattering color the fog ends at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery", meta=(EditCondition="bInscatteringColor"))
	FLinearColor InscatteringColor = FLinearColor::White;
};

USTRUCT(BlueprintType)
struct FWeatherPostProcessTrack
{
	GENERATED_BODY()

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Weather Recovery")
	TObjectPtr<APostProcessVolume> Volume;

	/** Blend weight the volume ends at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery", meta=(ClampMin="0.0", ClampMax="1.0"))
	float BlendWeight = 0.0f;
};

USTRUCT(BlueprintType)
struct FWeatherCollectionScalar
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	TObjectPtr<UMaterialParameterCollection> Collection;

	/** Scalar parameter in Collection. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	FName Parameter;

	/** Value the parameter ends at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	float Value = 0.0f;
};

USTRUCT(BlueprintType)
struct FWeatherCollectionVector
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	TObjectPtr<UMaterialParameterCollection> Collection;

	/** Vector parameter in Collection. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	FName Parameter;

	/** Value the parameter ends at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	FLinearColor Value = FLinearColor::White;
};

USTRUCT(BlueprintType)
struct FWeatherMaterialScalar
{
	GENERATED_BODY()

	/** Scalar parameter name in the material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	FName Name;

	/** Value the parameter ends at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	float Value = 0.0f;
};

USTRUCT(BlueprintType)
struct FWeatherMaterialVector
{
	GENERATED_BODY()

	/** Vector parameter name in the material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	FName Name;

	/** Value the parameter ends at. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	FLinearColor Value = FLinearColor::White;
};

USTRUCT(BlueprintType)
struct FWeatherMeshMaterialTrack
{
	GENERATED_BODY()

	/** Actor whose first mesh component's material is blended. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Weather Recovery")
	TObjectPtr<AActor> Actor;

	/** Material slot on the mesh component. A dynamic instance is created for it unless it already is one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery", meta=(ClampMin="0"))
	int32 ElementIndex = 0;

	/** Scalar parameters to blend. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	TArray<FWeatherMaterialScalar> Scalars;

	/** Vector parameters to blend. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	TArray<FWeatherMaterialVector> Vectors;
};

/**
 * Blends lights, sky, fog, post process and material values from their current state to authored targets once a story
 * condition holds, then sets a flag so the level can end the chapter, e.g. the storm clearing or the snow melting.
 * Suspicion is paused from the moment the condition holds.
 * Start values are read from the scene when the blend begins, so the targets are the only thing authored. When the condition is already true
 * at BeginPlay (a checkpoint restore) the end state is applied at once.
 */
UCLASS()
class LITTLEGOD_API AWeatherRecovery : public AActor
{
	GENERATED_BODY()

public:

	AWeatherRecovery();

	virtual void Tick(float DeltaSeconds) override;

	/** Its StateCondition starts the recovery. There is no default condition. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	TObjectPtr<UStoryFlagComponent> StartFlag;

	/** Seconds after the condition holds before the blend starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery", meta=(ClampMin="0.0"))
	float StartDelay = 0.0f;

	/** Blend time in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery", meta=(ClampMin="0.0"))
	float Duration = 6.0f;

	/** Effect applied when the blend completes, e.g. Wind_StormCalmed. Empty = none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	FString FinishEffect;

	/** Hidden in game when the blend completes. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Weather Recovery")
	TArray<TObjectPtr<AActor>> ActorsToHideAtEnd;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	TArray<FWeatherLightTrack> LightTracks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	TArray<FWeatherSkyLightTrack> SkyLightTracks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	TArray<FWeatherFogTrack> FogTracks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	TArray<FWeatherPostProcessTrack> PostProcessTracks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	TArray<FWeatherCollectionScalar> CollectionScalars;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	TArray<FWeatherCollectionVector> CollectionVectors;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather Recovery")
	TArray<FWeatherMeshMaterialTrack> MeshMaterialTracks;

protected:

	virtual void PostInitializeComponents() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	UFUNCTION()
	void HandleStartStateChanged(bool bActive, bool bInstant);

	/** Reads every track's current value as the blend's start. */
	void CaptureStartValues();

	/** Writes every track at Alpha between its start and target (0 = start, 1 = target). */
	void ApplyBlend(float Alpha);

	/** Applies FinishEffect and hides ActorsToHideAtEnd. */
	void Finish();

	UPROPERTY()
	TObjectPtr<USceneComponent> SceneRoot;

	/** Dynamic material of each MeshMaterialTracks entry; parallel to it, null where unresolved. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> MeshMaterials;

	bool bStarted = false;
	bool bFinished = false;

	/** True once the start values were read, when the blend began. */
	bool bCaptured = false;
	float Elapsed = 0.0f;

	// Start values, parallel to the tracks they belong to.
	TArray<float> LightIntensityStart;
	TArray<FLinearColor> LightColorStart;
	TArray<FQuat> LightRotationStart;
	TArray<float> SkyLightIntensityStart;
	TArray<float> FogDensityStart;
	TArray<FLinearColor> FogColorStart;
	TArray<float> PostProcessWeightStart;
	TArray<float> CollectionScalarStart;
	TArray<FLinearColor> CollectionVectorStart;
	TArray<TArray<float>> MaterialScalarStart;
	TArray<TArray<FLinearColor>> MaterialVectorStart;
};
