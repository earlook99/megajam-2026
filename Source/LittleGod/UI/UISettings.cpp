// Copyright Epic Games, Inc. All Rights Reserved.

#include "UI/UISettings.h"
#include "Engine/Font.h"

const UFont* UUISettings::ResolveUIFont(bool bSemiBold)
{
	if (!bTriedLoadingUIFont)
	{
		bTriedLoadingUIFont = true;
		LoadedUIFont = UIFont.LoadSynchronous();
	}
	if (bSemiBold)
	{
		if (!bTriedLoadingUIFontSemiBold)
		{
			bTriedLoadingUIFontSemiBold = true;
			LoadedUIFontSemiBold = UIFontSemiBold.LoadSynchronous();
		}
		if (LoadedUIFontSemiBold)
		{
			return LoadedUIFontSemiBold;
		}
	}
	return LoadedUIFont;
}
