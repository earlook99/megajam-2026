// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/CarryableObject.h"
#include "Interaction/CarrySlot.h"
#include "Interaction/InteractableComponent.h"
#include "Interaction/InteractionComponent.h"
#include "Story/StoryStateSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Character.h"

ACarryableObject::ACarryableObject()
{
	PrimaryActorTick.bCanEverTick = false;

	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	SetRootComponent(MeshComponent);
	MeshComponent->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	MeshComponent->SetMobility(EComponentMobility::Movable);
	MeshComponent->SetGenerateOverlapEvents(true);
	// Placed carryables would otherwise cut a hole in the static navmesh, so AI could not path to them (e.g. lures).
	MeshComponent->SetCanEverAffectNavigation(false);

	InteractableComponent = CreateDefaultSubobject<UInteractableComponent>(TEXT("InteractableComponent"));
	InteractableComponent->SetupAttachment(MeshComponent);
	InteractableComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 50.0f));

	MagicGlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MagicGlowLight"));
	MagicGlowLight->SetupAttachment(MeshComponent);
	MagicGlowLight->SetRelativeLocation(FVector(0.0f, 0.0f, 25.0f));
	MagicGlowLight->SetIntensity(1400.0f);
	MagicGlowLight->SetAttenuationRadius(280.0f);
	MagicGlowLight->SetLightColor(FLinearColor(1.0f, 0.88f, 0.45f));
	MagicGlowLight->SetCastShadows(false);
	MagicGlowLight->SetVisibility(false);
}

void ACarryableObject::BeginPlay()
{
	Super::BeginPlay();

	if (MeshComponent)
	{
		SavedCollisionEnabled = MeshComponent->GetCollisionEnabled();
		bSavedSimulatePhysics = MeshComponent->IsSimulatingPhysics();
	}
}

void ACarryableObject::ApplyStoryEffect(const FString& EffectString) const
{
	if (EffectString.IsEmpty())
	{
		return;
	}

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* StorySubsystem = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			StorySubsystem->ApplyEffect(EffectString);
		}
	}
}

bool ACarryableObject::EvaluateStoryCondition(const FString& ConditionString) const
{
	if (ConditionString.IsEmpty())
	{
		return true;
	}

	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UStoryStateSubsystem* StorySubsystem = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			return StorySubsystem->EvaluateCondition(ConditionString);
		}
	}

	return true;
}

void ACarryableObject::OnInteract_Implementation(AActor* Interactor)
{
	if (!Interactor)
	{
		return;
	}

	if (UInteractionComponent* InteractionComp = Interactor->FindComponentByClass<UInteractionComponent>())
	{
		InteractionComp->PickUpObject(this);
	}
}

bool ACarryableObject::CanInteract_Implementation(AActor* Interactor) const
{
	return CanBePickedUpBy(Interactor);
}

FText ACarryableObject::GetInteractPromptText_Implementation() const
{
	if (InteractableComponent)
	{
		return InteractableComponent->GetPromptText();
	}
	return NSLOCTEXT("Interaction", "PickUpPrompt", "Pick Up");
}

bool ACarryableObject::CanBePickedUpBy(AActor* Interactor) const
{
	if (bIsCarried || !Interactor)
	{
		return false;
	}

	if (const UInteractionComponent* InteractionComp = Interactor->FindComponentByClass<UInteractionComponent>())
	{
		if (InteractionComp->IsCarrying())
		{
			return false;
		}
	}

	if (!EvaluateStoryCondition(PickupCondition))
	{
		return false;
	}

	if (CurrentSlot.IsValid())
	{
		if (!bCanPickUpAfterPlaced || !CurrentSlot->CanRemoveItem())
		{
			return false;
		}
	}

	return true;
}

bool ACarryableObject::PickUp(AActor* Carrier)
{
	if (!CanBePickedUpBy(Carrier))
	{
		return false;
	}

	if (CurrentSlot.IsValid())
	{
		ACarrySlot* PreviousSlot = CurrentSlot.Get();
		CurrentSlot.Reset();
		PreviousSlot->NotifyItemRemoved(this, Carrier);
	}

	if (MeshComponent)
	{
		// Only overwrite saved state if not already modified by a slot
		if (MeshComponent->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
		{
			SavedCollisionEnabled = MeshComponent->GetCollisionEnabled();
		}
		MeshComponent->SetSimulatePhysics(false);
		MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	USceneComponent* AttachTarget = Carrier->GetRootComponent();
	FName SocketToUse = NAME_None;

	if (!AttachSocketName.IsNone())
	{
		if (const ACharacter* CarrierCharacter = Cast<ACharacter>(Carrier))
		{
			if (USkeletalMeshComponent* CharMesh = CarrierCharacter->GetMesh())
			{
				if (CharMesh->DoesSocketExist(AttachSocketName))
				{
					AttachTarget = CharMesh;
					SocketToUse = AttachSocketName;
				}
			}
		}
		else if (USkeletalMeshComponent* SkelMesh = Carrier->FindComponentByClass<USkeletalMeshComponent>())
		{
			if (SkelMesh->DoesSocketExist(AttachSocketName))
			{
				AttachTarget = SkelMesh;
				SocketToUse = AttachSocketName;
			}
		}
	}

	if (AttachTarget)
	{
		AttachToComponent(AttachTarget, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SocketToUse);
		SetActorRelativeLocation(SocketToUse.IsNone() ? HoldOffset : SocketHoldOffset);
		SetActorRelativeRotation(HoldRotation);
	}

	bIsCarried = true;
	CarrierActor = Carrier;

	if (MagicGlowLight)
	{
		MagicGlowLight->SetVisibility(true);
	}

	if (InteractableComponent)
	{
		InteractableComponent->SetPromptFocused(false);
		InteractableComponent->SetPromptVisible(false);
	}

	ApplyStoryEffect(OnPickedUpEffect);
	ReceiveOnPickedUp(Carrier);
	OnPickedUp.Broadcast(this, Carrier);

	return true;
}

void ACarryableObject::DropAtLocation(const FVector& DropLocation, const FRotator& DropRotation)
{
	AActor* FormerCarrier = CarrierActor.Get();

	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	SetActorLocationAndRotation(DropLocation, DropRotation, false, nullptr, ETeleportType::TeleportPhysics);

	bIsCarried = false;
	CarrierActor.Reset();
	CurrentSlot.Reset();

	if (MagicGlowLight)
	{
		MagicGlowLight->SetVisibility(false);
	}

	if (MeshComponent)
	{
		const bool bSimulate = bSimulatePhysicsWhenDropped || bSavedSimulatePhysics;

		MeshComponent->SetMobility(EComponentMobility::Movable);
		MeshComponent->SetCollisionProfileName(bSimulate ? UCollisionProfile::PhysicsActor_ProfileName : UCollisionProfile::BlockAllDynamic_ProfileName);
		MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		MeshComponent->SetGenerateOverlapEvents(true);
		MeshComponent->SetSimulatePhysics(bSimulate);
		MeshComponent->SetEnableGravity(bSimulate);

		if (bSimulate)
		{
			MeshComponent->WakeRigidBody();
		}
	}

	ApplyStoryEffect(OnDroppedEffect);
	ReceiveOnDropped(FormerCarrier);
	OnDropped.Broadcast(this, FormerCarrier);

	// Immediate slot check for gentle place-downs (dropping directly into/above a slot)
	if (MeshComponent)
	{
		TArray<AActor*> OverlappingSlots;
		GetOverlappingActors(OverlappingSlots, ACarrySlot::StaticClass());
		for (AActor* SlotActor : OverlappingSlots)
		{
			if (ACarrySlot* Slot = Cast<ACarrySlot>(SlotActor))
			{
				if (Slot->CanAcceptObject(this))
				{
					Slot->PlaceObject(this, FormerCarrier, true);
					break;
				}
			}
		}
	}
}

void ACarryableObject::NotifyPlacedInSlot(ACarrySlot* Slot, AActor* Placer)
{
	if (!Slot)
	{
		return;
	}

	bIsCarried = false;
	CarrierActor.Reset();
	CurrentSlot = Slot;

	if (MagicGlowLight)
	{
		MagicGlowLight->SetVisibility(false);
	}

	if (USceneComponent* TargetSnapPoint = Slot->GetSnapPoint())
	{
		AttachToComponent(TargetSnapPoint, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	}

	if (MeshComponent)
	{
		// Disable physics simulation so it stays locked to the slot, but keep query collision
		// enabled so UInteractionComponent::UpdateNearbyInteractables can detect it if it can be picked up again.
		MeshComponent->SetSimulatePhysics(false);
		MeshComponent->SetPhysicsLinearVelocity(FVector::ZeroVector);
		MeshComponent->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
		const ECollisionEnabled::Type SlotCollision =
			(SavedCollisionEnabled != ECollisionEnabled::NoCollision)
				? SavedCollisionEnabled
				: ECollisionEnabled::QueryOnly;
		MeshComponent->SetCollisionEnabled(SlotCollision);
	}

	if (InteractableComponent && (!bCanPickUpAfterPlaced || !Slot->CanRemoveItem()))
	{
		InteractableComponent->SetPromptFocused(false);
		InteractableComponent->SetPromptVisible(false);
	}

	ReceiveOnPlacedInSlot(Slot, Placer);
	OnPlacedInSlot.Broadcast(this, Slot);
}

