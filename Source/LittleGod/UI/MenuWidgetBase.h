// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MenuWidgetBase.generated.h"

class USettingsMenuWidget;
class UWidget;
class UWidgetTree;

/**
 * Shared base class for full-screen menus (Main Menu, Pause Menu).
 * Handles opening the Settings overlay and safe chapter/title level transitions.
 */
UCLASS(Abstract)
class LITTLEGOD_API UMenuWidgetBase : public UUserWidget
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	/** Editor-only helper to access a WidgetBlueprint's WidgetTree from Python/Editor scripts. */
	UFUNCTION(BlueprintCallable, Category = "UI|Editor")
	static UWidgetTree* GetWidgetTreeForBlueprint(UObject* WidgetBlueprintObject);

	/** Editor-only helper to set the RootWidget on a WidgetBlueprint's WidgetTree. */
	UFUNCTION(BlueprintCallable, Category = "UI|Editor")
	static bool SetWidgetTreeRootForBlueprint(UObject* WidgetBlueprintObject, UWidget* RootWidget);
#endif

protected:
	/** Optional override for the Settings widget class. Falls back to UUISettings or default asset path. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI|Menu")
	TSubclassOf<UUserWidget> SettingsWidgetClassOverride;

	virtual void NativeDestruct() override;

	/** Opens the Settings screen, hiding this menu until Settings is closed. */
	void OpenSettingsOverlay();

	/** Closes any active Settings overlay created by this menu. */
	void CloseSettingsOverlay();

	/** Starts the first configured chapter (or fallback level L_SunTest). */
	bool TransitionToFirstChapter();

	/** Returns to the configured title level (or fallback level L_MainMenu). */
	bool TransitionToTitleLevel();

private:
	UFUNCTION()
	void HandleSettingsClosed();

	TSubclassOf<UUserWidget> ResolveSettingsWidgetClass() const;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> ActiveSettingsWidget;
};

