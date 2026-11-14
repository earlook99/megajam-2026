// Copyright Epic Games, Inc. All Rights Reserved.

#include "Chapter/ChapterClearWatcher.h"
#include "Chapter/ChapterSubsystem.h"
#include "Story/StoryFlagComponent.h"
#include "Story/StorySequenceSubsystem.h"
#include "LittleGod.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

AChapterClearWatcher::AChapterClearWatcher()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	StoryFlag = CreateDefaultSubobject<UStoryFlagComponent>(TEXT("StoryFlag"));
}

void AChapterClearWatcher::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// Bound before BeginPlay so the component's initial (bInstant) broadcast is not missed.
	StoryFlag->OnStateChanged.AddDynamic(this, &AChapterClearWatcher::HandleStateChanged);
}

void AChapterClearWatcher::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StoryFlag->OnStateChanged.RemoveDynamic(this, &AChapterClearWatcher::HandleStateChanged);

	Super::EndPlay(EndPlayReason);
}

void AChapterClearWatcher::HandleStateChanged(bool bActive, bool bInstant)
{
	if (!bActive || bCleared)
	{
		return;
	}

	if (StoryFlag->StateCondition.IsEmpty())
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: clear condition is empty; chapter will not clear."), *GetName());
		return;
	}

	UE_LOG(LogLittleGod, Log, TEXT("%s: clear condition met (%s)."), *GetName(), *StoryFlag->StateCondition);
	ForceClear();
}

void AChapterClearWatcher::ForceClear()
{
	if (bCleared)
	{
		return;
	}

	bCleared = true;
	UE_LOG(LogLittleGod, Log, TEXT("%s: chapter cleared."), *GetName());

	OnChapterCleared.Broadcast();

	if (UStorySequenceSubsystem* Sequences = GetWorld()->GetSubsystem<UStorySequenceSubsystem>())
	{
		Sequences->BeginLevelExit();
	}

	const UGameInstance* GameInstance = GetGameInstance();
	UChapterSubsystem* Chapter = GameInstance ? GameInstance->GetSubsystem<UChapterSubsystem>() : nullptr;
	if (!Chapter || !Chapter->TransitionToNextChapter())
	{
		ShowClearWidget();
	}
}

void AChapterClearWatcher::ShowClearWidget()
{
	if (!ClearWidgetClass)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: no next chapter and ClearWidgetClass is not set."), *GetName());
		return;
	}

	APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0);
	if (UUserWidget* Widget = PlayerController ? CreateWidget<UUserWidget>(PlayerController, ClearWidgetClass) : nullptr)
	{
		Widget->AddToViewport();
	}
}
