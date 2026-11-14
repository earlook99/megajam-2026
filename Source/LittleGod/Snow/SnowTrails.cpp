// Copyright Epic Games, Inc. All Rights Reserved.

#include "Snow/SnowTrails.h"
#include "Interaction/RollableObject.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Canvas.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"

DEFINE_LOG_CATEGORY_STATIC(LogSnowTrails, Log, All);

namespace SnowTrailParams
{
	// M_SnowStamp parameters.
	const FName StampTime(TEXT("StampTime"));
	const FName Shape(TEXT("Shape"));
	const FName TileCode(TEXT("TileCode"));

	// MPC_Snow parameters.
	const FName TrailWindow(TEXT("TrailWindow"));
	const FName TrailTileCycle(TEXT("TrailTileCycle"));
	const FName TrailFadeTime(TEXT("TrailFadeTime"));
	const FName SnowTime(TEXT("SnowTime"));

	// Cleared texels read as marks made this long before the level started, so they never show.
	constexpr float EmptyTime = -100000.0f;
	// A tile code no world tile has, so cleared texels never match.
	constexpr float EmptyTileCode = -1.0f;
	// World tiles are told apart by their index modulo this, per axis, so a mark repeats only this many windows away
	// (about 49 km at the default window), far beyond any view. The code (x + cycle * y) stays an exact integer in the
	// R32 float channel. The snow cover reads the same value from MPC_Snow.
	constexpr int32 TileCycle = 2048;

	/** Tile index modulo TileCycle, also for negative tiles (matches the shader's floor-based modulo). */
	int32 CycleIndex(int32 Tile)
	{
		return ((Tile % TileCycle) + TileCycle) % TileCycle;
	}
}

ASnowTrails::ASnowTrails()
{
	PrimaryActorTick.bCanEverTick = true;
	// Stamps follow this frame's movement.
	PrimaryActorTick.TickGroup = TG_PostPhysics;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

#if WITH_EDITORONLY_DATA
	// It follows the player, so World Partition must not unload it with the cell it was placed in.
	bIsSpatiallyLoaded = false;
#endif
}

void ASnowTrails::BeginPlay()
{
	Super::BeginPlay();

	if (!TrailTarget || !StampMaterial || !ParameterCollection)
	{
		UE_LOG(LogSnowTrails, Warning, TEXT("%s: TrailTarget, StampMaterial or ParameterCollection is not set; no snow trails."), *GetName());
		SetActorTickEnabled(false);
		return;
	}

	using namespace SnowTrailParams;
	UKismetRenderingLibrary::ClearRenderTarget2D(this, TrailTarget, FLinearColor(EmptyTime, EmptyTileCode, 0.0f, 0.0f));


	WindowCenter = FVector2D(GetActorLocation());
	PushParameters();
}

UMaterialInstanceDynamic* ASnowTrails::GetStamp(bool bFoot, int32 Code)
{
	using namespace SnowTrailParams;
	TMap<int32, TObjectPtr<UMaterialInstanceDynamic>>& Stamps = bFoot ? FootStamps : RoundStamps;
	if (const TObjectPtr<UMaterialInstanceDynamic>* Found = Stamps.Find(Code))
	{
		return *Found;
	}

	UMaterialInstanceDynamic* Stamp = UMaterialInstanceDynamic::Create(StampMaterial, this);
	Stamp->SetScalarParameterValue(Shape, bFoot ? 0.0f : 1.0f);
	Stamp->SetScalarParameterValue(TileCode, Code);
	Stamp->SetScalarParameterValue(StampTime, GetWorld()->GetTimeSeconds());
	Stamps.Add(Code, Stamp);
	return Stamp;
}

void ASnowTrails::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ParameterCollection)
	{
		// A fade time of 0 tells the snow cover that no trail actor is driving the target, so marks are hidden instead of frozen.
		UKismetMaterialLibrary::SetScalarParameterValue(this, ParameterCollection, SnowTrailParams::TrailFadeTime, 0.0f);
	}

	Super::EndPlay(EndPlayReason);
}

void ASnowTrails::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		WindowCenter = FVector2D(Pawn->GetActorLocation());
	}

	TArray<FStamp> Stamps;
	UpdateCharacters(Stamps);
	UpdateRollables(Stamps);

	// Drop trackers of actors that were destroyed.
	for (auto It = Trackers.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			It.RemoveCurrent();
		}
	}

	DrawStamps(Stamps);
	PushParameters();
}

bool ASnowTrails::IsInWindow(const FVector& WorldLocation) const
{
	const FVector2D Offset = FVector2D(WorldLocation) - WindowCenter;
	const float HalfWindow = WindowSize * 0.5f;
	return FMath::Abs(Offset.X) < HalfWindow && FMath::Abs(Offset.Y) < HalfWindow;
}

void ASnowTrails::UpdateCharacters(TArray<FStamp>& OutStamps)
{
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		ACharacter* Character = *It;
		const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
		const FVector Feet = Character->GetActorLocation() - FVector(0.0f, 0.0f, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		if (!Movement || Character->IsHidden() || !IsInWindow(Feet))
		{
			Trackers.Remove(Character);
			continue;
		}

		FTracker& Tracker = Trackers.FindOrAdd(Character);
		const FVector2D Location(Feet);
		if (!Tracker.bInitialized || !Movement->IsMovingOnGround())
		{
			// A jump or fall restarts the stride, and the first step on the ground leaves a print where the character touches down.
			Tracker.LastLocation = Location;
			Tracker.Travelled = StrideLength;
			Tracker.bInitialized = true;
			continue;
		}

		const FVector2D Step = Location - Tracker.LastLocation;
		Tracker.LastLocation = Location;
		if (Step.IsNearlyZero())
		{
			continue;
		}
		Tracker.Travelled += Step.Size();
		if (Tracker.Travelled < StrideLength)
		{
			continue;
		}

		Tracker.Travelled = FMath::Fmod(Tracker.Travelled, StrideLength);
		Tracker.bLeftFoot = !Tracker.bLeftFoot;

		const FVector2D Forward = Step.GetSafeNormal();
		const FVector2D Right(-Forward.Y, Forward.X);
		FStamp& Stamp = OutStamps.AddDefaulted_GetRef();
		Stamp.Location = Location + Right * (Tracker.bLeftFoot ? -FootSpacing : FootSpacing);
		Stamp.Size = FootSize;
		Stamp.YawDegrees = FMath::RadiansToDegrees(FMath::Atan2(Forward.Y, Forward.X));
		Stamp.bFoot = true;
	}
}

void ASnowTrails::UpdateRollables(TArray<FStamp>& OutStamps)
{
	for (TActorIterator<ARollableObject> It(GetWorld()); It; ++It)
	{
		ARollableObject* Rollable = *It;
		const FVector Center = Rollable->GetActorLocation();
		if (Rollable->IsCarried() || Rollable->IsHidden() || !IsInWindow(Center))
		{
			Trackers.Remove(Rollable);
			continue;
		}

		const float Radius = Rollable->GetRollingRadius();
		FCollisionQueryParams Query(SCENE_QUERY_STAT(SnowTrailGround), false, Rollable);
		FHitResult Hit;
		const bool bOnGround = GetWorld()->LineTraceSingleByChannel(
			Hit, Center, Center - FVector(0.0f, 0.0f, Radius + SnowballGroundTolerance), ECC_Visibility, Query);

		FTracker& Tracker = Trackers.FindOrAdd(Rollable);
		const FVector2D Location(Center);
		const float MarkDiameter = Radius * 2.0f * SnowballMarkScale;
		if (!bOnGround)
		{
			Tracker.bInitialized = false;
			continue;
		}

		// The first contact after a lift or fall leaves a mark right away.
		if (Tracker.bInitialized && FVector2D::Distance(Location, Tracker.LastLocation) < MarkDiameter * SnowballMarkSpacing)
		{
			continue;
		}

		Tracker.LastLocation = Location;
		Tracker.bInitialized = true;

		FStamp& Stamp = OutStamps.AddDefaulted_GetRef();
		Stamp.Location = FVector2D(Hit.ImpactPoint);
		Stamp.Size = FVector2D(MarkDiameter, MarkDiameter);
		Stamp.YawDegrees = 0.0f;
		Stamp.bFoot = false;
	}
}

void ASnowTrails::DrawStamps(const TArray<FStamp>& Stamps)
{
	if (Stamps.IsEmpty())
	{
		return;
	}

	using namespace SnowTrailParams;
	const float Now = GetWorld()->GetTimeSeconds();
	// Every stamp drawn this frame shares one time; the tile code is fixed per instance.
	for (const TPair<int32, TObjectPtr<UMaterialInstanceDynamic>>& Pair : FootStamps)
	{
		Pair.Value->SetScalarParameterValue(StampTime, Now);
	}
	for (const TPair<int32, TObjectPtr<UMaterialInstanceDynamic>>& Pair : RoundStamps)
	{
		Pair.Value->SetScalarParameterValue(StampTime, Now);
	}

	UCanvas* Canvas = nullptr;
	FVector2D CanvasSize;
	FDrawToRenderTargetContext Context;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, TrailTarget, Canvas, CanvasSize, Context);
	if (!Canvas)
	{
		return;
	}

	const float PixelsPerCm = CanvasSize.X / WindowSize;
	for (const FStamp& Stamp : Stamps)
	{
		// The target wraps, so a stamp is placed at its world position modulo the window.
		const FVector2D Pixel(FMath::Frac(Stamp.Location.X / WindowSize) * CanvasSize.X, FMath::Frac(Stamp.Location.Y / WindowSize) * CanvasSize.Y);
		const FVector2D PixelSize = Stamp.Size * PixelsPerCm;
		const float Reach = PixelSize.Size() * 0.5f;
		const int32 TileX = FMath::FloorToInt32(Stamp.Location.X / WindowSize);
		const int32 TileY = FMath::FloorToInt32(Stamp.Location.Y / WindowSize);

		// A stamp that crosses an edge of the target is drawn again on the opposite side. That copy covers world points
		// in the neighbouring tile (shifting the drawing left by one target width covers the tile to the right).
		for (int32 WrapX = -1; WrapX <= 1; ++WrapX)
		{
			const float X = Pixel.X + WrapX * CanvasSize.X;
			if (X + Reach < 0.0f || X - Reach > CanvasSize.X)
			{
				continue;
			}
			for (int32 WrapY = -1; WrapY <= 1; ++WrapY)
			{
				const float Y = Pixel.Y + WrapY * CanvasSize.Y;
				if (Y + Reach < 0.0f || Y - Reach > CanvasSize.Y)
				{
					continue;
				}
				const int32 Code = CycleIndex(TileX - WrapX) + TileCycle * CycleIndex(TileY - WrapY);
				Canvas->K2_DrawMaterial(GetStamp(Stamp.bFoot, Code), FVector2D(X, Y) - PixelSize * 0.5f, PixelSize, FVector2D::ZeroVector, FVector2D::UnitVector, Stamp.YawDegrees);
			}
		}
	}

	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);
}

void ASnowTrails::PushParameters()
{
	using namespace SnowTrailParams;
	UKismetMaterialLibrary::SetScalarParameterValue(this, ParameterCollection, TrailWindow, WindowSize);
	UKismetMaterialLibrary::SetScalarParameterValue(this, ParameterCollection, TrailTileCycle, TileCycle);
	UKismetMaterialLibrary::SetScalarParameterValue(this, ParameterCollection, TrailFadeTime, FadeTime);
	UKismetMaterialLibrary::SetScalarParameterValue(this, ParameterCollection, SnowTime, GetWorld()->GetTimeSeconds());
}
