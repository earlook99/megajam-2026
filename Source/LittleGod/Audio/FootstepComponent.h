// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FootstepComponent.generated.h"

class ACharacter;
class USoundBase;
class USoundAttenuation;

UENUM(BlueprintType)
enum class EFootstepSurfaceType : uint8
{
	Default UMETA(DisplayName = "Default"),
	Stone UMETA(DisplayName = "Stone"),
	Grass UMETA(DisplayName = "Grass"),
	Snow UMETA(DisplayName = "Snow"),
	Wood UMETA(DisplayName = "Wood")
};

/**
 * Common distance-travelled footstep and landing audio component for Player and NPCs.
 * Stride distance logic tracks horizontal travel while on the ground.
 * Ground line trace detects Physical Material or surface material to choose the correct SFX.
 */
UCLASS(ClassGroup=(Audio), meta=(BlueprintSpawnableComponent))
class LITTLEGOD_API UFootstepComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFootstepComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** If true, generates footsteps based on travelled distance while walking. Used as fallback for characters without footstep anim notifies (e.g. Dog). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Movement")
	bool bUseStrideDistance = false;

	/** Stride distance in centimeters between footstep sounds while walking. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Movement", meta = (ClampMin = "10.0"))
	float StrideLength = 135.0f;

	/** Maximum downward trace distance beyond capsule bottom to detect ground. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Movement", meta = (ClampMin = "10.0"))
	float GroundTraceDistance = 50.0f;

	/** Maximum hearing distance for other characters (NPCs) footsteps in cm. Beyond this distance, footsteps are completely silent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Audio", meta = (ClampMin = "100.0"))
	float MaxHearingDistance = 1500.0f;

	/** Distance within which other characters (NPCs) footsteps are at full volume before falloff begins. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Audio", meta = (ClampMin = "50.0"))
	float AttenuationInnerRadius = 250.0f;

	/** Multiplier applied to other characters (NPCs) footsteps so they don't overpower the player. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Audio", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float NpcVolumeMultiplier = 0.5f;

	/** Sound attenuation settings asset. If null, a default 3D spatialized attenuation is generated. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Audio")
	TObjectPtr<USoundAttenuation> AttenuationSettings;

	/** Volume multiplier for normal footsteps. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Audio", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float StepVolume = 0.85f;

	/** Volume multiplier for landing impact sound. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Audio", meta = (ClampMin = "0.0", ClampMax = "3.0"))
	float LandedVolume = 1.35f;

	/** Min and max pitch variation applied to footsteps. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Audio")
	FVector2D PitchRange = FVector2D(0.95f, 1.05f);

	/** Sound array for Stone surfaces. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Audio")
	TArray<TObjectPtr<USoundBase>> StoneSounds;

	/** Sound array for Grass / Dirt surfaces. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Audio")
	TArray<TObjectPtr<USoundBase>> GrassSounds;

	/** Sound array for Snow surfaces. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Audio")
	TArray<TObjectPtr<USoundBase>> SnowSounds;

	/** Sound array for Wood surfaces. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps|Audio")
	TArray<TObjectPtr<USoundBase>> WoodSounds;

	/** Plays a footstep sound directly, optionally with Landed volume. */
	UFUNCTION(BlueprintCallable, Category = "Footsteps")
	void PlayFootstep(bool bLanded = false);

	/** Returns the detected surface type at the character's feet. */
	UFUNCTION(BlueprintPure, Category = "Footsteps")
	EFootstepSurfaceType DetectSurfaceType(FHitResult& OutHit) const;

protected:
	UFUNCTION()
	void HandleLanded(const FHitResult& Hit);

private:
	TWeakObjectPtr<ACharacter> CharacterOwner;
	FVector2D LastLocation = FVector2D::ZeroVector;
	float TravelledDistance = 0.0f;
	bool bInitialized = false;

	USoundBase* SelectRandomSound(const TArray<TObjectPtr<USoundBase>>& Sounds) const;
	void LoadDefaultSoundsIfEmpty();
};

