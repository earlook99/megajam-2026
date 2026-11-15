// Copyright Epic Games, Inc. All Rights Reserved.

#include "VFX/ScentTrailActor.h"
#include "Story/StoryStateSubsystem.h"
#include "Routine/RoutineComponent.h"
#include "Interaction/CarrySlot.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

AScentTrailActor::AScentTrailActor()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	ScentPuffInstances = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ScentPuffInstances"));
	ScentPuffInstances->SetupAttachment(SceneRoot);
	if (SphereFinder.Succeeded())
	{
		ScentPuffInstances->SetStaticMesh(SphereFinder.Object);
	}
	ScentPuffInstances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ScentPuffInstances->SetCastShadow(false);
	ScentPuffInstances->SetMobility(EComponentMobility::Movable);
}

void AScentTrailActor::BeginPlay()
{
	Super::BeginPlay();

	ResolveEndpoints();

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			Story->OnFlagChanged.AddDynamic(this, &AScentTrailActor::HandleStoryFlagChanged);
			bIsTrailActive = Story->EvaluateCondition(ActiveCondition);
		}
	}

	FadeAlpha = bIsTrailActive ? 1.0f : 0.0f;

	if (ScentPuffInstances)
	{
		ScentPuffInstances->ClearInstances();
		for (int32 i = 0; i < PuffCount; ++i)
		{
			ScentPuffInstances->AddInstance(FTransform::Identity);
		}
	}
}

void AScentTrailActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			Story->OnFlagChanged.RemoveDynamic(this, &AScentTrailActor::HandleStoryFlagChanged);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AScentTrailActor::HandleStoryFlagChanged(FName Flag, bool bNewValue)
{
	RefreshActiveState();
}

void AScentTrailActor::RefreshActiveState()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			bIsTrailActive = Story->EvaluateCondition(ActiveCondition);
		}
	}
}

void AScentTrailActor::ResolveEndpoints()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// 1. Resolve Kitchen Window Origin if not authored
	if (WindowOrigin.IsNearlyZero())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			const FString Name = It->GetName();
			if (Name.Contains(TEXT("Kitchen_Window"), ESearchCase::IgnoreCase) ||
				Name.Contains(TEXT("WindowSash"), ESearchCase::IgnoreCase))
			{
				WindowOrigin = It->GetActorLocation() + FVector(0.0f, 0.0f, 20.0f);
				break;
			}
		}

		if (WindowOrigin.IsNearlyZero())
		{
			for (TActorIterator<ACarrySlot> It(World); It; ++It)
			{
				if (It->GetOnPlacedEffect().Contains(TEXT("PotOnStove")))
				{
					WindowOrigin = It->GetActorLocation() + FVector(100.0f, 150.0f, 120.0f);
					break;
				}
			}
		}
	}

	// 2. Resolve Village Square / Kid A Target Destination if not authored
	if (TargetDestination.IsNearlyZero())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (URoutineComponent* Routine = It->FindComponentByClass<URoutineComponent>())
			{
				if (Routine->NpcId == FName(TEXT("KidA")))
				{
					TargetDestination = It->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);
					break;
				}
			}
		}

		if (TargetDestination.IsNearlyZero() && !WindowOrigin.IsNearlyZero())
		{
			TargetDestination = WindowOrigin + FVector(800.0f, -600.0f, -50.0f);
		}
	}
}

void AScentTrailActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const float TargetAlpha = bIsTrailActive ? 1.0f : 0.0f;
	FadeAlpha = FMath::FInterpTo(FadeAlpha, TargetAlpha, DeltaTime, 2.5f);

	if (FadeAlpha <= 0.001f)
	{
		if (ScentPuffInstances && ScentPuffInstances->IsVisible())
		{
			ScentPuffInstances->SetVisibility(false);
		}
		return;
	}

	if (ScentPuffInstances && !ScentPuffInstances->IsVisible())
	{
		ScentPuffInstances->SetVisibility(true);
	}

	TrailProgress += DeltaTime * FlowSpeed;
	if (TrailProgress > 1.0f)
	{
		TrailProgress -= 1.0f;
	}

	if (WindowOrigin.IsNearlyZero() || TargetDestination.IsNearlyZero())
	{
		ResolveEndpoints();
		if (WindowOrigin.IsNearlyZero() || TargetDestination.IsNearlyZero())
		{
			return;
		}
	}

	const FVector MidControl = FMath::Lerp(WindowOrigin, TargetDestination, 0.45f) + FVector(0.0f, 120.0f, 90.0f);

	const int32 Count = ScentPuffInstances ? ScentPuffInstances->GetInstanceCount() : 0;
	for (int32 i = 0; i < Count; ++i)
	{
		const float NormalizedIndex = static_cast<float>(i) / static_cast<float>(Count);
		float T = FMath::Frac(NormalizedIndex + TrailProgress);

		// Quadratic Bezier interpolation from WindowOrigin -> MidControl -> TargetDestination
		const float OneMinusT = 1.0f - T;
		FVector Pos = OneMinusT * OneMinusT * WindowOrigin + 2.0f * OneMinusT * T * MidControl + T * T * TargetDestination;

		// Gentle sinusoidal aroma wave
		const float Wave = FMath::Sin(T * 8.0f * PI + TrailProgress * 4.0f * PI);
		Pos.Z += Wave * WaveAmplitude * (1.0f - T * 0.5f);
		Pos.Y += FMath::Cos(T * 6.0f * PI) * (WaveAmplitude * 0.6f);

		// Size expands as scent disperses, tapering off at the ends
		const float ShapeEnvelope = FMath::Sin(T * PI);
		const float BaseScale = FMath::Lerp(0.12f, 0.45f, T) * ShapeEnvelope * FadeAlpha;
		const FVector Scale(BaseScale, BaseScale, BaseScale * 0.8f);

		const FTransform PuffTransform(FRotator(0.0f, T * 360.0f, 0.0f), Pos, Scale);
		ScentPuffInstances->UpdateInstanceTransform(i, PuffTransform, true, false);
	}

	if (ScentPuffInstances)
	{
		ScentPuffInstances->MarkRenderStateDirty();
	}
}

