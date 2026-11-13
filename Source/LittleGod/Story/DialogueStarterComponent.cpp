#include "DialogueStarterComponent.h"
#include "DialogueSubsystem.h"
#include "StoryStateSubsystem.h"
#include "StorySequenceSubsystem.h"
#include "Interaction/InteractableComponent.h"
#include "LittleGod.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"

UDialogueStarterComponent::UDialogueStarterComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UDialogueStarterComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	UInteractableComponent* Interactable = Owner ? Owner->FindComponentByClass<UInteractableComponent>() : nullptr;
	if (Interactable)
	{
		Interactable->OnInteracted.AddDynamic(this, &UDialogueStarterComponent::HandleInteracted);
		BoundInteractable = Interactable;
	}
	else if (AutoStartCondition.IsEmpty())
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: DialogueStarter needs an InteractableComponent on the same actor or an AutoStartCondition."), *GetNameSafe(Owner));
	}

	if (AutoStartCondition.IsEmpty())
	{
		return;
	}

	UWorld* World = GetWorld();
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	UStoryStateSubsystem* Story = GameInstance ? GameInstance->GetSubsystem<UStoryStateSubsystem>() : nullptr;
	if (!Story)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: StoryStateSubsystem not found; AutoStartCondition is ignored."), *GetNameSafe(Owner));
		return;
	}

	Story->OnFlagChanged.AddDynamic(this, &UDialogueStarterComponent::HandleFlagChanged);
	BoundStory = Story;
	if (UDialogueSubsystem* Dialogue = World->GetSubsystem<UDialogueSubsystem>())
	{
		Dialogue->OnDialogueEnded.AddDynamic(this, &UDialogueStarterComponent::HandleDialogueEnded);
		BoundDialogue = Dialogue;
	}
	if (UStorySequenceSubsystem* Sequences = World->GetSubsystem<UStorySequenceSubsystem>())
	{
		Sequences->OnSequenceEnded.AddDynamic(this, &UDialogueStarterComponent::HandleSequenceEnded);
		BoundSequences = Sequences;
	}

	bAutoConditionHeld = Story->EvaluateCondition(AutoStartCondition);
	if (bAutoConditionHeld)
	{
		bAutoStartPending = true;
		ScheduleTryAutoStart();
	}
}

void UDialogueStarterComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UInteractableComponent* Interactable = BoundInteractable.Get())
	{
		Interactable->OnInteracted.RemoveDynamic(this, &UDialogueStarterComponent::HandleInteracted);
	}
	BoundInteractable.Reset();

	if (UStoryStateSubsystem* Story = BoundStory.Get())
	{
		Story->OnFlagChanged.RemoveDynamic(this, &UDialogueStarterComponent::HandleFlagChanged);
	}
	if (UDialogueSubsystem* Dialogue = BoundDialogue.Get())
	{
		Dialogue->OnDialogueEnded.RemoveDynamic(this, &UDialogueStarterComponent::HandleDialogueEnded);
	}
	if (UStorySequenceSubsystem* Sequences = BoundSequences.Get())
	{
		Sequences->OnSequenceEnded.RemoveDynamic(this, &UDialogueStarterComponent::HandleSequenceEnded);
	}
	BoundStory.Reset();
	BoundDialogue.Reset();
	BoundSequences.Reset();

	bAutoStartPending = false;
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}

	Super::EndPlay(EndPlayReason);
}

void UDialogueStarterComponent::HandleInteracted(AActor* Interactor)
{
	StartMatchingDialogue();
}

void UDialogueStarterComponent::HandleFlagChanged(FName Flag, bool bNewValue)
{
	const UStoryStateSubsystem* Story = BoundStory.Get();
	if (!Story)
	{
		return;
	}

	const bool bHeld = Story->EvaluateCondition(AutoStartCondition);
	if (bHeld && !bAutoConditionHeld)
	{
		bAutoStartPending = true;
	}
	else if (!bHeld)
	{
		bAutoStartPending = false;
	}
	bAutoConditionHeld = bHeld;

	if (bAutoStartPending)
	{
		ScheduleTryAutoStart();
	}
}

void UDialogueStarterComponent::HandleDialogueEnded()
{
	if (bAutoStartPending)
	{
		ScheduleTryAutoStart();
	}
}

void UDialogueStarterComponent::HandleSequenceEnded()
{
	if (bAutoStartPending)
	{
		ScheduleTryAutoStart();
	}
}

void UDialogueStarterComponent::ScheduleTryAutoStart()
{
	// Next tick: another listener may queue a dialogue or sequence during the broadcast that got us here.
	UWorld* World = GetWorld();
	if (World && !World->GetTimerManager().TimerExists(AutoStartTimer))
	{
		AutoStartTimer = World->GetTimerManager().SetTimerForNextTick(this, &UDialogueStarterComponent::TryAutoStart);
	}
}

void UDialogueStarterComponent::TryAutoStart()
{
	if (!bAutoStartPending || UStorySequenceSubsystem::IsStoryTimeFrozen(GetWorld()))
	{
		return;
	}

	bAutoStartPending = false;
	StartMatchingDialogue();
}

bool UDialogueStarterComponent::StartMatchingDialogue()
{
	const AActor* Owner = GetOwner();
	if (!DialogueTable)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: DialogueStarter has no DialogueTable."), *GetNameSafe(Owner));
		return false;
	}

	UWorld* World = GetWorld();
	UDialogueSubsystem* Dialogue = World ? World->GetSubsystem<UDialogueSubsystem>() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	const UStoryStateSubsystem* Story = GameInstance ? GameInstance->GetSubsystem<UStoryStateSubsystem>() : nullptr;
	if (!Dialogue || !Story)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: DialogueSubsystem or StoryStateSubsystem not found."), *GetNameSafe(Owner));
		return false;
	}

	for (const FDialogueStartEntry& Entry : Entries)
	{
		if (Story->EvaluateCondition(Entry.Condition))
		{
			return Dialogue->StartDialogue(DialogueTable, Entry.StartRow);
		}
	}

	UE_LOG(LogLittleGod, Warning, TEXT("%s: no DialogueStarter entry matched the current story flags."), *GetNameSafe(Owner));
	return false;
}
