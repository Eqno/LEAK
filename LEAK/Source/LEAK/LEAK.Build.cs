// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class LEAK : ModuleRules
{
	public LEAK(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "MassCore", "MassEntity", "UMG" });

		PrivateDependencyModuleNames.AddRange(new string[] { "SlateCore", "EngineSettings", "Paper2D", "ProceduralMeshComponent", "SpinePlugin" });

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
