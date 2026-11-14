// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UISettings.generated.h"

class UUserWidget;
class USoundMix;
class USoundClass;

/**
 * Project settings for core UI widgets and audio volume control assets.
 * Editable in Project Settings -> Game -> LittleGod UI.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "LittleGod UI"))
class LITTLEGOD_API UUISettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Widget Blueprint class used for the Main Menu screen. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Widgets")
	TSoftClassPtr<UUserWidget> MainMenuWidgetClass;

	/** Widget Blueprint class used for the Pause Menu screen. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Widgets")
	TSoftClassPtr<UUserWidget> PauseMenuWidgetClass;

	/** Widget Blueprint class used for the Settings screen. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Widgets")
	TSoftClassPtr<UUserWidget> SettingsMenuWidgetClass;

	/** Master SoundMix pushed to apply BGM and SFX volume overrides. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Audio")
	TSoftObjectPtr<USoundMix> MasterSoundMix;

	/** SoundClass used for background music volume adjustments. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Audio")
	TSoftObjectPtr<USoundClass> BGMSoundClass;

	/** SoundClass used for sound effects volume adjustments. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Audio")
	TSoftObjectPtr<USoundClass> SFXSoundClass;

	/** SoundMix pushed during active dialogues to duck BGM/SFX and apply low-pass filtering. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Audio")
	TSoftObjectPtr<USoundMix> DialogueSoundMix;

	/** Default interaction SFX played when an interactable does not specify a custom sound. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Audio")
	TSoftObjectPtr<USoundBase> DefaultInteractSound;

	/** UI button click SFX. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Audio")
	TSoftObjectPtr<USoundBase> UIButtonClickSound;

	/** UI button hover / focus SFX. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Audio")
	TSoftObjectPtr<USoundBase> UIButtonHoverSound;

	/** UI cancel / back SFX. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Audio")
	TSoftObjectPtr<USoundBase> UIButtonCancelSound;

	/** Instruction / tutorial popup prompt SFX. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Audio")
	TSoftObjectPtr<USoundBase> UIPopupSound;

	/** UI window / popup / dialogue dismiss and close SFX. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Audio")
	TSoftObjectPtr<USoundBase> UIWindowCloseSound;

	/** Dialogue typewriter character print SFX. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Audio")
	TSoftObjectPtr<USoundBase> UIDialogueTickSound;

	/** Dialogue advance to next sentence SFX. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Audio")
	TSoftObjectPtr<USoundBase> UIDialogueNextSound;

	/** Suspicion rising warning SFX (one-shot fallback). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Audio")
	TSoftObjectPtr<USoundBase> UISuspicionWarnSound;

	/** Suspicion continuous tension ambient / drone loop SFX played while being detected. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Audio")
	TSoftObjectPtr<USoundBase> UISuspicionLoopSound;

	/** Suspicion full / wake-up failure SFX. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Audio")
	TSoftObjectPtr<USoundBase> UISuspicionBustSound;

	/** Puzzle / objective completion notification SFX. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Audio")
	TSoftObjectPtr<USoundBase> UIObjectiveCompleteSound;

	/** Fallback level name when starting the game if UChapterSettings::ChapterLevelNames is empty. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Navigation")
	FName FallbackFirstChapterLevelName = TEXT("L_SunTest");

	/** Fallback level name when returning to title if UChapterSettings::TitleLevelName is None. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "UI|Navigation")
	FName FallbackTitleLevelName = TEXT("L_MainMenu");
};

