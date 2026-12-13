using UnrealBuildTool;

public class Solkusten : ModuleRules
{
	public Solkusten(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "AIModule", "ProceduralMeshComponent"
		});
	}
}
