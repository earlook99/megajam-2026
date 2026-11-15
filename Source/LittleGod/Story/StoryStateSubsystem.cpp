#include "StoryStateSubsystem.h"
#include "DialogueLineTypes.h"

DEFINE_LOG_CATEGORY_STATIC(LogStoryState, Log, All);

void UStoryStateSubsystem::SetFlag(FName Flag, bool bValue)
{
	if (Flag.IsNone())
	{
		return;
	}

	bool bChanged = false;
	if (bValue)
	{
		bool bAlreadyPresent = false;
		Flags.Add(Flag, &bAlreadyPresent);
		bChanged = !bAlreadyPresent;
	}
	else
	{
		bChanged = Flags.Remove(Flag) > 0;
	}

	if (bChanged)
	{
		NotifyFlagChanged(Flag, bValue);
	}
}

bool UStoryStateSubsystem::HasFlag(FName Flag) const
{
	return Flags.Contains(Flag);
}

void UStoryStateSubsystem::ResetAllFlags()
{
	RestoreFlags(TArray<FName>());
}

TArray<FName> UStoryStateSubsystem::GetAllFlags() const
{
	return Flags.Array();
}

void UStoryStateSubsystem::RestoreFlags(const TArray<FName>& SavedFlags)
{
	TSet<FName> NewFlags;
	for (const FName& Flag : SavedFlags)
	{
		if (!Flag.IsNone())
		{
			NewFlags.Add(Flag);
		}
	}

	// Always preserve seen dialogue & clue history across checkpoint restores
	for (const FName& SeenRow : PersistentSeenDialogues)
	{
		const FName Flag = FName(*FString::Printf(TEXT("Seen_Dialogue_%s"), *SeenRow.ToString()));
		NewFlags.Add(Flag);
	}

	// Commit the whole new state before broadcasting so listeners never see a half-restored set.
	const TSet<FName> OldFlags = MoveTemp(Flags);
	Flags = NewFlags;

	// A listener may change flags mid-broadcast; skip changes it already superseded (its SetFlag notified them).
	for (const FName& Flag : OldFlags)
	{
		if (!NewFlags.Contains(Flag) && !Flags.Contains(Flag))
		{
			NotifyFlagChanged(Flag, false);
		}
	}
	for (const FName& Flag : NewFlags)
	{
		if (!OldFlags.Contains(Flag) && Flags.Contains(Flag))
		{
			NotifyFlagChanged(Flag, true);
		}
	}
}

void UStoryStateSubsystem::NotifyFlagChanged(FName Flag, bool bNewValue)
{
	UE_LOG(LogStoryState, Log, TEXT("Flag %s = %s"), *Flag.ToString(), bNewValue ? TEXT("true") : TEXT("false"));
	OnFlagChanged.Broadcast(Flag, bNewValue);
}

bool UStoryStateSubsystem::EvaluateCondition(const FString& Condition) const
{
	for (const FString& Token : DialogueUtils::ParseList(Condition))
	{
		const bool bNegated = Token.StartsWith(TEXT("!"));
		const FName Flag(*(bNegated ? Token.RightChop(1).TrimStart() : Token));
		if (HasFlag(Flag) == bNegated)
		{
			return false;
		}
	}
	return true;
}

void UStoryStateSubsystem::ApplyEffect(const FString& Effect)
{
	TSet<FName> NewFlags = Flags;
	for (const FString& Token : DialogueUtils::ParseList(Effect))
	{
		const bool bNegated = Token.StartsWith(TEXT("!"));
		const FName Flag(*(bNegated ? Token.RightChop(1).TrimStart() : Token));
		if (bNegated)
		{
			NewFlags.Remove(Flag);
		}
		else
		{
			NewFlags.Add(Flag);
		}
	}

	// Routed through RestoreFlags so listeners only ever see the effect's final state, not per-token steps.
	RestoreFlags(NewFlags.Array());
}

void UStoryStateSubsystem::MarkDialogueSeen(FName RowName)
{
	if (RowName.IsNone())
	{
		return;
	}
	PersistentSeenDialogues.Add(RowName);
	const FName Flag = FName(*FString::Printf(TEXT("Seen_Dialogue_%s"), *RowName.ToString()));
	SetFlag(Flag, true);
}

bool UStoryStateSubsystem::HasSeenDialogue(FName RowName) const
{
	if (RowName.IsNone())
	{
		return false;
	}
	if (PersistentSeenDialogues.Contains(RowName))
	{
		return true;
	}
	const FName Flag = FName(*FString::Printf(TEXT("Seen_Dialogue_%s"), *RowName.ToString()));
	return HasFlag(Flag);
}
