// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/InteractionComponent.h"
#include "Interaction/InteractableComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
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
	UInteractableComponent* Target = FindBestLookTarget();
	CurrentFocusedTarget = Target;

	if (Target)
	{
		Target->TriggerInteract(GetOwner());
		return true;
	}

	return false;
}

