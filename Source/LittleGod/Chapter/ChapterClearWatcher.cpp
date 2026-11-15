// Copyright Epic Games, Inc. All Rights Reserved.

#include "Chapter/ChapterClearWatcher.h"
#include "Chapter/ChapterSubsystem.h"
#include "Story/StoryFlagComponent.h"
#include "Story/StorySequenceSubsystem.h"
#include "UI/GameSettingsSubsystem.h"
#include "UI/LittleGodUIStyle.h"
#include "LittleGod.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AChapterClearWatcher::AChapterClearWatcher()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	StoryFlag = CreateDefaultSubobject<UStoryFlagComponent>(TEXT("StoryFlag"));

	static ConstructorHelpers::FClassFinder<UUserWidget> ClearWidgetFinder(TEXT("/Game/Game/UI/WBP_ChapterClear"));
	if (ClearWidgetFinder.Succeeded())
	{
		ClearWidgetClass = ClearWidgetFinder.Class;
	}
}

void AChapterClearWatcher::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// Bound before BeginPlay so the component's initial (bInstant) broadcast is not missed.
	StoryFlag->OnStateChanged.AddDynamic(this, &AChapterClearWatcher::HandleStateChanged);
}

void AChapterClearWatcher::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TransitionTimerHandle);
	}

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

	PlayRecoverySound();

	OnChapterCleared.Broadcast();

	if (UStorySequenceSubsystem* Sequences = GetWorld()->GetSubsystem<UStorySequenceSubsystem>())
	{
		Sequences->BeginLevelExit();
	}

	ShowClearWidget();

	const UGameInstance* GameInstance = GetGameInstance();
	UChapterSubsystem* Chapter = GameInstance ? GameInstance->GetSubsystem<UChapterSubsystem>() : nullptr;
	if (Chapter)
	{
		if (TransitionDelay <= 0.0f)
		{
			Chapter->CompleteCurrentChapter();
		}
		else if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimer(
				TransitionTimerHandle,
				[Chapter]()
				{
					if (IsValid(Chapter))
					{
						Chapter->CompleteCurrentChapter();
					}
				},
				TransitionDelay,
				false
			);
		}
	}
}

void AChapterClearWatcher::ShowClearWidget()
{
	TSubclassOf<UUserWidget> WidgetClassToUse = ClearWidgetClass;
	if (!WidgetClassToUse)
	{
		WidgetClassToUse = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Game/UI/WBP_ChapterClear.WBP_ChapterClear_C"));
	}

	if (!WidgetClassToUse)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: ClearWidgetClass is not set and fallback failed."), *GetName());
		return;
	}

	APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0);
	if (UUserWidget* Widget = PlayerController ? CreateWidget<UUserWidget>(PlayerController, WidgetClassToUse) : nullptr)
	{
		LittleGodUI::StyleChapterClear(Widget);
		Widget->AddToViewport();
	}
}

void AChapterClearWatcher::PlayRecoverySound()
{
	const UGameInstance* GameInstance = GetGameInstance();
	UGameSettingsSubsystem* Settings = GameInstance ? GameInstance->GetSubsystem<UGameSettingsSubsystem>() : nullptr;
	if (!Settings)
	{
		return;
	}

	USoundBase* SoundToPlay = RecoverySound;
	if (!SoundToPlay)
	{
		const FString MapName = GetWorld() ? GetWorld()->GetMapName() : FString();
		if (MapName.Contains(TEXT("Sun")))
		{
			SoundToPlay = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/BGM/BGM_SunRecovery.BGM_SunRecovery"));
		}
		else if (MapName.Contains(TEXT("Snow")))
		{
			SoundToPlay = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/BGM/BGM_SnowRecovery.BGM_SnowRecovery"));
		}
		else if (MapName.Contains(TEXT("Wind")))
		{
			SoundToPlay = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/BGM/BGM_WindRecovery.BGM_WindRecovery"));
		}
	}

	if (SoundToPlay)
	{
		Settings->PlayRecoveryBGM(SoundToPlay);
	}
}
