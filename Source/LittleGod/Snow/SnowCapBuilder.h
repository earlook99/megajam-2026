// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SnowCapBuilder.generated.h"

class UBoxComponent;
class UMaterialInterface;
class UStaticMeshComponent;

/**
 * Bakes a layer of fallen snow on top of the level geometry inside its box, as one static mesh with real thickness.
 *
 * Build Snow Cap (editor only) copies every static, upward-facing surface inside the box, remeshes it evenly, drops the
 * parts that cannot see the sky (under roofs and overhangs), lifts the rest by the snow thickness and adds gentle lumps.
 * Where the layer ends at a drop (a ledge, a step down) it rounds down to the edge and hangs slightly over it; where it
 * ends against a wall it runs up to the wall at full thickness; where the snow carries on onto the next surface (a ramp
 * meeting a floor) it keeps its full thickness. The result is saved as a static mesh asset and shown by this actor's Cap
 * component, so nothing is computed at runtime. UV2 and UV3 store each vertex's snow lift in cm, so a material can melt
 * the layer back onto the surface.
 *
 * Only plain static mesh components with Static mobility get snow (not instanced meshes or landscapes). Anything with
 * collision blocks the sky, so geometry without collision (decorative awnings) does not shelter the ground. The layer
 * always rounds off at the box sides, so place the box around the whole play area. With World Partition, load the whole
 * box area before building: unloaded actors are neither covered nor traced.
 */
UCLASS()
class LITTLEGOD_API ASnowCapBuilder : public AActor
{
	GENERATED_BODY()

public:
	ASnowCapBuilder();

	/** Rebuilds the snow layer from the geometry inside the box and saves it to the mesh asset. */
	UFUNCTION(CallInEditor, Category = "Snow Cap")
	void BuildSnowCap();

protected:
	/** Geometry inside this box gets snow. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Snow Cap|Components")
	TObjectPtr<UBoxComponent> Bounds;

	/** Shows the baked snow layer. Kept at the world origin because the mesh is baked in world space. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Snow Cap|Components")
	TObjectPtr<UStaticMeshComponent> Cap;

	/** Snow material for the layer (a watercolor instance with UseSnow on, so footprints show). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow Cap")
	TObjectPtr<UMaterialInterface> SnowMaterial;

	/** Folder of the baked mesh asset. */
	UPROPERTY(EditAnywhere, Category = "Snow Cap")
	FString AssetFolder = TEXT("/Game/Game/Chapters/Snow/Generated");

	/** The asset is named SM_SnowCap_<CapName>; empty uses the level name. Give each builder in a level its own name. */
	UPROPERTY(EditAnywhere, Category = "Snow Cap")
	FString CapName;

	/** Snow depth away from edges (cm). */
	UPROPERTY(EditAnywhere, Category = "Snow Cap|Shape", meta = (ClampMin = "1.0"))
	float Thickness = 15.0f;

	/** Distance over which the layer rounds down to an open edge (cm). */
	UPROPERTY(EditAnywhere, Category = "Snow Cap|Shape", meta = (ClampMin = "1.0"))
	float EdgeRoundness = 25.0f;

	/** How far the layer hangs over an open edge (cm). */
	UPROPERTY(EditAnywhere, Category = "Snow Cap|Shape", meta = (ClampMin = "0.0"))
	float EdgeOverhang = 4.0f;

	/** How far the overhanging rim droops below the surface it lies on (cm). */
	UPROPERTY(EditAnywhere, Category = "Snow Cap|Shape", meta = (ClampMin = "0.0"))
	float EdgeDroop = 3.0f;

	/** Height of the small lumps on the surface (cm). */
	UPROPERTY(EditAnywhere, Category = "Snow Cap|Shape", meta = (ClampMin = "0.0"))
	float LumpHeight = 4.0f;

	/** Typical width of the small lumps (cm). */
	UPROPERTY(EditAnywhere, Category = "Snow Cap|Shape", meta = (ClampMin = "10.0"))
	float LumpSize = 120.0f;

	/** Slow variation of the depth over large distances, as a fraction of Thickness. */
	UPROPERTY(EditAnywhere, Category = "Snow Cap|Shape", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DepthVariation = 0.3f;

	/** Surfaces steeper than this angle from horizontal get no snow (degrees). */
	UPROPERTY(EditAnywhere, Category = "Snow Cap|Coverage", meta = (ClampMin = "0.0", ClampMax = "89.0"))
	float MaxSlopeAngle = 45.0f;

	/** Edge length of the layer's triangles (cm). Smaller is smoother and heavier. */
	UPROPERTY(EditAnywhere, Category = "Snow Cap|Coverage", meta = (ClampMin = "5.0"))
	float Resolution = 20.0f;

	/** An edge counts as touching a wall when a wall stands within this distance beyond it (cm). */
	UPROPERTY(EditAnywhere, Category = "Snow Cap|Coverage", meta = (ClampMin = "1.0"))
	float WallSearchDistance = 30.0f;

	/**
	 * An edge counts as continuing onto the next snow-covered surface when that surface is at most this far below it (cm),
	 * on top of the drop that surface's own slope makes just beyond the edge.
	 */
	UPROPERTY(EditAnywhere, Category = "Snow Cap|Coverage", meta = (ClampMin = "0.0"))
	float StepTolerance = 3.0f;

	/**
	 * Actors that neither get snow nor block it (for example props that move). Pawns, physics-simulated, hidden-in-game
	 * and editor-only components are always left out the same way.
	 */
	UPROPERTY(EditAnywhere, Category = "Snow Cap|Coverage")
	TArray<TObjectPtr<AActor>> ExcludedActors;

private:
	FString GetCapAssetName() const;
};
