using UnrealBuildTool;

public class NetFramework : ModuleRules
{
    public NetFramework(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(
            new string[]
            {
                "Core",
                "CommonUI",
                "GameplayTags",
                "NetSession",
            }
        );

        PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                "CoreUObject",
                "Engine",
                "UMG",
                "CommonInput",
                "Slate",
                "SlateCore",
                "DeveloperSettings"
            }
        );
    }
}