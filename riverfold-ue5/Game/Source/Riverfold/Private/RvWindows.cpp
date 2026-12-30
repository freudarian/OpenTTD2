// The buttons for all windows, the main menu, the newspaper, and the names on the map. The windows themselves come from the library Ui: see RvSheets.cpp.
#include "RvPlayer.h"
#include "RvWorld.h"
#include "rvart/icon.h"
#include "rvart/bar.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "rv/tuning.h"
#include "rvui/music.h"
#include "rvui/own_music.h"
#include "rvui/game.h"
#include "rvui/places.h"

using namespace rv;

namespace
{
	const FLinearColor Back(0.02f, 0.03f, 0.03f, 0.86f), Ink(0.93f, 0.9f, 0.82f), Dim(0.93f, 0.9f, 0.82f, 0.65f), Gold(1, 0.68f, 0.25f), Bad(1, 0.3f, 0.2f), Well(0.45f, 0.85f, 0.4f);
	FString Str(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
	FString Cash(int64 Cents) { return Cents < 0 ? TEXT("- $ ") + Str(MoneyText(-Cents)) : TEXT("$ ") + Str(MoneyText(Cents)); }
	FString Count(int32 N) { return FString::FormatAsNumber(N); }
}

void ARvPlayer::OpenSheet(int32 New)
{
	if (New == 1001) { ShowMap(!bChart); return; }
	if (New >= RvCamera && New < RvCameraEnd) { CameraButton(New); return; }
	if (New != RvNoSheet && bUi) CloseUi();
	Sheet = New;
}

void ARvPlayer::ShowUi(rvui::Window Which, uint32 About, uint8 Kind, bool bToggle)
{
	if (!World->Now().Map) return; // The test region has no money and no towns.
	if (bToggle)
		if (const int32 Is = Panes.IndexOfByPredicate([&](const FPane& P) { return !P.bTool && P.Ask.window == Which && P.Ask.about == About && P.Ask.kind == Kind; }); Is >= 0) { ClosePane(Is); return; }
	rvui::Ask Next;
	Next.window = Which; Next.about = About; Next.kind = Kind;
	Next.company = 1; Next.player = 1;
	OpenUi(Next);
}

/** The question waits for a click on the land, as those of the windows do. */
void ARvPlayer::AskHere()
{
	if (!World->Now().Map) return;
	if (bUiAsked && UiAskedSlot < 0) { bUiAsked = false; return; } // The same button again: never mind.
	ChooseTool(RvLook);
	DropHand();
	rvui::Button Where;
	Where.input.need = rvui::Need::Place;
	Where.input.question = "What is here? Click on the land";
	Where.then = [](const rvui::Given& Given) { rvui::Ask From; From.company = 1; From.player = 1; return rvui::Go(rvui::HereAt(From, Given.place)); };
	UiAsked = Where; UiAskedSlot = -1; bUiAsked = true;
	UiTyped.Empty(); UiNumber = 0; UiArea.clear();
}

void ARvPlayer::WatchWorld()
{
	const auto Books = World->Now().Books;
	if (!Books || bTest) return;
	auto Come = [this](rvui::Window Which) { rvui::Ask Next; Next.window = Which; Next.company = 1; Next.player = 1; OpenUi(Next, -2); }; // -2: the tool stays in the hand.
	/* A page of the story that waits. When the player closes it without an answer, it stays in the window with the goals. */
	if (Books->StoryPage && int64(Books->StoryPage) != SeenStory) Come(rvui::Window::Page);
	SeenStory = Books->StoryPage;
	/* The result. A saved game from after the end does not show it again. */
	if (SeenEnd >= 0 && Books->End && int64(Books->End) != SeenEnd) { RvBestIsDue(); Come(rvui::Window::Final); }
	SeenEnd = Books->End;
}

/** What the player chose about news belongs to the player, so it is kept with the settings. */
static const std::vector<int32>& KeptNews(const std::vector<int32>* New = nullptr)
{
	static std::vector<int32> Kept;
	static bool bRead = false;
	if (New && *New != Kept)
	{
		Kept = *New; bRead = true;
		FString Text;
		for (const int32 Is : Kept) Text += FString::Printf(TEXT("%d "), Is);
		GConfig->SetString(TEXT("Riverfold"), TEXT("NewsWish"), *Text, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	if (!bRead)
	{
		bRead = true;
		FString Text;
		if (GConfig->GetString(TEXT("Riverfold"), TEXT("NewsWish"), Text, GGameUserSettingsIni))
		{
			TArray<FString> Parts;
			Text.ParseIntoArray(Parts, TEXT(" "));
			for (const FString& Part : Parts) if (Kept.size() < 64) Kept.push_back(FCString::Atoi(*Part));
		}
	}
	return Kept;
}

/** Fills in the choices about news when their window opens, and keeps them after each click in it. Null: only gives them to the newspaper. */
void ARvPlayer::KeepNews(rvui::Ask* Ask, bool bOpens)
{
	rvui::Ask Is;
	if (Ask && !bOpens) KeptNews(&Ask->filter);
	Is.window = rvui::Window::News;
	Is.filter = KeptNews();
	if (Ask) Ask->filter = Is.filter;
	World->ChooseNews(Is);
}

void ARvPlayer::GoTo(const FVector2D& Place, double Far)
{
	WantedFocus = FVector(Place, 0);
	WantedDistance = FMath::Min(WantedDistance, Far);
	bFollow = false;
}

/** The saved games on disk, newest first. Looked up again every two seconds while their window is open. */
struct FRvSaved { FString Name; FDateTime When; };
static TArray<FRvSaved> GSaved;
static double GSavedAt = -10;
static const TArray<FRvSaved>& SavedGames()
{
	if (FPlatformTime::Seconds() - GSavedAt < 2) return GSaved;
	GSavedAt = FPlatformTime::Seconds();
	GSaved.Reset();
	const FString Folder = FPaths::ProjectSavedDir() / TEXT("SaveGames");
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Folder / TEXT("*.riverfold")), true, false);
	for (const FString& F : Files) GSaved.Add({FPaths::GetBaseFilename(F), IFileManager::Get().GetTimeStamp(*(Folder / F))});
	GSaved.Sort([](const FRvSaved& A, const FRvSaved& B) { return A.When > B.When; });
	return GSaved;
}

void ARvPlayer::PressSheet(const FRvButton& B)
{
	switch (B.Act)
	{
		case ERvAct::Sheet: OpenSheet(Sheet == B.Value ? int32(RvNoSheet) : B.Value); break;
		case ERvAct::Town: ShowUi(rvui::Window::Town, B.Value); break;
		case ERvAct::Station: ShowUi(rvui::Window::Station, B.Value); break;
		case ERvAct::Show: if (B.Value == int32(rvui::Window::Here)) AskHere(); else ShowUi(rvui::Window(B.Value), 0, 0, true); break;
		case ERvAct::Pace: World->Pace = B.Value; break;
		case ERvAct::Menu:
			GSavedAt = -10;
			if (B.Value == 0)
			{
				/* The world behind the menu is that saved game already, and nothing has moved in it: go straight in. */
				const bool bHere = bUntouched && SavedGames().Num() && World->LoadedFrom == SavedGames()[0].Name;
				bMenu = false;
				if (!bHere && (!SavedGames().Num() || !ARvWorld::Load(this, SavedGames()[0].Name))) Tell(TEXT("There is no saved game yet."), false);
			}
			else if (B.Value == 1) { bMenu = false; OpenSheet(RvNew); }
			else if (B.Value == 2) { bMenu = false; OpenSheet(RvGame); }
			else if (B.Value == 3)
			{
				/* Save and quit: the game closes when the file is written. Where nothing can be saved, it closes at once. */
				if (World->Save(TEXT("last game"))) { World->bQuitWhenSaved = true; Tell(TEXT("Saving, then the game closes..."), true); }
				else FGenericPlatformMisc::RequestExit(false);
			}
			else if (B.Value == 5) FGenericPlatformMisc::RequestExit(false);
			else if (B.Value == 4) bMenu = false;
			else if (B.Value >= 6 && B.Value <= 8) ShowShelf(B.Value == 6 ? rvui::Window::Languages : B.Value == 7 ? rvui::Window::AddOns : rvui::Window::Settings); // The last two are for the next game.
			else if (B.Value == 9) { bMenu = true; OpenSheet(RvNoSheet); }
			break;
		case ERvAct::NewSet:
		{
			const int32 Is = B.Value & 0xFFFFF;
			switch (B.Value >> 20)
			{
				case 0: Fresh.Size = Is; break;
				case 1: Fresh.Relief = Is; break;
				case 2: Fresh.Climate = Is; break;
				case 3: Fresh.Year = FMath::Clamp(Is, 1850, 2050); break;
				case 4: Fresh.Rivals = FMath::Clamp(Is, 0, 7); break;
				case 5: Fresh.Skill = Is; break;
				case 6: Fresh.bCreative = Is != 0; break;
				default: Fresh.Seed = FMath::RandRange(1, 99999);
			}
			/* The window with all rules may be open beside it. */
			ShelfRules(true);
			for (int32 i = 0; i < Panes.Num(); i++) if (Panes[i].bShelf) SendUi(i);
			break;
		}
		case ERvAct::NewStart: Tell(TEXT("Making the world..."), true); ARvWorld::StartNew(this, Fresh); break;
		case ERvAct::Loud:
			if ((B.Value & 15) == 6) { GRvTaste.music_loud = FMath::Clamp(B.Value >> 4, 0, 10); GRvTaste.mute = false; }
			else if ((B.Value & 15) == 7) GRvTaste.music = !GRvTaste.music;
			else if ((B.Value & 15) == 8) RvJukebox().Skip();
			else GRvLoud[B.Value & 15] = FMath::Clamp(B.Value >> 4, 0, 10);
			RvKeepLoud(true);
			break;
		case ERvAct::Music:
			/* The small player: back, play or pause, next, mute, softer, louder, and open or closed. */
			if (B.Value == 1) RvJukebox().Back();
			else if (B.Value == 2) { if (!GRvTaste.music) { GRvTaste.music = true; RvJukebox().Pause(false); } else RvJukebox().Pause(!RvJukebox().Paused()); }
			else if (B.Value == 3) RvJukebox().Skip();
			else if (B.Value == 4) GRvTaste.mute = !GRvTaste.mute;
			else if (B.Value == 5 || B.Value == 6) { GRvTaste.music_loud = FMath::Clamp(GRvTaste.music_loud + (B.Value == 6 ? 1 : -1), 0, 10); GRvTaste.mute = false; }
			else if (B.Value == 7) bMusic = !bMusic;
			else if (B.Value >= 10 && B.Value < 13) { GRvTaste.from = rvui::MusicFrom(B.Value - 10); RvJukebox().Skip(); }
			else if (B.Value == 9) FPlatformProcess::ExploreFolder(RvOwnMusic()->Folder().c_str());
			if (B.Value == 2 || B.Value == 5 || B.Value == 6 || B.Value >= 10) RvKeepLoud(true);
			break;
		case ERvAct::StationSet:
			/* The buttons of the station tool: a length, a number of tracks, the side, and a turn. */
			if (B.Value >= 100) StationLong = B.Value;
			else if (B.Value == 20) bOther = !bOther;
			else if (B.Value == 21) StationTurn = FMath::Fmod(StationTurn + 15, 180.0);
			else Tracks = FMath::Clamp(B.Value, 1, 12);
			break;
		case ERvAct::SaveNew:
		{
			/* Named after the company and the day in the game, so that the list reads like a diary. */
			FString Name = FString(UTF8_TO_TCHAR(World->Now().Company.c_str())) + TEXT(", ") + FString(UTF8_TO_TCHAR(TextOf(World->Now().Date).c_str()));
			for (const TCHAR* Bad = TEXT("\\/:*?\"<>|"); *Bad; Bad++) Name.ReplaceCharInline(*Bad, TEXT(' '));
			if (World->Save(Name)) Tell(TEXT("Saving..."), true); else Tell(TEXT("The test region cannot be saved"), false);
			GSavedAt = -10;
			break;
		}
		case ERvAct::LoadSave:
			GSavedAt = -10;
			if (!SavedGames().IsValidIndex(B.Value) || !ARvWorld::Load(this, SavedGames()[B.Value].Name)) Tell(TEXT("That saved game is gone."), false);
			break;
		case ERvAct::ClosePage: Paper.reset(); World->ClosePage(); break;
		case ERvAct::PagePlace: if (Paper) GoTo(FVector2D(Paper->x, Paper->y) / 1000, 500); break;
		default: break;
	}
}

TArray<FString> ARvHud::Wrap(const FString& Text, float Wide, UFont* Font, float Scale)
{
	TArray<FString> Words, Lines;
	RvSay(Text).ParseIntoArray(Words, TEXT(" ")); // The whole sentence in the language of the player, and after that its pieces as they are.
	FString Line;
	for (const FString& Word : Words)
	{
		const FString Longer = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		float W = 0, H = 0;
		GetTextSize(RvAsIs(Longer), W, H, Font, Scale);
		if (W > Wide && !Line.IsEmpty()) { Lines.Add(RvAsIs(Line)); Line = Word; } else Line = Longer;
	}
	if (!Line.IsEmpty()) Lines.Add(RvAsIs(Line));
	return Lines;
}

/** Below the money: one button for each window. */
void ARvHud::DrawMenu(ARvPlayer& P, float S)
{
	if (!P.World->Now().Map) return;
	/* Pause and the speed of the game, beside the date. */
	{
		float Px = Canvas->ClipX / 2 + 300 * S;
		Ledge(Px, 14 * S, 161 * S, S, 0.62f);
		const TTuple<art::Icon, FString, int32> Paces[] = {{art::Icon::Pause, RvWithKey(TEXT("Pause"), rvui::Deed::Pause), 0}, {art::Icon::Play, FString(TEXT("Normal speed")), 1}, {art::Icon::Fast, RvWithKey(TEXT("Fast"), rvui::Deed::Faster), 2}, {art::Icon::Fastest, RvWithKey(TEXT("Fastest"), rvui::Deed::Faster), 4}};
		for (const auto& [Sign, Tip, Pace] : Paces) TopButton(P, int32(art::Scene::Time), int32(Sign), Tip, Px, 14 * S, S, ERvAct::Pace, Pace, FMath::RoundToInt(P.World->Pace) == Pace, true);
		Px += 10 * S;
		Ledge(Px, 14 * S, 38 * S, S, 0.62f);
		TopButton(P, int32(art::Scene::Land), int32(art::Icon::Camera), TEXT("Camera: pictures, small views, what to see"), Px, 14 * S, S, ERvAct::Sheet, RvCamera, P.EyesReady(0), true);
	}
	if (P.bMenu)
	{
		/* The main menu, over the world that goes on behind it. */
		const float Mw = 300 * S, Mh = 390 * S, Mx = (Canvas->ClipX - Mw) / 2, My = (Canvas->ClipY - Mh) / 2;
		DrawRect(FLinearColor(0, 0, 0, 0.35f), 0, 0, Canvas->ClipX, Canvas->ClipY);
		DrawRect(Back, Mx, My, Mw, Mh);
		DrawText(TEXT("Riverfold"), Gold, Mx + 28 * S, My + 22 * S, GEngine->GetMediumFont(), 2.6f * S);
		const TCHAR* Lines[] = {TEXT("Continue the last save"), TEXT("New game"), TEXT("Sound, music and saved games"), TEXT("Save and quit"), TEXT("Back to the game"), TEXT("Quit without saving"), TEXT("Language")};
		const int32 Order[] = {0, 1, 2, 6, 4, 3, 5};
		for (int32 i = 0; i < 7; i++)
		{
			float Bx = Mx + 28 * S;
			const float By = My + (88 + i * 40 + (i >= 5 ? 12 : 0)) * S;
			if (Order[i] == 6) { Icon(int32(art::Icon::Language), Bx, By + 2 * S, 26 * S); Bx += 32 * S; } // Also for who cannot read the word.
			Button(P, Lines[Order[i]], Bx, By, S * 1.25f, ERvAct::Menu, Order[i], Order[i] == 6 && P.Shows(rvui::Window::Languages), true);
		}
		return;
	}
	/* One button for each window that a player needs often. All others open from these. */
	struct FTop { art::Scene Land; art::Icon Sign; const TCHAR* Name; rvui::Deed Deed; rvui::Window Which; };
	using enum rvui::Window;
	static const FTop Tops[] = {
		{art::Scene::Rails, art::Icon::Train, TEXT("All vehicles"), rvui::Deed::Vehicles, Fleet},
		{art::Scene::Town, art::Icon::Headquarters, TEXT("Your company: loan, colours, headquarters"), rvui::Deed::Company, Company},
		{art::Scene::Desk, art::Icon::Money, TEXT("Income and costs"), rvui::Deed::Money, rvui::Window::Books},
		{art::Scene::Town, art::Icon::Towns, TEXT("Towns"), rvui::Deed::Towns, Towns},
		{art::Scene::Town, art::Icon::Industries, TEXT("Industries"), rvui::Deed::Industries, Industries},
		{art::Scene::Town, art::Icon::Station, TEXT("Stations"), rvui::Deed::Stations, Stations},
		{art::Scene::Desk, art::Icon::News, TEXT("News"), rvui::Deed::News, News},
		{art::Scene::Town, art::Icon::Companies, TEXT("All companies"), rvui::Deed::League, League},
		{art::Scene::Land, art::Icon::Info, TEXT("What is here?"), rvui::Deed::Here, Here}};
	const int32 Count = 2 + UE_ARRAY_COUNT(Tops);
	float X = Canvas->ClipX / 2 - (573 + (Count - 9) * 41) * S; // Its right end stays beside the money.
	Ledge(X, 14 * S, (Count * 41 - 3) * S, S, 0.62f);
	TopButton(P, int32(art::Scene::Land), int32(art::Icon::Map), RvWithKey(TEXT("Map"), rvui::Deed::Map), X, 14 * S, S, ERvAct::Sheet, 1001, P.bChart, true);
	for (const FTop& T : Tops) TopButton(P, int32(T.Land), int32(T.Sign), RvWithKey(T.Name, T.Deed), X, 14 * S, S, ERvAct::Show, int32(T.Which), T.Which == Here ? P.bUiAsked && P.UiAskedSlot < 0 : P.Shows(T.Which), true);
	TopButton(P, int32(art::Scene::Desk), int32(art::Icon::Game), TEXT("Game: sound, music, settings and saved games"), X, 14 * S, S, ERvAct::Sheet, RvGame, P.Sheet == RvGame, true);
}

/** Names of towns and stations. A click opens their window. */
void ARvHud::DrawNames(ARvPlayer& P, float S)
{
	const FRvMoment& Now = P.World->Now();
	if (!P.bNames || !Now.Books || !Now.Infos || P.IsTravelling()) return;
	UFont* Font = GEngine->GetMediumFont();
	const FVector Eye = P.World->ViewPoint;
	TArray<FBox2D> Taken;
	auto Name = [&](const FString& Text, const FVector2D& Place, double Up, float Size, const FLinearColor& Colour, ERvAct Act, uint32 Id) {
		const FVector Q = Project(FVector(Place, P.World->Surface(Place.X, Place.Y) + Up) * 100);
		if (Q.Z <= 0 || Q.X < 0 || Q.Y < 95 * S || Q.X > Canvas->ClipX || Q.Y > Canvas->ClipY - 125 * S) return;
		float W = 0, H = 0;
		GetTextSize(Text, W, H, Font, Size);
		const FBox2D Box(FVector2D(Q.X - W / 2 - 7 * S, Q.Y - H / 2 - 3 * S), FVector2D(Q.X + W / 2 + 7 * S, Q.Y + H / 2 + 3 * S));
		for (const FBox2D& B : Taken) if (B.Intersect(Box)) return;
		Taken.Add(Box);
		DrawRect(FLinearColor(0.02f, 0.03f, 0.03f, 0.5f), Box.Min.X, Box.Min.Y, Box.GetSize().X, Box.GetSize().Y);
		DrawText(Text, Colour, Q.X - W / 2, Q.Y - H / 2, Font, Size);
		if (P.Tool == RvLook) P.Buttons.Add({Box, Act, int32(Id)});
	};
	/* The largest towns first: a smaller one gives way. */
	if (GRvTaste.tags[size_t(rvui::Tag::Towns)]) for (const FRvTownInfo& T : Now.Books->Towns)
		if (const double Far = FVector::Dist(Eye, FVector(T.Place, 0)); Far > 350 && Far < 5000 + T.People * 14.0) Name(RvAsIs(T.Name + TEXT("  ") + RvStyled(Count(T.People))), T.Place, 45, S, Ink, ERvAct::Town, T.Id);
	if (GRvTaste.tags[size_t(rvui::Tag::Stations)]) for (const FRvStationInfo& T : Now.Infos->Stations)
		if (const double Far = FVector::Dist(Eye, FVector(T.Place, 0)); T.Company == 1 && Far > 120 && Far < 4500) Name(T.Name, T.Place, 22, 0.95f * S, Gold, ERvAct::Station, T.Id);
}

void ARvHud::DrawSheet(ARvPlayer& P, float S)
{
	const FRvMoment& Now = P.World->Now();
	if (!Now.Books) return;
	UFont* Font = GEngine->GetMediumFont();
	const float W = 640 * S, Left = 14 * S, X = Left + 14 * S, Top = 52 * S;
	float Y = Top + 9 * S;
	auto Say = [&](const FString& T, const FLinearColor& C, float Dx = 0, float Size = 1) { DrawText(T, C, X + Dx * S, Y, Font, Size * S); };
	auto Open = [&](const FString& Title, float High) {
		P.Window = FBox2D(FVector2D(Left, Top), FVector2D(Left + W, Top + High * S));
		DrawRect(Back, Left, Top, W, High * S);
		float A = Left + W - 32 * S;
		Button(P, TEXT("x"), A, Top + 7 * S, S, ERvAct::Close, 0, false, true);
		Say(Title, Gold, 0, 1.25f);
		Y += 38 * S;
	};

	switch (P.Sheet)
	{
		case RvNew:
		{
			Open(TEXT("New game"), 360);
			auto Row = [&](const TCHAR* Title, int32 Field, int32 Now, std::initializer_list<TPair<const TCHAR*, int32>> Picks) {
				Say(Title, Ink);
				float Bx = X + 110 * S;
				for (const auto& [Name, Is] : Picks) Button(P, Name, Bx, Y - 3 * S, S, ERvAct::NewSet, Field << 20 | Is, Now == Is, true);
				Y += 30 * S;
			};
			auto Count = [&](const TCHAR* Title, int32 Field, int32 Now, int32 Step, const FString& Shown) {
				Say(Title, Ink);
				float Bx = X + 110 * S;
				Button(P, TEXT("-"), Bx, Y - 3 * S, S, ERvAct::NewSet, Field << 20 | FMath::Max(0, Now - Step), false, true);
				DrawText(Shown, Gold, Bx + 6 * S, Y, Font, S);
				Bx += 60 * S;
				Button(P, TEXT("+"), Bx, Y - 3 * S, S, ERvAct::NewSet, Field << 20 | (Now + Step), false, true);
				Y += 30 * S;
			};
			Row(TEXT("Size"), 0, P.Fresh.Size, {{TEXT("4 km"), 4}, {TEXT("8 km"), 8}, {TEXT("16 km"), 16}, {TEXT("32 km"), 32}});
			Row(TEXT("Land"), 1, P.Fresh.Relief, {{TEXT("Flat"), 0}, {TEXT("Hills"), 1}, {TEXT("Mountains"), 2}, {TEXT("High mountains"), 3}});
			Row(TEXT("Climate"), 2, P.Fresh.Climate, {{TEXT("Mild"), 0}, {TEXT("North, with snow"), 1}, {TEXT("South, with desert"), 2}, {TEXT("Toy land"), 3}});
			Count(TEXT("Start year"), 3, P.Fresh.Year, 10, FString::FromInt(P.Fresh.Year));
			Count(TEXT("Rivals"), 4, P.Fresh.Rivals, 1, FString::FromInt(P.Fresh.Rivals));
			Row(TEXT("Rivals are"), 5, P.Fresh.Skill, {{TEXT("Easy"), 0}, {TEXT("Normal"), 1}, {TEXT("Hard"), 2}});
			Row(TEXT("Money"), 6, P.Fresh.bCreative ? 1 : 0, {{TEXT("Counts"), 0}, {TEXT("Free building"), 1}});
			{
				Say(TEXT("More"), Ink);
				float Mx = X + 110 * S;
				const int32 Count = RvAddOnCount();
				Button(P, Count ? FString::Printf(TEXT("Add-ons: %d"), Count) : FString(TEXT("Add-ons")), Mx, Y - 3 * S, S, ERvAct::Menu, 7, P.Shows(rvui::Window::AddOns), true);
				Button(P, TEXT("All rules"), Mx, Y - 3 * S, S, ERvAct::Menu, 8, P.Shows(rvui::Window::Settings), true);
				Y += 30 * S;
			}
			Say(FString::Printf(TEXT("World number %d"), P.Fresh.Seed), Ink);
			float Bx = X + 170 * S;
			Button(P, TEXT("Another"), Bx, Y - 3 * S, S, ERvAct::NewSet, 7 << 20, false, true);
			Y += 40 * S;
			float Sx = X;
			Button(P, TEXT("Start"), Sx, Y, S * 1.25f, ERvAct::NewStart, 0, true, true);
			DrawText(P.Fresh.Size >= 32 ? TEXT("A large world takes a while to make.") : TEXT(""), Dim, Sx + 10 * S, Y + 6 * S, Font, 0.9f * S);
			break;
		}
		case RvGame:
		{
			const TArray<FRvSaved>& Saved = SavedGames();
			const int32 Num = FMath::Min(10, Saved.Num());
			Open(TEXT("Game"), 464 + FMath::Max(1, Num) * 28);
			Say(TEXT("Sound and music"), Gold, 0, 1.05f);
			Say(TEXT("Works at once and is remembered."), Dim, 170, 0.9f);
			Y += 26 * S;
			const TCHAR* Groups[] = {TEXT("Everything"), TEXT("Vehicles"), TEXT("Stations and towns"), TEXT("Weather and nature"), TEXT("News and warnings"), TEXT("Building")};
			for (int32 g = 0; g < 6; g++)
			{
				static const art::Icon Pictures[] = {art::Icon::Sound, art::Icon::Train, art::Icon::Towns, art::Icon::Rain, art::Icon::News, art::Icon::Remove};
				Icon(int32(Pictures[g]), X, Y - 4 * S, 22 * S);
				Say(Groups[g], Ink, 28);
				float Bx = X + 170 * S;
				Button(P, TEXT("-"), Bx, Y - 3 * S, S, ERvAct::Loud, g | (GRvLoud[g] - 1) << 4, false, GRvLoud[g] > 0);
				for (int32 i = 0; i < 10; i++) DrawRect(i < GRvLoud[g] ? Gold : Dim * 0.5f, Bx + i * 13 * S, Y + (9 - i) * 0.9f * S, 10 * S, (7 + i * 0.9f) * S);
				Bx += 136 * S;
				Button(P, TEXT("+"), Bx, Y - 3 * S, S, ERvAct::Loud, g | (GRvLoud[g] + 1) << 4, false, GRvLoud[g] < 10);
				Y += (g ? 26 : 32) * S;
			}
			{
				/* The music: softer and louder, on and off, and the next song. */
				Icon(int32(art::Icon::Music), X, Y - 4 * S, 22 * S);
				Say(TEXT("Music"), Ink, 28);
				float Bx = X + 170 * S;
				Button(P, TEXT("-"), Bx, Y - 3 * S, S, ERvAct::Loud, 6 | (GRvTaste.music_loud - 1) << 4, false, GRvTaste.music_loud > 0);
				for (int32 i = 0; i < 10; i++) DrawRect(i < GRvTaste.music_loud && GRvTaste.music ? Gold : Dim * 0.5f, Bx + i * 13 * S, Y + (9 - i) * 0.9f * S, 10 * S, (7 + i * 0.9f) * S);
				Bx += 136 * S;
				Button(P, TEXT("+"), Bx, Y - 3 * S, S, ERvAct::Loud, 6 | (GRvTaste.music_loud + 1) << 4, false, GRvTaste.music_loud < 10);
				Button(P, GRvTaste.music ? TEXT("On") : TEXT("Off"), Bx, Y - 3 * S, S, ERvAct::Loud, 7, GRvTaste.music, true);
				Button(P, TEXT("Next song"), Bx, Y - 3 * S, S, ERvAct::Loud, 8, false, GRvTaste.music);
				Y += 30 * S;
			}
			Y += 10 * S;
			Say(TEXT("As you like it"), Gold, 0, 1.05f);
			{
				float Bx = X + 170 * S;
				Button(P, RvWithKey(TEXT("Keys"), rvui::Deed::Help), Bx, Y - 3 * S, S, ERvAct::Show, int32(rvui::Window::Keys), false, true);
				Button(P, RvWithKey(TEXT("Mouse, money, units and rules"), rvui::Deed::Settings), Bx, Y - 3 * S, S, ERvAct::Show, int32(rvui::Window::Settings), false, true);
				Button(P, TEXT("Language"), Bx, Y - 3 * S, S, ERvAct::Menu, 6, false, true);
			}
			Y += 34 * S;
			Say(TEXT("This game"), Gold, 0, 1.05f);
			{
				float Bx = X + 170 * S;
				Button(P, RvWithKey(TEXT("Goals"), rvui::Deed::Goals), Bx, Y - 3 * S, S, ERvAct::Show, int32(rvui::Window::Story), false, true);
				Button(P, TEXT("Rivals"), Bx, Y - 3 * S, S, ERvAct::Show, int32(rvui::Window::Rivals), false, true);
				Button(P, TEXT("Creative"), Bx, Y - 3 * S, S, ERvAct::Show, int32(rvui::Window::Creative), false, true);
				Button(P, TEXT("Scenario editor"), Bx, Y - 3 * S, S, ERvAct::Show, int32(rvui::Window::Scenario), false, true);
				Bx = X + 170 * S; Y += 30 * S;
				Button(P, TEXT("Scripts"), Bx, Y - 3 * S, S, ERvAct::Show, int32(rvui::Window::Scripts), false, true);
				Button(P, TEXT("Add-ons"), Bx, Y - 3 * S, S, ERvAct::Show, int32(rvui::Window::AddOns), false, true); // Those of this game: they are chosen before it begins.
			}
			Y += 40 * S;
			Say(TEXT("Saved games"), Gold, 0, 1.05f);
			float Sx = X + 170 * S;
			Button(P, TEXT("Save now"), Sx, Y - 3 * S, S, ERvAct::SaveNew, 0, false, true);
			Button(P, TEXT("New game"), Sx, Y - 3 * S, S, ERvAct::Sheet, RvNew, false, true);
			Button(P, TEXT("Main menu"), Sx, Y - 3 * S, S, ERvAct::Menu, 9, false, true);
			Y += 30 * S;
			if (!Num) Say(FString::Printf(TEXT("None yet. %s saves quickly and %s brings that one back."), *RvKeyText(rvui::Deed::Save), *RvKeyText(rvui::Deed::Load)), Dim);
			for (int32 i = 0; i < Num; i++)
			{
				float Bx = X;
				Button(P, Saved[i].Name.Left(44), Bx, Y, S, ERvAct::LoadSave, i, false, true);
				const FDateTime Local = Saved[i].When + (FDateTime::Now() - FDateTime::UtcNow());
				DrawText(Local.ToString(TEXT("%d-%m-%Y  %H:%M")), Dim, FMath::Max(Bx + 8 * S, X + 330 * S), Y + 4 * S, Font, 0.9f * S);
				Y += 28 * S;
			}
			break;
		}
	}
}

/** A page of the newspaper at the right. It goes away by itself. */
void ARvHud::DrawPaper(ARvPlayer& P, float S)
{
	const double Now = FPlatformTime::Seconds();
	if (!P.Paper)
	{
		P.Paper = P.World->NextPage();
		if (P.Paper) P.PaperUntil = Now + FMath::Max(6.0, P.Paper->seconds);
	}
	if (!P.Paper) return;
	if (Now > P.PaperUntil) { P.Paper.reset(); return; }
	UFont* Font = GEngine->GetMediumFont();
	const FLinearColor Print(0.05f, 0.04f, 0.03f);
	const float W = 460 * S, X = Canvas->ClipX - W - 14 * S;
	const TArray<FString> Head = Wrap(RvOwn(Str(P.Paper->headline)), W - 40 * S, Font, 1.6f * S), Lines = Wrap(RvOwn(Str(P.Paper->text)), W - 40 * S, Font, 1.05f * S);
	const float High = (128 + Head.Num() * 31 + Lines.Num() * 22) * S;
	float Y = Canvas->ClipY - 130 * S - High;
	auto Middle = [&](const FString& T, float Size) { float Tw = 0, Th = 0; GetTextSize(T, Tw, Th, Font, Size * S); DrawText(T, Print, X + (W - Tw) / 2, Y, Font, Size * S); };
	const FBox2D Page(FVector2D(X, Y), FVector2D(X + W, Y + High));
	DrawRect(FLinearColor(0, 0, 0, 0.4f), X + 5 * S, Y + 5 * S, W, High);
	DrawRect(FLinearColor(0.80f, 0.75f, 0.62f), X, Y, W, High);
	Y += 10 * S;
	Middle(Str(P.Paper->paper), 1.5f);
	Y += 32 * S;
	DrawRect(Print, X + 16 * S, Y, W - 32 * S, 2 * S);
	Y += 4 * S;
	Middle(RvOwn(Str(P.Paper->date)), 0.9f);
	Y += 20 * S;
	DrawRect(Print, X + 16 * S, Y, W - 32 * S, 1 * S);
	Y += 10 * S;
	for (const FString& L : Head) { Middle(L, 1.6f); Y += 31 * S; }
	for (const FString& L : Lines) { DrawText(L, Print, X + 20 * S, Y, Font, 1.05f * S); Y += 22 * S; }
	Y += 9 * S;
	float Bx = X + 20 * S;
	if (P.Paper->has_place) Button(P, TEXT("Show"), Bx, Y, S, ERvAct::PagePlace, 0, true, true);
	Button(P, TEXT("Close"), Bx, Y, S, ERvAct::ClosePage, 0, true, true);
}

/** Pictures of the windows, with -RvShots -RvSheets. */
void ARvPlayer::ShootSheets(float Delta)
{
	static const TCHAR* Names[] = {TEXT("1-money"), TEXT("2-towns"), TEXT("3-town"), TEXT("4-industries"), TEXT("5-industry"), TEXT("6-stations"), TEXT("7-news"), TEXT("8-names"), TEXT("9-paper")};
	const int32 Count = UE_ARRAY_COUNT(Names);
	const auto Books = World->Now().Books;
	if (TestWait == 0)
	{
		CloseUi(); // One window in each picture.
		auto Log = [](const TCHAR* What, bool bOk) { UE_LOG(LogTemp, Display, TEXT("Riverfold windows: %s %s"), What, bOk ? TEXT("ok") : TEXT("FAILED")); };
		switch (Shot)
		{
			case 0:
			{
				if (FParse::Param(FCommandLine::Get(), TEXT("RvFresh"))) { ShowUi(rvui::Window::Company); break; } // A fresh world has no place that is known to fit the test lines.
				if (!StageLines()) { FGenericPlatformMisc::RequestExit(false); return; }
				const FString Why = StageTrains();
				Log(*(TEXT("two trains ") + Why), Why.IsEmpty());
				World->Do(TrainCommand{RunTrain{StageTrain[0], true}});
				const int32 Start = World->Now().Day;
				Log(TEXT("half a year passes"), HurryUntil([&] { return World->Now().Day > Start + 190; }, 12000));
				ShowUi(rvui::Window::Company);
				break;
			}
			case 1: if (FParse::Param(FCommandLine::Get(), TEXT("RvFresh"))) OpenSheet(RvNew); else ShowUi(rvui::Window::Towns); break;
			case 2: if (Books && Books->Towns.Num()) ShowUi(rvui::Window::Town, Books->Towns[0].Id); break;
			case 3: ShowUi(rvui::Window::Industries); break;
			case 4:
			{
				if (const auto& Sites = World->Now().Sites; Sites && Sites->size()) ShowUi(rvui::Window::Industry, Sites->front()->id);
				break;
			}
			case 5: ShowUi(rvui::Window::Stations); break;
			case 6: ShowUi(rvui::Window::News); break;
			case 7: ShowUi(rvui::Window::League); bChart = true; World->WantChart(true); break;
			case 8:
			{
				Page Sheet;
				Sheet.paper = "The Riverfold Lantern"; Sheet.date = TextOf(World->Now().Date);
				Sheet.headline = "First train arrives!"; Sheet.text = "Citizens celebrate. The first train of the company has arrived at the station, and many people came to see it.";
				Sheet.seconds = 60; Sheet.has_place = true;
				Paper = Sheet;
				PaperUntil = FPlatformTime::Seconds() + 60;
				bChart = false; World->WantChart(false);
				OpenSheet(RvGame);
				break;
			}
		}
	}
	bShowPanels = true;
	const Vec2 Home = World->Home();
	const bool bFar = Shot >= 7;
	Focus = WantedFocus = FVector(Home.x, Home.y, 0);
	Distance = WantedDistance = bFar ? 2600 : 900;
	Yaw = WantedYaw = -60;
	Pitch = WantedPitch = bFar ? -50 : -38;
	FocusHeight = World->Surface(Home.x, Home.y);
	/* With -RvZoom: the same place from close to as far as the wheel goes, to see that nothing changes with the distance. */
	if (static const bool bZoom = FParse::Param(FCommandLine::Get(), TEXT("RvZoom")); bZoom)
	{
		static const double Far[] = {60, 220, 700, 2000, 5000, 11000, 20000, 32000, 32000};
		Distance = WantedDistance = Far[FMath::Clamp(Shot, 0, 8)];
		Pitch = WantedPitch = Shot == 8 ? -85 : -42;
		Sheet = RvNoSheet; bChart = false;
	}
	/* With -RvUi: the list of vehicles of the library Ui, sorted and filtered in some ways. */
	if (static const bool bList = FParse::Param(FCommandLine::Get(), TEXT("RvUi")); bList && TestWait < 0.05)
	{
		rvui::Ask Fleet;
		Fleet.window = rvui::Window::Fleet;
		if (Shot == 1) { Fleet.sort = 2; Fleet.down = true; }
		if (Shot == 2) Fleet.kind = uint8(rvui::Kind::Train);
		if (Shot == 3) Fleet.find = "2";
		OpenUi(Fleet);
		if (Shot == 4 && !UiNeeds.empty()) PressUi(-1);
		if (Shot >= 5)
		{
			/* Two and three windows at once: the orders of the first vehicle, and the tool that adds stops. */
			rvui::Ask Orders;
			Orders.window = rvui::Window::Orders;
			if (World->Now().Fleet.Num()) { Orders.kind = uint8(rvui::Kind::Train); Orders.about = World->Now().Fleet[0].Id; }
			else for (const FRvRoadView& V : World->Now().Wheels) if (!V.bCar && V.Company == 1) { Orders.kind = uint8(rvui::Kind::Road); Orders.about = V.Id; break; }
			OpenUi(Orders, -2);
			if (Shot >= 6) { rvui::Ask Add = Orders; Add.window = rvui::Window::AddOrders; Add.other = 1; OpenUi(Add, -2); }
		}
	}
	/* With -RvFall: one snowfall from before it begins until after it has melted, each moment from near and from far. */
	static const bool bFall = FParse::Param(FCommandLine::Get(), TEXT("RvFall"));
	if (bFall)
	{
		static double From = -1, Until = -1, Start = 0;
		if (From < 0 && World->NextSnowfall(Home, From, Until)) Start = World->Now().Tick * World::STEP;
		if (From >= 0 && Shot == 0 && TestWait < 0.1) UE_LOG(LogTemp, Display, TEXT("Riverfold snowfall: lies here from %.0f to %.0f seconds"), From, Until);
		static const double Part[] = {-0.25, 0.04, 0.5, 0.96, 1.3};
		if (From >= 0) World->SkyShift = Start + From + (Until - From) * Part[FMath::Clamp(Shot / 2, 0, 4)] - World->Now().Tick * World::STEP; // The weather stands still at that moment.
		Distance = WantedDistance = Shot % 2 ? 32000 : 500;
		Pitch = WantedPitch = -42;
		Sheet = RvNoSheet; bChart = false;
	}
	PlaceCamera(0);
	TestWait += Delta;
	Settled = World->IsComplete() ? Settled + 1 : 0;
	if (TestWait < 1000 && TestWait > (bFall ? 6 : 2.5) && (Settled > 20 || TestWait > 12))
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / (TestName + Names[Shot] + TEXT(".png")), true, false);
		TestWait = 1000;
	}
	if (TestWait > 1000.5) { TestWait = 0; Settled = 0; if (++Shot >= Count) { Shot = Count - 1; FGenericPlatformMisc::RequestExit(false); } }
}

/** The small music player in the lower right corner: what plays, back, pause, next, mute and the volume. Closed, it is one button. */
void ARvHud::DrawMusic(ARvPlayer& P, float S)
{
	UFont* Font = GEngine->GetMediumFont();
	const std::vector<Song>& All = Songs();
	const rvui::Taste& T = GRvTaste;
	const rvui::OwnSong* Own = rvui::OwnOf(T, T.song);
	const bool bPlays = T.music && T.song >= 0 && (Own || T.song < int32(All.size()));
	/* Names from a file of the player are a stranger's words: drawn as plain text, as everything here. */
	const FString Name = !bPlays ? FString() : Own ? FString(UTF8_TO_TCHAR(Own->title.c_str())) : FString(UTF8_TO_TCHAR(All[T.song].Name().c_str()));
	const FString Artist = !bPlays ? FString() : Own ? FString(UTF8_TO_TCHAR(Own->artist.c_str())) : FString(UTF8_TO_TCHAR(All[T.song].Artist().c_str()));
	const int32 Mine = T.mine ? T.mine->Count() : 0;
	const float Edge = 12 * S;
	if (!P.bMusic)
	{
		float X = Canvas->ClipX - Edge - 34 * S;
		const float Y = Canvas->ClipY - Edge - 34 * S;
		/* The song that has just begun, for a moment: only its name and who plays it. */
		if (!P.bMenu && !P.bTest && FPlatformTime::Seconds() < P.SongUntil)
		{
			float Tw = 0, Th = 0;
			GetTextSize(P.SongShown, Tw, Th, Font, 0.95f * S);
			DrawRect(Back, X - Tw - 22 * S, Y - 4 * S, Tw + 18 * S, 42 * S);
			DrawText(P.SongShown, Ink, X - Tw - 13 * S, Y + 8 * S, Font, 0.95f * S);
		}
		DrawRect(Back, X - 4 * S, Y - 4 * S, 42 * S, 42 * S);
		IconButton(P, int32(T.mute || !T.music ? art::Icon::Mute : art::Icon::Music), bPlays ? TEXT("Music: ") + Name : FString(TEXT("Music")), X, Y, S, ERvAct::Music, 7, false, true);
		return;
	}
	/* Beside the bar with tools where the screen is wide, above it where it is not. */
	const float W = 348 * S, H = 176 * S, X0 = Canvas->ClipX - Edge - W;
	const float Y0 = Canvas->ClipY - H - (X0 < (Canvas->ClipX + 870 * FMath::Min(Canvas->ClipY / 1080, Canvas->ClipX / 1420)) / 2 ? 84 * S : Edge);
	DrawRect(Back, X0, Y0, W, H);
	P.Buttons.Add({FBox2D(FVector2D(X0, Y0), FVector2D(X0 + W, Y0 + H)), ERvAct::Music, 0});
	Icon(int32(art::Icon::Music), X0 + 10 * S, Y0 + 9 * S, 24 * S);
	auto Clock = [](int32 Seconds) { return FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60); };
	FString Title = bPlays ? Name : !T.music ? FString(TEXT("The music is off")) : T.paused ? FString(TEXT("Paused")) : FString(TEXT("The next song comes soon"));
	{ float Tw = 0, Th = 0; GetTextSize(Title, Tw, Th, Font, 1.15f * S); while (Title.Len() > 6 && Tw > W - 86 * S) { Title = Title.LeftChop(4) + TEXT("..."); GetTextSize(Title, Tw, Th, Font, 1.15f * S); } }
	DrawText(Title, Gold, X0 + 42 * S, Y0 + 9 * S, Font, 1.15f * S);
	if (bPlays)
	{
		const double Whole = FMath::Max(1.0, Own ? Own->seconds : All[T.song].seconds);
		const FString Time = Clock(T.second) + TEXT(" / ") + Clock(FMath::RoundToInt(Whole));
		float Tw = 0, Th = 0;
		GetTextSize(Time, Tw, Th, Font, 0.9f * S);
		DrawText(Artist.Left(34), Ink, X0 + 42 * S, Y0 + 35 * S, Font, 0.9f * S);
		DrawText(Time, Dim, X0 + W - 12 * S - Tw, Y0 + 35 * S, Font, 0.9f * S);
		DrawRect(Dim * 0.45f, X0 + 12 * S, Y0 + 62 * S, W - 24 * S, 3 * S);
		DrawRect(Gold, X0 + 12 * S, Y0 + 62 * S, (W - 24 * S) * FMath::Clamp(float(T.second / Whole), 0.f, 1.f), 3 * S);
	}
	else DrawText(!T.music ? TEXT("Play turns it on") : TEXT("The land is heard for a moment"), Dim, X0 + 42 * S, Y0 + 35 * S, Font, 0.9f * S);
	float X = X0 + W - 36 * S;
	IconButton(P, int32(art::Icon::Close), TEXT("Close the player. The music goes on"), X, Y0 + 6 * S, S, ERvAct::Music, 7, false, true, 27);
	X = X0 + 12 * S;
	const float Y = Y0 + 76 * S;
	const bool bSounds = T.music && !T.paused;
	IconButton(P, int32(art::Icon::PreviousSong), TEXT("To the beginning, or to the song before"), X, Y, S, ERvAct::Music, 1, false, T.music);
	IconButton(P, int32(bSounds ? art::Icon::Pause : art::Icon::Play), bSounds ? TEXT("Pause the music") : TEXT("Play"), X, Y, S, ERvAct::Music, 2, false, true);
	IconButton(P, int32(art::Icon::NextSong), TEXT("The next song"), X, Y, S, ERvAct::Music, 3, false, T.music);
	IconButton(P, int32(art::Icon::Mute), T.mute ? TEXT("Hear the music again, as loud as before") : TEXT("Mute: no music for a moment"), X, Y, S, ERvAct::Music, 4, T.mute, T.music);
	X += 10 * S;
	IconButton(P, int32(art::Icon::Minus), TEXT("Softer"), X, Y + 4 * S, S, ERvAct::Music, 5, false, T.music_loud > 0, 27);
	for (int32 i = 0; i < 10; i++) DrawRect(i < T.music_loud && T.music && !T.mute ? Gold : Dim * 0.5f, X + i * 9 * S, Y + (20 - i * 1.6f) * S, 7 * S, (8 + i * 1.6f) * S);
	X += 94 * S;
	IconButton(P, int32(art::Icon::Plus), TEXT("Louder"), X, Y + 4 * S, S, ERvAct::Music, 6, false, T.music_loud < 10, 27);
	/* Whose songs play: Riverfold's, the player's own from the folder MP3, or both. */
	X = X0 + 12 * S;
	const float Y2 = Y0 + 116 * S;
	Button(P, TEXT("Riverfold"), X, Y2, S, ERvAct::Music, 10, T.from == rvui::MusicFrom::Riverfold, true);
	Button(P, FString::Printf(TEXT("My MP3s (%d)"), Mine), X, Y2, S, ERvAct::Music, 11, T.from == rvui::MusicFrom::Mine, true);
	Button(P, TEXT("Both"), X, Y2, S, ERvAct::Music, 12, T.from == rvui::MusicFrom::Both, true);
	Button(P, TEXT("Folder"), X, Y2, S, ERvAct::Music, 9, false, true);
	const FString Help = Mine ? (T.mine && T.mine->bad ? FString::Printf(TEXT("%d of your files cannot be played"), T.mine->bad) : FString(TEXT("Your own songs come from the folder MP3")))
		: T.mine && !T.mine->looked ? FString(TEXT("Looking in the folder MP3...")) : FString(TEXT("Copy MP3 files into the folder MP3 beside the game"));
	DrawText(Help, Dim, X0 + 12 * S, Y0 + 149 * S, Font, 0.85f * S);
}
