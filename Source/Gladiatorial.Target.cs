using UnrealBuildTool;

public class GladiatorialTarget : TargetRules
{
	public GladiatorialTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Gladiatorial");
	}
}
