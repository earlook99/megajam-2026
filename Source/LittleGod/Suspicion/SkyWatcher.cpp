// Copyright Epic Games, Inc. All Rights Reserved.

#include "Suspicion/SkyWatcher.h"
#include "Suspicion/SuspicionSubsystem.h"
#include "Interaction/InteractionComponent.h"
#include "Interaction/RollableObject.h"
#include "UI/InstructionSubsystem.h"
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
		if (USuspicionSubsystem* SuspicionSubsystem = World->GetSubsystem<USuspicionSubsystem>())
		{
			InstantMagicQueryHandle = SuspicionSubsystem->OnQueryInstantMagicSuspicion.AddUObject(
				this,
				&ASkyWatcher::HandleInstantMagicSuspicionQuery
			);
		}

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
	SetDetectingPlayer(false);

	if (UWorld* World = GetWorld())
	{
		if (USuspicionSubsystem* SuspicionSubsystem = World->GetSubsystem<USuspicionSubsystem>())
		{
			SuspicionSubsystem->OnQueryInstantMagicSuspicion.Remove(InstantMagicQueryHandle);
		}

		World->GetTimerManager().ClearTimer(WatchTimerHandle);
	}
	InstantMagicQueryHandle.Reset();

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
	if (!bWatcherActive)
	{
		SetDetectingPlayer(false);

		if (bIsPlayerExposed)
		{
			bIsPlayerExposed = false;
			ReceiveOnExposureChanged(false);
			OnExposureChanged.Broadcast(false);
		}
	}
}

void ASkyWatcher::SetDetectionMode(EWatcherDetectionMode NewMode)
{
	DetectionMode = NewMode;
}

void ASkyWatcher::SetDetectingPlayer(bool bNewDetecting)
{
	if (bIsDetectingPlayer == bNewDetecting)
	{
		return;
	}

	bIsDetectingPlayer = bNewDetecting;

	if (UWorld* World = GetWorld())
	{
		if (USuspicionSubsystem* SuspicionSubsystem = World->GetSubsystem<USuspicionSubsystem>())
		{
			if (bIsDetectingPlayer)
			{
				SuspicionSubsystem->RegisterActiveDetector(this);
			}
			else
			{
				SuspicionSubsystem->UnregisterActiveDetector(this);
			}
		}
	}
}

void ASkyWatcher::EvaluatePlayerExposure()
{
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

	if (!bWatcherActive)
	{
		SetDetectingPlayer(false);
		if (bIsPlayerExposed)
		{
			bIsPlayerExposed = false;
			ReceiveOnExposureChanged(false);
			OnExposureChanged.Broadcast(false);
		}

		SuspicionSubsystem->RequestSuspicionDecay(SuspicionDecreaseRate, CheckInterval);
		return;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
	if (!PlayerPawn)
	{
		SetDetectingPlayer(false);
		return;
	}

	const bool bNewExposed = TraceExposureForPawn(PlayerPawn);
	if (bNewExposed != bIsPlayerExposed)
	{
		bIsPlayerExposed = bNewExposed;
		ReceiveOnExposureChanged(bIsPlayerExposed);
		OnExposureChanged.Broadcast(bIsPlayerExposed);

		if (bIsPlayerExposed && DetectionMode == EWatcherDetectionMode::Presence)
		{
			if (UGameInstance* GI = GetGameInstance())
			{
				if (UInstructionSubsystem* InstructionSub = GI->GetSubsystem<UInstructionSubsystem>())
				{
					InstructionSub->TryShowInstruction(
						FName(TEXT("Instruction_Suspicion_Sun")),
						NSLOCTEXT("Instruction", "SunSuspicionTitle", "The Sun's Gaze"),
						NSLOCTEXT("Instruction", "SunSuspicionBody", "The gauge shows your suspicion. If it fills completely, you will awaken from the dream and restart at the latest checkpoint.\n\n- Standing outside shade under the Sun's gaze increases suspicion.\n- Take shelter in the shade to cool down and lower suspicion."),
						NSLOCTEXT("Instruction", "GotItBtn", "Got it  [E]")
					);
				}
			}
		}
	}

	bool bShouldDetect = false;
	if (bIsPlayerExposed)
	{
		if (DetectionMode == EWatcherDetectionMode::Presence)
		{
			bShouldDetect = true;
		}
		else
		{
			bShouldDetect = UInteractionComponent::IsActorUsingMinorMagic(PlayerPawn);
		}
	}

	SetDetectingPlayer(bShouldDetect);

	if (bIsDetectingPlayer)
	{
		const float IncreaseAmount = SuspicionIncreaseRate * CheckInterval;
		if (IncreaseAmount > 0.0f)
		{
			SuspicionSubsystem->AddSuspicion(IncreaseAmount);
		}
	}
	else
	{
		SuspicionSubsystem->RequestSuspicionDecay(SuspicionDecreaseRate, CheckInterval);
	}
}

void ASkyWatcher::HandleInstantMagicSuspicionQuery(APawn* PlayerPawn, float& InOutMaxInstantSuspicion)
{
	if (!bWatcherActive || DetectionMode != EWatcherDetectionMode::MinorMagic || InstantMagicActionSuspicion <= 0.0f)
	{
		return;
	}

	if (TraceExposureForPawn(PlayerPawn))
	{
		if (!bIsPlayerExposed)
		{
			bIsPlayerExposed = true;
			ReceiveOnExposureChanged(true);
			OnExposureChanged.Broadcast(true);
		}

		InOutMaxInstantSuspicion = FMath::Max(InOutMaxInstantSuspicion, InstantMagicActionSuspicion);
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

	if (const UInteractionComponent* InteractionComp = PlayerPawn->FindComponentByClass<UInteractionComponent>())
	{
		if (ARollableObject* RollingObj = InteractionComp->GetCurrentRollingObject())
		{
			QueryParams.AddIgnoredActor(RollingObj);
		}
	}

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

