#include "Story/StoryInterludeDirector.h"
#include "Chapter/ChapterSubsystem.h"
#include "Story/StorySequenceSubsystem.h"
#include "LittleGod.h"
#include "Components/SceneComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace
{
	constexpr float CheckIntervalSeconds = 0.25f;
}

AStoryInterludeDirector::AStoryInterludeDirector()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AStoryInterludeDirector::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	const UGameInstance* GameInstance = GetGameInstance();
	if (!World || !World->GetSubsystem<UStorySequenceSubsystem>() || !GameInstance || !GameInstance->GetSubsystem<UChapterSubsystem>())
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: story sequence or chapter subsystem is missing; the story level will not continue."), *GetName());
		return;
	}

	StartTime = World->GetTimeSeconds();
	World->GetTimerManager().SetTimer(CheckTimer, this, &AStoryInterludeDirector::CheckFinished, CheckIntervalSeconds, true);
}

void AStoryInterludeDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CheckTimer);
	}

	Super::EndPlay(EndPlayReason);
}

void AStoryInterludeDirector::CheckFinished()
{
	UWorld* World = GetWorld();
	if (!World || World->GetTimeSeconds() - StartTime < MinSecondsBeforeContinue)
	{
		return;
	}

	const UStorySequenceSubsystem* Sequences = World->GetSubsystem<UStorySequenceSubsystem>();
	if (!Sequences || Sequences->HasPendingSequences())
	{
		return;
	}

	World->GetTimerManager().ClearTimer(CheckTimer);

	const UGameInstance* GameInstance = GetGameInstance();
	if (UChapterSubsystem* Chapter = GameInstance ? GameInstance->GetSubsystem<UChapterSubsystem>() : nullptr)
	{
		if (!Chapter->ContinueFromStoryLevel())
		{
			UE_LOG(LogLittleGod, Warning, TEXT("%s: ContinueFromStoryLevel failed (a transition is already in progress, or the level could not be resolved)."), *GetName());
		}
	}
}
