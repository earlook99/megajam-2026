// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/RollableObject.h"
#include "Interaction/CarrySlot.h"
#include "Interaction/InteractableComponent.h"
#include "Interaction/InteractionComponent.h"
#include "Story/StorySequenceSubsystem.h"
#include "Suspicion/SuspicionSubsystem.h"
#include "Wind/WindShipDirector.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Engine/GameInstance.h"
#include "UI/GameSettingsSubsystem.h"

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

	RollAudioComponent = CreateDefaultSubobject<UAudioComponent>(TEXT("RollAudioComponent"));
	RollAudioComponent->SetupAttachment(SceneRoot);
	RollAudioComponent->bAutoActivate = false;

	MagicGlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MagicGlowLight"));
	MagicGlowLight->SetupAttachment(SceneRoot);
	MagicGlowLight->SetRelativeLocation(FVector(0.0f, 0.0f, 35.0f));
	MagicGlowLight->SetIntensity(1600.0f);
	MagicGlowLight->SetAttenuationRadius(350.0f);
	MagicGlowLight->SetLightColor(FLinearColor(1.0f, 0.88f, 0.45f));
	MagicGlowLight->SetCastShadows(false);
	MagicGlowLight->SetVisibility(false);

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

	if (bUseShipTiltRolling)
	{
		InteractableComponent->SetPromptText(bStoppedAtHighWall
			? FText::FromString(TEXT("Try Rolling Cork Again"))
			: FText::FromString(TEXT("Release Cork")));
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

void ARollableObject::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// Captured here, not in BeginPlay: a CarrySlot restoring its item in its own BeginPlay can place this rollable before our BeginPlay runs.
	if (MeshComponent)
	{
		InitialMeshRelativeRotation = MeshComponent->GetRelativeRotation();
	}
}

void ARollableObject::BeginPlay()
{
	Super::BeginPlay();

	if (RollAudioComponent && !RollAudioComponent->AttenuationSettings)
	{
		RollAudioComponent->AttenuationSettings = LoadObject<USoundAttenuation>(nullptr, TEXT("/Game/Game/Audio/SA_WorldDefault.SA_WorldDefault"));
	}

	if (ItemTag == FName("Cork"))
	{
		bUseShipTiltRolling = true;
	}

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

		if (!bIsFixed && !bUseShipTiltRolling)
		{
			SetSimulatePhysicsState(true);
			SetActorTickEnabled(true);
		}
		else
		{
			SetSimulatePhysicsState(false);
			if (CollisionComponent)
			{
				CollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			}
			SetActorTickEnabled(bUseShipTiltRolling && !bIsFixed);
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
	// The glow is the player's magic; NPC routines also roll objects and must not show it.
	const APawn* RollerPawn = Cast<APawn>(Roller);
	if (MagicGlowLight && RollerPawn && RollerPawn->IsPlayerControlled())
	{
		MagicGlowLight->SetVisibility(true);
	}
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

	if (RollAudioComponent)
	{
		USoundBase* Sound = RollLoopSound ? RollLoopSound.Get() : nullptr;
		if (!Sound)
		{
			if (ItemTag == FName("Cork"))
			{
				Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Step_Wood_01.SFX_Step_Wood_01"));
			}
			else
			{
				Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Snow_RollLoop.SFX_Snow_RollLoop"));
				if (!Sound)
				{
					Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Step_Snow_01.SFX_Step_Snow_01"));
				}
			}
		}
		if (Sound)
		{
			RollAudioComponent->SetSound(Sound);
			RollAudioComponent->SetVolumeMultiplier(0.0f);
			if (!RollAudioComponent->IsPlaying())
			{
				RollAudioComponent->Play();
			}
		}
	}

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

	if (MagicGlowLight)
	{
		MagicGlowLight->SetVisibility(false);
	}

	if (RollAudioComponent && RollAudioComponent->IsPlaying())
	{
		RollAudioComponent->FadeOut(0.3f, 0.0f);
	}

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
	else if (bUseShipTiltRolling && !bIsFixed && !bIsCarried)
	{
		UpdateShipTiltRolling(DeltaTime);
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

void ARollableObject::UpdateShipTiltRolling(float DeltaTime)
{
	if (!bHasBeenDroppedForTiltRoll || bStoppedAtHighWall || bPhysicsPausedForStory || DeltaTime <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	AWindShipDirector* Director = Cast<AWindShipDirector>(UGameplayStatics::GetActorOfClass(this, AWindShipDirector::StaticClass()));
	if (!Director)
	{
		return;
	}

	float RollDegrees = 0.0f;
	float PitchDegrees = 0.0f;
	Director->GetCurrentRollPitch(RollDegrees, PitchDegrees);

	if (CommittedTiltDirection == 0)
	{
		if (RollDegrees >= ShipTiltAngleThreshold)
		{
			CommittedTiltDirection = 1;
		}
		else if (RollDegrees <= -ShipTiltAngleThreshold)
		{
			CommittedTiltDirection = -1;
		}
		else
		{
			return;
		}
	}

	const FVector AxisDir = ShipTiltRollAxis.GetSafeNormal2D();
	if (AxisDir.IsNearlyZero())
	{
		return;
	}

	const FVector MoveDir = AxisDir * static_cast<float>(CommittedTiltDirection);
	CurrentTiltRollSpeed = FMath::Min(ShipTiltMaxSpeed, CurrentTiltRollSpeed + ShipTiltAcceleration * DeltaTime);

	const FVector CurrentLocation = GetActorLocation();
	const FVector StepDelta = MoveDir * (CurrentTiltRollSpeed * DeltaTime);
	FVector TargetLocation = CurrentLocation + StepDelta;

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(CorkTiltRollSweep), false, this);
	const float SweepRadius = FMath::Max(8.0f, RollingRadius * 0.85f);
	const FCollisionShape SphereShape = FCollisionShape::MakeSphere(SweepRadius);

	// Snap to floor
	FHitResult FloorHit;
	if (World->LineTraceSingleByChannel(
		FloorHit,
		TargetLocation + FVector(0.0f, 0.0f, RollingRadius + 40.0f),
		TargetLocation - FVector(0.0f, 0.0f, RollingRadius + GroundTraceDistance),
		ECC_WorldStatic,
		QueryParams))
	{
		TargetLocation.Z = FloorHit.ImpactPoint.Z + RollingRadius;
	}

	bool bHitWall = false;
	if (CommittedTiltDirection < 0 && TargetLocation.Y <= -290.0f)
	{
		TargetLocation.Y = -290.0f;
		bHitWall = true;
	}
	else if (CommittedTiltDirection < 0 || TargetLocation.Y >= 530.0f)
	{
		FHitResult WallHit;
		const float LiftZ = FMath::Max(16.0f, RollingRadius * 0.45f);
		if (World->SweepSingleByChannel(
			WallHit,
			CurrentLocation + FVector(0.0f, 0.0f, LiftZ),
			TargetLocation + FVector(0.0f, 0.0f, LiftZ),
			FQuat::Identity,
			ECC_WorldStatic,
			SphereShape,
			QueryParams))
		{
			const float FloorZ = TargetLocation.Z - RollingRadius;
			if (WallHit.bBlockingHit && WallHit.ImpactNormal.Z < 0.7f && WallHit.ImpactPoint.Z > FloorZ + 18.0f)
			{
				TargetLocation.X = WallHit.Location.X;
				TargetLocation.Y = WallHit.Location.Y;
				bHitWall = true;
			}
		}
	}

	SetActorLocation(TargetLocation, false, nullptr, ETeleportType::None);

	const FVector NewLocation = GetActorLocation();
	const float DistanceMoved = FVector::Dist2D(NewLocation, CurrentLocation);
	LastLocation = NewLocation;

	if (DistanceMoved > KINDA_SMALL_NUMBER && RollingRadius > 1.0f && MeshComponent)
	{
		const float AngleDeg = (DistanceMoved / RollingRadius) * (180.0f / UE_PI);
		const FVector RotationAxis = FVector::CrossProduct(FVector::UpVector, MoveDir).GetSafeNormal();
		if (!RotationAxis.IsNearlyZero())
		{
			const FQuat DeltaQuat(RotationAxis, FMath::DegreesToRadians(AngleDeg));
			MeshComponent->AddWorldRotation(DeltaQuat);
		}
	}

	// Check if overlapping or within snap distance of any matching CarrySlot (e.g., Hull Leak Hole)
	for (TActorIterator<ACarrySlot> It(World); It; ++It)
	{
		ACarrySlot* Slot = *It;
		if (Slot && Slot->CanAcceptRollableObject(this))
		{
			if (FVector::Dist2D(NewLocation, Slot->GetActorLocation()) <= 155.0f)
			{
				CurrentTiltRollSpeed = 0.0f;
				CommittedTiltDirection = 0;
				Slot->PlaceRollableObject(this, nullptr, true);
				return;
			}
		}
	}

	if (bHitWall)
	{
		CurrentTiltRollSpeed = 0.0f;
		bStoppedAtHighWall = true;
		CommittedTiltDirection = 0;
		UpdatePromptText();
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
	const float CurrentBottomZ = CurrentLocation.Z - RollingRadius;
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

	const float EffectiveHoldDistance = GetHoldDistance(Roller);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(RollableGroundTrace), false, this);
	QueryParams.AddIgnoredActor(Roller);

	const float ProbeRadius = FMath::Min(RollingRadius, FMath::Max(10.0f, CapsuleRadius - 4.0f));
	const float ExtraRadius = FMath::Max(0.0f, RollingRadius - ProbeRadius);
	const FCollisionShape ProbeShape = FCollisionShape::MakeSphere(ProbeRadius);

	// Used with bBlockUnclimbableObstacles: does a low contact belong to something the object cannot climb?
	auto IsUnclimbableObstacle = [&](const FVector& Contact, const FVector& IntoSurface, bool bContactIsSweepCentre) -> bool
	{
		// A face too steep to walk on recedes no further than it rises, so from the contact up to the probe height it is
		// within this reach. A sweep that starts inside something reports its own centre as the contact, and the face can
		// then be up to a radius away.
		const float ProbeZ = CurrentBottomZ + MaxStepUpHeight + 1.0f;
		const float Reach = FMath::Abs(ProbeZ - Contact.Z) + 8.0f + (bContactIsSweepCentre ? RollingRadius : 0.0f);
		FHitResult FaceHit;
		if (!World->LineTraceSingleByChannel(
			FaceHit,
			FVector(CurrentLocation.X, CurrentLocation.Y, ProbeZ),
			FVector(Contact.X, Contact.Y, ProbeZ) + IntoSurface * Reach,
			ECC_WorldStatic,
			QueryParams) || FaceHit.ImpactNormal.Z >= WalkableFloorZ)
		{
			return false;
		}

		FVector OutOfFace = FaceHit.ImpactNormal.GetSafeNormal2D();
		if (OutOfFace.IsNearlyZero())
		{
			OutOfFace = -IntoSurface;
		}
		const FVector Foot = FaceHit.ImpactPoint + OutOfFace * 2.0f;
		FHitResult FootHit;
		if (!World->LineTraceSingleByChannel(
			FootHit,
			Foot,
			FVector(Foot.X, Foot.Y, CurrentBottomZ + 5.0f),
			ECC_WorldStatic,
			QueryParams) || FootHit.ImpactNormal.Z < WalkableFloorZ)
		{
			// The face rises from the object's own floor, or from ground it cannot stand on.
			return true;
		}
		if (FootHit.ImpactPoint.Z >= Contact.Z - 3.0f)
		{
			// The contact was the lip of a tread in front of the face (a stair): the face is judged once the object is on it.
			return false;
		}

		// Rising ground in front of the face: it is a wall if it still stands above step-up height measured from there.
		const FVector UpperStart(Foot.X, Foot.Y, FootHit.ImpactPoint.Z + MaxStepUpHeight + 1.0f);
		FHitResult UpperHit;
		return World->LineTraceSingleByChannel(UpperHit, UpperStart, UpperStart - OutOfFace * 10.0f, ECC_WorldStatic, QueryParams)
			&& UpperHit.ImpactNormal.Z < WalkableFloorZ;
	};

	// Helper lambda to verify whether a blocking hit is a true tall wall rather than a low floor edge/slope lip
	auto IsTrueBlockingWall = [&](const FHitResult& Hit) -> bool
	{
		if (!Hit.bBlockingHit || Hit.ImpactNormal.Z >= WalkableFloorZ)
		{
			return false;
		}
		// If the contact point is near the bottom of the ball (e.g. a ledge corner or ramp seam),
		// verify whether there is actually a tall wall above step-up height.
		if (Hit.ImpactPoint.Z <= CurrentBottomZ + MaxStepUpHeight)
		{
			FVector IntoSurface = -Hit.ImpactNormal.GetSafeNormal2D();
			if (IntoSurface.IsNearlyZero())
			{
				IntoSurface = RollerForward;
			}
			if (bBlockUnclimbableObstacles)
			{
				return IsUnclimbableObstacle(Hit.ImpactPoint, IntoSurface, Hit.bStartPenetrating);
			}
			const FVector HighCheckPos = Hit.ImpactPoint + IntoSurface * 8.0f + FVector(0.0f, 0.0f, MaxStepUpHeight + 15.0f);
			FHitResult HighWallHit;
			if (!World->LineTraceSingleByChannel(
				HighWallHit,
				FVector(CurrentLocation.X, CurrentLocation.Y, HighCheckPos.Z),
				HighCheckPos,
				ECC_WorldStatic,
				QueryParams))
			{
				return false;
			}
			if (HighWallHit.ImpactNormal.Z >= WalkableFloorZ)
			{
				return false;
			}
		}
		return true;
	};

	// 1. When pushing forward/turning into a wall, prevent the roller from walking through the stone into the wall.
	//    When backing up (S key), skip pushing the roller so the player can freely back out of dead-end corners.
	if (RollerChar && MoveComp && !bIsBackingUp)
	{
		for (int32 Iteration = 0; Iteration < 2; ++Iteration)
		{
			const FVector CurRollerLoc = RollerChar->GetActorLocation();
			const FVector PreviewXY = CurRollerLoc + RollerForward * EffectiveHoldDistance;

			float SweepZ = FMath::Max(CurRollerLoc.Z, CurrentLocation.Z + 15.0f);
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
					SweepZ = FMath::Max(SweepZ, SlopeFloorHit.ImpactPoint.Z + ProbeRadius + 15.0f);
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

				if (!bHit || !IsTrueBlockingWall(WallHit))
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

		// The object ignores pawns while it is rolled, and the probe above runs at the roller's own height, so it passes
		// over a kerb that stops the object lower down. Keep the roller from walking into the stopped object.
		if (bBlockUnclimbableObstacles)
		{
			const FVector CurRollerLoc = RollerChar->GetActorLocation();
			FVector AwayFromObject(CurRollerLoc.X - CurrentLocation.X, CurRollerLoc.Y - CurrentLocation.Y, 0.0f);
			const float Gap = AwayFromObject.Size2D();
			const float MinGap = CapsuleRadius + RollingRadius;
			if (Gap < MinGap)
			{
				AwayFromObject = Gap > KINDA_SMALL_NUMBER ? AwayFromObject / Gap : -RollerForward;

				FHitResult MoveHit;
				MoveComp->SafeMoveUpdatedComponent(AwayFromObject * (MinGap - Gap), RollerChar->GetActorQuat(), true, MoveHit);

				const float VelIntoObject = FVector::DotProduct(MoveComp->Velocity, -AwayFromObject);
				if (VelIntoObject > 0.0f)
				{
					MoveComp->Velocity += AwayFromObject * VelIntoObject;
				}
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

	const float SweepRadius = FMath::Max(10.0f, RollingRadius * 0.8f);
	const FCollisionShape SphereShape = FCollisionShape::MakeSphere(SweepRadius);
	const float SweepLiftZ = FMath::Max(12.0f, RollingRadius * 0.35f);

	// 3. Trace downward at CandidateXY to inspect the floor surface
	auto SampleFloorBallZ = [&](float SampleX, float SampleY, FHitResult& OutGroundHit) -> bool
	{
		const FVector Start(SampleX, SampleY, CurrentLocation.Z + RollingRadius + MaxStepUpHeight + 30.0f);
		const FVector End(SampleX, SampleY, CurrentLocation.Z - RollingRadius - GroundTraceDistance - 100.0f);
		return World->LineTraceSingleByChannel(OutGroundHit, Start, End, ECC_WorldStatic, QueryParams);
	};

	FHitResult GroundHit;
	const bool bHasGround = SampleFloorBallZ(CandidateXY.X, CandidateXY.Y, GroundHit);

	// Compute smooth geometric bottom height on slopes so slope-to-flat transitions do not trigger false ledge drops or Z snaps
	const float EffectiveNormalZ = bHasGround ? FMath::Clamp(GroundHit.ImpactNormal.Z, 0.7f, 1.0f) : 1.0f;
	const float ExpectedContactOffset = RollingRadius / EffectiveNormalZ;
	const float EffectiveDropDistance = bHasGround ? ((CurrentLocation.Z - ExpectedContactOffset) - GroundHit.ImpactPoint.Z) : (MaxDropHeight + 100.0f);

	// If there is no floor or the floor drops beyond MaxDropHeight (pushed over a ledge):
	// Do not stop at the edge. Push the object forward into the open air and terminate rolling mode so it falls cleanly.
	if (!bHasGround || EffectiveDropDistance > MaxDropHeight)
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

	// Calculate target ball center height on walkable floor/slope with smooth interpolation to prevent seam jitter
	float TargetBallZ = CurrentLocation.Z;
	if (GroundHit.ImpactNormal.Z >= WalkableFloorZ)
	{
		const float CandidateBallZ = GroundHit.ImpactPoint.Z + ExpectedContactOffset;
		if (CandidateBallZ - CurrentLocation.Z <= MaxStepUpHeight)
		{
			TargetBallZ = FMath::FInterpTo(CurrentLocation.Z, CandidateBallZ, DeltaTime, 30.0f);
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
		if (IsTrueBlockingWall(WallSweepHit))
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
						QueryParams) || !IsTrueBlockingWall(SlideHit))
					{
						SafeStop += SlideDelta;
					}
				}

				DesiredLocation.X = SafeStop.X;
				DesiredLocation.Y = SafeStop.Y;

				// Re-sample floor Z at the wall-adjusted XY so slope height stays consistent with actual XY position
				FHitResult AdjustedGroundHit;
				if (SampleFloorBallZ(DesiredLocation.X, DesiredLocation.Y, AdjustedGroundHit) && AdjustedGroundHit.ImpactNormal.Z >= WalkableFloorZ)
				{
					const float AdjNormalZ = FMath::Clamp(AdjustedGroundHit.ImpactNormal.Z, 0.7f, 1.0f);
					const float AdjBallZ = AdjustedGroundHit.ImpactPoint.Z + (RollingRadius / AdjNormalZ);
					if (AdjBallZ - CurrentLocation.Z <= MaxStepUpHeight)
					{
						DesiredLocation.Z = FMath::FInterpTo(CurrentLocation.Z, AdjBallZ, DeltaTime, 30.0f);
					}
				}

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
	if (RollAudioComponent)
	{
		float MasterSFX = 1.0f;
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UGameSettingsSubsystem* Settings = GI->GetSubsystem<UGameSettingsSubsystem>())
			{
				MasterSFX = Settings->GetSFXVolume();
			}
		}

		const float Speed = (DeltaTime > 0.0f) ? (DistanceMoved / DeltaTime) : 0.0f;
		if (Speed > 15.0f && MasterSFX > 0.001f)
		{
			const float NormalizedSpeed = FMath::Clamp(Speed / FMath::Max(10.0f, RollMaxWalkSpeed), 0.0f, 1.0f);
			const float TargetVolume = FMath::Lerp(0.2f, 1.0f, NormalizedSpeed) * MasterSFX;
			const float TargetPitch = FMath::Lerp(0.85f, 1.15f, NormalizedSpeed);
			RollAudioComponent->SetVolumeMultiplier(FMath::FInterpTo(RollAudioComponent->VolumeMultiplier, TargetVolume, DeltaTime, 10.0f));
			RollAudioComponent->SetPitchMultiplier(FMath::FInterpTo(RollAudioComponent->PitchMultiplier, TargetPitch, DeltaTime, 10.0f));
			if (!RollAudioComponent->IsPlaying())
			{
				RollAudioComponent->Play();
			}
		}
		else
		{
			RollAudioComponent->SetVolumeMultiplier(FMath::FInterpTo(RollAudioComponent->VolumeMultiplier, 0.0f, DeltaTime, 12.0f));
		}
	}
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
	bStoppedAtHighWall = false;
	CommittedTiltDirection = 0;
	CurrentTiltRollSpeed = 0.0f;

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
	if (MagicGlowLight)
	{
		MagicGlowLight->SetVisibility(true);
	}
	UpdatePromptText();

	return true;
}

void ARollableObject::Drop(const FVector& DropLocation, const FRotator& DropRotation)
{
	AActor* FormerCarrier = CarrierActor.Get();

	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

	FVector FinalDropPos = DropLocation;
	const bool bNearTiltStartZone = bUseShipTiltRolling
		&& FMath::Abs(DropLocation.X - TiltRollStartLocation.X) <= 220.0f
		&& DropLocation.Y <= 0.0f;

	if (bNearTiltStartZone)
	{
		FinalDropPos.X = TiltRollStartLocation.X;
		FinalDropPos.Y = FMath::Clamp(DropLocation.Y, -280.0f, -155.0f);
	}

	if (UWorld* World = GetWorld())
	{
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(RollableDropFloorSnap), false, this);
		if (FormerCarrier)
		{
			QueryParams.AddIgnoredActor(FormerCarrier);
		}
		FHitResult FloorHit;
		if (World->LineTraceSingleByChannel(
			FloorHit,
			FinalDropPos + FVector(0.0f, 0.0f, RollingRadius + 80.0f),
			FinalDropPos - FVector(0.0f, 0.0f, RollingRadius + GroundTraceDistance),
			ECC_WorldStatic,
			QueryParams))
		{
			FinalDropPos.Z = FloorHit.ImpactPoint.Z + RollingRadius;
		}
	}

	SetActorLocationAndRotation(FinalDropPos, DropRotation, false, nullptr, ETeleportType::TeleportPhysics);
	LastLocation = FinalDropPos;

	bIsCarried = false;
	CarrierActor.Reset();
	if (MagicGlowLight)
	{
		MagicGlowLight->SetVisibility(false);
	}

	if (CollisionComponent)
	{
		CollisionComponent->SetCollisionResponseToChannel(ECC_Pawn, bUseShipTiltRolling ? ECR_Ignore : ECR_Block);
		CollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}

	if (bUseShipTiltRolling)
	{
		SetSimulatePhysicsState(false);
		if (CollisionComponent)
		{
			CollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			CollisionComponent->SetGenerateOverlapEvents(true);
		}

		if (bNearTiltStartZone)
		{
			bHasBeenDroppedForTiltRoll = true;
			bStoppedAtHighWall = false;
			CurrentTiltRollSpeed = 80.0f;
			CommittedTiltDirection = 0;
			if (AWindShipDirector* Director = Cast<AWindShipDirector>(UGameplayStatics::GetActorOfClass(this, AWindShipDirector::StaticClass())))
			{
				float RollDegrees = 0.0f;
				float PitchDegrees = 0.0f;
				Director->GetCurrentRollPitch(RollDegrees, PitchDegrees);
				CommittedTiltDirection = (RollDegrees >= 0.0f) ? 1 : -1;
			}
			SetActorTickEnabled(true);
		}
		else
		{
			bHasBeenDroppedForTiltRoll = false;
			bStoppedAtHighWall = false;
			CommittedTiltDirection = 0;
			CurrentTiltRollSpeed = 0.0f;
			SetActorTickEnabled(false);
		}
	}
	else
	{
		SetSimulatePhysicsState(true);
		if (CollisionComponent)
		{
			CollisionComponent->WakeRigidBody();
		}
	}

	UpdatePromptText();

	// Immediate slot check for gentle place-downs (disabled for ship-tilt rolling corks, which must roll into the slot)
	if (CollisionComponent && !bUseShipTiltRolling)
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

	// Ship-tilt rolling objects (Cork): release directly at TiltRollStartLocation and roll according to current ship tilt
	if (bUseShipTiltRolling)
	{
		if (bHasBeenDroppedForTiltRoll && !bStoppedAtHighWall)
		{
			return;
		}

		if (UWorld* World = GetWorld())
		{
			if (USuspicionSubsystem* Suspicion = World->GetSubsystem<USuspicionSubsystem>())
			{
				Suspicion->NotifyMinorMagicInstantAction(Interactor);
			}
		}

		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		bIsCarried = false;
		CarrierActor.Reset();
		if (MagicGlowLight)
		{
			MagicGlowLight->SetVisibility(false);
		}
		SetSimulatePhysicsState(false);

		FVector StartPos = TiltRollStartLocation;
		if (UWorld* World = GetWorld())
		{
			FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(CorkStartFloorSnap), false, this);
			FHitResult FloorHit;
			if (World->LineTraceSingleByChannel(
				FloorHit,
				StartPos + FVector(0.0f, 0.0f, RollingRadius + 60.0f),
				StartPos - FVector(0.0f, 0.0f, RollingRadius + GroundTraceDistance),
				ECC_WorldStatic,
				QueryParams))
			{
				StartPos.Z = FloorHit.ImpactPoint.Z + RollingRadius;
			}
		}

		SetActorLocationAndRotation(StartPos, FRotator(0.0f, GetActorRotation().Yaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
		LastLocation = StartPos;

		if (CollisionComponent)
		{
			CollisionComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			CollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			CollisionComponent->SetGenerateOverlapEvents(true);
		}

		bHasBeenDroppedForTiltRoll = true;
		bStoppedAtHighWall = false;
		CurrentTiltRollSpeed = 80.0f;

		CommittedTiltDirection = 0;
		if (AWindShipDirector* Director = Cast<AWindShipDirector>(UGameplayStatics::GetActorOfClass(this, AWindShipDirector::StaticClass())))
		{
			float RollDegrees = 0.0f;
			float PitchDegrees = 0.0f;
			Director->GetCurrentRollPitch(RollDegrees, PitchDegrees);
			CommittedTiltDirection = (RollDegrees >= 0.0f) ? 1 : -1;
		}

		SetActorTickEnabled(true);
		UpdatePromptText();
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

	if (bUseShipTiltRolling)
	{
		// Can interact when sitting in the crate OR when rolled back after a wrong-direction attempt
		return !bHasBeenDroppedForTiltRoll || bStoppedAtHighWall;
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
		// A light object can still be rolled by an NPC routine; it cannot be picked up from its roller.
		if (bIsRolling)
		{
			return false;
		}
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
	if (bUseShipTiltRolling)
	{
		return bStoppedAtHighWall
			? FText::FromString(TEXT("Try Rolling Cork Again"))
			: FText::FromString(TEXT("Release Cork"));
	}

	if (bHeavyRollMode)
	{
		return bIsRolling ? StopRollPromptText : RollPromptText;
	}
	return bIsCarried ? DropPromptText : PickUpPromptText;
}

float ARollableObject::GetHoldDistance(const AActor* Roller) const
{
	float CapsuleRadius = 42.0f;
	const ACharacter* RollerChar = Cast<ACharacter>(Roller);
	if (const UCapsuleComponent* Capsule = RollerChar ? RollerChar->GetCapsuleComponent() : nullptr)
	{
		CapsuleRadius = Capsule->GetScaledCapsuleRadius();
	}
	// Keep the hold point safely in front of the character capsule.
	return FMath::Max(ForwardHoldDistance, CapsuleRadius + RollingRadius + 15.0f);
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
		if (MagicGlowLight)
		{
			MagicGlowLight->SetVisibility(false);
		}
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

	// Rolling spins the mesh and SetSimulatePhysicsState keeps that spin when physics stops; undo it so the slot's facing applies.
	if (MeshComponent)
	{
		MeshComponent->SetRelativeRotation(InitialMeshRelativeRotation);
	}

	if (InteractableComponent)
	{
		InteractableComponent->SetPromptFocused(false);
		InteractableComponent->SetPromptVisible(false);
	}
}


