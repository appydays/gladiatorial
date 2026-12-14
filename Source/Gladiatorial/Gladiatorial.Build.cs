using UnrealBuildTool;

public class Gladiatorial : ModuleRules
{
	public Gladiatorial(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "AIModule", "SlateCore", "DeveloperSettings"
		});
	}
}
