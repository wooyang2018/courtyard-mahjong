using UnrealBuildTool;
public class QuanDaJiaoTiEditorTarget : TargetRules
{
    public QuanDaJiaoTiEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.Add("QuanDaJiaoTi");
    }
}
