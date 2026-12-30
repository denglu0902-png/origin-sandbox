// SPDX-License-Identifier: MPL-2.0
using UnrealBuildTool;
public class OriginEditorTarget : TargetRules
{
    public OriginEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        ExtraModuleNames.Add("Origin");
    }
}
