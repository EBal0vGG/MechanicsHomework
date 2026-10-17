using UnrealBuildTool;
using System.Collections.Generic;

public class MechanicsHomeworkEditorTarget : TargetRules
{
    public MechanicsHomeworkEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("MechanicsHomework");
    }
}
