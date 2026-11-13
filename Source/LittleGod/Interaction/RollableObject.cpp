// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/RollableObject.h"
#include "Interaction/InteractableComponent.h"
#include "Interaction/InteractionComponent.h"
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

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	MeshComponent->SetupAttachment(CollisionComponent);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComponent->SetSimulatePhysics(false);

	InteractableComponent = CreateDefaultSubobject<UInteractableComponent>(TEXT("InteractableComponent"));
	InteractableComponent->SetupAttachment(CollisionComponent);
	InteractableComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 60.0f));

	RollPromptText = NSLOCTEXT("Rolling", "RollPrompt", "Roll");
	StopRollPromptText = NSLOCTEXT("Rolling", "StopRollPrompt", "Let Go");
	InteractableComponent->SetPromptText(RollPromptText);
}

void ARollableObject::BeginPlay()
{
	Super::BeginPlay();

	if (CollisionComponent)
	{
		CollisionComponent->SetSphereRadius(RollingRadius);
		CollisionComponent->SetSimulatePhysics(false);
	}
	if (MeshComponent)
	{
		MeshComponent->SetSimulatePhysics(false);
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
	if (bIsRolling || (bIsFalling && FallVelocityZ < -100.0f) || !Roller)
	{
		return false;
	}

	bIsFalling = false;
	FallVelocityZ = 0.0f;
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

	CheckAndStartFalling();
	if (!bIsFalling)
	{
		SetActorTickEnabled(false);
	}

	return true;
}

void ARollableObject::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bIsRolling)
	{
		UpdateRollingPosition(DeltaTime);
	}
	else if (bIsFalling)
	{
		UpdateFalling(DeltaTime);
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

void ARollableObject::CheckAndStartFalling()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		bIsFalling = false;
		return;
	}

	const FVector CurrentLocation = GetActorLocation();
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(RollableFallCheck), false, this);
	if (RollerActor.IsValid())
	{
		QueryParams.AddIgnoredActor(RollerActor.Get());
	}

	FHitResult GroundHit;
	const FVector TraceStart = CurrentLocation + FVector(0.0f, 0.0f, RollingRadius * 0.5f);
	const FVector TraceEnd = CurrentLocation - FVector(0.0f, 0.0f, RollingRadius + 6.0f);
	const bool bHasGround = World->LineTraceSingleByChannel(GroundHit, TraceStart, TraceEnd, ECC_WorldStatic, QueryParams);
	const bool bHasMomentum = ReleaseVelocity.SizeSquared2D() > FMath::Square(15.0f);

	if (bHasGround && !bHasMomentum)
	{
		bIsFalling = false;
		FallVelocityZ = 0.0f;
		ReleaseVelocity = FVector::ZeroVector;
	}
	else
	{
		bIsFalling = true;
		FallVelocityZ = 0.0f;
		SetActorTickEnabled(true);
	}
}

void ARollableObject::UpdateFalling(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World || DeltaTime <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const float WalkableFloorZ = 0.7f;
	const FVector StartLocation = GetActorLocation();
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(RollableFallSweep), false, this);

	const float SweepRadius = FMath::Max(10.0f, RollingRadius * 0.88f);
	const FCollisionShape SphereShape = FCollisionShape::MakeSphere(SweepRadius);
	const float SweepLiftZ = FMath::Max(8.0f, RollingRadius * 0.2f);

	// Check if currently resting on a walkable floor
	FHitResult FloorHit;
	const FVector FloorTraceStart = StartLocation + FVector(0.0f, 0.0f, RollingRadius * 0.5f);
	const FVector FloorTraceEnd = StartLocation - FVector(0.0f, 0.0f, RollingRadius + 10.0f);
	const bool bHasFloorBelow = World->LineTraceSingleByChannel(FloorHit, FloorTraceStart, FloorTraceEnd, ECC_WorldStatic, QueryParams);
	const float FloorBallZ = bHasFloorBelow
		? (FloorHit.ImpactPoint.Z + (RollingRadius / FMath::Max(0.5f, FloorHit.ImpactNormal.Z)))
		: StartLocation.Z;
	const bool bOnGround = bHasFloorBelow && FloorHit.ImpactNormal.Z >= WalkableFloorZ && (StartLocation.Z <= FloorBallZ + 10.0f) && (FallVelocityZ >= -10.0f);

	if (!bOnGround)
	{
		// Airborne: maintain horizontal velocity while accelerating downward under gravity (parabolic arc)
		FallVelocityZ = FMath::Max(FallVelocityZ - GravityAcceleration * DeltaTime, -2500.0f);
		const FVector StepDelta(ReleaseVelocity.X * DeltaTime, ReleaseVelocity.Y * DeltaTime, FallVelocityZ * DeltaTime);
		const FVector EndLocation = StartLocation + StepDelta;

		FHitResult FallHit;
		if (World->SweepSingleByChannel(
			FallHit,
			StartLocation,
			EndLocation,
			FQuat::Identity,
			ECC_WorldStatic,
			FCollisionShape::MakeSphere(RollingRadius),
			QueryParams))
		{
			if (FallHit.ImpactNormal.Z >= WalkableFloorZ)
			{
				// Landed on walkable ground/slope: keep horizontal momentum so it rolls after landing
				FVector LandedLocation = FallHit.Location;
				LandedLocation.Z = FMath::Max(LandedLocation.Z, FallHit.ImpactPoint.Z + (RollingRadius / FMath::Max(0.5f, FallHit.ImpactNormal.Z)));
				SetActorLocation(LandedLocation, false, nullptr, ETeleportType::None);
				FallVelocityZ = 0.0f;
			}
			else
			{
				// Hit a wall while airborne: zero horizontal velocity into the wall and continue falling vertically
				const FVector WallNormal2D = FallHit.ImpactNormal.GetSafeNormal2D();
				if (!WallNormal2D.IsNearlyZero())
				{
					const float IntoWall = FVector::DotProduct(ReleaseVelocity, -WallNormal2D);
					if (IntoWall > 0.0f)
					{
						ReleaseVelocity -= (-WallNormal2D) * IntoWall;
					}
				}
				else
				{
					ReleaseVelocity = FVector::ZeroVector;
				}

				FVector HitPos = FallHit.Location + FallHit.ImpactNormal * 0.5f;
				const float RemainingTime = (1.0f - FallHit.Time) * DeltaTime;
				if (RemainingTime > KINDA_SMALL_NUMBER)
				{
					FHitResult VerticalHit;
					const FVector VertEnd = HitPos + FVector(0.0f, 0.0f, FallVelocityZ * RemainingTime);
					if (World->SweepSingleByChannel(VerticalHit, HitPos, VertEnd, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(RollingRadius), QueryParams))
					{
						HitPos = VerticalHit.Location;
						if (VerticalHit.ImpactNormal.Z >= WalkableFloorZ)
						{
							HitPos.Z = FMath::Max(HitPos.Z, VerticalHit.ImpactPoint.Z + RollingRadius);
							FallVelocityZ = 0.0f;
						}
					}
					else
					{
						HitPos = VertEnd;
					}
				}
				SetActorLocation(HitPos, false, nullptr, ETeleportType::None);
			}
		}
		else
		{
			SetActorLocation(EndLocation, false, nullptr, ETeleportType::None);
		}
	}
	else
	{
		// On ground: roll along floor/slope with slope gravity and friction deceleration
		FallVelocityZ = 0.0f;

		if (FloorHit.ImpactNormal.Z < 0.999f)
		{
			const FVector SlopeGravity = FVector::VectorPlaneProject(FVector(0.0f, 0.0f, -GravityAcceleration * 0.7f), FloorHit.ImpactNormal);
			ReleaseVelocity.X += SlopeGravity.X * DeltaTime;
			ReleaseVelocity.Y += SlopeGravity.Y * DeltaTime;
		}

		const float Speed2D = ReleaseVelocity.Size2D();
		const float NewSpeed2D = FMath::Max(0.0f, Speed2D - ReleaseFrictionDeceleration * DeltaTime);
		ReleaseVelocity = (Speed2D > KINDA_SMALL_NUMBER)
			? (ReleaseVelocity.GetSafeNormal2D() * FMath::Min(NewSpeed2D, 1000.0f))
			: FVector::ZeroVector;

		const FVector HorizontalDelta(ReleaseVelocity.X * DeltaTime, ReleaseVelocity.Y * DeltaTime, 0.0f);
		FVector TargetLocation = StartLocation + HorizontalDelta;

		if (HorizontalDelta.SizeSquared2D() > KINDA_SMALL_NUMBER)
		{
			FHitResult WallSweepHit;
			if (World->SweepSingleByChannel(
				WallSweepHit,
				StartLocation + FVector(0.0f, 0.0f, SweepLiftZ),
				TargetLocation + FVector(0.0f, 0.0f, SweepLiftZ),
				FQuat::Identity,
				ECC_WorldStatic,
				SphereShape,
				QueryParams))
			{
				if (WallSweepHit.bBlockingHit && WallSweepHit.ImpactNormal.Z < WalkableFloorZ)
				{
					TargetLocation.X = WallSweepHit.Location.X;
					TargetLocation.Y = WallSweepHit.Location.Y;
					ReleaseVelocity = FVector::ZeroVector;
				}
			}

			// Contour to floor at new XY unless it rolled over a ledge
			FHitResult NextFloorHit;
			const FVector NextTraceStart(TargetLocation.X, TargetLocation.Y, StartLocation.Z + RollingRadius + MaxStepUpHeight);
			const FVector NextTraceEnd(TargetLocation.X, TargetLocation.Y, StartLocation.Z - RollingRadius - GroundTraceDistance);
			const bool bHasNextFloor = World->LineTraceSingleByChannel(NextFloorHit, NextTraceStart, NextTraceEnd, ECC_WorldStatic, QueryParams);
			const float CurrentBottomZ = StartLocation.Z - RollingRadius;

			if (!bHasNextFloor || (CurrentBottomZ - NextFloorHit.ImpactPoint.Z > MaxDropHeight) || NextFloorHit.ImpactNormal.Z < WalkableFloorZ)
			{
				// Rolled over a ledge while unattached: switch to airborne immediately and preserve forward momentum
				bIsFalling = true;
				FallVelocityZ = 0.0f;
				SetActorLocation(TargetLocation, false, nullptr, ETeleportType::None);
				return;
			}
			else
			{
				TargetLocation.Z = NextFloorHit.ImpactPoint.Z + (RollingRadius / FMath::Max(0.5f, NextFloorHit.ImpactNormal.Z));
			}

			SetActorLocation(TargetLocation, false, nullptr, ETeleportType::None);
		}
	}

	// Update visual mesh rotation during coasting / falling
	const FVector CurrentLocation = GetActorLocation();
	const FVector ActualDeltaMove = CurrentLocation - LastLocation;
	LastLocation = CurrentLocation;

	const float DistanceMoved2D = ActualDeltaMove.Size2D();
	if (DistanceMoved2D > KINDA_SMALL_NUMBER && RollingRadius > 1.0f && MeshComponent)
	{
		const float AngleDeg = (DistanceMoved2D / RollingRadius) * (180.0f / UE_PI);
		const FVector MoveDir = ActualDeltaMove.GetSafeNormal2D();

		if (ShapeType == ERollableShapeType::Sphere)
		{
			const FVector RotationAxis = FVector::CrossProduct(FVector::UpVector, MoveDir).GetSafeNormal();
			const FQuat DeltaQuat(RotationAxis, FMath::DegreesToRadians(AngleDeg));
			MeshComponent->AddWorldRotation(DeltaQuat);
		}
		else // Cylinder
		{
			const float DirectionSign = FMath::Sign(FVector::DotProduct(MoveDir, LastRollerForwardAxis));
			const FQuat DeltaQuat(LastRollerRightAxis, FMath::DegreesToRadians(AngleDeg * (DirectionSign != 0.0f ? DirectionSign : 1.0f)));
			MeshComponent->AddWorldRotation(DeltaQuat);
		}
	}

	// Stop ticking when settled on the ground
	if (bOnGround && ReleaseVelocity.SizeSquared2D() <= FMath::Square(10.0f))
	{
		bIsFalling = false;
		FallVelocityZ = 0.0f;
		ReleaseVelocity = FVector::ZeroVector;
		if (!bIsRolling)
		{
			SetActorTickEnabled(false);
		}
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

void ARollableObject::OnInteract_Implementation(AActor* Interactor)
{
	if (bIsRolling && Interactor == RollerActor.Get())
	{
		StopRolling(true);
	}
	else if (!bIsRolling && !(bIsFalling && FallVelocityZ < -100.0f))
	{
		StartRolling(Interactor);
	}
}

bool ARollableObject::CanInteract_Implementation(AActor* Interactor) const
{
	if (bIsFalling && FallVelocityZ < -100.0f)
	{
		return false;
	}
	if (!bIsRolling)
	{
		return true;
	}
	return Interactor == RollerActor.Get();
}

FText ARollableObject::GetInteractPromptText_Implementation() const
{
	return bIsRolling ? StopRollPromptText : RollPromptText;
}

