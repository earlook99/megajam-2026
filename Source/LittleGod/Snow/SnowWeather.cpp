// Copyright Epic Games, Inc. All Rights Reserved.

#include "Snow/SnowWeather.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "Story/StoryFlagComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogSnowWeather, Log, All);

namespace SnowWeatherParams
{
	// User parameters of NS_Snow.
	const FName FlakeCount(TEXT("FlakeCount"));
	const FName WrapCenter(TEXT("WrapCenter"));
	const FName SnowFade(TEXT("SnowFade"));
	const FName WindVelocity(TEXT("WindVelocity"));
	const FName FallDirection(TEXT("FallDirection"));
	const FName FallSpeed(TEXT("FallSpeed"));
	const FName Color(TEXT("Color"));
	const FName BoxSize(TEXT("BoxSize"));
	const FName SpriteSize(TEXT("SpriteSize"));
	const FName SpriteMaterial(TEXT("SpriteMaterial"));
	const FName Lifetime(TEXT("Lifetime"));
	const FName Turbulence(TEXT("Turbulence"));
	const FName CollideWithScene(TEXT("CollideWithScene"));

	// Flakes are spawned once and wrapped around the box, so they must never die of age.
	constexpr float FlakeLifetime = 1.0e7f;
}

ASnowWeather::ASnowWeather()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	// Activated in BeginPlay once its parameters are set, so no flake spawns with template defaults.
	SnowComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Snow"));
	SnowComponent->SetupAttachment(SceneRoot);
	SnowComponent->SetAutoActivate(false);

	StopFlag = CreateDefaultSubobject<UStoryFlagComponent>(TEXT("StopFlag"));
	StopFlag->StateCondition = TEXT("Snow_BodyPlaced,Snow_HeadPlaced,Snow_HatPlaced,Snow_NosePlaced");

#if WITH_EDITORONLY_DATA
	// It follows the player, so World Partition must not unload it with the cell it was placed in.
	bIsSpatiallyLoaded = false;
#endif
}

void ASnowWeather::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// Bound before BeginPlay so the component's initial (bInstant) broadcast is not missed.
	StopFlag->OnStateChanged.AddDynamic(this, &ASnowWeather::HandleStopStateChanged);
}

void ASnowWeather::BeginPlay()
{
	namespace P = SnowWeatherParams;

	SnowComponent->SetRelativeLocation(FVector(0.0f, 0.0f, BoxCenterHeight));
	if (FlakeMaterial)
	{
		SnowComponent->SetVariableMaterial(P::SpriteMaterial, FlakeMaterial);
	}
	SnowComponent->SetVariableInt(P::FlakeCount, FlakeCount);
	SnowComponent->SetVariableVec3(P::BoxSize, BoxSize);
	// Flakes always stay inside the box, so the bounds follow from it (padded by a flake) instead of the asset's fixed bounds.
	const FVector HalfExtent = BoxSize * 0.5f + FVector(FlakeSize.GetMax());
	SnowComponent->SetSystemFixedBounds(FBox(-HalfExtent, HalfExtent));
	SnowComponent->SetVariableVec2(P::SpriteSize, FlakeSize);
	SnowComponent->SetVariableVec3(P::FallDirection, FVector::DownVector);
	SnowComponent->SetVariableFloat(P::FallSpeed, FallSpeed);
	SnowComponent->SetVariableVec3(P::WindVelocity, Drift);
	SnowComponent->SetVariableFloat(P::Turbulence, Flutter);
	SnowComponent->SetVariableFloat(P::Lifetime, P::FlakeLifetime);
	SnowComponent->SetVariableLinearColor(P::Color, FLinearColor(1.0f, 1.0f, 1.0f, Opacity));
	// Collision would kill flakes, and the box is filled only once. Flakes below the ground are hidden by it anyway.
	SnowComponent->SetVariableBool(P::CollideWithScene, false);

	// The StopFlag component reports its initial state from inside Super::BeginPlay, which may already stop the snow.
	Super::BeginPlay();

	// The box is filled around the component when it activates, so it must be at the player first.
	FollowPlayer();
	SnowComponent->SetVariableFloat(P::SnowFade, SnowAlpha);
	if (SnowAlpha > 0.0f)
	{
		SnowComponent->Activate(true);
	}
}

void ASnowWeather::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopFlag->OnStateChanged.RemoveDynamic(this, &ASnowWeather::HandleStopStateChanged);

	Super::EndPlay(EndPlayReason);
}

void ASnowWeather::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	FollowPlayer();

	if (bStopping && SnowAlpha > 0.0f)
	{
		SnowAlpha = StopDuration > UE_KINDA_SMALL_NUMBER ? FMath::Max(SnowAlpha - DeltaSeconds / StopDuration, 0.0f) : 0.0f;
		// Ease out so the snowfall fades gently instead of cutting off.
		SnowComponent->SetVariableFloat(SnowWeatherParams::SnowFade, SnowAlpha * SnowAlpha);
		if (SnowAlpha <= 0.0f)
		{
			FinishSnow();
		}
	}
}

void ASnowWeather::FinishSnow()
{
	// The flakes never die on their own, so a plain Deactivate would keep them (invisible) forever.
	SnowComponent->DeactivateImmediate();
	// Nothing left to follow or fade.
	SetActorTickEnabled(false);
}

void ASnowWeather::FollowPlayer()
{
	if (bFollowPlayer)
	{
		if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			SetActorLocation(Pawn->GetActorLocation());
		}
	}

	SnowComponent->SetVariablePosition(SnowWeatherParams::WrapCenter, SnowComponent->GetComponentLocation());
}

void ASnowWeather::HandleStopStateChanged(bool bActive, bool bInstant)
{
	if (!bActive || bStopping)
	{
		return;
	}

	if (StopFlag->StateCondition.IsEmpty())
	{
		// An empty condition evaluates true, which would stop the snow at once.
		return;
	}

	UE_LOG(LogSnowWeather, Log, TEXT("%s: stop condition met (%s)."), *GetName(), *StopFlag->StateCondition);
	bStopping = true;

	if (bInstant)
	{
		// Restored from a checkpoint where the snow had already stopped.
		SnowAlpha = 0.0f;
		SnowComponent->SetVariableFloat(SnowWeatherParams::SnowFade, 0.0f);
		FinishSnow();
	}
}
