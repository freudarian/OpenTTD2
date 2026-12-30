using System.IO;
using UnrealBuildTool;

public class Riverfold : ModuleRules
{
	public Riverfold(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;
		/* The land must be the same as in the tests outside Unreal. */
		FPSemantics = FPSemanticsMode.Precise;
		CppCompileWarningSettings.ShadowVariableWarningLevel = WarningLevel.Off;
		PublicIncludePaths.Add(Path.GetFullPath(Path.Combine(ModuleDirectory, "../../../Sim/include")));
		PublicIncludePaths.Add(Path.GetFullPath(Path.Combine(ModuleDirectory, "../../../Art/include")));
		PublicIncludePaths.Add(Path.GetFullPath(Path.Combine(ModuleDirectory, "../../../Ui/include")));
		PublicSystemLibraries.Add("ws2_32.lib");
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "ApplicationCore", "ImageCore", "RenderCore", "RHI" });
	}
}
