using UnrealBuildTool;

public class BlackHoleRender : ModuleRules
{
	public BlackHoleRender(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "Engine" });
		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"CoreUObject", "ImageCore", "Projects", "RenderCore", "Renderer", "RHI"
		});
	}
}
