// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Framework/SlateDelegates.h"

class SButton;
class STextBlock;
class SWidget;
class UButton;
class UProgressBar;
class USlider;
class UTextBlock;
class UUserWidget;
class UWidget;

/**
 * Shared look for every game UI (paper card + ink line, Fredoka).
 * Values live in the .cpp so Live Coding can tweak them; brushes are rebuilt on each call
 * so a Live Coding patch shows up on the next widget that asks for them.
 */
namespace LittleGodUI
{
	enum class ETextSize : uint8
	{
		Label,   // 12 pt: objective header, suspicion label
		Body,    // 16 pt: popup text, interact prompt, objective goal
		Large,   // 20 pt: buttons, settings rows, dialogue
		Head,    // 27 pt: popup titles, failure notice, story caption
		Title,   // 40 pt: PAUSED, SETTINGS
		Display  // 72 pt: main title, Chapter Clear
	};

	enum class EWeight : uint8
	{
		Regular,
		SemiBold
	};

	// Palette
	LITTLEGOD_API FLinearColor Paper();
	LITTLEGOD_API FLinearColor Line();
	LITTLEGOD_API FLinearColor Ink();
	LITTLEGOD_API FLinearColor InkSoft();
	LITTLEGOD_API FLinearColor Coral();
	LITTLEGOD_API FLinearColor Gold();
	LITTLEGOD_API FLinearColor Hover();
	LITTLEGOD_API FLinearColor Teal();
	LITTLEGOD_API FLinearColor Clue();
	LITTLEGOD_API FLinearColor ClueLine();
	LITTLEGOD_API FLinearColor ButtonFill();
	LITTLEGOD_API FLinearColor Dim();
	LITTLEGOD_API FLinearColor TitleFill();
	LITTLEGOD_API FLinearColor Fail();
	LITTLEGOD_API FLinearColor Caption();
	LITTLEGOD_API FLinearColor CaptionOutline();

	/** Suspicion fill: teal when calm, coral when full. */
	LITTLEGOD_API FLinearColor SuspicionFill(float Percent);

	// Fonts (Fredoka from UUISettings::UIFont, engine Roboto if the asset is missing)
	LITTLEGOD_API float SizeOf(ETextSize Size);
	LITTLEGOD_API FSlateFontInfo Font(ETextSize Size, EWeight Weight = EWeight::Regular);
	/** Font with an outline, for text drawn straight over the scene. */
	LITTLEGOD_API FSlateFontInfo OutlinedFont(ETextSize Size, EWeight Weight, const FLinearColor& OutlineColor, int32 OutlineSize);

	// Brushes (pointers stay valid for the whole run)
	LITTLEGOD_API const FSlateBrush* PanelBrush();      // paper card, 18 radius, ink line
	LITTLEGOD_API const FSlateBrush* PillBrush();       // paper pill, ink line
	LITTLEGOD_API const FSlateBrush* HoverPillBrush();  // pale gold pill, ink line
	LITTLEGOD_API const FSlateBrush* TagBrush();        // gold pill (speaker name)
	LITTLEGOD_API const FSlateBrush* DimBrush();        // full-screen dim behind modal cards
	LITTLEGOD_API const FSlateBrush* MarkerBrush();     // 10x10 coral dot for hover
	LITTLEGOD_API const FSlateBrush* PipBrush(bool bFilled);
	LITTLEGOD_API const FSlateBrush* ImageFrameBrush(); // outline around popup illustrations
	LITTLEGOD_API FSlateBrush BubbleBrush(const FLinearColor& Fill, bool bClue);

	// Widget styles
	/** Pill button; keeps sounds and other settings from the given base style. */
	LITTLEGOD_API FButtonStyle ButtonStyle(const FButtonStyle& Base);
	/** Dialogue choice row: no fill until hovered. */
	LITTLEGOD_API FButtonStyle ChoiceStyle(const FButtonStyle& Base);
	LITTLEGOD_API FSliderStyle SliderStyle(const FSliderStyle& Base);
	LITTLEGOD_API FProgressBarStyle ProgressBarStyle(const FProgressBarStyle& Base);

	// Slate helpers
	/** Pill button for Slate-built widgets: Large label, coral dot while hovered, never wraps. */
	LITTLEGOD_API TSharedRef<SWidget> MakeButton(const FText& Label, FOnClicked OnClicked, float MinWidth, TSharedPtr<STextBlock>* OutLabel = nullptr);

	// UMG helpers
	LITTLEGOD_API void StyleText(UTextBlock* Text, ETextSize Size, EWeight Weight, const FLinearColor& Color);
	/** Pill button with a Large label; the label is the button's first TextBlock. */
	LITTLEGOD_API void StyleMenuButton(UButton* Button);
	/**
	 * Wraps the button's label in an overlay with a coral dot on the left, hidden until hovered.
	 * MinContentWidth keeps short labels from making narrow buttons.
	 * Runtime only (changes the widget tree); safe to call again on the same button.
	 */
	LITTLEGOD_API void AddHoverMarker(UButton* Button, float MinContentWidth = 0.0f);
	/** Shows or hides the hover dot added by AddHoverMarker. */
	LITTLEGOD_API void SetHoverMarkerVisible(UButton* Button, bool bVisible);

	/**
	 * Pause / Settings screens: dims DimBackground, puts the named Border on a paper card that sizes to
	 * its content, and sets the named title text.
	 */
	LITTLEGOD_API void StyleMenuScreen(UUserWidget* MenuWidget, const TCHAR* PanelName, const TCHAR* TitleName);

	/** Interact prompt (WBP_InteractPrompt): paper pill, coral key, soft ink text; pale gold while focused. */
	LITTLEGOD_API void StyleInteractPrompt(UUserWidget* PromptWidget, bool bFocused);
	/** Chapter clear title (WBP_ChapterClear). */
	LITTLEGOD_API void StyleChapterClear(UUserWidget* ClearWidget);
	/** Dialogue box (WBP_Dialogue): panel, speaker tag, line text. */
	LITTLEGOD_API void StyleDialogue(UUserWidget* DialogueWidget);
	/** Hides the speaker tag for lines without a speaker (narration). */
	LITTLEGOD_API void SetDialogueSpeakerVisible(UUserWidget* DialogueWidget, bool bHasSpeaker);
}
