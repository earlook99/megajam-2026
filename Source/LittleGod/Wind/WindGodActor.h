// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WindGodActor.generated.h"

class USceneComponent;
class USkeletalMeshComponent;
class AWindShipDirector;
class UNiagaraComponent;

/**
 * Wind God sky puppet driven by AWindShipDirector's gust phases.
 *
 * Puffs its cheeks and leans back while inhaling, shuts its eyes and leans into the blow, then relaxes as the gust
 * subsides. Set the skeletal mesh on the placed instance; it needs the CheekMorph and EyesMorph morph targets.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API AWindGodActor : public AActor
{
	GENERATED_BODY()

public:
	AWindGodActor();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	// -------------------------------------------------------------------------
	// Components
	// -------------------------------------------------------------------------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WindGod|Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Leans and puffs the body. Sits PivotHeight above the root so the god tips around its waist instead of its feet. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WindGod|Components")
	TObjectPtr<USceneComponent> Pivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WindGod|Components")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	/** Watercolor wind streaks streaming from the Wind God's mouth during the blow phase. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WindGod|Components")
	TObjectPtr<UNiagaraComponent> BreathNiagaraComponent;

	// -------------------------------------------------------------------------
	// References
	// -------------------------------------------------------------------------

	/** Gust cycle source. Found in the level at BeginPlay when left empty. */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "WindGod")
	TObjectPtr<AWindShipDirector> Director;

	/** Attach to the director's EnvironmentRoot at BeginPlay so the god tilts with the sea and sky. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WindGod")
	bool bAttachToEnvironment = true;

	// -------------------------------------------------------------------------
	// Face
	// -------------------------------------------------------------------------

	/** Morph target that puffs the cheeks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WindGod")
	FName CheekMorph = TEXT("CheekPuff");

	/** Morph target that closes the eyes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WindGod")
	FName EyesMorph = TEXT("EyesClosed");

	/** Cheek puff left at the end of the blow, before it relaxes during the subside (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WindGod", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BlowEndCheek = 0.15f;

	/** Time the eyes take to shut after the blow starts (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WindGod", meta = (ClampMin = "0.01"))
	float EyeCloseTime = 0.15f;

	/** Time the eyes take to open at the end of the blow, fully open when the watcher wakes (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WindGod", meta = (ClampMin = "0.01"))
	float EyeOpenTime = 0.2f;

	// -------------------------------------------------------------------------
	// Body
	// -------------------------------------------------------------------------

	/** Height of the lean pivot above the actor origin (cm). The mesh is offset down by the same amount. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WindGod")
	float PivotHeight = 30.0f;

	/** Yaw of the mesh relative to the actor, so the mesh's facing lines up with actor +X (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WindGod")
	float MeshYaw = -90.0f;

	/** Backward lean at the end of the inhale (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WindGod", meta = (ClampMin = "0.0"))
	float InhaleLeanBackDeg = 6.0f;

	/** Forward lean reached while blowing (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WindGod", meta = (ClampMin = "0.0"))
	float BlowLeanForwardDeg = 8.0f;

	/** Extra body scale at full cheek puff (0.05 = 5% larger). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WindGod", meta = (ClampMin = "0.0"))
	float PuffScale = 0.05f;

	/** Time the lean takes to swing from the backward lean to the forward lean after the blow starts (s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WindGod", meta = (ClampMin = "0.01"))
	float LeanSwingTime = 0.4f;

private:
	/** Writes the morph targets, lean and puff to the components. Lean is in degrees, positive forward toward actor +X. */
	void ApplyPose(float Cheek, float Eyes, float LeanDeg);
};
