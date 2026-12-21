using UnrealBuildTool;

public class PortraitStudioEditor : ModuleRules
{
	public PortraitStudioEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"DeveloperSettings"
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"Slate",
				"SlateCore",
				"InputCore",
				"UnrealEd",
				"ToolMenus",
				"PropertyEditor",
				"AssetRegistry",
				"RenderCore",
				"RHI",
				// Project module that owns UPawnData (the character description asset)
				"NetFramework", "WorkspaceMenuStructure"
			}
		);
	}
}
