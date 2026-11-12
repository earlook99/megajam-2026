#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "StoryStateSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnFlagChanged, FName, Flag, bool, bNewValue);

/** Persistent story flags for the whole game session. */
UCLASS()
class UStoryStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	UFUNCTION(BlueprintCallable, Category="Story")
	void SetFlag(FName Flag, bool bValue = true);

	UFUNCTION(BlueprintPure, Category="Story")
	bool HasFlag(FName Flag) const;

	UFUNCTION(BlueprintCallable, Category="Story")
	void ResetAllFlags();

	/** Comma-separated flag tokens, AND. "!" prefix negates. Empty = true. */
	UFUNCTION(BlueprintPure, Category="Story")
	bool EvaluateCondition(const FString& Condition) const;

	/** Comma-separated flag tokens. Plain = set true, "!" prefix = set false. */
	UFUNCTION(BlueprintCallable, Category="Story")
	void ApplyEffect(const FString& Effect);

	UPROPERTY(BlueprintAssignable, Category="Story")
	FOnFlagChanged OnFlagChanged;

private:

	TSet<FName> Flags;
};
