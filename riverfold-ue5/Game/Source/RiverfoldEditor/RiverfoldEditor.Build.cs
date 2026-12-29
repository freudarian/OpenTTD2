using System.IO;
using UnrealBuildTool;

public class RiverfoldEditor : ModuleRules
{
	public RiverfoldEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;
		CppCompileWarningSettings.ShadowVariableWarningLevel = WarningLevel.Off;
		PrivateIncludePaths.Add(Path.GetFullPath(Path.Combine(ModuleDirectory, "../../../Art/include")));
		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "UnrealEd", "MeshDescription", "StaticMeshDescription", "AssetRegistry", "RenderCore", "AudioEditor" });
	}
}
