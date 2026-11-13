#include "Suspicion/SuspicionSubsystem.h"
#include "LittleGod.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"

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

#endif
