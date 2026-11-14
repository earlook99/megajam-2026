// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SnowWeather.generated.h"

class UMaterialInterface;
class UNiagaraComponent;
class UStoryFlagComponent;

/**
 * Snow chapter snowfall. Fills a box around the player with falling flakes once; flakes that leave the box re-enter at
 * the opposite face and fade out near the faces, so the snow never runs out however fast the player moves or falls.
 * Stops the snow once the story condition on its StoryFlag component holds (by default, every piece of the snowman
 * placed). Uses NS_Snow.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API ASnowWeather : public AActor
{
	GENERATED_BODY()

public:
	ASnowWeather();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Snow|Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Falling flakes (NS_Snow). This actor drives its user parameters. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Snow|Components")
	TObjectPtr<UNiagaraComponent> SnowComponent;

	/** The snow stops when this component's StateCondition holds. An empty condition never stops it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Snow|Components")
	TObjectPtr<UStoryFlagComponent> StopFlag;

	/** Flake sprite material (MI_Snow). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow")
	TObjectPtr<UMaterialInterface> FlakeMaterial;

	/** Keep the snow box around the player pawn. Off = it stays where the actor is placed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow")
	bool bFollowPlayer = true;

	/** Height of the box center above the followed point (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow")
	float BoxCenterHeight = 300.0f;

	/** Size of the box of flakes kept around the followed point (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow")
	FVector BoxSize = FVector(3000.0f, 3000.0f, 1600.0f);

	/** Number of flakes in the box. Density is FlakeCount divided by the box volume. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow", meta = (ClampMin = "0"))
	int32 FlakeCount = 20000;

	/** Fall speed (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow", meta = (ClampMin = "1.0"))
	float FallSpeed = 120.0f;

	/** Steady sideways drift (cm/s, world). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow")
	FVector Drift = FVector(30.0f, 15.0f, 0.0f);

	/** Strength of the swirling noise that makes flakes flutter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow", meta = (ClampMin = "0.0"))
	float Flutter = 60.0f;

	/** Flake sprite size (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow")
	FVector2D FlakeSize = FVector2D(14.0f, 14.0f);

	/** Flake opacity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Opacity = 0.9f;

	/** Seconds the snowfall takes to fade out once the stop condition holds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow", meta = (ClampMin = "0.0"))
	float StopDuration = 4.0f;

private:
	UFUNCTION()
	void HandleStopStateChanged(bool bActive, bool bInstant);

	/** Moves the actor to the player and the flakes' wrap box with it. */
	void FollowPlayer();

	/** Removes the flakes for good once the snow has stopped. */
	void FinishSnow();

	/** 1 while snowing, eases to 0 after the stop condition holds. */
	float SnowAlpha = 1.0f;
	bool bStopping = false;
};
