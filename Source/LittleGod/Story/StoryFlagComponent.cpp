#include "StoryFlagComponent.h"
#include "StoryStateSubsystem.h"
#include "Interaction/InteractableComponent.h"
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

	RefreshInteractable();

	bStateActive = Story->EvaluateCondition(StateCondition);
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
		Interactable->SetInteractable(Story->EvaluateCondition(InteractCondition));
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

	const bool bNewState = Story->EvaluateCondition(StateCondition);
	if (bNewState != bStateActive)
	{
		bStateActive = bNewState;
		OnStateChanged.Broadcast(bStateActive, false);
	}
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
