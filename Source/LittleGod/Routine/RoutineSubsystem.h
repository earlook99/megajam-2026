#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RoutineSubsystem.generated.h"

class URoutineComponent;
class UStoryStateSubsystem;

/** Owns the shared routine clock and drives every URoutineComponent. Freezes while a dialogue or story sequence is active. */
UCLASS()
class URoutineSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	/** Seconds since the world began play, not counting frozen time. */
	UFUNCTION(BlueprintPure, Category="Routine")
	double GetClockTime() const { return ClockTime; }

	/** Restores the shared routine clock time (used when loading a checkpoint). */
	void SetClockTime(double NewClockTime) { ClockTime = FMath::Max(0.0, NewClockTime); }

	void RegisterComponent(URoutineComponent* Component);
	void UnregisterComponent(URoutineComponent* Component);

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;

protected:

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

private:

	UFUNCTION()
	void HandleFlagChanged(FName Flag, bool bNewValue);

	double ClockTime = 0.0;
	bool bWorldBegunPlay = false;
	bool bFrozen = false;

	TArray<TWeakObjectPtr<URoutineComponent>> Components;
	TWeakObjectPtr<UStoryStateSubsystem> BoundStory;
};
