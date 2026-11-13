// Copyright Epic Games, Inc. All Rights Reserved.

#include "Checkpoint/CheckpointSubsystem.h"
#include "Story/StoryStateSubsystem.h"
#include "UI/FadeSubsystem.h"
#include "LittleGod.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"

void UCheckpointSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Fallback hook in case a level uses a GameMode that does not inherit from ALittleGodGameMode.
	// OnWorldInitializedActors fires after InitGame/PreInitializeComponents and before any actor's BeginPlay.
	WorldInitializedActorsHandle = FWorldDelegates::OnWorldInitializedActors.AddUObject(
		this,
		&UCheckpointSubsystem::HandleWorldInitializedActors
	);
}

void UCheckpointSubsystem::Deinitialize()
{
	if (WorldInitializedActorsHandle.IsValid())
	{
		FWorldDelegates::OnWorldInitializedActors.Remove(WorldInitializedActorsHandle);
		WorldInitializedActorsHandle.Reset();
	}

	Checkpoints.Empty();
	LatestCheckpointIndex = INDEX_NONE;
	PendingRestoreIndex = INDEX_NONE;
	bPendingRestore = false;
	bRestoreInProgress = false;
	bRestoredOverlapGuardActive = false;

	Super::Deinitialize();
}

int32 UCheckpointSubsystem::SaveCheckpoint(const FTransform& PlayerTransform, FName CheckpointId)
{
	UWorld* World = GetWorld();
	UGameInstance* GameInstance = GetGameInstance();
	if (!World || !GameInstance)
	{
		UE_LOG(LogLittleGod, Error, TEXT("SaveCheckpoint failed: invalid World or GameInstance."));
		return INDEX_NONE;
	}

	// OpenLevel only queues the travel for the next tick. A save in that window would capture a world the player is
	// leaving, e.g. after a chapter transition has already cleared checkpoints, and leak into the next level.
	const FWorldContext* WorldContext = GEngine ? GEngine->GetWorldContextFromWorld(World) : nullptr;
	if (WorldContext && !WorldContext->TravelURL.IsEmpty())
	{
		UE_LOG(LogLittleGod, Log, TEXT("SaveCheckpoint skipped (Id: '%s'): a level travel is pending."), *CheckpointId.ToString());
		return INDEX_NONE;
	}

	const FString CurrentLevelName = UGameplayStatics::GetCurrentLevelName(World, true);
	if (CurrentLevelName.IsEmpty())
	{
		UE_LOG(LogLittleGod, Error, TEXT("SaveCheckpoint failed: CurrentLevelName is empty."));
		return INDEX_NONE;
	}

	FCheckpointData NewCheckpoint;
	NewCheckpoint.CheckpointId = CheckpointId;
	NewCheckpoint.LevelName = FName(*CurrentLevelName);
	NewCheckpoint.PlayerTransform = PlayerTransform;

	if (const UStoryStateSubsystem* StorySubsystem = GameInstance->GetSubsystem<UStoryStateSubsystem>())
	{
		NewCheckpoint.SavedFlags = StorySubsystem->GetAllFlags();
	}

	const int32 NewIndex = Checkpoints.Add(NewCheckpoint);
	LatestCheckpointIndex = NewIndex;
	bRestoredOverlapGuardActive = false;

	UE_LOG(
		LogLittleGod,
		Log,
		TEXT("Saved checkpoint [%d] (Id: '%s', Level: '%s', Location: %s, Flags: %d)."),
		NewIndex,
		*CheckpointId.ToString(),
		*CurrentLevelName,
		*PlayerTransform.GetLocation().ToCompactString(),
		NewCheckpoint.SavedFlags.Num()
	);

	OnCheckpointSaved.Broadcast(NewIndex, Checkpoints[NewIndex]);
	return NewIndex;
}

int32 UCheckpointSubsystem::SaveCheckpointForActor(AActor* PlayerActor, FName CheckpointId)
{
	if (!IsValid(PlayerActor))
	{
		UE_LOG(LogLittleGod, Warning, TEXT("SaveCheckpointForActor failed: PlayerActor is null or invalid."));
		return INDEX_NONE;
	}

	return SaveCheckpoint(PlayerActor->GetActorTransform(), CheckpointId);
}

bool UCheckpointSubsystem::RestoreLatestCheckpoint()
{
	if (!Checkpoints.IsValidIndex(LatestCheckpointIndex))
	{
		UE_LOG(LogLittleGod, Warning, TEXT("RestoreLatestCheckpoint failed: no valid latest checkpoint."));
		return false;
	}

	return RestoreCheckpointAtIndex(LatestCheckpointIndex);
}

bool UCheckpointSubsystem::RestoreCheckpointAtIndex(int32 Index)
{
	if (!Checkpoints.IsValidIndex(Index))
	{
		UE_LOG(LogLittleGod, Warning, TEXT("RestoreCheckpointAtIndex failed: index %d is out of bounds (Count: %d)."), Index, Checkpoints.Num());
		return false;
	}

	if (bRestoreInProgress)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("RestoreCheckpointAtIndex skipped: a restore is already in progress."));
		return false;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogLittleGod, Error, TEXT("RestoreCheckpointAtIndex failed: World is null."));
		return false;
	}

	const FCheckpointData& TargetCheckpoint = Checkpoints[Index];
	if (TargetCheckpoint.LevelName.IsNone())
	{
		UE_LOG(LogLittleGod, Error, TEXT("RestoreCheckpointAtIndex failed: checkpoint [%d] has no LevelName."), Index);
		return false;
	}

	bRestoreInProgress = true;

	// Queue the restore for the new world. Do NOT call RestoreFlags here before OpenLevel,
	// so listeners in the outgoing world do not receive flag change notifications.
	PendingRestoreIndex = Index;
	bPendingRestore = true;

	UE_LOG(
		LogLittleGod,
		Log,
		TEXT("Requesting restore to checkpoint [%d] (Id: '%s', Level: '%s'). Starting fade..."),
		Index,
		*TargetCheckpoint.CheckpointId.ToString(),
		*TargetCheckpoint.LevelName.ToString()
	);

	const FName TargetLevelName = TargetCheckpoint.LevelName;
	UGameInstance* GameInstance = GetGameInstance();
	UFadeSubsystem* FadeSubsystem = GameInstance ? GameInstance->GetSubsystem<UFadeSubsystem>() : nullptr;
	if (FadeSubsystem)
	{
		FadeSubsystem->StartFadeOutWithAction(
			RestoreFadeDuration,
			[this, TargetLevelName]()
			{
				bRestoreInProgress = false;
				if (UWorld* CurrentWorld = GetWorld())
				{
					UGameplayStatics::OpenLevel(CurrentWorld, TargetLevelName);
				}
			}
		);
	}
	else
	{
		bRestoreInProgress = false;
		UGameplayStatics::OpenLevel(World, TargetLevelName);
	}

	return true;
}

bool UCheckpointSubsystem::RestoreCheckpointById(FName CheckpointId)
{
	if (CheckpointId.IsNone())
	{
		UE_LOG(LogLittleGod, Warning, TEXT("RestoreCheckpointById failed: CheckpointId is None."));
		return false;
	}

	for (int32 Index = Checkpoints.Num() - 1; Index >= 0; --Index)
	{
		if (Checkpoints[Index].CheckpointId == CheckpointId)
		{
			return RestoreCheckpointAtIndex(Index);
		}
	}

	UE_LOG(LogLittleGod, Warning, TEXT("RestoreCheckpointById failed: no checkpoint found with Id '%s'."), *CheckpointId.ToString());
	return false;
}

bool UCheckpointSubsystem::GetCheckpointAtIndex(int32 Index, FCheckpointData& OutCheckpoint) const
{
	if (!Checkpoints.IsValidIndex(Index))
	{
		return false;
	}

	OutCheckpoint = Checkpoints[Index];
	return true;
}

bool UCheckpointSubsystem::GetLatestCheckpoint(FCheckpointData& OutCheckpoint) const
{
	return GetCheckpointAtIndex(LatestCheckpointIndex, OutCheckpoint);
}

void UCheckpointSubsystem::ClearAllCheckpoints()
{
	Checkpoints.Empty();
	LatestCheckpointIndex = INDEX_NONE;
	PendingRestoreIndex = INDEX_NONE;
	bPendingRestore = false;
	bRestoreInProgress = false;
	bRestoredOverlapGuardActive = false;
	LastRestoredCheckpoint = FCheckpointData();
}

bool UCheckpointSubsystem::ConsumePendingRestore(FCheckpointData& OutCheckpointData)
{
	if (!bPendingRestore)
	{
		return false;
	}

	const int32 RestoreIndex = PendingRestoreIndex;
	bPendingRestore = false;
	PendingRestoreIndex = INDEX_NONE;

	if (!Checkpoints.IsValidIndex(RestoreIndex))
	{
		UE_LOG(LogLittleGod, Error, TEXT("ConsumePendingRestore failed: PendingRestoreIndex %d is invalid."), RestoreIndex);
		return false;
	}

	OutCheckpointData = Checkpoints[RestoreIndex];
	LatestCheckpointIndex = RestoreIndex;
	LastRestoredCheckpoint = OutCheckpointData;
	bRestoredOverlapGuardActive = true;

	if (UGameInstance* GameInstance = GetGameInstance())
	{
		if (UStoryStateSubsystem* StorySubsystem = GameInstance->GetSubsystem<UStoryStateSubsystem>())
		{
			StorySubsystem->RestoreFlags(OutCheckpointData.SavedFlags);
		}
	}

	UE_LOG(
		LogLittleGod,
		Log,
		TEXT("Restored checkpoint [%d] (Id: '%s', Location: %s, Flags: %d) prior to BeginPlay."),
		RestoreIndex,
		*OutCheckpointData.CheckpointId.ToString(),
		*OutCheckpointData.PlayerTransform.GetLocation().ToCompactString(),
		OutCheckpointData.SavedFlags.Num()
	);

	OnCheckpointRestored.Broadcast(RestoreIndex, OutCheckpointData);
	return true;
}

bool UCheckpointSubsystem::ConsumeRestoredOverlapGuard(FName CheckpointId, const FVector& PawnLocation, float Tolerance)
{
	if (!bRestoredOverlapGuardActive)
	{
		return false;
	}

	const bool bIdMatches =
		!CheckpointId.IsNone() &&
		!LastRestoredCheckpoint.CheckpointId.IsNone() &&
		CheckpointId == LastRestoredCheckpoint.CheckpointId;

	const bool bLocationMatches = FVector::DistSquared(PawnLocation, LastRestoredCheckpoint.PlayerTransform.GetLocation()) <= FMath::Square(Tolerance);

	if (bIdMatches || bLocationMatches)
	{
		bRestoredOverlapGuardActive = false;
		return true;
	}

	return false;
}

void UCheckpointSubsystem::HandleWorldInitializedActors(const UWorld::FActorsInitializedParams& Params)
{
	if (!bPendingRestore || !Params.World || !Params.World->IsGameWorld())
	{
		return;
	}

	if (Params.World->GetGameInstance() != GetGameInstance())
	{
		return;
	}

	FCheckpointData DummyData;
	ConsumePendingRestore(DummyData);
}

