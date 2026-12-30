// SPDX-License-Identifier: MPL-2.0
using UnrealBuildTool;
public class OriginTarget : TargetRules
{
    public OriginTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        ExtraModuleNames.Add("Origin");
    }
}
