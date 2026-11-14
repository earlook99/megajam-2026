#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StoryLightStages.generated.h"

class ALight;
class UStoryStateSubsystem;

USTRUCT(BlueprintType)
struct FStoryLightStage
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story Light")
	float Intensity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story Light")
	FLinearColor Color = FLinearColor::White;
};

USTRUCT(BlueprintType)
struct FStoryLightTrack
{
	GENERATED_BODY()

	/** Must not be Static; static lights ignore runtime changes. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Story Light")
	TObjectPtr<ALight> Light;

	/** Stages[N] applies while N conditions hold. The last entry is kept if more conditions hold than there are stages. Empty = the light is left untouched. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story Light")
	TArray<FStoryLightStage> Stages;
};

/**
 * Steps lights through authored stages as story conditions become true, e.g. the sun dimming each time a child goes home.
 * The stage is the number of Conditions that currently hold, so the order they become true in does not matter.
 * Applied at once at BeginPlay (and so after a checkpoint reload) and blended when a flag changes during play.
 */
UCLASS()
class AStoryLightStages : public AActor
{
	GENERATED_BODY()

public:

	AStoryLightStages();

	virtual void Tick(float DeltaSeconds) override;

	/** Empty entries are ignored. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story Light")
	TArray<FString> Conditions;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Story Light")
	TArray<FStoryLightTrack> Tracks;

	/** Time a stage change takes during play. 0 = at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Story Light", meta=(ClampMin="0.0"))
	float BlendSeconds = 2.0f;

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	UFUNCTION()
	void HandleFlagChanged(FName Flag, bool bNewValue);

	int32 CountHeldConditions() const;
	void ApplyBlend(float Alpha);

	TWeakObjectPtr<UStoryStateSubsystem> BoundStory;

	int32 CurrentStage = 0;
	float BlendElapsed = 0.0f;

	/** Each track's light values when the running blend started; parallel to Tracks. */
	TArray<FStoryLightStage> BlendFrom;
};
