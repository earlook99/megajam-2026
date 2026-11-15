#include "StorySequenceSubsystem.h"
#include "StorySequenceActor.h"
#include "StoryCaptionWidget.h"
#include "StorySlideWidget.h"
#include "DialogueSubsystem.h"
#include "Chapter/ChapterSubsystem.h"
#include "UI/GameSettingsSubsystem.h"
#include "Engine/GameInstance.h"
#include "LittleGod.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "TimerManager.h"

namespace
{
	// On the player screen, above the HUD (0) and below the pause menu (5).
	constexpr int32 CaptionZOrder = 3;
	constexpr float CaptionFadeSeconds = 0.6f;
}

bool UStorySequenceSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UStorySequenceSubsystem::IsStoryTimeFrozen(const UWorld* World)
{
	if (!World)
	{
		return false;
	}

	const UDialogueSubsystem* Dialogue = World->GetSubsystem<UDialogueSubsystem>();
	if (Dialogue && Dialogue->IsDialogueActive())
	{
		return true;
	}

	const UStorySequenceSubsystem* Sequences = World->GetSubsystem<UStorySequenceSubsystem>();
	return Sequences && (Sequences->IsSequenceActive() || Sequences->IsLevelExiting());
}

void UStorySequenceSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (UDialogueSubsystem* Dialogue = InWorld.GetSubsystem<UDialogueSubsystem>())
	{
		Dialogue->OnDialogueEnded.AddDynamic(this, &UStorySequenceSubsystem::HandleDialogueEnded);
		BoundDialogue = Dialogue;
	}

	// The level change fades the camera, which is drawn under screen widgets, so a held slide has to fade itself.
	if (const UGameInstance* GameInstance = InWorld.GetGameInstance())
	{
		if (UChapterSubsystem* Chapter = GameInstance->GetSubsystem<UChapterSubsystem>())
		{
			Chapter->OnChapterTransitionStarted.AddDynamic(this, &UStorySequenceSubsystem::HandleChapterTransitionStarted);
			BoundChapter = Chapter;
		}
	}
}

void UStorySequenceSubsystem::HandleChapterTransitionStarted(FName TargetLevelName)
{
	const UChapterSubsystem* Chapter = BoundChapter.Get();
	if (SlideWidget && Chapter)
	{
		SlideWidget->FadeOutForTransition(Chapter->GetTransitionFadeDuration());
	}
}

void UStorySequenceSubsystem::Deinitialize()
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
	}

	if (UDialogueSubsystem* Dialogue = BoundDialogue.Get())
	{
		Dialogue->OnDialogueEnded.RemoveDynamic(this, &UStorySequenceSubsystem::HandleDialogueEnded);
	}
	BoundDialogue.Reset();

	if (UChapterSubsystem* Chapter = BoundChapter.Get())
	{
		Chapter->OnChapterTransitionStarted.RemoveDynamic(this, &UStorySequenceSubsystem::HandleChapterTransitionStarted);
	}
	BoundChapter.Reset();

	Abandon();
	Queue.Reset();

	Super::Deinitialize();
}

void UStorySequenceSubsystem::BeginLevelExit()
{
	if (bLevelExiting)
	{
		return;
	}

	bLevelExiting = true;
	Queue.Reset();

	// Usually already disabled by a held clear sequence; otherwise take it now and never give it back.
	if (!WeakPawn.IsValid())
	{
		DisablePlayerInput();
	}
}

void UStorySequenceSubsystem::RequestPlay(AStorySequenceActor* Actor)
{
	if (!Actor || bLevelExiting || Queue.Contains(Actor))
	{
		return;
	}

	Queue.Add(Actor);
	ScheduleTryStartNext();
}

void UStorySequenceSubsystem::CancelRequest(AStorySequenceActor* Actor)
{
	Queue.Remove(Actor);
}

void UStorySequenceSubsystem::HandleActorEndPlay(AStorySequenceActor* Actor)
{
	CancelRequest(Actor);

	if (!Actor || Actor != ActiveActor)
	{
		return;
	}

	if (IsWorldTearingDown())
	{
		Abandon();
		return;
	}

	// The sequence did not finish, so its flags are not applied; only gameplay is given back.
	// Deferred: this can run inside the player's own OnFinished broadcast (a listener destroying its actor), where Stop must not be called.
	ActiveActor = nullptr;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimerForNextTick(this, &UStorySequenceSubsystem::ReleaseOrphaned);
	}
}

void UStorySequenceSubsystem::ReleaseOrphaned()
{
	// The player may have finished or been handed over in the meantime and released already.
	if (!HasActive() || ActiveActor)
	{
		return;
	}

	Release();
	OnSequenceEnded.Broadcast();
	ScheduleTryStartNext();
}

void UStorySequenceSubsystem::HandleDialogueEnded()
{
	// Another listener may queue a new dialogue during this broadcast, so look again only afterwards.
	ScheduleTryStartNext();
}

void UStorySequenceSubsystem::ScheduleTryStartNext()
{
	UWorld* World = GetWorld();
	if (bTryStartScheduled || !World)
	{
		return;
	}

	bTryStartScheduled = true;
	World->GetTimerManager().SetTimerForNextTick(this, &UStorySequenceSubsystem::TryStartNext);
}

void UStorySequenceSubsystem::TryStartNext()
{
	bTryStartScheduled = false;

	if (bLevelExiting)
	{
		return;
	}

	const UWorld* World = GetWorld();
	const UDialogueSubsystem* Dialogue = World ? World->GetSubsystem<UDialogueSubsystem>() : nullptr;
	if (Dialogue && Dialogue->IsDialogueActive())
	{
		return;
	}
	if (HasActive() && !bHeld)
	{
		return;
	}

	while (Queue.Num() > 0)
	{
		AStorySequenceActor* Next = Queue[0].Get();
		Queue.RemoveAt(0);
		if (!Next || !Next->CanPlay())
		{
			continue;
		}

		if (HasActive())
		{
			Release();
		}
		Start(Next);
		return;
	}
}

void UStorySequenceSubsystem::FinishWithoutPlaying(AStorySequenceActor* Actor)
{
	Actor->NotifySequenceStarted();
	Actor->NotifySequenceFinished();
	OnSequenceEnded.Broadcast();
	ScheduleTryStartNext();
}

bool UStorySequenceSubsystem::HasPendingSequences() const
{
	return Queue.Num() > 0 || bTryStartScheduled || (HasActive() && !bHeld);
}

void UStorySequenceSubsystem::Start(AStorySequenceActor* Actor)
{
	if (Actor->Slides.Num() > 0)
	{
		StartSlides(Actor);
		return;
	}

	if (!Actor->Sequence)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: story sequence has no Sequence asset; finishing immediately."), *Actor->GetName());
		FinishWithoutPlaying(Actor);
		return;
	}

	FMovieSceneSequencePlaybackSettings Settings;
	Settings.bAutoPlay = false;
	Settings.bHidePlayer = Actor->bHidePlayer;
	Settings.bDisableMovementInput = false;
	Settings.bDisableLookAtInput = false;
	Settings.bHideHud = false;
	Settings.FinishCompletionStateOverride = EMovieSceneCompletionModeOverride::ForceRestoreState;
	Settings.bPauseAtEnd = Actor->EndMode == EStorySequenceEndMode::HoldLastFrame;

	ALevelSequenceActor* SequenceActor = nullptr;
	ULevelSequencePlayer* Player = ULevelSequencePlayer::CreateLevelSequencePlayer(GetWorld(), Actor->Sequence, Settings, SequenceActor);
	if (!Player || !SequenceActor)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: failed to create a sequence player; finishing immediately."), *Actor->GetName());
		if (SequenceActor)
		{
			SequenceActor->Destroy();
		}
		FinishWithoutPlaying(Actor);
		return;
	}

	ActiveActor = Actor;
	ActivePlayer = Player;
	ActiveSequenceActor = SequenceActor;
	ActiveEndMode = Actor->EndMode;
	bHeld = false;

	Player->OnFinished.AddDynamic(this, &UStorySequenceSubsystem::HandlePlayerFinished);
	Player->OnStop.AddDynamic(this, &UStorySequenceSubsystem::HandlePlayerStopped);

	DisablePlayerInput();

	HideActorsOf(Actor);

	// Before Play, which can finish and release a zero-length sequence on the spot.
	StartCaption(Actor);

	Actor->NotifySequenceStarted();
	Player->Play();
}

void UStorySequenceSubsystem::HideActorsOf(const AStorySequenceActor* Actor)
{
	HiddenActors.Reset();
	for (AActor* Hidden : Actor->ActorsToHide)
	{
		if (Hidden)
		{
			FHiddenActor& Entry = HiddenActors.AddDefaulted_GetRef();
			Entry.Actor = Hidden;
			Entry.bWasHidden = Hidden->IsHidden();
			Hidden->SetActorHiddenInGame(true);
		}
	}
}

void UStorySequenceSubsystem::StartSlides(AStorySequenceActor* Actor)
{
	if (Actor->Sequence || !Actor->Caption.IsEmpty())
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: Slides are set, so Sequence and Caption are ignored."), *Actor->GetName());
	}

	APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
	UStorySlideWidget* Widget = PC ? CreateWidget<UStorySlideWidget>(PC, UStorySlideWidget::StaticClass()) : nullptr;
	if (!Widget)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: could not create the slide widget (%s); finishing immediately."), *Actor->GetName(), PC ? TEXT("widget creation failed") : TEXT("no player controller"));
		FinishWithoutPlaying(Actor);
		return;
	}

	ActiveActor = Actor;
	SlideWidget = Widget;
	ActiveEndMode = Actor->EndMode;
	bHeld = false;

	DisablePlayerInput();
	HideActorsOf(Actor);

	Widget->OnFinished = [WeakThis = TWeakObjectPtr<UStorySequenceSubsystem>(this), WeakWidget = TWeakObjectPtr<UStorySlideWidget>(Widget)]()
	{
		// The widget calls this from its own tick, so the handling waits for the next tick before anything is removed.
		UStorySequenceSubsystem* Subsystem = WeakThis.Get();
		UWorld* World = Subsystem ? Subsystem->GetWorld() : nullptr;
		if (!World)
		{
			return;
		}
		World->GetTimerManager().SetTimerForNextTick([WeakThis, WeakWidget]()
		{
			if (UStorySequenceSubsystem* Subsystem = WeakThis.Get())
			{
				Subsystem->HandleSlidesFinished(WeakWidget.Get());
			}
		});
	};

	Widget->AddToPlayerScreen(CaptionZOrder);
	PushSkipInput(PC);

	USoundBase* SlideBGM = Actor->BackgroundMusic;
	if (!SlideBGM && (Actor->PlayedFlag == FName("Story_EpiloguePlayed") || Actor->GetName().Contains(TEXT("Epilogue"))))
	{
		SlideBGM = LoadObject<USoundBase>(nullptr, TEXT("/Game/Game/Audio/BGM/BGM_Epilogue.BGM_Epilogue"));
	}

	if (SlideBGM)
	{
		UWorld* World = GetWorld();
		if (UGameInstance* GI = World ? World->GetGameInstance() : nullptr)
		{
			if (UGameSettingsSubsystem* Settings = GI->GetSubsystem<UGameSettingsSubsystem>())
			{
				Settings->PlayBGM(SlideBGM, 1.5f);
			}
		}
	}

	Actor->NotifySequenceStarted();
	Widget->Play(Actor->Slides, Actor->EndMode == EStorySequenceEndMode::HoldLastFrame);
}

void UStorySequenceSubsystem::HandleSlidesFinished(UStorySlideWidget* Finished)
{
	if (!Finished || Finished != SlideWidget)
	{
		return;
	}

	PopSkipInput();

	if (IsWorldTearingDown())
	{
		Abandon();
		return;
	}

	if (ActiveEndMode == EStorySequenceEndMode::ReturnToGameplay)
	{
		CompleteAsReturned();
		return;
	}

	bHeld = true;
	if (AStorySequenceActor* Actor = ActiveActor)
	{
		Actor->NotifySequenceFinished();
	}
	ScheduleTryStartNext();
}

void UStorySequenceSubsystem::HandleSkipPressed()
{
	if (SlideWidget && !SlideWidget->IsFinished())
	{
		SlideWidget->RequestSkipInput();
	}
}

void UStorySequenceSubsystem::PushSkipInput(APlayerController* PC)
{
	PopSkipInput();

	SkipInput = NewObject<UInputComponent>(PC, NAME_None, RF_Transient);
	SkipInput->bBlockInput = false;
	SkipInput->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &UStorySequenceSubsystem::HandleSkipPressed);
	PC->PushInputComponent(SkipInput);
	SkipInputPC = PC;
}

void UStorySequenceSubsystem::PopSkipInput()
{
	if (SkipInput)
	{
		if (APlayerController* PC = SkipInputPC.Get())
		{
			PC->PopInputComponent(SkipInput);
		}
	}
	SkipInput = nullptr;
	SkipInputPC.Reset();
}

void UStorySequenceSubsystem::StartCaption(const AStorySequenceActor* Actor)
{
	ClearCaption();

	UWorld* World = GetWorld();
	if (!World || Actor->Caption.IsEmpty())
	{
		return;
	}

	APlayerController* PC = UGameplayStatics::GetPlayerController(World, 0);
	CaptionWidget = PC ? CreateWidget<UStoryCaptionWidget>(PC, UStoryCaptionWidget::StaticClass()) : nullptr;
	if (!CaptionWidget)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("%s: could not create the caption widget (%s)."), *Actor->GetName(), PC ? TEXT("widget creation failed") : TEXT("no player controller"));
		return;
	}

	CaptionWidget->SetCaption(Actor->Caption);
	CaptionWidget->AddToPlayerScreen(CaptionZOrder);

	FTimerManager& Timers = World->GetTimerManager();
	if (Actor->CaptionStartSeconds > 0.0f)
	{
		Timers.SetTimer(CaptionShowTimer, this, &UStorySequenceSubsystem::ShowCaption, Actor->CaptionStartSeconds, false);
	}
	else
	{
		ShowCaption();
	}

	if (Actor->CaptionEndSeconds > Actor->CaptionStartSeconds)
	{
		Timers.SetTimer(CaptionHideTimer, this, &UStorySequenceSubsystem::HideCaption, Actor->CaptionEndSeconds, false);
	}
}

void UStorySequenceSubsystem::ShowCaption()
{
	if (CaptionWidget)
	{
		CaptionWidget->SetCaptionVisible(true, CaptionFadeSeconds);
	}
}

void UStorySequenceSubsystem::HideCaption()
{
	if (CaptionWidget)
	{
		CaptionWidget->SetCaptionVisible(false, CaptionFadeSeconds);
	}
}

void UStorySequenceSubsystem::ClearCaption()
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CaptionShowTimer);
		World->GetTimerManager().ClearTimer(CaptionHideTimer);
	}

	if (CaptionWidget)
	{
		CaptionWidget->RemoveFromParent();
		CaptionWidget = nullptr;
	}
}

void UStorySequenceSubsystem::DisablePlayerInput()
{
	// The pawn's own input component is disabled so move/look/jump/interact stop; the PlayerController's (pause menu) stays live.
	// A pawn whose input someone else already disabled is left alone, so we never give back what we did not take.
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (PC && Pawn && Pawn->InputEnabled())
	{
		Pawn->DisableInput(PC);
		WeakPC = PC;
		WeakPawn = Pawn;
	}
}

void UStorySequenceSubsystem::HandlePlayerFinished()
{
	if (!ActivePlayer)
	{
		return;
	}

	// The transient sequence actor stops its player during level teardown; that is not a real finish.
	if (IsWorldTearingDown())
	{
		Abandon();
		return;
	}

	if (ActiveEndMode == EStorySequenceEndMode::ReturnToGameplay)
	{
		CompleteAsReturned();
		return;
	}

	bHeld = true;
	if (AStorySequenceActor* Actor = ActiveActor)
	{
		Actor->NotifySequenceFinished();
	}
	// Deferred: a handover would Stop this player from inside its own OnFinished broadcast.
	ScheduleTryStartNext();
}

void UStorySequenceSubsystem::HandlePlayerStopped()
{
	// Release unbinds before stopping the player itself, so reaching here means the stop came from outside.
	if (!ActivePlayer)
	{
		return;
	}

	if (IsWorldTearingDown())
	{
		Abandon();
		return;
	}

	CompleteAsReturned();
}

void UStorySequenceSubsystem::CompleteAsReturned()
{
	AStorySequenceActor* Actor = ActiveActor;
	Release();
	if (Actor)
	{
		Actor->NotifySequenceFinished();
	}
	OnSequenceEnded.Broadcast();
	ScheduleTryStartNext();
}

void UStorySequenceSubsystem::Release()
{
	ULevelSequencePlayer* Player = ActivePlayer;
	ALevelSequenceActor* SequenceActor = ActiveSequenceActor;
	APlayerController* PC = WeakPC.Get();
	APawn* Pawn = WeakPawn.Get();
	TArray<FHiddenActor> Hidden = MoveTemp(HiddenActors);

	UStorySlideWidget* Slides = SlideWidget;

	ActiveActor = nullptr;
	ActivePlayer = nullptr;
	ActiveSequenceActor = nullptr;
	SlideWidget = nullptr;
	bHeld = false;
	HiddenActors.Reset();

	ClearCaption();

	PopSkipInput();
	if (Slides)
	{
		Slides->OnFinished = nullptr;
		Slides->RemoveFromParent();
	}

	if (Player)
	{
		Player->OnFinished.RemoveDynamic(this, &UStorySequenceSubsystem::HandlePlayerFinished);
		Player->OnStop.RemoveDynamic(this, &UStorySequenceSubsystem::HandlePlayerStopped);
		if (Player->IsPlaying() || Player->IsPaused())
		{
			Player->Stop();
		}
	}

	// After the level exit has begun the player keeps no input until the next level.
	if (!bLevelExiting)
	{
		if (PC && Pawn)
		{
			Pawn->EnableInput(PC);
		}
		WeakPC.Reset();
		WeakPawn.Reset();
	}

	for (const FHiddenActor& Entry : Hidden)
	{
		if (AActor* HiddenActor = Entry.Actor.Get())
		{
			HiddenActor->SetActorHiddenInGame(Entry.bWasHidden);
		}
	}

	// Never destroyed inside its own player's broadcast.
	if (SequenceActor)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimerForNextTick([WeakSequenceActor = TWeakObjectPtr<ALevelSequenceActor>(SequenceActor)]()
			{
				if (ALevelSequenceActor* ToDestroy = WeakSequenceActor.Get())
				{
					ToDestroy->Destroy();
				}
			});
		}
	}
}

void UStorySequenceSubsystem::Abandon()
{
	// The world is going away: drop every reference without restoring anything or applying flags.
	if (ActivePlayer)
	{
		ActivePlayer->OnFinished.RemoveDynamic(this, &UStorySequenceSubsystem::HandlePlayerFinished);
		ActivePlayer->OnStop.RemoveDynamic(this, &UStorySequenceSubsystem::HandlePlayerStopped);
	}
	if (SlideWidget)
	{
		SlideWidget->OnFinished = nullptr;
	}
	// The input component belongs to the controller; it is only popped while the controller is still alive.
	PopSkipInput();
	ActiveActor = nullptr;
	ActivePlayer = nullptr;
	ActiveSequenceActor = nullptr;
	SlideWidget = nullptr;
	bHeld = false;
	WeakPC.Reset();
	WeakPawn.Reset();
	HiddenActors.Reset();
	// The engine removes screen widgets with the world, and the caption timers check this pointer.
	CaptionWidget = nullptr;
}

bool UStorySequenceSubsystem::IsWorldTearingDown() const
{
	const UWorld* World = GetWorld();
	return !World || World->bIsTearingDown;
}
