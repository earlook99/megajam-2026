// Copyright Epic Games, Inc. All Rights Reserved.

#include "LittleGodGameMode.h"
#include "Checkpoint/CheckpointSubsystem.h"
#include "Suspicion/SuspicionSubsystem.h"
#include "LittleGod.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"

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

	if (UWorld* World = GetWorld())
	{
		if (USuspicionSubsystem* SuspicionSubsystem = World->GetSubsystem<USuspicionSubsystem>())
		{
			SuspicionSubsystem->OnSuspicionMaxed.AddUniqueDynamic(this, &ALittleGodGameMode::HandleSuspicionMaxed);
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
	if (!RestoreToLatestCheckpoint())
	{
		UE_LOG(LogLittleGod, Warning, TEXT("HandleSuspicionMaxed: No saved checkpoint available to restore."));
	}
}
