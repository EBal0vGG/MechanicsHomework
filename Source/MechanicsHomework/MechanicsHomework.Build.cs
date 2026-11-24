using UnrealBuildTool;

public class MechanicsHomework : ModuleRules
{
    public MechanicsHomework(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "AIModule"
        });
        PrivateDependencyModuleNames.AddRange(new[] { "NavigationSystem", "PCG" });
    }
}
