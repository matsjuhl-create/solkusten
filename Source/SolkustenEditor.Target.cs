using UnrealBuildTool;
using System.Collections.Generic;

public class SolkustenEditorTarget : TargetRules
{
	public SolkustenEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Solkusten");
	}
}
