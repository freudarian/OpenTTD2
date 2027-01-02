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
		CodesForEpic();
	}

	/** Epic's relay needs five codes, and one is secret. They stand in Secrets/epic-relay.txt at the top of the repository, which git ignores: Docs/connection.md, "The codes for Epic".
	 *  Without that file the game is built without the relay. Nothing here may show a code. */
	void CodesForEpic()
	{
		string Folder = Path.GetFullPath(Path.Combine(ModuleDirectory, "../../../../Secrets")), From = Path.Combine(Folder, "epic-relay.txt");
		string[] Codes = { "ProductId", "SandboxId", "DeploymentId", "ClientId", "ClientSecret" }, Words = { "PRODUCT", "SANDBOX", "DEPLOYMENT", "CLIENT", "SECRET" };
		string Text = "", Missing = "";
		if (File.Exists(From))
		{
			ExternalDependencies.Add(From); // Other codes: this is done again.
			string[] Lines = File.ReadAllLines(From);
			for (int i = 0; i < Codes.Length; i++)
			{
				string Code = "";
				foreach (string Line in Lines) if (Line.Trim().StartsWith(Codes[i] + "=")) Code = Line.Trim().Substring(Codes[i].Length + 1).Trim();
				bool Good = Code != "";
				foreach (char One in Code) Good &= One > ' ' && One <= '~' && One != '"' && One != '\\';
				if (Good) Text += "#define RV_EPIC_" + Words[i] + " \"" + Code + "\"\n"; else Missing += " " + Codes[i];
			}
			if (Missing != "") Console.WriteLine("Riverfold is built WITHOUT Epic's relay. In epic-relay.txt is no good code for:" + Missing);
		}
		else Console.WriteLine("Riverfold is built WITHOUT Epic's relay: there is no Secrets/epic-relay.txt.");
		bool Relay = Text != "" && Missing == "";
		PrivateDefinitions.Add("RV_RELAY=" + (Relay ? "1" : "0"));
		if (!Relay) return;
		string Header = Path.Combine(Folder, "epic-relay.gen.h"); // Beside the codes, where git ignores it too.
		if (!File.Exists(Header) || File.ReadAllText(Header) != Text) File.WriteAllText(Header, Text);
		PrivateIncludePaths.Add(Folder);
		PrivateDependencyModuleNames.AddRange(new string[] { "EOSSDK", "EOSShared" });
	}

	/** Only programs with the same rules can play together: the game, and the server without a picture (Server/). So the name is made from the text of the rules. What only tests ask stands in include/rv/test and doesn't count.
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
