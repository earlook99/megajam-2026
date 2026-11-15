// Copyright Epic Games, Inc. All Rights Reserved.

#include "Wind/WindWeather.h"
#include "Components/LightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/DirectionalLight.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Engine/GameInstance.h"
#include "UI/GameSettingsSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogWindWeather, Log, All);

namespace WindWeatherParams
{
	// User parameters of NS_Precipitation, NS_WindStreaks and NS_WindLightning.
	const FName SpawnRate(TEXT("SpawnRate"));
	const FName WindVelocity(TEXT("WindVelocity"));
	const FName FallDirection(TEXT("FallDirection"));
	const FName FallSpeed(TEXT("FallSpeed"));
	const FName Color(TEXT("Color"));
	const FName BoxSize(TEXT("BoxSize"));
	const FName SpriteSize(TEXT("SpriteSize"));
	const FName SpriteMaterial(TEXT("SpriteMaterial"));
	const FName Gravity(TEXT("Gravity"));
	const FName Lifetime(TEXT("Lifetime"));
	const FName FadeOverLife(TEXT("FadeOverLife"));
	const FName GrowOverLife(TEXT("GrowOverLife"));
	const FName Turbulence(TEXT("Turbulence"));
	const FName CollideWithScene(TEXT("CollideWithScene"));

	constexpr float SprayWindScale = 0.8f;
	constexpr float SprayTurbulence = 150.0f;
	constexpr float StreakSpeedScale = 0.9f;
	constexpr float SmallStrikeDistanceScale = 1.6f;
	constexpr float BigBoltHeight = 2500.0f;
	constexpr float SmallBoltHeight = 3500.0f;
}

AWindWeather::AWindWeather()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	// Activated in BeginPlay once their parameters are set, so no particle spawns with template defaults.
	RainComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Rain"));
	RainComponent->SetupAttachment(SceneRoot);
	RainComponent->SetAutoActivate(false);

	SprayComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Spray"));
	SprayComponent->SetupAttachment(SceneRoot);
	SprayComponent->SetAutoActivate(false);

	StreakComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Streaks"));
	StreakComponent->SetupAttachment(SceneRoot);
	StreakComponent->SetAutoActivate(false);

	AmbienceAudioComponent = CreateDefaultSubobject<UAudioComponent>(TEXT("AmbienceAudioComponent"));
	AmbienceAudioComponent->SetupAttachment(SceneRoot);
	AmbienceAudioComponent->bAutoActivate = false;
}

void AWindWeather::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	const FVector LocalWind = WindDirection.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	RainComponent->SetRelativeLocation(FVector(0.0f, 0.0f, RainHeight));
	// The spray box is long along the rail, so it is turned to face the wind.
	SprayComponent->SetRelativeLocationAndRotation(-LocalWind * SprayUpwindOffset, FRotator(0.0f, LocalWind.Rotation().Yaw, 0.0f));
	StreakComponent->SetRelativeLocation(FVector(0.0f, 0.0f, StreakHeight));
}

void AWindWeather::BeginPlay()
{
	Super::BeginPlay();

	if (!Director)
	{
		Director = Cast<AWindShipDirector>(UGameplayStatics::GetActorOfClass(this, AWindShipDirector::StaticClass()));
	}

	if (Director)
	{
		AddTickPrerequisiteActor(Director);
	}
	else
	{
		UE_LOG(LogWindWeather, Warning, TEXT("%s: no AWindShipDirector in the level, weather stays idle."), *GetName());
	}

	if (AmbienceAudioComponent)
	{
		USoundBase* AmbSound = AmbienceLoopSound ? AmbienceLoopSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Wind_AmbStorm.SFX_Wind_AmbStorm"));
		if (AmbSound)
		{
			AmbienceAudioComponent->SetSound(AmbSound);
			AmbienceAudioComponent->FadeIn(1.5f);
		}
	}
	using namespace WindWeatherParams;
	if (SprayMaterial)
	{
		SprayComponent->SetVariableMaterial(SpriteMaterial, SprayMaterial);
	}
	SprayComponent->SetVariableVec3(BoxSize, SprayBoxSize);
	SprayComponent->SetVariableVec2(SpriteSize, SprayBlotSize);
	SprayComponent->SetVariableVec3(FallDirection, FVector::UpVector);
	SprayComponent->SetVariableFloat(FallSpeed, SprayLiftSpeed);
	SprayComponent->SetVariableVec3(Gravity, FVector(0.0f, 0.0f, GetWorld()->GetGravityZ()));
	SprayComponent->SetVariableFloat(Lifetime, SprayLifetime);
	SprayComponent->SetVariableFloat(FadeOverLife, SprayFadeOverLife);
	SprayComponent->SetVariableFloat(GrowOverLife, SprayGrowOverLife);
	SprayComponent->SetVariableFloat(Turbulence, SprayTurbulence);
	SprayComponent->SetVariableBool(CollideWithScene, false);

	UpdatePrecipitation(Director ? Director->GetCurrentGustIntensity() : 0.0f);

	RainComponent->Activate(true);
	SprayComponent->Activate(true);
	StreakComponent->Activate(true);

	LastPhase = Director ? Director->GetCurrentGustPhase() : EGustPhase::Calm;
	ScheduleNextSmallStrike();
}

void AWindWeather::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FlashLux = 0.0f;
	ApplyFlash();

	Super::EndPlay(EndPlayReason);
}

void AWindWeather::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!IsValid(Director))
	{
		// The director may stream in after this actor.
		Director = Cast<AWindShipDirector>(UGameplayStatics::GetActorOfClass(this, AWindShipDirector::StaticClass()));
		if (!Director)
		{
			return;
		}
		AddTickPrerequisiteActor(Director);
	}

	if (bStormEnded)
	{
		return;
	}

	UpdatePrecipitation(Director->GetCurrentGustIntensity());
	UpdateLightning(DeltaSeconds);

	// Let the last flash finish, then let the remaining particles die out.
	if (Director->GetStormAlpha() <= 0.0f && FlashLux <= 0.0f)
	{
		bStormEnded = true;
		RainComponent->Deactivate();
		SprayComponent->Deactivate();
		StreakComponent->Deactivate();
		if (AmbienceAudioComponent && AmbienceAudioComponent->IsPlaying())
		{
			AmbienceAudioComponent->FadeOut(2.0f, 0.0f);
		}
	}
}

FVector AWindWeather::GetWorldWindDirection() const
{
	return GetActorRotation().RotateVector(WindDirection.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector));
}

void AWindWeather::UpdatePrecipitation(float GustIntensity)
{
	using namespace WindWeatherParams;

	const float Gust = FMath::Clamp(GustIntensity, 0.0f, 1.0f);
	const FVector WindDir = GetWorldWindDirection();
	const FVector Wind = WindDir * FMath::Lerp(CalmWindSpeed, StormWindSpeed, Gust);

	// Rain falls along the down axis of the tilted sea and sky, so against the fixed deck it slants as the ship rolls.
	// The tilt is relative to the director's root, so it is brought into world space for the world-space rain.
	const FVector RainFallDir = IsValid(Director)
		? Director->GetActorQuat().RotateVector(Director->GetCurrentShipTilt().UnrotateVector(FVector::DownVector))
		: FVector::DownVector;

	const float Storm = IsValid(Director) ? Director->GetStormAlpha() : 1.0f;

	RainComponent->SetVariableFloat(SpawnRate, FMath::Lerp(CalmRainRate, StormRainRate, Gust) * Storm);
	RainComponent->SetVariableVec3(WindVelocity, Wind);
	RainComponent->SetVariableVec3(FallDirection, RainFallDir);
	RainComponent->SetVariableFloat(FallSpeed, RainFallSpeed);
	RainComponent->SetVariableLinearColor(Color, FLinearColor(1.0f, 1.0f, 1.0f, FMath::Lerp(CalmRainOpacity, StormRainOpacity, Gust) * Storm));

	SprayComponent->SetVariableFloat(SpawnRate, SprayMaxRate * Gust);
	SprayComponent->SetVariableVec3(WindVelocity, Wind * SprayWindScale);

	const float StreakAlpha = FMath::Clamp((Gust - StreakStartIntensity) / (1.0f - StreakStartIntensity), 0.0f, 1.0f);
	StreakComponent->SetVariableFloat(SpawnRate, StreakMaxRate * StreakAlpha);
	// Wind lines lean part of the way toward the raindrops so both read as one slanting storm.
	const FVector RainDir = (RainFallDir * RainFallSpeed + Wind).GetSafeNormal(UE_SMALL_NUMBER, WindDir);
	const FVector StreakDir = FMath::Lerp(WindDir, RainDir, StreakRainAlign).GetSafeNormal(UE_SMALL_NUMBER, WindDir);
	StreakComponent->SetVariableVec3(WindVelocity, StreakDir * StormWindSpeed * StreakSpeedScale);

	if (AmbienceAudioComponent && AmbienceAudioComponent->IsPlaying())
	{
		float MasterSFX = 1.0f;
		float AmbienceVol = 1.0f;
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UGameSettingsSubsystem* Settings = GI->GetSubsystem<UGameSettingsSubsystem>())
			{
				MasterSFX = Settings->GetSFXVolume();
				AmbienceVol = Settings->GetAmbienceVolume();
			}
		}
		const float TargetVol = FMath::Lerp(0.4f, 1.0f, Gust) * Storm * MasterSFX * AmbienceVol;
		AmbienceAudioComponent->SetVolumeMultiplier(TargetVol);
	}
}

void AWindWeather::UpdateLightning(float DeltaSeconds)
{
	const EGustPhase Phase = Director->GetCurrentGustPhase();
	const double Now = GetWorld()->GetTimeSeconds();

	if (Phase == EGustPhase::Inhaling && LastPhase != EGustPhase::Inhaling)
	{
		bBigStrikeDone = false;
		USoundBase* InhaleSound = GustInhaleSound ? GustInhaleSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Suspicion_Warn.SFX_Suspicion_Warn"));
		if (InhaleSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, InhaleSound, GetActorLocation());
		}
	}
	else if (Phase == EGustPhase::Blowing && LastPhase != EGustPhase::Blowing)
	{
		USoundBase* BlowSound = GustBlowSound ? GustBlowSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Suspicion_Warn.SFX_Suspicion_Warn"));
		if (BlowSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, BlowSound, GetActorLocation(), 1.25f);
		}
	}
	else if ((Phase == EGustPhase::Calm || Phase == EGustPhase::Subside) && (LastPhase == EGustPhase::Blowing))
	{
		USoundBase* CalmSound = GustCalmSound ? GustCalmSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Notify_Popup.SFX_Notify_Popup"));
		if (CalmSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, CalmSound, GetActorLocation());
		}
	}

	// Once the storm is calming no new strikes start; an in-progress flash still fades below.
	const bool bMayStrike = Director->GetStormAlpha() >= 1.0f;

	if (Phase == EGustPhase::Calm)
	{
		if (LastPhase != EGustPhase::Calm)
		{
			// Restart the wait so a strike overdue from the gust does not land the moment the calm returns.
			ScheduleNextSmallStrike();
		}
		else if (bMayStrike && Now >= NextSmallStrikeTime)
		{
			StrikeLightning(false);
			ScheduleNextSmallStrike();
		}
	}
	else if (bMayStrike && Phase == EGustPhase::Inhaling && !bBigStrikeDone && Director->GetRemainingPhaseTime() <= BigStrikeLeadTime)
	{
		StrikeLightning(true);
		bBigStrikeDone = true;
	}
	LastPhase = Phase;

	const float PreviousFlashLux = FlashLux;
	FlashLux = FlashLux > UE_KINDA_SMALL_NUMBER ? FMath::FInterpTo(FlashLux, 0.0f, DeltaSeconds, FlashFadeSpeed) : 0.0f;
	// Only touch the light while a flash is fading.
	if (FlashLux > 0.0f || PreviousFlashLux > 0.0f)
	{
		ApplyFlash();
	}
}

void AWindWeather::StrikeLightning(bool bBig)
{
	using namespace WindWeatherParams;

	if (LightningSystem)
	{
		const float Angle = FMath::FRandRange(0.0f, UE_TWO_PI);
		const float Distance = bBig ? StrikeDistance : StrikeDistance * SmallStrikeDistanceScale;
		const FVector Offset(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, bBig ? BigBoltHeight : SmallBoltHeight);

		UNiagaraComponent* Bolt = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			this, LightningSystem, GetActorLocation() + Offset, FRotator::ZeroRotator, FVector::OneVector,
			/*bAutoDestroy*/ true, /*bAutoActivate*/ false);
		if (Bolt)
		{
			if (!bBig)
			{
				Bolt->SetVariableVec2(SpriteSize, SmallBoltSize);
				Bolt->SetVariableLinearColor(Color, FLinearColor(1.0f, 1.0f, 1.0f, SmallBoltOpacity));
			}
			Bolt->Activate();
		}
	}

	FlashLux = FMath::Max(FlashLux, bBig ? BigFlashLux : SmallFlashLux);

	USoundBase* Thunder = ThunderSound ? ThunderSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Suspicion_Bust.SFX_Suspicion_Bust"));
	if (Thunder)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Thunder, GetActorLocation(), bBig ? 1.5f : 0.85f, FMath::RandRange(0.85f, 1.15f));
	}
}

void AWindWeather::ApplyFlash()
{
	if (FlashLight && FlashLight->GetLightComponent())
	{
		ULightComponent* Light = FlashLight->GetLightComponent();
		// Applied as a change on top of the current intensity, so a weather recovery dimming or brightening the same light
		// in the meantime is kept. If something else wrote the intensity since our last write, it already dropped our flash.
		if (Light->Intensity != LastWrittenIntensity)
		{
			AppliedFlashLux = 0.0f;
		}
		Light->SetIntensity(Light->Intensity - AppliedFlashLux + FlashLux);
		AppliedFlashLux = FlashLux;
		LastWrittenIntensity = Light->Intensity;
	}

	if (FlashParameterCollection && BigFlashLux > UE_KINDA_SMALL_NUMBER)
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, FlashParameterCollection, FlashParameterName, FlashLux / BigFlashLux);
	}
}

void AWindWeather::ScheduleNextSmallStrike()
{
	const float MinInterval = FMath::Min(SmallStrikeMinInterval, SmallStrikeMaxInterval);
	const float MaxInterval = FMath::Max(SmallStrikeMinInterval, SmallStrikeMaxInterval);
	NextSmallStrikeTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(MinInterval, MaxInterval);
}
