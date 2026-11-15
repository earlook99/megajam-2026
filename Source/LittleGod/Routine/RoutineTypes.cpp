#include "RoutineTypes.h"

DEFINE_LOG_CATEGORY(LogRoutine);

void FRoutineRow::OnPostDataImport(const UDataTable* InDataTable, const FName InRowName, TArray<FString>& OutCollectedImportProblems)
{
	if (Cycle <= 0.f)
	{
		OutCollectedImportProblems.Add(FString::Printf(TEXT("Row '%s': Cycle must be > 0."), *InRowName.ToString()));
	}
}

void FRoutineStepRow::OnPostDataImport(const UDataTable* InDataTable, const FName InRowName, TArray<FString>& OutCollectedImportProblems)
{
	if (Start < 0.f)
	{
		OutCollectedImportProblems.Add(FString::Printf(TEXT("Row '%s': Start must be >= 0."), *InRowName.ToString()));
	}

	if ((Action == ERoutineAction::MoveTo || Action == ERoutineAction::LookAt || Action == ERoutineAction::Follow || Action == ERoutineAction::Roll)
		&& Target.IsNone())
	{
		OutCollectedImportProblems.Add(FString::Printf(TEXT("Row '%s': MoveTo, LookAt, Follow and Roll require a Target."), *InRowName.ToString()));
	}

	if (Action == ERoutineAction::Act && Montage.IsNull())
	{
		OutCollectedImportProblems.Add(FString::Printf(TEXT("Row '%s': Act requires a Montage."), *InRowName.ToString()));
	}
}
