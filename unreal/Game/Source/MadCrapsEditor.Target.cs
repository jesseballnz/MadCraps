using UnrealBuildTool;
public class MadCrapsEditorTarget : TargetRules
{
    public MadCrapsEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        ExtraModuleNames.Add("MadCraps");
    }
}
