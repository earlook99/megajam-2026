// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/RollableObject.h"
#include "Interaction/InteractableComponent.h"
#include "Interaction/InteractionComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

ARollableObject::ARollableObject()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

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
	if (bIsRolling || !Roller)
	{
		return false;
	}

	RollerActor = Roller;
	bIsRolling = true;
	LastLocation = GetActorLocation();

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

bool ARollableObject::StopRolling()
{
	if (!bIsRolling)
	{
		return false;
	}

	AActor* Roller = RollerActor.Get();

	RestoreInertiaFromRoller(Roller);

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

	bIsRolling = false;
	RollerActor.Reset();

	SetActorTickEnabled(false);

	if (InteractableComponent)
	{
		InteractableComponent->SetPromptText(RollPromptText);
	}

	OnRollEnded.Broadcast(this, Roller);
	OnRollStateChanged.Broadcast(this, false);

	return true;
}

void ARollableObject::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bIsRolling)
	{
		UpdateRollingPosition(DeltaTime);
	}
}

void ARollableObject::UpdateRollingPosition(float DeltaTime)
{
	AActor* Roller = RollerActor.Get();
	UWorld* World = GetWorld();
	if (!Roller || !World)
	{
		StopRolling();
		return;
	}

	const FVector RollerLocation = Roller->GetActorLocation();
	const FVector RollerForward = Roller->GetActorForwardVector().GetSafeNormal2D();

	// Calculate desired location in front of roller
	FVector DesiredLocation = RollerLocation + RollerForward * ForwardHoldDistance;

	// Trace downward to contour ground/floor
	FVector TraceStart = DesiredLocation + FVector(0.0f, 0.0f, RollingRadius + 50.0f);
	FVector TraceEnd = DesiredLocation - FVector(0.0f, 0.0f, GroundTraceDistance);

	FHitResult GroundHit;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(RollableGroundTrace), false, this);
	QueryParams.AddIgnoredActor(Roller);

	if (World->LineTraceSingleByChannel(GroundHit, TraceStart, TraceEnd, ECC_WorldStatic, QueryParams))
	{
		DesiredLocation.Z = GroundHit.ImpactPoint.Z + RollingRadius;
	}
	else
	{
		DesiredLocation.Z = RollerLocation.Z + (RollingRadius - 80.0f);
	}

	// Move with sweep so it stops at walls/obstacles
	FHitResult MoveHit;
	SetActorLocation(DesiredLocation, true, &MoveHit, ETeleportType::None);

	// Compute movement displacement for visual rolling rotation
	const FVector CurrentLocation = GetActorLocation();
	const FVector DeltaMove = CurrentLocation - LastLocation;
	LastLocation = CurrentLocation;

	const float DistanceMoved = DeltaMove.Size2D();
	if (DistanceMoved > KINDA_SMALL_NUMBER && RollingRadius > 1.0f && MeshComponent)
	{
		const float AngleDeg = (DistanceMoved / RollingRadius) * (180.0f / UE_PI);
		const FVector MoveDir = DeltaMove.GetSafeNormal2D();

		if (ShapeType == ERollableShapeType::Sphere)
		{
			// Rotation axis is perpendicular to movement direction on the horizontal plane
			const FVector RotationAxis = FVector::CrossProduct(FVector::UpVector, MoveDir).GetSafeNormal();
			const FQuat DeltaQuat(RotationAxis, FMath::DegreesToRadians(AngleDeg));
			MeshComponent->AddWorldRotation(DeltaQuat);
		}
		else // Cylinder
		{
			// Cylinder rolls along roller's local right axis
			const FVector CylinderAxis = Roller->GetActorRightVector().GetSafeNormal();
			const float DirectionSign = FMath::Sign(FVector::DotProduct(MoveDir, RollerForward));
			const FQuat DeltaQuat(CylinderAxis, FMath::DegreesToRadians(AngleDeg * DirectionSign));
			MeshComponent->AddWorldRotation(DeltaQuat);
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
}

void ARollableObject::OnInteract_Implementation(AActor* Interactor)
{
	if (bIsRolling && Interactor == RollerActor.Get())
	{
		StopRolling();
	}
	else if (!bIsRolling)
	{
		StartRolling(Interactor);
	}
}

bool ARollableObject::CanInteract_Implementation(AActor* Interactor) const
{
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

