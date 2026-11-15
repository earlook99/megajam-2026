// Copyright Epic Games, Inc. All Rights Reserved.

#include "Story/WeatherRecovery.h"
#include "Story/StoryFlagComponent.h"
#include "Story/StoryStateSubsystem.h"
#include "Suspicion/SuspicionSubsystem.h"
#include "UI/GameSettingsSubsystem.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LightComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/GameInstance.h"
#include "Engine/Light.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"

DEFINE_LOG_CATEGORY_STATIC(LogWeatherRecovery, Log, All);

AWeatherRecovery::AWeatherRecovery()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	StartFlag = CreateDefaultSubobject<UStoryFlagComponent>(TEXT("StartFlag"));
}

void AWeatherRecovery::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	// Bound before BeginPlay so the component's initial (bInstant) broadcast is not missed.
	StartFlag->OnStateChanged.AddDynamic(this, &AWeatherRecovery::HandleStartStateChanged);
}

void AWeatherRecovery::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StartFlag->OnStateChanged.RemoveDynamic(this, &AWeatherRecovery::HandleStartStateChanged);

	Super::EndPlay(EndPlayReason);
}

void AWeatherRecovery::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Elapsed += DeltaSeconds;
	if (Elapsed < 0.0f)
	{
		return;
	}

	if (!bCaptured)
	{
		// Start from what the scene shows when the blend begins, not at level start: other systems may have changed it since.
		CaptureStartValues();
		bCaptured = true;
	}

	const float Alpha = Duration > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(Elapsed / Duration, 0.0f, 1.0f) : 1.0f;
	ApplyBlend(FMath::SmoothStep(0.0f, 1.0f, Alpha));

	if (Alpha >= 1.0f)
	{
		SetActorTickEnabled(false);
		Finish();
	}
}

void AWeatherRecovery::HandleStartStateChanged(bool bActive, bool bInstant)
{
	if (!bActive || bStarted)
	{
		return;
	}

	if (StartFlag->StateCondition.IsEmpty())
	{
		// An empty condition evaluates true, which would start the recovery at once.
		return;
	}

	bStarted = true;

	// The chapter is solved once the condition holds, so the player must not be caught while the recovery plays out.
	// Nothing resumes it: the clear watcher leaves the level after FinishEffect.
	if (USuspicionSubsystem* Suspicion = GetWorld()->GetSubsystem<USuspicionSubsystem>())
	{
		Suspicion->SetSuspicionPaused(true);
	}

	if (bInstant)
	{
		// Restored from a checkpoint where the weather had already recovered.
		CaptureStartValues();
		bCaptured = true;
		ApplyBlend(1.0f);
		Finish();
		return;
	}

	UE_LOG(LogWeatherRecovery, Log, TEXT("%s: start condition met (%s)."), *GetName(), *StartFlag->StateCondition);
	if (!bInstant)
	{
		if (const UGameInstance* GameInstance = GetGameInstance())
		{
			if (UGameSettingsSubsystem* Settings = GameInstance->GetSubsystem<UGameSettingsSubsystem>())
			{
				USoundBase* WindRecovery = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/BGM/BGM_WindRecovery.BGM_WindRecovery"));
				if (WindRecovery)
				{
					Settings->PlayRecoveryBGM(WindRecovery);
				}
			}
		}
	}
	Elapsed = -StartDelay;
	SetActorTickEnabled(true);
}

void AWeatherRecovery::CaptureStartValues()
{
	LightIntensityStart.Reset();
	LightColorStart.Reset();
	LightRotationStart.Reset();
	for (const FWeatherLightTrack& Track : LightTracks)
	{
		const ULightComponent* Component = Track.Light ? Track.Light->GetLightComponent() : nullptr;
		if (!Component)
		{
			UE_LOG(LogWeatherRecovery, Warning, TEXT("%s: a light track has no light."), *GetName());
		}
		else if (Track.bRotation && Component->Mobility != EComponentMobility::Movable)
		{
			UE_LOG(LogWeatherRecovery, Warning, TEXT("%s: %s is not Movable, so its rotation track has no effect."), *GetName(), *Track.Light->GetName());
		}
		LightIntensityStart.Add(Component ? Component->Intensity : 0.0f);
		LightColorStart.Add(Component ? Component->GetLightColor() : FLinearColor::White);
		LightRotationStart.Add(Track.Light ? Track.Light->GetActorQuat() : FQuat::Identity);
	}

	SkyLightIntensityStart.Reset();
	for (const FWeatherSkyLightTrack& Track : SkyLightTracks)
	{
		const USkyLightComponent* Component = Track.SkyLight ? Track.SkyLight->GetLightComponent() : nullptr;
		if (!Component)
		{
			UE_LOG(LogWeatherRecovery, Warning, TEXT("%s: a sky light track has no sky light."), *GetName());
		}
		SkyLightIntensityStart.Add(Component ? Component->Intensity : 0.0f);
	}

	FogDensityStart.Reset();
	FogColorStart.Reset();
	for (const FWeatherFogTrack& Track : FogTracks)
	{
		const UExponentialHeightFogComponent* Component = Track.Fog ? Track.Fog->GetComponent() : nullptr;
		if (!Component)
		{
			UE_LOG(LogWeatherRecovery, Warning, TEXT("%s: a fog track has no fog."), *GetName());
		}
		FogDensityStart.Add(Component ? Component->FogDensity : 0.0f);
		FogColorStart.Add(Component ? Component->FogInscatteringLuminance : FLinearColor::White);
	}

	PostProcessWeightStart.Reset();
	for (const FWeatherPostProcessTrack& Track : PostProcessTracks)
	{
		if (!Track.Volume)
		{
			UE_LOG(LogWeatherRecovery, Warning, TEXT("%s: a post process track has no volume."), *GetName());
		}
		PostProcessWeightStart.Add(Track.Volume ? Track.Volume->BlendWeight : 0.0f);
	}

	CollectionScalarStart.Reset();
	for (const FWeatherCollectionScalar& Entry : CollectionScalars)
	{
		if (!Entry.Collection)
		{
			UE_LOG(LogWeatherRecovery, Warning, TEXT("%s: a collection scalar has no collection."), *GetName());
		}
		CollectionScalarStart.Add(Entry.Collection ? UKismetMaterialLibrary::GetScalarParameterValue(this, Entry.Collection, Entry.Parameter) : 0.0f);
	}

	CollectionVectorStart.Reset();
	for (const FWeatherCollectionVector& Entry : CollectionVectors)
	{
		if (!Entry.Collection)
		{
			UE_LOG(LogWeatherRecovery, Warning, TEXT("%s: a collection vector has no collection."), *GetName());
		}
		CollectionVectorStart.Add(Entry.Collection ? UKismetMaterialLibrary::GetVectorParameterValue(this, Entry.Collection, Entry.Parameter) : FLinearColor::White);
	}

	MeshMaterials.Reset();
	MaterialScalarStart.Reset();
	MaterialVectorStart.Reset();
	for (const FWeatherMeshMaterialTrack& Track : MeshMaterialTracks)
	{
		UMaterialInstanceDynamic* Material = nullptr;
		if (Track.Actor)
		{
			if (UMeshComponent* Mesh = Track.Actor->FindComponentByClass<UMeshComponent>())
			{
				Material = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Track.ElementIndex));
				if (!Material)
				{
					Material = Mesh->CreateDynamicMaterialInstance(Track.ElementIndex);
				}
			}
		}
		if (!Material)
		{
			UE_LOG(LogWeatherRecovery, Warning, TEXT("%s: a mesh material track has no actor or no material on slot %d."), *GetName(), Track.ElementIndex);
		}
		MeshMaterials.Add(Material);

		TArray<float>& Scalars = MaterialScalarStart.AddDefaulted_GetRef();
		for (const FWeatherMaterialScalar& Scalar : Track.Scalars)
		{
			Scalars.Add(Material ? Material->K2_GetScalarParameterValue(Scalar.Name) : 0.0f);
		}
		TArray<FLinearColor>& Vectors = MaterialVectorStart.AddDefaulted_GetRef();
		for (const FWeatherMaterialVector& Vector : Track.Vectors)
		{
			Vectors.Add(Material ? Material->K2_GetVectorParameterValue(Vector.Name) : FLinearColor::White);
		}
	}
}

void AWeatherRecovery::ApplyBlend(float Alpha)
{
	for (int32 Index = 0; Index < LightTracks.Num(); ++Index)
	{
		const FWeatherLightTrack& Track = LightTracks[Index];
		if (!Track.Light)
		{
			continue;
		}
		if (ULightComponent* Component = Track.Light->GetLightComponent())
		{
			if (Track.bIntensity)
			{
				Component->SetIntensity(FMath::Lerp(LightIntensityStart[Index], Track.Intensity, Alpha));
			}
			if (Track.bColor)
			{
				Component->SetLightColor(FMath::Lerp(LightColorStart[Index], Track.Color, Alpha));
			}
		}
		if (Track.bRotation)
		{
			Track.Light->SetActorRotation(FQuat::Slerp(LightRotationStart[Index], Track.Rotation.Quaternion(), Alpha));
		}
	}

	for (int32 Index = 0; Index < SkyLightTracks.Num(); ++Index)
	{
		const FWeatherSkyLightTrack& Track = SkyLightTracks[Index];
		if (Track.SkyLight)
		{
			if (USkyLightComponent* Component = Track.SkyLight->GetLightComponent())
			{
				Component->SetIntensity(FMath::Lerp(SkyLightIntensityStart[Index], Track.Intensity, Alpha));
			}
		}
	}

	for (int32 Index = 0; Index < FogTracks.Num(); ++Index)
	{
		const FWeatherFogTrack& Track = FogTracks[Index];
		if (!Track.Fog)
		{
			continue;
		}
		if (UExponentialHeightFogComponent* Component = Track.Fog->GetComponent())
		{
			if (Track.bDensity)
			{
				Component->SetFogDensity(FMath::Lerp(FogDensityStart[Index], Track.Density, Alpha));
			}
			if (Track.bInscatteringColor)
			{
				Component->SetFogInscatteringColor(FMath::Lerp(FogColorStart[Index], Track.InscatteringColor, Alpha));
			}
		}
	}

	for (int32 Index = 0; Index < PostProcessTracks.Num(); ++Index)
	{
		const FWeatherPostProcessTrack& Track = PostProcessTracks[Index];
		if (Track.Volume)
		{
			Track.Volume->BlendWeight = FMath::Lerp(PostProcessWeightStart[Index], Track.BlendWeight, Alpha);
		}
	}

	for (int32 Index = 0; Index < CollectionScalars.Num(); ++Index)
	{
		const FWeatherCollectionScalar& Entry = CollectionScalars[Index];
		if (Entry.Collection)
		{
			UKismetMaterialLibrary::SetScalarParameterValue(this, Entry.Collection, Entry.Parameter, FMath::Lerp(CollectionScalarStart[Index], Entry.Value, Alpha));
		}
	}

	for (int32 Index = 0; Index < CollectionVectors.Num(); ++Index)
	{
		const FWeatherCollectionVector& Entry = CollectionVectors[Index];
		if (Entry.Collection)
		{
			UKismetMaterialLibrary::SetVectorParameterValue(this, Entry.Collection, Entry.Parameter, FMath::Lerp(CollectionVectorStart[Index], Entry.Value, Alpha));
		}
	}

	for (int32 Index = 0; Index < MeshMaterialTracks.Num(); ++Index)
	{
		UMaterialInstanceDynamic* Material = MeshMaterials[Index];
		if (!Material)
		{
			continue;
		}
		const FWeatherMeshMaterialTrack& Track = MeshMaterialTracks[Index];
		for (int32 ScalarIndex = 0; ScalarIndex < Track.Scalars.Num(); ++ScalarIndex)
		{
			Material->SetScalarParameterValue(Track.Scalars[ScalarIndex].Name, FMath::Lerp(MaterialScalarStart[Index][ScalarIndex], Track.Scalars[ScalarIndex].Value, Alpha));
		}
		for (int32 VectorIndex = 0; VectorIndex < Track.Vectors.Num(); ++VectorIndex)
		{
			Material->SetVectorParameterValue(Track.Vectors[VectorIndex].Name, FMath::Lerp(MaterialVectorStart[Index][VectorIndex], Track.Vectors[VectorIndex].Value, Alpha));
		}
	}
}

void AWeatherRecovery::Finish()
{
	if (bFinished)
	{
		return;
	}
	bFinished = true;

	if (!FinishEffect.IsEmpty())
	{
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
			{
				Story->ApplyEffect(FinishEffect);
			}
		}
	}

	for (AActor* Actor : ActorsToHideAtEnd)
	{
		if (Actor)
		{
			Actor->SetActorHiddenInGame(true);
		}
	}

	UE_LOG(LogWeatherRecovery, Log, TEXT("%s: recovery finished (effect '%s')."), *GetName(), *FinishEffect);
}
