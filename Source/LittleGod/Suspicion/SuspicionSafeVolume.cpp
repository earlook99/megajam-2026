// Copyright Epic Games, Inc. All Rights Reserved.

#include "Suspicion/SuspicionSafeVolume.h"
#include "Suspicion/SuspicionSubsystem.h"
#include "Components/BoxComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

ASuspicionSafeVolume::ASuspicionSafeVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	VolumeBox = CreateDefaultSubobject<UBoxComponent>(TEXT("VolumeBox"));
	SetRootComponent(VolumeBox);
	VolumeBox->SetBoxExtent(FVector(200.0f, 200.0f, 150.0f));
	VolumeBox->SetCollisionProfileName(UCollisionProfile::CustomCollisionProfileName);
	VolumeBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	VolumeBox->SetCollisionObjectType(ECC_WorldDynamic);
	VolumeBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	VolumeBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	VolumeBox->SetGenerateOverlapEvents(true);
}

void ASuspicionSafeVolume::BeginPlay()
{
	Super::BeginPlay();

	if (VolumeBox)
	{
		VolumeBox->OnComponentBeginOverlap.AddDynamic(this, &ASuspicionSafeVolume::HandleBoxBeginOverlap);
		VolumeBox->OnComponentEndOverlap.AddDynamic(this, &ASuspicionSafeVolume::HandleBoxEndOverlap);

		if (const UWorld* World = GetWorld())
		{
			if (const APlayerController* PC = World->GetFirstPlayerController())
			{
				if (const APawn* PlayerPawn = PC->GetPawn())
				{
					bPlayerInside = VolumeBox->IsOverlappingActor(PlayerPawn);
					SyncSafeZoneRegistration();
				}
			}
		}
	}
}

void ASuspicionSafeVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (VolumeBox)
	{
		VolumeBox->OnComponentBeginOverlap.RemoveDynamic(this, &ASuspicionSafeVolume::HandleBoxBeginOverlap);
		VolumeBox->OnComponentEndOverlap.RemoveDynamic(this, &ASuspicionSafeVolume::HandleBoxEndOverlap);
	}

	bPlayerInside = false;
	SyncSafeZoneRegistration();

	Super::EndPlay(EndPlayReason);
}

void ASuspicionSafeVolume::HandleBoxBeginOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (IsPlayerPawn(OtherActor))
	{
		bPlayerInside = true;
		SyncSafeZoneRegistration();
	}
}

void ASuspicionSafeVolume::HandleBoxEndOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex)
{
	if (IsPlayerPawn(OtherActor))
	{
		bPlayerInside = false;
		SyncSafeZoneRegistration();
	}
}

void ASuspicionSafeVolume::SyncSafeZoneRegistration()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	USuspicionSubsystem* SuspicionSubsystem = World->GetSubsystem<USuspicionSubsystem>();
	const bool bShouldBeActive = bVolumeEnabled && bPlayerInside;

	if (SuspicionSubsystem)
	{
		if (bShouldBeActive)
		{
			SuspicionSubsystem->RegisterSafeZoneSource(this);
		}
		else
		{
			SuspicionSubsystem->UnregisterSafeZoneSource(this);
		}
	}

	FTimerManager& TimerManager = World->GetTimerManager();
	if (bShouldBeActive && bDecaySuspicionInside && DecayRatePerSecond > 0.0f)
	{
		if (!TimerManager.IsTimerActive(DecayTimerHandle))
		{
			TimerManager.SetTimer(
				DecayTimerHandle,
				this,
				&ASuspicionSafeVolume::ApplyDecayTick,
				DecayInterval,
				true
			);
		}
	}
	else
	{
		TimerManager.ClearTimer(DecayTimerHandle);
	}
}

void ASuspicionSafeVolume::ApplyDecayTick()
{
	if (!bVolumeEnabled || !bPlayerInside || !bDecaySuspicionInside || DecayRatePerSecond <= 0.0f)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		if (USuspicionSubsystem* SuspicionSubsystem = World->GetSubsystem<USuspicionSubsystem>())
		{
			SuspicionSubsystem->AddSuspicion(-DecayRatePerSecond * DecayInterval);
		}
	}
}

bool ASuspicionSafeVolume::IsPlayerPawn(const AActor* Actor)
{
	const APawn* Pawn = Cast<APawn>(Actor);
	return Pawn && Pawn->IsPlayerControlled();
}

void ASuspicionSafeVolume::SetVolumeEnabled(bool bNewEnabled)
{
	if (bVolumeEnabled == bNewEnabled)
	{
		return;
	}

	bVolumeEnabled = bNewEnabled;
	SyncSafeZoneRegistration();
}

