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
		/* Unpacks the .ogg files of add-ons: RvOwn.cpp. Without these two lines only their .wav files play. */
		PrivateDependencyModuleNames.Add("VorbisAudioDecoder");
		PrivateIncludePathModuleNames.Add("TargetPlatform"); // Only for the header with FSoundQualityInfo.
		AddEngineThirdPartyPrivateStaticDependencies(Target, "UEOgg", "Vorbis", "VorbisFile");
	}
}
