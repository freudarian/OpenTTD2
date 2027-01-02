/* The game instance: it holds the GameLoop of the library Ui, with the world, from the start of the program to its end. */
#include "RvEvening.h"
#include "RvPlayer.h"
#include "RvRulesName.gen.h"
#include "RvWorld.h"
#include "rvui/shelf.h"
#include "Async/Async.h"
#include "Async/ParallelFor.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StreamableManager.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "GameFramework/Actor.h"
#include "UnrealClient.h"

using namespace rv;

std::atomic<uint8> GRvCompany{1}, GRvSeat{1};

/** Only with -RvSlow: seconds of work that the rules gave to many threads, and how long that took. Work inside other work counts twice, so it is about right. */
static std::atomic<double> GWorked{0}, GLasted{0};
static void ManyThreads(int Count, const std::function<void(int)>& Work)
{
	static const bool bMeasure = FParse::Param(FCommandLine::Get(), TEXT("RvSlow"));
	const EParallelForFlags Flags = Count < 4 ? EParallelForFlags::ForceSingleThread : EParallelForFlags::None;
	if (!bMeasure) { ParallelFor(Count, [&](int32 i) { Work(i); }, Flags); return; }
	const double Start = FPlatformTime::Seconds();
	ParallelFor(Count, [&](int32 i) { const double From = FPlatformTime::Seconds(); Work(i); GWorked += FPlatformTime::Seconds() - From; }, Flags);
	GLasted += FPlatformTime::Seconds() - Start;
}
FString URvEvening::Shared() { return FString::Printf(TEXT("%.0f ms of it was work for many threads and took %.0f ms"), GWorked.load() * 1000, GLasted.load() * 1000); }
static std::filesystem::path PathOf(const FString& Folder) { return std::filesystem::path(*FPaths::ConvertRelativePathToFull(Folder)); }

/** Only programs with the same rules can play together. The server without a picture has the same name: see NameRules in Riverfold.Build.cs. */
static std::string ProgramName() { return std::to_string(int(SAVE_VERSION)) + "-" RV_RULES_NAME; }

URvEvening* URvEvening::Of(const UObject* Context) { return Cast<URvEvening>(UGameplayStatics::GetGameInstance(Context)); }

/** The world for a start with something on the command line. Null: a usual start, with the main menu. */
static std::function<NewGame(const Parallel&)> WorldOfLine()
{
	const TCHAR* Line = FCommandLine::Get();
	const bool bTest = FParse::Param(Line, TEXT("RvShots")) || FCString::Strifind(Line, TEXT("RvTest=")) != nullptr;
	int32 Seed = 0;
	const bool bMap = FParse::Value(Line, TEXT("RvMap="), Seed), bFresh = FParse::Param(Line, TEXT("RvFresh"));
	if (!bTest && !bMap && !bFresh && !FParse::Param(Line, TEXT("RvNoMenu"))) return nullptr;
	return [Line, bTest, bMap, bFresh, Seed, Rules = RvShelf().settings, Towns = RvShelf().towns](const Parallel& Threads) {
		NewGame Game;
		if (bFresh) { Game.settings = Rules; Game.towns = Towns; }
		MapChoices Choices;
		int32 Climate = 0, Relief = 1, Size = bFresh && !bMap ? 8 : 32;
		FParse::Value(Line, TEXT("RvClimate="), Climate);
		FParse::Value(Line, TEXT("RvRelief="), Relief);
		FParse::Value(Line, TEXT("RvSize="), Size);
		if (bMap || bFresh)
		{
			Choices.seed = bMap ? uint32(Seed) : 4711u;
			Choices.width = Choices.depth = FMath::Clamp(Size, 4, 32);
			Choices.climate = rv::Climate(FMath::Clamp(Climate, 0, 3));
			Choices.relief = rv::Relief(FMath::Clamp(Relief, 0, 3));
			Game.map = MapPlan::Make(Choices, Threads);
		}
		else Game = TheFirstGame(Threads);
		/* Money counts in a normal game. Without a limit: with -RvCreative, and in tests, which build more than a new company can pay. */
		Game.settings[Setting::Unlimited] = (bTest || FParse::Param(Line, TEXT("RvCreative"))) && !FParse::Param(Line, TEXT("RvLimit"));
		if (int32 Rivals = 0; FParse::Value(Line, TEXT("RvRivals="), Rivals)) { Game.settings[Setting::Rivals] = FMath::Clamp(Rivals, 0, 14); Game.settings[Setting::RivalMonths] = 0; }
		if (int32 Year = 0; FParse::Value(Line, TEXT("RvYear="), Year)) Game.settings[Setting::FirstYear] = FMath::Clamp(Year, 1850, 2100);
		return Game;
	};
}

void URvEvening::Init()
{
	Super::Init();
	const TCHAR* Line = FCommandLine::Get();
	Reader = MakeShared<FStreamableManager>();
	if (!FParse::Param(Line, TEXT("RvNoEarly"))) Early = Reader->RequestAsyncLoad(RvModelsToRead(), FStreamableDelegate());
	bTest = FParse::Param(Line, TEXT("RvKeys")) || FParse::Param(Line, TEXT("RvShots")) || FCString::Strifind(Line, TEXT("RvTest=")) != nullptr;
	rvui::GameLoop::Setup Setup;
	Setup.version = ProgramName();
	/* The same folder and the same files as before there was a GameLoop. A test never touches the games of the player. */
	Setup.saves = PathOf(FPaths::ProjectSavedDir() / (bTest ? TEXT("Tests/SaveGames") : TEXT("SaveGames")));
	Setup.shelf = PathOf(RvAddOnFolder());
	Setup.parallel = ManyThreads;
	Setup.picture = [this] { FScopeLock Hold(&PictureLock); return Picture; };
	Program = Setup.version;
	bStopped = RvBeginBox(Setup.version, bTest) && !bTest;
	Game = std::make_unique<rvui::GameLoop>(std::move(Setup));
	Game->together.bridge = RvRelay();
	Game->together.leaving = [this] { if (Leaving) Leaving(); };
	Game->together.done = [this](const Command&, const Result& R, bool) { bDone = true; Tiles.insert(Tiles.end(), R.tiles.begin(), R.tiles.end()); };
	Game->turned = [this](const std::vector<int>& Land) { bTurned = bDone = true; Tiles.insert(Tiles.end(), Land.begin(), Land.end()); if (Turning) Turning(); UE_LOG(LogTemp, Display, TEXT("Riverfold: behind the menu %s, %d pieces of land differ"), Game->Shows() ? TEXT("a copy of the world goes on") : TEXT("the show is over"), int32(Land.size())); };
	Game->may_show = !FParse::Param(Line, TEXT("RvNoShow"));
	Game->together.answered = [this](uint32_t Number, const Result& R) { Answers.push_back({Number, R}); };
	Game->together.said = [this](const online::Chat& C) {
		if (Heard.size() < 300) Heard.push_back(C);
		/* One's own words stand in the window already. */
		if (C.to != online::Chat::To::Notice && C.from == Game->together.Player()) return;
		Said.Add({FString(UTF8_TO_TCHAR((C.name.empty() ? C.text : C.name + ": " + C.text).c_str())), true, true});
	};
	Game->together.server_said = [this](const std::string& Text) { if (Answered.size() < 300) Answered.push_back(Text); };
	Game->together.files = [this](const std::string&) { bFiles = true; };
	PlayerFile = FPaths::ProjectSavedDir() / (bTest ? TEXT("Tests/player.dat") : TEXT("player.dat"));
	Game->together.show_file = [this] { FPlatformProcess::ExploreFolder(*FPaths::GetPath(FPaths::ConvertRelativePathToFull(PlayerFile))); };
	if (TArray<uint8> Bytes; FFileHelper::LoadFileToArray(Bytes, *PlayerFile, FILEREAD_Silent))
		if (!Game->together.Recall(std::vector<uint8_t>(Bytes.GetData(), Bytes.GetData() + Bytes.Num()))) UE_LOG(LogTemp, Warning, TEXT("Riverfold: player.dat is damaged, so the names and addresses for playing together are gone"));
	KeptPlayer = Game->together.Remember();
	RvWatchEnd(bTest);
	RvKeepLoud(false);
	Game->Likes(GRvTaste);
	if (bTest) Game->together.save_every = 0;
	FString Open;
	/* For tests: -RvOpen=NAME opens that saved game of the test folder at once. */
	if (FParse::Value(Line, TEXT("RvOpen="), Open)) { Game->Start(); Game->Load(TCHAR_TO_UTF8(*Open)); }
	else if (FCString::Strifind(Line, TEXT("RvMenu="))) Game->Start(); // For tests: in the main menu as for a player, with the newest saved game of the test folder behind it. The name is for the check.
	else if (FParse::Param(Line, TEXT("RvRegion")))
	{
		/* The test region has no towns and no money, and can't be saved. */
		Game->together.Begin(std::make_unique<rv::World>(20261226, ManyThreads));
		Game->Back();
	}
	else if (auto Make = WorldOfLine()) { rvui::NewWorld World; World.make = MoveTemp(Make); if (FParse::Param(Line, TEXT("RvFresh"))) World.addons = RvChosenAddOns(); Game->Start(std::move(World)); }
	else Game->Start();
	Look();
}

void URvEvening::Shutdown()
{
	if (Packing.IsValid()) Packing.Wait();
	RvEndMark("the evening ends");
	if (Shot.IsValid()) UGameViewportClient::OnScreenshotCaptured().Remove(Shot);
	KeepPlayer(true);
	Leaving = nullptr;
	Early.Reset(); Reader.Reset();
	Game.reset(); // Waits until the last file is written.
	RvEndMark("the world is gone");
	RvEndBox();
	Super::Shutdown();
}

bool URvEvening::Runs() const { return Game && Game->Now() && !Game->Turns() && (Game->Shows() || (Game->Steady() && !Game->Still() && !Game->together.Paused())); }

void URvEvening::Look()
{
	if (!Game) return;
	/* The log tells which saved game each world came from, and which games the list holds. */
	static uint32 Told = 0;
	if (Game->Now() && Game->Number() != Told)
	{
		Told = Game->Number();
		FString List;
		for (const rvui::SavedGame& Each : Game->Saves()) List += FString(UTF8_TO_TCHAR(Each.file.c_str())) + TEXT("; ");
		UE_LOG(LogTemp, Display, TEXT("Riverfold world %u from \"%s\", day %d of %d. Saved games: %s"), Told, UTF8_TO_TCHAR(Game->From().c_str()), Game->Now()->Money() ? int32(Game->Now()->Money()->Today().day) : 0, Game->Now()->Money() ? int32(Game->Now()->Money()->Today().year) : 0, *List);
	}
	const rvui::GameLoop::State Is = Game->Is();
	Now.bMenu = Game->InMenu();
	Now.bCovers = Is.covers || !Game->Now();
	Now.bSaving = Is.saving;
	Now.Done = Is.done;
	if (Is.busy != Noted) { Noted = Is.busy; RvNote(Noted == rvui::GameLoop::Busy::No ? FString(TEXT("Ready")) : FString(UTF8_TO_TCHAR(Is.text.c_str()))); }
	if (Is.busy == rvui::GameLoop::Busy::No) Now.Text.Reset(); else Now.Text = UTF8_TO_TCHAR(Is.text.c_str());
	Now.Pace = Game->Shows() ? 1 : Game->together.Paused() ? 0 : Game->together.Speed() / 100.0;
	const rvui::Together& With = Game->together;
	const rvui::Together::Role Role = With.Is();
	Now.bGuest = Role == rvui::Together::Role::Guest;
	/* Two worlds that became different: only this text says where, and after the next loading nothing else shows it. */
	static size_t Differed = 0;
	if (const std::string Why = With.Differed(); Why.size() != Differed)
	{
		if (Why.size() > Differed) { const FString Text = UTF8_TO_TCHAR(Why.c_str() + Differed); UE_LOG(LogTemp, Warning, TEXT("Riverfold: the worlds differ. %s"), *Text); RvNote(TEXT("The worlds differ. ") + Text); }
		Differed = Why.size();
	}
	const int32 Here = int32(Role) * 2 + With.Ended();
	if (Here != WasHere) { WasHere = Here; Visit++; Answers.clear(); }
	Now.bOthers = Now.bGuest || Role == rvui::Together::Role::Open;
	Now.Unread = With.Unread();
	if (Now.bOthers) Now.Waits = UTF8_TO_TCHAR(With.Status().c_str()); else Now.Waits.Reset();
	GRvCompany = Game->Now() ? With.Company() : 1;
	GRvSeat = Game->Now() ? With.Player() : 1;
	KeepPlayer(false);
	if (bFiles) { bFiles = false; Files++; RvReadShelf(); } // A host gave files of an add-on: its languages can be chosen now.
	if (Now.bMenu) Now.Offers = Game->Offers();
	for (rvui::GameLoop::Message M; Game->Take(M);) Said.Add({FString(UTF8_TO_TCHAR(M.text.c_str())), M.good});
	for (rvui::Ask Ask; Game->Take(Ask);) Windows.push_back(Ask);
	if (Game->MayClose()) RvQuit(TEXT("the player quits"));
}

void URvEvening::KeepPlayer(bool bNow)
{
	/* Nothing tells when it changes, so look every two seconds. */
	const double Time = FPlatformTime::Seconds();
	if (!Game || (!bNow && Time - SincePlayer < 2)) return;
	SincePlayer = Time;
	std::vector<uint8_t> Bytes = Game->together.Remember();
	if (Bytes == KeptPlayer) return;
	/* First beside the old one: a program that is stopped here loses nothing. */
	const FString Beside = PlayerFile + TEXT(".new");
	if (!FFileHelper::SaveArrayToFile(TArrayView<const uint8>(Bytes.data(), int32(Bytes.size())), *Beside) || !IFileManager::Get().Move(*PlayerFile, *Beside, true)) return;
	KeptPlayer = std::move(Bytes);
}

/* ---------------------------------------------------------------- Pictures for the list of saved games */

void URvEvening::Pose(TFunction<void()> Then)
{
	if (AfterPose) { TFunction<void()> First = MoveTemp(AfterPose); AfterPose = nullptr; First(); }
	AfterPose = MoveTemp(Then);
	if (bPosing) return;
	if (!GEngine || !GEngine->GameViewport || FScreenshotRequest::IsScreenshotRequested()) { TFunction<void()> Now2 = MoveTemp(AfterPose); AfterPose = nullptr; if (Now2) Now2(); return; }
	bPosing = true;
	PosedAt = FPlatformTime::Seconds();
	/* With somebody who listens, the engine writes no file. Only for this one picture: the tests want their files. */
	Shot = UGameViewportClient::OnScreenshotCaptured().AddUObject(this, &URvEvening::Posed);
	FScreenshotRequest::RequestScreenshot(false);
}

void URvEvening::Posed(int32 Wide, int32 High, const TArray<FColor>& Pixels)
{
	if (Wide > 0 && High > 0 && Pixels.Num() >= Wide * High)
	{
		/* The middle of the screen, 16 to 9, and each small pixel the mean of 16 places. */
		constexpr int32 W = 384, H = 216, Fine = 4;
		const double Step = FMath::Min(double(Wide) / W, double(High) / H), Left = (Wide - Step * W) / 2, Top = (High - Step * H) / 2;
		TArray<FColor> Small;
		Small.SetNumUninitialized(W * H);
		for (int32 y = 0; y < H; y++) for (int32 x = 0; x < W; x++)
		{
			int32 R = 0, G = 0, B = 0;
			for (int32 j = 0; j < Fine; j++) for (int32 i = 0; i < Fine; i++)
			{
				const FColor& C = Pixels[FMath::Clamp(int32(Top + (y + (j + 0.5) / Fine) * Step), 0, High - 1) * Wide + FMath::Clamp(int32(Left + (x + (i + 0.5) / Fine) * Step), 0, Wide - 1)];
				R += C.R; G += C.G; B += C.B;
			}
			constexpr int32 N = Fine * Fine;
			Small[y * W + x] = FColor(uint8(R / N), uint8(G / N), uint8(B / N), 255);
		}
		/* Packing it takes longer than the rest, so another thread does that. */
		FModuleManager::Get().LoadModule(TEXT("ImageWrapper")); // Only this thread may load it.
		Packing = Async(EAsyncExecution::ThreadPool, [Small = MoveTemp(Small)]() -> std::vector<uint8_t> {
			TArray64<uint8> Png;
			if (!FImageUtils::CompressImage(Png, TEXT("png"), FImageView(Small.GetData(), W, H), 0) || Png.Num() >= 1000000) return {};
			return std::vector<uint8_t>(Png.GetData(), Png.GetData() + Png.Num());
		});
	}
	PosedAt = 0; // The next Tick goes on: not in the middle of drawing.
}

void URvEvening::Tick(double Seconds)
{
	if (!bPosing || (PosedAt > 0 && FPlatformTime::Seconds() - PosedAt < 0.5)) return;
	if (Shot.IsValid()) { UGameViewportClient::OnScreenshotCaptured().Remove(Shot); Shot.Reset(); }
	if (Packing.IsValid())
	{
		if (!Packing.IsReady()) return; // What comes now may save the game, with this picture.
		std::vector<uint8_t> Png = Packing.Get();
		Packing = {};
		FScopeLock Hold(&PictureLock);
		if (!Png.empty()) Picture = std::move(Png);
	}
	bPosing = false;
	TFunction<void()> Then = MoveTemp(AfterPose);
	AfterPose = nullptr;
	if (Then) Then();
}

void URvEvening::KeepPictures(const rvui::Sheet& Sheet)
{
	for (const rvui::Part& Part : Sheet.parts) for (const rvui::Row& Row : Part.rows) for (const rvui::Cell& Cell : Row.cells) if (Cell.picture)
		if (const std::vector<uint8_t>* Png = Game->PictureOf(Cell.key))
		{
			FScopeLock Hold(&PictureLock);
			if (SavePictures.size() > 20) SavePictures.clear();
			SavePictures[Cell.key] = *Png;
		}
}
std::vector<uint8_t> URvEvening::SavePicture(uint64 Key)
{
	FScopeLock Hold(&PictureLock);
	const auto Found = SavePictures.find(Key);
	return Found == SavePictures.end() ? std::vector<uint8_t>() : Found->second;
}
