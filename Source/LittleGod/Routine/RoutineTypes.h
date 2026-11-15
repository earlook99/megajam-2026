#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "RoutineTypes.generated.h"

class UAnimMontage;

/** Shared log category for the routine system. */
DECLARE_LOG_CATEGORY_EXTERN(LogRoutine, Log, All);

UENUM(BlueprintType)
enum class ERoutineAction : uint8
{
	MoveTo,
	Act,
	LookAt,
	Wait,
	Follow,
	/** Rolls the nearest free ARollableObject (within URoutineComponent::RollSearchRadius) to the Target. */
	Roll
};

/** One routine of an NPC (table "routines", imported from CSV). Row name = routine id. */
USTRUCT(BlueprintType)
struct FRoutineRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Npc;

	/** Comma-separated flag tokens, all must hold. "!" prefix negates. Empty = always. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Condition;

	/** Among the routines whose Condition holds, the highest Priority wins. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Priority = 0;

	/** Length of one loop in seconds. Must be > 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Cycle = 60.f;

	/** Shifts this routine on the shared clock, in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Offset = 0.f;

	virtual void OnPostDataImport(const UDataTable* InDataTable, const FName InRowName, TArray<FString>& OutCollectedImportProblems) override;
};

/** One step of a routine (table "steps", imported from CSV). Row name is only a unique id. */
USTRUCT(BlueprintType)
struct FRoutineStepRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Row name of the owning routine. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Routine;

	/** Seconds within the cycle at which this step starts. 0 <= Start < Cycle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Start = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ERoutineAction Action = ERoutineAction::Wait;

	/** Actor tag of the target actor. Required by MoveTo, LookAt, Follow and Roll (where the object is rolled to), optional for Act and Wait. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Target;

	/** Required by Act. Optional for Roll, where it loops while the NPC rolls the object. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UAnimMontage> Montage;

	/**
	 * Applied via UStoryStateSubsystem::ApplyEffect once the step's action begins, i.e. after any catch-up move ends.
	 * That move can end short of the target (blocked, off the navmesh), so this is not a guaranteed arrival. Empty = none.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Effect;

	virtual void OnPostDataImport(const UDataTable* InDataTable, const FName InRowName, TArray<FString>& OutCollectedImportProblems) override;
};
