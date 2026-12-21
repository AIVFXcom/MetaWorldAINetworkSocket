using UnrealBuildTool;
public class DecisionLab : ModuleRules
{
    public DecisionLab(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "AIModule", "GameplayTasks", "MetaWorldAINetworkSocket" });
    }
}
