using UnrealBuildTool;
public class MadCrapsTarget : TargetRules
{
    public MadCrapsTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        ExtraModuleNames.Add("MadCraps");
    }
}
