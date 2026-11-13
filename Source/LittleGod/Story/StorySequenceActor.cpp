#include "Story/StorySequenceActor.h"
#include "Story/StorySequenceSubsystem.h"
#include "Story/StoryFlagComponent.h"
#include "Story/StoryStateSubsystem.h"
#include "LittleGod.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace
{
	UStoryStateSubsystem* GetStory(const AActor* Actor)
	{
		const UGameInstance* GameInstance = Actor->GetGameInstance();
		return GameInstance ? GameInstance->GetSubsystem<UStoryStateSubsystem>() : nullptr;
	}
}

AStorySequenceActor::AStorySequenceActor()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	StoryFlag = CreateDefaultSubobject<UStoryFlagComponent>(TEXT("StoryFlag"));
}

void AStorySequenceActor::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// Bound before BeginPlay so the component's initial (bInstant) broadcast is not missed.
	StoryFlag->OnStateChanged.AddDynamic(this, &AStorySequenceActor::HandleStateChanged);
}

void AStorySequenceActor::BeginPlay()
{
	Super::BeginPlay();

	if (PlayedFlag.IsNone())
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: PlayedFlag is not set; the sequence will replay after every checkpoint reload."), *GetName());
	}
}

void AStorySequenceActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StoryFlag->OnStateChanged.RemoveDynamic(this, &AStorySequenceActor::HandleStateChanged);

	if (const UWorld* World = GetWorld())
	{
		if (UStorySequenceSubsystem* Sequences = World->GetSubsystem<UStorySequenceSubsystem>())
		{
			Sequences->HandleActorEndPlay(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

bool AStorySequenceActor::CanPlay() const
{
	if (!StoryFlag->IsStateActive())
	{
		return false;
	}
	if (PlayedFlag.IsNone())
	{
		return true;
	}

	const UStoryStateSubsystem* Story = GetStory(this);
	return !Story || !Story->HasFlag(PlayedFlag);
}

void AStorySequenceActor::HandleStateChanged(bool bActive, bool bInstant)
{
	if (!bActive || !CanPlay())
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		if (UStorySequenceSubsystem* Sequences = World->GetSubsystem<UStorySequenceSubsystem>())
		{
			Sequences->RequestPlay(this);
		}
	}
}

void AStorySequenceActor::NotifySequenceStarted()
{
	bFinished = false;
	OnSequenceStarted.Broadcast();
}

void AStorySequenceActor::NotifySequenceFinished()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;

	if (UStoryStateSubsystem* Story = GetStory(this))
	{
		if (!PlayedFlag.IsNone())
		{
			Story->SetFlag(PlayedFlag, true);
		}
		if (!FinishEffect.IsEmpty())
		{
			Story->ApplyEffect(FinishEffect);
		}
	}

	OnSequenceFinished.Broadcast();
}
