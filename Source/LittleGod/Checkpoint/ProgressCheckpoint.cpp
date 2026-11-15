// Copyright Epic Games, Inc. All Rights Reserved.

#include "Checkpoint/ProgressCheckpoint.h"
#include "Checkpoint/CheckpointSubsystem.h"
#include "Story/StoryFlagComponent.h"
#include "UI/GameSettingsSubsystem.h"
#include "LittleGod.h"
#include "Components/ArrowComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

AProgressCheckpoint::AProgressCheckpoint()
{
	PrimaryActorTick.bCanEverTick = false;

	SpawnCapsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("SpawnCapsule"));
	// Matches ALittleGodCharacter's capsule so the editor shows the real spawn footprint.
	SpawnCapsule->InitCapsuleSize(42.0f, 96.0f);
	SpawnCapsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SpawnCapsule->SetHiddenInGame(true);
	SpawnCapsule->ShapeColor = FColor(80, 200, 255);
	RootComponent = SpawnCapsule;

	FacingArrow = CreateDefaultSubobject<UArrowComponent>(TEXT("FacingArrow"));
	FacingArrow->SetupAttachment(SpawnCapsule);

	StoryFlag = CreateDefaultSubobject<UStoryFlagComponent>(TEXT("StoryFlag"));
}

void AProgressCheckpoint::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// Bound before BeginPlay so the component's initial (bInstant) broadcast is not missed.
	StoryFlag->OnStateChanged.AddDynamic(this, &AProgressCheckpoint::HandleStateChanged);
}

void AProgressCheckpoint::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StoryFlag->OnStateChanged.RemoveDynamic(this, &AProgressCheckpoint::HandleStateChanged);

	Super::EndPlay(EndPlayReason);
}

void AProgressCheckpoint::HandleStateChanged(bool bActive, bool bInstant)
{
	if (!bActive || bSaved)
	{
		return;
	}

	if (bInstant)
	{
		// A condition that already holds at level start was saved before the reload that restored it,
		// so only the level-start checkpoint saves here, and only on first entry into this level.
		if (StoryFlag->StateCondition.IsEmpty() && !HasCheckpointForCurrentLevel())
		{
			SaveHere();
		}
		return;
	}

	SaveHere();
}

bool AProgressCheckpoint::HasCheckpointForCurrentLevel() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UCheckpointSubsystem* Checkpoints = GameInstance ? GameInstance->GetSubsystem<UCheckpointSubsystem>() : nullptr;
	FCheckpointData Latest;
	if (!Checkpoints || !Checkpoints->GetLatestCheckpoint(Latest))
	{
		return false;
	}
	return Latest.LevelName == FName(*UGameplayStatics::GetCurrentLevelName(this, true));
}

void AProgressCheckpoint::SaveHere()
{
	UGameInstance* GameInstance = GetGameInstance();
	UCheckpointSubsystem* Checkpoints = GameInstance ? GameInstance->GetSubsystem<UCheckpointSubsystem>() : nullptr;
	if (!Checkpoints)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: CheckpointSubsystem not found; checkpoint not saved."), *GetName());
		return;
	}

	const FTransform SpawnTransform(FRotator(0.0f, GetActorRotation().Yaw, 0.0f), GetActorLocation());
	FName EffectiveId = CheckpointId;
	if (EffectiveId.IsNone())
	{
		const FString TrimmedCondition = StoryFlag ? StoryFlag->StateCondition.TrimStartAndEnd() : FString();
		EffectiveId = !TrimmedCondition.IsEmpty() ? FName(*TrimmedCondition) : GetFName();
	}
	if (Checkpoints->SaveCheckpoint(SpawnTransform, EffectiveId) != INDEX_NONE)
	{
		bSaved = true;
		if (UGameSettingsSubsystem* Settings = GameInstance->GetSubsystem<UGameSettingsSubsystem>())
		{
			Settings->PlayObjectiveCompleteSound();
		}
	}
}
