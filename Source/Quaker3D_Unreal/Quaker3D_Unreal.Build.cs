using UnrealBuildTool;

public class Quaker3D_Unreal : ModuleRules
{
	public Quaker3D_Unreal(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "Sockets", "Networking", "ImageWrapper", "HTTP", "Json" });
	}
}
