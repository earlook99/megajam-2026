#include "DialogueLineTypes.h"

void FDialogueLineRow::OnPostDataImport(const UDataTable* InDataTable, const FName InRowName, TArray<FString>& OutCollectedImportProblems)
{
	for (const FString& NextId : DialogueUtils::ParseList(Next))
	{
		if (!InDataTable->GetRowMap().Contains(FName(*NextId)))
		{
			OutCollectedImportProblems.Add(FString::Printf(TEXT("Row '%s': Next references missing row '%s'."), *InRowName.ToString(), *NextId));
		}
	}

	const TArray<FString> NextIds = DialogueUtils::ParseList(Next);
	if (NextIds.Num() >= 2)
	{
		for (const FString& NextId : NextIds)
		{
			const FDialogueLineRow* Target = InDataTable->FindRow<FDialogueLineRow>(FName(*NextId), TEXT("OnPostDataImport"), false);
			if (Target && DialogueUtils::ParseList(Target->Next).Num() >= 2)
			{
				OutCollectedImportProblems.Add(FString::Printf(TEXT("Row '%s': choice '%s' leads directly to more choices; put a plain line in between."), *InRowName.ToString(), *NextId));
			}
		}
	}
}

TArray<FString> DialogueUtils::ParseList(const FString& List)
{
	TArray<FString> Tokens;
	List.ParseIntoArray(Tokens, TEXT(","), true);
	for (FString& Token : Tokens)
	{
		Token.TrimStartAndEndInline();
	}
	Tokens.RemoveAll([](const FString& Token) { return Token.IsEmpty(); });
	return Tokens;
}
