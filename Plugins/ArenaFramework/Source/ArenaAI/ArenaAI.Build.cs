// ArenaFramework

using UnrealBuildTool;

public class ArenaAI : ModuleRules
{
	public ArenaAI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"ArenaCore",
			"ArenaGameplay",
			"AIModule",
			"NavigationSystem",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks"
		});
	}
}
