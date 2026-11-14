// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SnowTrails.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMaterialParameterCollection;
class UTextureRenderTarget2D;

/**
 * Snow chapter footprints and snowball tracks that fade after a few seconds.
 *
 * Stamps are drawn into a render target that wraps around a square window following the player: a world point maps
 * to frac(WorldXY / WindowSize), so the window never has to be scrolled. Each stamp writes the game time it was made
 * (R) and a code for the window-sized world tile it lies in (G, tile index modulo a large cycle per axis), and the snow cover in M_WatercolorBase shows a mark
 * only where the code matches its own tile and fades it by age. Points one window apart share a texel, so without the
 * code a mark would also appear a window away; with it, nothing has to be scrolled or erased.
 * Characters leave alternating footprints every stride while walking on the ground; rollable objects
 * (snowballs) leave round marks while they touch the ground.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API ASnowTrails : public AActor
{
	GENERATED_BODY()

public:
	ASnowTrails();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** RG32f target sampled by M_WatercolorBase's snow cover (RT_SnowTrail). Its address mode must wrap. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow Trails")
	TObjectPtr<UTextureRenderTarget2D> TrailTarget;

	/** Unlit masked stamp material (M_SnowStamp): writes (StampTime, TileCode) where its Shape mask is set. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow Trails")
	TObjectPtr<UMaterialInterface> StampMaterial;

	/** Receives TrailWindow, TrailTileCycle, TrailFadeTime and SnowTime for the snow cover (MPC_Snow). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow Trails")
	TObjectPtr<UMaterialParameterCollection> ParameterCollection;

	/** World size covered by the render target (cm). Only actors inside this window around the player leave marks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow Trails", meta = (ClampMin = "500.0"))
	float WindowSize = 2400.0f;

	/** Seconds a mark takes to fade away. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow Trails", meta = (ClampMin = "0.1"))
	float FadeTime = 4.0f;

	/** Distance walked between two footprints (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow Trails|Footprints", meta = (ClampMin = "5.0"))
	float StrideLength = 45.0f;

	/** Sideways distance of each footprint from the walking line (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow Trails|Footprints")
	float FootSpacing = 10.0f;

	/** Footprint size: X along the walking direction, Y across (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow Trails|Footprints")
	FVector2D FootSize = FVector2D(26.0f, 13.0f);

	/** Round mark diameter as a fraction of the snowball's rolling diameter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow Trails|Snowballs", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float SnowballMarkScale = 0.6f;

	/** Distance a snowball rolls between two marks, as a fraction of its mark diameter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow Trails|Snowballs", meta = (ClampMin = "0.05"))
	float SnowballMarkSpacing = 0.25f;

	/** A snowball counts as touching the ground when the ground is within this distance below its lowest point (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Snow Trails|Snowballs", meta = (ClampMin = "0.0"))
	float SnowballGroundTolerance = 10.0f;

private:
	struct FStamp
	{
		FVector2D Location;
		FVector2D Size;
		float YawDegrees;
		bool bFoot;
	};

	struct FTracker
	{
		FVector2D LastLocation = FVector2D::ZeroVector;
		float Travelled = 0.0f;
		bool bLeftFoot = false;
		bool bInitialized = false;
	};

	void UpdateCharacters(TArray<FStamp>& OutStamps);
	void UpdateRollables(TArray<FStamp>& OutStamps);
	void DrawStamps(const TArray<FStamp>& Stamps);
	void PushParameters();
	bool IsInWindow(const FVector& WorldLocation) const;

	/** Returns the stamp instance for a shape and tile code, creating it the first time that code is drawn. */
	UMaterialInstanceDynamic* GetStamp(bool bFoot, int32 Code);

	/** One instance per tile code met so far, so stamps of different tiles never share parameters. Only the few tiles around the player's path are ever used. */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UMaterialInstanceDynamic>> FootStamps;

	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UMaterialInstanceDynamic>> RoundStamps;

	TMap<TWeakObjectPtr<AActor>, FTracker> Trackers;

	/** Window center in world XY, the player's position. */
	FVector2D WindowCenter = FVector2D::ZeroVector;
};
