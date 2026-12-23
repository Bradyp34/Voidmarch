using UnrealBuildTool;
public class Voidmarch : ModuleRules
{
 public Voidmarch(ReadOnlyTargetRules Target) : base(Target)
 {
    MinSourceFilesForUnityBuildOverride = 1;
    PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
    PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "ProceduralMeshComponent", "NetCore", "SlateCore" });
    PrivateDependencyModuleNames.AddRange(new[] { "ApplicationCore", "Sockets" });
    if (Target.Platform == UnrealTargetPlatform.Win64)
        PublicSystemLibraries.AddRange(new[] { "bcrypt.lib", "iphlpapi.lib" });
    if (Target.Configuration != UnrealTargetConfiguration.Shipping)
        PrivateDependencyModuleNames.AddRange(new[] { "RenderCore", "RHI" });
 }
}
