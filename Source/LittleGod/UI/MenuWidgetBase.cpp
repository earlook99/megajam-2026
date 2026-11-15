// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/MenuWidgetBase.h"
#include "UI/SettingsMenuWidget.h"
#include "UI/UISettings.h"
#include "UI/LittleGodUIStyle.h"
#include "Components/Button.h"
#include "Chapter/ChapterSubsystem.h"
#include "Checkpoint/CheckpointSubsystem.h"
#include "Story/StoryStateSubsystem.h"
#include "LittleGod.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/GameInstance.h"

#if WITH_EDITOR
#include "WidgetBlueprint.h"
#endif

namespace
{
	const TCHAR* DefaultSettingsWidgetPath = TEXT("/Game/Game/UI/WBP_SettingsMenu.WBP_SettingsMenu_C");
}

void UMenuWidgetBase::NativeDestruct()
{
	CloseSettingsOverlay();
	Super::NativeDestruct();
}

void UMenuWidgetBase::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	for (UButton* Button : HoverMarkedButtons)
	{
		LittleGodUI::SetHoverMarkerVisible(Button, Button && Button->IsHovered());
	}
}

void UMenuWidgetBase::StyleMenuButtons(TConstArrayView<UButton*> Buttons)
{
	for (UButton* Button : Buttons)
	{
		LittleGodUI::StyleMenuButton(Button);
	}
}

void UMenuWidgetBase::AddMenuHoverMarkers(TConstArrayView<UButton*> Buttons, float MinContentWidth)
{
	for (UButton* Button : Buttons)
	{
		if (Button)
		{
			LittleGodUI::AddHoverMarker(Button, MinContentWidth);
			HoverMarkedButtons.AddUnique(Button);
		}
	}
}

void UMenuWidgetBase::OpenSettingsOverlay()
{
	if (ActiveSettingsWidget && ActiveSettingsWidget->IsInViewport())
	{
		return;
	}

	TSubclassOf<UUserWidget> SettingsClass = ResolveSettingsWidgetClass();
	if (!SettingsClass)
	{
		UE_LOG(LogLittleGod, Warning, TEXT("OpenSettingsOverlay failed: Settings widget class could not be resolved."));
		return;
	}

	APlayerController* OwningPlayer = GetOwningPlayer();
	UUserWidget* CreatedWidget = OwningPlayer
		? CreateWidget<UUserWidget>(OwningPlayer, SettingsClass)
		: CreateWidget<UUserWidget>(GetWorld(), SettingsClass);

	if (!CreatedWidget)
	{
		UE_LOG(LogLittleGod, Error, TEXT("OpenSettingsOverlay failed: CreateWidget returned null."));
		return;
	}

	ActiveSettingsWidget = CreatedWidget;
	if (USettingsMenuWidget* SettingsMenu = Cast<USettingsMenuWidget>(CreatedWidget))
	{
		SettingsMenu->OnSettingsClosed.AddUniqueDynamic(this, &UMenuWidgetBase::HandleSettingsClosed);
	}

	SetVisibility(ESlateVisibility::Collapsed);
	ActiveSettingsWidget->AddToViewport(10);
}

void UMenuWidgetBase::CloseSettingsOverlay()
{
	if (ActiveSettingsWidget)
	{
		if (USettingsMenuWidget* SettingsMenu = Cast<USettingsMenuWidget>(ActiveSettingsWidget))
		{
			SettingsMenu->OnSettingsClosed.RemoveDynamic(this, &UMenuWidgetBase::HandleSettingsClosed);
		}
		ActiveSettingsWidget->RemoveFromParent();
		ActiveSettingsWidget = nullptr;
	}
}

void UMenuWidgetBase::HandleSettingsClosed()
{
	if (USettingsMenuWidget* SettingsMenu = Cast<USettingsMenuWidget>(ActiveSettingsWidget))
	{
		SettingsMenu->OnSettingsClosed.RemoveDynamic(this, &UMenuWidgetBase::HandleSettingsClosed);
	}
	ActiveSettingsWidget = nullptr;
	SetVisibility(ESlateVisibility::Visible);
}

TSubclassOf<UUserWidget> UMenuWidgetBase::ResolveSettingsWidgetClass() const
{
	if (SettingsWidgetClassOverride)
	{
		return SettingsWidgetClassOverride;
	}

	if (const UUISettings* UISettings = GetDefault<UUISettings>())
	{
		if (UClass* ConfiguredClass = UISettings->SettingsMenuWidgetClass.LoadSynchronous())
		{
			return ConfiguredClass;
		}
	}

	return LoadClass<UUserWidget>(nullptr, DefaultSettingsWidgetPath);
}

bool UMenuWidgetBase::TransitionToFirstChapter()
{
	UGameInstance* GameInstance = GetGameInstance();
	if (UStoryStateSubsystem* StoryState = GameInstance ? GameInstance->GetSubsystem<UStoryStateSubsystem>() : nullptr)
	{
		StoryState->ResetAllFlags();
	}

	if (UCheckpointSubsystem* CheckpointSubsystem = GameInstance ? GameInstance->GetSubsystem<UCheckpointSubsystem>() : nullptr)
	{
		CheckpointSubsystem->ClearAllCheckpoints(true);
	}

	UChapterSubsystem* ChapterSubsystem = GameInstance ? GameInstance->GetSubsystem<UChapterSubsystem>() : nullptr;
	if (!ChapterSubsystem)
	{
		UE_LOG(LogLittleGod, Error, TEXT("TransitionToFirstChapter failed: UChapterSubsystem is unavailable."));
		return false;
	}

	if (ChapterSubsystem->StartNewGame())
	{
		return true;
	}

	const UUISettings* UISettings = GetDefault<UUISettings>();
	const FName FallbackLevel = (UISettings && !UISettings->FallbackFirstChapterLevelName.IsNone())
		? UISettings->FallbackFirstChapterLevelName
		: FName(TEXT("L_SunTest"));

	return ChapterSubsystem->TransitionToLevel(FallbackLevel, true);
}

bool UMenuWidgetBase::TransitionToTitleLevel()
{
	UGameInstance* GameInstance = GetGameInstance();
	UChapterSubsystem* ChapterSubsystem = GameInstance ? GameInstance->GetSubsystem<UChapterSubsystem>() : nullptr;
	if (!ChapterSubsystem)
	{
		UE_LOG(LogLittleGod, Error, TEXT("TransitionToTitleLevel failed: UChapterSubsystem is unavailable."));
		return false;
	}

	if (ChapterSubsystem->TransitionToTitle(false))
	{
		return true;
	}

	const UUISettings* UISettings = GetDefault<UUISettings>();
	const FName FallbackLevel = (UISettings && !UISettings->FallbackTitleLevelName.IsNone())
		? UISettings->FallbackTitleLevelName
		: FName(TEXT("L_MainMenu"));

	return ChapterSubsystem->TransitionToLevel(FallbackLevel, false);
}

#if WITH_EDITOR
UWidgetTree* UMenuWidgetBase::GetWidgetTreeForBlueprint(UObject* WidgetBlueprintObject)
{
	UWidgetBlueprint* WidgetBP = Cast<UWidgetBlueprint>(WidgetBlueprintObject);
	return WidgetBP ? WidgetBP->WidgetTree.Get() : nullptr;
}

bool UMenuWidgetBase::SetWidgetTreeRootForBlueprint(UObject* WidgetBlueprintObject, UWidget* RootWidget)
{
	UWidgetBlueprint* WidgetBP = Cast<UWidgetBlueprint>(WidgetBlueprintObject);
	if (!WidgetBP || !WidgetBP->WidgetTree)
	{
		return false;
	}

	WidgetBP->WidgetTree->RootWidget = RootWidget;
	return true;
}
#endif

