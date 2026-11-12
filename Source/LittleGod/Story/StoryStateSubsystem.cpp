#include "StoryStateSubsystem.h"
#include "DialogueLineTypes.h"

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
		OnFlagChanged.Broadcast(Flag, bValue);
	}
}

bool UStoryStateSubsystem::HasFlag(FName Flag) const
{
	return Flags.Contains(Flag);
}

void UStoryStateSubsystem::ResetAllFlags()
{
	const TSet<FName> OldFlags = MoveTemp(Flags);
	Flags.Reset();
	for (const FName& Flag : OldFlags)
	{
		OnFlagChanged.Broadcast(Flag, false);
	}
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
	for (const FString& Token : DialogueUtils::ParseList(Effect))
	{
		const bool bNegated = Token.StartsWith(TEXT("!"));
		SetFlag(FName(*(bNegated ? Token.RightChop(1).TrimStart() : Token)), !bNegated);
	}
}
