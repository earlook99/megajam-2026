// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/RollableObject.h"
#include "Interaction/CarrySlot.h"
#include "Interaction/InteractableComponent.h"
#include "Interaction/InteractionComponent.h"
#include "Story/StorySequenceSubsystem.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

ARollableObject::ARollableObject()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	CollisionComponent = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionComponent"));
	CollisionComponent->SetupAttachment(SceneRoot);
	CollisionComponent->InitSphereRadius(50.0f);
	CollisionComponent->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	CollisionComponent->SetSimulatePhysics(false);
	CollisionComponent->SetNotifyRigidBodyCollision(true);
	CollisionComponent->SetGenerateOverlapEvents(true);
	CollisionComponent->SetLinearDamping(0.2f);
	CollisionComponent->SetAngularDamping(0.25f);

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	MeshComponent->SetupAttachment(CollisionComponent);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComponent->SetSimulatePhysics(false);

	InteractableComponent = CreateDefaultSubobject<UInteractableComponent>(TEXT("InteractableComponent"));
	InteractableComponent->SetupAttachment(SceneRoot);
	InteractableComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 65.0f));
	InteractableComponent->SetUsingAbsoluteRotation(true);
	InteractableComponent->SetWorldRotation(FRotator::ZeroRotator);

	RollPromptText = NSLOCTEXT("Rolling", "RollPrompt", "Roll");
	StopRollPromptText = NSLOCTEXT("Rolling", "StopRollPrompt", "Let Go");
	PickUpPromptText = NSLOCTEXT("Rolling", "PickUpPrompt", "Pick Up");
	DropPromptText = NSLOCTEXT("Rolling", "DropPrompt", "Drop");
	InteractableComponent->SetPromptText(PickUpPromptText);
}

void ARollableObject::UpdatePromptText()
{
	if (!InteractableComponent)
	{
		return;
	}

	if (bHeavyRollMode)
	{
		InteractableComponent->SetPromptText(bIsRolling ? StopRollPromptText : RollPromptText);
	}
	else
	{
		InteractableComponent->SetPromptText(bIsCarried ? DropPromptText : PickUpPromptText);
	}
}

void ARollableObject::SetHeavyRollMode(bool bHeavy)
{
	bHeavyRollMode = bHeavy;
	UpdatePromptText();
}

UPrimitiveComponent* ARollableObject::GetPhysicsPrimitive() const
{
	if (CollisionComponent)
	{
		return CollisionComponent;
	}
	if (MeshComponent)
	{
		return MeshComponent;
	}
	return Cast<UPrimitiveComponent>(GetRootComponent());
}

void ARollableObject::SetSimulatePhysicsState(bool bEnablePhysics)
{
	UPrimitiveComponent* PhysComp = GetPhysicsPrimitive();
	if (!PhysComp)
	{
		return;
	}

	if (bIsFixed)
	{
		bEnablePhysics = false;
	}

	if (bEnablePhysics)
	{
		PhysComp->SetMobility(EComponentMobility::Movable);
		PhysComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		PhysComp->SetGenerateOverlapEvents(true);
		if (PhysComp != GetRootComponent())
		{
			PhysComp->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		}
		PhysComp->SetSimulatePhysics(true);
		PhysComp->WakeRigidBody();
	}
	else
	{
		const bool bWasSimulating = PhysComp->IsSimulatingPhysics();
		const FVector CurrentPhysLoc = PhysComp->GetComponentLocation();
		const FQuat CurrentMeshQuat = MeshComponent ? MeshComponent->GetComponentQuat() : PhysComp->GetComponentQuat();

		PhysComp->SetSimulatePhysics(false);
		PhysComp->SetPhysicsLinearVelocity(FVector::ZeroVector);
		PhysComp->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);

		if (PhysComp != GetRootComponent())
		{
			if (bWasSimulating)
			{
				SetActorLocation(CurrentPhysLoc);
			}
			PhysComp->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			PhysComp->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		}

		if (MeshComponent && bWasSimulating)
		{
			MeshComponent->SetWorldRotation(CurrentMeshQuat);
		}
	}
}

void ARollableObject::SetFixed(bool bNewFixed)
{
	bIsFixed = bNewFixed;

	if (bIsFixed)
	{
		if (bIsRolling)
		{
			StopRolling(true);
		}
		SetSimulatePhysicsState(false);
		SetActorTickEnabled(false);
	}
	else
	{
		if (!bIsRolling)
		{
			SetSimulatePhysicsState(true);
			SetActorTickEnabled(true);
		}
	}
}

void ARollableObject::UpdateStoryFreezeState()
{
	const bool bStoryFrozen = UStorySequenceSubsystem::IsStoryTimeFrozen(GetWorld());
	if (bStoryFrozen == bPhysicsPausedForStory)
	{
		return;
	}

	bPhysicsPausedForStory = bStoryFrozen;
	UPrimitiveComponent* PhysComp = GetPhysicsPrimitive();

	if (bStoryFrozen)
	{
		if (PhysComp && PhysComp->IsSimulatingPhysics())
		{
			SavedStoryFrozenLinearVelocity = PhysComp->GetPhysicsLinearVelocity();
			SavedStoryFrozenAngularVelocity = PhysComp->GetPhysicsAngularVelocityInDegrees();
			PhysComp->SetSimulatePhysics(false);
		}
		else
		{
			SavedStoryFrozenLinearVelocity = FVector::ZeroVector;
			SavedStoryFrozenAngularVelocity = FVector::ZeroVector;
		}
	}
	else
	{
		if (!bIsRolling && !bIsFixed && PhysComp)
		{
			PhysComp->SetSimulatePhysics(true);
			if (!SavedStoryFrozenLinearVelocity.IsNearlyZero())
			{
				PhysComp->SetPhysicsLinearVelocity(SavedStoryFrozenLinearVelocity);
			}
			if (!SavedStoryFrozenAngularVelocity.IsNearlyZero())
			{
				PhysComp->SetPhysicsAngularVelocityInDegrees(SavedStoryFrozenAngularVelocity);
			}
		}
		SavedStoryFrozenLinearVelocity = FVector::ZeroVector;
		SavedStoryFrozenAngularVelocity = FVector::ZeroVector;
	}
}

void ARollableObject::BeginPlay()
{
	Super::BeginPlay();

	UpdatePromptText();

	if (InteractableComponent)
	{
		InteractableComponent->SetUsingAbsoluteRotation(true);
		InteractableComponent->SetWorldRotation(FRotator::ZeroRotator);
	}

	UPrimitiveComponent* PhysComp = GetPhysicsPrimitive();
	if (PhysComp)
	{
		if (CollisionComponent)
		{
			CollisionComponent->SetSphereRadius(RollingRadius);
		}

		if (!bIsFixed)
		{
			SetSimulatePhysicsState(true);
			SetActorTickEnabled(true);
		}
		else
		{
			SetSimulatePhysicsState(false);
			SetActorTickEnabled(false);
		}
	}

	LastLocation = GetActorLocation();
}

void ARollableObject::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bIsRolling)
	{
		StopRolling();
	}

	Super::EndPlay(EndPlayReason);
}

bool ARollableObject::StartRolling(AActor* Roller)
{
	if (bIsRolling || bIsFixed || !Roller)
	{
		return false;
	}

	SetSimulatePhysicsState(false);
	ReleaseVelocity = FVector::ZeroVector;

	RollerActor = Roller;
	bIsRolling = true;
	LastLocation = GetActorLocation();
	LastRollerForwardAxis = Roller->GetActorForwardVector().GetSafeNormal2D();
	if (LastRollerForwardAxis.IsNearlyZero())
	{
		LastRollerForwardAxis = FVector::ForwardVector;
	}
	LastRollerRightAxis = Roller->GetActorRightVector().GetSafeNormal();

	if (CollisionComponent)
	{
		SavedPawnCollisionResponse = CollisionComponent->GetCollisionResponseToChannel(ECC_Pawn);
		CollisionComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		CollisionComponent->IgnoreActorWhenMoving(Roller, true);
	}

	ApplyInertiaToRoller(Roller);

	if (UInteractionComponent* InterComp = Roller->FindComponentByClass<UInteractionComponent>())
	{
		InterComp->SetRollingObject(this);
	}

	SetActorTickEnabled(true);

	if (InteractableComponent)
	{
		InteractableComponent->SetPromptText(StopRollPromptText);
	}

	OnRollStarted.Broadcast(this, Roller);
	OnRollStateChanged.Broadcast(this, true);

	return true;
}

bool ARollableObject::StopRolling(bool bIntentionalRelease)
{
	if (!bIsRolling)
	{
		return false;
	}

	AActor* Roller = RollerActor.Get();

	RestoreInertiaFromRoller(Roller);

	if (CollisionComponent)
	{
		if (Roller)
		{
			CollisionComponent->IgnoreActorWhenMoving(Roller, false);
		}
		CollisionComponent->SetCollisionResponseToChannel(ECC_Pawn, SavedPawnCollisionResponse);
	}

	if (Roller)
	{
		if (UInteractionComponent* InterComp = Roller->FindComponentByClass<UInteractionComponent>())
		{
			if (InterComp->GetCurrentRollingObject() == this)
			{
				InterComp->ClearRollingObject();
			}
		}
	}

	if (bIntentionalRelease && bStopMomentumOnIntentionalRelease)
	{
		ReleaseVelocity = FVector::ZeroVector;
	}

	bIsRolling = false;
	RollerActor.Reset();

	if (InteractableComponent)
	{
		InteractableComponent->SetPromptText(RollPromptText);
	}

	OnRollEnded.Broadcast(this, Roller);
	OnRollStateChanged.Broadcast(this, false);

	if (!bIsFixed)
	{
		SetSimulatePhysicsState(true);
		UPrimitiveComponent* PhysComp = GetPhysicsPrimitive();
		if (PhysComp)
		{
			PhysComp->SetPhysicsLinearVelocity(ReleaseVelocity);
			if (ShapeType == ERollableShapeType::Sphere && RollingRadius > 1.0f && !ReleaseVelocity.IsNearlyZero())
			{
				const FVector RollAxis = FVector::CrossProduct(FVector::UpVector, ReleaseVelocity.GetSafeNormal2D());
				const float AngularSpeedDeg = (ReleaseVelocity.Size2D() / RollingRadius) * (180.0f / UE_PI);
				PhysComp->SetPhysicsAngularVelocityInDegrees(RollAxis * AngularSpeedDeg);
			}
		}
		SetActorTickEnabled(true);

		// Check if released directly inside a valid CarrySlot
		if (CollisionComponent)
		{
			TArray<AActor*> OverlappingSlots;
			CollisionComponent->GetOverlappingActors(OverlappingSlots, ACarrySlot::StaticClass());
			for (AActor* SlotActor : OverlappingSlots)
			{
				if (ACarrySlot* Slot = Cast<ACarrySlot>(SlotActor))
				{
					if (Slot->CanAcceptRollableObject(this))
					{
						Slot->PlaceRollableObject(this, Roller, true);
						break;
					}
				}
			}
		}
	}
	else
	{
		SetSimulatePhysicsState(false);
		SetActorTickEnabled(false);
	}

	return true;
}

void ARollableObject::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdateStoryFreezeState();

	if (bIsRolling)
	{
		UpdateRollingPosition(DeltaTime);
	}
	else if (!bIsFixed && CollisionComponent && CollisionComponent->IsSimulatingPhysics())
	{
		const FVector PhysLoc = CollisionComponent->GetComponentLocation();
		if (SceneRoot)
		{
			SceneRoot->SetWorldLocation(PhysLoc);
		}
		LastLocation = PhysLoc;
	}

	if (InteractableComponent)
	{
		InteractableComponent->SetWorldLocationAndRotation(
			GetActorLocation() + FVector(0.0f, 0.0f, RollingRadius + 25.0f),
			FRotator::ZeroRotator);
	}
}

void ARollableObject::UpdateRollingPosition(float DeltaTime)
{
	AActor* Roller = RollerActor.Get();
	UWorld* World = GetWorld();
	if (!Roller || !World || DeltaTime <= KINDA_SMALL_NUMBER)
	{
		StopRolling();
		return;
	}

	ACharacter* RollerChar = Cast<ACharacter>(Roller);
	UCharacterMovementComponent* MoveComp = RollerChar ? RollerChar->GetCharacterMovement() : nullptr;

	float CapsuleRadius = 42.0f;
	float CapsuleHalfHeight = 96.0f;
	float WalkableFloorZ = 0.7f;
	if (RollerChar)
	{
		if (const UCapsuleComponent* Capsule = RollerChar->GetCapsuleComponent())
		{
			CapsuleRadius = Capsule->GetScaledCapsuleRadius();
			CapsuleHalfHeight = Capsule->GetScaledCapsuleHalfHeight();
		}
		if (MoveComp)
		{
			WalkableFloorZ = MoveComp->GetWalkableFloorZ();
		}
	}

	const FVector CurrentLocation = GetActorLocation();
	FVector RollerForward = Roller->GetActorForwardVector().GetSafeNormal2D();
	if (RollerForward.IsNearlyZero())
	{
		RollerForward = FVector::ForwardVector;
	}
	LastRollerForwardAxis = RollerForward;
	LastRollerRightAxis = Roller->GetActorRightVector().GetSafeNormal();

	const FVector RollerVel = Roller->GetVelocity();
	const FVector RollerVel2D(RollerVel.X, RollerVel.Y, 0.0f);
	const bool bIsBackingUp = FVector::DotProduct(RollerVel2D, RollerForward) < -5.0f;

	// Keep the target hold point safely in front of the character capsule
	const float EffectiveHoldDistance = FMath::Max(ForwardHoldDistance, CapsuleRadius + RollingRadius + 15.0f);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(RollableGroundTrace), false, this);
	QueryParams.AddIgnoredActor(Roller);

	const float ProbeRadius = FMath::Min(RollingRadius, FMath::Max(10.0f, CapsuleRadius - 4.0f));
	const float ExtraRadius = FMath::Max(0.0f, RollingRadius - ProbeRadius);
	const FCollisionShape ProbeShape = FCollisionShape::MakeSphere(ProbeRadius);

	// 1. When pushing forward/turning into a wall, prevent the roller from walking through the stone into the wall.
	//    When backing up (S key), skip pushing the roller so the player can freely back out of dead-end corners.
	if (RollerChar && MoveComp && !bIsBackingUp)
	{
		for (int32 Iteration = 0; Iteration < 2; ++Iteration)
		{
			const FVector CurRollerLoc = RollerChar->GetActorLocation();
			const FVector PreviewXY = CurRollerLoc + RollerForward * EffectiveHoldDistance;

			float SweepZ = FMath::Max(CurRollerLoc.Z, CurrentLocation.Z + 10.0f);
			FHitResult SlopeFloorHit;
			if (World->LineTraceSingleByChannel(
				SlopeFloorHit,
				FVector(PreviewXY.X, PreviewXY.Y, CurRollerLoc.Z + 120.0f),
				FVector(PreviewXY.X, PreviewXY.Y, CurRollerLoc.Z - 150.0f),
				ECC_WorldStatic,
				QueryParams))
			{
				if (SlopeFloorHit.ImpactNormal.Z >= WalkableFloorZ)
				{
					SweepZ = FMath::Max(SweepZ, SlopeFloorHit.ImpactPoint.Z + ProbeRadius + 10.0f);
				}
			}

			const FVector SweepStart(CurRollerLoc.X, CurRollerLoc.Y, SweepZ);
			const FVector DesiredCenter = SweepStart + RollerForward * EffectiveHoldDistance;
			const FVector RightDir(-RollerForward.Y, RollerForward.X, 0.0f);

			TArray<FVector, TInlineAllocator<3>> SweepTargets;
			SweepTargets.Add(DesiredCenter + RollerForward * ExtraRadius);
			if (ExtraRadius > 1.0f)
			{
				SweepTargets.Add(DesiredCenter + RightDir * ExtraRadius);
				SweepTargets.Add(DesiredCenter - RightDir * ExtraRadius);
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
					ECC_WorldStatic,
					ProbeShape,
					QueryParams
				);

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
					WallNormal2D = -RollerForward;
				}

				const FVector LatestRollerLoc = RollerChar->GetActorLocation();
				const FVector LatestBallCenter = FVector(LatestRollerLoc.X, LatestRollerLoc.Y, SweepZ) + RollerForward * EffectiveHoldDistance;
				const float SignedDistToWall = FVector::DotProduct(LatestBallCenter - WallHit.ImpactPoint, WallNormal2D);

				if (SignedDistToWall < RollingRadius)
				{
					const float PenetrationDepth = (RollingRadius - SignedDistToWall) + 0.5f;
					const FVector PushOutDelta = WallNormal2D * PenetrationDepth;

					FHitResult MoveHit;
					MoveComp->SafeMoveUpdatedComponent(PushOutDelta, RollerChar->GetActorQuat(), true, MoveHit);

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

	const FVector RollerLocation = Roller->GetActorLocation();
	const FVector TargetHoldXY = RollerLocation + RollerForward * EffectiveHoldDistance;

	// 2. Compute velocity toward TargetHoldXY with clamped speed and slope gravity
	const FVector ToTarget2D(TargetHoldXY.X - CurrentLocation.X, TargetHoldXY.Y - CurrentLocation.Y, 0.0f);
	const float MaxControlSpeed = RollMaxWalkSpeed * 1.8f;
	const FVector DesiredVel2D = (RollerVel2D + ToTarget2D * HoldFollowStiffness).GetClampedToMaxSize(MaxControlSpeed);

	ReleaseVelocity = FMath::VInterpConstantTo(ReleaseVelocity, DesiredVel2D, DeltaTime, RollMaxAcceleration * 6.5f);

	// Apply slope gravity from the current floor underneath the stone
	FHitResult CurrentFloorHit;
	if (World->LineTraceSingleByChannel(
		CurrentFloorHit,
		CurrentLocation + FVector(0.0f, 0.0f, RollingRadius * 0.5f),
		CurrentLocation - FVector(0.0f, 0.0f, RollingRadius + GroundTraceDistance),
		ECC_WorldStatic,
		QueryParams))
	{
		if (CurrentFloorHit.ImpactNormal.Z >= WalkableFloorZ && CurrentFloorHit.ImpactNormal.Z < 0.999f)
		{
			const FVector SlopeGravity = FVector::VectorPlaneProject(FVector(0.0f, 0.0f, -GravityAcceleration * SlopeGravityMultiplier), CurrentFloorHit.ImpactNormal);
			ReleaseVelocity.X += SlopeGravity.X * DeltaTime;
			ReleaseVelocity.Y += SlopeGravity.Y * DeltaTime;
		}
	}
	ReleaseVelocity = ReleaseVelocity.GetClampedToMaxSize(MaxControlSpeed * 1.35f);

	const FVector StepDelta2D(ReleaseVelocity.X * DeltaTime, ReleaseVelocity.Y * DeltaTime, 0.0f);
	const FVector CandidateXY = CurrentLocation + StepDelta2D;

	const float SweepRadius = FMath::Max(10.0f, RollingRadius * 0.85f);
	const FCollisionShape SphereShape = FCollisionShape::MakeSphere(SweepRadius);
	const float SweepLiftZ = FMath::Max(8.0f, RollingRadius * 0.2f);

	// 3. Trace downward at CandidateXY to inspect the floor surface
	const FVector TraceStart(CandidateXY.X, CandidateXY.Y, CurrentLocation.Z + RollingRadius + MaxStepUpHeight + 30.0f);
	const FVector TraceEnd(CandidateXY.X, CandidateXY.Y, CurrentLocation.Z - RollingRadius - GroundTraceDistance - 100.0f);

	FHitResult GroundHit;
	const bool bHasGround = World->LineTraceSingleByChannel(GroundHit, TraceStart, TraceEnd, ECC_WorldStatic, QueryParams);
	const float CurrentBottomZ = CurrentLocation.Z - RollingRadius;

	// If there is no floor or the floor drops beyond MaxDropHeight (pushed over a ledge):
	// Do not stop at the edge. Push the object forward into the open air and terminate rolling mode so it falls cleanly.
	if (!bHasGround || (CurrentBottomZ - GroundHit.ImpactPoint.Z > MaxDropHeight))
	{
		const FVector AirTarget(CandidateXY.X, CandidateXY.Y, CurrentLocation.Z);
		SetActorLocation(AirTarget, false, nullptr, ETeleportType::None);

		if (RollerVel2D.SizeSquared2D() > ReleaseVelocity.SizeSquared2D())
		{
			ReleaseVelocity = RollerVel2D;
		}
		if (FVector::DotProduct(ReleaseVelocity, RollerForward) < 220.0f)
		{
			ReleaseVelocity = RollerForward * FMath::Max(ReleaseVelocity.Size2D(), 260.0f);
		}

		StopRolling(false);
		return;
	}

	// Calculate target ball center height on walkable floor/slope
	float TargetBallZ = CurrentLocation.Z;
	if (GroundHit.ImpactNormal.Z >= WalkableFloorZ)
	{
		const float CandidateBallZ = GroundHit.ImpactPoint.Z + (RollingRadius / FMath::Max(0.5f, GroundHit.ImpactNormal.Z));
		if (CandidateBallZ - CurrentLocation.Z <= MaxStepUpHeight)
		{
			TargetBallZ = CandidateBallZ;
		}
	}

	FVector DesiredLocation(CandidateXY.X, CandidateXY.Y, TargetBallZ);

	// 4. Sweep from CurrentLocation to DesiredLocation with Unstuck & wall-sliding support
	FHitResult WallSweepHit;
	if (World->SweepSingleByChannel(
		WallSweepHit,
		CurrentLocation + FVector(0.0f, 0.0f, SweepLiftZ),
		DesiredLocation + FVector(0.0f, 0.0f, SweepLiftZ),
		FQuat::Identity,
		ECC_WorldStatic,
		SphereShape,
		QueryParams))
	{
		if (WallSweepHit.bBlockingHit && WallSweepHit.ImpactNormal.Z < WalkableFloorZ)
		{
			FVector WallNormal2D = WallSweepHit.ImpactNormal.GetSafeNormal2D();
			if (WallNormal2D.IsNearlyZero())
			{
				WallNormal2D = (RollerLocation - WallSweepHit.ImpactPoint).GetSafeNormal2D();
			}

			const bool bMovingAwayFromWall = FVector::DotProduct(StepDelta2D, WallNormal2D) > 0.0f;
			if ((WallSweepHit.bStartPenetrating || WallSweepHit.Time <= KINDA_SMALL_NUMBER) && bMovingAwayFromWall)
			{
				// Unstuck: allow moving out of the wall and push slightly clear of penetration
				DesiredLocation += WallNormal2D * (WallSweepHit.PenetrationDepth + 1.0f);
			}
			else
			{
				// Stop at wall contact and slide along wall tangent
				FVector SafeStop = WallSweepHit.Location - FVector(0.0f, 0.0f, SweepLiftZ) + WallNormal2D * 0.5f;
				const FVector SlideDelta = FVector::VectorPlaneProject(StepDelta2D * (1.0f - WallSweepHit.Time), WallNormal2D);
				if (SlideDelta.SizeSquared2D() > KINDA_SMALL_NUMBER)
				{
					FHitResult SlideHit;
					if (!World->SweepSingleByChannel(
						SlideHit,
						SafeStop + FVector(0.0f, 0.0f, SweepLiftZ),
						SafeStop + SlideDelta + FVector(0.0f, 0.0f, SweepLiftZ),
						FQuat::Identity,
						ECC_WorldStatic,
						SphereShape,
						QueryParams))
					{
						SafeStop += SlideDelta;
					}
				}

				DesiredLocation.X = SafeStop.X;
				DesiredLocation.Y = SafeStop.Y;

				const float VelIntoWall = FVector::DotProduct(ReleaseVelocity, -WallNormal2D);
				if (VelIntoWall > 0.0f)
				{
					ReleaseVelocity -= (-WallNormal2D) * VelIntoWall;
				}
			}
		}
	}

	// 5. Move to the validated DesiredLocation and update visual rolling rotation
	SetActorLocation(DesiredLocation, false, nullptr, ETeleportType::None);

	const FVector NewLocation = GetActorLocation();
	const FVector DeltaMove = NewLocation - LastLocation;
	LastLocation = NewLocation;

	const float DistanceMoved = DeltaMove.Size2D();
	if (DistanceMoved > KINDA_SMALL_NUMBER && RollingRadius > 1.0f && MeshComponent)
	{
		const float AngleDeg = (DistanceMoved / RollingRadius) * (180.0f / UE_PI);
		const FVector MoveDir = DeltaMove.GetSafeNormal2D();

		if (ShapeType == ERollableShapeType::Sphere)
		{
			const FVector RotationAxis = FVector::CrossProduct(FVector::UpVector, MoveDir).GetSafeNormal();
			const FQuat DeltaQuat(RotationAxis, FMath::DegreesToRadians(AngleDeg));
			MeshComponent->AddWorldRotation(DeltaQuat);
		}
		else // Cylinder
		{
			const FVector CylinderAxis = Roller->GetActorRightVector().GetSafeNormal();
			const float DirectionSign = FMath::Sign(FVector::DotProduct(MoveDir, RollerForward));
			const FQuat DeltaQuat(CylinderAxis, FMath::DegreesToRadians(AngleDeg * DirectionSign));
			MeshComponent->AddWorldRotation(DeltaQuat);
		}
	}

	// 6. Cancel rolling if physical limits (horizontal tether distance or vertical reach) are exceeded
	const float DistFromHold2D = FVector::Dist2D(NewLocation, TargetHoldXY);
	const float RollerBottomZ = RollerLocation.Z - CapsuleHalfHeight;
	const float NewBallBottomZ = NewLocation.Z - RollingRadius;

	if (DistFromHold2D > MaxDetachDistance || FMath::Abs(NewBallBottomZ - RollerBottomZ) > MaxVerticalReachDiff)
	{
		StopRolling(false);
		return;
	}
}

void ARollableObject::ApplyInertiaToRoller(AActor* Roller)
{
	ACharacter* Character = Cast<ACharacter>(Roller);
	if (!Character)
	{
		return;
	}

	UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement();
	if (!MoveComp)
	{
		return;
	}

	SavedMaxWalkSpeed = MoveComp->MaxWalkSpeed;
	SavedMaxAcceleration = MoveComp->MaxAcceleration;
	SavedRotationRate = MoveComp->RotationRate;
	SavedBrakingDeceleration = MoveComp->BrakingDecelerationWalking;
	bSavedOrientRotationToMovement = MoveComp->bOrientRotationToMovement;

	MoveComp->MaxWalkSpeed = RollMaxWalkSpeed;
	MoveComp->MaxAcceleration = RollMaxAcceleration;
	MoveComp->RotationRate = FRotator(0.0f, RollRotationRateYaw, 0.0f);
	MoveComp->BrakingDecelerationWalking = RollBrakingDeceleration;
}

void ARollableObject::RestoreInertiaFromRoller(AActor* Roller)
{
	ACharacter* Character = Cast<ACharacter>(Roller);
	if (!Character)
	{
		return;
	}

	UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement();
	if (!MoveComp)
	{
		return;
	}

	if (SavedMaxWalkSpeed > 0.0f)
	{
		MoveComp->MaxWalkSpeed = SavedMaxWalkSpeed;
	}
	if (SavedMaxAcceleration > 0.0f)
	{
		MoveComp->MaxAcceleration = SavedMaxAcceleration;
	}
	if (!SavedRotationRate.IsZero())
	{
		MoveComp->RotationRate = SavedRotationRate;
	}
	if (SavedBrakingDeceleration > 0.0f)
	{
		MoveComp->BrakingDecelerationWalking = SavedBrakingDeceleration;
	}
	MoveComp->bOrientRotationToMovement = bSavedOrientRotationToMovement;
}

bool ARollableObject::PickUp(AActor* Carrier)
{
	if (bIsFixed || bIsCarried || bIsRolling || !Carrier)
	{
		return false;
	}

	SetSimulatePhysicsState(false);

	if (CollisionComponent)
	{
		CollisionComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		CollisionComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	AttachToActor(Carrier, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	SetActorRelativeLocation(HoldOffset);
	SetActorRelativeRotation(HoldRotation);

	bIsCarried = true;
	CarrierActor = Carrier;
	UpdatePromptText();

	return true;
}

void ARollableObject::Drop(const FVector& DropLocation, const FRotator& DropRotation)
{
	AActor* FormerCarrier = CarrierActor.Get();

	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	SetActorLocationAndRotation(DropLocation, DropRotation, false, nullptr, ETeleportType::TeleportPhysics);

	bIsCarried = false;
	CarrierActor.Reset();

	if (CollisionComponent)
	{
		CollisionComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		CollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}

	SetSimulatePhysicsState(true);
	if (CollisionComponent)
	{
		CollisionComponent->WakeRigidBody();
	}

	UpdatePromptText();

	// Immediate slot check for gentle place-downs
	if (CollisionComponent)
	{
		TArray<AActor*> OverlappingSlots;
		CollisionComponent->GetOverlappingActors(OverlappingSlots, ACarrySlot::StaticClass());
		for (AActor* SlotActor : OverlappingSlots)
		{
			if (ACarrySlot* Slot = Cast<ACarrySlot>(SlotActor))
			{
				if (Slot->CanAcceptRollableObject(this))
				{
					Slot->PlaceRollableObject(this, FormerCarrier, true);
					break;
				}
			}
		}
	}
}

void ARollableObject::DropAtHoldLocation()
{
	Drop(GetActorLocation(), FRotator(0.0f, GetActorRotation().Yaw, 0.0f));
}

void ARollableObject::OnInteract_Implementation(AActor* Interactor)
{
	if (bIsFixed || !Interactor)
	{
		return;
	}

	if (bHeavyRollMode)
	{
		if (bIsRolling && Interactor == RollerActor.Get())
		{
			StopRolling(true);
		}
		else if (!bIsRolling)
		{
			StartRolling(Interactor);
		}
	}
	else
	{
		if (bIsCarried && Interactor == CarrierActor.Get())
		{
			if (UInteractionComponent* InterComp = Interactor->FindComponentByClass<UInteractionComponent>())
			{
				InterComp->DropCarriedObject();
			}
			else
			{
				DropAtHoldLocation();
			}
		}
		else if (!bIsCarried)
		{
			if (UInteractionComponent* InterComp = Interactor->FindComponentByClass<UInteractionComponent>())
			{
				InterComp->PickUpRollableObject(this);
			}
			else
			{
				PickUp(Interactor);
			}
		}
	}
}

bool ARollableObject::CanInteract_Implementation(AActor* Interactor) const
{
	if (bIsFixed || !Interactor)
	{
		return false;
	}

	if (bHeavyRollMode)
	{
		if (!bIsRolling)
		{
			return true;
		}
		return Interactor == RollerActor.Get();
	}
	else
	{
		if (!bIsCarried)
		{
			const UInteractionComponent* InterComp = Interactor->FindComponentByClass<UInteractionComponent>();
			return InterComp && !InterComp->IsCarrying();
		}
		return Interactor == CarrierActor.Get();
	}
}

FText ARollableObject::GetInteractPromptText_Implementation() const
{
	if (bHeavyRollMode)
	{
		return bIsRolling ? StopRollPromptText : RollPromptText;
	}
	return bIsCarried ? DropPromptText : PickUpPromptText;
}

void ARollableObject::SetRollingRadius(float NewRadius)
{
	RollingRadius = FMath::Max(5.0f, NewRadius);
	if (CollisionComponent)
	{
		CollisionComponent->SetSphereRadius(RollingRadius);
	}
}

void ARollableObject::NotifyPlacedInSlot(ACarrySlot* Slot, AActor* Placer)
{
	if (!Slot)
	{
		return;
	}

	if (bIsRolling)
	{
		StopRolling(true);
	}

	if (bIsCarried)
	{
		bIsCarried = false;
		CarrierActor.Reset();
	}

	CurrentSlot = Slot;
	SetFixed(true);

	if (USceneComponent* TargetSnapPoint = Slot->GetSnapPoint())
	{
		SetActorLocationAndRotation(TargetSnapPoint->GetComponentLocation(), TargetSnapPoint->GetComponentRotation());
		AttachToComponent(TargetSnapPoint, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	}

	if (CollisionComponent)
	{
		CollisionComponent->AttachToComponent(SceneRoot, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		CollisionComponent->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		CollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}

	if (InteractableComponent)
	{
		InteractableComponent->SetPromptFocused(false);
		InteractableComponent->SetPromptVisible(false);
	}
}


