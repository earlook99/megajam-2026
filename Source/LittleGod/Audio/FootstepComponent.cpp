// Copyright Epic Games, Inc. All Rights Reserved.

#include "Audio/FootstepComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Sound/SoundAttenuation.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "UI/GameSettingsSubsystem.h"
#include "LittleGod.h"

UFootstepComponent::UFootstepComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UFootstepComponent::BeginPlay()
{
	Super::BeginPlay();

	LoadDefaultSoundsIfEmpty();

	if (!AttenuationSettings)
	{
		AttenuationSettings = NewObject<USoundAttenuation>(this, TEXT("DefaultFootstepAttenuation"));
		if (AttenuationSettings)
		{
			FSoundAttenuationSettings& Settings = AttenuationSettings->Attenuation;
			Settings.bAttenuate = true;
			Settings.bSpatialize = true;
			Settings.SpatializationAlgorithm = SPATIALIZATION_Default;
			Settings.AttenuationShape = EAttenuationShape::Sphere;
			Settings.AttenuationShapeExtents = FVector(AttenuationInnerRadius, 0.0f, 0.0f);
			Settings.FalloffDistance = FMath::Max(100.0f, MaxHearingDistance - AttenuationInnerRadius);
		}
	}

	CharacterOwner = Cast<ACharacter>(GetOwner());
	if (ACharacter* Char = CharacterOwner.Get())
	{
		Char->LandedDelegate.AddDynamic(this, &UFootstepComponent::HandleLanded);
		LastLocation = FVector2D(Char->GetActorLocation());
		TravelledDistance = 0.0f;
		bInitialized = true;
	}
}

void UFootstepComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ACharacter* Char = CharacterOwner.Get())
	{
		Char->LandedDelegate.RemoveDynamic(this, &UFootstepComponent::HandleLanded);
	}

	Super::EndPlay(EndPlayReason);
}

void UFootstepComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bUseStrideDistance)
	{
		return;
	}

	ACharacter* Char = CharacterOwner.Get();
	if (!Char || !Char->GetCharacterMovement() || Char->IsHidden())
	{
		return;
	}

	const UCharacterMovementComponent* Movement = Char->GetCharacterMovement();
	const FVector Location3D = Char->GetActorLocation();
	const FVector2D Location2D(Location3D);

	if (!bInitialized || !Movement->IsMovingOnGround())
	{
		LastLocation = Location2D;
		bInitialized = true;
		return;
	}

	const FVector2D Step = Location2D - LastLocation;
	LastLocation = Location2D;

	const float StepDist = Step.Size();
	if (StepDist <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	TravelledDistance += StepDist;
	if (TravelledDistance >= StrideLength)
	{
		TravelledDistance = FMath::Fmod(TravelledDistance, StrideLength);
		PlayFootstep(false /* bLanded */);
	}
}

void UFootstepComponent::HandleLanded(const FHitResult& Hit)
{
	PlayFootstep(true /* bLanded */);
}

EFootstepSurfaceType UFootstepComponent::DetectSurfaceType(FHitResult& OutHit) const
{
	ACharacter* Char = CharacterOwner.Get();
	if (!Char || !GetWorld())
	{
		return EFootstepSurfaceType::Default;
	}

	const float CapsuleHalfHeight = Char->GetCapsuleComponent() ? Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.0f;
	const FVector Start = Char->GetActorLocation();
	const FVector End = Start - FVector(0.0f, 0.0f, CapsuleHalfHeight + GroundTraceDistance);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(FootstepDetectSurface), false, Char);
	Params.bReturnPhysicalMaterial = true;

	const bool bHit = GetWorld()->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, Params);
	if (bHit)
	{
		if (const UPhysicalMaterial* PhysMat = OutHit.PhysMaterial.Get())
		{
			const FString PhysName = PhysMat->GetName();
			if (PhysName.Contains(TEXT("Snow")) || PhysName.Contains(TEXT("Ice")))
			{
				return EFootstepSurfaceType::Snow;
			}
			if (PhysName.Contains(TEXT("Wood")) || PhysName.Contains(TEXT("Deck")) || PhysName.Contains(TEXT("Plank")))
			{
				return EFootstepSurfaceType::Wood;
			}
			if (PhysName.Contains(TEXT("Grass")) || PhysName.Contains(TEXT("Dirt")) || PhysName.Contains(TEXT("Mud")))
			{
				return EFootstepSurfaceType::Grass;
			}
			if (PhysName.Contains(TEXT("Stone")) || PhysName.Contains(TEXT("Concrete")) || PhysName.Contains(TEXT("Rock")))
			{
				return EFootstepSurfaceType::Stone;
			}
		}

		// Fallback to hit component / material name
		if (OutHit.Component.IsValid())
		{
			const FString CompName = OutHit.Component->GetName();
			if (CompName.Contains(TEXT("Snow"))) return EFootstepSurfaceType::Snow;
			if (CompName.Contains(TEXT("Wood")) || CompName.Contains(TEXT("Deck"))) return EFootstepSurfaceType::Wood;
			if (CompName.Contains(TEXT("Grass")) || CompName.Contains(TEXT("Dirt"))) return EFootstepSurfaceType::Grass;
			if (CompName.Contains(TEXT("Stone")) || CompName.Contains(TEXT("Road"))) return EFootstepSurfaceType::Stone;
		}
	}

	// Fallback to active chapter/level name
	const FString LevelName = GetWorld()->GetMapName();
	if (LevelName.Contains(TEXT("Snow")))
	{
		return EFootstepSurfaceType::Snow;
	}
	if (LevelName.Contains(TEXT("Wind")))
	{
		return EFootstepSurfaceType::Wood;
	}
	if (LevelName.Contains(TEXT("Sun")))
	{
		return EFootstepSurfaceType::Grass;
	}

	return EFootstepSurfaceType::Stone;
}

void UFootstepComponent::PlayFootstep(bool bLanded)
{
	ACharacter* Char = CharacterOwner.Get();
	if (!Char || !GetWorld())
	{
		return;
	}

	FHitResult Hit;
	const EFootstepSurfaceType Surface = DetectSurfaceType(Hit);

	USoundBase* Sound = nullptr;
	switch (Surface)
	{
	case EFootstepSurfaceType::Grass:
		Sound = SelectRandomSound(GrassSounds);
		break;
	case EFootstepSurfaceType::Snow:
		Sound = SelectRandomSound(SnowSounds);
		break;
	case EFootstepSurfaceType::Wood:
		Sound = SelectRandomSound(WoodSounds);
		break;
	case EFootstepSurfaceType::Stone:
	default:
		Sound = SelectRandomSound(StoneSounds);
		break;
	}

	if (!Sound)
	{
		return;
	}

	float CurrentSFXVol = 1.0f;
	float CurrentFootstepVol = 1.0f;
	if (UGameInstance* GI = GetWorld()->GetGameInstance())
	{
		if (UGameSettingsSubsystem* Settings = GI->GetSubsystem<UGameSettingsSubsystem>())
		{
			CurrentSFXVol = Settings->GetSFXVolume();
			CurrentFootstepVol = Settings->GetFootstepVolume();
		}
	}

	if (CurrentSFXVol <= 0.001f || CurrentFootstepVol <= 0.001f)
	{
		return;
	}

	const bool bIsPlayer = Char->IsPlayerControlled();
	float Volume = (bLanded ? LandedVolume : StepVolume) * CurrentSFXVol * CurrentFootstepVol;

	const FVector SoundLocation = Hit.bBlockingHit ? Hit.Location : Char->GetActorLocation();

	if (!bIsPlayer)
	{
		FVector ListenerLocation = FVector::ZeroVector;
		bool bFoundListener = false;

		if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			if (APawn* PlayerPawn = PC->GetPawn())
			{
				ListenerLocation = PlayerPawn->GetActorLocation();
				bFoundListener = true;
			}
			else
			{
				FRotator DummyRot;
				PC->GetPlayerViewPoint(ListenerLocation, DummyRot);
				bFoundListener = true;
			}
		}

		if (bFoundListener)
		{
			const float Dist = FVector::Dist(SoundLocation, ListenerLocation);
			if (Dist >= MaxHearingDistance)
			{
				// Outside hearing distance, skip footstep audio completely
				return;
			}

			if (Dist > AttenuationInnerRadius)
			{
				const float Alpha = (Dist - AttenuationInnerRadius) / FMath::Max(1.0f, MaxHearingDistance - AttenuationInnerRadius);
				Volume *= FMath::Clamp(1.0f - Alpha, 0.0f, 1.0f);
			}
		}

		Volume *= NpcVolumeMultiplier;
	}

	if (Volume <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const float Pitch = FMath::RandRange(PitchRange.X, PitchRange.Y);

	UGameplayStatics::PlaySoundAtLocation(
		this,
		Sound,
		SoundLocation,
		FRotator::ZeroRotator,
		Volume,
		Pitch,
		0.0f,
		AttenuationSettings.Get()
	);
}

USoundBase* UFootstepComponent::SelectRandomSound(const TArray<TObjectPtr<USoundBase>>& Sounds) const
{
	if (Sounds.Num() == 0)
	{
		return nullptr;
	}
	const int32 Index = FMath::RandRange(0, Sounds.Num() - 1);
	return Sounds[Index].Get();
}

void UFootstepComponent::LoadDefaultSoundsIfEmpty()
{
	auto LoadSounds = [this](TArray<TObjectPtr<USoundBase>>& OutSounds, const TCHAR* BasePattern)
	{
		if (OutSounds.Num() > 0)
		{
			return;
		}
		for (int32 i = 1; i <= 4; ++i)
		{
			FString Path = FString::Printf(TEXT("/Game/Game/Audio/%s_%02d.%s_%02d"), BasePattern, i, BasePattern, i);
			if (USoundBase* LoadedSound = LoadObject<USoundBase>(nullptr, *Path))
			{
				OutSounds.Add(LoadedSound);
			}
		}
	};

	LoadSounds(StoneSounds, TEXT("SFX_Step_Stone"));
	LoadSounds(GrassSounds, TEXT("SFX_Step_Grass"));
	LoadSounds(SnowSounds, TEXT("SFX_Step_Snow"));
	LoadSounds(WoodSounds, TEXT("SFX_Step_Wood"));
}

