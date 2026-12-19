using UnrealBuildTool;
using System.Collections.Generic;

public class Quaker3D_UnrealTarget : TargetRules
{
	public Quaker3D_UnrealTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Quaker3D_Unreal");
	}
}
