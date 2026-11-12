#include "RoutineSubsystem.h"
#include "RoutineComponent.h"
#include "RoutineTypes.h"
#include "DialogueSubsystem.h"
#include "StoryStateSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

bool URoutineSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void URoutineSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	UGameInstance* GameInstance = InWorld.GetGameInstance();
	if (UStoryStateSubsystem* Story = GameInstance ? GameInstance->GetSubsystem<UStoryStateSubsystem>() : nullptr)
	{
		Story->OnFlagChanged.AddDynamic(this, &URoutineSubsystem::HandleFlagChanged);
		BoundStory = Story;
	}

	ClockTime = 0.0;
	bWorldBegunPlay = true;
}

void URoutineSubsystem::Deinitialize()
{
	if (UStoryStateSubsystem* Story = BoundStory.Get())
	{
		Story->OnFlagChanged.RemoveDynamic(this, &URoutineSubsystem::HandleFlagChanged);
	}
	BoundStory.Reset();
	Components.Reset();
	bWorldBegunPlay = false;
	Super::Deinitialize();
}

bool URoutineSubsystem::IsTickable() const
{
	const UWorld* World = GetWorld();
	return bWorldBegunPlay && World && World->IsGameWorld();
}

TStatId URoutineSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(URoutineSubsystem, STATGROUP_Tickables);
}

void URoutineSubsystem::RegisterComponent(URoutineComponent* Component)
{
	if (!Component)
	{
		return;
	}
	Components.AddUnique(Component);
	if (bFrozen)
	{
		Component->SetFrozen(true);
	}
}

void URoutineSubsystem::UnregisterComponent(URoutineComponent* Component)
{
	// Null the slot instead of removing it: this can run inside the index loops below, and removal would shift elements under them.
	for (TWeakObjectPtr<URoutineComponent>& Weak : Components)
	{
		if (Weak.Get() == Component)
		{
			Weak.Reset();
		}
	}
}

void URoutineSubsystem::HandleFlagChanged(FName Flag, bool bNewValue)
{
	for (const TWeakObjectPtr<URoutineComponent>& Weak : Components)
	{
		if (URoutineComponent* Component = Weak.Get())
		{
			Component->MarkReselectRoutine();
		}
	}
}

void URoutineSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	Components.RemoveAll([](const TWeakObjectPtr<URoutineComponent>& Weak) { return !Weak.IsValid(); });

	const UDialogueSubsystem* Dialogue = GetWorld() ? GetWorld()->GetSubsystem<UDialogueSubsystem>() : nullptr;
	const bool bShouldFreeze = Dialogue && Dialogue->IsDialogueActive();
	if (bShouldFreeze != bFrozen)
	{
		bFrozen = bShouldFreeze;
		// Index loop, see below. SetFrozen(false) -> ResumeMove can finish the move synchronously.
		for (int32 Index = 0; Index < Components.Num(); ++Index)
		{
			if (URoutineComponent* Component = Components[Index].Get())
			{
				Component->SetFrozen(bFrozen);
			}
		}
	}

	if (bFrozen)
	{
		return;
	}

	ClockTime += DeltaTime;

	// Index loop: UpdateRoutine and SetFrozen reach synchronous callbacks (ReceiveMoveCompleted via OnPathFinished,
	// OnMontageStarted from Montage_Play) that may spawn or destroy NPCs, including the one being updated. Registration may grow the array;
	// unregistration only nulls slots, so indices stay valid and compaction waits for the start of the next Tick.
	for (int32 Index = 0; Index < Components.Num(); ++Index)
	{
		if (URoutineComponent* Component = Components[Index].Get())
		{
			Component->UpdateRoutine(ClockTime, DeltaTime);
		}
	}
}
