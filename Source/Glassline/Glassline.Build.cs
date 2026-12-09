// Copyright Glassline. All Rights Reserved.

using UnrealBuildTool;

public class Glassline : ModuleRules
{
	public Glassline(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"NavigationSystem",
			"GameplayTags",
			"UMG",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"ImageCore",
			"Json",
			"JsonUtilities",
			"ProceduralMeshComponent",
			"RenderCore",
			"RHI"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore"
		});

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[]
			{
				"UnrealEd",
				"AssetTools",
				"AssetRegistry",
				"MaterialEditor"
			});
		}
	}
}
