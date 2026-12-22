using UnrealBuildTool;
using System.Collections.Generic;

public class BlackHoleTarget : TargetRules
{
	public BlackHoleTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V5;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
		ExtraModuleNames.AddRange(new string[] { "BlackHole", "BlackHoleRender" });
	}
}
