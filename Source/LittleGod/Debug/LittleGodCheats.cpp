#include "Suspicion/SuspicionSubsystem.h"
#include "Chapter/ChapterClearWatcher.h"
#include "LittleGod.h"
#include "HAL/IConsoleManager.h"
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

#endif
