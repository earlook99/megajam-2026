// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/UISettings.h"
#include "Engine/Font.h"

const UFont* UUISettings::ResolveUIFont(bool bSemiBold)
{
	if (!bTriedLoadingUIFont)
	{
		bTriedLoadingUIFont = true;
		LoadedUIFont = UIFont.LoadSynchronous();
		// The settings CDO is in the disregard-for-GC pool in packaged builds, so anything it references must be rooted.
		if (LoadedUIFont)
		{
			LoadedUIFont->AddToRoot();
		}
	}
	if (bSemiBold)
	{
		if (!bTriedLoadingUIFontSemiBold)
		{
			bTriedLoadingUIFontSemiBold = true;
			LoadedUIFontSemiBold = UIFontSemiBold.LoadSynchronous();
			if (LoadedUIFontSemiBold)
			{
				LoadedUIFontSemiBold->AddToRoot();
			}
		}
		if (LoadedUIFontSemiBold)
		{
			return LoadedUIFontSemiBold;
		}
	}
	return LoadedUIFont;
}
