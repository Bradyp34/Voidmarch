using UnrealBuildTool;
public class VoidmarchTarget : TargetRules
{
 public VoidmarchTarget(TargetInfo Target) : base(Target)
 {
    Type = TargetType.Game;
    DefaultBuildSettings = BuildSettingsVersion.V6;
    IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
    ExtraModuleNames.Add("Voidmarch");
 }
}
