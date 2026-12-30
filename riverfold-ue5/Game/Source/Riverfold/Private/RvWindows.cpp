// The windows for money, towns, industries and stations, the newspaper, and the names on the map.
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

using namespace rv;

namespace
{
	const FLinearColor Back(0.02f, 0.03f, 0.03f, 0.86f), Ink(0.93f, 0.9f, 0.82f), Dim(0.93f, 0.9f, 0.82f, 0.65f), Gold(1, 0.68f, 0.25f), Bad(1, 0.3f, 0.2f), Well(0.45f, 0.85f, 0.4f);
	FString Str(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
	FString Cash(int64 Cents) { return Cents < 0 ? TEXT("- $ ") + Str(MoneyText(-Cents)) : TEXT("$ ") + Str(MoneyText(Cents)); }
	FString Count(int32 N) { return FString::FormatAsNumber(N); }
}

void ARvPlayer::OpenSheet(int32 New, uint32 About)
{
	if (New == 1000) { if (bUi) CloseUi(); else { rvui::Ask Fleet; Fleet.window = rvui::Window::Fleet; OpenUi(Fleet); } return; }
	if (bUi && New != RvNoSheet) CloseUi();
	if (New && Tool == RvTrain) ChooseTool(RvLook);
	Sheet = New;
	Subject = About;
	Scroll = 0;
	Station = 0;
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
	const auto Books = World->Now().Books;
	auto Do = [&](const auto& What, const FString& Done) { const Result R = World->Do(What); Tell(R.ok ? (R.message.empty() ? Done : Str(R.message)) : Str(R.message), R.ok); };
	switch (B.Act)
	{
		case ERvAct::Sheet: OpenSheet(Sheet == B.Value ? int32(RvNoSheet) : B.Value); break;
		case ERvAct::Town: OpenSheet(RvOneTown, B.Value); break;
		case ERvAct::Works: OpenSheet(RvOneWorks, B.Value); break;
		case ERvAct::Station: OpenSheet(RvNoSheet); if (Tool == RvTrain) ChooseTool(RvLook); Station = B.Value; break;
		case ERvAct::Place:
			if (!Books) break;
			if (Sheet == RvNews) { if (Books->News.IsValidIndex(B.Value)) GoTo(Books->News[B.Value].Place, 600); }
			else if (Sheet == RvOneTown) { if (const auto* T = Books->Towns.FindByPredicate([&](const FRvTownInfo& I) { return I.Id == Subject; })) GoTo(T->Place, 700); }
			else if (const auto* W = Books->Works.FindByPredicate([&](const FRvWorksInfo& I) { return I.Id == Subject; })) GoTo(W->Place, 350);
			break;
		case ERvAct::LetIn: Do(TrainCommand{LetIn{uint8_t(B.Value & 255), (B.Value & 256) != 0}}, (B.Value & 256) ? TEXT("Their trains may use your tracks") : TEXT("Their trains may no longer use your tracks")); break;
		case ERvAct::Share: Do(StationCommand{ShareStations{uint8_t(B.Value & 255), (B.Value & 256) != 0}}, (B.Value & 256) ? TEXT("Their vehicles may stop at your stations") : TEXT("Their vehicles may no longer stop at your stations")); break;
		case ERvAct::BuyFirm: Do(EconomyCommand{BuyCompany{uint8_t(B.Value)}}, TEXT("The company is yours")); break;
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
		case ERvAct::Borrow: Do(EconomyCommand{Borrow{int64_t(B.Value) * 100}}, TEXT("The bank has paid")); break;
		case ERvAct::Repay: Do(EconomyCommand{Repay{int64_t(B.Value) * 100}}, TEXT("Paid back to the bank")); break;
		case ERvAct::Ask: Do(TownCommand{AskTown{Subject, Favour(B.Value)}}, TEXT("The council agrees")); break;
		case ERvAct::ClosePage: Paper.reset(); World->ClosePage(); break;
		case ERvAct::PagePlace: if (Paper) GoTo(FVector2D(Paper->x, Paper->y) / 1000, 500); break;
		default: break;
	}
}

TArray<FString> ARvHud::Wrap(const FString& Text, float Wide, UFont* Font, float Scale)
{
	TArray<FString> Words, Lines;
	Text.ParseIntoArray(Words, TEXT(" "));
	FString Line;
	for (const FString& Word : Words)
	{
		const FString Longer = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		float W = 0, H = 0;
		GetTextSize(Longer, W, H, Font, Scale);
		if (W > Wide && !Line.IsEmpty()) { Lines.Add(Line); Line = Word; } else Line = Longer;
	}
	if (!Line.IsEmpty()) Lines.Add(Line);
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
		const TTuple<art::Icon, const TCHAR*, int32> Paces[] = {{art::Icon::Pause, TEXT("Pause (P)"), 0}, {art::Icon::Play, TEXT("Normal speed"), 1}, {art::Icon::Fast, TEXT("Fast (+)"), 2}, {art::Icon::Fastest, TEXT("Fastest (+)"), 4}};
		for (const auto& [Sign, Tip, Pace] : Paces) TopButton(P, int32(art::Scene::Time), int32(Sign), Tip, Px, 14 * S, S, ERvAct::Pace, Pace, FMath::RoundToInt(P.World->Pace) == Pace, true);
	}
	if (P.bMenu)
	{
		/* The main menu, over the world that goes on behind it. */
		const float Mw = 300 * S, Mh = 350 * S, Mx = (Canvas->ClipX - Mw) / 2, My = (Canvas->ClipY - Mh) / 2;
		DrawRect(FLinearColor(0, 0, 0, 0.35f), 0, 0, Canvas->ClipX, Canvas->ClipY);
		DrawRect(Back, Mx, My, Mw, Mh);
		DrawText(TEXT("Riverfold"), Gold, Mx + 28 * S, My + 22 * S, GEngine->GetMediumFont(), 2.6f * S);
		const TCHAR* Lines[] = {TEXT("Continue the last save"), TEXT("New game"), TEXT("Sound, music and saved games"), TEXT("Save and quit"), TEXT("Back to the game"), TEXT("Quit without saving")};
		const int32 Order[] = {0, 1, 2, 4, 3, 5};
		for (int32 i = 0; i < 6; i++)
		{
			float Bx = Mx + 28 * S;
			Button(P, Lines[Order[i]], Bx, My + (88 + i * 40 + (i >= 4 ? 12 : 0)) * S, S * 1.25f, ERvAct::Menu, Order[i], false, true);
		}
		return;
	}
	const TCHAR* Names[] = {TEXT("Money"), TEXT("Towns"), TEXT("Industries"), TEXT("Stations"), TEXT("News"), TEXT("Companies"), TEXT("Game")};
	float X = Canvas->ClipX / 2 - 532 * S;
	Ledge(X, 14 * S, 325 * S, S, 0.62f);
	TopButton(P, int32(art::Scene::Rails), int32(art::Icon::Train), TEXT("All vehicles (F10)"), X, 14 * S, S, ERvAct::Sheet, 1000, P.bUi, true);
	static const art::Scene Lands[] = {art::Scene::Desk, art::Scene::Town, art::Scene::Town, art::Scene::Town, art::Scene::Desk, art::Scene::Town, art::Scene::Desk};
	static const art::Icon Pictures[] = {art::Icon::Money, art::Icon::Towns, art::Icon::Industries, art::Icon::Station, art::Icon::News, art::Icon::Companies, art::Icon::Game};
	static const TCHAR* Keys[] = {TEXT(" (F2)"), TEXT(" (F3)"), TEXT(" (F4)"), TEXT(" (F6)"), TEXT(" (F7)"), TEXT(""), TEXT("")};
	for (int32 i = 0; i < 7; i++)
	{
		const int32 Which = i == 6 ? int32(RvGame) : i == 5 ? int32(RvFirms) : RvMoney + i;
		TopButton(P, int32(Lands[i]), int32(Pictures[i]), FString(Names[i]) + Keys[i], X, 14 * S, S, ERvAct::Sheet, Which, P.Sheet == Which, true);
	}
}

/** Names of towns and stations. A click opens their window. */
void ARvHud::DrawNames(ARvPlayer& P, float S)
{
	const FRvMoment& Now = P.World->Now();
	if (!P.bNames || !Now.Books || !Now.Infos) return;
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
	for (const FRvTownInfo& T : Now.Books->Towns)
		if (const double Far = FVector::Dist(Eye, FVector(T.Place, 0)); Far > 350 && Far < 5000 + T.People * 14.0) Name(FString::Printf(TEXT("%s  %s"), *T.Name, *Count(T.People)), T.Place, 45, S, Ink, ERvAct::Town, T.Id);
	for (const FRvStationInfo& T : Now.Infos->Stations)
		if (const double Far = FVector::Dist(Eye, FVector(T.Place, 0)); T.Company == 1 && Far > 120 && Far < 4500) Name(T.Name, T.Place, 22, 0.95f * S, Gold, ERvAct::Station, T.Id);
}

/** The map window: the land, what is built, the vehicles as dots and where the camera is. A click goes there. */
void ARvHud::DrawChart(ARvPlayer& P, float S)
{
	P.ChartBox = FBox2D(ForceInit);
	const auto Shown = P.World->Now().Overview;
	if (!P.bChart || !Shown || Shown->Size <= 0) return;
	if (!ChartTexture || ChartTexture->GetSizeX() != Shown->Size)
	{
		ChartTexture = UTexture2D::CreateTransient(Shown->Size, Shown->Size, PF_B8G8R8A8);
		ChartTexture->SRGB = true;
		ChartTexture->Filter = TF_Bilinear;
		ChartShown = nullptr;
	}
	if (ChartShown != Shown.Get() && ChartTexture && ChartTexture->GetPlatformData())
	{
		FTexture2DMipMap& Mip = ChartTexture->GetPlatformData()->Mips[0];
		/* Who looks along +y in Unreal has +x at the left: each row is turned over, or the map would be a mirror image of the land. */
		if (FColor* Data = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE)); Data && Shown->Pixels.Num() == Shown->Size * Shown->Size)
			for (int32 Row = 0; Row < Shown->Size; Row++) for (int32 Col = 0; Col < Shown->Size; Col++) Data[Row * Shown->Size + Col] = Shown->Pixels[Row * Shown->Size + Shown->Size - 1 - Col];
		Mip.BulkData.Unlock();
		ChartTexture->UpdateResource();
		ChartShown = Shown.Get();
	}
	UFont* Font = GEngine->GetMediumFont();
	const float Side = 380 * S, X = Canvas->ClipX - Side - 22 * S, Y = 60 * S;
	DrawRect(Back, X - 8 * S, Y - 8 * S, Side + 16 * S, Side + 44 * S);
	DrawTexture(ChartTexture, X, Y, Side, Side, 0, 0, 1, 1, FLinearColor::White, BLEND_Opaque);
	P.ChartBox = FBox2D(FVector2D(X, Y), FVector2D(X + Side, Y + Side));
	auto At = [&](double Px, double Py) { return FVector2D(X + (1 - Px / Shown->Half.X) / 2 * Side, Y + (1 - Py / Shown->Half.Y) / 2 * Side); };
	static const FLinearColor Kinds[] = {FLinearColor(1, 0.86f, 0.25f), FLinearColor(0.35f, 0.75f, 1), FLinearColor(0.95f, 0.55f, 0.2f), FLinearColor(0.6f, 1, 0.55f), FLinearColor(0.75f, 0.85f, 1), FLinearColor(1, 1, 1)};
	int32 Count[3] = {0, 0, 0};
	for (const Dot& D : Shown->Dots)
	{
		const FVector2D Q = At(D.p.x, D.p.y);
		const FLinearColor C = D.mood == Dot::Mood::Trouble ? FLinearColor(1, 0.15f, 0.1f) : Kinds[FMath::Min(int32(D.kind), 5)] * (D.mood == Dot::Mood::Stands ? 0.6f : 1.0f);
		DrawRect(FLinearColor::Black, Q.X - 3 * S, Q.Y - 3 * S, 6 * S, 6 * S);
		DrawRect(FLinearColor(C.R, C.G, C.B, 1), Q.X - 2 * S, Q.Y - 2 * S, 4 * S, 4 * S);
		Count[FMath::Min(int32(D.mood), 2)]++;
	}
	/* Where the camera is. */
	const FVector2D Eye = At(FMath::Clamp(P.World->ViewPoint.X, -Shown->Half.X, Shown->Half.X), FMath::Clamp(P.World->ViewPoint.Y, -Shown->Half.Y, Shown->Half.Y));
	DrawRect(FLinearColor::White, Eye.X - 7 * S, Eye.Y - 1 * S, 14 * S, 2 * S);
	DrawRect(FLinearColor::White, Eye.X - 1 * S, Eye.Y - 7 * S, 2 * S, 14 * S);
	DrawText(FString::Printf(TEXT("Map (M)    %d vehicles drive, %d stand, %d in trouble    click to go there"), Count[0], Count[1], Count[2]), Ink, X, Y + Side + 10 * S, Font, 0.9f * S);
}

void ARvHud::DrawSheet(ARvPlayer& P, float S)
{
	const FRvMoment& Now = P.World->Now();
	if (!Now.Books) return;
	const FRvBooks& Books = *Now.Books;
	UFont* Font = GEngine->GetMediumFont();
	const float W = 640 * S, Left = 14 * S, X = Left + 14 * S, Top = 52 * S;
	float Y = Top + 9 * S;
	auto Say = [&](const FString& T, const FLinearColor& C, float Dx = 0, float Size = 1) { DrawText(T, C, X + Dx * S, Y, Font, Size * S); };
	auto SayRight = [&](const FString& T, const FLinearColor& C, float Dx, float Size = 1) { float Tw = 0, Th = 0; GetTextSize(T, Tw, Th, Font, Size * S); DrawText(T, C, X + Dx * S - Tw, Y, Font, Size * S); };
	auto Open = [&](const FString& Title, float High) {
		P.Window = FBox2D(FVector2D(Left, Top), FVector2D(Left + W, Top + High * S));
		DrawRect(Back, Left, Top, W, High * S);
		float A = Left + W - 32 * S;
		Button(P, TEXT("x"), A, Top + 7 * S, S, ERvAct::Close, 0, false, true);
		Say(Title, Gold, 0, 1.25f);
		Y += 38 * S;
	};
	constexpr int32 ROWS_SEEN = 24;
	auto Range = [&](int32 Num) { P.Scroll = FMath::Clamp(P.Scroll, 0, FMath::Max(0, Num - ROWS_SEEN)); return FMath::Min(Num, P.Scroll + ROWS_SEEN); };
	auto Bottom = [&](int32 Num) { if (Num > ROWS_SEEN) Say(FString::Printf(TEXT("%d to %d of %d. Turn the wheel for more."), P.Scroll + 1, FMath::Min(Num, P.Scroll + ROWS_SEEN), Num), Dim, 0, 0.9f); };

	switch (P.Sheet)
	{
		case RvMoney:
		{
			TArray<int32> Rows;
			for (int32 r = 0; r < ROWS; r++) if (Row(r) != Row::Loan) for (const auto& Year : Books.Years) if (Year.Value[r]) { Rows.Add(r); break; }
			const int32 Quarters = FMath::Min(20, Books.Quarters.Num());
			Open(Str(Now.Company.empty() ? std::string("Your company") : Now.Company), 235 + FMath::Max(1, Rows.Num()) * 22 + (Quarters ? 150 : 0));
			float Dx = 370;
			for (const auto& Year : Books.Years) { SayRight(FString::FromInt(Year.Key), Dim, Dx); Dx += 120; }
			Y += 24 * S;
			if (Rows.IsEmpty()) { Say(TEXT("Nothing was earned or spent yet"), Dim); Y += 22 * S; }
			for (int32 r : Rows)
			{
				Say(UTF8_TO_TCHAR(NameOf(Row(r))), Ink);
				Dx = 370;
				for (const auto& Year : Books.Years) { if (Year.Value[r]) SayRight(Cash(Year.Value[r]), Year.Value[r] < 0 ? Bad : Well, Dx); Dx += 120; }
				Y += 22 * S;
			}
			DrawRect(Dim, X, Y + 2 * S, W - 28 * S, 1);
			Y += 7 * S;
			Say(TEXT("Together"), Gold);
			Dx = 370;
			for (const auto& Year : Books.Years) { int64 Sum = 0; for (int32 r : Rows) Sum += Year.Value[r]; SayRight(Cash(Sum), Sum < 0 ? Bad : Well, Dx); Dx += 120; }
			Y += 34 * S;
			Say(FString::Printf(TEXT("In the bank: %s"), *Cash(Now.Cash)), Now.Cash < 0 ? Bad : Ink);
			Say(FString::Printf(TEXT("Loan: %s of at most %s"), *Cash(Now.Loan), *Cash(Books.MostLoan)), Ink, 250);
			Y += 28 * S;
			float Bx = X;
			Button(P, TEXT("Borrow ") + Cash(tune::LOAN_STEP), Bx, Y, S, ERvAct::Borrow, int32(tune::LOAN_STEP / 100), false, Now.Loan < Books.MostLoan);
			Button(P, TEXT("Borrow all"), Bx, Y, S, ERvAct::Borrow, 0, false, Now.Loan < Books.MostLoan);
			Button(P, TEXT("Pay back ") + Cash(tune::LOAN_STEP), Bx, Y, S, ERvAct::Repay, int32(tune::LOAN_STEP / 100), false, Now.Loan > 0);
			Button(P, TEXT("Pay back all"), Bx, Y, S, ERvAct::Repay, 0, false, Now.Loan > 0);
			Y += 36 * S;
			if (!Quarters) { Say(TEXT("After three months you see here how the company is doing."), Dim); break; }
			const Quarter& Newest = Books.Quarters.Last();
			Say(FString::Printf(TEXT("Value of the company: %s     Performance: %d of 1,000, %s"), *Cash(Newest.value), Newest.rating, UTF8_TO_TCHAR(TitleOf(Newest.rating))), Ink);
			Y += 26 * S;
			int64 Most = 1;
			for (int32 i = 0; i < Quarters; i++) { const Quarter& Q = Books.Quarters[Books.Quarters.Num() - Quarters + i]; Most = FMath::Max3<int64>(Most, Q.income, -Q.costs); }
			for (int32 i = 0; i < Quarters; i++)
			{
				const Quarter& Q = Books.Quarters[Books.Quarters.Num() - Quarters + i];
				const float A = X + i * 30 * S, In = 88 * S * Q.income / Most, Out = 88 * S * FMath::Abs(Q.costs) / Most;
				DrawRect(Well.CopyWithNewOpacity(0.85f), A, Y + 92 * S - In, 12 * S, In);
				DrawRect(Bad.CopyWithNewOpacity(0.85f), A + 13 * S, Y + 92 * S - Out, 12 * S, Out);
			}
			Y += 98 * S;
			Say(TEXT("Each quarter: income green, costs red"), Dim, 0, 0.9f);
			break;
		}
		case RvTowns:
		{
			const int32 Num = Books.Towns.Num(), End = Range(Num);
			Open(FString::Printf(TEXT("Towns (%d)"), Num), 100 + (End - P.Scroll) * 28);
			Say(TEXT("People"), Dim, 260); Say(TEXT("They think of you"), Dim, 350);
			Y += 22 * S;
			for (int32 i = P.Scroll; i < End; i++)
			{
				const FRvTownInfo& T = Books.Towns[i];
				float Bx = X;
				Button(P, T.Name, Bx, Y, S, ERvAct::Town, T.Id, false, true);
				Y += 4 * S;
				SayRight(Count(T.People), Ink, 310);
				Say(UTF8_TO_TCHAR(OpinionWord(T.Opinion)), T.Opinion < -200 ? Bad : T.Opinion > 200 ? Well : Ink, 350);
				Y += 24 * S;
			}
			Bottom(Num);
			break;
		}
		case RvOneTown:
		{
			const FRvTownInfo* T = Books.Towns.FindByPredicate([&](const FRvTownInfo& I) { return I.Id == P.Subject; });
			if (!T) { P.Sheet = RvTowns; break; }
			const TArray<FString> State = Wrap(T->State, W - 28 * S, Font, S);
			const int32 Months = FMath::Min(60, T->Past.Num());
			Open(T->Name, 270 + State.Num() * 21 + int32(Favour::COUNT) * 30 + (Months > 1 ? 105 : 0));
			Say(FString::Printf(TEXT("%s people, room for %s, work for %s, %s buildings"), *Count(T->People), *Count(T->Homes), *Count(T->Jobs), *Count(T->Buildings)), Ink);
			Y += 26 * S;
			for (const FString& L : State) { Say(L, Dim); Y += 21 * S; }
			Y += 6 * S;
			Say(FString::Printf(TEXT("Last month %s travellers and %s bags of mail left the town. With you: %s and %s."), *Count(T->Left), *Count(T->LeftMail), *Count(T->Mine), *Count(T->MineMail)), Ink, 0, 0.95f);
			Y += 28 * S;
			float Bx = X;
			Button(P, TEXT("Show"), Bx, Y, S, ERvAct::Place, 0, false, true);
			Button(P, TEXT("All towns"), Bx, Y, S, ERvAct::Sheet, RvTowns, false, true);
			Y += 38 * S;
			if (Months > 1)
			{
				int32 Low = MAX_int32, High = 1;
				for (int32 i = T->Past.Num() - Months; i < T->Past.Num(); i++) { Low = FMath::Min(Low, T->Past[i]); High = FMath::Max(High, T->Past[i]); }
				Low = FMath::Min(Low, High * 9 / 10);
				for (int32 i = 0; i < Months; i++) { const float H = 74 * S * (T->Past[T->Past.Num() - Months + i] - Low) / FMath::Max(1, High - Low) + 3 * S; DrawRect(Gold.CopyWithNewOpacity(0.75f), X + i * 10 * S, Y + 78 * S - H, 8 * S, H); }
				Y += 82 * S;
				Say(TEXT("People, for each month"), Dim, 0, 0.9f);
				Y += 23 * S;
			}
			Say(FString::Printf(TEXT("The council thinks your company is %s"), UTF8_TO_TCHAR(OpinionWord(T->Opinion))), T->Opinion < -200 ? Bad : T->Opinion > 200 ? Well : Ink, 0, 1.05f);
			Y += 30 * S;
			for (int32 f = 0; f < int32(Favour::COUNT); f++)
			{
				const FavourSpec& Spec = SpecOf(Favour(f));
				Bx = X;
				Button(P, FString(TEXT("Pay for ")) + UTF8_TO_TCHAR(Spec.name), Bx, Y, S, ERvAct::Ask, f, false, T->Opinion >= Spec.opinion);
				Y += 4 * S;
				SayRight(Cash(Spec.price), T->Opinion >= Spec.opinion ? Gold : Dim, 380);
				if (T->Opinion < Spec.opinion) Say(TEXT("They must like you more"), Dim, 400, 0.9f);
				Y += 26 * S;
			}
			break;
		}
		case RvWorksList:
		{
			/* The nearest first. */
			TArray<const FRvWorksInfo*> List;
			for (const FRvWorksInfo& I : Books.Works) List.Add(&I);
			const FVector2D Here(P.World->ViewPoint);
			Algo::Sort(List, [&](const FRvWorksInfo* A, const FRvWorksInfo* B) { return FVector2D::DistSquared(A->Place, Here) < FVector2D::DistSquared(B->Place, Here); });
			const int32 Num = List.Num(), End = Range(Num);
			Open(FString::Printf(TEXT("Industries (%d), the nearest first"), Num), 82 + (End - P.Scroll) * 28);
			for (int32 i = P.Scroll; i < End; i++)
			{
				float Bx = X;
				Button(P, List[i]->Name, Bx, Y, S, ERvAct::Works, List[i]->Id, false, true);
				Y += 4 * S;
				DrawText(List[i]->Status.Left(FMath::Max(0, int32((Left + W - Bx - 60 * S) / (8.2f * S)))), Dim, Bx + 4 * S, Y, Font, 0.95f * S);
				SayRight(FString::Printf(TEXT("%d%%"), List[i]->Carried), List[i]->Carried > 0 ? Well : Dim, 608);
				Y += 24 * S;
			}
			Bottom(Num);
			break;
		}
		case RvOneWorks:
		{
			const FRvWorksInfo* I = Books.Works.FindByPredicate([&](const FRvWorksInfo& T) { return T.Id == P.Subject; });
			if (!I) { P.Sheet = RvWorksList; break; }
			const TArray<FString> Status = Wrap(I->Status, W - 28 * S, Font, S), Change = Wrap(I->Change, W - 28 * S, Font, S);
			Open(I->Name, 130 + (Status.Num() + Change.Num() + I->Takes.Num() + I->Makes.Num()) * 22 + (I->Takes.Num() ? 28 : 0) + (I->Makes.Num() ? 50 : 0));
			for (const FString& L : Status) { Say(L, Ink); Y += 22 * S; }
			for (const FString& L : Change) { Say(L, Dim); Y += 22 * S; }
			if (I->Takes.Num()) { Y += 5 * S; Say(TEXT("Needs"), Gold); Y += 23 * S; for (const FString& L : I->Takes) { Say(L, Ink); Y += 22 * S; } }
			if (I->Makes.Num())
			{
				Y += 5 * S; Say(TEXT("Makes"), Gold); Y += 23 * S;
				for (const FString& L : I->Makes) { Say(L, Ink); Y += 22 * S; }
				Say(FString::Printf(TEXT("In the last three months %d%% was taken away."), I->Carried), Dim); Y += 22 * S;
			}
			Y += 10 * S;
			float Bx = X;
			Button(P, TEXT("Show"), Bx, Y, S, ERvAct::Place, 0, false, true);
			Button(P, TEXT("All industries"), Bx, Y, S, ERvAct::Sheet, RvWorksList, false, true);
			break;
		}
		case RvStations:
		{
			TArray<const FRvStationInfo*> List;
			for (const FRvStationInfo& I : Now.Infos->Stations) if (I.Company == 1) List.Add(&I);
			const int32 Num = List.Num(), End = Range(Num);
			Open(FString::Printf(TEXT("Stations (%d)"), Num), 82 + FMath::Max(1, End - P.Scroll) * 28);
			if (!Num) Say(TEXT("None yet. Press 7 and click where the platforms start and end."), Dim);
			for (int32 i = P.Scroll; i < End; i++)
			{
				float Bx = X;
				Button(P, List[i]->Name, Bx, Y, S, ERvAct::Station, List[i]->Id, false, true);
				if (List[i]->Lines.Num()) DrawText(List[i]->Lines[0].Left(FMath::Max(0, int32((Left + W - Bx - 10 * S) / (8.2f * S)))), Dim, Bx + 4 * S, Y + 4 * S, Font, 0.95f * S);
				Y += 28 * S;
			}
			Bottom(Num);
			break;
		}
		case RvNew:
		{
			Open(TEXT("New game"), 330);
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
			Open(TEXT("Game"), 360 + FMath::Max(1, Num) * 28);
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
			Say(TEXT("Saved games"), Gold, 0, 1.05f);
			float Sx = X + 170 * S;
			Button(P, TEXT("Save now"), Sx, Y - 3 * S, S, ERvAct::SaveNew, 0, false, true);
			Button(P, TEXT("New game"), Sx, Y - 3 * S, S, ERvAct::Sheet, RvNew, false, true);
			Button(P, TEXT("Main menu"), Sx, Y - 3 * S, S, ERvAct::Menu, 9, false, true);
			Y += 30 * S;
			if (!Num) Say(TEXT("None yet. F5 saves quickly and F9 brings that one back."), Dim);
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
		case RvFirms:
		{
			const int32 Num = Books.Firms.Num();
			Open(TEXT("Other companies"), 110 + FMath::Max(1, Num) * 84);
			if (!Num) { Say(TEXT("There are no other companies in this world."), Dim); break; }
			for (const FRvFirm& F : Books.Firms)
			{
				DrawRect(RvPaintColour(F.Id), X, Y + 2 * S, 14 * S, 14 * S); // Its colour on vehicles and stations.
				Say(F.Name, Ink, 22, 1.1f);
				Say(F.bComputer ? TEXT("run by the computer") : *(TEXT("run by ") + F.Manager), Dim, 300, 0.9f);
				Y += 24 * S;
				Say(FString::Printf(TEXT("Price: %s     Performance: %d of 1,000%s"), *Cash(F.Value), F.Rating, F.bForSale ? TEXT("     For sale") : TEXT("")), F.bForSale ? Gold : Ink, 0, 0.9f);
				Y += 22 * S;
				float Bx = X;
				Button(P, F.bLetIn ? TEXT("Their trains use your tracks") : TEXT("Tracks closed to them"), Bx, Y, S, ERvAct::LetIn, F.Id | (F.bLetIn ? 0 : 256), F.bLetIn, true);
				Button(P, F.bShares ? TEXT("They stop at your stations") : TEXT("Stations closed to them"), Bx, Y, S, ERvAct::Share, F.Id | (F.bShares ? 0 : 256), F.bShares, true);
				Button(P, TEXT("Buy this company"), Bx, Y, S, ERvAct::BuyFirm, F.Id, false, F.bForSale || Books.bBuyAny);
				Y += 38 * S;
			}
			break;
		}
		case RvNews:
		{
			const int32 Num = Books.News.Num();
			P.Scroll = FMath::Clamp(P.Scroll, 0, FMath::Max(0, Num - 1));
			Open(TEXT("News"), 800);
			if (!Num) Say(TEXT("Nothing has happened yet"), Dim);
			for (int32 i = P.Scroll; i < Num; i++)
			{
				const FRvNewsLine& N = Books.News[i];
				const TArray<FString> Lines = Wrap(N.Text, W - 110 * S, Font, S);
				if (Y + (28 + Lines.Num() * 20) * S > Top + 790 * S) break;
				Say(N.Date, Dim, 0, 0.9f);
				if (N.bPlace) { float Bx = Left + W - 72 * S; Button(P, TEXT("Show"), Bx, Y + 4 * S, S, ERvAct::Place, i, false, true); }
				Y += 18 * S;
				for (const FString& L : Lines) { Say(L, Ink); Y += 20 * S; }
				Y += 10 * S;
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
	const TArray<FString> Head = Wrap(Str(P.Paper->headline), W - 40 * S, Font, 1.6f * S), Lines = Wrap(Str(P.Paper->text), W - 40 * S, Font, 1.05f * S);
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
	Middle(Str(P.Paper->date), 0.9f);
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
		auto Log = [](const TCHAR* What, bool bOk) { UE_LOG(LogTemp, Display, TEXT("Riverfold windows: %s %s"), What, bOk ? TEXT("ok") : TEXT("FAILED")); };
		switch (Shot)
		{
			case 0:
			{
				if (FParse::Param(FCommandLine::Get(), TEXT("RvFresh"))) { OpenSheet(RvMoney); break; } // A fresh world has no place that is known to fit the test lines.
				if (!StageLines()) { FGenericPlatformMisc::RequestExit(false); return; }
				const FString Why = StageTrains();
				Log(*(TEXT("two trains ") + Why), Why.IsEmpty());
				World->Do(TrainCommand{RunTrain{StageTrain[0], true}});
				const int32 Start = World->Now().Day;
				Log(TEXT("half a year passes"), HurryUntil([&] { return World->Now().Day > Start + 190; }, 12000));
				OpenSheet(RvMoney);
				break;
			}
			case 1: OpenSheet(FParse::Param(FCommandLine::Get(), TEXT("RvFresh")) ? RvNew : RvTowns); break;
			case 2: if (Books && Books->Towns.Num()) OpenSheet(RvOneTown, Books->Towns[0].Id); break;
			case 3: OpenSheet(RvWorksList); break;
			case 4:
			{
				/* One that makes and needs something tells the most. */
				const FRvWorksInfo* Best = nullptr;
				if (Books) for (const FRvWorksInfo& I : Books->Works) if (!Best || I.Takes.Num() + I.Makes.Num() > Best->Takes.Num() + Best->Makes.Num()) Best = &I;
				if (Best) OpenSheet(RvOneWorks, Best->Id);
				break;
			}
			case 5: OpenSheet(RvStations); break;
			case 6: OpenSheet(RvNews); break;
			case 7:
				bChart = true; World->WantChart(true);
				/* -RvMapLook: from high above, looking north, to compare the map with the land. */
				if (FParse::Param(FCommandLine::Get(), TEXT("RvMapLook"))) { Sheet = RvNoSheet; Focus = WantedFocus = FVector(WantedFocus.X, WantedFocus.Y, 0); Distance = WantedDistance = 9000; Yaw = WantedYaw = 90; Pitch = WantedPitch = -80; }
				else OpenSheet(RvFirms);
				break;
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
