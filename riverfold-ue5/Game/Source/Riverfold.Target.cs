using UnrealBuildTool;

public class RiverfoldTarget : TargetRules
{
	public RiverfoldTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("Riverfold");
	}
}
