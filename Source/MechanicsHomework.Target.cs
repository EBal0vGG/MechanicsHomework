using UnrealBuildTool;
using System.Collections.Generic;

public class MechanicsHomeworkTarget : TargetRules
{
    public MechanicsHomeworkTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("MechanicsHomework");
    }
}
