// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class LittleGod : ModuleRules
{
	public LittleGod(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"SlateCore",
			"DeveloperSettings",
			"NavigationSystem",
			"LevelSequence",
			"MovieScene",
			"PhysicsCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "Niagara" });

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "UMGEditor" });

			// Snow cap baking (ASnowCapBuilder), editor only.
			PrivateDependencyModuleNames.AddRange(new string[] {
				"GeometryCore",
				"GeometryFramework",
				"GeometryScriptingCore",
				"GeometryScriptingEditor"
			});
		}

		PublicIncludePaths.AddRange(new string[] {
			"LittleGod",
			"LittleGod/Audio",
			"LittleGod/Checkpoint",
			"LittleGod/Story",
			"LittleGod/Routine",
			"LittleGod/Suspicion",
			"LittleGod/Wind",
			"LittleGod/UI",
			"LittleGod/Variant_Platforming",
			"LittleGod/Variant_Platforming/Animation",
			"LittleGod/Variant_Combat",
			"LittleGod/Variant_Combat/AI",
			"LittleGod/Variant_Combat/Animation",
			"LittleGod/Variant_Combat/Gameplay",
			"LittleGod/Variant_Combat/Interfaces",
			"LittleGod/Variant_Combat/UI",
			"LittleGod/Variant_SideScrolling",
			"LittleGod/Variant_SideScrolling/AI",
			"LittleGod/Variant_SideScrolling/Gameplay",
			"LittleGod/Variant_SideScrolling/Interfaces",
			"LittleGod/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
