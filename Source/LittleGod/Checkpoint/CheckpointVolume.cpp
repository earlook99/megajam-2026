// Copyright Epic Games, Inc. All Rights Reserved.

#include "Checkpoint/CheckpointVolume.h"
#include "Checkpoint/CheckpointSubsystem.h"
#include "Components/BoxComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"

ACheckpointVolume::ACheckpointVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	BoxComponent = CreateDefaultSubobject<UBoxComponent>(TEXT("BoxComponent"));
	RootComponent = BoxComponent;

	BoxComponent->SetBoxExtent(FVector(200.0f, 200.0f, 200.0f));
	BoxComponent->SetCollisionProfileName(FName("OverlapAllDynamic"));
	BoxComponent->SetGenerateOverlapEvents(true);
	BoxComponent->OnComponentBeginOverlap.AddDynamic(this, &ACheckpointVolume::OnBoxBeginOverlap);
}

FName ACheckpointVolume::GetEffectiveCheckpointId() const
{
	return CheckpointId.IsNone() ? GetFName() : CheckpointId;
}

void ACheckpointVolume::OnBoxBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (bTriggerOnce && bHasTriggered)
	{
		return;
	}

	APawn* PlayerPawn = Cast<APawn>(OtherActor);
	if (!PlayerPawn || !PlayerPawn->IsPlayerControlled())
	{
		return;
	}

	UGameInstance* GameInstance = GetGameInstance();
	UCheckpointSubsystem* CheckpointSubsystem = GameInstance ? GameInstance->GetSubsystem<UCheckpointSubsystem>() : nullptr;
	if (!CheckpointSubsystem)
	{
		return;
	}

	const FName EffectiveId = GetEffectiveCheckpointId();

	// If the player was just spawned inside this volume as part of restoring this checkpoint,
	// mark it triggered (for one-shot volumes) without saving a redundant duplicate entry.
	if (CheckpointSubsystem->ConsumeRestoredOverlapGuard(EffectiveId, PlayerPawn->GetActorLocation()))
	{
		if (bTriggerOnce)
		{
			bHasTriggered = true;
		}
		return;
	}

	const int32 SavedIndex = CheckpointSubsystem->SaveCheckpointForActor(PlayerPawn, EffectiveId);
	if (SavedIndex != INDEX_NONE)
	{
		bHasTriggered = true;
		K2_OnCheckpointTriggered(PlayerPawn, SavedIndex);
	}
}

