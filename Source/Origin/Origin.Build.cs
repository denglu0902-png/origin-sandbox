// SPDX-License-Identifier: MPL-2.0
using UnrealBuildTool;
public class Origin : ModuleRules
{
    public Origin(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {"Core","CoreUObject","Engine","InputCore","ProceduralMeshComponent","EnhancedInput","Json","SlateCore","GeometryCore","RHI"});
    }
}
