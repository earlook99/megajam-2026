#include "RoutineComponent.h"
#include "RoutineSubsystem.h"
#include "StoryStateSubsystem.h"
#include "AIController.h"
#include "EngineUtils.h"
#include "NavigationData.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "Audio/FootstepComponent.h"
#include "Interaction/RollableObject.h"

namespace
{
	constexpr double SameStepTolerance = 1e-3;
	constexpr float MontageBlendOutTime = 0.2f;
	constexpr double ReissueInterval = 0.5;
	constexpr double MinReissueRemaining = 0.2;
	constexpr int32 MaxReissues = 5;
	/** Gap kept between the NPC's capsule and a rollable object when Roll walks round it. Waypoints count as reached within
	 * AcceptanceRadius, so this must be well above it. */
	constexpr float RollPassMargin = 30.f;
	/** Follow re-issues its move only once the target is this much farther than FollowDistance, so it does not stutter at the edge. */
	constexpr float FollowRepathHysteresis = 50.f;

	FString ActionName(ERoutineAction Action)
	{
		return StaticEnum<ERoutineAction>()->GetNameStringByValue(static_cast<int64>(Action));
	}

	/** Row maps are reinterpret_cast to the row type, so the table must really use it. */
	bool TableUsesRowStruct(const UDataTable* Table, const UScriptStruct* Expected, bool& bWarned, const AActor* Owner, const TCHAR* Label)
	{
		const UScriptStruct* Actual = Table->GetRowStruct();
		if (Actual && Actual->IsChildOf(Expected))
		{
			return true;
		}
		if (!bWarned)
		{
			bWarned = true;
			UE_LOG(LogRoutine, Warning, TEXT("%s: %s %s must use row struct %s (has %s); treating it as empty."),
				*GetNameSafe(Owner), Label, *GetNameSafe(Table), *Expected->GetName(), *GetNameSafe(Actual));
		}
		return false;
	}
}

URoutineComponent::URoutineComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

ERoutineAction URoutineComponent::GetCurrentAction() const
{
	return Steps.IsValidIndex(StepIndex) ? Steps[StepIndex].Action : ERoutineAction::Wait;
}

ACharacter* URoutineComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

AAIController* URoutineComponent::GetAIController() const
{
	const ACharacter* Character = GetCharacter();
	return Character ? Cast<AAIController>(Character->GetController()) : nullptr;
}

UStoryStateSubsystem* URoutineComponent::GetStory() const
{
	const UWorld* World = GetWorld();
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UStoryStateSubsystem>() : nullptr;
}

void URoutineComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!bWarnedSetup)
	{
		bWarnedSetup = true;
		if (!GetCharacter())
		{
			UE_LOG(LogRoutine, Warning, TEXT("%s: owner is not a Character; routine will not run."), *GetNameSafe(GetOwner()));
		}
		else if (!GetAIController())
		{
			UE_LOG(LogRoutine, Warning, TEXT("%s: owner has no AIController; routine will not run."), *GetNameSafe(GetOwner()));
		}

		const UCharacterMovementComponent* Movement = GetCharacter() ? GetCharacter()->GetCharacterMovement() : nullptr;
		if (Movement)
		{
			const FNavMovementProperties& NavProps = Movement->GetNavMovementProperties();
			if (NavProps.bUseAccelerationForPaths && !NavProps.bUseFixedBrakingDistanceForPaths)
			{
				UE_LOG(LogRoutine, Warning, TEXT("%s: movement uses acceleration for paths with speed-based braking; MaxWalkSpeed is set after the move request, so arrival timing assumes direct-velocity path following."), *GetNameSafe(GetOwner()));
			}
		}
	}

	bReselect = true;
	if (URoutineSubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<URoutineSubsystem>() : nullptr)
	{
		Subsystem->RegisterComponent(this);
	}

	if (ACharacter* Char = GetCharacter())
	{
		UFootstepComponent* Footsteps = Char->FindComponentByClass<UFootstepComponent>();
		if (!Footsteps)
		{
			Footsteps = NewObject<UFootstepComponent>(Char, TEXT("FootstepComponent"));
			if (Footsteps)
			{
				Footsteps->RegisterComponent();
			}
		}

		if (Footsteps && NpcId == FName(TEXT("Dog")))
		{
			Footsteps->bUseStrideDistance = true;
		}
	}
}

void URoutineComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (URoutineSubsystem* Subsystem = GetWorld() ? GetWorld()->GetSubsystem<URoutineSubsystem>() : nullptr)
	{
		Subsystem->UnregisterComponent(this);
	}

	UnbindFinished();

	// When only this component is removed the pawn stays possessed, so EndStep's StopMovement aborts a paused move and the
	// unfreeze below finds nothing to resume. That StopMovement (and ResumeMove) fires callbacks synchronously; if one destroys
	// the pawn, AActor::EndPlay calls this EndPlay again before we reach Super. The nested call does the whole cleanup including
	// Super, so the outer call must stop as soon as HasBegunPlay() is false.
	// When the pawn ends play, the controller is detached first (Pawn.cpp EndPlay/Destroyed) and AAIController::OnUnPossess
	// cleans up path following, so there is no controller here and nothing to stop.
	EndStep();
	if (!HasBegunPlay())
	{
		return;
	}
	SetFrozen(false);
	if (!HasBegunPlay())
	{
		return;
	}

	StepPhase = EStepPhase::Doing;
	StepStart = 0.0;
	StepEnd = 0.0;
	CurrentRoutine = NAME_None;
	Steps.Reset();
	SpeedCap = 0.f;
	bMovePaused = false;
	bMovePending = false;
	bReselect = true;
	Super::EndPlay(EndPlayReason);
}

void URoutineComponent::SetSuspended(bool bInSuspended, float ResumeSpeedCap)
{
	if (bSuspended == bInSuspended)
	{
		return;
	}
	bSuspended = bInSuspended;

	if (bSuspended)
	{
		SpeedCap = 0.f;
		EndStep();
	}
	else
	{
		SpeedCap = FMath::Max(ResumeSpeedCap, 0.f);
		MarkReselectRoutine();
	}
}

void URoutineComponent::SetFrozen(bool bInFrozen)
{
	if (bFrozen == bInFrozen)
	{
		return;
	}
	bFrozen = bInFrozen;

	// Without a Character the routine never runs, so there is nothing to freeze.
	ACharacter* Owner = GetCharacter();
	if (!Owner)
	{
		return;
	}

	const AAIController* Controller = GetAIController();
	UPathFollowingComponent* PathFollowing = Controller ? Controller->GetPathFollowingComponent() : nullptr;

	if (bFrozen)
	{
		// Path following's block detection uses undilated time, so zero dilation alone would end the move as Blocked.
		if (PathFollowing && PathFollowing->GetStatus() != EPathFollowingStatus::Idle)
		{
			PausedRequestId = PathFollowing->GetCurrentRequestId();
			PathFollowing->PauseMove(PausedRequestId, EPathFollowingVelocityMode::Keep);
			bMovePaused = true;
		}
		SavedTimeDilation = Owner->CustomTimeDilation;
		if (!bTalking)
		{
			Owner->CustomTimeDilation = 0.f;
		}
		else if (UCharacterMovementComponent* Movement = Owner->GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
		}
	}
	else
	{
		Owner->CustomTimeDilation = SavedTimeDilation;
		if (bMovePaused)
		{
			bMovePaused = false;
			// ResumeMove only checks the request id; if the move ended during the pause, resuming would report OffPath.
			if (PathFollowing && PathFollowing->GetStatus() == EPathFollowingStatus::Paused)
			{
				PathFollowing->ResumeMove(PausedRequestId);
			}
		}
	}
}

void URoutineComponent::SetTalking(bool bInTalking)
{
	if (bTalking == bInTalking)
	{
		return;
	}
	bTalking = bInTalking;

	ACharacter* Owner = GetCharacter();
	if (Owner && bTalking && !bRestoreYaw)
	{
		// A dialogue that follows straight on keeps the facing from before the first one.
		RestoreYaw = Owner->GetActorRotation().Yaw;
	}
	bRestoreYaw = !bTalking && Owner;

	// The NPC turns to the speaker and the held object would swing round with it, so let go of it where it is.
	if (bTalking && bRolling)
	{
		StopOwnRoll();
		if (!HasBegunPlay())
		{
			return;
		}
		StopOwnMove();
		if (!HasBegunPlay())
		{
			return;
		}
		bMoveIssued = false;
		StopStepMontage();
		if (!HasBegunPlay())
		{
			return;
		}
	}

	if (!bFrozen || !Owner)
	{
		return;
	}
	// Already frozen: SavedTimeDilation holds the unfrozen value, so swap between it and a full stop.
	if (bTalking)
	{
		Owner->CustomTimeDilation = SavedTimeDilation;
		if (UCharacterMovementComponent* Movement = Owner->GetCharacterMovement())
		{
			Movement->StopMovementImmediately();
		}
	}
	else
	{
		Owner->CustomTimeDilation = 0.f;
	}
}

AActor* URoutineComponent::ResolveTarget(FName Tag)
{
	if (Tag.IsNone())
	{
		return nullptr;
	}
	if (const TWeakObjectPtr<AActor>* Cached = TargetCache.Find(Tag))
	{
		if (AActor* Actor = Cached->Get())
		{
			return Actor;
		}
	}

	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->Tags.Contains(Tag))
			{
				TargetCache.Add(Tag, *It);
				return *It;
			}
		}
	}

	TargetCache.Remove(Tag);
	bool bAlreadyWarned = false;
	WarnedTargets.Add(Tag, &bAlreadyWarned);
	if (!bAlreadyWarned)
	{
		UE_LOG(LogRoutine, Warning, TEXT("%s: no actor with tag '%s' found."), *GetNameSafe(GetOwner()), *Tag.ToString());
	}
	return nullptr;
}

void URoutineComponent::SelectRoutine(double ClockTime)
{
	const FRoutineRow* BestRow = nullptr;
	FName BestName;
	bool bTie = false;

	if (RoutineTable && TableUsesRowStruct(RoutineTable, FRoutineRow::StaticStruct(), bWarnedRoutineTable, GetOwner(), TEXT("RoutineTable")))
	{
		const UStoryStateSubsystem* Story = GetStory();
		for (const TPair<FName, uint8*>& Pair : RoutineTable->GetRowMap())
		{
			const FRoutineRow* Row = reinterpret_cast<const FRoutineRow*>(Pair.Value);
			if (!Row || Row->Npc != NpcId)
			{
				continue;
			}
			const bool bConditionHolds = Row->Condition.IsEmpty() || (Story && Story->EvaluateCondition(Row->Condition));
			if (!bConditionHolds)
			{
				continue;
			}

			if (!BestRow || Row->Priority > BestRow->Priority)
			{
				BestRow = Row;
				BestName = Pair.Key;
				bTie = false;
			}
			else if (Row->Priority == BestRow->Priority)
			{
				bTie = true;
				if (Pair.Key.LexicalLess(BestName))
				{
					BestRow = Row;
					BestName = Pair.Key;
				}
			}
		}
	}

	if (bTie && BestName != CurrentRoutine)
	{
		UE_LOG(LogRoutine, Warning, TEXT("%s: several routines share the top priority; using '%s' (smallest row name)."), *NpcId.ToString(), *BestName.ToString());
	}

	if (!BestRow)
	{
		if (!CurrentRoutine.IsNone())
		{
			EndStep();
			if (!HasBegunPlay())
			{
				return;
			}
			StepIndex = INDEX_NONE;
			CurrentRoutine = NAME_None;
			Steps.Reset();
			UE_LOG(LogRoutine, Log, TEXT("%s: no routine matches, idling. clock=%.2f"), *NpcId.ToString(), ClockTime);
		}
		return;
	}

	if (BestName == CurrentRoutine)
	{
		return;
	}

	EndStep();
	if (!HasBegunPlay())
	{
		return;
	}
	StepIndex = INDEX_NONE;
	CurrentRoutine = BestName;
	BuildSteps(BestName, *BestRow);
	UE_LOG(LogRoutine, Log, TEXT("%s: routine '%s' selected (priority %d, cycle %.2f, offset %.2f, %d steps). clock=%.2f"),
		*NpcId.ToString(), *BestName.ToString(), BestRow->Priority, Cycle, Offset, Steps.Num(), ClockTime);
}

void URoutineComponent::BuildSteps(FName RoutineName, const FRoutineRow& Row)
{
	Cycle = Row.Cycle;
	Offset = Row.Offset;
	Steps.Reset();

	if (Cycle <= 0.f)
	{
		UE_LOG(LogRoutine, Warning, TEXT("Routine '%s': Cycle must be > 0; it will not run."), *RoutineName.ToString());
		return;
	}

	if (StepTable && TableUsesRowStruct(StepTable, FRoutineStepRow::StaticStruct(), bWarnedStepTable, GetOwner(), TEXT("StepTable")))
	{
		for (const TPair<FName, uint8*>& Pair : StepTable->GetRowMap())
		{
			const FRoutineStepRow* Step = reinterpret_cast<const FRoutineStepRow*>(Pair.Value);
			if (!Step || Step->Routine != RoutineName)
			{
				continue;
			}
			if (Step->Start < 0.f || Step->Start >= Cycle)
			{
				UE_LOG(LogRoutine, Warning, TEXT("Step '%s' of routine '%s': Start %.2f is outside [0, %.2f); ignored."),
					*Pair.Key.ToString(), *RoutineName.ToString(), Step->Start, Cycle);
				continue;
			}
			Steps.Add(*Step);
		}
	}

	Steps.StableSort([](const FRoutineStepRow& A, const FRoutineStepRow& B) { return A.Start < B.Start; });

	if (Steps.IsEmpty())
	{
		UE_LOG(LogRoutine, Warning, TEXT("Routine '%s' has no steps."), *RoutineName.ToString());
	}
}

void URoutineComponent::UpdateRoutine(double ClockTime, float DeltaTime)
{
	EnsureFinishedBound();
	if (bFrozen || bSuspended)
	{
		return;
	}
	if (bReselect)
	{
		bReselect = false;
		SelectRoutine(ClockTime);
		if (!HasBegunPlay())
		{
			return;
		}
	}
	if (CurrentRoutine.IsNone() || Steps.IsEmpty() || !GetCharacter() || !GetAIController())
	{
		return;
	}

	const double Shifted = ClockTime + Offset;
	double Phase = FMath::Fmod(Shifted, static_cast<double>(Cycle));
	if (Phase < 0.0)
	{
		Phase += Cycle;
	}
	const double CycleStart = Shifted - Phase;

	int32 Index = INDEX_NONE;
	for (int32 i = 0; i < Steps.Num(); ++i)
	{
		if (Steps[i].Start <= Phase)
		{
			Index = i;
		}
	}

	double AbsStart;
	if (Index == INDEX_NONE)
	{
		// Before the first step: the last step of the previous cycle is still running.
		Index = Steps.Num() - 1;
		AbsStart = CycleStart - Cycle + Steps[Index].Start - Offset;
	}
	else
	{
		AbsStart = CycleStart + Steps[Index].Start - Offset;
	}

	const double Duration = (Index + 1 < Steps.Num())
		? Steps[Index + 1].Start - Steps[Index].Start
		: Cycle - Steps[Index].Start + Steps[0].Start;
	const double AbsEnd = AbsStart + Duration;

	if (Index != StepIndex || FMath::Abs(AbsStart - StepStart) > SameStepTolerance)
	{
		// A step that repeats the running Act (same montage at the same spot, e.g. a single-step routine wrapping its cycle)
		// keeps the montage going instead of restarting it.
		const bool bContinueAct = Steps.IsValidIndex(StepIndex)
			&& Steps[StepIndex].Action == ERoutineAction::Act && Steps[Index].Action == ERoutineAction::Act
			&& Steps[StepIndex].Montage == Steps[Index].Montage && Steps[StepIndex].Target == Steps[Index].Target
			&& IsStepMontagePlaying();
		// Both calls can fire synchronous callbacks that destroy this NPC (EndPlay resets the steps).
		EndStep(!bContinueAct);
		if (!HasBegunPlay())
		{
			return;
		}
		StartStep(Index, AbsStart, AbsEnd, ClockTime);
		if (!HasBegunPlay() || !Steps.IsValidIndex(StepIndex))
		{
			return;
		}
	}

	TickStep(ClockTime, DeltaTime);
}

bool URoutineComponent::IssueMove(const FVector& Dest, double Remaining)
{
	AAIController* Controller = GetAIController();
	if (!Controller)
	{
		return false;
	}

	EnsureFinishedBound();

	// RequestMove ends an active request as Aborted|NewRequest without stopping movement. Drop the id first so that
	// finish, and the immediate finishes of failed or already-at-goal requests, are not mistaken for an early end.
	ActiveMoveId = FAIRequestID::InvalidRequest;
	bMovePending = false;

	FAIMoveRequest MoveRequest(Dest);
	MoveRequest.SetUsePathfinding(true);
	MoveRequest.SetAllowPartialPath(true);
	MoveRequest.SetProjectGoalLocation(false);
	MoveRequest.SetNavigationFilter(Controller->GetDefaultNavigationFilterClass());
	MoveRequest.SetAcceptanceRadius(AcceptanceRadius);
	MoveRequest.SetReachTestIncludesAgentRadius(false);
	MoveRequest.SetCanStrafe(false);

	FNavPathSharedPtr Path;
	const FPathFollowingRequestResult Result = Controller->MoveTo(MoveRequest, &Path);
	if (Result.Code == EPathFollowingRequestResult::Failed)
	{
		UE_LOG(LogRoutine, Warning, TEXT("%s: MoveTo failed for (%s)."), *NpcId.ToString(), *Dest.ToString());
		return false;
	}
	if (Result.Code != EPathFollowingRequestResult::RequestSuccessful)
	{
		return false;
	}
	// RequestMove's abort of the previous request can fire callbacks that destroy this NPC.
	if (!HasBegunPlay())
	{
		return false;
	}
	ActiveMoveId = Result.MoveId;

	ACharacter* Character = GetCharacter();
	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	if (!Movement)
	{
		return true;
	}

	if (Remaining <= 0.0)
	{
		Movement->MaxWalkSpeed = CapSpeed(MaxWalkSpeed);
		return true;
	}

	float PathLength = FVector::Dist(Character->GetActorLocation(), Dest);
	if (!Path.IsValid() || !Path->IsValid())
	{
		UE_LOG(LogRoutine, Warning, TEXT("%s: no path returned for (%s); using straight distance."), *NpcId.ToString(), *Dest.ToString());
	}
	else
	{
		PathLength = static_cast<float>(Path->GetLength());
		if (Path->IsPartial())
		{
			UE_LOG(LogRoutine, Warning, TEXT("%s: only a partial path to (%s) exists."), *NpcId.ToString(), *Dest.ToString());
		}
	}

	float Speed = FMath::Clamp(PathLength / static_cast<float>(FMath::Max(Remaining, 0.1)), MinWalkSpeed, MaxWalkSpeed);
	if (SpeedCap > 0.f)
	{
		// Resumed after being led away: walk at the routine's own pace (never below the cap) instead of sprinting to make up
		// the lost time. Once a leg fits in that pace the NPC is back on schedule and the cap is done.
		const float Limit = FMath::Max(SpeedCap, GetRoutePace());
		if (Speed <= Limit)
		{
			SpeedCap = 0.f;
		}
		else
		{
			Speed = Limit;
		}
	}
	Movement->MaxWalkSpeed = Speed;
	UE_LOG(LogRoutine, Log, TEXT("%s: move path length %.1f, remaining %.2fs, speed %.1f"), *NpcId.ToString(), PathLength, Remaining, Speed);
	return true;
}

float URoutineComponent::GetRoutePace()
{
	if (!Steps.IsValidIndex(StepIndex) || Steps.Num() < 2)
	{
		return 0.f;
	}
	const int32 Previous = (StepIndex + Steps.Num() - 1) % Steps.Num();
	const AActor* From = ResolveTarget(Steps[Previous].Target);
	const AActor* To = StepTarget.Get();
	const double Duration = StepEnd - StepStart;
	if (!From || !To || Duration <= 0.0)
	{
		return 0.f;
	}
	return FMath::Clamp(static_cast<float>(FVector::Dist(From->GetActorLocation(), To->GetActorLocation()) / Duration), MinWalkSpeed, MaxWalkSpeed);
}

bool URoutineComponent::IssueFollowMove(AActor* Goal)
{
	AAIController* Controller = GetAIController();
	if (!Controller || !Goal)
	{
		return false;
	}

	EnsureFinishedBound();

	// See IssueMove: the id must be dropped before RequestMove aborts the previous request.
	ActiveMoveId = FAIRequestID::InvalidRequest;
	bMovePending = false;

	FAIMoveRequest MoveRequest(Goal);
	MoveRequest.SetUsePathfinding(true);
	MoveRequest.SetAllowPartialPath(true);
	MoveRequest.SetNavigationFilter(Controller->GetDefaultNavigationFilterClass());
	MoveRequest.SetAcceptanceRadius(FollowDistance);
	MoveRequest.SetReachTestIncludesAgentRadius(false);
	MoveRequest.SetReachTestIncludesGoalRadius(false);
	MoveRequest.SetCanStrafe(false);

	const FPathFollowingRequestResult Result = Controller->MoveTo(MoveRequest);
	if (Result.Code == EPathFollowingRequestResult::Failed)
	{
		UE_LOG(LogRoutine, Warning, TEXT("%s: follow MoveTo failed for %s."), *NpcId.ToString(), *GetNameSafe(Goal));
		return false;
	}
	if (Result.Code != EPathFollowingRequestResult::RequestSuccessful || !HasBegunPlay())
	{
		return false;
	}
	ActiveMoveId = Result.MoveId;

	if (UCharacterMovementComponent* Movement = GetCharacter()->GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = CapSpeed(MaxWalkSpeed);
	}
	return true;
}

void URoutineComponent::StopOwnMove()
{
	// Without a tracked move ours already finished, and whatever moves the NPC now belongs to someone else.
	if (!ActiveMoveId.IsValid())
	{
		bMovePending = false;
		return;
	}
	// OnPathFinished broadcasts synchronously from StopMovement, so the id must be dropped before stopping.
	ActiveMoveId = FAIRequestID::InvalidRequest;
	bMovePending = false;
	if (AAIController* Controller = GetAIController())
	{
		Controller->StopMovement();
	}
}

void URoutineComponent::EnsureFinishedBound()
{
	const AAIController* Controller = GetAIController();
	UPathFollowingComponent* PathFollowing = Controller ? Controller->GetPathFollowingComponent() : nullptr;
	if (PathFollowing == BoundPathFollowing.Get())
	{
		return;
	}

	UnbindFinished();
	// A move tracked on the old component is gone with it, without a finish broadcast.
	if (ActiveMoveId.IsValid())
	{
		MarkMoveLost();
	}
	if (PathFollowing)
	{
		FinishedHandle = PathFollowing->OnRequestFinished.AddUObject(this, &URoutineComponent::HandleMoveFinished);
		BoundPathFollowing = PathFollowing;
	}
}

void URoutineComponent::MarkMoveLost()
{
	ActiveMoveId = FAIRequestID::InvalidRequest;
	bMovePending = true;
	PendingResult = EPathFollowingResult::Aborted;
	// Not a failing move, so the re-issue interval does not apply; the cap and the remaining-time check still do.
	LastReissueClock = -1e9;
}

void URoutineComponent::UnbindFinished()
{
	if (UPathFollowingComponent* Bound = BoundPathFollowing.Get())
	{
		Bound->OnRequestFinished.Remove(FinishedHandle);
	}
	FinishedHandle.Reset();
	BoundPathFollowing.Reset();
}

void URoutineComponent::HandleMoveFinished(FAIRequestID RequestId, const FPathFollowingResult& Result)
{
	if (!ActiveMoveId.IsValid() || RequestId.GetID() != ActiveMoveId.GetID())
	{
		return;
	}
	ActiveMoveId = FAIRequestID::InvalidRequest;

	// NewRequest is only set on Aborted finishes caused by another move request: someone else took control of this NPC.
	if (Result.HasFlag(FPathFollowingResultFlags::NewRequest))
	{
		if (!bYieldLogged)
		{
			bYieldLogged = true;
			UE_LOG(LogRoutine, Log, TEXT("%s: step %d move was replaced by another request; yielding control."), *NpcId.ToString(), StepIndex);
		}
		// Release ownership: EndStep must not stop the other system's move, and nothing may re-issue ours.
		bMoveIssued = false;
		bMovePending = false;
		bYielded = true;
		return;
	}

	// Partial paths finish as Success, so Success never re-issues. Only record here; the delegate fires from inside engine code.
	switch (Result.Code)
	{
	case EPathFollowingResult::Success:
		// Back on its route: the resume speed limit has done its job.
		SpeedCap = 0.f;
		break;
	case EPathFollowingResult::Blocked:
	case EPathFollowingResult::OffPath:
	case EPathFollowingResult::Aborted:
	case EPathFollowingResult::Invalid:
		bMovePending = true;
		PendingResult = Result.Code;
		break;
	default:
		break;
	}
}

void URoutineComponent::ProcessPendingMove(double ClockTime)
{
	const AActor* Target = StepTarget.Get();
	const bool bRoutineMove = Steps[StepIndex].Action == ERoutineAction::MoveTo;
	if (!Target || !(bRoutineMove || StepPhase == EStepPhase::CatchUp))
	{
		bMovePending = false;
		return;
	}

	const double Remaining = StepEnd - ClockTime;
	if (Remaining < MinReissueRemaining)
	{
		bMovePending = false;
		UE_LOG(LogRoutine, Log, TEXT("%s: step %d move ended early; %.2fs left, not re-issuing."), *NpcId.ToString(), StepIndex, Remaining);
		return;
	}
	if (ReissueCount >= MaxReissues)
	{
		bMovePending = false;
		UE_LOG(LogRoutine, Warning, TEXT("%s: step %d reached the cap of %d move re-issues; giving up."), *NpcId.ToString(), StepIndex, MaxReissues);
		return;
	}
	if (ClockTime - LastReissueClock < ReissueInterval)
	{
		return;
	}

	++ReissueCount;
	LastReissueClock = ClockTime;
	bMovePending = false;
	UE_LOG(LogRoutine, Log, TEXT("%s: step %d move ended early (%s); re-issue %d/%d, %.2fs left."), *NpcId.ToString(), StepIndex,
		*StaticEnum<EPathFollowingResult::Type>()->GetNameStringByValue(PendingResult), ReissueCount, MaxReissues, Remaining);
	// Roll catches up to the spot behind its object, not to the Target it rolls the object to.
	const FVector Dest = Steps[StepIndex].Action == ERoutineAction::Roll ? GetRollMoveDest() : Target->GetActorLocation();
	const bool bIssued = IssueMove(Dest, bRoutineMove ? Remaining : 0.0);
	if (HasBegunPlay())
	{
		bMoveIssued = bIssued;
	}
}

void URoutineComponent::StartStep(int32 Index, double AbsStart, double AbsEnd, double ClockTime)
{
	StepIndex = Index;
	StepStart = AbsStart;
	StepEnd = AbsEnd;
	bMoveIssued = false;
	ActiveMoveId = FAIRequestID::InvalidRequest;
	bMovePending = false;
	ReissueCount = 0;
	LastReissueClock = -1e9;
	bYieldLogged = false;
	bYielded = false;
	bEffectApplied = false;
	FollowAttempts = 0;
	bFollowGaveUp = false;
	StepMontage = nullptr;
	StepPhase = EStepPhase::Doing;
	RollObject.Reset();
	RollWaypoints.Reset();
	RollApproachAttempts = 0;
	bRolling = false;

	// Copy what is needed: IssueMove can fire callbacks that destroy this NPC and reset Steps.
	const ERoutineAction Action = Steps[Index].Action;
	AActor* Target = ResolveTarget(Steps[Index].Target);
	StepTarget = Target;

	UE_LOG(LogRoutine, Log, TEXT("%s: routine '%s' step %d start: action=%s target=%s clock=%.2f stepStart=%.2f stepEnd=%.2f"),
		*NpcId.ToString(), *CurrentRoutine.ToString(), Index, *ActionName(Action), *Steps[Index].Target.ToString(), ClockTime, AbsStart, AbsEnd);

	ACharacter* Character = GetCharacter();
	switch (Action)
	{
	case ERoutineAction::MoveTo:
		if (Target)
		{
			const bool bIssued = IssueMove(Target->GetActorLocation(), AbsEnd - ClockTime);
			if (HasBegunPlay())
			{
				bMoveIssued = bIssued;
			}
		}
		break;

	case ERoutineAction::Act:
		StepMontage = Steps[Index].Montage.LoadSynchronous();
		[[fallthrough]];
	case ERoutineAction::Wait:
		if (Target && FVector::Dist2D(Character->GetActorLocation(), Target->GetActorLocation()) > PositionTolerance)
		{
			// A montage carried over from the previous step (same Act) must not keep playing while walking to the spot.
			if (IsStepMontagePlaying())
			{
				if (UAnimInstance* AnimInstance = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr)
				{
					AnimInstance->Montage_Stop(MontageBlendOutTime, StepMontage);
				}
				if (!HasBegunPlay())
				{
					return;
				}
			}
			const bool bIssued = IssueMove(Target->GetActorLocation(), 0.0);
			if (!HasBegunPlay())
			{
				return;
			}
			bMoveIssued = bIssued;
			if (bMoveIssued)
			{
				StepPhase = EStepPhase::CatchUp;
				UE_LOG(LogRoutine, Log, TEXT("%s: catching up to target at speed %.1f"), *NpcId.ToString(), MaxWalkSpeed);
			}
		}
		break;

	case ERoutineAction::LookAt:
		break;

	case ERoutineAction::Follow:
		if (Target)
		{
			const bool bIssued = IssueFollowMove(Target);
			if (HasBegunPlay())
			{
				bMoveIssued = bIssued;
			}
		}
		break;

	case ERoutineAction::Roll:
		StepMontage = Steps[Index].Montage.LoadSynchronous();
		if (Target)
		{
			if (ARollableObject* Object = FindRollObject())
			{
				RollObject = Object;
				if (!IssueRollApproach(Object))
				{
					return;
				}
			}
			else
			{
				UE_LOG(LogRoutine, Log, TEXT("%s: step %d has no free rollable object within %.0f; waiting."), *NpcId.ToString(), Index, RollSearchRadius);
			}
		}
		break;
	}

	// A step that starts in catch-up applies its Effect on arrival, in TickStep.
	if (HasBegunPlay() && StepIndex == Index && StepPhase == EStepPhase::Doing)
	{
		ApplyStepEffect();
	}
}

void URoutineComponent::ApplyStepEffect()
{
	if (bEffectApplied || !Steps.IsValidIndex(StepIndex))
	{
		return;
	}
	bEffectApplied = true;

	const FString Effect = Steps[StepIndex].Effect;
	if (Effect.IsEmpty())
	{
		return;
	}
	// OnFlagChanged only marks reselect for this component, but other listeners run synchronously and may destroy this NPC
	// or change its step; callers re-check after this returns.
	if (UStoryStateSubsystem* Story = GetStory())
	{
		Story->ApplyEffect(Effect);
	}
}

void URoutineComponent::TickStep(double ClockTime, float DeltaTime)
{
	if (!Steps.IsValidIndex(StepIndex))
	{
		return;
	}
	ACharacter* Character = GetCharacter();

	// ActiveMoveId is valid only while our move is in flight (every finish we see or cause clears it first). If path following
	// no longer runs that request, it was reset without a broadcast (e.g. AAIController::OnUnPossess -> Cleanup -> Reset).
	// A paused move keeps its request id and status Paused, so a freeze never looks like a loss.
	if (ActiveMoveId.IsValid())
	{
		const AAIController* Controller = GetAIController();
		const UPathFollowingComponent* PathFollowing = Controller ? Controller->GetPathFollowingComponent() : nullptr;
		if (!PathFollowing || PathFollowing->GetStatus() == EPathFollowingStatus::Idle
			|| PathFollowing->GetCurrentRequestId().GetID() != ActiveMoveId.GetID())
		{
			MarkMoveLost();
		}
	}

	if (bMovePending)
	{
		ProcessPendingMove(ClockTime);
		// The re-issue can fire callbacks that destroy this NPC.
		if (!HasBegunPlay() || !Steps.IsValidIndex(StepIndex))
		{
			return;
		}
	}
	const ERoutineAction Action = Steps[StepIndex].Action;

	// After a dialogue turned the NPC to the player, an in-place step turns it back. Steps that set their own facing
	// (LookAt, moving, catching up) take over instead.
	if (bRestoreYaw)
	{
		// A Roll step whose object was let go for the dialogue stands in place like Wait.
		const bool bInPlace = Action == ERoutineAction::Act || Action == ERoutineAction::Wait || (Action == ERoutineAction::Roll && !RollObject.IsValid());
		if (bInPlace && StepPhase == EStepPhase::Doing)
		{
			FRotator Rotation = Character->GetActorRotation();
			Rotation.Yaw = FMath::FixedTurn(Rotation.Yaw, RestoreYaw, TurnRateDegrees * DeltaTime);
			Character->SetActorRotation(Rotation);
			bRestoreYaw = !FMath::IsNearlyZero(FMath::FindDeltaAngleDegrees(Rotation.Yaw, RestoreYaw), 0.5f);
		}
		else
		{
			bRestoreYaw = false;
		}
	}

	switch (Action)
	{
	case ERoutineAction::MoveTo:
	case ERoutineAction::Wait:
	case ERoutineAction::Act:
	case ERoutineAction::Roll:
		if (StepPhase == EStepPhase::CatchUp)
		{
			AAIController* Controller = GetAIController();
			// Start the step only once the move has finished, so a montage never plays while walking.
			if (!StepTarget.IsValid() && Controller && bMoveIssued)
			{
				StopOwnMove();
				if (!HasBegunPlay() || !Steps.IsValidIndex(StepIndex))
				{
					return;
				}
			}
			// A move waiting to be re-issued is Idle in between; that must not count as arrived. A move another system took over
			// (or one still running after the target vanished) also blocks the step until it ends.
			if (!Controller || (!bMovePending && Controller->GetMoveStatus() == EPathFollowingStatus::Idle))
			{
				// Another system took the NPC's movement over this step; like Act and Wait, nothing may take it back.
				if (Action == ERoutineAction::Roll && bYielded)
				{
					RollObject.Reset();
				}
				// Roll walks around its object through waypoints before the spot behind it.
				if (Action == ERoutineAction::Roll && RollObject.IsValid() && !RollWaypoints.IsEmpty())
				{
					RollWaypoints.RemoveAt(0);
					const bool bIssued = IssueMove(GetRollMoveDest(), 0.0);
					if (!HasBegunPlay() || !Steps.IsValidIndex(StepIndex))
					{
						return;
					}
					bMoveIssued = bIssued;
					if (bIssued)
					{
						break;
					}
				}
				StepPhase = EStepPhase::Doing;
				const int32 EffectStepIndex = StepIndex;
				ApplyStepEffect();
				if (!HasBegunPlay() || StepIndex != EffectStepIndex)
				{
					return;
				}
			}
		}
		if (StepPhase == EStepPhase::Doing && Action == ERoutineAction::Act && StepMontage && !IsStepMontagePlaying())
		{
			if (!PlayStepMontage())
			{
				return;
			}
		}
		if (StepPhase == EStepPhase::Doing && Action == ERoutineAction::Roll)
		{
			TickRoll(DeltaTime);
		}
		break;

	case ERoutineAction::Follow:
		if (AActor* Target = StepTarget.Get())
		{
			AAIController* Controller = GetAIController();
			const float Distance = FVector::Dist2D(Character->GetActorLocation(), Target->GetActorLocation());
			const bool bOutOfRange = Distance > FollowDistance + FollowRepathHysteresis;
			if (!bOutOfRange)
			{
				FollowAttempts = 0;
				bFollowGaveUp = false;
			}
			// Success finishes the move once within FollowDistance, so it is re-issued when the target walks away.
			// A move another system started is left alone.
			if (Controller && !bYielded && !bFollowGaveUp && !ActiveMoveId.IsValid() && Controller->GetMoveStatus() == EPathFollowingStatus::Idle
				&& ClockTime - LastReissueClock >= ReissueInterval && bOutOfRange)
			{
				if (FollowAttempts >= MaxReissues)
				{
					bFollowGaveUp = true;
					UE_LOG(LogRoutine, Warning, TEXT("%s: step %d follow could not get within range after %d attempts; giving up for this step."), *NpcId.ToString(), StepIndex, FollowAttempts);
				}
				else
				{
					++FollowAttempts;
					LastReissueClock = ClockTime;
					const bool bIssued = IssueFollowMove(Target);
					if (HasBegunPlay())
					{
						bMoveIssued = bIssued || bMoveIssued;
					}
				}
			}
		}
		break;

	case ERoutineAction::LookAt:
		if (const AActor* Target = StepTarget.Get())
		{
			const FVector ToTarget = Target->GetActorLocation() - Character->GetActorLocation();
			if (!ToTarget.IsNearlyZero())
			{
				FRotator Rotation = Character->GetActorRotation();
				Rotation.Yaw = FMath::FixedTurn(Rotation.Yaw, ToTarget.Rotation().Yaw, TurnRateDegrees * DeltaTime);
				Character->SetActorRotation(Rotation);
			}
		}
		break;
	}
}

bool URoutineComponent::IsStepMontagePlaying() const
{
	const ACharacter* Character = GetCharacter();
	const USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr;
	return AnimInstance && StepMontage && AnimInstance->Montage_IsPlaying(StepMontage);
}

void URoutineComponent::EndStep(bool bStopMontage)
{
	if (!Steps.IsValidIndex(StepIndex))
	{
		return;
	}

	StopOwnRoll();
	// OnRollEnded listeners may have destroyed this NPC; its EndPlay already ended the step.
	if (!Steps.IsValidIndex(StepIndex))
	{
		return;
	}

	if (bMoveIssued)
	{
		StopOwnMove();
		// ReceiveMoveCompleted may have destroyed this NPC; its EndPlay already ended the step.
		if (!Steps.IsValidIndex(StepIndex))
		{
			return;
		}
	}
	bMovePending = false;
	if (bStopMontage)
	{
		StopStepMontage();
	}

	bMoveIssued = false;
	StepMontage = nullptr;
	StepTarget.Reset();
	StepIndex = INDEX_NONE;
}

bool URoutineComponent::PlayStepMontage()
{
	ACharacter* Character = GetCharacter();
	if (!Character || !StepMontage)
	{
		return true;
	}
	Character->PlayAnimMontage(StepMontage);
	// OnMontageStarted fires synchronously and may destroy this NPC.
	if (!HasBegunPlay() || !StepMontage)
	{
		return false;
	}
	// Act and Roll expect an in-place animation. IsPlayingRootMotion reflects the AnimBP's root motion mode, and the root motion
	// montage instance must be this step's montage, so this only warns when it really moves the NPC off its target
	// (it drifts further on every replay).
	const USkeletalMeshComponent* Mesh = Character->GetMesh();
	UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr;
	// Loop the last section back to the first so the montage repeats until the step stops it. Replaying it on end
	// would auto blend out 0.25 s before the end and blend back in, dipping into the idle pose on every repeat.
	const int32 NumSections = StepMontage->GetNumSections();
	if (AnimInstance && NumSections > 0 && AnimInstance->Montage_IsPlaying(StepMontage))
	{
		AnimInstance->Montage_SetNextSection(StepMontage->GetSectionName(NumSections - 1), StepMontage->GetSectionName(0), StepMontage);
	}
	const FAnimMontageInstance* RootMotionInstance = AnimInstance ? AnimInstance->GetRootMotionMontageInstance() : nullptr;
	if (RootMotionInstance && RootMotionInstance->Montage == StepMontage && Mesh->IsPlayingRootMotion())
	{
		bool bAlreadyWarned = false;
		WarnedRootMotionMontages.Add(StepMontage, &bAlreadyWarned);
		if (!bAlreadyWarned)
		{
			UE_LOG(LogRoutine, Warning, TEXT("%s: step montage %s applies root motion; Act and Roll expect an in-place animation."), *NpcId.ToString(), *GetPathNameSafe(StepMontage));
		}
	}
	return true;
}

void URoutineComponent::StopStepMontage()
{
	const ACharacter* Character = GetCharacter();
	const USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr;
	if (AnimInstance && StepMontage)
	{
		AnimInstance->Montage_Stop(MontageBlendOutTime, StepMontage);
	}
}

ARollableObject* URoutineComponent::FindRollObject() const
{
	const ACharacter* Character = GetCharacter();
	UWorld* World = GetWorld();
	if (!Character || !World)
	{
		return nullptr;
	}

	ARollableObject* Best = nullptr;
	float BestDistSq = FMath::Square(RollSearchRadius);
	const FVector From = Character->GetActorLocation();
	for (TActorIterator<ARollableObject> It(World); It; ++It)
	{
		ARollableObject* Object = *It;
		if (!IsValid(Object) || Object->IsRolling() || Object->IsCarried() || Object->IsFixed() || Object->GetCurrentSlot())
		{
			continue;
		}
		const float DistSq = FVector::DistSquared2D(From, Object->GetActorLocation());
		if (DistSq <= BestDistSq)
		{
			Best = Object;
			BestDistSq = DistSq;
		}
	}
	return Best;
}

void URoutineComponent::TickRoll(float DeltaTime)
{
	ARollableObject* Object = RollObject.Get();
	ACharacter* Character = GetCharacter();
	const AActor* Target = StepTarget.Get();
	if (!Character)
	{
		return;
	}
	if (!Object)
	{
		// The object was destroyed while the NPC pushed it.
		if (bRolling)
		{
			bRolling = false;
			StopOwnMove();
			if (HasBegunPlay() && Steps.IsValidIndex(StepIndex))
			{
				StopStepMontage();
			}
		}
		return;
	}

	if (!bRolling)
	{
		// The player (or a slot) may have taken the object while the NPC walked around it, or another system the NPC's movement.
		if (!Target || bYielded || Object->IsRolling() || Object->IsCarried() || Object->IsFixed() || Object->GetCurrentSlot())
		{
			RollObject.Reset();
			return;
		}
		const FVector ToTarget = (Target->GetActorLocation() - Object->GetActorLocation()).GetSafeNormal2D();
		if (ToTarget.IsNearlyZero())
		{
			RollObject.Reset();
			return;
		}

		// The catch-up can end short of the spot behind the object (blocked, partial path, out of re-issues), or the object was
		// bumped meanwhile. Only push from behind it; StartRolling from afar would drag the object through the NPC.
		const FVector Behind = Object->GetActorLocation() - ToTarget * Object->GetHoldDistance(Character);
		if (FVector::Dist2D(Character->GetActorLocation(), Behind) > PositionTolerance)
		{
			if (RollApproachAttempts >= MaxReissues)
			{
				UE_LOG(LogRoutine, Warning, TEXT("%s: step %d could not get behind %s after %d attempts; giving up for this step."),
					*NpcId.ToString(), StepIndex, *GetNameSafe(Object), RollApproachAttempts);
				RollObject.Reset();
				return;
			}
			++RollApproachAttempts;
			if (IssueRollApproach(Object) && !bMoveIssued)
			{
				// No move could be issued; retrying every tick would only repeat the failure.
				RollObject.Reset();
			}
			return;
		}

		// The object rolls ahead of the roller's facing, so face the Target before pushing.
		const float GoalYaw = ToTarget.Rotation().Yaw;
		FRotator Rotation = Character->GetActorRotation();
		Rotation.Yaw = FMath::FixedTurn(Rotation.Yaw, GoalYaw, TurnRateDegrees * DeltaTime);
		Character->SetActorRotation(Rotation);
		if (FMath::Abs(FMath::FindDeltaAngleDegrees(Rotation.Yaw, GoalYaw)) > RollFacingTolerance)
		{
			return;
		}

		const FVector Dest = Target->GetActorLocation() - ToTarget * Object->GetHoldDistance(Character);
		// Set first: OnRollStarted listeners run synchronously and may end this step, and EndStep must then let go of the object.
		// If they destroy this NPC, the object lets go once its roller is gone.
		bRolling = true;
		if (!Object->StartRolling(Character))
		{
			if (HasBegunPlay())
			{
				bRolling = false;
				RollObject.Reset();
			}
			return;
		}
		if (!HasBegunPlay() || !Steps.IsValidIndex(StepIndex) || !bRolling)
		{
			return;
		}

		const bool bIssued = IssueMove(Dest, 0.0);
		if (!HasBegunPlay() || !Steps.IsValidIndex(StepIndex))
		{
			return;
		}
		bMoveIssued = bIssued;
		if (!bIssued)
		{
			StopOwnRoll();
			return;
		}
		// IssueMove set the routine's walk speed; push at the object's own rolling speed instead.
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Movement->MaxWalkSpeed = Object->GetRollMaxWalkSpeed();
		}
		PlayStepMontage();
		return;
	}

	// The object let go by itself (it fell off a ledge, dropped behind or was placed in a slot).
	if (!Object->IsRolling() || Object->GetRollerActor() != Character)
	{
		bRolling = false;
		RollObject.Reset();
		StopOwnMove();
		if (HasBegunPlay() && Steps.IsValidIndex(StepIndex))
		{
			StopStepMontage();
		}
		return;
	}

	// The push move finished (arrived or blocked), or another system took the NPC's movement over: let go of the object where it is.
	const AAIController* Controller = GetAIController();
	if (bYielded || (!ActiveMoveId.IsValid() && !bMovePending && (!Controller || Controller->GetMoveStatus() == EPathFollowingStatus::Idle)))
	{
		StopOwnRoll();
		if (HasBegunPlay() && Steps.IsValidIndex(StepIndex))
		{
			StopStepMontage();
		}
		return;
	}

	// Something else (e.g. a talk montage) stopped the push montage; keep it looping while the NPC pushes, like Act.
	if (StepMontage && !IsStepMontagePlaying())
	{
		PlayStepMontage();
	}
}

bool URoutineComponent::IssueRollApproach(ARollableObject* Object)
{
	RollWaypoints.Reset();
	const ACharacter* Character = GetCharacter();
	const AActor* Target = StepTarget.Get();
	if (!Character || !Target || !Object)
	{
		RollObject.Reset();
		return true;
	}
	const FVector ObjectLocation = Object->GetActorLocation();
	const FVector ToTarget = (Target->GetActorLocation() - ObjectLocation).GetSafeNormal2D();
	if (ToTarget.IsNearlyZero() || FVector::Dist2D(ObjectLocation, Target->GetActorLocation()) <= PositionTolerance)
	{
		RollObject.Reset();
		return true;
	}
	const float Hold = Object->GetHoldDistance(Character);
	RollApproach = ObjectLocation - ToTarget * Hold;

	// The navmesh is static and does not know where the object lies now. If the straight walk to the spot behind it would
	// pass through it, go round it on the NPC's side: out sideways, along it, then in behind it. The sideways legs stay at
	// least their along-distance from the object (Hold for the last one), the long leg at Clearance.
	const float CapsuleRadius = Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetScaledCapsuleRadius() : 42.f;
	const float Clearance = CapsuleRadius + Object->GetRollingRadius() + RollPassMargin;
	const FVector From = Character->GetActorLocation();
	const FVector Flat(1.f, 1.f, 0.f);
	// Detour only when the walk would touch the object. This stays below Hold (GetHoldDistance keeps 15 cm), so ending at
	// RollApproach alone never triggers it.
	const float Contact = CapsuleRadius + Object->GetRollingRadius() + 5.f;
	if (FMath::PointDistToSegment(ObjectLocation * Flat, From * Flat, RollApproach * Flat) < Contact)
	{
		FVector Side = FVector::CrossProduct(FVector::UpVector, ToTarget);
		if (FVector::DotProduct(From - ObjectLocation, Side) < 0.f)
		{
			Side = -Side;
		}
		const float Along = FVector::DotProduct(From - ObjectLocation, ToTarget);
		const float Lateral = FVector::DotProduct(From - ObjectLocation, Side);
		const FVector Out = ObjectLocation + ToTarget * Along + Side * FMath::Max(Lateral, Clearance);
		if (FVector::Dist2D(From, Out) > AcceptanceRadius)
		{
			RollWaypoints.Add(Out);
		}
		RollWaypoints.Add(ObjectLocation - ToTarget * Hold + Side * Clearance);
	}

	const bool bIssued = IssueMove(GetRollMoveDest(), 0.0);
	if (!HasBegunPlay())
	{
		return false;
	}
	bMoveIssued = bIssued;
	if (bIssued)
	{
		StepPhase = EStepPhase::CatchUp;
	}
	return true;
}

FVector URoutineComponent::GetRollMoveDest() const
{
	return RollWaypoints.IsEmpty() ? RollApproach : RollWaypoints[0];
}

void URoutineComponent::StopOwnRoll()
{
	ARollableObject* Object = RollObject.Get();
	const bool bWasRolling = bRolling;
	bRolling = false;
	RollObject.Reset();
	if (bWasRolling && Object && Object->IsRolling() && Object->GetRollerActor() == GetOwner())
	{
		// Intentional release: the object stops where it is instead of carrying the push's momentum on.
		Object->StopRolling(true);
	}
}
