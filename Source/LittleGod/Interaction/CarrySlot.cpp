// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/CarrySlot.h"
#include "Interaction/CarryableObject.h"
#include "Interaction/InteractableComponent.h"
#include "Interaction/InteractionComponent.h"
#include "Story/StoryStateSubsystem.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/GameInstance.h"

ACarrySlot::ACarrySlot()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	DetectionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("DetectionSphere"));
	DetectionSphere->SetupAttachment(SceneRoot);
	DetectionSphere->InitSphereRadius(40.0f);
	DetectionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	DetectionSphere->SetCollisionObjectType(ECC_WorldDynamic);
	DetectionSphere->SetCollisionResponseToAllChannels(ECR_Overlap);
	DetectionSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	DetectionSphere->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	DetectionSphere->SetGenerateOverlapEvents(false);

	SnapPoint = CreateDefaultSubobject<USceneComponent>(TEXT("SnapPoint"));
	SnapPoint->SetupAttachment(SceneRoot);

	InteractableComponent = CreateDefaultSubobject<UInteractableComponent>(TEXT("InteractableComponent"));
	InteractableComponent->SetupAttachment(SceneRoot);
	InteractableComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 50.0f));
}

void ACarrySlot::BeginPlay()
{
	Super::BeginPlay();

	if (InitialPlacedObject && !PlacedObject.IsValid())
	{
		PlaceObject(InitialPlacedObject, nullptr, false);
	}
}

void ACarrySlot::ApplyStoryEffect(const FString& EffectString) const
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

bool ACarrySlot::EvaluateStoryCondition(const FString& ConditionString) const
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

void ACarrySlot::OnInteract_Implementation(AActor* Interactor)
{
	if (!Interactor)
	{
		return;
	}

	if (UInteractionComponent* InteractionComp = Interactor->FindComponentByClass<UInteractionComponent>())
	{
		InteractionComp->PlaceCarriedObjectInSlot(this);
	}
}

bool ACarrySlot::CanInteract_Implementation(AActor* Interactor) const
{
	if (!Interactor || IsOccupied())
	{
		return false;
	}

	const UInteractionComponent* InteractionComp = Interactor->FindComponentByClass<UInteractionComponent>();
	if (!InteractionComp || !InteractionComp->IsCarrying())
	{
		return false;
	}

	return CanAcceptObject(InteractionComp->GetCarriedObject());
}

FText ACarrySlot::GetInteractPromptText_Implementation() const
{
	if (InteractableComponent)
	{
		return InteractableComponent->GetPromptText();
	}
	return NSLOCTEXT("Interaction", "PlacePrompt", "Place");
}

bool ACarrySlot::CanAcceptObject(const ACarryableObject* Object) const
{
	if (!Object || IsOccupied())
	{
		return false;
	}

	if (PrerequisiteLowerSlot && !PrerequisiteLowerSlot->IsOccupied())
	{
		return false;
	}

	if (!RequiredItemTag.IsNone() && Object->GetItemTag() != RequiredItemTag)
	{
		return false;
	}

	if (!EvaluateStoryCondition(PlaceCondition))
	{
		return false;
	}

	return true;
}

bool ACarrySlot::CanRemoveItem() const
{
	if (!bAllowRemovingPlacedItem || !PlacedObject.IsValid())
	{
		return false;
	}

	if (DependentUpperSlot && DependentUpperSlot->IsOccupied())
	{
		return false;
	}

	return true;
}

bool ACarrySlot::PlaceObject(ACarryableObject* Object, AActor* Placer, bool bApplyStoryEffect)
{
	if (!CanAcceptObject(Object))
	{
		return false;
	}

	PlacedObject = Object;
	Object->NotifyPlacedInSlot(this, Placer);

	if (InteractableComponent)
	{
		InteractableComponent->SetPromptFocused(false);
		InteractableComponent->SetPromptVisible(false);
	}

	if (bApplyStoryEffect)
	{
		ApplyStoryEffect(OnPlacedEffect);
	}

	ReceiveOnItemPlaced(Object, Placer);
	OnItemPlaced.Broadcast(this, Object, Placer);

	return true;
}

void ACarrySlot::NotifyItemRemoved(ACarryableObject* Object, AActor* Remover)
{
	if (PlacedObject.Get() != Object)
	{
		return;
	}

	PlacedObject.Reset();

	ApplyStoryEffect(OnRemovedEffect);
	ReceiveOnItemRemoved(Object, Remover);
	OnItemRemoved.Broadcast(this, Object, Remover);
}

