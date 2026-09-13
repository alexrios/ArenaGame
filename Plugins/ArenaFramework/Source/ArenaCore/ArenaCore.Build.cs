// ArenaFramework

using UnrealBuildTool;

public class ArenaCore : ModuleRules
{
	public ArenaCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"EnhancedInput",
			"DeveloperSettings",
			"NetCore"
		});
		PrivateDependencyModuleNames.Add("RenderCore");
	}
}
