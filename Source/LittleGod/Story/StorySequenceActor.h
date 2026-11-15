#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StorySequenceActor.generated.h"

class UStoryFlagComponent;
class ULevelSequence;
class UTexture2D;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnStorySequenceActorEvent);

/** One illustration slide of a slide show: an image with optional caption text. */
USTRUCT(BlueprintType)
struct FStorySlide
{
	GENERATED_BODY()

	/** Null = black screen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide")
	TObjectPtr<UTexture2D> Image;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide", meta = (MultiLine = true))
	FText Caption;

	/** Optional. When set, Caption fades out and this fades in at ChangeSeconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide", meta = (MultiLine = true))
	FText ChangedCaption;

	/** Seconds after the slide starts when Caption is replaced by ChangedCaption. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide", meta = (ClampMin = "0.0"))
	float ChangeSeconds = 2.0f;

	/** Seconds the slide is shown, counted from the slide start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide", meta = (ClampMin = "0.1"))
	float Duration = 4.0f;

	/** Optional. Played 2D at the slide start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide")
	TObjectPtr<USoundBase> Sound;

	/** Slowly zoom and pan the image over Duration (eased). Ignored without an Image. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide|Ken Burns")
	bool bKenBurns = true;

	/** Image scale at the slide start. At 1 the image fits the screen; it never goes below 1 so no edge shows. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide|Ken Burns", meta = (EditCondition = "bKenBurns", ClampMin = "1.0"))
	float StartScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide|Ken Burns", meta = (EditCondition = "bKenBurns", ClampMin = "1.0"))
	float EndScale = 1.06f;

	/**
	 * Image point (0..1 of its width and height, 0,0 = top left) pulled toward the screen center at the slide start.
	 * The pull is limited to the margin the zoom leaves, so at scale 1 the image stays centered.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide|Ken Burns", meta = (EditCondition = "bKenBurns", ClampMin = "0.0", ClampMax = "1.0"))
	FVector2D StartFocus = FVector2D(0.5, 0.5);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slide|Ken Burns", meta = (EditCondition = "bKenBurns", ClampMin = "0.0", ClampMax = "1.0"))
	FVector2D EndFocus = FVector2D(0.5, 0.5);
};

UENUM(BlueprintType)
enum class EStorySequenceEndMode : uint8
{
	/** Restore everything the sequence changed and give control back. */
	ReturnToGameplay,
	/** Keep the last frame and the freeze until another story sequence starts or the level ends. Use before a chapter transition or a chained sequence. */
	HoldLastFrame
};

/**
 * Plays a level sequence while gameplay is frozen, once its story-flag condition holds.
 * Level authors:
 * - The play condition is the StoryFlag component's StateCondition. Empty = plays at level start (e.g. an intro).
 * - A ProgressCheckpoint that follows a sequence must use that sequence's PlayedFlag as its condition,
 *   otherwise a checkpoint saved before the sequence ends makes it replay after a reload.
 * - Never animate AI or routine-driven NPCs directly. Use stand-ins in the sequence and list the real NPCs in ActorsToHide.
 * - Place this actor near the sequence's camera path. The camera drives World Partition streaming, and if it unloads
 *   this actor mid-playback the sequence is cut off without setting PlayedFlag.
 */
UCLASS(Blueprintable)
class LITTLEGOD_API AStorySequenceActor : public AActor
{
	GENERATED_BODY()

public:
	AStorySequenceActor();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Sequence")
	TObjectPtr<ULevelSequence> Sequence;

	/** Set when the sequence finishes. The sequence never plays while this flag is set, which keeps it from replaying after a checkpoint reload. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Sequence")
	FName PlayedFlag;

	/** Effect applied right after PlayedFlag when the sequence finishes. Same syntax as other story effects. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Sequence")
	FString FinishEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Sequence")
	EStorySequenceEndMode EndMode = EStorySequenceEndMode::ReturnToGameplay;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Sequence")
	bool bHidePlayer = false;

	/** Real NPCs that the sequence replaces with spawnable stand-ins. Hidden only while the sequence runs. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Story Sequence")
	TArray<TObjectPtr<AActor>> ActorsToHide;

	/** Text shown centered on screen while the sequence plays, e.g. a storybook sentence over a black opening. Empty = no caption. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Sequence|Caption", meta = (MultiLine = true))
	FText Caption;

	/** Seconds after the sequence starts when the caption fades in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Sequence|Caption", meta = (ClampMin = "0.0"))
	float CaptionStartSeconds = 0.5f;

	/** Seconds after the sequence starts when the caption fades out. At or below the start time = it stays until the sequence releases gameplay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Sequence|Caption", meta = (ClampMin = "0.0"))
	float CaptionEndSeconds = 0.0f;

	/**
	 * Illustration slides. When non-empty they play instead of Sequence; Sequence and Caption are ignored.
	 * Player input skips them: a first left click shows a Skip prompt and a second one confirms.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Sequence|Slides")
	TArray<FStorySlide> Slides;

	/** Optional background music played while this sequence or slide show runs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story Sequence|Audio")
	TObjectPtr<USoundBase> BackgroundMusic;

	UPROPERTY(BlueprintAssignable, Category = "Story Sequence")
	FOnStorySequenceActorEvent OnSequenceStarted;

	UPROPERTY(BlueprintAssignable, Category = "Story Sequence")
	FOnStorySequenceActorEvent OnSequenceFinished;

	/** True when the play condition holds and PlayedFlag is not set yet. */
	bool CanPlay() const;

	/** Called by UStorySequenceSubsystem. */
	void NotifySequenceStarted();
	void NotifySequenceFinished();

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Holds the play condition in StateCondition. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story Sequence")
	TObjectPtr<UStoryFlagComponent> StoryFlag;

private:
	UFUNCTION()
	void HandleStateChanged(bool bActive, bool bInstant);

	bool bFinished = false;
};
