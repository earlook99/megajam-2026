// Copyright Epic Games, Inc. All Rights Reserved.

#include "Snow/SnowWeather.h"
#include "Components/SceneComponent.h"
#include "Components/AudioComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "Engine/GameInstance.h"
#include "Story/StoryFlagComponent.h"
#include "Story/StoryStateSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogSnowWeather, Log, All);

namespace SnowWeatherParams
{
	// User parameters of NS_Snow.
	const FName FlakeCount(TEXT("FlakeCount"));
	const FName WrapCenter(TEXT("WrapCenter"));
	const FName SnowFade(TEXT("SnowFade"));
	const FName SnowDensity(TEXT("SnowDensity"));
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

	AmbienceAudioComponent = CreateDefaultSubobject<UAudioComponent>(TEXT("AmbienceAudioComponent"));
	AmbienceAudioComponent->SetupAttachment(SceneRoot);
	AmbienceAudioComponent->bAutoActivate = false;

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

	if (AmbienceAudioComponent)
	{
		USoundBase* WindSound = WinterWindSound ? WinterWindSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Snow_WinterWind.SFX_Snow_WinterWind"));
		if (WindSound)
		{
			AmbienceAudioComponent->SetSound(WindSound);
			AmbienceAudioComponent->FadeIn(2.0f);
		}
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

	if (UStoryStateSubsystem* Story = GetGameInstance() ? GetGameInstance()->GetSubsystem<UStoryStateSubsystem>() : nullptr)
	{
		Story->OnFlagChanged.AddDynamic(this, &ASnowWeather::HandleFlagChanged);
		BoundStory = Story;
	}
	// Starts at the stage the flags already reached, so a checkpoint reload shows the thinned snowfall at once.
	Density = DensityFrom = DensityTarget = GetStageDensity();
	DensityBlendElapsed = ThinBlendSeconds;
	SnowComponent->SetVariableFloat(P::SnowDensity, Density);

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
	if (UStoryStateSubsystem* Story = BoundStory.Get())
	{
		Story->OnFlagChanged.RemoveDynamic(this, &ASnowWeather::HandleFlagChanged);
	}
	BoundStory.Reset();

	Super::EndPlay(EndPlayReason);
}

void ASnowWeather::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	FollowPlayer();

	if (DensityBlendElapsed < ThinBlendSeconds)
	{
		DensityBlendElapsed += DeltaSeconds;
		const float Alpha = FMath::Clamp(DensityBlendElapsed / ThinBlendSeconds, 0.0f, 1.0f);
		Density = FMath::Lerp(DensityFrom, DensityTarget, FMath::SmoothStep(0.0f, 1.0f, Alpha));
		SnowComponent->SetVariableFloat(SnowWeatherParams::SnowDensity, Density);
	}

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

	if (AmbienceAudioComponent && AmbienceAudioComponent->IsPlaying())
	{
		AmbienceAudioComponent->FadeOut(3.0f, 0.0f);
	}

	if (!bInstant)
	{
		USoundBase* Melt = SnowMeltSound ? SnowMeltSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Notify_Objective.SFX_Notify_Objective"));
		if (Melt)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Melt, GetActorLocation());
		}
	}
	else
	{
		// Restored from a checkpoint where the snow had already stopped.
		SnowAlpha = 0.0f;
		SnowComponent->SetVariableFloat(SnowWeatherParams::SnowFade, 0.0f);
		FinishSnow();
	}
}

void ASnowWeather::HandleFlagChanged(FName Flag, bool bNewValue)
{
	const float NewTarget = GetStageDensity();
	if (FMath::IsNearlyEqual(NewTarget, DensityTarget))
	{
		return;
	}

	// Start from what is shown now, so a step during a running blend does not jump.
	DensityFrom = Density;
	DensityTarget = NewTarget;
	DensityBlendElapsed = 0.0f;
	if (ThinBlendSeconds <= 0.0f)
	{
		Density = DensityTarget;
		SnowComponent->SetVariableFloat(SnowWeatherParams::SnowDensity, Density);
	}
}

float ASnowWeather::GetStageDensity() const
{
	const UStoryStateSubsystem* Story = BoundStory.Get();
	if (!Story || DensityStages.IsEmpty())
	{
		return 1.0f;
	}

	int32 Held = 0;
	for (const FString& Condition : ThinConditions)
	{
		// An empty or blank condition evaluates to true, which would shift every stage up by one.
		if (!Condition.TrimStartAndEnd().IsEmpty() && Story->EvaluateCondition(Condition))
		{
			++Held;
		}
	}
	return FMath::Clamp(DensityStages[FMath::Min(Held, DensityStages.Num() - 1)], 0.0f, 1.0f);
}
