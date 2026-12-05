// Fill out your copyright notice in the Description page of Project Settings.

using UnrealBuildTool;

public class OSSWASM_Sample : ModuleRules
{
	public OSSWASM_Sample(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore" });

		// Key-number test harness (WasmOssSampleHarness): talks to the OSS WASM plugin and listens for keys through Slate.
		PrivateDependencyModuleNames.AddRange(new string[] { "OnlineSubsystemWASM", "Slate", "SlateCore", "ApplicationCore" });

		PrivateDependencyModuleNames.AddRange(new string[] {  });

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
