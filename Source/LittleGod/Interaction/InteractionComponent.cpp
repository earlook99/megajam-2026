// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/InteractionComponent.h"
#include "Interaction/InteractableComponent.h"
#include "Interaction/CarryableObject.h"
#include "Interaction/CarrySlot.h"
#include "Interaction/RollableObject.h"
#include "Suspicion/SuspicionSubsystem.h"
#include "UI/InstructionSubsystem.h"
#include "Snow/SnowmanBuildSpot.h"
#include "Story/StorySequenceSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

UInteractionComponent::UInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UInteractionComponent::BeginPlay()
{
	Super::BeginPlay();

	if (ACharacter* OwnerChar = Cast<ACharacter>(GetOwner()))
	{
		if (UCharacterMovementComponent* MoveComp = OwnerChar->GetCharacterMovement())
		{
			AddTickPrerequisiteComponent(MoveComp);
		}
	}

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

void UInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (IsCarrying())
	{
		UpdateCarriedWallCollision(DeltaTime);
	}
}

void UInteractionComponent::UpdateCarriedWallCollision(float DeltaTime)
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	ACarryableObject* Carried = CarriedObject.Get();
	if (!Owner || !World || !Carried || Carried->IsCollisionDisabledWhileCarried())
	{
		return;
	}

	ACharacter* Character = Cast<ACharacter>(Owner);
	UCharacterMovementComponent* MoveComp = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Character || !MoveComp)
	{
		return;
	}

	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	const float CapsuleRadius = Capsule ? Capsule->GetScaledCapsuleRadius() : 42.0f;
	const float WalkableFloorZ = MoveComp->GetWalkableFloorZ();

	// Compute the true world-space geometric center and 2D radius of the carried mesh
	FVector CarriedCenter = Carried->GetActorLocation();
	float ObjectRadius = 30.0f;

	if (UStaticMeshComponent* MeshComp = Carried->GetMeshComponent())
	{
		MeshComp->UpdateBounds();
		const FBoxSphereBounds& Bounds = MeshComp->Bounds;
		if (Bounds.BoxExtent.SizeSquared() > KINDA_SMALL_NUMBER)
		{
			CarriedCenter = Bounds.Origin;
			ObjectRadius = FVector2D(Bounds.BoxExtent.X, Bounds.BoxExtent.Y).Size() + 4.0f;
		}
	}
	else
	{
		const FBox WorldBox = Carried->GetComponentsBoundingBox(true);
		if (WorldBox.IsValid)
		{
			CarriedCenter = WorldBox.GetCenter();
			const FVector Extent = WorldBox.GetExtent();
			ObjectRadius = FVector2D(Extent.X, Extent.Y).Size() + 4.0f;
		}
	}
	ObjectRadius = FMath::Clamp(ObjectRadius, 20.0f, 90.0f);

	const FVector InitialOwnerLoc = Character->GetActorLocation();
	const FVector ToCarried2D(CarriedCenter.X - InitialOwnerLoc.X, CarriedCenter.Y - InitialOwnerLoc.Y, 0.0f);
	float HoldDist2D = ToCarried2D.Size2D();
	FVector HoldDir2D = HoldDist2D > KINDA_SMALL_NUMBER
		? (ToCarried2D / HoldDist2D)
		: Character->GetActorForwardVector().GetSafeNormal2D();

	if (HoldDir2D.IsNearlyZero())
	{
		return;
	}

	HoldDist2D = FMath::Max(HoldDist2D, 30.0f);
	const float ProbeZOffset = FMath::Max(0.0f, CarriedCenter.Z - InitialOwnerLoc.Z);

	// Use a probe sphere strictly smaller than the character capsule so sweeps starting at OwnerLocation never start inside a wall
	const float ProbeRadius = FMath::Min(ObjectRadius, FMath::Max(10.0f, CapsuleRadius - 4.0f));
	const float ExtraRadius = FMath::Max(0.0f, ObjectRadius - ProbeRadius);
	const FCollisionShape ProbeShape = FCollisionShape::MakeSphere(ProbeRadius);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(CarryWallSweep), false, Owner);
	QueryParams.AddIgnoredActor(Carried);

	TArray<AActor*> Attached;
	Owner->GetAttachedActors(Attached, true, true);
	QueryParams.AddIgnoredActors(Attached);

	// Resolve wall contact across 2 iterations (handles corners as well as flat walls during both walking and turning in place)
	for (int32 Iteration = 0; Iteration < 2; ++Iteration)
	{
		const FVector CurrentOwnerLoc = Character->GetActorLocation();
		const FVector PreviewObjXY = CurrentOwnerLoc + HoldDir2D * HoldDist2D;

		// Check if there is an upward walkable slope ahead so the wall sweep stays above the ramp floor
		float SweepZ = CurrentOwnerLoc.Z + ProbeZOffset;
		FHitResult SlopeFloorHit;
		if (World->LineTraceSingleByChannel(
			SlopeFloorHit,
			FVector(PreviewObjXY.X, PreviewObjXY.Y, CurrentOwnerLoc.Z + 120.0f),
			FVector(PreviewObjXY.X, PreviewObjXY.Y, CurrentOwnerLoc.Z - 150.0f),
			ECC_WorldStatic,
			QueryParams))
		{
			if (SlopeFloorHit.ImpactNormal.Z >= WalkableFloorZ)
			{
				SweepZ = FMath::Max(SweepZ, SlopeFloorHit.ImpactPoint.Z + ProbeRadius + 10.0f);
			}
		}

		const FVector SweepStart(CurrentOwnerLoc.X, CurrentOwnerLoc.Y, SweepZ);
		const FVector DesiredObjCenter = SweepStart + HoldDir2D * HoldDist2D;
		const FVector RightDir(-HoldDir2D.Y, HoldDir2D.X, 0.0f);

		TArray<FVector, TInlineAllocator<3>> SweepTargets;
		SweepTargets.Add(DesiredObjCenter + HoldDir2D * ExtraRadius);
		if (ExtraRadius > 1.0f)
		{
			SweepTargets.Add(DesiredObjCenter + RightDir * ExtraRadius);
			SweepTargets.Add(DesiredObjCenter - RightDir * ExtraRadius);
		}

		bool bAnyResolved = false;
		for (const FVector& SweepEnd : SweepTargets)
		{
			FHitResult WallHit;
			const bool bHit = World->SweepSingleByChannel(
				WallHit,
				SweepStart,
				SweepEnd,
				FQuat::Identity,
				ECC_Pawn,
				ProbeShape,
				QueryParams
			);

			// Ignore walkable floors/slopes; only block against actual walls
			if (!bHit || !WallHit.bBlockingHit || WallHit.ImpactNormal.Z >= WalkableFloorZ)
			{
				continue;
			}

			FVector WallNormal2D = WallHit.ImpactNormal.GetSafeNormal2D();
			if (WallNormal2D.IsNearlyZero())
			{
				WallNormal2D = (SweepStart - WallHit.ImpactPoint).GetSafeNormal2D();
			}
			if (WallNormal2D.IsNearlyZero())
			{
				WallNormal2D = -HoldDir2D;
			}

			const FVector LatestOwnerLoc = Character->GetActorLocation();
			const FVector LatestObjCenter = FVector(LatestOwnerLoc.X, LatestOwnerLoc.Y, SweepZ) + HoldDir2D * HoldDist2D;
			const float SignedDistToWall = FVector::DotProduct(LatestObjCenter - WallHit.ImpactPoint, WallNormal2D);

			if (SignedDistToWall < ObjectRadius)
			{
				const float PenetrationDepth = (ObjectRadius - SignedDistToWall) + 0.5f;
				const FVector PushOutDelta = WallNormal2D * PenetrationDepth;

				FHitResult MoveHit;
				MoveComp->SafeMoveUpdatedComponent(PushOutDelta, Character->GetActorQuat(), true, MoveHit);

				const float VelIntoWall = FVector::DotProduct(MoveComp->Velocity, -WallNormal2D);
				if (VelIntoWall > 0.0f)
				{
					MoveComp->Velocity -= (-WallNormal2D) * VelIntoWall;
				}

				bAnyResolved = true;
			}
		}

		if (!bAnyResolved)
		{
			break;
		}
	}
}

void UInteractionComponent::UpdateNearbyInteractables()
{
	// No prompts while rolling, or while a story sequence (cutscene or slides) plays; the next scan after it brings them back.
	const UStorySequenceSubsystem* Sequences = GetWorld() ? GetWorld()->GetSubsystem<UStorySequenceSubsystem>() : nullptr;
	if (IsRollingObject() || (Sequences && Sequences->IsSequenceActive()))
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

	// Check for first-time control instruction triggers (Lift/Place and Roll)
	if (UGameInstance* GI = Owner->GetGameInstance())
	{
		if (UInstructionSubsystem* InstructionSub = GI->GetSubsystem<UInstructionSubsystem>())
		{
			for (const TWeakObjectPtr<UInteractableComponent>& Target : ActivePromptTargets)
			{
				if (!Target.IsValid())
				{
					continue;
				}

				AActor* TargetOwner = Target->GetOwner();
				if (!TargetOwner)
				{
					continue;
				}

				if (TargetOwner->IsA<ACarryableObject>())
				{
					InstructionSub->TryShowInstruction(
						FName(TEXT("Instruction_LiftPlace")),
						NSLOCTEXT("Instruction", "LiftPlaceTitle", "Minor Magic: Lift & Place"),
						NSLOCTEXT("Instruction", "LiftPlaceBody", "Use your minor magic to lift and carry light objects.\n\n- Press [E] to lift an object.\n- Press [E] again to place it down.\n\nBeware: If the watcher sees you using magic, your suspicion will rise!"),
						NSLOCTEXT("Instruction", "GotItBtn", "Got it  [E]")
					);
				}
				else if (TargetOwner->IsA<ARollableObject>())
				{
					InstructionSub->TryShowInstruction(
						FName(TEXT("Instruction_Roll")),
						NSLOCTEXT("Instruction", "RollTitle", "Heavy Objects: Roll"),
						NSLOCTEXT("Instruction", "RollBody", "Heavy objects are too heavy to lift into the air.\n\n- Approach and interact to push and roll them along the ground.\n- Roll them into position to solve puzzles and clear paths."),
						NSLOCTEXT("Instruction", "GotItBtn", "Got it  [E]")
					);
				}
			}
		}
	}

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

bool UInteractionComponent::IsActorUsingMinorMagic(const AActor* Actor)
{
	if (!Actor)
	{
		return false;
	}

	const UInteractionComponent* InteractionComp = Actor->FindComponentByClass<UInteractionComponent>();
	return InteractionComp && InteractionComp->IsUsingMinorMagic();
}

void UInteractionComponent::BroadcastMinorMagicAction(EMinorMagicAction Action, bool bTriggerInstantSuspicion)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	if (bTriggerInstantSuspicion)
	{
		if (UWorld* World = GetWorld())
		{
			if (USuspicionSubsystem* SuspicionSubsystem = World->GetSubsystem<USuspicionSubsystem>())
			{
				SuspicionSubsystem->NotifyMinorMagicInstantAction(Owner);
			}
		}
	}

	OnMinorMagicAction.Broadcast(Owner, Action);

	if (Action == EMinorMagicAction::PickUp)
	{
		if (UGameInstance* GI = Owner->GetGameInstance())
		{
			if (UInstructionSubsystem* InstructionSub = GI->GetSubsystem<UInstructionSubsystem>())
			{
				if (!InstructionSub->HasShownInstruction(FName(TEXT("Instruction_Suspicion_Snow"))))
				{
					const UWorld* World = GetWorld();
					const FString MapName = World ? World->GetMapName() : FString();
					const bool bIsSnowLevel = MapName.Contains(TEXT("Snow"), ESearchCase::IgnoreCase) ||
						(World && UGameplayStatics::GetActorOfClass(World, ASnowmanBuildSpot::StaticClass()) != nullptr);

					if (bIsSnowLevel)
					{
						InstructionSub->TryShowInstruction(
							FName(TEXT("Instruction_Suspicion_Snow")),
							NSLOCTEXT("Instruction", "SnowSuspicionTitle", "Watchful Children"),
							NSLOCTEXT("Instruction", "SnowSuspicionBody", "The gauge shows your suspicion. If it fills completely, you will awaken from the dream and restart at the latest checkpoint.\n\n- Lifting objects with minor magic while in the children's line of sight increases suspicion.\n- Wait until their backs are turned before moving objects!"),
							NSLOCTEXT("Instruction", "GotItBtn", "Got it  [E]")
						);
					}
				}
			}
		}
	}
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
	BroadcastMinorMagicAction(EMinorMagicAction::PickUp, true);
	return true;
}

bool UInteractionComponent::RestoreCarriedObject(ACarryableObject* ObjectToCarry)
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
	BroadcastMinorMagicAction(EMinorMagicAction::PickUp, false);
	return true;
}

bool UInteractionComponent::PickUpRollableObject(ARollableObject* ObjectToCarry)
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

	CarriedRollableObject = ObjectToCarry;
	UpdateNearbyInteractables();
	BroadcastMinorMagicAction(EMinorMagicAction::PickUp, true);
	return true;
}

bool UInteractionComponent::RestoreCarriedRollableObject(ARollableObject* ObjectToCarry)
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

	CarriedRollableObject = ObjectToCarry;
	UpdateNearbyInteractables();
	BroadcastMinorMagicAction(EMinorMagicAction::PickUp, false);
	return true;
}

bool UInteractionComponent::PlaceCarriedObjectInSlot(ACarrySlot* TargetSlot)
{
	if (!IsCarrying() || !TargetSlot)
	{
		return false;
	}

	if (ARollableObject* RollableToPlace = CarriedRollableObject.Get())
	{
		if (!TargetSlot->PlaceRollableObject(RollableToPlace, GetOwner(), true))
		{
			return false;
		}

		CarriedRollableObject.Reset();
		UpdateNearbyInteractables();
		BroadcastMinorMagicAction(EMinorMagicAction::PutDown, true);
		return true;
	}

	ACarryableObject* ObjectToPlace = CarriedObject.Get();
	if (!ObjectToPlace || !TargetSlot->PlaceObject(ObjectToPlace, GetOwner(), true))
	{
		return false;
	}

	CarriedObject.Reset();
	UpdateNearbyInteractables();
	BroadcastMinorMagicAction(EMinorMagicAction::PutDown, true);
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
	if (!Owner || !World)
	{
		return false;
	}

	if (ARollableObject* RollableToDrop = CarriedRollableObject.Get())
	{
		const FVector OwnerLocation = Owner->GetActorLocation();
		FVector OwnerForward = Owner->GetActorForwardVector().GetSafeNormal2D();
		if (OwnerForward.IsNearlyZero())
		{
			OwnerForward = FVector::ForwardVector;
		}

		FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(CarryDropTrace), false, Owner);
		TraceParams.AddIgnoredActor(RollableToDrop);

		FVector DesiredXY = OwnerLocation + OwnerForward * DropForwardDistance;
		FHitResult ForwardHit;
		if (World->LineTraceSingleByChannel(ForwardHit, OwnerLocation, DesiredXY, ECC_Visibility, TraceParams))
		{
			const float SafeDist = FMath::Max(0.0f, ForwardHit.Distance - 25.0f);
			DesiredXY = OwnerLocation + OwnerForward * SafeDist;
		}

		const FVector FinalDropLocation = RollableToDrop->GetActorLocation();
		const FRotator DropRotation(0.0f, Owner->GetActorRotation().Yaw, 0.0f);

		CarriedRollableObject.Reset();
		RollableToDrop->Drop(FinalDropLocation, DropRotation);
		UpdateNearbyInteractables();
		BroadcastMinorMagicAction(EMinorMagicAction::PutDown, true);
		return true;
	}

	ACarryableObject* ObjectToDrop = CarriedObject.Get();
	if (!ObjectToDrop)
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
	if (ObjectToDrop->ShouldDropFromCarrierHoldLocation())
	{
		FinalDropLocation = ObjectToDrop->GetActorLocation();
	}
	else if (World->LineTraceSingleByChannel(FloorHit, DownTraceStart, DownTraceEnd, ECC_Visibility, TraceParams))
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
	BroadcastMinorMagicAction(EMinorMagicAction::PutDown, true);

	return true;
}

void UInteractionComponent::SetRollingObject(ARollableObject* InRollingObject)
{
	const bool bWasRolling = CurrentRollingObject.IsValid();
	CurrentRollingObject = InRollingObject;
	UpdateNearbyInteractables();

	if (!bWasRolling && CurrentRollingObject.IsValid())
	{
		BroadcastMinorMagicAction(EMinorMagicAction::StartRoll, false);
	}
}

void UInteractionComponent::ClearRollingObject()
{
	const bool bWasRolling = CurrentRollingObject.IsValid();
	CurrentRollingObject.Reset();
	UpdateNearbyInteractables();

	if (bWasRolling)
	{
		BroadcastMinorMagicAction(EMinorMagicAction::StopRoll, false);
	}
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


