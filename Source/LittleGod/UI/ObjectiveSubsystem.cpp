// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/ObjectiveSubsystem.h"
#include "UI/ObjectiveWidget.h"
#include "UI/GameSettingsSubsystem.h"
#include "Story/DialogueStarterComponent.h"
#include "Story/StoryStateSubsystem.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

bool UObjectiveSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UObjectiveSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	SetupChapterDefaults();

	if (UStoryStateSubsystem* Story = GetStorySubsystem())
	{
		Story->OnFlagChanged.AddDynamic(this, &UObjectiveSubsystem::HandleFlagChanged);
		BoundStory = Story;
	}

	GatherAndSetupClueCharacters();

	// Check if already uncovered (e.g. from restored checkpoint flags)
	CheckClueCompletion();
}

void UObjectiveSubsystem::Deinitialize()
{
	if (UStoryStateSubsystem* Story = BoundStory.Get())
	{
		Story->OnFlagChanged.RemoveDynamic(this, &UObjectiveSubsystem::HandleFlagChanged);
	}
	BoundStory.Reset();

	if (ActiveObjectiveWidget)
	{
		ActiveObjectiveWidget->RemoveFromParent();
		ActiveObjectiveWidget = nullptr;
	}

	RegisteredClueComponents.Reset();
	Super::Deinitialize();
}

UStoryStateSubsystem* UObjectiveSubsystem::GetStorySubsystem() const
{
	const UWorld* World = GetWorld();
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UStoryStateSubsystem>() : nullptr;
}

void UObjectiveSubsystem::SetupChapterDefaults()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FString MapName = World->GetMapName();
	MapName.RemoveFromStart(World->StreamingLevelsPrefix);

	if (MapName.Contains(TEXT("Sun")))
	{
		ObjectiveDescription = NSLOCTEXT("Objective", "SunObjective", "Send the three children home");
		ProgressFlags = { FName(TEXT("Sun_KidAHome")), FName(TEXT("Sun_KidBHome")), FName(TEXT("Sun_KidCHome")) };
	}
	else if (MapName.Contains(TEXT("Wind")))
	{
		ObjectiveDescription = NSLOCTEXT("Objective", "WindObjective", "Prepare the ship to sail home");
		ProgressFlags = { FName(TEXT("Wind_SailLowered")), FName(TEXT("Wind_CompassLit")), FName(TEXT("Wind_LeakPlugged")) };
	}
	else if (MapName.Contains(TEXT("Snow")))
	{
		ObjectiveDescription = NSLOCTEXT("Objective", "SnowObjective", "Assemble the snowman with the children");
		ProgressFlags = { FName(TEXT("Snow_BodyPlaced")), FName(TEXT("Snow_HeadPlaced")), FName(TEXT("Snow_HatPlaced")), FName(TEXT("Snow_NosePlaced")) };
	}
}

void UObjectiveSubsystem::GatherAndSetupClueCharacters()
{
	RegisteredClueComponents.Reset();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	TArray<AActor*> AllActors;
	UGameplayStatics::GetAllActorsOfClass(World, AActor::StaticClass(), AllActors);

	TArray<UDialogueStarterComponent*> AllDialogueStarters;
	TArray<UDialogueStarterComponent*> ExplicitClues;

	for (AActor* Actor : AllActors)
	{
		if (!Actor)
		{
			continue;
		}

		TArray<UDialogueStarterComponent*> Components;
		Actor->GetComponents<UDialogueStarterComponent>(Components);
		for (UDialogueStarterComponent* Comp : Components)
		{
			if (Comp && Comp->DialogueTable)
			{
				AllDialogueStarters.Add(Comp);
				if (Comp->bClueNPC)
				{
					ExplicitClues.Add(Comp);
				}
			}
		}
	}

	if (ExplicitClues.Num() > 0)
	{
		for (UDialogueStarterComponent* ClueComp : ExplicitClues)
		{
			RegisteredClueComponents.Add(ClueComp);
		}
	}
	else if (AllDialogueStarters.Num() > 0)
	{
		// Fallback: provisionally turn on clue status for 2-3 NPCs per chapter until designer assigns final list
		const int32 NumToPick = FMath::Clamp(AllDialogueStarters.Num(), 1, 3);
		for (int32 i = 0; i < NumToPick; ++i)
		{
			UDialogueStarterComponent* Picked = AllDialogueStarters[i];
			Picked->bClueNPC = true;
			Picked->UpdateBubbleVisibility();
			RegisteredClueComponents.Add(Picked);
		}
	}
}

void UObjectiveSubsystem::SetChapterObjective(const FText& InDescription, const TArray<FName>& InProgressFlags)
{
	ObjectiveDescription = InDescription;
	ProgressFlags = InProgressFlags;

	if (bObjectiveDiscovered)
	{
		RefreshProgressUI();
	}
}

int32 UObjectiveSubsystem::GetCurrentProgress() const
{
	const UStoryStateSubsystem* Story = GetStorySubsystem();
	if (!Story)
	{
		return 0;
	}

	int32 Completed = 0;
	for (const FName& Flag : ProgressFlags)
	{
		if (Story->HasFlag(Flag))
		{
			++Completed;
		}
	}
	return Completed;
}

void UObjectiveSubsystem::CheckClueCompletion()
{
	if (bObjectiveDiscovered)
	{
		RefreshProgressUI();
		return;
	}

	if (const UStoryStateSubsystem* Story = GetStorySubsystem())
	{
		if (Story->HasFlag(FName(TEXT("Objective_Discovered"))))
		{
			DiscoverObjective(false);
			return;
		}
	}

	if (RegisteredClueComponents.Num() == 0)
	{
		return;
	}

	// Discover chapter objective as soon as ANY clue character's dialogue is heard
	for (const TWeakObjectPtr<UDialogueStarterComponent>& WeakComp : RegisteredClueComponents)
	{
		const UDialogueStarterComponent* Comp = WeakComp.Get();
		if (Comp && Comp->HasReadClueDialogue())
		{
			DiscoverObjective(true);
			return;
		}
	}
}

void UObjectiveSubsystem::DiscoverObjective(bool bPlaySound)
{
	if (bObjectiveDiscovered)
	{
		return;
	}

	bObjectiveDiscovered = true;

	if (UStoryStateSubsystem* Story = GetStorySubsystem())
	{
		Story->SetFlag(FName(TEXT("Objective_Discovered")), true);
	}

	if (bPlaySound)
	{
		const UWorld* World = GetWorld();
		const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
		if (UGameSettingsSubsystem* SettingsSubsystem = GI ? GI->GetSubsystem<UGameSettingsSubsystem>() : nullptr)
		{
			SettingsSubsystem->PlayObjectiveCompleteSound();
		}
	}

	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (PC && !ActiveObjectiveWidget)
	{
		ActiveObjectiveWidget = CreateWidget<UObjectiveWidget>(PC, UObjectiveWidget::StaticClass());
		if (ActiveObjectiveWidget)
		{
			ActiveObjectiveWidget->AddToViewport(5);
		}
	}

	RefreshProgressUI();
	OnObjectiveDiscovered.Broadcast(ObjectiveDescription);
}

void UObjectiveSubsystem::RefreshProgressUI()
{
	const int32 Current = GetCurrentProgress();
	const int32 Total = GetTotalProgress();

	if (ActiveObjectiveWidget)
	{
		ActiveObjectiveWidget->SetObjective(ObjectiveDescription, Current, Total);
	}

	OnProgressChanged.Broadcast(Current, Total);
}

void UObjectiveSubsystem::HandleFlagChanged(FName Flag, bool bNewValue)
{
	if (!bObjectiveDiscovered)
	{
		CheckClueCompletion();
	}
	else
	{
		RefreshProgressUI();
	}
}

