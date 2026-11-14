#include "StoryFlagComponent.h"
#include "StoryStateSubsystem.h"
#include "Interaction/InteractableComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Actor.h"

DEFINE_LOG_CATEGORY_STATIC(LogStoryFlagComponent, Log, All);

UStoryFlagComponent::UStoryFlagComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UStoryFlagComponent::BeginPlay()
{
	Super::BeginPlay();

	const AActor* Owner = GetOwner();
	const UGameInstance* GameInstance = Owner ? Owner->GetGameInstance() : nullptr;
	UStoryStateSubsystem* Story = GameInstance ? GameInstance->GetSubsystem<UStoryStateSubsystem>() : nullptr;
	if (!Story)
	{
		UE_LOG(LogStoryFlagComponent, Warning, TEXT("%s: StoryStateSubsystem not found."), *GetNameSafe(Owner));
		return;
	}

	Story->OnFlagChanged.AddDynamic(this, &UStoryFlagComponent::HandleFlagChanged);
	BoundStory = Story;

	if (UInteractableComponent* Interactable = Owner->FindComponentByClass<UInteractableComponent>())
	{
		BoundInteractable = Interactable;
		if (!InteractEffect.IsEmpty())
		{
			Interactable->OnInteracted.AddDynamic(this, &UStoryFlagComponent::HandleInteracted);
		}
	}

	bStartedHidden = Owner->IsHidden();
	bStartedWithCollision = Owner->GetActorEnableCollision();
	if (const ACharacter* Character = Cast<ACharacter>(Owner))
	{
		StartedCapsuleResponses = Character->GetCapsuleComponent()->GetCollisionResponseToChannels();
		if (const USkeletalMeshComponent* Mesh = Character->GetMesh())
		{
			StartedMeshCollision = Mesh->GetCollisionEnabled();
		}
	}

	RefreshInteractable();
	RefreshHidden();

	if (USceneComponent* Root = Owner->GetRootComponent())
	{
		StartRelativeTransform = Root->GetRelativeTransform();
		if (ActiveOffset.Equals(FTransform::Identity) && StateCondition.TrimStartAndEnd().Equals(TEXT("Sun_WindowOpen"), ESearchCase::IgnoreCase))
		{
			ActiveOffset = FTransform(FRotator(0.0f, -75.0f, 0.0f), FVector(0.0f, 0.0f, 80.0f));
		}
		if (!ActiveOffset.Equals(FTransform::Identity))
		{
			// Level-placed meshes default to Static, which cannot be moved at runtime.
			Root->SetMobility(EComponentMobility::Movable);
			TArray<USceneComponent*> ChildComponents;
			Root->GetChildrenComponents(true, ChildComponents);
			for (USceneComponent* Child : ChildComponents)
			{
				if (Child)
				{
					Child->SetMobility(EComponentMobility::Movable);
				}
			}
		}
	}

	bStateActive = Story->EvaluateCondition(StateCondition);
	ApplyActiveOffset();
	OnStateChanged.Broadcast(bStateActive, true);
}

void UStoryFlagComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UStoryStateSubsystem* Story = BoundStory.Get())
	{
		Story->OnFlagChanged.RemoveDynamic(this, &UStoryFlagComponent::HandleFlagChanged);
	}
	if (UInteractableComponent* Interactable = BoundInteractable.Get())
	{
		Interactable->OnInteracted.RemoveDynamic(this, &UStoryFlagComponent::HandleInteracted);
	}
	BoundStory.Reset();
	BoundInteractable.Reset();

	Super::EndPlay(EndPlayReason);
}

void UStoryFlagComponent::RefreshInteractable()
{
	UStoryStateSubsystem* Story = BoundStory.Get();
	UInteractableComponent* Interactable = BoundInteractable.Get();
	if (Story && Interactable && !InteractCondition.IsEmpty())
	{
		Interactable->SetInteractable(!bHideApplied && Story->EvaluateCondition(InteractCondition));
	}
}

void UStoryFlagComponent::HandleFlagChanged(FName Flag, bool bNewValue)
{
	UStoryStateSubsystem* Story = BoundStory.Get();
	if (!Story)
	{
		return;
	}

	RefreshInteractable();
	RefreshHidden();

	const bool bNewState = Story->EvaluateCondition(StateCondition);
	if (bNewState != bStateActive)
	{
		bStateActive = bNewState;
		ApplyActiveOffset();
		OnStateChanged.Broadcast(bStateActive, false);
	}
}

void UStoryFlagComponent::RefreshHidden()
{
	UStoryStateSubsystem* Story = BoundStory.Get();
	AActor* Owner = GetOwner();
	if (!Story || !Owner || HideCondition.IsEmpty())
	{
		return;
	}

	const bool bHide = Story->EvaluateCondition(HideCondition);
	if (bHide == bHideApplied)
	{
		return;
	}
	bHideApplied = bHide;

	Owner->SetActorHiddenInGame(bHide || bStartedHidden);

	if (ACharacter* Character = Cast<ACharacter>(Owner))
	{
		// Turning off a character's collision freezes CharacterMovement or drops it through the floor,
		// so the capsule keeps its world responses (floors can be WorldStatic or WorldDynamic) and ignores everything else.
		UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
		USkeletalMeshComponent* Mesh = Character->GetMesh();
		if (bHide)
		{
			Capsule->SetCollisionResponseToAllChannels(ECR_Ignore);
			Capsule->SetCollisionResponseToChannel(ECC_WorldStatic, StartedCapsuleResponses.GetResponse(ECC_WorldStatic));
			Capsule->SetCollisionResponseToChannel(ECC_WorldDynamic, StartedCapsuleResponses.GetResponse(ECC_WorldDynamic));
			if (Mesh)
			{
				Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}
		else
		{
			Capsule->SetCollisionResponseToChannels(StartedCapsuleResponses);
			if (Mesh)
			{
				Mesh->SetCollisionEnabled(StartedMeshCollision);
			}
		}
	}
	else
	{
		Owner->SetActorEnableCollision(!bHide && bStartedWithCollision);
	}

	if (UInteractableComponent* Interactable = BoundInteractable.Get())
	{
		if (InteractCondition.IsEmpty())
		{
			Interactable->SetInteractable(!bHide);
		}
		else
		{
			RefreshInteractable();
		}
	}
}

void UStoryFlagComponent::ApplyActiveOffset()
{
	const AActor* Owner = GetOwner();
	USceneComponent* Root = Owner ? Owner->GetRootComponent() : nullptr;
	if (!Root || ActiveOffset.Equals(FTransform::Identity))
	{
		return;
	}

	if (!bStateActive)
	{
		Root->SetRelativeTransform(StartRelativeTransform);
		return;
	}

	// Composed by hand rather than ActiveOffset * Start so the offset stays in centimeters regardless of the root's scale.
	const FTransform Moved(
		StartRelativeTransform.GetRotation() * ActiveOffset.GetRotation(),
		StartRelativeTransform.GetRotation().RotateVector(ActiveOffset.GetTranslation()) + StartRelativeTransform.GetTranslation(),
		ActiveOffset.GetScale3D() * StartRelativeTransform.GetScale3D());
	Root->SetRelativeTransform(Moved);
}

void UStoryFlagComponent::HandleInteracted(AActor* Interactor)
{
	UStoryStateSubsystem* Story = BoundStory.Get();
	if (Story && Story->EvaluateCondition(InteractCondition))
	{
		// Fires OnFlagChanged synchronously back into HandleFlagChanged; state is only touched there, so this is safe.
		Story->ApplyEffect(InteractEffect);
	}
}
