/* Languages and add-ons: what is on this computer, what the player chose, and how every text gets its language. See Docs/shelf.md.
   Reading the disk and finding the sentences is plain C++ in Ui/src/shelf.cpp, with tests. */
#include "RvPlayer.h"
#include "RvOwn.h"
#include "RvWorld.h"
#include "Async/ParallelFor.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Tasks/Task.h"
#include "rv/addon.h"
#include "rvart/plane.h"
#include "rvart/road.h"
#include "rvart/ship.h"
#include "rvart/train.h"
#include "rvui/shelf.h"
#include "rvui/kept.h"
#include "rvui/start.h"
#include "rvui/style.h"

namespace
{
	rvui::Shelf GShelf;
	bool GShelfIsRead = false;
	rvui::Speaker GSpeaker;
	std::shared_ptr<const rv::Language> GSpoken; // The same one, for parts of the library that translate by themselves.
	std::string GTongue;   ///< The key of the language, "nl". Empty: English. It stays when the language is gone for a while.
	std::string GAddOns;   ///< What was chosen the last time, as the text of a list. A list needs a name to be read again.
	/** At the front of a text that is in the language of the player already. It is never drawn. */
	const TCHAR* const SAID = TEXT("\x2060");

	FString Words(const std::string& Text) { return FString(UTF8_TO_TCHAR(Text.c_str())); }

	/** The folder where the player puts add-ons. */
	FString OwnFolder()
	{
		/* The folder AddOns stands beside the program, as MP3 does. In the editor it is the one of the project. With -RvAddOns= a test names another. */
		FString Own = FPaths::RootDir() / TEXT("AddOns");
#if WITH_EDITOR
		Own = FPaths::ProjectDir() / TEXT("..") / TEXT("AddOns");
#elif PLATFORM_MAC
		Own = FPaths::ProjectSavedDir() / TEXT("AddOns"); // There the program may write only in its own folder.
#endif
		FParse::Value(FCommandLine::Get(), TEXT("RvAddOns="), Own);
		return Own;
	}
	rvui::ShelfPlaces Places()
	{
		auto Path = [](const FString& Folder) { return std::filesystem::path(*FPaths::ConvertRelativePathToFull(Folder)); };
		rvui::ShelfPlaces Out;
		Out.addons = {Path(OwnFolder()), Path(FPaths::ProjectSavedDir() / TEXT("AddOns"))}; // The second one is for where Windows lets nobody write beside the program.
		Out.languages = Path(FPaths::ProjectContentDir() / TEXT("Languages"));
		Out.lists = Path(FPaths::ProjectSavedDir() / TEXT("AddOnLists"));
		return Out;
	}

	void Speak()
	{
		const uint32 About = rvui::TongueOf(RvShelf(), GTongue);
		GSpoken = nullptr;
		if (About) { auto Next = std::make_shared<rv::Language>(GShelf.languages[About - 1]); rvui::Finish(*Next, GRvTaste.style); GSpoken = Next; }
		GSpeaker.Use(GSpoken);
		GRvTaste.tongue = GSpoken; // The search of the help looks in the words that the player reads.
	}
}

/* ---------------------------------------------------------------- The shelf */

FString RvAddOnFolder() { return OwnFolder(); }
std::vector<std::filesystem::path> RvAddOnRoots() { return Places().addons; }

/** Where the player puts pictures of heights, pictures for stories and texts: the folder Files beside the program, as MP3 and AddOns. With -RvFiles= a test names another. */
std::filesystem::path RvFilesFolder()
{
	FString Folder = FPaths::RootDir() / TEXT("Files");
#if WITH_EDITOR || PLATFORM_MAC
	Folder = FPaths::ProjectSavedDir() / TEXT("Files");
#endif
	FParse::Value(FCommandLine::Get(), TEXT("RvFiles="), Folder);
	if (!IFileManager::Get().MakeDirectory(*Folder, true)) { Folder = FPaths::ProjectSavedDir() / TEXT("Files"); IFileManager::Get().MakeDirectory(*Folder, true); } // Where Windows lets nobody write.
	return std::filesystem::path(*FPaths::ConvertRelativePathToFull(Folder));
}

/** Reads the folders again, because the player may have put something there while the game runs. The settings for the next game stay. */
void RvReadShelf()
{
	std::vector<std::string> Problems;
	rvui::Shelf Now = rvui::ReadShelf(Places(), Problems);
	if (GShelfIsRead) { Now.settings = GShelf.settings; Now.towns = GShelf.towns; Now.map = GShelf.map; Now.sketch = GShelf.sketch; Now.lands = GShelf.lands; }
	GShelf = std::move(Now);
	GShelf.memory = double(FPlatformMemory::GetConstants().TotalPhysical) / (1024.0 * 1024 * 1024);
	GShelfIsRead = true;
	for (const std::string& Problem : Problems) UE_LOG(LogTemp, Warning, TEXT("Riverfold shelf: %s"), *Words(Problem));
	UE_LOG(LogTemp, Display, TEXT("Riverfold shelf: %d add-ons, %d lists, %d languages"), int32(GShelf.addons.size()), int32(GShelf.presets.size()), int32(GShelf.languages.size()));
	RvFillReports();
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
static void Choose(uint32 About)
{
	/* Money and numbers as they are written there, unless the player chose something else. */
	const bool bUsual = GRvTaste.style == rvui::StyleOf(GSpoken.get());
	GTongue = rvui::KeyOfTongue(RvShelf(), About);
	Speak();
	if (const rvui::Style Theirs = rvui::StyleOf(GSpoken.get()); bUsual && !(GRvTaste.style == Theirs)) { GRvTaste.style = Theirs; Speak(); }
}
void RvSpeak(uint32 About) { Choose(About); RvKeepLoud(true); }
/** The first start: the language of this computer, when there is one. The main menu has a button to choose another. */
void RvFirstTongue() { if (GTongue.empty()) Choose(uint32(rv::Suits(RvShelf().languages, TCHAR_TO_UTF8(*FPlatformMisc::GetDefaultLanguage())) + 1)); }

/** In the language of the player, once: a text that was said already stays as it is. */
FString RvSay(const FString& Text)
{
	if (GSpeaker.English() || Text.IsEmpty() || Text.Contains(SAID)) return Text;
	return SAID + Words(GSpeaker.Say(TCHAR_TO_UTF8(*Text)));
}
std::shared_ptr<const rv::Language> RvLanguage() { return GSpoken; }
FString RvAsIs(const FString& Text) { return GSpeaker.English() || Text.IsEmpty() ? Text : SAID + Text; }
/** Money, units and dates as the player likes them. Only for texts of the game itself: those of the windows have it already. */
FString RvStyled(const FString& Text)
{
	if (GRvTaste.style == rvui::Style() || Text.Contains(SAID)) return Text;
	return Words(rvui::Written(GRvTaste.style, std::string(TCHAR_TO_UTF8(*Text))));
}
FString RvOwn(const FString& Text) { return RvSay(GSpoken ? Text : RvStyled(Text)); } // A language writes money and dates itself.
/** After another way to write money and dates. */
void RvRestyle() { if (GSpoken) Speak(); }

std::string RvSpoken(const std::string& Text) { return GSpeaker.Say(Text); }
bool RvIsEnglish() { return GSpeaker.English(); }
FString RvBare(const FString& Text)
{
	if (GSpeaker.English()) return Text;
	FString Out = RvSay(Text);
	Out.ReplaceInline(SAID, TEXT(""));
	return Out;
}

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

/** For the next game. The GameLoop puts them in place when the last world is gone, and tells it when they do not work together. */
std::vector<rv::UsedAddOn> RvChosenAddOns() { return rvui::ChosenOf(RvShelf(), AddOnAsk(rvui::Ask())); }

int32 RvDrawn(rv::Good What, int32 Number)
{
	/* A newer vehicle whose model is not made yet is drawn as the older one that is most like it. */
	const int32 End = What == rv::Good::Train ? int32(rv::art::Car::End) : What == rv::Good::Road ? int32(rv::art::Road::End) : What == rv::Good::Ship ? int32(rv::art::Boat::End) : What == rv::Good::Aircraft ? int32(rv::art::Plane::End) : MAX_int32;
	return rvui::DrawnAs(rv::Goods(), What, Number, End);
}

/* ---------------------------------------------------------------- Their windows */

/** Languages, and in the menu a new game with its add-ons and rules. These windows come from the shelf and not from a world. The same button again closes it. */
void ARvPlayer::ShowShelf(rvui::Window Which, bool bToggle)
{
	if (const int32 Is = Panes.IndexOfByPredicate([&](const FPane& P) { return P.bShelf && P.Ask.window == Which; }); Is >= 0) { if (bToggle) ClosePane(Is); else FrontPane(Is); return; }
	RvReadShelf();
	rvui::Ask Next;
	Next.window = Which; Next.company = RvMe(); Next.player = RvSeat();
	OpenUi(Next, -2, false, true); // -2: the window for a new game stays open beside it.
}

/** What a window of the shelf shows after a click in it. The choice counts at once. */
void ARvPlayer::ShelfChoice(rvui::Ask& Ask, bool bSameWindow)
{
	if (Ask.window == rvui::Window::Languages) { if (bSameWindow) { if (Ask.about != RvTongue()) RvSpeak(Ask.about); } else Ask.about = RvTongue(); }
	if (Ask.window == rvui::Window::Finds && !bSameWindow) LookForFinds();
	if (Ask.window == rvui::Window::Scores) RvFillBest(); // A game may have ended since the shelf was read.
	if (Ask.window == rvui::Window::AddOns) { if (bSameWindow) KeepAddOns(Ask); else Ask = AddOnAsk(Ask); } // From the window for a new game it opens with the add-ons that were chosen the last time.
}

/** A command of such a window. */
rv::Result ARvPlayer::ShelfDo(const rv::Command& Command)
{
	rv::Result Out;
	Out.ok = rvui::Do(RvShelf(), Command);
	if (!Out.ok) Out.message = "This belongs to a game that runs.";
	return Out;
}

TSharedPtr<const rvui::Sheet, ESPMode::ThreadSafe> RvShelfSheet(const rvui::Ask& Ask) { return MakeShared<rvui::Sheet, ESPMode::ThreadSafe>(Ask.window == rvui::Window::Finds ? RvFindsSheet(Ask) : rvui::Make(RvShelf(), Ask)); }

/** Act::keep with a list of add-ons. Empty: it is kept. */
FString RvKeepList(const rvui::Keep& Keep) { return Words(rvui::KeepList(RvShelf(), Places().lists, Keep)); }

/** Designs and faces. A test has a folder of its own. */
static std::filesystem::path KeptFolder()
{
	const bool bTests = FCString::Strifind(FCommandLine::Get(), TEXT("RvTest=")) != nullptr;
	return std::filesystem::path(*FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / (bTests ? TEXT("Tests/Kept") : TEXT("Kept"))));
}
void RvReadKept() { GRvTaste.kept = rvui::ReadKept(KeptFolder()); }
FString RvKeepThing(const rvui::Keep& Keep) { return Words(rvui::KeepThing(GRvTaste.kept, KeptFolder(), Keep)); }

/* ---------------------------------------------------------------- A new game */

void ARvPlayer::SendShelf() { for (int32 i = 0; i < Panes.Num(); i++) if (Panes[i].bShelf) SendUi(i); }

void ARvPlayer::StartNew()
{
	rvui::NewWorld Next = rvui::NextWorld(RvShelf(), RvChosenAddOns());
	for (int32 i = Panes.Num() - 1; i >= 0; i--) if (Panes[i].bShelf) ClosePane(i);
	OpenSheet(RvNoSheet);
	World->Loop().New(std::move(Next));
}

namespace
{
	/** The small map that is being drawn now. */
	struct FRvSketching
	{
		UE::Tasks::TTask<std::shared_ptr<const rvui::Sketch>> Task;
		std::shared_ptr<std::atomic<bool>> Stop;
		uint64 Of = 0, Failed = 0;
		UE::Tasks::TTask<std::shared_ptr<const rvui::Image>> Lands; ///< The small pictures of the ready-made lands, once.
		std::shared_ptr<std::atomic<bool>> StopLands;
	};
	FRvSketching GSketching;
	void SketchMany(int Count, const std::function<void(int)>& Work) { ParallelFor(Count, [&](int32 i) { Work(i); }, EParallelForFlags::BackgroundPriority); }
}

/** In each frame. The old picture stays until the new one is ready. */
void ARvPlayer::WatchSketch()
{
	FRvSketching& G = GSketching;
	const bool bOpen = Panes.ContainsByPredicate([](const FPane& P) { return P.bShelf && P.Ask.window == rvui::Window::NewGame; });
	if (!bOpen && !G.Task.IsValid() && !G.Lands.IsValid()) return;
	rvui::Shelf& Shelf = RvShelf();
	static const bool bOnce = [] { RvBeforeEnd([] {
		if (GSketching.Task.IsValid()) GSketching.Stop->store(true);
		if (GSketching.Lands.IsValid()) { GSketching.StopLands->store(true); GSketching.Lands.Wait(); GSketching.Lands = {}; }
		if (GSketching.Task.IsValid()) { GSketching.Task.Wait(); GSketching.Task = {}; }
	}); return true; }();
	(void)bOnce;
	if (G.Lands.IsValid() && G.Lands.IsCompleted()) { Shelf.lands = G.Lands.GetResult(); G.Lands = {}; SendShelf(); }
	const uint64 Want = rvui::KeyOf(Shelf.map);
	if (G.Task.IsValid())
	{
		if (!bOpen || G.Of != Want) G.Stop->store(true);
		if (!G.Task.IsCompleted()) return;
		const std::shared_ptr<const rvui::Sketch> Made = G.Task.GetResult();
		G.Task = {};
		if (Made) { Shelf.sketch = Made; SendShelf(); } else if (!G.Stop->load()) G.Failed = G.Of;
	}
	/* First the land of now, and then the pictures of all others. */
	if (bOpen && !Shelf.lands && !G.Lands.IsValid() && !G.Task.IsValid() && Shelf.sketch && Shelf.sketch->key == Want)
	{
		G.StopLands = std::make_shared<std::atomic<bool>>(false);
		G.Lands = UE::Tasks::Launch(TEXT("RvLands"), [Stop = G.StopLands]() { return rvui::DrawLands(SketchMany, [Stop](const char*, double) { return !Stop->load(); }); }, UE::Tasks::ETaskPriority::BackgroundNormal);
	}
	if (!bOpen || Want == G.Failed || (Shelf.sketch && Shelf.sketch->key == Want) || !Shelf.map.Problem().empty()) return;
	G.Of = Want;
	G.Stop = std::make_shared<std::atomic<bool>>(false);
	G.Task = UE::Tasks::Launch(TEXT("RvSketch"), [Map = Shelf.map, Stop = G.Stop]() {
		return rvui::DrawSketch(Map, SketchMany, [Stop](const char*, double) { return !Stop->load(); });
	}, UE::Tasks::ETaskPriority::BackgroundNormal);
}

/** A picture that came with a window. */
void ARvHud::DrawImage(const rvui::Image& Image, const FBox2D& Box, const FBox2D& Uv)
{
	if (Image.wide <= 0 || Image.high <= 0 || Image.pixels.size() != size_t(Image.wide) * size_t(Image.high)) return;
	/* The place that has it already, or the one that was not needed for the longest time. */
	constexpr int32 Most = UE_ARRAY_COUNT(ImageShown);
	ImageTextures.SetNum(Most);
	int32 At = 0;
	for (int32 i = 1; i < Most; i++) if (ImageShown[At] != Image.key && (ImageShown[i] == Image.key || ImageSeen[i] < ImageSeen[At])) At = i;
	TObjectPtr<UTexture2D>& Texture = ImageTextures[At];
	ImageSeen[At] = GFrameCounter;
	if (!Texture || Texture->GetSizeX() != Image.wide || Texture->GetSizeY() != Image.high)
	{
		Texture = UTexture2D::CreateTransient(Image.wide, Image.high, PF_B8G8R8A8);
		if (!Texture) return;
		Texture->SRGB = true;
		Texture->Filter = TF_Bilinear;
		Texture->AddressX = Texture->AddressY = TA_Clamp;
		ImageShown[At] = 0;
	}
	if (ImageShown[At] != Image.key && Texture->GetPlatformData())
	{
		/* 0xAARRGGBB lies in memory as blue, green, red, alpha: the same as the texture. */
		FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
		if (void* Data = Mip.BulkData.Lock(LOCK_READ_WRITE)) FMemory::Memcpy(Data, Image.pixels.data(), Image.pixels.size() * sizeof(uint32));
		Mip.BulkData.Unlock();
		Texture->UpdateResource();
		ImageShown[At] = Image.key;
	}
	const FVector2D Size = Box.GetSize(), Part = Uv.GetSize();
	DrawTexture(Texture, Box.Min.X, Box.Min.Y, Size.X, Size.Y, Uv.Min.X, Uv.Min.Y, Part.X, Part.Y, FLinearColor::White, BLEND_Opaque);
}
