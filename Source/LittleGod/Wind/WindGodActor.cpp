// Copyright Epic Games, Inc. All Rights Reserved.

#include "Wind/WindGodActor.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "Wind/WindShipDirector.h"

DEFINE_LOG_CATEGORY_STATIC(LogWindGod, Log, All);

namespace
{
	float Smooth(float X)
	{
		X = FMath::Clamp(X, 0.0f, 1.0f);
		return X * X * (3.0f - 2.0f * X);
	}
}

AWindGodActor::AWindGodActor()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(SceneRoot);
	Pivot->SetRelativeLocation(FVector(0.0f, 0.0f, PivotHeight));

	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Pivot);
	Mesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Mesh->SetCastShadow(false);
	Mesh->bReceivesDecals = false;
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Mesh->bEnableUpdateRateOptimizations = false;
	Mesh->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -PivotHeight), FRotator(0.0f, MeshYaw, 0.0f));

	BreathNiagaraComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("BreathNiagaraComponent"));
	BreathNiagaraComponent->SetupAttachment(Pivot);
	BreathNiagaraComponent->SetRelativeLocation(FVector(110.0f, 0.0f, 20.0f));
	BreathNiagaraComponent->SetRelativeRotation(FRotator(0.0f, 0.0f, 0.0f));
	BreathNiagaraComponent->SetAutoActivate(false);
}

void AWindGodActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	Pivot->SetRelativeLocation(FVector(0.0f, 0.0f, PivotHeight));
	Mesh->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -PivotHeight), FRotator(0.0f, MeshYaw, 0.0f));
}

void AWindGodActor::BeginPlay()
{
	Super::BeginPlay();

	if (!Director)
	{
		Director = Cast<AWindShipDirector>(UGameplayStatics::GetActorOfClass(this, AWindShipDirector::StaticClass()));
	}

	if (Director)
	{
		AddTickPrerequisiteActor(Director);
		// The mesh reads the morph values during its own tick, so it must run after this actor sets them.
		Mesh->AddTickPrerequisiteActor(this);

		USceneComponent* EnvironmentRoot = Director->GetEnvironmentRoot();
		if (bAttachToEnvironment && EnvironmentRoot)
		{
			AttachToComponent(EnvironmentRoot, FAttachmentTransformRules::KeepWorldTransform);
		}
	}
	else
	{
		UE_LOG(LogWindGod, Warning, TEXT("%s: no AWindShipDirector in the level, the wind god stays idle."), *GetName());
	}

	if (BreathNiagaraComponent)
	{
		UNiagaraSystem* StreakSys = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Game/Chapters/Wind/NS_WindStreaks.NS_WindStreaks"));
		if (StreakSys)
		{
			BreathNiagaraComponent->SetAsset(StreakSys);
		}
		BreathNiagaraComponent->SetVariableVec3(TEXT("WindVelocity"), FVector(1400.0f, 0.0f, -120.0f));
		BreathNiagaraComponent->SetVariableVec3(TEXT("BoxSize"), FVector(60.0f, 60.0f, 60.0f));
	}
}

void AWindGodActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!IsValid(Director))
	{
		ApplyPose(0.0f, 0.0f, 0.0f);
		return;
	}

	const EGustPhase Phase = Director->GetCurrentGustPhase();
	const float Duration = Director->GetPhaseDuration(Phase);
	const float Elapsed = Duration - Director->GetRemainingPhaseTime();
	const float Alpha = Duration > 0.0f ? FMath::Clamp(Elapsed / Duration, 0.0f, 1.0f) : 1.0f;

	float Cheek = 0.0f;
	float Eyes = 0.0f;
	float Lean = 0.0f;

	switch (Phase)
	{
	case EGustPhase::Inhaling:
		Cheek = Smooth(Alpha);
		Lean = -InhaleLeanBackDeg * Alpha;
		break;
	case EGustPhase::Blowing:
	{
		// The watcher is off for exactly this phase, so the eyes finish opening as it ends: any mismatch then
		// errs toward the player still seeing the eyes open while the god cannot see.
		const float CloseTime = FMath::Min(EyeCloseTime, Duration * 0.5f);
		const float OpenTime = FMath::Min(EyeOpenTime, Duration * 0.5f);
		const float Remaining = Duration - Elapsed;
		Cheek = 1.0f - (1.0f - BlowEndCheek) * (1.0f - FMath::Square(1.0f - Alpha));
		Eyes = FMath::Min(FMath::Clamp(Elapsed / CloseTime, 0.0f, 1.0f), FMath::Clamp(Remaining / OpenTime, 0.0f, 1.0f));
		Lean = FMath::Lerp(-InhaleLeanBackDeg, BlowLeanForwardDeg, Smooth(Elapsed / FMath::Min(LeanSwingTime, Duration)));

		if (BreathNiagaraComponent)
		{
			const float Intensity = Director->GetCurrentGustIntensity();
			if (!BreathNiagaraComponent->IsActive())
			{
				BreathNiagaraComponent->Activate(true);
			}
			BreathNiagaraComponent->SetVisibility(true);
			BreathNiagaraComponent->SetVariableFloat(TEXT("SpawnRate"), FMath::Lerp(25.0f, 85.0f, Intensity));
		}
		break;
	}
	case EGustPhase::Subside:
		if (BreathNiagaraComponent && BreathNiagaraComponent->IsActive())
		{
			BreathNiagaraComponent->Deactivate();
		}
		Cheek = BlowEndCheek * (1.0f - Smooth(Alpha));
		Lean = BlowLeanForwardDeg * (1.0f - Smooth(Alpha));
		break;
	default:
		if (BreathNiagaraComponent && BreathNiagaraComponent->IsActive())
		{
			BreathNiagaraComponent->Deactivate();
		}
		break;
	}

	ApplyPose(Cheek, Eyes, Lean);
}

void AWindGodActor::ApplyPose(float Cheek, float Eyes, float LeanDeg)
{
	Mesh->SetMorphTarget(CheekMorph, Cheek);
	Mesh->SetMorphTarget(EyesMorph, Eyes);
	// Negative pitch tips the top toward +X.
	Pivot->SetRelativeRotation(FRotator(-LeanDeg, 0.0f, 0.0f));
	Pivot->SetRelativeScale3D(FVector(1.0f + PuffScale * Cheek));
}
