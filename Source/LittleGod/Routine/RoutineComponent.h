#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AITypes.h"
#include "Navigation/PathFollowingComponent.h"
#include "UObject/ObjectKey.h"
#include "RoutineTypes.h"
#include "RoutineComponent.generated.h"

class UDataTable;
class UAnimMontage;
class ACharacter;
class AAIController;
class UStoryStateSubsystem;
class ARollableObject;

/**
 * Makes its owner follow a data-driven daily routine. Owner must be an ACharacter possessed by an AAIController.
 * Driven only by URoutineSubsystem; does not tick on its own.
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class URoutineComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	URoutineComponent();

	/** Matches FRoutineRow::Npc. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Routine")
	FName NpcId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Routine", meta=(RequiredAssetDataTags="RowStructure=/Script/LittleGod.RoutineRow"))
	TObjectPtr<UDataTable> RoutineTable;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Routine", meta=(RequiredAssetDataTags="RowStructure=/Script/LittleGod.RoutineStepRow"))
	TObjectPtr<UDataTable> StepTable;

	/** Slowest walk speed used to stretch a move over the step. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Routine")
	float MinWalkSpeed = 100.f;

	/** Fastest walk speed. Also the catch-up speed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Routine")
	float MaxWalkSpeed = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Routine")
	float AcceptanceRadius = 10.f;

	/** Act and Wait first walk to the Target if farther than this (2D). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Routine")
	float PositionTolerance = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Routine")
	float TurnRateDegrees = 360.f;

	/** Follow keeps the NPC within this distance (2D) of the target. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Routine")
	float FollowDistance = 150.f;

	/** Roll takes the nearest free rollable object within this distance (2D) of the NPC when the step starts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Routine", meta=(ClampMin="0.0"))
	float RollSearchRadius = 500.f;

	/** Roll starts pushing once the NPC faces the Target within this angle (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Routine", meta=(ClampMin="0.0"))
	float RollFacingTolerance = 10.f;

	UFUNCTION(BlueprintPure, Category="Routine")
	FName GetCurrentRoutineName() const { return CurrentRoutine; }

	/** Index in the Start-sorted step list, -1 if none. */
	UFUNCTION(BlueprintPure, Category="Routine")
	int32 GetCurrentStepIndex() const { return StepIndex; }

	/** Wait if no step is active. */
	UFUNCTION(BlueprintPure, Category="Routine")
	ERoutineAction GetCurrentAction() const;

	/**
	 * Another system takes over movement while suspended: no steps run, no moves are issued, no step effects are applied.
	 * Independent of SetFrozen, which stops movement and animation. Resuming re-selects the routine from the current clock.
	 * ResumeSpeedCap > 0 makes an NPC led away walk back instead of sprinting to catch up with its schedule: MoveTo walks at
	 * the routine's own pace for that leg (at least ResumeSpeedCap), catch-up and Follow moves at ResumeSpeedCap, until the
	 * NPC is back on schedule or a routine move arrives.
	 */
	UFUNCTION(BlueprintCallable, Category="Routine")
	void SetSuspended(bool bInSuspended, float ResumeSpeedCap = 0.f);

	UFUNCTION(BlueprintPure, Category="Routine")
	bool IsSuspended() const { return bSuspended; }

	/** Called by URoutineSubsystem. */
	void UpdateRoutine(double ClockTime, float DeltaTime);
	void SetFrozen(bool bInFrozen);
	void MarkReselectRoutine() { bReselect = true; }

	/**
	 * The NPC speaking in a dialogue: while frozen, its routine and movement stay paused but it keeps animating.
	 * Its facing before the dialogue is restored once the routine resumes an in-place step (Act, Wait, or a Roll step without
	 * an object). An NPC rolling an object lets go of it where it is when the dialogue starts.
	 */
	void SetTalking(bool bInTalking);

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	enum class EStepPhase : uint8
	{
		CatchUp,
		Doing
	};

	void SelectRoutine(double ClockTime);
	void BuildSteps(FName RoutineName, const FRoutineRow& Row);
	void StartStep(int32 Index, double AbsStart, double AbsEnd, double ClockTime);
	void TickStep(double ClockTime, float DeltaTime);
	/** bStopMontage false leaves the step montage playing for a next step that continues the same Act. */
	void EndStep(bool bStopMontage = true);
	/** Applies the step's Effect once per step start; call when the NPC is in place and the action begins. */
	void ApplyStepEffect();

	/**
	 * Issues the move through MoveTo and sets MaxWalkSpeed from the path it returns.
	 * If Remaining > 0 the speed is stretched to arrive in that time (clamped), otherwise MaxWalkSpeed is used.
	 * Returns true if a move is now in progress.
	 */
	bool IssueMove(const FVector& Dest, double Remaining);
	/** Speed the current step's leg is normally walked at: previous step's Target to this one over the step, 0 if unknown. */
	float GetRoutePace();
	/** Speed limited by SpeedCap (moves without a schedule to keep: catch-up and Follow). */
	float CapSpeed(float Speed) const { return SpeedCap > 0.f ? FMath::Min(Speed, SpeedCap) : Speed; }

	/** Moves to the goal actor with MaxWalkSpeed, ending within FollowDistance. Returns true if a move is now in progress. */
	bool IssueFollowMove(AActor* Goal);

	/** Stops our own move without it counting as an early finish. */
	void StopOwnMove();

	void ProcessPendingMove(double ClockTime);
	void EnsureFinishedBound();
	/** Our move no longer runs although it never reported a finish; queue it for re-issue. */
	void MarkMoveLost();
	void UnbindFinished();
	void HandleMoveFinished(FAIRequestID RequestId, const FPathFollowingResult& Result);

	AActor* ResolveTarget(FName Tag);
	ACharacter* GetCharacter() const;
	AAIController* GetAIController() const;
	UStoryStateSubsystem* GetStory() const;
	bool IsStepMontagePlaying() const;
	/** Plays StepMontage looping until the step stops it. Returns false if a callback destroyed this NPC. */
	bool PlayStepMontage();
	void StopStepMontage();

	/** Nearest rollable object within RollSearchRadius that nobody rolls, carries or has placed. */
	ARollableObject* FindRollObject() const;
	/** Roll's Doing phase: turn to face the Target, push the object to it, then let it go. */
	void TickRoll(float DeltaTime);
	/** Lets go of the object this NPC rolls, if any. Can fire callbacks that destroy this NPC. */
	void StopOwnRoll();
	/**
	 * Walks to the spot behind the object (on the far side from the Target), round it if the straight way passes through it,
	 * and enters CatchUp if the move was issued. Clears RollObject if the object already lies at the Target.
	 * Returns false if a callback destroyed this NPC.
	 */
	bool IssueRollApproach(ARollableObject* Object);
	/** Where Roll's catch-up currently walks to: the next waypoint round the object, else RollApproach. */
	FVector GetRollMoveDest() const;

	bool bReselect = true;
	bool bWarnedSetup = false;
	bool bWarnedRoutineTable = false;
	bool bWarnedStepTable = false;

	FName CurrentRoutine;
	float Cycle = 0.f;
	float Offset = 0.f;
	TArray<FRoutineStepRow> Steps;

	int32 StepIndex = INDEX_NONE;
	double StepStart = 0.0;
	double StepEnd = 0.0;
	EStepPhase StepPhase = EStepPhase::Doing;
	bool bMoveIssued = false;

	/** Request id of the move we issued and still care about; invalid once it finished or we stopped it. */
	FAIRequestID ActiveMoveId;
	/** Set from OnRequestFinished, acted on in the next TickStep (the delegate fires from inside engine code). */
	bool bMovePending = false;
	TEnumAsByte<EPathFollowingResult::Type> PendingResult = EPathFollowingResult::Invalid;
	int32 ReissueCount = 0;
	bool bYieldLogged = false;
	/** Another system replaced our move this step; Follow must not take control back. */
	bool bYielded = false;
	bool bEffectApplied = false;
	/** Follow move attempts since the NPC was last within range of the target. */
	int32 FollowAttempts = 0;
	bool bFollowGaveUp = false;
	double LastReissueClock = 0.0;

	TWeakObjectPtr<UPathFollowingComponent> BoundPathFollowing;
	FDelegateHandle FinishedHandle;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> StepMontage;

	TWeakObjectPtr<AActor> StepTarget;

	/** Object the current Roll step pushes; set while it is reachable, cleared once the roll is over or lost. */
	TWeakObjectPtr<ARollableObject> RollObject;
	/** Where Roll's catch-up walks to: behind the object, on the far side from the Target. */
	FVector RollApproach = FVector::ZeroVector;
	/** Waypoints still to walk round the object before RollApproach. */
	TArray<FVector> RollWaypoints;
	/** Times this step walked back behind the object after a catch-up ended elsewhere. */
	int32 RollApproachAttempts = 0;
	/** StartRolling succeeded with this NPC as the roller. */
	bool bRolling = false;
	TMap<FName, TWeakObjectPtr<AActor>> TargetCache;
	TSet<FName> WarnedTargets;
	TSet<TObjectKey<UAnimMontage>> WarnedRootMotionMontages;

	bool bSuspended = false;
	/** Walk speed limit from SetSuspended's ResumeSpeedCap; 0 = none. Cleared once back on schedule or a routine move arrives. */
	float SpeedCap = 0.f;
	bool bFrozen = false;
	bool bTalking = false;
	bool bRestoreYaw = false;
	float RestoreYaw = 0.f;
	float SavedTimeDilation = 1.f;
	bool bMovePaused = false;
	FAIRequestID PausedRequestId;
};
