// Copyright Epic Games, Inc. All Rights Reserved.

#include "LittleGodGameMode.h"
#include "Chapter/ChapterSettings.h"
#include "Checkpoint/CheckpointSubsystem.h"
#include "Suspicion/SuspicionSubsystem.h"
#include "Snow/SnowmanBuildSpot.h"
#include "UI/FailureNoticeWidget.h"
#include "UI/FadeSubsystem.h"
#include "UI/InstructionSubsystem.h"
#include "UI/UISettings.h"
#include "LittleGod.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

ALittleGodGameMode::ALittleGodGameMode()
{
}

void ALittleGodGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	ClearPlayerSpawnTransform();

	// Consume any pending checkpoint restoration here in InitGame.
	// At this point, the previous world has already been torn down, and no actor in the new world
	// has executed PreInitializeComponents or BeginPlay yet.
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UCheckpointSubsystem* CheckpointSubsystem = GameInstance->GetSubsystem<UCheckpointSubsystem>())
		{
			FCheckpointData RestoredCheckpoint;
			if (CheckpointSubsystem->ConsumePendingRestore(RestoredCheckpoint))
			{
				SetPlayerSpawnTransform(RestoredCheckpoint.PlayerTransform);
			}
		}
	}
}

void ALittleGodGameMode::BeginPlay()
{
	Super::BeginPlay();

	bFailureSequenceActive = false;
	ActiveFailureNoticeWidget = nullptr;

	if (UWorld* World = GetWorld())
	{
		if (USuspicionSubsystem* SuspicionSubsystem = World->GetSubsystem<USuspicionSubsystem>())
		{
			SuspicionSubsystem->OnSuspicionMaxed.AddUniqueDynamic(this, &ALittleGodGameMode::HandleSuspicionMaxed);
		}

		// Automatically save an initial checkpoint on next tick when entering a non-title level
		// if no checkpoint for this level was saved yet (e.g., by a level-start AProgressCheckpoint).
		const FName CurrentLevelName(*UGameplayStatics::GetCurrentLevelName(World, true));
		const UChapterSettings* ChapterSettings = GetDefault<UChapterSettings>();
		const UUISettings* UISettings = GetDefault<UUISettings>();
		const FName TitleLevelName = (ChapterSettings && !ChapterSettings->TitleLevelName.IsNone())
			? ChapterSettings->TitleLevelName
			: ((UISettings && !UISettings->FallbackTitleLevelName.IsNone())
				? UISettings->FallbackTitleLevelName
				: FName(TEXT("L_MainMenu")));

		if (!CurrentLevelName.IsNone() && CurrentLevelName != TitleLevelName)
		{
			TWeakObjectPtr<ALittleGodGameMode> WeakThis(this);
			World->GetTimerManager().SetTimerForNextTick([WeakThis, CurrentLevelName]()
			{
				ALittleGodGameMode* StrongThis = WeakThis.Get();
				UWorld* CurrentWorld = StrongThis ? StrongThis->GetWorld() : nullptr;
				UGameInstance* GI = CurrentWorld ? CurrentWorld->GetGameInstance() : nullptr;
				UCheckpointSubsystem* CheckpointSub = GI ? GI->GetSubsystem<UCheckpointSubsystem>() : nullptr;
				if (!CheckpointSub)
				{
					return;
				}

				FCheckpointData LatestCheckpoint;
				if (CheckpointSub->GetLatestCheckpoint(LatestCheckpoint) && LatestCheckpoint.LevelName == CurrentLevelName)
				{
					return;
				}

				if (APlayerController* PC = CurrentWorld->GetFirstPlayerController())
				{
					if (APawn* PlayerPawn = PC->GetPawn())
					{
						CheckpointSub->SaveCheckpointForActor(PlayerPawn, FName(TEXT("LevelStart_Auto")));
						return;
					}
				}

				CheckpointSub->SaveCheckpoint(StrongThis->GetPlayerSpawnTransform(), FName(TEXT("LevelStart_Auto")));
			});
		}

		// Ensure snowman test setup exists for immediate playtesting in test / ThirdPerson levels
		const FString CurrentMap = World->GetMapName();
		const bool bIsStoryLevel = ChapterSettings && !ChapterSettings->StoryLevelName.IsNone() && CurrentLevelName == ChapterSettings->StoryLevelName;
		if (!bIsStoryLevel && !CurrentMap.Contains(TEXT("MainMenu")) && !CurrentMap.Contains(TEXT("Sun")) && !CurrentMap.Contains(TEXT("Wind")))
		{
			FTimerHandle SnowmanTestTimerHandle;
			World->GetTimerManager().SetTimer(SnowmanTestTimerHandle, [World]()
			{
				if (!World || UGameplayStatics::GetActorOfClass(World, ASnowmanBuildSpot::StaticClass()))
				{
					return;
				}

				if (APlayerController* PC = World->GetFirstPlayerController())
				{
					if (APawn* PlayerPawn = PC->GetPawn())
					{
						const FVector SpawnLoc = PlayerPawn->GetActorLocation() + PlayerPawn->GetActorForwardVector() * 350.0f;
						const FRotator SpawnRot = (-PlayerPawn->GetActorForwardVector()).Rotation();
						FActorSpawnParameters Params;
						Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
						World->SpawnActor<ASnowmanBuildSpot>(ASnowmanBuildSpot::StaticClass(), SpawnLoc, SpawnRot, Params);
					}
				}
			}, 0.2f, false);
		}
		// Trigger Wind Chapter instruction if entering a wind level
		if (CurrentMap.Contains(TEXT("Wind"), ESearchCase::IgnoreCase))
		{
			FTimerHandle WindInstructionTimerHandle;
			World->GetTimerManager().SetTimer(WindInstructionTimerHandle, [this]()
			{
				if (UGameInstance* GI = GetGameInstance())
				{
					if (UInstructionSubsystem* InstructionSub = GI->GetSubsystem<UInstructionSubsystem>())
					{
						InstructionSub->TryShowInstruction(
							FName(TEXT("Instruction_Suspicion_Wind")),
							NSLOCTEXT("Instruction", "WindSuspicionTitle", "The Wind God's Watch"),
							NSLOCTEXT("Instruction", "WindSuspicionBody", "The gauge shows your suspicion. If it fills completely, you will awaken from the dream and restart at the latest checkpoint.\n\n- The Wind God watches over the deck.\n- However, while the Wind God unleashes gusts with eyes shut tight, you will not be caught!"),
							NSLOCTEXT("Instruction", "GotItBtn", "Got it  [E]")
						);
					}
				}
			}, 0.8f, false);
		}
	}
}

void ALittleGodGameMode::RestartPlayer(AController* NewPlayer)
{
	if (!NewPlayer || NewPlayer->IsPendingKillPending())
	{
		return;
	}

	if (bUseCustomSpawnTransform)
	{
		RestartPlayerAtTransform(NewPlayer, PlayerSpawnTransform);
		return;
	}

	Super::RestartPlayer(NewPlayer);

	if (const APawn* SpawnedPawn = NewPlayer->GetPawn())
	{
		PlayerSpawnTransform = SpawnedPawn->GetActorTransform();
	}
}

void ALittleGodGameMode::SetPlayerSpawnTransform(const FTransform& InTransform)
{
	PlayerSpawnTransform = InTransform;
	bUseCustomSpawnTransform = true;
}

void ALittleGodGameMode::ClearPlayerSpawnTransform()
{
	PlayerSpawnTransform = FTransform::Identity;
	bUseCustomSpawnTransform = false;
}

bool ALittleGodGameMode::RestoreToLatestCheckpoint()
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UCheckpointSubsystem* CheckpointSubsystem = GameInstance->GetSubsystem<UCheckpointSubsystem>())
		{
			return CheckpointSubsystem->RestoreLatestCheckpoint();
		}
	}
	return false;
}

bool ALittleGodGameMode::RestoreToCheckpointAtIndex(int32 CheckpointIndex)
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UCheckpointSubsystem* CheckpointSubsystem = GameInstance->GetSubsystem<UCheckpointSubsystem>())
		{
			return CheckpointSubsystem->RestoreCheckpointAtIndex(CheckpointIndex);
		}
	}
	return false;
}

bool ALittleGodGameMode::RestoreToCheckpointById(FName CheckpointId)
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UCheckpointSubsystem* CheckpointSubsystem = GameInstance->GetSubsystem<UCheckpointSubsystem>())
		{
			return CheckpointSubsystem->RestoreCheckpointById(CheckpointId);
		}
	}
	return false;
}

void ALittleGodGameMode::HandleSuspicionMaxed()
{
	if (bFailureSequenceActive)
	{
		return;
	}

	bFailureSequenceActive = true;

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// 1. Pause suspicion so it doesn't increase further or trigger twice during the sequence
	if (USuspicionSubsystem* SuspicionSubsystem = World->GetSubsystem<USuspicionSubsystem>())
	{
		SuspicionSubsystem->SetSuspicionPaused(true);
	}

	// 2. Disable player movement and camera input
	APlayerController* PC = World->GetFirstPlayerController();
	if (PC)
	{
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
	}

	// 3. Show "Someone noticed you..." failure notice
	TSubclassOf<UUserWidget> WidgetClassToUse = FailureNoticeWidgetClass;
	if (!WidgetClassToUse)
	{
		WidgetClassToUse = UFailureNoticeWidget::StaticClass();
	}

	if (PC && WidgetClassToUse)
	{
		ActiveFailureNoticeWidget = CreateWidget<UUserWidget>(PC, WidgetClassToUse);
		if (ActiveFailureNoticeWidget)
		{
			ActiveFailureNoticeWidget->AddToPlayerScreen(100);
		}
	}

	// 4. Wait briefly before initiating the fade out and checkpoint restore
	const float Delay = FMath::Max(0.1f, FailureNoticeDuration);
	World->GetTimerManager().ClearTimer(FailureNoticeTimerHandle);
	World->GetTimerManager().SetTimer(
		FailureNoticeTimerHandle,
		this,
		&ALittleGodGameMode::TriggerFailureRestore,
		Delay,
		false
	);
}

void ALittleGodGameMode::TriggerFailureRestore()
{
	if (ActiveFailureNoticeWidget)
	{
		ActiveFailureNoticeWidget->RemoveFromParent();
		ActiveFailureNoticeWidget = nullptr;
	}

	if (!RestoreToLatestCheckpoint())
	{
		UE_LOG(LogLittleGod, Warning, TEXT("HandleSuspicionMaxed: No saved checkpoint available to restore. Reloading current level."));

		UWorld* World = GetWorld();
		if (!World)
		{
			return;
		}

		const FString CurrentLevelName = UGameplayStatics::GetCurrentLevelName(World, true);
		if (UGameInstance* GameInstance = GetGameInstance())
		{
			if (UFadeSubsystem* FadeSubsystem = GameInstance->GetSubsystem<UFadeSubsystem>())
			{
				FadeSubsystem->StartFadeOutWithAction(
					1.0f,
					[this, CurrentLevelName]()
					{
						if (UWorld* CurrentWorld = GetWorld())
						{
							UGameplayStatics::OpenLevel(CurrentWorld, FName(*CurrentLevelName));
						}
					}
				);
				return;
			}
		}

		UGameplayStatics::OpenLevel(World, FName(*CurrentLevelName));
	}
}
