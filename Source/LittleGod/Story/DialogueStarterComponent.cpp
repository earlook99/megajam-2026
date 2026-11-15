#include "DialogueStarterComponent.h"
#include "DialogueSettings.h"
#include "DialogueSubsystem.h"
#include "StoryStateSubsystem.h"
#include "StorySequenceSubsystem.h"
#include "Interaction/InteractableComponent.h"
#include "Routine/RoutineComponent.h"
#include "LittleGod.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

UDialogueStarterComponent::UDialogueStarterComponent()
{
	// Ticks only while its dialogue runs, to turn the owner toward the player.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UDialogueStarterComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	UInteractableComponent* Interactable = Owner ? Owner->FindComponentByClass<UInteractableComponent>() : nullptr;
	if (Interactable)
	{
		Interactable->OnInteracted.AddDynamic(this, &UDialogueStarterComponent::HandleInteracted);
		BoundInteractable = Interactable;
	}
	else if (AutoStartCondition.IsEmpty())
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: DialogueStarter needs an InteractableComponent on the same actor or an AutoStartCondition."), *GetNameSafe(Owner));
	}

	UWorld* World = GetWorld();
	if (UDialogueSubsystem* Dialogue = World ? World->GetSubsystem<UDialogueSubsystem>() : nullptr)
	{
		Dialogue->OnDialogueStarted.AddDynamic(this, &UDialogueStarterComponent::HandleDialogueStarted);
		Dialogue->OnDialogueEnded.AddDynamic(this, &UDialogueStarterComponent::HandleDialogueEnded);
		BoundDialogue = Dialogue;
	}

	if (AutoStartCondition.IsEmpty())
	{
		return;
	}

	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	UStoryStateSubsystem* Story = GameInstance ? GameInstance->GetSubsystem<UStoryStateSubsystem>() : nullptr;
	if (!Story)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: StoryStateSubsystem not found; AutoStartCondition is ignored."), *GetNameSafe(Owner));
		return;
	}

	Story->OnFlagChanged.AddDynamic(this, &UDialogueStarterComponent::HandleFlagChanged);
	BoundStory = Story;
	if (UStorySequenceSubsystem* Sequences = World->GetSubsystem<UStorySequenceSubsystem>())
	{
		Sequences->OnSequenceEnded.AddDynamic(this, &UDialogueStarterComponent::HandleSequenceEnded);
		BoundSequences = Sequences;
	}

	bAutoConditionHeld = Story->EvaluateCondition(AutoStartCondition);
	if (bAutoConditionHeld)
	{
		bAutoStartPending = true;
		ScheduleTryAutoStart();
	}
}

void UDialogueStarterComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bTalkPending = false;
	if (bTalking)
	{
		EndTalking();
	}

	if (UInteractableComponent* Interactable = BoundInteractable.Get())
	{
		Interactable->OnInteracted.RemoveDynamic(this, &UDialogueStarterComponent::HandleInteracted);
	}
	BoundInteractable.Reset();

	if (UStoryStateSubsystem* Story = BoundStory.Get())
	{
		Story->OnFlagChanged.RemoveDynamic(this, &UDialogueStarterComponent::HandleFlagChanged);
	}
	if (UDialogueSubsystem* Dialogue = BoundDialogue.Get())
	{
		Dialogue->OnDialogueStarted.RemoveDynamic(this, &UDialogueStarterComponent::HandleDialogueStarted);
		Dialogue->OnDialogueEnded.RemoveDynamic(this, &UDialogueStarterComponent::HandleDialogueEnded);
	}
	if (UStorySequenceSubsystem* Sequences = BoundSequences.Get())
	{
		Sequences->OnSequenceEnded.RemoveDynamic(this, &UDialogueStarterComponent::HandleSequenceEnded);
	}
	BoundStory.Reset();
	BoundDialogue.Reset();
	BoundSequences.Reset();

	bAutoStartPending = false;
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}

	Super::EndPlay(EndPlayReason);
}

void UDialogueStarterComponent::HandleInteracted(AActor* Interactor)
{
	StartMatchingDialogue();
}

void UDialogueStarterComponent::HandleFlagChanged(FName Flag, bool bNewValue)
{
	const UStoryStateSubsystem* Story = BoundStory.Get();
	if (!Story)
	{
		return;
	}

	const bool bHeld = Story->EvaluateCondition(AutoStartCondition);
	if (bHeld && !bAutoConditionHeld)
	{
		bAutoStartPending = true;
	}
	else if (!bHeld)
	{
		bAutoStartPending = false;
	}
	bAutoConditionHeld = bHeld;

	if (bAutoStartPending)
	{
		ScheduleTryAutoStart();
	}
}

void UDialogueStarterComponent::HandleDialogueEnded()
{
	if (bTalking)
	{
		EndTalking();
	}
	if (bAutoStartPending)
	{
		ScheduleTryAutoStart();
	}
}

void UDialogueStarterComponent::HandleSequenceEnded()
{
	if (bAutoStartPending)
	{
		ScheduleTryAutoStart();
	}
}

void UDialogueStarterComponent::ScheduleTryAutoStart()
{
	// Next tick: another listener may queue a dialogue or sequence during the broadcast that got us here.
	UWorld* World = GetWorld();
	if (World && !World->GetTimerManager().TimerExists(AutoStartTimer))
	{
		AutoStartTimer = World->GetTimerManager().SetTimerForNextTick(this, &UDialogueStarterComponent::TryAutoStart);
	}
}

void UDialogueStarterComponent::TryAutoStart()
{
	if (!bAutoStartPending || UStorySequenceSubsystem::IsStoryTimeFrozen(GetWorld()))
	{
		return;
	}

	bAutoStartPending = false;
	StartMatchingDialogue();
}

bool UDialogueStarterComponent::StartMatchingDialogue()
{
	const AActor* Owner = GetOwner();
	if (!DialogueTable)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: DialogueStarter has no DialogueTable."), *GetNameSafe(Owner));
		return false;
	}

	UWorld* World = GetWorld();
	UDialogueSubsystem* Dialogue = World ? World->GetSubsystem<UDialogueSubsystem>() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	const UStoryStateSubsystem* Story = GameInstance ? GameInstance->GetSubsystem<UStoryStateSubsystem>() : nullptr;
	if (!Dialogue || !Story)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: DialogueSubsystem or StoryStateSubsystem not found."), *GetNameSafe(Owner));
		return false;
	}

	for (const FDialogueStartEntry& Entry : Entries)
	{
		if (Story->EvaluateCondition(Entry.Condition))
		{
			// OnDialogueStarted fires inside StartDialogue, or later if the start is queued.
			bTalkPending = true;
			const bool bStarted = Dialogue->StartDialogue(DialogueTable, Entry.StartRow);
			if (!bStarted)
			{
				bTalkPending = false;
			}
			return bStarted;
		}
	}

	UE_LOG(LogLittleGod, Warning, TEXT("%s: no DialogueStarter entry matched the current story flags."), *GetNameSafe(Owner));
	return false;
}

void UDialogueStarterComponent::HandleDialogueStarted()
{
	if (!bTalkPending)
	{
		return;
	}
	bTalkPending = false;
	BeginTalking();
}

void UDialogueStarterComponent::BeginTalking()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}
	bTalking = true;

	if (URoutineComponent* Routine = Character->FindComponentByClass<URoutineComponent>())
	{
		Routine->SetTalking(true);
	}

	const USkeletalMeshComponent* Mesh = Character->GetMesh();
	const USkeletalMesh* MeshAsset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
	const USkeleton* Skeleton = MeshAsset ? MeshAsset->GetSkeleton() : nullptr;
	TalkMontage = nullptr;
	for (const TSoftObjectPtr<UAnimMontage>& Candidate : GetDefault<UDialogueSettings>()->TalkMontages)
	{
		UAnimMontage* Montage = Candidate.LoadSynchronous();
		if (Montage && Skeleton && Montage->GetSkeleton() == Skeleton)
		{
			TalkMontage = Montage;
			break;
		}
	}

	if (TalkMontage)
	{
		Character->PlayAnimMontage(TalkMontage);
		// OnMontageStarted listeners may end the dialogue or destroy the owner.
		if (!bTalking || !IsValid(this))
		{
			return;
		}
		UAnimInstance* AnimInstance = Mesh->GetAnimInstance();
		const int32 NumSections = TalkMontage->GetNumSections();
		if (AnimInstance && NumSections > 0 && AnimInstance->Montage_IsPlaying(TalkMontage))
		{
			AnimInstance->Montage_SetNextSection(TalkMontage->GetSectionName(NumSections - 1), TalkMontage->GetSectionName(0), TalkMontage);
		}
	}

	SetComponentTickEnabled(true);
}

void UDialogueStarterComponent::EndTalking()
{
	bTalking = false;
	SetComponentTickEnabled(false);

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}
	if (TalkMontage)
	{
		const USkeletalMeshComponent* Mesh = Character->GetMesh();
		if (UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr)
		{
			AnimInstance->Montage_Stop(TalkMontage->GetDefaultBlendOutTime(), TalkMontage);
		}
		TalkMontage = nullptr;
	}
	if (URoutineComponent* Routine = Character->FindComponentByClass<URoutineComponent>())
	{
		Routine->SetTalking(false);
	}
}

void UDialogueStarterComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AActor* Owner = GetOwner();
	if (!bTalking || !Owner)
	{
		SetComponentTickEnabled(false);
		return;
	}

	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector ToPlayer = Player ? Player->GetActorLocation() - Owner->GetActorLocation() : FVector::ZeroVector;
	if (ToPlayer.IsNearlyZero())
	{
		return;
	}
	FRotator Rotation = Owner->GetActorRotation();
	Rotation.Yaw = FMath::FixedTurn(Rotation.Yaw, ToPlayer.Rotation().Yaw, TalkTurnRateDegrees * DeltaTime);
	Owner->SetActorRotation(Rotation);
}
