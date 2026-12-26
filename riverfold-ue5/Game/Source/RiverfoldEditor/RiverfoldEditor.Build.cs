using UnrealBuildTool;

public class RiverfoldEditor : ModuleRules
{
	public RiverfoldEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "UnrealEd", "MeshDescription", "StaticMeshDescription", "AssetRegistry", "RenderCore" });
	}
}
