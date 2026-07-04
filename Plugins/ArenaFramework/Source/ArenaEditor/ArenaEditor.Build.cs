// ArenaFramework

using UnrealBuildTool;

public class ArenaEditor : ModuleRules
{
	public ArenaEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"ArenaCore",
			"UnrealEd"
		});
	}
}
