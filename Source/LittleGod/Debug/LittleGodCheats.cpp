#include "Suspicion/SuspicionSubsystem.h"
#include "Chapter/ChapterClearWatcher.h"
#include "Story/StoryStateSubsystem.h"
#include "LittleGod.h"
#include "HAL/IConsoleManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"

#if !UE_BUILD_SHIPPING

static FAutoConsoleCommandWithWorldAndArgs GSuspicionPauseCommand(
	TEXT("LG.Suspicion.Pause"),
	TEXT("Pauses suspicion in the current level and resets it to 0, so levels can be tested without being caught. ")
	TEXT("Usage: LG.Suspicion.Pause (pause) or LG.Suspicion.Pause 0 (resume). Cleared when a level loads."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
	{
		USuspicionSubsystem* Suspicion = World ? World->GetSubsystem<USuspicionSubsystem>() : nullptr;
		if (!Suspicion)
		{
			UE_LOG(LogLittleGod, Warning, TEXT("LG.Suspicion.Pause: no SuspicionSubsystem in this world. Run it during PIE."));
			return;
		}

		const bool bPause = Args.Num() == 0 || FCString::Atoi(*Args[0]) != 0;
		if (bPause)
		{
			Suspicion->ResetSuspicion();
		}
		Suspicion->SetSuspicionPaused(bPause);
		UE_LOG(LogLittleGod, Log, TEXT("LG.Suspicion.Pause: suspicion %s."), bPause ? TEXT("paused") : TEXT("resumed"));
	}));

static FAutoConsoleCommandWithWorldAndArgs GChapterClearCommand(
	TEXT("LG.Chapter.Clear"),
	TEXT("Clears the current level's chapter immediately, running the same flow as when its clear condition is met. ")
	TEXT("Usage: LG.Chapter.Clear"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
	{
		AChapterClearWatcher* Watcher = nullptr;
		if (World && World->IsGameWorld())
		{
			TActorIterator<AChapterClearWatcher> It(World);
			Watcher = It ? *It : nullptr;
		}
		if (!Watcher)
		{
			UE_LOG(LogLittleGod, Warning, TEXT("LG.Chapter.Clear: no ChapterClearWatcher in this world. Run it during PIE in a chapter level."));
			return;
		}

		if (Watcher->IsChapterCleared())
		{
			UE_LOG(LogLittleGod, Log, TEXT("LG.Chapter.Clear: %s is already cleared."), *Watcher->GetName());
			return;
		}

		Watcher->ForceClear();
	}));

static FAutoConsoleCommandWithWorldAndArgs GStorySetCommand(
	TEXT("LG.Story.Set"),
	TEXT("Applies a story effect, e.g. to trigger a puzzle's result without playing it. Same syntax as dialogue effects. ")
	TEXT("Usage: LG.Story.Set Sun_KidAHome (set) or LG.Story.Set !Sun_KidAHome (clear); several flags can be given."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Args, UWorld* World)
	{
		const UGameInstance* GameInstance = (World && World->IsGameWorld()) ? World->GetGameInstance() : nullptr;
		UStoryStateSubsystem* Story = GameInstance ? GameInstance->GetSubsystem<UStoryStateSubsystem>() : nullptr;
		if (!Story || Args.Num() == 0)
		{
			UE_LOG(LogLittleGod, Warning, TEXT("LG.Story.Set: run it during PIE with an effect, e.g. LG.Story.Set Sun_KidAHome."));
			return;
		}

		const FString Effect = FString::Join(Args, TEXT(","));
		Story->ApplyEffect(Effect);
		UE_LOG(LogLittleGod, Log, TEXT("LG.Story.Set: applied '%s'."), *Effect);
	}));

#endif
