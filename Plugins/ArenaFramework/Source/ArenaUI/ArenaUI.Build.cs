// ArenaFramework

using UnrealBuildTool;

public class ArenaUI : ModuleRules
{
	public ArenaUI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"ArenaCore",
			"ArenaGameplay",
			"EnhancedInput",
			"InputCore",
			"UMG",
			"Slate",
			"SlateCore",
			"CommonUI",
			"CommonInput",
			"GameplayTags"
		});
	}
}
