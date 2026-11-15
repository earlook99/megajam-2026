#include "LureFollowerComponent.h"
#include "RoutineComponent.h"
#include "StorySequenceSubsystem.h"
#include "StoryStateSubsystem.h"
#include "Interaction/CarryableObject.h"
#include "UI/GameSettingsSubsystem.h"
#include "AIController.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogLureFollower, Log, All);

namespace
{
	/** Following re-issues its move only once the carrier is this much farther than FollowDistance, so it does not stutter at the edge. */
	constexpr float LureFollowRepathHysteresis = 50.f;
}

ULureFollowerComponent::ULureFollowerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

ACharacter* ULureFollowerComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

AAIController* ULureFollowerComponent::GetAIController() const
{
	const ACharacter* Character = GetCharacter();
	return Character ? Cast<AAIController>(Character->GetController()) : nullptr;
}

void ULureFollowerComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (!GetCharacter())
	{
		UE_LOG(LogLureFollower, Warning, TEXT("%s: owner is not a Character; lure following will not run."), *GetNameSafe(Owner));
	}

	const UGameInstance* GameInstance = Owner ? Owner->GetGameInstance() : nullptr;
	if (UStoryStateSubsystem* Story = GameInstance ? GameInstance->GetSubsystem<UStoryStateSubsystem>() : nullptr)
	{
		Story->OnFlagChanged.AddDynamic(this, &ULureFollowerComponent::HandleFlagChanged);
		BoundStory = Story;
	}
	else
	{
		UE_LOG(LogLureFollower, Warning, TEXT("%s: StoryStateSubsystem not found; conditions and effects will not work."), *GetNameSafe(Owner));
	}

	Routine = Owner ? Owner->FindComponentByClass<URoutineComponent>() : nullptr;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(ScanTimer, this, &ULureFollowerComponent::Scan, FMath::Max(ScanInterval, 0.05f), true);
	}
}

void ULureFollowerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ScanTimer);
	}
	if (UStoryStateSubsystem* Story = BoundStory.Get())
	{
		Story->OnFlagChanged.RemoveDynamic(this, &ULureFollowerComponent::HandleFlagChanged);
	}
	BoundStory.Reset();
	UnbindFinished();

	StopOwnMove();
	if (bSuspendedRoutine)
	{
		bSuspendedRoutine = false;
		if (URoutineComponent* RoutineComponent = Routine.Get())
		{
			RoutineComponent->SetSuspended(false);
		}
	}
	State = EState::Idle;
	Target.Reset();

	Super::EndPlay(EndPlayReason);
}

bool ULureFollowerComponent::RefreshActive()
{
	bool bActive = true;
	if (!ActiveCondition.IsEmpty())
	{
		const UStoryStateSubsystem* Story = BoundStory.Get();
		bActive = Story && Story->EvaluateCondition(ActiveCondition);
	}
	if (!bActive)
	{
		bHomeApplied = false;
	}
	return bActive;
}

void ULureFollowerComponent::HandleFlagChanged(FName Flag, bool bNewValue)
{
	if (!RefreshActive() && (State != EState::Idle || bSuspendedRoutine))
	{
		Release(TEXT("condition no longer holds"));
	}
}

void ULureFollowerComponent::Scan()
{
	const UWorld* World = GetWorld();
	if (UStorySequenceSubsystem::IsStoryTimeFrozen(World))
	{
		return;
	}

	if (!RefreshActive())
	{
		if (State != EState::Idle || bSuspendedRoutine)
		{
			Release(TEXT("condition no longer holds"));
		}
		return;
	}

	// Home only counts while luring, so the routine passing near home does not set the flag.
	if (State != EState::Idle && CheckHome())
	{
		return;
	}

	Visited.RemoveAll([](const FVisitedLure& Entry) { return !Entry.Actor.IsValid(); });

	switch (State)
	{
	case EState::Idle:
	{
		if (bYielded)
		{
			// The routine stays suspended until the other system's move is over, so it cannot cut that move off.
			const AAIController* YieldController = GetAIController();
			if (YieldController && YieldController->GetMoveStatus() != EPathFollowingStatus::Idle)
			{
				return;
			}
			Release(TEXT("other system's move finished"));
			return;
		}
		if (!HasController())
		{
			return;
		}
		const URoutineComponent* RoutineComponent = Routine.Get();
		if (RoutineComponent && RoutineComponent->IsSuspended() && !bSuspendedRoutine)
		{
			return;
		}
		if (FindNearestLure())
		{
			SelectNext();
		}
		break;
	}

	case EState::Approaching:
	{
		AActor* Lure = Target.Get();
		if (MoveId.IsValid())
		{
			// A paused move keeps its request id and status Paused, so a freeze never looks like a loss.
			const AAIController* Controller = GetAIController();
			const UPathFollowingComponent* PathFollowing = Controller ? Controller->GetPathFollowingComponent() : nullptr;
			if (!PathFollowing || PathFollowing->GetStatus() == EPathFollowingStatus::Idle
				|| PathFollowing->GetCurrentRequestId().GetID() != MoveId.GetID())
			{
				MoveId = FAIRequestID::InvalidRequest;
				bMoveFailed = true;
			}
		}
		if (Lure && IsHeld(Lure))
		{
			// Picked up on the way: follow whoever carries it. A move that ended meanwhile does not make it a lure to skip.
			bMoveFailed = false;
			if (!BeginApproach(Lure) && HasBegunPlay())
			{
				SelectNext();
			}
		}
		else if (bMoveFailed)
		{
			bMoveFailed = false;
			if (Lure)
			{
				UE_LOG(LogLureFollower, Log, TEXT("%s: move to %s failed; skipping it."), *GetNameSafe(GetOwner()), *GetNameSafe(Lure));
				RecordVisited(Lure);
			}
			SelectNext();
		}
		else if (!Lure || FVector::Dist(Lure->GetActorLocation(), TargetLocation) > VisitedMoveTolerance)
		{
			SelectNext();
		}
		else if (FVector::Dist2D(GetOwner()->GetActorLocation(), Lure->GetActorLocation()) <= ArriveRadius)
		{
			StartSniff(Lure);
		}
		else if (!MoveId.IsValid())
		{
			// The move ended while the lure was briefly carried and it was put back down nearby: walk to it again.
			if (!BeginApproach(Lure) && HasBegunPlay())
			{
				SelectNext();
			}
		}
		break;
	}

	case EState::Sniffing:
		if (World && World->GetTimeSeconds() >= SniffEndTime)
		{
			SelectNext();
		}
		break;

	case EState::Following:
	{
		AActor* Lure = Target.Get();
		if (MoveId.IsValid())
		{
			const AAIController* Controller = GetAIController();
			const UPathFollowingComponent* PathFollowing = Controller ? Controller->GetPathFollowingComponent() : nullptr;
			if (!PathFollowing || PathFollowing->GetStatus() == EPathFollowingStatus::Idle
				|| PathFollowing->GetCurrentRequestId().GetID() != MoveId.GetID())
			{
				MoveId = FAIRequestID::InvalidRequest;
			}
		}
		// A failed follow move is simply tried again below while the lure is still carried.
		bMoveFailed = false;
		if (!Lure)
		{
			SelectNext();
		}
		else if (!IsHeld(Lure))
		{
			// Put down: go to it, even if it landed beyond SenseRadius while the NPC lagged behind.
			if (!BeginApproach(Lure) && HasBegunPlay())
			{
				SelectNext();
			}
		}
		else if (!MoveId.IsValid())
		{
			const AActor* Carrier = GetCarrier(Lure);
			if (Carrier && FVector::Dist2D(GetOwner()->GetActorLocation(), Carrier->GetActorLocation()) > FollowDistance + LureFollowRepathHysteresis)
			{
				IssueFollowMove(Lure);
			}
		}
		break;
	}
	}
}

bool ULureFollowerComponent::CheckHome()
{
	if (bHomeApplied || HomeEffect.IsEmpty() || HomeTag.IsNone())
	{
		return false;
	}
	UStoryStateSubsystem* Story = BoundStory.Get();
	if (!Story)
	{
		return false;
	}

	const FVector Location = GetOwner()->GetActorLocation();
	TArray<AActor*> Homes;
	UGameplayStatics::GetAllActorsWithTag(this, HomeTag, Homes);
	for (const AActor* Home : Homes)
	{
		if (Home && FVector::Dist2D(Location, Home->GetActorLocation()) <= HomeRadius)
		{
			bHomeApplied = true;
			UE_LOG(LogLureFollower, Log, TEXT("%s: reached home %s; applying '%s'."), *GetNameSafe(GetOwner()), *GetNameSafe(Home), *HomeEffect);

			USoundBase* Sound = BarkSound ? BarkSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_Notify_Objective.SFX_Notify_Objective"));
			if (Sound && GetOwner())
			{
				UGameSettingsSubsystem::PlayWorldSoundAtLocation(this, Sound, GetOwner()->GetActorLocation());
			}

			// Fires OnFlagChanged synchronously; HandleFlagChanged may release us.
			Story->ApplyEffect(HomeEffect);
			return true;
		}
	}
	return false;
}

bool ULureFollowerComponent::IsHeld(const AActor* Lure)
{
	const ACarryableObject* Carryable = Cast<ACarryableObject>(Lure);
	return Carryable && Carryable->IsCarried();
}

AActor* ULureFollowerComponent::GetCarrier(const AActor* Lure)
{
	const ACarryableObject* Carryable = Cast<ACarryableObject>(Lure);
	return Carryable && Carryable->IsCarried() ? Carryable->GetCarrierActor() : nullptr;
}

bool ULureFollowerComponent::IsVisited(const AActor* Lure) const
{
	for (const FVisitedLure& Entry : Visited)
	{
		if (Entry.Actor.Get() == Lure && FVector::Dist(Entry.Location, Lure->GetActorLocation()) <= VisitedMoveTolerance)
		{
			return true;
		}
	}
	return false;
}

void ULureFollowerComponent::RecordVisited(AActor* Lure)
{
	Visited.RemoveAll([Lure](const FVisitedLure& Entry) { return Entry.Actor.Get() == Lure; });
	FVisitedLure& Entry = Visited.AddDefaulted_GetRef();
	Entry.Actor = Lure;
	Entry.Location = Lure->GetActorLocation();
}

AActor* ULureFollowerComponent::FindNearestLure() const
{
	if (LureTag.IsNone())
	{
		return nullptr;
	}

	const AActor* Owner = GetOwner();
	const FVector Location = Owner->GetActorLocation();

	AActor* Best = nullptr;
	double BestDistance = SenseRadius;
	for (TActorIterator<ACarryableObject> It(GetWorld()); It; ++It)
	{
		ACarryableObject* Lure = *It;
		if (Lure->GetItemTag() != LureTag || IsVisited(Lure))
		{
			continue;
		}
		const double Distance = FVector::Dist2D(Location, Lure->GetActorLocation());
		if (Distance <= BestDistance)
		{
			Best = Lure;
			BestDistance = Distance;
		}
	}
	return Best;
}

void ULureFollowerComponent::SelectNext()
{
	if (!HasController())
	{
		Release(TEXT("no AIController"));
		return;
	}
	// A failed approach marks its lure visited, so every pass makes progress.
	while (AActor* Lure = FindNearestLure())
	{
		if (BeginApproach(Lure))
		{
			return;
		}
		if (!HasBegunPlay())
		{
			return;
		}
	}
	Release(TEXT("no lure left"));
}

bool ULureFollowerComponent::HasController()
{
	if (GetAIController())
	{
		return true;
	}
	if (!bWarnedController)
	{
		bWarnedController = true;
		UE_LOG(LogLureFollower, Warning, TEXT("%s: owner has no AIController; lure following will not run."), *GetNameSafe(GetOwner()));
	}
	return false;
}

bool ULureFollowerComponent::BeginApproach(AActor* Lure)
{
	AAIController* Controller = GetAIController();
	if (!Controller)
	{
		return false;
	}

	EnsureFinishedBound();

	URoutineComponent* RoutineComponent = Routine.Get();
	if (RoutineComponent && !bSuspendedRoutine)
	{
		bSuspendedRoutine = true;
		RoutineComponent->SetSuspended(true);
	}

	if (IsHeld(Lure))
	{
		// Following never fails here: a move that cannot be issued now is retried by Scan while the lure stays carried.
		StopOwnMove();
		if (!HasBegunPlay())
		{
			return false;
		}
		Target = Lure;
		TargetLocation = Lure->GetActorLocation();
		bMoveFailed = false;
		SetState(EState::Following, *GetNameSafe(Lure));
		IssueFollowMove(Lure);
		return HasBegunPlay();
	}

	if (FVector::Dist2D(GetOwner()->GetActorLocation(), Lure->GetActorLocation()) <= ArriveRadius)
	{
		StartSniff(Lure);
		return true;
	}

	// RequestMove ends an active request as Aborted|NewRequest; drop the id first so that is not mistaken for another system's move.
	MoveId = FAIRequestID::InvalidRequest;
	bMoveFailed = false;

	FAIMoveRequest MoveRequest(Lure);
	MoveRequest.SetUsePathfinding(true);
	MoveRequest.SetAllowPartialPath(true);
	MoveRequest.SetNavigationFilter(Controller->GetDefaultNavigationFilterClass());
	MoveRequest.SetAcceptanceRadius(ArriveRadius);
	MoveRequest.SetReachTestIncludesAgentRadius(false);
	MoveRequest.SetReachTestIncludesGoalRadius(false);
	MoveRequest.SetCanStrafe(false);

	const FPathFollowingRequestResult Result = Controller->MoveTo(MoveRequest);
	if (!HasBegunPlay())
	{
		return false;
	}
	switch (Result.Code)
	{
	case EPathFollowingRequestResult::AlreadyAtGoal:
		StartSniff(Lure);
		return true;

	case EPathFollowingRequestResult::RequestSuccessful:
		break;

	default:
		UE_LOG(LogLureFollower, Warning, TEXT("%s: MoveTo failed for lure %s."), *GetNameSafe(GetOwner()), *GetNameSafe(Lure));
		RecordVisited(Lure);
		return false;
	}

	MoveId = Result.MoveId;
	Target = Lure;
	TargetLocation = Lure->GetActorLocation();

	// The routine leaves MaxWalkSpeed at whatever its last step stretched it to.
	const URoutineComponent* RoutineForSpeed = Routine.Get();
	if (RoutineForSpeed)
	{
		if (UCharacterMovementComponent* Movement = GetCharacter()->GetCharacterMovement())
		{
			Movement->MaxWalkSpeed = RoutineForSpeed->MaxWalkSpeed;
		}
	}

	SetState(EState::Approaching, *GetNameSafe(Lure));
	return true;
}

bool ULureFollowerComponent::IssueFollowMove(AActor* Lure)
{
	AAIController* Controller = GetAIController();
	AActor* Carrier = GetCarrier(Lure);
	if (!Controller || !Carrier || FVector::Dist2D(GetOwner()->GetActorLocation(), Carrier->GetActorLocation()) <= FollowDistance)
	{
		return false;
	}

	EnsureFinishedBound();

	// See BeginApproach: the id must be dropped before RequestMove aborts the previous request.
	MoveId = FAIRequestID::InvalidRequest;
	bMoveFailed = false;

	FAIMoveRequest MoveRequest(Carrier);
	MoveRequest.SetUsePathfinding(true);
	MoveRequest.SetAllowPartialPath(true);
	MoveRequest.SetNavigationFilter(Controller->GetDefaultNavigationFilterClass());
	MoveRequest.SetAcceptanceRadius(FollowDistance);
	MoveRequest.SetReachTestIncludesAgentRadius(false);
	MoveRequest.SetReachTestIncludesGoalRadius(false);
	MoveRequest.SetCanStrafe(false);

	const FPathFollowingRequestResult Result = Controller->MoveTo(MoveRequest);
	if (!HasBegunPlay() || Result.Code != EPathFollowingRequestResult::RequestSuccessful)
	{
		return false;
	}
	MoveId = Result.MoveId;

	// Same pace as walking to a lure on the ground.
	if (const URoutineComponent* RoutineForSpeed = Routine.Get())
	{
		if (UCharacterMovementComponent* Movement = GetCharacter()->GetCharacterMovement())
		{
			Movement->MaxWalkSpeed = RoutineForSpeed->MaxWalkSpeed;
		}
	}
	return true;
}

void ULureFollowerComponent::StartSniff(AActor* Lure)
{
	StopOwnMove();
	RecordVisited(Lure);
	Target.Reset();
	bMoveFailed = false;
	const UWorld* World = GetWorld();
	SniffEndTime = (World ? World->GetTimeSeconds() : 0.0) + SniffTime;
	SetState(EState::Sniffing, *GetNameSafe(Lure));

	USoundBase* Sound = SniffSound ? SniffSound.Get() : LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/SFX_UI_Hover.SFX_UI_Hover"));
	if (Sound && GetOwner())
	{
		UGameSettingsSubsystem::PlayWorldSoundAtLocation(this, Sound, GetOwner()->GetActorLocation(), 0.8f, 1.2f);
	}
}

void ULureFollowerComponent::Release(const TCHAR* Reason)
{
	StopOwnMove();
	if (!HasBegunPlay())
	{
		return;
	}
	Target.Reset();
	bMoveFailed = false;
	bYielded = false;
	if (bSuspendedRoutine)
	{
		bSuspendedRoutine = false;
		if (URoutineComponent* RoutineComponent = Routine.Get())
		{
			// The NPC walks back to its routine instead of sprinting to catch up with the schedule.
			RoutineComponent->SetSuspended(false, ReturnWalkSpeed);
		}
	}
	SetState(EState::Idle, Reason);
}

void ULureFollowerComponent::StopOwnMove()
{
	if (!MoveId.IsValid())
	{
		return;
	}
	// OnRequestFinished broadcasts synchronously from StopMovement, so the id must be dropped first.
	MoveId = FAIRequestID::InvalidRequest;
	if (AAIController* Controller = GetAIController())
	{
		Controller->StopMovement();
	}
}

void ULureFollowerComponent::SetState(EState NewState, const TCHAR* Detail)
{
	if (State == NewState)
	{
		return;
	}
	static const TCHAR* const Names[] = { TEXT("Idle"), TEXT("Approaching"), TEXT("Sniffing"), TEXT("Following") };
	UE_LOG(LogLureFollower, Log, TEXT("%s: %s -> %s (%s)"), *GetNameSafe(GetOwner()), Names[static_cast<int32>(State)], Names[static_cast<int32>(NewState)], Detail);
	State = NewState;
}

void ULureFollowerComponent::EnsureFinishedBound()
{
	const AAIController* Controller = GetAIController();
	UPathFollowingComponent* PathFollowing = Controller ? Controller->GetPathFollowingComponent() : nullptr;
	if (PathFollowing == BoundPathFollowing.Get())
	{
		return;
	}

	UnbindFinished();
	// A move tracked on the old component is gone with it, without a finish broadcast.
	if (MoveId.IsValid())
	{
		MoveId = FAIRequestID::InvalidRequest;
		bMoveFailed = true;
	}
	if (PathFollowing)
	{
		FinishedHandle = PathFollowing->OnRequestFinished.AddUObject(this, &ULureFollowerComponent::HandleMoveFinished);
		BoundPathFollowing = PathFollowing;
	}
}

void ULureFollowerComponent::UnbindFinished()
{
	if (UPathFollowingComponent* Bound = BoundPathFollowing.Get())
	{
		Bound->OnRequestFinished.Remove(FinishedHandle);
	}
	FinishedHandle.Reset();
	BoundPathFollowing.Reset();
}

void ULureFollowerComponent::HandleMoveFinished(FAIRequestID RequestId, const FPathFollowingResult& Result)
{
	if (!MoveId.IsValid() || RequestId.GetID() != MoveId.GetID())
	{
		return;
	}
	MoveId = FAIRequestID::InvalidRequest;
	if (State != EState::Approaching && State != EState::Following)
	{
		return;
	}

	if (Result.HasFlag(FPathFollowingResultFlags::NewRequest))
	{
		bYielded = true;
		Target.Reset();
		bMoveFailed = false;
		SetState(EState::Idle, TEXT("move replaced by another request"));
	}
	else if (State == EState::Following)
	{
		// Reached the carrier or lost the path; Scan moves on again once the carrier walks off.
	}
	else if (Result.IsSuccess())
	{
		if (AActor* Lure = Target.Get())
		{
			// Reaching a lure that was picked up on the way is not a sniff; Scan switches to following its carrier.
			if (!IsHeld(Lure))
			{
				StartSniff(Lure);
			}
		}
		else
		{
			bMoveFailed = true;
		}
	}
	else
	{
		bMoveFailed = true;
	}
}
