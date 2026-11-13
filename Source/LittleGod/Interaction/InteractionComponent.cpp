// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/InteractionComponent.h"
#include "Interaction/InteractableComponent.h"
#include "Interaction/CarryableObject.h"
#include "Interaction/CarrySlot.h"
#include "Interaction/RollableObject.h"
#include "Components/CapsuleComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

UInteractionComponent::UInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UInteractionComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			DetectionTimerHandle,
			this,
			&UInteractionComponent::UpdateNearbyInteractables,
			DetectionInterval,
			true
		);
	}
}

void UInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (IsRollingObject())
	{
		StopCurrentRolling();
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DetectionTimerHandle);
	}

	for (const TWeakObjectPtr<UInteractableComponent>& Target : ActivePromptTargets)
	{
		if (Target.IsValid())
		{
			Target->SetPromptFocused(false);
			Target->SetPromptVisible(false);
		}
	}
	ActivePromptTargets.Empty();
	CurrentFocusedTarget.Reset();

	Super::EndPlay(EndPlayReason);
}

void UInteractionComponent::UpdateNearbyInteractables()
{
	if (IsRollingObject())
	{
		for (const TWeakObjectPtr<UInteractableComponent>& Target : ActivePromptTargets)
		{
			if (Target.IsValid())
			{
				Target->SetPromptFocused(false);
				Target->SetPromptVisible(false);
			}
		}
		ActivePromptTargets.Empty();
		CurrentFocusedTarget.Reset();
		return;
	}

	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return;
	}

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(InteractionOverlap), false, Owner);

	const FVector OwnerLocation = Owner->GetActorLocation();
	const bool bHasOverlaps = World->OverlapMultiByObjectType(
		Overlaps,
		OwnerLocation,
		FQuat::Identity,
		FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects),
		FCollisionShape::MakeSphere(PromptDetectRadius),
		QueryParams
	);

	TArray<TWeakObjectPtr<UInteractableComponent>> NewNearbyTargets;

	if (bHasOverlaps)
	{
		for (const FOverlapResult& Overlap : Overlaps)
		{
			AActor* HitActor = Overlap.GetActor();
			if (!HitActor || HitActor == Owner)
			{
				continue;
			}

			TArray<UInteractableComponent*> Interactables;
			HitActor->GetComponents<UInteractableComponent>(Interactables);

			for (UInteractableComponent* Interactable : Interactables)
			{
				if (!Interactable || !Interactable->CanInteract(Owner))
				{
					continue;
				}

				const float EffectiveRadius = FMath::Min(PromptDetectRadius, Interactable->GetInteractionRadius());
				const float DistSq = FVector::DistSquared(OwnerLocation, Interactable->GetComponentLocation());
				if (DistSq <= FMath::Square(EffectiveRadius))
				{
					NewNearbyTargets.AddUnique(Interactable);
					Interactable->SetPromptVisible(true);
				}
			}
		}
	}

	// Hide prompts for targets that left range or became non-interactable
	for (const TWeakObjectPtr<UInteractableComponent>& OldTarget : ActivePromptTargets)
	{
		if (OldTarget.IsValid() && !NewNearbyTargets.Contains(OldTarget))
		{
			OldTarget->SetPromptFocused(false);
			OldTarget->SetPromptVisible(false);
		}
	}

	ActivePromptTargets = MoveTemp(NewNearbyTargets);

	UInteractableComponent* PreviousFocused = CurrentFocusedTarget.Get();
	UInteractableComponent* NewFocused = FindBestLookTarget();
	if (PreviousFocused != NewFocused)
	{
		if (PreviousFocused)
		{
			PreviousFocused->SetPromptFocused(false);
		}
		if (NewFocused)
		{
			NewFocused->SetPromptFocused(true);
		}
	}
	CurrentFocusedTarget = NewFocused;
}

UInteractableComponent* UInteractionComponent::FindBestLookTarget() const
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return nullptr;
	}

	FVector ViewLocation;
	FVector ViewDirection;
	GetViewPoint(ViewLocation, ViewDirection);

	const FVector OwnerLocation = Owner->GetActorLocation();
	const FVector OwnerForward2D = Owner->GetActorForwardVector().GetSafeNormal2D();
	UInteractableComponent* BestTarget = nullptr;
	float BestDot = MinLookDotProduct;

	for (const TWeakObjectPtr<UInteractableComponent>& TargetPtr : ActivePromptTargets)
	{
		UInteractableComponent* Target = TargetPtr.Get();
		if (!Target || !Target->CanInteract(Owner))
		{
			continue;
		}

		const FVector TargetLocation = Target->GetComponentLocation();
		const float MaxDist = FMath::Min(InteractDistance, Target->GetInteractionRadius());
		if (FVector::DistSquared(OwnerLocation, TargetLocation) > FMath::Square(MaxDist))
		{
			continue;
		}

		if (bRequireCharacterFacing)
		{
			const FVector DirToTarget2D = (TargetLocation - OwnerLocation).GetSafeNormal2D();
			if (FVector::DotProduct(OwnerForward2D, DirToTarget2D) < MinCharacterFacingDot)
			{
				continue;
			}
		}

		const FVector DirToTarget = (TargetLocation - ViewLocation).GetSafeNormal();
		const float Dot = FVector::DotProduct(ViewDirection, DirToTarget);
		if (Dot < BestDot)
		{
			continue;
		}

		if (bCheckLineOfSight)
		{
			FHitResult Hit;
			FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(InteractionLOS), false, Owner);
			if (CarriedObject.IsValid())
			{
				TraceParams.AddIgnoredActor(CarriedObject.Get());
			}
			if (AActor* TargetOwner = Target->GetOwner())
			{
				if (AActor* AttachParent = TargetOwner->GetAttachParentActor())
				{
					TraceParams.AddIgnoredActor(AttachParent);
				}
			}

			if (World->LineTraceSingleByChannel(Hit, ViewLocation, TargetLocation, ECC_Visibility, TraceParams))
			{
				if (Hit.GetActor() && Hit.GetActor() != Target->GetOwner())
				{
					continue;
				}
			}
		}

		BestDot = Dot;
		BestTarget = Target;
	}

	return BestTarget;
}

void UInteractionComponent::GetViewPoint(FVector& OutLocation, FVector& OutDirection) const
{
	if (const APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		if (const APlayerController* PC = Cast<APlayerController>(OwnerPawn->GetController()))
		{
			FRotator ViewRotation;
			PC->GetPlayerViewPoint(OutLocation, ViewRotation);
			OutDirection = ViewRotation.Vector().GetSafeNormal();
			return;
		}
	}

	if (const AActor* Owner = GetOwner())
	{
		OutLocation = Owner->GetActorLocation();
		OutDirection = Owner->GetActorForwardVector().GetSafeNormal();
	}
}

bool UInteractionComponent::TryInteract()
{
	if (IsRollingObject())
	{
		return StopCurrentRolling();
	}

	UpdateNearbyInteractables();

	UInteractableComponent* Target = FindBestLookTarget();
	CurrentFocusedTarget = Target;

	if (Target)
	{
		Target->TriggerInteract(GetOwner());
		UpdateNearbyInteractables();
		return true;
	}

	if (IsCarrying())
	{
		return DropCarriedObject();
	}

	return false;
}

bool UInteractionComponent::PickUpObject(ACarryableObject* ObjectToCarry)
{
	if (IsCarrying() || !ObjectToCarry)
	{
		return false;
	}

	AActor* Owner = GetOwner();
	if (!Owner || !ObjectToCarry->PickUp(Owner))
	{
		return false;
	}

	CarriedObject = ObjectToCarry;
	UpdateNearbyInteractables();
	return true;
}

bool UInteractionComponent::PlaceCarriedObjectInSlot(ACarrySlot* TargetSlot)
{
	if (!IsCarrying() || !TargetSlot)
	{
		return false;
	}

	ACarryableObject* ObjectToPlace = CarriedObject.Get();
	if (!TargetSlot->PlaceObject(ObjectToPlace, GetOwner(), true))
	{
		return false;
	}

	CarriedObject.Reset();
	UpdateNearbyInteractables();
	return true;
}

bool UInteractionComponent::DropCarriedObject()
{
	if (!IsCarrying())
	{
		return false;
	}

	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	ACarryableObject* ObjectToDrop = CarriedObject.Get();
	if (!Owner || !World || !ObjectToDrop)
	{
		return false;
	}

	const FVector OwnerLocation = Owner->GetActorLocation();
	FVector OwnerForward = Owner->GetActorForwardVector().GetSafeNormal2D();
	if (OwnerForward.IsNearlyZero())
	{
		OwnerForward = FVector::ForwardVector;
	}

	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(CarryDropTrace), false, Owner);
	TraceParams.AddIgnoredActor(ObjectToDrop);

	// 1. Check horizontal clearance in front of the character so items are not dropped through walls.
	FVector DesiredXY = OwnerLocation + OwnerForward * DropForwardDistance;
	FHitResult ForwardHit;
	if (World->LineTraceSingleByChannel(ForwardHit, OwnerLocation, DesiredXY, ECC_Visibility, TraceParams))
	{
		const float SafeDist = FMath::Max(0.0f, ForwardHit.Distance - 25.0f);
		DesiredXY = OwnerLocation + OwnerForward * SafeDist;
	}

	// 2. Compute bottom bounding offset so meshes with centered pivots sit on top of the floor rather than sinking.
	const FBox LocalBox = ObjectToDrop->CalculateComponentsBoundingBoxInLocalSpace(true);
	const float BottomOffset = LocalBox.IsValid
		? FMath::Max(0.0f, -LocalBox.Min.Z * ObjectToDrop->GetActorScale3D().Z)
		: 0.0f;

	// 3. Trace down to find the floor surface.
	const FVector DownTraceStart = DesiredXY + FVector(0.0f, 0.0f, DropTraceUpOffset);
	const FVector DownTraceEnd = DesiredXY - FVector(0.0f, 0.0f, DropTraceDownDistance);

	FVector FinalDropLocation = DesiredXY;
	FHitResult FloorHit;
	if (World->LineTraceSingleByChannel(FloorHit, DownTraceStart, DownTraceEnd, ECC_Visibility, TraceParams))
	{
		FinalDropLocation = FloorHit.ImpactPoint + FVector(0.0f, 0.0f, BottomOffset);
	}
	else if (const ACharacter* OwnerChar = Cast<ACharacter>(Owner))
	{
		if (const UCapsuleComponent* Capsule = OwnerChar->GetCapsuleComponent())
		{
			FinalDropLocation.Z = OwnerLocation.Z - Capsule->GetScaledCapsuleHalfHeight() + BottomOffset;
		}
	}

	const FRotator DropRotation(0.0f, Owner->GetActorRotation().Yaw, 0.0f);

	CarriedObject.Reset();
	ObjectToDrop->DropAtLocation(FinalDropLocation, DropRotation);
	UpdateNearbyInteractables();

	return true;
}

void UInteractionComponent::SetRollingObject(ARollableObject* InRollingObject)
{
	CurrentRollingObject = InRollingObject;
	UpdateNearbyInteractables();
}

void UInteractionComponent::ClearRollingObject()
{
	CurrentRollingObject.Reset();
	UpdateNearbyInteractables();
}

bool UInteractionComponent::StopCurrentRolling()
{
	if (ARollableObject* RollingObj = CurrentRollingObject.Get())
	{
		return RollingObj->StopRolling();
	}

	CurrentRollingObject.Reset();
	return false;
}


