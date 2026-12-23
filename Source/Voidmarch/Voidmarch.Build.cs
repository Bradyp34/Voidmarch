using UnrealBuildTool;
public class Voidmarch : ModuleRules
{
 public Voidmarch(ReadOnlyTargetRules Target) : base(Target)
 {
    MinSourceFilesForUnityBuildOverride = 1;
    PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
    PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "ProceduralMeshComponent", "NetCore", "SlateCore" });
    PrivateDependencyModuleNames.Add("ApplicationCore");
    if (Target.Configuration != UnrealTargetConfiguration.Shipping)
        PrivateDependencyModuleNames.AddRange(new[] { "RenderCore", "RHI" });
 }
}
