using System;
using System.Collections.Generic;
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
		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			PublicSystemLibraries.Add("ws2_32.lib");
			PublicSystemLibraries.Add("iphlpapi.lib"); // Where the router is: router.cpp.
			PublicSystemLibraries.Add("bcrypt.lib"); // Keys from the system itself: secret.cpp.
		}
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "ApplicationCore", "ImageCore", "RenderCore", "RHI" });
		/* Unpacks the .ogg files of add-ons: RvOwn.cpp. Without these two lines only their .wav files play. */
		PrivateDependencyModuleNames.Add("VorbisAudioDecoder");
		PrivateDependencyModuleNames.Add("HTTP"); // "Find more": RvFinds.cpp.
		PrivateIncludePathModuleNames.Add("TargetPlatform"); // Only for the header with FSoundQualityInfo.
		AddEngineThirdPartyPrivateStaticDependencies(Target, "UEOgg", "Vorbis", "VorbisFile");
		NameRules();
	}

	/** Only programs with the same rules can play together: the game, and the server without a picture (Server/). So the name is made from the text of the rules.
	 *  Sim/tools/rules_name.cpp makes the same name for the server: change both together. */
	void NameRules()
	{
		string Sim = Path.GetFullPath(Path.Combine(ModuleDirectory, "../../../Sim"));
		ulong Sum = 14695981039346656037UL;
		foreach (string Folder in new string[] { "include/rv", "src" })
		{
			List<string> Names = new List<string>();
			foreach (string One in Directory.GetFiles(Path.Combine(Sim, Folder))) if (One.EndsWith(".h") || One.EndsWith(".cpp")) Names.Add(Path.GetFileName(One));
			Names.Sort(string.CompareOrdinal);
			foreach (string Name in Names)
			{
				string One = Path.Combine(Sim, Folder, Name);
				ExternalDependencies.Add(One); // Another text: this is done again.
				Sum = Add(Add(Sum, System.Text.Encoding.UTF8.GetBytes(Name)), File.ReadAllBytes(One));
			}
		}
		string Header = Path.Combine(ModuleDirectory, "Private", "RvRulesName.gen.h"), Text = "#define RV_RULES_NAME \"" + Sum.ToString("x16") + "\"\n";
		if (!File.Exists(Header) || File.ReadAllText(Header) != Text) File.WriteAllText(Header, Text); // The same: nothing is built again.
	}
	static ulong Add(ulong Sum, byte[] Bytes)
	{
		foreach (byte One in Bytes) if (One != 13) Sum = unchecked((Sum ^ One) * 1099511628211UL); // Git may write other ends of lines on Windows.
		return Sum;
	}
}
