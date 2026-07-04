// ArenaGame

using UnrealBuildTool;

public class ArenaGameTarget : TargetRules
{
	public ArenaGameTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;

		ExtraModuleNames.Add("ArenaGame");
	}
}
