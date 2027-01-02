/* The windows that the library Ui describes: which are open, what their clicks do, and the marks of a tool on the land. RvPaper.cpp draws them. See Docs/windows.md and Docs/page.md. */
#include "RvPaper.h"
#include "RvWorld.h"
#include "RvOwn.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "RenderUtils.h"
#include "Engine/Engine.h"
#include "rvart/icon.h"
#include "rvui/start.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/App.h"
#include "RvViewport.h"
#include "rvui/field.h"
#include "rvui/files.h"
#include "rvui/music.h"
#include "rvui/own_music.h"
#include "rvui/style.h"
#include "ImageUtils.h"
#include "ImageCore.h"
#include "Async/Async.h"
#include "Async/ParallelFor.h"
#include "HAL/FileManager.h"
#include "rvui/heights.h"
#include "Misc/FileHelper.h"
#include "Modules/ModuleManager.h"
#include <map>
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "rvart/panel.h"

namespace
{
	/* Over the land, where there is no paper below: bright, by day and by night. */
	const FLinearColor UiInk(0.93f, 0.9f, 0.82f), UiDim(0.93f, 0.9f, 0.82f, 0.6f), UiGold(1, 0.68f, 0.25f), UiBad(1, 0.34f, 0.24f), UiGood(0.45f, 0.85f, 0.4f);

	int32 IconNumber(const char* Name)
	{
		if (!Name || !*Name) return -1;
		static TMap<FString, int32> Names;
		if (Names.IsEmpty()) for (int32 i = 0; i < rv::art::ICONS; i++) Names.Add(UTF8_TO_TCHAR(rv::art::NameOf(rv::art::Icon(i))), i);
		const int32* Found = Names.Find(UTF8_TO_TCHAR(Name));
		return Found ? *Found : -1;
	}
	FString Words(const std::string& Text) { return FString(UTF8_TO_TCHAR(Text.c_str())); }
	/** In the language of the player already, because it is cut or put together below. */
	FString Said(const std::string& Text) { return RvSay(Words(Text)); }
}
int32 RvIconNumber(const char* Name) { return IconNumber(Name); }

rvui::Ask ARvPlayer::Who() const
{
	rvui::Ask Me;
	Me.company = RvMe(); Me.player = RvSeat();
	Me.taste = std::make_shared<const rvui::Taste>(GRvTaste);
	return Me;
}

/** A button of the bottom bar: the bar for one kind of transport opens, or closes when it was open. */
void ARvPlayer::OpenBar(int32 Which)
{
	if (Which < 0 || Which >= int32(rvui::Bars().size())) return;
	ChooseTool(RvLook);
	if (bHand) DropHand();
	Bench.Remember(GRvTaste);
	World->WithWorld([&](const rv::World& W) { Bench.Open(W, Who(), rvui::Bars()[Which].bar); });
	SyncBench();
}

void ARvPlayer::SyncBench()
{
	const bool bBar = Bench.bar.window != rvui::Window::None, bTool = Bench.hand.has_value();
	int32 Index = Panes.IndexOfByPredicate([](const FPane& P) { return P.bBar; });
	if (bBar)
	{
		if (Index < 0) { FPane New; New.bBar = true; New.Slot = RV_PANES - 2; New.At = FVector2D(-1, -1); Index = Panes.Add(New); }
		Panes[Index].Ask = Bench.bar;
		SendUi(Index);
	}
	else if (Index >= 0) ClosePane(Index);
	Index = Panes.IndexOfByPredicate([](const FPane& P) { return P.bTool; });
	if (bTool)
	{
		bHand = false;
		if (Index < 0) { FPane New; New.bTool = true; New.Slot = RV_PANES - 1; New.At = FVector2D(-1, -1); Index = Panes.Add(New); }
		Panes[Index].Ask = Bench.hand->ask;
		SendUi(Index);
	}
	else if (Index >= 0 && !bHand) ClosePane(Index);
	if (!HasHand()) { Seen = rvui::Preview(); SeenKey = 0; SeenTurn++; World->WantFresh(nullptr); }
	bUi = Panes.Num() > 0;
}


void ARvPlayer::SendUi(int32 Index)
{
	if (!Panes.IsValidIndex(Index)) return;
	rvui::Ask& Ask = Panes[Index].Ask;
	Ask.company = RvMe(); Ask.player = RvSeat();
	Ask.eye = {Focus.X, Focus.Y};
	Ask.taste = std::make_shared<const rvui::Taste>(GRvTaste);
	if (Panes[Index].bShelf) { RvShelf().menu = World->Evening->Now.bMenu; World->WantSheet(nullptr, Panes[Index].Slot); Panes[Index].Own = RvShelfSheet(Ask); return; } // It changes only by a click.
	Panes[Index].Own.Reset();
	World->WantSheet(&Ask, Panes[Index].Slot);
}

int32 ARvPlayer::FrontPane(int32 Index)
{
	if (!Panes.IsValidIndex(Index) || Index == Panes.Num() - 1) return Index;
	const FPane Copy = Panes[Index];
	Panes.RemoveAt(Index);
	Panes.Add(Copy);
	return Panes.Num() - 1;
}

bool ARvPlayer::BackUi(int32 Index)
{
	if (!Panes.IsValidIndex(Index)) return false;
	if (const std::optional<rvui::Trail::Step> Was = Panes[Index].Trail.Back())
	{
		Panes[Index].Ask = Was->ask; Panes[Index].bShelf = Was->shelf; Panes[Index].Scroll = float(Was->scroll);
		if (bUiAsked && UiAskedSlot == Panes[Index].Slot) bUiAsked = false;
		SendUi(Index);
		return true;
	}
	bool bFresh = false;
	const TSharedPtr<const rvui::Sheet, ESPMode::ThreadSafe> Is = Panes[Index].bShelf ? Panes[Index].Own : World->UiSheet(bFresh, Panes[Index].Slot);
	if (!Is || !Is->back || Panes[Index].bTool) return false;
	const rvui::Ask Home = *Is->back;
	OpenUi(Home, Index, true, Panes[Index].bShelf);
	return true;
}

/** Opens a window. One window follows the player (rvui/follow.h): what a click asks for takes its place, unless it is pinned. A window that is open already comes to the front. */
void ARvPlayer::OpenUi(const rvui::Ask& Wanted, int32 From, bool bInPlace, bool bShelf)
{
	rvui::Ask Ask = Wanted;
	if ((Ask.window == rvui::Window::Company || Ask.window == rvui::Window::Books) && !Ask.about && !World->Now().bFirm) Ask.window = rvui::Window::League; // There is no company to show, but all others, the graphs and the subsidies.
	/* The languages, the credits and what is on the web always come from the shelf, and a window of the shelf stays one. */
	const bool bSame = Panes.IsValidIndex(From) && Panes[From].bShelf && Panes[From].Ask.window == Ask.window;
	bShelf |= Ask.window == rvui::Window::Languages || Ask.window == rvui::Window::Credits || Ask.window == rvui::Window::Reports || Ask.window == rvui::Window::Scores || Ask.window == rvui::Window::Finds || (Panes.IsValidIndex(From) && Panes[From].bShelf && (!bInPlace || World->Evening->Now.bMenu)); // In a game the pages beside the credits are its own.
	RvNote(FString::Printf(TEXT("Opens window %d, about %u"), int32(Ask.window), uint32(Ask.about)));
	if (Ask.window == rvui::Window::Lessons || Ask.window == rvui::Window::Tales) bShelf = false; // The GameLoop makes these, also when a page of the help in the main menu opens them.
	if (bShelf) ShelfChoice(Ask, bSame);
	if (Ask.window == rvui::Window::News) KeepNews(&Ask, !Panes.IsValidIndex(From) || Panes[From].Ask.window != Ask.window);
	if (From == -1) ChooseTool(RvLook); // The map stays open beside it.
	if (Ask.window == rvui::Window::Vehicle && Ask.about && Ask.about != Chosen) { Chosen = Ask.about; bFollow = false; } // The camera follows the one that was looked at last.
	if (rvui::IsTool(Ask.window))
	{
		/* A tool in the hand: its window holds the options. Other options keep what was begun. */
		rvui::Ask Mine = Ask; Mine.company = RvMe(); Mine.player = RvSeat(); Mine.taste = std::make_shared<const rvui::Taste>(GRvTaste);
		if (!bHand) ChooseTool(RvLook);
		if (Bench.hand) { while (Bench.hand && Bench.Cancel()) {} SyncBench(); }
		/* What turns has keys, as the tools of the bars: the bench holds it, also without a bar. */
		if (rvui::Turns(Mine.window)) { if (bHand) DropHand(); Bench.Hold(Mine); SyncBench(); return; }
		if (bHand && Hand.ask.window == Mine.window) Hand.ask = Mine; else Hand = World->TakeHand(Mine);
		bHand = true; bHandDown = bHandWas = false; HandWait = 0;
		int32 Index = Panes.IndexOfByPredicate([](const FPane& P) { return P.bTool; });
		if (Index < 0) { FPane New; New.bTool = true; New.Slot = RV_PANES - 1; New.At = FVector2D(-1, -1); Index = Panes.Add(New); }
		Panes[Index].Ask = Hand.ask;
		bUi = true;
		SendUi(FrontPane(Index));
		return;
	}
	auto Show = [&](int32 Index) {
		FPane& Pane = Panes[Index];
		if (Pane.Ask.window != Ask.window) { Pane.Scroll = 0; Pane.bRolled = false; }
		if (bUiAsked && UiAskedSlot == Pane.Slot) bUiAsked = false; // What it asked is gone with it.
		Pane.Ask = Ask; Pane.bShelf = bShelf;
		bUi = true;
		SendUi(Index);
	};
	if (Panes.IsValidIndex(From) && !Panes[From].bTool && !Panes[From].bBar && (bInPlace || Panes[From].Ask.window == Ask.window)) 
	{
		if (bInPlace) Panes[From].Trail.Turn(Ask);
		else if (!(bShelf && bSame)) Panes[From].Trail.Leave({Panes[From].Ask, Panes[From].bShelf, Panes[From].Scroll}, Ask); // A choice in a window of the shelf is no step.
		Show(From);
		return;
	}
	for (int32 i = 0; i < Panes.Num(); i++) if (!Panes[i].bTool && !Panes[i].bBar && Panes[i].bShelf == bShelf && Panes[i].Ask.window == Ask.window && (Panes[i].Ask.about == Ask.about || Ask.window == rvui::Window::Help) && Panes[i].Ask.kind == Ask.kind && (Ask.window != rvui::Window::View || Ask.about || Panes[i].Ask.filter == Ask.filter)) { Show(FrontPane(i)); return; }
	if (From != -3)
	{
		std::vector<rvui::Opened> Open;
		for (const FPane& P : Panes) Open.push_back({P.Ask.window, !P.bTool && !P.bBar && !P.bPinned});
		if (const int32 Heir = rvui::Heir(Open, Ask.window, From, World->Evening->Now.bMenu); Heir >= 0)
		{
			Panes[Heir].Trail.Leave({Panes[Heir].Ask, Panes[Heir].bShelf, Panes[Heir].Scroll}, Ask);
			Show(FrontPane(Heir));
			return;
		}
	}
	/* The last place is for a tool. When all others are taken, the oldest window goes. */
	auto Count = [this] { int32 N = 0; for (const FPane& P : Panes) N += !P.bTool && !P.bBar; return N; };
	while (Count() >= RV_PANES - 2)
	{
		const int32 Loose = Panes.IndexOfByPredicate([](const FPane& P) { return !P.bTool && !P.bBar && !P.bPinned; });
		ClosePane(Loose >= 0 ? Loose : Panes.IndexOfByPredicate([](const FPane& P) { return !P.bTool && !P.bBar; }));
	}
	FPane New;
	New.Ask = Ask; New.bShelf = bShelf;
	for (int32 Slot = 0; Slot < RV_PANES - 2; Slot++) if (PaneOf(Slot) < 0) { New.Slot = Slot; break; }
	New.At = FVector2D(-1, -1); // The first drawing gives it a place.
	Panes.Add(New);
	bUi = true;
	SendUi(Panes.Num() - 1);
}

void ARvPlayer::KeepFrame(int32 Index, const rvui::Screen& Screen, double Unit)
{
	if (!Panes.IsValidIndex(Index) || !Panes[Index].Box.bIsValid || Unit <= 0) return;
	const FPane& Pane = Panes[Index];
	const FVector2D Size = Pane.Box.GetSize() / Unit;
	GRvFrames.Put(Pane.Ask, {Pane.At.X / Unit, Pane.At.Y / Unit, Size.X, Size.Y}, Screen, false);
	if (Pane.Size.wide > 0) GRvFrames.Resize(Pane.Ask, Pane.Size); // The height that was chosen: the page can be shorter today.
	RvKeepLoud(true);
}
void ARvPlayer::FramesBack()
{
	GRvFrames.Clear();
	for (FPane& Pane : Panes) { Pane.Size = rvui::Size(); Pane.At = FVector2D(-1, -1); }
	RvKeepLoud(true);
}

void ARvPlayer::ClosePane(int32 Index)
{
	if (!Panes.IsValidIndex(Index)) return;
	if (bUiAsked && UiAskedSlot == Panes[Index].Slot) bUiAsked = false;
	if (Panes[Index].bTool) bHand = false;
	if (UiDrag == Panes[Index].Slot) UiDrag = -1;
	if (UiSizes == Panes[Index].Slot) UiSizes = -1;
	World->WantSheet(nullptr, Panes[Index].Slot);
	Panes.RemoveAt(Index);
	bUi = Panes.Num() > 0;
}

void ARvPlayer::CloseUi(bool bPinned)
{
	while (Bench.Cancel()) {}
	for (int32 i = Panes.Num() - 1; i >= 0; i--) if (bPinned || !Panes[i].bPinned) ClosePane(FMath::Min(i, Panes.Num() - 1));
	Seen = rvui::Preview(); SeenKey = 0; SeenTurn++; World->WantFresh(nullptr);
	bUi = Panes.Num() > 0; bUiAsked = false; bHand = false;
}

void ARvPlayer::DropHand()
{
	if (const int32 Index = Panes.IndexOfByPredicate([](const FPane& P) { return P.bTool; }); Index >= 0) ClosePane(Index);
	bHand = false;
}

/** Escape and the right button: first the question goes, then what a tool had begun, then the tool, then the window on top. */
bool ARvPlayer::EscapeUi()
{
	if (bUiAsked) { GiveUi(-1); return true; }
	if (Bench.hand || Bench.bar.window != rvui::Window::None) { Bench.Cancel(); SyncBench(); return true; } // First what was begun, then the tool, then the bar.
	if (bHand) { if (!rvui::Cancel(Hand)) DropHand(); return true; }
	for (int32 i = Panes.Num() - 1; i >= 0; i--) if (!Panes[i].bPinned) { ClosePane(i); return true; }
	return false;
}

/** A tool of the library Ui in the hand. It looks at the mouse ten times in a second, and at once when the button goes down or up. */
void ARvPlayer::UseHand(float Delta, bool bOver, const FVector& At, bool bHit, bool bDown, bool bOther)
{
	if (!HasHand()) { HandLater.Reset(); return; }
	HandWait += Delta;
	FVector Here = At;
	bool bHere = bOver;
	auto Look = [&](bool bPressed) {
		const bool bOfBar = Bench.hand.has_value();
		rvui::Mouse Now;
		Now.at = {Here.X, Here.Y}; Now.over = bHere && !OnMap(); Now.down = bPressed; Now.far = Distance; Now.seconds = HandWait; Now.other = bOther;
		HandWait = 0;
		if (bPressed && !bHandWas) HandBefore = bOfBar ? *Bench.hand : Hand;
		bHandWas = bPressed;
		rvui::Reply R = World->UseHand(bOfBar ? *Bench.hand : Hand, Now);
		/* Only the price: the tool is as it was before the click. Stops for a list of orders cost nothing. */
		if ((!R.act.commands.empty() || R.ask) && InHand() != rvui::Window::AddOrders && OnlyPrice(Seen)) { R = rvui::Reply(); R.hand = HandBefore; }
		if (bOfBar) Bench.hand = R.hand; else Hand = R.hand;
		const int32 Index = Panes.IndexOfByPredicate([](const FPane& P) { return P.bTool; });
		const int32 Slot = Index >= 0 ? Panes[Index].Slot : -1;
		if (Index >= 0 && Panes[Index].Ask.prices != R.hand.ask.prices) { Panes[Index].Ask.prices = R.hand.ask.prices; SendUi(Index); } // Of a whole line, as soon as the game has found the ways.
		if (!R.say.empty()) Tell(Words(R.say), false);
		if (!R.act.Nothing())
		{
			/* What a tool of a bar builds: the bench hears how it went, and other windows open beside the bar. */
			bBenchActs = bOfBar;
			const bool bOk = DoUi(R.act, bOfBar ? -1 : Slot);
			bBenchActs = false;
			if (bOfBar && !R.act.commands.empty()) { BenchDone += bOk; World->WithWorld([&](const rv::World& W) { Bench.Built(W, bOk); }); SyncBench(); }
		}
		if (R.ask && HasHand()) { UiAsked = *R.ask; UiAskedSlot = Slot; UiAskedOn = rvui::Clicked(); bUiAsked = true; UiTyped = Words(UiAsked.input.text); UiNumber = UiAsked.input.number; UiFigures.clear(); UiArea.clear(); }
		/* What a click would do now, when that may have changed. */
		if (HasHand()) World->WithWorld([&](const rv::World& W) {
			const rvui::Thought T = rvui::Think(W, Bench.hand ? *Bench.hand : Hand);
			if (T.key == SeenKey) return;
			SeenKey = T.key;
			if (T) World->Ponder(SeenTurn, T.work); else { Seen = rvui::Preview(); SeenTurn++; World->WantFresh(nullptr); }
		});
	};
	World->Pondered(SeenTurn, Seen);
	const FRvSlow Slow(TEXT("hand"));
	/* An order that a guest gave comes into the list when the host has answered. The next stop goes behind it, so that click waits: made now, it would take its place. */
	if (InHand() == rvui::Window::AddOrders)
	{
		if (UiMustWait())
		{
			if (bHit && bOver && !bHandDown) bHandDown = true;
			if (bHandDown && !bDown) { bHandDown = false; if (bOver && HandLater.Num() < MOST_LATER) HandLater.Add(At); else if (bOver) TellWait(); }
			return;
		}
		if (HandLater.Num())
		{
			Here = HandLater[0]; bHere = true;
			HandLater.RemoveAt(0);
			Look(true);
			if (HasHand()) Look(false);
			return;
		}
	}
	else HandLater.Reset();
	/* A short click can go down and up within one frame: the tool sees both. */
	if (bHit && bOver && !bHandDown) { bHandDown = true; Look(true); }
	if (HasHand() && bHandDown && !bDown) { bHandDown = false; Look(false); }
	else if (HasHand() && HandWait >= 0.1 && (World->IsStill() || HandWait >= 0.25)) Look(bHandDown); // Rather a frame later than waiting for the rules.
}

/** What a click puts in a file of the player. */
void ARvPlayer::KeepUi(const rvui::Act& Act)
{
	const rvui::Keep& Keep = *Act.keep;
	if (Keep.what == rvui::Keep::What::Scenario)
	{
		/* An ordinary saved game with a name of its own: who opens it begins the scenario. The commands that make it one have run already. */
		PoseThen([Name = Keep.name](rvui::GameLoop& Game) { Game.Save("Scenario " + Name); });
		return;
	}
	if (Keep.what == rvui::Keep::What::Land)
	{
		/* Into the folder where New game looks for pictures of heights. Reading the land takes a moment, writing it goes on by itself. */
		std::string Png;
		const rv::Parallel Many = [](int Count, const std::function<void(int)>& Work) { ParallelFor(Count, [&](int32 i) { Work(i); }); };
		World->WithWorld([&](const rv::World& W) { Png = rvui::LandPicture(W, Many); });
		if (Png.empty()) return;
		const FString Folder = RvPathText(RvFilesFolder()), Name = Words(rvui::FileNameOf(Keep.name));
		FString File = Folder / Name + TEXT(".png");
		for (int32 i = 2; IFileManager::Get().FileExists(*File) && i < 1000; i++) File = Folder / Name + FString::Printf(TEXT(" %d.png"), i); // Never over an older one.
		TArray<uint8> Bytes;
		Bytes.Append(reinterpret_cast<const uint8*>(Png.data()), int32(Png.size()));
		const bool bOk = FFileHelper::SaveArrayToFile(Bytes, *File);
		Tell(bOk ? RvSay(TEXT("The land is a picture now, in the folder Files")) + TEXT(": ") + FPaths::GetCleanFilename(File) : FString(TEXT("The picture could not be written on the disk")), bOk);
		return;
	}
	const bool bList = Keep.what == rvui::Keep::What::AddOnList;
	const FString Why = bList ? RvKeepList(Keep) : RvKeepThing(Keep);
	Tell(!Why.IsEmpty() ? Why : bList ? FString(TEXT("The list is kept")) : Words(Act.done), Why.IsEmpty());
	if (bList) return;
	/* The windows that show them. */
	Bench.Remember(GRvTaste);
	for (int32 i = 0; i < Panes.Num(); i++) if (Panes[i].Ask.window == rvui::Window::Beside || Panes[i].Ask.window == rvui::Window::FaceMaker) SendUi(i);
}

/** Everything that a click does, in the order of Docs/windows.md. */
bool ARvPlayer::DoUi(const rvui::Act& Act, int32 Slot, bool bInPlace)
{
	if (const int32 From = PaneOf(Slot); From >= 0 && (Panes[From].bBar || (Panes[From].bTool && Bench.hand)))
	{
		const bool bInBar = Panes[From].bBar;
		if (Act.close)
		{
			/* The cross of the bar puts everything away; that of the small window only the tool. */
			if (bInBar) World->WithWorld([&](const rv::World& W) { Bench.Open(W, Who(), rvui::Window::None); });
			else while (Bench.hand && Bench.Cancel()) {}
			SyncBench();
			return true;
		}
		if (Act.keep) KeepUi(Act);
		bool bTaken = false;
		World->WithWorld([&](const rv::World& W) { bTaken = Bench.Click(W, Act, bInBar); });
		if (bTaken) { SyncBench(); return true; }
		if (Act.keep) return true; // A design was thrown away: that was all.
		const bool bOk = DoUi(Act, -1); // Undo, or another window: as everywhere, and it opens beside the bar.
		SyncBench();
		return bOk;
	}
	if (Act.frames_back) FramesBack();
	if (Act.run) World->Loop(); // Waits for the step: what runs here can be about the GameLoop itself.
	if (Act.run) if (const std::string Wrong = Act.run(); !Wrong.empty()) { Tell(Words(Wrong), false); return false; }
	if (World->IsGone()) return true; // It was the way out of this world.
	FUiWork Work;
	Work.bBench = bBenchActs;
	Work.bFirst = !bBenchActs || InHand() == rvui::Window::AddOrders; // Lines and stations are drawn by their places, so those need not wait for each other.
	Work.Since = FPlatformTime::Seconds();
	if (bBenchActs && Seen.ok) Work.Marks = Seen.marks;
	Work.bShelf = Panes.IsValidIndex(PaneOf(Slot)) && Panes[PaneOf(Slot)].bShelf; // Rules of the next game: no world hears of them.
	Work.Act = Act; Work.Slot = Slot; Work.bInPlace = bInPlace; Work.List = Act.commands;
	return GoOnUi(MoveTemp(Work));
}

bool ARvPlayer::UiMustWait() const
{
	/* Not for ever: a host that doesn't answer for five seconds must not make the windows dead. */
	const double Now = FPlatformTime::Seconds();
	for (const auto& [Number, Work] : UiWaits) if (Work.bFirst && Now - Work.Since < 5) return true;
	return false;
}

void ARvPlayer::TellWait() { Tell(TEXT("Wait a moment: the host has not answered yet"), false); }

void ARvPlayer::DoClick(const FUiAct& Click, const rvui::Given& Given)
{
	if (!Click.On || Click.Act.commands.empty() || !(UiMustWait() || UiLater.size())) { DoUi(Click.Act, Click.Slot, Click.bInPlace); return; }
	if (UiLater.size() < size_t(MOST_LATER)) UiLater.push_back({Click.Slot, Click.On, Given}); else TellWait();
}

/** The answer is there: the next click that waited, in its window as it is now. */
void ARvPlayer::DoLater()
{
	while (!UiLater.empty() && !UiMustWait())
	{
		const FUiLater Next = UiLater.front();
		UiLater.pop_front();
		const int32 Index = PaneOf(Next.Slot);
		if (Index < 0) continue;
		std::optional<rvui::Act> Act;
		World->WithWorld([&](const rv::World& W) { Act = rvui::Again(rvui::Make(W, Panes[Index].Ask), Next.On, Next.Given); });
		if (Act) DoUi(*Act, Next.Slot);
	}
}

/** What became of one command of a click. */
void ARvPlayer::HearUi(FUiWork& Work, const rv::Result& R)
{
	if (R.ok) { if (!Work.bMore) Work.Made = R.id; if (!R.message.empty()) Work.Told = Words(R.message); return; }
	if (Work.bOk || Work.bMore) Work.Told = Words(R.message);
	Work.bOk = false;
	if (!Work.Act.each || Work.bMore) Work.Next = Work.List.size();
}

/** False: something of it was not possible. What waits for the host counts as good until the answer comes. */
bool ARvPlayer::GoOnUi(FUiWork Work)
{
	for (;;)
	{
		while (Work.Next < Work.List.size())
		{
			const rv::Command& C = Work.List[Work.Next++];
			if (Work.bShelf) { HearUi(Work, ShelfDo(C)); continue; }
			const FRvDone R = World->Do(C.what);
			if (R.bSent && Work.Act.each && !Work.Act.with_new) continue; // Many at once, such as starting all trains: they don't need each other.
			if (R.bSent) { UiWaits.insert_or_assign(R.Number, MoveTemp(Work)); return true; } // HearHost goes on.
			HearUi(Work, R);
		}
		/* More commands for what was just made: a new point goes into the orders this way. */
		if (Work.bMore || !Work.bOk || !Work.Act.with_new) break;
		Work.bMore = true;
		Work.List = Work.Act.with_new(Work.Made);
		Work.Next = 0;
	}
	if (!Work.bOk && Work.bFirst) { UiLater.clear(); HandLater.Reset(); } // What was clicked after it was meant for a world where it had worked.
	EndUi(Work);
	return Work.bOk;
}

/** The host has answered. */
void ARvPlayer::HearHost(uint32 Number, const rv::Result& R)
{
	const auto Found = UiWaits.find(Number);
	/* Of a tool of the game: only what went wrong is news. */
	if (Found == UiWaits.end()) { if (!R.ok && !R.message.empty()) Tell(Words(R.message), false); return; }
	FUiWork Work = MoveTemp(Found->second);
	UiWaits.erase(Found);
	HearUi(Work, R);
	const bool bBench = Work.bBench;
	/* What the tool of a bar thought to have built is not there: its line does not go on from there. */
	if (!GoOnUi(MoveTemp(Work)) && bBench && Bench.hand) { World->WithWorld([&](const rv::World& W) { Bench.Built(W, false); }); SyncBench(); }
}

void ARvPlayer::EndUi(const FUiWork& Work)
{
	const rvui::Act& Act = Work.Act;
	const int32 Slot = Work.Slot;
	const bool bOk = Work.bOk, bInPlace = Work.bInPlace;
	const FString& Told = Work.Told;
	const uint32 Made = Work.Made;
	/* Another look for a station: only the picture shows it, so it has to be made again. */
	if (bOk) for (const rv::Command& C : Act.commands) if (const auto* What = std::get_if<rv::StationCommand>(&C.what)) if (const auto* Look = std::get_if<rv::SetStyle>(What))
		if (const auto& Infos = World->Now().Infos) if (const FRvStationInfo* I = Infos->Stations.FindByPredicate([&](const FRvStationInfo& S) { return S.Id == Look->station; })) World->Redraw(I->Place, 400);
	if (!bOk) { if (!Act.quiet) Tell(Told.IsEmpty() ? TEXT("That is not possible") : Told, false); }
	else if (!Told.IsEmpty() && !Act.calm) Tell(Told, true);
	else if (!Act.done.empty()) Tell(Words(Act.done), true);
	if (bOk && Act.keep) KeepUi(Act);
	if (Act.taste)
	{
		/* What the player likes, at once, and kept in the settings file. The songs in the folder are not a choice. */
		const auto Mine = GRvTaste.mine;
		const auto Kept = GRvTaste.kept;
		const auto Tongue = GRvTaste.tongue;
		const auto Won = GRvTaste.medals; // One may have been earned since the window was made.
		const bool bRestyle = !(GRvTaste.style == Act.taste->style);
		GRvTaste = *Act.taste; GRvTaste.mine = Mine; GRvTaste.kept = Kept; GRvTaste.tongue = Tongue; GRvTaste.medals = Won;
		if (bRestyle) RvRestyle();
		GRvLoud[0] = GRvTaste.all_loud;
		for (int32 i = 0; i < 5; i++) GRvLoud[i + 1] = GRvTaste.loud[i];
		RvKeepLoud(true);
		RvShowScreen();
		World->Loop().Likes(GRvTaste);
		Bench.Remember(GRvTaste);
	}
	rvui::Carry(RvJukebox(), Act);
	if (Act.shoot) TakePicture(*Act.shoot);
	if (Act.open_music) FPlatformProcess::ExploreFolder(*RvPathText(RvOwnMusic()->Folder()));
	if (!Act.copy.empty()) { FPlatformApplicationMisc::ClipboardCopy(*Words(Act.copy)); Tell(TEXT("Copied"), true); }
	if (Act.web.compare(0, 8, "https://") == 0) FPlatformProcess::LaunchURL(*Words(Act.web), nullptr, nullptr);
	if (Act.map) RvShelf().map = *Act.map;
	if (Act.reports != rvui::Act::Reports::No) { if (const FString Why = RvDoReports(Act); !Why.IsEmpty()) Tell(Why, false); }
	if (Act.start) { StartNew(); return; }
	if (Act.start_at) { PressSheet({FBox2D(ForceInit), ERvAct::Menu, int32(*Act.start_at)}); return; }
	if (bOk && Act.put_away != rvui::Window::None && InHand() == Act.put_away)
	{
		if (Bench.hand) { Bench.PutAway(Act.put_away); SyncBench(); } else DropHand();
		bHandDown = bHandWas = false; HandLater.Reset();
	}
	if (bOk || Act.each)
	{
		if (Act.go)
		{
			rvui::Ask Next = *Act.go;
			if (Act.about_new) Next.about = Made;
			if (Next.window == rvui::Window::Map) { ShowMap(true, &Next); return; } // Beside this window, which stays.
			const int32 From = PaneOf(Slot);
			OpenUi(Next, From < 0 ? -2 : From, bInPlace); // -2: from a window that is gone, so the tools of the game stay as they are.
		}
		if (Act.look)
		{
			if (IsDriving()) RideAlong(nullptr);
			GoTo(FVector2D(Act.look->p.x, Act.look->p.y), Act.look->far);
			if (Act.look->follow) { Chosen = Act.look->follow; bFollow = true; }
			if (const rvui::Way Ride = rvui::Way::Ride; Act.look->follow && Act.look->drive) RideAlong(&Ride);
		}
		if (Act.show)
		{
			/* From a page of the help: the bar opens, and a light shows the button for a while. */
			const std::vector<rvui::BarLook>& All = rvui::Bars();
			for (int32 i = 0; i < int32(All.size()); i++) if (All[i].bar == Act.show->bar && Bench.bar.window != Act.show->bar) { OpenBar(i); break; }
			HelpAt = *Act.show; HelpAtFor = 10;
		}
		if (Act.close) { ClosePane(PaneOf(Slot)); return; }
	}
	if (Work.bShelf) SendShelf(); // The choices of the next game stand in several windows.
	else SendUi(PaneOf(Slot));
}

void ARvPlayer::PressUi(int32 Value)
{
	/* A click in another window: never mind the choice that was open. What was typed stays. */
	if (bUiAsked && !OnMap() && !rvui::Field::Types(UiAsked.input) && Value <= -1000000 && UiAskedSlot != (Value <= -2000000 ? -2000000 - Value : -1000000 - Value)) GiveUi(-1);
	/* The arrow and the pin. Below: a click on a window brings it to the front, and a press on its head pulls it along. */
	if (Value <= -4000000) { if (const int32 Index = PaneOf(-4000000 - Value); Index >= 0) BackUi(FrontPane(Index)); return; }
	if (Value <= -3000000) { if (const int32 Index = PaneOf(-3000000 - Value); Index >= 0) Panes[Index].bPinned = !Panes[Index].bPinned; return; }
	/* Two clicks on a title roll the window up, or down again. */
	if (Value <= -2000000)
	{
		const int32 Slot = -2000000 - Value, Index = PaneOf(Slot);
		const double Clock = FPlatformTime::Seconds();
		const bool bTwice = Slot == HeadSlot && Clock - HeadClick < 0.4;
		HeadClick = bTwice ? 0 : Clock; HeadSlot = Slot;
		if (bTwice && Index >= 0 && !Panes[Index].bTool && !Panes[Index].bBar) { Panes[Index].bRolled = !Panes[Index].bRolled; UiDrag = -1; return; }
	}
	if (Value <= -2000000) { if (const int32 Index = PaneOf(-2000000 - Value); Index >= 0) { UiDrag = Panes[Index].Slot; UiWas = Panes[Index].At; UiGrip = Mouse - Panes[Index].At; FrontPane(Index); } return; }
	if (Value <= -1000000) { FrontPane(PaneOf(-1000000 - Value)); return; }
	if (Value >= 0)
	{
		if (Value >= int32(UiActs.size())) return;
		const FUiAct Copy = UiActs[Value];
		FrontPane(PaneOf(Copy.Slot));
		DoClick(Copy, {});
		return;
	}
	const int32 i = -Value - 1;
	if (i >= int32(UiNeeds.size())) return;
	UiAsked = UiNeeds[i].first;
	UiAskedSlot = UiNeeds[i].second;
	UiAskedOn = i < int32(UiNeedsOn.size()) ? UiNeedsOn[i] : rvui::Clicked();
	if (UiAsked.input.need == rvui::Need::File) LookForFiles();
	FrontPane(PaneOf(UiAskedSlot));
	bUiAsked = true;
	UiTyped = Words(UiAsked.input.text);
	UiNumber = UiAsked.input.number; UiFigures.clear();
	UiArea.clear();
	if (OnMap() && !HasHand()) ChooseTool(RvLook);
}

/** The files that the player can choose from. They are looked up again when the folder was opened. */
void ARvPlayer::LookForFiles()
{
	UiFiles = rvui::FilesIn(RvFilesFolder(), UiAsked.input.text);
	UiAsked.input = rvui::WithFiles(UiAsked.input, UiFiles);
}

/** An answer in the small window that asks for something. -1: no, -2: yes or ready, -3 and -4: less and more, from 0: that option. */
void ARvPlayer::GiveUi(int32 Value)
{
	if (!bUiAsked) return;
	const rvui::Input& In = UiAsked.input;
	if (Value == -3 || Value == -4) { rvui::Field Field; Field.number = UiNumber; Field.Step(In, Value == -3 ? -1 : 1); UiNumber = Field.number; UiFigures.clear(); return; }
	if (In.need == rvui::Need::File && Value == -2)
	{
		/* The question stays open, and what is put there appears after a second. */
		FPlatformProcess::ExploreFolder(*RvPathText(RvFilesFolder()));
		FilesWait = 1;
		return;
	}
	bUiAsked = false; FilesWait = 0;
	if (Value == -1) return;
	rvui::Given Given;
	Given.text = TCHAR_TO_UTF8(*UiTyped);
	Given.number = In.need == rvui::Need::Number ? FMath::Clamp<int64>(UiNumber, In.least, In.most) : UiNumber;
	if (Value >= 0 && Value < int32(In.options.size())) { Given.number = In.options[Value].value; if (In.need == rvui::Need::Vehicle || In.need == rvui::Need::Station) Given.id = uint32(In.options[Value].value); }
	if (In.need == rvui::Need::File)
	{
		if (Value < 0 || Value >= int32(UiFiles.size())) return;
		if (const std::string No = rvui::ReadFile(UiFiles[Value], Given.text); !No.empty()) { Tell(Words(No), false); return; }
	}
	DoClick({UiAsked.Do(Given), UiAskedSlot, false, UiAskedOn}, Given);
}

/** The station nearest to a click: a platform, a stop at the kerb or a dock. 0: none near enough. */
uint32 ARvPlayer::StationNear(const FVector2D& At) const
{
	const FRvMoment& Now = World->Now();
	uint32 Best = 0;
	double Near = FMath::Clamp(Distance * 0.06, 40.0, 400.0);
	if (!Now.Layout) return 0;
	for (const auto& [Id, S] : Now.Layout->slabs)
	{
		const double Long = S.Length();
		double Far = 1e9;
		for (double s = 0; s <= Long; s += 10) { const rv::Vec3 P = S.At(s); Far = FMath::Min(Far, FVector2D::Distance(At, FVector2D(P.x, P.y))); }
		if (Far < Near) { Near = Far; Best = S.station; }
	}
	for (const auto& [Id, B] : Now.Layout->berths) if (const double Far = B.Distance({At.X, At.Y}); Far < Near) { Near = Far; Best = B.station; }
	return Best;
}

/** The own vehicle nearest to a click. Sort: 0 any, otherwise a Kind of the library Ui. */
uint32 ARvPlayer::VehicleNear(const FVector2D& At, int32 Sort) const
{
	const FRvMoment& Now = World->Now();
	double Near = FMath::Max(14.0, Distance * 0.03);
	uint32 Found = 0;
	if (Sort == 0 || Sort == int32(rvui::Kind::Train)) for (const FRvTrainView& T : Now.Fleet) if (T.State != rv::TrainState::InDepot) for (const FRvCarView& C : T.Cars)
		if (const double Far = FVector2D::Distance(At, FVector2D((C.Front + C.Back) / 2)); C.bShown && Far < Near) { Near = Far; Found = T.Id; }
	if (Sort == 0 || Sort == int32(rvui::Kind::Road)) for (const FRvRoadView& V : Now.Wheels) if (!V.bCar && V.Company == RvMe() && V.Holds.Num())
		if (const double Far = FVector2D::Distance(At, FVector2D(V.Holds[0] + V.Holds.Last()) / 2); Far < Near) { Near = Far; Found = V.Id; }
	if (Sort == 0 || Sort == int32(rvui::Kind::Ship)) for (const FRvShipView& V : Now.Ships) if (V.Company == RvMe())
		if (const double Far = FVector2D::Distance(At, V.P) - rv::ShipModels()[V.Model].length / 25.0; Far < Near) { Near = Far; Found = V.Id; }
	if (Sort == 0 || Sort == int32(rvui::Kind::Plane)) for (const FRvPlaneView& V : Now.Planes) if (V.Company == RvMe())
		if (const double Far = FVector2D::Distance(At, V.P) - rv::PlaneModels()[V.Model].length / 25.0; Far < Near) { Near = Far; Found = V.Id; }
	return Found;
}

/** A click on the land while a button waits for a place, a station, a vehicle or an area. */
void ARvPlayer::AnswerOnMap(const FVector2D& At)
{
	if (!OnMap()) return;
	const rvui::Input& In = UiAsked.input;
	rvui::Given Given;
	Given.place = {At.X, At.Y};
	if (In.need == rvui::Need::Station) { Given.id = StationNear(At); if (!Given.id) { Tell(TEXT("Click on a station"), false); return; } }
	if (In.need == rvui::Need::Vehicle) { Given.id = VehicleNear(At, int32(In.number)); if (!Given.id) { Tell(TEXT("Click on one of your vehicles, or choose one in the list"), false); return; } Given.number = RvFleetOf(Given.id) + 1; }
	if (UiAsked.input.need == rvui::Need::Place) if (const FPane* From = Panes.FindByPredicate([this](const FPane& P) { return P.Slot == UiAskedSlot; }); From && From->Ask.window == rvui::Window::Photo) Given.number = FMath::Max<int64>(1, int64(FVector::Dist(World->ViewPoint, FVector(At, World->Surface(At.X, At.Y))))); // The true distance, for what must be sharp.
	if (In.need == rvui::Need::Area)
	{
		/* A click on the first corner closes the area. */
		const bool bEnds = UiArea.size() >= 3 && FVector2D::Distance(At, FVector2D(UiArea[0].x, UiArea[0].y)) < FMath::Max(10.0, Distance * 0.03);
		if (!bEnds) UiArea.push_back({At.X, At.Y});
		if (!bEnds && UiArea.size() < 60) return;
		Given.area = UiArea;
	}
	bUiAsked = false;
	DoClick({UiAsked.Do(Given), UiAskedSlot, false, UiAskedOn}, Given);
}

/** Letters for a field. True while a field is open: then no key does anything else. */
bool ARvPlayer::TypeUi(APlayerController* PC)
{
	const TArray<TCHAR> Letters = MoveTemp(URvViewport::Typed);
	URvViewport::Typed.Reset(); // Also when nobody asks: what was typed before does not count.
	if (TypeConsole(PC, Letters)) return true;
	if (bUiAsked && FilesWait > 0 && UiAsked.input.need == rvui::Need::File && (FilesWait -= FApp::GetDeltaTime()) <= 0) { LookForFiles(); FilesWait = 1; }
	if (!bUiAsked || !rvui::Field::Types(UiAsked.input)) return false;
	rvui::Field Field;
	Field.text = TCHAR_TO_UTF8(*UiTyped); Field.number = UiNumber; Field.typed = UiFigures;
	auto Put = [&](char32_t c) { Field.Put(UiAsked.input, c); };
	if (bTest)
	{
		/* The keys of a test never were letters. */
		static const FKey Digits[] = {EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
		const bool bShift = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
		for (TCHAR c = TEXT('A'); c <= TEXT('Z'); c++) if (PC->WasInputKeyJustPressed(FKey(FName(*FString::Chr(c))))) Put(char32_t(bShift ? c : FChar::ToLower(c)));
		for (int32 i = 0; i < 10; i++) if (PC->WasInputKeyJustPressed(Digits[i])) Put(U'0' + char32_t(i));
		if (PC->WasInputKeyJustPressed(EKeys::SpaceBar)) Put(U' ');
		if (PC->WasInputKeyJustPressed(EKeys::BackSpace)) Put(8);
	}
	else for (int32 i = 0; i < Letters.Num(); i++)
	{
		/* Windows gives letters outside the first 65,536 in two halves. */
		const char32_t c = char32_t(uint16(Letters[i]));
		if (c >= 0xD800 && c < 0xDC00 && i + 1 < Letters.Num()) { i++; Put(0x10000 + ((c - 0xD800) << 10) + (char32_t(uint16(Letters[i])) - 0xDC00)); }
		else Put(c);
	}
	/* What was copied elsewhere, such as an address to join a game. */
	if (!bTest && PC->WasInputKeyJustPressed(EKeys::V) && (PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl)))
	{
		FString Copied;
		FPlatformApplicationMisc::ClipboardPaste(Copied);
		/* What already stood in the field goes, as long as nobody changed it: an invitation behind the address of the last game would be neither. */
		if (UiAsked.input.need == rvui::Need::Text && !Copied.IsEmpty() && UiTyped == Words(UiAsked.input.text)) Field.text.clear();
		for (int32 i = 0; i < Copied.Len(); i++) if (Copied[i] >= 32) Put(char32_t(uint16(Copied[i])));
	}
	UiTyped = Words(Field.text); UiNumber = Field.number; UiFigures = Field.typed;
	if (PC->WasInputKeyJustPressed(EKeys::Enter)) GiveUi(-2);
	else if (PC->WasInputKeyJustPressed(EKeys::Escape)) GiveUi(-1);
	return true;
}

/** Reading a file and unpacking it takes some milliseconds, and a window of a tool shows more than ten. So that is done on other threads, and the picture comes a few frames later. */
UTexture2D* ARvHud::Choice(const char* Name, bool& bComes, int32 Wide)
{
	bComes = false;
	const FName Key(UTF8_TO_TCHAR(Name));
	if (const TObjectPtr<UTexture2D>* Found = Choices.Find(Key)) return Found->Get();
	struct FMade { int32 Wide = 0, High = 0; TArray64<uint8> Pixels; };
	static std::map<std::string, TFuture<TSharedPtr<FMade>>> Making;
	const auto Is = Making.find(Name);
	bComes = true;
	if (Is == Making.end())
	{
		FModuleManager::Get().LoadModule(TEXT("ImageWrapper")); // Only this thread may load it.
		static const bool bOnce = [] { RvBeforeEnd([] { for (auto& [Which, Each] : Making) Each.Wait(); Making.clear(); }); return true; }();
		(void)bOnce;
		Making.emplace(Name, Async(EAsyncExecution::ThreadPool, [Wide, File = FPaths::ProjectContentDir() / TEXT("Choices") / Key.ToString() + TEXT(".png")]() -> TSharedPtr<FMade> {
			TArray<uint8> Bytes;
			FImage Image;
			auto Made = MakeShared<FMade>();
			if (!FPaths::FileExists(File) || !FFileHelper::LoadFileToArray(Bytes, *File) || !FImageUtils::DecompressImage(Bytes.GetData(), Bytes.Num(), Image)) return Made;
			Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
			/* Half as large, until it is less than twice what the screen shows: the graphics card mixes only four points, so edges would look rough. */
			for (uint8* const All = Image.RawData.GetData(); Wide > 0 && Image.SizeX >= 2 * Wide; Image.SizeX /= 2, Image.SizeY /= 2)
				for (int64 y = 0; y < Image.SizeY / 2; y++) for (int64 x = 0; x < Image.SizeX / 2; x++)
				{
					int32 Sum[3] = {}, Solid = 0;
					for (int32 k = 0; k < 4; k++)
					{
						const uint8* From = All + ((y * 2 + k / 2) * Image.SizeX + x * 2 + k % 2) * 4;
						for (int32 c = 0; c < 3; c++) Sum[c] += From[c] * From[3]; // What nobody sees gives no colour.
						Solid += From[3];
					}
					uint8* To = All + (y * (Image.SizeX / 2) + x) * 4;
					for (int32 c = 0; c < 3; c++) To[c] = uint8(Sum[c] / FMath::Max(Solid, 1));
					To[3] = uint8(Solid / 4);
				}
			Made->Wide = Image.SizeX; Made->High = Image.SizeY; Made->Pixels = MoveTemp(Image.RawData);
			return Made;
		}));
		return nullptr;
	}
	if (!Is->second.IsReady()) return nullptr;
	const TSharedPtr<FMade> Done = Is->second.Get();
	Making.erase(Is);
	bComes = false;
	UTexture2D* Made = Done->Wide > 0 && Done->High > 0 && Done->Pixels.Num() >= int64(Done->Wide) * Done->High * 4 ? UTexture2D::CreateTransient(Done->Wide, Done->High, PF_B8G8R8A8) : nullptr;
	if (Made)
	{
		Made->SRGB = true;
		Made->Filter = TF_Bilinear;
		Made->AddressX = Made->AddressY = TA_Clamp;
		FTexture2DMipMap& Mip = Made->GetPlatformData()->Mips[0];
		FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), Done->Pixels.GetData(), SIZE_T(Done->Wide) * Done->High * 4);
		Mip.BulkData.Unlock();
		Made->UpdateResource();
	}
	Choices.Add(Key, Made);
	return Made;
}

FLinearColor RvToneColour(rvui::Tone Tone, uint8 Company)
{
	return Tone == rvui::Tone::Bad ? UiBad : Tone == rvui::Tone::Warning ? UiGold : Tone == rvui::Tone::Company ? RvPaintColour(Company) : Tone == rvui::Tone::Dim ? UiDim : Tone == rvui::Tone::Good ? GRvTaste.clear ? FLinearColor(0.35f, 0.7f, 1) : UiGood : UiInk;
}

/** One mark over the land, drawn on the screen. */
void ARvHud::DrawMark(const ARvPlayer& P, const rvui::Mark& M, float S, bool bLies)
{
	UFont* Font = GEngine->GetMediumFont();
	auto Place = [&](const rv::Vec3& At, bool bHangs) { return Project(FVector(At.x, At.y, (bHangs ? At.z : P.World->Surface(At.x, At.y)) + 0.5) * 100); };
	const FLinearColor Is = RvToneColour(M.tone, M.company);
	const int32 N = int32(M.points.size());
	if (!N) return;
	if (M.shape == rvui::Mark::Shape::Circle)
	{
		FVector Before = FVector::ZeroVector;
		for (int32 i = 0; i <= 48; i++)
		{
			const double A = i * UE_TWO_PI / 48;
			const FVector Q = Place({M.points[0].x + FMath::Cos(A) * M.wide, M.points[0].y + FMath::Sin(A) * M.wide, M.points[0].z}, M.hangs);
			if (i > 0 && Q.Z > 0 && Before.Z > 0) AHUD::DrawLine(Before.X, Before.Y, Q.X, Q.Y, Is, 2 * S);
			Before = Q;
		}
	}
	else if (M.shape == rvui::Mark::Shape::Arrow && N > 1)
	{
		/* Where its front is. White with a dark edge, and never so small that one could miss it. */
		FVector2D From(0, 0), Way(0, 0);
		double Long = 0;
		const FBox2D Free(FVector2D(10, 64) * S, FVector2D(Canvas->ClipX - 10 * S, Canvas->ClipY - 112 * S));
		ArrowBox = FBox2D(ForceInit);
		for (int32 i = 0; i + 1 < N && !ArrowBox.bIsValid; i += 2)
		{
			const FVector A = Place(M.points[i], M.hangs), B = Place(M.points[i + 1], M.hangs);
			From = FVector2D(A); Way = (FVector2D(B) - From).GetSafeNormal();
			if (A.Z <= 0 || B.Z <= 0 || Way.IsNearlyZero()) continue;
			Long = FMath::Clamp(FVector2D::Distance(FVector2D(B), From), 56.0 * S, 130.0 * S);
			FBox2D Box(ForceInit);
			Box += From; Box += From + Way * Long;
			Box = Box.ExpandBy(Long * 0.3);
			if (Free.IsInside(Box.Min) && Free.IsInside(Box.Max) && !(HandyBox.bIsValid && HandyBox.Intersect(Box)) && !P.Panes.ContainsByPredicate([&](const ARvPlayer::FPane& Pane) { return Pane.Box.bIsValid && Pane.Box.Intersect(Box); })) ArrowBox = Box;
		}
		if (!ArrowBox.bIsValid) return;
		const FVector2D Side(-Way.Y, Way.X);
		const double Half = Long * 0.27, Neck = Long * 0.52;
		for (const double Edge : {2.5 * S, 0.0})
		{
			const FLinearColor Ink = Edge > 0 ? FLinearColor(0.02f, 0.03f, 0.02f) : FLinearColor::White;
			const FVector2D Root = From - Way * Edge, Throat = From + Way * (Neck - Edge), Tip = From + Way * (Long + Edge * 1.8);
			const FVector2D Thin = Side * (Half * 0.42 + Edge), Broad = Side * (Half + Edge * 1.6);
			TArray<FCanvasUVTri> Triangles;
			for (const auto& [P0, P1, P2] : {std::tuple{Root + Thin, Root - Thin, Throat + Thin}, std::tuple{Root - Thin, Throat - Thin, Throat + Thin}, std::tuple{Throat + Broad, Throat - Broad, Tip}})
			{
				FCanvasUVTri T;
				T.V0_Pos = P0; T.V1_Pos = P1; T.V2_Pos = P2;
				T.V0_UV = T.V1_UV = T.V2_UV = FVector2D(0.5, 0.5);
				T.V0_Color = T.V1_Color = T.V2_Color = Ink;
				Triangles.Add(T);
			}
			FCanvasTriangleItem Item(Triangles, GWhiteTexture);
			Item.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Item);
		}
	}
	else if (M.shape == rvui::Mark::Shape::Word)
	{
		const FVector Q = Place(M.points[0], M.hangs);
		if (Q.Z <= 0) return;
		const FString Text = Said(M.text);
		float Tw = 0, Th = 0;
		GetTextSize(Text, Tw, Th, Font, 0.8f * S);
		for (const FVector2D& Aside : {FVector2D(-1, 0), FVector2D(1, 0), FVector2D(0, -1), FVector2D(0, 1)}) WriteText(Text, FLinearColor(0.02f, 0.03f, 0.02f), Q.X - Tw / 2 + Aside.X * S, Q.Y - Th / 2 + Aside.Y * S, Font, 0.8f * S);
		WriteText(Text, M.tone == rvui::Tone::Normal ? FLinearColor::White : Is, Q.X - Tw / 2, Q.Y - Th / 2, Font, 0.8f * S);
		return;
	}
	else if (M.shape != rvui::Mark::Shape::Spot)
	{
		/* A line is as thick on the screen as it is wide on the land, but never thinner than two points.
		 * What would be built lies on the land as a ribbon. Where that gets thinner than five points, a line with a dark edge stands for it, so that nobody takes the other way of a whole line for it. */
		const float Least = (bLies ? 5 : 2) * S;
		const bool bArea = M.shape == rvui::Mark::Shape::Area;
		float Thick = Least;
		if (M.edge) Thick = (M.dashed ? 2.5f : 3.5f) * S;
		else if (!bArea && N > 1)
		{
			const rv::Vec3& A = M.points[N / 2];
			const FVector Q0 = Place(A, M.hangs), Q1 = Place({A.x + M.wide, A.y, A.z}, M.hangs), Q2 = Place({A.x, A.y + M.wide, A.z}, M.hangs);
			if (Q0.Z > 0 && Q1.Z > 0 && Q2.Z > 0) Thick = FMath::Clamp(float(FMath::Max(FVector2D::Distance(FVector2D(Q0), FVector2D(Q1)), FVector2D::Distance(FVector2D(Q0), FVector2D(Q2)))) * 0.7f, Least, 60 * S);
		}
		const int32 End = bLies && Thick > Least ? 0 : N + (bArea ? 1 : 0);
		TArray<FVector> Seen;
		for (int32 i = 0; i < End; i++)
		{
			const FVector Q = Place(M.points[i % N], M.hangs);
			if (i > 0 && i + 1 < End && Q.Z > 0 && Seen.Last().Z > 0 && FVector2D::DistSquared(FVector2D(Q), FVector2D(Seen.Last())) < 16 * S * S) continue; // A whole line has thousands of points, far away many in one place.
			Seen.Add(Q);
		}
		auto Draw = [&](const FLinearColor& Ink, float Wide) {
			double Gone = 0; // Along the line on the screen, for the dashes.
			for (int32 i = 1; i < Seen.Num(); i++)
			{
				if (Seen[i].Z <= 0 || Seen[i - 1].Z <= 0) continue;
				const FVector2D A(Seen[i - 1]), B(Seen[i]);
				if (!M.dashed) { AHUD::DrawLine(A.X, A.Y, B.X, B.Y, Ink, Wide); continue; }
				const double Far = FMath::Min(FVector2D::Distance(A, B), 6000.0), Dash = 9 * S, Each = 15 * S; // A point far beside the screen gives no thousands of dashes.
				if (Far < 0.01) continue;
				const FVector2D Way = (B - A) / Far;
				for (double At = -FMath::Fmod(Gone, Each); At < Far; At += Each) if (const double From = FMath::Max(At, 0.0), To = FMath::Min(At + Dash, Far); To > From) AHUD::DrawLine(A.X + Way.X * From, A.Y + Way.Y * From, A.X + Way.X * To, A.Y + Way.Y * To, Ink, Wide);
				Gone += Far;
			}
		};
		if (bLies || M.edge) Draw(FLinearColor(0.02f, 0.03f, 0.02f), Thick + 3 * S);
		Draw(!bLies && !M.edge && Thick > 4 * S ? Is.CopyWithNewOpacity(0.45f) : Is, Thick);
		if (M.arrows && N > 1) for (int32 i = 1; i < N; i += FMath::Max(1, N / 6))
		{
			const FVector A = Place(M.points[i - 1], M.hangs), B = Place(M.points[i], M.hangs);
			if (A.Z <= 0 || B.Z <= 0) continue;
			const FVector2D Way = (FVector2D(B) - FVector2D(A)).GetSafeNormal(), Side(-Way.Y, Way.X), Tip(B);
			AHUD::DrawLine(Tip.X, Tip.Y, Tip.X - (Way.X * 10 + Side.X * 6) * S, Tip.Y - (Way.Y * 10 + Side.Y * 6) * S, UiInk, 2 * S);
			AHUD::DrawLine(Tip.X, Tip.Y, Tip.X - (Way.X * 10 - Side.X * 6) * S, Tip.Y - (Way.Y * 10 - Side.Y * 6) * S, UiInk, 2 * S);
		}
	}
	if (M.shape == rvui::Mark::Shape::Spot || (M.icon && *M.icon) || !M.text.empty())
	{
		const FVector Q = Place(M.points[0], M.hangs);
		if (Q.Z <= 0) return;
		float Tx = Q.X + 4 * S;
		if (const int32 Picture = IconNumber(M.icon); Picture >= 0) { Icon(Picture, Q.X - 13 * S, Q.Y - 30 * S, 26 * S); Tx = Q.X + 16 * S; }
		else if (M.shape == rvui::Mark::Shape::Spot) DrawRect(Is, Q.X - 4 * S, Q.Y - 4 * S, 8 * S, 8 * S);
		if (!M.text.empty()) { const FString Text = Said(M.text); float Tw = 0, Th = 0; GetTextSize(Text, Tw, Th, Font, 0.9f * S); PaperBox(Tx - 6 * S, Q.Y - 29 * S, Tw + 12 * S, Th + 6 * S, int32(rv::art::Skin::Tip)); WriteText(Text, Is, Tx, Q.Y - 26 * S, Font, 0.9f * S); }
	}
}

/** What a click with the tool in the hand would do: marks on the land. Before the bars are drawn, so that no line runs over them. DrawTip says the rest. */
void ARvHud::DrawSeen(const ARvPlayer& P, float S)
{
	const rvui::Preview& Seen = P.Seen;
	ArrowBox = FBox2D(ForceInit);
	if (!Seen.shown) return;
	const bool bFresh = P.World->HasFresh();
	/* The new road or track itself lies on the land already, with its bridges. */
	for (const rvui::Mark& M : Seen.marks) DrawMark(P, M, S, bFresh && M.shape == rvui::Mark::Shape::Line && M.hangs && (M.tone == rvui::Tone::Good || M.tone == rvui::Tone::Warning));
	if (Seen.where) if (const FVector Q = Project(FVector(Seen.where->x, Seen.where->y, Seen.where->z + 0.5) * 100); Q.Z > 0) { AHUD::DrawLine(Q.X - 9 * S, Q.Y - 9 * S, Q.X + 9 * S, Q.Y + 9 * S, UiBad, 3 * S); AHUD::DrawLine(Q.X - 9 * S, Q.Y + 9 * S, Q.X + 9 * S, Q.Y - 9 * S, UiBad, 3 * S); }
}

/** Beside the mouse: what it is, the price, the measurements, and why not. Of a building: beside its ground, so that one can see it. */
void ARvHud::DrawTip(const ARvPlayer& P, const rvui::Preview& Seen, float S)
{
	if (!Seen.shown || !Look) return;
	/* The words beside the mouse. They grow with their text, so that another language fits too. */
	float Mx = -1, My = -1;
	if (!MouseAt(Mx, My)) return;
	for (const ARvPlayer::FPane& Pane : P.Panes) if (Pane.Box.bIsValid && Pane.Box.IsInside(FVector2D(Mx, My))) return;
	rvui::Preview Told = Seen;
	if (&Seen == &P.Seen && P.Bench.hand && rvui::Turns(P.Bench.hand->ask.window))
	{
		rvui::Row Help;
		Help.cells.resize(2);
		Help.cells[1].text = "Ctrl + scroll: turn, or the other side. Right button: ready"; Help.cells[1].tone = rvui::Tone::Dim;
		Told.facts.push_back(Help);
	}
	const rvui::Page Page = rvui::NotePage(Told, PaperLook(), Look->Atlas);
	std::vector<std::vector<rv::Vec2>> Grounds;
	for (const rvui::Mark& M : Seen.marks) if (M.edge && M.points.size() > 2)
	{
		std::vector<rv::Vec2> Ground;
		for (size_t i = 0; i < M.points.size(); i += M.points.size() / 24 + 1) { const rv::Vec3& At = M.points[i]; if (const FVector Q = Project(FVector(At.x, At.y, At.z) * 100); Q.Z > 0) Ground.push_back({Q.X, Q.Y}); }
		if (Ground.size() > 2) Grounds.push_back(std::move(Ground));
	}
	if (Grounds.empty() || Page.items.empty()) { DrawWordsAtMouse(Page, 26 * S, 26 * S); return; }
	std::vector<rvui::Box> Taken;
	auto Take = [&](const FBox2D& Box) { if (Box.bIsValid) Taken.push_back({Box.Min.X, Box.Min.Y, Box.GetSize().X, Box.GetSize().Y}); };
	for (const ARvPlayer::FPane& Pane : P.Panes) Take(Pane.Box);
	Take(ArrowBox); Take(HandyBox);
	const rvui::Box At = rvui::BesideGround({Page.wide * Look->Unit, Page.high * Look->Unit}, {Mx, My}, {Canvas->ClipX, Canvas->ClipY, 56.0 * S, 108.0 * S}, Grounds, Taken, 12.0 * S);
	DrawSmall(Page, FMath::RoundToFloat(At.x), FMath::RoundToFloat(At.y));
}

/** What turns the tool in the hand, or keeps a station apart: large, at the bottom in the middle, because nobody looks for it in the window of the tool. */
void ARvHud::DrawHandy(ARvPlayer& P, float S)
{
	const int32 Index = P.Panes.IndexOfByPredicate([](const ARvPlayer::FPane& Is) { return Is.bTool; });
	if (Index < 0 || !P.HasHand() || P.bUiAsked || !Look || !Look->Panes[P.Panes[Index].Slot] || !Look->Panes[P.Panes[Index].Slot]->Sheet || Look->Panes[P.Panes[Index].Slot]->Of != P.Panes[Index].Ask.window) return;
	const int32 Slot = P.Panes[Index].Slot;
	const TSharedPtr<const rvui::Sheet, ESPMode::ThreadSafe> Sheet = Look->Panes[Slot]->Sheet;
	rvui::PageLook Like = PaperLook();
	const double U = Look->Unit;
	rvui::Page Page = rvui::HandyPage(*Sheet, Like, Look->Atlas);
	if (Page.items.empty()) return;
	const double X = (Canvas->ClipX - Page.wide * U) / 2;
	const FVector2D At(FMath::RoundToDouble(X), FMath::RoundToDouble(Canvas->ClipY - 114 * S - RowHigh(P, S, X, X + Page.wide * U) - Page.high * U));
	const FBox2D Box(At, At + FVector2D(Page.wide, Page.high) * U);
	HandyBox = Box;
	float Mx = -1, My = -1;
	GetOwningPlayerController()->GetMousePosition(Mx, My);
	/* A window that lies over it takes its clicks. */
	for (const ARvPlayer::FPane& Pane : P.Panes) if (!Pane.bTool && !Pane.bBar && Pane.Box.bIsValid && Pane.Box.Intersect(Box)) return;
	Like.hover = Page.At((Mx - At.X) / U, (My - At.Y) / U);
	Like.down = GetOwningPlayerController()->IsInputKeyDown(EKeys::LeftMouseButton);
	if (Like.hover >= 0) Page = rvui::HandyPage(*Sheet, Like, Look->Atlas);
	DrawSmall(Page, At.X, At.Y);
	for (const rvui::Hit& Hit : Page.hits)
	{
		int32 Value = -1000000 - RV_PANES;
		if (Hit.button && Hit.button->input.need == rvui::Need::Nothing) { P.UiActs.push_back(ARvPlayer::FUiAct{Hit.button->act, Slot, false}); Value = int32(P.UiActs.size()) - 1; }
		P.Buttons.Add({FBox2D(At + FVector2D(Hit.x, Hit.y) * U, At + FVector2D(Hit.x + Hit.w, Hit.y + Hit.h) * U), ERvAct::Ui, Value});
	}
	if (Like.hover >= 0 && !Page.hits[Like.hover].tip.empty()) TipFor(RvAsIs(Words(Page.hits[Like.hover].tip)));
}

/** All open windows, the oldest first, and the question that waits for a click on the map. */
void ARvHud::DrawUi(ARvPlayer& P, float S)
{
	P.UiActs.clear(); P.UiNeeds.clear(); P.UiNeedsOn.clear(); P.UiSpots.Reset();
	P.UiOver = -1;
	ON_SCOPE_EXIT { P.bUiHeld = GetOwningPlayerController()->IsInputKeyDown(EKeys::LeftMouseButton); if (!P.bUiHeld && P.PaneOf(P.UiSlides) < 0) P.UiSlides = -1; };
	if (!P.bUi && !P.bUiAsked) return;
	float Mx = -1, My = -1;
	GetOwningPlayerController()->GetMousePosition(Mx, My);
	if (P.UiDrag >= 0)
	{
		const int32 Index = P.PaneOf(P.UiDrag);
		if (Index < 0) P.UiDrag = -1;
		else if (!GetOwningPlayerController()->IsInputKeyDown(EKeys::LeftMouseButton))
		{
			P.UiDrag = -1;
			if (Look && FVector2D::Distance(P.UiWas, P.Panes[Index].At) > 3) P.KeepFrame(Index, P.Panes[Index].Screen, Look->Unit); // A click on the head is no new place.
		}
		else
		{
			FVector2D To(FMath::Clamp(Mx - float(P.UiGrip.X), -500 * S, Canvas->ClipX - 120 * S), FMath::Clamp(My - float(P.UiGrip.Y), 0.f, Canvas->ClipY - 60 * S));
			if (Look && P.Panes[Index].Box.bIsValid)
			{
				/* It clings to edges that are near. */
				const double U = Look->Unit;
				std::vector<rvui::Box> Others;
				for (int32 i = 0; i < P.Panes.Num(); i++) if (i != Index && P.Panes[i].Box.bIsValid) Others.push_back({P.Panes[i].Box.Min.X / U, P.Panes[i].Box.Min.Y / U, P.Panes[i].Box.GetSize().X / U, P.Panes[i].Box.GetSize().Y / U});
				const rvui::Box Is = rvui::Cling({To.X / U, To.Y / U, P.Panes[Index].Box.GetSize().X / U, P.Panes[Index].Box.GetSize().Y / U}, P.Panes[Index].Screen, Others);
				To = FVector2D(Is.x, FMath::Max(0.0, Is.y)) * U;
			}
			P.Panes[Index].At = To;
		}
	}
	if (P.HasHand()) DrawTip(P, P.Seen, S);
	HandyBox = FBox2D(ForceInit);
	for (int32 Index = 0; Index < P.Panes.Num(); Index++) if (!DrawPane(P, S, Index)) return;
	/* The window under the mouse takes the wheel and keeps clicks from the land. Between two windows the land is free. */
	for (const ARvPlayer::FPane& Pane : P.Panes) if (Pane.Box.bIsValid && (Pane.Box.IsInside(FVector2D(Mx, My)) || P.UiOver < 0))
	{
		if (!P.Window.bIsValid || Pane.Box.IsInside(FVector2D(Mx, My))) P.Window = Pane.Box;
		if (Pane.Box.IsInside(FVector2D(Mx, My))) P.UiOver = Pane.Slot;
	}
	if (!P.OnMap()) { DrawHandy(P, S); return; }
	/* A question that a click on the map answers: a line at the top, and the choices that it has beside it. */
	if (!Look) return;
	rvui::PageLook Like = PaperLook();
	const double U = Look->Unit;
	auto Lay = [&] { return rvui::AskPage(P.UiAsked, int(P.UiArea.size()), Like, Look->Atlas); };
	rvui::Page Page = Lay();
	const FVector2D At(FMath::RoundToDouble((Canvas->ClipX - Page.wide * U) / 2), FMath::RoundToDouble(118 * S));
	Like.hover = Page.At((Mx - At.X) / U, (My - At.Y) / U);
	Like.down = GetOwningPlayerController()->IsInputKeyDown(EKeys::LeftMouseButton);
	if (Like.hover >= 0) Page = Lay();
	DrawSmall(Page, At.X, At.Y);
	for (const rvui::Hit& Hit : Page.hits)
	{
		const bool bGives = Hit.what == rvui::Hit::What::Give && Hit.enabled;
		P.Buttons.Add({FBox2D(At + FVector2D(Hit.x, Hit.y) * U, At + FVector2D(Hit.x + Hit.w, Hit.y + Hit.h) * U), bGives ? ERvAct::UiGive : ERvAct::Ui, bGives ? Hit.give : -1000000 - RV_PANES});
	}
	if (Like.hover >= 0 && Like.hover < int32(Page.hits.size()) && !Page.hits[Like.hover].tip.empty()) TipFor(RvAsIs(Words(Page.hits[Like.hover].tip)));
}
