// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class MyProject : ModuleRules
{
	public MyProject(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"SlateCore",
			"DeveloperSettings",
			"Niagara",
			"ProceduralMeshComponent"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "ApplicationCore" });

		// jen editor: Tools pro stavbu Blueprint grafů z kódu (commandlet LunarBuildBP)
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "BlueprintGraph", "Kismet", "AssetRegistry", "UMGEditor" });
		}

		// ikony HUD (UI/Icons/*.png, načítá je ALunarHUD za běhu) se musí přibalit k zabalené hře
		RuntimeDependencies.Add("$(ProjectDir)/UI/Icons/*.png", StagedFileType.NonUFS);
		RuntimeDependencies.Add("$(ProjectDir)/UI/Fonts/*.ttf", StagedFileType.NonUFS);   // písmo VT323 (ALunarHUD::TermFont)
		RuntimeDependencies.Add("$(ProjectDir)/UI/*.txt", StagedFileType.NonUFS);         // jména týmu do titulků

		PublicIncludePaths.AddRange(new string[] {
			"MyProject",
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}

