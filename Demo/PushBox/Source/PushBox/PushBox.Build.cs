// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class PushBox : ModuleRules
{
	public PushBox(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateIncludePaths.Add(ModuleDirectory);
		if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("UnrealEd");
		PrivateDependencyModuleNames.AddRange(new string[] { "SlateCore", "Slate", "Json", "AssetRegistry" });
		// Keep raw board JSON outside Content so the editor never imports it as a DataTable.
		RuntimeDependencies.Add("$(ProjectDir)/Design/Boards/*.json", StagedFileType.UFS);
		RuntimeDependencies.Add("$(ProjectDir)/Design/OfficialCampaign.json", StagedFileType.UFS);
		RuntimeDependencies.Add("$(ProjectDir)/Design/Guides.json", StagedFileType.UFS);
		if (Target.Type == TargetType.Game && Target.Configuration == UnrealTargetConfiguration.Development)
		{
			RuntimeDependencies.Add("$(ProjectDir)/Design/Course.json", StagedFileType.NonUFS);
		}

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG" });


		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
