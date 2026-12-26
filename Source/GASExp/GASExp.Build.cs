// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class GASExp : ModuleRules
{
	public GASExp(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"NavigationSystem",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"Niagara",
			"UMG",
			"Slate",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"NetFramework",
			"NetCombat",
			"NetSession",
			"CommonUI"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"GASExp",
			"GASExp/Variant_Strategy",
			"GASExp/Variant_Strategy/UI",
			"GASExp/Variant_TwinStick",
			"GASExp/Variant_TwinStick/AI",
			"GASExp/Variant_TwinStick/Gameplay",
			"GASExp/Variant_TwinStick/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
