// Copyright Epic Games, Inc. All Rights Reserved.

#include "Chapter/ChapterSubsystem.h"
#include "Chapter/ChapterSettings.h"
#include "Checkpoint/CheckpointSubsystem.h"
#include "Story/StoryStateSubsystem.h"
#include "UI/FadeSubsystem.h"
#include "LittleGod.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

void UChapterSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	bTransitionInProgress = false;

	if (const UChapterSettings* Settings = GetDefault<UChapterSettings>())
	{
		ChapterLevelNames = Settings->ChapterLevelNames;
	}
}

void UChapterSubsystem::Deinitialize()
{
	bTransitionInProgress = false;
	Super::Deinitialize();
}

bool UChapterSubsystem::TransitionToNextChapter(bool bClearCheckpoints)
{
	const FName NextLevel = GetNextChapterLevelName();
	if (NextLevel.IsNone())
	{
		UE_LOG(
			LogLittleGod,
			Warning,
			TEXT("TransitionToNextChapter failed: no next chapter found (CurrentIndex: %d, Total: %d)."),
			GetCurrentChapterIndex(),
			ChapterLevelNames.Num()
		);
		return false;
	}

	return TransitionToLevel(NextLevel, bClearCheckpoints);
}

bool UChapterSubsystem::TransitionToLevel(FName LevelName, bool bClearCheckpoints)
{
	if (LevelName.IsNone())
	{
		UE_LOG(LogLittleGod, Warning, TEXT("TransitionToLevel failed: LevelName is None."));
		return false;
	}

	if (bTransitionInProgress)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("TransitionToLevel skipped: a transition is already in progress."));
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogLittleGod, Error, TEXT("TransitionToLevel failed: World is null."));
		return false;
	}

	bTransitionInProgress = true;

	if (bClearCheckpoints)
	{
		if (UGameInstance* GameInstance = GetGameInstance())
		{
			if (UCheckpointSubsystem* CheckpointSubsystem = GameInstance->GetSubsystem<UCheckpointSubsystem>())
			{
				CheckpointSubsystem->ClearAllCheckpoints();
			}
		}
	}

	UE_LOG(LogLittleGod, Log, TEXT("Transitioning to level '%s' (ClearCheckpoints: %s)."), *LevelName.ToString(), bClearCheckpoints ? TEXT("true") : TEXT("false"));

	OnChapterTransitionStarted.Broadcast(LevelName);

	UGameInstance* GameInstance = GetGameInstance();
	UFadeSubsystem* FadeSubsystem = GameInstance ? GameInstance->GetSubsystem<UFadeSubsystem>() : nullptr;
	if (FadeSubsystem)
	{
		FadeSubsystem->StartFadeOutWithAction(
			TransitionFadeDuration,
			[this, LevelName]()
			{
				bTransitionInProgress = false;
				if (UWorld* CurrentWorld = GetWorld())
				{
					UGameplayStatics::OpenLevel(CurrentWorld, LevelName);
				}
			}
		);
	}
	else
	{
		bTransitionInProgress = false;
		UGameplayStatics::OpenLevel(World, LevelName);
	}

	return true;
}

bool UChapterSubsystem::TransitionToChapterByIndex(int32 ChapterIndex, bool bClearCheckpoints)
{
	if (!ChapterLevelNames.IsValidIndex(ChapterIndex))
	{
		UE_LOG(
			LogLittleGod,
			Warning,
			TEXT("TransitionToChapterByIndex failed: index %d is out of bounds (Total: %d)."),
			ChapterIndex,
			ChapterLevelNames.Num()
		);
		return false;
	}

	return TransitionToLevel(ChapterLevelNames[ChapterIndex], bClearCheckpoints);
}

bool UChapterSubsystem::TransitionToTitle(bool bClearCheckpoints)
{
	const UChapterSettings* Settings = GetDefault<UChapterSettings>();
	if (!Settings || Settings->TitleLevelName.IsNone())
	{
		UE_LOG(LogLittleGod, Warning, TEXT("TransitionToTitle failed: TitleLevelName is not configured in UChapterSettings."));
		return false;
	}

	return TransitionToLevel(Settings->TitleLevelName, bClearCheckpoints);
}

FName UChapterSubsystem::GetClearedFlag(FName LevelName)
{
	return FName(*FString::Printf(TEXT("ChapterCleared_%s"), *LevelName.ToString()));
}

bool UChapterSubsystem::StartNewGame()
{
	const UChapterSettings* Settings = GetDefault<UChapterSettings>();
	if (Settings && !Settings->StoryLevelName.IsNone())
	{
		return TransitionToLevel(Settings->StoryLevelName, true);
	}

	return TransitionToChapterByIndex(0);
}

bool UChapterSubsystem::CompleteCurrentChapter()
{
	const int32 CurrentIndex = GetCurrentChapterIndex();
	if (CurrentIndex != INDEX_NONE)
	{
		if (UStoryStateSubsystem* Story = GetGameInstance()->GetSubsystem<UStoryStateSubsystem>())
		{
			Story->SetFlag(GetClearedFlag(ChapterLevelNames[CurrentIndex]), true);
		}
	}

	const UChapterSettings* Settings = GetDefault<UChapterSettings>();
	if (Settings && !Settings->StoryLevelName.IsNone())
	{
		return TransitionToLevel(Settings->StoryLevelName, true);
	}

	return HasNextChapter() && TransitionToNextChapter();
}

bool UChapterSubsystem::ContinueFromStoryLevel()
{
	const UStoryStateSubsystem* Story = GetGameInstance()->GetSubsystem<UStoryStateSubsystem>();
	for (const FName& LevelName : ChapterLevelNames)
	{
		if (!Story || !Story->HasFlag(GetClearedFlag(LevelName)))
		{
			return TransitionToLevel(LevelName, true);
		}
	}

	return TransitionToTitle(true);
}

void UChapterSubsystem::SetChapterLevelNames(const TArray<FName>& NewChapterLevelNames)
{
	ChapterLevelNames = NewChapterLevelNames;
}

int32 UChapterSubsystem::GetCurrentChapterIndex() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return INDEX_NONE;
	}

	const FString CurrentLevelName = UGameplayStatics::GetCurrentLevelName(World, true);
	if (CurrentLevelName.IsEmpty())
	{
		return INDEX_NONE;
	}

	const FName CurrentLevelFName(*CurrentLevelName);
	return ChapterLevelNames.IndexOfByKey(CurrentLevelFName);
}

bool UChapterSubsystem::HasNextChapter() const
{
	return !GetNextChapterLevelName().IsNone();
}

FName UChapterSubsystem::GetNextChapterLevelName() const
{
	const int32 CurrentIndex = GetCurrentChapterIndex();
	if (CurrentIndex == INDEX_NONE)
	{
		return NAME_None;
	}

	const int32 NextIndex = CurrentIndex + 1;
	return ChapterLevelNames.IsValidIndex(NextIndex) ? ChapterLevelNames[NextIndex] : NAME_None;
}

