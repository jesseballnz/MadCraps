using UnrealBuildTool;
public class MadCraps : ModuleRules
{
    public MadCraps(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {"Core", "CoreUObject", "Engine", "InputCore", "MadCrapsRules", "ProceduralMeshComponent", "MediaAssets", "MediaUtils", "AudioMixer", "HTTP", "Json", "ImageWrapper", "ImageCore", "RenderCore"});
        RuntimeDependencies.Add("$(ProjectDir)/Content/Golf/*.golf", StagedFileType.UFS);
        RuntimeDependencies.Add("$(ProjectDir)/Content/Golf/*.jpg", StagedFileType.UFS);
        RuntimeDependencies.Add("$(ProjectDir)/Content/Golf/sky.png", StagedFileType.UFS);
    }
}
