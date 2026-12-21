// Copyright 2026 AIVFX INC. All rights reserved.
using UnrealBuildTool;

public class MetaWorldAINetworkSocket : ModuleRules
{
    public MetaWorldAINetworkSocket(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "AIModule", "GameplayTasks" });
        PrivateDependencyModuleNames.AddRange(new[] { "Json", "Sockets", "WebSockets" });
    }
}
