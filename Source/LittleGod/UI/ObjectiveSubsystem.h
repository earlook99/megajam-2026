// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ObjectiveSubsystem.generated.h"

class UObjectiveWidget;
class UDialogueStarterComponent;
class UStoryStateSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnObjectiveDiscoveredSignature, const FText&, ObjectiveDescription);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnObjectiveProgressChangedSignature, int32, Current, int32, Total);

/**
 * World subsystem that tracks chapter clue dialogue discovery, objective revelation, and puzzle progress flags.
 */
UCLASS()
class LITTLEGOD_API UObjectiveSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Manually overrides or configures the chapter objective and its progress flags. */
	UFUNCTION(BlueprintCallable, Category = "Objective")
	void SetChapterObjective(const FText& InDescription, const TArray<FName>& InProgressFlags);

	/** Returns true if the objective has been discovered through clue dialogues in this chapter. */
	UFUNCTION(BlueprintPure, Category = "Objective")
	bool IsObjectiveDiscovered() const { return bObjectiveDiscovered; }

	/** Returns the current objective description text. */
	UFUNCTION(BlueprintPure, Category = "Objective")
	FText GetObjectiveDescription() const { return ObjectiveDescription; }

	/** Returns the configured progress flags for the current chapter. */
	UFUNCTION(BlueprintPure, Category = "Objective")
	const TArray<FName>& GetProgressFlags() const { return ProgressFlags; }

	/** Returns the number of completed progress flags. */
	UFUNCTION(BlueprintPure, Category = "Objective")
	int32 GetCurrentProgress() const;

	/** Returns the total number of progress flags for this chapter. */
	UFUNCTION(BlueprintPure, Category = "Objective")
	int32 GetTotalProgress() const { return ProgressFlags.Num(); }

	/** Evaluates clue characters and discovers the objective if all have been read. */
	UFUNCTION(BlueprintCallable, Category = "Objective")
	void CheckClueCompletion();

	/** The on-screen objective panel, or null before an objective is shown. */
	UObjectiveWidget* GetObjectiveWidget() const { return ActiveObjectiveWidget.Get(); }

	UPROPERTY(BlueprintAssignable, Category = "Objective")
	FOnObjectiveDiscoveredSignature OnObjectiveDiscovered;

	UPROPERTY(BlueprintAssignable, Category = "Objective")
	FOnObjectiveProgressChangedSignature OnProgressChanged;

private:
	UFUNCTION()
	void HandleFlagChanged(FName Flag, bool bNewValue);

	void SetupChapterDefaults();
	void GatherAndSetupClueCharacters();
	void DiscoverObjective(bool bPlaySound = true);
	void RefreshProgressUI();

	UStoryStateSubsystem* GetStorySubsystem() const;

	FText ObjectiveDescription;
	TArray<FName> ProgressFlags;
	bool bObjectiveDiscovered = false;

	UPROPERTY(Transient)
	TObjectPtr<UObjectiveWidget> ActiveObjectiveWidget;

	UPROPERTY(Transient)
	TArray<TWeakObjectPtr<UDialogueStarterComponent>> RegisteredClueComponents;

	TWeakObjectPtr<UStoryStateSubsystem> BoundStory;
};

