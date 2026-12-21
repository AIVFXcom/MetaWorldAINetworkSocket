using UnrealBuildTool;
public class DecisionLabEditorTarget : TargetRules
{
    public DecisionLabEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("DecisionLab");
    }
}
