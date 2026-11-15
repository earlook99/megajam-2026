#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StoryInterludeDirector.generated.h"

/**
 * Place once in the story level. When every story slide there has played, it moves on through
 * UChapterSubsystem::ContinueFromStoryLevel (next uncleared chapter, or the title after the last one).
 * Level authors:
 * - Which slides play is decided by the slide actors' story-flag conditions, e.g. one actor per chapter reaction
 *   gated on that chapter's cleared flag, and an epilogue actor gated on all the reaction cuts' PlayedFlags.
 * - Use EndMode = HoldLastFrame on these slide actors so the last slide stays on screen during the transition fade.
 */
UCLASS()
class LITTLEGOD_API AStoryInterludeDirector : public AActor
{
	GENERATED_BODY()

public:
	AStoryInterludeDirector();

	/** Seconds after level start before the first check, so the slide actors' initial play requests are queued by then. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Interlude", meta = (ClampMin = "0.0"))
	float MinSecondsBeforeContinue = 0.5f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void CheckFinished();

	FTimerHandle CheckTimer;
	float StartTime = 0.0f;
};
