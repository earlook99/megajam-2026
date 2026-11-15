// Copyright Epic Games, Inc. All Rights Reserved.

#include "Interaction/CarrySlot.h"
#include "Checkpoint/CheckpointSubsystem.h"
#include "Interaction/CarryableObject.h"
#include "Interaction/RollableObject.h"
#include "Interaction/InteractableComponent.h"
#include "Interaction/InteractionComponent.h"
#include "UI/GameSettingsSubsystem.h"
#include "Sound/SoundAttenuation.h"
#include "Story/StoryStateSubsystem.h"
#include "LittleGod.h"
#include "Kismet/GameplayStatics.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"

ACarrySlot::ACarrySlot()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	DetectionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("DetectionSphere"));
	DetectionSphere->SetupAttachment(SceneRoot);
	DetectionSphere->InitSphereRadius(130.0f);
	DetectionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	DetectionSphere->SetCollisionObjectType(ECC_WorldDynamic);
	DetectionSphere->SetCollisionResponseToAllChannels(ECR_Overlap);
	DetectionSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	DetectionSphere->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	DetectionSphere->SetGenerateOverlapEvents(true);

	OverlapSphere = CreateDefaultSubobject<USphereComponent>(TEXT("OverlapSphere"));
	OverlapSphere->SetupAttachment(SceneRoot);
	OverlapSphere->InitSphereRadius(90.0f);
	OverlapSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	OverlapSphere->SetCollisionObjectType(ECC_WorldDynamic);
	OverlapSphere->SetCollisionResponseToAllChannels(ECR_Overlap);
	OverlapSphere->SetGenerateOverlapEvents(true);

	SnapPoint = CreateDefaultSubobject<USceneComponent>(TEXT("SnapPoint"));
	SnapPoint->SetupAttachment(SceneRoot);

	InteractableComponent = CreateDefaultSubobject<UInteractableComponent>(TEXT("InteractableComponent"));
	InteractableComponent->SetupAttachment(SceneRoot);
	InteractableComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 30.0f));
	InteractableComponent->SetInteractionRadius(200.0f);

	PlacedLoopAudioComponent = CreateDefaultSubobject<UAudioComponent>(TEXT("PlacedLoopAudioComponent"));
	PlacedLoopAudioComponent->SetupAttachment(SceneRoot);
	PlacedLoopAudioComponent->bAutoActivate = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	SteamVFXMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SteamVFXMesh"));
	SteamVFXMesh->SetupAttachment(SnapPoint);
	if (SphereFinder.Succeeded())
	{
		SteamVFXMesh->SetStaticMesh(SphereFinder.Object);
	}
	SteamVFXMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 35.0f));
	SteamVFXMesh->SetRelativeScale3D(FVector(0.28f, 0.28f, 0.45f));
	SteamVFXMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SteamVFXMesh->SetCastShadow(false);
	SteamVFXMesh->SetVisibility(false);
}

void ACarrySlot::BeginPlay()
{
	Super::BeginPlay();

	if (PlacedLoopAudioComponent && !PlacedLoopAudioComponent->AttenuationSettings)
	{
		PlacedLoopAudioComponent->AttenuationSettings = LoadObject<USoundAttenuation>(nullptr, TEXT("/Game/Game/Audio/SA_WorldDefault.SA_WorldDefault"));
	}

	// On a checkpoint reload, UCheckpointSubsystem::ApplyRestoredWorldState places the saved objects into their saved slots
	// after every BeginPlay. Placing anything here first could take an object the snapshot puts elsewhere and block it.
	const UGameInstance* GameInstance = GetGameInstance();
	const UCheckpointSubsystem* CheckpointSubsystem = GameInstance ? GameInstance->GetSubsystem<UCheckpointSubsystem>() : nullptr;
	const bool bSnapshotRestorePending = CheckpointSubsystem && CheckpointSubsystem->HasPendingWorldStateRestore();

	if (OverlapSphere)
	{
		OverlapSphere->OnComponentBeginOverlap.AddDynamic(this, &ACarrySlot::OnOverlapSphereBeginOverlap);
	}

	if (OverlapSphere && !bSnapshotRestorePending)
	{
		// Check for already overlapping candidates on BeginPlay
		TArray<AActor*> OverlappingActors;
		OverlapSphere->GetOverlappingActors(OverlappingActors);
		for (AActor* Actor : OverlappingActors)
		{
			if (ACarryableObject* Candidate = Cast<ACarryableObject>(Actor))
			{
				if (!Candidate->IsCarried() && CanAcceptObject(Candidate))
				{
					PlaceObject(Candidate, nullptr, true, false);
					break;
				}
			}
			else if (ARollableObject* RollCandidate = Cast<ARollableObject>(Actor))
			{
				if (CanAcceptRollableObject(RollCandidate))
				{
					PlaceRollableObject(RollCandidate, nullptr, true, false);
					break;
				}
			}
		}
	}

	if (!bSnapshotRestorePending)
	{
		if (IsRestoreFlagActive())
		{
			if (!RestorePlacementFromStoryFlag())
			{
				UE_LOG(LogLittleGod, Warning, TEXT("%s: restore flag '%s' is set but no object with ItemTag '%s' could be placed."),
					*GetName(), *GetRestoreFlag().ToString(), *RequiredItemTag.ToString());
			}
		}
		else if (InitialPlacedObject && !PlacedObject.IsValid())
		{
			PlaceObject(InitialPlacedObject, nullptr, false, false);
		}
	}

	const bool bIsPotSlot = (RequiredItemTag == FName("Pot") || OnPlacedEffect.Contains(TEXT("PotOnStove")));
	if (bIsPotSlot && SteamPuffs.Num() == 0 && SnapPoint)
	{
		UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		UMaterialInterface* MistMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Game/Chapters/Wind/M_WindMist.M_WindMist"));
		if (!MistMat)
		{
			MistMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Game/LookDev/Materials/MI_WC_Cloud.MI_WC_Cloud"));
		}

		for (int32 i = 0; i < 4; ++i)
		{
			const FName PuffName = *FString::Printf(TEXT("SteamPuff_%d"), i);
			UStaticMeshComponent* Puff = NewObject<UStaticMeshComponent>(this, PuffName);
			if (Puff)
			{
				Puff->RegisterComponent();
				Puff->AttachToComponent(SnapPoint, FAttachmentTransformRules::KeepRelativeTransform);
				if (SphereMesh)
				{
					Puff->SetStaticMesh(SphereMesh);
				}
				if (MistMat)
				{
					UMaterialInstanceDynamic* DynMat = UMaterialInstanceDynamic::Create(MistMat, this);
					if (DynMat)
					{
						DynMat->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.0f, 1.0f, 1.0f, 0.45f));
						DynMat->SetScalarParameterValue(TEXT("Opacity"), 0.35f);
						Puff->SetMaterial(0, DynMat);
					}
					else
					{
						Puff->SetMaterial(0, MistMat);
					}
				}
				Puff->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Puff->SetCastShadow(false);
				Puff->SetVisibility(false);
				SteamPuffs.Add(Puff);
			}
		}
	}
}

void ACarrySlot::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (SteamVFXMesh)
	{
		SteamVFXMesh->SetVisibility(false);
	}

	const bool bBoiling = IsBoilingPot();
	if (!bBoiling)
	{
		for (UStaticMeshComponent* Puff : SteamPuffs)
		{
			if (Puff && Puff->IsVisible())
			{
				Puff->SetVisibility(false);
			}
		}
		return;
	}

	const float TimeSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	const int32 NumPuffs = SteamPuffs.Num();
	for (int32 i = 0; i < NumPuffs; ++i)
	{
		UStaticMeshComponent* Puff = SteamPuffs[i];
		if (!Puff)
		{
			continue;
		}

		const float Phase = (TimeSec * 0.65f) + (float)i / (float)FMath::Max(1, NumPuffs);
		const float Cycle = FMath::Fmod(Phase, 1.0f);

		const float Z = FMath::Lerp(55.0f, 150.0f, Cycle);
		const float SwayX = FMath::Sin(TimeSec * 2.6f + i * 1.5f) * (12.0f * Cycle);
		const float SwayY = FMath::Cos(TimeSec * 2.0f + i * 1.8f) * (12.0f * Cycle);

		const float ScaleEnvelope = FMath::Sin(Cycle * PI);
		const float ScaleBase = FMath::Lerp(0.25f, 0.58f, Cycle) * ScaleEnvelope;
		const FVector Scale3D(ScaleBase, ScaleBase, ScaleBase * 0.85f);

		Puff->SetRelativeLocation(FVector(SwayX, SwayY, Z));
		Puff->SetRelativeScale3D(Scale3D);

		if (!Puff->IsVisible())
		{
			Puff->SetVisibility(true);
		}
	}
}

bool ACarrySlot::IsBoilingPot() const
{
	const bool bIsPotSlot = (RequiredItemTag == FName("Pot") || OnPlacedEffect.Contains(TEXT("PotOnStove")));
	if (!bIsPotSlot)
	{
		return false;
	}

	if (PlacedObject.IsValid())
	{
		return true;
	}

	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UStoryStateSubsystem* Story = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			if (Story->HasFlag(TEXT("Sun_PotOnStove")))
			{
				return true;
			}
		}
	}

	return false;
}

void ACarrySlot::OnOverlapSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!bAutoPlaceOnOverlap || IsOccupied())
	{
		return;
	}

	if (ACarryableObject* Candidate = Cast<ACarryableObject>(OtherActor))
	{
		if (!Candidate->IsCarried() && CanAcceptObject(Candidate))
		{
			PlaceObject(Candidate, nullptr, true);
			return;
		}
	}

	if (ARollableObject* RollCandidate = Cast<ARollableObject>(OtherActor))
	{
		if (CanAcceptRollableObject(RollCandidate))
		{
			PlaceRollableObject(RollCandidate, nullptr, true);
			return;
		}
	}
}

void ACarrySlot::ApplyStoryEffect(const FString& EffectString) const
{
	if (EffectString.IsEmpty())
	{
		return;
	}

	if (UGameInstance* GI = GetGameInstance())
	{
		if (UStoryStateSubsystem* StorySubsystem = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			StorySubsystem->ApplyEffect(EffectString);
		}
	}
}

bool ACarrySlot::EvaluateStoryCondition(const FString& ConditionString) const
{
	if (ConditionString.IsEmpty())
	{
		return true;
	}

	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UStoryStateSubsystem* StorySubsystem = GI->GetSubsystem<UStoryStateSubsystem>())
		{
			return StorySubsystem->EvaluateCondition(ConditionString);
		}
	}

	return true;
}

void ACarrySlot::OnInteract_Implementation(AActor* Interactor)
{
	if (!Interactor)
	{
		return;
	}

	if (UInteractionComponent* InteractionComp = Interactor->FindComponentByClass<UInteractionComponent>())
	{
		if (InteractionComp->IsRollingObject())
		{
			if (ARollableObject* RollingObj = InteractionComp->GetCurrentRollingObject())
			{
				if (CanAcceptRollableObject(RollingObj))
				{
					PlaceRollableObject(RollingObj, Interactor, true);
					return;
				}
			}
		}
		InteractionComp->PlaceCarriedObjectInSlot(this);
	}
}

bool ACarrySlot::CanInteract_Implementation(AActor* Interactor) const
{
	if (!Interactor || IsOccupied())
	{
		return false;
	}

	const UInteractionComponent* InteractionComp = Interactor->FindComponentByClass<UInteractionComponent>();
	if (!InteractionComp)
	{
		return false;
	}

	if (InteractionComp->IsRollingObject())
	{
		return CanAcceptRollableObject(InteractionComp->GetCurrentRollingObject());
	}

	if (InteractionComp->IsCarryingRollableObject())
	{
		return CanAcceptRollableObject(InteractionComp->GetCarriedRollableObject());
	}

	if (InteractionComp->IsCarryingCarryableObject())
	{
		return CanAcceptObject(InteractionComp->GetCarriedObject());
	}

	return false;
}

FText ACarrySlot::GetInteractPromptText_Implementation() const
{
	if (InteractableComponent)
	{
		return InteractableComponent->GetPromptText();
	}
	return NSLOCTEXT("Interaction", "PlacePrompt", "Place");
}

bool ACarrySlot::CanAcceptObject(const ACarryableObject* Object) const
{
	if (!Object || IsOccupied() || Object->GetCurrentSlot() != nullptr)
	{
		return false;
	}

	if (PrerequisiteLowerSlot && !PrerequisiteLowerSlot->IsOccupied())
	{
		return false;
	}

	if (!RequiredItemTag.IsNone() && Object->GetItemTag() != RequiredItemTag)
	{
		return false;
	}

	if (!EvaluateStoryCondition(PlaceCondition))
	{
		return false;
	}

	return true;
}

bool ACarrySlot::CanAcceptRollableObject(const ARollableObject* Object) const
{
	if (!Object || IsOccupied() || Object->IsFixed() || Object->GetCurrentSlot() != nullptr)
	{
		return false;
	}

	if (Object->GetItemTag() == FName("Cork") && Object->IsCarried())
	{
		return false;
	}

	if (PrerequisiteLowerSlot && !PrerequisiteLowerSlot->IsOccupied())
	{
		return false;
	}

	const FName RollTag = Object->GetItemTag();
	if (!RequiredItemTag.IsNone())
	{
		if (!RollTag.IsNone())
		{
			if (RollTag != RequiredItemTag)
			{
				return false;
			}
		}
		else
		{
			// Allow untagged snowballs (e.g. default BP_Snowball) into Snowball slots in order,
			// but block them from entering Hat or Nose decoration slots.
			if (!RequiredItemTag.ToString().Contains(TEXT("Snowball")))
			{
				return false;
			}
		}
	}

	if (!EvaluateStoryCondition(PlaceCondition))
	{
		return false;
	}

	return true;
}

bool ACarrySlot::CanRemoveItem() const
{
	if (!bAllowRemovingPlacedItem || (!PlacedObject.IsValid() && !PlacedRollableObject.IsValid()))
	{
		return false;
	}

	if (DependentUpperSlot && DependentUpperSlot->IsOccupied())
	{
		return false;
	}

	return true;
}

FName ACarrySlot::GetRestoreFlag() const
{
	if (!RestoredByFlag.IsNone())
	{
		return RestoredByFlag;
	}

	TArray<FString> Tokens;
	OnPlacedEffect.ParseIntoArray(Tokens, TEXT(","), true);
	if (Tokens.Num() > 0)
	{
		const FString First = Tokens[0].TrimStartAndEnd();
		if (!First.IsEmpty() && !First.StartsWith(TEXT("!")))
		{
			return FName(*First);
		}
	}

	return NAME_None;
}

bool ACarrySlot::IsRestoreFlagActive() const
{
	const FName Flag = GetRestoreFlag();
	if (Flag.IsNone())
	{
		return false;
	}

	const UGameInstance* GI = GetGameInstance();
	const UStoryStateSubsystem* StorySubsystem = GI ? GI->GetSubsystem<UStoryStateSubsystem>() : nullptr;
	return StorySubsystem && StorySubsystem->HasFlag(Flag);
}

bool ACarrySlot::RestorePlacementFromStoryFlag()
{
	if (IsOccupied())
	{
		return true;
	}

	if (ACarryableObject* TargetObj = RestoreTargetObject ? RestoreTargetObject.Get() : InitialPlacedObject.Get())
	{
		if (PlaceObject(TargetObj, nullptr, false, false))
		{
			return true;
		}
	}

	if (RestoreTargetRollableObject && PlaceRollableObject(RestoreTargetRollableObject.Get(), nullptr, false, false))
	{
		return true;
	}

	// Without an explicit target, take only an object of this slot's exact item type: untagged rollables also pass
	// CanAcceptRollableObject for Snowball slots and could be a different ball.
	UWorld* World = GetWorld();
	if (RequiredItemTag.IsNone() || !World)
	{
		return false;
	}

	ACarryableObject* BestCarryable = nullptr;
	float BestCarryableDistSq = TNumericLimits<float>::Max();
	for (TActorIterator<ACarryableObject> It(World); It; ++It)
	{
		ACarryableObject* Candidate = *It;
		if (Candidate && Candidate->GetItemTag() == RequiredItemTag && !Candidate->IsCarried() && CanAcceptObject(Candidate))
		{
			const float DistSq = FVector::DistSquared(GetActorLocation(), Candidate->GetActorLocation());
			if (DistSq < BestCarryableDistSq)
			{
				BestCarryableDistSq = DistSq;
				BestCarryable = Candidate;
			}
		}
	}

	if (BestCarryable && PlaceObject(BestCarryable, nullptr, false, false))
	{
		return true;
	}

	ARollableObject* BestRollable = nullptr;
	float BestRollableDistSq = TNumericLimits<float>::Max();
	for (TActorIterator<ARollableObject> It(World); It; ++It)
	{
		ARollableObject* Candidate = *It;
		if (Candidate && Candidate->GetItemTag() == RequiredItemTag && !Candidate->IsCarried() && CanAcceptRollableObject(Candidate))
		{
			const float DistSq = FVector::DistSquared(GetActorLocation(), Candidate->GetActorLocation());
			if (DistSq < BestRollableDistSq)
			{
				BestRollableDistSq = DistSq;
				BestRollable = Candidate;
			}
		}
	}

	return BestRollable && PlaceRollableObject(BestRollable, nullptr, false, false);
}

bool ACarrySlot::PlaceObject(ACarryableObject* Object, AActor* Placer, bool bApplyStoryEffect, bool bPlaySound)
{
	if (!CanAcceptObject(Object))
	{
		return false;
	}

	PlacedObject = Object;
	Object->NotifyPlacedInSlot(this, Placer);

	if (InteractableComponent)
	{
		InteractableComponent->SetPromptFocused(false);
		InteractableComponent->SetPromptVisible(false);
	}

	if (bApplyStoryEffect)
	{
		ApplyStoryEffect(OnPlacedEffect);
	}

	ReceiveOnItemPlaced(Object, Placer);
	OnItemPlaced.Broadcast(this, Object, Placer);

	if (bPlaySound)
	{
		USoundBase* SoundToPlay = PlaceSound;
		if (!SoundToPlay)
		{
			SoundToPlay = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Action_Place.SFX_Action_Place"));
		}
		if (SoundToPlay)
		{
			UGameSettingsSubsystem::PlayWorldSoundAtLocation(this, SoundToPlay, GetActorLocation());
		}
	}

	if (PlacedLoopAudioComponent)
	{
		USoundBase* Loop = PlacedLoopSound ? PlacedLoopSound.Get() : nullptr;
		const bool bIsBoilingPot = (RequiredItemTag == FName("Pot") || OnPlacedEffect.Contains(TEXT("PotOnStove")));
		if (!Loop && bIsBoilingPot)
		{
			Loop = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Sun_PotBoil.SFX_Sun_PotBoil"));
		}
		if (Loop)
		{
			PlacedLoopAudioComponent->SetSound(Loop);
			PlacedLoopAudioComponent->FadeIn(1.0f);
		}
		if (SteamVFXMesh && bIsBoilingPot)
		{
			SteamVFXMesh->SetVisibility(true);
		}
	}

	return true;
}

bool ACarrySlot::PlaceRollableObject(ARollableObject* Object, AActor* Placer, bool bApplyStoryEffect, bool bPlaySound)
{
	if (!CanAcceptRollableObject(Object))
	{
		return false;
	}

	PlacedRollableObject = Object;
	Object->NotifyPlacedInSlot(this, Placer);

	if (InteractableComponent)
	{
		InteractableComponent->SetPromptFocused(false);
		InteractableComponent->SetPromptVisible(false);
	}

	if (bApplyStoryEffect)
	{
		ApplyStoryEffect(OnPlacedEffect);
	}

	OnRollablePlaced.Broadcast(this, Object, Placer);

	if (bPlaySound)
	{
		USoundBase* SoundToPlay = PlaceSound;
		if (!SoundToPlay)
		{
			SoundToPlay = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Action_Place.SFX_Action_Place"));
		}
		if (SoundToPlay)
		{
			UGameSettingsSubsystem::PlayWorldSoundAtLocation(this, SoundToPlay, GetActorLocation());
		}
	}

	if (PlacedLoopAudioComponent)
	{
		USoundBase* Loop = PlacedLoopSound ? PlacedLoopSound.Get() : nullptr;
		const bool bIsBoilingPot = (RequiredItemTag == FName("Pot") || OnPlacedEffect.Contains(TEXT("PotOnStove")));
		if (!Loop && bIsBoilingPot)
		{
			Loop = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Sun_PotBoil.SFX_Sun_PotBoil"));
		}
		if (Loop)
		{
			PlacedLoopAudioComponent->SetSound(Loop);
			PlacedLoopAudioComponent->FadeIn(1.0f);
		}
		if (SteamVFXMesh && bIsBoilingPot)
		{
			SteamVFXMesh->SetVisibility(true);
		}
	}

	return true;
}

void ACarrySlot::NotifyItemRemoved(ACarryableObject* Object, AActor* Remover)
{
	if (PlacedObject.Get() != Object)
	{
		return;
	}

	PlacedObject.Reset();

	if (SteamVFXMesh)
	{
		SteamVFXMesh->SetVisibility(false);
	}

	for (UStaticMeshComponent* Puff : SteamPuffs)
	{
		if (Puff)
		{
			Puff->SetVisibility(false);
		}
	}

	if (PlacedLoopAudioComponent && PlacedLoopAudioComponent->IsPlaying())
	{
		PlacedLoopAudioComponent->FadeOut(0.5f, 0.0f);
	}

	ApplyStoryEffect(OnRemovedEffect);
	ReceiveOnItemRemoved(Object, Remover);
	OnItemRemoved.Broadcast(this, Object, Remover);
}

