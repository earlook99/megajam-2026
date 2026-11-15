// Copyright Epic Games, Inc. All Rights Reserved.

#include "Wind/WindShipDirector.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/CameraShakeBase.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Routine/RoutineSubsystem.h"
#include "Suspicion/SkyWatcher.h"
#include "Story/StoryFlagComponent.h"
#include "UI/InstructionSubsystem.h"
#include "UObject/ConstructorHelpers.h"

namespace WindSeaSwell
{
	// Mirror of the swell entries (indices 4-5) of the wave table in M_WindSea's WindSeaWPO and WindSeaColor
	// Custom nodes. Keep them in sync, or the deck rocks out of step with the rendered swells.
	constexpr int32 FirstWaveIndex = 4;
	constexpr float Lengths[] = { 14000.0f, 9000.0f };
	constexpr float Weights[] = { 0.6f, 0.4f };
	constexpr float AngleOffsets[] = { 0.12f, -0.30f };
	constexpr float PhaseStep = 1.7f;
	constexpr float Gravity = 980.0f;
}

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

	CalmFlag = CreateDefaultSubobject<UStoryFlagComponent>(TEXT("CalmFlag"));
	CalmFlag->StateCondition = TEXT("Wind_SailLowered,Wind_CompassLit,Wind_LeakPlugged");
}

void AWindShipDirector::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// Bound before BeginPlay so the component's initial (bInstant) broadcast is not missed.
	CalmFlag->OnStateChanged.AddDynamic(this, &AWindShipDirector::HandleCalmStateChanged);
}

void AWindShipDirector::HandleCalmStateChanged(bool bActive, bool bInstant)
{
	if (!bActive || bCalming)
	{
		return;
	}

	if (CalmFlag->StateCondition.IsEmpty())
	{
		// An empty condition evaluates true, which would calm the storm at once.
		return;
	}

	bCalming = true;
	CalmStartIntensity = CurrentIntensity;
	if (bInstant)
	{
		StormAlpha = 0.0f;
	}
}

void AWindShipDirector::BeginPlay()
{
	Super::BeginPlay();

	// If SkyWatcher wasn't manually set, attempt to find one in the world
	if (!SkyWatcher)
	{
		SkyWatcher = Cast<ASkyWatcher>(UGameplayStatics::GetActorOfClass(this, ASkyWatcher::StaticClass()));
	}

	CacheSeaSwellParameters();

	// Initialize phase
	const double InitialClock = GetCurrentClockTime();
	UpdateGustPhase(InitialClock);

	// Show Wind Chapter control / suspicion rule instruction shortly after level start
	if (UWorld* World = GetWorld())
	{
		FTimerHandle InstructionTimerHandle;
		World->GetTimerManager().SetTimer(InstructionTimerHandle, [this]()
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

void AWindShipDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CalmFlag->OnStateChanged.RemoveDynamic(this, &AWindShipDirector::HandleCalmStateChanged);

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

	if (bCalming && StormAlpha > 0.0f)
	{
		StormAlpha = CalmDownDuration > UE_KINDA_SMALL_NUMBER ? FMath::Max(0.0f, StormAlpha - DeltaTime / CalmDownDuration) : 0.0f;
	}

	UpdateGustPhase(ClockTime);
	UpdateSeaTime(DeltaTime);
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
	if (bCalming)
	{
		// The calm never ends, so there is no next phase to count down to.
		return 0.0f;
	}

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

float AWindShipDirector::GetPhaseDuration(EGustPhase Phase) const
{
	switch (Phase)
	{
	case EGustPhase::Calm:
		return CalmDuration;
	case EGustPhase::Inhaling:
		return InhaleDuration;
	case EGustPhase::Blowing:
		return BlowingDuration;
	case EGustPhase::Subside:
		return SubsideDuration;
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

	if (bCalming)
	{
		TargetPhase = EGustPhase::Calm;
		TargetIntensity = CalmStartIntensity * StormAlpha;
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
	const float CalmSwayScale = FMath::Lerp(CalmedRockingScale, 1.0f, StormAlpha);
	const float CalmWaveRoll = (CalmRollAngle * FMath::Sin(TimeF * CalmRollSpeed * TWO_PI)
		+ (CalmRollAngle * 0.35f) * FMath::Sin(TimeF * CalmRollSpeed * 1.63f * TWO_PI + 1.1f)) * CalmSwayScale;

	const float CalmWavePitch = (CalmPitchAngle * FMath::Cos(TimeF * CalmPitchSpeed * TWO_PI)
		+ (CalmPitchAngle * 0.30f) * FMath::Cos(TimeF * CalmPitchSpeed * 1.41f * TWO_PI + 0.7f)) * CalmSwayScale;

	// High energy turbulent gust wave scaled by CurrentIntensity
	const float GustWaveRoll = BlowingAdditionalRollAngle * CurrentIntensity * FMath::Sin(TimeF * BlowingRollSpeed * TWO_PI + 0.3f);
	const float GustWavePitch = BlowingAdditionalPitchAngle * CurrentIntensity * FMath::Cos(TimeF * BlowingPitchSpeed * TWO_PI + 1.8f);

	// The deck rides the long swells. The environment turns by the inverse of the deck tilt, so the swell term is
	// subtracted. Positive dh/dx lifts the bow (+Pitch); positive dh/dy lifts the +Y side, which is -Roll in
	// Unreal's rotator convention.
	const FVector2D SwellSlope = ComputeSwellSlopeAtShip();
	const float SwellDeckPitch = FMath::RadiansToDegrees(FMath::Atan(static_cast<float>(SwellSlope.X))) * SwellRockingResponse;
	const float SwellDeckRoll = -FMath::RadiansToDegrees(FMath::Atan(static_cast<float>(SwellSlope.Y))) * SwellRockingResponse;

	const float TotalRoll = CalmWaveRoll + GustWaveRoll - SwellDeckRoll;
	const float TotalPitch = CalmWavePitch + GustWavePitch - SwellDeckPitch;

	CurrentEnvironmentRotation = FRotator(TotalPitch, 0.0f, TotalRoll);

	if (EnvironmentRoot)
	{
		EnvironmentRoot->SetRelativeRotation(CurrentEnvironmentRotation);
	}
}

void AWindShipDirector::CacheSeaSwellParameters()
{
	CalmSwellHeight = 0.0f;
	StormSwellHeight = 0.0f;

	const UMaterialInterface* SeaMaterial = TempSeaPlane ? TempSeaPlane->GetMaterial(0) : nullptr;
	if (!SeaMaterial)
	{
		return;
	}

	auto ReadScalar = [SeaMaterial](FName ParameterName, float& OutValue)
	{
		float Value = 0.0f;
		if (SeaMaterial->GetScalarParameterValue(FMaterialParameterInfo(ParameterName), Value))
		{
			OutValue = Value;
			return true;
		}
		return false;
	};

	// A sea without swell parameters (the engine placeholder plane) leaves the heights at zero, so only the
	// sine rocking remains.
	ReadScalar(TEXT("CalmSwellHeight"), CalmSwellHeight);
	ReadScalar(TEXT("StormSwellHeight"), StormSwellHeight);
	ReadScalar(TEXT("WaveScale"), SeaWaveScale);
	ReadScalar(TEXT("WaveSpeed"), SeaWaveSpeed);
	ReadScalar(TEXT("WindAngle"), SeaWindAngle);
}

void AWindShipDirector::UpdateSeaTime(float DeltaTime)
{
	SeaTime += DeltaTime;

	if (SeaParameterCollection)
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, SeaParameterCollection, SeaTimeParameterName, static_cast<float>(SeaTime));
	}
}

FVector2D AWindShipDirector::ComputeSwellSlopeAtShip() const
{
	// Same amplitude, wavenumber and deep-water dispersion as the material, evaluated at the ship (the local
	// origin), where the per-wave distance fade is 1. Horizontal Gerstner displacement is ignored, as in the
	// material's heave term.
	const double SwellAmp = FMath::Lerp(CalmSwellHeight, StormSwellHeight, CurrentIntensity);
	const double LengthScale = FMath::Max(SeaWaveScale, 0.01f);
	const double BaseAngle = FMath::DegreesToRadians(static_cast<double>(SeaWindAngle));

	FVector2D Slope = FVector2D::ZeroVector;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(WindSeaSwell::Lengths); ++Index)
	{
		const double K = UE_DOUBLE_TWO_PI / (WindSeaSwell::Lengths[Index] * LengthScale);
		const double W = FMath::Sqrt(WindSeaSwell::Gravity * K) * SeaWaveSpeed;
		const double Phase = -W * SeaTime + (WindSeaSwell::FirstWaveIndex + Index) * WindSeaSwell::PhaseStep;
		const double Angle = BaseAngle + WindSeaSwell::AngleOffsets[Index];
		const double SlopeAlongWave = SwellAmp * WindSeaSwell::Weights[Index] * K * FMath::Cos(Phase);
		Slope += FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * SlopeAlongWave;
	}
	return Slope;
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
	const float CurrentShakeScale = (CalmShakeScale + (BlowingShakeScale - CalmShakeScale) * CurrentIntensity) * StormAlpha;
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

