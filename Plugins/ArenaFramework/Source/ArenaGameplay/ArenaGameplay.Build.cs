// ArenaFramework

using UnrealBuildTool;

public class ArenaGameplay : ModuleRules
{
	public ArenaGameplay(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"ArenaCore",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"EnhancedInput",
			"InputCore",
			"NavigationSystem",
			"NetCore"
		});
	}
}
