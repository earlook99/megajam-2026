// Copyright Epic Games, Inc. All Rights Reserved.

#include "Wind/WindShipDirector.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/CameraShakeBase.h"
#include "Routine/RoutineSubsystem.h"
#include "Suspicion/SkyWatcher.h"
#include "UObject/ConstructorHelpers.h"

AWindShipDirector::AWindShipDirector()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	EnvironmentRoot = CreateDefaultSubobject<USceneComponent>(TEXT("EnvironmentRoot"));
	EnvironmentRoot->SetupAttachment(RootComponent);

	TempSeaPlane = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TempSeaPlane"));
	TempSeaPlane->SetupAttachment(EnvironmentRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMeshFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PlaneMeshFinder.Succeeded())
	{
		TempSeaPlane->SetStaticMesh(PlaneMeshFinder.Object);
	}

	// Default placement: underneath the deck, large enough to cover the horizon
	TempSeaPlane->SetRelativeLocation(FVector(0.0f, 0.0f, -150.0f));
	TempSeaPlane->SetRelativeScale3D(FVector(600.0f, 600.0f, 1.0f));
	TempSeaPlane->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
}

void AWindShipDirector::BeginPlay()
{
	Super::BeginPlay();

	// If SkyWatcher wasn't manually set, attempt to find one in the world
	if (!SkyWatcher)
	{
		SkyWatcher = Cast<ASkyWatcher>(UGameplayStatics::GetActorOfClass(this, ASkyWatcher::StaticClass()));
	}

	// Initialize phase
	const double InitialClock = GetCurrentClockTime();
	UpdateGustPhase(InitialClock);
}

void AWindShipDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Restore SkyWatcher if we modified it
	if (bAutoToggleWatcher && SkyWatcher)
	{
		SkyWatcher->SetWatcherActive(true);
	}

	Super::EndPlay(EndPlayReason);
}

void AWindShipDirector::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const double ClockTime = GetCurrentClockTime();

	UpdateGustPhase(ClockTime);
	UpdateEnvironmentRocking(ClockTime, DeltaTime);
	UpdateCameraShake(DeltaTime);

	OnGustIntensityChanged.Broadcast(CurrentIntensity);
}

double AWindShipDirector::GetCurrentClockTime() const
{
	if (const UWorld* World = GetWorld())
	{
		if (const URoutineSubsystem* RoutineSub = World->GetSubsystem<URoutineSubsystem>())
		{
			return RoutineSub->GetClockTime();
		}
		return World->GetTimeSeconds();
	}
	return 0.0;
}

float AWindShipDirector::GetCycleDuration() const
{
	return FMath::Max(1.0f, CalmDuration + InhaleDuration + BlowingDuration + SubsideDuration);
}

float AWindShipDirector::GetRemainingPhaseTime() const
{
	const float InhaleStart = CalmDuration;
	const float BlowStart = InhaleStart + InhaleDuration;
	const float SubsideStart = BlowStart + BlowingDuration;
	const float TotalDuration = SubsideStart + SubsideDuration;

	const float TimeInCycle = static_cast<float>(CurrentCycleTime);

	switch (CurrentPhase)
	{
	case EGustPhase::Calm:
		return FMath::Max(0.0f, InhaleStart - TimeInCycle);
	case EGustPhase::Inhaling:
		return FMath::Max(0.0f, BlowStart - TimeInCycle);
	case EGustPhase::Blowing:
		return FMath::Max(0.0f, SubsideStart - TimeInCycle);
	case EGustPhase::Subside:
		return FMath::Max(0.0f, TotalDuration - TimeInCycle);
	default:
		return 0.0f;
	}
}

void AWindShipDirector::UpdateGustPhase(double ClockTime)
{
	const float TotalDuration = GetCycleDuration();
	double ModTime = FMath::Fmod(ClockTime + static_cast<double>(CycleOffset), static_cast<double>(TotalDuration));
	if (ModTime < 0.0)
	{
		ModTime += TotalDuration;
	}
	CurrentCycleTime = ModTime;

	const float TimeInCycle = static_cast<float>(CurrentCycleTime);

	const float InhaleStart = CalmDuration;
	const float BlowStart = InhaleStart + InhaleDuration;
	const float SubsideStart = BlowStart + BlowingDuration;

	EGustPhase TargetPhase = EGustPhase::Calm;
	float TargetIntensity = 0.0f;

	if (TimeInCycle < InhaleStart)
	{
		TargetPhase = EGustPhase::Calm;
		TargetIntensity = 0.0f;
	}
	else if (TimeInCycle < BlowStart)
	{
		TargetPhase = EGustPhase::Inhaling;
		const float Alpha = (InhaleDuration > KINDA_SMALL_NUMBER) ? ((TimeInCycle - InhaleStart) / InhaleDuration) : 1.0f;
		TargetIntensity = FMath::Clamp(Alpha, 0.0f, 1.0f);
	}
	else if (TimeInCycle < SubsideStart)
	{
		TargetPhase = EGustPhase::Blowing;
		TargetIntensity = 1.0f;
	}
	else
	{
		TargetPhase = EGustPhase::Subside;
		const float Alpha = (SubsideDuration > KINDA_SMALL_NUMBER) ? ((TimeInCycle - SubsideStart) / SubsideDuration) : 1.0f;
		TargetIntensity = FMath::Clamp(1.0f - Alpha, 0.0f, 1.0f);
	}

	CurrentIntensity = TargetIntensity;

	if (CurrentPhase != TargetPhase)
	{
		TransitionToPhase(TargetPhase);
	}
}

void AWindShipDirector::TransitionToPhase(EGustPhase NewPhase)
{
	const EGustPhase OldPhase = CurrentPhase;
	CurrentPhase = NewPhase;

	// Handle Wind God eye closing / opening via SkyWatcher
	if (bAutoToggleWatcher && SkyWatcher)
	{
		if (NewPhase == EGustPhase::Blowing)
		{
			SkyWatcher->SetWatcherActive(false);
		}
		else if (OldPhase == EGustPhase::Blowing)
		{
			SkyWatcher->SetWatcherActive(true);
		}
	}

	OnGustPhaseChanged.Broadcast(NewPhase, OldPhase);
	ReceiveOnGustPhaseChanged(NewPhase, OldPhase);
}

void AWindShipDirector::UpdateEnvironmentRocking(double ClockTime, float DeltaTime)
{
	const float TimeF = static_cast<float>(ClockTime);

	// Primary calm water harmonic wave (dual sine waves for natural sway)
	const float CalmWaveRoll = CalmRollAngle * FMath::Sin(TimeF * CalmRollSpeed * TWO_PI)
		+ (CalmRollAngle * 0.35f) * FMath::Sin(TimeF * CalmRollSpeed * 1.63f * TWO_PI + 1.1f);

	const float CalmWavePitch = CalmPitchAngle * FMath::Cos(TimeF * CalmPitchSpeed * TWO_PI)
		+ (CalmPitchAngle * 0.30f) * FMath::Cos(TimeF * CalmPitchSpeed * 1.41f * TWO_PI + 0.7f);

	// High energy turbulent gust wave scaled by CurrentIntensity
	const float GustWaveRoll = BlowingAdditionalRollAngle * CurrentIntensity * FMath::Sin(TimeF * BlowingRollSpeed * TWO_PI + 0.3f);
	const float GustWavePitch = BlowingAdditionalPitchAngle * CurrentIntensity * FMath::Cos(TimeF * BlowingPitchSpeed * TWO_PI + 1.8f);

	const float TotalRoll = CalmWaveRoll + GustWaveRoll;
	const float TotalPitch = CalmWavePitch + GustWavePitch;

	CurrentEnvironmentRotation = FRotator(TotalPitch, 0.0f, TotalRoll);

	if (EnvironmentRoot)
	{
		EnvironmentRoot->SetRelativeRotation(CurrentEnvironmentRotation);
	}
}

void AWindShipDirector::UpdateCameraShake(float DeltaTime)
{
	if (!RockingCameraShakeClass)
	{
		return;
	}

	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}

	// Trigger camera shake scaled by intensity during blow/inhale
	const float CurrentShakeScale = CalmShakeScale + (BlowingShakeScale - CalmShakeScale) * CurrentIntensity;
	if (CurrentShakeScale > 0.01f)
	{
		PC->PlayerCameraManager->StartCameraShake(RockingCameraShakeClass, CurrentShakeScale);
	}
}

FRotator AWindShipDirector::GetCurrentShipTilt() const
{
	// Environment tilting +Roll causes perceived deck tilt of -Roll
	return FRotator(-CurrentEnvironmentRotation.Pitch, 0.0f, -CurrentEnvironmentRotation.Roll);
}

void AWindShipDirector::GetCurrentRollPitch(float& OutRollDegrees, float& OutPitchDegrees) const
{
	OutRollDegrees = -CurrentEnvironmentRotation.Roll;
	OutPitchDegrees = -CurrentEnvironmentRotation.Pitch;
}

FVector AWindShipDirector::GetTiltGravityDirection() const
{
	const FRotator ShipTilt = GetCurrentShipTilt();
	const FVector DownInShipSpace = ShipTilt.UnrotateVector(FVector::DownVector);

	// Project lateral slide direction onto the deck's horizontal plane
	FVector LateralSlide(DownInShipSpace.X, DownInShipSpace.Y, 0.0f);
	if (LateralSlide.IsNearlyZero())
	{
		return FVector::ZeroVector;
	}
	return LateralSlide.GetSafeNormal();
}

