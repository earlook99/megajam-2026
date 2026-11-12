// Copyright Epic Games, Inc. All Rights Reserved.

#include "Suspicion/SkyWatcher.h"
#include "Suspicion/SuspicionSubsystem.h"
#include "DrawDebugHelpers.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

ASkyWatcher::ASkyWatcher()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ASkyWatcher::BeginPlay()
{
	Super::BeginPlay();

	ResolveDirectionalLight();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			WatchTimerHandle,
			this,
			&ASkyWatcher::EvaluatePlayerExposure,
			CheckInterval,
			true
		);
	}
}

void ASkyWatcher::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WatchTimerHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void ASkyWatcher::ResolveDirectionalLight()
{
	if (DirectionMode != ESkyWatcherDirectionMode::FromDirectionalLight || TargetDirectionalLight)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ADirectionalLight> It(World); It; ++It)
		{
			TargetDirectionalLight = *It;
			break;
		}
	}
}

void ASkyWatcher::SetWatcherActive(bool bNewActive)
{
	if (bWatcherActive == bNewActive)
	{
		return;
	}

	bWatcherActive = bNewActive;
	if (!bWatcherActive && bIsPlayerExposed)
	{
		bIsPlayerExposed = false;
		ReceiveOnExposureChanged(false);
		OnExposureChanged.Broadcast(false);
	}
}

void ASkyWatcher::EvaluatePlayerExposure()
{
	if (!bWatcherActive)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	USuspicionSubsystem* SuspicionSubsystem = World->GetSubsystem<USuspicionSubsystem>();
	if (!SuspicionSubsystem)
	{
		return;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
	if (!PlayerPawn)
	{
		return;
	}

	const bool bNewExposed = TraceExposureForPawn(PlayerPawn);
	if (bNewExposed != bIsPlayerExposed)
	{
		bIsPlayerExposed = bNewExposed;
		ReceiveOnExposureChanged(bIsPlayerExposed);
		OnExposureChanged.Broadcast(bIsPlayerExposed);
	}

	const float Delta = bIsPlayerExposed
		? (SuspicionIncreaseRate * CheckInterval)
		: (-SuspicionDecreaseRate * CheckInterval);

	if (!FMath::IsNearlyZero(Delta))
	{
		SuspicionSubsystem->AddSuspicion(Delta);
	}
}

bool ASkyWatcher::TraceExposureForPawn(APawn* PlayerPawn) const
{
	UWorld* World = GetWorld();
	if (!World || !PlayerPawn)
	{
		return false;
	}

	const FVector TraceStart = PlayerPawn->GetActorLocation() + FVector(0.0f, 0.0f, SampleVerticalOffset);
	FVector TraceEnd;

	if (DirectionMode == ESkyWatcherDirectionMode::FromDirectionalLight)
	{
		FVector TowardSkyDirection = FVector::UpVector;
		if (TargetDirectionalLight)
		{
			TowardSkyDirection = -TargetDirectionalLight->GetActorForwardVector().GetSafeNormal();
		}
		TraceEnd = TraceStart + TowardSkyDirection * TraceDistance;
	}
	else
	{
		TraceEnd = GetActorLocation();
	}

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SkyWatcherShadeTrace), false, PlayerPawn);
	QueryParams.AddIgnoredActor(this);

	TArray<AActor*> AttachedActors;
	PlayerPawn->GetAttachedActors(AttachedActors, true, true);
	QueryParams.AddIgnoredActors(AttachedActors);

	FHitResult Hit;
	const bool bBlocked = World->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, TraceChannel, QueryParams);
	const bool bExposed = !bBlocked;

#if ENABLE_DRAW_DEBUG
	if (bDrawDebugTrace)
	{
		const FColor LineColor = bExposed ? FColor::Red : FColor::Green;
		const FVector DrawEnd = bBlocked ? Hit.ImpactPoint : TraceEnd;
		DrawDebugLine(World, TraceStart, DrawEnd, LineColor, false, CheckInterval * 1.1f, 0, 1.5f);
	}
#endif

	return bExposed;
}

