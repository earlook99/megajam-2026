// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Components/SlateWrapperTypes.h"
#include "LittleGodPlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;

/**
 *  Basic PlayerController class for a third person game
 *  Manages input mappings
 */
UCLASS(abstract)
class ALittleGodPlayerController : public APlayerController
{
	GENERATED_BODY()
	
protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category ="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** Suspicion bar HUD widget class */
	UPROPERTY(EditAnywhere, Category="UI|Suspicion")
	TSubclassOf<UUserWidget> SuspicionBarWidgetClass;

	/** Pointer to the suspicion bar HUD widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> SuspicionBarWidget;

	/** Main menu widget class used on the title level */
	UPROPERTY(EditAnywhere, Category="UI|Menu")
	TSubclassOf<UUserWidget> MainMenuWidgetClass;

	/** Pointer to the spawned main menu widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MainMenuWidget;

	/** Pause menu widget class toggled during gameplay */
	UPROPERTY(EditAnywhere, Category="UI|Menu")
	TSubclassOf<UUserWidget> PauseMenuWidgetClass;

	/** Pointer to the active pause menu widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> PauseMenuWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

public:
	/** Toggles the in-game pause menu on or off */
	UFUNCTION(BlueprintCallable, Category = "UI|Menu")
	void TogglePauseMenu();

	/** Opens the pause menu and pauses gameplay */
	UFUNCTION(BlueprintCallable, Category = "UI|Menu")
	void OpenPauseMenu();

	/** Closes the pause menu and resumes gameplay */
	UFUNCTION(BlueprintCallable, Category = "UI|Menu")
	void ClosePauseMenu();

protected:
	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

	/** Hides the gameplay HUD while a story sequence plays */
	virtual void PlayerTick(float DeltaTime) override;

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;

	/** Returns true if the current world matches the configured title level */
	bool IsTitleLevel() const;

private:
	UFUNCTION()
	void HandlePauseResumeRequested();

	/** Collapses the suspicion bar and objective panel while a story sequence plays, and restores them after. */
	void UpdateStoryHUDVisibility();
	void HideForStory(UUserWidget* Widget);

	/** HUD widgets collapsed for the current story sequence, with the visibility to restore. */
	TMap<TWeakObjectPtr<UUserWidget>, ESlateVisibility> StoryHiddenWidgets;

	TSubclassOf<UUserWidget> ResolveMenuWidgetClass(
		TSubclassOf<UUserWidget> OverrideClass,
		const TSoftClassPtr<UUserWidget>& SettingsClass,
		const TCHAR* DefaultPath
	) const;
};
