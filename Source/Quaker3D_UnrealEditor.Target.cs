using UnrealBuildTool;
using System.Collections.Generic;

public class Quaker3D_UnrealEditorTarget : TargetRules
{
	public Quaker3D_UnrealEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Quaker3D_Unreal");
	}
}
