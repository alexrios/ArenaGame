// ArenaGame

using UnrealBuildTool;

public class ArenaGameEditorTarget : TargetRules
{
	public ArenaGameEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;

		ExtraModuleNames.Add("ArenaGame");
	}
}
