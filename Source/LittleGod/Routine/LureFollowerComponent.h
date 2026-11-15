#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AITypes.h"
#include "Navigation/PathFollowingComponent.h"
#include "LureFollowerComponent.generated.h"

class ACharacter;
class AAIController;
class URoutineComponent;
class UStoryStateSubsystem;

/**
 * Makes its owner walk to tagged lure actors near it, one after another, and apply a flag effect when it reaches home.
 * A lure someone carries makes the owner follow the carrier until it is put down.
 * Takes movement control from the owner's URoutineComponent while following lures. Owner must be an ACharacter possessed by an AAIController.
 */
UCLASS(ClassGroup=(Routine), meta=(BlueprintSpawnableComponent))
class ULureFollowerComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	ULureFollowerComponent();

	/** ItemTag of the ACarryableObject lures this NPC follows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lure")
	FName LureTag = "Bone";

	/** Lures farther than this (2D, from the NPC) are ignored. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lure")
	float SenseRadius = 600.f;

	/** Acceptance radius of the move to a lure. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lure")
	float ArriveRadius = 80.f;

	/** While someone carries a lure, the NPC follows the carrier and stays within this distance (2D) of them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lure")
	float FollowDistance = 150.f;

	/**
	 * When the routine takes back over, it walks at its own normal pace (never below this) instead of sprinting to catch up,
	 * and catch-up moves at this speed, until it is back on its route. 0 = no limit.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lure")
	float ReturnWalkSpeed = 150.f;

	/** Seconds the NPC stays at a reached lure before looking for the next. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lure")
	float SniffTime = 1.5f;

	/** Seconds between scans for lures. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lure")
	float ScanInterval = 0.25f;

	/** A reached lure counts as visited until it is moved farther than this from where it was when reached; then it is a new lure. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lure")
	float VisitedMoveTolerance = 50.f;

	/** Lure following only runs while this flag condition holds. Empty = always. E.g. "!Sun_DogHome". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lure")
	FString ActiveCondition;

	/** Actor tag of the home marker. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lure")
	FName HomeTag;

	/** The NPC is home when within this distance (2D) of any actor with HomeTag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lure")
	float HomeRadius = 200.f;

	/** Applied once via ApplyEffect when the NPC is home while active. E.g. "Sun_DogHome". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lure")
	FString HomeEffect;

	/** Sound played when approaching a bone and sniffing it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lure|Audio")
	TObjectPtr<USoundBase> SniffSound;

	/** Cheerful barking sound played when reaching home. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lure|Audio")
	TObjectPtr<USoundBase> BarkSound;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	enum class EState : uint8
	{
		Idle,
		Approaching,
		Sniffing,
		/** Following whoever carries Target. */
		Following
	};

	struct FVisitedLure
	{
		TWeakObjectPtr<AActor> Actor;
		FVector Location = FVector::ZeroVector;
	};

	void Scan();
	bool RefreshActive();
	bool CheckHome();
	void SelectNext();
	/** Walks to a lure on the ground, or follows its carrier if it is held. */
	bool BeginApproach(AActor* Lure);
	/** Moves towards whoever carries Lure. Returns true if a move is now in progress. */
	bool IssueFollowMove(AActor* Lure);
	void StartSniff(AActor* Lure);
	/** Stops our own move, hands control back to the routine and goes Idle. */
	void Release(const TCHAR* Reason);
	void StopOwnMove();
	bool HasController();
	void SetState(EState NewState, const TCHAR* Detail);

	AActor* FindNearestLure() const;
	/** A held lure is attached to its carrier; the NPC follows the carrier instead of walking to the lure. */
	static bool IsHeld(const AActor* Lure);
	static AActor* GetCarrier(const AActor* Lure);
	bool IsVisited(const AActor* Lure) const;
	void RecordVisited(AActor* Lure);

	void EnsureFinishedBound();
	void UnbindFinished();
	void HandleMoveFinished(FAIRequestID RequestId, const FPathFollowingResult& Result);

	UFUNCTION()
	void HandleFlagChanged(FName Flag, bool bNewValue);

	ACharacter* GetCharacter() const;
	AAIController* GetAIController() const;

	EState State = EState::Idle;
	bool bWarnedController = false;
	bool bHomeApplied = false;
	/** Our move was replaced by another system; the routine stays suspended and lure scanning stays off until the NPC's movement goes idle. */
	bool bYielded = false;
	/** The current move ended unsuccessfully; handled in the next Scan because the delegate fires from inside engine code. */
	bool bMoveFailed = false;
	bool bSuspendedRoutine = false;

	TWeakObjectPtr<AActor> Target;
	FVector TargetLocation = FVector::ZeroVector;
	double SniffEndTime = 0.0;
	TArray<FVisitedLure> Visited;

	FAIRequestID MoveId;
	TWeakObjectPtr<UPathFollowingComponent> BoundPathFollowing;
	FDelegateHandle FinishedHandle;

	TWeakObjectPtr<UStoryStateSubsystem> BoundStory;
	TWeakObjectPtr<URoutineComponent> Routine;
	FTimerHandle ScanTimer;
};
