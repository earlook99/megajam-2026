// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "ChapterSettings.generated.h"

/**
 * Project settings for chapter level progression order.
 * Editable in Project Settings -> Game -> Chapter.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Chapter"))
class LITTLEGOD_API UChapterSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Ordered list of playable chapter level names (e.g., Sun -> Snow -> Wind). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Chapter")
	TArray<FName> ChapterLevelNames;

	/** Optional title/menu level name used when returning to the title screen. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Chapter")
	FName TitleLevelName = NAME_None;

	/** Story level visited before the first chapter, between chapters and after the last one. None = go straight to the chapters. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Chapter")
	FName StoryLevelName = NAME_None;
};

