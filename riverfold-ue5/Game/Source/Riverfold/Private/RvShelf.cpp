/* Languages and add-ons: what is on this computer, what the player chose, and how every text gets its language. See Docs/shelf.md.
   Reading the disk and finding the sentences is plain C++ in Ui/src/shelf.cpp, with tests. */
#include "RvPlayer.h"
#include "RvWorld.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "rv/addon.h"
#include "rvui/shelf.h"
#include "rvui/style.h"

namespace
{
	rvui::Shelf GShelf;
	bool GShelfIsRead = false;
	rvui::Speaker GSpeaker;
	std::string GTongue;   ///< The key of the language, "nl". Empty: English. It stays when the language is gone for a while.
	std::string GAddOns;   ///< What was chosen the last time, as the text of a list. A list needs a name to be read again.
	/** At the front of a text that is in the language of the player already. It is never drawn. */
	const TCHAR* const SAID = TEXT("\x2060");

	FString Words(const std::string& Text) { return FString(UTF8_TO_TCHAR(Text.c_str())); }

	rvui::ShelfPlaces Places()
	{
		auto Path = [](const FString& Folder) { return std::filesystem::path(*FPaths::ConvertRelativePathToFull(Folder)); };
		/* The folder AddOns stands beside the program, as MP3 does. In the editor it is the one of the project. With -RvAddOns= a test names another. */
		FString Own = FPaths::RootDir() / TEXT("AddOns");
#if WITH_EDITOR
		Own = FPaths::ProjectDir() / TEXT("..") / TEXT("AddOns");
#endif
		FParse::Value(FCommandLine::Get(), TEXT("RvAddOns="), Own);
		rvui::ShelfPlaces Out;
		Out.addons = {Path(Own), Path(FPaths::ProjectSavedDir() / TEXT("AddOns"))}; // The second one is for where Windows lets nobody write beside the program.
		Out.languages = Path(FPaths::ProjectContentDir() / TEXT("Languages"));
		Out.lists = Path(FPaths::ProjectSavedDir() / TEXT("AddOnLists"));
		return Out;
	}

	void Speak()
	{
		const uint32 About = rvui::TongueOf(RvShelf(), GTongue);
		GSpeaker.Use(About ? std::make_shared<const rv::Language>(GShelf.languages[About - 1]) : nullptr);
	}
}

/* ---------------------------------------------------------------- The shelf */

/** Reads the folders again, because the player may have put something there while the game runs. The settings for the next game stay. */
void RvReadShelf()
{
	std::vector<std::string> Problems;
	rvui::Shelf Now = rvui::ReadShelf(Places(), Problems);
	if (GShelfIsRead) { Now.settings = GShelf.settings; Now.towns = GShelf.towns; }
	GShelf = std::move(Now);
	GShelfIsRead = true;
	for (const std::string& Problem : Problems) UE_LOG(LogTemp, Warning, TEXT("Riverfold shelf: %s"), *Words(Problem));
	UE_LOG(LogTemp, Display, TEXT("Riverfold shelf: %d add-ons, %d lists, %d languages"), int32(GShelf.addons.size()), int32(GShelf.presets.size()), int32(GShelf.languages.size()));
	Speak();
}
rvui::Shelf& RvShelf()
{
	if (!GShelfIsRead) RvReadShelf();
	return GShelf;
}

/** Language and add-ons in the settings file. RvKeepLikes calls it. */
void RvKeepShelf(bool bWrite, bool bTesting)
{
	const TCHAR* Line = FCommandLine::Get();
	if (bWrite)
	{
		if (bTesting) return;
		GConfig->SetString(TEXT("Riverfold"), TEXT("Language"), *RvPacked(GTongue), GGameUserSettingsIni);
		GConfig->SetString(TEXT("Riverfold"), TEXT("AddOns"), *RvPacked(GAddOns), GGameUserSettingsIni);
		return;
	}
	if (FString Text; !bTesting && GConfig->GetString(TEXT("Riverfold"), TEXT("Language"), Text, GGameUserSettingsIni)) GTongue = RvUnpacked(Text);
	if (FString Text; !bTesting && GConfig->GetString(TEXT("Riverfold"), TEXT("AddOns"), Text, GGameUserSettingsIni)) GAddOns = RvUnpacked(Text);
	/* For tests: -RvLanguage=nl, and -RvUse=alpine-valley with -RvFresh. */
	if (FString Key; FParse::Value(Line, TEXT("RvLanguage="), Key)) GTongue = TCHAR_TO_UTF8(*Key);
	if (FString Key; FParse::Value(Line, TEXT("RvUse="), Key)) GAddOns = std::string("preset last\nuse ") + TCHAR_TO_UTF8(*Key) + " 1\n";
	if (!GTongue.empty()) Speak();
}

/* ---------------------------------------------------------------- Languages */

uint32 RvTongue() { return rvui::TongueOf(RvShelf(), GTongue); }
void RvSpeak(uint32 About)
{
	GTongue = rvui::KeyOfTongue(RvShelf(), About);
	Speak();
	RvKeepLoud(true);
}

/** In the language of the player, once: a text that was said already stays as it is. */
FString RvSay(const FString& Text)
{
	if (GSpeaker.English() || Text.IsEmpty() || Text.Contains(SAID)) return Text;
	return SAID + Words(GSpeaker.Say(TCHAR_TO_UTF8(*Text)));
}
FString RvAsIs(const FString& Text) { return GSpeaker.English() || Text.IsEmpty() ? Text : SAID + Text; }
/** Money, units and dates as the player likes them. Only for texts of the game itself: those of the windows have it already. */
FString RvStyled(const FString& Text)
{
	if (GRvTaste.style == rvui::Style() || Text.Contains(SAID)) return Text;
	return Words(rvui::Written(GRvTaste.style, std::string(TCHAR_TO_UTF8(*Text))));
}
FString RvOwn(const FString& Text) { return RvSay(RvStyled(Text)); }

static FString Bare(const FString& Text)
{
	if (GSpeaker.English()) return Text;
	FString Out = RvSay(Text);
	Out.ReplaceInline(SAID, TEXT(""));
	return Out;
}
void ARvHud::DrawText(const FString& Text, const FLinearColor& Colour, float X, float Y, UFont* Font, float Scale) { AHUD::DrawText(Bare(Text), Colour, X, Y, Font, Scale); }
void ARvHud::GetTextSize(const FString& Text, float& Wide, float& High, UFont* Font, float Scale) const { AHUD::GetTextSize(Bare(Text), Wide, High, Font, Scale); }

/* ---------------------------------------------------------------- Add-ons */

/** What the player had chosen, as the window of add-ons keeps it. Also when the folders stand in another order now. */
static rvui::Ask AddOnAsk(rvui::Ask Ask)
{
	Ask.window = rvui::Window::AddOns;
	if (rv::Preset Last; !GAddOns.empty() && rv::ReadPreset(GAddOns, Last)) Ask = rvui::Chosen(RvShelf(), Ask, Last);
	return Ask;
}
static void KeepAddOns(const rvui::Ask& Ask)
{
	const rv::Preset Now = rvui::PresetOf(RvShelf(), Ask, "last");
	std::string Text = Now.items.empty() ? std::string() : rv::WritePreset(Now);
	if (Text == GAddOns) return;
	GAddOns = std::move(Text);
	RvKeepLoud(true);
}
int32 RvAddOnCount() { rv::Preset Last; return !GAddOns.empty() && rv::ReadPreset(GAddOns, Last) ? int32(Last.items.size()) : 0; }

/** Before a new world is made, and while no other one is there. Without the ones that were chosen when they do not work: a game without them is better than none. */
FString RvUseAddOns(bool bChosen)
{
	std::vector<rv::AddOnProblem> Problems;
	const std::vector<rv::UsedAddOn> Used = bChosen ? rvui::ChosenOf(RvShelf(), AddOnAsk(rvui::Ask())) : std::vector<rv::UsedAddOn>();
	if (rv::UseAddOns(Used, Problems)) { UE_LOG(LogTemp, Display, TEXT("Riverfold shelf: the new world has %d add-ons"), int32(Used.size())); return FString(); }
	const FString Why = Problems.empty() ? FString(TEXT("These add-ons do not work together.")) : Words(Problems[0].text);
	UE_LOG(LogTemp, Warning, TEXT("Riverfold shelf: the add-ons are left out: %s"), *Why);
	Problems.clear();
	if (Used.size() && !rv::UseAddOns({}, Problems) && Problems.size()) UE_LOG(LogTemp, Error, TEXT("Riverfold shelf: %s"), *Words(Problems[0].text));
	return Why;
}

int32 RvDrawn(rv::Good What, int32 Number) { return rvui::DrawnAs(rv::Goods(), What, Number); }

/* ---------------------------------------------------------------- Their windows */

/** Languages, and in the menu the add-ons and the rules of the next game. These windows come from the shelf and not from a world. The same button again closes it. */
void ARvPlayer::ShowShelf(rvui::Window Which)
{
	if (const int32 Is = Panes.IndexOfByPredicate([&](const FPane& P) { return P.bShelf && P.Ask.window == Which; }); Is >= 0) { ClosePane(Is); return; }
	RvReadShelf();
	rvui::Ask Next;
	Next.window = Which; Next.company = 1; Next.player = 1;
	if (Which == rvui::Window::AddOns) Next = AddOnAsk(Next);
	if (Which == rvui::Window::Settings) ShelfRules(true);
	OpenUi(Next, -2, false, true); // -2: the window for a new game stays open beside it.
}

/** What a window of the shelf shows after a click in it. The choice counts at once. */
void ARvPlayer::ShelfChoice(rvui::Ask& Ask, bool bSameWindow)
{
	if (Ask.window == rvui::Window::Languages) { if (bSameWindow) { if (Ask.about != RvTongue()) RvSpeak(Ask.about); } else Ask.about = RvTongue(); }
	if (Ask.window == rvui::Window::AddOns && bSameWindow) KeepAddOns(Ask);
}

/** Some rules stand in the window for a new game and in the window with all rules. Both show the same. */
void ARvPlayer::ShelfRules(bool bToShelf)
{
	rv::Settings& All = RvShelf().settings;
	if (bToShelf)
	{
		All[rv::Setting::FirstYear] = Fresh.Year; All[rv::Setting::Rivals] = Fresh.Rivals; All[rv::Setting::RivalSkill] = Fresh.Skill; All[rv::Setting::Creative] = Fresh.bCreative;
		return;
	}
	Fresh.Year = All[rv::Setting::FirstYear]; Fresh.Rivals = All[rv::Setting::Rivals]; Fresh.Skill = All[rv::Setting::RivalSkill]; Fresh.bCreative = All[rv::Setting::Creative] != 0;
}

/** A command of such a window. */
rv::Result ARvPlayer::ShelfDo(const rv::Command& Command)
{
	rv::Result Out;
	Out.ok = rvui::Do(RvShelf(), Command);
	if (Out.ok) ShelfRules(false); else Out.message = "This belongs to a game that runs.";
	return Out;
}

TSharedPtr<const rvui::Sheet, ESPMode::ThreadSafe> RvShelfSheet(const rvui::Ask& Ask) { return MakeShared<rvui::Sheet, ESPMode::ThreadSafe>(rvui::Make(RvShelf(), Ask)); }

/** Act::keep with a list of add-ons. Empty: it is kept. */
FString RvKeepList(const rvui::Keep& Keep) { return Words(rvui::KeepList(RvShelf(), Places().lists, Keep)); }
