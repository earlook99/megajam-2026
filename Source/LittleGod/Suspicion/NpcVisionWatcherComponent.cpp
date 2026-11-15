// Copyright Epic Games, Inc. All Rights Reserved.

#include "Suspicion/NpcVisionWatcherComponent.h"
#include "Suspicion/SuspicionSubsystem.h"
#include "Interaction/InteractionComponent.h"
#include "Interaction/RollableObject.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

UNpcVisionWatcherComponent::UNpcVisionWatcherComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UNpcVisionWatcherComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UWorld* World = GetWorld())
	{
		if (USuspicionSubsystem* SuspicionSubsystem = World->GetSubsystem<USuspicionSubsystem>())
		{
			InstantMagicQueryHandle = SuspicionSubsystem->OnQueryInstantMagicSuspicion.AddUObject(
				this,
				&UNpcVisionWatcherComponent::HandleInstantMagicSuspicionQuery
			);
		}

		World->GetTimerManager().SetTimer(
			VisionTimerHandle,
			this,
			&UNpcVisionWatcherComponent::EvaluateVision,
			CheckInterval,
			true
		);
	}
}

void UNpcVisionWatcherComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetDetectingPlayer(false);
	SetPlayerInSight(false);

	if (UWorld* World = GetWorld())
	{
		if (USuspicionSubsystem* SuspicionSubsystem = World->GetSubsystem<USuspicionSubsystem>())
		{
			SuspicionSubsystem->OnQueryInstantMagicSuspicion.Remove(InstantMagicQueryHandle);
		}

		World->GetTimerManager().ClearTimer(VisionTimerHandle);
	}
	InstantMagicQueryHandle.Reset();

	Super::EndPlay(EndPlayReason);
}

void UNpcVisionWatcherComponent::SetWatcherActive(bool bNewActive)
{
	if (bWatcherActive == bNewActive)
	{
		return;
	}

	bWatcherActive = bNewActive;
	if (!bWatcherActive)
	{
		SetDetectingPlayer(false);
		SetPlayerInSight(false);
	}
}

void UNpcVisionWatcherComponent::SetDetectionMode(EWatcherDetectionMode NewMode)
{
	DetectionMode = NewMode;
}

void UNpcVisionWatcherComponent::SetPlayerInSight(bool bNewInSight)
{
	if (bIsPlayerInSight == bNewInSight)
	{
		return;
	}

	bIsPlayerInSight = bNewInSight;
	OnPlayerSightChanged.Broadcast(bIsPlayerInSight);
}

void UNpcVisionWatcherComponent::SetDetectingPlayer(bool bNewDetecting)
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

	OnPlayerDetectedChanged.Broadcast(bIsDetectingPlayer);
}

void UNpcVisionWatcherComponent::EvaluateVision()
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
		SetPlayerInSight(false);
		SuspicionSubsystem->RequestSuspicionDecay(SuspicionDecreaseRate, CheckInterval);
		return;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	APawn* PlayerPawn = PC ? PC->GetPawn() : nullptr;
	if (!PlayerPawn)
	{
		SetDetectingPlayer(false);
		SetPlayerInSight(false);
		return;
	}

	const bool bNewInSight = CheckPlayerInSight(PlayerPawn);
	SetPlayerInSight(bNewInSight);

	bool bShouldDetect = false;
	if (bIsPlayerInSight)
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

void UNpcVisionWatcherComponent::HandleInstantMagicSuspicionQuery(APawn* PlayerPawn, float& InOutMaxInstantSuspicion)
{
	if (!bWatcherActive || DetectionMode != EWatcherDetectionMode::MinorMagic || InstantMagicActionSuspicion <= 0.0f)
	{
		return;
	}

	if (CheckPlayerInSight(PlayerPawn))
	{
		SetPlayerInSight(true);
		InOutMaxInstantSuspicion = FMath::Max(InOutMaxInstantSuspicion, InstantMagicActionSuspicion);
	}
}

namespace
{
	FVector GetViewPoint(const AActor* Actor, FName SocketName, float HeightOffset)
	{
		if (const ACharacter* Character = Cast<ACharacter>(Actor))
		{
			const USkeletalMeshComponent* Mesh = Character->GetMesh();
			if (!SocketName.IsNone() && Mesh && Mesh->DoesSocketExist(SocketName))
			{
				return Mesh->GetSocketLocation(SocketName);
			}
		}
		return Actor->GetActorLocation() + FVector(0.0f, 0.0f, HeightOffset);
	}
}

bool UNpcVisionWatcherComponent::CheckPlayerInSight(APawn* PlayerPawn) const
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner || !PlayerPawn || Owner == PlayerPawn)
	{
		return false;
	}

	const FVector EyeLocation = GetViewPoint(Owner, EyeSocketName, EyeHeightOffset);
	const FVector TargetLocation = GetViewPoint(PlayerPawn, TargetSocketName, TargetHeightOffset);
	const FVector ForwardDir = Owner->GetActorForwardVector().GetSafeNormal();

	const FVector ToTarget = TargetLocation - EyeLocation;
	const float DistSq = ToTarget.SizeSquared();
	const bool bWithinDistance = DistSq <= FMath::Square(VisionDistance);

	bool bWithinAngle = false;
	if (bWithinDistance)
	{
		const FVector ToTargetDir = ToTarget.GetSafeNormal();
		const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(VisionHalfAngleDegrees));
		bWithinAngle = FVector::DotProduct(ForwardDir, ToTargetDir) >= CosHalfAngle;
	}

	bool bUnoccluded = false;
	FHitResult Hit;

	if (bWithinDistance && bWithinAngle)
	{
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(NpcVisionWatcherTrace), false, Owner);
		QueryParams.AddIgnoredActor(PlayerPawn);

		TArray<AActor*> OwnerAttached;
		Owner->GetAttachedActors(OwnerAttached, true, true);
		QueryParams.AddIgnoredActors(OwnerAttached);

		TArray<AActor*> PlayerAttached;
		PlayerPawn->GetAttachedActors(PlayerAttached, true, true);
		QueryParams.AddIgnoredActors(PlayerAttached);

		if (const UInteractionComponent* InteractionComp = PlayerPawn->FindComponentByClass<UInteractionComponent>())
		{
			if (ARollableObject* RollingObj = InteractionComp->GetCurrentRollingObject())
			{
				QueryParams.AddIgnoredActor(RollingObj);
			}
		}

		const bool bBlocked = World->LineTraceSingleByChannel(Hit, EyeLocation, TargetLocation, TraceChannel, QueryParams);
		bUnoccluded = !bBlocked;
	}

	const bool bInSight = bWithinDistance && bWithinAngle && bUnoccluded;

#if ENABLE_DRAW_DEBUG
	if (bDrawDebugVision)
	{
		const float HalfAngleRad = FMath::DegreesToRadians(VisionHalfAngleDegrees);
		const FColor ConeColor = bInSight ? FColor::Red : FColor::Yellow;
		DrawDebugCone(World, EyeLocation, ForwardDir, VisionDistance, HalfAngleRad, HalfAngleRad, 16, ConeColor, false, CheckInterval * 1.1f, 0, 1.0f);

		if (bWithinDistance && bWithinAngle)
		{
			const FColor LineColor = bUnoccluded ? FColor::Red : FColor::Green;
			const FVector DrawEnd = bUnoccluded ? TargetLocation : Hit.ImpactPoint;
			DrawDebugLine(World, EyeLocation, DrawEnd, LineColor, false, CheckInterval * 1.1f, 0, 1.5f);
		}
	}
#endif

	return bInSight;
}

