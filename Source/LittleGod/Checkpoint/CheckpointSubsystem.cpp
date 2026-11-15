// Copyright Epic Games, Inc. All Rights Reserved.

#include "Checkpoint/CheckpointSubsystem.h"
#include "Interaction/CarrySlot.h"
#include "Interaction/CarryableObject.h"
#include "Interaction/InteractionComponent.h"
#include "Interaction/RollableObject.h"
#include "Routine/RoutineComponent.h"
#include "Routine/RoutineSubsystem.h"
#include "Story/StoryStateSubsystem.h"
#include "UI/FadeSubsystem.h"
#include "Wind/WindPuzzleActors.h"
#include "LittleGod.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* CheckpointSaveSlotName = TEXT("LittleGodCheckpoint");
	constexpr int32 CheckpointSaveUserIndex = 0;
}

void UCheckpointSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	LoadCheckpointsFromDisk();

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
	bHasPendingWorldStateRestore = false;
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

	CaptureWorldStateIntoCheckpoint(World, NewCheckpoint);

	int32 NewIndex = INDEX_NONE;
	if (!Checkpoints.IsEmpty() &&
		Checkpoints.Last().LevelName == NewCheckpoint.LevelName &&
		((Checkpoints.Last().CheckpointId == FName(TEXT("LevelStart_Auto")) && CheckpointId != FName(TEXT("LevelStart_Auto"))) ||
		 (!CheckpointId.IsNone() && Checkpoints.Last().CheckpointId == CheckpointId)))
	{
		NewIndex = Checkpoints.Num() - 1;
		Checkpoints[NewIndex] = NewCheckpoint;
	}
	else
	{
		NewIndex = Checkpoints.Add(NewCheckpoint);
	}

	LatestCheckpointIndex = NewIndex;
	bRestoredOverlapGuardActive = false;

	SaveCheckpointsToDisk();

	UE_LOG(
		LogLittleGod,
		Log,
		TEXT("Saved checkpoint [%d] (Id: '%s', Level: '%s', Location: %s, Flags: %d, Carryables: %d, Rollables: %d, Actors: %d)."),
		NewIndex,
		*CheckpointId.ToString(),
		*CurrentLevelName,
		*PlayerTransform.GetLocation().ToCompactString(),
		NewCheckpoint.SavedFlags.Num(),
		NewCheckpoint.SavedCarryables.Num(),
		NewCheckpoint.SavedRollables.Num(),
		NewCheckpoint.SavedActors.Num()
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

void UCheckpointSubsystem::ClearAllCheckpoints(bool bDeleteDiskSave)
{
	Checkpoints.Empty();
	LatestCheckpointIndex = INDEX_NONE;
	PendingRestoreIndex = INDEX_NONE;
	bPendingRestore = false;
	bHasPendingWorldStateRestore = false;
	PendingWorldStateRestoreData = FCheckpointData();
	bRestoreInProgress = false;
	bRestoredOverlapGuardActive = false;
	LastRestoredCheckpoint = FCheckpointData();

	if (bDeleteDiskSave)
	{
		DeleteDiskSave();
	}
}

bool UCheckpointSubsystem::SaveCheckpointsToDisk()
{
	ULittleGodCheckpointSaveGame* SaveGameObj = Cast<ULittleGodCheckpointSaveGame>(
		UGameplayStatics::CreateSaveGameObject(ULittleGodCheckpointSaveGame::StaticClass())
	);
	if (!SaveGameObj)
	{
		UE_LOG(LogLittleGod, Error, TEXT("SaveCheckpointsToDisk failed: could not create SaveGame object."));
		return false;
	}

	SaveGameObj->Checkpoints = Checkpoints;
	SaveGameObj->LatestCheckpointIndex = LatestCheckpointIndex;

	if (!UGameplayStatics::SaveGameToSlot(SaveGameObj, CheckpointSaveSlotName, CheckpointSaveUserIndex))
	{
		UE_LOG(LogLittleGod, Error, TEXT("SaveCheckpointsToDisk failed: SaveGameToSlot returned false."));
		return false;
	}

	return true;
}

bool UCheckpointSubsystem::LoadCheckpointsFromDisk()
{
	if (!UGameplayStatics::DoesSaveGameExist(CheckpointSaveSlotName, CheckpointSaveUserIndex))
	{
		return false;
	}

	ULittleGodCheckpointSaveGame* LoadedSave = Cast<ULittleGodCheckpointSaveGame>(
		UGameplayStatics::LoadGameFromSlot(CheckpointSaveSlotName, CheckpointSaveUserIndex)
	);
	if (!LoadedSave || LoadedSave->Checkpoints.IsEmpty())
	{
		return false;
	}

	Checkpoints = LoadedSave->Checkpoints;
	LatestCheckpointIndex = Checkpoints.IsValidIndex(LoadedSave->LatestCheckpointIndex)
		? LoadedSave->LatestCheckpointIndex
		: (Checkpoints.Num() - 1);

	// Remove redundant LevelStart_Auto entries when immediately followed by another checkpoint on the same level
	for (int32 Index = Checkpoints.Num() - 2; Index >= 0; --Index)
	{
		if (Checkpoints[Index].CheckpointId == FName(TEXT("LevelStart_Auto")) &&
			Checkpoints[Index + 1].LevelName == Checkpoints[Index].LevelName)
		{
			Checkpoints.RemoveAt(Index);
			if (LatestCheckpointIndex > Index)
			{
				--LatestCheckpointIndex;
			}
		}
	}

	LatestCheckpointIndex = FMath::Clamp(LatestCheckpointIndex, 0, Checkpoints.Num() - 1);

	UE_LOG(
		LogLittleGod,
		Log,
		TEXT("Loaded %d checkpoint(s) from disk (LatestIndex: %d, Level: '%s')."),
		Checkpoints.Num(),
		LatestCheckpointIndex,
		*Checkpoints[LatestCheckpointIndex].LevelName.ToString()
	);

	return true;
}

bool UCheckpointSubsystem::DeleteDiskSave()
{
	if (!UGameplayStatics::DoesSaveGameExist(CheckpointSaveSlotName, CheckpointSaveUserIndex))
	{
		return false;
	}

	const bool bDeleted = UGameplayStatics::DeleteGameInSlot(CheckpointSaveSlotName, CheckpointSaveUserIndex);
	UE_LOG(LogLittleGod, Log, TEXT("Deleted checkpoint disk save slot '%s': %s."), CheckpointSaveSlotName, bDeleted ? TEXT("true") : TEXT("false"));
	return bDeleted;
}

bool UCheckpointSubsystem::HasDiskSave() const
{
	return UGameplayStatics::DoesSaveGameExist(CheckpointSaveSlotName, CheckpointSaveUserIndex);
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
	bHasPendingWorldStateRestore = true;
	PendingWorldStateRestoreData = OutCheckpointData;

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
	if (!Params.World || !Params.World->IsGameWorld())
	{
		return;
	}

	if (Params.World->GetGameInstance() != GetGameInstance())
	{
		return;
	}

	if (bPendingRestore)
	{
		FCheckpointData DummyData;
		ConsumePendingRestore(DummyData);
	}

	if (bHasPendingWorldStateRestore)
	{
		UWorld* TargetWorld = Params.World;
		TargetWorld->OnWorldBeginPlay.AddUObject(this, &UCheckpointSubsystem::HandleWorldBeginPlay, TargetWorld);
	}
}

void UCheckpointSubsystem::HandleWorldBeginPlay(UWorld* World)
{
	if (!bHasPendingWorldStateRestore || !World || !World->IsGameWorld())
	{
		return;
	}

	if (World->GetGameInstance() != GetGameInstance())
	{
		return;
	}

	const FCheckpointData RestoreData = PendingWorldStateRestoreData;
	bHasPendingWorldStateRestore = false;
	PendingWorldStateRestoreData = FCheckpointData();

	ApplyRestoredWorldState(World, RestoreData);
}

void UCheckpointSubsystem::CaptureWorldStateIntoCheckpoint(UWorld* World, FCheckpointData& OutCheckpoint) const
{
	if (!World)
	{
		return;
	}

	if (const URoutineSubsystem* RoutineSubsystem = World->GetSubsystem<URoutineSubsystem>())
	{
		OutCheckpoint.SavedRoutineClockTime = RoutineSubsystem->GetClockTime();
	}

	const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0);

	OutCheckpoint.SavedCarryables.Reset();
	for (TActorIterator<ACarryableObject> It(World); It; ++It)
	{
		const ACarryableObject* Carryable = *It;
		if (!IsValid(Carryable))
		{
			continue;
		}

		FCheckpointCarryableState State;
		State.ActorName = Carryable->GetFName();
		State.ItemTag = Carryable->GetItemTag();
		State.WorldTransform = Carryable->GetActorTransform();
		if (const ACarrySlot* Slot = Carryable->GetCurrentSlot())
		{
			State.PlacedSlotName = Slot->GetFName();
		}
		if (const AWindLantern* Lantern = Cast<AWindLantern>(Carryable))
		{
			State.bIsLit = Lantern->IsLit();
		}
		State.bIsCarriedByPlayer = (Carryable->IsCarried() && Carryable->GetCarrierActor() == PlayerPawn);
		OutCheckpoint.SavedCarryables.Add(State);
	}

	OutCheckpoint.SavedRollables.Reset();
	for (TActorIterator<ARollableObject> It(World); It; ++It)
	{
		const ARollableObject* Rollable = *It;
		if (!IsValid(Rollable))
		{
			continue;
		}

		FCheckpointRollableState State;
		State.ActorName = Rollable->GetFName();
		State.ItemTag = Rollable->GetItemTag();
		State.WorldTransform = Rollable->GetActorTransform();
		State.RollingRadius = Rollable->GetRollingRadius();
		State.bIsFixed = Rollable->IsFixed();
		if (const ACarrySlot* Slot = Rollable->GetCurrentSlot())
		{
			State.PlacedSlotName = Slot->GetFName();
		}
		State.bIsCarriedByPlayer = (Rollable->IsCarried() && Rollable->GetCarrierActor() == PlayerPawn);
		OutCheckpoint.SavedRollables.Add(State);
	}

	OutCheckpoint.SavedActors.Reset();
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		const ACharacter* Character = *It;
		if (!IsValid(Character) || Character == PlayerPawn || Character->IsPlayerControlled())
		{
			continue;
		}

		FCheckpointActorState State;
		State.ActorName = Character->GetFName();
		State.WorldTransform = Character->GetActorTransform();
		State.bHiddenInGame = Character->IsHidden();
		OutCheckpoint.SavedActors.Add(State);
	}
}

void UCheckpointSubsystem::ApplyRestoredWorldState(UWorld* World, const FCheckpointData& Data)
{
	if (!World)
	{
		return;
	}

	if (Data.SavedRoutineClockTime > 0.0)
	{
		if (URoutineSubsystem* RoutineSubsystem = World->GetSubsystem<URoutineSubsystem>())
		{
			RoutineSubsystem->SetClockTime(Data.SavedRoutineClockTime);
		}
	}

	TMap<FName, ACarrySlot*> SlotsByName;
	for (TActorIterator<ACarrySlot> It(World); It; ++It)
	{
		if (ACarrySlot* Slot = *It)
		{
			SlotsByName.Add(Slot->GetFName(), Slot);
		}
	}

	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0);
	UInteractionComponent* InteractionComp = PlayerPawn ? PlayerPawn->FindComponentByClass<UInteractionComponent>() : nullptr;
	ACarryableObject* ObjectToRestoreToPlayer = nullptr;

	// Placements are queued and applied after both object lists are read: a slot only accepts an item once its
	// prerequisite lower slot is occupied, and the snapshot lists objects in iteration order, not stacking order.
	struct FPendingSlotPlacement
	{
		ACarrySlot* Slot = nullptr;
		ACarryableObject* Carryable = nullptr;
		ARollableObject* Rollable = nullptr;
	};
	TArray<FPendingSlotPlacement> PendingPlacements;
	// Objects saved in a slot whose name no longer resolves; Slot stays null.
	TArray<FPendingSlotPlacement> UnresolvedPlacements;

	auto FindSavedSlot = [&SlotsByName](FName SlotName, FName ActorName) -> ACarrySlot*
	{
		ACarrySlot* const* FoundSlot = SlotsByName.Find(SlotName);
		if (!FoundSlot || !*FoundSlot)
		{
			UE_LOG(LogLittleGod, Warning, TEXT("ApplyRestoredWorldState: slot '%s' saved for '%s' was not found; trying a flagged empty slot of its item type."),
				*SlotName.ToString(), *ActorName.ToString());
			return nullptr;
		}
		return *FoundSlot;
	};

	for (const FCheckpointCarryableState& Saved : Data.SavedCarryables)
	{
		ACarryableObject* MatchedCarryable = nullptr;
		for (TActorIterator<ACarryableObject> It(World); It; ++It)
		{
			ACarryableObject* Candidate = *It;
			if (!Candidate)
			{
				continue;
			}
			if (Candidate->GetFName() == Saved.ActorName)
			{
				MatchedCarryable = Candidate;
				break;
			}
			if (!MatchedCarryable && !Saved.ItemTag.IsNone() && Candidate->GetItemTag() == Saved.ItemTag)
			{
				MatchedCarryable = Candidate;
			}
		}

		if (!MatchedCarryable)
		{
			UE_LOG(LogLittleGod, Warning, TEXT("ApplyRestoredWorldState: saved carryable '%s' (ItemTag '%s') was not found."),
				*Saved.ActorName.ToString(), *Saved.ItemTag.ToString());
			continue;
		}

		if (AWindLantern* Lantern = Cast<AWindLantern>(MatchedCarryable))
		{
			Lantern->SetLit(Saved.bIsLit);
		}

		if (!Saved.PlacedSlotName.IsNone())
		{
			ACarrySlot* TargetSlot = FindSavedSlot(Saved.PlacedSlotName, Saved.ActorName);
			if (!TargetSlot)
			{
				UnresolvedPlacements.Add({ nullptr, MatchedCarryable, nullptr });
			}
			else if (MatchedCarryable->GetCurrentSlot() != TargetSlot)
			{
				PendingPlacements.Add({ TargetSlot, MatchedCarryable, nullptr });
			}
		}
		else if (Saved.bIsCarriedByPlayer ||
				(!Saved.ItemTag.IsNone() && Saved.ItemTag == FName(TEXT("Shovel")) && Data.SavedFlags.Contains(FName(TEXT("Snow_ShovelHeld")))))
		{
			ObjectToRestoreToPlayer = MatchedCarryable;
		}
		else if (MatchedCarryable->GetCurrentSlot() == nullptr && !MatchedCarryable->IsCarried())
		{
			MatchedCarryable->SetActorTransform(Saved.WorldTransform, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	if (ObjectToRestoreToPlayer && InteractionComp)
	{
		InteractionComp->RestoreCarriedObject(ObjectToRestoreToPlayer);
	}

	ARollableObject* RollableToRestoreToPlayer = nullptr;
	for (const FCheckpointRollableState& Saved : Data.SavedRollables)
	{
		ARollableObject* MatchedRollable = nullptr;
		for (TActorIterator<ARollableObject> It(World); It; ++It)
		{
			ARollableObject* Candidate = *It;
			if (!Candidate)
			{
				continue;
			}
			if (Candidate->GetFName() == Saved.ActorName)
			{
				MatchedRollable = Candidate;
				break;
			}
			if (!MatchedRollable && !Saved.ItemTag.IsNone() && Candidate->GetItemTag() == Saved.ItemTag)
			{
				MatchedRollable = Candidate;
			}
		}

		if (!MatchedRollable)
		{
			UE_LOG(LogLittleGod, Warning, TEXT("ApplyRestoredWorldState: saved rollable '%s' (ItemTag '%s') was not found."),
				*Saved.ActorName.ToString(), *Saved.ItemTag.ToString());
			continue;
		}

		if (Saved.RollingRadius > 0.0f)
		{
			MatchedRollable->SetRollingRadius(Saved.RollingRadius);
		}

		if (!Saved.PlacedSlotName.IsNone())
		{
			ACarrySlot* TargetSlot = FindSavedSlot(Saved.PlacedSlotName, Saved.ActorName);
			if (!TargetSlot)
			{
				UnresolvedPlacements.Add({ nullptr, nullptr, MatchedRollable });
			}
			else if (MatchedRollable->GetCurrentSlot() != TargetSlot)
			{
				PendingPlacements.Add({ TargetSlot, nullptr, MatchedRollable });
			}
		}
		else if (Saved.bIsCarriedByPlayer)
		{
			RollableToRestoreToPlayer = MatchedRollable;
		}
		else if (MatchedRollable->GetCurrentSlot() == nullptr && !MatchedRollable->IsCarried())
		{
			MatchedRollable->SetActorTransform(Saved.WorldTransform, false, nullptr, ETeleportType::TeleportPhysics);
			MatchedRollable->SetFixed(Saved.bIsFixed);
		}
	}

	// Repeat until a pass places nothing, so each stacked item lands after the item below it.
	for (bool bPlacedAny = true; bPlacedAny && !PendingPlacements.IsEmpty();)
	{
		bPlacedAny = false;
		for (int32 Index = 0; Index < PendingPlacements.Num();)
		{
			const FPendingSlotPlacement& Pending = PendingPlacements[Index];
			const bool bPlaced = Pending.Carryable
				? Pending.Slot->PlaceObject(Pending.Carryable, nullptr, false, false)
				: Pending.Slot->PlaceRollableObject(Pending.Rollable, nullptr, false, false);
			if (bPlaced)
			{
				PendingPlacements.RemoveAt(Index);
				bPlacedAny = true;
			}
			else
			{
				++Index;
			}
		}
	}

	for (const FPendingSlotPlacement& Pending : PendingPlacements)
	{
		const AActor* Object = Pending.Carryable ? static_cast<const AActor*>(Pending.Carryable) : static_cast<const AActor*>(Pending.Rollable);
		UE_LOG(LogLittleGod, Warning, TEXT("ApplyRestoredWorldState: could not place '%s' into saved slot '%s' (slot occupied: %s)."),
			*GetNameSafe(Object), *Pending.Slot->GetName(), Pending.Slot->IsOccupied() ? TEXT("true") : TEXT("false"));
	}

	if (RollableToRestoreToPlayer && InteractionComp && !InteractionComp->IsCarrying())
	{
		InteractionComp->RestoreCarriedRollableObject(RollableToRestoreToPlayer);
	}

	// A saved slot name that no longer resolves (e.g. a checkpoint saved before the snowman slots had stable names):
	// put that same object into an empty slot of its item type whose restore flag says the slot should be filled.
	for (bool bPlacedAny = true; bPlacedAny && !UnresolvedPlacements.IsEmpty();)
	{
		bPlacedAny = false;
		for (int32 Index = 0; Index < UnresolvedPlacements.Num();)
		{
			const FPendingSlotPlacement& Unresolved = UnresolvedPlacements[Index];
			const FName ItemTag = Unresolved.Carryable ? Unresolved.Carryable->GetItemTag() : Unresolved.Rollable->GetItemTag();
			bool bPlaced = false;
			if (!ItemTag.IsNone())
			{
				for (const TPair<FName, ACarrySlot*>& SlotEntry : SlotsByName)
				{
					ACarrySlot* Slot = SlotEntry.Value;
					if (!IsValid(Slot) || Slot->GetRequiredItemTag() != ItemTag || Slot->IsOccupied() || !Slot->IsRestoreFlagActive())
					{
						continue;
					}
					bPlaced = Unresolved.Carryable
						? Slot->PlaceObject(Unresolved.Carryable, nullptr, false, false)
						: Slot->PlaceRollableObject(Unresolved.Rollable, nullptr, false, false);
					if (bPlaced)
					{
						break;
					}
				}
			}

			if (bPlaced)
			{
				UnresolvedPlacements.RemoveAt(Index);
				bPlacedAny = true;
			}
			else
			{
				++Index;
			}
		}
	}

	for (const FPendingSlotPlacement& Unresolved : UnresolvedPlacements)
	{
		const AActor* Object = Unresolved.Carryable ? static_cast<const AActor*>(Unresolved.Carryable) : static_cast<const AActor*>(Unresolved.Rollable);
		UE_LOG(LogLittleGod, Warning, TEXT("ApplyRestoredWorldState: '%s' was saved in a slot that no longer exists and no flagged empty slot of its item type accepted it."),
			*GetNameSafe(Object));
	}

	// Safety synchronization: ensure Snow_ShovelHeld is not orphaned if the player is not holding a shovel
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* StorySubsystem = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			if (StorySubsystem->HasFlag(FName(TEXT("Snow_ShovelHeld"))))
			{
				const bool bHoldingShovel = InteractionComp &&
					InteractionComp->GetCarriedObject() &&
					InteractionComp->GetCarriedObject()->GetItemTag() == FName(TEXT("Shovel"));

				if (!bHoldingShovel)
				{
					StorySubsystem->SetFlag(FName(TEXT("Snow_ShovelHeld")), false);
					UE_LOG(LogLittleGod, Warning, TEXT("ApplyRestoredWorldState: Snow_ShovelHeld was set but shovel is not held by player. Cleared flag to ensure interaction prompts are not blocked."));
				}
			}
		}
	}

	if (!Data.SavedActors.IsEmpty())
	{
		for (TActorIterator<ACharacter> It(World); It; ++It)
		{
			ACharacter* Character = *It;
			if (!IsValid(Character) || Character == PlayerPawn || Character->IsPlayerControlled())
			{
				continue;
			}

			for (const FCheckpointActorState& SavedActor : Data.SavedActors)
			{
				if (Character->GetFName() == SavedActor.ActorName)
				{
					Character->SetActorTransform(SavedActor.WorldTransform, false, nullptr, ETeleportType::TeleportPhysics);
					if (URoutineComponent* RoutineComp = Character->FindComponentByClass<URoutineComponent>())
					{
						RoutineComp->MarkReselectRoutine();
					}
					break;
				}
			}
		}
	}
	else
	{
		// Fallback for older checkpoints saved before SavedActors was recorded: snap NPCs whose stationary flags are already active
		for (TActorIterator<ACharacter> It(World); It; ++It)
		{
			ACharacter* Character = *It;
			if (!IsValid(Character) || Character == PlayerPawn || Character->IsPlayerControlled())
			{
				continue;
			}

			URoutineComponent* RoutineComp = Character->FindComponentByClass<URoutineComponent>();
			if (!RoutineComp)
			{
				continue;
			}

			FName TargetTag = NAME_None;
			if (RoutineComp->NpcId == FName(TEXT("Mom")) && Data.SavedFlags.Contains(FName(TEXT("Sun_PotOnStove"))))
			{
				TargetTag = FName(TEXT("KitchenStove"));
			}
			else if (RoutineComp->NpcId == FName(TEXT("KidA")) && Data.SavedFlags.Contains(FName(TEXT("Sun_KidAAtHome"))))
			{
				TargetTag = FName(TEXT("KidAHome"));
			}

			if (!TargetTag.IsNone())
			{
				for (TActorIterator<AActor> TargetIt(World); TargetIt; ++TargetIt)
				{
					if (TargetIt->Tags.Contains(TargetTag))
					{
						const FVector TargetLoc = TargetIt->GetActorLocation();
						const float HalfHeight = Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.0f;
						Character->SetActorLocation(FVector(TargetLoc.X, TargetLoc.Y, FMath::Max(Character->GetActorLocation().Z, TargetLoc.Z + HalfHeight)), false, nullptr, ETeleportType::TeleportPhysics);
						RoutineComp->MarkReselectRoutine();
						break;
					}
				}
			}
		}
	}
}

