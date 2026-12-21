using UnrealBuildTool;
public class VoidmarchEditorTarget : TargetRules
{
 public VoidmarchEditorTarget(TargetInfo Target) : base(Target)
 {
    Type = TargetType.Editor;
    DefaultBuildSettings = BuildSettingsVersion.V6;
    IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
    ExtraModuleNames.Add("Voidmarch");
 }
}
