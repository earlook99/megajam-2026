#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "DialogueLineTypes.generated.h"

/** One row of a dialogue DataTable (imported from CSV). */
USTRUCT(BlueprintType)
struct FDialogueLineRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText Speaker;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText Text;

	/** Comma-separated row names. Empty = end, 1 = continue, 2+ = player choices (label is each row's Text). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Next;

	/** Comma-separated flag tokens, all must hold. "!" prefix negates. Empty = true. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Condition;

	/** Comma-separated flag tokens. Plain = set true, "!" prefix = set false. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Effect;

	virtual void OnPostDataImport(const UDataTable* InDataTable, const FName InRowName, TArray<FString>& OutCollectedImportProblems) override;
};

/** What the UI needs to present the current line. Empty Choices = plain line. */
USTRUCT(BlueprintType)
struct FDialogueLineView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FName RowName;

	UPROPERTY(BlueprintReadOnly)
	FText Speaker;

	UPROPERTY(BlueprintReadOnly)
	FText Text;

	UPROPERTY(BlueprintReadOnly)
	TArray<FText> Choices;
};

namespace DialogueUtils
{
	/** Splits a comma-separated list into trimmed, non-empty tokens. */
	TArray<FString> ParseList(const FString& List);
}
