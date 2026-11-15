// Copyright Epic Games, Inc. All Rights Reserved.

#include "Wind/WindPuzzleActors.h"
#include "Wind/WindShipDirector.h"
#include "Interaction/InteractableComponent.h"
#include "Interaction/InteractionComponent.h"
#include "Story/StoryStateSubsystem.h"
#include "Suspicion/SuspicionSubsystem.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UI/GameSettingsSubsystem.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

// =============================================================================
// AWindLantern
// =============================================================================

AWindLantern::AWindLantern()
{
	ItemTag = FName("Lantern");
	HoldOffset = FVector(65.0f, 15.0f, 15.0f);
	SocketHoldOffset = FVector(0.0f, 15.0f, 0.0f);
	bDisableCollisionWhileCarried = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> LanternFinder(TEXT("/Game/Game/Props/Wind/SM_Wind_Lantern_01.SM_Wind_Lantern_01"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FireFinder(TEXT("/Game/Game/Props/Wind/SM_Wind_LanternFire_01.SM_Wind_LanternFire_01"));

	// The lantern mesh is pivoted at its bounding-box centre (like the old placeholder cylinder), so lanterns already
	// placed on tables and the hold offsets keep their height. At 0.5 it is 26 x 30 x 50 cm.
	if (MeshComponent && LanternFinder.Succeeded())
	{
		MeshComponent->SetStaticMesh(LanternFinder.Object);
		MeshComponent->SetRelativeScale3D(FVector(0.5f));
	}

	FlameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlameMesh"));
	FlameMesh->SetupAttachment(MeshComponent);
	if (FireFinder.Succeeded())
	{
		FlameMesh->SetStaticMesh(FireFinder.Object);
	}
	// The fire mesh keeps the artist's frame, where the lantern centre sat 32.34 cm above its origin.
	FlameMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -32.34f));
	FlameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FlameMesh->SetCastShadow(false);
	FlameMesh->SetVisibility(false);

	FlameLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FlameLight"));
	FlameLight->SetupAttachment(MeshComponent);
	FlameLight->SetRelativeLocation(FVector(0.0f, 0.0f, -5.0f));
	FlameLight->SetIntensity(3000.0f);
	FlameLight->SetAttenuationRadius(650.0f);
	FlameLight->SetLightColor(FLinearColor(1.0f, 0.68f, 0.22f));
	FlameLight->SetCastShadows(false);
	FlameLight->SetVisibility(false);
}

void AWindLantern::BeginPlay()
{
	Super::BeginPlay();

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			Story->OnFlagChanged.AddDynamic(this, &AWindLantern::HandleStoryFlagChanged);
			if (Story->HasFlag(FName("Wind_LanternLit")))
			{
				bIsLit = true;
			}
		}
	}

	RefreshVisualState();
}

void AWindLantern::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			Story->OnFlagChanged.RemoveDynamic(this, &AWindLantern::HandleStoryFlagChanged);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AWindLantern::SetLit(bool bNewLit)
{
	bIsLit = bNewLit;
	RefreshVisualState();
}

void AWindLantern::HandleStoryFlagChanged(FName Flag, bool bNewValue)
{
	if (Flag == FName("Wind_LanternLit"))
	{
		bIsLit = bNewValue;
		RefreshVisualState();
	}
}

void AWindLantern::RefreshVisualState()
{
	if (FlameMesh)
	{
		FlameMesh->SetVisibility(bIsLit);
	}
	if (FlameLight)
	{
		FlameLight->SetVisibility(bIsLit);
	}
	if (InteractableComponent)
	{
		InteractableComponent->SetPromptText(bIsLit
			? FText::FromString(TEXT("Pick Up Lit Lantern"))
			: FText::FromString(TEXT("Pick Up Lantern")));
	}
}

// =============================================================================
// AWindFireSource (Cabin Stove)
// =============================================================================

AWindFireSource::AWindFireSource()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	StoveBodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StoveBodyMesh"));
	StoveBodyMesh->SetupAttachment(SceneRoot);
	if (CylinderFinder.Succeeded())
	{
		StoveBodyMesh->SetStaticMesh(CylinderFinder.Object);
	}
	StoveBodyMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 55.0f));
	StoveBodyMesh->SetRelativeScale3D(FVector(0.85f, 0.85f, 1.1f));
	StoveBodyMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	EmberMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EmberMesh"));
	EmberMesh->SetupAttachment(SceneRoot);
	if (SphereFinder.Succeeded())
	{
		EmberMesh->SetStaticMesh(SphereFinder.Object);
	}
	EmberMesh->SetRelativeLocation(FVector(35.0f, 0.0f, 55.0f));
	EmberMesh->SetRelativeScale3D(FVector(0.45f, 0.45f, 0.45f));
	EmberMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	HearthLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("HearthLight"));
	HearthLight->SetupAttachment(SceneRoot);
	HearthLight->SetRelativeLocation(FVector(55.0f, 0.0f, 75.0f));
	HearthLight->SetIntensity(4500.0f);
	HearthLight->SetAttenuationRadius(750.0f);
	HearthLight->SetLightColor(FLinearColor(1.0f, 0.55f, 0.15f));
	HearthLight->SetCastShadows(false);

	InteractableComponent = CreateDefaultSubobject<UInteractableComponent>(TEXT("InteractableComponent"));
	InteractableComponent->SetupAttachment(SceneRoot);
	InteractableComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 130.0f));
	InteractableComponent->SetPromptText(FText::FromString(TEXT("Light Lantern")));
}

void AWindFireSource::OnInteract_Implementation(AActor* Interactor)
{
	if (!Interactor)
	{
		return;
	}

	UInteractionComponent* InterComp = Interactor->FindComponentByClass<UInteractionComponent>();
	if (!InterComp)
	{
		return;
	}

	ACarryableObject* Carried = InterComp->GetCarriedObject();
	if (AWindLantern* Lantern = Cast<AWindLantern>(Carried))
	{
		Lantern->SetLit(true);
		USoundBase* Sound = IgniteSound ? IgniteSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Notify_Popup.SFX_Notify_Popup"));
		if (Sound)
		{
			UGameSettingsSubsystem::PlayWorldSoundAtLocation(this, Sound, GetActorLocation());
		}
	}

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			if (!OnLitEffect.IsEmpty())
			{
				Story->ApplyEffect(OnLitEffect);
			}
		}
	}
}

bool AWindFireSource::CanInteract_Implementation(AActor* Interactor) const
{
	if (!Interactor)
	{
		return false;
	}

	const UInteractionComponent* InterComp = Interactor->FindComponentByClass<UInteractionComponent>();
	if (!InterComp)
	{
		return false;
	}

	if (const AWindLantern* Lantern = Cast<AWindLantern>(InterComp->GetCarriedObject()))
	{
		return !Lantern->IsLit();
	}

	if (const ACarryableObject* Carried = InterComp->GetCarriedObject())
	{
		if (Carried->GetItemTag() == FName("Lantern"))
		{
			if (const UGameInstance* GI = GetGameInstance())
			{
				if (const UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
				{
					return !Story->HasFlag(FName("Wind_LanternLit"));
				}
			}
			return true;
		}
	}

	return false;
}

FText AWindFireSource::GetInteractPromptText_Implementation() const
{
	return FText::FromString(TEXT("Light Lantern at Stove"));
}

// =============================================================================
// AWindCompassBinnacle (Compass Box + Wind-Shield Hood + Compass Lamp)
// =============================================================================

AWindCompassBinnacle::AWindCompassBinnacle()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> WoodFinder(TEXT("/Game/Game/Props/Materials/MI_WC_Wood.MI_WC_Wood"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BoxFinder(TEXT("/Game/Game/Props/Wind/SM_Wind_CompassBox_01.SM_Wind_CompassBox_01"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DialFinder(TEXT("/Game/Game/Props/Wind/SM_Wind_CompassDial_01.SM_Wind_CompassDial_01"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LidFinder(TEXT("/Game/Game/Props/Wind/SM_Wind_CompassLid_01.SM_Wind_CompassLid_01"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> FireFinder(TEXT("/Game/Game/Props/Wind/SM_Wind_LanternFire_01.SM_Wind_LanternFire_01"));

	// The artist made no stand, so the pedestal stays a wooden post (45 cm across, 100 cm tall).
	PedestalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PedestalMesh"));
	PedestalMesh->SetupAttachment(SceneRoot);
	if (CylinderFinder.Succeeded())
	{
		PedestalMesh->SetStaticMesh(CylinderFinder.Object);
	}
	if (WoodFinder.Succeeded())
	{
		PedestalMesh->SetMaterial(0, WoodFinder.Object);
	}
	PedestalMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 50.0f));
	PedestalMesh->SetRelativeScale3D(FVector(0.45f, 0.45f, 1.0f));
	PedestalMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	// Compass box, dial and lid share the artist's frame: box pivot at its centre, lid hinged along the box's -Y rim.
	// Yaw 90 turns that hinge to the binnacle's +X side, so the lid opens away from the helmsman standing aft.
	CompassBowlMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CompassBowlMesh"));
	CompassBowlMesh->SetupAttachment(SceneRoot);
	if (BoxFinder.Succeeded())
	{
		CompassBowlMesh->SetStaticMesh(BoxFinder.Object);
	}
	CompassBowlMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 112.2f));
	CompassBowlMesh->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f));
	CompassBowlMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	CompassDialMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CompassDialMesh"));
	CompassDialMesh->SetupAttachment(CompassBowlMesh);
	if (DialFinder.Succeeded())
	{
		CompassDialMesh->SetStaticMesh(DialFinder.Object);
	}
	CompassDialMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Hinge: (0, -20.9, 11.6) in the box frame, which the box's yaw 90 puts at (20.9, 0) above the box centre.
	HoodPivot = CreateDefaultSubobject<USceneComponent>(TEXT("HoodPivot"));
	HoodPivot->SetupAttachment(SceneRoot);
	HoodPivot->SetRelativeLocation(FVector(20.9f, 0.0f, 123.8f));
	HoodPivot->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f));

	HoodMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HoodMesh"));
	HoodMesh->SetupAttachment(HoodPivot);
	if (LidFinder.Succeeded())
	{
		HoodMesh->SetStaticMesh(LidFinder.Object);
	}
	HoodMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// The lamp is just the flame point in a box corner beside the dial; the lid closes over it.
	CompassLampMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CompassLampMesh"));
	CompassLampMesh->SetupAttachment(SceneRoot);
	CompassLampMesh->SetRelativeLocation(FVector(-15.5f, 15.5f, 115.0f));
	CompassLampMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	CompassFlameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CompassFlameMesh"));
	CompassFlameMesh->SetupAttachment(CompassLampMesh);
	if (FireFinder.Succeeded())
	{
		CompassFlameMesh->SetStaticMesh(FireFinder.Object);
	}
	// The lamp point is on the box floor (dial level). The fire mesh base sits 16.6 cm above its origin; at 1.2x the
	// flame stands on the lamp point, 7 cm tall, under the closed lid.
	CompassFlameMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -19.9f));
	CompassFlameMesh->SetRelativeScale3D(FVector(1.2f));
	CompassFlameMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CompassFlameMesh->SetCastShadow(false);
	CompassFlameMesh->SetVisibility(false);

	CompassLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("CompassLight"));
	CompassLight->SetupAttachment(CompassLampMesh);
	CompassLight->SetRelativeLocation(FVector(0.0f, 0.0f, 8.0f));
	CompassLight->SetIntensity(3500.0f);
	CompassLight->SetAttenuationRadius(550.0f);
	CompassLight->SetLightColor(FLinearColor(1.0f, 0.75f, 0.28f));
	CompassLight->SetCastShadows(false);
	CompassLight->SetVisibility(false);

	LanternDockPoint = CreateDefaultSubobject<USceneComponent>(TEXT("LanternDockPoint"));
	LanternDockPoint->SetupAttachment(SceneRoot);
	LanternDockPoint->SetRelativeLocation(FVector(0.0f, 34.0f, 88.0f));

	InteractableComponent = CreateDefaultSubobject<UInteractableComponent>(TEXT("InteractableComponent"));
	InteractableComponent->SetupAttachment(SceneRoot);
	InteractableComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 155.0f));
	InteractableComponent->SetPromptText(FText::FromString(TEXT("Close Wind Shield")));
}

void AWindCompassBinnacle::BeginPlay()
{
	Super::BeginPlay();

	CachedDirector = Cast<AWindShipDirector>(UGameplayStatics::GetActorOfClass(this, AWindShipDirector::StaticClass()));

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			Story->OnFlagChanged.AddDynamic(this, &AWindCompassBinnacle::HandleStoryFlagChanged);
			if (Story->HasFlag(FName(*HoodClosedFlag)))
			{
				bIsHoodClosed = true;
			}
			if (Story->HasFlag(FName(*CompassLitFlag)))
			{
				bIsHoodClosed = true;
				bIsCompassLit = true;
			}
		}
	}

	RefreshVisualState();
}

void AWindCompassBinnacle::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			Story->OnFlagChanged.RemoveDynamic(this, &AWindCompassBinnacle::HandleStoryFlagChanged);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AWindCompassBinnacle::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// If the compass lamp is lit WITHOUT the wind-shield hood closed, a gust blows it out
	if (bIsCompassLit && !bIsHoodClosed)
	{
		if (!CachedDirector.IsValid())
		{
			CachedDirector = Cast<AWindShipDirector>(UGameplayStatics::GetActorOfClass(this, AWindShipDirector::StaticClass()));
		}
		if (CachedDirector.IsValid() && CachedDirector->GetCurrentGustPhase() == EGustPhase::Blowing)
		{
			bIsCompassLit = false;
			RefreshVisualState();
		}
	}
}

void AWindCompassBinnacle::HandleStoryFlagChanged(FName Flag, bool bNewValue)
{
	if (Flag == FName(*CompassLitFlag) && bNewValue)
	{
		bIsHoodClosed = true;
		bIsCompassLit = true;
		RefreshVisualState();
	}
	else if (Flag == FName(*HoodClosedFlag))
	{
		bIsHoodClosed = bNewValue;
		RefreshVisualState();
	}
}

void AWindCompassBinnacle::RefreshVisualState()
{
	if (HoodPivot)
	{
		// Closed lies flat over the box. Open is the artist's pose: roll swings the lid 124.25 deg up about the
		// hinge (roll applies before the yaw 90 that aligns the box frame), leaning it past upright away from the helm.
		HoodPivot->SetRelativeRotation(bIsHoodClosed ? FRotator(0.0f, 90.0f, 0.0f) : FRotator(0.0f, 90.0f, -124.25f));
	}
	if (CompassFlameMesh)
	{
		CompassFlameMesh->SetVisibility(bIsCompassLit);
	}
	if (CompassLight)
	{
		CompassLight->SetVisibility(bIsCompassLit);
	}
	if (InteractableComponent)
	{
		const bool bFullySolved = bIsHoodClosed && bIsCompassLit;
		InteractableComponent->SetInteractable(!bFullySolved);
		if (!bIsHoodClosed)
		{
			InteractableComponent->SetPromptText(FText::FromString(TEXT("Close Wind Shield")));
		}
		else if (!bIsCompassLit)
		{
			InteractableComponent->SetPromptText(FText::FromString(TEXT("Light Compass Lamp")));
		}
	}
}

void AWindCompassBinnacle::CheckSolvedAndDockLantern(AActor* Interactor)
{
	if (!bIsHoodClosed || !bIsCompassLit)
	{
		return;
	}

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			if (!CompassLitFlag.IsEmpty())
			{
				Story->ApplyEffect(CompassLitFlag);
			}
		}
	}

	// Dock the carried lantern onto the binnacle side hook so the player's hands are free
	if (Interactor)
	{
		if (UInteractionComponent* InterComp = Interactor->FindComponentByClass<UInteractionComponent>())
		{
			if (ACarryableObject* Carried = InterComp->GetCarriedObject())
			{
				if (Carried->GetItemTag() == FName("Lantern"))
				{
					InterComp->DropCarriedObject();
					if (LanternDockPoint)
					{
						Carried->SetActorLocationAndRotation(
							LanternDockPoint->GetComponentLocation(),
							LanternDockPoint->GetComponentRotation());
					}
					if (UInteractableComponent* LanternInteract = Carried->GetInteractableComponent())
					{
						LanternInteract->SetInteractable(false);
					}
				}
			}
		}
	}

	RefreshVisualState();
}

void AWindCompassBinnacle::OnInteract_Implementation(AActor* Interactor)
{
	if (bIsHoodClosed && bIsCompassLit)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		if (USuspicionSubsystem* Suspicion = World->GetSubsystem<USuspicionSubsystem>())
		{
			Suspicion->NotifyMinorMagicInstantAction(Interactor);
		}
	}

	bool bCarryingLitLantern = false;
	if (Interactor)
	{
		if (const UInteractionComponent* InterComp = Interactor->FindComponentByClass<UInteractionComponent>())
		{
			if (const AWindLantern* Lantern = Cast<AWindLantern>(InterComp->GetCarriedObject()))
			{
				bCarryingLitLantern = Lantern->IsLit();
			}
			else if (const ACarryableObject* Carried = InterComp->GetCarriedObject())
			{
				if (Carried->GetItemTag() == FName("Lantern"))
				{
					if (const UGameInstance* GI = GetGameInstance())
					{
						if (const UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
						{
							bCarryingLitLantern = Story->HasFlag(FName("Wind_LanternLit"));
						}
					}
				}
			}
		}
	}

	if (!bIsHoodClosed)
	{
		bIsHoodClosed = true;

		USoundBase* HoodSound = CloseHoodSound ? CloseHoodSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Action_Close.SFX_Action_Close"));
		if (HoodSound)
		{
			UGameSettingsSubsystem::PlayWorldSoundAtLocation(this, HoodSound, GetActorLocation());
		}

		if (UGameInstance* GI = GetGameInstance())
		{
			if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
			{
				if (!HoodClosedFlag.IsEmpty())
				{
					Story->ApplyEffect(HoodClosedFlag);
				}
			}
		}

		// If the player is already holding the lit lantern when closing the hood, light the compass inside the hood in one step
		if (bCarryingLitLantern)
		{
			bIsCompassLit = true;
			USoundBase* LampSound = IgniteSound ? IgniteSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Notify_Popup.SFX_Notify_Popup"));
			if (LampSound)
			{
				UGameSettingsSubsystem::PlayWorldSoundAtLocation(this, LampSound, GetActorLocation());
			}
		}

		RefreshVisualState();
		CheckSolvedAndDockLantern(Interactor);
		return;
	}

	if (bCarryingLitLantern && !bIsCompassLit)
	{
		bIsCompassLit = true;
		USoundBase* LampSound = IgniteSound ? IgniteSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Notify_Popup.SFX_Notify_Popup"));
		if (LampSound)
		{
			UGameSettingsSubsystem::PlayWorldSoundAtLocation(this, LampSound, GetActorLocation());
		}
		RefreshVisualState();
		CheckSolvedAndDockLantern(Interactor);
	}
}

bool AWindCompassBinnacle::CanInteract_Implementation(AActor* Interactor) const
{
	if (bIsHoodClosed && bIsCompassLit)
	{
		return false;
	}

	if (!bIsHoodClosed)
	{
		return true;
	}

	// Hood is closed; can interact if carrying the lit lantern
	if (Interactor)
	{
		if (const UInteractionComponent* InterComp = Interactor->FindComponentByClass<UInteractionComponent>())
		{
			if (const AWindLantern* Lantern = Cast<AWindLantern>(InterComp->GetCarriedObject()))
			{
				return Lantern->IsLit();
			}
			if (const ACarryableObject* Carried = InterComp->GetCarriedObject())
			{
				if (Carried->GetItemTag() == FName("Lantern"))
				{
					if (const UGameInstance* GI = GetGameInstance())
					{
						if (const UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
						{
							return Story->HasFlag(FName("Wind_LanternLit"));
						}
					}
				}
			}
		}
	}

	return false;
}

FText AWindCompassBinnacle::GetInteractPromptText_Implementation() const
{
	if (!bIsHoodClosed)
	{
		return FText::FromString(TEXT("Close Wind Shield"));
	}
	return FText::FromString(TEXT("Light Compass Lamp"));
}

// =============================================================================
// AWindBucketPulley (Hanging Bucket, High Pulley, and Sail Reefing)
// =============================================================================

AWindBucketPulley::AWindBucketPulley()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));

	PulleyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PulleyMesh"));
	PulleyMesh->SetupAttachment(SceneRoot);
	if (CylinderFinder.Succeeded())
	{
		PulleyMesh->SetStaticMesh(CylinderFinder.Object);
	}
	PulleyMesh->SetRelativeLocation(FVector(25.0f, 35.0f, 210.0f));
	PulleyMesh->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	PulleyMesh->SetRelativeScale3D(FVector(0.45f, 0.45f, 0.25f));
	PulleyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	HookPostMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HookPostMesh"));
	HookPostMesh->SetupAttachment(SceneRoot);
	if (CylinderFinder.Succeeded())
	{
		HookPostMesh->SetStaticMesh(CylinderFinder.Object);
	}
	HookPostMesh->SetRelativeLocation(FVector(0.0f, -95.0f, 55.0f));
	HookPostMesh->SetRelativeScale3D(FVector(0.25f, 0.25f, 1.1f));
	HookPostMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	BucketPivot = CreateDefaultSubobject<USceneComponent>(TEXT("BucketPivot"));
	BucketPivot->SetupAttachment(SceneRoot);
	BucketPivot->SetRelativeLocation(FVector(25.0f, -85.0f, 560.0f));

	BucketRopeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BucketRopeMesh"));
	BucketRopeMesh->SetupAttachment(BucketPivot);
	if (CylinderFinder.Succeeded())
	{
		BucketRopeMesh->SetStaticMesh(CylinderFinder.Object);
	}
	BucketRopeMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -180.0f));
	BucketRopeMesh->SetRelativeScale3D(FVector(0.04f, 0.04f, 3.6f));
	BucketRopeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	BucketMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BucketMesh"));
	BucketMesh->SetupAttachment(BucketPivot);
	if (CylinderFinder.Succeeded())
	{
		BucketMesh->SetStaticMesh(CylinderFinder.Object);
	}
	BucketMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -360.0f));
	BucketMesh->SetRelativeScale3D(FVector(0.42f, 0.42f, 0.48f));
	BucketMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	SailPivot = CreateDefaultSubobject<USceneComponent>(TEXT("SailPivot"));
	SailPivot->SetupAttachment(SceneRoot);
	SailPivot->SetRelativeLocation(FVector(35.0f, 0.0f, 560.0f));

	SailMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SailMesh"));
	SailMesh->SetupAttachment(SailPivot);
	if (CubeFinder.Succeeded())
	{
		SailMesh->SetStaticMesh(CubeFinder.Object);
	}
	SailMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -180.0f));
	SailMesh->SetRelativeScale3D(FVector(0.18f, 5.2f, 3.4f));
	SailMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	InteractableComponent = CreateDefaultSubobject<UInteractableComponent>(TEXT("InteractableComponent"));
	InteractableComponent->SetupAttachment(HookPostMesh);
	InteractableComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 80.0f));
	InteractableComponent->SetPromptText(FText::FromString(TEXT("Unhook Bucket")));
}

void AWindBucketPulley::BeginPlay()
{
	Super::BeginPlay();

	CachedDirector = Cast<AWindShipDirector>(UGameplayStatics::GetActorOfClass(this, AWindShipDirector::StaticClass()));

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			Story->OnFlagChanged.AddDynamic(this, &AWindBucketPulley::HandleStoryFlagChanged);
			if (Story->HasFlag(FName(*UnhookedFlag)))
			{
				bBucketUnhooked = true;
			}
			if (Story->HasFlag(FName(*SailLoweredFlag)))
			{
				bBucketUnhooked = true;
				bSailLowered = true;
			}
		}
	}

	RefreshVisualState();
}

void AWindBucketPulley::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			Story->OnFlagChanged.RemoveDynamic(this, &AWindBucketPulley::HandleStoryFlagChanged);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AWindBucketPulley::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bBucketUnhooked)
	{
		return;
	}

	if (!CachedDirector.IsValid())
	{
		CachedDirector = Cast<AWindShipDirector>(UGameplayStatics::GetActorOfClass(this, AWindShipDirector::StaticClass()));
	}

	if (!bSailLowered)
	{
		const bool bIsBlowing = CachedDirector.IsValid() && (CachedDirector->GetCurrentGustPhase() == EGustPhase::Blowing);
		if (bIsBlowing)
		{
			GustStrikeProgress = FMath::Min(1.0f, GustStrikeProgress + DeltaTime * 1.4f);
			const float SwingRoll = FMath::Lerp(0.0f, -20.0f, FMath::InterpEaseIn(0.0f, 1.0f, GustStrikeProgress, 2.0f));
			if (BucketPivot)
			{
				BucketPivot->SetRelativeRotation(FRotator(0.0f, 0.0f, SwingRoll));
			}

			if (GustStrikeProgress >= 1.0f)
			{
				bSailLowered = true;

				USoundBase* Clank = PulleyClankSound ? PulleyClankSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Action_Place.SFX_Action_Place"));
				if (Clank)
				{
					UGameSettingsSubsystem::PlayWorldSoundAtLocation(this, Clank, PulleyMesh ? PulleyMesh->GetComponentLocation() : GetActorLocation());
				}

				USoundBase* Rope = RopePullSound ? RopePullSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Action_Open.SFX_Action_Open"));
				if (Rope)
				{
					UGameSettingsSubsystem::PlayWorldSoundAtLocation(this, Rope, SailMesh ? SailMesh->GetComponentLocation() : GetActorLocation());
				}

				if (UGameInstance* GI = GetGameInstance())
				{
					if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
					{
						if (!SailLoweredFlag.IsEmpty())
						{
							Story->ApplyEffect(SailLoweredFlag);
						}
					}
				}
				RefreshVisualState();
			}
		}
		else
		{
			float RollDeg = 0.0f;
			float PitchDeg = 0.0f;
			if (CachedDirector.IsValid())
			{
				CachedDirector->GetCurrentRollPitch(RollDeg, PitchDeg);
			}
			if (BucketPivot)
			{
				BucketPivot->SetRelativeRotation(FRotator(0.0f, 0.0f, -RollDeg * 1.5f));
			}
		}
	}
	else
	{
		// Gently sway the unhooked bucket after striking the pulley
		float RollDeg = 0.0f;
		float PitchDeg = 0.0f;
		if (CachedDirector.IsValid())
		{
			CachedDirector->GetCurrentRollPitch(RollDeg, PitchDeg);
		}
		if (BucketPivot)
		{
			BucketPivot->SetRelativeRotation(FRotator(0.0f, 0.0f, -15.0f - RollDeg * 1.2f));
		}
	}
}

void AWindBucketPulley::HandleStoryFlagChanged(FName Flag, bool bNewValue)
{
	if (Flag == FName(*SailLoweredFlag) && bNewValue)
	{
		bBucketUnhooked = true;
		bSailLowered = true;
		RefreshVisualState();
	}
	else if (Flag == FName(*UnhookedFlag))
	{
		bBucketUnhooked = bNewValue;
		RefreshVisualState();
	}
}

void AWindBucketPulley::RefreshVisualState()
{
	if (InteractableComponent)
	{
		InteractableComponent->SetInteractable(!bBucketUnhooked && !bSailLowered);
	}
	if (SailPivot)
	{
		// Reefed sail is furled up toward the yardarm
		SailPivot->SetRelativeScale3D(bSailLowered ? FVector(1.0f, 1.0f, 0.25f) : FVector(1.0f, 1.0f, 1.0f));
	}
}

void AWindBucketPulley::OnInteract_Implementation(AActor* Interactor)
{
	if (bBucketUnhooked || bSailLowered)
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		if (USuspicionSubsystem* Suspicion = World->GetSubsystem<USuspicionSubsystem>())
		{
			Suspicion->NotifyMinorMagicInstantAction(Interactor);
		}
	}

	bBucketUnhooked = true;
	GustStrikeProgress = 0.0f;

	USoundBase* Sound = UnhookSound ? UnhookSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Action_Unhook.SFX_Action_Unhook"));
	if (Sound)
	{
		UGameSettingsSubsystem::PlayWorldSoundAtLocation(this, Sound, GetActorLocation());
	}

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			if (!UnhookedFlag.IsEmpty())
			{
				Story->ApplyEffect(UnhookedFlag);
			}
		}
	}

	RefreshVisualState();
}

bool AWindBucketPulley::CanInteract_Implementation(AActor* Interactor) const
{
	return !bBucketUnhooked && !bSailLowered;
}

FText AWindBucketPulley::GetInteractPromptText_Implementation() const
{
	return FText::FromString(TEXT("Unhook Bucket"));
}

// =============================================================================
// AWindHangingLamp (Cargo Hold Pendulum Lamp)
// =============================================================================

AWindHangingLamp::AWindHangingLamp()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	PendulumPivot = CreateDefaultSubobject<USceneComponent>(TEXT("PendulumPivot"));
	PendulumPivot->SetupAttachment(SceneRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	ChainMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ChainMesh"));
	ChainMesh->SetupAttachment(PendulumPivot);
	if (CylinderFinder.Succeeded())
	{
		ChainMesh->SetStaticMesh(CylinderFinder.Object);
	}
	ChainMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -45.0f));
	ChainMesh->SetRelativeScale3D(FVector(0.04f, 0.04f, 0.9f));
	ChainMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	LampMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LampMesh"));
	LampMesh->SetupAttachment(PendulumPivot);
	if (SphereFinder.Succeeded())
	{
		LampMesh->SetStaticMesh(SphereFinder.Object);
	}
	LampMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -95.0f));
	LampMesh->SetRelativeScale3D(FVector(0.32f, 0.32f, 0.38f));
	LampMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	LampLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("LampLight"));
	LampLight->SetupAttachment(LampMesh);
	LampLight->SetRelativeLocation(FVector(0.0f, 0.0f, -20.0f));
	LampLight->SetIntensity(2800.0f);
	LampLight->SetAttenuationRadius(750.0f);
	LampLight->SetLightColor(FLinearColor(1.0f, 0.72f, 0.32f));
	LampLight->SetCastShadows(false);
}

void AWindHangingLamp::BeginPlay()
{
	Super::BeginPlay();
	CachedDirector = Cast<AWindShipDirector>(UGameplayStatics::GetActorOfClass(this, AWindShipDirector::StaticClass()));
}

void AWindHangingLamp::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!CachedDirector.IsValid())
	{
		CachedDirector = Cast<AWindShipDirector>(UGameplayStatics::GetActorOfClass(this, AWindShipDirector::StaticClass()));
	}

	if (CachedDirector.IsValid() && PendulumPivot)
	{
		float RollDeg = 0.0f;
		float PitchDeg = 0.0f;
		CachedDirector->GetCurrentRollPitch(RollDeg, PitchDeg);
		PendulumPivot->SetRelativeRotation(FRotator(-PitchDeg * TiltVisualMultiplier, 0.0f, -RollDeg * TiltVisualMultiplier));

		const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
		if (FMath::Abs(RollDeg) > 4.0f && (Now - LastCreakTime > 3.5f))
		{
			LastCreakTime = Now;
			USoundBase* Creak = ShipCreakSound ? ShipCreakSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Wind_ShipCreak.SFX_Wind_ShipCreak"));
			if (Creak)
			{
				UGameSettingsSubsystem::PlayWorldSoundAtLocation(this, Creak, GetActorLocation(), 0.7f, FMath::RandRange(0.9f, 1.1f));
			}
		}
	}
}

// =============================================================================
// AWindBilgeWater (Cargo Hold Pooling Water & Hull Leak Spray)
// =============================================================================

AWindBilgeWater::AWindBilgeWater()
{
	PrimaryActorTick.bCanEverTick = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	WaterPivot = CreateDefaultSubobject<USceneComponent>(TEXT("WaterPivot"));
	WaterPivot->SetupAttachment(SceneRoot);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeFinder(TEXT("/Engine/BasicShapes/Cone.Cone"));

	WaterPlaneMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WaterPlaneMesh"));
	WaterPlaneMesh->SetupAttachment(WaterPivot);
	if (CubeFinder.Succeeded())
	{
		WaterPlaneMesh->SetStaticMesh(CubeFinder.Object);
	}
	WaterPlaneMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 8.0f));
	WaterPlaneMesh->SetRelativeScale3D(FVector(14.0f, 8.5f, 0.12f));
	WaterPlaneMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	LeakSprayMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeakSprayMesh"));
	LeakSprayMesh->SetupAttachment(SceneRoot);
	if (ConeFinder.Succeeded())
	{
		LeakSprayMesh->SetStaticMesh(ConeFinder.Object);
	}
	LeakSprayMesh->SetRelativeLocation(FVector(0.0f, 410.0f, 65.0f));
	LeakSprayMesh->SetRelativeRotation(FRotator(0.0f, 0.0f, 90.0f));
	LeakSprayMesh->SetRelativeScale3D(FVector(0.35f, 0.35f, 0.85f));
	LeakSprayMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	LeakAudioComponent = CreateDefaultSubobject<UAudioComponent>(TEXT("LeakAudioComponent"));
	LeakAudioComponent->SetupAttachment(SceneRoot);
	LeakAudioComponent->bAutoActivate = false;
}

void AWindBilgeWater::BeginPlay()
{
	Super::BeginPlay();

	if (LeakAudioComponent && !LeakAudioComponent->AttenuationSettings)
	{
		LeakAudioComponent->AttenuationSettings = LoadObject<USoundAttenuation>(nullptr, TEXT("/Game/Game/Audio/SA_WorldDefault.SA_WorldDefault"));
	}

	CachedDirector = Cast<AWindShipDirector>(UGameplayStatics::GetActorOfClass(this, AWindShipDirector::StaticClass()));

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			Story->OnFlagChanged.AddDynamic(this, &AWindBilgeWater::HandleStoryFlagChanged);
			bLeakPlugged = Story->HasFlag(FName(*LeakPluggedFlag));
		}
	}

	if (LeakSprayMesh)
	{
		LeakSprayMesh->SetVisibility(!bLeakPlugged, true);
	}
	if (WaterPlaneMesh)
	{
		WaterPlaneMesh->SetVisibility(!bLeakPlugged, true);
	}
	SetActorHiddenInGame(bLeakPlugged);

	if (!bLeakPlugged)
	{
		USoundBase* LeakSound = WaterLeakSound ? WaterLeakSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Wind_WaterLeak.SFX_Wind_WaterLeak"));
		if (LeakSound && LeakAudioComponent)
		{
			LeakAudioComponent->SetSound(LeakSound);
			LeakAudioComponent->FadeIn(1.0f);
		}
	}
}

void AWindBilgeWater::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			Story->OnFlagChanged.RemoveDynamic(this, &AWindBilgeWater::HandleStoryFlagChanged);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AWindBilgeWater::HandleStoryFlagChanged(FName Flag, bool bNewValue)
{
	if (Flag == FName(*LeakPluggedFlag))
	{
		bLeakPlugged = bNewValue;
		if (LeakSprayMesh)
		{
			LeakSprayMesh->SetVisibility(!bLeakPlugged, true);
		}
		if (WaterPlaneMesh)
		{
			WaterPlaneMesh->SetVisibility(!bLeakPlugged, true);
		}
		SetActorHiddenInGame(bLeakPlugged);

		if (bLeakPlugged && LeakAudioComponent && LeakAudioComponent->IsPlaying())
		{
			LeakAudioComponent->FadeOut(1.5f, 0.0f);
		}
	}
}

void AWindBilgeWater::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!CachedDirector.IsValid())
	{
		CachedDirector = Cast<AWindShipDirector>(UGameplayStatics::GetActorOfClass(this, AWindShipDirector::StaticClass()));
	}

	if (bLeakPlugged)
	{
		DrainAlpha = FMath::Min(1.0f, DrainAlpha + DeltaTime * 0.25f);
	}

	if (WaterPivot)
	{
		float RollDeg = 0.0f;
		float PitchDeg = 0.0f;
		if (CachedDirector.IsValid())
		{
			CachedDirector->GetCurrentRollPitch(RollDeg, PitchDeg);
		}
		const float ZHeight = FMath::Lerp(0.0f, -25.0f, DrainAlpha);
		WaterPivot->SetRelativeLocation(FVector(0.0f, RollDeg * 12.0f, ZHeight));
		WaterPivot->SetRelativeRotation(FRotator(PitchDeg * 0.35f, 0.0f, RollDeg * 0.45f));
	}
}

